/* ========================================================================= */
/* ファイル名：	SboSvrNpcBrain.cpp											 */
/* 概要：		NPC（村人）の「動きの頭脳」スクリプト（Lua）				 */
/* 作成日：		2026/12/22													 */
/* ========================================================================= */
/*
 * 仕様は SboSvrNpcBrain.h と docs/npc-brain.md。
 *
 * スクリプトの形：
 *     function decide(obs)
 *         return step(DIR.RIGHT)        -- step(向き) / face(向き) / wait(ミリ秒) のどれか 1 つを return
 *     end
 * 動かない NPC・止まるかランダムの NPC も decide を使い、見た目の効果は effect(0〜7) で変える（使える命令は種別ごと。段階 3a）。
 * 敵（戦闘 2・追尾）のスクリプトは、狙い選びの関数 pick_target を定義する（段階 2a）：
 *     function pick_target(obs)
 *         return obs.candidates[1].id        -- 候補の id か nil（狙わない）を return
 *     end
 * 敵のあきらめの関数 should_giveup は、追っている間の判断で true（あきらめる）・false（続ける）・nil（既定どおり）を return する（段階 2b）。
 * 敵が相手を追う 1 歩の関数 pick_move は、向き（DIR.*）か WAIT（この回は歩かない）か nil（既定どおり）を return する。道さがしは path_dir() で（段階 2c）。
 * 戦闘 1 の敵が戦っている最中の関数 battle_decide は、END（戦いを終える）・CONTINUE（続ける）・face(向き)（向きを変えて続ける）・nil（既定どおり）を return する（段階 2e）。
 * 敵の特技の枠選びの関数 pick_magic は、枠番号（0〜15）か NONE（特技を使わず殴る）か nil（既定どおり）を return する（段階 2d）。
 * 傭兵（段階 3c）：merc_pick_enemy は候補の id・NONE（戦わない）・nil、merc_giveup は true/false/nil、merc_use_item は SELF・OWNER・NONE・nil を return する。
 * decide は NPC の処理間隔が来た時（wait の間は呼ばれない）に、NPC 1 体ごとに呼ばれる。最上位に書いた変数は全 NPC で共有されるので、
 * NPC ごとの記憶は obs.mem（NPC ごとの表）に書く。スクリプトが変わると Lua の状態ごと作り直す（記憶は消える）。
 *
 * Lua のエラーの巻き戻しは setjmp/longjmp（Emscripten の既定の代用で動く）。保護の外で止まらないよう、
 * 状態を作る・ライブラリを開く・スクリプトを読む・観測を作って decide を呼ぶ・返り値を読むのは、すべて lua_pcall の中で行う。
 */

#include "include.h"
#include "Glbldata.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <map>
#include "SboSvrNpcBrain.h"

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

/* 命令数を数える間隔（フックを呼ぶ間隔）。上限の細かさ */
#define NPCBRAIN_HOOK_COUNT		(1000)
#define NPCBRAIN_CHUNK			"=npc"

/* ------------------------------------------------------------------------- */
/* Lua 専用の割り当て関数（メモリの上限）										 */
/* ------------------------------------------------------------------------- */

static void *NpcAlloc(void *ud, void *ptr, size_t nOld, size_t nNew)
{
	NpcBrain *pBrain = (NpcBrain *)ud;
	size_t nOldSize = (ptr != NULL) ? nOld : 0;						/* ptr が NULL の時の nOld は種類の印で、大きさではない */
	void *pNew;

	if (nNew == 0) {
		if (ptr != NULL) {
			pBrain->m_nMemUsed -= nOldSize;
			free (ptr);
		}
		return NULL;
	}
	if ((nNew > nOldSize) && (pBrain->m_nMemUsed - nOldSize + nNew > pBrain->m_nMemLimit)) {
		return NULL;												/* 上限超え。Lua が「メモリ不足」のエラーにする（縮める時は必ず通す） */
	}
	pNew = realloc (ptr, nNew);
	if (pNew == NULL) {
		return NULL;
	}
	pBrain->m_nMemUsed = pBrain->m_nMemUsed - nOldSize + nNew;
	if (pBrain->m_nMemUsed > pBrain->m_nMemMax) {
		pBrain->m_nMemMax = pBrain->m_nMemUsed;
	}
	return pNew;
}

/* 命令数の上限（lua_sethook の LUA_MASKCOUNT。NPCBRAIN_HOOK_COUNT 命令ごとに呼ばれる） */
static void NpcHook(lua_State *L, lua_Debug *ar)
{
	NpcBrain *pBrain = *(NpcBrain **)lua_getextraspace (L);

	(void)ar;
	pBrain->m_nInsn += NPCBRAIN_HOOK_COUNT;
	if (pBrain->m_nInsn > pBrain->m_nInsnLimit) {
		/* 上限を超えたら、以後 1000 命令ごとに毎回エラーを投げる（pcall・コルーチンは外してあるので、スクリプトは受け止められない） */
		luaL_error (L, "命令数の上限（%d）を超えました（無限ループ？）", (int)(pBrain->m_nInsnLimit));
	}
}

/* ------------------------------------------------------------------------- */
/* スクリプトから呼べる関数													 */
/* ------------------------------------------------------------------------- */

static NpcBrain *BrainOf(lua_State *L)
{
	return *(NpcBrain **)lua_getextraspace (L);
}

/* can_walk(x, y)：その床に 1 歩進めるか（サーバーの移動可否判定。地形・行動範囲・イベント・他のキャラ・ダメージ床） */
static int L_can_walk(lua_State *L)
{
	int bX, bY;
	lua_Integer nX = lua_tointegerx (L, 1, &bX), nY = lua_tointegerx (L, 2, &bY);
	const NPCBRAINOBS *pObs = BrainOf (L)->m_pObs;
	NPCMERCWALKOBS *pWalk = BrainOf (L)->m_pMercWalkObs;

	if (pWalk != NULL) {
		/* 傭兵の merc_follow・merc_approach の中：傭兵が 1 歩進めるか（CanStep） */
		if (!bX || !bY || (nX < -1000) || (nX > 100000) || (nY < -1000) || (nY > 100000) || (pWalk->pfnCanStep == NULL)) {
			lua_pushboolean (L, 0);
		} else {
			lua_pushboolean (L, pWalk->pfnCanStep (pWalk->pCtx, (int)nX, (int)nY) ? 1 : 0);
		}
		return 1;
	}
	if (!bX || !bY || (nX < -1000) || (nX > 100000) || (nY < -1000) || (nY > 100000) || (pObs == NULL) || (pObs->pfnCanWalk == NULL)) {
		lua_pushboolean (L, 0);
	} else {
		lua_pushboolean (L, pObs->pfnCanWalk (pObs->pCtx, (int)nX, (int)nY) ? 1 : 0);
	}
	return 1;
}

/* path_dir()：pick_move の中だけ。道さがし（C++ の FindPathStep）の最初の 1 歩の向き 0〜3、道が無ければ -1。呼んだ時だけ調べ、1 回の判断で最大 1 回（2 回目からは同じ答え） */
static int L_path_dir(lua_State *L)
{
	NPCMOVEOBS *pObs = BrainOf (L)->m_pMoveObs;
	NPCMERCWALKOBS *pWalk = BrainOf (L)->m_pMercWalkObs;

	if (pWalk != NULL) {
		/* 傭兵の merc_follow・merc_approach の中：近づく先への道さがしの最初の 1 歩（道が無ければ -1） */
		if (pWalk->pfnPathDir == NULL) {
			lua_pushinteger (L, -1);
			return 1;
		}
		if (!pWalk->bPathCalled) {
			pWalk->bPathCalled = true;
			pWalk->nPathDir = pWalk->pfnPathDir (pWalk->pCtx);
		}
		lua_pushinteger (L, pWalk->nPathDir);
		return 1;
	}
	if ((pObs == NULL) || (pObs->pfnPathDir == NULL)) {
		lua_pushinteger (L, -1);
		return 1;
	}
	if (!pObs->bPathCalled) {
		pObs->bPathCalled = true;
		pObs->nPathDir = pObs->pfnPathDir (pObs->pCtx);
	}
	lua_pushinteger (L, pObs->nPathDir);
	return 1;
}

/* random(n)：1〜n の整数（n は 1〜1000000）。種はスクリプトごとに決まり、同じ種なら同じ並び（ゲーム本体の乱数は使わない） */
static int L_random(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	lua_Integer n = luaL_checkinteger (L, 1);

	luaL_argcheck (L, (n >= 1) && (n <= 1000000), 1, "1〜1000000 の整数で指定してください");
	pBrain->m_dwRand ^= pBrain->m_dwRand << 13;						/* xorshift32 */
	pBrain->m_dwRand ^= pBrain->m_dwRand >> 17;
	pBrain->m_dwRand ^= pBrain->m_dwRand << 5;
	pBrain->m_dwRand &= 0xFFFFFFFFUL;
	lua_pushinteger (L, 1 + (lua_Integer)(pBrain->m_dwRand % (unsigned long)n));
	return 1;
}

/* game_random(n)：0〜n-1 の整数（n は 1〜1000000）。ゲーム本体の乱数（genrand() % n）を 1 回引く。C++ の今までの動きが乱数を使う場面（傭兵の横よけなど）を、
   同じ場面で同じ数だけ引けば、乱数の並びも動きも C++ と完全に同じになる。スクリプトが余計に引くと本体の乱数の並びがずれる。
   試験場・直接作った頭脳（本番の頭脳でないもの）はゲームの乱数に触れず、random(n) と同じ種付きの乱数から 0〜n-1 を返す */
static int L_game_random(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	lua_Integer n = luaL_checkinteger (L, 1);

	luaL_argcheck (L, (n >= 1) && (n <= 1000000), 1, "1〜1000000 の整数で指定してください");
	if (pBrain->m_bGameRand) {
		lua_pushinteger (L, (lua_Integer)((unsigned long)genrand () % (unsigned long)n));
		return 1;
	}
	pBrain->m_dwRand ^= pBrain->m_dwRand << 13;
	pBrain->m_dwRand ^= pBrain->m_dwRand >> 17;
	pBrain->m_dwRand ^= pBrain->m_dwRand << 5;
	pBrain->m_dwRand &= 0xFFFFFFFFUL;
	lua_pushinteger (L, (lua_Integer)(pBrain->m_dwRand % (unsigned long)n));
	return 1;
}

/* log(文字列か数)：デバッグ用の控え（新しい 16 件・1 件 200 バイトまで） */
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

/* 汎用のフック（CallHook）の名前の一覧。サブゲームの CPU などが 1 行ずつ足す（最後は NULL） */
static const char *const s_apszGenericHooks[] = {
	"maze_choose",													/* 迷路対戦の CPU の 1 手（SboSvrMaze.cpp） */
	"land_buy",														/* 土地取りすごろくの CPU の購入（SboSvrSubGameProcLand.cpp。true=買う false=買わない nil=既定） */
	"jan_discard",													/* SBOじゃんの CPU の捨て牌（SboSvrJan.cpp） */
	"jan_claim",													/* 同、他の人の捨て牌への申し出 */
	"jan_tsumo",													/* 同、ツモ上がりするか */
	NULL
};

