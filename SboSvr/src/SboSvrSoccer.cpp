/* ========================================================================= */
/* ファイル名：	SboSvrSoccer.cpp											 */
/* 概要：		サッカーの試合管理（試合の進行・選手の登場と退場・指揮役）	 */
/* 作成日：		2026/11/29													 */
/* ========================================================================= */
/* 仕様と流れは SboSvrSoccer.h の先頭を参照。作戦の表と判断は SboSvrSoccerTactic.cpp */
#include "include.h"
#include "Glbldata.h"
#include "CharProc/IncludeCharProc.h"
#include "SboSvrRecvCmd.h"
#include "SboSvrSendCmd.h"
#include "SboSvrQuest.h"
#include "SboSvrSoccerTactic.h"
#include "SboSvrSoccer.h"
#include "SboSvrSoccerConfig.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <vector>
#include <map>
#include <algorithm>

/* 試合の間（ミリ秒） */
/* 時間の長さのうち調整できるもの（判断の間隔・登場／整列／退場の待ち・ボールが動かない時間・膠着・連続仕切り直し・強制終了）は、
   設定の rules（SboSvrSoccerConfig.cpp の調整値）から読む。省けば既定。ここでは使う時に引く */
#define SOCCER_ENTER_TIMEOUT_MS		(SoccerConfigTune (SOCCERTUNE_ENTER_SEC) * 1000)		/* 登場：これ以上かかったら残りの選手を整列の位置へ置く（入口がふさがっている時など） */
#define SOCCER_LINEUP_TIMEOUT_MS	(SoccerConfigTune (SOCCERTUNE_LINEUP_SEC) * 1000)		/* 再開前の整列：同じく */
#define SOCCER_LEAVE_TIMEOUT_MS		(SoccerConfigTune (SOCCERTUNE_LEAVE_SEC) * 1000)		/* 退場：同じく（残りの選手はその場で消す） */
#define SOCCER_GREET_MS				(3000)						/* あいさつ */
#define SOCCER_READY_MS				(1500)						/* 再開の合図待ち */
#define SOCCER_GOAL_MS				(3000)						/* ゴールの直後 */
#define SOCCER_FINISH_MS			(3000)						/* 終了の表示 */
#define SOCCER_STALL_MS				(SoccerConfigTune (SOCCERTUNE_STALL_SEC) * 1000)		/* ボールが動かないまま、これだけ経ったら仕切り直す */
#define SOCCER_PUSHER_HOLD_MS		(2000)						/* 「ボールを押している」を覚えておく時間 */
#define SOCCER_POLL_MS				(10)						/* 試合の処理を見る間隔。選手は自分の 1 歩の時刻（stepMs）が来たら動くので、判断の間隔で歩く速さが決まることはない */
#define SOCCER_RETURN_STUCK_MS		(4000)						/* ゴールのあとの押し戻しで、ボールがこれだけ動かなければ、押せない形とみて退避（1 マス転がす）。押して動かせている間は使わない */
#define SOCCER_NOTICE1_SEC			(300)						/* 残り 5 分の案内 */
#define SOCCER_NOTICE2_SEC			(60)						/* 残り 1 分の案内 */

#define SOCCER_PATH_MARGIN		(3)							/* 経路探索の範囲：出発・目的地・コートを含む四角にこれだけ余白を付ける */
#define SOCCER_PATH_REPLAN_MAX		(5)							/* 進めないまま探し直した連続の回数の上限（選手 1 人あたり。1 歩進めれば数え直し）。超えたら歩くのをやめ、時間が来たら整列の位置へ置く */

/* 得点板（NPCTYPE_SCORE）の探す範囲：得点板の行（SOCCERCOURT の nScoreY。既定はコートの上の壁の行）±1 */
#define SOCCER_SCORE_ROWSPAN		(1)

/* ========================================================================= */
/* コートのマスの判定														 */
/* ========================================================================= */

BOOL SoccerInCourt(int x, int y)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();

	return (x >= Court.nX1) && (x <= Court.nX2) && (y >= Court.nY1) && (y <= Court.nY2);
}

BOOL SoccerIsGoalCell(int x, int y)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();

	return ((x == Court.nX1) || (x == Court.nX2)) && (y >= Court.nGoalY1) && (y <= Court.nGoalY2);
}

/* マップの地形のパーツ（範囲の外は NULL） */
static BYTE SoccerHitType(DWORD dwMapID, int x, int y, BOOL &bOK)
{
	PMAPINFO pMap;

	bOK = FALSE;
	if ((int)dwMapID >= g_aMapInfo.GetSize ()) {
		return 0;
	}
	pMap = g_aMapInfo[dwMapID];
	if ((pMap == NULL) || (pMap->pwMap == NULL) || (x < 0) || (y < 0) || (x >= (int)pMap->nCX) || (y >= (int)pMap->nCY)) {
		return 0;
	}
	bOK = TRUE;
	return (&g_aMapPartsInfo[pMap->pwMap[x + y * pMap->nCX]])->byHitType;
}

static BOOL SoccerBallTerrain(DWORD dwMapID, int x, int y);

/* ゴールの口（ボールが入る「隠れる」マス）に選手が立てるか。ふだんは立てない（選手は床だけ歩く）が、
   ゴールのあとの押し戻しだけ、ボールを口から押し出すために口へ入れる（人間は「隠れる」マスを歩ける） */
static BOOL s_bMouthWalk = FALSE;

BOOL SoccerCellTerrain(DWORD dwMapID, int x, int y)
{
	BOOL bOK;
	BYTE byHitType = SoccerHitType (dwMapID, x, y, bOK);

	if (bOK && s_bMouthWalk && SoccerIsGoalCell (x, y) && (byHitType != PARTSHIT_NONE) && SoccerBallTerrain (dwMapID, x, y)) {
		return TRUE;
	}
	return bOK && ((byHitType == PARTSHIT_NONE) ||
				   (byHitType == PARTSHIT_FOOTMARK_SNOW) ||
				   (byHitType == PARTSHIT_FOOTMARK_SAND) ||
				   (byHitType == PARTSHIT_WATERRIPPLE));
}

/* ボールが入れる地形（押す処理 CharPushByChar が通す種類と同じ。ゴールのネットの「隠れる」マスも通る） */
static BOOL SoccerBallTerrain(DWORD dwMapID, int x, int y)
{
	BOOL bOK;
	BYTE byHitType = SoccerHitType (dwMapID, x, y, bOK);

	return bOK && ((byHitType == PARTSHIT_NONE) ||
				   (byHitType == PARTSHIT_HIDE1) ||
				   (byHitType == PARTSHIT_HIDE3) ||
				   (byHitType == PARTSHIT_HIDE5) ||
				   (byHitType == PARTSHIT_HIDE7) ||
				   (byHitType == PARTSHIT_FOOTMARK_SNOW) ||
				   (byHitType == PARTSHIT_FOOTMARK_SAND) ||
				   (byHitType == PARTSHIT_WATERRIPPLE));
}

/* プレイヤー・ほかの NPC が重なっていないか（マップ・空間は pRef と同じ。dwExceptTbl のキャラは数えない。-1 なら全員を数える）。
   bPassPlayers=TRUE なら、プレイヤー（人間）とサッカー選手（NPCTYPE_SOCCER）は数えない（選手同士・選手と人間は重なれる。
   受付・得点板・ボールなど、ほかの NPC は数える）。FALSE なら選手も人間も数える */
static BOOL SoccerNoChar(PCHARINFO pRef, DWORD dwExceptTbl, int x, int y, BOOL bPassPlayers)
{
	int i;
	PMAPINFO pMap = g_aMapInfo[pRef->dwMapID];
	PDWORD pData = pMap->paTblNoPC;
	PCHARINFO pCharTmp;

	for (i = 0; !bPassPlayers && pData && (i < (int)pMap->dwCountTblNoPC); i ++) {
		if (pData[i] == -1) {
			break;
		}
		pCharTmp = g_aCharInfo[pData[i]];
		if (!IsSameSpace (pRef, pCharTmp)) {
			continue;
		}
		if ((pCharTmp->dwX == (DWORD)x) && (pCharTmp->dwY == (DWORD)y)) {
			return FALSE;
		}
	}
	if (!bPassPlayers) {
		return CheckCharBlockNPC2 (dwExceptTbl, pRef->dwMapID, (DWORD)x, (DWORD)y, pRef->dwSpaceID) == -1;
	}
	/* 選手を数えない版：CheckCharBlockNPC2 と同じ見方（依頼の NPC・別の空間・置き物は数えない）で、NPCTYPE_SOCCER だけ飛ばす */
	pData = pMap->paTblNoNPC;
	for (i = 0; pData && (i < (int)pMap->dwCountTblNoNPC); i ++) {
		if (pData[i] == -1) {
			break;
		}
		pCharTmp = g_aCharInfo[pData[i]];
		if ((pCharTmp->dwTblID == dwExceptTbl) || (pCharTmp->byNpcType == NPCTYPE_SOCCER) || (pCharTmp->byNpcType == NPCTYPE_PUT) ||
			IsQuestNpc (pCharTmp) || (pCharTmp->dwSpaceID != pRef->dwSpaceID)) {
			continue;
		}
		if (CheckCharX (pCharTmp, pCharTmp->dwX, (DWORD)x) && (pCharTmp->dwY == (DWORD)y)) {
			return FALSE;
		}
	}
	return TRUE;
}

BOOL SoccerCellFree(PCHARINFO pMover, int x, int y)
{
	if (!SoccerCellTerrain (pMover->dwMapID, x, y)) {
		return FALSE;
	}
	if (CheckEventBlock (pMover->dwMapID, (DWORD)x, (DWORD)y)) {
		return FALSE;
	}
	return SoccerNoChar (pMover, pMover->dwTblID, x, y, TRUE);						/* 選手・人間とは重なれる（受付・ボールなどの NPC は障害物） */
}

BOOL SoccerBallCellFree(PCHARINFO pBall, int x, int y)
{
	if (!SoccerInCourt (x, y) || !SoccerBallTerrain (pBall->dwMapID, x, y)) {
		return FALSE;
	}
	if (CheckEventBlock (pBall->dwMapID, (DWORD)x, (DWORD)y)) {
		return FALSE;
	}
	return SoccerNoChar (pBall, pBall->dwTblID, x, y, TRUE);						/* 選手・人間のいるマスにもボールは入る（押す処理 CharPushByChar と同じ。選手がボールの上にいても、横から押せる） */
}

BOOL SoccerTryStep(PCHARINFO pChar, int nDirection, BOOL bCourtOnly)
{
	int x = (int)pChar->dwX + anPosAddTblX[nDirection];
	int y = (int)pChar->dwY + anPosAddTblY[nDirection];

	if (bCourtOnly && !SoccerInCourt (x, y)) {
		return FALSE;
	}
	if (!SoccerCellFree (pChar, x, y)) {
		return FALSE;
	}
	pChar->byDirection = (BYTE)nDirection;
	pChar->byFlg |= CHARINFOFLG_DIRECTION;
	pChar->dwXBack = pChar->dwX;
	pChar->dwYBack = pChar->dwY;
	pChar->dwX = (DWORD)x;
	pChar->dwY = (DWORD)y;
	pChar->byFlg |= CHARINFOFLG_MOVE;
	pChar->dwLastDotMove = g_dwTime;

	return TRUE;
}

BOOL SoccerResetBall(PCHARINFO pBall, BOOL bCheckBlock)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();

	if (bCheckBlock && (CheckCharBlockNPC2 (pBall->dwTblID, pBall->dwMapID, (DWORD)Court.nBallX, (DWORD)Court.nBallY, pBall->dwSpaceID) != -1)) {
		return FALSE;
	}
	pBall->dwXBack = pBall->dwX = (DWORD)Court.nBallX;
	pBall->dwYBack = pBall->dwY = (DWORD)Court.nBallY;
	pBall->dwLastDotMove = g_dwTime;
	SendCmdCHARPOS (pBall->pID, pBall->dwTblID, 1, 2);
	return TRUE;
}

/* ========================================================================= */
/* 指揮役が見るコート（作戦の判断に渡す）									 */
/* ========================================================================= */

namespace {

class CourtField : public SoccerField
{
public:
	CourtField(PCHARINFO pBall) : m_pBall (pBall) {}
	virtual bool IsFloor(int x, int y) const {
		return SoccerInCourt (x, y) && SoccerCellTerrain (m_pBall->dwMapID, x, y);
	}
	virtual bool CanWalk(int x, int y) const {
		/* ボールのマスにも入れない（ボールは数えるので、除くキャラは無し）。選手・人間とは重なれる */
		return SoccerInCourt (x, y) && SoccerCellTerrain (m_pBall->dwMapID, x, y) &&
			   !CheckEventBlock (m_pBall->dwMapID, (DWORD)x, (DWORD)y) && SoccerNoChar (m_pBall, (DWORD)-1, x, y, TRUE);
	}
	virtual bool CanBall(int x, int y) const {
		return SoccerBallCellFree (m_pBall, x, y);
	}
private:
	PCHARINFO	m_pBall;						/* ボール（キャラの重なりを見る時の基準。ボール自身は数えない） */
};

/* ========================================================================= */
/* 試合																		 */
/* ========================================================================= */

/* 選手 1 人の道（入場・退場の経路探索の結果）。向きを 1 歩ずつたどる */
struct WalkPlan {
	std::vector<char>	vDir;										/* 道の向き（0〜3）。nPos 番目が次の 1 歩 */
	size_t				nPos;
	int					nReplan;									/* 進めないまま探し直した連続の回数（1 歩進めると 0 に戻る） */
	bool				bPlanned;									/* 道を作った（作れなかった時も true） */
	bool				bGiveUp;									/* 道が無い・歩ききれない（歩くのをやめて、時間切れの配置に任せる） */
	int					nGX, nGY;									/* 道の目的地（変わったら道は作り直す） */
	DWORD				dwWait;										/* ふさがれた時に探し直すのを待つ時刻（これまでは歩かない。1 歩の間隔ぶん待ってから探し直し、探し直しの数え方を 1 歩の間隔に合わせる） */
	WalkPlan() { Reset (); }
	void Reset(void) { vDir.clear (); nPos = 0; nReplan = 0; bPlanned = bGiveUp = false; nGX = nGY = -1; dwWait = 0; }
};

/* 得点板を歩いて書き換える仕事（ゴールのあと、得点した側のチームの選手が板の前へ歩き、目標の数になるまで押す。押す操作は人間の操作 RecvDataProcADDSCORE と同じ：押すたび 1 つ増え、6 になると 0 に戻る） */
struct BoardJob {
	bool		bActive;										/* 仕事がある（終わるまで再開のキックオフを待つ） */
	bool		bStarted;										/* 歩き始めた（上限 scoreboardMaxSec の起点 dwStart を決めた） */
	DWORD		dwStart;										/* 歩き始めた時刻 */
	int			nPrefer;										/* 先に書き換える板（得点した側。0/1） */
	int			nPhase;											/* 0=次の板を決める・1=板の前のマスへ歩く・2=押している・3=受付が元の場所へ帰る */
	int			nBoard;											/* いま書き換えている板（0=左=チーム 0・1=右=チーム 1） */
	int			nWalkTeam, nWalkIdx;							/* 歩く選手（受付が歩く時は -1） */
	bool		bReception;										/* 歩くのは受付 */
	int			nCellX, nCellY, nFaceDir;						/* 板の前に立つマスと、そこで向く向き（板の方） */
	DWORD		dwNextPush;										/* 次に押す時刻 */
	WalkPlan	Plan;											/* 歩く道 */
	BoardJob() { Reset (); }
	void Reset(void) {
		bActive = bStarted = bReception = false;
		dwStart = dwNextPush = 0;
		nPrefer = nPhase = nBoard = 0;
		nWalkTeam = nWalkIdx = -1;
		nCellX = nCellY = nFaceDir = 0;
		Plan.Reset ();
	}
};

struct Match {
	int			nState;											/* SOCCERSTATE_* */
	DWORD		dwStateTime;									/* 今の状態になった時刻 */
	SoccerTeam	aTeam[2];
	int			anScore[2];
	DWORD		adwTblID[2][SOCCER_TEAM_MAX];					/* 選手のキャラ番号 */
	int			anLineX[2][SOCCER_TEAM_MAX];					/* 整列の位置 */
	int			anLineY[2][SOCCER_TEAM_MAX];
	WalkPlan	aPlan[2][SOCCER_TEAM_MAX];						/* 入場・退場の道 */
	DWORD		dwBallTblID;
	DWORD		dwPlayStart;									/* 最初のプレイを始めた時刻（0=まだ） */
	DWORD		dwLastJudge;									/* 最後に判断した時刻 */
	DWORD		dwJudgeCount;
	int			nKickoff;										/* 今のキックオフのチーム */
	int			nPusher;										/* ボールを押した最後のチーム（-1=誰も） */
	DWORD		dwPusherTime;
	int			nBallX, nBallY;									/* 前回見たボールの位置 */
	DWORD		dwBallMoveTime;									/* ボールが最後に動いた時刻 */
	bool		bNotice1, bNotice2;								/* 残り時間の案内を済ませた */
	bool		abTapDone[2][SOCCER_TEAM_MAX];
	int			nStall;											/* 仕切り直した回数 */
	int			nWinner;										/* 終了時の勝ち（-1=引き分け） */
	int			nWinScore;										/* この試合の先取点（試合開始時の設定。途中で設定を変えても変わらない） */
	DWORD		dwTimeLimitMs;									/* この試合の時間 */
	bool		bNoticeFive, bNoticeOne;						/* 残り 5 分・1 分の案内を出す */
	DWORD		dwMatchStart;									/* 試合を始めた時刻（登場の開始。全体の時間の上限に使う） */
	int			nAnchorX, nAnchorY;								/* 膠着を見る起点（ボールがここから狭い範囲を出ないと膠着） */
	DWORD		dwAnchorTime;									/* 起点に来た時刻 */
	bool		bStalemate;										/* 膠着中 */
	DWORD		dwStalemateStart;								/* 膠着とみなした時刻 */
	int			nStalemateCount;								/* 膠着とみなした回数（試合の間の合計） */
	int			nStalemateBase;									/* 膠着で最初に押し手を引くチーム */
	int			anActCount[2][SACT_MAX];						/* 作戦で採用した行動の延べ回数（チームごと。テスト用） */
	int			nRestartRun;									/* ゴール無しで仕切り直した連続回数 */
	DWORD		dwReception;									/* 試合を始めた受付 NPC のキャラ番号（-1=受付からではない）。コイントスの発言などをここから出す */
	int			nCoin;											/* コイントスの目（0=表・1=裏。表ならチーム 0 が先攻） */
	bool		bPractice;										/* 練習試合（始める時にコートの床に人間がいた） */
	int			anHuman[2];										/* 練習試合で、始める時に各チームの側にいた人間の数 */
	bool		abSheet[2];										/* チームの作戦はプレイヤーの指示書（受付の「<チーム名>指示書<名前>」）。true の間は aSheet を使う（nTacticID は見ない） */
	SOCCERTACTIC aSheet[2];										/* 指示書の作戦表の写し（その時点の中身。あとで指示書が直されても消されても、この試合は変わらない。両チームが同じ指示書でも別々の写し） */
	std::string	astrSheetName[2];								/* 指示書の名前 */
	bool		abHelper[2][SOCCER_TEAM_MAX];					/* 埋め NPC（人間のいる側の味方 NPC。名前に目印が付く） */
	bool		bNoHuman;										/* 練習試合で、コートの床に人間がいない状態が続いている */
	DWORD		dwNoHumanTime;									/* その状態になった時刻 */
	int			nRetTeam, nRetIdx;								/* ボールの押し戻しをしている選手（-1=まだ決めていない） */
	int			nRetBX, nRetBY;									/* 押し戻しの間に最後に見たボールの位置 */
	DWORD		dwRetMoveTime;									/* 押し戻しの間にボールが最後に動いた時刻（選手が押して動かせているかを見る） */
	bool		abGreetPending[2][SOCCER_TEAM_MAX];				/* あいさつを待っている選手（選手ごとにずらして言う） */
	DWORD		adwGreetAt[2][SOCCER_TEAM_MAX];					/* そのあいさつを言う時刻 */
	std::string	strGreetText;									/* 言うあいさつの文（チーム名を差し込む前。{team}） */
	int			nDotsCount;										/* キックオフの「...」の吹き出しを出した回数（テスト用） */
	int			nWhistleCount;									/* キックオフの笛の吹き出しを出した回数（テスト用） */
	BoardJob	Board;											/* 得点板を歩いて書き換える仕事 */
	DWORD		dwBoardDone;									/* 最後に書き換えが終わった時刻（整列の待ちはここから数える。0=まだ） */
	bool		bEndForced;										/* 強制的な終わり（練習試合で人間が全員コートから出た）：終了後にボールを押し戻さず、従来どおり退場の始まりでワープする */
	bool		bRecvAway;										/* 受付が得点板へ歩いて、元の場所にいない */
	int			nRecvHomeX, nRecvHomeY;							/* 受付の元の場所 */
	Match() { Clear (); }
	void Clear(void) {
		int i, j;

		nState = SOCCERSTATE_IDLE;
		dwStateTime = dwPlayStart = dwLastJudge = dwJudgeCount = dwPusherTime = dwBallMoveTime = 0;
		dwBallTblID = (DWORD)-1;
		anScore[0] = anScore[1] = 0;
		nKickoff = 0;
		nPusher = -1;
		nBallX = nBallY = 0;
		bNotice1 = bNotice2 = false;
		nStall = 0;
		dwMatchStart = dwAnchorTime = dwStalemateStart = 0;
		nAnchorX = nAnchorY = 0;
		bStalemate = false;
		nStalemateCount = nStalemateBase = nRestartRun = 0;
		ZeroMemory (anActCount, sizeof (anActCount));
		dwReception = (DWORD)-1;
		nCoin = 0;
		bPractice = false;
		anHuman[0] = anHuman[1] = 0;
		bNoHuman = false;
		dwNoHumanTime = 0;
		nRetTeam = nRetIdx = -1;
		nRetBX = nRetBY = 0;
		dwRetMoveTime = 0;
		strGreetText.clear ();
		nDotsCount = nWhistleCount = 0;
		Board.Reset ();
		dwBoardDone = 0;
		bEndForced = false;
		bRecvAway = false;
		nRecvHomeX = nRecvHomeY = 0;
		for (i = 0; i < 2; i ++) {
			abSheet[i] = false;
			aSheet[i] = SOCCERTACTIC ();
			astrSheetName[i].clear ();
		}
		nWinner = -1;
		nWinScore = SOCCER_WIN_SCORE;
		dwTimeLimitMs = SOCCER_TIME_LIMIT_MS;
		bNoticeFive = bNoticeOne = true;
		for (i = 0; i < 2; i ++) {
			for (j = 0; j < SOCCER_TEAM_MAX; j ++) {
				adwTblID[i][j] = (DWORD)-1;
				anLineX[i][j] = anLineY[i][j] = 0;
				abTapDone[i][j] = false;
				abHelper[i][j] = false;
				abGreetPending[i][j] = false;
				adwGreetAt[i][j] = 0;
				aPlan[i][j].Reset ();
			}
		}
	}
};

Match g_Match;
int g_nLastForcedEnd = 0;										/* 最後に強制終了した理由（SOCCER_FORCED_*。テスト用） */
DWORD g_dwStartReception = (DWORD)-1;							/* SoccerMatchStart を呼ぶ受付 NPC のキャラ番号（呼ぶ側が決めて、始まったら Match に写す） */
std::string g_strLastTalk;										/* 受付が最後に話しかけられた人へ送った台詞（テスト用） */
int g_anReturnCount[3] = {0, 0, 0};								/* ゴールのあとのボールの戻し方の回数（0=選手が押して戻した・1=時間切れでワープ・2=押せない形でサーバーが 1 マス転がして出した回数。試合を始めると 0。テスト用） */
int g_anBoardCount[3] = {0, 0, 0};								/* 得点板の書き換えの回数（0=歩いて書き換え終えた板・1=押した回数・2=歩けず自動書き換えに退避した回数。試合を始めると 0。テスト用） */
int g_nCoinFix = -1;											/* コイントスの結果を決め打つ（-1=ほんとうに投げる・0=表・1=裏。テスト用） */

} /* namespace */

