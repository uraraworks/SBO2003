/* ========================================================================= */
/* ファイル名：	SboSvrSoccerTactic.cpp										 */
/* 概要：		サッカーの作戦の表と、指揮役の判断（実装ファイル）			 */
/* 作成日：		2026/11/29													 */
/* ========================================================================= */
/*
 * 判断は経路探索なしの貪欲な 1 手だけ（段階 1 の CCharProcSOCCER と同じ方針）。
 * 1 回の判断で、各選手に「向き変更・1 歩・押す・待つ」のどれか 1 つを返す。
 * キャラの表・通信にはさわらない（コートの状況は SoccerField 越しに見る）ので、
 * 試合の進行（SboSvrSoccer.cpp）から切り離してテストできる。
 */
#include "include.h"
#include "CharProc/CharProcSOCCER.h"
#include "SboSvrSoccerTactic.h"
#include <stdlib.h>
#include <string.h>

/* 向きごとの 1 歩の増分（0=上 1=下 2=左 3=右。サーバー全体の anPosAddTbl と同じ） */
static const int s_anAddX[4] = {0, 0, -1, 1};
static const int s_anAddY[4] = {-1, 1, 0, 0};

/* 作戦の表（SoccerTacticLoad で丸ごと入れ替える。まだ読んでいない時は、最初に引く時に既定を入れる） */
static std::vector<SOCCERTACTIC>	s_aTactic;
static bool							s_bTacticInit = false;

/* ========================================================================= */
/* 作戦の表																	 */
/* ========================================================================= */

static SOCCERACTION MakeAct(int nType, const char *pszParam = "")
{
	SOCCERACTION Act;
	Act.nType = nType;
	Act.strParam = pszParam;
	return Act;
}

static SOCCERCOND MakeCond(int nType, int nValue = 0, const char *pszRole = "", bool bNot = false)
{
	SOCCERCOND Cond;
	Cond.nType = nType;
	Cond.nValue = nValue;
	Cond.strRole = pszRole;
	Cond.bNot = bNot;
	return Cond;
}

static SOCCERRULE MakeRule(const char *pszName, const SOCCERCOND *paCond, int nCond, const SOCCERACTION &Act0, const SOCCERACTION &Act1, const SOCCERACTION &Act2)
{
	SOCCERRULE Rule;
	int i;

	Rule.strName = pszName;
	for (i = 0; i < nCond; i ++) {
		Rule.aCond.push_back (paCond[i]);
	}
	Rule.aAct.push_back (Act0);
	Rule.aAct.push_back (Act1);
	Rule.aAct.push_back (Act2);
	return Rule;
}

