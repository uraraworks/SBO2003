/* ========================================================================= */
/* ファイル名：	SboSvrNpcBrain.h											 */
/* 概要：		NPC（村人）の「動きの頭脳」スクリプト（Lua。定義ファイル）	 */
/* 作成日：		2026/12/22													 */
/* ========================================================================= */
/*
 * 段階 1（docs/npc-brain.md）。ランダム移動（CCharProcMOVERAND）の村人が、キャラの dwNpcScriptID で指す
 * スクリプト（NPCSCRIPTINFO）を持つ時、CCharProcMOVERAND::Proc は今までの C++ の動きの代わりに、
 * このスクリプトの decide(obs) に「次にやること」を決めさせる。スクリプトが返すのは意図（step・face・wait）だけで、
 * 実際の移動（1 歩の間隔・壁・行動範囲・イベントのマス・他のキャラとの重なり）はサーバーが今までと同じ決まりで適用する。
 *
 * 安全の考え方は SboSvrSoccerBrain.h と同じ（サンドボックス・命令数の上限・メモリの上限・時計なし・失敗したら退避）。
 * サッカーの頭脳とは別の部品として作った（サッカー側の挙動を変えないため。割り当て関数・フック・使える関数の表は写しを持つ）。
 *
 * Lua の状態はスクリプト 1 本につき 1 つで、そのスクリプトを使う全 NPC が共有する（約 1600 体いても状態は 1 つ）。
 * NPC ごとの記憶は、状態の中の mem という表（NPC のテーブル番号で引く）に持つ。
 *
 * 安全装置：
 *   ・1 回の判断の命令数の上限（NPCBRAIN_INSN_MAX。時計は使わないので、同じ入力なら同じ結果）
 *   ・メモリの上限（NPCBRAIN_MEM_MAX。状態 1 つ＝使う全 NPC の mem の合計）
 *   ・標準ライブラリは base・string・table・math だけで、load・require・io・os・print・pcall・math.random 等は無い
 *   ・エラー・上限超え・命令として読めない返り値は、判断ごとに FALSE を返す（呼び側が今までの C++ の動きへ退避する）。
 *     NPC が続けて NPCBRAIN_FAIL_MAX 回失敗したらその NPC は使わず、スクリプト全体で続けて NPCBRAIN_SCRIPT_FAIL_MAX 回
 *     （成功なしで）失敗したらスクリプトが変わるまで全員使わない
 */

#pragma once

#include <string>
#include <vector>
#include <memory>

#define NPCBRAIN_SCRIPT_MAX			(16384)							/* スクリプトの長さの上限（バイト） */
#define NPCBRAIN_MEM_MAX			(2 * 1024 * 1024)				/* Lua の状態 1 つが使えるメモリの上限（バイト） */
#define NPCBRAIN_INSN_MAX			(60000)							/* 1 回の判断で実行できる Lua の命令数の上限（おおよそ。1000 命令ごとに数える） */
#define NPCBRAIN_LOAD_INSN_MAX		(300000)						/* スクリプトを読み込む時（最上位の実行）の命令数の上限 */
#define NPCBRAIN_FAIL_MAX			(20)							/* NPC 1 体が続けて失敗したら、スクリプトが変わるまでその NPC では使わなくする回数 */
#define NPCBRAIN_SCRIPT_FAIL_MAX	(60)							/* スクリプト全体で、成功なしで続けて失敗したら、スクリプトが変わるまで使わなくする回数 */
#define NPCBRAIN_LOG_MAX			(16)							/* スクリプトの log() の控えの数（新しい方を残す） */
#define NPCBRAIN_WAIT_MAX			(60000)							/* wait(ms) の上限（ミリ秒。これより長い指定は丸める） */
#define NPCBRAIN_ROUTE_MAX			(16)							/* 観測に載せる巡回の道しるべの数の上限 */

/* スクリプトが返す命令 */
enum {
	NPCCMD_WAIT = 0,												/* nWaitMs ミリ秒、判断を呼ばない */
	NPCCMD_STEP,													/* nDir の向きへ 1 歩（向きも変わる） */
	NPCCMD_FACE,													/* nDir の向きへ向き直る */
};

typedef struct _NPCBRAINCMD {
	int		nKind;													/* NPCCMD_* */
	int		nDir;													/* 向き（0=上 1=下 2=左 3=右。STEP・FACE） */
	int		nWaitMs;												/* 待つ長さ（WAIT。0〜NPCBRAIN_WAIT_MAX） */
} NPCBRAINCMD;

/* 観測（スクリプトの obs の元）。NPC の状況をそのまま渡す。can_walk の問い合わせ先も持つ */
typedef struct _NPCBRAINOBS {
	int		nX, nY, nDir;											/* 自分の位置・向き */
	int		nStartX, nStartY;										/* 開始位置 */
	int		nAreaX, nAreaY;											/* 行動範囲（0=制限なし 255=動かない） */
	int		nMapW, nMapH;											/* マップの幅・高さ（マス） */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
	bool	bPc;													/* 目の前で向かい合っているプレイヤーがいる */
	int		nPcDir;													/* そのプレイヤーの向き（いなければ -1） */
	int		nRestLeftMs;											/* 休み（wait）の残り（ミリ秒。0=休んでいない） */
	int		nWalkLeft;												/* 歩きの残り（歩きの途中なら 1。そうでなければ 0） */
	int		nRouteCount;											/* 巡回の道しるべの数（2 以上で巡回するキャラ。それ以外は 0） */
	int		nRouteMode;												/* 巡回の回り方（0=往復 1=ぐるっと）。NPCROUTEMODE_* */
	int		nRouteWait;												/* 各道しるべで止まる秒数 */
	int		anRouteX[NPCBRAIN_ROUTE_MAX];							/* 道しるべ */
	int		anRouteY[NPCBRAIN_ROUTE_MAX];
	bool	(*pfnCanWalk)(void *pCtx, int x, int y);				/* can_walk(x, y) の判定（サーバーの移動可否判定） */
	void	*pCtx;
} NPCBRAINOBS;