/* 呼び出し側が最初に実行する前置き（命令を作る道具）。スクリプトが上書きしてもかまわない */
static const char s_szPrelude[] =
	"DIR = {UP = 0, DOWN = 1, LEFT = 2, RIGHT = 3}\n"
	"DX = {[0] = 0, 0, -1, 1}\n"
	"DY = {[0] = -1, 1, 0, 0}\n"
	"OPPOSITE = {[0] = 1, 0, 3, 2}\n"
	"function step(d) return {kind = 'step', dir = d} end\n"
	"function face(d) return {kind = 'face', dir = d} end\n"
	"function wait(ms) return {kind = 'wait', ms = ms} end\n"
	"function effect(n) return {kind = 'effect', n = n} end\n"
	"WALL_H = 0\n"
	"WALL_V = 1\n"
	"function go(d) return {kind = 'go', dir = d} end\n"
	"function put_wall(x, y, o) return {kind = 'wall', x = x, y = y, o = o} end\n"
	"PASS = {kind = 'pass'}\n"
	"WAIT = {kind = 'wait', ms = 0}\n"
	"NONE = {kind = 'none'}\n"
	"END = {kind = 'end'}\n"
	"CONTINUE = {kind = 'continue'}\n"
	"SELF = {kind = 'self'}\n"
	"OWNER = {kind = 'owner'}\n"
	"WARP = {kind = 'warp'}\n";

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
	lua_register (L, "path_dir", L_path_dir);
	lua_register (L, "random", L_random);
	lua_register (L, "game_random", L_game_random);
	lua_register (L, "log", L_log);
	/* NPC ごとの記憶の置き場（NPC のテーブル番号 → mem の表）。スクリプトからは obs.mem でしか触れない */
	lua_newtable (L);
	lua_setfield (L, LUA_REGISTRYINDEX, "npcmem");
	return 0;
}

/* ------------------------------------------------------------------------- */
/* 頭脳																		 */
/* ------------------------------------------------------------------------- */

NpcBrain::NpcBrain()
	: m_pObs (NULL), m_pPickObs (NULL), m_pGiveUpObs (NULL), m_pMoveObs (NULL), m_pMagicObs (NULL), m_pBattleObs (NULL), m_pMercPickObs (NULL), m_pMercGiveUpObs (NULL), m_pMercItemObs (NULL), m_pMercWalkObs (NULL), m_pMercRejoinObs (NULL), m_bGameRand (false), m_pGenPush (NULL), m_pGenParse (NULL), m_dwKey (0), m_nAllow (NPCALLOW_VILLAGER), m_dwDt (0), m_dwRand (1), m_nInsn (0), m_nInsnLimit (0), m_nMemUsed (0), m_nMemLimit (NPCBRAIN_MEM_MAX), m_nMemMax (0),
	  m_pL (NULL), m_dwSeed (1), m_dwGen (0), m_bHasDecide (false), m_bHasPick (false), m_bHasGiveUp (false), m_bHasMove (false), m_bHasMagic (false), m_bHasBattle (false), m_bHasMercPick (false), m_bHasMercGiveUp (false), m_bHasMercItem (false), m_bHasGeneric (false), m_nFailRun (0), m_nLogged (0), m_bQuiet (false)
{
}

NpcBrain::~NpcBrain()
{
	Close ();
}

void NpcBrain::Close(void)
{
	if (m_pL) {
		lua_close (m_pL);
		m_pL = NULL;
	}
}

std::shared_ptr<NpcBrain> NpcBrain::Create(unsigned long dwSeed)
{
	std::shared_ptr<NpcBrain> p (new NpcBrain ());

	p->m_dwSeed = dwSeed & 0xFFFFFFFFUL;
	return p;
}

void NpcBrain::AddLog(const std::string &str)
{
	if (m_Stat.aLog.size () >= (size_t)NPCBRAIN_LOG_MAX) {
		m_Stat.aLog.erase (m_Stat.aLog.begin ());
	}
	m_Stat.aLog.push_back (str);
}

/* ログへ（出しすぎない：1 つの頭脳で 5 件まで。その後は記録（Stat）にだけ残る） */
void NpcBrain::LogError(const char *pszWhat, const std::string &strErr, bool bForce)
{
	if (m_bQuiet || (!bForce && (m_nLogged >= 5))) {
		return;
	}
	m_nLogged ++;
	printf ("[npc-brain] %s%s%s: %s%s\n", m_strLabel.empty () ? "" : "スクリプト「", m_strLabel.empty () ? "" : (m_strLabel + "」 ").c_str (), pszWhat, strErr.c_str (), (!bForce && (m_nLogged == 5)) ? "（以降のエラーはログに出しません）" : "");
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

bool NpcBrain::Load(const std::string &strScript, std::string &strErr)
{
	int nRet;

	Close ();
	m_strScript = strScript;
	m_dwGen ++;
	m_nFailRun = 0;
	m_bHasDecide = false;
	m_bHasPick = false;
	m_bHasGiveUp = false;
	m_bHasMove = false;
	m_bHasMagic = false;
	m_bHasBattle = false;
	m_bHasMercPick = false;
	m_bHasMercGiveUp = false;
	m_bHasMercItem = false;
	m_bHasMercFollow = false;
	m_bHasMercApproach = false;
	m_bHasMercRejoin = false;
	m_pMercWalkObs = NULL;
	m_pMercRejoinObs = NULL;
	m_bHasGeneric = false;
	m_pGenPush = NULL;
	m_pGenParse = NULL;
	m_mapLastGeneric.clear ();
	m_pMercPickObs = NULL;
	m_pMercGiveUpObs = NULL;
	m_pMercItemObs = NULL;
	m_pPickObs = NULL;
	m_pGiveUpObs = NULL;
	m_pMoveObs = NULL;
	m_pMagicObs = NULL;
	m_pBattleObs = NULL;
	m_nLogged = 0;
	m_mapLastDecide.clear ();
	m_mapLastPick.clear ();
	m_mapLastGiveUp.clear ();
	m_mapLastMove.clear ();
	m_mapLastMagic.clear ();
	m_mapLastBattle.clear ();
	m_mapLastMercPick.clear ();
	m_mapLastMercGiveUp.clear ();
	m_mapLastMercItem.clear ();
	m_mapLastMercWalk[0].clear ();
	m_mapLastMercWalk[1].clear ();
	m_mapLastMercRejoin.clear ();
	m_nMemUsed = 0;
	m_nMemMax = 0;
	m_dwRand = m_dwSeed ? m_dwSeed : 0x2545F491UL;					/* xorshift は 0 では止まる */
	m_Stat.nLoads ++;
	m_Stat.bDisabled = true;										/* 読み込みに成功するまで使わない */
	m_Stat.aLog.clear ();
	if (strScript.size () > (size_t)NPCBRAIN_SCRIPT_MAX) {
		strErr = "スクリプトが長すぎます（" + std::to_string ((long long)strScript.size ()) + " バイト。上限は " + std::to_string ((long long)NPCBRAIN_SCRIPT_MAX) + " バイト）";
		m_Stat.strLastError = strErr;
		LogError ("読み込み失敗", strErr);
		return false;
	}
	m_pL = lua_newstate (NpcAlloc, this);
	if (m_pL == NULL) {
		strErr = "Lua の状態を作れませんでした（メモリ不足）";
		m_Stat.strLastError = strErr;
		return false;
	}
	*(NpcBrain **)lua_getextraspace (m_pL) = this;
	lua_sethook (m_pL, NpcHook, LUA_MASKCOUNT, NPCBRAIN_HOOK_COUNT);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_LOAD_INSN_MAX;
	m_pObs = NULL;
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
		nRet = luaL_loadbufferx (m_pL, strScript.data (), strScript.size (), NPCBRAIN_CHUNK, "t");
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
	m_bHasDecide = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "pick_target");
	m_bHasPick = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "should_giveup");
	m_bHasGiveUp = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "pick_move");
	m_bHasMove = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "pick_magic");
	m_bHasMagic = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "battle_decide");
	m_bHasBattle = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "merc_pick_enemy");
	m_bHasMercPick = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "merc_giveup");
	m_bHasMercGiveUp = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "merc_use_item");
	m_bHasMercItem = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "merc_follow");
	m_bHasMercFollow = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "merc_approach");
	m_bHasMercApproach = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	lua_getglobal (m_pL, "merc_rejoin");
	m_bHasMercRejoin = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	for (int nHook = 0; s_apszGenericHooks[nHook] != NULL; nHook ++) {
		lua_getglobal (m_pL, s_apszGenericHooks[nHook]);
		if (lua_isfunction (m_pL, -1)) {
			m_bHasGeneric = true;
		}
		lua_pop (m_pL, 1);
	}
	if (!m_bHasDecide && !m_bHasPick && !m_bHasGiveUp && !m_bHasMove && !m_bHasMagic && !m_bHasBattle && !m_bHasMercPick && !m_bHasMercGiveUp && !m_bHasMercItem && !m_bHasGeneric && !m_bHasMercFollow && !m_bHasMercApproach && !m_bHasMercRejoin) {
		strErr = "フック関数がありません（村人の動きは function decide(obs) … end、敵の狙い選びは function pick_target(obs) … end、敵のあきらめは function should_giveup(obs) … end、敵の追う 1 歩は function pick_move(obs) … end、敵の特技の枠選びは function pick_magic(obs) … end、戦闘 1 の敵の戦い方は function battle_decide(obs) … end、傭兵の戦う相手選びは function merc_pick_enemy(obs) … end、傭兵のあきらめは function merc_giveup(obs) … end、傭兵の回復の道具は function merc_use_item(obs) … end、傭兵の雇い主へ近づく歩きは function merc_follow(obs) … end、傭兵の敵へ近づく歩きは function merc_approach(obs) … end、傭兵の列への入り直しは function merc_rejoin(obs) … end、迷路対戦の CPU は function maze_choose(obs) … end、SBOじゃんの CPU は function jan_discard(obs)・jan_claim(obs)・jan_tsumo(obs) … end 、土地取りすごろくの CPU の購入は function land_buy(obs) … end を書いてください）";
		m_Stat.strLastError = strErr;
		LogError ("読み込み失敗", strErr);
		Close ();
		return false;
	}
	lua_gc (m_pL, LUA_GCGEN, 0, 0);									/* 世代別（毎回の観測の表がすぐ捨てられるので速い） */
	m_Stat.bDisabled = false;
	m_Stat.strLastError.clear ();
	return true;
}

