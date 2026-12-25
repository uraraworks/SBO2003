/* ========================================================================= */
/* ファイル名：	SboSvrSoccerBrain.cpp										 */
/* 概要：		サッカーNPCの「チームの頭脳」スクリプト（Lua）				 */
/* 作成日：		2026/12/03													 */
/* ========================================================================= */
/*
 * 仕様は SboSvrSoccerBrain.h と docs/soccer-brain.md。
 *
 * スクリプトの形：
 *     function decide(obs)
 *         return { step(DIR.RIGHT), PUSH, WAIT }    -- 選手 1・2・3 の命令（obs.me と同じ並び）
 *     end
 * decide は 1 回の判断ごと（試合の見回りごと。SOCCER_POLL_MS＝10ms）に呼ばれる。最上位に書いた変数は試合の間ずっと残る（頭脳の記憶）。
 * スクリプトが変わると Lua の状態ごと作り直す（記憶は消える）。
 *
 * Lua のエラーの巻き戻しは setjmp/longjmp（Emscripten の既定の代用で動く）。保護の外で止まらないよう、
 * 状態を作る・ライブラリを開く・スクリプトを読む・decide を呼ぶのは、すべて lua_pcall の中で行う。
 */

#include "stdafx.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "SboSvrSoccerBrain.h"

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

/* 1 回数える命令の数（フックを呼ぶ間隔）。上限の細かさ */
#define BRAIN_HOOK_COUNT		(1000)
#define BRAIN_CHUNK				"=brain"

/* ------------------------------------------------------------------------- */
/* Lua 専用の割り当て関数（メモリの上限）										 */
/* ------------------------------------------------------------------------- */

static void *BrainAlloc(void *ud, void *ptr, size_t nOld, size_t nNew)
{
	SoccerBrain *pBrain = (SoccerBrain *)ud;
	size_t nOldSize = (ptr != NULL) ? nOld : 0;						/* ptr が NULL の時の nOld は種類の印で、大きさではない */
	void *pNew;

	if (nNew == 0) {
		if (ptr != NULL) {
			pBrain->m_nMemUsed -= nOldSize;
			const size_t nClass = nOldSize / sizeof (void *);
			if (nClass > 0 && nClass <= SoccerBrain::ALLOC_CACHE_CLASSES &&
				nOldSize % sizeof (void *) == 0 &&
				pBrain->m_anAllocCached[nClass - 1] < SoccerBrain::ALLOC_CACHE_SLOTS) {
				pBrain->m_aapAllocCache[nClass - 1][pBrain->m_anAllocCached[nClass - 1]++] = ptr;
			} else {
				free (ptr);
			}
		}
		return NULL;
	}
	if ((nNew > nOldSize) && (pBrain->m_nMemUsed - nOldSize + nNew > pBrain->m_nMemLimit)) {
		return NULL;												/* 上限超え。Lua が「メモリ不足」のエラーにする（縮める時は必ず通す） */
	}
	const size_t nClass = nNew / sizeof (void *);
	if (ptr == NULL && nClass > 0 && nClass <= SoccerBrain::ALLOC_CACHE_CLASSES &&
		nNew % sizeof (void *) == 0 && pBrain->m_anAllocCached[nClass - 1] > 0) {
		pNew = pBrain->m_aapAllocCache[nClass - 1][--pBrain->m_anAllocCached[nClass - 1]];
	} else {
		pNew = realloc (ptr, nNew);
	}
	if (pNew == NULL) {
		return NULL;
	}
	pBrain->m_nMemUsed = pBrain->m_nMemUsed - nOldSize + nNew;
	if (pBrain->m_nMemUsed > pBrain->m_nMemMax) {
		pBrain->m_nMemMax = pBrain->m_nMemUsed;
	}
	return pNew;
}

/* 命令数の上限（lua_sethook の LUA_MASKCOUNT。BRAIN_HOOK_COUNT 命令ごとに呼ばれる） */
static void BrainHook(lua_State *L, lua_Debug *ar)
{
	SoccerBrain *pBrain = *(SoccerBrain **)lua_getextraspace (L);

	(void)ar;
	pBrain->m_nInsn += BRAIN_HOOK_COUNT;
	if (pBrain->m_nInsn > pBrain->m_nInsnLimit) {
		/* 上限を超えたら、以後 1000 命令ごとに毎回エラーを投げる（pcall・コルーチンは外してあるので、スクリプトは受け止められない） */
		luaL_error (L, "命令数の上限（%d）を超えました（無限ループ？）", (int)(pBrain->m_nInsnLimit));
	}
}

