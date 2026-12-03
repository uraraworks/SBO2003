/* ========================================================================= */
/* ファイル名：	SboSvrSoccer.h												 */
/* 概要：		サッカーの試合管理（試合の進行・選手の登場と退場・指揮役）	 */
/* 作成日：		2026/11/29													 */
/* ========================================================================= */
/*
 * 舞台はマップ007のコート（座標は CharProcSOCCER.h の SoccerGetCourt）。
 *   流れ：待機 → 登場（登場場所から歩いて入場して整列）→ あいさつ → プレイ → ゴール（得点側は喜び・失点側は悲しむ吹き出し）→ ボールの押し戻し（失点した側の選手がボールをゴールの口から押し出して中央へ運ぶ。ほかの選手は整列へ歩く）→ 整列（失点した側から再開）→ … → 終了 → 退場。
 *   得点板は自動で書き換えず、ゴールのあと得点した側の選手が板の前へ歩いて、目標の数になるまで 1 回ずつ押す（rules.scoreboardMode=1。人間の操作と同じ：押すたび +1・6 で 0 に戻る）。押し戻し・整列と並行し、板が合うまで再開だけ待つ。歩けない・間に合わない時は従来の自動書き換えに退避（SboSvrSoccer.cpp の「得点板を歩いて書き換える」）。
 *   選手の移動（入場・整列・退場・押し戻し）は経路探索で、ボールも障害物として迂回する。押し戻しが rules.ballReturnSec を超えたら、ボールを中央へ置いて（ワープ）続ける。
 *   試合が終わったあとも、ボールが中央になければ、失点した側の選手が同じ手順で押して中央へ戻してから退場する（rules.endReturnBall=1。上限は ballReturnSec。強制終了・リセット・安全装置の打ち切りは従来どおりすぐワープして片付ける）。
 *   終わりは 5 点先取か 10 分。残り 5 分と 1 分に、ゴールの時と終了の時にシステムメッセージを全員へ送る。
 *   選手（NPCTYPE_SOCCER）は試合の開始時にサーバー内で作り、終わると消す。保存しない：
 *   NPC発生から出る敵と同じく dwParentTblID を「親あり」にして（自分自身の番号）、保存の対象から外す（CheckSaveChar）。
 *   試合中の選手は CCharProcSOCCER の個別の判断をやめ、指揮役（SoccerMatchProc → SoccerTacticDecide）に従う。
 *
 * 設定：コート・登場場所・ルール（勝ち点・試合時間・案内）・チーム・作戦の表は、サブゲーム情報（SUBGAMEID_SOCCER。SboSvrSoccerConfig.h・docs/soccer.md）から読む。
 *   無ければ組み込みの既定（SoccerGetCourtDefault・SoccerGetEntryDefault・SOCCER_WIN_SCORE・SOCCER_TIME_LIMIT_MS・SoccerTeamDefault・SoccerTacticDefaults）。
 *   作戦の表は設定を変えるとすぐ入れ替わり、そのほかは次の試合開始（試合が終わった時）から切り替わる。
 *
 * きっかけ：台詞が "@s" の NPC（サッカー受付）に話しかけると SoccerReceptionTalk が問いと項目メニュー（試合を始める・指示書の登録・発言コマンドの説明・やめる）を出す。
 *   受付 NPC の配置は管理者ウィンドウ・データ API から（台詞を "@s" にするだけ）。
 *   受付は近く（rules.hearRange マス以内）の人間の通常の発言も聞き取り（SoccerReceptionHear）、コマンド語（作戦切替・開始・中断）に一致したら実行して返事を発言する。語・返事・説明・あいさつ・コイントスの文は設定の texts（SboSvrSoccerConfig.h）。
 *   SoccerMatchStart はコートに人間のプレイヤーがいる間は始めない。受付からの開始（SoccerMatchStartPractice）は、人間がいれば練習試合（下の「練習試合」）。試合中にマップから人がいなくなったら、すぐ片付ける。
 *   選手はほかの選手・人間と重なれる（受付・得点板・ボールなどの NPC と壁は障害物）。ボールが狭い範囲から出ない「膠着」は、片方が押し手を引き、もう片方が横へ逃がす。
 *   終わらない試合の安全装置：試合全体の時間の上限・ゴール無しの仕切り直しの連続・受付での中断（SoccerMatchCanReset・SoccerMatchCanEnd）。どれも片付けて待機へ戻す。数値は設定の rules の調整値。
 */