/* 観測の表を作ってスタックに積む（lua_pcall の中から呼ぶ。スクリプトは観測を保持・変更できるので、毎回独立した表を渡す） */
static void PushObs(lua_State *L, const NPCBRAINOBS &O, unsigned long dwDt)
{
	int i;

	lua_createtable (L, 0, 20);
	lua_pushinteger (L, O.nX);				lua_setfield (L, -2, "x");
	lua_pushinteger (L, O.nY);				lua_setfield (L, -2, "y");
	lua_pushinteger (L, O.nDir);			lua_setfield (L, -2, "dir");
	lua_pushinteger (L, O.nStartX);			lua_setfield (L, -2, "startX");
	lua_pushinteger (L, O.nStartY);			lua_setfield (L, -2, "startY");
	if (!O.bNoArea) {
		lua_pushinteger (L, O.nAreaX);		lua_setfield (L, -2, "areaX");
		lua_pushinteger (L, O.nAreaY);		lua_setfield (L, -2, "areaY");
	}
	if (O.bHasEffect) {
		lua_pushinteger (L, O.nEffect);		lua_setfield (L, -2, "effect");
		if (O.nEffectMax > 0) {
			lua_pushinteger (L, O.nEffectMax);	lua_setfield (L, -2, "effectMax");
		}
	}
	lua_pushinteger (L, O.nMapW);			lua_setfield (L, -2, "mapW");
	lua_pushinteger (L, O.nMapH);			lua_setfield (L, -2, "mapH");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
	lua_pushboolean (L, O.bPc ? 1 : 0);		lua_setfield (L, -2, "pc");
	lua_pushinteger (L, O.nPcDir);			lua_setfield (L, -2, "pcDir");
	lua_pushinteger (L, O.nRestLeftMs);		lua_setfield (L, -2, "restLeft");
	lua_pushinteger (L, O.nWalkLeft);		lua_setfield (L, -2, "walkLeft");
	if (O.nRouteCount >= 2) {
		lua_createtable (L, 0, 4);
		lua_pushinteger (L, O.nRouteMode);	lua_setfield (L, -2, "mode");
		lua_pushinteger (L, O.nRouteWait);	lua_setfield (L, -2, "wait");
		lua_createtable (L, O.nRouteCount, 0);
		for (i = 0; i < O.nRouteCount && i < NPCBRAIN_ROUTE_MAX; i ++) {
			lua_createtable (L, 0, 2);
			lua_pushinteger (L, O.anRouteX[i]);	lua_setfield (L, -2, "x");
			lua_pushinteger (L, O.anRouteY[i]);	lua_setfield (L, -2, "y");
			lua_rawseti (L, -2, i + 1);
		}
		lua_setfield (L, -2, "points");
		lua_setfield (L, -2, "route");
	}
}

/* この NPC の mem の表をスタックに積む（無ければ作る） */
static void PushMem(lua_State *L, lua_Integer nKey)
{
	lua_getfield (L, LUA_REGISTRYINDEX, "npcmem");
	lua_rawgeti (L, -1, nKey);
	if (lua_type (L, -1) != LUA_TTABLE) {
		lua_pop (L, 1);
		lua_newtable (L);
		lua_pushvalue (L, -1);
		lua_rawseti (L, -3, nKey);
	}
	lua_remove (L, -2);												/* npcmem の表を外す */
}

/* lua_pcall の中で動く本体：観測を作る → mem を付ける → decide を呼ぶ → 返り値を (kind, dir, ms) の 3 つの整数にして返す */
static int RunDecide(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	const NPCBRAINOBS &O = *pBrain->m_pObs;
	lua_Integer nKey = (lua_Integer)pBrain->m_dwKey;
	const char *pszKind;
	int bOk = 0;
	lua_Integer nDir = 0, nMs = 0, nEffect = 0;
	int nKind, nAllow = pBrain->m_nAllow;

	lua_getglobal (L, "decide");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "decide が関数ではなくなっています（上書きしていませんか）");
	}
	PushObs (L, O, pBrain->m_dwDt);
	PushMem (L, nKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_type (L, -1) != LUA_TTABLE) {
		return luaL_error (L, "decide が命令を返しませんでした（return step(DIR.RIGHT) ・ return face(DIR.UP) ・ return wait(1000) ・ return effect(3) のどれかを書いてください）");
	}
	if (lua_getfield (L, -1, "kind") != LUA_TSTRING) {
		return luaL_error (L, "decide が返した値は命令ではありません（step(…)・face(…)・wait(…)・effect(…) を return してください）");
	}
	pszKind = lua_tostring (L, -1);
	if (strcmp (pszKind, "step") == 0) {
		nKind = NPCCMD_STEP;
	} else if (strcmp (pszKind, "face") == 0) {
		nKind = NPCCMD_FACE;
	} else if (strcmp (pszKind, "wait") == 0) {
		nKind = NPCCMD_WAIT;
	} else if (strcmp (pszKind, "effect") == 0) {
		nKind = NPCCMD_EFFECT;
	} else {
		return luaL_error (L, "知らない命令です: %s（step・face・wait・effect のどれか）", pszKind);
	}
	/* この NPC の種別で使えない命令は不正（村人は step・face・wait、動かない NPC は face・wait・effect、止まるかランダムは effect・wait） */
	{
		int nBit = (nKind == NPCCMD_STEP) ? NPCALLOW_STEP : (nKind == NPCCMD_FACE) ? NPCALLOW_FACE : (nKind == NPCCMD_WAIT) ? NPCALLOW_WAIT : NPCALLOW_EFFECT;

		if ((nAllow & nBit) == 0) {
			std::string strOk;

			if (nAllow & NPCALLOW_STEP)		strOk += (strOk.empty () ? "" : "・") + std::string ("step");
			if (nAllow & NPCALLOW_FACE)		strOk += (strOk.empty () ? "" : "・") + std::string ("face");
			if (nAllow & NPCALLOW_WAIT)		strOk += (strOk.empty () ? "" : "・") + std::string ("wait");
			if (nAllow & NPCALLOW_EFFECT)	strOk += (strOk.empty () ? "" : "・") + std::string ("effect");
			return luaL_error (L, "この種別の NPC では %s は使えません（使えるのは %s だけ）", pszKind, strOk.c_str ());
		}
	}
	if (nKind == NPCCMD_EFFECT) {
		lua_getfield (L, -2, "n");
		nEffect = lua_tointegerx (L, -1, &bOk);
		if (!bOk || (nEffect < 0) || (nEffect > NPCEFFECT_MAX)) {
			return luaL_error (L, "effect の番号は 0〜%d の整数で指定してください（例: effect(3)）", (int)NPCEFFECT_MAX);
		}
	} else if (nKind != NPCCMD_WAIT) {
		lua_getfield (L, -2, "dir");
		nDir = lua_tointegerx (L, -1, &bOk);						/* 3・3.0・"3" は通る。2.5・nil は通らない */
		if (!bOk || (nDir < 0) || (nDir > 3)) {
			return luaL_error (L, "%s の向きは 0〜3 の整数で指定してください（DIR.UP・DIR.DOWN・DIR.LEFT・DIR.RIGHT）", pszKind);
		}
	} else {
		lua_getfield (L, -2, "ms");
		nMs = lua_tointegerx (L, -1, &bOk);
		if (!bOk) {
			double d = lua_tonumber (L, -1);						/* wait(1.5 * 1000) のような小数は切り捨てる */
			if (lua_isnumber (L, -1) && (d >= 0) && (d <= 1e9)) {
				nMs = (lua_Integer)d;
				bOk = 1;
			}
		}
		if (!bOk) {
			return luaL_error (L, "wait はミリ秒の数で指定してください（例: wait(1000)）");
		}
		if (nMs < 0) {
			nMs = 0;
		}
		if (nMs > NPCBRAIN_WAIT_MAX) {
			nMs = NPCBRAIN_WAIT_MAX;
		}
	}
	lua_pushinteger (L, nKind);
	lua_pushinteger (L, nDir);
	lua_pushinteger (L, nMs);
	lua_pushinteger (L, nEffect);
	return 4;
}

/* 同じ NPC の前回からの経過（ミリ秒）を返し、今回の時刻を覚える。初回は 0。時計は 32 ビットで回るので引き算は 32 ビットで行い、
   戻った時計（負になる差）は 0 にする */
unsigned long NpcBrain::TakeDt(std::map<unsigned long, unsigned long> &mapLast, unsigned long dwKey, unsigned long dwNow)
{
	std::map<unsigned long, unsigned long>::iterator it = mapLast.find (dwKey);
	unsigned long dwDt = 0;

	if (it != mapLast.end ()) {
		unsigned int dwDiff = (unsigned int)((unsigned int)dwNow - (unsigned int)it->second);

		dwDt = (dwDiff <= 0x7FFFFFFFU) ? (unsigned long)dwDiff : 0;
	}
	mapLast[dwKey] = dwNow;
	return dwDt;
}

bool NpcBrain::Decide(unsigned long dwKey, const NPCBRAINOBS &Obs, NPCBRAINCMD &Cmd, std::string &strErr, int nAllow)
{
	int nRet;

	Cmd.nKind = NPCCMD_WAIT;
	Cmd.nDir = 0;
	Cmd.nWaitMs = 0;
	Cmd.nEffect = 0;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasDecide) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasDecide ? "頭脳が使えません" : "decide 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pObs = &Obs;
	m_dwKey = dwKey;
	m_nAllow = nAllow;
	m_dwDt = TakeDt (m_mapLastDecide, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunDecide);
	nRet = lua_pcall (m_pL, 0, 4, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pObs = NULL;
	if (m_nInsn > m_Stat.nInsnMax) {
		m_Stat.nInsnMax = (int)m_nInsn;
	}
	if ((int)m_nMemMax > m_Stat.nMemMax) {
		m_Stat.nMemMax = (int)m_nMemMax;
	}
	if (nRet == LUA_OK) {
		Cmd.nKind = (int)lua_tointeger (m_pL, 1);
		Cmd.nDir = (int)lua_tointeger (m_pL, 2);
		Cmd.nWaitMs = (int)lua_tointeger (m_pL, 3);
		Cmd.nEffect = (int)lua_tointeger (m_pL, 4);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	/* 失敗：その NPC の記憶は捨てる（壊れた・大きすぎる記憶を引きずらない）。呼び側が退避する */
	lua_settop (m_pL, 0);
	Forget (dwKey);
	m_Stat.nErrors ++;
	m_Stat.strLastError = strErr;
	m_nFailRun ++;
	LogError ("判断に失敗（今までの動きへ退避）", strErr);
	if (m_nFailRun >= NPCBRAIN_SCRIPT_FAIL_MAX) {
		m_Stat.bDisabled = true;
		LogError ("失敗が続いたので、このスクリプトは使いません（書き直すと使えます）", strErr, true);
	}
	return false;
}

/* ------------------------------------------------------------------------- */
/* 敵の狙い選び（pick_target）												 */
/* ------------------------------------------------------------------------- */

/* 観測の表を作ってスタックに積む（lua_pcall の中から呼ぶ） */
static void PushPickObs(lua_State *L, const NPCPICKOBS &O, unsigned long dwDt)
{
	size_t i;

	lua_createtable (L, 0, 16);
	lua_pushinteger (L, O.nX);				lua_setfield (L, -2, "x");
	lua_pushinteger (L, O.nY);				lua_setfield (L, -2, "y");
	lua_pushinteger (L, O.nDir);			lua_setfield (L, -2, "dir");
	lua_pushinteger (L, O.nStartX);			lua_setfield (L, -2, "startX");
	lua_pushinteger (L, O.nStartY);			lua_setfield (L, -2, "startY");
	lua_pushinteger (L, O.nSearchCx);		lua_setfield (L, -2, "searchCx");
	lua_pushinteger (L, O.nSearchCy);		lua_setfield (L, -2, "searchCy");
	lua_pushinteger (L, O.nHP);				lua_setfield (L, -2, "hp");
	lua_pushinteger (L, O.nHPMax);			lua_setfield (L, -2, "hpMax");
	lua_pushinteger (L, O.nMapW);			lua_setfield (L, -2, "mapW");
	lua_pushinteger (L, O.nMapH);			lua_setfield (L, -2, "mapH");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
	lua_createtable (L, (int)O.aCand.size (), 0);
	for (i = 0; i < O.aCand.size (); i ++) {
		const NPCPICKCAND &C = O.aCand[i];

		lua_createtable (L, 0, 8);
		lua_pushinteger (L, (lua_Integer)C.dwID);	lua_setfield (L, -2, "id");
		lua_pushinteger (L, C.nX);					lua_setfield (L, -2, "x");
		lua_pushinteger (L, C.nY);					lua_setfield (L, -2, "y");
		lua_pushinteger (L, C.nDist);				lua_setfield (L, -2, "dist");
		lua_pushinteger (L, C.nHP);					lua_setfield (L, -2, "hp");
		lua_pushinteger (L, C.nHPMax);				lua_setfield (L, -2, "hpMax");
		lua_pushboolean (L, C.bCurrent ? 1 : 0);	lua_setfield (L, -2, "current");
		lua_pushboolean (L, C.bMerc ? 1 : 0);		lua_setfield (L, -2, "merc");
		lua_rawseti (L, -2, (lua_Integer)i + 1);
	}
	lua_setfield (L, -2, "candidates");
}

/* lua_pcall の中で動く本体：観測を作る → mem を付ける → pick_target を呼ぶ → 返り値（候補の id か nil）を整数 1 つにして返す（nil は -1） */
static int RunPick(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	const NPCPICKOBS &O = *pBrain->m_pPickObs;
	int bOk = 0;
	lua_Integer nId;
	size_t i;

	lua_getglobal (L, "pick_target");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "pick_target が関数ではなくなっています（上書きしていませんか）");
	}
	PushPickObs (L, O, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, -1);
		return 1;
	}
	nId = lua_tointegerx (L, -1, &bOk);
	if ((lua_type (L, -1) != LUA_TNUMBER) || !bOk) {
		return luaL_error (L, "pick_target は候補の id（整数）か nil（狙わない）を return してください");
	}
	for (i = 0; i < O.aCand.size (); i ++) {
		if ((lua_Integer)O.aCand[i].dwID == nId) {
			lua_pushinteger (L, nId);
			return 1;
		}
	}
	return luaL_error (L, "pick_target が返した id（%d）は候補にありません（obs.candidates[n].id を返してください）", (int)nId);
}