/* ------------------------------------------------------------------------- */
/* スクリプトから呼べる関数													 */
/* ------------------------------------------------------------------------- */

static SoccerBrain *BrainOf(lua_State *L)
{
	return *(SoccerBrain **)lua_getextraspace (L);
}

/* マスの座標の引数を読む（整数でなければ、または大きすぎれば FALSE） */
static bool CellArgs(lua_State *L, int &x, int &y)
{
	int bX, bY;
	lua_Integer nX = lua_tointegerx (L, 1, &bX), nY = lua_tointegerx (L, 2, &bY);

	if (!bX || !bY || (nX < -1000) || (nX > 100000) || (nY < -1000) || (nY > 100000)) {
		return false;
	}
	x = (int)nX;
	y = (int)nY;
	return true;
}

/* can_walk(x, y)：その床に 1 歩進めるか（地形が歩けて、ボール・受付などがいない。選手・人間とは重なれる） */
static int L_can_walk(lua_State *L)
{
	int x, y;
	const SoccerField *pF = BrainOf (L)->m_pObs->pCtx->pField;

	lua_pushboolean (L, (pF != NULL) && CellArgs (L, x, y) && pF->CanWalk (x, y));
	return 1;
}

/* is_floor(x, y)：コートの床で、地形が歩けるマスか（キャラは見ない） */
static int L_is_floor(lua_State *L)
{
	int x, y;
	const SoccerField *pF = BrainOf (L)->m_pObs->pCtx->pField;

	lua_pushboolean (L, (pF != NULL) && CellArgs (L, x, y) && pF->IsFloor (x, y));
	return 1;
}

/* can_ball(x, y)：ボールがそのマスへ入れるか */
static int L_can_ball(lua_State *L)
{
	int x, y;
	const SoccerField *pF = BrainOf (L)->m_pObs->pCtx->pField;

	lua_pushboolean (L, (pF != NULL) && CellArgs (L, x, y) && pF->CanBall (x, y));
	return 1;
}

/* ボールが押された時に行くマス（サーバーの押す処理 CharPushByChar と同じ規則）。(bx,by) のボールを (px,py) の選手が押す。
   押せる位置は CharPushByChar の範囲チェックと同じ（隣。ボールが選手の左にある時は 2 マス先・左上・左下も）。そうでなければ、またどこへも動けなければ false。
   押す向きは「選手 → ボール」の向き。先が入れないマス（壁・ゴールの外・ボール以外の NPC）なら、跳ね返って選手の側（ボールの後ろ）のマスへ 1 マス動く。
   入れるかは can_ball と同じ（SoccerField::CanBall） */
static bool BallAfter(const SoccerField *pF, int bx, int by, int px, int py, int &nOutX, int &nOutY)
{
	static const int s_anDX[4] = { 0, 0, -1, 1 }, s_anDY[4] = { -1, 1, 0, 0 };
	int nDX = bx - px, nDY = by - py, nDir;

	if (pF == NULL) {
		return false;
	}
	if (((nDX == 0) && (nDY == 0)) || (nDX > 1) || (nDX < -2) || (nDY > 1) || (nDY < -1) || ((nDY != 0) && (nDX > 0))) {
		return false;
	}
	if (nDY == 0) {
		nDir = (nDX < 0) ? 2 : 3;
	} else {
		nDir = (nDY < 0) ? 0 : 1;
	}
	if (pF->CanBall (bx + s_anDX[nDir], by + s_anDY[nDir])) {
		nOutX = bx + s_anDX[nDir];
		nOutY = by + s_anDY[nDir];
		return true;
	}
	if (pF->CanBall (bx - s_anDX[nDir], by - s_anDY[nDir])) {		/* 壁の跳ね返り：押した人の側へ戻る */
		nOutX = bx - s_anDX[nDir];
		nOutY = by - s_anDY[nDir];
		return true;
	}
	return false;
}

/* ball_after(px, py [, bx, by])：(px,py) の選手がボールを押すと、ボールが行くマス x, y と、そのマスがゴールか（boolean）。
   ボールは省くと今の位置（bx,by で「このボールが次に来るマス」を渡せば、2 回先まで読める）。押せない位置・動けない時は nil */