void SoccerTacticDefaults(std::vector<SOCCERTACTIC> &aTactic)
{
	SOCCERTACTIC T;
	SOCCERCOND aC[4];

	aTactic.clear ();

	/* id1 押し継ぎ型：追い手と受け手の 2 人で押し継ぎ、守りの 1 人はゴール前に残る */
	T = SOCCERTACTIC ();
	T.nID = 1;
	T.strName = "押し継ぎ型";
	T.aRole.push_back ("chaser");		/* 追い手：ボールを追って押す */
	T.aRole.push_back ("relay");		/* 受け手：押し継ぎの相手 */
	T.aRole.push_back ("keeper");		/* 守り：ゴール前に残る */
	T.mapParam["chaserX"]	= 4;	T.mapParam["chaserY"]	= 65;
	T.mapParam["relayX"]	= 6;	T.mapParam["relayY"]	= 64;
	T.mapParam["backX"]		= 3;	T.mapParam["backY"]		= 66;
	T.mapParam["keeperX"]	= 1;	T.mapParam["keeperY"]	= 65;
	/* 膠着（ボールが狭い範囲から出ない）：片方の追い手は押す手を引いて待ち（拍数は設定の yieldBeats。過ぎると入れ替わる）、もう片方の追い手がボールを横へ逃がす（横が詰まっていれば前へ押し出す） */
	aC[0] = MakeCond (SCOND_STALEMATE, 1);
	T.aRule.push_back (MakeRule ("膠着で押し手を引く", aC, 1, MakeAct (SACT_WAIT), MakeAct (SACT_HOLD), MakeAct (SACT_HOLD)));
	aC[0] = MakeCond (SCOND_STALEMATE, 2);
	T.aRule.push_back (MakeRule ("膠着で横へ逃がす", aC, 1, MakeAct (SACT_SIDE_PUSH), MakeAct (SACT_HOLD), MakeAct (SACT_HOLD)));
	/* 敵がボールを押している自陣では、受け手は下がって戻り球を待つ */
	aC[0] = MakeCond (SCOND_PUSHER_ENEMY);
	aC[1] = MakeCond (SCOND_BALL_OWN);
	T.aRule.push_back (MakeRule ("敵が押している自陣", aC, 2, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_WAIT_RETURN, "back"), MakeAct (SACT_HOLD)));
	/* 敵陣の壁際で味方が押している間は、受け手が先回りして受け位置へ入る */
	aC[0] = MakeCond (SCOND_BALL_ENEMY);
	aC[1] = MakeCond (SCOND_BALL_WALL, 1);
	aC[2] = MakeCond (SCOND_PUSHER_OWN);
	T.aRule.push_back (MakeRule ("敵陣の壁際で押し継ぎ", aC, 3, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_RECEIVE), MakeAct (SACT_HOLD)));
	/* 受け手がボールに一番近い時は、受け手が押し、追い手は隣のボールをちょん押し */
	aC[0] = MakeCond (SCOND_NEAREST, 0, "relay");
	aC[1] = MakeCond (SCOND_BALL_ENEMY);
	T.aRule.push_back (MakeRule ("受け手が近い", aC, 2, MakeAct (SACT_TAP), MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_HOLD)));
	/* それ以外：追い手が追い、受け手は届いたボールを押し替え、守りはゴール前 */
	T.aRule.push_back (MakeRule ("通常", NULL, 0, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_SWITCH_PUSH, "relay"), MakeAct (SACT_HOLD)));
	aTactic.push_back (T);

	/* id2 守り重視型：1 人が追い、2 人はゴール前と中央に残る。ボールが壁際なら戻り球を待つ */
	T = SOCCERTACTIC ();
	T.nID = 2;
	T.strName = "守り重視型";
	T.aRole.push_back ("chaser");		/* 追い手 */
	T.aRole.push_back ("keeper");		/* ゴール前 */
	T.aRole.push_back ("mid");			/* 中央 */
	T.mapParam["chaserX"]	= 4;	T.mapParam["chaserY"]	= 65;
	T.mapParam["keeperX"]	= 1;	T.mapParam["keeperY"]	= 64;
	T.mapParam["midX"]		= 4;	T.mapParam["midY"]		= 66;
	T.mapParam["waitX"]		= 5;	T.mapParam["waitY"]		= 65;
	/* 膠着（ボールが狭い範囲から出ない）：片方の追い手は押す手を引いて待ち（拍数は設定の yieldBeats。過ぎると入れ替わる）、もう片方の追い手がボールを横へ逃がす（横が詰まっていれば前へ押し出す） */
	aC[0] = MakeCond (SCOND_STALEMATE, 1);
	T.aRule.push_back (MakeRule ("膠着で押し手を引く", aC, 1, MakeAct (SACT_WAIT), MakeAct (SACT_HOLD), MakeAct (SACT_HOLD)));
	aC[0] = MakeCond (SCOND_STALEMATE, 2);
	T.aRule.push_back (MakeRule ("膠着で横へ逃がす", aC, 1, MakeAct (SACT_SIDE_PUSH), MakeAct (SACT_HOLD), MakeAct (SACT_HOLD)));
	/* 負けていて残りわずかなら、中央の人も押しにいく */
	aC[0] = MakeCond (SCOND_REMAIN_LE, 60);
	aC[1] = MakeCond (SCOND_DIFF_LE, -1);
	T.aRule.push_back (MakeRule ("負けていて残りわずか", aC, 2, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_HOLD), MakeAct (SACT_PUSH_AROUND)));
	/* 壁際を敵が押している間は、追い手は動かず戻り球を待つ（壁で跳ね返ったボールを押す） */
	aC[0] = MakeCond (SCOND_BALL_WALL);
	aC[1] = MakeCond (SCOND_PUSHER_ENEMY);
	T.aRule.push_back (MakeRule ("壁際で戻り球", aC, 2, MakeAct (SACT_WAIT_RETURN, "wait"), MakeAct (SACT_HOLD), MakeAct (SACT_HOLD)));
	/* 敵に押されている自陣では、中央の人は折り返しを切る */
	aC[0] = MakeCond (SCOND_BALL_OWN);
	aC[1] = MakeCond (SCOND_PUSHER_ENEMY);
	T.aRule.push_back (MakeRule ("敵に押されている自陣", aC, 2, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_HOLD), MakeAct (SACT_CUT_BACK)));
	/* ボールが中央にある時は、中央の人が隣のボールをちょん押し */
	aC[0] = MakeCond (SCOND_BALL_CENTER, 1);
	T.aRule.push_back (MakeRule ("中央", aC, 1, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_HOLD), MakeAct (SACT_TAP)));
	/* それ以外：追い手だけが追う */
	T.aRule.push_back (MakeRule ("通常", NULL, 0, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_HOLD), MakeAct (SACT_HOLD)));
	aTactic.push_back (T);
}