bool NpcBrain::PickTarget(unsigned long dwKey, const NPCPICKOBS &Obs, unsigned long &dwPickID, std::string &strErr)
{
	int nRet;

	dwPickID = (unsigned long)-1;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasPick) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasPick ? "頭脳が使えません" : "pick_target 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pPickObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastPick, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunPick);
	nRet = lua_pcall (m_pL, 0, 1, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pPickObs = NULL;
	if (m_nInsn > m_Stat.nInsnMax) {
		m_Stat.nInsnMax = (int)m_nInsn;
	}
	if ((int)m_nMemMax > m_Stat.nMemMax) {
		m_Stat.nMemMax = (int)m_nMemMax;
	}
	if (nRet == LUA_OK) {
		lua_Integer n = lua_tointeger (m_pL, 1);

		dwPickID = (n < 0) ? (unsigned long)-1 : (unsigned long)n;
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	/* 失敗：その NPC の記憶は捨てる。呼び側が今までの C++ の選び方へ退避する */
	lua_settop (m_pL, 0);
	Forget (dwKey);
	m_Stat.nErrors ++;
	m_Stat.strLastError = strErr;
	m_nFailRun ++;
	LogError ("狙い選びに失敗（今までの選び方へ退避）", strErr);
	if (m_nFailRun >= NPCBRAIN_SCRIPT_FAIL_MAX) {
		m_Stat.bDisabled = true;
		LogError ("失敗が続いたので、このスクリプトは使いません（書き直すと使えます）", strErr, true);
	}
	return false;
}

/* ------------------------------------------------------------------------- */
/* 敵のあきらめ（should_giveup）												 */
/* ------------------------------------------------------------------------- */

static void PushGiveUpObs(lua_State *L, const NPCGIVEUPOBS &O, unsigned long dwDt)
{
	static const char *s_apszReason[] = { NULL, "lost", "leash", "stuck" };

	lua_createtable (L, 0, 20);
	if ((O.nReason > 0) && (O.nReason <= 3)) {
		lua_pushstring (L, s_apszReason[O.nReason]);
		lua_setfield (L, -2, "reason");
	}
	lua_pushinteger (L, O.nLostMs);			lua_setfield (L, -2, "lostMs");
	lua_pushinteger (L, O.nStuckMs);		lua_setfield (L, -2, "stuckMs");
	lua_pushinteger (L, O.nDistX);			lua_setfield (L, -2, "distX");
	lua_pushinteger (L, O.nDistY);			lua_setfield (L, -2, "distY");
	lua_pushinteger (L, O.nHomeDistX);		lua_setfield (L, -2, "homeDistX");
	lua_pushinteger (L, O.nHomeDistY);		lua_setfield (L, -2, "homeDistY");
	lua_pushinteger (L, O.nAreaX);			lua_setfield (L, -2, "areaX");
	lua_pushinteger (L, O.nAreaY);			lua_setfield (L, -2, "areaY");
	lua_pushinteger (L, O.nSearchCx);		lua_setfield (L, -2, "searchCx");
	lua_pushinteger (L, O.nSearchCy);		lua_setfield (L, -2, "searchCy");
	lua_pushinteger (L, (lua_Integer)O.dwTargetID);	lua_setfield (L, -2, "targetId");
	lua_pushinteger (L, O.nHpPct);			lua_setfield (L, -2, "hpPct");
	lua_pushinteger (L, O.nTargetHpPct);	lua_setfield (L, -2, "targetHpPct");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
}

/* lua_pcall の中で動く本体：観測を作る → mem を付ける → should_giveup を呼ぶ → 返り値（true=1 false=0 nil=-1）を整数 1 つにして返す */
static int RunGiveUp(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	const NPCGIVEUPOBS &O = *pBrain->m_pGiveUpObs;

	lua_getglobal (L, "should_giveup");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "should_giveup が関数ではなくなっています（上書きしていませんか）");
	}
	PushGiveUpObs (L, O, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, -1);
		return 1;
	}
	if (lua_type (L, -1) != LUA_TBOOLEAN) {
		return luaL_error (L, "should_giveup は true（あきらめる）・false（続ける）・nil（既定どおり）のどれかを return してください");
	}
	lua_pushinteger (L, lua_toboolean (L, -1) ? 1 : 0);
	return 1;
}

bool NpcBrain::ShouldGiveUp(unsigned long dwKey, const NPCGIVEUPOBS &Obs, int &nAnswer, std::string &strErr)
{
	int nRet;

	nAnswer = -1;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasGiveUp) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasGiveUp ? "頭脳が使えません" : "should_giveup 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pGiveUpObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastGiveUp, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunGiveUp);
	nRet = lua_pcall (m_pL, 0, 1, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pGiveUpObs = NULL;
	if (m_nInsn > m_Stat.nInsnMax) {
		m_Stat.nInsnMax = (int)m_nInsn;
	}
	if ((int)m_nMemMax > m_Stat.nMemMax) {
		m_Stat.nMemMax = (int)m_nMemMax;
	}
	if (nRet == LUA_OK) {
		nAnswer = (int)lua_tointeger (m_pL, 1);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	/* 失敗：その NPC の記憶は捨てる。呼び側が C++ の既定の判断へ退避する */
	lua_settop (m_pL, 0);
	Forget (dwKey);
	m_Stat.nErrors ++;
	m_Stat.strLastError = strErr;
	m_nFailRun ++;
	LogError ("あきらめ判断に失敗（今までの判断へ退避）", strErr);
	if (m_nFailRun >= NPCBRAIN_SCRIPT_FAIL_MAX) {
		m_Stat.bDisabled = true;
		LogError ("失敗が続いたので、このスクリプトは使いません（書き直すと使えます）", strErr, true);
	}
	return false;
}

/* ------------------------------------------------------------------------- */
/* 敵の追う 1 歩（pick_move）													 */
/* ------------------------------------------------------------------------- */

static void PushMoveObs(lua_State *L, const NPCMOVEOBS &O, unsigned long dwDt)
{
	int i;

	lua_createtable (L, 0, 14);
	lua_pushinteger (L, O.nX);				lua_setfield (L, -2, "x");
	lua_pushinteger (L, O.nY);				lua_setfield (L, -2, "y");
	lua_pushinteger (L, O.nDir);			lua_setfield (L, -2, "dir");
	lua_pushinteger (L, O.nDX);				lua_setfield (L, -2, "dx");
	lua_pushinteger (L, O.nDY);				lua_setfield (L, -2, "dy");
	lua_pushinteger (L, O.nMainDir);		lua_setfield (L, -2, "mainDir");
	lua_pushinteger (L, O.nSubDir);			lua_setfield (L, -2, "subDir");
	lua_createtable (L, 4, 0);												/* canStep[0..3]（DIR.* で引く） */
	for (i = 0; i < 4; i ++) {
		lua_pushboolean (L, O.abCanStep[i] ? 1 : 0);
		lua_rawseti (L, -2, i);
	}
	lua_setfield (L, -2, "canStep");
	lua_pushboolean (L, O.bDetour ? 1 : 0);	lua_setfield (L, -2, "detour");
	lua_pushinteger (L, (lua_Integer)O.dwTargetID);	lua_setfield (L, -2, "targetId");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
}

/* lua_pcall の中で動く本体：観測を作る → mem を付ける → pick_move を呼ぶ → 返り値（向き 0〜3・WAIT=4・nil=-1）を整数 1 つにして返す */
static int RunMove(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	int bOk = 0;
	lua_Integer nDir;

	lua_getglobal (L, "pick_move");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "pick_move が関数ではなくなっています（上書きしていませんか）");
	}
	PushMoveObs (L, *pBrain->m_pMoveObs, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, NPCMOVE_ANS_NIL);
		return 1;
	}
	if (lua_type (L, -1) == LUA_TTABLE) {
		/* WAIT（wait(…) の命令）＝この回は歩かない */
		if ((lua_getfield (L, -1, "kind") == LUA_TSTRING) && (strcmp (lua_tostring (L, -1), "wait") == 0)) {
			lua_pushinteger (L, NPCMOVE_ANS_WAIT);
			return 1;
		}
		return luaL_error (L, "pick_move は向き（DIR.UP など 0〜3）・WAIT・nil のどれかを return してください（step(…)・face(…) は使えません）");
	}
	nDir = lua_tointegerx (L, -1, &bOk);
	if ((lua_type (L, -1) != LUA_TNUMBER) || !bOk || (nDir < 0) || (nDir > 3)) {
		return luaL_error (L, "pick_move は向き（DIR.UP・DIR.DOWN・DIR.LEFT・DIR.RIGHT の 0〜3）・WAIT・nil のどれかを return してください");
	}
	lua_pushinteger (L, nDir);
	return 1;
}

