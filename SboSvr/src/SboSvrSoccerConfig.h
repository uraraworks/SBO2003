/* ========================================================================= */
/* ファイル名：	SboSvrSoccerConfig.h										 */
/* 概要：		サッカーの設定（サブゲーム情報 SUBGAMEID_SOCCER）の検証・保存形式・反映 */
/* 作成日：		2026/11/29													 */
/* ========================================================================= */
/*
 * 設定は SUBGAME_SOCCERINFO（common/TypedefCommon.h）。コート・ルールは数値、チームと作戦の表は検証済みの JSON 文字列で持つ。
 *   ・SoccerConfigApply   ：detail（JSON）を作業用の SUBGAME_SOCCERINFO へ当てる。範囲・部品名・ルール数・参照を検証し、だめなら理由を返す（作業用は変えない）。
 *   ・SoccerConfigToJson  ：detail の JSON（入出力で同じ形）。
 *   ・SoccerConfigRefresh ：サブゲーム情報（g_aSubaGameInfo）の最初のサッカー設定（無ければ組み込みの既定）を、実行側（コート・登場場所・ルール・チーム・作戦の表）へ反映する。
 *     読み込み後とデータ API で変えた後に呼ぶ。作戦の表はすぐ入れ替え、コート・登場場所・ルールは試合が始まる時に切り替わる。
 */

#pragma once

#include <string>
#include <vector>
#include <map>
#include "DungeonGen/MiniJson.h"
#include "SboSvrSoccer.h"
#include "SboSvrSoccerTactic.h"
#include "SboSvrScript.h"

#define SOCCERCFG_TEAM_MAX			(4)								/* 設定できるチームの数 */
#define SOCCERCFG_TACTIC_MAX		(8)								/* 設定できる作戦の数 */
#define SOCCERCFG_COND_MAX			(8)								/* 1 つのルールの条件の数 */
#define SOCCERCFG_NAME_MAX			(31)							/* 名前（役割・params・チーム名・作戦名）の長さの上限（バイト） */
#define SOCCERCFG_DESC_MAX			(200)							/* 作戦の説明の長さの上限（バイト） */
#define SOCCERCFG_SHEET_JSON_MAX	(SOCCERCFG_TACTICS_JSON / SOCCERCFG_TACTIC_MAX)	/* プレイヤーの指示書 1 件の作戦表（正規化した JSON）の大きさの上限（バイト）。作戦の表 1 つ分の持ち分（64KB÷8） */
#define SOCCERCFG_WIN_MAX			(99)							/* 勝ちの点数の上限 */
#define SOCCERCFG_TIME_MIN			(30)							/* 試合時間（秒）の範囲 */
#define SOCCERCFG_TIME_MAX			(3600)