SoccerTeam SoccerTeamDefault(int nTeam)
{
	/* ユニフォームの絵は、標準の男(2)・女(3)の姿で分けておく（専用の絵ができたらここを替える） */
	if (nTeam == 0) {
		return SoccerTeam ("あか", 2, 1);
	}
	return SoccerTeam ("あお", 3, 2);
}

static const SOCCERCOURT &Court(void)
{
	return SoccerGetCourt ();
}

/* コートのマップ（無ければ NULL） */
static PMAPINFO GetCourtMap(void)
{
	if ((int)Court ().dwMapID >= g_aMapInfo.GetSize ()) {
		return NULL;
	}
	return g_aMapInfo[Court ().dwMapID];
}

/* マップにいる人間のプレイヤーの数。pnInCourt があれば、コートの床の上にいる人数も返す */
static int CountHuman(PMAPINFO pMap, int *pnInCourt = NULL)
{
	int i, nCount = 0;
	PCHARINFO pCharTmp;

	if (pnInCourt) {
		*pnInCourt = 0;
	}
	if ((pMap == NULL) || (pMap->paTblNoPC == NULL)) {
		return 0;
	}
	for (i = 0; i < (int)pMap->dwCountTblNoPC; i ++) {
		if (pMap->paTblNoPC[i] == -1) {
			break;
		}
		pCharTmp = g_aCharInfo[pMap->paTblNoPC[i]];
		if ((pCharTmp->byNpcType != NPCTYPE_INIT) || (pCharTmp->byGameState < GAMESTATE_MOVE)) {
			continue;
		}
		nCount ++;
		if (pnInCourt && SoccerInCourt ((int)pCharTmp->dwX, (int)pCharTmp->dwY)) {
			(*pnInCourt) ++;
		}
	}
	return nCount;
}

/* コートの床にいる人間を、左右のチームの側に分けて数える（練習試合の人数）。中央の列より左＝チーム 0・右＝チーム 1。
   中央の列の人は、左右が決まった後で人間が少ない側へ（同数なら左）。戻り値は床にいる人間の合計 */
static int CountHumanSides(PMAPINFO pMap, int *panSide)
{
	int i, nMid = (Court ().nX1 + Court ().nX2) / 2, nCenter = 0;
	PCHARINFO pCharTmp;

	panSide[0] = panSide[1] = 0;
	if ((pMap == NULL) || (pMap->paTblNoPC == NULL)) {
		return 0;
	}
	for (i = 0; i < (int)pMap->dwCountTblNoPC; i ++) {
		if (pMap->paTblNoPC[i] == -1) {
			break;
		}
		pCharTmp = g_aCharInfo[pMap->paTblNoPC[i]];
		if ((pCharTmp->byNpcType != NPCTYPE_INIT) || (pCharTmp->byGameState < GAMESTATE_MOVE) || !SoccerInCourt ((int)pCharTmp->dwX, (int)pCharTmp->dwY)) {
			continue;
		}
		if ((int)pCharTmp->dwX < nMid) {
			panSide[0] ++;
		} else if ((int)pCharTmp->dwX > nMid) {
			panSide[1] ++;
		} else {
			nCenter ++;
		}
	}
	for (; nCenter > 0; nCenter --) {
		panSide[(panSide[1] < panSide[0]) ? 1 : 0] ++;
	}
	return panSide[0] + panSide[1];
}

/* 選手として有効か（消されたり、別のキャラに入れ替わっていない） */
static PCHARINFO GetPlayer(int nTeam, int nIndex)
{
	DWORD dwTblID = g_Match.adwTblID[nTeam][nIndex];
	PCHARINFO pChar;

	if (dwTblID >= (DWORD)g_aCharInfo.GetSize ()) {
		return NULL;
	}
	pChar = g_aCharInfo[dwTblID];
	if ((pChar == NULL) || (pChar->dwTblID != dwTblID) || (pChar->byNpcType != NPCTYPE_SOCCER) ||
		(pChar->dwParentTblID != dwTblID) || (pChar->dwMapID != Court ().dwMapID)) {
		return NULL;
	}
	return pChar;
}

/* ボールを探す（同じマップ・ふつうの空間の、コートの中のサイコロ NPCTYPE_BLOCK2） */
static PCHARINFO FindBall(void)
{
	int i;
	PMAPINFO pMap = GetCourtMap ();
	PCHARINFO pChar;

	if ((pMap == NULL) || (pMap->paTblNoNPC == NULL)) {
		return NULL;
	}
	if (g_Match.dwBallTblID < (DWORD)g_aCharInfo.GetSize ()) {
		pChar = g_aCharInfo[g_Match.dwBallTblID];
		if ((pChar->byNpcType == NPCTYPE_BLOCK2) && (pChar->dwMapID == Court ().dwMapID) && (pChar->dwTblID == g_Match.dwBallTblID)) {
			return pChar;
		}
	}
	g_Match.dwBallTblID = (DWORD)-1;
	for (i = 0; i < (int)pMap->dwCountTblNoNPC; i ++) {
		if (pMap->paTblNoNPC[i] == -1) {
			break;
		}
		pChar = g_aCharInfo[pMap->paTblNoNPC[i]];
		if ((pChar->byNpcType == NPCTYPE_BLOCK2) && (pChar->dwSpaceID == SPACE_NORMAL) &&
			SoccerInCourt ((int)pChar->dwX, (int)pChar->dwY)) {
			g_Match.dwBallTblID = pChar->dwTblID;
			return pChar;
		}
	}
	return NULL;
}

/* 得点板（コートの上の壁の行にある NPCTYPE_SCORE。左がチーム 0・右がチーム 1。2 つ無ければ無し） */
static BOOL FindScoreboards(PCHARINFO *ppBoard)
{
	int i;
	PMAPINFO pMap = GetCourtMap ();
	PCHARINFO pChar;

	ppBoard[0] = ppBoard[1] = NULL;
	if ((pMap == NULL) || (pMap->paTblNoNPC == NULL)) {
		return FALSE;
	}
	for (i = 0; i < (int)pMap->dwCountTblNoNPC; i ++) {
		if (pMap->paTblNoNPC[i] == -1) {
			break;
		}
		pChar = g_aCharInfo[pMap->paTblNoNPC[i]];
		if ((pChar->byNpcType != NPCTYPE_SCORE) || (pChar->dwSpaceID != SPACE_NORMAL) ||
			((int)pChar->dwX < Court ().nX1) || ((int)pChar->dwX > Court ().nX2) ||
			(abs ((int)pChar->dwY - Court ().nScoreY) > SOCCER_SCORE_ROWSPAN)) {
			continue;
		}
		/* 一番左と一番右 */
		if ((ppBoard[0] == NULL) || (pChar->dwX < ppBoard[0]->dwX)) {
			ppBoard[0] = pChar;
		}
		if ((ppBoard[1] == NULL) || (pChar->dwX > ppBoard[1]->dwX)) {
			ppBoard[1] = pChar;
		}
	}
	return (ppBoard[0] != NULL) && (ppBoard[1] != NULL) && (ppBoard[0] != ppBoard[1]);
}

/* 得点板へ点数を出す（既存の得点追加 RecvDataProcADDSCORE と同じ：byEfect が点数。0〜5 の絵） */
static void ShowScore(void)
{
	PCHARINFO apBoard[2];
	int i;

	if (!FindScoreboards (apBoard)) {
		return;
	}
	for (i = 0; i < 2; i ++) {
		int nScore = (g_Match.anScore[i] > 5) ? 5 : g_Match.anScore[i];

		if (apBoard[i]->byEfect != (BYTE)nScore) {
			apBoard[i]->byEfect = (BYTE)nScore;
			SendCmdEFECTCHG (apBoard[i]->pID, apBoard[i]->dwTblID, apBoard[i]->byEfect);
		}
	}
}

/* 全員へのお知らせ */
static void Say(const char *pszText)
{
	char szTmp[512];

	snprintf (szTmp, sizeof (szTmp), "SYSTEM:%s", pszText);
	SendCmdSYSMSG (URARASOCK_SENDALL, szTmp);
}

/* キャラの発言（吹き出し）。画面内の人に届く。受付の返事・選手のあいさつ・コイントスに使う */
static void Speak(PCHARINFO pChar, const std::string &strText)
{
	if ((pChar == NULL) || strText.empty ()) {
		return;
	}
	SAFE_DELETE_ARRAY (pChar->pszSpeech);
	pChar->pszSpeech = new char[strText.size () + 1];
	strcpy (pChar->pszSpeech, strText.c_str ());
	pChar->bySpeechFlg = SPEECHCMD_AROUND;
	SendCmdSPEECH (pChar->pID, (int)pChar->dwTblID, SPEECHCMD_AROUND);
}

/* 受付 NPC（試合を始めた受付。無ければ NULL） */
static PCHARINFO GetReception(void)
{
	if ((g_Match.dwReception == (DWORD)-1) || (g_Match.dwReception >= (DWORD)g_aCharInfo.GetSize ())) {
		return NULL;
	}
	return g_aCharInfo[g_Match.dwReception];
}

/* 吹き出し（COMEFC。喜び・悲しみなど）を出す。番号は吹き出し情報の番号（1〜99。0=出さない）。その番号の絵（アニメ）が無ければ出さない */
static bool Emote(PCHARINFO pChar, int nBalloon)
{
	if ((pChar == NULL) || (nBalloon <= 0) || (nBalloon > MAX_COMEFC) || (g_pComEfcInfo == NULL) || (g_pComEfcInfo[nBalloon - 1].byAnimeCount == 0)) {
		return false;
	}
	pChar->byComEfc = (BYTE)nBalloon;
	SendCmdCOMEFC (pChar);
	return true;
}

/* あいさつを言う（{team} は選手のチーム名） */
static void GreetSpeak(int nTeam, int nIndex)
{
	std::map<std::string, std::string> mapVar;

	mapVar["team"] = g_Match.aTeam[nTeam].strName;
	Speak (GetPlayer (nTeam, nIndex), SoccerTextFormat (g_Match.strGreetText, mapVar));
}

/* 選手のあいさつ（全員が同じ文。{team} は選手のチーム名）。全員一斉にならないよう、選手ごとに 0〜greetJitterMs のランダムな遅れで言う（0 なら一斉） */
static void PlayersGreet(const char *pszKey, DWORD dwNow)
{
	DWORD dwJitter = SoccerConfigTune (SOCCERTUNE_GREET_JITTER_MS);
	int t, i;

	g_Match.strGreetText = SoccerConfigText (pszKey);
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			DWORD dwHash = dwNow * 2654435761u ^ (DWORD)((t * SOCCER_TEAM_MAX + i + 1) * 40503u);
			DWORD dwDelay;

			dwHash ^= dwHash >> 15;
			dwHash *= 2246822519u;
			dwHash ^= dwHash >> 13;
			dwDelay = dwJitter ? (dwHash % (dwJitter + 1)) : 0;
			if (dwDelay == 0) {
				g_Match.abGreetPending[t][i] = false;
				GreetSpeak (t, i);
			} else {
				g_Match.abGreetPending[t][i] = true;
				g_Match.adwGreetAt[t][i] = dwNow + dwDelay;
			}
		}
	}
}

/* ずらしたあいさつの、言う時刻が来た選手に言わせる（周期処理のたびに見る） */
static void ProcGreet(DWORD dwNow)
{
	int t, i;

	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			if (g_Match.abGreetPending[t][i] && ((int)(dwNow - g_Match.adwGreetAt[t][i]) >= 0)) {
				g_Match.abGreetPending[t][i] = false;
				GreetSpeak (t, i);
			}
		}
	}
}

/* 「あか 1 - 0 あお」 */
static std::string ScoreText(void)
{
	char szTmp[256];

	snprintf (szTmp, sizeof (szTmp), "%s %d - %d %s", g_Match.aTeam[0].strName.c_str (), g_Match.anScore[0], g_Match.anScore[1], g_Match.aTeam[1].strName.c_str ());
	return szTmp;
}

/* 「3:12」 */
static std::string ElapsedText(DWORD dwNow)
{
	char szTmp[32];
	DWORD dwSec = (g_Match.dwPlayStart && (dwNow >= g_Match.dwPlayStart)) ? (dwNow - g_Match.dwPlayStart) / 1000 : 0;

	snprintf (szTmp, sizeof (szTmp), "%u:%02u", (unsigned)(dwSec / 60), (unsigned)(dwSec % 60));
	return szTmp;
}

static BOOL BoardIsWalker(int nTeam, int nIndex);
static void BoardAbort(void);

static void SetState(int nState, DWORD dwNow)
{
	int t, i;

	if ((nState == SOCCERSTATE_FINISH) || (nState == SOCCERSTATE_LEAVE)) {
		BoardAbort ();											/* 終わりの表示・退場の前に、歩きかけの書き換えは自動で済ませる（最後の点を正しく出す） */
	}
	g_Match.nState = nState;
	g_Match.dwStateTime = dwNow;
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			g_Match.aPlan[t][i].Reset ();						/* 状態が変わったら、道は作り直す */
		}
	}
}