bool NpcBrain::PickMove(unsigned long dwKey, NPCMOVEOBS &Obs, int &nAnswer, std::string &strErr)
{
	int nRet;

	nAnswer = NPCMOVE_ANS_NIL;
	Obs.bPathCalled = false;
	Obs.nPathDir = -1;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasMove) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasMove ? "頭脳が使えません" : "pick_move 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pMoveObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastMove, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunMove);
	nRet = lua_pcall (m_pL, 0, 1, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pMoveObs = NULL;
	if (m_nInsn > m_Stat.nInsnMax) {
		m_Stat.nInsnMax = (int)m_nInsn;
	}
	if ((int)m_nMemMax > m_Stat.nMemMax) {
		m_Stat.nMemMax = (int)m_nMemMax;
	}
	if (nRet == LUA_OK) {
		nAnswer = (int)lua_tointeger (m_pL, 1);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	/* 失敗：その NPC の記憶は捨てる。呼び側が C++ の既定の動きへ退避する */
	lua_settop (m_pL, 0);
	Forget (dwKey);
	m_Stat.nErrors ++;
	m_Stat.strLastError = strErr;
	m_nFailRun ++;
	LogError ("追う歩きの判断に失敗（今までの動きへ退避）", strErr);
	if (m_nFailRun >= NPCBRAIN_SCRIPT_FAIL_MAX) {
		m_Stat.bDisabled = true;
		LogError ("失敗が続いたので、このスクリプトは使いません（書き直すと使えます）", strErr, true);
	}
	return false;
}

/* ------------------------------------------------------------------------- */
/* 敵の特技の枠選び（pick_magic）												 */
/* ------------------------------------------------------------------------- */

static void PushMagicObs(lua_State *L, const NPCMAGICOBS &O, unsigned long dwDt)
{
	int i;

	lua_createtable (L, 0, 14);
	lua_createtable (L, NPCMAGIC_SLOTS, 0);									/* slots[1..16]（slot は 0〜15） */
	for (i = 0; i < NPCMAGIC_SLOTS; i ++) {
		lua_createtable (L, 0, 5);
		lua_pushinteger (L, O.aSlot[i].nSlot);		lua_setfield (L, -2, "slot");
		lua_pushinteger (L, O.aSlot[i].nID);		lua_setfield (L, -2, "id");
		lua_pushboolean (L, O.aSlot[i].bHeal ? 1 : 0);		lua_setfield (L, -2, "heal");
		lua_pushboolean (L, O.aSlot[i].bNeedHeal ? 1 : 0);	lua_setfield (L, -2, "needHeal");
		lua_pushboolean (L, O.aSlot[i].bReach ? 1 : 0);		lua_setfield (L, -2, "reach");
		lua_rawseti (L, -2, i + 1);
	}
	lua_setfield (L, -2, "slots");
	lua_pushboolean (L, O.bRange ? 1 : 0);	lua_setfield (L, -2, "range");
	lua_pushinteger (L, O.nHpPct);			lua_setfield (L, -2, "hpPct");
	lua_pushinteger (L, O.nManaPct);		lua_setfield (L, -2, "manaPct");
	lua_pushinteger (L, O.nTargetHpPct);	lua_setfield (L, -2, "targetHpPct");
	lua_pushinteger (L, (lua_Integer)O.dwTargetID);	lua_setfield (L, -2, "targetId");
	lua_pushinteger (L, O.nDistance);		lua_setfield (L, -2, "distance");
	lua_pushinteger (L, O.nAllyHpMinPct);	lua_setfield (L, -2, "allyHpMinPct");
	lua_pushinteger (L, O.nDefaultSlot);	lua_setfield (L, -2, "defaultSlot");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
}

/* lua_pcall の中で動く本体：観測を作る → mem を付ける → pick_magic を呼ぶ → 返り値を検める（枠 0〜15・NONE=-1・nil=-2）。不正な枠はエラー（defaultSlot と同じ枠は検めずに通す） */
static int RunMagic(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	const NPCMAGICOBS &O = *pBrain->m_pMagicObs;
	int bOk = 0;
	lua_Integer nSlot;
	const NPCMAGICSLOT *pSlot;

	lua_getglobal (L, "pick_magic");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "pick_magic が関数ではなくなっています（上書きしていませんか）");
	}
	PushMagicObs (L, O, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, NPCMAGIC_ANS_NIL);
		return 1;
	}
	if (lua_type (L, -1) == LUA_TTABLE) {
		/* NONE＝特技を使わず普通に殴る */
		if ((lua_getfield (L, -1, "kind") == LUA_TSTRING) && (strcmp (lua_tostring (L, -1), "none") == 0)) {
			lua_pushinteger (L, NPCMAGIC_ANS_NONE);
			return 1;
		}
		return luaL_error (L, "pick_magic は枠番号（0〜15）・NONE・nil のどれかを return してください（step(…)・wait(…) などは使えません）");
	}
	nSlot = lua_tointegerx (L, -1, &bOk);
	if ((lua_type (L, -1) != LUA_TNUMBER) || !bOk || (nSlot < 0) || (nSlot >= NPCMAGIC_SLOTS)) {
		return luaL_error (L, "pick_magic は枠番号（0〜15）・NONE・nil のどれかを return してください");
	}
	if (nSlot == O.nDefaultSlot) {
		/* C++ の既定の結果そのもの（defaultSlot）はそのまま通す（既定には、離れた番でも HP が少ない時は回復系を選ぶ等、下の検めに掛かる結果も含まれる。使えるかは呼び側の実行時の判定） */
		lua_pushinteger (L, nSlot);
		return 1;
	}
	pSlot = &O.aSlot[nSlot];
	if (pSlot->nID == 0) {
		return luaL_error (L, "pick_magic が空の枠 %d を返しました（obs.slots の id が 0 の枠は使えません）", (int)nSlot);
	}
	if (O.bRange && (pSlot->bHeal || !pSlot->bReach)) {
		return luaL_error (L, "pick_magic が、離れた相手に届かない枠 %d を返しました（obs.range の時は reach が true の枠だけ）", (int)nSlot);
	}
	if (pSlot->bHeal && !pSlot->bNeedHeal) {
		return luaL_error (L, "pick_magic が、回復が要らないのに回復系の枠 %d を返しました（needHeal が true の時だけ）", (int)nSlot);
	}
	lua_pushinteger (L, nSlot);
	return 1;
}

bool NpcBrain::PickMagic(unsigned long dwKey, const NPCMAGICOBS &Obs, int &nAnswer, std::string &strErr)
{
	int nRet;

	nAnswer = NPCMAGIC_ANS_NIL;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasMagic) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasMagic ? "頭脳が使えません" : "pick_magic 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pMagicObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastMagic, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunMagic);
	nRet = lua_pcall (m_pL, 0, 1, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pMagicObs = NULL;
	if (m_nInsn > m_Stat.nInsnMax) {
		m_Stat.nInsnMax = (int)m_nInsn;
	}
	if ((int)m_nMemMax > m_Stat.nMemMax) {
		m_Stat.nMemMax = (int)m_nMemMax;
	}
	if (nRet == LUA_OK) {
		nAnswer = (int)lua_tointeger (m_pL, 1);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	/* 失敗：その NPC の記憶は捨てる。呼び側が C++ の既定の選び方の結果へ退避する */
	lua_settop (m_pL, 0);
	Forget (dwKey);
	m_Stat.nErrors ++;
	m_Stat.strLastError = strErr;
	m_nFailRun ++;
	LogError ("特技の枠選びに失敗（今までの選び方へ退避）", strErr);
	if (m_nFailRun >= NPCBRAIN_SCRIPT_FAIL_MAX) {
		m_Stat.bDisabled = true;
		LogError ("失敗が続いたので、このスクリプトは使いません（書き直すと使えます）", strErr, true);
	}
	return false;
}

/* ------------------------------------------------------------------------- */
/* 戦闘 1 の敵の戦い方（battle_decide）											 */
/* ------------------------------------------------------------------------- */

static void PushBattleObs(lua_State *L, const NPCBATTLEOBS &O, unsigned long dwDt)
{
	static const char *s_apszAct[] = { "end", "continue", "face" };

	lua_createtable (L, 0, 18);
	lua_pushinteger (L, O.nX);				lua_setfield (L, -2, "x");
	lua_pushinteger (L, O.nY);				lua_setfield (L, -2, "y");
	lua_pushinteger (L, O.nDir);			lua_setfield (L, -2, "dir");
	lua_pushinteger (L, (lua_Integer)O.dwTargetID);	lua_setfield (L, -2, "targetId");
	lua_pushboolean (L, O.bTargetAdjacent ? 1 : 0);	lua_setfield (L, -2, "targetAdjacent");
	lua_pushinteger (L, O.nDX);				lua_setfield (L, -2, "dx");
	lua_pushinteger (L, O.nDY);				lua_setfield (L, -2, "dy");
	lua_pushinteger (L, O.nLostMs);			lua_setfield (L, -2, "lostMs");
	lua_pushinteger (L, O.nHpPct);			lua_setfield (L, -2, "hpPct");
	lua_pushinteger (L, O.nTargetHpPct);	lua_setfield (L, -2, "targetHpPct");
	lua_pushstring (L, s_apszAct[(O.nDefaultAction >= 0 && O.nDefaultAction <= 2) ? O.nDefaultAction : 1]);
	lua_setfield (L, -2, "defaultAction");
	lua_pushinteger (L, O.nDefaultDir);		lua_setfield (L, -2, "defaultDir");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
}

/* lua_pcall の中で動く本体：観測を作る → mem を付ける → battle_decide を呼ぶ → 返り値を（答え・向き）の 2 つの整数にして返す */
static int RunBattle(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	const char *pszKind;
	int bOk = 0;
	lua_Integer nDir;

	lua_getglobal (L, "battle_decide");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "battle_decide が関数ではなくなっています（上書きしていませんか）");
	}
	PushBattleObs (L, *pBrain->m_pBattleObs, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, NPCBATTLE_ANS_NIL);
		lua_pushinteger (L, -1);
		return 2;
	}
	if ((lua_type (L, -1) != LUA_TTABLE) || (lua_getfield (L, -1, "kind") != LUA_TSTRING)) {
		return luaL_error (L, "battle_decide は END・CONTINUE・face(向き)・nil のどれかを return してください");
	}
	pszKind = lua_tostring (L, -1);
	if (strcmp (pszKind, "end") == 0) {
		lua_pushinteger (L, NPCBATTLE_ANS_END);
		lua_pushinteger (L, -1);
		return 2;
	}
	if (strcmp (pszKind, "continue") == 0) {
		lua_pushinteger (L, NPCBATTLE_ANS_CONTINUE);
		lua_pushinteger (L, -1);
		return 2;
	}
	if (strcmp (pszKind, "face") == 0) {
		lua_getfield (L, -2, "dir");
		nDir = lua_tointegerx (L, -1, &bOk);
		if (!bOk || (nDir < 0) || (nDir > 3)) {
			return luaL_error (L, "face の向きは 0〜3 の整数で指定してください（DIR.UP・DIR.DOWN・DIR.LEFT・DIR.RIGHT）");
		}
		lua_pushinteger (L, NPCBATTLE_ANS_FACE);
		lua_pushinteger (L, nDir);
		return 2;
	}
	return luaL_error (L, "battle_decide は END・CONTINUE・face(向き)・nil のどれかを return してください（戦闘 1 の敵は追いかけないので step・wait は使えません）");
}