/* 調整値（rules の項目。省けば既定。範囲つきで検証し、変えると次の判断・次の試合から効く）。SoccerConfigTune で今の値を引く */
enum {
	SOCCERTUNE_JUDGE_MS = 0,									/* judgeMs：指揮役の判断の間隔（ミリ秒） */
	SOCCERTUNE_ENTER_SEC,										/* enterSec：登場の待ち時間（秒。超えたら整列の位置へ置く） */
	SOCCERTUNE_LINEUP_SEC,										/* lineupSec：再開前の整列の待ち時間（秒） */
	SOCCERTUNE_LEAVE_SEC,										/* leaveSec：退場の待ち時間（秒） */
	SOCCERTUNE_STALL_SEC,										/* stallSec：ボールがまったく動かないまま仕切り直すまでの秒数 */
	SOCCERTUNE_STALEMATE_SEC,									/* stalemateSec：ボールが狭い範囲から出ないまま、膠着とみなす秒数 */
	SOCCERTUNE_STALEMATE_RANGE,									/* stalemateRange：狭い範囲（膠着の起点からの縦横の距離の和） */
	SOCCERTUNE_STALEMATE_RESTART_SEC,							/* stalemateRestartSec：膠着が続いて仕切り直すまでの秒数（膠着とみなしてから） */
	SOCCERTUNE_YIELD_BEATS,										/* yieldBeats：膠着中に押し手を引く拍数（判断の回数。過ぎると引く側と逃がす側が入れ替わる） */
	SOCCERTUNE_RESTART_MAX,										/* restartMax：ゴール無しで仕切り直しが連続したら強制終了する回数 */
	SOCCERTUNE_MATCH_EXTRA_SEC,									/* matchExtraSec：試合全体の上限＝試合時間＋この秒数（超えたら強制終了） */
	SOCCERTUNE_RESET_AFTER_SEC,									/* resetAfterSec：コートに人がいない時、受付に話してリセットできる試合の経過秒数 */
	SOCCERTUNE_HEAR_RANGE,										/* hearRange：受付が発言を聞き取る距離（マス。縦横の大きい方） */
	SOCCERTUNE_HELPER_MODE,										/* helperMode：練習試合で人間が足りない側を味方 NPC で埋めるか（0=埋めない・1=埋める。既定 1） */
	SOCCERTUNE_HELPER_LEAVE_SEC,								/* helperLeaveSec：練習試合で、コートから人間が全員いなくなってから試合を終えるまでの秒数 */
	SOCCERTUNE_BALL_RETURN_SEC,									/* ballReturnSec：ゴールのあと、選手がボールを押して中央へ戻す動きの上限の秒数（超えたら今までのワープで戻す。0=押し戻さずワープ。既定 12） */
	SOCCERTUNE_GREET_JITTER_MS,									/* greetJitterMs：あいさつを選手ごとにずらす最大のミリ秒（0=全員一斉。既定 1500） */
	SOCCERTUNE_KICKOFF_WAIT_MS,									/* kickoffWaitMs：キックオフの「...」の吹き出しを出してから笛を吹くまでの待ち（ミリ秒。0=続けて笛。既定 3000） */
	SOCCERTUNE_WHISTLE_WAIT_MS,									/* whistleWaitMs：キックオフの笛の吹き出しを出してから動き出すまでの待ち（ミリ秒。0=待たない。既定 700） */
	SOCCERTUNE_SCOREBOARD_MODE,									/* scoreboardMode：得点板の書き換え方（0=従来どおり自動で書き換え・1=チームの選手が板まで歩いていって操作する。既定 1） */
	SOCCERTUNE_SCOREBOARD_PUSH_MS,								/* scoreboardPushMs：歩いて書き換える時の「押す」の間隔（ミリ秒。既定 400） */
	SOCCERTUNE_SCOREBOARD_MAX_SEC,								/* scoreboardMaxSec：歩いて書き換える動きの上限の秒数（超えたら従来の自動書き換えに退避。0=最初から自動。既定 30） */
	SOCCERTUNE_STEP_MS,											/* stepMs：選手の 1 歩の間隔（ミリ秒。選手ごとに前の 1 歩から数える。クライアントが 1 マスを歩ききる約 280ms に合わせる。既定 280） */
	SOCCERTUNE_END_RETURN_BALL,									/* endReturnBall：試合が終わったあと、ボールが中央になければ、選手が押して中央へ戻してから退場するか（0=従来どおり退場の始まりでワープ・1=押し戻す。既定 1。上限は ballReturnSec） */
	SOCCERTUNE_SIM_MAX_SEC,										/* simMaxSec：試せるページ（シミュレーション）で進める試合時間の上限の秒数（試合時間がこれより長くても、この秒数で打ち切る。既定 600） */
	SOCCERTUNE_PUSH_REACT_MS,									/* pushReactMs：選手 NPC がボールを押せる状態（ボールの 300ms の制限が切れた・歩きの間隔が来た）になってから、実際に押すまでの反応の遅れ（ミリ秒。選手ごと・押すたびに ±30% ばらける。0=遅れなし。既定 250。調整値の枠 SOCCERCFG_TUNE_MAX の最後の 1 つ） */
	SOCCERTUNE_MAX
};
extern DWORD SoccerConfigTune(int nIndex);																			/* 調整値の今の値（範囲外の番号は 0） */
extern const char *SoccerConfigTuneName(int nIndex);																/* 調整値の項目名（範囲外は NULL） */
extern void SoccerConfigTuneRange(int nIndex, int *pnDef, int *pnMin, int *pnMax);								/* 調整値の既定・最小・最大 */

