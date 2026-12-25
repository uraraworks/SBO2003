/* ========================================================================= */
/* ファイル名：	SboSvrSoccerBrain.h											 */
/* 概要：		サッカーNPCの「チームの頭脳」スクリプト（Lua。定義ファイル）	 */
/* 作成日：		2026/12/03													 */
/* ========================================================================= */
/*
 * 試作（段階 1。docs/soccer-brain.md）。作戦（SOCCERTACTIC）が brainScript（Lua）を持つ時、
 * 指揮役（SboSvrSoccer.cpp の JudgeTeam）は、ルール表（SoccerTacticDecide）の代わりに、このスクリプトに
 * 3 人分の命令をまとめて決めさせる。スクリプトは「観測」（試合の状況の表）を受け取り、「命令」（選手ごとの
 * 歩く・向きを変える・押す・待つ）を返すだけ。実際の移動・押し（stepMs・押しの 300ms の制限・隣のボールだけ・
 * 壁の跳ね返り・自陣ゴールへは押さない等）は、ルール表と同じサーバーの処理（SboSvrSoccer.cpp）がそのまま適用する。
 *
 * この部品は画面・通信・キャラの表にさわらない（観測を SOCCERBRAINOBS で受け取り、命令を SOCCERMOVE で返す）。
 *
 * 安全装置：
 *   ・1 回の判断の命令数の上限（SOCCERBRAIN_INSN_MAX。Lua の命令数で数える。時計は使わないので、同じ入力なら必ず同じ結果）
 *   ・メモリの上限（SOCCERBRAIN_MEM_MAX。Lua 専用の割り当て関数で数える）
 *   ・標準ライブラリは base・string・table・math だけで、load・require・io・os・print・乱数（math.random）等は無い
 *   ・エラー・上限超えは判断ごとに FALSE を返す（呼び側がルール表へ退避する）。続けて SOCCERBRAIN_FAIL_MAX 回失敗したら、
 *     スクリプトが変わるまでその試合では使わない
 */

#pragma once

#include <string>
#include <vector>
#include <memory>
#include "SboSvrSoccerTactic.h"

#define SOCCERBRAIN_SCRIPT_MAX		(16384)							/* スクリプトの長さの上限（バイト） */
#define SOCCERBRAIN_MEM_MAX			(2 * 1024 * 1024)				/* Lua の状態 1 つが使えるメモリの上限（バイト） */
#define SOCCERBRAIN_INSN_MAX		(60000)							/* 1 回の判断で実行できる Lua の命令数の上限（おおよそ。1000 命令ごとに数える） */
#define SOCCERBRAIN_LOAD_INSN_MAX	(300000)						/* スクリプトを読み込む時（最上位の実行）の命令数の上限 */
#define SOCCERBRAIN_FAIL_MAX		(20)							/* 続けて失敗したら、スクリプトが変わるまで使わなくする回数 */
#define SOCCERBRAIN_LOG_MAX			(16)							/* スクリプトの log() の控えの数（新しい方を残す） */

/* 観測（スクリプトの obs の元）。試合の状況を、チームから見た形で渡す。選手の並びは、SOCCERCTX の並び（pCtx->nCount 人） */
typedef struct _SOCCERBRAINOBS {
	const SOCCERCTX		*pCtx;										/* 位置・向き・ボール・押し手・残り・点差・膠着・相手の位置など（SboSvrSoccerTactic.h） */
	int		nNowMs;													/* プレイを始めてからの時間（ミリ秒） */
	int		nX1, nY1, nX2, nY2;										/* コートの床の範囲（両端を含む） */
	int		nGoalY1, nGoalY2;										/* ゴールの行の範囲（左端 nX1 と右端 nX2 のこの行がゴール） */
	int		nKickX, nKickY;											/* ボールの定位置（キックオフの位置。コートの中央） */
	int		nBallDir;												/* ボールの向き（0=上 1=下 2=左 3=右） */
	int		nBallLockMs;											/* ボールを押せるようになるまでの残り（ミリ秒。0=押せる。直前に動いてから 300ms は押せない） */
	int		nPusherAgoMs;											/* 直近の押し手が押してから（ミリ秒。pCtx->nPusher が -1 なら -1） */
	int		nScoreMe, nScoreFoe;									/* 得点（自チーム・相手） */
	int		nStepMs;												/* 選手の歩きの間隔（ミリ秒。次の 1 歩・押しの時刻まで命令は効かない） */
	bool	abReady[SOCCER_TEAM_MAX];								/* その選手が今、歩く・押せる時刻になっているか */
	int		anFoeDir[SOCCER_TEAM_MAX];								/* 相手の選手の向き（位置は pCtx->anEnemyX/Y） */
	int		anFoeStepAgoMs[SOCCER_TEAM_MAX];						/* 相手の選手が最後に位置を変えてから（ミリ秒。60000 で頭打ち。nextX/nextY・stepAgoMs の元） */
	bool	abFoeWalked[SOCCER_TEAM_MAX];							/* 相手の選手の最後の位置の変化が、今の向きへの 1 歩だったか（向きだけ変えた・押した・飛ばされた時は false） */
	int		anMeStepAgoMs[SOCCER_TEAM_MAX];							/* 自チームの選手の同じもの（pCtx の選手の並び） */
	bool	abMeWalked[SOCCER_TEAM_MAX];
} SOCCERBRAINOBS;

