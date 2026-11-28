/* Copyright(C)URARA-works 2006 */
/* ========================================================================= */
/* ファイル名：	CharProcSOCCER.cpp											 */
/* 内容：		キャラ処理(サッカー選手)クラス 実装ファイル					 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2026/11/28													 */
/* ========================================================================= */
/*
	サッカー選手（段階1）
	・同じマップ・同じ空間のボール(NPCTYPE_BLOCK2)を探し、敵ゴールへ向けて押していく。
	  敵ゴールは、開始位置がコートの左半分なら右端、右半分なら左端。
	・歩き方は他のNPCと同じ方針：0.5 秒ごとの順番で1回に1つだけ（1歩か、押すか）、経路探索はしない。
	  - ボールの手前（敵ゴールと反対側）のマスへ行く。ボールと同じ列か敵ゴール側にいる時は、
	    いったん縦へずれてからボールの後ろへ回り込む。
	  - 手前のマスに着いたら、ボールの方を向いて押す（押す処理はプレイヤーと共通の CharPushByChar）。
	・コートの外へは出ない。
	・ボールがゴールのマスに入ったら（どちら側のゴールでも）定位置へ戻す。
	  点数・チーム分け・複数人の連携・キーパーはまだ無い（段階1）。
	・ボールがコートの端の行で壁にふさがれている時など、押せない時は動かずに待つ。
*/

#include "stdafx.h"
#include "SboSvrRecvCmd.h"
#include "SboSvrQuest.h"
#include "CharProcSOCCER.h"

/* 判断の間隔(ms)。ボールは 300ms 以内に続けて押せないので、それより長くする */
#define SOCCER_INTERVAL		(500)

/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::CCharProcSOCCER								 */
/* 内容：	コンストラクタ													 */
/* ========================================================================= */

