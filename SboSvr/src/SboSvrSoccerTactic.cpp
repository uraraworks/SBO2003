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

/* 既定の作戦 id1・id2 の頭脳スクリプト（Lua。docs/soccer-brain-base1.lua・base2.lua から tools/soccer/make-brain-defaults.py で作る） */
#include "SboSvrSoccerBrainDefaults.inl"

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

	/* id1 押し継ぎ型：追い手が押し、受け手が先回りして押し継ぎ、守りの 1 人は自陣でボールの後ろに付いていく（3 人が別々の場所で、ボールの動きに応じて動く）。
	   ボールが自分の隣に来た選手は、動かずにその場で押す。追い手は押し返されたら、ボールの中央の行と反対側の隣へ寄って、中央の行の方へ押し直す */
	T = SOCCERTACTIC ();
	T.nID = 1;
	T.strName = "押し継ぎ型";
	T.strDesc = "【Lua】ボールが隣なら動かず押し、取られたら別の側から押し直す。受け手は先回りで押し継ぎ、守りは自陣でボールの3マス後ろに付く";
	T.aRole.push_back ("chaser");		/* 追い手：ボールを追って押す */
	T.aRole.push_back ("relay");		/* 受け手：ボールの先へ先回りして押し継ぎの相手になる */
	T.aRole.push_back ("keeper");		/* 守り：ボールの 3 マス後ろに付いていく（整列はゴール前） */
	T.mapParam["backX"]	= 3;	T.mapParam["backY"]	= 66;
	T.mapParam["chaserX"]	= 4;	T.mapParam["chaserY"]	= 65;
	T.mapParam["keeperAhead"]	= -3;	T.mapParam["keeperMax"]	= 5;	T.mapParam["keeperOff"]	= 0;	T.mapParam["keeperSlack"]	= 1;	T.mapParam["keeperX"]	= 1;	T.mapParam["keeperY"]	= 65;
	T.mapParam["relayX"]	= 6;	T.mapParam["relayY"]	= 64;
	T.mapParam["retreatAhead"]	= -3;	T.mapParam["retreatOff"]	= 0;	T.mapParam["retreatSlack"]	= 1;	/* 引く側の追い手がボールから下がる位置：ボールの 3 マス後ろ・同じ行（余裕 1 マス以内なら動かない） */
	T.mapParam["toCenterDir"]	= 5;	T.mapParam["toCenterOrder"]	= 1;	/* 隣へ寄って押す時の向き：中央の行の方（ボールの外側の隣から押す。歩く順は横を先） */
	/* 膠着（ボールが狭い範囲から出ない）：引く側の追い手は、待つのでなく実際にボールの 3 マス後ろへ下がる（ボールの前に立ったままだと、相手が押せない）。残りは持ち場へ戻る。入れ替わりの間隔は膠着が続くほど長くなる（SboSvrSoccer.cpp の JudgeTeam） */
	aC[0] = MakeCond (SCOND_STALEMATE, 1);
	T.aRule.push_back (MakeRule ("膠着で押し手を引く", aC, 1, MakeAct (SACT_FOLLOW, "retreat"), MakeAct (SACT_HOLD), MakeAct (SACT_HOLD)));
	/* 膠着：逃がす側の追い手は、ボールを横へ逃がす（横が詰まっていれば前へ押し出す） */
	aC[0] = MakeCond (SCOND_STALEMATE, 2);
	T.aRule.push_back (MakeRule ("膠着で横へ逃がす", aC, 1, MakeAct (SACT_SIDE_PUSH), MakeAct (SACT_HOLD), MakeAct (SACT_HOLD)));
	/* 自分の押しが押し返された追い手は、ボールの外側（中央の行と反対側）の隣へ寄り直して、中央の行の方へ押す。受け手は回り込んで押し直す */
	aC[0] = MakeCond (SCOND_MY_PUSH_FAILED);
	T.aRule.push_back (MakeRule ("押しが失敗したら中央側から", aC, 1, MakeAct (SACT_APPROACH_PUSH, "toCenter"), MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_FOLLOW, "keeper")));
	/* ボールが自分の前の隣にある選手は（追い手でも受け手でも守りでも）、動かずにその場で前へ押す。近い者が割り込める */
	aC[0] = MakeCond (SCOND_BALL_NEAR, 5);
	T.aRule.push_back (MakeRule ("前のボールをその場で押す", aC, 1, MakeAct (SACT_APPROACH_PUSH), MakeAct (SACT_APPROACH_PUSH), MakeAct (SACT_APPROACH_PUSH)));
	/* ボールが追い手の隣（上下・後ろ）にある時は、動かずに押せるなら押し、そうでなければ外側の隣へ寄って、中央の行の方へ押す。受け手・守りは今まで通り */
	aC[0] = MakeCond (SCOND_BALL_NEAR);
	T.aRule.push_back (MakeRule ("隣のボールを中央側へ押す", aC, 1, MakeAct (SACT_APPROACH_PUSH, "toCenter"), MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_FOLLOW, "keeper")));
	/* 敵がボールを押している自陣では、受け手は下がって戻り球を待つ */
	aC[0] = MakeCond (SCOND_PUSHER_ENEMY);
	aC[1] = MakeCond (SCOND_BALL_OWN);
	T.aRule.push_back (MakeRule ("敵が押している自陣", aC, 2, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_WAIT_RETURN, "back"), MakeAct (SACT_FOLLOW, "keeper")));
	/* 敵がボールを押したなら、ボールがどこにあっても（自陣の外でも）追い手は押し返し、受け手も追い手と同じように、ボールの進路の手前（敵ゴールと反対側の隣マス）へ回り込んで逆向きに押し返す。守りは自陣でボールの後ろに付いたまま */
	aC[0] = MakeCond (SCOND_PUSHER_ENEMY);
	T.aRule.push_back (MakeRule ("敵が押している", aC, 1, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_FOLLOW, "keeper")));
	/* 敵陣の壁際で味方が押している間は、受け手が先回りして受け位置へ入る */
	aC[0] = MakeCond (SCOND_BALL_ENEMY);
	aC[1] = MakeCond (SCOND_BALL_WALL, 1);
	aC[2] = MakeCond (SCOND_PUSHER_OWN);
	T.aRule.push_back (MakeRule ("敵陣の壁際で押し継ぎ", aC, 3, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_RECEIVE), MakeAct (SACT_FOLLOW, "keeper")));
	/* 受け手がボールに一番近い時は、受け手が押し、追い手は隣のボールをちょん押し */
	aC[0] = MakeCond (SCOND_NEAREST, 0, "relay");
	aC[1] = MakeCond (SCOND_BALL_ENEMY);
	T.aRule.push_back (MakeRule ("受け手が近い", aC, 2, MakeAct (SACT_TAP), MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_FOLLOW, "keeper")));
	/* それ以外：追い手が追い、受け手はボールの先へ先回りし、守りはボールの後ろに付いていく */
	T.aRule.push_back (MakeRule ("通常", NULL, 0, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_RECEIVE), MakeAct (SACT_FOLLOW, "keeper")));
	/* 動きは頭脳スクリプト（Lua）が決める。上のルール表は、Lua が失敗した判断・整列の持ち場の元・ルール表エディタに読み込んだ時の退避版（Lua と同じ動き） */
	T.strBrain = s_szBrainBase1;
	aTactic.push_back (T);

	/* id2 守り重視型：1 人が追い、残る 2 人はボールの後ろに付いて守る。ボールが壁際なら戻り球を待つ。
	   ボールが自分の隣に来た選手は、動かずにその場で押す（前の隣なら追い手と守り、自陣では追い手）。追い手は押し返されたら、中央の行の方へ押し直す */
	T = SOCCERTACTIC ();
	T.nID = 2;
	T.strName = "守り重視型";
	T.strDesc = "【Lua】ボールが隣なら動かず押し、取られたら別の側から押し直す。守りは自陣でボールの4マス後ろ・1行上、中央の人は2マス後ろ・1行下に付く";
	T.aRole.push_back ("chaser");		/* 追い手 */
	T.aRole.push_back ("keeper");		/* 守り：ボールの 4 マス後ろ・1 行上に付いていく（整列はゴール前） */
	T.aRole.push_back ("mid");		/* 中央：ボールの 2 マス後ろ・1 行下に付いていく */
	T.mapParam["chaserX"]	= 4;	T.mapParam["chaserY"]	= 65;
	T.mapParam["farX"]	= 5;	T.mapParam["farY"]	= 66;	/* 膠着で中央の人が寄る持ち場（自陣の奥） */
	T.mapParam["keeperAhead"]	= -4;	T.mapParam["keeperMax"]	= 4;	T.mapParam["keeperOff"]	= -1;	T.mapParam["keeperSlack"]	= 1;	T.mapParam["keeperX"]	= 1;	T.mapParam["keeperY"]	= 64;
	T.mapParam["midAhead"]	= -2;	T.mapParam["midOff"]	= 1;	T.mapParam["midSlack"]	= 1;	T.mapParam["midX"]	= 4;	T.mapParam["midY"]	= 66;
	T.mapParam["retreatAhead"]	= -3;	T.mapParam["retreatOff"]	= 0;	T.mapParam["retreatSlack"]	= 1;	/* 引く側の追い手がボールから下がる位置：ボールの 3 マス後ろ・同じ行（余裕 1 マス以内なら動かない） */
	T.mapParam["sideX"]	= 3;	T.mapParam["sideY"]	= 64;	/* 膠着で守りが寄る持ち場（ゴール前の脇） */
	T.mapParam["toCenterDir"]	= 5;	T.mapParam["toCenterOrder"]	= 1;	/* 隣へ寄って押す時の向き：中央の行の方（ボールの外側の隣から押す。歩く順は横を先） */
	T.mapParam["waitX"]	= 5;	T.mapParam["waitY"]	= 65;
	/* 膠着（ボールが狭い範囲から出ない）：引く側の追い手は、待つのでなく実際にボールの 3 マス後ろへ下がる。守りはゴール脇（side）へ、中央の人はボールに付いていく。入れ替わりの間隔は膠着が続くほど長くなる */
	aC[0] = MakeCond (SCOND_STALEMATE, 1);
	T.aRule.push_back (MakeRule ("膠着で押し手を引く", aC, 1, MakeAct (SACT_FOLLOW, "retreat"), MakeAct (SACT_STAND, "side"), MakeAct (SACT_FOLLOW, "mid")));
	/* 膠着：逃がす側の追い手は、ボールを横へ逃がす（横が詰まっていれば前へ押し出す）。守りと中央の人は、追い手の通り道（ボールの脇のマス）をあけて、自陣の脇・奥（side・far）へ寄る */
	aC[0] = MakeCond (SCOND_STALEMATE, 2);
	T.aRule.push_back (MakeRule ("膠着で横へ逃がす", aC, 1, MakeAct (SACT_SIDE_PUSH), MakeAct (SACT_STAND, "side"), MakeAct (SACT_STAND, "far")));
	/* 負けていて残りわずかなら、中央の人も押しにいく */
	aC[0] = MakeCond (SCOND_REMAIN_LE, 60);
	aC[1] = MakeCond (SCOND_DIFF_LE, -1);
	T.aRule.push_back (MakeRule ("負けていて残りわずか", aC, 2, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_HOLD), MakeAct (SACT_PUSH_AROUND)));
	/* 壁際を敵が押している間は、追い手は動かず戻り球を待つ（壁で跳ね返ったボールを押す）。2 人はボールに付いていく */
	aC[0] = MakeCond (SCOND_BALL_WALL);
	aC[1] = MakeCond (SCOND_PUSHER_ENEMY);
	T.aRule.push_back (MakeRule ("壁際で戻り球", aC, 2, MakeAct (SACT_WAIT_RETURN, "wait"), MakeAct (SACT_FOLLOW, "keeper"), MakeAct (SACT_FOLLOW, "mid")));
	/* 自分の押しが押し返された追い手は、ボールの外側の隣へ寄り直して、中央の行の方へ押す。2 人はボールに付いていく */
	aC[0] = MakeCond (SCOND_MY_PUSH_FAILED);
	T.aRule.push_back (MakeRule ("押しが失敗したら中央側から", aC, 1, MakeAct (SACT_APPROACH_PUSH, "toCenter"), MakeAct (SACT_FOLLOW, "keeper"), MakeAct (SACT_FOLLOW, "mid")));
	/* ボールが自分の前の隣にある追い手・守りは、動かずにその場で前へ押す。中央の人はボールに付いていく（押す人が増えて行き来するのを避ける） */
	aC[0] = MakeCond (SCOND_BALL_NEAR, 5);
	T.aRule.push_back (MakeRule ("前のボールをその場で押す", aC, 1, MakeAct (SACT_APPROACH_PUSH), MakeAct (SACT_APPROACH_PUSH), MakeAct (SACT_FOLLOW, "mid")));
	/* 自陣で、ボールが追い手の隣にある時は、動かずに押せるなら押す。2 人はボールに付いていく */
	aC[0] = MakeCond (SCOND_BALL_NEAR);
	aC[1] = MakeCond (SCOND_BALL_OWN);
	T.aRule.push_back (MakeRule ("自陣のボールをその場で押す", aC, 2, MakeAct (SACT_APPROACH_PUSH), MakeAct (SACT_FOLLOW, "keeper"), MakeAct (SACT_FOLLOW, "mid")));
	/* ボールが追い手の隣（上下・後ろ）にある時は、動かずに押せるなら押し、そうでなければ外側の隣へ寄って、中央の行の方へ押す。2 人はボールに付いていく */
	aC[0] = MakeCond (SCOND_BALL_NEAR);
	T.aRule.push_back (MakeRule ("隣のボールを中央側へ押す", aC, 1, MakeAct (SACT_APPROACH_PUSH, "toCenter"), MakeAct (SACT_FOLLOW, "keeper"), MakeAct (SACT_FOLLOW, "mid")));
	/* 敵に押されている自陣では、追い手が押し返し、2 人はボールに付いていく */
	aC[0] = MakeCond (SCOND_BALL_OWN);
	aC[1] = MakeCond (SCOND_PUSHER_ENEMY);
	T.aRule.push_back (MakeRule ("敵に押されている自陣", aC, 2, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_FOLLOW, "keeper"), MakeAct (SACT_FOLLOW, "mid")));
	/* 敵がボールを押したなら、自陣の外でも追い手が押し返し、中央の人も回り込んで逆向きに押し返す（守りは自陣に残る） */
	aC[0] = MakeCond (SCOND_PUSHER_ENEMY);
	T.aRule.push_back (MakeRule ("敵に押されている", aC, 1, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_FOLLOW, "keeper"), MakeAct (SACT_PUSH_AROUND)));
	/* ボールが中央にある時は、中央の人が隣のボールをちょん押し */
	aC[0] = MakeCond (SCOND_BALL_CENTER, 1);
	T.aRule.push_back (MakeRule ("中央", aC, 1, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_FOLLOW, "keeper"), MakeAct (SACT_TAP)));
	/* それ以外：追い手が追い、2 人はボールの後ろに付いていく */
	T.aRule.push_back (MakeRule ("通常", NULL, 0, MakeAct (SACT_PUSH_AROUND), MakeAct (SACT_FOLLOW, "keeper"), MakeAct (SACT_FOLLOW, "mid")));
	T.strBrain = s_szBrainBase2;								/* id1 と同じ：動きは Lua、ルール表は退避 */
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
	"nearest", "remainLe", "remainGe", "diffGe", "diffLe", "stalemate",
	"ballAt", "enemyAt", "mateAt", "pushFailed", "ballNear", "myPushFailed"
};
static const char *s_apszActName[SACT_MAX] = {
	"wait", "pushAround", "tap", "receive", "switchPush", "waitReturn", "hold", "cutBack", "sidePush",
	"stand", "pushDir", "waitAt", "follow", "approachPush"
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

/* 持ち場の読み取り（格子位置 <名前>GX・GY があればそれ、無ければ従来の <名前>X・Y） */
namespace {

struct CellSpec {
	bool	bX, bY;												/* X・Y それぞれ params で決まっているか */
	int		nDist;												/* 自陣ゴールラインからの距離（0＝ゴールの列） */
	int		nRow;												/* マップの行（絶対値） */
	CellSpec() : bX (false), bY (false), nDist (0), nRow (0) {}
};

CellSpec CellOf(const SOCCERTACTIC &Tactic, const char *pszName)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();
	std::map<std::string, int>::const_iterator it;
	std::string strName = pszName;
	CellSpec Spec;

	if ((it = Tactic.mapParam.find (strName + "GX")) != Tactic.mapParam.end ()) {
		Spec.bX = true;
		Spec.nDist = it->second - 2;							/* GX2＝ゴールの列・GX3＝ゴール前 1 マス */
	} else if ((it = Tactic.mapParam.find (strName + "X")) != Tactic.mapParam.end ()) {
		Spec.bX = true;
		Spec.nDist = it->second;
	}
	if ((it = Tactic.mapParam.find (strName + "GY")) != Tactic.mapParam.end ()) {
		Spec.bY = true;
		Spec.nRow = (Court.nGoalY1 + Court.nGoalY2) / 2 + it->second - 3;	/* GY3＝ゴール行の中央 */
	} else if ((it = Tactic.mapParam.find (strName + "Y")) != Tactic.mapParam.end ()) {
		Spec.bY = true;
		Spec.nRow = it->second;
	}
	return Spec;
}

/* 距離・行 → コートの中のマス */
void CellToXY(const CellSpec &Spec, int nAttackDir, int nDefDist, int nDefY, int &nX, int &nY)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();
	int nDist = Spec.bX ? Spec.nDist : nDefDist;

	nY = Spec.bY ? Spec.nRow : nDefY;
	nX = (nAttackDir > 0) ? Court.nX1 + nDist : Court.nX2 - nDist;
	nX = (nX < Court.nX1) ? Court.nX1 : ((nX > Court.nX2) ? Court.nX2 : nX);
	nY = (nY < Court.nY1) ? Court.nY1 : ((nY > Court.nY2) ? Court.nY2 : nY);
}