static int L_ball_after(lua_State *L)
{
	const SoccerBrain *pBrain = BrainOf (L);
	const SOCCERBRAINOBS &O = *pBrain->m_pObs;
	int nPX, nPY, nBX = O.pCtx->nBallX, nBY = O.pCtx->nBallY, nOX, nOY;
	int bOk, bOk2;
	lua_Integer nA = lua_tointegerx (L, 1, &bOk), nB = lua_tointegerx (L, 2, &bOk2);

	if (!bOk || !bOk2 || (nA < -1000) || (nA > 100000) || (nB < -1000) || (nB > 100000)) {
		return 0;
	}
	nPX = (int)nA;
	nPY = (int)nB;
	if (lua_gettop (L) >= 4) {
		lua_Integer nC = lua_tointegerx (L, 3, &bOk), nD = lua_tointegerx (L, 4, &bOk2);

		if (!bOk || !bOk2 || (nC < -1000) || (nC > 100000) || (nD < -1000) || (nD > 100000)) {
			return 0;
		}
		nBX = (int)nC;
		nBY = (int)nD;
	}
	if (!BallAfter (O.pCtx->pField, nBX, nBY, nPX, nPY, nOX, nOY)) {
		return 0;
	}
	lua_pushinteger (L, nOX);
	lua_pushinteger (L, nOY);
	lua_pushboolean (L, ((nOX == O.nX1) || (nOX == O.nX2)) && (nOY >= O.nGoalY1) && (nOY <= O.nGoalY2));
	return 3;
}

/* 選手が「今の向きへもう 1 歩」進んだ時のマス。歩けないマス（壁・コートの外・ボール・受付などの NPC）なら今のマス。
   サーバー側の位置は歩き始めの瞬間に更新される（歩きの途中は無い）ので、これは「次の 1 歩」の読みで、向きだけ変えた・押した・止まっている選手には外れる（docs/soccer-brain.md の「向きの 1 歩先」） */
static void NextCell(const SoccerField *pF, int x, int y, int nDir, int &nOutX, int &nOutY)
{
	static const int s_anDX[4] = { 0, 0, -1, 1 }, s_anDY[4] = { -1, 1, 0, 0 };

	nOutX = x;
	nOutY = y;
	if ((pF != NULL) && (nDir >= 0) && (nDir <= 3) && pF->CanWalk (x + s_anDX[nDir], y + s_anDY[nDir])) {
		nOutX = x + s_anDX[nDir];
		nOutY = y + s_anDY[nDir];
	}
}

/* foe_can_push_after(i)：相手の選手 i（1 から）が、今の向きへもう 1 歩進んだマス（obs.foe[i].nextX/nextY）からボールを押すと、ボールが行くマス x, y と、そのマスがゴールか（boolean）。
   そのマスから押せない（ボールが隣でない）・動けない・i が範囲外なら nil。今のマスから押せるかは ball_after(obs.foe[i].x, obs.foe[i].y) */
static int L_foe_can_push_after(lua_State *L)
{
	const SoccerBrain *pBrain = BrainOf (L);
	const SOCCERBRAINOBS &O = *pBrain->m_pObs;
	int bOk, nOX, nOY, nNX, nNY;
	lua_Integer nI = lua_tointegerx (L, 1, &bOk);

	if (!bOk || (nI < 1) || (nI > O.pCtx->nEnemyCount)) {
		return 0;
	}
	NextCell (O.pCtx->pField, O.pCtx->anEnemyX[nI - 1], O.pCtx->anEnemyY[nI - 1], O.anFoeDir[nI - 1], nNX, nNY);
	if (!BallAfter (O.pCtx->pField, O.pCtx->nBallX, O.pCtx->nBallY, nNX, nNY, nOX, nOY)) {
		return 0;
	}
	lua_pushinteger (L, nOX);
	lua_pushinteger (L, nOY);
	lua_pushboolean (L, ((nOX == O.nX1) || (nOX == O.nX2)) && (nOY >= O.nGoalY1) && (nOY <= O.nGoalY2));
	return 3;
}

/* random(n)：1〜n の整数（n は 1〜1000000）。種は試合ごとに決まり、同じ種なら同じ並び（ゲーム本体の乱数は使わない） */
static int L_random(lua_State *L)
{
	SoccerBrain *pBrain = BrainOf (L);
	lua_Integer n = luaL_checkinteger (L, 1);

	luaL_argcheck (L, (n >= 1) && (n <= 1000000), 1, "1〜1000000 の整数で指定してください");
	pBrain->m_dwRand ^= pBrain->m_dwRand << 13;						/* xorshift32 */
	pBrain->m_dwRand ^= pBrain->m_dwRand >> 17;
	pBrain->m_dwRand ^= pBrain->m_dwRand << 5;
	pBrain->m_dwRand &= 0xFFFFFFFFUL;
	lua_pushinteger (L, 1 + (lua_Integer)(pBrain->m_dwRand % (unsigned long)n));
	return 1;
}