#pragma once

#include <string>
#include <vector>

/* ========================================================================= */
/* 登場場所（コートの下の通路。座標はここだけに置く）						 */
/*   通路は y69。コートの下（y68）は壁で、入口は上（SOCCERCOURT の nGateX/Y）。 */
/*   選手は登場場所から入口まで経路探索で歩き、退場は逆。					 */
/*   登場場所はチームごとに左右（チーム 0 は左、チーム 1 は右）に、			 */
/*   先頭から離れる向きに並ぶ。												 */
/* ========================================================================= */

typedef struct _SOCCERENTRY {
	int		nSpawnY;											/* 通路の行（登場場所・退場の目的地） */
	int		anSpawnX[2];										/* 各チームの先頭の登場場所の列（2 人目以降は先頭から離れる向きに 1 列ずつ） */
	int		anSpawnStep[2];										/* 2 人目以降が並ぶ向き（-1=左・+1=右） */
} SOCCERENTRY;

/* 組み込みの既定（サブゲーム情報にサッカーの設定が無い時に使う） */
inline const SOCCERENTRY &SoccerGetEntryDefault(void)
{
	static const SOCCERENTRY Entry = {69, {36, 38}, {-1, 1}};
	return Entry;
}

/* 今の登場場所（サブゲーム情報のサッカーの設定があればそれ。SoccerGetCourt と同じく、次の試合開始から新しい値。SboSvrSoccerConfig.cpp） */
extern const SOCCERENTRY &SoccerGetEntry(void);

/* 試合の長さ・勝ち点（組み込みの既定。設定があればサブゲーム情報の値を試合開始時に使う） */
#define SOCCER_TIME_LIMIT_MS	(10 * 60 * 1000)				/* 試合時間（あいさつの後の最初のプレイから数える） */
#define SOCCER_WIN_SCORE		(5)								/* 先取で終わる点 */
#define SOCCER_JUDGE_MS			(500)							/* 膠着で押し手を引く 1 拍の長さの既定（設定の rules.judgeMs。歩きの間隔は rules.stepMs。調整値は SboSvrSoccerConfig.h） */

/* チーム設定（今はコード内の既定 2 チームと、SoccerMatchStart に渡せる形） */
struct SoccerTeam {
	std::string	strName;										/* チーム名（選手の名前は「チーム名＋A/B/C」） */
	WORD		wGrpID;											/* ユニフォームの絵（選手の wGrpID） */
	int			nTacticID;										/* 使う作戦の番号（SoccerTacticGet） */
	SoccerTeam() : wGrpID (2), nTacticID (1) {}
	SoccerTeam(const char *pszName, WORD wGrp, int nTactic) : strName (pszName), wGrpID (wGrp), nTacticID (nTactic) {}
};