extern void SoccerConfigSetDefault(PSUBGAME_SOCCERINFO pInfo);														/* 組み込みの既定（コート・ルール。チーム・作戦は空 = 既定） */
extern BOOL SoccerConfigApply(PSUBGAME_SOCCERINFO pInfo, const DungeonGen::JVal &Detail, std::string &strErr);		/* detail を当てる（失敗なら FALSE で pInfo は変えない） */
extern std::string SoccerConfigToJson(const SUBGAME_SOCCERINFO *pInfo);											/* detail の JSON（{...}） */
extern void SoccerConfigRefresh(void);																			/* 実行側へ反映する */

/* 反映後の今の設定（試合を始める時に読む） */
extern int  SoccerConfigGetTeamCount(void);																		/* 設定のチームの数（0 = 設定なし） */
extern SoccerTeam SoccerConfigGetTeam(int nIndex);																/* 設定のチーム（範囲外は既定のチーム） */
extern void SoccerConfigGetRules(int *pnWinScore, DWORD *pdwTimeLimitMs, BOOL *pbNoticeFive, BOOL *pbNoticeOne);	/* 勝ちの点数・試合時間（ミリ秒）・5分/1分の案内 */
extern void SoccerConfigSimMap(BOOL bOn, DWORD dwMapID);														/* 試せるページの間だけ、コートのマップを作り物のマップへ差し替える（bOn=FALSE で元に戻す。SboSvrSoccer.cpp の SoccerSimRun が使う） */
extern void SoccerConfigCommitPending(void);																		/* 保留中のコート・登場場所を今の値にする（試合が始まる時） */
extern BOOL SoccerConfigIsActive(void);																			/* サブゲーム情報のサッカー設定を使っているか */

/* 受付・選手の台詞（detail.texts。コマンド語・返事・説明・あいさつ・コイントスの文。省いた項目は既定文。反映は SoccerConfigRefresh で即時） */
#define SOCCERCFG_TEXT_WORD_MAX		(31)							/* コマンド語の長さの上限（バイト） */
#define SOCCERCFG_TEXT_SENT_MAX		(200)							/* 返事・あいさつなど 1 文の長さの上限（バイト） */
#define SOCCERCFG_TEXT_MARK_MAX		(20)							/* 埋め NPC の目印の長さの上限（バイト。チーム名 40＋A/B/C 1＋目印がキャラ名の欄（64）に入る長さ） */
#define SOCCERCFG_TEXT_LONG_MAX		(600)							/* 説明文の長さの上限（バイト） */
extern int  SoccerConfigTextCount(void);																			/* 台詞の項目の数 */
extern const char *SoccerConfigTextKey(int nIndex);																/* 項目名（範囲外は NULL） */
extern std::string SoccerConfigTextDefault(const char *pszKey);														/* 既定文（知らない項目名は空） */
extern std::string SoccerConfigText(const char *pszKey);															/* 今の文（設定で変えていればそれ、無ければ既定。知らない項目名は空） */
extern int  SoccerConfigTextNum(const char *pszKey);																/* 数の項目（cheerBalloon・sadBalloon・kickoffBalloon・whistleBalloon。吹き出し番号 0〜99）の今の値（0=出さない。数の項目でなければ 0） */
extern std::string SoccerTextFormat(const std::string &strTmpl, const std::map<std::string, std::string> &mapVar);	/* {名前} を mapVar で置き換える（無い名前は空） */
extern std::string SoccerConfigTextF(const char *pszKey, const std::map<std::string, std::string> &mapVar);			/* 今の文を置き換えて返す */

