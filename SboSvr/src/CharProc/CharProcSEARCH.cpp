/* Copyright(C)URARA-works 2006 */
/* ========================================================================= */
/* ファイル名：	CharProcSEARCH.cpp											 */
/* 内容：		キャラ処理(検索してついていく)クラス 実装ファイル			 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2006/01/17													 */
/* ========================================================================= */
/*
	動き方（2026/11 改修。「検索して追尾」「戦闘２」の敵が使う）
	・サーバー負荷を抑えるため、これまでどおり 0.5 秒に1回の自分の順番で
	  「探す」「1歩進む」「向きを変える」のどれか1つだけをする。経路探索はしない。
	・探し方：以前は探索範囲のマスを1回に1マスずつ順番に調べていた（探索3で一巡約25秒）。
	  1マス調べるたびにマップのプレイヤー一覧を1回なめていたので、同じ1回のなめで
	  「探索範囲の中で一番近いプレイヤー」を選ぶようにした。手間は同じで、すぐ気づく。
	  （見つけても 30% は見逃すのは従来どおり）
	・見つける前：開始位置の近く（行動範囲、ただし最大3マス。未設定は2マス）をゆっくりうろつく。
	・追いかける：1回の順番で、移動確率(未設定は20%)の確率で目標へ近い方へ1歩。
	  ふさがっていたらもう一方の軸、それもだめなら横へよける。
	  探索範囲(+2マス)から3秒外れる、または10秒進めなければあきらめる。
	・あきらめたら：以前は開始位置へ瞬間移動していたが、歩いて戻る。
	  戻る途中で10秒進めなかった時だけ、最後の手段として瞬間移動する。

	2026/11/12 敵のアルゴリズム改善
	・見つける時は、間に通れないマス（壁など）が無いかを見る。壁の向こうの人には気づかない
	  （以前は壁越しに気づいて、壁に張り付いたまま「あきらめる→すぐ見つけ直す」をくり返していた）
	・あきらめたら、家に着くまで（最大10秒）は新しく探さない。家に着いたらHPを満タンに戻す
	・開始位置から離れすぎたら（探索範囲の2倍＋4マス）あきらめる（どこまでも引っぱって行けないように）
	・まっすぐ進めない時は、近くの範囲で道をさがして回り込む（横へよけるくじ引きはやめた）。
	  行き先は「相手のとなりの空いているマス」なので、何匹かいると囲むように動く
	・進めるかを調べるだけでは狙う相手を変えない（以前はよける候補のマスにいた人へ変わっていた）。
	  まっすぐ進む先を別の人がふさいでいる時だけ、その人に狙いを変える
	・マップから人がいなくなったら、開始位置に戻ってHPを満タンにする

	2026/11/13 回り込みと狙う相手の変え方（戦闘２）
	・以前は、まっすぐ進めない時に「もう一方の軸へ1歩」を道さがしより先に試していた。
	  L字の壁などでは、道さがしが壁の端へ向かわせても、次の順番でもう一方の軸の1歩が
	  相手の高さへ引き戻すので、壁の前を上下に行ったり来たりしていた。
	  まっすぐ進めなくなったら道さがしを先に使い、回り込み中はその道をたどり続ける
	  （相手のとなりに着く・相手が変わる・道が見つからない時に回り込みをやめる）。
	  道さがしの範囲も少し広げた（外側4→6マス、一辺32→40マス）
	・狙いの相手がとなりにいない（壁で回り込めない等）のに、別のプレイヤーがとなりにいたら、
	  そのプレイヤーに狙いを変えて殴る
	・狙いの相手がとなりにいても、ほかのプレイヤーもとなりにいる（囲まれている）時は、
	  自分が行動するたびに半分の確率で、となりの別のプレイヤーへ狙いを変える
*/

#include "stdafx.h"
#include "SboSvrRecvCmd.h"
#include "SboSvrSendCmd.h"
#include "SboSvrBattleProc.h"
#include "SboSvrQuest.h"
#include "SboSvrCharInfoTimerProc.h"
#include "CharProcSEARCH.h"
#include "SboSvrNpcBrain.h"
#include "CharProcMERCENARY.h"
#include <algorithm>

/* 判定の間隔(ms)。従来と同じ */
#define SEARCH_PROCTIME			(500)
/* 1歩動いてから次に動けるまでの時間(ms)。クライアントが1マス歩ききる時間 */
#define SEARCH_STEPTIME			(320)
/* 見つけても見逃す確率(%)。従来と同じ */
#define SEARCH_MISSRATE			(30)
/* 追いかける時の歩く確率が未設定(0)の時の値(%)。従来と同じ */
#define SEARCH_DEFAULTCHASE		(20)
/* 探索範囲から外れてからあきらめるまで(ms) */
#define SEARCH_LOSTTIME			(3000)
/* 進めなくなってからあきらめるまで(ms) */
#define SEARCH_STUCKTIME		(10000)
/* 探索範囲から外れたとみなす余裕(マス) */
#define SEARCH_LOSTMARGIN		(2)
/* あきらめた後、新しく探さずに帰る長さ(ms) */
#define SEARCH_GIVEUPTIME		(10000)
/* 開始位置から離れてよい距離：探索範囲 × 2 ＋ これ(マス) */
#define SEARCH_LEASHMARGIN		(4)
/* 道さがしで見る範囲：自分と目標を囲む四角の外側にこれだけ広げる(マス) */
#define SEARCH_PATHMARGIN		(6)
/* 道さがしで見る範囲の一辺の最大(マス) */
#define SEARCH_PATHMAX			(40)
/* 囲まれている時、行動するたびにとなりの別のプレイヤーへ狙いを変える確率(%) */
#define SEARCH_SWITCHRATE		(50)
/* スクリプトの should_giveup が false を返し続けても、C++ の既定で諦める状態がこれだけ続いたら諦める(ms) */
#define SEARCH_GIVEUPMAX		(30000)
/* 追う時の道さがし（FindPathStep）を実行した回数（テスト用。pick_move が path_dir() を呼ばない時は増えない事の確認） */
unsigned long g_dwSearchPathCalls = 0;

/* 動きのスクリプト(Lua)の敵のフック（pick_target・should_giveup・pick_move）を使える種別：戦闘２と追尾（段階 3a。追尾は特技を使わないので pick_magic は対象外） */
static inline BOOL IsScriptEnemy(PCHARINFO pChar)
{
	return (pChar->byNpcType == NPCTYPE_BATTLE2) || (pChar->byNpcType == NPCTYPE_SEARCH);
}

/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::CCharProcSEARCH								 */
/* 内容：	コンストラクタ													 */
/* 日付：	2006/01/17														 */
/* ========================================================================= */