/* 試合の状態 */
enum {
	SOCCERSTATE_IDLE = 0,										/* 待機（試合なし） */
	SOCCERSTATE_ENTER,											/* 登場：登場場所から歩いて入場・整列 */
	SOCCERSTATE_GREET,											/* あいさつ */
	SOCCERSTATE_PLAY,											/* プレイ */
	SOCCERSTATE_GOAL,											/* ゴールの直後（少し止まる） */
	SOCCERSTATE_LINEUP,											/* 再開前の整列（ボールは定位置へ戻した後） */
	SOCCERSTATE_READY,											/* 再開の合図待ち */
	SOCCERSTATE_FINISH,											/* 終了の表示 */
	SOCCERSTATE_LEAVE,											/* 退場：登場場所へ歩いて戻って消える */
	SOCCERSTATE_RETURN,											/* ゴールのあとのボールの押し戻し（失点した側の選手がボールを押して中央の定位置へ戻す。ほかの選手は整列へ歩く。ballReturnSec を超えたら今までのワープで戻す。既存の状態の番号を変えないよう末尾） */
	SOCCERSTATE_WHISTLE,										/* キックオフの笛（笛の吹き出しを出してから、whistleWaitMs だけ待って動き出す。RETURN の次。既存の状態の番号は変えない） */
	SOCCERSTATE_DOTS,										/* キックオフの「...」（キックオフ側の追い手か受付が「...」の吹き出しを出してから、kickoffWaitMs 待って笛を吹く。WHISTLE の次。既存の状態の番号は変えない） */
	SOCCERSTATE_ENDRETURN									/* 試合が終わったあとのボールの押し戻し（終了の表示の次。ボールが中央になければ、失点した側の選手が押して中央へ戻してから退場する。rules.endReturnBall=0・強制終了では通らない。既存の状態の番号は変えない） */
};

/* 強制終了の理由（SoccerMatchGetLastForcedEnd） */
enum {
	SOCCER_FORCED_NONE = 0,
	SOCCER_FORCED_TOTALTIME,									/* 試合全体の時間の上限（試合時間＋matchExtraSec）を超えた */
	SOCCER_FORCED_RESTARTS,										/* ゴール無しの仕切り直しが restartMax 回続いた */
	SOCCER_FORCED_RESET,										/* 受付に話した人がリセットした */
	SOCCER_FORCED_PRACTICE_LEAVE								/* 練習試合で、コートから人間が全員いなくなった（終了の表示を経て退場する。片付けの強制ではなく打ち切りの終了） */
};

/* SoccerMatchStart の結果 */
enum {
	SOCCER_START_OK = 0,										/* 始めた */
	SOCCER_START_BUSY,											/* すでに試合中 */
	SOCCER_START_NOMAP,											/* コートのマップが無い */
	SOCCER_START_NOHUMAN,										/* マップに人がいない */
	SOCCER_START_HUMAN_IN_COURT,								/* コートに人間のプレイヤーがいる */
	SOCCER_START_NOBALL,										/* ボールが無い */
	SOCCER_START_NOSPACE,										/* 登場場所が空かない */
	SOCCER_START_TOOMANY										/* 練習試合で、片側の人間が SOCCER_TEAM_MAX（3）人より多い */
};

extern SoccerTeam SoccerTeamDefault(int nTeam);									/* 既定のチーム（0=あか・1=あお） */
extern int  SoccerMatchStart(const SoccerTeam &Team0, const SoccerTeam &Team1);	/* 試合を始める（SOCCER_START_*）。チーム 0 は左のゴールを守って右へ攻める。始める時に、保留中のコート・ルールの設定へ切り替える */
extern int  SoccerMatchStartPractice(const SoccerTeam &Team0, const SoccerTeam &Team1);	/* 受付からの開始（SOCCER_START_*）。コートに人間がいれば練習試合（下の「練習試合」）、いなければ SoccerMatchStart と同じ NPC 対 NPC */
extern void SoccerMatchProc(void);												/* 周期処理（メインループから毎回呼ぶ。判断は judgeMs ごと） */
extern void SoccerMatchAbort(void);												/* 試合を今すぐ片付ける（選手を消してボールを定位置へ） */
extern BOOL SoccerMatchIsPlayer(PCHARINFO pChar);								/* 試合中の選手か（試合中の選手は指揮役に従う） */
extern void SoccerNotifyBallPushed(PCHARINFO pPusher, PCHARINFO pPushed);		/* 人間（プレイヤー）がボールを押して動かした：練習試合のプレイ中に、選手になっている人間（始める時から床にいた人）が試合のボールを押した時だけ、「押した最後のチーム」をその人間のチームにする（作戦の条件 pusherEnemy 等に効く）。NPC 選手の押しは呼ばない */
extern int  SoccerMatchGetPusher(void);											/* 押した最後のチーム（0・1。-1=誰も。テスト用） */

