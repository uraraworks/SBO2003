/* Copyright(C)URARA-works 2006 */
/* ========================================================================= */
/* ファイル名：	CharProcMOVERAND.h											 */
/* 内容：		キャラ処理(ランダム移動)クラス 定義ファイル					 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2006/01/17													 */
/* ========================================================================= */

#pragma once

#include "CharProcBase.h"

/* ========================================================================= */
/* クラス宣言																 */
/* ========================================================================= */

typedef class CCharProcMOVERAND : public CCharProcBase
{
public:
	CCharProcMOVERAND();								/* コンストラクタ */
	virtual ~CCharProcMOVERAND();						/* デストラクタ */

	BOOL Proc		(DWORD dwTime);								/* 処理 */

protected:
	BOOL	IsMovePos		(int x, int y);							/* そのマスへ歩けるか判定 */
	int		GetMoveWeight	(int nDirection);						/* 向きごとの歩きやすさ(移動確率)を取得 */
	int		ChooseDirection	(void);									/* 歩き出す向きを選ぶ */
	BOOL	CheckTalkPC		(BOOL bApply = TRUE, int *pnPcDir = NULL);	/* 目の前で向かい合っているプレイヤーがいれば振り向く（bApply=FALSE なら向きは変えず、いるかだけ調べる。pnPcDir にそのプレイヤーの向き） */
	void	StartRest		(DWORD dwTime, BOOL bShort);			/* 立ち止まって休み始める */
	BOOL	StepFront		(void);									/* 向いている方向へ1歩進む */
	BOOL	IsRoute			(void);									/* 巡回ルートを歩くか */
	BOOL	ProcRoute		(DWORD dwTime);							/* 巡回ルートを歩く */
	void	NextRoutePoint	(void);									/* 次の道しるべへ */
	BOOL	ProcBattle		(DWORD dwTime);							/* 戦闘１の敵が戦っている間 */
	BOOL	BattleByScript	(DWORD dwTime, int nDefault, int nDefaultDir, int nDX, int nDY, int nLostMs, PCHARINFO pCharTmp, int &nAnswer, int &nDir);	/* 戦闘１の敵のスクリプトの battle_decide に聞く（TRUE=答えがあった。FALSE=使えない・失敗したので既定のまま） */
	int		ProcBrain		(DWORD dwTime);							/* 動きのスクリプト(Lua)に判断させる(-1=使えないので今までの動きへ。0/1=処理した結果) */
	static bool BrainCanWalk	(void *pCtx, int x, int y);			/* スクリプトの can_walk(x, y) */

protected:
	BOOL	m_bInit;									/* 初回処理済み */
	BOOL	m_bLooked;									/* この休みの間に見回したか */
	int		m_nWalkLeft;								/* まとめ歩きの残り歩数 */
	DWORD	m_dwRestStart;								/* 休み始めた時間 */
	DWORD	m_dwRestEnd;								/* 休みが終わる時間 */
	int		m_nRouteNo;									/* 巡回ルートで次に向かう道しるべ */
	int		m_nRouteDir;								/* 巡回ルートを進む向き(1:先へ -1:戻る) */
	DWORD	m_dwRouteWaitEnd;							/* 道しるべで止まり終わる時間 */
	DWORD	m_dwRouteStuck;								/* 巡回ルートで進めなくなった時間 */
	DWORD	m_dwBattleTarget;							/* 戦闘１：戦っている相手 */
	DWORD	m_dwBattleTime;								/* 戦闘１：最後に相手が近くにいた時間 */
	class CCharProcSEARCH	*m_pMarch;					/* 拠点防衛の組の空間で出た敵の行進（その時だけ作る。動きは戦闘２の処理に任せる） */
	BOOL	m_bBrainInit;								/* 動きのスクリプト：最初の休みを入れた */
	BOOL	m_bBrainWait;								/* 動きのスクリプト：wait の最中 */
	BOOL	m_bBrainWalk;								/* 動きのスクリプト：歩きの途中（次の判断を 1 歩の間隔で呼ぶ） */
	DWORD	m_dwBrainWaitEnd;							/* 動きのスクリプト：wait が終わる時間 */
	int		m_nBrainFail;								/* 動きのスクリプト：続けて失敗した回数 */
	BOOL	m_bBrainOff;								/* 動きのスクリプト：失敗が続いたので、スクリプトが変わるまで使わない */
	DWORD	m_dwBrainGen;								/* 動きのスクリプト：覚えているスクリプトの世代（読み直されたら失敗の数えを戻す） */
	DWORD	m_dwBrainKey;								/* 動きのスクリプト：記憶(mem)の引き出しの番号（キャラのテーブル番号。0 は未使用） */
	BOOL	m_bBrainKeyed;								/* 動きのスクリプト：m_dwBrainKey に記憶を作った */
} CCharProcMOVERAND, *PCCharProcMOVERAND;

/* Copyright(C)URARA-works 2006 */