CCharProcSEARCH::CCharProcSEARCH()
{
	m_bInit			= FALSE;
	m_bGoHome		= FALSE;
	m_dwRestEnd		= 0;
	m_dwLostTime	= 0;
	m_dwStuckTime	= 0;
	m_dwTargetLast	= (DWORD)-1;
	m_bGiveUp		= FALSE;
	m_dwGiveUpEnd	= 0;
	m_bDetour		= FALSE;
	m_dwBattleSeen	= 0;
	m_bMarch		= FALSE;
	m_dwMarchProgress	= 0;
	m_dwMarchDetourEnd	= 0;
	m_dwMarchNextDetour	= 0;
	m_dwMarchDiagUntil	= 0;
	m_dwLastPickID		= (DWORD)-1;
	m_nBrainFail		= 0;
	m_bBrainOff			= FALSE;
	m_dwBrainGen		= 0;
	m_dwBrainKey		= 0;
	m_bBrainKeyed		= FALSE;
	m_bDefGiveUp		= FALSE;
	m_dwDefGiveUpSince	= 0;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::~CCharProcSEARCH								 */
/* 内容：	デストラクタ													 */
/* ========================================================================= */

CCharProcSEARCH::~CCharProcSEARCH()
{
	/* 狙い選びのスクリプトに預けていた記憶(mem)を捨てる */
	if (m_bBrainKeyed) {
		NpcBrainForgetChar (m_dwBrainKey);
	}
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::Proc											 */
/* 内容：	処理															 */
/* 日付：	2006/01/17														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::Proc(DWORD dwTime)
{
	BOOL bRet, bResult;
	DWORD dwTblID;
	PMAPINFO pMap;
	PCHARINFO pCharTmp;

	bRet = FALSE;

	if ((DWORD)(dwTime - m_dwLastTimeProc) < SEARCH_PROCTIME) {
		goto Exit;
	}
	/* 最後に動いてから1マス歩ききる時間がたっていない */
	if ((DWORD)(dwTime - m_pChar->dwLastDotMove) < SEARCH_STEPTIME) {
		goto Exit;
	}
	m_dwLastTimeProc = dwTime;

	if (m_bInit == FALSE) {
		/* みんなが同時に動き出さないよう、最初の休みをばらけさせる */
		m_bInit		= TRUE;
		m_dwRestEnd	= dwTime + (DWORD)(genrand () % 4000);
	}

	bResult = PartsMoveProc (m_pChar);
	if (bResult) {
		m_pChar->dwLastDotMove = dwTime;
		goto Exit;
	}

	/* 拠点防衛の組の空間で出た敵は、拠点へ行進する（ふだんのマップの敵は下の今までの動き） */
	if (IsMarching ()) {
		bRet = ProcMarch (dwTime);
		goto Exit;
	}

	pMap = g_aMapInfo[m_pChar->dwMapID];
	/* 誰もいない？ */
	if (pMap->dwCountTblNoPC == 0) {
		/* 戦っていた・帰る途中なら、開始位置に戻ってHPを満タンにしておく */
		if ((m_pChar->dwTargetTblID != -1) || m_bGoHome) {
			m_pChar->dwTargetTblID	= -1;
			m_pChar->dwLastBattle	= 0;
			m_dwTargetLast	= (DWORD)-1;
			m_bGoHome		= FALSE;
			m_bGiveUp		= TRUE;
			m_bDetour		= FALSE;
			if ((m_pChar->dwX != m_pChar->dwStartX) || (m_pChar->dwY != m_pChar->dwStartY)) {
				m_pChar->dwX = m_pChar->dwStartX;
				m_pChar->dwY = m_pChar->dwStartY;
				m_pChar->dwLastDotMove = dwTime;
				SendCmdCHARPOS (m_pChar->pID, m_pChar->dwTblID, 1, 2);
			}
			ResetAtHome (dwTime);
		}
		goto Exit;
	}

	/* ターゲットがいる？（攻撃されて設定された時もここへ来る） */
	if (m_pChar->dwTargetTblID != -1) {
		bRet = ProcTarget (dwTime);
		goto Exit;
	}
	m_dwTargetLast = (DWORD)-1;

	/* あきらめて帰る途中は、しばらく新しく探さない */
	if (m_bGoHome && m_bGiveUp && ((int)(dwTime - m_dwGiveUpEnd) < 0)) {
		bRet = ProcGoHome (dwTime);
		goto Exit;
	}

	/* 探索範囲で一番近いプレイヤーを探す（スクリプトを持つ敵は pick_target が決める。使えない時は今までの選び方） */
	if ((m_pChar->dwNpcScriptID == 0) || !IsScriptEnemy (m_pChar) || (PickByScript (dwTime, dwTblID) == FALSE)) {
		dwTblID = FindTarget ();
		if ((dwTblID != -1) && (genrand () % 100 < SEARCH_MISSRATE)) {
			dwTblID = (DWORD)-1;							/* 見逃す */
		}
	}
	if (dwTblID != -1) {
		pCharTmp = g_aCharInfo[dwTblID];
		m_pChar->dwTargetTblID = dwTblID;
		m_dwLastPickID = dwTblID;
		m_bGoHome	= FALSE;
		m_bGiveUp	= FALSE;
		if (m_pChar->byNpcType == NPCTYPE_BATTLE2) {
			if (m_pChar->dwLastBattle == 0) {
				/* 初回は即攻撃させる */
				m_pChar->dwLastBattle = 1;
			}
		}
		/* 見つけたプレイヤーの方を向く */
		{
			int nDX = (int)pCharTmp->dwX - (int)m_pChar->dwX;
			int nDY = (int)pCharTmp->dwY - (int)m_pChar->dwY;
			BYTE byDirection;
			if (abs (nDX) > abs (nDY)) {
				byDirection = (nDX < 0) ? 2 : 3;
			} else {
				byDirection = (nDY < 0) ? 0 : 1;
			}
			if ((nDX || nDY) && (m_pChar->byDirection != byDirection)) {
				m_pChar->byDirection = byDirection;
				m_pChar->byFlg |= CHARINFOFLG_DIRECTION;
			}
		}
		bRet = TRUE;
		goto Exit;
	}

	if (m_bGoHome) {
		bRet = ProcGoHome (dwTime);
	} else {
		bRet = ProcWander (dwTime);
	}

Exit:
	return bRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::ProcTarget										 */
/* 内容：	ターゲットを追いかける											 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::ProcTarget(DWORD dwTime)
{
	int nX, nY, nDX, nDY, nRate, nReason, nAnswer;
	BYTE byDirection;
	BOOL bFlg, bActed, bLostDrop;
	DWORD dwTblID;
	PCHARINFO pCharTmp;

	pCharTmp = g_aCharInfo[m_pChar->dwTargetTblID];

	/* 新しいターゲット？（自分で見つけた・攻撃された・ぶつかった） */
	if (m_dwTargetLast != m_pChar->dwTargetTblID) {
		m_dwTargetLast	= m_pChar->dwTargetTblID;
		m_dwStuckTime	= dwTime;
		m_dwLostTime	= 0;
		m_bDefGiveUp	= FALSE;
		m_bGoHome		= FALSE;
		m_bGiveUp		= FALSE;
		m_bDetour		= FALSE;
	}
	if ((m_pChar->byNpcType == NPCTYPE_BATTLE2) && (m_pChar->dwLastBattle == 0)) {
		m_pChar->dwLastBattle = 1;
	}
	/* 前の順番から行動した？（戦闘処理が行動するたびに dwLastBattle を今の時間にする） */
	bActed = FALSE;
	if ((m_pChar->dwLastBattle > 1) && (m_dwBattleSeen > 1) && (m_pChar->dwLastBattle != m_dwBattleSeen)) {
		bActed = TRUE;
	}
	m_dwBattleSeen = m_pChar->dwLastBattle;

	if (IsTargetValid (pCharTmp) == FALSE) {
		DropTarget ();
		return FALSE;
	}

	/* 戦闘２：となりのプレイヤーへ狙いを変える（眠っている間は変えない） */
	if ((m_pChar->byNpcType == NPCTYPE_BATTLE2) && (IsSleep (m_pChar) == FALSE)) {
		dwTblID = (DWORD)-1;
		if (GetNextToDirection (pCharTmp) < 0) {
			/* 狙いの相手はとなりにいないのに、別のプレイヤーがとなりにいる？ その人を殴る */
			dwTblID = FindNextToPC (pCharTmp->dwTblID);
		} else if (bActed && ((int)(genrand () % 100) < SEARCH_SWITCHRATE)) {
			/* 囲まれている？ 行動するたびに、ときどきとなりの別の人へ */
			dwTblID = FindNextToPC (pCharTmp->dwTblID);
		}
		if (dwTblID != -1) {
			ChangeTarget (dwTblID, dwTime);
			pCharTmp = g_aCharInfo[dwTblID];
		}
	}

	nX = (int)m_pChar->dwX + anPosAddTblX[m_pChar->byDirection];
	nY = (int)m_pChar->dwY + anPosAddTblY[m_pChar->byDirection];
	/* 目の前にターゲットキャラがいる？（攻撃は戦闘処理がする） */
	if ((CheckCharX (m_pChar, (DWORD)nX, pCharTmp->dwX)) && ((DWORD)nY == pCharTmp->dwY)) {
		m_dwStuckTime	= dwTime;
		m_dwLostTime	= 0;
		m_bDetour		= FALSE;
		return FALSE;
	}

	/* となりにいるならそちらを向く */
	bFlg = FALSE;
	byDirection = m_pChar->byDirection;
	if (m_pChar->dwY == pCharTmp->dwY - 1) {
		if (m_pChar->dwX == pCharTmp->dwX) {
			byDirection = 1;
			bFlg = TRUE;
		}
	} else if (m_pChar->dwY == pCharTmp->dwY + 1) {
		if (m_pChar->dwX == pCharTmp->dwX) {
			byDirection = 0;
			bFlg = TRUE;
		}
	} else if (CheckCharX (m_pChar, m_pChar->dwX, pCharTmp->dwX + 1)) {
		if (m_pChar->dwY == pCharTmp->dwY) {
			byDirection = 2;
			bFlg = TRUE;
		}
	} else if (CheckCharX (m_pChar, m_pChar->dwX, pCharTmp->dwX - 1)) {
		if (m_pChar->dwY == pCharTmp->dwY) {
			byDirection = 3;
			bFlg = TRUE;
		}
	}
	if (bFlg) {
		/* 相手のとなりに着いたので回り込みはおしまい */
		m_bDetour = FALSE;
		m_pChar->byDirection = byDirection;
		m_pChar->byFlg |= CHARINFOFLG_DIRECTION;
		m_dwStuckTime	= dwTime;
		m_dwLostTime	= 0;
		return TRUE;
	}

	/* 探索範囲から外れた？ */
	nDX = (int)pCharTmp->dwX - (int)m_pChar->dwX;
	nDY = (int)pCharTmp->dwY - (int)m_pChar->dwY;
	bLostDrop = FALSE;
	if ((abs (nDX) > m_pChar->bySearchCx + SEARCH_LOSTMARGIN) ||
		(abs (nDY) > m_pChar->bySearchCy + SEARCH_LOSTMARGIN) ||
		IsHideOutOfSight (m_pChar, pCharTmp)) {	/* 隠れた人は、半分の範囲より外なら見失う */
		if (m_dwLostTime == 0) {
			m_dwLostTime = dwTime;
		} else if ((DWORD)(dwTime - m_dwLostTime) >= SEARCH_LOSTTIME) {
			/* 見失ったのであきらめる */
			bLostDrop = TRUE;
		}
	} else {
		m_dwLostTime = 0;
	}

	/* あきらめる理由（C++ の既定の判断。見失い→離れすぎ→詰まりの順。動かない設定は詰まりを数えない） */
	nReason = 0;
	if (bLostDrop) {
		nReason = 1;
	} else if (IsOverLeash ()) {
		nReason = 2;
	} else if ((m_pChar->byAreaX != 255) && (m_pChar->byAreaY != 255) && ((DWORD)(dwTime - m_dwStuckTime) >= SEARCH_STUCKTIME)) {
		nReason = 3;
	}
	if ((m_pChar->dwNpcScriptID != 0) && IsScriptEnemy (m_pChar)) {
		/* スクリプトの should_giveup に聞く（無い・使えない時は今までの判断。計時は C++ のまま） */
		if (nReason != 0) {
			if (m_bDefGiveUp == FALSE) {
				m_bDefGiveUp = TRUE;
				m_dwDefGiveUpSince = dwTime;
			}
		} else {
			m_bDefGiveUp = FALSE;
		}
		if (m_bDefGiveUp && ((DWORD)(dwTime - m_dwDefGiveUpSince) >= SEARCH_GIVEUPMAX)) {
			/* 既定で諦める状態が長く続いた：スクリプトが続けさせても諦める */
			DropTarget (TRUE);
			return FALSE;
		}
		if (GiveUpByScript (dwTime, nReason, nDX, nDY, nAnswer) && (nAnswer >= 0)) {
			if (nAnswer == 1) {
				DropTarget (TRUE);
				return FALSE;
			}
			nReason = 0;											/* 続ける */
		}
	}
	if (nReason != 0) {
		DropTarget (TRUE);
		return FALSE;
	}

	/* 動かない設定？ */
	if ((m_pChar->byAreaX == 255) || (m_pChar->byAreaY == 255)) {
		m_dwStuckTime = dwTime;
		return FALSE;
	}

	/* 近い方へ1歩（進む軸の移動確率で歩くかを決める。StepToward と同じく同じ距離なら横） */
	if (abs (nDX) >= abs (nDY)) {
		nRate = m_pChar->byMoveProbabilityX;
	} else {
		nRate = m_pChar->byMoveProbabilityY;
	}
	if (nRate == 0) {
		nRate = SEARCH_DEFAULTCHASE;
	}
	if ((int)(genrand () % 100) >= nRate) {
		return FALSE;
	}

	if (StepToward (pCharTmp, (int)pCharTmp->dwX, (int)pCharTmp->dwY)) {
		m_dwStuckTime = dwTime;
		return TRUE;
	}
	/* 相手のすぐ近く（2マス以内）で詰まっているのは、仲間の後ろで順番待ちなので数えない */
	if (abs (nDX) + abs (nDY) <= 2) {
		m_dwStuckTime = dwTime;
	}
	return FALSE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::ProcWander										 */
/* 内容：	開始位置の近くをうろつく										 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::ProcWander(DWORD dwTime)
{
	int nDirection, x, y;

	if ((int)(dwTime - m_dwRestEnd) < 0) {
		return FALSE;
	}
	/* 次の休み（2〜6秒） */
	m_dwRestEnd = dwTime + 2000 + (DWORD)(genrand () % 4000);

	/* 動かない設定？ */
	if ((m_pChar->byAreaX == 255) || (m_pChar->byAreaY == 255)) {
		return FALSE;
	}

	nDirection = (int)(genrand () % 4);
	x = (int)m_pChar->dwX + anPosAddTblX[nDirection];
	y = (int)m_pChar->dwY + anPosAddTblY[nDirection];
	/* うろつく範囲の外へは出ない */
	if ((abs (x - (int)m_pChar->dwStartX) > GetWanderArea (TRUE)) ||
		(abs (y - (int)m_pChar->dwStartY) > GetWanderArea (FALSE))) {
		/* 範囲の外にいる（押された等）なら戻る */
		if ((abs ((int)m_pChar->dwX - (int)m_pChar->dwStartX) > GetWanderArea (TRUE)) ||
			(abs ((int)m_pChar->dwY - (int)m_pChar->dwStartY) > GetWanderArea (FALSE))) {
			m_bGoHome		= TRUE;
			m_dwStuckTime	= dwTime;
		}
		return FALSE;
	}

	return StepDirection (NULL, nDirection);
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::ProcGoHome										 */
/* 内容：	開始位置へ歩いて戻る											 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::ProcGoHome(DWORD dwTime)
{
	/* うろつく範囲まで戻った？ */
	if ((abs ((int)m_pChar->dwX - (int)m_pChar->dwStartX) <= GetWanderArea (TRUE)) &&
		(abs ((int)m_pChar->dwY - (int)m_pChar->dwStartY) <= GetWanderArea (FALSE))) {
		m_bGoHome	= FALSE;
		m_bDetour	= FALSE;
		m_dwRestEnd	= dwTime + 1000 + (DWORD)(genrand () % 2000);
		ResetAtHome (dwTime);
		return FALSE;
	}

	/* 動かない設定？ */
	if ((m_pChar->byAreaX == 255) || (m_pChar->byAreaY == 255)) {
		m_bGoHome = FALSE;
		return FALSE;
	}

	if (StepToward (NULL, (int)m_pChar->dwStartX, (int)m_pChar->dwStartY)) {
		m_dwStuckTime = dwTime;
		return TRUE;
	}

	/* 10秒以上進めない？ 最後の手段として開始地点へ移動する（従来の動き） */
	if ((DWORD)(dwTime - m_dwStuckTime) >= SEARCH_STUCKTIME) {
		m_bGoHome = FALSE;
		m_pChar->dwX = m_pChar->dwStartX;
		m_pChar->dwY = m_pChar->dwStartY;
		m_pChar->dwLastDotMove = dwTime;
		SendCmdCHARPOS (m_pChar->pID, m_pChar->dwTblID, 1, 2);
		ResetAtHome (dwTime);
		return TRUE;
	}
	return FALSE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::FindTarget										 */
/* 内容：	探索範囲で一番近いプレイヤーを探す(いなければ -1)				 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

/* 狙い選びの候補になれるか：生きて見える・同じ空間・BOT でない・索敵の範囲の中・隠れていない（見通しは別。距離は nDX・nDY に返す） */
BOOL CCharProcSEARCH::IsFindCandidate(PCHARINFO pCharTmp, int &nDX, int &nDY)
{
	if (pCharTmp->bDefSpectator || (pCharTmp->wHP == 0) || (pCharTmp->byGameState < GAMESTATE_MOVE)) {
		return FALSE;
	}
	/* ボスは BOT宣言したキャラ（と BOT の傭兵）には気づかない */
	if (BossIgnores (m_pChar, pCharTmp)) {
		return FALSE;
	}
	/* 別の空間にいる人・自分（印で見えない敵）が見えない人には気づかない */
	if (!IsSameSpace (m_pChar, pCharTmp) || !IsCharSeenBy (m_pChar, pCharTmp)) {
		return FALSE;
	}
	nDX = abs ((int)pCharTmp->dwX - (int)m_pChar->dwX);
	nDY = abs ((int)pCharTmp->dwY - (int)m_pChar->dwY);
	if ((nDX > m_pChar->bySearchCx) || (nDY > m_pChar->bySearchCy)) {
		return FALSE;
	}
	/* 隠れている人は、索敵範囲の半分の中でしか見つけられない */
	if (IsHideOutOfSight (m_pChar, pCharTmp)) {
		return FALSE;
	}
	return TRUE;
}

DWORD CCharProcSEARCH::FindTarget(void)
{
	int j, nDX, nDY, nDistance, nDistanceMin;
	DWORD dwRet;
	PMAPINFO pMap;
	PDWORD pData;
	PCHARINFO pCharTmp;

	dwRet = (DWORD)-1;
	nDistanceMin = 0;

	pMap = g_aMapInfo[m_pChar->dwMapID];
	pData = pMap->paTblNoPC;
	for (j = 0; j < (int)pMap->dwCountTblNoPC; j ++) {
		if (pData[j] == -1) {
			break;
		}
		pCharTmp = g_aCharInfo[pData[j]];
		if (IsFindCandidate (pCharTmp, nDX, nDY) == FALSE) {
			continue;
		}
		nDistance = nDX + nDY;
		if ((dwRet != -1) && (nDistance >= nDistanceMin)) {
			continue;
		}
		/* 壁の向こうの人には気づかない（見通せるかは近い人だけ調べる） */
		if (IsInSight (pCharTmp) == FALSE) {
			continue;
		}
		dwRet = pCharTmp->dwTblID;
		nDistanceMin = nDistance;
	}

	return dwRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::PickByScript									 */
/* 内容：	敵のスクリプトの pick_target で狙いを選ぶ（段階 2a）				 */
/*			候補＝FindTarget と同じ除外を済ませ、見通せる人（見える・同じ空間・ */
/*			隠れていない・BOT 等でない）。返り値 TRUE＝スクリプトが決めた	 */
/*			（dwTblID は選んだ相手か -1＝狙わない。「見逃し」もスクリプト任せ）。 */
/*			FALSE＝使えない・失敗したので呼び側が今までの選び方（FindTarget と */
/*			30% の見逃し）へ退避する										 */
/* ========================================================================= */

BOOL CCharProcSEARCH::PickByScript(DWORD dwTime, DWORD &dwTblID)
{
	int j, nDX, nDY;
	NpcBrain *pBrain;
	NPCPICKOBS Obs;
	NPCPICKCAND Cand;
	std::string strErr;
	unsigned long dwPick;
	PMAPINFO pMap;
	PDWORD pData;
	PCHARINFO pCharTmp;

	pBrain = NpcBrainFor (m_pChar->dwNpcScriptID);
	if ((pBrain == NULL) || (pBrain->HasPickTarget () == false)) {
		return FALSE;
	}
	if (m_dwBrainGen != (DWORD)pBrain->Gen ()) {
		/* スクリプトが読み込み直された（書き換え）：失敗の数えを戻す */
		m_dwBrainGen = (DWORD)pBrain->Gen ();
		m_nBrainFail = 0;
		m_bBrainOff = FALSE;
	}
	if (m_bBrainOff) {
		return FALSE;
	}

	pMap = g_aMapInfo[m_pChar->dwMapID];
	Obs.nX			= (int)m_pChar->dwX;
	Obs.nY			= (int)m_pChar->dwY;
	Obs.nDir		= (int)m_pChar->byDirection;
	Obs.nStartX		= (int)m_pChar->dwStartX;
	Obs.nStartY		= (int)m_pChar->dwStartY;
	Obs.nSearchCx	= (int)m_pChar->bySearchCx;
	Obs.nSearchCy	= (int)m_pChar->bySearchCy;
	Obs.nHP			= (int)m_pChar->wHP;
	Obs.nHPMax		= (int)m_pChar->wMaxHP;
	Obs.nMapW		= pMap->nCX;
	Obs.nMapH		= pMap->nCY;
	Obs.dwNow		= dwTime;
	pData = pMap->paTblNoPC;
	for (j = 0; j < (int)pMap->dwCountTblNoPC; j ++) {
		if (pData[j] == -1) {
			break;
		}
		pCharTmp = g_aCharInfo[pData[j]];
		if ((IsFindCandidate (pCharTmp, nDX, nDY) == FALSE) || (IsInSight (pCharTmp) == FALSE)) {
			continue;
		}
		Cand.dwID		= pCharTmp->dwTblID;
		Cand.nX			= (int)pCharTmp->dwX;
		Cand.nY			= (int)pCharTmp->dwY;
		Cand.nDist		= nDX + nDY;
		Cand.nHP		= (int)pCharTmp->wHP;
		Cand.nHPMax		= (int)pCharTmp->wMaxHP;
		Cand.bCurrent	= (pCharTmp->dwTblID == m_dwLastPickID);
		Cand.bMerc		= IsMercenary (pCharTmp) ? true : false;
		Obs.aCand.push_back (Cand);
	}
	/* 候補が多すぎる時は、近い方から NPCBRAIN_CAND_MAX 人（同じ距離なら並びの早い方）だけ渡す（並びは元のまま） */
	if (Obs.aCand.size () > (size_t)NPCBRAIN_CAND_MAX) {
		std::vector<int> anDist;
		std::vector<NPCPICKCAND> aKeep;
		size_t i;
		int nLimit;

		for (i = 0; i < Obs.aCand.size (); i ++) {
			anDist.push_back (Obs.aCand[i].nDist);
		}
		std::sort (anDist.begin (), anDist.end ());
		nLimit = anDist[NPCBRAIN_CAND_MAX - 1];
		for (i = 0; i < Obs.aCand.size (); i ++) {
			if ((Obs.aCand[i].nDist < nLimit) || ((Obs.aCand[i].nDist == nLimit) && ((int)aKeep.size () < NPCBRAIN_CAND_MAX))) {
				aKeep.push_back (Obs.aCand[i]);
			}
		}
		Obs.aCand.swap (aKeep);
	}

	m_dwBrainKey = m_pChar->dwTblID;
	m_bBrainKeyed = TRUE;
	if (pBrain->PickTarget (m_dwBrainKey, Obs, dwPick, strErr) == false) {
		/* 失敗：今までの選び方へ退避（続けて失敗した敵はスクリプトが変わるまで使わない） */
		m_nBrainFail ++;
		if (m_nBrainFail >= NPCBRAIN_FAIL_MAX) {
			m_bBrainOff = TRUE;
		}
		return FALSE;
	}
	m_nBrainFail = 0;
	dwTblID = (DWORD)dwPick;
	return TRUE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::GiveUpByScript									 */
/* 内容：	敵のスクリプトの should_giveup にあきらめるかを聞く（段階 2b）	 */
/*			nReason＝C++ の既定の判断が諦める理由（0=諦めない 1=見失い 2=離れすぎ 3=詰まり）。 */
/*			返り値 TRUE＝答えがあった（nAnswer 1=あきらめる 0=続ける -1=nil＝既定どおり）。 */
/*			FALSE＝使えない・失敗したので呼び側が今までの判断のまま		 */
/* ========================================================================= */

BOOL CCharProcSEARCH::GiveUpByScript(DWORD dwTime, int nReason, int nDX, int nDY, int &nAnswer)
{
	NpcBrain *pBrain;
	NPCGIVEUPOBS Obs;
	PCHARINFO pCharTmp;
	std::string strErr;

	nAnswer = -1;
	pBrain = NpcBrainFor (m_pChar->dwNpcScriptID);
	if ((pBrain == NULL) || (pBrain->HasShouldGiveUp () == false)) {
		return FALSE;
	}
	if (m_dwBrainGen != (DWORD)pBrain->Gen ()) {
		/* スクリプトが読み込み直された（書き換え）：失敗の数えを戻す */
		m_dwBrainGen = (DWORD)pBrain->Gen ();
		m_nBrainFail = 0;
		m_bBrainOff = FALSE;
	}
	if (m_bBrainOff) {
		return FALSE;
	}
	pCharTmp = g_aCharInfo[m_pChar->dwTargetTblID];
	Obs.nReason		= nReason;
	Obs.nLostMs		= m_dwLostTime ? (int)(dwTime - m_dwLostTime) : 0;
	Obs.nStuckMs	= ((m_pChar->byAreaX == 255) || (m_pChar->byAreaY == 255)) ? 0 : (int)(dwTime - m_dwStuckTime);
	Obs.nDistX		= nDX;
	Obs.nDistY		= nDY;
	Obs.nHomeDistX	= (int)m_pChar->dwX - (int)m_pChar->dwStartX;
	Obs.nHomeDistY	= (int)m_pChar->dwY - (int)m_pChar->dwStartY;
	Obs.nAreaX		= (int)m_pChar->byAreaX;
	Obs.nAreaY		= (int)m_pChar->byAreaY;
	Obs.nSearchCx	= (int)m_pChar->bySearchCx;
	Obs.nSearchCy	= (int)m_pChar->bySearchCy;
	Obs.dwTargetID	= m_pChar->dwTargetTblID;
	Obs.nHpPct		= (m_pChar->wMaxHP > 0) ? (int)((DWORD)m_pChar->wHP * 100 / m_pChar->wMaxHP) : 100;
	Obs.nTargetHpPct = (pCharTmp->wMaxHP > 0) ? (int)((DWORD)pCharTmp->wHP * 100 / pCharTmp->wMaxHP) : 100;
	Obs.dwNow		= dwTime;

	m_dwBrainKey = m_pChar->dwTblID;
	m_bBrainKeyed = TRUE;
	if (pBrain->ShouldGiveUp (m_dwBrainKey, Obs, nAnswer, strErr) == false) {
		/* 失敗：今までの判断へ退避（続けて失敗した敵はスクリプトが変わるまで使わない） */
		nAnswer = -1;
		m_nBrainFail ++;
		if (m_nBrainFail >= NPCBRAIN_FAIL_MAX) {
			m_bBrainOff = TRUE;
		}
		return FALSE;
	}
	m_nBrainFail = 0;
	return TRUE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::DropTarget										 */
/* 内容：	ターゲットを解除して帰り始める									 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

void CCharProcSEARCH::DropTarget(BOOL bGiveUp)
{
	m_pChar->dwTargetTblID	= -1;
	m_pChar->dwLastBattle	= 0;
	m_dwTargetLast	= (DWORD)-1;
	m_dwLostTime	= 0;
	m_dwStuckTime	= m_dwLastTimeProc;
	m_bDefGiveUp	= FALSE;
	m_bGoHome		= TRUE;
	m_bDetour		= FALSE;
	/* 追うのをあきらめた時は、しばらく新しく探さずに帰り、着いたらHPを戻す。
	   相手が倒れた・いなくなった時は、帰りながら近くの人を探す */
	m_bGiveUp		= bGiveUp;
	m_dwGiveUpEnd	= m_dwLastTimeProc + SEARCH_GIVEUPTIME;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::IsTargetValid									 */
/* 内容：	ターゲットがまだ追える状態か									 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::IsTargetValid(PCHARINFO pCharTmp)
{
	if ((pCharTmp == NULL) || pCharTmp->bDefSpectator) {
		return FALSE;
	}
	if (pCharTmp->byGameState == GAMESTATE_LOGOFF) {
		return FALSE;
	}
	if ((pCharTmp->dwMapID != m_pChar->dwMapID) || !IsSameSpace (m_pChar, pCharTmp) || !IsCharSeenBy (m_pChar, pCharTmp)) {
		return FALSE;
	}
	/* 倒れたプレイヤーは追いかけない */
	if ((m_pChar->byNpcType == NPCTYPE_BATTLE2) && (pCharTmp->wHP == 0)) {
		return FALSE;
	}
	return TRUE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::CanStep										 */
/* 内容：	そのマスへ1歩進めるか											 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::CanStep(PCHARINFO pCharTmp, int x, int y, PDWORD pdwBlockPC)
{
	PMAPINFO pMap;
	DWORD dwBlockPC, dwTargetBack;
	BOOL bResult;

	if (pdwBlockPC) {
		*pdwBlockPC = (DWORD)-1;
	}
	pMap = g_aMapInfo[m_pChar->dwMapID];
	if ((x < 0) || (x >= pMap->nCX) || (y < 0) || (y >= pMap->nCY)) {
		return FALSE;
	}
	/* ダメージ床（毒沼・溶岩など）には自分から入らない（追いかけている時も） */
	if (IsAvoidDamageFloor (m_pChar, pMap, x, y)) {
		return FALSE;
	}
	/* 障害物・イベント。NpcProcSEARCH_Check は戦闘２だとふさいでいるプレイヤーへ
	   狙いを変えるが、ここでは調べるだけなので狙いは戻す（変えるかは ProcTarget が決める） */
	dwBlockPC		= (DWORD)-1;
	dwTargetBack	= m_pChar->dwTargetTblID;
	bResult = NpcProcSEARCH_Check (m_pChar, pCharTmp, x, y, &dwBlockPC);
	m_pChar->dwTargetTblID = dwTargetBack;
	if (pdwBlockPC) {
		*pdwBlockPC = dwBlockPC;
	}
	if (bResult == FALSE) {
		return FALSE;
	}
	/* PCの配置・状態は変わっていないので、直前の判定を使う */
	if (dwBlockPC != -1) {
		return FALSE;
	}
	/* ほかのNPCと重なる？ */
	if (CheckCharBlockNPC2 (m_pChar->dwTblID, m_pChar->dwMapID, (DWORD)x, (DWORD)y, m_pChar->dwSpaceID) != -1) {
		return FALSE;
	}
	return TRUE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::StepToward										 */
/* 内容：	目標のマスへ1歩近づく											 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::StepToward(PCHARINFO pCharTmp, int nX, int nY)
{
	int nDX, nDY, nDirMain, nDirSub, nDir;
	DWORD dwBlockPC;
	BOOL bStepped;

	nDX = nX - (int)m_pChar->dwX;
	nDY = nY - (int)m_pChar->dwY;
	if ((nDX == 0) && (nDY == 0)) {
		return FALSE;
	}

	/* 遠い方の軸を先に、だめならもう一方の軸 */
	nDirMain = -1;
	nDirSub = -1;
	if (abs (nDX) >= abs (nDY)) {
		nDirMain = (nDX < 0) ? 2 : 3;
		if (nDY) {
			nDirSub = (nDY < 0) ? 0 : 1;
		}
	} else {
		nDirMain = (nDY < 0) ? 0 : 1;
		if (nDX) {
			nDirSub = (nDX < 0) ? 2 : 3;
		}
	}
	/* 相手を追う戦闘２の敵がスクリプトを持つ時は、その pick_move に1歩の向きを聞く（無い・使えない・nil は今までのまま） */
	if (pCharTmp && (m_pChar->dwNpcScriptID != 0) && IsScriptEnemy (m_pChar) &&
		MoveByScript (pCharTmp, nDX, nDY, nDirMain, nDirSub, bStepped)) {
		return bStepped;
	}
	/* 回り込み中は、道さがしの道を先にたどる（もう一方の軸の1歩で引き戻されないように） */
	if (m_bDetour) {
		nDir = FindPathStep (pCharTmp, nX, nY);
		if ((nDir >= 0) && StepDirection (pCharTmp, nDir)) {
			return TRUE;
		}
		/* 道が見つからない・ふさがれた時は、まっすぐ近づくやり方に戻す */
		m_bDetour = FALSE;
	}

	if (StepDirection (pCharTmp, nDirMain)) {
		return TRUE;
	}
	/* 追いかけている（戦闘２）時に、まっすぐ進む先を別のプレイヤーがふさいでいる？
	   目の前のその人に狙いを変える（従来の「ぶつかったキャラにタゲ変更」） */
	if (pCharTmp && (m_pChar->byNpcType == NPCTYPE_BATTLE2)) {
		CanStep (pCharTmp, (int)m_pChar->dwX + anPosAddTblX[nDirMain], (int)m_pChar->dwY + anPosAddTblY[nDirMain], &dwBlockPC);
		if ((dwBlockPC != -1) && (dwBlockPC != pCharTmp->dwTblID) && (g_aCharInfo[dwBlockPC]->wHP > 0) && !BossIgnores (m_pChar, g_aCharInfo[dwBlockPC])) {
			m_pChar->dwTargetTblID = dwBlockPC;
			if (m_pChar->byDirection != (BYTE)nDirMain) {
				m_pChar->byDirection = (BYTE)nDirMain;
				m_pChar->byFlg |= CHARINFOFLG_DIRECTION;
			}
			return TRUE;
		}
	}
	/* まっすぐ近づけない時は、近くの範囲で道をさがして回り込む。
	   以前はもう一方の軸の1歩を先に試していたので、L字の壁の前で上下に行ったり来たりしていた */
	nDir = FindPathStep (pCharTmp, nX, nY);
	if ((nDir >= 0) && StepDirection (pCharTmp, nDir)) {
		m_bDetour = TRUE;
		return TRUE;
	}
	/* 道が見つからない（さがす範囲が広すぎる等）時だけ、もう一方の軸へ */
	if ((nDirSub >= 0) && StepDirection (pCharTmp, nDirSub)) {
		return TRUE;
	}
	return FALSE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::BrainPathDir									 */
/* 内容：	スクリプトの path_dir()。追う相手へ向かう道さがし（FindPathStep）の	 */
/*			最初の1歩の向き（無ければ -1）。呼ばれた時だけ調べる			 */
/* ========================================================================= */

int CCharProcSEARCH::BrainPathDir(void *pCtx)
{
	CCharProcSEARCH *pProc = (CCharProcSEARCH *)pCtx;
	PCHARINFO pCharTmp = g_aCharInfo[pProc->m_pChar->dwTargetTblID];

	return pProc->FindPathStep (pCharTmp, (int)pCharTmp->dwX, (int)pCharTmp->dwY);
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::MoveByScript									 */
/* 内容：	敵のスクリプトの pick_move に追う1歩の向きを聞く（段階 2c）		 */
/*			返り値 TRUE＝答えがあった（bStepped＝歩けたか。向きは StepDirection */
/*			で1回試すだけ。もう一方の軸へは行かない。WAIT は歩かない）。	 */
/*			FALSE＝使えない・失敗・nil なので呼び側が今までの歩き方のまま	 */
/* ========================================================================= */

BOOL CCharProcSEARCH::MoveByScript(PCHARINFO pCharTmp, int nDX, int nDY, int nDirMain, int nDirSub, BOOL &bStepped)
{
	int i, nAnswer;
	NpcBrain *pBrain;
	NPCMOVEOBS Obs;
	std::string strErr;

	bStepped = FALSE;
	pBrain = NpcBrainFor (m_pChar->dwNpcScriptID);
	if ((pBrain == NULL) || (pBrain->HasPickMove () == false)) {
		return FALSE;
	}
	if (m_dwBrainGen != (DWORD)pBrain->Gen ()) {
		/* スクリプトが読み込み直された（書き換え）：失敗の数えを戻す */
		m_dwBrainGen = (DWORD)pBrain->Gen ();
		m_nBrainFail = 0;
		m_bBrainOff = FALSE;
	}
	if (m_bBrainOff) {
		return FALSE;
	}
	Obs.nX			= (int)m_pChar->dwX;
	Obs.nY			= (int)m_pChar->dwY;
	Obs.nDir		= (int)m_pChar->byDirection;
	Obs.nDX			= nDX;
	Obs.nDY			= nDY;
	Obs.nMainDir	= nDirMain;
	Obs.nSubDir		= nDirSub;
	for (i = 0; i < 4; i ++) {
		Obs.abCanStep[i] = CanStep (pCharTmp, (int)m_pChar->dwX + anPosAddTblX[i], (int)m_pChar->dwY + anPosAddTblY[i]) ? true : false;
	}
	Obs.bDetour		= m_bDetour ? true : false;
	Obs.dwTargetID	= pCharTmp->dwTblID;
	Obs.dwNow		= g_dwTime;
	Obs.pfnPathDir	= BrainPathDir;
	Obs.pCtx		= this;
	Obs.bPathCalled	= false;
	Obs.nPathDir	= -1;

	m_dwBrainKey = m_pChar->dwTblID;
	m_bBrainKeyed = TRUE;
	if (pBrain->PickMove (m_dwBrainKey, Obs, nAnswer, strErr) == false) {
		/* 失敗：今までの歩き方へ退避（続けて失敗した敵はスクリプトが変わるまで使わない） */
		m_nBrainFail ++;
		if (m_nBrainFail >= NPCBRAIN_FAIL_MAX) {
			m_bBrainOff = TRUE;
		}
		return FALSE;
	}
	m_nBrainFail = 0;
	if (nAnswer == NPCMOVE_ANS_NIL) {
		return FALSE;
	}
	if ((nAnswer >= 0) && (nAnswer <= 3) && StepDirection (pCharTmp, nAnswer)) {
		bStepped = TRUE;
		/* 道さがしの向きに進んだ時だけ「回り込み中」（今までの StepToward と同じ決まり） */
		m_bDetour = (Obs.bPathCalled && (Obs.nPathDir == nAnswer)) ? TRUE : FALSE;
	} else if (m_bDetour && Obs.bPathCalled) {
		m_bDetour = FALSE;											/* 回り込みの道が使えなかった */
	}
	return TRUE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::FindPathStep									 */
/* 内容：	近くの範囲で道をさがして、最初の1歩の向きを返す(無ければ -1)	 */
/*			追いかける時の行き先は「相手のとなりの空いているマス」、		 */
/*			帰る時は開始位置。自分と行き先を囲む四角を少し広げた範囲だけを	 */
/*			幅優先でさがす（まっすぐ進めない時だけ呼ばれる）				 */
/* 日付：	2026/11/12														 */
/* ========================================================================= */

int CCharProcSEARCH::FindPathStep(PCHARINFO pCharTmp, int nX, int nY)
{
	int i, j, x, y, nX1, nY1, nX2, nY2, nW, nH, nPos, nStart, nHead, nTail, nFound, nRet;
	PMAPINFO pMap;
	PDWORD pData;
	PCHARINFO pCharBlock;
	BYTE abyBlock[SEARCH_PATHMAX * SEARCH_PATHMAX], abyGoal[SEARCH_PATHMAX * SEARCH_PATHMAX];
	short anPrev[SEARCH_PATHMAX * SEARCH_PATHMAX];
	int anQueue[SEARCH_PATHMAX * SEARCH_PATHMAX];

	if (pCharTmp) {
		g_dwSearchPathCalls ++;												/* 追う時の道さがしだけ数える（帰る時は数えない） */
	}
	nRet = -1;
	pMap = g_aMapInfo[m_pChar->dwMapID];

	/* さがす範囲 */
	nX1 = max (min ((int)m_pChar->dwX, nX) - SEARCH_PATHMARGIN, 0);
	nY1 = max (min ((int)m_pChar->dwY, nY) - SEARCH_PATHMARGIN, 0);
	nX2 = min (max ((int)m_pChar->dwX, nX) + SEARCH_PATHMARGIN, pMap->nCX - 1);
	nY2 = min (max ((int)m_pChar->dwY, nY) + SEARCH_PATHMARGIN, pMap->nCY - 1);
	nW = nX2 - nX1 + 1;
	nH = nY2 - nY1 + 1;
	if ((nW <= 0) || (nH <= 0) || (nW > SEARCH_PATHMAX) || (nH > SEARCH_PATHMAX)) {
		return -1;
	}

	/* 通れないマス（地形・イベント・ダメージ床・ほかのキャラ） */
	std::fill_n (abyBlock, nW * nH, 0);
	if (!m_bMarch) {
		// Match CheckEventBlock's default mode: every event type blocks this cell.
		for (i = 0; i < pMap->nEventCount; i ++) {
			const EVENTINFO &Event = pMap->pEvent[i];
			if ((Event.dwX >= (DWORD)nX1) && (Event.dwX <= (DWORD)nX2) &&
				(Event.dwY >= (DWORD)nY1) && (Event.dwY <= (DWORD)nY2)) {
				x = (int)Event.dwX - nX1;
				y = (int)Event.dwY - nY1;
				abyBlock[x + y * nW] = 1;
			}
		}
	}
	for (y = 0; y < nH; y ++) {
		for (x = 0; x < nW; x ++) {
			if (m_bMarch) {
				/* 拠点防衛の行進：組の空間で開いている扉は通れる */
				if (!DgDefCellOpen (NULL, m_pChar->dwSpaceID, pMap->dwID, nX1 + x, nY1 + y) ||
					IsAvoidDamageFloor (m_pChar, pMap, nX1 + x, nY1 + y)) {
					abyBlock[x + y * nW] = 1;
				}
			} else if (abyBlock[x + y * nW] ||
				(CheckCharBlock (pMap->dwID, (DWORD)(nX1 + x), (DWORD)(nY1 + y)) == FALSE) ||
				IsAvoidDamageFloor (m_pChar, pMap, nX1 + x, nY1 + y)) {
				abyBlock[x + y * nW] = 1;
			}
		}
	}
	for (j = 0; j < 2; j ++) {
		int nCount = (j == 0) ? (int)pMap->dwCountTblNoPC : (int)pMap->dwCountTblNoNPC;
		pData = (j == 0) ? pMap->paTblNoPC : pMap->paTblNoNPC;
		for (i = 0; i < nCount; i ++) {
			if (pData[i] == -1) {
				break;
			}
			pCharBlock = g_aCharInfo[pData[i]];
			if ((pCharBlock == m_pChar) || (pCharBlock->byNpcType == NPCTYPE_PUT) || !IsInteractable (m_pChar, pCharBlock)) {
				continue;
			}
			x = (int)pCharBlock->dwX - nX1;
			y = (int)pCharBlock->dwY - nY1;
			if ((x >= 0) && (x < nW) && (y >= 0) && (y < nH)) {
				abyBlock[x + y * nW] = 1;
			}
		}
	}

	/* 行き先 */
	std::fill_n (abyGoal, nW * nH, 0);
	nFound = 0;
	if (pCharTmp) {
		for (i = 0; i < 4; i ++) {
			x = nX + anPosAddTblX[i] - nX1;
			y = nY + anPosAddTblY[i] - nY1;
			if ((x >= 0) && (x < nW) && (y >= 0) && (y < nH) && (abyBlock[x + y * nW] == 0)) {
				abyGoal[x + y * nW] = 1;
				nFound ++;
			}
		}
	} else {
		x = nX - nX1;
		y = nY - nY1;
		if ((x >= 0) && (x < nW) && (y >= 0) && (y < nH)) {
			abyGoal[x + y * nW] = 1;
			abyBlock[x + y * nW] = 0;
			nFound ++;
		}
	}
	if (nFound == 0) {
		return -1;
	}

	/* 自分の場所から幅優先でさがす */
	nStart = ((int)m_pChar->dwX - nX1) + ((int)m_pChar->dwY - nY1) * nW;
	std::fill_n (anPrev, nW * nH, -1);
	anPrev[nStart] = (short)nStart;
	nHead = nTail = 0;
	anQueue[nTail ++] = nStart;
	nFound = -1;
	while (nHead < nTail) {
		nPos = anQueue[nHead ++];
		if (abyGoal[nPos]) {
			nFound = nPos;
			break;
		}
		for (i = 0; i < 4; i ++) {
			x = nPos % nW + anPosAddTblX[i];
			y = nPos / nW + anPosAddTblY[i];
			if ((x < 0) || (x >= nW) || (y < 0) || (y >= nH)) {
				continue;
			}
			j = x + y * nW;
			if (abyBlock[j] || (anPrev[j] != -1)) {
				continue;
			}
			anPrev[j] = (short)nPos;
			anQueue[nTail ++] = j;
		}
	}
	if ((nFound < 0) || (nFound == nStart)) {
		return -1;
	}

	/* 最初の1歩までたどって戻る */
	nPos = nFound;
	while (anPrev[nPos] != nStart) {
		nPos = anPrev[nPos];
	}
	x = nPos % nW - nStart % nW;
	y = nPos / nW - nStart / nW;
	for (i = 0; i < 4; i ++) {
		if ((anPosAddTblX[i] == x) && (anPosAddTblY[i] == y)) {
			nRet = i;
			break;
		}
	}
	return nRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::IsInSight										 */
/* 内容：	間に通れないマスが無く見通せるか（となりなら見える）			 */
/* 日付：	2026/11/12														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::IsInSight(PCHARINFO pCharTmp)
{
	int x0, y0, x1, y1, nDX, nDY, nSX, nSY, nErr, nErr2;

	x0 = (int)m_pChar->dwX;
	y0 = (int)m_pChar->dwY;
	x1 = (int)pCharTmp->dwX;
	y1 = (int)pCharTmp->dwY;
	nDX = abs (x1 - x0);
	nDY = -abs (y1 - y0);
	nSX = (x0 < x1) ? 1 : -1;
	nSY = (y0 < y1) ? 1 : -1;
	nErr = nDX + nDY;
	/* ブレゼンハムの線で、両端を除いたマスを調べる */
	for (;;) {
		nErr2 = nErr * 2;
		if (nErr2 >= nDY) {
			nErr += nDY;
			x0 += nSX;
		}
		if (nErr2 <= nDX) {
			nErr += nDX;
			y0 += nSY;
		}
		if ((x0 == x1) && (y0 == y1)) {
			break;
		}
		if (CheckCharBlock (m_pChar->dwMapID, (DWORD)x0, (DWORD)y0) == FALSE) {
			return FALSE;
		}
	}
	return TRUE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::IsOverLeash									 */
/* 内容：	開始位置から離れすぎたか(探索範囲 × 2 ＋ 4 マス)				 */
/* 日付：	2026/11/12														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::IsOverLeash(void)
{
	int nLeashX, nLeashY;

	nLeashX = max ((int)m_pChar->bySearchCx, GetWanderArea (TRUE)) * 2 + SEARCH_LEASHMARGIN;
	nLeashY = max ((int)m_pChar->bySearchCy, GetWanderArea (FALSE)) * 2 + SEARCH_LEASHMARGIN;
	if ((abs ((int)m_pChar->dwX - (int)m_pChar->dwStartX) > nLeashX) ||
		(abs ((int)m_pChar->dwY - (int)m_pChar->dwStartY) > nLeashY)) {
		return TRUE;
	}
	return FALSE;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::ResetAtHome									 */
/* 内容：	あきらめて家に着いた：HPを満タンに戻し、受けたダメージの記録を消す	 */
/* 日付：	2026/11/12														 */
/* ========================================================================= */

void CCharProcSEARCH::ResetAtHome(DWORD dwTime)
{
	if (m_bGiveUp == FALSE) {
		return;
	}
	m_bGiveUp = FALSE;
	if (m_pChar->wHP == 0) {
		return;
	}
	ClearBattleDamage (m_pChar->dwTblID);
	if (m_pChar->wHP < m_pChar->wMaxHP) {
		m_pChar->wHP = m_pChar->wMaxHP;
		SendCmdCHARSTATUSHPMANA (m_pChar->dwTblID, m_pChar->dwTblID);
	}
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::StepDirection									 */
/* 内容：	指定の向きへ1歩進む												 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

BOOL CCharProcSEARCH::StepDirection(PCHARINFO pCharTmp, int nDirection)
{
	int x, y;

	x = (int)m_pChar->dwX + anPosAddTblX[nDirection];
	y = (int)m_pChar->dwY + anPosAddTblY[nDirection];
	if (CanStep (pCharTmp, x, y) == FALSE) {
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
/* 関数名：	CCharProcSEARCH::GetWanderArea									 */
/* 内容：	うろつく範囲(行動範囲、ただし最大3マス。未設定は2マス)			 */
/* 日付：	2026/11/06														 */
/* ========================================================================= */

int CCharProcSEARCH::GetWanderArea(BOOL bX)
{
	int nRet;

	if (m_pChar->byAreaX == 0) {
		return 2;
	}
	nRet = bX ? m_pChar->byAreaX : m_pChar->byAreaY;
	nRet = min (nRet, 3);

	return nRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::GetNextToDirection								 */
/* 内容：	上下左右のとなりにいればその向き(いなければ -1)				 */
/* 日付：	2026/11/13														 */
/* ========================================================================= */

int CCharProcSEARCH::GetNextToDirection(PCHARINFO pCharTmp)
{
	if (m_pChar->dwX == pCharTmp->dwX) {
		if (m_pChar->dwY + 1 == pCharTmp->dwY) {
			return 1;
		}
		if (m_pChar->dwY == pCharTmp->dwY + 1) {
			return 0;
		}
	}
	if (m_pChar->dwY == pCharTmp->dwY) {
		if (CheckCharX (m_pChar, m_pChar->dwX, pCharTmp->dwX + 1)) {
			return 2;
		}
		if (CheckCharX (m_pChar, m_pChar->dwX, pCharTmp->dwX - 1)) {
			return 3;
		}
	}
	return -1;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::FindNextToPC									 */
/* 内容：	となりにいる(dwExcept 以外の)プレイヤーをくじで1人選ぶ			 */
/*			(いなければ -1)													 */
/* 日付：	2026/11/13														 */
/* ========================================================================= */

DWORD CCharProcSEARCH::FindNextToPC(DWORD dwExcept)
{
	int j, nCount;
	DWORD dwRet;
	PMAPINFO pMap;
	PDWORD pData;
	PCHARINFO pCharTmp;

	dwRet = (DWORD)-1;
	nCount = 0;

	pMap = g_aMapInfo[m_pChar->dwMapID];
	pData = pMap->paTblNoPC;
	for (j = 0; j < (int)pMap->dwCountTblNoPC; j ++) {
		if (pData[j] == -1) {
			break;
		}
		if (pData[j] == dwExcept) {
			continue;
		}
		pCharTmp = g_aCharInfo[pData[j]];
		if ((pCharTmp->wHP == 0) || (pCharTmp->byGameState < GAMESTATE_MOVE)) {
			continue;
		}
		if (!IsInteractable (m_pChar, pCharTmp)) {
			continue;
		}
		if (GetNextToDirection (pCharTmp) < 0) {
			continue;
		}
		/* となりの人の中から同じ確率で選ぶ */
		nCount ++;
		if ((genrand () % nCount) == 0) {
			dwRet = pCharTmp->dwTblID;
		}
	}

	return dwRet;
}


/* ========================================================================= */
/* 関数名：	CCharProcSEARCH::ChangeTarget									 */
/* 内容：	狙う相手を変える(向きは ProcTarget の続きで相手の方へ変わる)	 */
/* 日付：	2026/11/13														 */
/* ========================================================================= */

void CCharProcSEARCH::ChangeTarget(DWORD dwTblID, DWORD dwTime)
{
	m_pChar->dwTargetTblID = dwTblID;
	m_dwTargetLast	= dwTblID;
	m_dwStuckTime	= dwTime;
	m_dwLostTime	= 0;
	m_bDetour		= FALSE;
	m_bDefGiveUp	= FALSE;
}


/* ========================================================================= */
/*
	2026/11/21 拠点防衛の行進（番外編ダンジョンの防衛モードの組の空間で、NPC発生から出た戦闘１・戦闘２の敵だけ）
	・目的地は組の拠点キャラ。拠点までの歩数表（SboSvrQuest.cpp の DgDefMarchDists。組の空間ごとに 1 つ・数秒おきに
	  作り直す）を見て、今より拠点に近いマスへ 1 歩ずつ進む。敵ごとに経路探索はしない。
	・前のマスを敵（仲間）がふさいでいたら待つ（列になる）。前をプレイヤー・傭兵がふさいでいたら、その人を狙って戦う。
	・2 秒以上進めない時は、道さがし（FindPathStep。ほかのキャラも壁として見る）で横の別経路があれば切り替え、
	  しばらくその道をたどる（m_bDetour）。引き直しの要求も出す。
	・拠点のとなりに着いたら拠点を狙って殴る（戦闘処理 BattleProcCheck が拠点を殴る）。拠点とプレイヤーが両方となりなら拠点が先。
	・遠くのプレイヤーは追わない。追うのは殴ってきた人・進路をふさいだ人だけで、2 マス以上離れたら行進に戻る。
*/
/* ========================================================================= */

/* 行進の判定：この敵は拠点防衛の組の空間で出た戦闘１・戦闘２か */
BOOL CCharProcSEARCH::IsMarching(void)
{
	return ((m_pChar->byNpcType == NPCTYPE_BATTLE1) || (m_pChar->byNpcType == NPCTYPE_BATTLE2)) && DgIsDefenseEnemy (m_pChar);
}

/* 向きを変える（変わった時だけ知らせる） */
void CCharProcSEARCH::MarchFace(int nDirection)
{
	if (m_pChar->byDirection != (BYTE)nDirection) {
		m_pChar->byDirection = (BYTE)nDirection;
		m_pChar->byFlg |= CHARINFOFLG_DIRECTION;
	}
}

/* 狙っている相手（殴ってきた・ふさいだ）をまだ相手にするか：生きたプレイヤー・傭兵で、1 マス以内（斜め含む）にいる */
BOOL CCharProcSEARCH::MarchTargetOk(PCHARINFO pCharTmp)
{
	if ((pCharTmp == NULL) || ((pCharTmp->byNpcType != NPCTYPE_INIT) && !IsMercenary (pCharTmp))) {
		return FALSE;
	}
	if (!IsTargetValid (pCharTmp) || (pCharTmp->wHP == 0) || (pCharTmp->byCharState == CHARSTATE_DEAD)) {
		return FALSE;
	}
	return (abs (GetCharDistanceX (m_pChar, pCharTmp)) <= 1) && (abs ((int)pCharTmp->dwY - (int)m_pChar->dwY) <= 1);
}

/* 行進でそのマスへ 1 歩進めるか。ふさいでいるキャラ（プレイヤー・NPC）があれば pdwBlock に返す（なければ -1） */
BOOL CCharProcSEARCH::MarchCanStep(int x, int y, PDWORD pdwBlock)
{
	PMAPINFO pMap;
	DWORD dwTblID;

	*pdwBlock = (DWORD)-1;
	pMap = g_aMapInfo[m_pChar->dwMapID];
	if ((x < 0) || (x >= pMap->nCX) || (y < 0) || (y >= pMap->nCY)) {
		return FALSE;
	}
	if (IsAvoidDamageFloor (m_pChar, pMap, x, y) || !DgDefCellOpen (m_pChar, m_pChar->dwSpaceID, m_pChar->dwMapID, x, y)) {
		return FALSE;
	}
	dwTblID = CheckCharBlockPC (m_pChar->dwMapID, (DWORD)x, (DWORD)y, m_pChar->dwSpaceID);
	if (dwTblID != (DWORD)-1) {
		*pdwBlock = dwTblID;
		return FALSE;
	}
	dwTblID = CheckCharBlockNPC2 (m_pChar->dwTblID, m_pChar->dwMapID, (DWORD)x, (DWORD)y, m_pChar->dwSpaceID);
	if (dwTblID != (DWORD)-1) {
		*pdwBlock = dwTblID;
		return FALSE;
	}
	return TRUE;
}

/* 行進で指定の向きへ 1 歩進む */
BOOL CCharProcSEARCH::MarchStep(int nDirection)
{
	int x, y;
	DWORD dwBlock;

	x = (int)m_pChar->dwX + anPosAddTblX[nDirection];
	y = (int)m_pChar->dwY + anPosAddTblY[nDirection];
	if (MarchCanStep (x, y, &dwBlock) == FALSE) {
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

/* 行進の本体（0.5 秒に 1 回、Proc の間隔の判定のあとで呼ばれる） */
BOOL CCharProcSEARCH::ProcMarch(DWORD dwTime)
{
	PCHARINFO pBase, pCharTmp;
	int i, j, nDir, nCand, anDist[5], anDir[4], nLimit;
	DWORD dwBlock, dwBlockPC;

	m_bMarch = TRUE;
	pBase = DgDefenseBaseOf (m_pChar->dwSpaceID);
	if ((pBase == NULL) || (pBase->wHP == 0) || (pBase->dwMapID != m_pChar->dwMapID)) {
		return FALSE;
	}
	if (m_dwMarchProgress == 0) {
		m_dwMarchProgress = dwTime;
	}

	/* 拠点がとなり？ 拠点を狙って殴る（となりにプレイヤーもいても拠点が先） */
	nDir = GetNextToDirection (pBase);
	if (nDir >= 0) {
		MarchFace (nDir);
		m_pChar->dwTargetTblID = pBase->dwTblID;
		if (m_pChar->dwLastBattle == 0) {
			m_pChar->dwLastBattle = 1;
		}
		m_dwMarchProgress	= dwTime;
		m_bDetour			= FALSE;
		return TRUE;
	}
	if (m_pChar->dwTargetTblID == pBase->dwTblID) {
		/* 拠点から離れた（押された等）：狙いを外して行進に戻る */
		m_pChar->dwTargetTblID	= (DWORD)-1;
		m_pChar->dwLastBattle	= 0;
	}

	/* 殴ってきた人・ふさいだ人を狙っている？ となりにいる間は戦う。2 マス以上離れたら行進に戻る */
	if (m_pChar->dwTargetTblID != (DWORD)-1) {
		pCharTmp = (m_pChar->dwTargetTblID < (DWORD)g_aCharInfo.GetSize ()) ? g_aCharInfo[m_pChar->dwTargetTblID] : NULL;
		if (MarchTargetOk (pCharTmp)) {
			nDir = GetNextToDirection (pCharTmp);
			if (nDir >= 0) {
				MarchFace (nDir);
				if (m_pChar->dwLastBattle == 0) {
					m_pChar->dwLastBattle = 1;
				}
				m_dwMarchProgress	= dwTime;
				m_bDetour			= FALSE;
				return TRUE;
			}
			/* ななめのとなりで届かない：1 秒だけその場で止まり、相手の方へ向き直って待つ。それでも動かなければ狙いは持ったまま行進を続ける（追いかけはしない） */
			if ((abs ((int)pCharTmp->dwX - (int)m_pChar->dwX) == 1) && (abs ((int)pCharTmp->dwY - (int)m_pChar->dwY) == 1)) {
				if (m_dwMarchDiagUntil == 0) {
					m_dwMarchDiagUntil = dwTime + 1000;
				}
				if ((int)(dwTime - m_dwMarchDiagUntil) < 0) {
					for (i = 0; i < 4; i ++) {
						if ((anPosAddTblY[i] == 0) && (anPosAddTblX[i] == (int)pCharTmp->dwX - (int)m_pChar->dwX)) {
							MarchFace (i);
							break;
						}
					}
					m_dwMarchProgress = dwTime;
					return TRUE;
				}
			} else {
				m_dwMarchDiagUntil = 0;
			}
		} else {
			m_pChar->dwTargetTblID	= (DWORD)-1;
			m_pChar->dwLastBattle	= 0;
		}
	}

	/* 回り込み中：道さがしの道をしばらくたどる */
	if (m_bDetour) {
		if ((int)(dwTime - m_dwMarchDetourEnd) < 0) {
			nDir = FindPathStep (pBase, (int)pBase->dwX, (int)pBase->dwY);
			if ((nDir >= 0) && MarchStep (nDir)) {
				m_dwMarchProgress = dwTime;
				return TRUE;
			}
		}
		m_bDetour = FALSE;
	}

	/* 拠点に近づくマス（今のマスより歩数が小さい）を、近い順・同じなら今の向きを先に並べる */
	nCand = 0;
	if (DgDefMarchDists (m_pChar, anDist)) {
		nLimit = (anDist[4] >= 0) ? anDist[4] : 0x7FFF;
		for (i = 0; i < 4; i ++) {
			if ((anDist[i] >= 0) && (anDist[i] < nLimit)) {
				anDir[nCand ++] = i;
			}
		}
		for (i = 1; i < nCand; i ++) {
			nDir = anDir[i];
			for (j = i - 1; j >= 0; j --) {
				if ((anDist[anDir[j]] < anDist[nDir]) || ((anDist[anDir[j]] == anDist[nDir]) && (anDir[j] == (int)m_pChar->byDirection))) {
					break;
				}
				anDir[j + 1] = anDir[j];
			}
			anDir[j + 1] = nDir;
		}
	}
	dwBlockPC = (DWORD)-1;
	for (i = 0; i < nCand; i ++) {
		if (MarchStep (anDir[i])) {
			m_dwMarchProgress = dwTime;
			return TRUE;
		}
		/* ふさいでいるのがプレイヤー・傭兵なら覚えておく（敵・倒れた人・壁なら待つ） */
		MarchCanStep ((int)m_pChar->dwX + anPosAddTblX[anDir[i]], (int)m_pChar->dwY + anPosAddTblY[anDir[i]], &dwBlock);
		if ((dwBlockPC == (DWORD)-1) && (dwBlock < (DWORD)g_aCharInfo.GetSize ())) {
			pCharTmp = g_aCharInfo[dwBlock];
			if (((pCharTmp->byNpcType == NPCTYPE_INIT) || IsMercenary (pCharTmp)) && (pCharTmp->wHP > 0) &&
				(pCharTmp->byCharState != CHARSTATE_DEAD) && IsInteractable (m_pChar, pCharTmp) && !BossIgnores (m_pChar, pCharTmp)) {
				dwBlockPC = dwBlock;
				nDir = anDir[i];
			}
		}
	}

	/* 前をプレイヤー・傭兵がふさいでいる：その人を狙って戦う（今の戦闘２の戦い方） */
	if (dwBlockPC != (DWORD)-1) {
		m_pChar->dwTargetTblID = dwBlockPC;
		MarchFace (nDir);
		if (m_pChar->dwLastBattle == 0) {
			m_pChar->dwLastBattle = 1;
		}
		m_dwMarchProgress = dwTime;
		return TRUE;
	}

	/* 敵（仲間）がふさいでいるなら列で待つ。前を向いて待つ */
	if (nCand > 0) {
		MarchFace (anDir[0]);
	}
	/* 2 秒以上進めない・行き先が分からない：歩数表を引き直し、横の空いた別経路があれば切り替える */
	if (((nCand == 0) || ((int)(dwTime - m_dwMarchProgress) >= 2000)) && ((int)(dwTime - m_dwMarchNextDetour) >= 0)) {
		m_dwMarchNextDetour = dwTime + 1000;
		DgDefMarchRefresh (m_pChar->dwSpaceID);
		nDir = FindPathStep (pBase, (int)pBase->dwX, (int)pBase->dwY);
		if ((nDir >= 0) && MarchStep (nDir)) {
			m_bDetour			= TRUE;
			m_dwMarchDetourEnd	= dwTime + 2000;
			m_dwMarchProgress	= dwTime;
			return TRUE;
		}
	}
	return FALSE;
}

/* Copyright(C)URARA-works 2006 */