/* 練習試合（段階3-c）。受付で開始する時にコートの床に人間がいると、その位置から左右の人間のチームを決める（床の中央の列より左＝チーム 0・右＝チーム 1。
 *   中央の列の人は、その時点で人間が少ない側へ（同数なら左）。人間は選手ではなくプレイヤーのままボールを押す）。
 *   ・人間がいない側は指示書（作戦表）で動く NPC 3 体。人間がいる側は、足りない分（3−人数）を味方 NPC で埋める（rules.helperMode=1。0 なら埋めない）。
 *   ・埋め NPC は名前に texts.helperMark（既定「（助）」）が付く（選手名は「チーム名＋A/B/C＋目印」）。人間のいない側の指示書 NPC には付けない。
 *   ・埋め NPC の作戦は、そのチームの tacticId（受付への発言「<チーム名>作戦<作戦名>」で試合中に切り替えられる）。
 *   ・コートの床から人間が全員いなくなって rules.helperLeaveSec 秒たつと、試合を続けず（登場からゴール後の整列までのどこでも）終了の表示へ進み、退場して片付ける（得点はそのまま。勝敗は付けない）。
 *   ・片側に人間が 4 人以上いる時は始めない（SOCCER_START_TOOMANY）。コートに人間がいなければ今までの NPC 対 NPC。
 *   ・選手 NPC の記録（試合結果の保存・ログ）は今のところ存在しない（選手は保存しない・得点はシステムメッセージだけ）。 */

/* 受付（台詞が "@s" の NPC） */
extern BOOL SoccerIsReceptionNpc(PCHARINFO pNpc);								/* サッカー受付か */
extern void SoccerReceptionTalk(PCHARINFO pChar, PCHARINFO pNpc);				/* 話しかけられた：試合が無ければ、問い（texts.talkMenuAsk）と項目メニュー（台詞末尾の @m ＋項目名の改行区切り）を出す（ここでは始めない。「発言コマンドの説明」を選ぶと texts.talkExplain をページごとに入力待ちで出す）。試合中は従来どおり片付け・中断の案内。台詞 "@s<左チーム番号>,<右チーム番号>" で組み合わせを指定、無ければ最初の 2 件（設定が無ければ既定の 2 チーム） */
extern void SoccerReceptionTestNoRange(BOOL bOn);									/* テスト用：メニューの答えの距離の確認を外す・戻す */
extern BOOL SoccerReceptionAnswer(PCHARINFO pChar, DWORD dwNpcTblID, int nNo);	/* 受付の項目メニューの答え（CMD_TALKANSWER の byData＝選んだ番号。0=試合を始める・1=指示書の登録・2=発言コマンドの説明・3=やめる）。このメニューへの答えなら TRUE（時間切れ・離れた答え・範囲外の番号は黙って捨てる） */
/* 受付の聞き取り（近くでの発言＝人間の通常の発言から、コマンド語に一致したものを実行して、受付が返事を発言する）。コマンド語・返事・説明は設定の texts */
enum {
	SOCCERCMD_NONE = 0,											/* コマンドではない */
	SOCCERCMD_TACTIC,											/* 「<チーム名>作戦<作戦名>」：そのチームの作戦を切り替える（試合中だけ） */
	SOCCERCMD_START,											/* 「試合」「<チーム名>試合」：試合を始める（試合が無い時だけ。チーム名ありはそのチームを左に） */
	SOCCERCMD_END,												/* 「終了」「リセット」：試合を中断する（NPC だけの試合は誰の発言でもすぐ・人間がいる試合はコートの上の人間の発言だけ） */
	SOCCERCMD_SHEET,											/* 「<チーム名>指示書<名前>」：そのチームの作戦をプレイヤーの指示書（SboSvrSoccerConfig.h の SoccerSheet）か基本の作戦の名前に切り替える（試合中だけ。strTactic が名前） */
	SOCCERCMD_REGISTER											/* 「指示書登録」（コマンド語 cmdRegister。チーム名なし）：話した人のクライアントに、指示書の登録ページ（ゲーム内のポップアップ）を開かせる（試合中でも試合が無くても） */
};
struct SoccerCommand {
	int			nKind;											/* SOCCERCMD_* */
	std::string	strTeam;										/* チーム名（TACTIC は必ず。START は付けた時だけ） */
	std::string	strTactic;										/* 作戦名（TACTIC） */
	int			nTacticID;										/* 作戦名の作戦の番号（TACTIC。表に無ければ -1） */
	SoccerCommand() : nKind (SOCCERCMD_NONE), nTacticID (-1) {}
};
extern int  SoccerReceptionParseCommand(const char *pszSpeech, const std::vector<std::string> &aTeam, SoccerCommand &Cmd);	/* 発言を読む（SOCCERCMD_* を返す）。aTeam は指示の対象にできるチーム名。前後の空白・末尾の句読点は無視、全体が一致した時だけコマンド */
extern int  SoccerSheetOpenCount(DWORD *pdwLastID);											/* テスト用：「指示書登録」で登録ページを開かせた回数と、最後の相手のプレイヤー ID */
extern BOOL SoccerReceptionHear(PCHARINFO pChar, const char *pszSpeech);					/* 人間の通常の発言を、近く（rules.hearRange マス以内）の受付が聞き取る（コマンドを実行して返事したら TRUE。受信処理から呼ぶ） */
extern BOOL SoccerReceptionParse(const char *pszSpeech, int *pnTeam0, int *pnTeam1);	/* 台詞を読む（"@s" だけ=FALSE・番号は -1。"@s1,2"=TRUE・番号） */

