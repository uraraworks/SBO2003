/* ========================================================================= */
/* ファイル名：	SboSvrSoccerTactic.h										 */
/* 概要：		サッカーの作戦の表と、指揮役の判断（定義ファイル）			 */
/* 作成日：		2026/11/29													 */
/* ========================================================================= */
/*
 * 作戦の表（SoccerTactic）は、役割名のリスト・params（名前→数値）・rules（上から評価）でできている。
 *   ・rules は上から評価し、条件がすべて当てはまった最初のルールを採用する（条件が空なら常に当てはまる）。
 *     1 回の判断で見るルールは最大 SOCCER_RULE_MAX（32）まで。
 *   ・各ルールは「条件の配列」と「役割ごとの行動（aRole と同じ並び）」を持つ。
 *   ・params の名前は「行動の strParam（空なら役割名）」+ "X" / "Y"。
 *     X は自分のゴールラインからの距離（右へ攻めるチームも左へ攻めるチームも同じ数字で、向きは自動で反転）、
 *     Y はマップの行（絶対値）。例：strParam="keeper" なら keeperX・keeperY の位置。
 *   ・格子位置（段階 3-b）：params の「<名前>GX」「<名前>GY」でも持ち場を書ける。
 *     GX は自陣ゴール基準の列（GX2＝ゴールの列・GX3＝ゴール前 1 マス。攻める向きを正として、左右どちらのチームも同じ数字）、
 *     GY はゴール行の中央を Y3 とした行（GY1〜GY5 が既定のコートの上から下。向きは反転しない）。
 *     GX・GY が無ければ従来の「<名前>X」「<名前>Y」（X＝ゴールラインからの距離・Y＝マップの行）を使う。
 *     「<名前>Face」「<名前>Dir」は向きの符号（0=上 1=下 2=ゴール方向 3=自陣側 4=壁側 5=中央側）。
 *   ・作戦の表はゲームデータ（データ API）から読めるようにする予定なので、読み込みは
 *     SoccerTacticLoad（JSON 相当の構造の配列を渡す）、引くのは SoccerTacticGet(id)。組み込みの既定は
 *     SoccerTacticDefaults() が返す 2 種（id1 押し継ぎ型・id2 守り重視型）。
 *
 * 指揮役の判断（SoccerTacticDecide）は、画面・通信・キャラの表にさわらない関数にしてある。
 * 入力（SoccerCtx）にチーム 1 つ分の状況を入れると、各選手の今回の 1 行動（SoccerMove）が返る。
 */

#pragma once

#include <string>
#include <vector>
#include <map>

#define SOCCER_TEAM_MAX		(3)									/* 1 チームの人数 */
#define SOCCER_RULE_MAX		(32)								/* 1 回の判断で見るルールの数の上限 */

/* 条件の種類 */
enum {
	SCOND_BALL_OWN = 0,											/* ボールが自陣側（コート中央の列より自分のゴール寄り） */
	SCOND_BALL_ENEMY,											/* ボールが敵陣側 */
	SCOND_BALL_WALL,											/* ボールが壁際（コートの端から nValue マス以内。既定 0 = 端のマス） */
	SCOND_BALL_CENTER,											/* ボールが中央（中央の列から nValue マス以内。既定 0 = 中央の列だけ） */
	SCOND_PUSHER_OWN,											/* ボールを押しているのは味方 */
	SCOND_PUSHER_ENEMY,											/* ボールを押しているのは敵 */
	SCOND_PUSHER_NONE,											/* ボールを押しているのは誰も */
	SCOND_NEAREST,												/* strRole の選手が、味方の中でボールに一番近い */
	SCOND_REMAIN_LE,											/* 残り時間が nValue 秒以下 */
	SCOND_REMAIN_GE,											/* 残り時間が nValue 秒以上 */
	SCOND_DIFF_GE,												/* 点差（自チーム−相手）が nValue 以上 */
	SCOND_DIFF_LE,												/* 点差（自チーム−相手）が nValue 以下 */
	SCOND_STALEMATE,											/* ボールが狭い範囲から出ない膠着中（nValue 0=どちらも 1=自チームが押し手を引く側 2=自チームが横へ逃がす側） */
	SCOND_BALL_AT,												/* ボールが strParam の格子マスにある（nValue＝そのマスからの許容の距離。縦横の大きい方。既定 0 = そのマスだけ） */
	SCOND_ENEMY_AT,												/* 相手の選手が strParam の格子マスにいる（nValue は同上） */
	SCOND_MATE_AT,												/* 味方の選手が strParam の格子マスにいる（nValue は同上。自分も数える） */
	SCOND_PUSH_FAILED,											/* 直前の押しが失敗：ボールが nValue 秒（既定 3）以上、動いていない */
	SCOND_BALL_NEAR,											/* 【選手ごと】ボールがその選手の隣（上下左右）にある（nValue 0=どの隣でも・1=上・2=下・3=左・4=右・5=前〈攻める向きの隣〉・6=後ろ〈自陣ゴール側の隣〉） */
	SCOND_MY_PUSH_FAILED,										/* 【選手ごと】その選手の最後の押しから nValue ミリ秒（既定 800・範囲 100〜3000）以内に、ボールが押した先へ行かなかった（押し返された・動かなかった・敵に押された） */
	SCOND_MAX
};

