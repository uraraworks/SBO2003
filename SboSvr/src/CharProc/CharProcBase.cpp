/* Copyright(C)URARA-works 2006 */
/* ========================================================================= */
/* ファイル名：	CharProcBase.cpp											 */
/* 内容：		キャラ処理基底クラス 実装ファイル							 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2006/01/16													 */
/* ========================================================================= */

#include "stdafx.h"
#include "SboSvrRecvCmd.h"
#include "IncludeCharProc.h"
#include "SboSvrNpcBrain.h"

/* ========================================================================= */
/* 関数名：	CCharProcBase::CCharProcBase									 */
/* 内容：	コンストラクタ													 */
/* 日付：	2006/01/16														 */
/* ========================================================================= */

CCharProcBase::CCharProcBase()
{
	m_nPosX				= 0;
	m_nPosY				= 0;
	m_dwLastTimeProc	= 0;
	m_pChar				= NULL;
	ZeroMemory (&m_Brain, sizeof (m_Brain));
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::~CCharProcBase									 */
/* 内容：	デストラクタ													 */
/* 日付：	2006/01/16														 */
/* ========================================================================= */

CCharProcBase::~CCharProcBase()
{
	/* 動きのスクリプトに預けていた記憶(mem)を捨てる */
	if (m_Brain.bKeyed) {
		NpcBrainForgetChar (m_Brain.dwKey);
	}
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::Create											 */
/* 内容：	作成															 */
/* 日付：	2006/01/16														 */
/* ========================================================================= */

void CCharProcBase::Create(PCHARINFO pChar)
{
	m_pChar = pChar;
	m_nPosX = (int)m_pChar->dwX;
	m_nPosY = (int)m_pChar->dwY;
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::Proc												 */
/* 内容：	処理															 */
/* 日付：	2006/01/16														 */
/* ========================================================================= */

BOOL CCharProcBase::Proc(DWORD dwTime)
{
	BOOL bRet;
	DWORD dwTmp;

	bRet	= FALSE;
	dwTmp	= dwTime - m_dwLastTimeProc;

	if (dwTmp < 100) {
		goto Exit;
	}
	m_dwLastTimeProc = dwTime;

	bRet = TRUE;
Exit:
	return bRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::TalkPCScan										 */
/* 内容：	目の前で向かい合っているプレイヤーがいるか（村人の CheckTalkPC と同じ判定）	 */
/* ========================================================================= */

BOOL CCharProcBase::TalkPCScan(BOOL bApply, int *pnPcDir)
{
	int i, j, x, y;
	PMAPINFO pMap;
	PDWORD pData;
	PCHARINFO pCharTmp;

	pMap = g_aMapInfo[m_pChar->dwMapID];
	pData = pMap->paTblNoPC;
	for (j = 0; j < (int)pMap->dwCountTblNoPC; j ++) {
		if (pData[j] == -1) {
			break;
		}
		pCharTmp = g_aCharInfo[pData[j]];
		if (pCharTmp->byDirection >= 4) {
			continue;
		}
		/* 別の空間にいる人には気づかない */
		if (!IsSameSpace (m_pChar, pCharTmp)) {
			continue;
		}
		/* プレイヤーの目の前が自分？ */
		x = (int)pCharTmp->dwX + anPosAddTblX[pCharTmp->byDirection];
		y = (int)pCharTmp->dwY + anPosAddTblY[pCharTmp->byDirection];
		if ((x != (int)m_pChar->dwX) || (y != (int)m_pChar->dwY)) {
			continue;
		}
		if (pnPcDir) {
			*pnPcDir = (int)pCharTmp->byDirection;
		}
		/* プレイヤーの方を向く */
		if (bApply) {
			i = abyDirectionTbl[pCharTmp->byDirection];
			if (m_pChar->byDirection != (BYTE)i) {
				m_pChar->byDirection = (BYTE)i;
				m_pChar->byFlg |= CHARINFOFLG_DIRECTION;
			}
		}
		return TRUE;
	}

	return FALSE;
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::BrainDecide										 */
/* 内容：	動きのスクリプト(Lua)の decide に聞く（動かない・止まるかランダムの NPC 用）	 */
/*			スクリプトが無い・decide が無い・使えない（失敗が続いた）・失敗した時は FALSE（呼び側が今までの動きのまま）	 */
/* ========================================================================= */

BOOL CCharProcBase::BrainDecide(NPCBRAINOBS &Obs, int nAllow, NPCBRAINCMD &Cmd)
{
	NpcBrain *pBrain;
	std::string strErr;

	if (m_pChar->dwNpcScriptID == 0) {
		return FALSE;
	}
	pBrain = NpcBrainFor (m_pChar->dwNpcScriptID);
	if ((pBrain == NULL) || (pBrain->HasDecide () == false)) {
		return FALSE;
	}
	if (m_Brain.dwGen != (DWORD)pBrain->Gen ()) {
		/* スクリプトが読み込み直された（書き換え）：失敗の数えを戻す */
		m_Brain.dwGen = (DWORD)pBrain->Gen ();
		m_Brain.nFail = 0;
		m_Brain.bOff = FALSE;
	}
	if (m_Brain.bOff) {
		return FALSE;
	}
	m_Brain.dwKey = m_pChar->dwTblID;
	m_Brain.bKeyed = TRUE;
	if (pBrain->Decide (m_Brain.dwKey, Obs, Cmd, strErr, nAllow) == false) {
		/* 失敗：今までの動きへ退避（続けて失敗した NPC はスクリプトが変わるまで使わない） */
		m_Brain.bWait = FALSE;
		m_Brain.nFail ++;
		if (m_Brain.nFail >= NPCBRAIN_FAIL_MAX) {
			m_Brain.bOff = TRUE;
		}
		return FALSE;
	}
	m_Brain.nFail = 0;
	return TRUE;
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::GetPos											 */
/* 内容：	座標を取得														 */
/* 日付：	2006/01/16														 */
/* ========================================================================= */

void CCharProcBase::GetPos(BYTE &byPosX, BYTE &byPosY)
{
	byPosX = (BYTE)m_nPosX;
	byPosY = (BYTE)m_nPosY;
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::SetProc											 */
/* 内容：	処理を設定														 */
/* 日付：	2006/01/18														 */
/* ========================================================================= */

void CCharProcBase::SetProc(PCHARINFO pChar)
{
	PCCharProcBase pProc;

	pProc = (PCCharProcBase)pChar->pProc;
	SAFE_DELETE (pProc);
	pChar->pProc = NULL;							/* 消した後に処理が作られない種別でも、消した物を指したままにしない */

	switch (pChar->byNpcType) {
	case NPCTYPE_NOMOVE:
	case NPCTYPE_MOVERAND:
		/* 巡回ルートがあれば、動かない・ランダム移動の村人もルートを巡回する */
		if (pChar->byRouteCount >= 2) {
			pProc = new CCharProcMOVERAND;
			break;
		}
		if (pChar->byNpcType == NPCTYPE_MOVERAND) {
			pProc = new CCharProcMOVERAND;
		} else {
			pProc = new CCharProcNOMOVE;
		}
		break;
	case NPCTYPE_STOPRAND:			pProc = new CCharProcSTOPRAND;			break;	/* 止まるかランダム？ */
	case NPCTYPE_PUT:				pProc = new CCharProcPUT;				break;	/* NPC発生？ */
	case NPCTYPE_BATTLE1:			pProc = new CCharProcMOVERAND;			break;	/* ランダム移動？ */
	case NPCTYPE_SEARCH:
	case NPCTYPE_BATTLE2:			pProc = new CCharProcSEARCH;			break;	/* 検索してついていく？ */
	case NPCTYPE_BOMB:				pProc = new CCharProcBOMB;				break;	/* 爆弾 */
	case NPCTYPE_BOMBBLOCK:			pProc = new CCharProcBOMBBLOCK;			break;	/* 爆弾ゲームの壁 */
	case NPCTYPE_BLOCK:																/* 押せる */
	case NPCTYPE_BLOCK2:															/* 押せる(サイコロ) */
	case NPCTYPE_BLOCK3:															/* 押せる(サイコロ２) */
	case NPCTYPE_BLOCK4:															/* 押せる(サイコロ３) */
	case NPCTYPE_CHGPUSH:			pProc = new CCharProcBLOCK;				break;	/* 押せる(押せて話すと切り替え) */
	case NPCTYPE_SCORE:				pProc = new CCharProcSCORE;				break;	/* 得点板 */
	case NPCTYPE_NOBLOCK:															/* 移動しない(通り抜け可) */
	case NPCTYPE_BOMBITEM:			pProc = new CCharProcNOMOVE;			break;	/* 爆弾ゲームのアイテム */
	case NPCTYPE_USEMAGIC:			pProc = new CCharProcUSEMAGIC;			break;	/* 重なったキャラに魔法発動 */
	case NPCTYPE_ATACK:				pProc = new CCharProcATACK;				break;	/* 重なったキャラに攻撃 */
	case NPCTYPE_USEMAGICPARENT:	pProc = new CCharProcUSEMAGICPARENT;	break;	/* 魔法発動し続ける */
	case NPCTYPE_SEARCH2:			pProc = new CCharProcSEARCH2;			break;	/* 検索してついていく2 */
	case NPCTYPE_MERCENARY:			pProc = new CCharProcMERCENARY;			break;	/* 傭兵 */
	case NPCTYPE_QUESTNPC:			pProc = new CCharProcNOMOVE;			break;	/* 依頼の見えるNPC（動かない） */
	case NPCTYPE_SOCCER:			pProc = new CCharProcSOCCER;			break;	/* サッカー選手（ボールを押してゴールへ） */
	case NPCTYPE_MIMIC:																/* 宝箱の敵（正体前）：動かない・上向き固定 */
		pChar->byDirection		= 0;
		pChar->dwTargetTblID	= (DWORD)-1;
		pChar->dwLastBattle		= 0;
		pChar->byMimic			= 0;
		pChar->byFlg			|= CHARINFOFLG_DIRECTION;
		pProc = new CCharProcNOMOVE;
		break;

	}

	if (pProc) {
		pProc->Create (pChar);
		pChar->pProc = pProc;
	}
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::ChgTarget										 */
/* 内容：	ターゲット変更													 */
/* 日付：	2006/07/19														 */
/* ========================================================================= */

void CCharProcBase::ChgTarget(DWORD dwTblID, BYTE byDirection)
{
	m_pChar->dwTargetTblID = dwTblID;
	m_pChar->byDirection = byDirection;
	m_pChar->byFlg |= CHARINFOFLG_DIRECTION;
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::NpcProcSEARCH_Check								 */
/* 内容：	検索処理チェック												 */
/* 日付：	2003/10/12														 */
/* ========================================================================= */
BOOL CCharProcBase::NpcProcSEARCH_Check(PCHARINFO pChar, PCHARINFO pCharTmp, int nX, int nY, PDWORD pdwBlockPC)
{
	BOOL bRet;
	DWORD dwTblID;

	bRet = FALSE;
	/* 障害物にぶるかる？ */
	if (CheckCharBlock (pChar, pChar->dwMapID, nX, nY) == FALSE) {
		goto Exit;
	}

	dwTblID = CheckCharBlockPC (pChar->dwMapID, nX, nY, pChar->dwSpaceID);
	if (pdwBlockPC) {
		*pdwBlockPC = dwTblID;
	}
	/* プレイヤーにぶつかる？ */
	if (dwTblID != -1) {
		if ((pChar->byNpcType == NPCTYPE_BATTLE2) && !BossIgnores (pChar, g_aCharInfo[dwTblID])) {
			/* ぶつかるキャラにタゲ変更（ボスは BOT には変えない） */
			pChar->dwTargetTblID = dwTblID;
		}

	} else {
		/* イベントが配置されている？ */
		if (CheckEventBlock (pChar->dwMapID, (DWORD)nX, (DWORD)nY)) {
			goto Exit;
		}
	}

	bRet = TRUE;
Exit:
	return bRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::PartsMoveProc									 */
/* 内容：	移動パーツにのっていれば移動させる								 */
/* 日付：	2004/07/30														 */
/* ========================================================================= */

BOOL CCharProcBase::PartsMoveProc(PCHARINFO pChar)
{
	PMAPINFO pMap;
	BYTE byHitType;
	BOOL bMove, bRet;

	if (abs (timeGetTime () - pChar->dwLastDotMove) < 500) {
		return FALSE;
	}

	bRet = FALSE;
	pMap = g_aMapInfo[pChar->dwMapID];
	byHitType = (&g_aMapPartsInfo[pMap->pwMap[pChar->dwX + pChar->dwY * pMap->nCX]])->byHitType;

	bMove = TRUE;
	switch (byHitType) {
	case PARTSHIT_MOVEFRONT:	/* 一歩前へ進む */
		break;
	case PARTSHIT_MOVEUP:		/* 一歩上へ進む */
		pChar->byDirection = 0;
		break;
	case PARTSHIT_MOVEDOWN:		/* 一歩下へ進む */
		pChar->byDirection = 1;
		break;
	case PARTSHIT_MOVERIGHT:	/* 一歩左へ進む */
		pChar->byDirection = 2;
		break;
	case PARTSHIT_MOVELEFT:		/* 一歩右へ進む */
		pChar->byDirection = 3;
		break;
	default:
		bMove = FALSE;
		break;
	}
	if (bMove) {
		DWORD dwX, dwY, dwTblID;

		dwX = pChar->dwX + anPosAddTblX[pChar->byDirection];
		dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];
		bRet = CheckCharBlock (pChar->dwMapID, dwX, dwY);

		/* NPCとぶつかる？ */
		dwTblID = CheckCharBlockNPC (pChar->dwMapID, dwX, dwY, pChar->dwSpaceID, pChar);
		if ((dwTblID != -1) && (pChar->dwTblID != dwTblID)) {
			bRet = FALSE;
		}

		if (bRet) {
			pChar->dwX = dwX;
			pChar->dwY = dwY;
			pChar->byFlg |= CHARINFOFLG_MOVE;
		}
		pChar->byFlg |= CHARINFOFLG_DIRECTION;
	}

	return bRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcBase::MoveStartPosProc									 */
/* 内容：	開始位置に移動													 */
/* 日付：	2006/01/18														 */
/* ========================================================================= */

void CCharProcBase::MoveStartPosProc(PCHARINFO pChar)
{
	PMAPINFO pMap;

	pMap = g_aMapInfo[pChar->dwMapID];
	/* 誰かいる？ */
	if (pMap->dwCountTblNoPC > 0) {
		return;
	}

	/* 開始位置に移動 */
	pChar->dwMapID	= pChar->dwStartMapID;
	pChar->dwX		= pChar->dwStartX;
	pChar->dwY		= pChar->dwStartY;
}

/* Copyright(C)URARA-works 2006 */