/* コートのマスの判定（CCharProcSOCCER の単体練習と、指揮役が共有する） */
extern BOOL SoccerInCourt(int x, int y);										/* コートの床の範囲内か */
extern BOOL SoccerIsGoalCell(int x, int y);										/* ゴールのマスか */
extern BOOL SoccerCellTerrain(DWORD dwMapID, int x, int y);						/* 地形が歩けるマスか（キャラ・イベントは見ない） */
extern BOOL SoccerCellFree(PCHARINFO pMover, int x, int y);						/* 歩けて、イベント・キャラが重なっていないか */
extern BOOL SoccerBallCellFree(PCHARINFO pBall, int x, int y);					/* ボールが入れて（ゴールの「隠れる」マスも含む）、イベント・ほかのキャラが重なっていないか */
extern BOOL SoccerTryStep(PCHARINFO pChar, int nDirection, BOOL bCourtOnly);	/* 指定の向きへ 1 歩（進めなければ FALSE）。bCourtOnly=TRUE ならコートの外へは出ない */
extern BOOL SoccerResetBall(PCHARINFO pBall, BOOL bCheckBlock);					/* ボールを定位置へ戻す（bCheckBlock=TRUE で、定位置にほかの NPC がいれば戻さず FALSE） */

/* ルール（試合開始時に決まる。テスト用にも使う） */
extern int  SoccerMatchGetWinScore(void);										/* 先取で終わる点（試合中はその試合の値、待機中は今の設定の値） */
extern DWORD SoccerMatchGetTimeLimitMs(void);									/* 試合時間（ミリ秒。同上） */
extern std::string SoccerMatchGetTeamName(int nTeam);							/* 試合中のチーム名 */
extern int  SoccerMatchGetTacticID(int nTeam);									/* 試合中のチームの作戦番号 */
extern std::string SoccerMatchGetSheetDesc(int nTeam);							/* 同上の説明（写した作戦表の desc。テスト用に、どの指示書を写したか見分ける） */
extern std::string SoccerMatchGetSheetName(int nTeam);							/* 試合中のチームが使っているプレイヤーの指示書の名前（使っていなければ空） */