/* log(文字列か数)：デバッグ用の控え（新しい 16 件・1 件 200 バイトまで。試せるページ・テストで見られる） */
static int L_log(lua_State *L)
{
	size_t nLen;
	const char *psz;

	if (lua_type (L, 1) == LUA_TNUMBER) {
		lua_pushvalue (L, 1);
		psz = lua_tolstring (L, -1, &nLen);
	} else {
		psz = luaL_checklstring (L, 1, &nLen);
	}
	BrainOf (L)->AddLog (std::string (psz, nLen > 200 ? 200 : nLen));
	return 0;
}

/* 呼び出し側が最初に実行する前置き（命令を作る道具）。スクリプトが上書きしてもかまわない */
static const char s_szPrelude[] =
	"DIR = {UP = 0, DOWN = 1, LEFT = 2, RIGHT = 3}\n"
	"WAIT = {kind = 'wait'}\n"
	"PUSH = {kind = 'push'}\n"
	"function step(d) return {kind = 'step', dir = d} end\n"
	"function face(d) return {kind = 'face', dir = d} end\n";

/* ライブラリを開いて、使えない関数を外す（lua_pcall の中で呼ぶ） */
static int OpenSandbox(lua_State *L)
{
	static const char *const apszBase[] = { "dofile", "loadfile", "load", "print", "collectgarbage", "warn", "pcall", "xpcall", NULL };
	static const char *const apszString[] = { "dump", "find", "match", "gmatch", "gsub", "rep", "pack", "unpack", "packsize", NULL };
	static const char *const apszMath[] = { "random", "randomseed", NULL };
	int i;

	luaL_requiref (L, "_G", luaopen_base, 1);
	for (i = 0; apszBase[i]; i ++) {
		lua_pushnil (L);
		lua_setfield (L, -2, apszBase[i]);
	}
	lua_pop (L, 1);
	luaL_requiref (L, LUA_STRLIBNAME, luaopen_string, 1);
	for (i = 0; apszString[i]; i ++) {
		lua_pushnil (L);
		lua_setfield (L, -2, apszString[i]);
	}
	lua_pop (L, 1);
	luaL_requiref (L, LUA_TABLIBNAME, luaopen_table, 1);
	lua_pop (L, 1);
	luaL_requiref (L, LUA_MATHLIBNAME, luaopen_math, 1);
	for (i = 0; apszMath[i]; i ++) {
		lua_pushnil (L);
		lua_setfield (L, -2, apszMath[i]);
	}
	lua_pop (L, 1);
	lua_register (L, "can_walk", L_can_walk);
	lua_register (L, "is_floor", L_is_floor);
	lua_register (L, "can_ball", L_can_ball);
	lua_register (L, "ball_after", L_ball_after);
	lua_register (L, "foe_can_push_after", L_foe_can_push_after);
	lua_register (L, "random", L_random);
	lua_register (L, "log", L_log);
	return 0;
}

/* ------------------------------------------------------------------------- */
/* 頭脳																		 */
/* ------------------------------------------------------------------------- */

SoccerBrain::SoccerBrain()
	: m_pObs (NULL), m_dwRand (1), m_nInsn (0), m_nInsnLimit (0), m_nMemUsed (0), m_nMemLimit (SOCCERBRAIN_MEM_MAX), m_nMemMax (0),
	  m_anAllocCached (), m_pL (NULL), m_dwSeed (1), m_nRule (-1), m_nFailRun (0), m_nLogged (0), m_bQuiet (false)
{
}

SoccerBrain::~SoccerBrain()
{
	Close ();
}

void SoccerBrain::Close(void)
{
	if (m_pL) {
		lua_close (m_pL);
		m_pL = NULL;
	}
	for (int i = 0; i < ALLOC_CACHE_CLASSES; i ++) {
		while (m_anAllocCached[i] > 0) {
			free (m_aapAllocCache[i][--m_anAllocCached[i]]);
		}
	}
}

std::shared_ptr<SoccerBrain> SoccerBrain::Create(unsigned long dwSeed)
{
	std::shared_ptr<SoccerBrain> p (new SoccerBrain ());

	p->m_dwSeed = dwSeed & 0xFFFFFFFFUL;
	return p;
}

