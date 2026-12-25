/* ========================================================================= */
/* ファイル名：	SboSvrNpcBrainLab.cpp										 */
/* 概要：		NPC の Lua スクリプトの「試験場」（管理者のブラウザから動作を確かめる）	 */
/* 作成日：		2026/12/23													 */
/* ========================================================================= */
/*
 * 仕様は docs/npc-brain.md の「試験場」。管理ページ /npc-script-lab が、Node の /api/admin/npcscript/lab/run 経由でここ（NpcBrainLabRunJson）を呼ぶ。
 *
 * ・本番と同じ NpcBrain（同じ Lua の上限・同じ道具）を、その場で作ったスクリプトで動かす。ゲーム中の本物のキャラ・マップ・乱数・時計には触らない
 *   （g_aCharInfo・g_aMapInfo・genrand・g_dwTime は読まない。観測は試験の盤面から作る）。
 * ・本番の NPC 用の頭脳の表（NpcBrainFor）にも入れない。毎回その場で作って捨てる（状態の持ち越しは無い。同じ入力・同じ seed なら同じ結果）。
 * ・村人の decide は、CCharProcMOVERAND::ProcBrain の決まり（1 歩の間隔 320ms・休みの判定 500ms・壁と範囲・向かい合い・wait・範囲外は開始位置へ）を
 *   簡易に再現して盤面の上を動かす。敵のフックは、盤面から作った観測（手直しできる）で 1 回呼ぶ（pick_move だけは相手が動く連続も試せる）。
 *
 * 動かない（1）・通り抜け可の動かない（14）・止まるかランダム（8）も decide で試せる（npcType）。盤面は村人と同じで、使える命令だけが種別で変わる
 * （step は不正＝退避。effect(n) の結果は命令の列と終わりの効果に出る）。追尾（12）は戦闘 2（13）と同じ敵のフック（pick_magic だけ対象外）。
 *
 * 入力（JSON）：{hook, npcType?（decide＝2 村人（既定）・1・14・8。pick_target・should_giveup・pick_move＝13（既定）・12。pick_target・should_giveup は 23＝検索してついていく2 も（段階 3b。盤面の観測を 1 回渡すだけ）。pick_magic＝13。battle_decide＝11。merc_pick_enemy・merc_giveup・merc_use_item＝100 傭兵＝雇われた NPC［段階 3c。盤面の観測を 1 回渡すだけ。self＝傭兵・start＝雇い主・pc＝敵として見る］）, script, seed?, now?, board:{w,h,walls:[[x,y]…],self:{x,y,dir},start?:{x,y},areaX?,areaY?,pc?:{x,y,dir}},
 *               steps?（decide。1〜200）, mode?（"run"（既定）か "obs"＝その盤面の観測の初期値だけ返す）, obs?（敵のフックの観測の手直し）,
 *               chain?:{n（1〜50）, pcDir（-1〜3。相手が動く向き）}（pick_move だけ）}
 * 出力（JSON）：{ok:true,…} か {ok:false,error,line?,reason?}
 */

#include "include.h"
#include "Glbldata.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string>
#include <vector>
#include <memory>
#include "SboSvrNpcBrain.h"
#include "DungeonGen/MiniJson.h"

using DungeonGen::JVal;

#define LAB_REQ_MAX			(300000)								/* 入力 JSON の長さの上限（バイト） */
#define LAB_BOARD_MAX		(40)									/* 盤面の幅・高さの上限 */
#define LAB_STEPS_MAX		(200)									/* decide の判断の回数の上限 */
#define LAB_CHAIN_MAX		(50)									/* pick_move の連続の回数の上限 */
#define LAB_TICK_MAX		(60000)									/* decide の仮想時計の刻みの上限（無限に wait するスクリプトで止まらなくならないように） */
#define LAB_ENTRY_MAX		(1200)									/* 命令の記録の数の上限 */
#define LAB_NOW_DEFAULT		(100000)								/* 仮想時計の始まり（ミリ秒） */
#define LAB_STEPTIME		(320)									/* CharProcMOVERAND.cpp の MOVERAND_STEPTIME */
#define LAB_RESTTIME		(500)									/* 同 MOVERAND_RESTTIME */
#define LAB_TALKREST		(3000)									/* 同 MOVERAND_TALKREST */
#define LAB_STILLTIME		(500)									/* CharProcNOMOVE.cpp の NOMOVE_BRAINTIME（動かない NPC の判断の間隔） */
#define LAB_STOPRANDTIME	(150)									/* CharProcSTOPRAND.cpp の処理の間隔（止まるかランダムの判断の間隔） */