/* ========================================================================= */
/* 選手の登場・退場・移動													 */
/* ========================================================================= */

/* 選手を作る（保存しない。dwParentTblID を自分の番号にして、NPC発生の子と同じく保存の対象から外す） */
static PCHARINFO CreatePlayer(int nTeam, int nIndex, int x, int y, bool bHelper)
{
	PCHARINFO pChar = new CHARINFO;
	char szName[MAX_CHARNAMEBUF];

	ZeroMemory ((PBYTE)pChar, sizeof (CHARINFO));
	SetInitCharData (pChar);									/* この時は種別が 0 なので処理クラスは作られない */
	pChar->byNpcType		= NPCTYPE_SOCCER;
	pChar->byGameState		= GAMESTATE_NPC;
	pChar->dwSpaceID		= SPACE_NORMAL;
	pChar->dwMapID			= Court ().dwMapID;
	pChar->dwStartMapID		= Court ().dwMapID;
	pChar->dwXBack			= pChar->dwX = pChar->dwStartX = (DWORD)x;
	pChar->dwYBack			= pChar->dwY = pChar->dwStartY = (DWORD)y;
	pChar->byDirection		= 0;
	pChar->wGrpID			= g_Match.aTeam[nTeam].wGrpID;
	pChar->wGrpMain			= CHARGRP_MAIN_NORMAL;
	snprintf (szName, sizeof (szName), "%s%c%s", g_Match.aTeam[nTeam].strName.c_str (), (char)('A' + nIndex), bHelper ? SoccerConfigText ("helperMark").c_str () : "");
	szName[sizeof (szName) - 1] = 0;
	strcpy (pChar->szName, szName);

	pChar = AddChar (pChar);									/* 空き番号があれば使い、無ければ末尾へ（その時に処理クラスも作る） */
	pChar->pID = pChar->dwTblID + 1;
	if (pChar->pProc == NULL) {
		CCharProcBase CharProcBase;
		CharProcBase.SetProc (pChar);
	}
	pChar->dwParentTblID = pChar->dwTblID;
	RenewATDF (pChar->dwTblID);
	SendCmdCHARINFO3 (pChar->dwTblID);

	return pChar;
}

/* 選手を消す */
static void RemovePlayer(int nTeam, int nIndex)
{
	PCHARINFO pChar = GetPlayer (nTeam, nIndex);

	if (pChar) {
		DeleteChar (pChar->dwTblID);
	}
	g_Match.adwTblID[nTeam][nIndex] = (DWORD)-1;
}

/* 位置へ置く（歩かせずに） */
static void PlaceChar(PCHARINFO pChar, int x, int y)
{
	pChar->dwXBack = pChar->dwX;
	pChar->dwYBack = pChar->dwY;
	pChar->dwX = (DWORD)x;
	pChar->dwY = (DWORD)y;
	pChar->byFlg |= CHARINFOFLG_MOVE;
	pChar->dwLastDotMove = g_dwTime;
	SendCmdCHARPOS (pChar->pID, pChar->dwTblID, 1, 2);
}

/* 向きを変える */
static void TurnChar(PCHARINFO pChar, int nDir)
{
	if (pChar->byDirection != (BYTE)nDir) {
		pChar->byDirection = (BYTE)nDir;
		pChar->byFlg |= CHARINFOFLG_DIRECTION;
	}
}

/* ------------------------------------------------------------------------- */
/* 経路探索（入場・退場・整列・ボールの押し戻しで歩く。ボールも障害物）		 */
/* ------------------------------------------------------------------------- */

static int PathMin(int a, int b) { return (a < b) ? a : b; }
static int PathMax(int a, int b) { return (a > b) ? a : b; }

/* そのマスの扉（無ければ NULL） */
static PEVENTINFO_DOOR FindDoor(DWORD dwMapID, int x, int y, PEVENTINFO *ppEvent)
{
	int i;
	PMAPINFO pMap = g_aMapInfo[dwMapID];

	for (i = 0; i < pMap->nEventCount; i ++) {
		PEVENTINFO pEvent = &pMap->pEvent[i];
		if ((pEvent->dwX == (DWORD)x) && (pEvent->dwY == (DWORD)y) && (pEvent->byType == EVENTTYPE_DOOR)) {
			if (ppEvent) {
				*ppEvent = pEvent;
			}
			return (PEVENTINFO_DOOR)pEvent->pData;
		}
	}
	return NULL;
}

/* 道に使えるマスか（地形が歩ける。扉は閉まっていても開けて通れる扱い。「敵を全部倒す」「鍵」の扉は開いている時だけ。ほかのイベントは通れない） */
static BOOL PathCellOK(PCHARINFO pChar, int x, int y)
{
	PEVENTINFO pEvent = NULL;
	PEVENTINFO_DOOR pDoor = FindDoor (pChar->dwMapID, x, y, &pEvent);

	if (pDoor) {
		if (((pDoor->byType == EVENTDOOTTYPE_ENEMY) || (pDoor->byType == EVENTDOOTTYPE_KEY)) && !SpaceDoorIsOpen (pChar->dwMapID, pEvent, pDoor, pChar->dwSpaceID)) {
			return FALSE;
		}
		return TRUE;
	}
	return SoccerCellTerrain (pChar->dwMapID, x, y) && !CheckEventBlock (pChar->dwMapID, (DWORD)x, (DWORD)y);
}

/* 今いるマスから目的のマスまでの最短の道（幅優先）。範囲は、出発・目的地・コートを含む四角に余白を付けたところだけ。
   選手・人間は重なれるので数えない。受付・得点板・ボールなどの NPC が立っているマスは通らない（目的地は除く。ふさがれたら別の道を探す）。
   道があれば TRUE（vDir に向きを並べる） */
static BOOL FindPath(PCHARINFO pChar, int gx, int gy, std::vector<char> &vDir)
{
	const SOCCERCOURT &C = Court ();
	PMAPINFO pMap = g_aMapInfo[pChar->dwMapID];
	int nSX = (int)pChar->dwX, nSY = (int)pChar->dwY, x, y, nDir, nPos, nHead, nW, nH, nX1, nY1, nX2, nY2;
	std::vector<int> aPrev, aQueue;
	std::vector<char> aDir;

	vDir.clear ();
	nX1 = PathMin (PathMin (nSX, gx), C.nX1) - SOCCER_PATH_MARGIN;
	nY1 = PathMin (PathMin (nSY, gy), C.nY1) - SOCCER_PATH_MARGIN;
	nX2 = PathMax (PathMax (nSX, gx), C.nX2) + SOCCER_PATH_MARGIN;
	nY2 = PathMax (PathMax (nSY, gy), C.nY2) + SOCCER_PATH_MARGIN;
	nX1 = PathMax (nX1, 0);
	nY1 = PathMax (nY1, 0);
	nX2 = PathMin (nX2, (int)pMap->nCX - 1);
	nY2 = PathMin (nY2, (int)pMap->nCY - 1);
	if ((gx < nX1) || (gx > nX2) || (gy < nY1) || (gy > nY2) || (nSX < nX1) || (nSX > nX2) || (nSY < nY1) || (nSY > nY2)) {
		return FALSE;
	}
	if ((nSX == gx) && (nSY == gy)) {
		return TRUE;
	}
	nW = nX2 - nX1 + 1;
	nH = nY2 - nY1 + 1;
	aPrev.assign (nW * nH, -2);									/* -2=未到達 -1=出発 */
	aDir.assign (nW * nH, 0);
	aQueue.reserve (nW * nH);
	nPos = (nSY - nY1) * nW + (nSX - nX1);
	aPrev[nPos] = -1;
	aQueue.push_back (nPos);
	for (nHead = 0; nHead < (int)aQueue.size (); nHead ++) {
		int nCur = aQueue[nHead];

		for (nDir = 0; nDir < 4; nDir ++) {
			x = nX1 + (nCur % nW) + anPosAddTblX[nDir];
			y = nY1 + (nCur / nW) + anPosAddTblY[nDir];
			if ((x < nX1) || (x > nX2) || (y < nY1) || (y > nY2)) {
				continue;
			}
			nPos = (y - nY1) * nW + (x - nX1);
			if (aPrev[nPos] != -2) {
				continue;
			}
			if (!PathCellOK (pChar, x, y)) {
				continue;
			}
			if (!((x == gx) && (y == gy)) && !SoccerNoChar (pChar, pChar->dwTblID, x, y, TRUE)) {
				continue;
			}
			aPrev[nPos] = nCur;
			aDir[nPos] = (char)nDir;
			aQueue.push_back (nPos);
			if ((x == gx) && (y == gy)) {
				/* 着いた：さかのぼって向きを並べる */
				while (aPrev[nPos] != -1) {
					vDir.push_back (aDir[nPos]);
					nPos = aPrev[nPos];
				}
				std::reverse (vDir.begin (), vDir.end ());
				return TRUE;
			}
		}
	}
	return FALSE;
}

/* 次の 1 歩を出す時刻か（前の 1 歩から stepMs 経った。選手ごと。前の 1 歩は dwLastDotMove に入っている）。
   クライアントは 1 歩を約 253ms で歩き終えるので、280ms 間隔なら止まらず、短すぎると途中で次の位置が届いて飛ぶ */
static BOOL StepDue(PCHARINFO pChar)
{
	return (DWORD)(g_dwTime - pChar->dwLastDotMove) >= SoccerConfigTune (SOCCERTUNE_STEP_MS);
}

/* 指定の向きへ 1 歩。1=進んだ・2=閉まった扉を開けた（次の歩みで通る）・0=進めない（受付などの NPC・ボールがいる・壁など。選手・人間とは重なれる）・-1=まだ次の 1 歩の時刻ではない */
static int StepDir(PCHARINFO pChar, int nDir)
{
	int x = (int)pChar->dwX + anPosAddTblX[nDir], y = (int)pChar->dwY + anPosAddTblY[nDir];
	PEVENTINFO pEvent = NULL;
	PEVENTINFO_DOOR pDoor;

	if (!StepDue (pChar)) {
		return -1;
	}
	pDoor = FindDoor (pChar->dwMapID, x, y, &pEvent);

	if (pDoor) {
		if (!SpaceDoorIsOpen (pChar->dwMapID, pEvent, pDoor, pChar->dwSpaceID)) {
			if (!SpaceDoorOpen (pChar->dwMapID, pEvent, pDoor, pChar->dwSpaceID)) {
				return 0;										/* 手では開かない扉 */
			}
			TurnChar (pChar, nDir);
			pChar->dwLastDotMove = g_dwTime;
			return 2;
		}
		if (!SoccerNoChar (pChar, pChar->dwTblID, x, y, TRUE)) {
			return 0;
		}
		TurnChar (pChar, nDir);
		pChar->dwXBack = pChar->dwX;
		pChar->dwYBack = pChar->dwY;
		pChar->dwX = (DWORD)x;
		pChar->dwY = (DWORD)y;
		pChar->byFlg |= CHARINFOFLG_MOVE;
		pChar->dwLastDotMove = g_dwTime;
		return 1;
	}
	if (SoccerTryStep (pChar, nDir, FALSE)) {
		return 1;
	}
	return 0;
}

/* 目的のマスまで道をたどって 1 歩。道は最初に 1 回作り、ふさがれたら探し直す（進めないまま探し直した連続の回数が SOCCER_PATH_REPLAN_MAX を超えるまで。1 歩進めれば数え直し）。
   ボール・受付などの NPC のマスは通らない道を探すので、ボールにふさがれても迂回する。目的のマスが変わったら道は作り直す。
   道が無い・探し直しが上限を超えたら bGiveUp にして、以後は歩かない */
static void PathWalk(PCHARINFO pChar, WalkPlan &Plan, int gx, int gy)
{
	int nRet;

	if (Plan.bPlanned && ((Plan.nGX != gx) || (Plan.nGY != gy))) {
		Plan.Reset ();												/* 目的のマスが変わった（押し戻しで次に立つマスが動いた時など） */
	}
	if (Plan.bGiveUp || (((int)pChar->dwX == gx) && ((int)pChar->dwY == gy))) {
		return;
	}
	if ((int)(g_dwTime - Plan.dwWait) < 0) {
		return;														/* ふさがれたあと、次の 1 歩の時刻まで待つ */
	}
	if (!Plan.bPlanned || (Plan.nPos >= Plan.vDir.size ())) {
		if (Plan.bPlanned && (++ Plan.nReplan > SOCCER_PATH_REPLAN_MAX)) {
			Plan.bGiveUp = true;
			return;
		}
		Plan.bPlanned = true;
		Plan.nPos = 0;
		Plan.nGX = gx;
		Plan.nGY = gy;
		if (!FindPath (pChar, gx, gy, Plan.vDir)) {
			Plan.bGiveUp = true;
			return;
		}
	}
	nRet = StepDir (pChar, Plan.vDir[Plan.nPos]);
	if (nRet == 1) {
		Plan.nPos ++;
		Plan.nReplan = 0;
	} else if (nRet == 0) {
		/* 受付などの NPC にふさがれた：その時点から探し直す（次の 1 歩の時刻に。その NPC を避けた別の道を探す） */
		Plan.nPos = Plan.vDir.size ();
		Plan.dwWait = g_dwTime + SoccerConfigTune (SOCCERTUNE_STEP_MS);
	}
}

/* 入口のマスから床へ入る向き（床の外の入口は、床の辺のどれかに隣り合う） */
static int GateInDir(void)
{
	const SOCCERCOURT &C = Court ();

	if (C.nGateY < C.nY1) {
		return 1;
	}
	if (C.nGateY > C.nY2) {
		return 0;
	}
	return (C.nGateX < C.nX1) ? 3 : 2;
}

/* 入口の内側の床のマス */
static void GateInner(int &x, int &y)
{
	int nDir = GateInDir ();

	x = Court ().nGateX + anPosAddTblX[nDir];
	y = Court ().nGateY + anPosAddTblY[nDir];
}

/* 入場：通路から入口まで道をたどり、入口から床へ入る。床に入ったら、あとは経路探索で整列の位置へ（ボールにふさがれたら迂回する。整列の歩きも同じ） */
static void EnterStep(PCHARINFO pChar, WalkPlan &Plan, int tx, int ty)
{
	if (SoccerInCourt ((int)pChar->dwX, (int)pChar->dwY)) {
		PathWalk (pChar, Plan, tx, ty);
	} else if (((int)pChar->dwX == Court ().nGateX) && ((int)pChar->dwY == Court ().nGateY)) {
		StepDir (pChar, GateInDir ());
	} else {
		PathWalk (pChar, Plan, Court ().nGateX, Court ().nGateY);
	}
}

/* 退場：床から入口の内側へ歩いて入口を通り、通路の登場場所まで道をたどる */
static void LeaveStep(PCHARINFO pChar, WalkPlan &Plan, int sx, int sy)
{
	int nIX, nIY;

	GateInner (nIX, nIY);
	if (SoccerInCourt ((int)pChar->dwX, (int)pChar->dwY)) {
		if (((int)pChar->dwX == nIX) && ((int)pChar->dwY == nIY)) {
			StepDir (pChar, GateInDir () ^ 1);					/* 0↔1・2↔3 で逆向き */
		} else {
			PathWalk (pChar, Plan, nIX, nIY);						/* 床の中も経路探索（中央のボールにふさがれたら迂回する） */
		}
	} else {
		PathWalk (pChar, Plan, sx, sy);
	}
}

/* 登場場所（チーム・番号ごと。ゲートに近い側から並ぶ） */
static void SpawnCell(int nTeam, int nIndex, int &x, int &y)
{
	const SOCCERENTRY &Entry = SoccerGetEntry ();

	x = Entry.anSpawnX[nTeam] + Entry.anSpawnStep[nTeam] * nIndex;
	y = Entry.nSpawnY;
}

/* チームの今の作戦表（指示書ならその写し。作戦の番号が表に無ければ番号 1・表の先頭。表が空なら NULL） */
static const SOCCERTACTIC *TeamTactic(int nTeam)
{
	const SOCCERTACTIC *pT;

	if (g_Match.abSheet[nTeam]) {
		return &g_Match.aSheet[nTeam];
	}
	pT = SoccerTacticGet (g_Match.aTeam[nTeam].nTacticID);
	if (pT == NULL) {
		pT = SoccerTacticGet (1);
	}
	if (pT == NULL) {
		pT = SoccerTacticFirst ();
	}
	return pT;
}

/* 整列の位置を決める（作戦の持ち場。キックオフの側でない方は、ボールから離れた位置へ） */
static void MakeLineup(void)
{
	const SOCCERCOURT &C = Court ();
	int t, i, k, nDist, nX, nY, nCY = (C.nY1 + C.nY2) / 2;
	bool abUsed[16][16];
	int nDir;

	memset (abUsed, 0, sizeof (abUsed));
	for (t = 0; t < 2; t ++) {
		const SOCCERTACTIC *pT = TeamTactic (t);
		nDir = (t == 0) ? 1 : -1;
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			if (pT) {
				const std::string &strRole = pT->aRole[((size_t)i < pT->aRole.size ()) ? (size_t)i : pT->aRole.size () - 1];
				SoccerTacticHome (*pT, strRole.c_str (), nDir, 3, nCY, nX, nY);
			} else {
				nX = (nDir > 0) ? C.nX1 + 3 : C.nX2 - 3;
				nY = nCY;
			}
			nDist = (nDir > 0) ? nX - C.nX1 : C.nX2 - nX;
			/* キックオフでない側は、ボールに隣り合わない位置まで自陣へ下がる（最低でもゴールの 1 マス前） */
			if (t != g_Match.nKickoff) {
				while ((nDist > 1) && (abs (nX - C.nBallX) + abs (nY - C.nBallY) <= 1)) {
					nDist --;
					nX = (nDir > 0) ? C.nX1 + nDist : C.nX2 - nDist;
				}
			}
			/* 同じマス・ボールのマス・歩けないマスは、行をずらして避ける */
			for (k = 0; k < 8; k ++) {
				int nTry = nY + ((k % 2) ? (k + 1) / 2 : -(k / 2));

				if ((nTry < C.nY1) || (nTry > C.nY2)) {
					continue;
				}
				if (abUsed[nX - C.nX1][nTry - C.nY1] || ((nX == C.nBallX) && (nTry == C.nBallY)) || !SoccerCellTerrain (C.dwMapID, nX, nTry)) {
					continue;
				}
				nY = nTry;
				break;
			}
			abUsed[nX - C.nX1][nY - C.nY1] = true;
			g_Match.anLineX[t][i] = nX;
			g_Match.anLineY[t][i] = nY;
		}
	}
}