void SoccerBrain::AddLog(const std::string &str)
{
	if (m_Stat.aLog.size () >= (size_t)SOCCERBRAIN_LOG_MAX) {
		m_Stat.aLog.erase (m_Stat.aLog.begin ());
	}
	m_Stat.aLog.push_back (str);
}

/* ログへ（出しすぎない：1 つの頭脳で 5 件まで。その後は記録（Stat）にだけ残る） */
void SoccerBrain::LogError(const char *pszWhat, const std::string &strErr, bool bForce)
{
	if (m_bQuiet || (!bForce && (m_nLogged >= 5))) {
		return;
	}
	m_nLogged ++;
	printf ("[soccer-brain] %s%s%s: %s%s\n", m_strLabel.empty () ? "" : "作戦「", m_strLabel.empty () ? "" : (m_strLabel + "」 ").c_str (), pszWhat, strErr.c_str (), (!bForce && (m_nLogged == 5)) ? "（以降のエラーはログに出しません）" : "");
}

/* エラーの値（スタックの先頭）を文字列にして取り除く */
static std::string PopError(lua_State *L, int nStatus)
{
	std::string str;
	const char *psz = lua_isstring (L, -1) ? lua_tostring (L, -1) : NULL;

	if (psz) {
		str = psz;
	} else if (nStatus == LUA_ERRMEM) {
		str = "メモリの上限を超えました";
	} else {
		str = "（エラーの値が文字列ではありません）";
	}
	lua_pop (L, 1);
	if (nStatus == LUA_ERRMEM) {
		str = "メモリの上限を超えました（" + str + "）";
	}
	if (str.size () > 400) {
		str.resize (400);
	}
	return str;
}

bool SoccerBrain::Load(const std::string &strScript, std::string &strErr)
{
	int nRet;

	Close ();
	m_strScript = strScript;
	m_nFailRun = 0;
	m_nMemUsed = 0;
	m_nMemMax = 0;
	m_dwRand = m_dwSeed ? m_dwSeed : 0x2545F491UL;					/* xorshift は 0 では止まる */
	m_Stat.nLoads ++;
	m_Stat.bDisabled = true;										/* 読み込みに成功するまで使わない */
	m_Stat.aLog.clear ();
	if (strScript.size () > (size_t)SOCCERBRAIN_SCRIPT_MAX) {
		strErr = "スクリプトが長すぎます（" + std::to_string ((long long)strScript.size ()) + " バイト。上限は " + std::to_string ((long long)SOCCERBRAIN_SCRIPT_MAX) + " バイト）";
		m_Stat.strLastError = strErr;
		LogError ("読み込み失敗", strErr);
		return false;
	}
	m_pL = lua_newstate (BrainAlloc, this);
	if (m_pL == NULL) {
		strErr = "Lua の状態を作れませんでした（メモリ不足）";
		m_Stat.strLastError = strErr;
		return false;
	}
	*(SoccerBrain **)lua_getextraspace (m_pL) = this;
	lua_sethook (m_pL, BrainHook, LUA_MASKCOUNT, BRAIN_HOOK_COUNT);
	m_nInsn = 0;
	m_nInsnLimit = SOCCERBRAIN_LOAD_INSN_MAX;
	lua_pushcfunction (m_pL, OpenSandbox);
	nRet = lua_pcall (m_pL, 0, 0, 0);
	if (nRet == LUA_OK) {
		nRet = luaL_loadbufferx (m_pL, s_szPrelude, sizeof (s_szPrelude) - 1, "=prelude", "t");
		if (nRet == LUA_OK) {
			nRet = lua_pcall (m_pL, 0, 0, 0);
		}
	}
	if (nRet == LUA_OK) {
		/* "t"：テキストだけ読む（コンパイル済みの塊は受け付けない） */
		nRet = luaL_loadbufferx (m_pL, strScript.data (), strScript.size (), BRAIN_CHUNK, "t");
		if (nRet == LUA_OK) {
			m_nInsn = 0;													/* 前置きの分は数えない */
			nRet = lua_pcall (m_pL, 0, 0, 0);
		}
	}
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
		m_Stat.strLastError = strErr;
		LogError ("読み込み失敗", strErr);
		Close ();
		return false;
	}
	lua_getglobal (m_pL, "decide");
	if (!lua_isfunction (m_pL, -1)) {
		lua_pop (m_pL, 1);
		strErr = "decide 関数がありません（function decide(obs) … end を書いてください）";
		m_Stat.strLastError = strErr;
		LogError ("読み込み失敗", strErr);
		Close ();
		return false;
	}
	lua_pop (m_pL, 1);
	lua_gc (m_pL, LUA_GCGEN, 0, 0);									/* 世代別（毎回の観測の表がすぐ捨てられるので速い） */
	m_Stat.bDisabled = false;
	m_Stat.strLastError.clear ();
	return true;
}