int SoccerTacticLoad(const std::vector<SOCCERTACTIC> &aTactic)
{
	size_t i, j;
	int nLoaded = 0;

	s_aTactic.clear ();
	s_bTacticInit = true;
	for (i = 0; i < aTactic.size (); i ++) {
		SOCCERTACTIC T = aTactic[i];

		if ((T.nID < 0) || T.aRole.empty ()) {
			continue;
		}
		if (T.aRule.size () > (size_t)SOCCER_RULE_MAX) {
			T.aRule.resize (SOCCER_RULE_MAX);
		}
		/* 行動の数を役割の数に合わせる（足りない役割は待つ） */
		for (j = 0; j < T.aRule.size (); j ++) {
			T.aRule[j].aAct.resize (T.aRole.size ());
		}
		/* 同じ番号が重なったら後ろを採用 */
		for (j = 0; j < s_aTactic.size (); j ++) {
			if (s_aTactic[j].nID == T.nID) {
				s_aTactic.erase (s_aTactic.begin () + j);
				nLoaded --;
				break;
			}
		}
		s_aTactic.push_back (T);
		nLoaded ++;
	}
	return nLoaded;
}

const SOCCERTACTIC *SoccerTacticGet(int nID)
{
	size_t i;

	if (!s_bTacticInit) {
		std::vector<SOCCERTACTIC> aDef;
		SoccerTacticDefaults (aDef);
		SoccerTacticLoad (aDef);
	}
	for (i = 0; i < s_aTactic.size (); i ++) {
		if (s_aTactic[i].nID == nID) {
			return &s_aTactic[i];
		}
	}
	return NULL;
}

const SOCCERTACTIC *SoccerTacticFirst(void)
{
	if (!s_bTacticInit) {
		SoccerTacticGet (1);									/* 既定を入れる */
	}
	return s_aTactic.empty () ? NULL : &s_aTactic[0];
}

const SOCCERTACTIC *SoccerTacticFindByName(const char *pszName)
{
	size_t i;

	if (pszName == NULL || pszName[0] == '\0') {
		return NULL;
	}
	SoccerTacticFirst ();										/* 既定を入れる */
	for (i = 0; i < s_aTactic.size (); i ++) {
		if (s_aTactic[i].strName == pszName) {
			return &s_aTactic[i];
		}
	}
	return NULL;
}

int SoccerTacticCount(void)
{
	SoccerTacticFirst ();
	return (int)s_aTactic.size ();
}

const SOCCERTACTIC *SoccerTacticAt(int nIndex)
{
	SoccerTacticFirst ();
	return ((nIndex >= 0) && (nIndex < (int)s_aTactic.size ())) ? &s_aTactic[nIndex] : NULL;
}

/* ========================================================================= */
/* 部品の名前（SCOND_*・SACT_* の並びと同じ）									 */
/* ========================================================================= */

static const char *s_apszCondName[SCOND_MAX] = {
	"ballOwn", "ballEnemy", "ballWall", "ballCenter", "pusherOwn", "pusherEnemy", "pusherNone",
	"nearest", "remainLe", "remainGe", "diffGe", "diffLe", "stalemate"
};
static const char *s_apszActName[SACT_MAX] = {
	"wait", "pushAround", "tap", "receive", "switchPush", "waitReturn", "hold", "cutBack", "sidePush"
};