/* 全員が整列の位置にいるか */
static BOOL AllLinedUp(void)
{
	int t, i;
	PCHARINFO pChar;

	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			pChar = GetPlayer (t, i);
			if (pChar && (((int)pChar->dwX != g_Match.anLineX[t][i]) || ((int)pChar->dwY != g_Match.anLineY[t][i]))) {
				return FALSE;
			}
		}
	}
	return TRUE;
}

/* 整列へ向けて 1 歩ずつ（経路探索。ボールは迂回する）。force=TRUE なら残りを位置へ置く。nSkipTeam・nSkipIdx の選手は歩かせない（ボールを押し戻している選手） */
static void WalkToLineup(BOOL bForce, int nSkipTeam = -1, int nSkipIdx = -1)
{
	int t, i;
	PCHARINFO pChar;

	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			pChar = GetPlayer (t, i);
			if ((pChar == NULL) || ((t == nSkipTeam) && (i == nSkipIdx)) || BoardIsWalker (t, i)) {
				continue;											/* 得点板を書き換えに歩いている選手は、終わるまで整列に呼ばない */
			}
			if (((int)pChar->dwX == g_Match.anLineX[t][i]) && ((int)pChar->dwY == g_Match.anLineY[t][i])) {
				continue;
			}
			if (bForce) {
				PlaceChar (pChar, g_Match.anLineX[t][i], g_Match.anLineY[t][i]);
			} else {
				EnterStep (pChar, g_Match.aPlan[t][i], g_Match.anLineX[t][i], g_Match.anLineY[t][i]);
			}
		}
	}
}

/* 整列の位置で、相手のゴールの方を向く */
static void FaceForward(void)
{
	int t, i;
	PCHARINFO pChar;

	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			pChar = GetPlayer (t, i);
			if (pChar) {
				TurnChar (pChar, (t == 0) ? 3 : 2);
			}
		}
	}
}

/* ========================================================================= */
/* 得点板を歩いて書き換える													 */
/*   得点板（マップ007の (35,62)=チーム 0 の左の板・(39,62)=チーム 1 の右の板。NPCTYPE_SCORE）は、人間が前に立って「調べる」（S キーなど。	 */
/*   CMD_ADDSCORE → RecvDataProcADDSCORE）と、押すたびに byEfect が 1 つ増え、6 になると 0 に戻る（0〜5 の 6 通りで一周）。	 */
/*   板の 2 マス以内・300ms に 1 回。選手も同じ操作（BoardPress）で、目標の数（点。5 が最大）になるまで 1 回ずつ押す。	 */
/*   行きすぎている時は、一周して 0 から数え直すので、(目標 − 今 + 6) % 6 回押す。							 */
/*   scoreboardMode=1 の時、ゴールのあと、得点した側のチームの選手 1 人（板に一番近い人。いなければ受付）が板の前のマスへ歩く。	 */
/*   歩いて書き換えている間も、ボールの押し戻し（RETURN）と整列（LINEUP）はそのまま並行して動かし、書き換えが終わるまで再開（キックオフ）だけを待つ。	 */
/*   ゴール直後の GOAL（3 秒の喜び・悲しみ）は今までどおり止まり、そのあとの RETURN から歩き出す。					 */
/*   scoreboardMaxSec を超えた・歩けない・受付もいない時は、従来の自動書き換え（ShowScore）に退避する。					 */
/*   試合の終わり・退場・片付け・強制終了では、歩きかけの書き換えを自動で済ませ、片付けの 0 戻しは従来どおり自動。		 */
/* ========================================================================= */

/* 板の目標の数（点。表示は 5 まで） */
static int BoardTarget(int nBoard)
{
	return (g_Match.anScore[nBoard] > 5) ? 5 : g_Match.anScore[nBoard];
}

/* 板の表示が目標と違うか */
static BOOL BoardMismatch(PCHARINFO *ppBoard, int nBoard)
{
	return ppBoard[nBoard]->byEfect != (BYTE)BoardTarget (nBoard);
}

/* 板を 1 回押す（人間の操作 RecvDataProcADDSCORE と同じ：1 つ増え、6 以上になると 0 に戻る） */
static void BoardPress(PCHARINFO pBoard)
{
	pBoard->byEfect ++;
	if (pBoard->byEfect >= 6) {
		pBoard->byEfect = 0;
	}
	SendCmdEFECTCHG (pBoard->pID, pBoard->dwTblID, pBoard->byEfect);
}

/* 歩いている人（受付なら受付。いなければ NULL） */
static PCHARINFO BoardWalker(void)
{
	if (g_Match.Board.bReception) {
		return GetReception ();
	}
	return (g_Match.Board.nWalkTeam < 0) ? NULL : GetPlayer (g_Match.Board.nWalkTeam, g_Match.Board.nWalkIdx);
}

static BOOL BoardIsWalker(int nTeam, int nIndex)
{
	return g_Match.Board.bActive && !g_Match.Board.bReception && (g_Match.Board.nWalkTeam == nTeam) && (g_Match.Board.nWalkIdx == nIndex);
}

/* 受付を元の場所へ戻す（歩いていって戻れない時・片付けの時は、置いて戻す） */
static void BoardRestoreReception(void)
{
	PCHARINFO pRecv = GetReception ();

	if (g_Match.bRecvAway && pRecv && (((int)pRecv->dwX != g_Match.nRecvHomeX) || ((int)pRecv->dwY != g_Match.nRecvHomeY))) {
		PlaceChar (pRecv, g_Match.nRecvHomeX, g_Match.nRecvHomeY);
	}
	g_Match.bRecvAway = false;
}

/* 歩く人を決める（板のチームの選手で、板に一番近い人。押し戻しの人は除く。いなければ受付）。決められなければ FALSE */
static BOOL BoardPickWalker(int nBoard, PCHARINFO pBoard)
{
	BoardJob &J = g_Match.Board;
	int i, nDist, nBest = 0x7FFFFFFF;
	PCHARINFO pChar, pRecv;

	J.nWalkTeam = J.nWalkIdx = -1;
	J.bReception = false;
	for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
		pChar = GetPlayer (nBoard, i);
		if ((pChar == NULL) || ((nBoard == g_Match.nRetTeam) && (i == g_Match.nRetIdx))) {
			continue;
		}
		nDist = abs ((int)pChar->dwX - (int)pBoard->dwX) + abs ((int)pChar->dwY - (int)pBoard->dwY);
		if (nDist < nBest) {
			nBest = nDist;
			J.nWalkTeam = nBoard;
			J.nWalkIdx = i;
		}
	}
	if (J.nWalkTeam >= 0) {
		return TRUE;
	}
	pRecv = GetReception ();
	if ((pRecv == NULL) || (pRecv->dwMapID != pBoard->dwMapID) || (pRecv->dwSpaceID != pBoard->dwSpaceID)) {
		return FALSE;
	}
	J.bReception = true;
	if (!g_Match.bRecvAway) {
		g_Match.bRecvAway = true;
		g_Match.nRecvHomeX = (int)pRecv->dwX;
		g_Match.nRecvHomeY = (int)pRecv->dwY;
	}
	return TRUE;
}

/* 板の前に立つマスを決める（板の上下左右で歩いて立てるマス。コートの床の中を先に、同じなら歩く人に近い方）。無ければ FALSE */
static BOOL BoardPickCell(PCHARINFO pBoard, PCHARINFO pWalker, BoardJob &J)
{
	int nDir, nScore, nBest = 0x7FFFFFFF;

	for (nDir = 0; nDir < 4; nDir ++) {
		int x = (int)pBoard->dwX + anPosAddTblX[nDir], y = (int)pBoard->dwY + anPosAddTblY[nDir];

		if (!SoccerCellTerrain (pBoard->dwMapID, x, y) || CheckEventBlock (pBoard->dwMapID, (DWORD)x, (DWORD)y) ||
			!SoccerNoChar (pBoard, (DWORD)-1, x, y, TRUE)) {
			continue;
		}
		nScore = (SoccerInCourt (x, y) ? 0 : 1000) + abs ((int)pWalker->dwX - x) + abs ((int)pWalker->dwY - y);
		if (nScore < nBest) {
			nBest = nScore;
			J.nCellX = x;
			J.nCellY = y;
			J.nFaceDir = nDir ^ 1;								/* 板から見て nDir にあるマスに立つので、板の向きは逆（0↔1・2↔3） */
		}
	}
	return nBest != 0x7FFFFFFF;
}

/* 自動で書き換えて、仕事を終える（退避・試合の終わり・片付け） */
static void BoardAbort(void)
{
	if (g_Match.Board.bActive) {
		ShowScore ();
	}
	BoardRestoreReception ();
	g_Match.Board.Reset ();
}

/* 退避：歩けない・間に合わない。従来の自動書き換えにして仕事を終える（回数を数える） */
static void BoardFallback(void)
{
	g_anBoardCount[2] ++;
	BoardAbort ();
}

/* 仕事を終える（歩いて書き換えた） */
static void BoardFinish(DWORD dwNow)
{
	g_Match.Board.Reset ();
	g_Match.dwBoardDone = dwNow;
}

/* 次に書き換える板を決める。0=書き換えるものが無い・1=決めた（歩き始める）・-1=歩けない */
static int BoardSelect(void)
{
	BoardJob &J = g_Match.Board;
	PCHARINFO apBoard[2], pWalker;
	int k, nBoard = -1;

	if (!FindScoreboards (apBoard)) {
		return 0;
	}
	for (k = 0; (k < 2) && (nBoard < 0); k ++) {
		int n = (k == 0) ? J.nPrefer : 1 - J.nPrefer;

		if (BoardMismatch (apBoard, n)) {
			nBoard = n;
		}
	}
	if (nBoard < 0) {
		return 0;
	}
	J.nBoard = nBoard;
	J.Plan.Reset ();
	if (!BoardPickWalker (nBoard, apBoard[nBoard])) {
		return -1;
	}
	pWalker = BoardWalker ();
	if ((pWalker == NULL) || !BoardPickCell (apBoard[nBoard], pWalker, J)) {
		return -1;
	}
	J.nPhase = 1;
	return 1;
}

/* ゴールのあと、得点板の書き換えを始める（scoreboardMode=0・scoreboardMaxSec=0・歩く人も立つマスも無い時は、今までどおり自動で書き換える） */
static void BoardOnScore(int nTeam)
{
	BoardJob &J = g_Match.Board;
	int nRet;

	if (SoccerConfigTune (SOCCERTUNE_SCOREBOARD_MODE) == 0) {
		ShowScore ();
		return;
	}
	BoardAbort ();												/* 前の仕事が残っていたら片付ける（ゴールの前に必ず終わっているはずの安全策） */
	if (SoccerConfigTune (SOCCERTUNE_SCOREBOARD_MAX_SEC) == 0) {
		g_anBoardCount[2] ++;
		ShowScore ();
		return;
	}
	J.Reset ();
	J.bActive = true;
	J.nPrefer = nTeam;
	nRet = BoardSelect ();
	if (nRet == 0) {
		J.Reset ();												/* もう合っている */
	} else if (nRet < 0) {
		BoardFallback ();
	}
}

/* 押す（ゴールのあとの RETURN〜LINEUP の間、判断の間隔を待たず scoreboardPushMs ごと）。板の前で板の方を向いている時だけ */
static void BoardPush(DWORD dwNow)
{
	BoardJob &J = g_Match.Board;
	PCHARINFO apBoard[2], pWalker;

	if (!J.bActive || (J.nPhase != 2)) {
		return;
	}
	pWalker = BoardWalker ();
	if ((pWalker == NULL) || !FindScoreboards (apBoard) || ((int)pWalker->dwX != J.nCellX) || ((int)pWalker->dwY != J.nCellY) ||
		(dwNow < J.dwNextPush) || !BoardMismatch (apBoard, J.nBoard)) {
		return;
	}
	TurnChar (pWalker, J.nFaceDir);
	BoardPress (apBoard[J.nBoard]);
	g_anBoardCount[1] ++;
	J.dwNextPush = dwNow + SoccerConfigTune (SOCCERTUNE_SCOREBOARD_PUSH_MS);
}

/* 歩く側の 1 回の判断（RETURN・LINEUP・READY の判断のたびに）。歩く・向く・受付が帰る。上限を超えたら退避 */
static void BoardWalk(DWORD dwNow)
{
	BoardJob &J = g_Match.Board;
	PCHARINFO apBoard[2], pWalker;
	int nRet;

	if (!J.bActive) {
		return;
	}
	if (!J.bStarted) {
		J.bStarted = true;
		J.dwStart = dwNow;
	}
	if (!FindScoreboards (apBoard) || ((DWORD)(dwNow - J.dwStart) >= SoccerConfigTune (SOCCERTUNE_SCOREBOARD_MAX_SEC) * 1000)) {
		BoardFallback ();
		return;
	}
	if (J.nPhase == 2) {
		if (!BoardMismatch (apBoard, J.nBoard)) {
			g_anBoardCount[0] ++;								/* この板は歩いて書き換え終えた */
			J.nPhase = 0;
		}
	}
	if (J.nPhase == 0) {
		nRet = BoardSelect ();
		if (nRet < 0) {
			BoardFallback ();
			return;
		}
		if (nRet == 0) {
			if (g_Match.bRecvAway) {
				J.nPhase = 3;									/* 受付は元の場所へ帰る */
				J.bReception = true;
				J.Plan.Reset ();
			} else {
				BoardFinish (dwNow);
				return;
			}
		}
	}
	pWalker = BoardWalker ();
	if (pWalker == NULL) {
		BoardFallback ();
		return;
	}
	if (J.nPhase == 3) {
		if (((int)pWalker->dwX == g_Match.nRecvHomeX) && ((int)pWalker->dwY == g_Match.nRecvHomeY)) {
			g_Match.bRecvAway = false;
			BoardFinish (dwNow);
		} else {
			PathWalk (pWalker, J.Plan, g_Match.nRecvHomeX, g_Match.nRecvHomeY);
			if (J.Plan.bGiveUp) {
				BoardRestoreReception ();						/* 帰れない：置いて戻す */
				BoardFinish (dwNow);
			}
		}
		return;
	}
	if (BoardMismatch (apBoard, J.nBoard) == FALSE) {
		return;													/* ちょうど合った（次の判断で次の板か帰りへ） */
	}
	if (J.nPhase == 1) {
		if (((int)pWalker->dwX == J.nCellX) && ((int)pWalker->dwY == J.nCellY)) {
			TurnChar (pWalker, J.nFaceDir);						/* 板の方を向く。押すのは scoreboardPushMs あと（着いてすぐ押さない） */
			J.nPhase = 2;
			J.dwNextPush = dwNow + SoccerConfigTune (SOCCERTUNE_SCOREBOARD_PUSH_MS);
		} else {
			PathWalk (pWalker, J.Plan, J.nCellX, J.nCellY);
			if (J.Plan.bGiveUp) {
				BoardFallback ();								/* 近づけない */
			}
		}
	} else if (((int)pWalker->dwX != J.nCellX) || ((int)pWalker->dwY != J.nCellY)) {
		J.nPhase = 1;											/* 押している途中で動かされた：もう一度歩く */
		J.Plan.Reset ();
	}
}

/* 再開を待たせるか（歩いて書き換えている間） */
static BOOL BoardBusy(void)
{
	return g_Match.Board.bActive;
}

/* ========================================================================= */
/* 片付け																	 */
/* ========================================================================= */

/* 選手を全員消し、ボールを定位置へ戻し、得点板を 0 に戻して待機へ */
static void Cleanup(void)
{
	int t, i;
	PCHARINFO pBall;

	BoardAbort ();												/* 歩きかけの書き換えを止め、受付を元の場所へ戻す（得点板の 0 戻しはこの下で従来どおり自動） */
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			RemovePlayer (t, i);
		}
	}
	pBall = FindBall ();
	if (pBall) {
		SoccerResetBall (pBall, FALSE);
	}
	g_Match.anScore[0] = g_Match.anScore[1] = 0;
	ShowScore ();
	g_Match.Clear ();
	SoccerConfigCommitPending ();								/* 試合の間に設定が変わっていれば、ここ（試合の後）からコート・登場場所を切り替える */
}

/* 試合を強制終了して片付ける（選手を消し、ボール・得点板・試合の状態を元に戻す）。理由は SOCCER_FORCED_* */
static void ForceEnd(int nReason, const char *pszMessage)
{
	if (pszMessage) {
		Say (pszMessage);
	}
	Cleanup ();
	g_nLastForcedEnd = nReason;
}

void SoccerMatchAbort(void)
{
	if (g_Match.nState != SOCCERSTATE_IDLE) {
		Cleanup ();
	}
}