CCharProcSOCCER::CCharProcSOCCER()
{
	m_dwBallTblID	= (DWORD)-1;
	m_nGoalCount	= 0;
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::Proc											 */
/* 内容：	処理(1回の順番で、1歩か押すかのどれか1つだけ)					 */
/* ========================================================================= */

BOOL CCharProcSOCCER::Proc(DWORD dwTime)
{
	PMAPINFO pMap;
	PCHARINFO pBall;
	int nDX, nBX, nBY, nTX;
	const SOCCERCOURT &Court = SoccerGetCourt ();

	if ((DWORD)(dwTime - m_dwLastTimeProc) < SOCCER_INTERVAL) {
		return FALSE;
	}
	m_dwLastTimeProc = dwTime;

	pMap = g_aMapInfo[m_pChar->dwMapID];
	/* 誰もいないマップでは動かない */
	if (pMap->dwCountTblNoPC == 0) {
		return FALSE;
	}
	/* コートの外にいる選手は動かさない（置き場所の間違い） */
	if (!InCourt ((int)m_pChar->dwX, (int)m_pChar->dwY)) {
		return FALSE;
	}
	pBall = FindBall (pMap);
	if (pBall == NULL) {
		return FALSE;
	}
	nBX = (int)pBall->dwX;
	nBY = (int)pBall->dwY;

	/* ゴールに入っていたら定位置へ戻す */
	if (IsGoalCell (nBX, nBY)) {
		return ResetBall (pBall, dwTime);
	}
	if (!InCourt (nBX, nBY)) {
		return FALSE;
	}

	/* 敵ゴールの向き（開始位置がコートの左半分なら右へ、右半分なら左へ） */
	nDX = ((int)m_pChar->dwStartX * 2 <= Court.nX1 + Court.nX2) ? 1 : -1;
	nTX = nBX - nDX;											/* ボールの手前（押す人が立つ）マス */

	/* ボールの先が通れない（壁・角・ほかのキャラ）、手前に立てない時は押せないので待つ */
	if (!IsFreeCell (nBX + nDX, nBY) || !IsFloorCell (nTX, nBY)) {
		return FALSE;
	}

	/* 手前のマスに着いている？ → ボールの方を向いて押す */
	if (((int)m_pChar->dwX == nTX) && ((int)m_pChar->dwY == nBY)) {
		return CharPushByChar (m_pChar, pBall);
	}

	return StepWalk (nBX, nBY, nDX);
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::StepWalk										 */
/* 内容：	ボールの手前のマスへ1歩近づく									 */
/*			ボールの敵ゴール側（同じ列を含む）にいる時は、ボールの行を避けて	 */
/*			縦へずれ、ボールの手前の列まで横へ戻ってから縦に合わせる		 */
/* ========================================================================= */

BOOL CCharProcSOCCER::StepWalk(int nBallX, int nBallY, int nDX)
{
	int nPX, nPY, nTX, nCenterY, nVert, nHori, nToBall;

	nPX = (int)m_pChar->dwX;
	nPY = (int)m_pChar->dwY;
	nTX = nBallX - nDX;
	nCenterY = (SoccerGetCourt ().nY1 + SoccerGetCourt ().nY2) / 2;
	nHori	= (nTX < nPX) ? 2 : 3;								/* 手前の列へ向かう横の向き */
	nToBall	= (nBallY < nPY) ? 0 : 1;							/* ボールの行へ向かう縦の向き */

	if ((nPX - nBallX) * nDX >= 0) {
		/* ボールと同じ列か敵ゴール側 */
		if (nPY == nBallY) {
			/* ボールと同じ行：中央の行の方へ縦にずれる（だめなら反対へ） */
			nVert = (nPY > nCenterY) ? 0 : 1;
			return TryStep (nVert) || TryStep (nVert ^ 1);
		}
		/* ボールの行ではない：手前の列へ横へ戻る（ふさがれたらボールの行から遠ざかる縦へ） */
		return TryStep (nHori) || TryStep (nToBall ^ 1);
	}
	/* ボールの手前側 */
	if (nPX != nTX) {
		return TryStep (nHori) || TryStep (nToBall);
	}
	return TryStep (nToBall);
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::TryStep										 */
/* 内容：	指定の向きへ1歩進む												 */
/* ========================================================================= */

BOOL CCharProcSOCCER::TryStep(int nDirection)
{
	int x, y;

	x = (int)m_pChar->dwX + anPosAddTblX[nDirection];
	y = (int)m_pChar->dwY + anPosAddTblY[nDirection];
	if (!IsFreeCell (x, y)) {
		return FALSE;
	}
	m_pChar->byDirection = (BYTE)nDirection;
	m_pChar->byFlg |= CHARINFOFLG_DIRECTION;
	m_pChar->dwX = (DWORD)x;
	m_pChar->dwY = (DWORD)y;
	m_pChar->byFlg |= CHARINFOFLG_MOVE;
	m_pChar->dwLastDotMove = g_dwTime;

	return TRUE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::FindBall										 */
/* 内容：	同じマップ・同じ空間のボールを探す								 */
/* ========================================================================= */

PCHARINFO CCharProcSOCCER::FindBall(PMAPINFO pMap)
{
	int i;
	PDWORD pData;

	if (m_dwBallTblID < (DWORD)g_aCharInfo.GetSize ()) {
		if (IsBall (g_aCharInfo[m_dwBallTblID])) {
			return g_aCharInfo[m_dwBallTblID];
		}
	}
	m_dwBallTblID = (DWORD)-1;
	pData = pMap->paTblNoNPC;
	for (i = 0; i < (int)pMap->dwCountTblNoNPC; i ++) {
		if (pData[i] == -1) {
			break;
		}
		if (IsBall (g_aCharInfo[pData[i]])) {
			m_dwBallTblID = pData[i];
			return g_aCharInfo[m_dwBallTblID];
		}
	}
	return NULL;
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::IsBall											 */
/* 内容：	ボール（押せるサイコロ NPCTYPE_BLOCK2）か						 */
/* ========================================================================= */

BOOL CCharProcSOCCER::IsBall(PCHARINFO pCharTmp)
{
	if ((pCharTmp == NULL) || (pCharTmp == m_pChar)) {
		return FALSE;
	}
	return (pCharTmp->byNpcType == NPCTYPE_BLOCK2) &&
		   (pCharTmp->dwMapID == m_pChar->dwMapID) &&
		   IsSameSpace (m_pChar, pCharTmp);
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::InCourt										 */
/* 内容：	コートの床の範囲内か											 */
/* ========================================================================= */

BOOL CCharProcSOCCER::InCourt(int x, int y)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();

	return (x >= Court.nX1) && (x <= Court.nX2) && (y >= Court.nY1) && (y <= Court.nY2);
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::IsGoalCell										 */
/* 内容：	ゴールのマスか（左右の端の、ゴールの行）						 */
/* ========================================================================= */

BOOL CCharProcSOCCER::IsGoalCell(int x, int y)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();

	return ((x == Court.nX1) || (x == Court.nX2)) && (y >= Court.nGoalY1) && (y <= Court.nGoalY2);
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::IsFloorCell									 */
/* 内容：	コートの中で、地形が歩ける・ボールが通れるマスか				 */
/* ========================================================================= */

BOOL CCharProcSOCCER::IsFloorCell(int x, int y)
{
	PMAPINFO pMap;
	BYTE byHitType;

	if (!InCourt (x, y)) {
		return FALSE;
	}
	pMap = g_aMapInfo[m_pChar->dwMapID];
	if ((x >= (int)pMap->nCX) || (y >= (int)pMap->nCY)) {
		return FALSE;
	}
	byHitType = (&g_aMapPartsInfo[pMap->pwMap[x + y * pMap->nCX]])->byHitType;
	return (byHitType == PARTSHIT_NONE) ||
		   (byHitType == PARTSHIT_FOOTMARK_SNOW) ||
		   (byHitType == PARTSHIT_FOOTMARK_SAND) ||
		   (byHitType == PARTSHIT_WATERRIPPLE);
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::IsFreeCell										 */
/* 内容：	歩ける・ボールが通れるマスで、イベント・キャラが重なっていないか	 */
/* ========================================================================= */

BOOL CCharProcSOCCER::IsFreeCell(int x, int y)
{
	int i;
	PMAPINFO pMap;
	PDWORD pData;
	PCHARINFO pCharTmp;

	if (!IsFloorCell (x, y)) {
		return FALSE;
	}
	if (CheckEventBlock (m_pChar->dwMapID, (DWORD)x, (DWORD)y)) {
		return FALSE;
	}
	/* プレイヤーと重ならない */
	pMap = g_aMapInfo[m_pChar->dwMapID];
	pData = pMap->paTblNoPC;
	for (i = 0; i < (int)pMap->dwCountTblNoPC; i ++) {
		if (pData[i] == -1) {
			break;
		}
		pCharTmp = g_aCharInfo[pData[i]];
		if (!IsSameSpace (m_pChar, pCharTmp)) {
			continue;
		}
		if ((pCharTmp->dwX == (DWORD)x) && (pCharTmp->dwY == (DWORD)y)) {
			return FALSE;
		}
	}
	/* ほかのNPC（ボール含む）と重ならない */
	if (CheckCharBlockNPC2 (m_pChar->dwTblID, m_pChar->dwMapID, (DWORD)x, (DWORD)y, m_pChar->dwSpaceID) != -1) {
		return FALSE;
	}
	return TRUE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSOCCER::ResetBall										 */
/* 内容：	ボールを定位置へ戻す（定位置に誰かいる間は戻さず待つ）			 */
/* ========================================================================= */

BOOL CCharProcSOCCER::ResetBall(PCHARINFO pBall, DWORD dwTime)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();

	if (CheckCharBlockNPC2 (pBall->dwTblID, pBall->dwMapID, (DWORD)Court.nBallX, (DWORD)Court.nBallY, pBall->dwSpaceID) != -1) {
		return FALSE;
	}
	pBall->dwXBack = pBall->dwX = (DWORD)Court.nBallX;
	pBall->dwYBack = pBall->dwY = (DWORD)Court.nBallY;
	pBall->dwLastDotMove = dwTime;
	SendCmdCHARPOS (pBall->pID, pBall->dwTblID, 1, 2);
	m_nGoalCount ++;

	return TRUE;
}

/* Copyright(C)URARA-works 2006 */