bool EndsWith(const std::string &str, const char *pszTail)
{
	size_t n = strlen (pszTail);

	return (str.size () > n) && (str.compare (str.size () - n, n, pszTail) == 0);
}

} /* namespace */

void SoccerTacticHome(const SOCCERTACTIC &Tactic, const char *pszParam, int nAttackDir, int nDefDist, int nDefY, int &nX, int &nY)
{
	CellToXY (CellOf (Tactic, pszParam), nAttackDir, nDefDist, nDefY, nX, nY);
}

bool SoccerTacticParamLimit(const std::string &strName, int &nMin, int &nMax)
{
	if (EndsWith (strName, "GX")) {
		nMin = 2;
		nMax = 99;
	} else if (EndsWith (strName, "GY")) {
		nMin = 1;
		nMax = 99;
	} else if (EndsWith (strName, "Face") || EndsWith (strName, "Dir")) {
		nMin = 0;
		nMax = 5;
	} else if (EndsWith (strName, "Order")) {
		nMin = 0;											/* 歩く順：0＝従来どおり 1＝横を先に 2＝縦を先に */
		nMax = 2;
	} else {
		return false;
	}
	return true;
}

bool SoccerCondValueOk(int nType, int nValue, std::string &strRange)
{
	if (nType == SCOND_BALL_NEAR) {
		strRange = "0〜6";											/* 0=どの隣でも 1=上 2=下 3=左 4=右 5=前 6=後ろ */
		return (nValue >= 0) && (nValue <= 6);
	}
	if (nType == SCOND_MY_PUSH_FAILED) {
		strRange = "0（省くと 800）か 100〜3000";					/* ミリ秒 */
		return (nValue == 0) || ((nValue >= 100) && (nValue <= 3000));
	}
	return true;
}