/* 行動の種類 */
enum {
	SACT_WAIT = 0,												/* 待つ */
	SACT_PUSH_AROUND,											/* 回り込んで押す（ボールの手前へ回り込み、押したあと前へ進んで追う） */
	SACT_TAP,													/* ちょん押し（自分のマスは動かず、隣のボールを 1 回だけ押して終わる） */
	SACT_RECEIVE,												/* 受け位置へ先回り（味方が押す先のマスの脇へ入って、向きだけ合わせて待つ） */
	SACT_SWITCH_PUSH,											/* 押し替える（ボールが自分の前に届いた瞬間に向きを変えて押す。届くまでは strParam の持ち場で待つ） */
	SACT_WAIT_RETURN,											/* 戻り球を待つ（strParam のマスで待ち、ボールが戻ってきたら押す） */
	SACT_HOLD,													/* 持ち場に残る（strParam の位置へ戻る） */
	SACT_CUT_BACK,												/* 折り返しを切る（ボールの行と反対側の列に入る） */
	SACT_SIDE_PUSH,												/* 横へ逃がす（ボールの縦隣から、中央の行の方へボールを 1 つ押して、押し合いの行から外す） */
	SACT_STAND,													/* 立つ（strParam の格子マスへ歩き、着いたら <名前>Face の向きを合わせて待つ。マスが無く Face だけなら、その場で向きだけ合わせる） */
	SACT_PUSH_DIR,												/* 向きを決めて押す（<名前>Dir の向きへボールを押せるマスへ回り込んで押す） */
	SACT_WAIT_AT,												/* 先読み待ち（strParam の格子マスで待ち、隣にボールが来たら押す。<名前>Dir があればその向きへ押す時だけ） */
	SACT_FOLLOW,												/* ボールに付いていく（ボールの <名前>Ahead 列先（攻める向きが正。既定 -2＝2 マス後ろ）・<名前>Off 行ずれ（既定 0）・<名前>Max 前へ出る上限の列・<名前>Slack 動かない余裕のマスへ歩き、着いたら攻める向きを向いて待つ。ボールは押さない） */
	SACT_APPROACH_PUSH,											/* 隣へ寄って押す（<名前>Dir の向きへ押せる隣のマスへ歩き、着いたら 1 回押す。Dir を省くと、ボールがもう隣ならその場で押し、隣でなければボールの手前〈ゴール方向へ押せる側〉へ歩く。押せない向き・立てない向きは回り込んで押す） */
	SACT_MAX
};

/* 1 回の行動の種類（指揮役が各選手に出す） */
enum {
	SMOVE_WAIT = 0,												/* 待つ */
	SMOVE_TURN,													/* 向きを変える（nDir） */
	SMOVE_STEP,													/* nDir へ 1 歩 */
	SMOVE_PUSH,													/* 隣のボールを押す（向きは押す処理が合わせる） */
	SMOVE_MAX
};