bool NpcBrain::BattleDecide(unsigned long dwKey, const NPCBATTLEOBS &Obs, int &nAnswer, int &nDir, std::string &strErr)
{
	int nRet;

	nAnswer = NPCBATTLE_ANS_NIL;
	nDir = -1;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasBattle) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasBattle ? "頭脳が使えません" : "battle_decide 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pBattleObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastBattle, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunBattle);
	nRet = lua_pcall (m_pL, 0, 2, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pBattleObs = NULL;
	if (m_nInsn > m_Stat.nInsnMax) {
		m_Stat.nInsnMax = (int)m_nInsn;
	}
	if ((int)m_nMemMax > m_Stat.nMemMax) {
		m_Stat.nMemMax = (int)m_nMemMax;
	}
	if (nRet == LUA_OK) {
		nAnswer = (int)lua_tointeger (m_pL, 1);
		nDir = (int)lua_tointeger (m_pL, 2);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	/* 失敗：その NPC の記憶は捨てる。呼び側が C++ の既定の判断へ退避する */
	lua_settop (m_pL, 0);
	Forget (dwKey);
	m_Stat.nErrors ++;
	m_Stat.strLastError = strErr;
	m_nFailRun ++;
	LogError ("戦い方の判断に失敗（今までの判断へ退避）", strErr);
	if (m_nFailRun >= NPCBRAIN_SCRIPT_FAIL_MAX) {
		m_Stat.bDisabled = true;
		LogError ("失敗が続いたので、このスクリプトは使いません（書き直すと使えます）", strErr, true);
	}
	return false;
}

/* ------------------------------------------------------------------------- */
/* 傭兵（merc_pick_enemy・merc_giveup・merc_use_item。段階 3c）				 */
/* ------------------------------------------------------------------------- */

static void PushMercPickObs(lua_State *L, const NPCMERCPICKOBS &O, unsigned long dwDt)
{
	size_t i;

	lua_createtable (L, 0, 16);
	lua_pushinteger (L, O.nX);				lua_setfield (L, -2, "x");
	lua_pushinteger (L, O.nY);				lua_setfield (L, -2, "y");
	lua_pushinteger (L, O.nDir);			lua_setfield (L, -2, "dir");
	lua_pushinteger (L, O.nOwnerX);			lua_setfield (L, -2, "ownerX");
	lua_pushinteger (L, O.nOwnerY);			lua_setfield (L, -2, "ownerY");
	lua_pushinteger (L, O.nHpPct);			lua_setfield (L, -2, "hpPct");
	lua_pushinteger (L, O.nOwnerHpPct);		lua_setfield (L, -2, "ownerHpPct");
	lua_pushinteger (L, O.nMapW);			lua_setfield (L, -2, "mapW");
	lua_pushinteger (L, O.nMapH);			lua_setfield (L, -2, "mapH");
	lua_pushinteger (L, O.nDefaultID);		lua_setfield (L, -2, "defaultId");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
	lua_createtable (L, (int)O.aCand.size (), 0);
	for (i = 0; i < O.aCand.size (); i ++) {
		const NPCMERCCAND &C = O.aCand[i];

		lua_createtable (L, 0, 10);
		lua_pushinteger (L, (lua_Integer)C.dwID);	lua_setfield (L, -2, "id");
		lua_pushinteger (L, C.nX);					lua_setfield (L, -2, "x");
		lua_pushinteger (L, C.nY);					lua_setfield (L, -2, "y");
		lua_pushinteger (L, C.nDist);				lua_setfield (L, -2, "dist");
		lua_pushinteger (L, C.nDistOwner);			lua_setfield (L, -2, "distOwner");
		lua_pushinteger (L, C.nHP);					lua_setfield (L, -2, "hp");
		lua_pushinteger (L, C.nHPMax);				lua_setfield (L, -2, "hpMax");
		lua_pushboolean (L, C.bTargetsOwner ? 1 : 0);	lua_setfield (L, -2, "targetsOwner");
		lua_pushboolean (L, C.bTargetsMe ? 1 : 0);		lua_setfield (L, -2, "targetsMe");
		lua_pushboolean (L, C.bOwnerTargets ? 1 : 0);	lua_setfield (L, -2, "ownerTargets");
		lua_rawseti (L, -2, (lua_Integer)i + 1);
	}
	lua_setfield (L, -2, "candidates");
}

/* 本体：観測を作る → mem を付ける → merc_pick_enemy を呼ぶ → 返り値を検める（敵の id・NONE=-1・nil=-2）。候補にある id か、既定と同じ id だけ通す */
static int RunMercPick(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	const NPCMERCPICKOBS &O = *pBrain->m_pMercPickObs;
	int bOk = 0;
	lua_Integer nId;
	size_t i;

	lua_getglobal (L, "merc_pick_enemy");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "merc_pick_enemy が関数ではなくなっています（上書きしていませんか）");
	}
	PushMercPickObs (L, O, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, NPCMERC_ANS_NIL);
		return 1;
	}
	if (lua_type (L, -1) == LUA_TTABLE) {
		if ((lua_getfield (L, -1, "kind") == LUA_TSTRING) && (strcmp (lua_tostring (L, -1), "none") == 0)) {
			lua_pushinteger (L, NPCMERC_ANS_NONE);
			return 1;
		}
		return luaL_error (L, "merc_pick_enemy は候補の id（整数）・NONE・nil のどれかを return してください（step(…)・wait(…) などは使えません）");
	}
	nId = lua_tointegerx (L, -1, &bOk);
	if ((lua_type (L, -1) != LUA_TNUMBER) || !bOk || (nId < 0)) {
		return luaL_error (L, "merc_pick_enemy は候補の id（整数）・NONE・nil のどれかを return してください");
	}
	if (nId == O.nDefaultID) {
		lua_pushinteger (L, nId);
		return 1;
	}
	for (i = 0; i < O.aCand.size (); i ++) {
		if ((lua_Integer)O.aCand[i].dwID == nId) {
			lua_pushinteger (L, nId);
			return 1;
		}
	}
	return luaL_error (L, "merc_pick_enemy が返した id（%d）は候補にありません（obs.candidates[n].id を返してください）", (int)nId);
}

/* 傭兵のフックが失敗した時の共通の後始末（記憶を捨てて数える。続けて失敗したらスクリプトを止める） */
#define NPC_MERC_FAIL(pszWhat) \
	lua_settop (m_pL, 0); \
	Forget (dwKey); \
	m_Stat.nErrors ++; \
	m_Stat.strLastError = strErr; \
	m_nFailRun ++; \
	LogError (pszWhat, strErr); \
	if (m_nFailRun >= NPCBRAIN_SCRIPT_FAIL_MAX) { \
		m_Stat.bDisabled = true; \
		LogError ("失敗が続いたので、このスクリプトは使いません（書き直すと使えます）", strErr, true); \
	} \
	return false;

#define NPC_MERC_STAT() \
	if (m_nInsn > m_Stat.nInsnMax) { \
		m_Stat.nInsnMax = (int)m_nInsn; \
	} \
	if ((int)m_nMemMax > m_Stat.nMemMax) { \
		m_Stat.nMemMax = (int)m_nMemMax; \
	}

bool NpcBrain::MercPickEnemy(unsigned long dwKey, const NPCMERCPICKOBS &Obs, int &nAnswer, std::string &strErr)
{
	int nRet;

	nAnswer = NPCMERC_ANS_NIL;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasMercPick) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasMercPick ? "頭脳が使えません" : "merc_pick_enemy 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pMercPickObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastMercPick, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunMercPick);
	nRet = lua_pcall (m_pL, 0, 1, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pMercPickObs = NULL;
	NPC_MERC_STAT ();
	if (nRet == LUA_OK) {
		nAnswer = (int)lua_tointeger (m_pL, 1);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	NPC_MERC_FAIL ("傭兵の戦う相手選びに失敗（今までの選び方へ退避）");
}

static void PushMercGiveUpObs(lua_State *L, const NPCMERCGIVEUPOBS &O, unsigned long dwDt)
{
	lua_createtable (L, 0, 20);
	lua_pushinteger (L, O.nX);				lua_setfield (L, -2, "x");
	lua_pushinteger (L, O.nY);				lua_setfield (L, -2, "y");
	lua_pushinteger (L, (lua_Integer)O.dwEnemyID);	lua_setfield (L, -2, "enemyId");
	lua_pushinteger (L, O.nEnemyX);			lua_setfield (L, -2, "enemyX");
	lua_pushinteger (L, O.nEnemyY);			lua_setfield (L, -2, "enemyY");
	lua_pushinteger (L, O.nDistEnemy);		lua_setfield (L, -2, "distEnemy");
	lua_pushinteger (L, O.nDistOwner);		lua_setfield (L, -2, "distOwner");
	lua_pushinteger (L, O.nEnemyDistOwner);	lua_setfield (L, -2, "enemyDistOwner");
	lua_pushboolean (L, O.bFront ? 1 : 0);	lua_setfield (L, -2, "front");
	lua_pushinteger (L, O.nHpPct);			lua_setfield (L, -2, "hpPct");
	lua_pushinteger (L, O.nEnemyHpPct);		lua_setfield (L, -2, "enemyHpPct");
	lua_pushinteger (L, O.nOwnerHpPct);		lua_setfield (L, -2, "ownerHpPct");
	lua_pushinteger (L, O.nStuckMs);		lua_setfield (L, -2, "stuckMs");
	lua_pushinteger (L, O.nFightMs);		lua_setfield (L, -2, "fightMs");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
}

/* 本体：merc_giveup を呼ぶ → 返り値（true=1 false=0 nil=-1）を整数 1 つにして返す */
static int RunMercGiveUp(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	const NPCMERCGIVEUPOBS &O = *pBrain->m_pMercGiveUpObs;

	lua_getglobal (L, "merc_giveup");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "merc_giveup が関数ではなくなっています（上書きしていませんか）");
	}
	PushMercGiveUpObs (L, O, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, -1);
		return 1;
	}
	if (lua_type (L, -1) != LUA_TBOOLEAN) {
		return luaL_error (L, "merc_giveup は true（あきらめる）・false（続ける）・nil（既定どおり）のどれかを return してください");
	}
	lua_pushinteger (L, lua_toboolean (L, -1) ? 1 : 0);
	return 1;
}

