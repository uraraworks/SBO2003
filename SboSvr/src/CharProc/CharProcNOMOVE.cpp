/* Copyright(C)URARA-works 2006 */
/* ========================================================================= */
/* ファイル名：	CharProcNOMOVE.cpp											 */
/* 内容：		キャラ処理(移動しない)クラス 実装ファイル					 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2006/01/17													 */
/* ========================================================================= */

#include "stdafx.h"
#include "SboSvrRecvCmd.h"
#include "CharProcNOMOVE.h"
#include "SboSvrNpcBrain.h"

/* 動きのスクリプトの判断を呼ぶ間隔(ms)（今の Proc の 0.5 秒） */
#define NOMOVE_BRAINTIME	(500)
/* 目の前でプレイヤーと向かい合っている間は、wait をこの時間(ms)以上に延ばす（村人の MOVERAND_TALKREST と同じ） */
#define NOMOVE_TALKREST		(3000)

/* ========================================================================= */
/* 関数名：	CCharProcNOMOVE::CCharProcNOMOVE								 */
/* 内容：	コンストラクタ													 */
/* 日付：	2006/01/17														 */
/* ========================================================================= */

CCharProcNOMOVE::CCharProcNOMOVE()
{
}


/* ========================================================================= */
/* 関数名：	CCharProcNOMOVE::Proc											 */
/* 内容：	処理															 */
/* 日付：	2006/01/17														 */
/* ========================================================================= */

BOOL CCharProcNOMOVE::Proc(DWORD dwTime)
{
	BOOL bRet, bResult;

	bRet = FALSE;
	if (abs (dwTime - m_pChar->dwLastDotMove) < 500) {
		goto Exit;
	}

	bResult = PartsMoveProc (m_pChar);

	if (bResult) {
		m_pChar->dwLastDotMove = timeGetTime ();
	} else if (m_pChar->dwNpcScriptID && ((m_pChar->byNpcType == NPCTYPE_NOMOVE) || (m_pChar->byNpcType == NPCTYPE_NOBLOCK))) {
		/* 動きのスクリプト(Lua)を持つ動かない NPC は、スクリプトに判断させる（使えない・失敗した時は、そのまま何もしない今までの動き） */
		ProcBrain (dwTime);
	}

	bRet = TRUE;
Exit:
	return bRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcNOMOVE::ProcBrain										 */
/* 内容：	動きのスクリプト(Lua。docs/npc-brain.md)に判断させる			 */
/* 日付：	2026/12/23														 */
/* ========================================================================= */
/*
	村人（CCharProcMOVERAND::ProcBrain）と同じ decide(obs) を使うが、使える命令は face・wait・effect だけ（step は不正＝その回は退避）。
	  ・呼ぶのは 0.5 秒おき・移動パーツの処理の後。誰もいないマップでは呼ばない（村人と同じ）
	  ・目の前で向かい合っているプレイヤーがいる間（動かない NPC だけ。通り抜け可は見ない）は、wait の最中ならそちらを向いて wait を延ばす
	  ・obs は村人と同じ項目（行動範囲 areaX・areaY・巡回は無し。effect が付く）。巡回ルートのある NPC は村人の処理（MOVERAND）なのでここへは来ない
	返り値：TRUE=向きや効果を変えた
*/

BOOL CCharProcNOMOVE::ProcBrain(DWORD dwTime)
{
	NPCBRAINOBS Obs;
	NPCBRAINCMD Cmd;
	PMAPINFO pMap;
	BOOL bPc;
	int nPcDir;

	if ((DWORD)(dwTime - m_dwLastTimeProc) < NOMOVE_BRAINTIME) {
		return FALSE;
	}
	m_dwLastTimeProc = dwTime;

	/* 誰もいない？ */
	pMap = g_aMapInfo[m_pChar->dwMapID];
	if (pMap->dwCountTblNoPC == 0) {
		return FALSE;
	}

	nPcDir = -1;
	bPc = (m_pChar->byNpcType == NPCTYPE_NOMOVE) ? TalkPCScan (FALSE, &nPcDir) : FALSE;

	/* wait の最中：話しかけられたら振り向いて延ばす（スクリプトは呼ばない） */
	if (m_Brain.bWait) {
		if ((int)(dwTime - m_Brain.dwWaitEnd) < 0) {
			if (bPc) {
				TalkPCScan (TRUE, NULL);
				if ((int)(dwTime + NOMOVE_TALKREST - m_Brain.dwWaitEnd) > 0) {
					m_Brain.dwWaitEnd = dwTime + NOMOVE_TALKREST;
				}
				return TRUE;
			}
			return FALSE;
		}
		m_Brain.bWait = FALSE;
	}

	ZeroMemory (&Obs, sizeof (Obs));
	Obs.nX			= (int)m_pChar->dwX;
	Obs.nY			= (int)m_pChar->dwY;
	Obs.nDir		= (int)m_pChar->byDirection;
	Obs.nStartX		= (int)m_pChar->dwStartX;
	Obs.nStartY		= (int)m_pChar->dwStartY;
	Obs.bNoArea		= true;
	Obs.bHasEffect	= true;
	Obs.nEffect		= (int)(m_pChar->byEfect & 0x7F);
	Obs.nMapW		= pMap->nCX;
	Obs.nMapH		= pMap->nCY;
	Obs.dwNow		= dwTime;
	Obs.bPc			= bPc ? true : false;
	Obs.nPcDir		= bPc ? nPcDir : -1;

	if (BrainDecide (Obs, NPCALLOW_STILL, Cmd) == FALSE) {
		return FALSE;
	}
	switch (Cmd.nKind) {
	case NPCCMD_FACE:
		if (m_pChar->byDirection != (BYTE)Cmd.nDir) {
			m_pChar->byDirection = (BYTE)Cmd.nDir;
			m_pChar->byFlg |= CHARINFOFLG_DIRECTION;
		}
		return TRUE;
	case NPCCMD_EFFECT:
		m_pChar->byEfect = (BYTE)(Cmd.nEffect | 0x80);
		SendCmdEFECTCHG (m_pChar->pID, m_pChar->dwTblID, m_pChar->byEfect);
		return TRUE;
	default:
		if (Cmd.nWaitMs > 0) {
			m_Brain.bWait = TRUE;
			m_Brain.dwWaitEnd = dwTime + (DWORD)Cmd.nWaitMs;
		}
		return FALSE;
	}
}

/* Copyright(C)URARA-works 2006 */