bool SoccerTacticCellDefined(const SOCCERTACTIC &Tactic, const char *pszName, bool bBoth)
{
	CellSpec Spec = CellOf (Tactic, pszName);

	return bBoth ? (Spec.bX && Spec.bY) : (Spec.bX || Spec.bY);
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

	/* 指定のマスへ近づく。着いていれば待つ。
	   nOrder 0＝残りの長い方の軸から（毎歩選び直す。従来どおり）・1＝横（x）を先に進み切ってから縦・2＝縦（y）を先に進み切ってから横。
	   先の軸が進めない（ふさがっている）時は、もう片方の軸へ 1 歩ずれる（動けなくなるのを避ける） */
	SOCCERMOVE GoTo(int nTX, int nTY, int nOrder = 0) const {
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
		if (nOrder == 1) {
			return First (nHori, nVert);
		}
		if (nOrder == 2) {
			return First (nVert, nHori);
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

	/* 壁への跳ね返りで、壁ぎわ・隅のボールを自分のマスへ引き出す向き（押す向き。無ければ -1）。
	   押す処理（CharPushByChar）は、押した先が壁だとボールの向きを逆にして、押した人のマスへ 1 マス動かす
	   （「人・ボール・壁」と並んで壁の方へ押すと「ボール・人・壁」になる。ボールは人と同じマスに入る）。
	   bFront=true：ボールの先（攻める向き）が壁（隅）。ボールが上下の壁ぎわの行にあるので、その壁の方へ押して、ボールを 1 つ内側の行へ引く。
	   bFront=false：ボールの手前（攻める向きと反対側）が壁で、手前に立てない。その壁の方へ押して、ボールを攻める向きへ 1 マス引く。
	   どちらも、壁の反対側（内側）の隣のマスが歩ける床でなければ使えない */
	int PullDir(bool bFront) const {
		int nBX = C.nBallX, nBY = C.nBallY, nDir;

		if (!bFront) {
			nDir = (C.nAttackDir > 0) ? 2 : 3;
			if (!C.pField->CanBall (nBX + s_anAddX[nDir], nBY) && C.pField->IsFloor (nBX - s_anAddX[nDir], nBY)) {
				return nDir;
			}
			return -1;
		}
		/* 上下の壁ぎわの行（コートの端の行）だけ。そこは縦にずらせない（ずらす向きの押す側が壁の外）ので、引き出すしかない。
		   端の行でなければ、ふさがっているのは壁ではなく人・物なので、これまでどおり縦からずらす（Sidestep） */
		nDir = (nBY <= SoccerGetCourt ().nY1) ? 0 : ((nBY >= SoccerGetCourt ().nY2) ? 1 : -1);
		if ((nDir >= 0) && !C.pField->CanBall (nBX, nBY + s_anAddY[nDir]) && C.pField->IsFloor (nBX, nBY - s_anAddY[nDir])) {
			return nDir;
		}
		return -1;
	}

	/* 引き出す：ボールの壁と反対側の隣のマスへ行って、壁の方へ押す */
	SOCCERMOVE Pull(int nDir) const {
		int nSX = C.nBallX - s_anAddX[nDir], nSY = C.nBallY - s_anAddY[nDir];

		if ((nPX == nSX) && (nPY == nSY)) {
			return Push ();
		}
		return Approach (nSX, nSY);
	}

	/* 回り込んで押す（段階 1 の動き。ボールの手前＝敵ゴールと反対側のマスへ行って押す。先がふさがっていれば別の行へずらす。
	   壁ぎわ・隅で、先が壁（縦にずらせない）か手前に立てない時は、跳ね返りで引き出す） */
	SOCCERMOVE PushAround(void) const {
		int nD = C.nAttackDir, nBX = C.nBallX, nBY = C.nBallY, nTX = nBX - nD;
		int nHori = (nTX < nPX) ? 2 : 3, nToBall = (nBY < nPY) ? 0 : 1, nVert, nPull;

		/* ボールの先が通れない時は、壁ぎわの行なら引き出し、そうでなければ縦からずらす。手前に立てない時は、手前が壁なら引き出し、そうでなければ縦からずらす（ゴールの口の行など。ずらせなければ待つ） */
		if (!C.pField->CanBall (nBX + nD, nBY)) {
			nPull = PullDir (true);
			return (nPull >= 0) ? Pull (nPull) : Sidestep ();
		}
		if (!C.pField->IsFloor (nTX, nBY)) {
			nPull = PullDir (false);
			return (nPull >= 0) ? Pull (nPull) : Sidestep ();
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

	/* 向きの符号（0=上 1=下 2=ゴール方向 3=自陣側 4=壁側 5=中央側）→ 向き（0=上 1=下 2=左 3=右）。決まらなければ -1。nRefY は壁側・中央側の基準の行 */
	int DirOf(int nCode, int nRefY) const {
		const SOCCERCOURT &Court = SoccerGetCourt ();

		switch (nCode) {
		case 0:		return 0;
		case 1:		return 1;
		case 2:		return (C.nAttackDir > 0) ? 3 : 2;
		case 3:		return (C.nAttackDir > 0) ? 2 : 3;
		case 4:		return (nRefY - Court.nY1 <= Court.nY2 - nRefY) ? 0 : 1;
		case 5:		return (nRefY > nCY) ? 0 : ((nRefY < nCY) ? 1 : -1);
		}
		return -1;
	}

	/* params の整数（無ければ nDef） */
	int Param(const SOCCERACTION &Act, const char *pszSuffix, int nDef) const {
		std::map<std::string, int>::const_iterator it = T.mapParam.find (ActName (Act) + pszSuffix);

		return (it != T.mapParam.end ()) ? it->second : nDef;
	}

	/* 歩く順（<名前>Order。0＝従来どおり・1＝横を先に・2＝縦を先に。それ以外は 0 として扱う） */
	int OrderOf(const SOCCERACTION &Act) const {
		int nOrder = Param (Act, "Order", 0);

		return ((nOrder == 1) || (nOrder == 2)) ? nOrder : 0;
	}

	/* 行動の持ち場の名前（param を省くと役割名） */
	std::string ActName(const SOCCERACTION &Act) const {
		return Act.strParam.empty () ? T.aRole[(size_t)nMe < T.aRole.size () ? nMe : T.aRole.size () - 1] : Act.strParam;
	}

	/* 向きだけ合わせる（もう向いていれば待つ） */
	SOCCERMOVE Face(int nDir) const {
		SOCCERMOVE M = Wait ();

		if ((nDir >= 0) && (C.anDir[nMe] != nDir)) {
			M.nKind = SMOVE_TURN;
			M.nDir = nDir;
		}
		return M;
	}

	/* 指定のマスへ。まっすぐ行く先がふさがって進めない時は、横へ 1 歩ずれる */
	SOCCERMOVE Approach(int nTX, int nTY, int nOrder = 0) const {
		SOCCERMOVE M = GoTo (nTX, nTY, nOrder);

		if ((M.nKind == SMOVE_WAIT) && ((nPX != nTX) || (nPY != nTY))) {
			M = (nPX == nTX) ? First (2, 3) : ((nPY == nTY) ? First (0, 1) : M);
		}
		return M;
	}

	/* 隣のボールを nDir へ押してよいか（自分のゴールの方へは押さない。押す先にボールが入れる） */
	bool CanPushDir(int nDir) const {
		if ((nDir < 0) || (BallDir () != nDir)) {
			return false;
		}
		if ((s_anAddX[nDir] != 0) && (s_anAddX[nDir] * C.nAttackDir < 0)) {
			return false;
		}
		return C.pField->CanBall (C.nBallX + s_anAddX[nDir], C.nBallY + s_anAddY[nDir]);
	}

	/* 立つ：持ち場へ歩き、着いたら向きを合わせて待つ（持ち場が無く Face だけなら、その場で向きだけ合わせる） */
	SOCCERMOVE Stand(const SOCCERACTION &Act) const {
		CellSpec Spec = CellOf (T, ActName (Act).c_str ());
		int nTX = nPX, nTY = nPY, nFace = DirOf (Param (Act, "Face", -1), nPY);

		if (Spec.bX || Spec.bY) {
			CellToXY (Spec, C.nAttackDir, nPX - SoccerGetCourt ().nX1, nPY, nTX, nTY);
			/* 片方の軸だけ決まっている時は、もう片方は今の場所のまま */
			nTX = Spec.bX ? nTX : nPX;
			nTY = Spec.bY ? nTY : nPY;
		}
		if ((nPX == nTX) && (nPY == nTY)) {
			return Face (nFace);
		}
		return Approach (nTX, nTY, OrderOf (Act));
	}

	/* 向きを決めて押す：ボールを nDir へ押せるマス（ボールの反対側）へ回り込んで押す。ゴール方向（または決まらない向き）はふつうの回り込み */
	SOCCERMOVE PushDir(const SOCCERACTION &Act) const {
		int nCode = Param (Act, "Dir", 2), nDir = DirOf (nCode, C.nBallY), nSX, nSY;

		if ((nCode == 2) || (nDir < 0)) {
			return PushAround ();
		}
		if ((s_anAddX[nDir] != 0) && (s_anAddX[nDir] * C.nAttackDir < 0)) {
			return Wait ();										/* 自分のゴールの方へは押さない */
		}
		nSX = C.nBallX - s_anAddX[nDir];
		nSY = C.nBallY - s_anAddY[nDir];
		if (!C.pField->CanBall (C.nBallX + s_anAddX[nDir], C.nBallY + s_anAddY[nDir]) || !C.pField->IsFloor (nSX, nSY)) {
			return Wait ();
		}
		if ((nPX == nSX) && (nPY == nSY)) {
			return Push ();
		}
		return Approach (nSX, nSY, OrderOf (Act));
	}

	/* 先読み待ち：持ち場で待ち、隣にボールが来たら押す。Dir があれば、その向きにボールが来た時だけ押す。待つ間は押す向きへ向きを合わせておく */
	SOCCERMOVE WaitAt(const SOCCERACTION &Act) const {
		CellSpec Spec = CellOf (T, ActName (Act).c_str ());
		int nTX = nPX, nTY = nPY, nCode = Param (Act, "Dir", -1), nPush = DirOf (nCode, C.nBallY), nFace;

		if (Spec.bX || Spec.bY) {
			CellToXY (Spec, C.nAttackDir, nPX - SoccerGetCourt ().nX1, nPY, nTX, nTY);
			nTX = Spec.bX ? nTX : nPX;
			nTY = Spec.bY ? nTY : nPY;
		}
		if ((nPX != nTX) || (nPY != nTY)) {
			return Approach (nTX, nTY, OrderOf (Act));
		}
		if (nCode >= 0) {
			if (CanPushDir (nPush)) {
				return Push ();
			}
			nFace = nPush;
		} else {
			if (CanPushBall (false)) {
				return Push ();
			}
			nFace = DirOf (Param (Act, "Face", -1), nPY);
		}
		return Face (nFace);
	}

	/* 隣へ寄って押す：<名前>Dir（DirOf の符号）の向きへボールを押せる隣のマス（ボールの反対側）へ歩き、着いたら 1 回押す。
	   Dir を省くと、ボールがもう隣にあってゴールの方へ（自陣側へは押さずに）押せるなら、その場で押す（動かずに隣のボールを押す）。隣でなければボールの手前へ歩く。
	   押したあとは次の判断でまた条件を見る（ちょん押しと違い、ボールが再び押せる所へ来れば、もう一度押す。押す間隔は呼び側の stepMs・300ms の制限に従う）。
	   Dir が自陣側・決まらない向き（中央の行の中央側など）・ボールの先がふさがる・立つマスが床でない時は、固まらないよう PushAround（回り込んで押す）にする */
	SOCCERMOVE ApproachPush(const SOCCERACTION &Act) const {
		int nCode = Param (Act, "Dir", -1), nDir, nSX, nSY;
		SOCCERMOVE M;

		if (nCode < 0) {
			if (CanPushBall (false)) {
				return Push ();
			}
			return PushAround ();
		}
		nDir = DirOf (nCode, C.nBallY);
		if ((nDir < 0) || (nCode == 2) || ((s_anAddX[nDir] != 0) && (s_anAddX[nDir] * C.nAttackDir < 0))) {
			return PushAround ();
		}
		nSX = C.nBallX - s_anAddX[nDir];
		nSY = C.nBallY - s_anAddY[nDir];
		if (!C.pField->CanBall (C.nBallX + s_anAddX[nDir], C.nBallY + s_anAddY[nDir]) || !C.pField->IsFloor (nSX, nSY)) {
			return PushAround ();
		}
		if ((nPX == nSX) && (nPY == nSY)) {
			return Push ();
		}
		M = Approach (nSX, nSY, OrderOf (Act));
		return (M.nKind == SMOVE_WAIT) ? PushAround () : M;		/* どちらへも進めない時は待たず、回り込みに任せる */
	}

	/* ボールに付いていく：ボールの <名前>Ahead 列先（攻める向きが正。既定 -2＝2 マス後ろ）・<名前>Off 行ずれ（既定 0）のマスへ歩く。
	   ボールは押さない（押すのは追い手）。床の列の内側（ゴールの列は除く）・コートの中に収め、ボールのマスなら 1 つ後ろへずらす。着いたら攻める向きを向いて待つ。
	   <名前>Max があれば、自陣のゴールの列からその数の列より先へは出ない（守りが自陣に残る）。
	   <名前>Slack があれば、目的のマスからその数のマス（縦横の大きい方）以内にいる間は動かない（ボールが 1 マス行き来しても、付いていく選手が同じ場所を往復しない。既定 0＝ぴったり合わせる）。
	 */
	SOCCERMOVE Follow(const SOCCERACTION &Act) const {
		const SOCCERCOURT &Court = SoccerGetCourt ();
		int nTX = C.nBallX + C.nAttackDir * Param (Act, "Ahead", -2), nTY = C.nBallY + Param (Act, "Off", 0);
		int nMax = Param (Act, "Max", -1), nSlack = Param (Act, "Slack", 0), nDist;

		nTX = (nTX < Court.nX1 + 1) ? Court.nX1 + 1 : ((nTX > Court.nX2 - 1) ? Court.nX2 - 1 : nTX);
		nTY = (nTY < Court.nY1) ? Court.nY1 : ((nTY > Court.nY2) ? Court.nY2 : nTY);
		if (nMax >= 0) {
			nDist = (C.nAttackDir > 0) ? nTX - Court.nX1 : Court.nX2 - nTX;
			if (nDist > nMax) {
				nTX = (C.nAttackDir > 0) ? Court.nX1 + nMax : Court.nX2 - nMax;
			}
		}
		if ((nTX == C.nBallX) && (nTY == C.nBallY)) {
			nTX -= C.nAttackDir;
		}
		if (!C.pField->IsFloor (nTX, nTY)) {
			return Wait ();
		}
		if (((nPX == nTX) && (nPY == nTY)) || ((nSlack > 0) && (abs (nPX - nTX) <= nSlack) && (abs (nPY - nTY) <= nSlack) && ((nPX != C.nBallX) || (nPY != C.nBallY)))) {
			return Face (DirOf (2, nPY));
		}
		return Approach (nTX, nTY, OrderOf (Act));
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
				M = GoTo (nX, nY, OrderOf (Act));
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
			M = GoTo (nX, nY, OrderOf (Act));
			break;
		case SACT_STAND:
			M = Stand (Act);
			break;
		case SACT_PUSH_DIR:
			M = PushDir (Act);
			break;
		case SACT_WAIT_AT:
			M = WaitAt (Act);
			break;
		case SACT_FOLLOW:
			M = Follow (Act);
			break;
		case SACT_APPROACH_PUSH:
			M = ApproachPush (Act);
			break;
		case SACT_CUT_BACK:
			/* ボールの行と反対側の列（中央の行について対称な行）に入る */
			Home (Act, nX, nY);
			nY = 2 * nCY - C.nBallY;
			nY = (nY < SoccerGetCourt ().nY1) ? SoccerGetCourt ().nY1 : ((nY > SoccerGetCourt ().nY2) ? SoccerGetCourt ().nY2 : nY);
			M = GoTo (nX, nY, OrderOf (Act));
			break;
		}
		M.nAct = Act.nType;
		return M;
	}
};

/* 選手ごとに見る条件か（チーム全体では決まらず、その選手の位置・押しで決まる） */
bool IsPlayerCond(int nType)
{
	return (nType == SCOND_BALL_NEAR) || (nType == SCOND_MY_PUSH_FAILED);
}

/* 条件 1 つ。nMe＝いま見ている選手（選手ごとの条件 SCOND_BALL_NEAR・SCOND_MY_PUSH_FAILED だけが使う） */
bool CondMet(const SOCCERTACTIC &T, const SOCCERCOND &Cond, const SOCCERCTX &C, int nNearest, int nMe)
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
	case SCOND_BALL_AT:
	case SCOND_ENEMY_AT:
	case SCOND_MATE_AT:
		/* 格子マス（X・Y の両方が決まっている時だけ）から nValue マス以内（縦横の大きい方）に、ボール・相手・味方がいる */
		{
			CellSpec Spec = CellOf (T, Cond.strParam.c_str ());
			int nCellX, nCellY, nRange = (Cond.nValue > 0) ? Cond.nValue : 0;
			const int *pnX = (Cond.nType == SCOND_ENEMY_AT) ? C.anEnemyX : C.anX, *pnY = (Cond.nType == SCOND_ENEMY_AT) ? C.anEnemyY : C.anY;
			int nCount = (Cond.nType == SCOND_ENEMY_AT) ? C.nEnemyCount : C.nCount;

			if (Spec.bX && Spec.bY) {
				CellToXY (Spec, C.nAttackDir, 0, 0, nCellX, nCellY);
				if (Cond.nType == SCOND_BALL_AT) {
					bMet = (abs (C.nBallX - nCellX) <= nRange) && (abs (C.nBallY - nCellY) <= nRange);
				} else {
					for (i = 0; (i < nCount) && !bMet; i ++) {
						bMet = (abs (pnX[i] - nCellX) <= nRange) && (abs (pnY[i] - nCellY) <= nRange);
					}
				}
			}
		}
		break;
	case SCOND_PUSH_FAILED:
		bMet = (C.nBallStillMs >= ((Cond.nValue > 0) ? Cond.nValue : 3) * 1000);
		break;
	case SCOND_BALL_NEAR:
		/* ボールが自分の上下左右の隣にある。nValue で向きを絞れる（前＝攻める向きの隣・後ろ＝自陣ゴール側の隣） */
		{
			int nDX = C.nBallX - C.anX[nMe], nDY = C.nBallY - C.anY[nMe];

			if (abs (nDX) + abs (nDY) == 1) {
				switch (Cond.nValue) {
				case 1:		bMet = (nDY < 0);					break;
				case 2:		bMet = (nDY > 0);					break;
				case 3:		bMet = (nDX < 0);					break;
				case 4:		bMet = (nDX > 0);					break;
				case 5:		bMet = (nDX == C.nAttackDir);		break;
				case 6:		bMet = (nDX == -C.nAttackDir);		break;
				default:	bMet = true;						break;
				}
			}
		}
		break;
	case SCOND_MY_PUSH_FAILED:
		/* 自分の最後の押しから nValue ミリ秒以内に、ボールが押した先のマスにいない（押し返された・動かなかった）か、敵に押された。
		   そのあとに味方が押していれば、ボールを運んでいるので失敗にしない */
		if (C.bPushRec && (C.anPushAgoMs[nMe] >= 0) && (C.anPushAgoMs[nMe] <= ((Cond.nValue > 0) ? Cond.nValue : 800))) {
			if (C.anPushBy[nMe] == 2) {
				bMet = true;
			} else if (C.anPushBy[nMe] == 0) {
				bMet = (C.nBallX != C.anPushExpX[nMe]) || (C.nBallY != C.anPushExpY[nMe]);
			}
		}
		break;
	}
	return Cond.bNot ? !bMet : bMet;
}

} /* namespace */