BOOL SoccerMatchIsPlayer(PCHARINFO pChar)
{
	int t, i;

	if ((g_Match.nState == SOCCERSTATE_IDLE) || (pChar == NULL) || (pChar->byNpcType != NPCTYPE_SOCCER)) {
		return FALSE;
	}
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			if (g_Match.adwTblID[t][i] == pChar->dwTblID) {
				return TRUE;
			}
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 開始																		 */
/* ========================================================================= */

/* 試合を始める。bPractice=TRUE なら、コートの床に人間がいても練習試合として始める（人間がいなければ NPC 対 NPC） */
static int MatchStart(const SoccerTeam &Team0, const SoccerTeam &Team1, BOOL bPractice)
{
	PMAPINFO pMap;
	int nInCourt = 0, t, i, x, y, k;
	int anSide[2] = {0, 0}, anNpc[2] = {SOCCER_TEAM_MAX, SOCCER_TEAM_MAX};
	PCHARINFO pBall, pChar;
	DWORD dwNow = timeGetTime ();
	int nWin;
	BOOL bFive, bOne;

	if (g_Match.nState != SOCCERSTATE_IDLE) {
		return SOCCER_START_BUSY;
	}
	SoccerConfigCommitPending ();									/* 設定が変わっていれば、この試合からコート・登場場所を切り替える */
	pMap = GetCourtMap ();
	if (pMap == NULL) {
		return SOCCER_START_NOMAP;
	}
	if (CountHuman (pMap, &nInCourt) == 0) {
		return SOCCER_START_NOHUMAN;
	}
	if ((nInCourt > 0) && !bPractice) {
		return SOCCER_START_HUMAN_IN_COURT;
	}
	if (nInCourt > 0) {
		/* 練習試合：左右の人間の数を決める（片側が 4 人以上なら始めない）。人間がいない側は指示書の NPC 3 体、いる側は足りない分を味方 NPC で埋める（helperMode=0 なら埋めない） */
		CountHumanSides (pMap, anSide);
		if ((anSide[0] > SOCCER_TEAM_MAX) || (anSide[1] > SOCCER_TEAM_MAX)) {
			return SOCCER_START_TOOMANY;
		}
		for (t = 0; t < 2; t ++) {
			if (anSide[t] > 0) {
				anNpc[t] = SoccerConfigTune (SOCCERTUNE_HELPER_MODE) ? SOCCER_TEAM_MAX - anSide[t] : 0;
			}
		}
	}
	g_Match.Clear ();
	g_nLastForcedEnd = 0;
	g_anReturnCount[0] = g_anReturnCount[1] = g_anReturnCount[2] = 0;
	g_anBoardCount[0] = g_anBoardCount[1] = g_anBoardCount[2] = 0;
	SoccerConfigGetRules (&nWin, &g_Match.dwTimeLimitMs, &bFive, &bOne);
	g_Match.nWinScore = nWin;
	g_Match.bNoticeFive = (bFive != FALSE);
	g_Match.bNoticeOne = (bOne != FALSE);
	pBall = FindBall ();
	if (pBall == NULL) {
		return SOCCER_START_NOBALL;
	}
	g_Match.aTeam[0] = Team0;
	g_Match.aTeam[1] = Team1;
	for (t = 0; t < 2; t ++) {
		if (g_Match.aTeam[t].strName.empty ()) {
			g_Match.aTeam[t].strName = SoccerTeamDefault (t).strName;
		}
		if (g_Match.aTeam[t].strName.size () > 40) {
			g_Match.aTeam[t].strName.resize (40);
		}
	}
	/* 登場場所に選手を作る（誰かがいて空いていなければ、通路を離れる向きへ数マスずらす） */
	SoccerResetBall (pBall, FALSE);
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < anNpc[t]; i ++) {								/* 選手は 0 番から詰めて作る（作戦の役割も 0 番から順に付く） */
			SpawnCell (t, i, x, y);
			for (k = 0; k < 6; k ++) {
				if (SoccerCellTerrain (Court ().dwMapID, x, y) && !CheckEventBlock (Court ().dwMapID, (DWORD)x, (DWORD)y) && SoccerNoChar (pBall, (DWORD)-1, x, y, TRUE)) {
					break;
				}
				x += SoccerGetEntry ().anSpawnStep[t];
			}
			if (k >= 6) {
				Cleanup ();
				return SOCCER_START_NOSPACE;
			}
			pChar = CreatePlayer (t, i, x, y, anSide[t] > 0);
			g_Match.adwTblID[t][i] = pChar->dwTblID;
			g_Match.abHelper[t][i] = (anSide[t] > 0);
		}
	}
	g_Match.dwMatchStart = dwNow;
	g_Match.bPractice = (nInCourt > 0);
	g_Match.anHuman[0] = anSide[0];
	g_Match.anHuman[1] = anSide[1];
	g_Match.dwReception = g_dwStartReception;
	/* コイントス：表ならチーム 0・裏ならチーム 1 が先攻（最初のキックオフ）。投げる目は開始時刻から決める */
	g_Match.nCoin = (g_nCoinFix >= 0) ? (g_nCoinFix ? 1 : 0) : (int)(((dwNow * 2654435761u) >> 20) & 1);
	g_Match.nKickoff = g_Match.nCoin;
	MakeLineup ();
	g_Match.anScore[0] = g_Match.anScore[1] = 0;
	ShowScore ();
	SetState (SOCCERSTATE_ENTER, dwNow);
	g_Match.dwLastJudge = dwNow;
	return SOCCER_START_OK;
}

int SoccerMatchStart(const SoccerTeam &Team0, const SoccerTeam &Team1)
{
	return MatchStart (Team0, Team1, FALSE);
}

int SoccerMatchStartPractice(const SoccerTeam &Team0, const SoccerTeam &Team1)
{
	return MatchStart (Team0, Team1, TRUE);
}

/* ========================================================================= */
/* プレイ中の判断															 */
/* ========================================================================= */

/* チーム 1 つの判断と実行（今回の 1 行動を各選手へ） */
static void JudgeTeam(int nTeam, PCHARINFO pBall, DWORD dwNow)
{
	const SOCCERTACTIC *pT = TeamTactic (nTeam);
	SOCCERCTX Ctx;
	SOCCERMOVE aMove[SOCCER_TEAM_MAX];
	PCHARINFO apPlayer[SOCCER_TEAM_MAX];
	int anIndex[SOCCER_TEAM_MAX];									/* 詰めた並びの選手の、チーム内の番号 */
	CourtField Field (pBall);
	int i, nCount = 0;
	DWORD dwElapsed = (dwNow >= g_Match.dwPlayStart) ? dwNow - g_Match.dwPlayStart : 0;

	if (pT == NULL) {
		return;
	}
	ZeroMemory (&Ctx, sizeof (Ctx));
	for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
		PCHARINFO pChar = GetPlayer (nTeam, i);

		if (pChar == NULL) {
			continue;
		}
		apPlayer[nCount] = pChar;
		anIndex[nCount] = i;
		Ctx.anX[nCount] = (int)pChar->dwX;
		Ctx.anY[nCount] = (int)pChar->dwY;
		Ctx.anDir[nCount] = (int)pChar->byDirection;
		Ctx.abTapDone[nCount] = g_Match.abTapDone[nTeam][i];
		nCount ++;
	}
	if (nCount == 0) {
		return;
	}
	Ctx.nCount = nCount;
	/* 相手の選手の位置（条件「enemyAt」用） */
	for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
		PCHARINFO pEnemy = GetPlayer (1 - nTeam, i);

		if (pEnemy != NULL) {
			Ctx.anEnemyX[Ctx.nEnemyCount] = (int)pEnemy->dwX;
			Ctx.anEnemyY[Ctx.nEnemyCount] = (int)pEnemy->dwY;
			Ctx.nEnemyCount ++;
		}
	}
	/* ボールが動いていない時間（条件「pushFailed」用。ボールが最後に動いてから） */
	Ctx.nBallStillMs = (dwNow >= g_Match.dwBallMoveTime) ? (int)((dwNow - g_Match.dwBallMoveTime) > 3600000 ? 3600000 : (dwNow - g_Match.dwBallMoveTime)) : 0;
	Ctx.nAttackDir = (nTeam == 0) ? 1 : -1;
	Ctx.nBallX = (int)pBall->dwX;
	Ctx.nBallY = (int)pBall->dwY;
	Ctx.nPusher = (g_Match.nPusher < 0) ? -1 : ((g_Match.nPusher == nTeam) ? 0 : 1);
	Ctx.nRemainSec = (dwElapsed >= g_Match.dwTimeLimitMs) ? 0 : (int)((g_Match.dwTimeLimitMs - dwElapsed) / 1000);
	Ctx.nDiff = g_Match.anScore[nTeam] - g_Match.anScore[1 - nTeam];
	Ctx.nStalemate = 0;
	if (g_Match.bStalemate) {
		/* 膠着中は、片方が押し手を引き（1）、もう片方が横へ逃がす（2）。一定の拍数ごとに入れ替える */
		DWORD dwBeat = SoccerConfigTune (SOCCERTUNE_JUDGE_MS);
		DWORD dwPhase = (dwBeat > 0) ? (dwNow - g_Match.dwStalemateStart) / dwBeat / SoccerConfigTune (SOCCERTUNE_YIELD_BEATS) : 0;
		int nYield = (g_Match.nStalemateBase + (int)(dwPhase & 1)) & 1;

		Ctx.nStalemate = (nTeam == nYield) ? 1 : 2;
	}
	Ctx.pField = &Field;
	SoccerTacticDecide (*pT, Ctx, aMove);

	for (i = 0; i < nCount; i ++) {
		PCHARINFO pChar = apPlayer[i];
		int nIndex = anIndex[i];
		BOOL bDue = StepDue (pChar);								/* 次の 1 歩の時刻か（前の 1 歩から stepMs） */

		if (bDue && (aMove[i].nAct >= 0) && (aMove[i].nAct < SACT_MAX)) {
			g_Match.anActCount[nTeam][aMove[i].nAct] ++;			/* 行動の回数は、1 歩の時刻ごとに 1 回（判断は細かく見るので、毎回は数えない） */
		}
		if (aMove[i].nAct != SACT_TAP) {
			g_Match.abTapDone[nTeam][nIndex] = false;
		}
		switch (aMove[i].nKind) {
		case SMOVE_TURN:
			TurnChar (pChar, aMove[i].nDir);						/* 向きを変えるだけなら時間はかからない（次の見回りですぐ歩く） */
			break;
		case SMOVE_STEP:
			if (bDue) {
				SoccerTryStep (pChar, aMove[i].nDir, TRUE);
			}
			break;
		case SMOVE_PUSH:
			if (bDue && CharPushByChar (pChar, pBall)) {
				g_Match.nPusher = nTeam;
				g_Match.dwPusherTime = dwNow;
				if (aMove[i].nAct == SACT_TAP) {
					g_Match.abTapDone[nTeam][nIndex] = true;
				}
			}
			break;
		}
	}
}

/* 膠着の見張りを最初からにする（ボールがこのマスにいる） */
static void ResetStalemate(int nX, int nY, DWORD dwNow)
{
	g_Match.nAnchorX = nX;
	g_Match.nAnchorY = nY;
	g_Match.dwAnchorTime = dwNow;
	g_Match.bStalemate = false;
}

/* 再開の準備：ボールを定位置へ戻し、整列を作り直して整列へ */
static void BeginLineup(PCHARINFO pBall, DWORD dwNow)
{
	int t, i;
	PCHARINFO pChar;

	MakeLineup ();
	/* ボールの定位置にいる選手は、先に整列の位置へ置く */
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			pChar = GetPlayer (t, i);
			if (pChar && ((int)pChar->dwX == Court ().nBallX) && ((int)pChar->dwY == Court ().nBallY)) {
				PlaceChar (pChar, g_Match.anLineX[t][i], g_Match.anLineY[t][i]);
			}
			g_Match.abTapDone[t][i] = false;
		}
	}
	SoccerResetBall (pBall, FALSE);
	g_Match.nPusher = -1;
	g_Match.nBallX = Court ().nBallX;
	g_Match.nBallY = Court ().nBallY;
	g_Match.dwBallMoveTime = dwNow;
	ResetStalemate (Court ().nBallX, Court ().nBallY, dwNow);
	SetState (SOCCERSTATE_LINEUP, dwNow);
}

/* ------------------------------------------------------------------------- */
/* ゴールのあとのボールの押し戻し											 */
/*   ゴールの瞬間から、失点した側の選手が歩いていって、ボールを押して中央の定位置まで運ぶ（サーバーはボールを動かさない）。*/
/*   ゴールの口（ゴールの列の「隠れる」マス）に入ったボールは、奥が壁なので、口の外側から押す立ち位置が無い。	 */
/*   そこで人間と同じ「跳ね返り」を使う：口のすぐ内側（床）に立って口のボールを押すと、壁に当たったボールは	 */
/*   押した人のマスまで跳ね返って床へ出る（押す処理 CharPushByChar の跳ね返り）。出たボールは選手と同じマスに	 */
/*   いるので、選手は口へ 1 歩入って（人間は「隠れる」マスを歩ける。押し戻しの間だけ選手も口へ入れる）、	 */
/*   ボールの後ろから押す。あとは、ボールの後ろへ回って・押して・1 歩進んで・押して、中央の定位置まで運ぶ。	 */
/*   ほかの選手は同時に整列の位置へ歩く（ボールは迂回）。													 */
/*   退避：ボールが押せない形（跳ね返りで出られない・立つマスへ行けない）のままか、押しても動かないまま		 */
/*   SOCCER_RETURN_STUCK_MS 経ったら、1 マスだけサーバーが転がす（回数 SoccerMatchGetReturnCount(2)）。		 */
/*   ballReturnSec を超えたら BeginLineup（ワープ）へ退避する。												 */
/*   試合が終わったあとも、ボールが中央になければ同じ手順（ProcReturn）で押し戻してから退場する（状態 ENDRETURN）。	 */
/*   押すのは失点した側（引き分けは一番ボールに近い選手のいる側）の 1 人で、ほかの選手はその場で待つ。着いたら退場（LEAVE）、	 */
/*   ballReturnSec を超えた・押す人がいない時だけ、従来どおりワープして退場へ進む（回数は種別 1）。	 */
/*   強制終了・リセット・安全装置の中断（人間がいない・時間切れ）は、すぐ片付けるのでここを通らず従来どおりワープする。	 */
/* ------------------------------------------------------------------------- */

/* ボールを押す向き（定位置の方。横を先に、そろったら縦。定位置にあれば -1） */
static int ReturnDir(PCHARINFO pBall)
{
	int nDX = Court ().nBallX - (int)pBall->dwX, nDY = Court ().nBallY - (int)pBall->dwY;

	if (nDX != 0) {
		return (nDX < 0) ? 2 : 3;
	}
	if (nDY != 0) {
		return (nDY < 0) ? 0 : 1;
	}
	return -1;
}

/* 押し戻しの選手が立てるマスか（コートの中で歩けて、イベントが無い。ゴールの口も含む） */
static BOOL ReturnCellOK(int x, int y)
{
	BOOL bRet;

	s_bMouthWalk = TRUE;
	bRet = SoccerInCourt (x, y) && SoccerCellTerrain (Court ().dwMapID, x, y) && !CheckEventBlock (Court ().dwMapID, (DWORD)x, (DWORD)y);
	s_bMouthWalk = FALSE;
	return bRet;
}

/* 押し戻す選手を決める（失点した側＝キックオフの側の選手でボールに一番近い人。その側に選手がいなければ相手側から） */
static BOOL ChooseReturnPusher(PCHARINFO pBall)
{
	int k, t, i, nBest = 0x7FFFFFFF;

	g_Match.nRetTeam = g_Match.nRetIdx = -1;
	for (k = 0; k < 2; k ++) {
		t = (k == 0) ? g_Match.nKickoff : 1 - g_Match.nKickoff;
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			PCHARINFO pChar = GetPlayer (t, i);
			int nDist;

			if ((pChar == NULL) || BoardIsWalker (t, i)) {
				continue;											/* 得点板へ歩いている選手は押し戻しに使わない */
			}
			nDist = abs ((int)pChar->dwX - (int)pBall->dwX) + abs ((int)pChar->dwY - (int)pBall->dwY);
			if (nDist < nBest) {
				nBest = nDist;
				g_Match.nRetTeam = t;
				g_Match.nRetIdx = i;
			}
		}
		if (g_Match.nRetTeam >= 0) {
			return TRUE;
		}
	}
	return FALSE;
}

/* ゴールのあと、ボールの押し戻しを始める（ボールはゴールの口に入ったまま。ゴールの瞬間に呼ぶ） */
static void BeginReturn(PCHARINFO pBall, DWORD dwNow)
{
	int t, i;

	MakeLineup ();
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			g_Match.abTapDone[t][i] = false;
		}
	}
	g_Match.nRetTeam = g_Match.nRetIdx = -1;
	g_Match.nRetBX = (int)pBall->dwX;
	g_Match.nRetBY = (int)pBall->dwY;
	g_Match.dwRetMoveTime = dwNow;
	SetState (SOCCERSTATE_RETURN, dwNow);
}

/* 押せない形の時の退避：ボールを 1 マスだけ（nDir の向きへ）サーバーが転がす */
static void ReturnRoll(PCHARINFO pBall, int nDir, DWORD dwNow)
{
	int nVX = anPosAddTblX[nDir], nVY = anPosAddTblY[nDir];

	if (((DWORD)(g_dwTime - pBall->dwLastDotMove) < 300) || !SoccerBallCellFree (pBall, (int)pBall->dwX + nVX, (int)pBall->dwY + nVY)) {
		return;
	}
	pBall->dwXBack = pBall->dwX;
	pBall->dwYBack = pBall->dwY;
	pBall->dwX += nVX;
	pBall->dwY += nVY;
	pBall->byDirection = (BYTE)nDir;
	pBall->byFlg |= CHARINFOFLG_MOVE;								/* 押された時と同じ（歩きの動きで届く） */
	pBall->dwLastDotMove = g_dwTime;
	g_Match.dwRetMoveTime = dwNow;
	g_anReturnCount[2] ++;
}

/* 試合が終わったあとの押し戻しが間に合わない・押す人がいない：従来どおりボールを中央へ置いて（ワープ）、退場へ */
static void EndReturnWarp(PCHARINFO pBall, DWORD dwNow)
{
	SoccerResetBall (pBall, FALSE);
	g_Match.nRetTeam = g_Match.nRetIdx = -1;
	SetState (SOCCERSTATE_LEAVE, dwNow);
}

/* 試合が終わったあと、退場の前にボールを押し戻すか（endReturnBall=1・ballReturnSec が 1 以上・強制的な終わりではない・ボールが中央になくて、選手がまだいる） */
static BOOL EndReturnWanted(PCHARINFO pBall)
{
	int t, i;

	if ((SoccerConfigTune (SOCCERTUNE_END_RETURN_BALL) == 0) || (SoccerConfigTune (SOCCERTUNE_BALL_RETURN_SEC) == 0) || g_Match.bEndForced) {
		return FALSE;
	}
	if (((int)pBall->dwX == Court ().nBallX) && ((int)pBall->dwY == Court ().nBallY)) {
		return FALSE;
	}
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			if (GetPlayer (t, i) != NULL) {
				return TRUE;
			}
		}
	}
	return FALSE;
}

/* 試合が終わったあとの押し戻しを始める。押すのは失点した側（勝ち負けがあれば負けた側。引き分けは一番ボールに近い選手のいる側）の 1 人 */
static void BeginEndReturn(PCHARINFO pBall, DWORD dwNow)
{
	int t, i, nBest = 0x7FFFFFFF;

	if (g_Match.nWinner >= 0) {
		g_Match.nKickoff = 1 - g_Match.nWinner;					/* ChooseReturnPusher は nKickoff の側から選ぶ（終わったあとは再開しないので、この値は他に使わない） */
	} else {
		for (t = 0; t < 2; t ++) {
			for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
				PCHARINFO pChar = GetPlayer (t, i);
				int nDist;

				if (pChar == NULL) {
					continue;
				}
				nDist = abs ((int)pChar->dwX - (int)pBall->dwX) + abs ((int)pChar->dwY - (int)pBall->dwY);
				if (nDist < nBest) {
					nBest = nDist;
					g_Match.nKickoff = t;
				}
			}
		}
	}
	g_Match.nRetTeam = g_Match.nRetIdx = -1;
	g_Match.nRetBX = (int)pBall->dwX;
	g_Match.nRetBY = (int)pBall->dwY;
	g_Match.dwRetMoveTime = dwNow;
	SetState (SOCCERSTATE_ENDRETURN, dwNow);
}