/* スクリプトは観測を保持・変更できるので、毎回独立した表を渡す。
   BrainAlloc が Lua の回収済み領域を再利用する。 */
static void PushObs(lua_State *L, const SOCCERBRAINOBS &O)
{
	const SOCCERCTX &C = *O.pCtx;
	int i;

	lua_createtable (L, 0, 16);
	lua_pushinteger (L, O.nNowMs);			lua_setfield (L, -2, "now");
	lua_pushinteger (L, C.nRemainSec);		lua_setfield (L, -2, "remainSec");
	lua_pushinteger (L, C.nAttackDir);		lua_setfield (L, -2, "attackDir");
	lua_pushinteger (L, C.nStalemate);		lua_setfield (L, -2, "stalemate");
	lua_pushinteger (L, C.nPusher);			lua_setfield (L, -2, "pusher");
	lua_pushinteger (L, O.nPusherAgoMs);	lua_setfield (L, -2, "pusherAgoMs");
	lua_pushinteger (L, O.nStepMs);			lua_setfield (L, -2, "stepMs");
	/* コート */
	lua_createtable (L, 0, 12);
	lua_pushinteger (L, O.nX1);				lua_setfield (L, -2, "x1");
	lua_pushinteger (L, O.nY1);				lua_setfield (L, -2, "y1");
	lua_pushinteger (L, O.nX2);				lua_setfield (L, -2, "x2");
	lua_pushinteger (L, O.nY2);				lua_setfield (L, -2, "y2");
	lua_pushinteger (L, O.nGoalY1);			lua_setfield (L, -2, "goalY1");
	lua_pushinteger (L, O.nGoalY2);			lua_setfield (L, -2, "goalY2");
	lua_pushinteger (L, O.nKickX);			lua_setfield (L, -2, "kickX");
	lua_pushinteger (L, O.nKickY);			lua_setfield (L, -2, "kickY");
	lua_pushinteger (L, (C.nAttackDir > 0) ? O.nX1 : O.nX2);	lua_setfield (L, -2, "ownGoalX");	/* 自陣のゴールの列（ここへは押さない） */
	lua_pushinteger (L, (C.nAttackDir > 0) ? O.nX2 : O.nX1);	lua_setfield (L, -2, "foeGoalX");	/* 攻めるゴールの列 */
	lua_setfield (L, -2, "court");
	/* ボール */
	lua_createtable (L, 0, 5);
	lua_pushinteger (L, C.nBallX);			lua_setfield (L, -2, "x");
	lua_pushinteger (L, C.nBallY);			lua_setfield (L, -2, "y");
	lua_pushinteger (L, O.nBallDir);		lua_setfield (L, -2, "dir");
	lua_pushinteger (L, C.nBallStillMs);	lua_setfield (L, -2, "stillMs");
	lua_pushinteger (L, O.nBallLockMs);		lua_setfield (L, -2, "lockMs");
	lua_setfield (L, -2, "ball");
	/* 得点 */
	lua_createtable (L, 0, 3);
	lua_pushinteger (L, O.nScoreMe);		lua_setfield (L, -2, "me");
	lua_pushinteger (L, O.nScoreFoe);		lua_setfield (L, -2, "foe");
	lua_pushinteger (L, C.nDiff);			lua_setfield (L, -2, "diff");
	lua_setfield (L, -2, "score");
	/* 自チームの選手（1 から。返す命令の並びと同じ） */
	lua_createtable (L, C.nCount, 0);
	for (i = 0; i < C.nCount; i ++) {
		lua_createtable (L, 0, 14);
		lua_pushinteger (L, C.anX[i]);			lua_setfield (L, -2, "x");
		lua_pushinteger (L, C.anY[i]);			lua_setfield (L, -2, "y");
		lua_pushinteger (L, C.anDir[i]);		lua_setfield (L, -2, "dir");
		lua_pushboolean (L, O.abReady[i]);		lua_setfield (L, -2, "ready");
		lua_pushinteger (L, C.bPushRec ? C.anPushAgoMs[i] : -1);	lua_setfield (L, -2, "pushAgoMs");		/* 最後の押しから（-1=押していない） */
		lua_pushinteger (L, C.anPushExpX[i]);	lua_setfield (L, -2, "pushExpX");		/* その押しでボールが行くはずだったマス */
		lua_pushinteger (L, C.anPushExpY[i]);	lua_setfield (L, -2, "pushExpY");
		lua_pushinteger (L, C.anPushBy[i]);		lua_setfield (L, -2, "pushBy");			/* そのあとにボールを押した者（0=いない 1=味方 2=敵） */
		{
			int nNX, nNY;

			NextCell (C.pField, C.anX[i], C.anY[i], C.anDir[i], nNX, nNY);
			lua_pushinteger (L, nNX);				lua_setfield (L, -2, "nextX");			/* 今の向きへもう 1 歩進んだマス（歩けなければ今のマス。位置は歩き始めに更新済みなので、これは「次の 1 歩」の読み） */
			lua_pushinteger (L, nNY);				lua_setfield (L, -2, "nextY");
			lua_pushinteger (L, O.anMeStepAgoMs[i]);	lua_setfield (L, -2, "stepAgoMs");	/* 最後に位置が変わってから（ミリ秒。60000 で頭打ち） */
			lua_pushboolean (L, O.abMeWalked[i]);	lua_setfield (L, -2, "walked");			/* 最後の位置の変化が今の向きへの 1 歩か */
		}
		lua_pushboolean (L, C.abTapDone[i]);	lua_setfield (L, -2, "tapDone");		/* 命令に act="tap" を付けて押した、その押しが済んだか（act が tap でなくなると false に戻る） */
		lua_rawseti (L, -2, i + 1);
	}
	lua_setfield (L, -2, "me");
	/* 相手の選手 */
	lua_createtable (L, C.nEnemyCount, 0);
	for (i = 0; i < C.nEnemyCount; i ++) {
		int nNX, nNY;

		lua_createtable (L, 0, 7);
		lua_pushinteger (L, C.anEnemyX[i]);		lua_setfield (L, -2, "x");
		lua_pushinteger (L, C.anEnemyY[i]);		lua_setfield (L, -2, "y");
		lua_pushinteger (L, O.anFoeDir[i]);		lua_setfield (L, -2, "dir");
		NextCell (C.pField, C.anEnemyX[i], C.anEnemyY[i], O.anFoeDir[i], nNX, nNY);
		lua_pushinteger (L, nNX);				lua_setfield (L, -2, "nextX");
		lua_pushinteger (L, nNY);				lua_setfield (L, -2, "nextY");
		lua_pushinteger (L, O.anFoeStepAgoMs[i]);	lua_setfield (L, -2, "stepAgoMs");
		lua_pushboolean (L, O.abFoeWalked[i]);	lua_setfield (L, -2, "walked");
		lua_rawseti (L, -2, i + 1);
	}
	lua_setfield (L, -2, "foe");
}