typedef struct _SOCCERCOND {
	int			nType;											/* SCOND_* */
	std::string	strRole;										/* SCOND_NEAREST の役割名 */
	std::string	strParam;										/* 格子マスの params の名前（SCOND_BALL_AT・ENEMY_AT・MATE_AT） */
	int			nValue;											/* 数値（条件による） */
	bool		bNot;											/* true なら、当てはまらない時に満たす */
	_SOCCERCOND() : nType (SCOND_BALL_OWN), nValue (0), bNot (false) {}
} SOCCERCOND;

typedef struct _SOCCERACTION {
	int			nType;											/* SACT_* */
	std::string	strParam;									/* 持ち場の params の名前（空なら役割名） */
	_SOCCERACTION() : nType (SACT_WAIT) {}
} SOCCERACTION;

typedef struct _SOCCERRULE {
	std::string					strName;						/* 管理用の名前（判断には使わない） */
	std::vector<SOCCERCOND>		aCond;							/* 条件（全部満たすと当てはまる。空 = 常に） */
	std::vector<SOCCERACTION>	aAct;							/* 役割ごとの行動（SoccerTactic の aRole と同じ並び。足りない役割は待つ） */
} SOCCERRULE;

typedef struct _SOCCERTACTIC {
	int							nID;							/* 作戦の番号 */
	std::string					strName;						/* 作戦の名前 */
	std::string					strDesc;						/* 説明（管理用。判断には使わない） */
	std::vector<std::string>	aRole;							/* 役割名のリスト（選手 i が aRole[i]。選手が多ければ最後の役割） */
	std::map<std::string, int>	mapParam;						/* 数値（名前→値） */
	std::vector<SOCCERRULE>		aRule;							/* 上から評価 */
	std::string					strBrain;						/* チームの頭脳スクリプト（Lua。SboSvrSoccerBrain.h・docs/soccer-brain.md。空なら使わず、aRule で動く）。あれば 3 人分の命令をこれが決め、aRule は失敗した時の退避に使う。aRole・params は整列の持ち場に使う */
	_SOCCERTACTIC() : nID (0) {}
} SOCCERTACTIC;

/* 作戦の表 */
extern void SoccerTacticDefaults(std::vector<SOCCERTACTIC> &aTactic);			/* 組み込みの既定 2 種（id1 押し継ぎ型・id2 守り重視型）を返す */
extern int  SoccerTacticLoad(const std::vector<SOCCERTACTIC> &aTactic);			/* 表を丸ごと入れ替える（役割の無い作戦・番号が負の作戦は捨てる。戻り値＝読めた数）。読み込み前は既定が入っている */
extern const SOCCERTACTIC *SoccerTacticGet(int nID);							/* 最新の表から引く（無ければ NULL。次に Load するまで有効） */
extern const SOCCERTACTIC *SoccerTacticFirst(void);								/* 表の先頭（空なら NULL。引く番号が表に無い時の代わり） */
extern const SOCCERTACTIC *SoccerTacticFindByName(const char *pszName);			/* 名前（strName）が同じ作戦を引く（表の並びで最初の 1 つ。無ければ NULL。受付の「作戦<名前>」の聞き取り用） */
extern int  SoccerTacticCount(void);											/* 表の作戦の数 */
extern const SOCCERTACTIC *SoccerTacticAt(int nIndex);							/* 表の nIndex 番目（範囲外は NULL） */

/* 部品の名前（データ API・設定の JSON で使う名前。未知の名前は -1 / NULL） */
extern const char *SoccerCondName(int nType);									/* SCOND_* → 名前（範囲外は NULL） */
extern int  SoccerCondFromName(const char *pszName);							/* 名前 → SCOND_*（無ければ -1） */
extern const char *SoccerActName(int nType);									/* SACT_* → 名前 */
extern int  SoccerActFromName(const char *pszName);								/* 名前 → SACT_* */