/* 押し戻しの 1 回の判断 */
static void ProcReturn(PCHARINFO pBall, DWORD dwNow)
{
	int nDir = ReturnDir (pBall), nVX, nVY, nSX, nSY, nIX, nIY, nTX, nTY;
	PCHARINFO pPusher;
	BOOL bEnd = (g_Match.nState == SOCCERSTATE_ENDRETURN);			/* 試合が終わったあとの押し戻し（着いたら退場へ。ほかの選手は動かさない） */

	if (nDir < 0) {
		if (bEnd) {
			g_anReturnCount[0] ++;
			g_Match.nRetTeam = g_Match.nRetIdx = -1;
			SetState (SOCCERSTATE_LEAVE, dwNow);					/* 中央に戻った：全員が退場する */
			return;
		}
		/* 定位置に着いた：続けて整列へ（ボールのまわりの見張りを最初からにする） */
		g_anReturnCount[0] ++;
		g_Match.nPusher = -1;
		g_Match.nBallX = (int)pBall->dwX;
		g_Match.nBallY = (int)pBall->dwY;
		g_Match.dwBallMoveTime = dwNow;
		ResetStalemate ((int)pBall->dwX, (int)pBall->dwY, dwNow);
		g_Match.nRetTeam = g_Match.nRetIdx = -1;
		SetState (SOCCERSTATE_LINEUP, dwNow);
		return;
	}
	if ((DWORD)(dwNow - g_Match.dwStateTime) >= SoccerConfigTune (SOCCERTUNE_BALL_RETURN_SEC) * 1000) {
		/* 間に合わない：今までどおり、ボールを定位置へ置く */
		g_anReturnCount[1] ++;
		if (bEnd) {
			EndReturnWarp (pBall, dwNow);
			return;
		}
		BeginLineup (pBall, dwNow);
		return;
	}
	if (((int)pBall->dwX != g_Match.nRetBX) || ((int)pBall->dwY != g_Match.nRetBY)) {
		g_Match.nRetBX = (int)pBall->dwX;
		g_Match.nRetBY = (int)pBall->dwY;
		g_Match.dwRetMoveTime = dwNow;
	}
	if ((g_Match.nRetTeam < 0) || (GetPlayer (g_Match.nRetTeam, g_Match.nRetIdx) == NULL)) {
		if (!ChooseReturnPusher (pBall)) {
			g_anReturnCount[1] ++;
			if (bEnd) {
				EndReturnWarp (pBall, dwNow);
				return;
			}
			BeginLineup (pBall, dwNow);
			return;
		}
	}
	pPusher = GetPlayer (g_Match.nRetTeam, g_Match.nRetIdx);
	/* 押す人が立つマス S（ボールの手前）。立てるなら、そこから押す。立てない（ゴールの口の奥の壁など）なら、
	   ボールの向こう側（定位置の側）のマス I に立って、ボールを壁へ押す（跳ね返って I へ出る） */
	nVX = anPosAddTblX[nDir];
	nVY = anPosAddTblY[nDir];
	nSX = (int)pBall->dwX - nVX;
	nSY = (int)pBall->dwY - nVY;
	nIX = (int)pBall->dwX + nVX;
	nIY = (int)pBall->dwY + nVY;
	if (ReturnCellOK (nSX, nSY)) {
		nTX = nSX;
		nTY = nSY;
	} else if (!SoccerBallCellFree (pBall, nSX, nSY) && ReturnCellOK (nIX, nIY)) {
		nTX = nIX;
		nTY = nIY;
		/* S はボールの入れない壁：I から S の方へ押すと、跳ね返って I へ出る */
	} else {
		ReturnRoll (pBall, nDir, dwNow);						/* 押せる立ち位置が無い：退避 */
		if (!bEnd) {
			WalkToLineup (FALSE, g_Match.nRetTeam, g_Match.nRetIdx);
		}
		return;
	}
	s_bMouthWalk = TRUE;
	if (((int)pPusher->dwX == nTX) && ((int)pPusher->dwY == nTY)) {
		if (StepDue (pPusher)) {
			CharPushByChar (pPusher, pBall);					/* 押す（押せなければ次の見回りでもう一度。ボールは 300ms あけないと押せない） */
		}
	} else {
		PathWalk (pPusher, g_Match.aPlan[g_Match.nRetTeam][g_Match.nRetIdx], nTX, nTY);
	}
	s_bMouthWalk = FALSE;
	/* 立つ場所へ行けない・押しても動かないまま続いたら退避 */
	if (((DWORD)(dwNow - g_Match.dwRetMoveTime) >= SOCCER_RETURN_STUCK_MS) || g_Match.aPlan[g_Match.nRetTeam][g_Match.nRetIdx].bGiveUp) {
		ReturnRoll (pBall, nDir, dwNow);
	}
	if (!bEnd) {
		WalkToLineup (FALSE, g_Match.nRetTeam, g_Match.nRetIdx);		/* ほかの選手は整列へ（試合が終わったあとは、押す人のほかは動かさない） */
	}
}

/* 試合を終える（勝ち負けを知らせて、終了の表示へ） */
static void BeginFinish(DWORD dwNow)
{
	char szTmp[256];

	if (g_Match.anScore[0] > g_Match.anScore[1]) {
		g_Match.nWinner = 0;
	} else if (g_Match.anScore[1] > g_Match.anScore[0]) {
		g_Match.nWinner = 1;
	} else {
		g_Match.nWinner = -1;
	}
	if (g_Match.nWinner >= 0) {
		snprintf (szTmp, sizeof (szTmp), "試合終了！ %s（%s）　%sの勝ち！", ScoreText ().c_str (), ElapsedText (dwNow).c_str (), g_Match.aTeam[g_Match.nWinner].strName.c_str ());
	} else {
		snprintf (szTmp, sizeof (szTmp), "試合終了！ %s（%s）　引き分け！", ScoreText ().c_str (), ElapsedText (dwNow).c_str ());
	}
	Say (szTmp);
	PlayersGreet ("greetEnd", dwNow);
	SetState (SOCCERSTATE_FINISH, dwNow);
}

/* 練習試合で人間が全員コートから出た：試合を続けず、終了の表示へ（勝敗は付けない。そのあと選手は退場して片付く） */
static void BeginPracticeLeave(DWORD dwNow)
{
	PCHARINFO pBall = FindBall ();

	g_nLastForcedEnd = SOCCER_FORCED_PRACTICE_LEAVE;
	g_Match.bEndForced = true;									/* 人間がいないので、ボールを押し戻さず従来どおり退場の始まりでワープする */
	if (g_Match.nState == SOCCERSTATE_ENDRETURN) {
		/* 試合の終わりの押し戻しの最中に人間がいなくなった：もう終わりを知らせてあるので、すぐボールを置いて退場へ */
		if (pBall) {
			SoccerResetBall (pBall, FALSE);
		}
		SetState (SOCCERSTATE_LEAVE, dwNow);
		return;
	}
	Say (SoccerConfigText ("practiceLeave").c_str ());
	g_Match.nWinner = -1;
	SetState (SOCCERSTATE_FINISH, dwNow);
}

/* 練習試合の見張り：登場からゴール後の整列まで、コートの床に人間が 1 人もいない状態が helperLeaveSec 秒続いたら終わらせる。
   人間が戻れば数え直す。終了の表示・退場の間は見ない（もう終わりに向かっている）。終わらせたら TRUE */
static BOOL WatchPracticeHumans(PMAPINFO pMap, DWORD dwNow)
{
	int nInCourt = 0;

	if (!g_Match.bPractice || (g_Match.nState == SOCCERSTATE_FINISH) || (g_Match.nState == SOCCERSTATE_LEAVE) || g_Match.bEndForced) {
		return FALSE;
	}
	CountHuman (pMap, &nInCourt);
	if (nInCourt > 0) {
		g_Match.bNoHuman = false;
		return FALSE;
	}
	if (!g_Match.bNoHuman) {
		g_Match.bNoHuman = true;
		g_Match.dwNoHumanTime = dwNow;
	}
	if ((DWORD)(dwNow - g_Match.dwNoHumanTime) < SoccerConfigTune (SOCCERTUNE_HELPER_LEAVE_SEC) * 1000) {
		return FALSE;
	}
	BeginPracticeLeave (dwNow);
	return TRUE;
}

/* 試合の時間が尽きたか */
static BOOL TimeIsUp(DWORD dwNow)
{
	return g_Match.dwPlayStart && (dwNow >= g_Match.dwPlayStart) && ((dwNow - g_Match.dwPlayStart) >= g_Match.dwTimeLimitMs);
}

/* 残り 5 分・1 分の案内 */
static void NoticeRemain(DWORD dwNow)
{
	char szTmp[256];
	DWORD dwElapsed = (dwNow >= g_Match.dwPlayStart) ? dwNow - g_Match.dwPlayStart : 0;
	DWORD dwRemain = (g_Match.dwTimeLimitMs > dwElapsed) ? g_Match.dwTimeLimitMs - dwElapsed : 0;

	/* 試合時間がその長さに満たない（5 分以下の試合など）時は、その案内は出さない */
	if (!g_Match.bNotice1 && (dwRemain <= (DWORD)SOCCER_NOTICE1_SEC * 1000)) {
		g_Match.bNotice1 = true;
		if (g_Match.bNoticeFive && (g_Match.dwTimeLimitMs > (DWORD)SOCCER_NOTICE1_SEC * 1000)) {
			snprintf (szTmp, sizeof (szTmp), "サッカー 残り5分です。 %s", ScoreText ().c_str ());
			Say (szTmp);
		}
	}
	if (!g_Match.bNotice2 && (dwRemain <= (DWORD)SOCCER_NOTICE2_SEC * 1000)) {
		g_Match.bNotice2 = true;
		if (g_Match.bNoticeOne && (g_Match.dwTimeLimitMs > (DWORD)SOCCER_NOTICE2_SEC * 1000)) {
			snprintf (szTmp, sizeof (szTmp), "サッカー 残り1分です。 %s", ScoreText ().c_str ());
			Say (szTmp);
		}
	}
}

/* 仕切り直し（次のキックオフは相手側）。ゴール無しで続けて仕切り直した回数が上限に届いたら、試合を強制終了する */
static void RestartPlay(PCHARINFO pBall, DWORD dwNow, const char *pszMessage)
{
	g_Match.nStall ++;
	g_Match.nRestartRun ++;
	if (g_Match.nRestartRun >= (int)SoccerConfigTune (SOCCERTUNE_RESTART_MAX)) {
		ForceEnd (SOCCER_FORCED_RESTARTS, "仕切り直しが続いたので、試合を打ち切ります。");
		return;
	}
	g_Match.nKickoff = 1 - g_Match.nKickoff;
	Say (pszMessage);
	BeginLineup (pBall, dwNow);
}

/* プレイを始める（最初の 1 回なら試合時間の数え始め。ボールを見張る基準を今の位置にして、プレイの状態へ。再開の時は試合時間はそのまま数え続ける） */
static void StartPlay(PCHARINFO pBall, DWORD dwNow)
{
	if (g_Match.dwPlayStart == 0) {
		g_Match.dwPlayStart = dwNow;
	}
	g_Match.nBallX = (int)pBall->dwX;
	g_Match.nBallY = (int)pBall->dwY;
	g_Match.dwBallMoveTime = dwNow;
	ResetStalemate (g_Match.nBallX, g_Match.nBallY, dwNow);
	SetState (SOCCERSTATE_PLAY, dwNow);
}

/* 笛を吹く選手：キックオフ側（先に動く側）の追い手（作戦の役割 chaser）の 1 人。いなければ受付（受付も無ければ NULL） */
static PCHARINFO WhistleBlower(void)
{
	const SOCCERTACTIC *pT = TeamTactic (g_Match.nKickoff);
	int i;

	if ((pT != NULL) && !pT->aRole.empty ()) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			const std::string &strRole = pT->aRole[((size_t)i < pT->aRole.size ()) ? (size_t)i : pT->aRole.size () - 1];

			if ((strRole == "chaser") && (GetPlayer (g_Match.nKickoff, i) != NULL)) {
				return GetPlayer (g_Match.nKickoff, i);
			}
		}
	}
	return GetReception ();
}

/* 笛：笛の吹き出しを出してから、whistleWaitMs 待って動き出す（0 なら待たずにすぐ動き出す。番号 0・絵が無い番号なら吹き出しは出ない） */
static void BeginWhistle(PCHARINFO pBall, DWORD dwNow)
{
	if (Emote (WhistleBlower (), SoccerConfigTextNum ("whistleBalloon"))) {
		g_Match.nWhistleCount ++;
	}
	if (SoccerConfigTune (SOCCERTUNE_WHISTLE_WAIT_MS) == 0) {
		StartPlay (pBall, dwNow);
		return;
	}
	SetState (SOCCERSTATE_WHISTLE, dwNow);
}

/* キックオフ（試合開始・ゴール後の再開どちらも）：まず「...」の吹き出しを出し、kickoffWaitMs 待ってから笛（BeginWhistle）。0 なら続けて笛。番号 0・絵が無い番号なら「...」は出ない */
static void BeginKickoff(PCHARINFO pBall, DWORD dwNow)
{
	if (Emote (WhistleBlower (), SoccerConfigTextNum ("kickoffBalloon"))) {
		g_Match.nDotsCount ++;
	}
	if (SoccerConfigTune (SOCCERTUNE_KICKOFF_WAIT_MS) == 0) {
		BeginWhistle (pBall, dwNow);
		return;
	}
	SetState (SOCCERSTATE_DOTS, dwNow);
}

/* プレイ中の 1 回の判断 */
static void ProcPlay(PCHARINFO pBall, DWORD dwNow)
{
	int nTeam, nFirst, nPlayer;
	char szTmp[256];

	/* ゴール？（左のゴールに入れば右のチームの得点） */
	if (SoccerIsGoalCell ((int)pBall->dwX, (int)pBall->dwY)) {
		nTeam = ((int)pBall->dwX == Court ().nX2) ? 0 : 1;
		g_Match.anScore[nTeam] ++;
		g_Match.nKickoff = 1 - nTeam;							/* 再開は失点した側から */
		g_Match.nRestartRun = 0;								/* ゴールが入ったので、連続の仕切り直しは数え直し */
		snprintf (szTmp, sizeof (szTmp), "ゴール！ %s（%s）　%s %d点目", ScoreText ().c_str (), ElapsedText (dwNow).c_str (), g_Match.aTeam[nTeam].strName.c_str (), g_Match.anScore[nTeam]);
		Say (szTmp);
		BoardOnScore (nTeam);									/* 得点板：選手が歩いて書き換える（scoreboardMode=0 や歩けない時は自動で） */
		/* 得点した側は喜び、失点した側は悲しむ吹き出し（番号は texts の cheerBalloon・sadBalloon。0=出さない） */
		for (nPlayer = 0; nPlayer < SOCCER_TEAM_MAX; nPlayer ++) {
			Emote (GetPlayer (nTeam, nPlayer), SoccerConfigTextNum ("cheerBalloon"));
			Emote (GetPlayer (1 - nTeam, nPlayer), SoccerConfigTextNum ("sadBalloon"));
		}
		SetState (SOCCERSTATE_GOAL, dwNow);
		return;
	}
	if (TimeIsUp (dwNow)) {
		BeginFinish (dwNow);
		return;
	}
	NoticeRemain (dwNow);

	/* ボールが動かないまま長く経ったら仕切り直す（壁にはさまった時など。次のキックオフは相手側へ） */
	if (((int)pBall->dwX != g_Match.nBallX) || ((int)pBall->dwY != g_Match.nBallY)) {
		g_Match.nBallX = (int)pBall->dwX;
		g_Match.nBallY = (int)pBall->dwY;
		g_Match.dwBallMoveTime = dwNow;
	} else if ((dwNow - g_Match.dwBallMoveTime) >= (DWORD)SOCCER_STALL_MS) {
		RestartPlay (pBall, dwNow, "ボールが動かないので仕切り直します。");
		return;
	}
	/* 押し合いで動いていても、狭い範囲から出ないまま長く経ったら「膠着」：片方が押し手を引き、もう片方が横へ逃がす。それでも続くなら仕切り直す */
	if (abs ((int)pBall->dwX - g_Match.nAnchorX) + abs ((int)pBall->dwY - g_Match.nAnchorY) > (int)SoccerConfigTune (SOCCERTUNE_STALEMATE_RANGE)) {
		ResetStalemate ((int)pBall->dwX, (int)pBall->dwY, dwNow);
	} else if (!g_Match.bStalemate) {
		if ((dwNow - g_Match.dwAnchorTime) >= SoccerConfigTune (SOCCERTUNE_STALEMATE_SEC) * 1000) {
			g_Match.bStalemate = true;
			g_Match.dwStalemateStart = dwNow;
			g_Match.nStalemateCount ++;
			/* 先に押し手を引くのは、点の多い側（同点なら回ごとに交代）。点の少ない側が押して逃がす */
			g_Match.nStalemateBase = (g_Match.anScore[0] > g_Match.anScore[1]) ? 0 : ((g_Match.anScore[1] > g_Match.anScore[0]) ? 1 : (g_Match.nStalemateCount & 1));
		}
	} else if ((dwNow - g_Match.dwStalemateStart) >= SoccerConfigTune (SOCCERTUNE_STALEMATE_RESTART_SEC) * 1000) {
		RestartPlay (pBall, dwNow, "ボールが動かないので仕切り直します。");
		return;
	}
	/* 「押している」は少し経つと忘れる */
	if ((g_Match.nPusher >= 0) && ((dwNow - g_Match.dwPusherTime) > (DWORD)SOCCER_PUSHER_HOLD_MS)) {
		g_Match.nPusher = -1;
	}
	/* 先に判断するチームは毎回入れ替える */
	nFirst = (int)(g_Match.dwJudgeCount & 1);
	JudgeTeam (nFirst, pBall, dwNow);
	JudgeTeam (1 - nFirst, pBall, dwNow);
}

/* ========================================================================= */
/* 周期処理																	 */
/* ========================================================================= */