const char *SoccerCondName(int nType)
{
	return ((nType >= 0) && (nType < SCOND_MAX)) ? s_apszCondName[nType] : NULL;
}

int SoccerCondFromName(const char *pszName)
{
	int i;

	for (i = 0; pszName && (i < SCOND_MAX); i ++) {
		if (strcmp (pszName, s_apszCondName[i]) == 0) {
			return i;
		}
	}
	return -1;
}

const char *SoccerActName(int nType)
{
	return ((nType >= 0) && (nType < SACT_MAX)) ? s_apszActName[nType] : NULL;
}

int SoccerActFromName(const char *pszName)
{
	int i;

	for (i = 0; pszName && (i < SACT_MAX); i ++) {
		if (strcmp (pszName, s_apszActName[i]) == 0) {
			return i;
		}
	}
	return -1;
}

/* ========================================================================= */
/* 持ち場																	 */
/* ========================================================================= */

void SoccerTacticHome(const SOCCERTACTIC &Tactic, const char *pszParam, int nAttackDir, int nDefDist, int nDefY, int &nX, int &nY)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();
	std::map<std::string, int>::const_iterator it;
	std::string strX = std::string (pszParam) + "X", strY = std::string (pszParam) + "Y";
	int nDist = nDefDist;

	nY = nDefY;
	it = Tactic.mapParam.find (strX);
	if (it != Tactic.mapParam.end ()) {
		nDist = it->second;
	}
	it = Tactic.mapParam.find (strY);
	if (it != Tactic.mapParam.end ()) {
		nY = it->second;
	}
	nX = (nAttackDir > 0) ? Court.nX1 + nDist : Court.nX2 - nDist;
	nX = (nX < Court.nX1) ? Court.nX1 : ((nX > Court.nX2) ? Court.nX2 : nX);
	nY = (nY < Court.nY1) ? Court.nY1 : ((nY > Court.nY2) ? Court.nY2 : nY);
}

/* ========================================================================= */
/* 判断																		 */
/* ========================================================================= */

namespace {

/* 選手 1 人分の判断の道具 */
struct Mover {
	const SOCCERTACTIC	&T;
	const SOCCERCTX		&C;
	int					nMe;
	int					nPX, nPY;
	int					nCX, nCY;						/* コートの中央 */
	Mover(const SOCCERTACTIC &t, const SOCCERCTX &c, int n) : T (t), C (c), nMe (n) {
		const SOCCERCOURT &Court = SoccerGetCourt ();
		nPX = c.anX[n];
		nPY = c.anY[n];
		nCX = (Court.nX1 + Court.nX2) / 2;
		nCY = (Court.nY1 + Court.nY2) / 2;
	}

	static SOCCERMOVE Wait(void) { SOCCERMOVE M; M.nKind = SMOVE_WAIT; M.nDir = 0; M.nAct = SACT_WAIT; return M; }
	static SOCCERMOVE Step(int nDir) { SOCCERMOVE M; M.nKind = SMOVE_STEP; M.nDir = nDir; M.nAct = SACT_WAIT; return M; }
	static SOCCERMOVE Push(void) { SOCCERMOVE M; M.nKind = SMOVE_PUSH; M.nDir = 0; M.nAct = SACT_WAIT; return M; }

	/* 向きの候補を順に見て、最初に進めるものへ 1 歩（どれも進めなければ待つ） */
	SOCCERMOVE First(int nDir1, int nDir2 = -1) const {
		int anDir[2] = {nDir1, nDir2}, i;

		for (i = 0; i < 2; i ++) {
			if ((anDir[i] >= 0) && C.pField->CanWalk (nPX + s_anAddX[anDir[i]], nPY + s_anAddY[anDir[i]])) {
				return Step (anDir[i]);
			}
		}
		return Wait ();
	}

	/* 指定のマスへ近づく（長い方の軸から。着いていれば待つ） */
	SOCCERMOVE GoTo(int nTX, int nTY) const {
		int nDX = nTX - nPX, nDY = nTY - nPY;
		int nHori = (nDX < 0) ? 2 : 3, nVert = (nDY < 0) ? 0 : 1;

		if ((nDX == 0) && (nDY == 0)) {
			return Wait ();
		}
		if (nDX == 0) {
			return First (nVert);
		}
		if (nDY == 0) {
			return First (nHori);
		}
		return (abs (nDX) >= abs (nDY)) ? First (nHori, nVert) : First (nVert, nHori);
	}