bool NpcBrain::MercGiveUp(unsigned long dwKey, const NPCMERCGIVEUPOBS &Obs, int &nAnswer, std::string &strErr)
{
	int nRet;

	nAnswer = -1;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasMercGiveUp) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasMercGiveUp ? "頭脳が使えません" : "merc_giveup 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pMercGiveUpObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastMercGiveUp, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunMercGiveUp);
	nRet = lua_pcall (m_pL, 0, 1, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pMercGiveUpObs = NULL;
	NPC_MERC_STAT ();
	if (nRet == LUA_OK) {
		nAnswer = (int)lua_tointeger (m_pL, 1);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	NPC_MERC_FAIL ("傭兵のあきらめ判断に失敗（今までの判断へ退避）");
}

/* 既定の結果をスクリプトが return できる値（SELF・OWNER・NONE）にして積む。スクリプトが上書きしていたら文字列 */
static void PushMercItemDefault(lua_State *L, int nDefault)
{
	static const char *const s_apszName[] = { "SELF", "OWNER", "NONE" };
	int n = (nDefault == NPCMERCITEM_ANS_SELF) ? 0 : ((nDefault == NPCMERCITEM_ANS_OWNER) ? 1 : 2);

	lua_getglobal (L, s_apszName[n]);
}

static void PushMercItemObs(lua_State *L, const NPCMERCITEMOBS &O, unsigned long dwDt)
{
	lua_createtable (L, 0, 10);
	lua_pushinteger (L, O.nHpPct);			lua_setfield (L, -2, "hpPct");
	lua_pushinteger (L, O.nOwnerHpPct);		lua_setfield (L, -2, "ownerHpPct");
	lua_pushboolean (L, O.bOwnerNear ? 1 : 0);	lua_setfield (L, -2, "ownerNear");
	lua_pushinteger (L, O.nOwnerDist);		lua_setfield (L, -2, "ownerDist");
	lua_pushinteger (L, O.nItemCount);		lua_setfield (L, -2, "itemCount");
	PushMercItemDefault (L, O.nDefault);	lua_setfield (L, -2, "defaultTarget");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
}

/* 本体：merc_use_item を呼ぶ → 返り値を検める（SELF=0・OWNER=1・NONE=-1・nil=-2）。OWNER は雇い主がとなりにいる時だけ（既定が OWNER の時は通す） */
static int RunMercItem(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	const NPCMERCITEMOBS &O = *pBrain->m_pMercItemObs;
	int nAns;

	lua_getglobal (L, "merc_use_item");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "merc_use_item が関数ではなくなっています（上書きしていませんか）");
	}
	PushMercItemObs (L, O, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, NPCMERCITEM_ANS_NIL);
		return 1;
	}
	if (lua_type (L, -1) != LUA_TTABLE) {
		return luaL_error (L, "merc_use_item は SELF・OWNER・NONE・nil のどれかを return してください");
	}
	if (lua_getfield (L, -1, "kind") != LUA_TSTRING) {
		return luaL_error (L, "merc_use_item は SELF・OWNER・NONE・nil のどれかを return してください（step(…)・wait(…) などは使えません）");
	}
	if (strcmp (lua_tostring (L, -1), "self") == 0) {
		nAns = NPCMERCITEM_ANS_SELF;
	} else if (strcmp (lua_tostring (L, -1), "owner") == 0) {
		nAns = NPCMERCITEM_ANS_OWNER;
	} else if (strcmp (lua_tostring (L, -1), "none") == 0) {
		nAns = NPCMERCITEM_ANS_NONE;
	} else {
		return luaL_error (L, "merc_use_item は SELF・OWNER・NONE・nil のどれかを return してください（step(…)・wait(…) などは使えません）");
	}
	if ((nAns == NPCMERCITEM_ANS_OWNER) && !O.bOwnerNear && (O.nDefault != NPCMERCITEM_ANS_OWNER)) {
		return luaL_error (L, "merc_use_item が OWNER を返しましたが、雇い主は生きてとなりにいません（obs.ownerNear が true の時だけ）");
	}
	lua_pushinteger (L, nAns);
	return 1;
}

bool NpcBrain::MercUseItem(unsigned long dwKey, const NPCMERCITEMOBS &Obs, int &nAnswer, std::string &strErr)
{
	int nRet;

	nAnswer = NPCMERCITEM_ANS_NIL;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasMercItem) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasMercItem ? "頭脳が使えません" : "merc_use_item 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pMercItemObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastMercItem, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunMercItem);
	nRet = lua_pcall (m_pL, 0, 1, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pMercItemObs = NULL;
	NPC_MERC_STAT ();
	if (nRet == LUA_OK) {
		nAnswer = (int)lua_tointeger (m_pL, 1);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	NPC_MERC_FAIL ("傭兵の回復の道具の判断に失敗（今までの判断へ退避）");
}

/* 汎用のフック：観測を作る → mem を付ける → 名前の関数を呼ぶ → 返り値を fnParse に読ませる。
   ここに壊れやすい（non-trivial な）ローカルを置かない（luaL_error の longjmp で destructor が飛ばされるため） */
static int RunGeneric(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);

	lua_getglobal (L, pBrain->m_strGenHook.c_str ());
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "%s が関数ではなくなっています（上書きしていませんか）", pBrain->m_strGenHook.c_str ());
	}
	(*pBrain->m_pGenPush) (L);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_pushinteger (L, (lua_Integer)pBrain->m_dwDt);
	lua_setfield (L, -2, "dt");
	lua_call (L, 1, 1);
	pBrain->m_strGenErr.clear ();
	if (!(*pBrain->m_pGenParse) (L, pBrain->m_strGenErr)) {
		return luaL_error (L, "%s", pBrain->m_strGenErr.c_str ());
	}
	return 0;
}

bool NpcBrain::HasHook(const char *pszHook)
{
	bool bHas;

	if ((m_pL == NULL) || m_Stat.bDisabled || (pszHook == NULL)) {
		return false;
	}
	lua_getglobal (m_pL, pszHook);
	bHas = lua_isfunction (m_pL, -1) ? true : false;
	lua_pop (m_pL, 1);
	return bHas;
}

bool NpcBrain::CallHook(const char *pszHook, unsigned long dwKey, unsigned long dwNow, const NPCHOOKPUSH &fnPush, const NPCHOOKPARSE &fnParse, std::string &strErr, long nInsnLimit)
{
	int nRet, i;
	bool bKnown = false;

	m_Stat.nCalls ++;
	for (i = 0; (pszHook != NULL) && (s_apszGenericHooks[i] != NULL); i ++) {
		if (strcmp (s_apszGenericHooks[i], pszHook) == 0) {
			bKnown = true;
		}
	}
	if ((m_pL == NULL) || m_Stat.bDisabled || !bKnown || !HasHook (pszHook)) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (bKnown ? "頭脳が使えません" : "未対応のフックです") + (bKnown ? "" : std::string (" ") + (pszHook ? pszHook : "")) : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pGenPush = &fnPush;
	m_pGenParse = &fnParse;
	m_strGenHook = pszHook;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastGeneric, dwKey, dwNow);
	m_nInsn = 0;
	m_nInsnLimit = nInsnLimit;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunGeneric);
	nRet = lua_pcall (m_pL, 0, 0, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pGenPush = NULL;
	m_pGenParse = NULL;
	NPC_MERC_STAT ();
	if (nRet == LUA_OK) {
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	NPC_MERC_FAIL ("汎用フックの判断に失敗（今までの判断へ退避）");
}

/* ------------------------------------------------------------------------- */
/* 傭兵の歩き（merc_follow・merc_approach・merc_rejoin。段階 3d）			 */
/* ------------------------------------------------------------------------- */

static void PushMercWalkObs(lua_State *L, const NPCMERCWALKOBS &O, unsigned long dwDt)
{
	int i;

	lua_createtable (L, 0, 24);
	lua_pushinteger (L, O.nX);				lua_setfield (L, -2, "x");
	lua_pushinteger (L, O.nY);				lua_setfield (L, -2, "y");
	lua_pushinteger (L, O.nDir);			lua_setfield (L, -2, "dir");
	lua_pushinteger (L, O.nTargetX);		lua_setfield (L, -2, "targetX");
	lua_pushinteger (L, O.nTargetY);		lua_setfield (L, -2, "targetY");
	if (O.nKind == NPCMERCWALK_APPROACH) {
		lua_pushinteger (L, (lua_Integer)O.dwTargetID);	lua_setfield (L, -2, "enemyId");
	}
	lua_pushinteger (L, O.nDX);				lua_setfield (L, -2, "dx");
	lua_pushinteger (L, O.nDY);				lua_setfield (L, -2, "dy");
	lua_pushinteger (L, O.nDist);			lua_setfield (L, -2, "dist");
	lua_pushinteger (L, O.nMainDir);		lua_setfield (L, -2, "mainDir");
	lua_pushinteger (L, O.nSubDir);			lua_setfield (L, -2, "subDir");
	lua_createtable (L, 4, 0);												/* canStep[0..3]（DIR.* で引く） */
	for (i = 0; i < 4; i ++) {
		lua_pushboolean (L, O.abCanStep[i] ? 1 : 0);
		lua_rawseti (L, -2, i);
	}
	lua_setfield (L, -2, "canStep");
	lua_createtable (L, 4, 0);												/* door[0..3] */
	for (i = 0; i < 4; i ++) {
		lua_pushboolean (L, O.abDoor[i] ? 1 : 0);
		lua_rawseti (L, -2, i);
	}
	lua_setfield (L, -2, "door");
	lua_pushinteger (L, O.nOwnerX);			lua_setfield (L, -2, "ownerX");
	lua_pushinteger (L, O.nOwnerY);			lua_setfield (L, -2, "ownerY");
	lua_pushinteger (L, O.nOwnerDist);		lua_setfield (L, -2, "ownerDist");
	lua_pushinteger (L, O.nHpPct);			lua_setfield (L, -2, "hpPct");
	lua_pushinteger (L, O.nOwnerHpPct);		lua_setfield (L, -2, "ownerHpPct");
	lua_pushinteger (L, O.nStuckMs);		lua_setfield (L, -2, "stuckMs");
	lua_pushinteger (L, O.nStepMs);			lua_setfield (L, -2, "stepMs");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
}

/* 本体：観測を作る → mem を付ける → merc_follow か merc_approach を呼ぶ → 返り値を検める（向き 0〜3・WAIT=4・WARP=5［follow だけ］・nil=-1） */
static int RunMercWalk(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	NPCMERCWALKOBS &O = *pBrain->m_pMercWalkObs;
	const char *pszName = (O.nKind == NPCMERCWALK_FOLLOW) ? "merc_follow" : "merc_approach";
	int bOk = 0;
	lua_Integer nDir;

	lua_getglobal (L, pszName);
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "%s が関数ではなくなっています（上書きしていませんか）", pszName);
	}
	PushMercWalkObs (L, O, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, NPCMERCWALK_ANS_NIL);
		return 1;
	}
	if (lua_type (L, -1) == LUA_TTABLE) {
		if (lua_getfield (L, -1, "kind") == LUA_TSTRING) {
			if (strcmp (lua_tostring (L, -1), "wait") == 0) {
				lua_pushinteger (L, NPCMERCWALK_ANS_WAIT);
				return 1;
			}
			if (strcmp (lua_tostring (L, -1), "warp") == 0) {
				if (O.nKind != NPCMERCWALK_FOLLOW) {
					return luaL_error (L, "merc_approach は WARP を返せません（向き・WAIT・nil のどれか。雇い主のとなりへ移るのは merc_follow だけ）");
				}
				lua_pushinteger (L, NPCMERCWALK_ANS_WARP);
				return 1;
			}
		}
		return luaL_error (L, "%s は向き（DIR.UP など 0〜3）・WAIT%s・nil のどれかを return してください（step(…)・face(…) は使えません）", pszName, (O.nKind == NPCMERCWALK_FOLLOW) ? "・WARP" : "");
	}
	nDir = lua_tointegerx (L, -1, &bOk);
	if ((lua_type (L, -1) != LUA_TNUMBER) || !bOk || (nDir < 0) || (nDir > 3)) {
		return luaL_error (L, "%s は向き（DIR.UP・DIR.DOWN・DIR.LEFT・DIR.RIGHT の 0〜3）・WAIT%s・nil のどれかを return してください", pszName, (O.nKind == NPCMERCWALK_FOLLOW) ? "・WARP" : "");
	}
	lua_pushinteger (L, nDir);
	return 1;
}

