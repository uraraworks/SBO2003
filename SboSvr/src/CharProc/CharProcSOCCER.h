/* Copyright(C)URARA-works 2006 */
/* ========================================================================= */
/* ファイル名：	CharProcSOCCER.h											 */
/* 内容：		キャラ処理(サッカー選手)クラス 定義ファイル					 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2026/11/28													 */
/* ========================================================================= */

#pragma once

#include "CharProcBase.h"

/* ========================================================================= */
/* コートの定義（今はマップ007の1面だけ。座標はここだけに置く）				 */
/*   床は x32〜42・y63〜67（11×5）。四隅は壁。								 */
/*   ゴールは左右の端（x32 と x42）の y64〜66 のマス。						 */
/*   入口は床の上の壁の切れ目（x37・y62。パーツ38の扉）。下（y68）は壁。	 */
/*   選手は入口まで経路探索で歩き、入口を通って床へ入る（SboSvrSoccer.cpp）。 */
/*   後で管理画面から決められるようにする時は、SoccerGetCourt を				 */
/*   マップごとの設定を返すものに替える。									 */
/* ========================================================================= */

typedef struct _SOCCERCOURT {
	DWORD	dwMapID;													/* コートのあるマップ（マップ007） */
	int		nX1, nY1, nX2, nY2;											/* 床の範囲（左上・右下。両端を含む） */
	int		nGoalY1, nGoalY2;											/* ゴールの縦の範囲（左端 nX1 と右端 nX2 のこの行がゴール） */
	int		nBallX, nBallY;												/* ボールの定位置（ゴール後に戻す） */
	int		nGateX, nGateY;												/* 入口のマス（床の外の、床に隣り合うマス。選手が出入りする） */
	int		nScoreY;													/* 得点板 NPC の行（この行の ±1 行を探す） */
} SOCCERCOURT, *PSOCCERCOURT;

/* 組み込みの既定のコート（サブゲーム情報にサッカーの設定が無い時に使う） */
inline const SOCCERCOURT &SoccerGetCourtDefault(void)
{
	static const SOCCERCOURT Court = {7, 32, 63, 42, 67, 64, 66, 37, 65, 37, 62, 62};
	return Court;
}

/* 今のコート（サブゲーム情報のサッカーの設定があればそれ。試合の間は変わらず、次の試合開始から新しい値。SboSvrSoccerConfig.cpp） */
extern const SOCCERCOURT &SoccerGetCourt(void);

/* ========================================================================= */
/* クラス宣言																 */
/* ========================================================================= */

typedef class CCharProcSOCCER : public CCharProcBase
{
public:
	CCharProcSOCCER();									/* コンストラクタ */

	BOOL Proc			(DWORD dwTime);							/* 処理 */
	int  GetGoalCount	(void)		{ return m_nGoalCount; }	/* ボールをゴールへ入れた(戻した)回数 */

protected:
	PCHARINFO	FindBall		(PMAPINFO pMap);					/* 同じマップ・同じ空間のボールを探す */
	BOOL		IsBall			(PCHARINFO pCharTmp);				/* ボールか */
	BOOL		InCourt			(int x, int y);						/* コートの床の範囲内か */
	BOOL		IsFloorCell		(int x, int y);						/* コートの中で、地形が歩ける・ボールが通れるマスか */
	BOOL		IsFreeCell		(int x, int y);						/* 上に加えて、イベント・キャラが重なっていないか */
	BOOL		IsGoalCell		(int x, int y);						/* ゴールのマスか */
	BOOL		TryStep			(int nDirection);					/* 指定の向きへ1歩進む（進めなければ FALSE） */
	BOOL		StepWalk		(int nBallX, int nBallY, int nDX);	/* ボールの手前のマスへ1歩近づく */
	BOOL		ResetBall		(PCHARINFO pBall, DWORD dwTime);	/* ボールを定位置へ戻す */

	DWORD		m_dwBallTblID;										/* 覚えているボールのキャラ番号 */
	int			m_nGoalCount;										/* ゴールの回数 */
} CCharProcSOCCER, *PCCharProcSOCCER;

/* Copyright(C)URARA-works 2006 */