/* テスト用 */
extern int  SoccerMatchGetState(void);											/* SOCCERSTATE_* */
extern int  SoccerMatchGetScore(int nTeam);										/* 得点 */
extern PCHARINFO SoccerMatchGetPlayer(int nTeam, int nIndex);					/* 選手（いなければ NULL） */
extern int  SoccerMatchGetPlayerCount(void);									/* 今いる選手の数 */
extern DWORD SoccerMatchGetElapsed(void);										/* プレイを始めてからの経過（ミリ秒。始まる前は 0） */
extern int  SoccerMatchGetDotsCount(void);									/* キックオフの「...」の吹き出しを出した回数（試合の間の合計） */
extern int  SoccerMatchGetWhistleCount(void);									/* キックオフの笛の吹き出しを出した回数（試合の間の合計） */
extern int  SoccerMatchGetKickoff(void);										/* 次に（今）キックオフするチーム */
extern int  SoccerMatchGetStallCount(void);										/* ボールが動かず仕切り直した回数 */
extern int  SoccerMatchGetStalemate(void);										/* 膠着中か（1=膠着中） */
extern int  SoccerMatchGetActCount(int nTeam, int nAct);							/* 作戦で採用した行動（SACT_*）の回数（チーム nTeam の選手の延べ回数。試合の間の合計。テスト用） */
extern int  SoccerMatchGetStalemateCount(void);									/* 膠着とみなした回数（試合の間の合計） */
extern int  SoccerMatchGetRestartRun(void);										/* ゴール無しで連続して仕切り直した回数 */
extern int  SoccerMatchGetLastForcedEnd(void);									/* 最後の強制終了の理由（SOCCER_FORCED_*。始めると 0 に戻る） */
extern BOOL SoccerMatchCanReset(void);											/* 受付に話してリセットできる状態か（試合中・コートに人間がいない。経過時間は待たない） */
extern BOOL SoccerMatchCanEnd(PCHARINFO pChar);									/* pChar の「終了」「リセット」の発言で中断できるか（コートに人間がいなければ誰でも・いればコートの床にいる人間だけ） */
extern void SoccerMatchSetCoinFix(int nCoin);									/* コイントスの目を決め打つ（-1=ほんとうに投げる・0=表・1=裏） */
extern std::string SoccerReceptionGetLastTalk(void);							/* 受付が最後に話しかけた人へ送った台詞（説明＋結果） */
extern BOOL SoccerMatchIsPractice(void);										/* 今の試合は練習試合か（始める時にコートに人間がいた） */
extern int  SoccerMatchGetHumanCount(int nTeam);								/* 練習試合で、始める時にチーム nTeam の側にいた人間の数 */
extern BOOL SoccerMatchIsHelper(int nTeam, int nIndex);							/* その選手は埋め NPC（人間のいる側の味方 NPC）か */
extern int  SoccerMatchGetCoin(void);											/* 今の試合のコイントスの目（0=表・1=裏。表ならチーム 0 が先攻） */
extern int  SoccerMatchGetReturnCount(int nKind);								/* ゴールのあとのボールの戻し方の回数（試合を始めると 0 に戻る。nKind 0=選手が押して戻した・1=時間切れでワープで戻した・2=押せる人が立てず最後の手段でサーバーが 1 マス転がした） */
extern int  SoccerMatchGetBoardCount(int nKind);								/* 得点板の書き換えの回数（試合を始めると 0 に戻る。nKind 0=選手（受付）が歩いて書き換え終えた板・1=押した回数・2=歩けず自動書き換えに退避した回数） */
extern int  SoccerMatchGetBoardBusy(void);										/* 得点板を歩いて書き換えている最中か（1=最中。終わるまで再開のキックオフを待つ） */
extern BOOL SoccerMatchGetBrainStat(int nTeam, struct _SOCCERBRAINSTAT *pStat);		/* チーム nTeam の頭脳スクリプト（作戦の brainScript。SboSvrSoccerBrain.h）の記録を返す（そのチームがまだ頭脳を使っていなければ FALSE。テスト用） */
extern int  SoccerMatchGetNoticeFlags(void);									/* 残り時間の案内を済ませたか（1=残り5分 2=残り1分） */