bool NpcBrain::MercWalk(unsigned long dwKey, NPCMERCWALKOBS &Obs, int &nAnswer, std::string &strErr)
{
	int nRet;
	bool bHas = (Obs.nKind == NPCMERCWALK_FOLLOW) ? m_bHasMercFollow : m_bHasMercApproach;

	nAnswer = NPCMERCWALK_ANS_NIL;
	Obs.bPathCalled = false;
	Obs.nPathDir = -1;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !bHas) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (bHas ? "頭脳が使えません" : ((Obs.nKind == NPCMERCWALK_FOLLOW) ? "merc_follow 関数がありません" : "merc_approach 関数がありません")) : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pMercWalkObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastMercWalk[(Obs.nKind == NPCMERCWALK_FOLLOW) ? 0 : 1], dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunMercWalk);
	nRet = lua_pcall (m_pL, 0, 1, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pMercWalkObs = NULL;
	NPC_MERC_STAT ();
	if (nRet == LUA_OK) {
		nAnswer = (int)lua_tointeger (m_pL, 1);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	if (Obs.nKind == NPCMERCWALK_FOLLOW) {
		NPC_MERC_FAIL ("傭兵の雇い主へ近づく歩きの判断に失敗（今までの歩き方へ退避）");
	}
	NPC_MERC_FAIL ("傭兵の敵へ近づく歩きの判断に失敗（今までの歩き方へ退避）");
}

static void PushMercRejoinObs(lua_State *L, const NPCMERCREJOINOBS &O, unsigned long dwDt)
{
	lua_createtable (L, 0, 14);
	lua_pushinteger (L, O.nX);				lua_setfield (L, -2, "x");
	lua_pushinteger (L, O.nY);				lua_setfield (L, -2, "y");
	lua_pushinteger (L, O.nDir);			lua_setfield (L, -2, "dir");
	lua_pushinteger (L, (lua_Integer)O.dwEndID);	lua_setfield (L, -2, "endId");
	lua_pushinteger (L, O.nEndX);			lua_setfield (L, -2, "endX");
	lua_pushinteger (L, O.nEndY);			lua_setfield (L, -2, "endY");
	lua_pushinteger (L, O.nOwnerX);			lua_setfield (L, -2, "ownerX");
	lua_pushinteger (L, O.nOwnerY);			lua_setfield (L, -2, "ownerY");
	lua_pushinteger (L, O.nHpPct);			lua_setfield (L, -2, "hpPct");
	lua_pushinteger (L, O.nOwnerHpPct);		lua_setfield (L, -2, "ownerHpPct");
	lua_pushboolean (L, O.bOwnerBattle ? 1 : 0);	lua_setfield (L, -2, "ownerBattle");
	lua_pushinteger (L, (lua_Integer)O.dwNow);	lua_setfield (L, -2, "now");
	lua_pushinteger (L, (lua_Integer)dwDt);	lua_setfield (L, -2, "dt");
}

/* 本体：merc_rejoin を呼ぶ → 返り値（true=1 false=0 nil=-1）を整数 1 つにして返す */
static int RunMercRejoin(lua_State *L)
{
	NpcBrain *pBrain = BrainOf (L);
	const NPCMERCREJOINOBS &O = *pBrain->m_pMercRejoinObs;

	lua_getglobal (L, "merc_rejoin");
	if (!lua_isfunction (L, -1)) {
		return luaL_error (L, "merc_rejoin が関数ではなくなっています（上書きしていませんか）");
	}
	PushMercRejoinObs (L, O, pBrain->m_dwDt);
	PushMem (L, (lua_Integer)pBrain->m_dwKey);
	lua_setfield (L, -2, "mem");
	lua_call (L, 1, 1);

	if (lua_isnil (L, -1)) {
		lua_pushinteger (L, -1);
		return 1;
	}
	if (lua_type (L, -1) != LUA_TBOOLEAN) {
		return luaL_error (L, "merc_rejoin は true（入り直す）・false（入り直さない）・nil（既定どおり）のどれかを return してください");
	}
	lua_pushinteger (L, lua_toboolean (L, -1) ? 1 : 0);
	return 1;
}

bool NpcBrain::MercRejoin(unsigned long dwKey, const NPCMERCREJOINOBS &Obs, int &nAnswer, std::string &strErr)
{
	int nRet;

	nAnswer = -1;
	m_Stat.nCalls ++;
	if ((m_pL == NULL) || m_Stat.bDisabled || !m_bHasMercRejoin) {
		strErr = (m_Stat.strLastError.empty () || !m_Stat.bDisabled) ? std::string (m_bHasMercRejoin ? "頭脳が使えません" : "merc_rejoin 関数がありません") : m_Stat.strLastError;
		m_Stat.nErrors ++;
		return false;
	}
	m_pMercRejoinObs = &Obs;
	m_dwKey = dwKey;
	m_dwDt = TakeDt (m_mapLastMercRejoin, dwKey, Obs.dwNow);
	m_nInsn = 0;
	m_nInsnLimit = NPCBRAIN_INSN_MAX;
	lua_settop (m_pL, 0);
	lua_pushcfunction (m_pL, RunMercRejoin);
	nRet = lua_pcall (m_pL, 0, 1, 0);
	if (nRet != LUA_OK) {
		strErr = PopError (m_pL, nRet);
	}
	m_pMercRejoinObs = NULL;
	NPC_MERC_STAT ();
	if (nRet == LUA_OK) {
		nAnswer = (int)lua_tointeger (m_pL, 1);
		lua_settop (m_pL, 0);
		m_nFailRun = 0;
		return true;
	}
	NPC_MERC_FAIL ("傭兵の列への入り直しの判断に失敗（今までの判断へ退避）");
}

static int ForgetMem(lua_State *L)
{
	lua_Integer nKey = lua_tointeger (L, 1);

	lua_getfield (L, LUA_REGISTRYINDEX, "npcmem");
	lua_pushnil (L);
	lua_rawseti (L, -2, nKey);
	return 0;
}

void NpcBrain::Forget(unsigned long dwKey)
{
	m_mapLastDecide.erase (dwKey);
	m_mapLastPick.erase (dwKey);
	m_mapLastGiveUp.erase (dwKey);
	m_mapLastMove.erase (dwKey);
	m_mapLastMagic.erase (dwKey);
	m_mapLastBattle.erase (dwKey);
	m_mapLastMercPick.erase (dwKey);
	m_mapLastMercGiveUp.erase (dwKey);
	m_mapLastMercItem.erase (dwKey);
	m_mapLastMercWalk[0].erase (dwKey);
	m_mapLastMercWalk[1].erase (dwKey);
	m_mapLastMercRejoin.erase (dwKey);
	m_mapLastGeneric.erase (dwKey);
	if (m_pL == NULL) {
		return;
	}
	lua_pushcfunction (m_pL, ForgetMem);
	lua_pushinteger (m_pL, (lua_Integer)dwKey);
	if (lua_pcall (m_pL, 1, 0, 0) != LUA_OK) {
		lua_pop (m_pL, 1);
	}
}

/* ------------------------------------------------------------------------- */
/* 検査（保存時）															 */
/* ------------------------------------------------------------------------- */

bool NpcBrainCheck(const std::string &strScript, std::string &strErr)
{
	std::shared_ptr<NpcBrain> p = NpcBrain::Create (1);

	p->SetLogInfo ("", true);
	return p->Load (strScript, strErr);
}

/* ------------------------------------------------------------------------- */
/* スクリプト番号ごとの頭脳（同じスクリプトを使う全 NPC で共有）				 */
/* ------------------------------------------------------------------------- */

static std::map<unsigned long, std::shared_ptr<NpcBrain> > s_mapBrain;

NpcBrain *NpcBrainFor(unsigned long dwScriptID)
{
	std::map<unsigned long, std::shared_ptr<NpcBrain> >::iterator it;
	PNPCSCRIPTINFO pInfo;

	if ((dwScriptID == 0) || (dwScriptID > (unsigned long)g_aNpcScriptInfo.GetSize ())) {
		return NULL;
	}
	pInfo = g_aNpcScriptInfo[(int)dwScriptID - 1];
	if ((pInfo == NULL) || (pInfo->byState == 0)) {
		return NULL;
	}
	it = s_mapBrain.find (dwScriptID);
	if (it == s_mapBrain.end ()) {
		std::shared_ptr<NpcBrain> p = NpcBrain::Create (dwScriptID * 2654435761UL + 12345UL);
		std::string strErr;

		p->m_bGameRand = true;												/* 本番の頭脳だけ、game_random() で本体の乱数を引く */

		p->SetLogInfo (pInfo->szName, false);
		p->Load (std::string (pInfo->szScript, strnlen (pInfo->szScript, sizeof (pInfo->szScript))), strErr);
		it = s_mapBrain.insert (std::make_pair (dwScriptID, p)).first;
	} else if (strncmp (it->second->Script ().c_str (), pInfo->szScript, sizeof (pInfo->szScript)) != 0) {
		std::string strErr;

		/* スクリプトが書き換えられた：状態ごと作り直す（全 NPC の記憶は消える。失敗が続いて止めていたのも直る） */
		it->second->SetLogInfo (pInfo->szName, false);
		it->second->Load (std::string (pInfo->szScript, strnlen (pInfo->szScript, sizeof (pInfo->szScript))), strErr);
	}
	return it->second->IsDisabled () ? NULL : it->second.get ();
}

void NpcBrainClearAll(void)
{
	s_mapBrain.clear ();
}

void NpcBrainForgetChar(unsigned long dwKey)
{
	std::map<unsigned long, std::shared_ptr<NpcBrain> >::iterator it;

	for (it = s_mapBrain.begin (); it != s_mapBrain.end (); ++ it) {
		it->second->Forget (dwKey);
	}
}

const NPCBRAINSTAT *NpcBrainStatOf(unsigned long dwScriptID)
{
	std::map<unsigned long, std::shared_ptr<NpcBrain> >::iterator it;

	it = s_mapBrain.find (dwScriptID);
	return (it == s_mapBrain.end ()) ? NULL : &it->second->Stat ();
}