namespace {

/* ------------------------------------------------------------------------- */
/* JSON の部品																	 */
/* ------------------------------------------------------------------------- */

JVal JNum(double n)
{
	JVal v;
	v.t = JVal::NUM;
	v.n = n;
	return v;
}

JVal JStr(const std::string &s)
{
	JVal v;
	v.t = JVal::STR;
	v.s = s;
	return v;
}

JVal JBool(bool b)
{
	JVal v;
	v.t = JVal::BOOL_;
	v.b = b;
	return v;
}

JVal JArr(void)
{
	JVal v;
	v.t = JVal::ARR;
	return v;
}

JVal JObj(void)
{
	JVal v;
	v.t = JVal::OBJ;
	return v;
}

void Put(JVal &Obj, const char *pszKey, const JVal &v)
{
	Obj.o.push_back (std::make_pair (std::string (pszKey), v));
}

std::string Dump(const JVal &v)
{
	std::string str;

	DungeonGen::WriteJson (v, str);
	return str;
}

std::string ErrJson(const std::string &strMsg, int nLine = 0, const std::string &strReason = "")
{
	JVal o = JObj ();

	Put (o, "ok", JBool (false));
	Put (o, "error", JStr (strMsg));
	if (nLine > 0) {
		Put (o, "line", JNum (nLine));
		Put (o, "reason", JStr (strReason));
	}
	return Dump (o);
}

/* 入力の読み取り（だめなら理由を strErr に入れて false） */
bool RdInt(const JVal &o, const char *pszKey, long long lLo, long long lHi, long long &lOut, std::string &strErr, const char *pszPre)
{
	const JVal *v = o.Get (pszKey);

	if ((v == NULL) || (v->t != JVal::NUM) || (v->n != floor (v->n)) || (v->n < (double)lLo) || (v->n > (double)lHi)) {
		strErr = std::string (pszPre) + pszKey + " は " + std::to_string (lLo) + "〜" + std::to_string (lHi) + " の整数で指定してください";
		return false;
	}
	lOut = (long long)v->n;
	return true;
}

bool RdBool(const JVal &o, const char *pszKey, bool &bOut, std::string &strErr, const char *pszPre)
{
	const JVal *v = o.Get (pszKey);

	if ((v == NULL) || (v->t != JVal::BOOL_)) {
		strErr = std::string (pszPre) + pszKey + " は true か false で指定してください";
		return false;
	}
	bOut = v->b;
	return true;
}

/* 任意の整数（無ければ lDef） */
bool RdIntOpt(const JVal &o, const char *pszKey, long long lLo, long long lHi, long long lDef, long long &lOut, std::string &strErr, const char *pszPre)
{
	if (o.Get (pszKey) == NULL) {
		lOut = lDef;
		return true;
	}
	return RdInt (o, pszKey, lLo, lHi, lOut, strErr, pszPre);
}

const char *DirName(int nDir)
{
	static const char *s_apsz[] = { "上(UP)", "下(DOWN)", "左(LEFT)", "右(RIGHT)" };

	return ((nDir >= 0) && (nDir <= 3)) ? s_apsz[nDir] : "なし";
}

/* ------------------------------------------------------------------------- */
/* 盤面																		 */
/* ------------------------------------------------------------------------- */

const int s_anAddX[4] = { 0, 0, -1, 1 };							/* 上下左右（Glbldata の anPosAddTblX と同じ） */
const int s_anAddY[4] = { -1, 1, 0, 0 };
const int s_anOpposite[4] = { 1, 0, 3, 2 };							/* abyDirectionTbl と同じ */

struct LabBoard {
	int nW, nH;
	std::vector<char> aWall;										/* nW*nH。1=壁 */
	int nSelfX, nSelfY, nSelfDir;
	int nStartX, nStartY;
	int nAreaX, nAreaY;
	bool bPc;
	int nPcX, nPcY, nPcDir;
	LabBoard() : nW (15), nH (11), nSelfX (0), nSelfY (0), nSelfDir (1), nStartX (0), nStartY (0), nAreaX (0), nAreaY (0), bPc (false), nPcX (0), nPcY (0), nPcDir (0) {}
	bool Wall(int x, int y) const { return (x < 0) || (y < 0) || (x >= nW) || (y >= nH) || aWall[x + y * nW]; }
};

bool ReadXYDir(const JVal *v, const char *pszName, int nW, int nH, int &nX, int &nY, int *pnDir, std::string &strErr)
{
	long long lX, lY, lDir = 0;
	std::string strPre = std::string (pszName) + ".";

	if ((v == NULL) || (v->t != JVal::OBJ)) {
		strErr = std::string (pszName) + " が指定されていません";
		return false;
	}
	if (!RdInt (*v, "x", 0, nW - 1, lX, strErr, strPre.c_str ()) || !RdInt (*v, "y", 0, nH - 1, lY, strErr, strPre.c_str ())) {
		return false;
	}
	if (pnDir && !RdIntOpt (*v, "dir", 0, 3, 1, lDir, strErr, strPre.c_str ())) {
		return false;
	}
	nX = (int)lX;
	nY = (int)lY;
	if (pnDir) {
		*pnDir = (int)lDir;
	}
	return true;
}

bool ReadBoard(const JVal *v, LabBoard &B, std::string &strErr)
{
	long long lW, lH, lAX, lAY;
	const JVal *p;
	size_t i;

	if ((v == NULL) || (v->t != JVal::OBJ)) {
		strErr = "board（盤面）が指定されていません";
		return false;
	}
	if (!RdInt (*v, "w", 1, LAB_BOARD_MAX, lW, strErr, "board.") || !RdInt (*v, "h", 1, LAB_BOARD_MAX, lH, strErr, "board.")) {
		return false;
	}
	B.nW = (int)lW;
	B.nH = (int)lH;
	B.aWall.assign ((size_t)(B.nW * B.nH), 0);
	p = v->Get ("walls");
	if (p != NULL) {
		if ((p->t != JVal::ARR) || (p->a.size () > (size_t)(B.nW * B.nH))) {
			strErr = "board.walls は [x,y] の配列で指定してください";
			return false;
		}
		for (i = 0; i < p->a.size (); i ++) {
			const JVal &w = p->a[i];

			if ((w.t != JVal::ARR) || (w.a.size () != 2) || (w.a[0].t != JVal::NUM) || (w.a[1].t != JVal::NUM) ||
				(w.a[0].n != floor (w.a[0].n)) || (w.a[1].n != floor (w.a[1].n)) ||
				(w.a[0].n < 0) || (w.a[0].n >= B.nW) || (w.a[1].n < 0) || (w.a[1].n >= B.nH)) {
				strErr = "board.walls の " + std::to_string ((long long)i + 1) + " 番目が盤面の外か、[x,y] の形ではありません";
				return false;
			}
			B.aWall[(size_t)((int)w.a[0].n + (int)w.a[1].n * B.nW)] = 1;
		}
	}
	if (!ReadXYDir (v->Get ("self"), "board.self", B.nW, B.nH, B.nSelfX, B.nSelfY, &B.nSelfDir, strErr)) {
		return false;
	}
	B.nStartX = B.nSelfX;
	B.nStartY = B.nSelfY;
	if (v->Get ("start") != NULL && !ReadXYDir (v->Get ("start"), "board.start", B.nW, B.nH, B.nStartX, B.nStartY, NULL, strErr)) {
		return false;
	}
	if (!RdIntOpt (*v, "areaX", 0, 255, 0, lAX, strErr, "board.") || !RdIntOpt (*v, "areaY", 0, 255, 0, lAY, strErr, "board.")) {
		return false;
	}
	B.nAreaX = (int)lAX;
	B.nAreaY = (int)lAY;
	p = v->Get ("pc");
	if ((p != NULL) && (p->t == JVal::OBJ)) {
		if (!ReadXYDir (p, "board.pc", B.nW, B.nH, B.nPcX, B.nPcY, &B.nPcDir, strErr)) {
			return false;
		}
		B.bPc = true;
		if ((B.nPcX == B.nSelfX) && (B.nPcY == B.nSelfY)) {
			strErr = "自分と相手（PC）が同じマスにいます";
			return false;
		}
		if (B.Wall (B.nPcX, B.nPcY)) {
			strErr = "相手（PC）が壁の上にいます";
			return false;
		}
	} else if ((p != NULL) && (p->t != JVal::NUL)) {
		strErr = "board.pc は {x,y,dir} か null で指定してください";
		return false;
	}
	if (B.Wall (B.nSelfX, B.nSelfY)) {
		strErr = "自分が壁の上にいます";
		return false;
	}
	return true;
}

/* 決まった並びの乱数（村人の最初の休みをばらけさせるだけ。スクリプトの random() とは別） */
struct LabRand {
	unsigned long dw;
	LabRand(unsigned long dwSeed) : dw ((dwSeed * 2654435761UL + 1UL) & 0xFFFFFFFFUL) { if (dw == 0) { dw = 0x2545F491UL; } }
	unsigned long Next(void)
	{
		dw ^= (dw << 13) & 0xFFFFFFFFUL;
		dw ^= dw >> 17;
		dw ^= (dw << 5) & 0xFFFFFFFFUL;
		return dw;
	}
};

/* 頭脳を作ってスクリプトを読む（だめなら ErrJson を strOut へ） */
std::shared_ptr<NpcBrain> MakeBrain(const std::string &strScript, unsigned long dwSeed, const std::string &strHook, std::string &strOut)
{
	std::shared_ptr<NpcBrain> p = NpcBrain::Create (dwSeed);
	std::string strErr;
	bool bHas;

	p->SetLogInfo ("試験場", true);
	if (!p->Load (strScript, strErr)) {
		int nLine = 0;
		std::string strReason = strErr;
		size_t nPos = strErr.find ("npc:");

		if (nPos != std::string::npos) {
			nLine = atoi (strErr.c_str () + nPos + 4);
			size_t nColon = strErr.find (':', nPos + 4);
			if ((nColon != std::string::npos) && (nLine > 0)) {
				strReason = strErr.substr (nColon + 1);
				while (!strReason.empty () && (strReason[0] == ' ')) {
					strReason.erase (0, 1);
				}
			}
		}
		strOut = ErrJson (strErr, nLine, strReason);
		return std::shared_ptr<NpcBrain>();
	}
	if (strHook == "decide") {
		bHas = p->HasDecide ();
	} else if (strHook == "pick_target") {
		bHas = p->HasPickTarget ();
	} else if (strHook == "should_giveup") {
		bHas = p->HasShouldGiveUp ();
	} else if (strHook == "pick_move") {
		bHas = p->HasPickMove ();
	} else if (strHook == "pick_magic") {
		bHas = p->HasPickMagic ();
	} else if (strHook == "merc_pick_enemy") {
		bHas = p->HasMercPickEnemy ();
	} else if (strHook == "merc_giveup") {
		bHas = p->HasMercGiveUp ();
	} else if (strHook == "merc_use_item") {
		bHas = p->HasMercUseItem ();
	} else if (strHook == "merc_follow") {
		bHas = p->HasMercFollow ();
	} else if (strHook == "merc_approach") {
		bHas = p->HasMercApproach ();
	} else if (strHook == "merc_rejoin") {
		bHas = p->HasMercRejoin ();
	} else {
		bHas = p->HasBattleDecide ();
	}
	if (!bHas) {
		strOut = ErrJson ("このスクリプトには " + strHook + " 関数がありません（本番でも、無いフックは呼ばれず今までの C++ の動きになります）。フックの選びかスクリプトを見直してください");
		return std::shared_ptr<NpcBrain>();
	}
	return p;
}

/* スクリプトの記録（共通） */
JVal StatJson(const NpcBrain &B, int nCalls)
{
	JVal o = JObj (), Log = JArr ();
	const NPCBRAINSTAT &St = B.Stat ();
	size_t i;

	Put (o, "calls", JNum (nCalls));
	Put (o, "errors", JNum (St.nErrors));
	Put (o, "insnMax", JNum (St.nInsnMax));
	Put (o, "memMax", JNum (St.nMemMax));
	Put (o, "disabled", JBool (St.bDisabled));
	Put (o, "lastError", JStr (St.strLastError));
	for (i = 0; i < St.aLog.size (); i ++) {
		Log.a.push_back (JStr (St.aLog[i]));
	}
	Put (o, "log", Log);
	Put (o, "insnLimit", JNum (NPCBRAIN_INSN_MAX));
	Put (o, "memLimit", JNum (NPCBRAIN_MEM_MAX));
	return o;
}

/* ------------------------------------------------------------------------- */
/* 村人 decide：本番の ProcBrain の簡易再現									 */
/* ------------------------------------------------------------------------- */

struct DecideCtx {
	const LabBoard *pB;
	int nX, nY, nDir;
	/* IsMovePos の簡易版：盤面の外・壁・行動範囲・相手（PC）のいるマスには入れない */
	bool Movable(int x, int y) const
	{
		if (pB->Wall (x, y)) {
			return false;
		}
		if (pB->nAreaX && ((abs (pB->nStartX - x) > pB->nAreaX) || (abs (pB->nStartY - y) > pB->nAreaY))) {
			return false;
		}
		if (pB->bPc && (pB->nPcX == x) && (pB->nPcY == y)) {
			return false;
		}
		return true;
	}
};

bool LabCanWalk(void *pCtx, int x, int y)
{
	return ((DecideCtx *)pCtx)->Movable (x, y);
}

/* 記録の 1 件 */
JVal Entry(int nNo, unsigned long dwT, const char *pszCmd, int nDir, int nMs, int nFX, int nFY, int nX, int nY, int nDirAfter, bool bMoved, const std::string &strNote, long long nInsn, size_t nMem, int nEffect = -1)
{
	JVal o = JObj ();

	Put (o, "n", JNum (nNo));
	Put (o, "t", JNum ((double)dwT));
	Put (o, "cmd", JStr (pszCmd));
	Put (o, "dir", JNum (nDir));
	Put (o, "ms", JNum (nMs));
	Put (o, "fx", JNum (nFX));
	Put (o, "fy", JNum (nFY));
	Put (o, "x", JNum (nX));
	Put (o, "y", JNum (nY));
	Put (o, "d", JNum (nDirAfter));
	Put (o, "moved", JBool (bMoved));
	Put (o, "note", JStr (strNote));
	Put (o, "insn", JNum ((double)nInsn));
	Put (o, "mem", JNum ((double)nMem));
	Put (o, "eff", JNum (nEffect));
	return o;
}

/* 種別ごとの decide の決まり：2＝村人（歩く）、1＝動かない（向き直り・待つ・効果）、14＝通り抜け可の動かない（向かい合いは見ない）、8＝止まるかランダム（効果・待つだけ。150ms 間隔） */
std::string RunDecide(NpcBrain &Brain, const LabBoard &B, unsigned long dwSeed, unsigned long dwNow0, int nSteps, int nType)
{
	const bool bVillager = (nType == 2);
	const bool bTalkable = (nType == 2) || (nType == 1);					/* 向かい合うプレイヤーに気づく種別 */
	const int nAllow = bVillager ? NPCALLOW_VILLAGER : (nType == 8) ? NPCALLOW_STOPRAND : NPCALLOW_STILL;
	const unsigned long dwRestTime = (nType == 8) ? LAB_STOPRANDTIME : LAB_RESTTIME;
	int nEffect = 0, nEffects = 0;

	DecideCtx Ctx;
	LabRand Rand (dwSeed);
	JVal Out = JObj (), Ents = JArr (), Trail = JArr (), P;
	unsigned long dwT = dwNow0, dwWaitEnd, dwLastDot = dwNow0 - 10000;
	bool bWait = true, bWalk = false, bOff = false, bTruncated = false, bExit = false;
	int nCalls = 0, nFail = 0, nFallbacks = 0, nTicks = 0, nTalks = 0, nStepsOk = 0, nBlocked = 0;
	long long lInsnSum = 0, lInsnMax = 0;
	size_t nMemMax = 0;
	std::string strStop;
	const unsigned long dwKey = 1;

	Ctx.pB = &B;
	Ctx.nX = B.nSelfX;
	Ctx.nY = B.nSelfY;
	Ctx.nDir = B.nSelfDir;
	if (bVillager) {
		dwWaitEnd = dwNow0 + (unsigned long)(Rand.Next () % 3000);		/* 最初の休み（みんなが同時に歩き出さないよう 0〜3 秒ばらける） */
	} else {
		dwWaitEnd = dwNow0;												/* 動かない NPC・止まるかランダムは最初の休みなしで、すぐ判断を呼ぶ */
		bWait = false;
	}
	P = JArr ();
	P.a.push_back (JNum (Ctx.nX));
	P.a.push_back (JNum (Ctx.nY));
	P.a.push_back (JNum (0));
	Trail.a.push_back (P);

	while ((nCalls < nSteps) && (nTicks < LAB_TICK_MAX)) {
		unsigned long dwNow;
		bool bPc = false, bStill;
		int nPcDir = -1;
		NPCBRAINOBS Obs;
		NPCBRAINCMD Cmd;
		std::string strErr;
		int nFX, nFY;

		nTicks ++;
		dwNow = dwT;
		do {
			if ((unsigned long)(dwNow - dwLastDot) < LAB_STEPTIME) {
				continue;													/* 最後に動いてから 1 マス歩ききる時間がたっていない */
			}
			if (bOff) {
				bExit = true;
				continue;
			}
			nFX = Ctx.nX;
			nFY = Ctx.nY;
			/* 目の前で向かい合っているプレイヤー（CheckTalkPC） */
			if (bTalkable && B.bPc && (B.nPcX + s_anAddX[B.nPcDir] == Ctx.nX) && (B.nPcY + s_anAddY[B.nPcDir] == Ctx.nY)) {
				bPc = true;
				nPcDir = B.nPcDir;
			}
			if (bWait) {
				if ((int)(dwNow - dwWaitEnd) < 0) {
					if (bPc) {
						int nBack = s_anOpposite[nPcDir];
						bool bTurn = (Ctx.nDir != nBack);

						Ctx.nDir = nBack;
						if ((int)(dwNow + LAB_TALKREST - dwWaitEnd) > 0) {
							dwWaitEnd = dwNow + LAB_TALKREST;
						}
						nTalks ++;
						if ((Ents.a.size () < (size_t)LAB_ENTRY_MAX) && (Ents.a.empty () || (Ents.a.back ().Get ("cmd")->s != "talk"))) {		/* 待ち続ける間は最初の 1 件だけ記録する */
							Ents.a.push_back (Entry (0, dwNow - dwNow0, "talk", nBack, 0, nFX, nFY, Ctx.nX, Ctx.nY, Ctx.nDir, false,
								bTurn ? "プレイヤーが目の前にいるので振り向いて待つ（休みを延ばす）" : "プレイヤーが目の前にいる間は待つ（休みを延ばす）", 0, 0));
						}
					}
					continue;
				}
				bWait = false;
			}
			/* 移動範囲の外にいたら開始位置へ戻す（本番と同じ。範囲 255 は見ない） */
			if (bVillager && B.nAreaX && (B.nAreaX != 255) && ((abs (B.nStartX - Ctx.nX) > B.nAreaX) || (abs (B.nStartY - Ctx.nY) > B.nAreaY))) {
				Ctx.nX = B.nStartX;
				Ctx.nY = B.nStartY;
				dwLastDot = dwNow;
				bWalk = false;
				bWait = true;
				dwWaitEnd = dwNow + 1000;
				if (Ents.a.size () < (size_t)LAB_ENTRY_MAX) {
					Ents.a.push_back (Entry (0, dwNow - dwNow0, "home", 0, 0, nFX, nFY, Ctx.nX, Ctx.nY, Ctx.nDir, true, "行動範囲の外だったので開始位置へ戻した", 0, 0));
				}
				P = JArr ();
				P.a.push_back (JNum (Ctx.nX));
				P.a.push_back (JNum (Ctx.nY));
				P.a.push_back (JNum ((double)(dwNow - dwNow0)));
				Trail.a.push_back (P);
				continue;
			}

			memset (&Obs, 0, sizeof (Obs));
			Obs.nX			= Ctx.nX;
			Obs.nY			= Ctx.nY;
			Obs.nDir		= Ctx.nDir;
			Obs.nStartX		= B.nStartX;
			Obs.nStartY		= B.nStartY;
			Obs.nAreaX		= bVillager ? B.nAreaX : 0;
			Obs.nAreaY		= bVillager ? B.nAreaY : 0;
			Obs.bNoArea		= !bVillager;
			Obs.bHasEffect	= !bVillager;
			Obs.nEffect		= nEffect;
			Obs.nEffectMax	= (nType == 8) ? 8 : 0;
			Obs.nMapW		= B.nW;
			Obs.nMapH		= B.nH;
			Obs.dwNow		= dwNow;
			Obs.bPc			= bPc;
			Obs.nPcDir		= bPc ? nPcDir : -1;
			Obs.nRestLeftMs	= 0;
			Obs.nWalkLeft	= bWalk ? 1 : 0;
			Obs.pfnCanWalk	= LabCanWalk;
			Obs.pCtx		= &Ctx;

			nCalls ++;
			if (!Brain.Decide (dwKey, Obs, Cmd, strErr, nAllow)) {
				/* 失敗：本番は今までの C++ の動きへ退避する。試験場はその回を記録して 0.5 秒（止まるかランダムは 0.15 秒）休むだけ（C++ の既定のランダム歩き・ランダムな効果は再現しない） */
				bWalk = false;
				bWait = true;
				dwWaitEnd = dwNow + dwRestTime;
				nFail ++;
				nFallbacks ++;
				if (Ents.a.size () < (size_t)LAB_ENTRY_MAX) {
					Ents.a.push_back (Entry (nCalls, dwNow - dwNow0, "fallback", 0, 0, nFX, nFY, Ctx.nX, Ctx.nY, Ctx.nDir, false, "失敗（本番は今までの動きへ退避）: " + strErr, Brain.m_nInsn, Brain.m_nMemUsed));
				}
				if (nFail >= NPCBRAIN_FAIL_MAX) {
					bOff = true;
					strStop = "続けて " + std::to_string ((long long)NPCBRAIN_FAIL_MAX) + " 回失敗したので、本番ならこの NPC にはスクリプトを使わなくなります（試験を打ち切りました）";
				}
				continue;
			}
			nFail = 0;
			lInsnSum += Brain.m_nInsn;
			lInsnMax = (Brain.m_nInsn > lInsnMax) ? Brain.m_nInsn : lInsnMax;
			nMemMax = (Brain.m_nMemUsed > nMemMax) ? Brain.m_nMemUsed : nMemMax;

			bStill = (B.nAreaX == 255) || (B.nAreaY == 255);
			bWalk = false;
			bool bMoved = false;
			std::string strNote;
			const char *pszCmd = "wait";

			switch (Cmd.nKind) {
			case NPCCMD_STEP:
				pszCmd = "step";
				if (bStill) {
					bWait = true;
					dwWaitEnd = dwNow + LAB_RESTTIME;
					strNote = "行動範囲が 255（動かない）ので歩かない";
					break;
				}
				if (bPc) {
					Ctx.nDir = s_anOpposite[nPcDir];
					bWait = true;
					dwWaitEnd = dwNow + LAB_TALKREST;
					strNote = "プレイヤーと向かい合っているので歩き去らず、振り向いて 3 秒待つ";
					break;
				}
				Ctx.nDir = Cmd.nDir;
				{
					int nNX = Ctx.nX + s_anAddX[Ctx.nDir], nNY = Ctx.nY + s_anAddY[Ctx.nDir];

					if (Ctx.Movable (nNX, nNY)) {
						Ctx.nX = nNX;
						Ctx.nY = nNY;
						dwLastDot = dwNow;
						bWalk = true;
						bMoved = true;
						nStepsOk ++;
					} else {
						bWait = true;
						dwWaitEnd = dwNow + LAB_RESTTIME;
						nBlocked ++;
						strNote = (B.Wall (nNX, nNY)) ? "壁（か盤面の外）で進めなかった（向きだけ変わり 0.5 秒休む）" :
							((B.bPc && (B.nPcX == nNX) && (B.nPcY == nNY)) ? "相手（プレイヤー）がいて進めなかった（0.5 秒休む）" : "行動範囲の外で進めなかった（0.5 秒休む）");
					}
				}
				break;
			case NPCCMD_FACE:
				pszCmd = "face";
				Ctx.nDir = Cmd.nDir;
				break;
			case NPCCMD_EFFECT:
				pszCmd = "effect";
				nEffect = Cmd.nEffect;
				nEffects ++;
				strNote = "効果を " + std::to_string ((long long)nEffect) + " にした（byEfect = " + std::to_string ((long long)(nEffect | 0x80)) + "）";
				break;
			default:
				if (Cmd.nWaitMs > 0) {
					bWait = true;
					dwWaitEnd = dwNow + (unsigned long)Cmd.nWaitMs;
				}
				break;
			}
			if (Ents.a.size () < (size_t)LAB_ENTRY_MAX) {
				Ents.a.push_back (Entry (nCalls, dwNow - dwNow0, pszCmd, Cmd.nDir, Cmd.nWaitMs, nFX, nFY, Ctx.nX, Ctx.nY, Ctx.nDir, bMoved, strNote, Brain.m_nInsn, Brain.m_nMemUsed, (Cmd.nKind == NPCCMD_EFFECT) ? Cmd.nEffect : -1));
			} else {
				bTruncated = true;
			}
			if (bMoved) {
				P = JArr ();
				P.a.push_back (JNum (Ctx.nX));
				P.a.push_back (JNum (Ctx.nY));
				P.a.push_back (JNum ((double)(dwNow - dwNow0)));
				Trail.a.push_back (P);
			}
		} while (0);
		if (bExit) {
			break;
		}
		dwT = dwNow + (bWalk ? LAB_STEPTIME : (bVillager ? LAB_RESTTIME : ((nType == 8) ? LAB_STOPRANDTIME : LAB_STILLTIME)));			/* 次の判定の時刻（歩いている間は 1 歩の間隔、休んでいる間は休みの間隔。動かない NPC は 0.5 秒、止まるかランダムは 0.15 秒） */
	}
	if (strStop.empty () && (nCalls < nSteps) && (nTicks >= LAB_TICK_MAX)) {
		strStop = "仮想時計の刻みの上限に達したので打ち切りました（wait が長すぎませんか）";
	}

	Put (Out, "ok", JBool (true));
	Put (Out, "hook", JStr ("decide"));
	Put (Out, "npcType", JNum (nType));
	Put (Out, "steps", Ents);
	Put (Out, "trail", Trail);
	Put (Out, "truncated", JBool (bTruncated));
	Put (Out, "stop", JStr (strStop));
	{
		JVal Sum = JObj ();
		int nOkCalls = nCalls - nFallbacks;

		Put (Sum, "calls", JNum (nCalls));
		Put (Sum, "okCalls", JNum (nOkCalls));
		Put (Sum, "fallbacks", JNum (nFallbacks));
		Put (Sum, "moves", JNum (nStepsOk));
		Put (Sum, "blocked", JNum (nBlocked));
		Put (Sum, "talks", JNum (nTalks));
		Put (Sum, "insnAvg", JNum (nOkCalls > 0 ? (double)lInsnSum / nOkCalls : 0));
		Put (Sum, "insnMax", JNum ((double)lInsnMax));
		Put (Sum, "memMax", JNum ((double)nMemMax));
		Put (Sum, "endT", JNum ((double)(dwT - dwNow0)));
		Put (Sum, "endX", JNum (Ctx.nX));
		Put (Sum, "endY", JNum (Ctx.nY));
		Put (Sum, "endDir", JNum (Ctx.nDir));
		Put (Sum, "effects", JNum (nEffects));
		Put (Sum, "endEffect", JNum (nEffect));
		Put (Out, "summary", Sum);
	}
	Put (Out, "stats", StatJson (Brain, nCalls));
	return Dump (Out);
}

/* ------------------------------------------------------------------------- */
/* 敵のフック：盤面から観測の初期値を作る・手直しを重ねる・1 回呼ぶ			 */
/* ------------------------------------------------------------------------- */

const unsigned long LAB_TARGET_ID = 1;							/* 盤面の相手（プレイヤー）のテーブル番号 */

/* 盤面の「相手に近づけるか」：本番の CanStep の簡易版（盤面の外・壁・相手のいるマスは不可） */
bool BoardCanStep(const LabBoard &B, int x, int y)
{
	if (B.Wall (x, y)) {
		return false;
	}
	if (B.bPc && (B.nPcX == x) && (B.nPcY == y)) {
		return false;
	}
	return true;
}

/* path_dir() の元：盤面を幅優先でさがし、相手のとなり（空いているマス）への最初の 1 歩（無ければ -1）。本番は自分と行き先を囲む範囲だけをさがす（簡易版） */
int BoardPathDir(const LabBoard &B, int nX, int nY)
{
	std::vector<int> aPrev ((size_t)(B.nW * B.nH), -2), aFirst ((size_t)(B.nW * B.nH), -1), aQ;
	size_t nHead = 0;
	int i;

	if (!B.bPc) {
		return -1;
	}
	for (i = 0; i < 4; i ++) {
		if ((B.nPcX + s_anAddX[i] == nX) && (B.nPcY + s_anAddY[i] == nY)) {
			return -1;													/* もうとなり */
		}
	}
	aQ.push_back (nX + nY * B.nW);
	aPrev[(size_t)(nX + nY * B.nW)] = -1;
	while (nHead < aQ.size ()) {
		int nCur = aQ[nHead ++], cx = nCur % B.nW, cy = nCur / B.nW;

		for (i = 0; i < 4; i ++) {
			int nx = cx + s_anAddX[i], ny = cy + s_anAddY[i], nn;

			if (!BoardCanStep (B, nx, ny)) {
				continue;
			}
			nn = nx + ny * B.nW;
			if (aPrev[(size_t)nn] != -2) {
				continue;
			}
			aPrev[(size_t)nn] = nCur;
			aFirst[(size_t)nn] = (nCur == nX + nY * B.nW) ? i : aFirst[(size_t)nCur];
			for (int j = 0; j < 4; j ++) {
				if ((B.nPcX + s_anAddX[j] == nx) && (B.nPcY + s_anAddY[j] == ny)) {
					return aFirst[(size_t)nn];
				}
			}
			aQ.push_back (nn);
		}
	}
	return -1;
}

struct PathCtx {
	const LabBoard *pB;
	int nX, nY;
};

int LabPathDir(void *pCtx)
{
	PathCtx *p = (PathCtx *)pCtx;

	return BoardPathDir (*p->pB, p->nX, p->nY);
}

int LabCanStep(void *pCtx, int x, int y)
{
	PathCtx *p = (PathCtx *)pCtx;

	return BoardCanStep (*p->pB, x, y) ? 1 : 0;
}

JVal BoolArr4(const bool *pb)
{
	JVal a = JArr ();

	for (int i = 0; i < 4; i ++) {
		a.a.push_back (JBool (pb[i]));
	}
	return a;
}

/* 盤面から作る観測の初期値（JSON）。dwNow は仮想時計 */
JVal DefaultObs(const std::string &strHook, const LabBoard &B, unsigned long dwNow, bool bDetour = false)
{
	JVal o = JObj ();
	int nDX = B.bPc ? B.nPcX - B.nSelfX : 0, nDY = B.bPc ? B.nPcY - B.nSelfY : 0, nDist = abs (nDX) + abs (nDY);

	if (strHook == "pick_target") {
		JVal Cands = JArr ();

		Put (o, "x", JNum (B.nSelfX));
		Put (o, "y", JNum (B.nSelfY));
		Put (o, "dir", JNum (B.nSelfDir));
		Put (o, "startX", JNum (B.nStartX));
		Put (o, "startY", JNum (B.nStartY));
		Put (o, "searchCx", JNum (8));
		Put (o, "searchCy", JNum (6));
		Put (o, "hp", JNum (100));
		Put (o, "hpMax", JNum (100));
		Put (o, "mapW", JNum (B.nW));
		Put (o, "mapH", JNum (B.nH));
		Put (o, "now", JNum ((double)dwNow));
		if (B.bPc) {
			JVal C = JObj ();

			Put (C, "id", JNum ((double)LAB_TARGET_ID));
			Put (C, "x", JNum (B.nPcX));
			Put (C, "y", JNum (B.nPcY));
			Put (C, "dist", JNum (nDist));
			Put (C, "hp", JNum (100));
			Put (C, "hpMax", JNum (100));
			Put (C, "current", JBool (false));
			Put (C, "merc", JBool (false));
			Cands.a.push_back (C);
		}
		Put (o, "candidates", Cands);
	} else if (strHook == "should_giveup") {
		Put (o, "reason", JStr ("none"));
		Put (o, "lostMs", JNum (0));
		Put (o, "stuckMs", JNum (0));
		Put (o, "distX", JNum (nDX));
		Put (o, "distY", JNum (nDY));
		Put (o, "homeDistX", JNum (B.nSelfX - B.nStartX));
		Put (o, "homeDistY", JNum (B.nSelfY - B.nStartY));
		Put (o, "areaX", JNum (B.nAreaX));
		Put (o, "areaY", JNum (B.nAreaY));
		Put (o, "searchCx", JNum (8));
		Put (o, "searchCy", JNum (6));
		Put (o, "targetId", JNum ((double)LAB_TARGET_ID));
		Put (o, "hpPct", JNum (100));
		Put (o, "targetHpPct", JNum (100));
		Put (o, "now", JNum ((double)dwNow));
	} else if (strHook == "pick_move") {
		bool abCan[4];
		int nMain = -1, nSub = -1, i;

		for (i = 0; i < 4; i ++) {
			abCan[i] = BoardCanStep (B, B.nSelfX + s_anAddX[i], B.nSelfY + s_anAddY[i]);
		}
		if ((nDX != 0) || (nDY != 0)) {
			if (abs (nDX) >= abs (nDY)) {
				nMain = (nDX < 0) ? 2 : 3;
				if (nDY) {
					nSub = (nDY < 0) ? 0 : 1;
				}
			} else {
				nMain = (nDY < 0) ? 0 : 1;
				if (nDX) {
					nSub = (nDX < 0) ? 2 : 3;
				}
			}
		}
		Put (o, "x", JNum (B.nSelfX));
		Put (o, "y", JNum (B.nSelfY));
		Put (o, "dir", JNum (B.nSelfDir));
		Put (o, "dx", JNum (nDX));
		Put (o, "dy", JNum (nDY));
		Put (o, "mainDir", JNum (nMain));
		Put (o, "subDir", JNum (nSub));
		Put (o, "canStep", BoolArr4 (abCan));
		Put (o, "detour", JBool (bDetour));
		Put (o, "targetId", JNum ((double)LAB_TARGET_ID));
		Put (o, "now", JNum ((double)dwNow));
	} else if (strHook == "pick_magic") {
		JVal Slots = JArr ();
		/* 試験用の枠：0=回復（要る）・1=画面内の攻撃（届く）・2=前方の攻撃（届かない）。ほかは空 */
		static const int s_anId[3] = { 1, 2, 3 };
		static const bool s_abHeal[3] = { true, false, false };
		static const bool s_abNeed[3] = { true, false, false };
		static const bool s_abReach[3] = { false, true, false };

		for (int i = 0; i < NPCMAGIC_SLOTS; i ++) {
			JVal S = JObj ();
			bool bUse = (i < 3);

			Put (S, "slot", JNum (i));
			Put (S, "id", JNum (bUse ? s_anId[i] : 0));
			Put (S, "heal", JBool (bUse && s_abHeal[i]));
			Put (S, "needHeal", JBool (bUse && s_abNeed[i]));
			Put (S, "reach", JBool (bUse && s_abReach[i]));
			Slots.a.push_back (S);
		}
		Put (o, "slots", Slots);
		Put (o, "range", JBool (false));
		Put (o, "hpPct", JNum (60));
		Put (o, "manaPct", JNum (100));
		Put (o, "targetHpPct", JNum (100));
		Put (o, "targetId", JNum ((double)LAB_TARGET_ID));
		Put (o, "distance", JNum (nDist));
		Put (o, "allyHpMinPct", JNum (-1));
		Put (o, "defaultSlot", JNum (-1));
		Put (o, "now", JNum ((double)dwNow));
	} else if (strHook == "merc_pick_enemy") {
		/* 傭兵（self）が雇い主（start の位置）のそばで、盤面の相手（pc）を敵の候補に見る */
		JVal Cands = JArr ();
		int nOwnerDist = B.bPc ? abs (B.nPcX - B.nStartX) + abs (B.nPcY - B.nStartY) : 0;

		Put (o, "x", JNum (B.nSelfX));
		Put (o, "y", JNum (B.nSelfY));
		Put (o, "dir", JNum (B.nSelfDir));
		Put (o, "ownerX", JNum (B.nStartX));
		Put (o, "ownerY", JNum (B.nStartY));
		Put (o, "hpPct", JNum (100));
		Put (o, "ownerHpPct", JNum (100));
		Put (o, "mapW", JNum (B.nW));
		Put (o, "mapH", JNum (B.nH));
		Put (o, "defaultId", JNum (B.bPc ? (double)LAB_TARGET_ID : -1.0));
		Put (o, "now", JNum ((double)dwNow));
		if (B.bPc) {
			JVal C = JObj ();

			Put (C, "id", JNum ((double)LAB_TARGET_ID));
			Put (C, "x", JNum (B.nPcX));
			Put (C, "y", JNum (B.nPcY));
			Put (C, "dist", JNum (nDist));
			Put (C, "distOwner", JNum (nOwnerDist));
			Put (C, "hp", JNum (100));
			Put (C, "hpMax", JNum (100));
			Put (C, "targetsOwner", JBool (false));
			Put (C, "targetsMe", JBool (false));
			Put (C, "ownerTargets", JBool (false));
			Cands.a.push_back (C);
		}
		Put (o, "candidates", Cands);
	} else if (strHook == "merc_giveup") {
		int nOwnerDist = abs (B.nSelfX - B.nStartX) + abs (B.nSelfY - B.nStartY);
		int nEnemyOwner = B.bPc ? abs (B.nPcX - B.nStartX) + abs (B.nPcY - B.nStartY) : 0;

		Put (o, "x", JNum (B.nSelfX));
		Put (o, "y", JNum (B.nSelfY));
		Put (o, "enemyId", JNum ((double)LAB_TARGET_ID));
		Put (o, "enemyX", JNum (B.bPc ? B.nPcX : B.nSelfX));
		Put (o, "enemyY", JNum (B.bPc ? B.nPcY : B.nSelfY));
		Put (o, "distEnemy", JNum (nDist));
		Put (o, "distOwner", JNum (nOwnerDist));
		Put (o, "enemyDistOwner", JNum (nEnemyOwner));
		Put (o, "front", JBool (nDist == 1));
		Put (o, "hpPct", JNum (100));
		Put (o, "enemyHpPct", JNum (100));
		Put (o, "ownerHpPct", JNum (100));
		Put (o, "stuckMs", JNum (0));
		Put (o, "fightMs", JNum (0));
		Put (o, "now", JNum ((double)dwNow));
	} else if ((strHook == "merc_follow") || (strHook == "merc_approach")) {
		bool bFollow = (strHook == "merc_follow");
		int nTX = bFollow ? B.nStartX : (B.bPc ? B.nPcX : B.nSelfX), nTY = bFollow ? B.nStartY : (B.bPc ? B.nPcY : B.nSelfY);
		int tdx = nTX - B.nSelfX, tdy = nTY - B.nSelfY, nMain = -1, nSub = -1, i;
		bool abCan[4], abDoor[4] = { false, false, false, false };

		for (i = 0; i < 4; i ++) {
			abCan[i] = BoardCanStep (B, B.nSelfX + s_anAddX[i], B.nSelfY + s_anAddY[i]);
		}
		if ((tdx != 0) || (tdy != 0)) {
			if (abs (tdx) >= abs (tdy)) {
				nMain = (tdx < 0) ? 2 : 3;
				if (tdy) {
					nSub = (tdy < 0) ? 0 : 1;
				}
			} else {
				nMain = (tdy < 0) ? 0 : 1;
				if (tdx) {
					nSub = (tdx < 0) ? 2 : 3;
				}
			}
		}
		Put (o, "x", JNum (B.nSelfX));
		Put (o, "y", JNum (B.nSelfY));
		Put (o, "dir", JNum (B.nSelfDir));
		Put (o, "targetX", JNum (nTX));
		Put (o, "targetY", JNum (nTY));
		if (!bFollow) {
			Put (o, "enemyId", JNum ((double)LAB_TARGET_ID));
		}
		Put (o, "dx", JNum (tdx));
		Put (o, "dy", JNum (tdy));
		Put (o, "dist", JNum (abs (tdx) + abs (tdy)));
		Put (o, "mainDir", JNum (nMain));
		Put (o, "subDir", JNum (nSub));
		Put (o, "canStep", BoolArr4 (abCan));
		Put (o, "door", BoolArr4 (abDoor));
		Put (o, "ownerX", JNum (B.nStartX));
		Put (o, "ownerY", JNum (B.nStartY));
		Put (o, "ownerDist", JNum (abs (B.nSelfX - B.nStartX) + abs (B.nSelfY - B.nStartY)));
		Put (o, "hpPct", JNum (100));
		Put (o, "ownerHpPct", JNum (100));
		Put (o, "stuckMs", JNum (0));
		Put (o, "stepMs", JNum (1000));
		Put (o, "now", JNum ((double)dwNow));
	} else if (strHook == "merc_rejoin") {
		Put (o, "x", JNum (B.nSelfX));
		Put (o, "y", JNum (B.nSelfY));
		Put (o, "dir", JNum (B.nSelfDir));
		Put (o, "endId", JNum (1));
		Put (o, "endX", JNum (B.nStartX));
		Put (o, "endY", JNum (B.nStartY));
		Put (o, "ownerX", JNum (B.nStartX));
		Put (o, "ownerY", JNum (B.nStartY));
		Put (o, "hpPct", JNum (100));
		Put (o, "ownerHpPct", JNum (100));
		Put (o, "ownerBattle", JBool (false));
		Put (o, "now", JNum ((double)dwNow));
	} else if (strHook == "merc_use_item") {
		int nOwnerDist = abs (B.nSelfX - B.nStartX) + abs (B.nSelfY - B.nStartY);

		Put (o, "hpPct", JNum (35));
		Put (o, "ownerHpPct", JNum (100));
		Put (o, "ownerNear", JBool (nOwnerDist <= 1));
		Put (o, "ownerDist", JNum (nOwnerDist));
		Put (o, "itemCount", JNum (3));
		Put (o, "defaultTarget", JStr ("self"));
		Put (o, "now", JNum ((double)dwNow));
	} else {															/* battle_decide */
		bool bAdj = (nDist == 1);
		int nFace = -1;

		if (bAdj) {
			nFace = (nDX != 0) ? ((nDX < 0) ? 2 : 3) : ((nDY < 0) ? 0 : 1);
		}
		Put (o, "x", JNum (B.nSelfX));
		Put (o, "y", JNum (B.nSelfY));
		Put (o, "dir", JNum (B.nSelfDir));
		Put (o, "targetId", JNum ((double)LAB_TARGET_ID));
		Put (o, "targetAdjacent", JBool (bAdj));
		Put (o, "dx", JNum (nDX));
		Put (o, "dy", JNum (nDY));
		Put (o, "lostMs", JNum (0));
		Put (o, "hpPct", JNum (100));
		Put (o, "targetHpPct", JNum (100));
		Put (o, "defaultAction", JStr ((bAdj && (nFace != B.nSelfDir)) ? "face" : "continue"));
		Put (o, "defaultDir", JNum ((bAdj && (nFace != B.nSelfDir)) ? nFace : -1));
		Put (o, "now", JNum ((double)dwNow));
	}
	return o;
}

/* 手直し（obs）を初期値に重ねる。知らない項目・型違いは断る */
bool MergeObs(JVal &Base, const JVal *pOver, std::string &strErr)
{
	size_t i, j;

	if ((pOver == NULL) || (pOver->t == JVal::NUL)) {
		return true;
	}
	if (pOver->t != JVal::OBJ) {
		strErr = "obs は JSON のオブジェクトで指定してください";
		return false;
	}
	for (i = 0; i < pOver->o.size (); i ++) {
		bool bFound = false;

		for (j = 0; j < Base.o.size (); j ++) {
			if (Base.o[j].first == pOver->o[i].first) {
				if (Base.o[j].second.t != pOver->o[i].second.t) {
					strErr = "obs." + pOver->o[i].first + " の型が違います";
					return false;
				}
				Base.o[j].second = pOver->o[i].second;
				bFound = true;
				break;
			}
		}
		if (!bFound) {
			strErr = "obs に知らない項目「" + pOver->o[i].first + "」があります（この呼び出しの観測にある項目だけ手直しできます）";
			return false;
		}
	}
	return true;
}

bool RdStr(const JVal &o, const char *pszKey, const char *const *papszOk, int nOk, int &nOut, std::string &strErr)
{
	const JVal *v = o.Get (pszKey);

	if ((v != NULL) && (v->t == JVal::STR)) {
		for (int i = 0; i < nOk; i ++) {
			if (v->s == papszOk[i]) {
				nOut = i;
				return true;
			}
		}
	}
	strErr = std::string ("obs.") + pszKey + " は ";
	for (int i = 0; i < nOk; i ++) {
		strErr += std::string (i ? "・" : "") + "\"" + papszOk[i] + "\"";
	}
	strErr += " のどれかで指定してください";
	return false;
}

/* 結果の組み立ての共通部：{answer, default, same, adopted, fallback, error, note} */
JVal ResultJson(const std::string &strAnswer, const std::string &strDefault, int nSame, const std::string &strAdopted, bool bFallback, const std::string &strErr, const std::string &strNote)
{
	JVal r = JObj ();

	Put (r, "answer", JStr (strAnswer));
	Put (r, "default", JStr (strDefault));
	Put (r, "same", nSame < 0 ? JVal () : JBool (nSame != 0));
	Put (r, "adopted", JStr (strAdopted));
	Put (r, "fallback", JBool (bFallback));
	Put (r, "error", JStr (strErr));
	Put (r, "note", JStr (strNote));
	return r;
}

std::string MoveAnswerText(int nAns)
{
	if (nAns == NPCMOVE_ANS_NIL) {
		return "nil（既定どおり）";
	}
	if (nAns == NPCMOVE_ANS_WAIT) {
		return "WAIT（この回は歩かない）";
	}
	return std::string ("向き ") + DirName (nAns);
}

/* pick_move の既定（参考見本 npc-brain-move-default.lua と同じ決まり。本番の C++ の既定の 1 歩）。道さがしは盤面の幅優先 */
int MoveDefault(const NPCMOVEOBS &O, const LabBoard &B)
{
	int d;

	if (O.bDetour) {
		d = BoardPathDir (B, O.nX, O.nY);
		if ((d >= 0) && O.abCanStep[d]) {
			return d;
		}
	}
	if ((O.nMainDir >= 0) && O.abCanStep[O.nMainDir]) {
		return O.nMainDir;
	}
	d = BoardPathDir (B, O.nX, O.nY);
	if ((d >= 0) && O.abCanStep[d]) {
		return d;
	}
	if ((O.nSubDir >= 0) && O.abCanStep[O.nSubDir]) {
		return O.nSubDir;
	}
	return NPCMOVE_ANS_WAIT;
}

/* 1 回呼ぶ（pick_move の連続は RunMoveChain） */
std::string RunEnemyHook(NpcBrain &Brain, const std::string &strHook, const LabBoard &B, const JVal &Obs, unsigned long dwNow)
{
	JVal Out = JObj (), Res;
	std::string strErr, strAns, strDef, strAdopt, strNote;
	const unsigned long dwKey = 1;
	std::vector<NPCPICKCAND> aCand;
	long long l;
	int nSame = -1;
	bool bOk;
	const char *pszPre = "obs.";

	Put (Out, "ok", JBool (true));
	Put (Out, "hook", JStr (strHook));
	Put (Out, "obs", Obs);

	if (strHook == "pick_target") {
		NPCPICKOBS O;
		unsigned long dwPick = (unsigned long)-1;
		const JVal *pC = Obs.Get ("candidates");
		size_t i;
		int nDefIdx = -1;

		if (!RdInt (Obs, "x", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nX = (int)l;
		if (!RdInt (Obs, "y", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nY = (int)l;
		if (!RdInt (Obs, "dir", 0, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDir = (int)l;
		if (!RdInt (Obs, "startX", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nStartX = (int)l;
		if (!RdInt (Obs, "startY", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nStartY = (int)l;
		if (!RdInt (Obs, "searchCx", 0, 255, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nSearchCx = (int)l;
		if (!RdInt (Obs, "searchCy", 0, 255, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nSearchCy = (int)l;
		if (!RdInt (Obs, "hp", 0, 65535, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHP = (int)l;
		if (!RdInt (Obs, "hpMax", 0, 65535, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHPMax = (int)l;
		if (!RdInt (Obs, "mapW", 0, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nMapW = (int)l;
		if (!RdInt (Obs, "mapH", 0, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nMapH = (int)l;
		O.dwNow = dwNow;
		if ((pC == NULL) || (pC->t != JVal::ARR) || (pC->a.size () > (size_t)NPCBRAIN_CAND_MAX)) {
			return ErrJson ("obs.candidates は候補の配列（" + std::to_string ((long long)NPCBRAIN_CAND_MAX) + " 件まで）で指定してください");
		}
		for (i = 0; i < pC->a.size (); i ++) {
			NPCPICKCAND C;
			const JVal &c = pC->a[i];
			std::string strPre = "obs.candidates[" + std::to_string ((long long)i + 1) + "].";

			if (c.t != JVal::OBJ) {
				return ErrJson (strPre + " がオブジェクトではありません");
			}
			if (!RdInt (c, "id", 0, 4294967294LL, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.dwID = (unsigned long)l;
			if (!RdInt (c, "x", -1000, 100000, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nX = (int)l;
			if (!RdInt (c, "y", -1000, 100000, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nY = (int)l;
			if (!RdInt (c, "dist", 0, 200000, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nDist = (int)l;
			if (!RdInt (c, "hp", 0, 65535, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nHP = (int)l;
			if (!RdInt (c, "hpMax", 0, 65535, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nHPMax = (int)l;
			if (!RdBool (c, "current", C.bCurrent, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			if (!RdBool (c, "merc", C.bMerc, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			O.aCand.push_back (C);
		}
		for (i = 0; i < O.aCand.size (); i ++) {
			if ((nDefIdx < 0) || (O.aCand[i].nDist < O.aCand[(size_t)nDefIdx].nDist)) {
				nDefIdx = (int)i;
			}
		}
		strDef = (nDefIdx >= 0) ? "id " + std::to_string ((long long)O.aCand[(size_t)nDefIdx].dwID) + "（いちばん近い候補）" : "狙わない（候補なし）";
		bOk = Brain.PickTarget (dwKey, O, dwPick, strErr);
		if (!bOk) {
			strAns = "（失敗）";
			strAdopt = strDef + "（本番は今までの C++ の選び方へ退避）";
			Put (Out, "result", ResultJson (strAns, strDef, -1, strAdopt, true, strErr, "本番の C++ の既定には 3 割の「見逃し」の抽選があります（ここでは出しません）"));
		} else {
			if (dwPick == (unsigned long)-1) {
				strAns = "nil（狙わない）";
				nSame = (nDefIdx < 0) ? 1 : 0;
			} else {
				strAns = "id " + std::to_string ((long long)dwPick);
				nSame = ((nDefIdx >= 0) && (O.aCand[(size_t)nDefIdx].dwID == dwPick)) ? 1 : 0;
			}
			strAdopt = strAns;
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "", "本番の C++ の既定（最寄り）には 3 割の「見逃し」の抽選があるため、本番の既定は「狙わない」になることもあります"));
		}
	} else if (strHook == "should_giveup") {
		NPCGIVEUPOBS O;
		static const char *const s_apszReason[] = { "none", "lost", "leash", "stuck" };
		int nReason = 0, nAns = -1;

		memset (&O, 0, sizeof (O));
		if (!RdStr (Obs, "reason", s_apszReason, 4, nReason, strErr)) { return ErrJson (strErr); }
		O.nReason = nReason;
		if (!RdInt (Obs, "lostMs", 0, 3600000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nLostMs = (int)l;
		if (!RdInt (Obs, "stuckMs", 0, 3600000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nStuckMs = (int)l;
		if (!RdInt (Obs, "distX", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDistX = (int)l;
		if (!RdInt (Obs, "distY", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDistY = (int)l;
		if (!RdInt (Obs, "homeDistX", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHomeDistX = (int)l;
		if (!RdInt (Obs, "homeDistY", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHomeDistY = (int)l;
		if (!RdInt (Obs, "areaX", 0, 255, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nAreaX = (int)l;
		if (!RdInt (Obs, "areaY", 0, 255, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nAreaY = (int)l;
		if (!RdInt (Obs, "searchCx", 0, 255, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nSearchCx = (int)l;
		if (!RdInt (Obs, "searchCy", 0, 255, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nSearchCy = (int)l;
		if (!RdInt (Obs, "targetId", 0, 4294967294LL, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.dwTargetID = (unsigned long)l;
		if (!RdInt (Obs, "hpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHpPct = (int)l;
		if (!RdInt (Obs, "targetHpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nTargetHpPct = (int)l;
		O.dwNow = dwNow;
		strDef = (nReason != 0) ? "true（あきらめる。理由 " + std::string (s_apszReason[nReason]) + "）" : "false（続ける）";
		bOk = Brain.ShouldGiveUp (dwKey, O, nAns, strErr);
		if (!bOk) {
			strAdopt = strDef + "（本番は C++ の既定へ退避）";
			Put (Out, "result", ResultJson ("（失敗）", strDef, -1, strAdopt, true, strErr, ""));
		} else {
			strAns = (nAns == 1) ? "true（あきらめる）" : ((nAns == 0) ? "false（続ける）" : "nil（既定どおり）");
			if (nAns < 0) {
				nSame = 1;
				strAdopt = strDef;
			} else {
				nSame = ((nAns == 1) == (nReason != 0)) ? 1 : 0;
				strAdopt = strAns;
			}
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "",
				"計時は C++ のままで、既定で諦める状態が一定時間続くと、false を返しても本番では諦めます（この試験では時間の経過は見ません）"));
		}
	} else if (strHook == "pick_move") {
		NPCMOVEOBS O;
		const JVal *pCan = Obs.Get ("canStep");
		int nAns = NPCMOVE_ANS_NIL, nDef, i;
		PathCtx PC;

		if (!RdInt (Obs, "x", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nX = (int)l;
		if (!RdInt (Obs, "y", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nY = (int)l;
		if (!RdInt (Obs, "dir", 0, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDir = (int)l;
		if (!RdInt (Obs, "dx", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDX = (int)l;
		if (!RdInt (Obs, "dy", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDY = (int)l;
		if (!RdInt (Obs, "mainDir", -1, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nMainDir = (int)l;
		if (!RdInt (Obs, "subDir", -1, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nSubDir = (int)l;
		if ((pCan == NULL) || (pCan->t != JVal::ARR) || (pCan->a.size () != 4)) {
			return ErrJson ("obs.canStep は [上,下,左,右] の true/false の 4 つで指定してください");
		}
		for (i = 0; i < 4; i ++) {
			if (pCan->a[(size_t)i].t != JVal::BOOL_) {
				return ErrJson ("obs.canStep は [上,下,左,右] の true/false の 4 つで指定してください");
			}
			O.abCanStep[i] = pCan->a[(size_t)i].b;
		}
		if (!RdBool (Obs, "detour", O.bDetour, strErr, pszPre)) { return ErrJson (strErr); }
		if (!RdInt (Obs, "targetId", 0, 4294967294LL, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.dwTargetID = (unsigned long)l;
		O.dwNow = dwNow;
		PC.pB = &B;
		PC.nX = O.nX;
		PC.nY = O.nY;
		O.pfnPathDir = LabPathDir;
		O.pCtx = &PC;
		O.bPathCalled = false;
		O.nPathDir = -1;
		nDef = MoveDefault (O, B);
		strDef = MoveAnswerText (nDef);
		bOk = Brain.PickMove (dwKey, O, nAns, strErr);
		if (!bOk) {
			strAdopt = strDef + "（本番は今までの歩き方へ退避）";
			Put (Out, "result", ResultJson ("（失敗）", strDef, -1, strAdopt, true, strErr, ""));
		} else {
			strAns = MoveAnswerText (nAns);
			if (nAns == NPCMOVE_ANS_NIL) {
				nSame = 1;
				strAdopt = strDef;
			} else {
				nSame = (nAns == nDef) ? 1 : 0;
				strAdopt = strAns;
				if ((nAns >= 0) && (nAns <= 3)) {
					strAdopt += O.abCanStep[nAns] ? "（進める）" : "（進めない＝その回は歩かない）";
				}
			}
			strNote = O.bPathCalled ? ("path_dir() を呼んだ（答え " + std::string (DirName (O.nPathDir)) + "）") : "path_dir() は呼ばなかった（道さがしは走りません）";
			strNote += "。既定は、参考見本 npc-brain-move-default.lua と同じ決まり（本番の C++ の既定の 1 歩。ぶつかった相手へ狙いを変える動きは除く）です。道さがしは盤面全体の幅優先で、本番より範囲が広いです";
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "", strNote));
		}
	} else if (strHook == "pick_magic") {
		NPCMAGICOBS O;
		const JVal *pS = Obs.Get ("slots");
		int nAns = NPCMAGIC_ANS_NIL, nDef, i;

		memset (&O, 0, sizeof (O));
		if ((pS == NULL) || (pS->t != JVal::ARR) || (pS->a.size () != NPCMAGIC_SLOTS)) {
			return ErrJson ("obs.slots は 16 枠の配列で指定してください（枠 0〜15）");
		}
		for (i = 0; i < NPCMAGIC_SLOTS; i ++) {
			const JVal &s = pS->a[(size_t)i];
			std::string strPre = "obs.slots[" + std::to_string ((long long)i + 1) + "].";

			if (s.t != JVal::OBJ) {
				return ErrJson (strPre + " がオブジェクトではありません");
			}
			if (!RdInt (s, "slot", 0, 15, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			O.aSlot[i].nSlot = (int)l;
			if (!RdInt (s, "id", 0, 255, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			O.aSlot[i].nID = (int)l;
			if (!RdBool (s, "heal", O.aSlot[i].bHeal, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			if (!RdBool (s, "needHeal", O.aSlot[i].bNeedHeal, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			if (!RdBool (s, "reach", O.aSlot[i].bReach, strErr, strPre.c_str ())) { return ErrJson (strErr); }
		}
		if (!RdBool (Obs, "range", O.bRange, strErr, pszPre)) { return ErrJson (strErr); }
		if (!RdInt (Obs, "hpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHpPct = (int)l;
		if (!RdInt (Obs, "manaPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nManaPct = (int)l;
		if (!RdInt (Obs, "targetHpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nTargetHpPct = (int)l;
		if (!RdInt (Obs, "targetId", 0, 4294967294LL, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.dwTargetID = (unsigned long)l;
		if (!RdInt (Obs, "distance", 0, 200000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDistance = (int)l;
		if (!RdInt (Obs, "allyHpMinPct", -1, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nAllyHpMinPct = (int)l;
		if (!RdInt (Obs, "defaultSlot", -1, 15, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDefaultSlot = (int)l;
		O.dwNow = dwNow;
		nDef = O.nDefaultSlot;
		strDef = (nDef < 0) ? "使わず普通に殴る" : "枠 " + std::to_string ((long long)nDef);
		bOk = Brain.PickMagic (dwKey, O, nAns, strErr);
		if (!bOk) {
			strAdopt = strDef + "（本番は C++ の既定へ退避）";
			Put (Out, "result", ResultJson ("（失敗）", strDef, -1, strAdopt, true, strErr, ""));
		} else {
			strAns = (nAns == NPCMAGIC_ANS_NIL) ? "nil（既定どおり）" : ((nAns == NPCMAGIC_ANS_NONE) ? "NONE（使わず普通に殴る）" : "枠 " + std::to_string ((long long)nAns));
			if (nAns == NPCMAGIC_ANS_NIL) {
				nSame = 1;
				strAdopt = strDef;
			} else {
				nSame = (nAns == nDef) ? 1 : 0;
				strAdopt = strAns;
			}
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "", "既定はサーバーが乱数のくじで決めた結果です（obs.defaultSlot に入れた値を既定として比べます）"));
		}
	} else if (strHook == "merc_pick_enemy") {
		NPCMERCPICKOBS O;
		const JVal *pC = Obs.Get ("candidates");
		int nAns = NPCMERC_ANS_NIL;
		size_t i;

		if (!RdInt (Obs, "x", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nX = (int)l;
		if (!RdInt (Obs, "y", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nY = (int)l;
		if (!RdInt (Obs, "dir", 0, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDir = (int)l;
		if (!RdInt (Obs, "ownerX", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerX = (int)l;
		if (!RdInt (Obs, "ownerY", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerY = (int)l;
		if (!RdInt (Obs, "hpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHpPct = (int)l;
		if (!RdInt (Obs, "ownerHpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerHpPct = (int)l;
		if (!RdInt (Obs, "mapW", 0, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nMapW = (int)l;
		if (!RdInt (Obs, "mapH", 0, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nMapH = (int)l;
		if (!RdInt (Obs, "defaultId", -1, 2147483647LL, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDefaultID = (int)l;
		O.dwNow = dwNow;
		if ((pC == NULL) || (pC->t != JVal::ARR) || (pC->a.size () > (size_t)NPCBRAIN_CAND_MAX)) {
			return ErrJson ("obs.candidates は候補の配列（" + std::to_string ((long long)NPCBRAIN_CAND_MAX) + " 件まで）で指定してください");
		}
		for (i = 0; i < pC->a.size (); i ++) {
			NPCMERCCAND C;
			const JVal &c = pC->a[i];
			std::string strPre = "obs.candidates[" + std::to_string ((long long)i + 1) + "].";

			if (c.t != JVal::OBJ) {
				return ErrJson (strPre + " がオブジェクトではありません");
			}
			if (!RdInt (c, "id", 0, 4294967294LL, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.dwID = (unsigned long)l;
			if (!RdInt (c, "x", -1000, 100000, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nX = (int)l;
			if (!RdInt (c, "y", -1000, 100000, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nY = (int)l;
			if (!RdInt (c, "dist", 0, 200000, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nDist = (int)l;
			if (!RdInt (c, "distOwner", 0, 200000, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nDistOwner = (int)l;
			if (!RdInt (c, "hp", 0, 65535, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nHP = (int)l;
			if (!RdInt (c, "hpMax", 0, 65535, l, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			C.nHPMax = (int)l;
			if (!RdBool (c, "targetsOwner", C.bTargetsOwner, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			if (!RdBool (c, "targetsMe", C.bTargetsMe, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			if (!RdBool (c, "ownerTargets", C.bOwnerTargets, strErr, strPre.c_str ())) { return ErrJson (strErr); }
			O.aCand.push_back (C);
		}
		strDef = (O.nDefaultID >= 0) ? "id " + std::to_string ((long long)O.nDefaultID) : "選ばない（候補なし）";
		bOk = Brain.MercPickEnemy (dwKey, O, nAns, strErr);
		if (!bOk) {
			strAdopt = strDef + "（本番は C++ の既定へ退避）";
			Put (Out, "result", ResultJson ("（失敗）", strDef, -1, strAdopt, true, strErr, ""));
		} else {
			strAns = (nAns == NPCMERC_ANS_NIL) ? "nil（既定どおり）" : ((nAns == NPCMERC_ANS_NONE) ? "NONE（戦う相手を選ばない）" : "id " + std::to_string ((long long)nAns));
			if (nAns == NPCMERC_ANS_NIL) {
				nSame = 1;
				strAdopt = strDef;
			} else {
				nSame = (nAns == O.nDefaultID) ? 1 : 0;
				strAdopt = strAns;
			}
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "", "候補は、本番で C++ が除外（種別・空間・倒れ・あきらめ中・雇い主から遠い・関係ない・道が無い）を済ませたものです。既定は obs.defaultId（本番は最も近い候補）"));
		}
	} else if (strHook == "merc_giveup") {
		NPCMERCGIVEUPOBS O;
		int nAns = -1;

		if (!RdInt (Obs, "x", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nX = (int)l;
		if (!RdInt (Obs, "y", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nY = (int)l;
		if (!RdInt (Obs, "enemyId", 0, 4294967294LL, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.dwEnemyID = (unsigned long)l;
		if (!RdInt (Obs, "enemyX", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nEnemyX = (int)l;
		if (!RdInt (Obs, "enemyY", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nEnemyY = (int)l;
		if (!RdInt (Obs, "distEnemy", 0, 200000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDistEnemy = (int)l;
		if (!RdInt (Obs, "distOwner", 0, 200000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDistOwner = (int)l;
		if (!RdInt (Obs, "enemyDistOwner", 0, 200000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nEnemyDistOwner = (int)l;
		if (!RdBool (Obs, "front", O.bFront, strErr, pszPre)) { return ErrJson (strErr); }
		if (!RdInt (Obs, "hpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHpPct = (int)l;
		if (!RdInt (Obs, "enemyHpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nEnemyHpPct = (int)l;
		if (!RdInt (Obs, "ownerHpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerHpPct = (int)l;
		if (!RdInt (Obs, "stuckMs", 0, 3600000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nStuckMs = (int)l;
		if (!RdInt (Obs, "fightMs", 0, 3600000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nFightMs = (int)l;
		O.dwNow = dwNow;
		strDef = "false（続ける）";
		bOk = Brain.MercGiveUp (dwKey, O, nAns, strErr);
		if (!bOk) {
			strAdopt = strDef + "（本番は C++ の既定へ退避）";
			Put (Out, "result", ResultJson ("（失敗）", strDef, -1, strAdopt, true, strErr, ""));
		} else {
			strAns = (nAns == 1) ? "true（あきらめる）" : ((nAns == 0) ? "false（続ける）" : "nil（既定どおり）");
			nSame = (nAns == 1) ? 0 : 1;
			strAdopt = (nAns == 1) ? strAns : strDef;
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "",
				"本番は、既定が「続ける」の時（敵が倒れていない・離れすぎでない・戦闘モード・道がある・3 秒殴れず近づけない状態でない）だけ 200ms おきに聞きます。true だとその敵を 6 秒あきらめて雇い主についていきます"));
		}
	} else if (strHook == "merc_use_item") {
		NPCMERCITEMOBS O;
		static const char *const s_apszDef[] = { "self", "owner", "none" };
		int nDef = 2, nAns = NPCMERCITEM_ANS_NIL;

		if (!RdInt (Obs, "hpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHpPct = (int)l;
		if (!RdInt (Obs, "ownerHpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerHpPct = (int)l;
		if (!RdBool (Obs, "ownerNear", O.bOwnerNear, strErr, pszPre)) { return ErrJson (strErr); }
		if (!RdInt (Obs, "ownerDist", 0, 200000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerDist = (int)l;
		if (!RdInt (Obs, "itemCount", 0, 5, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nItemCount = (int)l;
		if (!RdStr (Obs, "defaultTarget", s_apszDef, 3, nDef, strErr)) { return ErrJson (strErr); }
		O.nDefault = (nDef == 0) ? NPCMERCITEM_ANS_SELF : ((nDef == 1) ? NPCMERCITEM_ANS_OWNER : NPCMERCITEM_ANS_NONE);
		O.dwNow = dwNow;
		strDef = (nDef == 0) ? "SELF（自分に使う）" : ((nDef == 1) ? "OWNER（雇い主に使う）" : "NONE（使わない）");
		bOk = Brain.MercUseItem (dwKey, O, nAns, strErr);
		if (!bOk) {
			strAdopt = strDef + "（本番は C++ の既定へ退避）";
			Put (Out, "result", ResultJson ("（失敗）", strDef, -1, strAdopt, true, strErr, ""));
		} else {
			strAns = (nAns == NPCMERCITEM_ANS_SELF) ? "SELF（自分に使う）" : ((nAns == NPCMERCITEM_ANS_OWNER) ? "OWNER（雇い主に使う）" : ((nAns == NPCMERCITEM_ANS_NONE) ? "NONE（使わない）" : "nil（既定どおり）"));
			if (nAns == NPCMERCITEM_ANS_NIL) {
				nSame = 1;
				strAdopt = strDef;
			} else {
				nSame = (nAns == O.nDefault) ? 1 : 0;
				strAdopt = strAns;
			}
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "", "本番は、持たせた道具があって 0.5 秒おきの判断の時に聞きます。使えるかは本番の道具の判定（HP回復の道具だけ）です。既定は、自分の HP が 4 割以下なら SELF・となりの雇い主の HP が 3 割以下なら OWNER"));
		}
	} else if ((strHook == "merc_follow") || (strHook == "merc_approach")) {
		NPCMERCWALKOBS O;
		const JVal *pCan = Obs.Get ("canStep");
		const JVal *pDoor = Obs.Get ("door");
		bool bFollow = (strHook == "merc_follow");
		int nAns = NPCMERCWALK_ANS_NIL, i;
		PathCtx PC;
		LabBoard BT = B;

		memset (&O, 0, sizeof (O));
		O.nKind = bFollow ? NPCMERCWALK_FOLLOW : NPCMERCWALK_APPROACH;
		if (!RdInt (Obs, "x", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nX = (int)l;
		if (!RdInt (Obs, "y", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nY = (int)l;
		if (!RdInt (Obs, "dir", 0, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDir = (int)l;
		if (!RdInt (Obs, "targetX", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nTargetX = (int)l;
		if (!RdInt (Obs, "targetY", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nTargetY = (int)l;
		O.dwTargetID = (unsigned long)-1;
		if (!bFollow) {
			if (!RdInt (Obs, "enemyId", 0, 4294967294LL, l, strErr, pszPre)) { return ErrJson (strErr); }
			O.dwTargetID = (unsigned long)l;
		}
		if (!RdInt (Obs, "dx", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDX = (int)l;
		if (!RdInt (Obs, "dy", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDY = (int)l;
		if (!RdInt (Obs, "dist", 0, 200000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDist = (int)l;
		if (!RdInt (Obs, "mainDir", -1, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nMainDir = (int)l;
		if (!RdInt (Obs, "subDir", -1, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nSubDir = (int)l;
		if ((pCan == NULL) || (pCan->t != JVal::ARR) || (pCan->a.size () != 4) || (pDoor == NULL) || (pDoor->t != JVal::ARR) || (pDoor->a.size () != 4)) {
			return ErrJson ("obs.canStep・obs.door は [上,下,左,右] の true/false の 4 つで指定してください");
		}
		for (i = 0; i < 4; i ++) {
			if ((pCan->a[(size_t)i].t != JVal::BOOL_) || (pDoor->a[(size_t)i].t != JVal::BOOL_)) {
				return ErrJson ("obs.canStep・obs.door は [上,下,左,右] の true/false の 4 つで指定してください");
			}
			O.abCanStep[i] = pCan->a[(size_t)i].b;
			O.abDoor[i] = pDoor->a[(size_t)i].b;
		}
		if (!RdInt (Obs, "ownerX", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerX = (int)l;
		if (!RdInt (Obs, "ownerY", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerY = (int)l;
		if (!RdInt (Obs, "ownerDist", 0, 200000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerDist = (int)l;
		if (!RdInt (Obs, "hpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHpPct = (int)l;
		if (!RdInt (Obs, "ownerHpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerHpPct = (int)l;
		if (!RdInt (Obs, "stuckMs", 0, 3600000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nStuckMs = (int)l;
		if (!RdInt (Obs, "stepMs", 0, 3600000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nStepMs = (int)l;
		O.dwNow = dwNow;
		/* path_dir() は、行き先（follow＝雇い主・approach＝敵）を「相手」とした盤面の幅優先 */
		BT.bPc = true;
		BT.nPcX = O.nTargetX;
		BT.nPcY = O.nTargetY;
		PC.pB = &BT;
		PC.nX = O.nX;
		PC.nY = O.nY;
		O.pfnPathDir = LabPathDir;
		O.pfnCanStep = LabCanStep;
		O.pCtx = &PC;
		strDef = "nil（今までの歩き方：遠い軸の向きを先に、だめならもう一方の軸）";
		bOk = Brain.MercWalk (dwKey, O, nAns, strErr);
		if (!bOk) {
			strAdopt = strDef + "（本番は今までの歩き方へ退避）";
			Put (Out, "result", ResultJson ("（失敗）", strDef, -1, strAdopt, true, strErr, ""));
		} else {
			if (nAns == NPCMERCWALK_ANS_NIL) {
				strAns = "nil（既定どおり）";
				nSame = 1;
				strAdopt = strDef;
			} else if (nAns == NPCMERCWALK_ANS_WAIT) {
				strAns = "WAIT（この回は歩かない）";
				nSame = 0;
				strAdopt = strAns;
			} else if (nAns == NPCMERCWALK_ANS_WARP) {
				strAns = "WARP（雇い主のとなりへ今すぐ移る）";
				nSame = 0;
				strAdopt = strAns;
			} else {
				strAns = std::string ("向き ") + DirName (nAns);
				nSame = (nAns == O.nMainDir) ? 1 : 0;
				strAdopt = strAns + (O.abCanStep[nAns] ? "（進める）" : (O.abDoor[nAns] ? "（閉まった扉を開ける）" : "（進めない＝その回は歩かない）"));
			}
			strNote = O.bPathCalled ? ("path_dir() を呼んだ（答え " + std::string (DirName (O.nPathDir)) + "）") : "path_dir() は呼ばなかった（道さがしは走りません）";
			strNote += "。本番は、近づけない状態が続く（雇い主へは 4 秒・敵へは 3 秒）と、スクリプトの答えにかかわらず C++ が移る・あきらめる決まりです。道さがしは盤面全体の幅優先で、本番より範囲が広いです";
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "", strNote));
		}
	} else if (strHook == "merc_rejoin") {
		NPCMERCREJOINOBS O;
		int nAns = -1;

		if (!RdInt (Obs, "x", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nX = (int)l;
		if (!RdInt (Obs, "y", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nY = (int)l;
		if (!RdInt (Obs, "dir", 0, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDir = (int)l;
		if (!RdInt (Obs, "endId", 0, 4294967294LL, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.dwEndID = (unsigned long)l;
		if (!RdInt (Obs, "endX", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nEndX = (int)l;
		if (!RdInt (Obs, "endY", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nEndY = (int)l;
		if (!RdInt (Obs, "ownerX", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerX = (int)l;
		if (!RdInt (Obs, "ownerY", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerY = (int)l;
		if (!RdInt (Obs, "hpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHpPct = (int)l;
		if (!RdInt (Obs, "ownerHpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nOwnerHpPct = (int)l;
		if (!RdBool (Obs, "ownerBattle", O.bOwnerBattle, strErr, pszPre)) { return ErrJson (strErr); }
		O.dwNow = dwNow;
		strDef = "true（入り直す）";
		bOk = Brain.MercRejoin (dwKey, O, nAns, strErr);
		if (!bOk) {
			strAdopt = strDef + "（本番は C++ の既定へ退避）";
			Put (Out, "result", ResultJson ("（失敗）", strDef, -1, strAdopt, true, strErr, ""));
		} else {
			strAns = (nAns == 1) ? "true（入り直す）" : ((nAns == 0) ? "false（入り直さない）" : "nil（既定どおり）");
			nSame = (nAns == 0) ? 0 : 1;
			strAdopt = (nAns == 0) ? strAns : strDef;
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "",
				"本番は、列から外れた傭兵が列のいちばん後ろのとなりまで来て、そこが空いている時だけ 200ms おきに聞きます。false だと入り直さず、雇い主のあとをその場で追います"));
		}
	} else {															/* battle_decide */
		NPCBATTLEOBS O;
		static const char *const s_apszAct[] = { "end", "continue", "face" };
		static const char *const s_apszActText[] = { "END（戦いを終える）", "CONTINUE（続ける）", "face（向きを変えて続ける）" };
		int nAct = 1, nAns = NPCBATTLE_ANS_NIL, nDir = -1;

		memset (&O, 0, sizeof (O));
		if (!RdInt (Obs, "x", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nX = (int)l;
		if (!RdInt (Obs, "y", -1000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nY = (int)l;
		if (!RdInt (Obs, "dir", 0, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDir = (int)l;
		if (!RdInt (Obs, "targetId", 0, 4294967294LL, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.dwTargetID = (unsigned long)l;
		if (!RdBool (Obs, "targetAdjacent", O.bTargetAdjacent, strErr, pszPre)) { return ErrJson (strErr); }
		if (!RdInt (Obs, "dx", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDX = (int)l;
		if (!RdInt (Obs, "dy", -100000, 100000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDY = (int)l;
		if (!RdInt (Obs, "lostMs", 0, 3600000, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nLostMs = (int)l;
		if (!RdInt (Obs, "hpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nHpPct = (int)l;
		if (!RdInt (Obs, "targetHpPct", 0, 100, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nTargetHpPct = (int)l;
		if (!RdStr (Obs, "defaultAction", s_apszAct, 3, nAct, strErr)) { return ErrJson (strErr); }
		O.nDefaultAction = (nAct == 0) ? NPCBATTLE_ANS_END : ((nAct == 1) ? NPCBATTLE_ANS_CONTINUE : NPCBATTLE_ANS_FACE);
		if (!RdInt (Obs, "defaultDir", -1, 3, l, strErr, pszPre)) { return ErrJson (strErr); }
		O.nDefaultDir = (int)l;
		O.dwNow = dwNow;
		strDef = s_apszActText[nAct];
		if (nAct == 2) {
			strDef += std::string (" ") + DirName (O.nDefaultDir);
		}
		bOk = Brain.BattleDecide (dwKey, O, nAns, nDir, strErr);
		if (!bOk) {
			strAdopt = strDef + "（本番は C++ の既定へ退避）";
			Put (Out, "result", ResultJson ("（失敗）", strDef, -1, strAdopt, true, strErr, ""));
		} else {
			if (nAns == NPCBATTLE_ANS_NIL) {
				strAns = "nil（既定どおり）";
				nSame = 1;
				strAdopt = strDef;
			} else {
				int nAnsAct = (nAns == NPCBATTLE_ANS_END) ? 0 : ((nAns == NPCBATTLE_ANS_CONTINUE) ? 1 : 2);

				strAns = s_apszActText[nAnsAct];
				if (nAnsAct == 2) {
					strAns += std::string (" ") + DirName (nDir);
				}
				nSame = ((nAnsAct == nAct) && ((nAnsAct != 2) || (nDir == O.nDefaultDir))) ? 1 : 0;
				strAdopt = strAns;
				if ((nAnsAct != 0) && (O.nLostMs >= 60000)) {
					strAdopt = "END（続けさせても、近くにいない状態が 60 秒続いているので必ず終える）";
				}
			}
			Put (Out, "result", ResultJson (strAns, strDef, nSame, strAdopt, false, "", "相手が倒れた・いなくなった時はスクリプトに聞かずに終えます（この試験では扱いません）"));
		}
	}
	{
		JVal Stat = StatJson (Brain, 1);

		Put (Stat, "insn", JNum ((double)Brain.m_nInsn));
		Put (Stat, "mem", JNum ((double)Brain.m_nMemUsed));
		Put (Out, "stats", Stat);
	}
	return Dump (Out);
}

/* pick_move の連続：相手が pcDir の向きへ動き続ける中で、敵が毎回 pick_move に 1 歩を聞く */
std::string RunMoveChain(NpcBrain &Brain, const LabBoard &B0, unsigned long dwNow0, int nN, int nPcDir)
{
	LabBoard B = B0;
	JVal Out = JObj (), Chain = JArr (), Trail = JArr (), P;
	bool bDetour = false;
	int nIter, nFallbacks = 0, nMoved = 0, nWait = 0;
	long long lInsnSum = 0, lInsnMax = 0;
	std::string strErr, strStop;
	const unsigned long dwKey = 1;

	P = JArr ();
	P.a.push_back (JNum (B.nSelfX));
	P.a.push_back (JNum (B.nSelfY));
	P.a.push_back (JNum (B.bPc ? B.nPcX : -1));
	P.a.push_back (JNum (B.bPc ? B.nPcY : -1));
	Trail.a.push_back (P);
	for (nIter = 0; nIter < nN; nIter ++) {
		JVal Obs = DefaultObs ("pick_move", B, dwNow0 + (unsigned long)nIter * LAB_STEPTIME, bDetour);
		NPCMOVEOBS O;
		PathCtx PC;
		int i, nAns = NPCMOVE_ANS_NIL, nUse, nDef;
		bool bOk;
		long long l;
		JVal Ent = JObj ();

		memset (&O, 0, sizeof (O));
		RdInt (Obs, "x", -1000, 100000, l, strErr, ""); O.nX = (int)l;
		RdInt (Obs, "y", -1000, 100000, l, strErr, ""); O.nY = (int)l;
		O.nDir = B.nSelfDir;
		RdInt (Obs, "dx", -100000, 100000, l, strErr, ""); O.nDX = (int)l;
		RdInt (Obs, "dy", -100000, 100000, l, strErr, ""); O.nDY = (int)l;
		RdInt (Obs, "mainDir", -1, 3, l, strErr, ""); O.nMainDir = (int)l;
		RdInt (Obs, "subDir", -1, 3, l, strErr, ""); O.nSubDir = (int)l;
		for (i = 0; i < 4; i ++) {
			O.abCanStep[i] = Obs.Get ("canStep")->a[(size_t)i].b;
		}
		O.bDetour = bDetour;
		O.dwTargetID = LAB_TARGET_ID;
		O.dwNow = dwNow0 + (unsigned long)nIter * LAB_STEPTIME;
		PC.pB = &B;
		PC.nX = O.nX;
		PC.nY = O.nY;
		O.pfnPathDir = LabPathDir;
		O.pCtx = &PC;
		O.bPathCalled = false;
		O.nPathDir = -1;
		if (abs (O.nDX) + abs (O.nDY) <= 1) {
			strStop = "相手のとなりに着きました（追う動きはここまで）";
			break;
		}
		nDef = MoveDefault (O, B);
		nUse = nDef;
		bOk = Brain.PickMove (dwKey, O, nAns, strErr);
		Put (Ent, "i", JNum (nIter + 1));
		Put (Ent, "sx", JNum (B.nSelfX));
		Put (Ent, "sy", JNum (B.nSelfY));
		Put (Ent, "px", JNum (B.nPcX));
		Put (Ent, "py", JNum (B.nPcY));
		Put (Ent, "default", JStr (MoveAnswerText (nDef)));
		if (!bOk) {
			nFallbacks ++;
			Put (Ent, "answer", JStr ("（失敗）"));
			Put (Ent, "error", JStr (strErr));
			Put (Ent, "fallback", JBool (true));
			/* 退避：既定の 1 歩 */
		} else {
			lInsnSum += Brain.m_nInsn;
			lInsnMax = (Brain.m_nInsn > lInsnMax) ? Brain.m_nInsn : lInsnMax;
			Put (Ent, "answer", JStr (MoveAnswerText (nAns)));
			Put (Ent, "fallback", JBool (false));
			if (nAns != NPCMOVE_ANS_NIL) {
				nUse = nAns;
			}
		}
		Put (Ent, "same", JBool (nUse == nDef));
		if ((nUse >= 0) && (nUse <= 3) && O.abCanStep[nUse]) {
			B.nSelfX += s_anAddX[nUse];
			B.nSelfY += s_anAddY[nUse];
			B.nSelfDir = nUse;
			nMoved ++;
			Put (Ent, "moved", JBool (true));
			bDetour = (bOk && O.bPathCalled && (O.nPathDir == nUse));
		} else {
			if (nUse >= 0 && nUse <= 3) {
				B.nSelfDir = nUse;
			}
			nWait ++;
			Put (Ent, "moved", JBool (false));
			if (bDetour && O.bPathCalled) {
				bDetour = false;
			}
		}
		Put (Ent, "adopted", JStr (MoveAnswerText (nUse)));
		Chain.a.push_back (Ent);
		/* 相手（プレイヤー）が動く */
		if (B.bPc && (nPcDir >= 0) && (nPcDir <= 3)) {
			int nx = B.nPcX + s_anAddX[nPcDir], ny = B.nPcY + s_anAddY[nPcDir];

			if (!B.Wall (nx, ny) && !((nx == B.nSelfX) && (ny == B.nSelfY))) {
				B.nPcX = nx;
				B.nPcY = ny;
			}
		}
		P = JArr ();
		P.a.push_back (JNum (B.nSelfX));
		P.a.push_back (JNum (B.nSelfY));
		P.a.push_back (JNum (B.nPcX));
		P.a.push_back (JNum (B.nPcY));
		Trail.a.push_back (P);
	}
	Put (Out, "ok", JBool (true));
	Put (Out, "hook", JStr ("pick_move"));
	Put (Out, "chain", Chain);
	Put (Out, "trail", Trail);
	Put (Out, "stop", JStr (strStop));
	{
		JVal Sum = JObj ();
		int nCalls = (int)Chain.a.size ();

		Put (Sum, "calls", JNum (nCalls));
		Put (Sum, "fallbacks", JNum (nFallbacks));
		Put (Sum, "moves", JNum (nMoved));
		Put (Sum, "waits", JNum (nWait));
		Put (Sum, "insnAvg", JNum ((nCalls - nFallbacks) > 0 ? (double)lInsnSum / (nCalls - nFallbacks) : 0));
		Put (Sum, "insnMax", JNum ((double)lInsnMax));
		Put (Sum, "endX", JNum (B.nSelfX));
		Put (Sum, "endY", JNum (B.nSelfY));
		Put (Out, "summary", Sum);
	}
	Put (Out, "stats", StatJson (Brain, (int)Chain.a.size ()));
	return Dump (Out);
}

} /* namespace */

std::string NpcBrainLabRunJson(const char *pszRequest)
{
	JVal v;
	LabBoard B;
	std::string strHook, strScript, strErr, strOut, strMode = "run";
	const JVal *p;
	long long lSeed = 1, lNow = LAB_NOW_DEFAULT, lSteps = 1, l;
	int nType = 2;
	std::shared_ptr<NpcBrain> pBrain;

	if ((pszRequest == NULL) || (strlen (pszRequest) > (size_t)LAB_REQ_MAX) || !DungeonGen::ParseJson (pszRequest, v) || (v.t != JVal::OBJ)) {
		return ErrJson ("試験の指定が JSON として読めないか、大きすぎます");
	}
	p = v.Get ("hook");
	if ((p == NULL) || (p->t != JVal::STR) ||
		((p->s != "decide") && (p->s != "pick_target") && (p->s != "should_giveup") && (p->s != "pick_move") && (p->s != "pick_magic") && (p->s != "battle_decide") &&
		 (p->s != "merc_pick_enemy") && (p->s != "merc_giveup") && (p->s != "merc_use_item") &&
		 (p->s != "merc_follow") && (p->s != "merc_approach") && (p->s != "merc_rejoin"))) {
		return ErrJson ("hook は decide・pick_target・should_giveup・pick_move・pick_magic・battle_decide・merc_pick_enemy・merc_giveup・merc_use_item・merc_follow・merc_approach・merc_rejoin のどれかで指定してください");
	}
	strHook = p->s;
	/* NPC の種別（フックごとに選べる種別が決まっている。本番の byNpcType） */
	{
		long long lType = 0;
		const long long lDefault = (strHook == "decide") ? 2 : (strHook == "battle_decide") ? 11 : (strHook.compare (0, 5, "merc_") == 0) ? 100 : 13;

		if (!RdIntOpt (v, "npcType", 0, 255, lDefault, lType, strErr, "")) {
			return ErrJson (strErr);
		}
		bool bOk = false;

		if (strHook == "decide") {
			bOk = (lType == 2) || (lType == 1) || (lType == 14) || (lType == 8);
		} else if ((strHook == "pick_target") || (strHook == "should_giveup") || (strHook == "pick_move")) {
			bOk = (lType == 13) || (lType == 12) || (lType == 23 && strHook != "pick_move");
		} else if (strHook == "pick_magic") {
			if (lType == 12) {
				return ErrJson ("追尾（byNpcType=12）の敵は特技を使わないので、pick_magic は試せません（本番でも呼ばれません）");
			}
			bOk = (lType == 13);
		} else if (strHook.compare (0, 5, "merc_") == 0) {
			bOk = (lType == 100);
		} else {
			bOk = (lType == 11);
		}
		if (!bOk) {
			return ErrJson ("npcType " + std::to_string (lType) + " では " + strHook + " は使えません（decide＝2 村人・1 動かない・14 通り抜け可の動かない・8 止まるかランダム／pick_target・should_giveup・pick_move＝13 戦闘2・12 追尾（pick_target・should_giveup は 23 検索してついていく2 も）／pick_magic＝13／battle_decide＝11／merc_pick_enemy・merc_giveup・merc_use_item・merc_follow・merc_approach・merc_rejoin＝100 傭兵）");
		}
		nType = (int)lType;
	}
	p = v.Get ("mode");
	if (p != NULL) {
		if ((p->t != JVal::STR) || ((p->s != "run") && (p->s != "obs"))) {
			return ErrJson ("mode は run か obs で指定してください");
		}
		strMode = p->s;
	}
	if (!RdIntOpt (v, "seed", 0, 4294967295LL, 1, lSeed, strErr, "") || !RdIntOpt (v, "now", 0, 4294967295LL - 4000000L, LAB_NOW_DEFAULT, lNow, strErr, "")) {
		return ErrJson (strErr);
	}
	if (!ReadBoard (v.Get ("board"), B, strErr)) {
		return ErrJson (strErr);
	}
	if ((strMode == "obs") && (strHook != "decide")) {
		JVal o = JObj ();

		Put (o, "ok", JBool (true));
		Put (o, "hook", JStr (strHook));
		Put (o, "obs", DefaultObs (strHook, B, (unsigned long)lNow));
		return Dump (o);
	}
	if ((strMode == "obs")) {
		return ErrJson ("decide は観測を手直しできません（盤面の上を動かして試します）");
	}
	p = v.Get ("script");
	if ((p == NULL) || (p->t != JVal::STR)) {
		return ErrJson ("script（Lua のスクリプトの文字列）を指定してください");
	}
	strScript = p->s;
	if (strScript.size () > (size_t)NPCBRAIN_SCRIPT_MAX) {
		return ErrJson ("スクリプトが長すぎます（" + std::to_string ((long long)strScript.size ()) + " バイト。上限は " + std::to_string ((long long)NPCBRAIN_SCRIPT_MAX) + " バイト）");
	}
	if (strHook == "decide") {
		if (!RdIntOpt (v, "steps", 1, LAB_STEPS_MAX, 1, lSteps, strErr, "")) {
			return ErrJson (strErr);
		}
	}
	pBrain = MakeBrain (strScript, (unsigned long)lSeed, strHook, strOut);
	if (!pBrain) {
		return strOut;
	}
	if (strHook == "decide") {
		return RunDecide (*pBrain, B, (unsigned long)lSeed, (unsigned long)lNow, (int)lSteps, nType);
	}
	p = v.Get ("chain");
	if ((p != NULL) && (p->t == JVal::OBJ)) {
		long long lN, lDir;

		if (strHook != "pick_move") {
			return ErrJson ("連続して試せるのは pick_move だけです");
		}
		if (!RdInt (*p, "n", 1, LAB_CHAIN_MAX, lN, strErr, "chain.") || !RdIntOpt (*p, "pcDir", -1, 3, -1, lDir, strErr, "chain.")) {
			return ErrJson (strErr);
		}
		if (!B.bPc) {
			return ErrJson ("連続して試すには、相手（PC）を盤面に置いてください");
		}
		return RunMoveChain (*pBrain, B, (unsigned long)lNow, (int)lN, (int)lDir);
	}
	{
		JVal Obs = DefaultObs (strHook, B, (unsigned long)lNow);

		if (!MergeObs (Obs, v.Get ("obs"), strErr)) {
			return ErrJson (strErr);
		}
		(void)l;
		return RunEnemyHook (*pBrain, strHook, B, Obs, (unsigned long)lNow);
	}
}
