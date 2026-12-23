/* Copyright(C)URARA-works 2006 */
/* ========================================================================= */
/* ファイル名：	CharProcSTOPRAND.cpp										 */
/* 内容：		キャラ処理(止まるかランダム)クラス 実装ファイル				 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2006/01/16													 */
/* ========================================================================= */

#include "stdafx.h"
#include "SboSvrRecvCmd.h"
#include "CharProcSTOPRAND.h"
#include "SboSvrNpcBrain.h"

/* ========================================================================= */
/* 関数名：	CCharProcSTOPRAND::CCharProcSTOPRAND							 */
/* 内容：	コンストラクタ													 */
/* 日付：	2006/01/16														 */
/* ========================================================================= */

CCharProcSTOPRAND::CCharProcSTOPRAND()
{
}


/* ========================================================================= */
/* 関数名：	CCharProcSTOPRAND::Proc											 */
/* 内容：	処理															 */
/* 日付：	2006/01/16														 */
/* ========================================================================= */

BOOL CCharProcSTOPRAND::Proc(DWORD dwTime)
{
	BOOL bRet;
	DWORD dwTmp;
	char szTmp[2];

	bRet	= FALSE;
	dwTmp	= dwTime - m_dwLastTimeProc;

	if (dwTmp < 150) {
		goto Exit;
	}
	m_dwLastTimeProc		= dwTime;
	m_pChar->dwLastDotMove	= dwTime;

	/* 停止状態？ */
	if ((m_pChar->byEfect & 0x80) == 0) {
		goto Exit;
	}

	/* 動きのスクリプト(Lua)を持つ NPC は、スクリプトに効果を決めさせる（使えない・失敗した時は、そのまま今までの動き） */
	if (m_pChar->dwNpcScriptID) {
		int nBrain = ProcBrain (dwTime);
		if (nBrain >= 0) {
			bRet = (nBrain != 0);
			goto Exit;
		}
	}

	if (m_pChar->pszNpcSpeech && strlen (m_pChar->pszNpcSpeech)) {
		/* 指定最大値を取得 */
		szTmp[0] = m_pChar->pszNpcSpeech[0];
		szTmp[1] = 0;
		if (atoi (szTmp) == 0) {
			szTmp[0] = '8';
		}
		m_pChar->byEfect = (BYTE)(genrand () % atoi (szTmp));

	} else {
		m_pChar->byEfect = (BYTE)(genrand () % 8);
	}
	m_pChar->byEfect |= 0x80;
	SendCmdEFECTCHG (m_pChar->pID, m_pChar->dwTblID, m_pChar->byEfect);

	bRet = TRUE;
Exit:
	return bRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcSTOPRAND::ProcBrain									 */
/* 内容：	動きのスクリプト(Lua。docs/npc-brain.md)に効果を決めさせる		 */
/* 日付：	2026/12/23														 */
/* ========================================================================= */
/*
	今の 150ms 間隔・「止まっていない時だけ」はそのままで、効果を決める所だけスクリプトの decide(obs) に任せる。
	使える命令は effect(0〜7)（byEfect = n | 0x80 にして送る。今までと同じ）と wait(ms)（その間は呼ばない）だけ。
	obs.effect＝今の効果、obs.effectMax＝台詞の 1 文字目で決まる個数（今までの乱数の上限。無ければ 8）。
	返り値：-1=使えない・失敗したので今までの動きへ。0=待っている・wait した。1=効果を変えた
*/

int CCharProcSTOPRAND::ProcBrain(DWORD dwTime)
{
	NPCBRAINOBS Obs;
	NPCBRAINCMD Cmd;
	PMAPINFO pMap;
	int nMax;
	char szTmp[2];

	if ((m_pChar->byNpcType != NPCTYPE_STOPRAND) || (m_pChar->dwNpcScriptID == 0)) {
		return -1;
	}
	/* wait の最中はスクリプトを呼ばない（スクリプトが使えなくなっていても、今までの動きには戻さない） */
	if (m_Brain.bWait) {
		if ((int)(dwTime - m_Brain.dwWaitEnd) < 0) {
			return 0;
		}
		m_Brain.bWait = FALSE;
	}

	/* 台詞の 1 文字目＝効果の個数の上限（今までと同じ。無い・0 は 8） */
	nMax = 8;
	if (m_pChar->pszNpcSpeech && strlen (m_pChar->pszNpcSpeech)) {
		szTmp[0] = m_pChar->pszNpcSpeech[0];
		szTmp[1] = 0;
		if (atoi (szTmp) != 0) {
			nMax = atoi (szTmp);
		}
	}

	pMap = g_aMapInfo[m_pChar->dwMapID];
	ZeroMemory (&Obs, sizeof (Obs));
	Obs.nX			= (int)m_pChar->dwX;
	Obs.nY			= (int)m_pChar->dwY;
	Obs.nDir		= (int)m_pChar->byDirection;
	Obs.nStartX		= (int)m_pChar->dwStartX;
	Obs.nStartY		= (int)m_pChar->dwStartY;
	Obs.bNoArea		= true;
	Obs.bHasEffect	= true;
	Obs.nEffect		= (int)(m_pChar->byEfect & 0x7F);
	Obs.nEffectMax	= nMax;
	Obs.nMapW		= pMap->nCX;
	Obs.nMapH		= pMap->nCY;
	Obs.dwNow		= dwTime;
	Obs.nPcDir		= -1;

	if (BrainDecide (Obs, NPCALLOW_STOPRAND, Cmd) == FALSE) {
		return -1;
	}
	if (Cmd.nKind == NPCCMD_EFFECT) {
		m_pChar->byEfect = (BYTE)(Cmd.nEffect | 0x80);
		SendCmdEFECTCHG (m_pChar->pID, m_pChar->dwTblID, m_pChar->byEfect);
		return 1;
	}
	if (Cmd.nWaitMs > 0) {
		m_Brain.bWait = TRUE;
		m_Brain.dwWaitEnd = dwTime + (DWORD)Cmd.nWaitMs;
	}
	return 0;
}

/* Copyright(C)URARA-works 2006 */