/* 格子位置・向きの params の検証（名前の末尾が GX・GY・Face・Dir の時の範囲。当てはまる名前なら true で nMin・nMax を返す） */
extern bool SoccerTacticParamLimit(const std::string &strName, int &nMin, int &nMax);
/* 条件の数（value）の範囲の検証（条件ごとに決まっているもの。SCOND_BALL_NEAR は 0〜6・SCOND_MY_PUSH_FAILED は 0 か 100〜3000。範囲の外なら false で、strRange に範囲の説明を返す。ほかの条件は常に true） */
extern bool SoccerCondValueOk(int nType, int nValue, std::string &strRange);
/* 持ち場 strName が決まっているか（bBoth＝X・Y の両方。false なら片方でよい。GX・GY も数える） */
extern bool SoccerTacticCellDefined(const SOCCERTACTIC &Tactic, const char *pszName, bool bBoth);

/* 指揮役の判断 */
class SoccerField
{
public:
	virtual ~SoccerField() {}
	virtual bool IsFloor(int x, int y) const = 0;				/* コートの中で、地形が歩けるマスか（キャラは見ない） */
	virtual bool CanWalk(int x, int y) const = 0;				/* 1 歩進めるか（地形に加えて、イベント・キャラが重なっていない） */
	virtual bool CanBall(int x, int y) const = 0;				/* ボールが入れるか（ボールが通れる地形で、イベント・キャラが重なっていない） */
};

typedef struct _SOCCERCTX {
	int		nAttackDir;											/* 攻める向き（+1=右のゴールへ・-1=左のゴールへ） */
	int		nBallX, nBallY;										/* ボールの位置 */
	int		nPusher;											/* ボールを押している（直近）のは 0=味方 1=敵 -1=誰も */
	int		nRemainSec;											/* 残り時間（秒） */
	int		nDiff;												/* 点差（自チーム−相手） */
	int		nStalemate;											/* 膠着：0=していない 1=自チームが押し手を引く側 2=自チームが横へ逃がす側 */
	int		nCount;												/* 選手の数（SOCCER_TEAM_MAX まで） */
	int		anX[SOCCER_TEAM_MAX];								/* 選手の位置・向き */
	int		anY[SOCCER_TEAM_MAX];
	int		anDir[SOCCER_TEAM_MAX];
	bool	abTapDone[SOCCER_TEAM_MAX];							/* ちょん押しを済ませている（行動が変わるまで押し直さない） */
	int		anPushAgoMs[SOCCER_TEAM_MAX];						/* 選手の最後の押しから何ミリ秒か（押していない・試合の区切りで忘れた時は -1。SCOND_MY_PUSH_FAILED 用） */
	int		anPushExpX[SOCCER_TEAM_MAX];						/* その押しで、ボールが行くはずだったマス（押す前のボールの隣の先） */
	int		anPushExpY[SOCCER_TEAM_MAX];
	int		anPushBy[SOCCER_TEAM_MAX];							/* その押しのあとにボールを押した者：0=いない・1=味方（自分以外）・2=敵 */
	bool	bPushRec;											/* anPushAgoMs・anPushExpX/Y・anPushBy を呼び側が入れている（false なら SCOND_MY_PUSH_FAILED は常に偽） */
	int		nEnemyCount;										/* 相手の選手の数（SOCCER_TEAM_MAX まで） */
	int		anEnemyX[SOCCER_TEAM_MAX];							/* 相手の選手の位置 */
	int		anEnemyY[SOCCER_TEAM_MAX];
	int		nBallStillMs;										/* ボールが動いていない時間（ミリ秒。SCOND_PUSH_FAILED 用） */
	const SoccerField	*pField;
} SOCCERCTX;

typedef struct _SOCCERMOVE {
	int		nKind;												/* SMOVE_* */
	int		nDir;												/* SMOVE_TURN・SMOVE_STEP の向き（0=上 1=下 2=左 3=右） */
	int		nAct;												/* 今回採用した行動（SACT_*） */
} SOCCERMOVE;

/* 採用したルールの番号を返す（当てはまるルールが無ければ -1。その時は全員待つ）。aMove は nCount 個 */
extern int  SoccerTacticDecide(const SOCCERTACTIC &Tactic, const SOCCERCTX &Ctx, SOCCERMOVE *aMove);
/* 持ち場の位置（params の strParam+"X"・"Y"。無ければ nDefX・nDefY の距離・行） */
extern void SoccerTacticHome(const SOCCERTACTIC &Tactic, const char *pszParam, int nAttackDir, int nDefDist, int nDefY, int &nX, int &nY);