/* 頭脳 1 つ分（スクリプト 1 本）の記録（テスト・調べもの用） */
typedef struct _NPCBRAINSTAT {
	int			nLoads;												/* 読み込んだ回数（スクリプトが変わるたび 1 ずつ） */
	int			nCalls;												/* 判断の回数 */
	int			nErrors;											/* 失敗した判断の回数（エラー・上限超え・メモリ超え・命令として読めない返り値） */
	int			nInsnMax;											/* 1 回の判断の命令数（おおよそ）の最大 */
	int			nMemMax;											/* 使ったメモリの最大（バイト） */
	bool		bDisabled;											/* 使わなくなっている（読み込み失敗・続けて失敗） */
	std::string	strLastError;										/* 最後のエラー */
	std::vector<std::string>	aLog;								/* スクリプトの log() の控え（新しい方 NPCBRAIN_LOG_MAX 件） */
	_NPCBRAINSTAT() : nLoads (0), nCalls (0), nErrors (0), nInsnMax (0), nMemMax (0), bDisabled (false) {}
} NPCBRAINSTAT;

struct lua_State;

class NpcBrain
{
public:
	~NpcBrain();

	/* 作る（dwSeed は random() の種。同じ種なら同じ並び） */
	static std::shared_ptr<NpcBrain> Create(unsigned long dwSeed);

	/* スクリプトを読み込む（最上位を実行し、decide 関数があるか見る）。失敗したら FALSE で理由。失敗しても Script() は覚える。
	   読み込み直すと Lua の状態は作り直す（全 NPC の mem は消える）。世代 Gen() が 1 つ進む */
	bool Load(const std::string &strScript, std::string &strErr);
	const std::string &Script(void) const { return m_strScript; }
	unsigned long Gen(void) const { return m_dwGen; }

	/* 1 回の判断。dwKey は NPC の識別（mem の引き出し。キャラのテーブル番号）。TRUE=命令を受け取った。FALSE=だめ（理由は strErr。呼び側が退避する） */
	bool Decide(unsigned long dwKey, const NPCBRAINOBS &Obs, NPCBRAINCMD &Cmd, std::string &strErr);

	/* その NPC の記憶（mem）を捨てる（NPC が消えた時・失敗した時） */
	void Forget(unsigned long dwKey);

	const NPCBRAINSTAT &Stat(void) const { return m_Stat; }
	bool IsDisabled(void) const { return m_Stat.bDisabled; }

	/* 内部（Lua から呼ばれる関数が使う） */
	const NPCBRAINOBS		*m_pObs;
	unsigned long			m_dwKey;
	unsigned long			m_dwRand;
	long					m_nInsn, m_nInsnLimit;
	size_t					m_nMemUsed, m_nMemLimit;
	size_t					m_nMemMax;
	void					AddLog(const std::string &str);

	/* ログ用：スクリプトの名前（エラーのログに付ける）と、ログを出さない指定 */
	void SetLogInfo(const std::string &strLabel, bool bQuiet) { m_strLabel = strLabel; m_bQuiet = bQuiet; }

private:
	NpcBrain();
	NpcBrain(const NpcBrain &);
	NpcBrain &operator =(const NpcBrain &);
	void Close(void);
	void LogError(const char *pszWhat, const std::string &strErr, bool bForce = false);

	lua_State			*m_pL;
	std::string			m_strScript;
	unsigned long		m_dwSeed;
	unsigned long		m_dwGen;
	int					m_nFailRun;									/* 成功なしで続けて失敗した回数（スクリプト全体） */
	int					m_nLogged;									/* ログに出したエラーの数（出しすぎない） */
	std::string			m_strLabel;
	bool				m_bQuiet;
	NPCBRAINSTAT		m_Stat;
};

/* スクリプトの検査（保存時用）：長さ・構文・最上位の実行・decide 関数の有無。だめなら FALSE で理由（"npc:行番号: …"） */
extern bool NpcBrainCheck(const std::string &strScript, std::string &strErr);

/* スクリプト番号（NPCSCRIPTINFO の wID）から、使える頭脳を返す（スクリプトが無い・byState=0・読み込み失敗・止めた時は NULL。
   スクリプトの中身が変わっていたら読み直す。同じスクリプトを使う全 NPC で同じ頭脳を共有する） */
extern NpcBrain *NpcBrainFor(unsigned long dwScriptID);

/* 全部の頭脳を捨てる（終了時・テスト用） */
extern void NpcBrainClearAll(void);

/* NPC の記憶を全部の頭脳から捨てる（NPC が消えた時） */
extern void NpcBrainForgetChar(unsigned long dwKey);

/* スクリプト番号の頭脳の記録（まだ一度も使われていなければ NULL。管理画面の「動きの記録」用） */
extern const NPCBRAINSTAT *NpcBrainStatOf(unsigned long dwScriptID);