/* プレイヤーの指示書（段階 3-d）：作戦表（SOCCERTACTIC 1 件と同じ形式）＋所有者・名前・公開の旗。
 *   保存と一覧・登録の API は Node（server/node/sbosvr_soccer_sheet.js）が持ち、ここは「検証」と「試合が参照する写し」だけを持つ。
 *   ・SoccerSheetCheck：登録・更新の前に作戦表を検証して、正規化した JSON（id=0・名前と説明は引数のもの）を返す（既存の作戦表と同じ検証）。
 *   ・SoccerSheetLoad ：登録されている指示書の全部を丸ごと入れ替える（Node が、起動した後と、変わるたびに渡す。再起動は要らない）。
 *   ・受付の「<チーム名>指示書<名前>」は、話した人のアカウントで本人の指示書・公開された他人の指示書を引く。試合に入る時は作戦表を写して持つので、
 *     そのあと指示書が直されても消されても、その試合の作戦は変わらない（同じ指示書を両チームが使っても互いに影響しない）。 */
struct SoccerSheet {
	std::string	strID;											/* 指示書の番号（Node が付ける。英数字 32 文字まで） */
	std::string	strOwner;										/* 持ち主のアカウント名（公開しない。話した人との照合だけに使う） */
	std::string	strName;										/* 指示書の名前（= Tactic.strName） */
	bool		bPublic;										/* 公開（他人も使える） */
	SOCCERTACTIC Tactic;										/* 作戦表（nID は 0） */
	SoccerSheet() : bPublic (false) {}
};
extern BOOL SoccerSheetCheck(const char *pszName, const char *pszDesc, const char *pszTacticJson, std::string &strOut);	/* 検証。通れば TRUE で strOut に正規化した作戦表の JSON、だめなら FALSE で strOut に理由 */
extern int  SoccerSheetLoad(const char *pszJson, std::string &strErr);				/* 登録の配列 [{id, owner, name, public, tactic}] を丸ごと入れ替える（読めない 1 件は飛ばす。戻り値＝読めた数・配列として読めないなら -1 で何も変えない） */
extern int  SoccerSheetCount(void);													/* 今の登録の数 */
extern const SoccerSheet *SoccerSheetFindMine(const char *pszName, const char *pszAcc);		/* アカウント pszAcc の持つ、名前が同じ指示書（公開・非公開どちらも。無ければ NULL。次に Load するまで有効） */
extern const SoccerSheet *SoccerSheetFindPublic(const char *pszName, const char *pszAcc);	/* pszAcc 以外の人の、公開された名前が同じ指示書（先に登録されたもの） */
extern BOOL SoccerSheetIsOthersPrivate(const char *pszName, const char *pszAcc);			/* 名前が同じ、他人の非公開の指示書があるか */

/* 指示書スクリプト（段階 3-d の 3。仕様は docs/soccer-script.md。語彙表と変換は SboSvrSoccerScript.cpp、字句・構文は SboSvrScript.cpp）
 *   ・SoccerScriptCompile：スクリプト → 保存する作戦表（SoccerSheetCheck と同じ正規化した JSON。id=0・名前と説明）。変換のあと既存の作戦表の検証（ReadTactic）を必ず通し、
 *     サイズの上限（SOCCERCFG_SHEET_JSON_MAX）を超えたら断る。pszName・pszDesc が空ならスクリプトの「作戦」「説明」の行を使う。だめなら Err に行番号・桁・理由・ヒント
 *   ・SoccerScriptToTacticJson：スクリプト → 作戦表（id・名前・説明もスクリプトのとおり。正規化した JSON。往復テスト用）
 *   ・SoccerScriptFromTacticJson：作戦表（JSON）→ スクリプト（書き出し）。bMeta＝FALSE なら「作戦」「説明」「番号」の行を書かない */
