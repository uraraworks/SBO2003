/* Copyright(C)URARA-works 2006 */
/* ========================================================================= */
/* ファイル名：	CharProcSEARCH.h											 */
/* 内容：		キャラ処理(検索してついていく)クラス 定義ファイル			 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2006/01/17													 */
/* ========================================================================= */

#pragma once

#include "CharProcBase.h"

/* ========================================================================= */
/* クラス宣言																 */
/* ========================================================================= */

typedef class CCharProcSEARCH : public CCharProcBase
{
public:
	CCharProcSEARCH();									/* コンストラクタ */
	virtual ~CCharProcSEARCH();							/* デストラクタ */

	BOOL Proc		(DWORD dwTime);								/* 処理 */

protected:
	BOOL	IsMarching		(void);									/* 拠点防衛の組の空間で出た敵（行進する）か */
	BOOL	ProcMarch		(DWORD dwTime);							/* 拠点へ行進する（隣の拠点を殴る・ふさいだ相手と戦う・列で待つ・回り込む） */
	BOOL	MarchTargetOk	(PCHARINFO pCharTmp);					/* 行進中に狙っている相手（殴ってきた・ふさいだ）をまだ相手にするか */
	BOOL	MarchCanStep	(int x, int y, PDWORD pdwBlock);		/* 行進でそのマスへ1歩進めるか（ふさいでいるキャラを返す） */
	BOOL	MarchStep		(int nDirection);						/* 行進で指定の向きへ1歩進む */
	void	MarchFace		(int nDirection);						/* 行進中の向きを変える */
	BOOL	ProcTarget		(DWORD dwTime);							/* ターゲットを追いかける */
	BOOL	ProcWander		(DWORD dwTime);							/* 開始位置の近くをうろつく */
	BOOL	ProcGoHome		(DWORD dwTime);							/* 開始位置へ歩いて戻る */
	DWORD	FindTarget		(void);									/* 探索範囲で一番近いプレイヤーを探す */
	BOOL	IsFindCandidate	(PCHARINFO pCharTmp, int &nDX, int &nDY);	/* 狙い選びの候補になれるか（見える・同じ空間・隠れていない等。見通しは別） */
	BOOL	GiveUpByScript	(DWORD dwTime, int nReason, int nDX, int nDY, int &nAnswer);	/* 敵のスクリプトの should_giveup に聞く（TRUE=答えがあった。nAnswer 1=あきらめる 0=続ける -1=既定どおり。FALSE=使えない） */
	BOOL	MoveByScript	(PCHARINFO pCharTmp, int nDX, int nDY, int nDirMain, int nDirSub, BOOL &bStepped);	/* 敵のスクリプトの pick_move に追う 1 歩の向きを聞く（TRUE=答えがあった。bStepped=歩いたか。FALSE=使えない・nil なので呼び側が既定のまま） */
	static int	BrainPathDir	(void *pCtx);						/* スクリプトの path_dir()（FindPathStep の結果。向き 0〜3 か -1） */
	BOOL	PickByScript	(DWORD dwTime, DWORD &dwTblID);			/* 敵のスクリプトの pick_target で狙いを選ぶ（TRUE=スクリプトが決めた。FALSE=使えないので C++ の選び方へ） */
	void	DropTarget		(BOOL bGiveUp = FALSE);					/* ターゲットを解除して帰り始める */
	BOOL	IsTargetValid	(PCHARINFO pCharTmp);					/* ターゲットがまだ追える状態か */
	BOOL	CanStep			(PCHARINFO pCharTmp, int x, int y, PDWORD pdwBlockPC = NULL);	/* そのマスへ1歩進めるか */
	BOOL	StepToward		(PCHARINFO pCharTmp, int nX, int nY);	/* 目標のマスへ1歩近づく */
	int		FindPathStep	(PCHARINFO pCharTmp, int nX, int nY);	/* 近くの範囲で道をさがして最初の1歩の向きを返す */
	BOOL	IsInSight		(PCHARINFO pCharTmp);					/* 間に通れないマスが無く見通せるか */
	BOOL	IsOverLeash		(void);									/* 開始位置から離れすぎたか */
	void	ResetAtHome		(DWORD dwTime);							/* 家に着いた：HPを戻す */
	BOOL	StepDirection	(PCHARINFO pCharTmp, int nDirection);	/* 指定の向きへ1歩進む */
	int		GetWanderArea	(BOOL bX);								/* うろつく範囲 */
	int		GetNextToDirection	(PCHARINFO pCharTmp);				/* となりにいればその向き(いなければ -1) */
	DWORD	FindNextToPC	(DWORD dwExcept);						/* となりにいるプレイヤーをくじで1人選ぶ */
	void	ChangeTarget	(DWORD dwTblID, DWORD dwTime);			/* 狙う相手を変える */

protected:
	BOOL	m_bInit;									/* 初回処理済み */
	DWORD	m_dwTargetLast;								/* 前回の順番のターゲット */
	DWORD	m_dwRestEnd;								/* うろつきの休みが終わる時間 */
	DWORD	m_dwLostTime;								/* ターゲットが探索範囲から外れた時間 */
	DWORD	m_dwStuckTime;								/* 進めなくなった時間(帰る途中) */
	BOOL	m_bGoHome;									/* 開始位置へ戻る途中 */
	BOOL	m_bGiveUp;									/* 追うのをあきらめて帰る途中（着いたらHPを戻す） */
	DWORD	m_dwGiveUpEnd;								/* あきらめてから、新しく探さずに帰る間の終わり */
	BOOL	m_bDetour;									/* 回り込み中（まっすぐより道さがしを先に使う） */
	DWORD	m_dwBattleSeen;								/* 前の順番で見た dwLastBattle（行動したかを知る） */
	BOOL	m_bMarch;									/* 拠点防衛の行進中（道さがしが開いた扉を通れるものとして見る） */
	DWORD	m_dwMarchProgress;							/* 行進で最後に進んだ・戦った時間（進めない時間を数える） */
	DWORD	m_dwMarchDetourEnd;							/* 回り込み（道さがしの道をたどる）を続ける終わりの時間 */
	DWORD	m_dwLastPickID;								/* スクリプトの候補の「前に狙っていた相手」（最後に狙った相手） */
	int		m_nBrainFail;								/* 狙い選びのスクリプト：続けて失敗した回数 */
	BOOL	m_bBrainOff;								/* 失敗が続いたので、この敵ではスクリプトを使わない */
	DWORD	m_dwBrainGen;								/* 最後に見たスクリプトの世代（書き換えを知る） */
	DWORD	m_dwBrainKey;								/* スクリプトの記憶（mem）の引き出し */
	BOOL	m_bBrainKeyed;								/* 記憶の引き出しを使った */
	BOOL	m_bDefGiveUp;								/* C++ の既定では諦める状態が続いている（should_giveup が false を返し続けても諦めさせる） */
	DWORD	m_dwDefGiveUpSince;							/* その状態になった時間 */
	DWORD	m_dwMarchNextDetour;						/* 次に回り込みの道をさがせる時間 */
	DWORD	m_dwMarchDiagUntil;							/* ななめにいる相手の前で止まって待つ締め切り（0=待っていない） */
} CCharProcSEARCH, *PCCharProcSEARCH;

extern unsigned long g_dwSearchPathCalls;			/* 道さがし（FindPathStep）を実行した回数（テスト用） */

/* Copyright(C)URARA-works 2006 */