void SoccerMatchProc(void)
{
	PMAPINFO pMap;
	PCHARINFO pBall;
	DWORD dwNow;
	int t, i, nLeft;

	if (g_Match.nState == SOCCERSTATE_IDLE) {
		return;
	}
	dwNow = timeGetTime ();
	pMap = GetCourtMap ();
	/* マップに人が誰もいなくなったら、すぐ片付ける。選手が消された時・ボールが無くなった時も */
	pBall = FindBall ();
	if ((pMap == NULL) || (CountHuman (pMap) == 0) || (pBall == NULL)) {
		Cleanup ();
		return;
	}
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			if ((g_Match.adwTblID[t][i] != (DWORD)-1) && (GetPlayer (t, i) == NULL) && (g_Match.nState != SOCCERSTATE_LEAVE)) {
				Cleanup ();
				return;
			}
		}
	}
	/* 試合全体の時間の上限（試合時間＋余裕）を超えたら、どこで止まっていても強制終了して片付ける（終了の表示・退場の途中は、それぞれの待ち時間で終わる） */
	if ((g_Match.nState != SOCCERSTATE_FINISH) && (g_Match.nState != SOCCERSTATE_LEAVE) &&
		((DWORD)(dwNow - g_Match.dwMatchStart) >= g_Match.dwTimeLimitMs + SoccerConfigTune (SOCCERTUNE_MATCH_EXTRA_SEC) * 1000)) {
		ForceEnd (SOCCER_FORCED_TOTALTIME, "試合が長引いたので、打ち切ります。");
		return;
	}
	if (WatchPracticeHumans (pMap, dwNow)) {
		return;
	}
	ProcGreet (dwNow);												/* ずらしたあいさつ（判断の間隔を待たず、時刻が来たら） */
	BoardPush (dwNow);												/* 得点板を押す（scoreboardPushMs ごと。判断の間隔を待たない） */
	if ((DWORD)(dwNow - g_Match.dwLastJudge) < SOCCER_POLL_MS) {
		return;													/* 細かく見る（歩く速さは選手ごとの stepMs で決まる。判断の間隔を待たせない） */
	}
	g_Match.dwLastJudge = dwNow;
	g_Match.dwJudgeCount ++;

	switch (g_Match.nState) {
	case SOCCERSTATE_ENTER:
		WalkToLineup (FALSE);
		if (AllLinedUp () || ((dwNow - g_Match.dwStateTime) >= (DWORD)SOCCER_ENTER_TIMEOUT_MS)) {
			WalkToLineup (TRUE);
			FaceForward ();
			{
				char szTmp[256], szTime[32];
				DWORD dwSec = g_Match.dwTimeLimitMs / 1000;

				if ((dwSec % 60) == 0) {
					snprintf (szTime, sizeof (szTime), "%u分", (unsigned)(dwSec / 60));
				} else {
					snprintf (szTime, sizeof (szTime), "%u秒", (unsigned)dwSec);
				}
				snprintf (szTmp, sizeof (szTmp), "サッカーの試合を始めます！ %s 対 %s（%d点先取・%s）", g_Match.aTeam[0].strName.c_str (), g_Match.aTeam[1].strName.c_str (), g_Match.nWinScore, szTime);
				Say (szTmp);
			}
			/* 受付がコイントスの結果を言い、選手があいさつする（文は設定の texts。受付からでなければ受付の発言は出ない） */
			{
				std::map<std::string, std::string> mapVar;

				mapVar["coin"] = SoccerConfigText (g_Match.nCoin ? "coinTails" : "coinHeads");
				mapVar["first"] = g_Match.aTeam[g_Match.nKickoff].strName;
				Speak (GetReception (), SoccerConfigTextF ("coinToss", mapVar));
				PlayersGreet ("greetPlayer", dwNow);
			}
			SetState (SOCCERSTATE_GREET, dwNow);
		}
		break;

	case SOCCERSTATE_GREET:
		if ((dwNow - g_Match.dwStateTime) >= (DWORD)SOCCER_GREET_MS) {
			g_Match.nPusher = -1;								/* 試合時間は、最初に動き出す時（StartPlay）から数える（「...」・笛の待ちは入らない） */
			BeginKickoff (pBall, dwNow);						/* 「...」→笛→動き出し */
		}
		break;

	case SOCCERSTATE_PLAY:
		ProcPlay (pBall, dwNow);
		break;

	case SOCCERSTATE_GOAL:
		if ((g_Match.anScore[0] >= g_Match.nWinScore) || (g_Match.anScore[1] >= g_Match.nWinScore) || TimeIsUp (dwNow)) {
			/* 試合が終わるゴール：ボールは動かさず、喜び・悲しみの間を置いて終了の表示へ */
			if ((dwNow - g_Match.dwStateTime) >= (DWORD)SOCCER_GOAL_MS) {
				BeginFinish (dwNow);
			}
		} else if (SoccerConfigTune (SOCCERTUNE_BALL_RETURN_SEC) > 0) {
			BeginReturn (pBall, dwNow);							/* ゴールの瞬間から、失点した側の選手がボールを押して中央へ戻す（喜び・悲しみの吹き出しはそのまま出ている） */
		} else if ((dwNow - g_Match.dwStateTime) >= (DWORD)SOCCER_GOAL_MS) {
			BeginLineup (pBall, dwNow);							/* ballReturnSec=0：押し戻さず、少し置いてからボールを中央へ置く */
		}
		break;

	case SOCCERSTATE_RETURN:
		BoardWalk (dwNow);										/* 得点板へ歩く選手（ボールの押し戻しと並行） */
		ProcReturn (pBall, dwNow);
		break;

	case SOCCERSTATE_ENDRETURN:
		ProcReturn (pBall, dwNow);								/* 試合が終わったあとの押し戻し（着いたら退場へ。上限は ballReturnSec。試合全体の時間の上限と安全装置は上で見ている） */
		break;

	case SOCCERSTATE_LINEUP:
		BoardWalk (dwNow);
		WalkToLineup (FALSE);
		/* 得点板の書き換えが終わるまで再開しない（終わってから、選手が整列へ戻る時間 lineupSec を数える） */
		if (!BoardBusy () && (AllLinedUp () || ((DWORD)(dwNow - ((g_Match.dwBoardDone > g_Match.dwStateTime) ? g_Match.dwBoardDone : g_Match.dwStateTime)) >= (DWORD)SOCCER_LINEUP_TIMEOUT_MS))) {
			WalkToLineup (TRUE);
			FaceForward ();
			SetState (SOCCERSTATE_READY, dwNow);
		}
		break;

	case SOCCERSTATE_READY:
		BoardWalk (dwNow);										/* 通常は LINEUP で済んでいる（安全策） */
		if (!BoardBusy () && ((dwNow - g_Match.dwStateTime) >= (DWORD)SOCCER_READY_MS)) {
			BeginKickoff (pBall, dwNow);						/* 「...」→笛→動き出し */
		}
		break;

	case SOCCERSTATE_DOTS:
		/* 「...」のあと、kickoffWaitMs 待ってから笛。待ちの間は選手もボールも動かさない（安全装置・時間切れは上で見ている） */
		if ((DWORD)(dwNow - g_Match.dwStateTime) >= SoccerConfigTune (SOCCERTUNE_KICKOFF_WAIT_MS)) {
			BeginWhistle (pBall, dwNow);
		}
		break;

	case SOCCERSTATE_WHISTLE:
		/* 笛のあと、whistleWaitMs 待ってから動き出す。待ちの間は選手もボールも動かさない（安全装置・時間切れは上で見ている） */
		if ((DWORD)(dwNow - g_Match.dwStateTime) >= SoccerConfigTune (SOCCERTUNE_WHISTLE_WAIT_MS)) {
			StartPlay (pBall, dwNow);
		}
		break;

	case SOCCERSTATE_FINISH:
		if ((dwNow - g_Match.dwStateTime) >= (DWORD)SOCCER_FINISH_MS) {
			if (EndReturnWanted (pBall)) {
				BeginEndReturn (pBall, dwNow);					/* ボールが中央になければ、選手が押して戻してから退場（動かさない） */
			} else {
				SoccerResetBall (pBall, FALSE);					/* 押し戻さない設定・強制的な終わり：従来どおり退場の始まりでワープ */
				SetState (SOCCERSTATE_LEAVE, dwNow);
			}
		}
		break;

	case SOCCERSTATE_LEAVE:
		/* 登場場所まで歩いて戻り、着いたら消える。時間がかかりすぎたら残りはその場で消す */
		nLeft = 0;
		for (t = 0; t < 2; t ++) {
			for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
				PCHARINFO pChar = GetPlayer (t, i);
				int x, y;

				if (pChar == NULL) {
					continue;
				}
				SpawnCell (t, i, x, y);
				if (((int)pChar->dwX == x) && ((int)pChar->dwY == y)) {
					RemovePlayer (t, i);
					continue;
				}
				if ((dwNow - g_Match.dwStateTime) >= (DWORD)SOCCER_LEAVE_TIMEOUT_MS) {
					RemovePlayer (t, i);
					continue;
				}
				LeaveStep (pChar, g_Match.aPlan[t][i], x, y);
				nLeft ++;
			}
		}
		if (nLeft == 0) {
			Cleanup ();
		}
		break;
	}
}

/* ========================================================================= */
/* 受付																		 */
/* ========================================================================= */

BOOL SoccerIsReceptionNpc(PCHARINFO pNpc)
{
	return pNpc && (pNpc->byNpcType != NPCTYPE_INIT) && pNpc->pszNpcSpeech &&
		(pNpc->pszNpcSpeech[0] == '@') && (pNpc->pszNpcSpeech[1] == 's');
}

/* 台詞 "@s" の後ろの "<左>,<右>"（数字 2 つ）を読む。無ければ FALSE（番号は -1） */
BOOL SoccerReceptionParse(const char *pszSpeech, int *pnTeam0, int *pnTeam1)
{
	const char *p;
	int n0 = 0, n1 = 0, nDigit0 = 0, nDigit1 = 0;

	*pnTeam0 = *pnTeam1 = -1;
	if ((pszSpeech == NULL) || (pszSpeech[0] != '@') || (pszSpeech[1] != 's')) {
		return FALSE;
	}
	p = pszSpeech + 2;
	for (; (*p >= '0') && (*p <= '9') && (nDigit0 < 3); p ++, nDigit0 ++) {
		n0 = n0 * 10 + (*p - '0');
	}
	if ((nDigit0 == 0) || (*p != ',')) {
		return FALSE;
	}
	p ++;
	for (; (*p >= '0') && (*p <= '9') && (nDigit1 < 3); p ++, nDigit1 ++) {
		n1 = n1 * 10 + (*p - '0');
	}
	if (nDigit1 == 0) {
		return FALSE;
	}
	*pnTeam0 = n0;
	*pnTeam1 = n1;
	return TRUE;
}

/* 受付に話した人がリセットできるか：試合中で、コートの床に人間が誰もいなくて、試合が一定時間（resetAfterSec）以上続いている */
BOOL SoccerMatchCanReset(void)
{
	int nInCourt = 0;
	DWORD dwNow = timeGetTime ();

	if ((g_Match.nState == SOCCERSTATE_IDLE) || (GetCourtMap () == NULL)) {
		return FALSE;
	}
	CountHuman (GetCourtMap (), &nInCourt);
	return (nInCourt == 0) && ((DWORD)(dwNow - g_Match.dwMatchStart) >= SoccerConfigTune (SOCCERTUNE_RESET_AFTER_SEC) * 1000);
}

/* 設定のチーム（2 件以上あればそれ。無ければ既定の 2 チーム） */
static std::vector<SoccerTeam> ConfiguredTeams(void)
{
	std::vector<SoccerTeam> aTeam;
	int i, nCount = SoccerConfigGetTeamCount ();

	if (nCount >= 2) {
		for (i = 0; i < nCount; i ++) {
			aTeam.push_back (SoccerConfigGetTeam (i));
		}
	} else {
		aTeam.push_back (SoccerTeamDefault (0));
		aTeam.push_back (SoccerTeamDefault (1));
	}
	return aTeam;
}

/* 受付の台詞 "@s<左>,<右>"（無い・範囲外・同じ番号なら最初の 2 件）から、試合のチームを選ぶ。
   strLead（チーム名）があれば、そのチームを左（チーム 0）にする（設定に無い名前なら無視）。左にしたチームが組み合わせに無ければ、元の左が右へ回る */
static void ChooseTeams(PCHARINFO pNpc, const std::string &strLead, SoccerTeam &Team0, SoccerTeam &Team1)
{
	std::vector<SoccerTeam> aTeam = ConfiguredTeams ();
	int nCount = (int)aTeam.size ();
	int nTeam0 = -1, nTeam1 = -1, i;

	SoccerReceptionParse (pNpc->pszNpcSpeech, &nTeam0, &nTeam1);
	if ((nTeam0 < 0) || (nTeam1 < 0) || (nTeam0 >= nCount) || (nTeam1 >= nCount) || (nTeam0 == nTeam1)) {
		nTeam0 = 0;
		nTeam1 = 1;
	}
	if (!strLead.empty ()) {
		for (i = 0; i < nCount; i ++) {
			if ((aTeam[i].strName == strLead) && (i != nTeam0)) {
				nTeam1 = nTeam0;
				nTeam0 = i;
				break;
			}
		}
	}
	Team0 = aTeam[nTeam0];
	Team1 = aTeam[nTeam1];
}

/* 受付 NPC から試合を始める（SOCCER_START_*）。コイントスなどの発言をこの受付から出す */
static int StartByReception(PCHARINFO pNpc, const std::string &strLead)
{
	SoccerTeam Team0, Team1;
	int nRet;

	ChooseTeams (pNpc, strLead, Team0, Team1);
	g_dwStartReception = pNpc->dwTblID;
	nRet = SoccerMatchStartPractice (Team0, Team1);					/* コートに人間がいれば練習試合・いなければ NPC 対 NPC */
	g_dwStartReception = (DWORD)-1;
	return nRet;
}

/* 文の {名前} の材料（受付の説明・返事で使う） */
static std::map<std::string, std::string> TextVars(void)
{
	std::map<std::string, std::string> mapVar;
	std::vector<SoccerTeam> aTeam = ConfiguredTeams ();
	std::string strTeams, strTactics;
	size_t i;
	char szNum[16];

	for (i = 0; i < aTeam.size (); i ++) {
		strTeams += std::string (i ? "・" : "") + aTeam[i].strName;
	}
	for (i = 0; i < (size_t)SoccerTacticCount (); i ++) {
		strTactics += std::string (i ? "・" : "") + SoccerTacticAt ((int)i)->strName;
	}
	snprintf (szNum, sizeof (szNum), "%u", (unsigned)SoccerConfigTune (SOCCERTUNE_HEAR_RANGE));
	mapVar["teams"] = strTeams;
	mapVar["tactics"] = strTactics;
	mapVar["range"] = szNum;
	mapVar["cmdTactic"] = SoccerConfigText ("cmdTactic");
	mapVar["cmdSheet"] = SoccerConfigText ("cmdSheet");
	mapVar["cmdRegister"] = SoccerConfigText ("cmdRegister");
	mapVar["cmdStart"] = SoccerConfigText ("cmdStart");
	mapVar["cmdEnd"] = SoccerConfigText ("cmdEnd");
	mapVar["cmdReset"] = SoccerConfigText ("cmdReset");
	mapVar["helperMark"] = SoccerConfigText ("helperMark");
	return mapVar;
}

/* 練習試合を始めた時の返事（texts.replyPractice。人数・埋めの説明を差し込む） */
static std::string PracticeReply(void)
{
	std::map<std::string, std::string> mapVar = TextVars (), mapNote = TextVars ();
	int t, i, anNpc[2] = {0, 0};
	bool bShort = false;
	char szNum[16];

	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			if (GetPlayer (t, i)) {
				anNpc[t] ++;
			}
		}
		if ((g_Match.anHuman[t] > 0) && (g_Match.anHuman[t] < SOCCER_TEAM_MAX)) {
			bShort = true;													/* 人間がいて 3 人に満たない側がある */
		}
	}
	mapVar["left"] = g_Match.aTeam[0].strName;
	mapVar["right"] = g_Match.aTeam[1].strName;
	snprintf (szNum, sizeof (szNum), "%d", g_Match.anHuman[0]);		mapVar["leftHumans"] = szNum;
	snprintf (szNum, sizeof (szNum), "%d", g_Match.anHuman[1]);		mapVar["rightHumans"] = szNum;
	snprintf (szNum, sizeof (szNum), "%d", anNpc[0]);				mapVar["leftNpc"] = szNum;
	snprintf (szNum, sizeof (szNum), "%d", anNpc[1]);				mapVar["rightNpc"] = szNum;
	mapVar["helperNote"] = bShort ? SoccerConfigTextF (SoccerConfigTune (SOCCERTUNE_HELPER_MODE) ? "replyHelperOn" : "replyHelperOff", mapNote) : std::string ();
	return SoccerConfigTextF ("replyPractice", mapVar);
}

void SoccerReceptionTalk(PCHARINFO pChar, PCHARINFO pNpc)
{
	std::string strText;
	std::string strMsg, strExplain;
	int nInCourt = 0;

	if ((pChar == NULL) || (pNpc == NULL) || (pChar->byNpcType != NPCTYPE_INIT)) {
		return;
	}
	switch (StartByReception (pNpc, std::string ())) {
	case SOCCER_START_OK:
		strText = g_Match.bPractice ? PracticeReply () : std::string ("サッカーの試合を始めます。コートから離れて見ていてください。");
		break;
	case SOCCER_START_TOOMANY:
		strText = SoccerConfigText ("replyTooMany");
		break;
	case SOCCER_START_BUSY:
		/* 試合が長く続いていて、コートに人間が誰もいなければ、リセット（強制終了して片付け）を受け付ける */
		if (SoccerMatchCanReset ()) {
			ForceEnd (SOCCER_FORCED_RESET, NULL);
			strText = "試合を片付けました。もう一度話しかけると、新しい試合を始められます。";
		} else if (CountHuman (GetCourtMap (), &nInCourt) > 0 && nInCourt > 0) {
			strText = "いまは試合中です。コートに人がいなくなって、しばらくすると片付けられます。";
		} else {
			strText = "いまは試合中です。終わるまで待ってください。";
		}
		break;
	case SOCCER_START_HUMAN_IN_COURT:
		strText = "コートに人がいるので始められません。コートから出てください。";
		break;
	case SOCCER_START_NOSPACE:
		strText = "選手の入り口がふさがっているので始められません。";
		break;
	default:
		strText = "いまは試合を始められません。";
		break;
	}
	/* 先にコマンドの出し方の説明（設定の texts.talkExplain）、そのあと従来の結果の台詞 */
	strExplain = SoccerConfigTextF ("talkExplain", TextVars ());
	while ((strExplain.size () >= 2) && (strExplain[strExplain.size () - 2] == '@') &&
		   ((strExplain[strExplain.size () - 1] == '0') || (strExplain[strExplain.size () - 1] == '2'))) {
		strExplain.resize (strExplain.size () - 2);							/* 末尾の入力待ちの印は、続きがあるので外す */
	}
	strMsg = strExplain.empty () ? std::string () : strExplain + "@n";
	strMsg += strText + "@2";
	g_strLastTalk = strMsg;
	SendCmdTALKMSG (pChar->pID, pNpc->dwTblID, strMsg.c_str ());
}