/* 返り値の表（スタックの nTable 番）から、選手 nIndex（1 から）の命令を読む。書き方が不正なら FALSE（待ちにする）。スタックは元に戻す */
static bool ReadCmd(lua_State *L, int nTable, int nIndex, SOCCERMOVE &Move)
{
	int nTop = lua_gettop (L), nItem, bOk = 0;
	const char *pszKind = NULL;
	lua_Integer nDir = -1;
	bool bGood = false;

	Move.nKind = SMOVE_WAIT;
	Move.nDir = 0;
	Move.nAct = -1;
	lua_rawgeti (L, nTable, nIndex);
	nItem = lua_gettop (L);
	if (lua_type (L, nItem) == LUA_TSTRING) {
		pszKind = lua_tostring (L, nItem);								/* "push"・"wait" だけの略記（向きが要るものは表で） */
	} else if (lua_type (L, nItem) == LUA_TTABLE) {
		if (lua_getfield (L, nItem, "kind") == LUA_TSTRING) {
			pszKind = lua_tostring (L, -1);
		}
		if (lua_getfield (L, nItem, "act") == LUA_TSTRING) {
			Move.nAct = SoccerActFromName (lua_tostring (L, -1));				/* 任意：行動の名前（試せるページの行動ログ・行動の回数・tap の押し済みの管理に使う。知らない名前は -1＝記録しない） */
		}
		lua_getfield (L, nItem, "dir");
		nDir = lua_tointegerx (L, -1, &bOk);							/* 3・3.0・"3" は通る。2.5・nil・数に読めない文字列は通らない（待ちにする） */
		if (!bOk) {
			nDir = -1;
		}
	}
	if (pszKind != NULL) {
		if (strcmp (pszKind, "wait") == 0) {
			bGood = true;
		} else if (strcmp (pszKind, "push") == 0) {
			Move.nKind = SMOVE_PUSH;
			bGood = true;
		} else if (((strcmp (pszKind, "step") == 0) || (strcmp (pszKind, "face") == 0)) && (nDir >= 0) && (nDir <= 3)) {
			Move.nKind = (pszKind[0] == 's') ? SMOVE_STEP : SMOVE_TURN;
			Move.nDir = (int)nDir;
			bGood = true;
		}
	}
	lua_settop (L, nTop);
	return bGood;
}