	/* ボールのある方向（隣の時だけ。隣でなければ -1） */
	int BallDir(void) const {
		int nDX = C.nBallX - nPX, nDY = C.nBallY - nPY;

		if (abs (nDX) + abs (nDY) != 1) {
			return -1;
		}
		return (nDX < 0) ? 2 : ((nDX > 0) ? 3 : ((nDY < 0) ? 0 : 1));
	}

	/* 隣のボールを押してよいか（自分のゴールの方へは押さない。押す先にボールが入れる） */
	bool CanPushBall(bool bForwardOnly) const {
		int nDir = BallDir ();

		if (nDir < 0) {
			return false;
		}
		if ((s_anAddX[nDir] != 0) && (s_anAddX[nDir] * C.nAttackDir < 0)) {
			return false;
		}
		if (bForwardOnly && (s_anAddX[nDir] != C.nAttackDir)) {
			return false;
		}
		return C.pField->CanBall (C.nBallX + s_anAddX[nDir], C.nBallY + s_anAddY[nDir]);
	}

	/* 持ち場（params の名前 + X・Y。名前が空なら役割名） */
	void Home(const SOCCERACTION &Act, int &nX, int &nY) const {
		const std::string &strRole = T.aRole[(size_t)nMe < T.aRole.size () ? nMe : T.aRole.size () - 1];
		SoccerTacticHome (T, Act.strParam.empty () ? strRole.c_str () : Act.strParam.c_str (), C.nAttackDir, 3, nCY, nX, nY);
	}

	/* ボールの先がふさがっている時（向かい合う相手に押し合いになる時など）：縦から押して、ボールを別の行へずらす */
	SOCCERMOVE Sidestep(void) const {
		int nS0 = (C.nBallY > nCY) ? -1 : 1, k, nS, nPushY;		/* まず中央の行へ寄せる向き（中央なら下へ） */

		for (k = 0; k < 2; k ++) {
			nS = (k == 0) ? nS0 : -nS0;
			nPushY = C.nBallY - nS;									/* 押す人が立つ行（ボールを押す向きの反対側） */
			/* ずらした先が壁の行（端の行）になると、そこで動かせなくなるので、端の行にはずらさない */
			if ((C.nBallY + nS <= SoccerGetCourt ().nY1) || (C.nBallY + nS >= SoccerGetCourt ().nY2) ||
				!C.pField->CanBall (C.nBallX, C.nBallY + nS) || !C.pField->IsFloor (C.nBallX, nPushY)) {
				continue;
			}
			if ((nPX == C.nBallX) && (nPY == nPushY)) {
				return Push ();
			}
			return GoTo (C.nBallX, nPushY);
		}
		return Wait ();
	}

	/* 回り込んで押す（段階 1 の動き。ボールの手前＝敵ゴールと反対側のマスへ行って押す。先がふさがっていれば別の行へずらす） */
	SOCCERMOVE PushAround(void) const {
		int nD = C.nAttackDir, nBX = C.nBallX, nBY = C.nBallY, nTX = nBX - nD;
		int nHori = (nTX < nPX) ? 2 : 3, nToBall = (nBY < nPY) ? 0 : 1, nVert;

		/* ボールの先が通れない時は縦からずらす。手前に立てない時は押せないので待つ */
		if (!C.pField->CanBall (nBX + nD, nBY)) {
			return Sidestep ();
		}
		if (!C.pField->IsFloor (nTX, nBY)) {
			return Wait ();
		}
		if ((nPX == nTX) && (nPY == nBY)) {
			return Push ();
		}
		if ((nPX - nBX) * nD >= 0) {
			/* ボールと同じ列か敵ゴール側：同じ行なら中央の行の方へ縦にずれ、そうでなければ手前の列へ横へ戻る */
			if (nPY == nBY) {
				nVert = (nPY > nCY) ? 0 : 1;
				return First (nVert, nVert ^ 1);
			}
			return First (nHori, nToBall ^ 1);
		}
		/* ボールの手前側 */
		if (nPX != nTX) {
			return First (nHori, nToBall);
		}
		return First (nToBall);
	}