/* ========================================================================= */
/* 受付の聞き取り（近くでの発言からコマンドを読んで実行し、受付が返事を発言する）*/
/* ========================================================================= */

/* 前後の空白・末尾の句読点（。！!.）を落とす */
static std::string TrimSpeech(const char *pszSpeech)
{
	std::string str = pszSpeech ? pszSpeech : "";
	static const char *const apszEdge[] = { " ", "\t", "\xE3\x80\x80", "\xE3\x80\x82", "\xEF\xBC\x81", "!", ".", NULL };
	bool bCut = true;
	int k;

	while (bCut) {
		bCut = false;
		for (k = 0; apszEdge[k]; k ++) {
			size_t n = strlen (apszEdge[k]);

			while ((str.size () >= n) && (str.compare (str.size () - n, n, apszEdge[k]) == 0)) {
				str.resize (str.size () - n);
				bCut = true;
			}
			while ((str.size () >= n) && (str.compare (0, n, apszEdge[k]) == 0) && (k < 3)) {
				str.erase (0, n);									/* 先頭は空白だけ落とす（句読点は落とさない） */
				bCut = true;
			}
		}
	}
	return str;
}

int SoccerReceptionParseCommand(const char *pszSpeech, const std::vector<std::string> &aTeam, SoccerCommand &Cmd)
{
	std::string str = TrimSpeech (pszSpeech);
	std::string strTactic = SoccerConfigText ("cmdTactic"), strStart = SoccerConfigText ("cmdStart"), strSheet = SoccerConfigText ("cmdSheet"), strRegister = SoccerConfigText ("cmdRegister");
	std::string strEnd = SoccerConfigText ("cmdEnd"), strReset = SoccerConfigText ("cmdReset");
	std::vector<size_t> aOrder;
	size_t i, j;

	Cmd = SoccerCommand ();
	if (str.empty ()) {
		return SOCCERCMD_NONE;
	}
	if ((str == strEnd) || (str == strReset)) {
		Cmd.nKind = SOCCERCMD_END;
		return Cmd.nKind;
	}
	if (str == strStart) {
		Cmd.nKind = SOCCERCMD_START;
		return Cmd.nKind;
	}
	if (str == strRegister) {
		Cmd.nKind = SOCCERCMD_REGISTER;							/* チーム名なしの語だけ。「<チーム名>指示書<名前>」とは重ならない */
		return Cmd.nKind;
	}
	/* チーム名の長いものから順に（短い名前が長い名前の前半でも取り違えない） */
	for (i = 0; i < aTeam.size (); i ++) {
		aOrder.push_back (i);
	}
	for (i = 0; i < aOrder.size (); i ++) {
		for (j = i + 1; j < aOrder.size (); j ++) {
			if (aTeam[aOrder[j]].size () > aTeam[aOrder[i]].size ()) {
				std::swap (aOrder[i], aOrder[j]);
			}
		}
	}
	for (i = 0; i < aOrder.size (); i ++) {
		const std::string &strName = aTeam[aOrder[i]];
		std::string strRest;

		if (strName.empty () || (str.compare (0, strName.size (), strName) != 0)) {
			continue;
		}
		strRest = str.substr (strName.size ());
		if (strRest == strStart) {
			Cmd.nKind = SOCCERCMD_START;
			Cmd.strTeam = strName;
			return Cmd.nKind;
		}
		/* 指示書：語の後ろが名前（作戦の語の前半が指示書の語と重なる設定でも、長い方の語を先に見る） */
		if ((strRest.size () > strSheet.size ()) && (strRest.compare (0, strSheet.size (), strSheet) == 0) &&
			!((strRest.size () > strTactic.size ()) && (strRest.compare (0, strTactic.size (), strTactic) == 0) && (strTactic.size () > strSheet.size ()))) {
			Cmd.nKind = SOCCERCMD_SHEET;
			Cmd.strTeam = strName;
			Cmd.strTactic = strRest.substr (strSheet.size ());
			while (!Cmd.strTactic.empty () && (Cmd.strTactic[0] == ' ')) {
				Cmd.strTactic.erase (0, 1);
			}
			if (Cmd.strTactic.empty ()) {
				Cmd = SoccerCommand ();									/* 名前が空白だけ */
				continue;
			}
			return Cmd.nKind;
		}
		if ((strRest.size () > strTactic.size ()) && (strRest.compare (0, strTactic.size (), strTactic) == 0)) {
			const SOCCERTACTIC *pT;

			Cmd.nKind = SOCCERCMD_TACTIC;
			Cmd.strTeam = strName;
			Cmd.strTactic = strRest.substr (strTactic.size ());
			while (!Cmd.strTactic.empty () && (Cmd.strTactic[0] == ' ')) {
				Cmd.strTactic.erase (0, 1);
			}
			pT = SoccerTacticFindByName (Cmd.strTactic.c_str ());
			Cmd.nTacticID = pT ? pT->nID : -1;
			return Cmd.nKind;
		}
	}
	return SOCCERCMD_NONE;
}

/* 話した人の近く（hearRange マス以内）の受付 NPC のうち、一番近いもの */
static PCHARINFO FindHearingReception(PCHARINFO pChar)
{
	PCHARINFO pBest = NULL;
	int i, nRange = (int)SoccerConfigTune (SOCCERTUNE_HEAR_RANGE), nBest = 0x7FFFFFFF;

	for (i = 0; i < g_aCharInfo.GetSize (); i ++) {
		PCHARINFO pNpc = g_aCharInfo[i];
		int nDist;

		if (!SoccerIsReceptionNpc (pNpc) || (pNpc->dwMapID != pChar->dwMapID) || !IsSameSpace (pChar, pNpc)) {
			continue;
		}
		int nDX = abs ((int)pNpc->dwX - (int)pChar->dwX), nDY = abs ((int)pNpc->dwY - (int)pChar->dwY);

		nDist = (nDX > nDY) ? nDX : nDY;
		if ((nDist <= nRange) && (nDist < nBest)) {
			nBest = nDist;
			pBest = pNpc;
		}
	}
	return pBest;
}

static int s_nSheetOpenCount = 0;								/* 指示書の登録ページを開かせた回数（テスト用） */
static DWORD s_dwSheetOpenLast = 0;								/* 最後に開かせた相手のプレイヤー ID（テスト用） */
int SoccerSheetOpenCount(DWORD *pdwLastID)
{
	if (pdwLastID) {
		*pdwLastID = s_dwSheetOpenLast;
	}
	return s_nSheetOpenCount;
}

BOOL SoccerReceptionHear(PCHARINFO pChar, const char *pszSpeech)
{
	PCHARINFO pNpc;
	std::vector<std::string> aName;
	std::vector<SoccerTeam> aTeam;
	SoccerCommand Cmd;
	std::map<std::string, std::string> mapVar;
	std::string strReply;
	size_t i;
	int t;

	if ((pChar == NULL) || (pChar->byNpcType != NPCTYPE_INIT) || (pszSpeech == NULL) || (pszSpeech[0] == '\0') || (pszSpeech[0] == '@')) {
		return FALSE;
	}
	if ((pNpc = FindHearingReception (pChar)) == NULL) {
		return FALSE;
	}
	/* 指示の対象にできるチーム名：設定のチームと、今の試合のチーム */
	aTeam = ConfiguredTeams ();
	for (i = 0; i < aTeam.size (); i ++) {
		aName.push_back (aTeam[i].strName);
	}
	if (g_Match.nState != SOCCERSTATE_IDLE) {
		aName.push_back (g_Match.aTeam[0].strName);
		aName.push_back (g_Match.aTeam[1].strName);
	}
	if (SoccerReceptionParseCommand (pszSpeech, aName, Cmd) == SOCCERCMD_NONE) {
		return FALSE;
	}
	mapVar = TextVars ();
	mapVar["team"] = Cmd.strTeam;
	mapVar["tactic"] = Cmd.strTactic;
	switch (Cmd.nKind) {
	case SOCCERCMD_TACTIC:
		if (g_Match.nState == SOCCERSTATE_IDLE) {
			strReply = SoccerConfigTextF ("replyIdle", mapVar);
			break;
		}
		/* 試合のチームのうち、名前が合う方（同じ名前なら先のチーム）。試合のチームでなければ、聞こえなかったことにする */
		for (t = 0; t < 2; t ++) {
			if (g_Match.aTeam[t].strName == Cmd.strTeam) {
				break;
			}
		}
		if (t >= 2) {
			return FALSE;
		}
		if (Cmd.nTacticID < 0) {
			strReply = SoccerConfigTextF ("replyTacticNone", mapVar);
			break;
		}
		g_Match.aTeam[t].nTacticID = Cmd.nTacticID;					/* 選手は判断のたびに引くので、次の判断から変わる */
		g_Match.abSheet[t] = false;									/* 指示書を使っていたなら、基本の作戦へ戻る */
		strReply = SoccerConfigTextF ("replyTactic", mapVar);
		break;
	case SOCCERCMD_SHEET:
		if (g_Match.nState == SOCCERSTATE_IDLE) {
			strReply = SoccerConfigTextF ("replyIdle", mapVar);
			break;
		}
		for (t = 0; t < 2; t ++) {
			if (g_Match.aTeam[t].strName == Cmd.strTeam) {
				break;
			}
		}
		if (t >= 2) {
			return FALSE;
		}
		{
			/* 引く順：話した人本人の指示書（公開・非公開どちらも）→ 基本の作戦（名前）→ 公開された他人の指示書 */
			const SoccerSheet *pSheet = SoccerSheetFindMine (Cmd.strTactic.c_str (), pChar->szAcc);
			const SOCCERTACTIC *pBase = pSheet ? NULL : SoccerTacticFindByName (Cmd.strTactic.c_str ());

			if (pSheet == NULL && pBase == NULL) {
				pSheet = SoccerSheetFindPublic (Cmd.strTactic.c_str (), pChar->szAcc);
			}
			if (pSheet) {
				g_Match.aSheet[t] = pSheet->Tactic;						/* 写しを持つ（次の判断から変わる） */
				g_Match.astrSheetName[t] = pSheet->strName;
				g_Match.abSheet[t] = true;
				strReply = SoccerConfigTextF ("replySheet", mapVar);
			} else if (pBase) {
				g_Match.aTeam[t].nTacticID = pBase->nID;
				g_Match.abSheet[t] = false;
				g_Match.astrSheetName[t].clear ();
				strReply = SoccerConfigTextF ("replySheet", mapVar);
			} else if (SoccerSheetIsOthersPrivate (Cmd.strTactic.c_str (), pChar->szAcc)) {
				strReply = SoccerConfigTextF ("replySheetPrivate", mapVar);
			} else {
				strReply = SoccerConfigTextF ("replySheetNone", mapVar);
			}
		}
		break;
	case SOCCERCMD_REGISTER:
		/* 話した人のクライアントに、指示書の登録ページ（ゲーム内のポップアップ）を開かせる。開くのはブラウザ版だけ（ほかは無視する）。試合の状態は見ない */
		SendCmdWEBACCOUNT (pChar->pID, WEBACC_OPENSHEET);
		s_nSheetOpenCount ++;
		s_dwSheetOpenLast = pChar->pID;
		strReply = SoccerConfigTextF ("replyRegister", mapVar);
		break;
	case SOCCERCMD_START:
		/* 試合中は作戦の切り替えだけ（開始は受け付けない） */
		if (g_Match.nState != SOCCERSTATE_IDLE) {
			strReply = SoccerConfigTextF ("replyBusy", mapVar);
			break;
		}
		{
			int nStart = StartByReception (pNpc, Cmd.strTeam);

			if ((nStart == SOCCER_START_OK) && g_Match.bPractice) {
				strReply = PracticeReply ();
			} else if (nStart == SOCCER_START_TOOMANY) {
				strReply = SoccerConfigTextF ("replyTooMany", mapVar);
			} else {
				strReply = SoccerConfigTextF ((nStart == SOCCER_START_OK) ? "replyStart" : "replyStartFail", mapVar);
			}
		}
		break;
	case SOCCERCMD_END:
		if (g_Match.nState == SOCCERSTATE_IDLE) {
			strReply = SoccerConfigTextF ("replyIdle", mapVar);
		} else if (SoccerMatchCanReset ()) {
			ForceEnd (SOCCER_FORCED_RESET, NULL);					/* 受付に話しかけてのリセットと同じ条件（コートに人がいない・一定時間続いている） */
			strReply = SoccerConfigTextF ("replyEnd", mapVar);
		} else {
			strReply = SoccerConfigTextF ("replyEndNg", mapVar);
		}
		break;
	}
	Speak (pNpc, strReply);
	return TRUE;
}

/* ========================================================================= */
/* テスト用																	 */
/* ========================================================================= */

int SoccerMatchGetWinScore(void)
{
	int nWin;
	DWORD dwTime;
	BOOL bFive, bOne;

	if (g_Match.nState != SOCCERSTATE_IDLE) {
		return g_Match.nWinScore;
	}
	SoccerConfigGetRules (&nWin, &dwTime, &bFive, &bOne);
	return nWin;
}

DWORD SoccerMatchGetTimeLimitMs(void)
{
	int nWin;
	DWORD dwTime;
	BOOL bFive, bOne;

	if (g_Match.nState != SOCCERSTATE_IDLE) {
		return g_Match.dwTimeLimitMs;
	}
	SoccerConfigGetRules (&nWin, &dwTime, &bFive, &bOne);
	return dwTime;
}

std::string SoccerMatchGetTeamName(int nTeam)
{
	return ((nTeam >= 0) && (nTeam < 2)) ? g_Match.aTeam[nTeam].strName : std::string ();
}

std::string SoccerMatchGetSheetName(int nTeam)
{
	return ((nTeam >= 0) && (nTeam < 2) && g_Match.abSheet[nTeam]) ? g_Match.astrSheetName[nTeam] : std::string ();
}

std::string SoccerMatchGetSheetDesc(int nTeam)
{
	return ((nTeam >= 0) && (nTeam < 2) && g_Match.abSheet[nTeam]) ? g_Match.aSheet[nTeam].strDesc : std::string ();
}

int SoccerMatchGetTacticID(int nTeam)
{
	return ((nTeam >= 0) && (nTeam < 2)) ? g_Match.aTeam[nTeam].nTacticID : -1;
}

int SoccerMatchGetState(void)
{
	return g_Match.nState;
}

int SoccerMatchGetScore(int nTeam)
{
	return ((nTeam >= 0) && (nTeam < 2)) ? g_Match.anScore[nTeam] : 0;
}

PCHARINFO SoccerMatchGetPlayer(int nTeam, int nIndex)
{
	if ((nTeam < 0) || (nTeam > 1) || (nIndex < 0) || (nIndex >= SOCCER_TEAM_MAX)) {
		return NULL;
	}
	return GetPlayer (nTeam, nIndex);
}

int SoccerMatchGetPlayerCount(void)
{
	int t, i, nCount = 0;

	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			if (GetPlayer (t, i)) {
				nCount ++;
			}
		}
	}
	return nCount;
}

DWORD SoccerMatchGetElapsed(void)
{
	DWORD dwNow = timeGetTime ();

	return (g_Match.dwPlayStart && (dwNow >= g_Match.dwPlayStart)) ? dwNow - g_Match.dwPlayStart : 0;
}

int SoccerMatchGetDotsCount(void)
{
	return g_Match.nDotsCount;
}

int SoccerMatchGetWhistleCount(void)
{
	return g_Match.nWhistleCount;
}

int SoccerMatchGetKickoff(void)
{
	return g_Match.nKickoff;
}

int SoccerMatchGetStallCount(void)
{
	return g_Match.nStall;
}

int SoccerMatchGetStalemate(void)
{
	return g_Match.bStalemate ? 1 : 0;
}

int SoccerMatchGetActCount(int nTeam, int nAct)
{
	return ((nTeam >= 0) && (nTeam < 2) && (nAct >= 0) && (nAct < SACT_MAX)) ? g_Match.anActCount[nTeam][nAct] : 0;
}

int SoccerMatchGetStalemateCount(void)
{
	return g_Match.nStalemateCount;
}

int SoccerMatchGetRestartRun(void)
{
	return g_Match.nRestartRun;
}

int SoccerMatchGetLastForcedEnd(void)
{
	return g_nLastForcedEnd;
}

void SoccerMatchSetCoinFix(int nCoin)
{
	g_nCoinFix = nCoin;
}

std::string SoccerReceptionGetLastTalk(void)
{
	return g_strLastTalk;
}

int SoccerMatchGetCoin(void)
{
	return g_Match.nCoin;
}

BOOL SoccerMatchIsPractice(void)
{
	return g_Match.bPractice;
}

int SoccerMatchGetHumanCount(int nTeam)
{
	return ((nTeam >= 0) && (nTeam < 2)) ? g_Match.anHuman[nTeam] : 0;
}

BOOL SoccerMatchIsHelper(int nTeam, int nIndex)
{
	return (g_Match.nState != SOCCERSTATE_IDLE) && (nTeam >= 0) && (nTeam < 2) && (nIndex >= 0) && (nIndex < SOCCER_TEAM_MAX) && g_Match.abHelper[nTeam][nIndex];
}

int SoccerMatchGetReturnCount(int nKind)
{
	return ((nKind >= 0) && (nKind < 3)) ? g_anReturnCount[nKind] : 0;
}

int SoccerMatchGetBoardCount(int nKind)
{
	return ((nKind >= 0) && (nKind < 3)) ? g_anBoardCount[nKind] : 0;
}

int SoccerMatchGetBoardBusy(void)
{
	return g_Match.Board.bActive ? 1 : 0;
}

int SoccerMatchGetNoticeFlags(void)
{
	return (g_Match.bNotice1 ? 1 : 0) | (g_Match.bNotice2 ? 2 : 0);
}