bool SoccerBrain::Decide(const SOCCERBRAINOBS &Obs, SOCCERMOVE *aMove, std::string &strErr)
{
	int i, nRet, nCount = Obs.pCtx->nCount;

	for (i = 0; i < nCount; i ++) {
		aMove[i].nKind = SMOVE_WAIT;
		aMove[i].nDir = 0;
		aMove[i].nAct = -1;
	}
	m_Stat.nCalls ++;
	m_nRule = -1;
	if ((m_pL == NULL) || m_Stat.bDisabled) {
		strErr = m_Stat.strLastError.empty () ? std::string ("頭脳が使えません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pObs = &Obs;
	m_nInsn = 0;
	m_nInsnLimit = SOCCERBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_getglobal (m_pL, "decide");
	if (!lua_isfunction (m_pL, -1)) {
		lua_settop (m_pL, 0);
		strErr = "decide が関数ではなくなっています（上書きしていませんか）";
		nRet = LUA_ERRRUN;
	} else {
		PushObs (m_pL, Obs);
		nRet = lua_pcall (m_pL, 1, 1, 0);
		if (nRet != LUA_OK) {
			strErr = PopError (m_pL, nRet);
		}
	}
	m_Stat.dInsnTotal += (double)m_nInsn;
	if (m_nInsn > m_Stat.nInsnMax) {
		m_Stat.nInsnMax = (int)m_nInsn;
	}
	if ((int)m_nMemMax > m_Stat.nMemMax) {
		m_Stat.nMemMax = (int)m_nMemMax;
	}
	if (nRet == LUA_OK) {
		if (lua_type (m_pL, -1) == LUA_TTABLE) {
			for (i = 0; i < nCount; i ++) {
				if (!ReadCmd (m_pL, 1, i + 1, aMove[i])) {
					m_Stat.nBadCmds ++;
				}
			}
			/* 任意：採用したルールの番号（1 から。ルール表の並びと同じ番号で、試せるページの行動ログにルールの名前を出す） */
			{
				int bRuleOk = 0;
				lua_Integer nRule;

				lua_getfield (m_pL, 1, "rule");
				nRule = lua_tointegerx (m_pL, -1, &bRuleOk);
				m_nRule = (bRuleOk && (nRule >= 1) && (nRule <= 1000)) ? (int)nRule - 1 : -1;
				lua_pop (m_pL, 1);
			}
		} else {
			m_Stat.nBadCmds += nCount;									/* 表でなければ全員待つ（エラーにはしない） */
		}
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	/* 失敗：全員待ちにして、呼び側が退避する。続けて失敗したらこのスクリプトは使わない */
	for (i = 0; i < nCount; i ++) {
		aMove[i].nKind = SMOVE_WAIT;
		aMove[i].nDir = 0;
	}
	m_Stat.nErrors ++;
	m_Stat.strLastError = strErr;
	m_nFailRun ++;
	LogError ("判断に失敗（ルール表へ退避）", strErr);
	if (m_nFailRun >= SOCCERBRAIN_FAIL_MAX) {
		m_Stat.bDisabled = true;
		LogError ("失敗が続いたので、このスクリプトはこの試合では使いません", strErr, true);
	}
	return false;
}

/* ------------------------------------------------------------------------- */
/* 検査（保存時）															 */
/* ------------------------------------------------------------------------- */

bool SoccerBrainCheck(const std::string &strScript, std::string &strErr)
{
	std::shared_ptr<SoccerBrain> p = SoccerBrain::Create (1);

	return p->Load (strScript, strErr);
}