	/* 受け位置へ先回り：味方が押す先のマス L（ボールの 1 つ先）の、中央の行と反対側の脇へ入って L の方を向いて待つ */
	SOCCERMOVE Receive(void) const {
		int nLX = C.nBallX + C.nAttackDir, nSide, nRX, nRY, nFace;
		std::map<std::string, int>::const_iterator it = T.mapParam.find ("recvSide");

		nSide = (C.nBallY < nCY) ? -1 : ((C.nBallY > nCY) ? 1 : ((it != T.mapParam.end ()) ? ((it->second < 0) ? -1 : 1) : -1));
		nRX = nLX;
		nRY = C.nBallY + nSide;
		if (!C.pField->IsFloor (nRX, nRY)) {
			return Wait ();
		}
		if ((nPX == nRX) && (nPY == nRY)) {
			nFace = (nSide < 0) ? 1 : 0;
			if (C.anDir[nMe] != nFace) {
				SOCCERMOVE M = Wait ();
				M.nKind = SMOVE_TURN;
				M.nDir = nFace;
				return M;
			}
			return Wait ();
		}
		return GoTo (nRX, nRY);
	}

	/* 行動を 1 手にする */
	SOCCERMOVE Make(const SOCCERACTION &Act) const {
		SOCCERMOVE M = Wait ();
		int nX, nY;

		switch (Act.nType) {
		case SACT_PUSH_AROUND:
			M = PushAround ();
			break;
		case SACT_TAP:
			/* 自分のマスは動かない。隣のボールを 1 回だけ押す（押したあとは行動が変わるまで押し直さない） */
			if (!C.abTapDone[nMe] && CanPushBall (false)) {
				M = Push ();
			}
			break;
		case SACT_RECEIVE:
			M = Receive ();
			break;
		case SACT_SWITCH_PUSH:
		case SACT_WAIT_RETURN:
			/* ボールが前に届いたら押す（押し替えは横からでも、戻り球は前へ押せる時だけ）。届くまでは持ち場で待つ */
			if (CanPushBall (Act.nType == SACT_WAIT_RETURN)) {
				M = Push ();
			} else {
				Home (Act, nX, nY);
				M = GoTo (nX, nY);
			}
			break;
		case SACT_SIDE_PUSH:
			/* 縦から押して、ボールを中央の行の方へずらす（押し合いの行から外す）。ずらせない形なら、ふつうに回り込んで押す
			   （押し手を引いた相手が前をあけているので、そのまま前へ押し出せる） */
			/* ボールが中央の行なら、横へずらさず（ゴールの口は中央の行）そのまま前へ押す */
			M = (C.nBallY == nCY) ? Wait () : Sidestep ();
			if (M.nKind == SMOVE_WAIT) {
				M = PushAround ();
			}
			break;
		case SACT_HOLD:
			Home (Act, nX, nY);
			M = GoTo (nX, nY);
			break;
		case SACT_CUT_BACK:
			/* ボールの行と反対側の列（中央の行について対称な行）に入る */
			Home (Act, nX, nY);
			nY = 2 * nCY - C.nBallY;
			nY = (nY < SoccerGetCourt ().nY1) ? SoccerGetCourt ().nY1 : ((nY > SoccerGetCourt ().nY2) ? SoccerGetCourt ().nY2 : nY);
			M = GoTo (nX, nY);
			break;
		}
		M.nAct = Act.nType;
		return M;
	}
};

/* 条件 1 つ */
bool CondMet(const SOCCERTACTIC &T, const SOCCERCOND &Cond, const SOCCERCTX &C, int nNearest)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();
	int nCX2 = Court.nX1 + Court.nX2, nWall, nCenter, i, nRole;
	bool bMet = false;