int SoccerTacticDecide(const SOCCERTACTIC &Tactic, const SOCCERCTX &Ctx, SOCCERMOVE *aMove)
{
	int i, j, n, nRule = -1, nNearest = -1, nBest = 0x7FFFFFFF, nDist, nRuleCount;
	int anRule[SOCCER_TEAM_MAX];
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
	/* 選手ごとに、条件が全部当てはまる最初のルールを探す。選手ごとの条件（SCOND_BALL_NEAR・SCOND_MY_PUSH_FAILED）が無いルールの並びでは
	   全員が同じルールになる（従来どおり）。戻り値は、採用された中で一番上のルールの番号 */
	for (n = 0; n < Ctx.nCount; n ++) {
		anRule[n] = -1;
		for (i = 0; (i < nRuleCount) && (anRule[n] < 0); i ++) {
			const SOCCERRULE &Rule = Tactic.aRule[i];
			bool bAll = true;

			for (j = 0; j < (int)Rule.aCond.size (); j ++) {
				if (!CondMet (Tactic, Rule.aCond[j], Ctx, nNearest, n)) {
					bAll = false;
					break;
				}
			}
			if (bAll) {
				anRule[n] = i;
			}
		}
		if ((anRule[n] >= 0) && ((nRule < 0) || (anRule[n] < nRule))) {
			nRule = anRule[n];
		}
	}
	if (nRule < 0) {
		return -1;
	}
	for (i = 0; i < Ctx.nCount; i ++) {
		size_t nRole = ((size_t)i < nRoleCount) ? (size_t)i : nRoleCount - 1;
		Mover Mv (Tactic, Ctx, i);

		if (anRule[i] < 0) {
			continue;											/* 当てはまるルールが無い選手は待つ */
		}
		const SOCCERRULE &Rule = Tactic.aRule[anRule[i]];

		if (nRole < Rule.aAct.size ()) {
			aMove[i] = Mv.Make (Rule.aAct[nRole]);
		}
	}
	return nRule;
}