/* 頭脳 1 つ分の記録（テスト・試せるページの結果用） */
typedef struct _SOCCERBRAINSTAT {
	int			nLoads;												/* 読み込んだ回数（スクリプトが変わるたび 1 ずつ） */
	int			nCalls;												/* 判断の回数 */
	int			nErrors;											/* 失敗した判断の回数（エラー・上限超え・メモリ超え。呼び側が退避した） */
	int			nBadCmds;											/* 命令の書き方が不正で、待ちにした数（選手 1 人分ずつ） */
	int			nInsnMax;											/* 1 回の判断の命令数（おおよそ）の最大 */
	double		dInsnTotal;											/* 命令数（おおよそ）の合計 */
	int			nMemMax;											/* 使ったメモリの最大（バイト） */
	bool		bDisabled;											/* 使わなくなっている（読み込み失敗・続けて失敗） */
	std::string	strLastError;										/* 最後のエラー */
	std::vector<std::string>	aLog;								/* スクリプトの log() の控え（新しい方 SOCCERBRAIN_LOG_MAX 件） */
	_SOCCERBRAINSTAT() : nLoads (0), nCalls (0), nErrors (0), nBadCmds (0), nInsnMax (0), dInsnTotal (0), nMemMax (0), bDisabled (false) {}
} SOCCERBRAINSTAT;

struct lua_State;

class SoccerBrain
{
public:
	~SoccerBrain();

	/* 作る（dwSeed は頭脳の random() の種。同じ種なら同じ並び） */
	static std::shared_ptr<SoccerBrain> Create(unsigned long dwSeed);

	/* スクリプトを読み込む（最上位を実行し、decide 関数があるか見る）。失敗したら FALSE で理由。失敗しても Script() は覚える（同じものを何度も読まない）。
	   読み込み直すと Lua の状態は作り直す（スクリプトの変数は消える） */
	bool Load(const std::string &strScript, std::string &strErr);
	const std::string &Script(void) const { return m_strScript; }

	/* 1 回の判断。aMove は pCtx->nCount 個（nKind・nDir を入れる。nAct は -1）。TRUE=命令を受け取った。FALSE=だめ（理由は strErr。aMove は全員待つ） */
	bool Decide(const SOCCERBRAINOBS &Obs, SOCCERMOVE *aMove, std::string &strErr);

	const SOCCERBRAINSTAT &Stat(void) const { return m_Stat; }

	/* 直前の Decide で、スクリプトが返した表の rule（採用したルールの番号。0 から。無い・不正なら -1）。試せるページの行動ログ用 */
	int Rule(void) const { return m_nRule; }

	/* 内部（Lua から呼ばれる関数が使う） */
	const SOCCERBRAINOBS	*m_pObs;
	unsigned long			m_dwRand;
	long					m_nInsn, m_nInsnLimit;
	size_t					m_nMemUsed, m_nMemLimit;
	size_t					m_nMemMax;
	/* 同じサイズの回収済み領域を少数だけ保持する。Lua の使用量には含めない。 */
	enum { ALLOC_CACHE_CLASSES = 128, ALLOC_CACHE_SLOTS = 4 };
	void					*m_aapAllocCache[ALLOC_CACHE_CLASSES][ALLOC_CACHE_SLOTS];
	unsigned char			m_anAllocCached[ALLOC_CACHE_CLASSES];
	void					AddLog(const std::string &str);

	/* ログ用：作戦の名前（エラーのログに付ける）と、ログを出さない指定（試せるページの試合。本番のログに混ぜない） */
	void SetLogInfo(const std::string &strLabel, bool bQuiet) { m_strLabel = strLabel; m_bQuiet = bQuiet; }

private:
	SoccerBrain();
	SoccerBrain(const SoccerBrain &);
	SoccerBrain &operator =(const SoccerBrain &);
	void Close(void);
	void LogError(const char *pszWhat, const std::string &strErr, bool bForce = false);		/* bForce=TRUE は出しすぎの制限（5 件）の対象にしない（使わなくなった知らせ） */

	lua_State			*m_pL;
	std::string			m_strScript;
	unsigned long		m_dwSeed;
	int					m_nRule;									/* 直前の判断でスクリプトが示したルールの番号（0 から。-1＝示していない） */
	int					m_nFailRun;									/* 続けて失敗した回数 */
	int					m_nLogged;									/* ログに出したエラーの数（出しすぎない） */
	std::string			m_strLabel;									/* ログに付ける作戦の名前 */
	bool				m_bQuiet;									/* TRUE ならログを出さない（試せるページの試合） */
	SOCCERBRAINSTAT		m_Stat;
};

/* スクリプトの検査（保存時用）：長さ・構文・最上位の実行・decide 関数の有無。だめなら FALSE で理由（Lua のメッセージ。"brain:行番号: …"） */
extern bool SoccerBrainCheck(const std::string &strScript, std::string &strErr);