	switch (Cond.nType) {
	case SCOND_BALL_OWN:
		bMet = ((C.nBallX * 2 - nCX2) * C.nAttackDir < 0);
		break;
	case SCOND_BALL_ENEMY:
		bMet = ((C.nBallX * 2 - nCX2) * C.nAttackDir > 0);
		break;
	case SCOND_BALL_WALL:
		nWall = C.nBallY - Court.nY1;
		nWall = (Court.nY2 - C.nBallY < nWall) ? Court.nY2 - C.nBallY : nWall;
		nWall = (C.nBallX - Court.nX1 < nWall) ? C.nBallX - Court.nX1 : nWall;
		nWall = (Court.nX2 - C.nBallX < nWall) ? Court.nX2 - C.nBallX : nWall;
		bMet = (nWall <= Cond.nValue);
		break;
	case SCOND_BALL_CENTER:
		nCenter = abs (C.nBallX * 2 - nCX2);
		bMet = (nCenter <= Cond.nValue * 2);
		break;
	case SCOND_PUSHER_OWN:
		bMet = (C.nPusher == 0);
		break;
	case SCOND_PUSHER_ENEMY:
		bMet = (C.nPusher == 1);
		break;
	case SCOND_PUSHER_NONE:
		bMet = (C.nPusher < 0);
		break;
	case SCOND_NEAREST:
		nRole = -1;
		for (i = 0; i < (int)T.aRole.size (); i ++) {
			if (T.aRole[i] == Cond.strRole) {
				nRole = i;
				break;
			}
		}
		bMet = (nRole >= 0) && (nRole == nNearest);
		break;
	case SCOND_REMAIN_LE:
		bMet = (C.nRemainSec <= Cond.nValue);
		break;
	case SCOND_REMAIN_GE:
		bMet = (C.nRemainSec >= Cond.nValue);
		break;
	case SCOND_DIFF_GE:
		bMet = (C.nDiff >= Cond.nValue);
		break;
	case SCOND_DIFF_LE:
		bMet = (C.nDiff <= Cond.nValue);
		break;
	case SCOND_STALEMATE:
		bMet = (Cond.nValue == 1 || Cond.nValue == 2) ? (C.nStalemate == Cond.nValue) : (C.nStalemate != 0);
		break;
	}
	return Cond.bNot ? !bMet : bMet;
}

} /* namespace */

int SoccerTacticDecide(const SOCCERTACTIC &Tactic, const SOCCERCTX &Ctx, SOCCERMOVE *aMove)
{
	int i, j, nRule = -1, nNearest = -1, nBest = 0x7FFFFFFF, nDist, nRuleCount;
	size_t nRoleCount = Tactic.aRole.size ();

	for (i = 0; i < Ctx.nCount; i ++) {
		aMove[i].nKind = SMOVE_WAIT;
		aMove[i].nDir = 0;
		aMove[i].nAct = SACT_WAIT;
		/* ボールに一番近い選手（同じ近さなら番号の若い方） */
		nDist = abs (Ctx.anX[i] - Ctx.nBallX) + abs (Ctx.anY[i] - Ctx.nBallY);
		if (nDist < nBest) {
			nBest = nDist;
			nNearest = i;
		}
	}
	/* 選手の番号を役割の番号にする（選手が役割より多ければ最後の役割） */
	if (nRoleCount == 0) {
		return -1;
	}
	nRuleCount = (int)Tactic.aRule.size ();
	if (nRuleCount > SOCCER_RULE_MAX) {
		nRuleCount = SOCCER_RULE_MAX;
	}
	if (nNearest >= (int)nRoleCount) {
		nNearest = (int)nRoleCount - 1;
	}
	for (i = 0; (i < nRuleCount) && (nRule < 0); i ++) {
		const SOCCERRULE &Rule = Tactic.aRule[i];
		bool bAll = true;

		for (j = 0; j < (int)Rule.aCond.size (); j ++) {
			if (!CondMet (Tactic, Rule.aCond[j], Ctx, nNearest)) {
				bAll = false;
				break;
			}
		}
		if (bAll) {
			nRule = i;
		}
	}
	if (nRule < 0) {
		return -1;
	}
	for (i = 0; i < Ctx.nCount; i ++) {
		const SOCCERRULE &Rule = Tactic.aRule[nRule];
		size_t nRole = ((size_t)i < nRoleCount) ? (size_t)i : nRoleCount - 1;
		Mover Mv (Tactic, Ctx, i);

		if (nRole < Rule.aAct.size ()) {
			aMove[i] = Mv.Make (Rule.aAct[nRole]);
		}
	}
	return nRule;
}