extern BOOL SoccerScriptCompile(const char *pszScript, const char *pszName, const char *pszDesc, std::string &strTactic, std::string &strName, std::string &strDesc, SboScript::Error &Err);
extern BOOL SoccerScriptToTacticJson(const char *pszScript, std::string &strJson, SboScript::Error &Err);
extern BOOL SoccerScriptFromTacticJson(const char *pszTacticJson, BOOL bMeta, std::string &strScript, std::string &strErr);
extern BOOL SoccerTacticNormalizeJson(const char *pszTacticJson, std::string &strOut, std::string &strErr);	/* 作戦表（JSON。id が無ければ 0）を検証して、正規化した JSON にする（往復テストの比べる基準） */
extern std::string SoccerTacticToJson(const SOCCERTACTIC &T);												/* 作戦表 1 つの正規化した JSON */

/* 試せるページ（シミュレーション。docs/soccer.md「試せるページ」。本体は SboSvrSoccer.cpp の SoccerSimRun）
 *   作り物のコート（本物のマップの地形を写した別のマップ）で、2 つの作戦の試合を実時間を使わず最後まで進め、動きの記録を JSON で返す。
 *   本番の試合・選手・ボール・マップには触らない（試合の状態と時計・乱数は取り分けて、終わったら戻す）。
 *   ・SoccerSimRun      ：左右の作戦（基本の作戦の番号か、作戦表）と seed を渡して進める。TRUE で strOut に記録（JSON）、FALSE で strErr に理由
 *   ・SoccerSimRunJson  ：Node（SboWebSoccerSimRun）の入口。{left:{kind,…}, right:{…}, seed?, maxSec?}。kind は base（name か id）・tactic（tactic と name）・script（script と name）。
 *                         スクリプト・作戦表は検証（SoccerScriptCompile・既存の作戦表の検証）を必ず通し、だめなら {ok:false, error, side, line?, col?, reason?, hint?}
 *   ・SoccerSimBaseListJson：基本の作戦の一覧（[{id,name,desc}]。今の作戦の表から） */
struct SoccerSimSide {
	int				nKind;											/* 0=基本の作戦（nTacticID）・1=作戦表（Tactic） */
	int				nTacticID;
	SOCCERTACTIC	Tactic;
	std::string		strLabel;										/* 記録に載せる作戦の名前 */
	SoccerSimSide() : nKind (0), nTacticID (1) {}
};
extern BOOL SoccerSimRun(const SoccerSimSide &SideL, const SoccerSimSide &SideR, DWORD dwSeed, std::string &strOut, std::string &strErr, DWORD dwMaxSec = 0);	/* dwMaxSec が 0 でなければ、simMaxSec とこの秒数の小さいほうで試合時間を打ち切る（ログイン不要の試し場が使う） */
extern std::string SoccerSimRunJson(const char *pszRequest);
extern std::string SoccerSimBaseListJson(void);
extern std::string SoccerTacticsFullJson(void);							/* 今効いている作戦の表の全部（作戦表の JSON の配列。brainScript も入る） */
extern std::string SoccerBrainCheckJson(const char *pszScript);			/* 頭脳スクリプトの検査だけ（保存しない。保存と同じ検査）。{"ok":true,"bytes","limit"} か {"ok":false,"error","line","reason"} */
extern std::string SoccerBrainStatusJson(void);							/* 本番の試合での頭脳の稼働状況（通算の判断数・失敗数・不正な命令数・最後のエラーなど。試せるページの分は数えない） */
extern std::string SoccerBaseScriptJson(int nID, const char *pszName);		/* 基本の作戦（番号か名前）をスクリプトに書き出す。{"ok":true,"id","name","script"} か {"ok":false,"error"}（ログイン不要の試し場の「元のスクリプト」用） */
