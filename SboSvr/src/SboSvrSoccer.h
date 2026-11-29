/* ========================================================================= */
/* ファイル名：	SboSvrSoccer.h												 */
/* 概要：		サッカーの試合管理（試合の進行・選手の登場と退場・指揮役）	 */
/* 作成日：		2026/11/29													 */
/* ========================================================================= */
/*
 * 舞台はマップ007のコート（座標は CharProcSOCCER.h の SoccerGetCourt）。
 *   流れ：待機 → 登場（登場場所から歩いて入場して整列）→ あいさつ → プレイ → ゴール → 整列（失点した側から再開）→ … → 終了 → 退場。
 *   終わりは 5 点先取か 10 分。残り 5 分と 1 分に、ゴールの時と終了の時にシステムメッセージを全員へ送る。
 *   選手（NPCTYPE_SOCCER）は試合の開始時にサーバー内で作り、終わると消す。保存しない：
 *   NPC発生から出る敵と同じく dwParentTblID を「親あり」にして（自分自身の番号）、保存の対象から外す（CheckSaveChar）。
 *   試合中の選手は CCharProcSOCCER の個別の判断をやめ、指揮役（SoccerMatchProc → SoccerTacticDecide）に従う。
 *
 * きっかけ：台詞が "@s" の NPC（サッカー受付）に話しかけると SoccerReceptionTalk が試合を始める。
 *   受付 NPC の配置は管理者ウィンドウ・データ API から（台詞を "@s" にするだけ）。
 *   コートに人間のプレイヤーがいる間は始めない。試合中にマップから人がいなくなったら、すぐ片付ける。
 */

#pragma once

#include <string>

/* ========================================================================= */
/* 登場場所と入口（コートの下の通路。座標はここだけに置く）					 */
/*   コートの下の通路は y69。入口（ゲート）は x37 の y68 のマス。				 */
/*   登場場所はチームごとにゲートの左右（チーム 0 は左、チーム 1 は右）に、	 */
/*   ゲートに近い側から役割の順に並ぶ。										 */
/* ========================================================================= */

typedef struct _SOCCERENTRY {
	int		nSpawnY;											/* 通路の行（登場場所・退場の目的地） */
	int		nGateX, nGateY;										/* 入口のマス（コートの下の壁の切れ目） */
	int		anSpawnX[2];										/* 各チームの先頭の登場場所の列（2 人目以降は先頭から離れる向きに 1 列ずつ） */
	int		anSpawnStep[2];										/* 2 人目以降が並ぶ向き（-1=左・+1=右） */
} SOCCERENTRY;

inline const SOCCERENTRY &SoccerGetEntry(void)
{
	static const SOCCERENTRY Entry = {69, 37, 68, {36, 38}, {-1, 1}};
	return Entry;
}

/* 試合の長さ・勝ち点 */
#define SOCCER_TIME_LIMIT_MS	(10 * 60 * 1000)				/* 試合時間（あいさつの後の最初のプレイから数える） */
#define SOCCER_WIN_SCORE		(5)								/* 先取で終わる点 */
#define SOCCER_JUDGE_MS			(500)							/* 指揮役の判断の間隔 */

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
	SOCCERSTATE_LEAVE											/* 退場：登場場所へ歩いて戻って消える */
};

/* SoccerMatchStart の結果 */
enum {
	SOCCER_START_OK = 0,										/* 始めた */
	SOCCER_START_BUSY,											/* すでに試合中 */
	SOCCER_START_NOMAP,											/* コートのマップが無い */
	SOCCER_START_NOHUMAN,										/* マップに人がいない */
	SOCCER_START_HUMAN_IN_COURT,								/* コートに人間のプレイヤーがいる */
	SOCCER_START_NOBALL,										/* ボールが無い */
	SOCCER_START_NOSPACE										/* 登場場所が空かない */
};

extern SoccerTeam SoccerTeamDefault(int nTeam);									/* 既定のチーム（0=あか・1=あお） */
extern int  SoccerMatchStart(const SoccerTeam &Team0, const SoccerTeam &Team1);	/* 試合を始める（SOCCER_START_*）。チーム 0 は左のゴールを守って右へ攻める */
extern void SoccerMatchProc(void);												/* 周期処理（メインループから毎回呼ぶ。判断は SOCCER_JUDGE_MS ごと） */
extern void SoccerMatchAbort(void);												/* 試合を今すぐ片付ける（選手を消してボールを定位置へ） */
extern BOOL SoccerMatchIsPlayer(PCHARINFO pChar);								/* 試合中の選手か（試合中の選手は指揮役に従う） */

/* 受付（台詞が "@s" の NPC） */
extern BOOL SoccerIsReceptionNpc(PCHARINFO pNpc);								/* サッカー受付か */
extern void SoccerReceptionTalk(PCHARINFO pChar, PCHARINFO pNpc);				/* 話しかけられた：既定の 2 チームで試合を始める（始められなければ理由を伝える） */

/* コートのマスの判定（CCharProcSOCCER の単体練習と、指揮役が共有する） */
extern BOOL SoccerInCourt(int x, int y);										/* コートの床の範囲内か */
extern BOOL SoccerIsGoalCell(int x, int y);										/* ゴールのマスか */
extern BOOL SoccerCellTerrain(DWORD dwMapID, int x, int y);						/* 地形が歩けるマスか（キャラ・イベントは見ない） */
extern BOOL SoccerCellFree(PCHARINFO pMover, int x, int y);						/* 歩けて、イベント・キャラが重なっていないか */
extern BOOL SoccerBallCellFree(PCHARINFO pBall, int x, int y);					/* ボールが入れて（ゴールの「隠れる」マスも含む）、イベント・ほかのキャラが重なっていないか */
extern BOOL SoccerTryStep(PCHARINFO pChar, int nDirection, BOOL bCourtOnly);	/* 指定の向きへ 1 歩（進めなければ FALSE）。bCourtOnly=TRUE ならコートの外へは出ない */
extern BOOL SoccerResetBall(PCHARINFO pBall, BOOL bCheckBlock);					/* ボールを定位置へ戻す（bCheckBlock=TRUE で、定位置にほかの NPC がいれば戻さず FALSE） */

/* テスト用 */
extern int  SoccerMatchGetState(void);											/* SOCCERSTATE_* */
extern int  SoccerMatchGetScore(int nTeam);										/* 得点 */
extern PCHARINFO SoccerMatchGetPlayer(int nTeam, int nIndex);					/* 選手（いなければ NULL） */
extern int  SoccerMatchGetPlayerCount(void);									/* 今いる選手の数 */
extern DWORD SoccerMatchGetElapsed(void);										/* プレイを始めてからの経過（ミリ秒。始まる前は 0） */
extern int  SoccerMatchGetKickoff(void);										/* 次に（今）キックオフするチーム */
extern int  SoccerMatchGetStallCount(void);										/* ボールが動かず仕切り直した回数 */
extern int  SoccerMatchGetNoticeFlags(void);									/* 残り時間の案内を済ませたか（1=残り5分 2=残り1分） */
