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
#include "SboSvrSoccerBrain.h"
#include "SboSvrSoccer.h"
#include "SboSvrSoccerConfig.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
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

namespace {
/* 試せるページ（シミュレーション。下の「試せるページ」）の記録先。最中だけ NULL でなく、その間は
   通信（システムメッセージ・吹き出し・位置の通知など）を一切送らず、ここへ記録するだけにする（本番のプレイヤーに何も届かない） */
struct SimEvent {
	DWORD		dwAt;											/* 起きた時刻（偽の時計。ミリ秒） */
	std::string	strKind;										/* goal / finish / restart / forced / msg / whistle / dots / cheer / sad / speech / rule（採用ルールの切り替わり）/ act（選手の行動の切り替わり） */
	int			nTeam, nIdx;									/* チームと選手の番号（-1=なし） */
	std::string	strText;
	int			nBalloon;										/* 吹き出しの番号（COMEFC。笛・「...」・喜び・悲しみ・そのほかの吹き出しの時だけ。0=なし）。再生が絵を選ぶ */
};
struct SimRec {
	std::vector<SimEvent>	aEvent;
	int						anLastRule[2];									/* 行動ログ用：チームごとに最後に記録した採用ルールの番号（-2=まだ） */
	int						anLastAct[2][3];								/* 行動ログ用：選手ごとに最後に記録した行動（SACT_*。-1=まだ） */
	int						nActNote;										/* 行動ログ（rule・act）を記録した数（上限 SOCCERSIM_ACTNOTE_MAX） */
	std::string				astrBrainErr[2];								/* チームの頭脳スクリプト（brain）の最後に記録したエラー（同じエラーを続けて記録しない） */
	int						nBrainNote;										/* brain-error を記録した数（上限 SOCCERSIM_BRAINNOTE_MAX） */
	SimRec() : nActNote (0), nBrainNote (0) {
		int t, i;

		for (t = 0; t < 2; t ++) {
			anLastRule[t] = -2;
			for (i = 0; i < 3; i ++) {
				anLastAct[t][i] = -1;
			}
		}
	}
};
#define SOCCERSIM_BRAINNOTE_MAX	(20)											/* 頭脳スクリプトのエラーの記録数の上限 */
#define SOCCERSIM_ACTNOTE_MAX	(6000)										/* 行動ログ（rule・act）の記録数の上限（記録の大きさを抑える。超えたら増やさない） */
SimRec *g_pSim = NULL;
int g_nMatchSerial = 0;								/* 試合を始めた通し番号（頭脳の稼働状況が「頭脳を使った試合」を 1 試合 1 回だけ数えるために使う） */
} /* namespace */

BOOL SoccerResetBall(PCHARINFO pBall, BOOL bCheckBlock)
{
	const SOCCERCOURT &Court = SoccerGetCourt ();

	if (bCheckBlock && (CheckCharBlockNPC2 (pBall->dwTblID, pBall->dwMapID, (DWORD)Court.nBallX, (DWORD)Court.nBallY, pBall->dwSpaceID) != -1)) {
		return FALSE;
	}
	pBall->dwXBack = pBall->dwX = (DWORD)Court.nBallX;
	pBall->dwYBack = pBall->dwY = (DWORD)Court.nBallY;
	pBall->dwLastDotMove = g_dwTime;
	if (!g_pSim) {
		SendCmdCHARPOS (pBall->pID, pBall->dwTblID, 1, 2);
	}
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
	DWORD		adwPushAt[2][SOCCER_TEAM_MAX];					/* 押す反応の遅れ（pushReactMs）：押せる状態になって、この時刻（g_dwTime）になったら押す。0=まだ押せる状態になっていない */
		int			nPushSeq;										/* ボールを押した通し番号（押すたびに 1 ずつ増える。人間の押しも）。「そのあとに誰かが押したか」を見る */
		int			nPushSeqTeam;									/* 最後に押したチーム（通し番号 nPushSeq の押し。nPusher と違い、時間が経っても忘れない） */
		int			anMyPushSeq[2][SOCCER_TEAM_MAX];				/* 選手の最後の押しの通し番号（0=押していない。条件 myPushFailed 用） */
		DWORD		adwMyPushTime[2][SOCCER_TEAM_MAX];				/* その押しの時刻 */
		int			anMyPushExpX[2][SOCCER_TEAM_MAX];				/* その押しで、ボールが行くはずだったマス */
		int			anMyPushExpY[2][SOCCER_TEAM_MAX];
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
	int			anPushCount[2];									/* ボールを押せた回数（プレイ中の判断での押し。チームごと。試せるページの統計用） */
	int			nRestartRun;									/* ゴール無しで仕切り直した連続回数 */
	DWORD		dwReception;									/* 試合を始めた受付 NPC のキャラ番号（-1=受付からではない）。コイントスの発言などをここから出す */
	int			nCoin;											/* コイントスの目（0=表・1=裏。表ならチーム 0 が先攻） */
	bool		bPractice;										/* 練習試合（始める時にコートの床に人間がいた） */
	int			anHuman[2];										/* 練習試合で、始める時に各チームの側にいた人間の数 */
	int			nHumanList;										/* 練習試合で、始める時にコートの床にいた人間（選手になっている人）の数 */
	DWORD		adwHumanID[SOCCER_TEAM_MAX * 2];				/* その人間のキャラ番号 */
	int			anHumanTeam[SOCCER_TEAM_MAX * 2];				/* その人間のチーム（始める時の位置の左右。中央の列は人数の少ない側へ。anHuman と同じ分け方） */
	bool		abSheet[2];										/* チームの作戦はプレイヤーの指示書（受付の「<チーム名>指示書<名前>」）。true の間は aSheet を使う（nTacticID は見ない） */
	SOCCERTACTIC aSheet[2];										/* 指示書の作戦表の写し（その時点の中身。あとで指示書が直されても消されても、この試合は変わらない。両チームが同じ指示書でも別々の写し） */
	std::string	astrSheetName[2];								/* 指示書の名前 */
	std::shared_ptr<SoccerBrain>	apBrain[2];					/* チームの頭脳スクリプト（作戦の brainScript）の実行状態。JudgeTeam が最初に使う時（またはスクリプトが変わった時）に作る。試合の間だけ持つ */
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
		nPushSeq = nPushSeqTeam = 0;
		nStall = 0;
		dwMatchStart = dwAnchorTime = dwStalemateStart = 0;
		nAnchorX = nAnchorY = 0;
		bStalemate = false;
		nStalemateCount = nStalemateBase = nRestartRun = 0;
		ZeroMemory (anActCount, sizeof (anActCount));
		anPushCount[0] = anPushCount[1] = 0;
		dwReception = (DWORD)-1;
		nCoin = 0;
		bPractice = false;
		anHuman[0] = anHuman[1] = 0;
		nHumanList = 0;
		ZeroMemory (adwHumanID, sizeof (adwHumanID));
		ZeroMemory (anHumanTeam, sizeof (anHumanTeam));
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
			apBrain[i].reset ();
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
				adwPushAt[i][j] = 0;
					anMyPushSeq[i][j] = 0;
					adwMyPushTime[i][j] = 0;
					anMyPushExpX[i][j] = anMyPushExpY[i][j] = 0;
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
	/* ユニフォームの絵は、赤チーム=キャラ画像 69・青チーム=キャラ画像 68 */
	if (nTeam == 0) {
		return SoccerTeam ("あか", 69, 1);
	}
	return SoccerTeam ("あお", 68, 2);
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
	if (g_pSim) {
		return 1;													/* 試せるページ：作り物のコートに人間はいないが、いるものとして進める（人間の判断・通信は無い） */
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
static int CountHumanSides(PMAPINFO pMap, int *panSide, DWORD *padwID = NULL, int *panTeam = NULL, int *pnList = NULL)
{
	int i, nMid = (Court ().nX1 + Court ().nX2) / 2, nCenter = 0, nList = 0, nCenterAt[SOCCER_TEAM_MAX * 2], nCenterList = 0, nMine;
	PCHARINFO pCharTmp;

	panSide[0] = panSide[1] = 0;
	if (pnList) {
		*pnList = 0;
	}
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
		nMine = -1;
		if (padwID && (nList < SOCCER_TEAM_MAX * 2)) {					/* 名簿（誰がどちらの側か。人数が多すぎる時は呼び出し側が始めないので、あふれた分は書かない） */
			nMine = nList ++;
			padwID[nMine] = pCharTmp->dwTblID;
			panTeam[nMine] = -1;
		}
		if ((int)pCharTmp->dwX < nMid) {
			panSide[0] ++;
			if (nMine >= 0) panTeam[nMine] = 0;
		} else if ((int)pCharTmp->dwX > nMid) {
			panSide[1] ++;
			if (nMine >= 0) panTeam[nMine] = 1;
		} else {
			nCenter ++;
			if ((nMine >= 0) && (nCenterList < SOCCER_TEAM_MAX * 2)) nCenterAt[nCenterList ++] = nMine;
		}
	}
	for (i = 0; nCenter > 0; nCenter --, i ++) {
		int nSide = (panSide[1] < panSide[0]) ? 1 : 0;

		panSide[nSide] ++;
		if (padwID && (i < nCenterList)) {
			panTeam[nCenterAt[i]] = nSide;
		}
	}
	if (pnList) {
		*pnList = nList;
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
			if (!g_pSim) {
				SendCmdEFECTCHG (apBoard[i]->pID, apBoard[i]->dwTblID, apBoard[i]->byEfect);
			}
		}
	}
}

/* 試せるページの記録に 1 件足す（偽の時計の今の時刻で） */
static void SimNote(const char *pszKind, int nTeam, int nIdx, const char *pszText)
{
	SimEvent E;

	E.dwAt = timeGetTime ();
	E.strKind = pszKind;
	E.nTeam = nTeam;
	E.nIdx = nIdx;
	E.strText = pszText ? pszText : "";
	E.nBalloon = 0;
	g_pSim->aEvent.push_back (E);
}

/* 受付キャラ（定義は後ろ）。SayKind より前から呼ぶので前方宣言 */
static PCHARINFO GetReception(void);

/* 全員へのお知らせ。試せるページの最中は誰にも送らず、種類（goal・finish・restart・forced・msg）つきで記録だけする */
static void SayKind(const char *pszKind, int nTeam, const char *pszText)
{
	char szTmp[512];

	if (g_pSim) {
		SimNote (pszKind, nTeam, -1, pszText);
		return;
	}
	snprintf (szTmp, sizeof (szTmp), "SYSTEM:%s", pszText);
	/* 試合のお知らせは受付の見える範囲（画面内）の人だけへ（ほかのコートや別マップのログを流さない）。
	   受付がいない時だけ、コートのマップにいる人全員へ */
	PMAPINFO pMap = GetCourtMap ();
	PCHARINFO pRecv = GetReception ();
	int i;

	if (pMap == NULL) {
		return;
	}
	for (i = 0; i < (int)pMap->dwCountTblNoPC; i ++) {
		PCHARINFO pDst;

		if (pMap->paTblNoPC[i] == (DWORD)-1) {
			break;
		}
		pDst = g_aCharInfo[pMap->paTblNoPC[i]];
		if ((pDst == NULL) || (pDst->pID == 0) || (pDst->byGameState < GAMESTATE_MOVE)) {
			continue;
		}
		if (pRecv && pRecv->dwMapID == pMap->dwID) {
			if ((pDst->dwSpaceID != pRecv->dwSpaceID) ||
				(abs ((int)pDst->dwX - (int)pRecv->dwX) > DRAW_PARTS_X + 3) ||
				(abs ((int)pDst->dwY - (int)pRecv->dwY) > DRAW_PARTS_Y + 3)) {
				continue;
			}
		}
		SendCmdSYSMSG (pDst->pID, szTmp);
	}
}

static void Say(const char *pszText)
{
	SayKind ("msg", -1, pszText);
}

/* キャラの発言（吹き出し）。画面内の人に届く。受付の返事・選手のあいさつ・コイントスに使う */
static void Speak(PCHARINFO pChar, const std::string &strText)
{
	if ((pChar == NULL) || strText.empty ()) {
		return;
	}
	if (g_pSim) {
		int t, i;

		for (t = 0; t < 2; t ++) {
			for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
				if (g_Match.adwTblID[t][i] == pChar->dwTblID) {
					SimNote ("speech", t, i, strText.c_str ());		/* あいさつなどの吹き出し（選手の発言） */
					return;
				}
			}
		}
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
	if (g_pSim) {
		/* 試せるページ：吹き出しの絵が無くても、出したものとして記録する（笛・「...」・喜び・悲しみは設定の番号で見分ける） */
		const char *pszKind = "emote";
		int t, i;

		if ((pChar == NULL) || (nBalloon <= 0) || (nBalloon > MAX_COMEFC)) {
			return false;
		}
		if (nBalloon == SoccerConfigTextNum ("whistleBalloon")) {
			pszKind = "whistle";
		} else if (nBalloon == SoccerConfigTextNum ("kickoffBalloon")) {
			pszKind = "dots";
		} else if (nBalloon == SoccerConfigTextNum ("cheerBalloon")) {
			pszKind = "cheer";
		} else if (nBalloon == SoccerConfigTextNum ("sadBalloon")) {
			pszKind = "sad";
		}
		for (t = 0; t < 2; t ++) {
			for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
				if (g_Match.adwTblID[t][i] == pChar->dwTblID) {
					SimNote (pszKind, t, i, "");
					g_pSim->aEvent.back ().nBalloon = nBalloon;
					return true;
				}
			}
		}
		return false;
	}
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

	pChar = AddChar (pChar, g_pSim ? FALSE : TRUE);				/* 空き番号があれば使い、無ければ末尾へ（その時に処理クラスも作る）。試せるページは本番の空き番号に入らず、必ず末尾へ */
	pChar->pID = g_pSim ? 0 : pChar->dwTblID + 1;
	if (pChar->pProc == NULL) {
		CCharProcBase CharProcBase;
		CharProcBase.SetProc (pChar);
	}
	pChar->dwParentTblID = pChar->dwTblID;
	RenewATDF (pChar->dwTblID);
	if (!g_pSim) {
		SendCmdCHARINFO3 (pChar->dwTblID);
	}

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
	if (!g_pSim) {
		SendCmdCHARPOS (pChar->pID, pChar->dwTblID, 1, 2);
	}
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

/* 最後に位置が変わってから（ミリ秒。60000 で頭打ち。歩き・置かれた・扉を開けた時に dwLastDotMove が更新される）。
   サーバー側の位置・向きは、歩き始めの瞬間に更新される（SoccerTryStep）。歩きの途中の状態は無い（クライアントの見た目の補間だけが約 253ms かかる） */
static int StepAgoMs(PCHARINFO pChar)
{
	DWORD dwAgo = (DWORD)(g_dwTime - pChar->dwLastDotMove);

	return (int)((dwAgo > 60000) ? 60000 : dwAgo);
}

/* 最後の位置の変化が「今の向きへの 1 歩」か（直前の位置 dwXBack/dwYBack から今の位置までが、向きの 1 マス）。向きだけ変えた・ボールを押して向きが変わった後は、向きが歩いた向きとずれることがある */
static BOOL StepWalked(PCHARINFO pChar)
{
	int nDir = (int)pChar->byDirection;

	if ((nDir < 0) || (nDir > 3)) {
		return FALSE;
	}
	return (((int)pChar->dwX - (int)pChar->dwXBack) == anPosAddTblX[nDir]) && (((int)pChar->dwY - (int)pChar->dwYBack) == anPosAddTblY[nDir]);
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
			/* 持ち場が相手側へはみ出す作戦（受け手など）でも、整列は自陣の半分に収める（中央列より先には立たせない） */
			if (nDir > 0) {
				if (nX > C.nBallX - 1) {
					nX = C.nBallX - 1;
				}
			} else {
				if (nX < C.nBallX + 1) {
					nX = C.nBallX + 1;
				}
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
	if (!g_pSim) {
		SendCmdEFECTCHG (pBoard->pID, pBoard->dwTblID, pBoard->byEfect);
	}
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
	if (!g_pSim) {
		SoccerConfigCommitPending ();							/* 試合の間に設定が変わっていれば、ここ（試合の後）からコート・登場場所を切り替える（試せるページは本番の試合の切り替えを早めない） */
	}
}

/* 試合を強制終了して片付ける（選手を消し、ボール・得点板・試合の状態を元に戻す）。理由は SOCCER_FORCED_* */
static void ForceEnd(int nReason, const char *pszMessage)
{
	if (pszMessage) {
		SayKind ("forced", -1, pszMessage);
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

/* 人間（プレイヤー）がボールを押して動かした：「誰が押したか」を、押したのが人間でも NPC 選手と同じ nPusher・dwPusherTime に残す。
   作戦の条件「敵が押した／味方が押した／誰も押していない」（pusherEnemy 等）はこの値から作るので、これが無いと
   人間がボールを押しても相手の NPC が「敵が押している」の押し返し・ボールカットのルールに入らない。
   更新するのは、練習試合のプレイ中に、始める時からコートの床にいた人間（名簿 adwHumanID にいて、いまもコートの床にいる人）が、
   試合のボールを押した時だけ。観戦者・コートの外の人・名簿に無い人・NPC だけの試合では何もしない。
   押し回数（anPushCount）・ボール保持の集計は、これまでどおり NPC の押しだけを数える（人間の押しは数えない。
   保持の集計は nPusher を見るので、人間が押している間は人間側のチームの保持として数える）。
   NPC 選手の押し（JudgeTeam・押し戻し）は呼ばない。人間（プレイヤー）の押す要求（RecvDataProcCHARPUSH）から、押せた時だけ呼ぶ */
void SoccerNotifyBallPushed(PCHARINFO pPusher, PCHARINFO pPushed)
{
	int i, nTeam = -1;

	if ((pPusher == NULL) || (pPushed == NULL) || !g_Match.bPractice || (g_Match.nState != SOCCERSTATE_PLAY)) {
		return;
	}
	if ((pPusher->byNpcType != NPCTYPE_INIT) || (pPushed->byNpcType != NPCTYPE_BLOCK2) || (pPushed->dwTblID != g_Match.dwBallTblID)) {
		return;
	}
	if (!SoccerInCourt ((int)pPusher->dwX, (int)pPusher->dwY)) {
		return;
	}
	for (i = 0; i < g_Match.nHumanList; i ++) {
		if (g_Match.adwHumanID[i] == pPusher->dwTblID) {
			nTeam = g_Match.anHumanTeam[i];
			break;
		}
	}
	if ((nTeam < 0) || (nTeam > 1)) {
		return;
	}
	g_Match.nPusher = nTeam;
	g_Match.dwPusherTime = timeGetTime ();
	g_Match.nPushSeq ++;											/* 人間の押しも「そのあとに押された」に数える（myPushFailed） */
	g_Match.nPushSeqTeam = nTeam;
}

int SoccerMatchGetPusher(void)
{
	return g_Match.nPusher;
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
	DWORD adwHumanID[SOCCER_TEAM_MAX * 2] = {0};
	int anHumanTeam[SOCCER_TEAM_MAX * 2] = {0}, nHumanList = 0;
	PCHARINFO pBall, pChar;
	DWORD dwNow = timeGetTime ();
	int nWin;
	BOOL bFive, bOne;

	if (g_Match.nState != SOCCERSTATE_IDLE) {
		return SOCCER_START_BUSY;
	}
	if (!g_pSim) {
		SoccerConfigCommitPending ();								/* 設定が変わっていれば、この試合からコート・登場場所を切り替える（試せるページは本番の試合の切り替えを早めない） */
	}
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
		CountHumanSides (pMap, anSide, adwHumanID, anHumanTeam, &nHumanList);	/* 名簿は g_Match.Clear () の後に写す */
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
	g_nMatchSerial ++;
	g_Match.bPractice = (nInCourt > 0);
	g_Match.anHuman[0] = anSide[0];
	g_Match.anHuman[1] = anSide[1];
	g_Match.nHumanList = (nInCourt > 0) ? nHumanList : 0;
	for (i = 0; i < g_Match.nHumanList; i ++) {
		g_Match.adwHumanID[i] = adwHumanID[i];
		g_Match.anHumanTeam[i] = anHumanTeam[i];
	}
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

/* 選手 NPC の押しの反応の遅れ（設定の rules.pushReactMs）。押せる状態（ボールの 300ms の制限が切れていて、選手の歩きの間隔も来ている）に
   なった最初の見回りで「押す時刻」を決め、その時刻になるまで押さない。押せる状態が途切れたら（ボールが動いた・別の行動になった）数え直す。
   遅れは pushReactMs の ±30% の幅でばらける（乱数は genrand。試せるページでは試合の seed の列なので、同じ seed なら同じ結果）。
   これがないと NPC は押せる状態の約 10ms 後に必ず押し直すので、通信の遅れのある人間は割り込めない。
   戻り値：今、押してよいなら TRUE */
static BOOL PushReactReady(int nTeam, int nIndex, PCHARINFO pBall, BOOL bDue)
{
	DWORD dwBase = SoccerConfigTune (SOCCERTUNE_PUSH_REACT_MS);
	DWORD &dwAt = g_Match.adwPushAt[nTeam][nIndex];
	DWORD dwSpan, dwDelay;

	if (!bDue || ((DWORD)(g_dwTime - pBall->dwLastDotMove) < 300)) {
		dwAt = 0;													/* まだ押せる状態ではない（押せるようになった時から数える） */
		return FALSE;
	}
	if (dwBase == 0) {
		return TRUE;												/* 遅れなし（今までと同じ） */
	}
	if (dwAt == 0) {
		dwSpan = dwBase * 30 / 100;
		dwDelay = dwBase - dwSpan + (DWORD)((unsigned long)genrand () % (dwSpan * 2 + 1));
		dwAt = g_dwTime + dwDelay;
		if (dwAt == 0) {
			dwAt = 1;
		}
	}
	return ((int)(g_dwTime - dwAt) >= 0) ? TRUE : FALSE;
}

/* 本番の試合での頭脳の稼働状況（管理者が「頭脳が失敗していないか」を見る。試せるページの試合は数えない。サーバーを起動してからの通算。再起動で 0 に戻る） */
namespace {
struct BRAINGLOBAL {
	double		dCalls, dErrors, dBadCmds;							/* 判断の数・失敗した判断（ルール表へ退避した）・不正な命令（待ちにした選手 1 人分ずつ） */
	int			nDisabled;											/* 続けて失敗して、その試合では使わなくなった回数 */
	int			nMatches;											/* 頭脳を使った試合の数（その試合で最初の判断をした時に数える） */
	std::string	strLastError, strLastTactic;						/* 最後の失敗の理由・作戦の名前 */
	DWORD		dwLastErrorAt;										/* その時刻（Unix 秒。0＝まだ無い） */
	DWORD		dwSince;											/* 数え始めた時刻（Unix 秒） */
	int			nMatchMark;											/* 最後に数えた試合の通し番号（試合ごとに 1 回だけ nMatches を増やす） */
	BRAINGLOBAL() : dCalls (0), dErrors (0), dBadCmds (0), nDisabled (0), nMatches (0), dwLastErrorAt (0), dwSince ((DWORD)time (NULL)), nMatchMark (0) {}
};
BRAINGLOBAL s_BrainGlobal;
} /* namespace */

/* チームの頭脳スクリプト（作戦の brainScript）に、3 人分の命令を決めさせる。TRUE=命令が決まった（aMove に入っている）。
   FALSE=頭脳が使えない（スクリプトの読み込み失敗・エラー・上限超え。呼び側がルール表へ退避する）。
   スクリプトが前回と違えば（データ API で作戦が更新された）、この判断から新しいスクリプトで動く（Lua の状態は作り直す） */
static BOOL BrainJudge(int nTeam, const SOCCERTACTIC &T, const SOCCERBRAINOBS &Obs, SOCCERMOVE *aMove, int &nRule)
{
	std::shared_ptr<SoccerBrain> &pBrain = g_Match.apBrain[nTeam];
	std::string strErr;
	BOOL bOk;
	bool bWasDisabled;
	int nBad0;

	if (!pBrain || (pBrain->Script () != T.strBrain)) {
		pBrain = SoccerBrain::Create ((unsigned long)(g_Match.dwMatchStart * 2654435761u) ^ (unsigned long)((nTeam + 1) * 0x9E3779B9u));
		pBrain->SetLogInfo (T.strName, g_pSim != NULL);			/* ログに作戦の名前を付ける（試せるページの試合ではログを出さない） */
		pBrain->Load (T.strBrain, strErr);						/* 読み込みの失敗は、下の Decide が同じ理由で FALSE を返す */
	}
	bWasDisabled = pBrain->Stat ().bDisabled;
	nBad0 = pBrain->Stat ().nBadCmds;
	bOk = pBrain->Decide (Obs, aMove, strErr) ? TRUE : FALSE;
	nRule = bOk ? pBrain->Rule () : -1;							/* スクリプトが示したルールの番号（試せるページの行動ログ用。示していなければ -1） */
	if (!g_pSim) {
		BRAINGLOBAL &G = s_BrainGlobal;

		if (G.nMatchMark != g_nMatchSerial) {
			G.nMatchMark = g_nMatchSerial;
			G.nMatches ++;
		}
		G.dCalls ++;
		G.dBadCmds += (double)(pBrain->Stat ().nBadCmds - nBad0);
		if (!bOk) {
			G.dErrors ++;
			G.strLastError = strErr;
			G.strLastTactic = T.strName;
			G.dwLastErrorAt = (DWORD)time (NULL);
			if (!bWasDisabled && pBrain->Stat ().bDisabled) {
				G.nDisabled ++;
			}
		}
	}
	if (!bOk && g_pSim && (g_pSim->nBrainNote < SOCCERSIM_BRAINNOTE_MAX) && (g_pSim->astrBrainErr[nTeam] != strErr)) {
		g_pSim->astrBrainErr[nTeam] = strErr;
		g_pSim->nBrainNote ++;
		SimNote ("brain-error", nTeam, -1, strErr.c_str ());	/* 試せるページの記録に、頭脳が失敗した理由を残す（ルール表へ退避した） */
	}
	return bOk;
}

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
		/* 自分の最後の押し（条件 myPushFailed 用）：押してからの時間・ボールが行くはずだったマス・そのあとに押した者 */
		Ctx.bPushRec = true;
		if (g_Match.anMyPushSeq[nTeam][i] > 0) {
			DWORD dwAgo = dwNow - g_Match.adwMyPushTime[nTeam][i];

			Ctx.anPushAgoMs[nCount] = (dwNow >= g_Match.adwMyPushTime[nTeam][i]) ? (int)(dwAgo > 60000 ? 60000 : dwAgo) : 0;
			Ctx.anPushExpX[nCount] = g_Match.anMyPushExpX[nTeam][i];
			Ctx.anPushExpY[nCount] = g_Match.anMyPushExpY[nTeam][i];
			Ctx.anPushBy[nCount] = (g_Match.nPushSeq == g_Match.anMyPushSeq[nTeam][i]) ? 0 : ((g_Match.nPushSeqTeam == nTeam) ? 1 : 2);
		} else {
			Ctx.anPushAgoMs[nCount] = -1;
		}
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
		/* 膠着中は、片方が押し手を引き（1）、もう片方が横へ逃がす（2）。一定の拍数ごとに入れ替える。
		   入れ替わりの間隔は一定にしない：最初の 2 回は yieldBeats 拍（引く側・逃がす側が 1 回ずつ）、次の 2 回は 2 倍、その次は 3 倍…と長くしていく。
		   押す側が 1 回の間に動かせるボールは 1〜2 マスなので、間隔が一定のままだと、押し返しで元の場所へ戻って（膠着の範囲 stalemateRange から出られず）
		   押し合いが仕切直しまで続く。引く側が実際に下がって（ボールに付いていく）いる間にボールを範囲の外まで運べるよう、間隔を伸ばす */
		DWORD dwBeat = SoccerConfigTune (SOCCERTUNE_JUDGE_MS);
		DWORD dwUnit = dwBeat * SoccerConfigTune (SOCCERTUNE_YIELD_BEATS);
		DWORD dwLeft = dwNow - g_Match.dwStalemateStart, dwLen = dwUnit, dwPhase = 0;
		while ((dwUnit > 0) && (dwLeft >= dwLen) && (dwPhase < 1000)) {
			dwLeft -= dwLen;
			dwPhase ++;
			dwLen = dwUnit * (dwPhase / 2 + 1);						/* 1・1・2・2・3・3 … 倍 */
		}
		int nYield = (g_Match.nStalemateBase + (int)(dwPhase & 1)) & 1;

		Ctx.nStalemate = (nTeam == nYield) ? 1 : 2;
	}
	Ctx.pField = &Field;
	int nRule = -1;
	BOOL bBrain = FALSE;

	/* チームの頭脳スクリプトがあれば、ルール表の代わりにそれが 3 人分の命令を決める（失敗したらこの判断だけルール表で動く）。
	   命令は下の実行の処理（stepMs・押しの 300ms の制限・押す反応の遅れなど）に、ルール表の行動と同じに渡る */
	if (!pT->strBrain.empty ()) {
		SOCCERBRAINOBS Obs;

		ZeroMemory (&Obs, sizeof (Obs));
		Obs.pCtx = &Ctx;
		Obs.nNowMs = (int)(dwElapsed > 3600000 ? 3600000 : dwElapsed);
		Obs.nX1 = Court ().nX1;		Obs.nY1 = Court ().nY1;		Obs.nX2 = Court ().nX2;		Obs.nY2 = Court ().nY2;
		Obs.nGoalY1 = Court ().nGoalY1;		Obs.nGoalY2 = Court ().nGoalY2;
		Obs.nKickX = Court ().nBallX;		Obs.nKickY = Court ().nBallY;
		Obs.nBallDir = (int)pBall->byDirection;
		{
			DWORD dwSince = (DWORD)(g_dwTime - pBall->dwLastDotMove);

			Obs.nBallLockMs = (dwSince >= 300) ? 0 : (int)(300 - dwSince);
		}
		Obs.nPusherAgoMs = (Ctx.nPusher < 0) ? -1 : (int)((dwNow >= g_Match.dwPusherTime) ? ((dwNow - g_Match.dwPusherTime) > 60000 ? 60000 : (dwNow - g_Match.dwPusherTime)) : 0);
		Obs.nScoreMe = g_Match.anScore[nTeam];
		Obs.nScoreFoe = g_Match.anScore[1 - nTeam];
		Obs.nStepMs = (int)SoccerConfigTune (SOCCERTUNE_STEP_MS);
		for (i = 0; i < nCount; i ++) {
			Obs.abReady[i] = (StepDue (apPlayer[i]) != FALSE);
			Obs.anMeStepAgoMs[i] = StepAgoMs (apPlayer[i]);
			Obs.abMeWalked[i] = StepWalked (apPlayer[i]);
		}
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			PCHARINFO pEnemy = GetPlayer (1 - nTeam, i);
			int nEnemy = 0, k;

			if (pEnemy == NULL) {
				continue;
			}
			for (k = 0; k < i; k ++) {
				if (GetPlayer (1 - nTeam, k) != NULL) {
					nEnemy ++;											/* Ctx.anEnemyX/Y と同じ詰めた並び */
				}
			}
			Obs.anFoeDir[nEnemy] = (int)pEnemy->byDirection;
			Obs.anFoeStepAgoMs[nEnemy] = StepAgoMs (pEnemy);
			Obs.abFoeWalked[nEnemy] = StepWalked (pEnemy);
		}
		bBrain = BrainJudge (nTeam, *pT, Obs, aMove, nRule);
	}
	if (!bBrain) {
		nRule = SoccerTacticDecide (*pT, Ctx, aMove);
	}

	/* 試せるページの行動ログ：採用したルールと各選手の行動が変わった時だけ記録する（kind=rule / act。team・idx つき） */
	if (g_pSim && (nTeam >= 0) && (nTeam < 2) && (g_pSim->nActNote < SOCCERSIM_ACTNOTE_MAX)) {
		if ((!bBrain || (nRule >= 0)) && (nRule != g_pSim->anLastRule[nTeam])) {		/* 頭脳がルールの番号を示さなければ（-1）記録しない */
			g_pSim->anLastRule[nTeam] = nRule;
			SimNote ("rule", nTeam, -1, ((nRule >= 0) && (nRule < (int)pT->aRule.size ())) ? pT->aRule[nRule].strName.c_str () : "");
			g_pSim->nActNote ++;
		}
		for (i = 0; i < nCount; i ++) {
			if ((anIndex[i] >= 0) && (anIndex[i] < 3) && (aMove[i].nAct >= 0) && (aMove[i].nAct < SACT_MAX) && (aMove[i].nAct != g_pSim->anLastAct[nTeam][anIndex[i]])) {
				g_pSim->anLastAct[nTeam][anIndex[i]] = aMove[i].nAct;
				SimNote ("act", nTeam, anIndex[i], SoccerActName (aMove[i].nAct));
				g_pSim->nActNote ++;
			}
		}
	}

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
		if (aMove[i].nKind != SMOVE_PUSH) {
			g_Match.adwPushAt[nTeam][nIndex] = 0;					/* 押す行動でなくなったら、反応の遅れは数え直し */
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
			{
				/* 押す前のボールと自分の位置から、ボールが行くはずだったマス（押す向きの 1 つ先）を控える（myPushFailed 用） */
				int nBX0 = (int)pBall->dwX, nBY0 = (int)pBall->dwY;
				int nExpX = nBX0 + (((nBX0 > (int)pChar->dwX) ? 1 : 0) - ((nBX0 < (int)pChar->dwX) ? 1 : 0));
				int nExpY = nBY0 + (((nBY0 > (int)pChar->dwY) ? 1 : 0) - ((nBY0 < (int)pChar->dwY) ? 1 : 0));

				if (PushReactReady (nTeam, nIndex, pBall, bDue) && CharPushByChar (pChar, pBall)) {
					g_Match.adwPushAt[nTeam][nIndex] = 0;
					g_Match.anPushCount[nTeam] ++;
					g_Match.nPusher = nTeam;
					g_Match.dwPusherTime = dwNow;
					g_Match.nPushSeq ++;
					g_Match.nPushSeqTeam = nTeam;
					g_Match.anMyPushSeq[nTeam][nIndex] = g_Match.nPushSeq;
					g_Match.adwMyPushTime[nTeam][nIndex] = dwNow;
					g_Match.anMyPushExpX[nTeam][nIndex] = nExpX;
					g_Match.anMyPushExpY[nTeam][nIndex] = nExpY;
					if (aMove[i].nAct == SACT_TAP) {
						g_Match.abTapDone[nTeam][nIndex] = true;
					}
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
			g_Match.adwPushAt[t][i] = 0;
			g_Match.anMyPushSeq[t][i] = 0;								/* ボールを定位置へ戻すので、自分の押しの記録は忘れる（myPushFailed） */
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
			g_Match.adwPushAt[t][i] = 0;
			g_Match.anMyPushSeq[t][i] = 0;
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
	SayKind ("finish", g_Match.nWinner, szTmp);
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
	SayKind ("restart", -1, pszMessage);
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
		SayKind ("goal", nTeam, szTmp);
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

/* コートの床に人間が誰もいない（NPC だけの）試合か。試合が無い・コートが無い時は FALSE */
static BOOL IsMatchNpcOnly(void)
{
	int anSide[2];

	if ((g_Match.nState == SOCCERSTATE_IDLE) || (GetCourtMap () == NULL)) {
		return FALSE;
	}
	return CountHumanSides (GetCourtMap (), anSide) == 0;
}

/* 受付に話しかけて試合を片付けられるか：試合中で、コートの床に人間が誰もいない（NPC だけの試合）なら、経過時間を待たずにすぐできる。
   コートに人間がいる間はできない（人間の参加者の意思だけで止める。SoccerMatchCanEnd） */
BOOL SoccerMatchCanReset(void)
{
	return IsMatchNpcOnly ();
}

/* 受付への「終了」「リセット」の発言で中断できるか：
   コートに人間がいなければ、誰の発言でもすぐできる。コートに人間がいる間は、コートの床にいる人間（試合に参加している人）の発言だけ有効で、コート外の人の発言は効かない */
BOOL SoccerMatchCanEnd(PCHARINFO pChar)
{
	if ((g_Match.nState == SOCCERSTATE_IDLE) || (GetCourtMap () == NULL)) {
		return FALSE;
	}
	if (IsMatchNpcOnly ()) {
		return TRUE;
	}
	return (pChar != NULL) && (pChar->byNpcType == NPCTYPE_INIT) && (pChar->byGameState >= GAMESTATE_MOVE) && (pChar->dwMapID == Court ().dwMapID) &&
		SoccerInCourt ((int)pChar->dwX, (int)pChar->dwY);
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

/* ---- 受付に話しかけた時のメニュー ----
   話しかけると、問い（texts.talkMenuAsk）と一緒に項目メニュー（試合を始める・指示書の登録・発言コマンドの説明・やめる）を出す。
   台詞の末尾に「@m」を置き、その後ろに項目名を改行（\n）区切りで並べる（クライアントが項目の窓にする）。
   答え（CMD_TALKANSWER の byData）は選んだ番号（0 始まり）。「やめる」と B キャンセルはクライアントが何も送らず閉じる。
   答えは SoccerReceptionAnswer（受付から 2 マス以内・同じ空間・60 秒以内のものだけ）。 */
enum {
	TALKMENU_START = 0,											/* 試合を始める */
	TALKMENU_SHEET,												/* 指示書の登録（登録ページを開かせる） */
	TALKMENU_EXPLAIN,											/* 発言コマンドの説明（texts.talkExplain をページ送りで出す） */
	TALKMENU_QUIT,												/* やめる（クライアントは送らない。来ても何もしない） */
	TALKMENU_COUNT
};
struct TalkAsk {
	DWORD	dwNpc;												/* 話しかけた受付のテーブルID */
	DWORD	dwTime;												/* 問いを出した時刻 */
};
static std::map<DWORD, TalkAsk> s_mapTalkAsk;					/* 話しかけた人のテーブルID → 問い */
static BOOL s_bTalkNoRange = FALSE;								/* テスト用：答える時の距離の確認をしない（コートの中の人に話しかけさせるため） */
void SoccerReceptionTestNoRange(BOOL bOn)
{
	s_bTalkNoRange = bOn;
}

/* 台詞を送る（最後に入力待ち）。テスト用に覚えておく */
static void SendReceptionTalk(PCHARINFO pChar, PCHARINFO pNpc, const std::string &strMsg)
{
	g_strLastTalk = strMsg;
	SendCmdTALKMSG (pChar->pID, pNpc->dwTblID, strMsg.c_str ());
}

/* 問いと項目メニュー（「問い@m項目1\n項目2\n項目3\n項目4」）を送る。答えを待つ記録も付ける */
static void SendTalkMenu(PCHARINFO pChar, PCHARINFO pNpc)
{
	static const char *const apszKey[TALKMENU_COUNT] = { "talkMenuItemStart", "talkMenuItemSheet", "talkMenuItemExplain", "talkMenuItemQuit" };
	std::string strMsg = SoccerConfigTextF ("talkMenuAsk", TextVars ()) + "@m";
	TalkAsk Ask;
	int i;

	for (i = 0; i < TALKMENU_COUNT; i ++) {
		strMsg += std::string (i ? "\n" : "") + SoccerConfigText (apszKey[i]);
	}
	Ask.dwNpc = pNpc->dwTblID;
	Ask.dwTime = timeGetTime ();
	s_mapTalkAsk[pChar->dwTblID] = Ask;
	SendReceptionTalk (pChar, pNpc, strMsg);
}

/* 「発言コマンドの説明」：texts.talkExplain をページ送り（@n）で出し、最後のページもキーを押してから閉じる */
static void SendTalkExplain(PCHARINFO pChar, PCHARINFO pNpc)
{
	std::string strExplain = SoccerConfigTextF ("talkExplain", TextVars ());

	while ((strExplain.size () >= 2) && (strExplain[strExplain.size () - 2] == '@') &&
		   ((strExplain[strExplain.size () - 1] == '0') || (strExplain[strExplain.size () - 1] == '2') || (strExplain[strExplain.size () - 1] == 'n'))) {
		strExplain.resize (strExplain.size () - 2);				/* 末尾の入力待ち・改ページの印は付け直す */
	}
	SendReceptionTalk (pChar, pNpc, strExplain + "@2");
}

/* 試合を始めて、結果の台詞を返す（従来の「話しかけると始まる」処理。始められなければ理由） */
static std::string StartAndReply(PCHARINFO pNpc)
{
	int nInCourt = 0;

	switch (StartByReception (pNpc, std::string ())) {
	case SOCCER_START_OK:
		return g_Match.bPractice ? PracticeReply () : SoccerConfigTextF ("replyStart", TextVars ());
	case SOCCER_START_TOOMANY:
		return SoccerConfigText ("replyTooMany");
	case SOCCER_START_BUSY:
		/* 話しかけただけでは試合を終わらせない（NPC だけの試合でも）。止めたい時は「終了」「リセット」の発言（案内は talkBusyWait） */
		if (CountHuman (GetCourtMap (), &nInCourt) > 0 && nInCourt > 0) {
			return SoccerConfigTextF ("talkBusyCourt", TextVars ());
		}
		return SoccerConfigTextF ("talkBusyWait", TextVars ());
	case SOCCER_START_HUMAN_IN_COURT:
		return SoccerConfigTextF ("talkCourtHuman", TextVars ());
	case SOCCER_START_NOSPACE:
		return SoccerConfigTextF ("talkNoSpace", TextVars ());
	}
	return SoccerConfigTextF ("replyStartFail", TextVars ());
}

/* 指示書の登録ページを開かせる（発言の「指示書登録」・メニューの両方から。開くのはブラウザ版だけ） */
static int s_nSheetOpenCount = 0;								/* 指示書の登録ページを開かせた回数（テスト用） */
static DWORD s_dwSheetOpenLast = 0;								/* 最後に開かせた相手のプレイヤー ID（テスト用） */
static void OpenSheetPage(PCHARINFO pChar)
{
	SendCmdWEBACCOUNT (pChar->pID, WEBACC_OPENSHEET);
	s_nSheetOpenCount ++;
	s_dwSheetOpenLast = pChar->pID;
}

void SoccerReceptionTalk(PCHARINFO pChar, PCHARINFO pNpc)
{
	if ((pChar == NULL) || (pNpc == NULL) || (pChar->byNpcType != NPCTYPE_INIT)) {
		return;
	}
	s_mapTalkAsk.erase (pChar->dwTblID);
	if (g_Match.nState == SOCCERSTATE_IDLE) {
		SendTalkMenu (pChar, pNpc);									/* 試合が無い：問いと項目メニュー（ここでは始めない） */
		return;
	}
	/* 試合中：従来どおり（NPC だけの試合は片付け・人のいる試合は中断の案内） */
	SendReceptionTalk (pChar, pNpc, StartAndReply (pNpc) + "@2");
}

BOOL SoccerReceptionAnswer(PCHARINFO pChar, DWORD dwNpcTblID, int nNo)
{
	std::map<DWORD, TalkAsk>::iterator it;
	TalkAsk Ask;
	PCHARINFO pNpc;

	if ((pChar == NULL) || (pChar->pID == 0)) {
		return FALSE;
	}
	it = s_mapTalkAsk.find (pChar->dwTblID);
	if ((it == s_mapTalkAsk.end ()) || (it->second.dwNpc != dwNpcTblID)) {
		return FALSE;
	}
	Ask = it->second;
	s_mapTalkAsk.erase (it);
	/* 時間切れ・離れた・受付でなくなった答え、範囲外の番号は、黙って捨てる */
	if (((DWORD)(timeGetTime () - Ask.dwTime) > (DWORD)TALK_ASK_TIMEOUT) || (dwNpcTblID >= (DWORD)g_aCharInfo.GetSize ())) {
		return TRUE;
	}
	pNpc = g_aCharInfo[dwNpcTblID];
	if (!SoccerIsReceptionNpc (pNpc) || (pNpc->dwMapID != pChar->dwMapID) || !IsSameSpace (pChar, pNpc) ||
		(!s_bTalkNoRange && ((abs ((int)pChar->dwX - (int)pNpc->dwX) > TALK_ASK_RANGE) || (abs ((int)pChar->dwY - (int)pNpc->dwY) > TALK_ASK_RANGE)))) {
		return TRUE;
	}
	switch (nNo) {
	case TALKMENU_START:
		SendReceptionTalk (pChar, pNpc, StartAndReply (pNpc) + "@2");	/* 問いのあとで試合が始まっていたら、従来の案内が返る */
		break;
	case TALKMENU_SHEET:
		OpenSheetPage (pChar);
		SendReceptionTalk (pChar, pNpc, SoccerConfigTextF ("replyRegister", TextVars ()) + "@2");
		break;
	case TALKMENU_EXPLAIN:
		SendTalkExplain (pChar, pNpc);
		break;
	default:
		break;														/* やめる・範囲外の番号：何もしない */
	}
	return TRUE;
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
		OpenSheetPage (pChar);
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
		} else if (SoccerMatchCanEnd (pChar)) {
			ForceEnd (SOCCER_FORCED_RESET, NULL);					/* NPC だけの試合は誰の発言でもすぐ・人間がいる試合はコートの上の人間の発言だけ */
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

BOOL SoccerMatchGetBrainStat(int nTeam, struct _SOCCERBRAINSTAT *pStat)
{
	if ((nTeam < 0) || (nTeam > 1) || !g_Match.apBrain[nTeam] || (pStat == NULL)) {
		return FALSE;
	}
	*pStat = g_Match.apBrain[nTeam]->Stat ();
	return TRUE;
}

int SoccerMatchGetNoticeFlags(void)
{
	return (g_Match.bNotice1 ? 1 : 0) | (g_Match.bNotice2 ? 2 : 0);
}

/* ========================================================================= */
/* 試せるページ（シミュレーション。docs/soccer.md「試せるページ」）			 */
/*   作り物のコートで、指定した 2 つの作戦の試合を最後まで、実時間を使わず（偽の時計を進めて）速く進め、動きの記録を JSON で返す。	 */
/*   本番の試合・選手・ボール・マップには触らない：																 */
/*   ・コートは、本物のマップの地形（壁・ゴール・通路）を写した別のマップを足して使う（本番のマップとは別の番号。終わったら外す）。	 */
/*     選手・ボール・得点板もその別のマップの上に作り、本番のキャラの表の末尾へ足して、終わったら取り除く（空き番号には入らない）。	 */
/*   ・試合の状態（g_Match）と試合の周りの変数は、いったん取り分けて新しいものにし、終わったら元へ戻す。本番の試合が進行中でも壊れない。	 */
/*   ・時計（timeGetTime・g_dwTime）は偽の時計に差し替え、乱数もこの試合の seed の列にして、終わったら元へ戻す（同じ seed なら同じ記録）。	 */
/*   ・通信は一切送らない（g_pSim が立っている間は、システムメッセージ・吹き出し・位置・得点板の通知を記録するだけ）。			 */
/*   ・処理は 1 回の同期呼び出しで済ませる（途中でメインループへ戻らない）。そのため呼び出し側（Node）は同時に 1 つしか走らせない。	 */
/* ========================================================================= */

extern void sgenrand(unsigned long);
extern void genrand_get_state(unsigned long *pMt, int *pnMti);
extern void genrand_set_state(const unsigned long *pMt, int nMti);

#define SOCCERSIM_TICK_MS		(20)							/* 偽の時計を進める 1 回の長さ。選手の 1 歩（280ms）・ボールを押す間隔（300ms）がちょうど割り切れる */
#define SOCCERSIM_FRAME_MS		(250)							/* 記録の間隔 */
#define SOCCERSIM_FRAME_MAX		(9000)							/* 記録の数の上限（250ms × 9000 ＝ 37 分半。simMaxSec の最大 30 分に余裕を足した値）。超えたら打ち切る */
#define SOCCERSIM_TAIL_SEC		(120)							/* 試合時間のあとの余裕（終了の表示・ボールの押し戻し・退場の分）。これを超えて終わらなければ打ち切る */

namespace {

/* 試せるページの間の取り分けと後始末（作った時に取り分け、壊れる時に必ず元へ戻す） */
struct SimScope {
	bool			bOn;
	Match			*pSavedMatch;
	int				nLastForcedEnd;
	DWORD			dwStartReception;
	std::string		strLastTalk;
	int				anReturnCount[3], anBoardCount[3];
	int				nCoinFix;
	BOOL			bMouthWalk;
	DWORD			dwTime;
	unsigned long	aMt[624];
	int				nMti;
	int				nChar0;										/* 作り物のキャラの先頭の番号（これ以降は全部作り物） */
	int				nMap;										/* 作り物のマップの番号（-1=まだ作っていない） */
	PMAPINFO		pMap;
	WORD			*pwMap;
	SimRec			Rec;
	SimScope() : bOn (false), pSavedMatch (NULL), nLastForcedEnd (0), dwStartReception ((DWORD)-1), nCoinFix (-1), bMouthWalk (FALSE), dwTime (0), nMti (0), nChar0 (0), nMap (-1), pMap (NULL), pwMap (NULL) {
		anReturnCount[0] = anReturnCount[1] = anReturnCount[2] = 0;
		anBoardCount[0] = anBoardCount[1] = anBoardCount[2] = 0;
		ZeroMemory (aMt, sizeof (aMt));
	}
	/* 本番の状態を取り分けて、試合まわりを新しくする */
	void Begin(void) {
		pSavedMatch = new Match ();
		std::swap (*pSavedMatch, g_Match);						/* g_Match は新しい（待機）状態。本番の試合は pSavedMatch に残る */
		nLastForcedEnd = g_nLastForcedEnd;		g_nLastForcedEnd = 0;
		dwStartReception = g_dwStartReception;	g_dwStartReception = (DWORD)-1;
		strLastTalk = g_strLastTalk;
		CopyMemory (anReturnCount, g_anReturnCount, sizeof (anReturnCount));
		CopyMemory (anBoardCount, g_anBoardCount, sizeof (anBoardCount));
		nCoinFix = g_nCoinFix;
		bMouthWalk = s_bMouthWalk;		s_bMouthWalk = FALSE;
		dwTime = g_dwTime;
		genrand_get_state (aMt, &nMti);
		nChar0 = g_aCharInfo.GetSize ();
		bOn = true;
		g_pSim = &Rec;
	}
	/* 作り物のキャラ（作り物のマップの上。表の末尾へ足す）。種別 byType の NPC */
	PCHARINFO NewChar(BYTE byType, int x, int y) {
		PCHARINFO p = new CHARINFO;

		ZeroMemory ((PBYTE)p, sizeof (CHARINFO));
		SetInitCharData (p);
		p->byNpcType = byType;
		p->byGameState = GAMESTATE_NPC;
		p->dwSpaceID = SPACE_NORMAL;
		p->dwMapID = (DWORD)nMap;
		p->dwStartMapID = (DWORD)nMap;
		p->dwXBack = p->dwX = p->dwStartX = (DWORD)x;
		p->dwYBack = p->dwY = p->dwStartY = (DWORD)y;
		p = AddChar (p, FALSE);									/* 空き番号に入らず末尾へ */
		p->pID = 0;
		return p;
	}
	~SimScope() {
		int i, nSize;

		if (!bOn) {
			return;
		}
		W32SetTimeOverride (FALSE, 0);
		if (g_Match.nState != SOCCERSTATE_IDLE) {
			Cleanup ();											/* 選手を消して作り物の試合を片付ける（通信は送られない） */
		}
		nSize = g_aCharInfo.GetSize ();
		for (i = nChar0; i < nSize; i ++) {
			if ((nMap >= 0) && (g_aCharInfo[i]->dwMapID == (DWORD)nMap)) {
				DeleteChar ((DWORD)i);							/* ボール・得点板（選手は片付けで消えている） */
			}
		}
		for (i = nChar0; i < nSize; i ++) {
			delete g_aCharInfo[i];
		}
		if (nSize > nChar0) {
			g_aCharInfo.RemoveAt (nChar0, nSize - nChar0);
		}
		SoccerConfigSimMap (FALSE, 0);
		if (pMap) {
			if ((nMap >= 0) && (nMap == g_aMapInfo.GetSize () - 1)) {
				g_aMapInfo.RemoveAt (nMap);
			}
			delete [] pMap->paTblNoPC;
			delete [] pMap->paTblNoNPC;
			delete [] pMap->pwMap;
			delete pMap;
		}
		std::swap (*pSavedMatch, g_Match);						/* 本番の試合へ戻す */
		delete pSavedMatch;
		g_nLastForcedEnd = nLastForcedEnd;
		g_dwStartReception = dwStartReception;
		g_strLastTalk = strLastTalk;
		CopyMemory (g_anReturnCount, anReturnCount, sizeof (anReturnCount));
		CopyMemory (g_anBoardCount, anBoardCount, sizeof (anBoardCount));
		g_nCoinFix = nCoinFix;
		s_bMouthWalk = bMouthWalk;
		g_dwTime = dwTime;
		genrand_set_state (aMt, nMti);
		g_pSim = NULL;
	}
};

/* 記録の文字列の部品 */
std::string SimQ(const std::string &str)
{
	std::string out = "\"";
	size_t i;

	for (i = 0; i < str.size (); i ++) {
		unsigned char c = (unsigned char)str[i];

		if ((c == '"') || (c == '\\')) {
			out += '\\';
			out += (char)c;
		} else if (c < 0x20) {
			char sz[8];

			snprintf (sz, sizeof (sz), "\\u%04x", c);
			out += sz;
		} else {
			out += (char)c;
		}
	}
	return out + "\"";
}

void SimInt(std::string &str, long n)
{
	char sz[24];

	snprintf (sz, sizeof (sz), "%ld", n);
	str += sz;
}

/* 1 ティックごとに見る統計（選手が歩いた数・ボール・押している側の時間） */
struct SimStats {
	int			anStep[2][SOCCER_TEAM_MAX];						/* 選手ごとの歩いた数（1 マスずつ動いた数。ワープは数えない） */
	int			nBallMove;										/* ボールが動いたマスの数 */
	DWORD		adwPossess[2];									/* ボールを押している側だった時間（ミリ秒。プレイ中） */
	int			anPos[2][SOCCER_TEAM_MAX][2];					/* 前のティックの位置（-1=いなかった） */
	int			nBallX, nBallY;
	/* 試合が片付く前の最後の値（片付けられると g_Match が空になるので、毎ティック写す） */
	int			anScore[2], nStall, nStalemate;
	int			anPush[2];
	int			anAct[2][SACT_MAX];
	int			anReturn[3], anBoard[3];
	DWORD		dwPlayStart;
	SimStats() {
		ZeroMemory (this, sizeof (SimStats));
		nBallX = nBallY = -1;
		FillPos ();
	}
	void FillPos(void) {
		int t, i;

		for (t = 0; t < 2; t ++) {
			for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
				anPos[t][i][0] = anPos[t][i][1] = -1;
			}
		}
	}
};

/* 記録の 1 コマ：[状態, 得点0, 得点1, 得点板0, 得点板1, ボールX, ボールY, （選手 6 人の X, Y, 向き）] */
void SimFrame(std::string &strFrames, int nFrame, DWORD dwBoard0, DWORD dwBoard1)
{
	PCHARINFO pBall = FindBall ();
	int t, i;

	if (nFrame > 0) {
		strFrames += ",";
	}
	strFrames += "[";
	SimInt (strFrames, g_Match.nState);
	strFrames += ",";
	SimInt (strFrames, g_Match.anScore[0]);
	strFrames += ",";
	SimInt (strFrames, g_Match.anScore[1]);
	{
		PCHARINFO apBoard[2];

		FindScoreboards (apBoard);
		(void)dwBoard0;
		(void)dwBoard1;
		strFrames += ",";
		SimInt (strFrames, apBoard[0] ? apBoard[0]->byEfect : 0);
		strFrames += ",";
		SimInt (strFrames, apBoard[1] ? apBoard[1]->byEfect : 0);
	}
	strFrames += ",";
	SimInt (strFrames, pBall ? (long)pBall->dwX : -1);
	strFrames += ",";
	SimInt (strFrames, pBall ? (long)pBall->dwY : -1);
	for (t = 0; t < 2; t ++) {
		for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
			PCHARINFO pChar = GetPlayer (t, i);

			strFrames += ",";
			SimInt (strFrames, pChar ? (long)pChar->dwX : -1);
			strFrames += ",";
			SimInt (strFrames, pChar ? (long)pChar->dwY : -1);
			strFrames += ",";
			SimInt (strFrames, pChar ? (long)pChar->byDirection : 0);
		}
	}
	strFrames += "]";
}

} /* namespace */

std::string SoccerBrainStatusJson(void)
{
	const BRAINGLOBAL &G = s_BrainGlobal;
	std::string o = "{\"calls\":" + std::to_string ((long long)G.dCalls) + ",\"errors\":" + std::to_string ((long long)G.dErrors) +
		",\"badCmds\":" + std::to_string ((long long)G.dBadCmds) + ",\"disabled\":" + std::to_string (G.nDisabled) +
		",\"matches\":" + std::to_string (G.nMatches) + ",\"since\":" + std::to_string ((long long)G.dwSince) +
		",\"lastErrorAt\":" + std::to_string ((long long)G.dwLastErrorAt) + ",\"lastError\":" + SimQ (G.strLastError) +
		",\"lastTactic\":" + SimQ (G.strLastTactic) + ",\"failMax\":" + std::to_string (SOCCERBRAIN_FAIL_MAX) + "}";

	return o;
}

BOOL SoccerSimRun(const SoccerSimSide &SideL, const SoccerSimSide &SideR, DWORD dwSeed, std::string &strOut, std::string &strErr, DWORD dwMaxSec)
{
	SimScope Scope;
	const SoccerSimSide *apSide[2] = { &SideL, &SideR };
	const SOCCERCOURT RealCourt = SoccerGetCourt ();			/* 本番のコート（写す元。写している間は Court() が作り物のマップを指す） */
	PMAPINFO pReal;
	SoccerTeam aTeam[2];
	std::string strFrames, strEvents, strTerrain;
	SimStats St;
	int t, i, k, x, y, nRet, nTick, nMaxTick, nFrame = 0, nRealMap = (int)RealCourt.dwMapID;
	int anBoardX[2], anBoardY[2];
	DWORD dwBase, dwNow, dwRel, dwLimitMs, dwCfgLimitMs, dwSimMax, dwFinishAt = 0, dwPlayStartAt = 0;
	bool bFinished = false, bTruncated = false, bCapped = false, bSeenLeave = false;
	int nForced = 0;
	char szTmp[256];
	PCHARINFO pBall;

	strOut.clear ();
	strErr.clear ();
	if (g_pSim) {
		strErr = "試合の計算が重なりました。もう一度やり直してください";
		return FALSE;
	}
	if ((nRealMap < 0) || (nRealMap >= g_aMapInfo.GetSize ()) || ((pReal = g_aMapInfo[nRealMap]) == NULL) || (pReal->pwMap == NULL) || (pReal->nCX <= 0) || (pReal->nCY <= 0) ||
		(RealCourt.nBallX < 0) || (RealCourt.nBallY < 0) || (RealCourt.nBallX >= pReal->nCX) || (RealCourt.nBallY >= pReal->nCY) ||
		(RealCourt.nGateX < 0) || (RealCourt.nGateY < 0) || (RealCourt.nGateX >= pReal->nCX) || (RealCourt.nGateY >= pReal->nCY) ||
		(RealCourt.nX1 < 0) || (RealCourt.nY1 < 0) || (RealCourt.nX2 >= pReal->nCX) || (RealCourt.nY2 >= pReal->nCY)) {
		strErr = "コートのマップが用意されていないため、試合を計算できません";
		return FALSE;
	}
	/* 本番のコートの地形の写し元：得点板の位置（本番のマップにある得点板。無ければコートの上の行の中央寄り） */
	anBoardX[0] = (RealCourt.nX1 + RealCourt.nX2) / 2 - 2;	anBoardY[0] = RealCourt.nScoreY;
	anBoardX[1] = (RealCourt.nX1 + RealCourt.nX2) / 2 + 2;	anBoardY[1] = RealCourt.nScoreY;
	if (pReal->paTblNoNPC != NULL) {
		PCHARINFO apFound[2] = { NULL, NULL };

		for (i = 0; i < (int)pReal->dwCountTblNoNPC; i ++) {
			PCHARINFO p;

			if (pReal->paTblNoNPC[i] == (DWORD)-1) {
				break;
			}
			p = g_aCharInfo[pReal->paTblNoNPC[i]];
			if ((p->byNpcType != NPCTYPE_SCORE) || (p->dwSpaceID != SPACE_NORMAL) || ((int)p->dwX < RealCourt.nX1) || ((int)p->dwX > RealCourt.nX2) ||
				(abs ((int)p->dwY - RealCourt.nScoreY) > SOCCER_SCORE_ROWSPAN)) {
				continue;
			}
			if ((apFound[0] == NULL) || (p->dwX < apFound[0]->dwX)) {
				apFound[0] = p;
			}
			if ((apFound[1] == NULL) || (p->dwX > apFound[1]->dwX)) {
				apFound[1] = p;
			}
		}
		if (apFound[0] && apFound[1] && (apFound[0] != apFound[1])) {
			for (k = 0; k < 2; k ++) {
				anBoardX[k] = (int)apFound[k]->dwX;
				anBoardY[k] = (int)apFound[k]->dwY;
			}
		}
	}

	/* ここから本番を取り分ける。以後どこで戻っても Scope の後始末が元へ戻す */
	Scope.Begin ();
	{
		int nSize = pReal->nCX * pReal->nCY;

		Scope.pMap = new MAPINFO;
		ZeroMemory ((PBYTE)Scope.pMap, sizeof (MAPINFO));
		Scope.pwMap = new WORD[nSize];
		CopyMemory (Scope.pwMap, pReal->pwMap, sizeof (WORD) * nSize);
		Scope.nMap = g_aMapInfo.GetSize ();
		Scope.pMap->dwID = (DWORD)Scope.nMap;
		Scope.pMap->nCX = pReal->nCX;
		Scope.pMap->nCY = pReal->nCY;
		Scope.pMap->pwMap = Scope.pwMap;						/* 後始末で delete [] pMap->pwMap する */
		/* 入口は本番では扉のイベント。作り物では、コートの床と同じ地形の通れるマスにする（扉を開ける手間だけ省く） */
		Scope.pwMap[RealCourt.nGateX + RealCourt.nGateY * pReal->nCX] = Scope.pwMap[RealCourt.nBallX + RealCourt.nBallY * pReal->nCX];
		g_aMapInfo.Add (Scope.pMap);
	}
	SoccerConfigSimMap (TRUE, (DWORD)Scope.nMap);
	if (!SoccerCellTerrain ((DWORD)Scope.nMap, RealCourt.nBallX, RealCourt.nBallY) || !SoccerCellTerrain ((DWORD)Scope.nMap, RealCourt.nGateX, RealCourt.nGateY) ||
		!SoccerCellTerrain ((DWORD)Scope.nMap, SoccerGetEntry ().anSpawnX[0], SoccerGetEntry ().nSpawnY) || !SoccerCellTerrain ((DWORD)Scope.nMap, SoccerGetEntry ().anSpawnX[1], SoccerGetEntry ().nSpawnY)) {
		strErr = "コートの床・入口・登場場所がマップの地形と合っていないため、試合を計算できません";
		return FALSE;
	}
	pBall = Scope.NewChar (NPCTYPE_BLOCK2, RealCourt.nBallX, RealCourt.nBallY);
	Scope.NewChar (NPCTYPE_SCORE, anBoardX[0], anBoardY[0]);
	Scope.NewChar (NPCTYPE_SCORE, anBoardX[1], anBoardY[1]);

	/* 乱数・時計・コイントス：seed から決める（同じ seed なら同じ記録） */
	sgenrand (dwSeed ^ 0x5eed5eedUL);
	dwBase = 100000u + (dwSeed % 1000000u) * 1000u;
	g_nCoinFix = (int)(((dwSeed * 2654435761u) >> 20) & 1);
	W32SetTimeOverride (TRUE, dwBase);
	g_dwTime = dwBase;

	aTeam[0] = SoccerTeamDefault (0);
	aTeam[1] = SoccerTeamDefault (1);
	for (t = 0; t < 2; t ++) {
		if (apSide[t]->nKind == 0) {
			aTeam[t].nTacticID = apSide[t]->nTacticID;
		}
	}
	nRet = MatchStart (aTeam[0], aTeam[1], FALSE);
	if (nRet != SOCCER_START_OK) {
		snprintf (szTmp, sizeof (szTmp), "試合を始められませんでした（理由 %d。登場場所がふさがっているなど）", nRet);
		strErr = szTmp;
		return FALSE;
	}
	/* 作戦表を持たせる（受付の「指示書」と同じく写しを持つ。基本の作戦は番号で引く） */
	for (t = 0; t < 2; t ++) {
		if (apSide[t]->nKind == 1) {
			g_Match.aSheet[t] = apSide[t]->Tactic;
			g_Match.astrSheetName[t] = apSide[t]->strLabel;
			g_Match.abSheet[t] = true;
		}
	}
	MakeLineup ();												/* 整列の位置は作戦の持ち場で決まる。作戦表を持たせたので作り直す（まだ誰も歩いていない） */
	dwCfgLimitMs = g_Match.dwTimeLimitMs;
	dwSimMax = SoccerConfigTune (SOCCERTUNE_SIM_MAX_SEC) * 1000;
	if ((dwMaxSec > 0) && ((DWORD)dwMaxSec * 1000 < dwSimMax)) {
		dwSimMax = (DWORD)dwMaxSec * 1000;						/* 呼び出し側（試し場）の上限のほうが短い */
	}
	dwLimitMs = (dwCfgLimitMs > dwSimMax) ? dwSimMax : dwCfgLimitMs;
	bCapped = (dwCfgLimitMs > dwSimMax);
	g_Match.dwTimeLimitMs = dwLimitMs;
	nMaxTick = (int)(((dwLimitMs / 1000) + SoccerConfigTune (SOCCERTUNE_MATCH_EXTRA_SEC) + SOCCERSIM_TAIL_SEC) * 1000 / SOCCERSIM_TICK_MS);

	/* 地形（描くための）：本番のコートのまわり */
	{
		int nX0 = RealCourt.nX1 - 5, nX1 = RealCourt.nX2 + 5, nY0 = RealCourt.nY1 - 3, nY1 = RealCourt.nY2 + 4;

		if (nX0 < 0) { nX0 = 0; }
		if (nY0 < 0) { nY0 = 0; }
		if (nX1 >= Scope.pMap->nCX) { nX1 = Scope.pMap->nCX - 1; }
		if (nY1 >= Scope.pMap->nCY) { nY1 = Scope.pMap->nCY - 1; }
		strTerrain = "{\"x0\":";
		SimInt (strTerrain, nX0);
		strTerrain += ",\"y0\":";
		SimInt (strTerrain, nY0);
		strTerrain += ",\"rows\":[";
		for (y = nY0; y <= nY1; y ++) {
			std::string strRow;

			for (x = nX0; x <= nX1; x ++) {
				strRow += SoccerCellTerrain ((DWORD)Scope.nMap, x, y) ? '.' : (SoccerBallTerrain ((DWORD)Scope.nMap, x, y) ? 'g' : '#');
			}
			if (y > nY0) {
				strTerrain += ",";
			}
			strTerrain += SimQ (strRow);
		}
		strTerrain += "]}";
	}

	/* 試合を進める */
	SimFrame (strFrames, nFrame ++, 0, 0);
	for (nTick = 1; nTick <= nMaxTick; nTick ++) {
		dwRel = (DWORD)nTick * SOCCERSIM_TICK_MS;
		dwNow = dwBase + dwRel;
		W32SetTimeOverride (TRUE, dwNow);
		g_dwTime = dwNow;
		SoccerMatchProc ();
		if (g_Match.nState == SOCCERSTATE_IDLE) {
			nForced = g_nLastForcedEnd;							/* 強制終了などで片付いた */
			break;
		}
		/* 統計と、片付く前の最後の値 */
		for (t = 0; t < 2; t ++) {
			for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
				PCHARINFO pChar = GetPlayer (t, i);

				if (pChar) {
					int dx = St.anPos[t][i][0] < 0 ? 99 : abs ((int)pChar->dwX - St.anPos[t][i][0]), dy = St.anPos[t][i][1] < 0 ? 99 : abs ((int)pChar->dwY - St.anPos[t][i][1]);

					if (dx + dy == 1) {
						St.anStep[t][i] ++;
					}
					St.anPos[t][i][0] = (int)pChar->dwX;
					St.anPos[t][i][1] = (int)pChar->dwY;
				} else {
					St.anPos[t][i][0] = St.anPos[t][i][1] = -1;
				}
			}
		}
		pBall = FindBall ();
		if (pBall) {
			if ((St.nBallX >= 0) && ((int)pBall->dwX != St.nBallX || (int)pBall->dwY != St.nBallY)) {
				St.nBallMove ++;
			}
			St.nBallX = (int)pBall->dwX;
			St.nBallY = (int)pBall->dwY;
		}
		if ((g_Match.nState == SOCCERSTATE_PLAY) && (g_Match.nPusher >= 0)) {
			St.adwPossess[g_Match.nPusher] += SOCCERSIM_TICK_MS;
		}
		St.anScore[0] = g_Match.anScore[0];		St.anScore[1] = g_Match.anScore[1];
		St.nStall = g_Match.nStall;
		St.nStalemate = g_Match.nStalemateCount;
		St.anPush[0] = g_Match.anPushCount[0];	St.anPush[1] = g_Match.anPushCount[1];
		CopyMemory (St.anAct, g_Match.anActCount, sizeof (St.anAct));
		CopyMemory (St.anReturn, g_anReturnCount, sizeof (St.anReturn));
		CopyMemory (St.anBoard, g_anBoardCount, sizeof (St.anBoard));
		St.dwPlayStart = g_Match.dwPlayStart;
		if (g_Match.dwPlayStart && !dwPlayStartAt) {
			dwPlayStartAt = g_Match.dwPlayStart - dwBase;
		}
		if ((g_Match.nState == SOCCERSTATE_FINISH) && !bFinished) {
			bFinished = true;
			dwFinishAt = dwRel;
		}
		while ((int)(dwRel / SOCCERSIM_FRAME_MS) >= nFrame) {
			SimFrame (strFrames, nFrame ++, 0, 0);
		}
		if (g_Match.nState == SOCCERSTATE_LEAVE) {
			bSeenLeave = true;									/* 退場は記録しない（終わりまでの動きで十分） */
			break;
		}
		if (nFrame >= SOCCERSIM_FRAME_MAX) {
			bTruncated = true;
			break;
		}
	}
	if ((nTick > nMaxTick) && !bFinished) {
		bTruncated = true;										/* 時間内に終わらなかった（通常は matchExtraSec の強制終了が先に働く） */
	}
	(void)bSeenLeave;

	/* 結果の JSON を組み立てる */
	{
		std::string &o = strOut;
		DWORD dwEndRel = (DWORD)(nFrame > 0 ? (nFrame - 1) * SOCCERSIM_FRAME_MS : 0);
		int nWinner = (St.anScore[0] > St.anScore[1]) ? 0 : ((St.anScore[1] > St.anScore[0]) ? 1 : -1);
		DWORD dwDuration = 0;

		if (dwPlayStartAt) {
			DWORD dwUntil = bFinished ? dwFinishAt : dwEndRel;

			dwDuration = (dwUntil > dwPlayStartAt) ? dwUntil - dwPlayStartAt : 0;
		}
		o = "{\"ok\":true,\"seed\":";
		SimInt (o, (long)dwSeed);
		o += ",\"frameMs\":";
		SimInt (o, SOCCERSIM_FRAME_MS);
		o += ",\"court\":{\"x1\":";
		SimInt (o, RealCourt.nX1);
		o += ",\"y1\":";
		SimInt (o, RealCourt.nY1);
		o += ",\"x2\":";
		SimInt (o, RealCourt.nX2);
		o += ",\"y2\":";
		SimInt (o, RealCourt.nY2);
		o += ",\"goalY1\":";
		SimInt (o, RealCourt.nGoalY1);
		o += ",\"goalY2\":";
		SimInt (o, RealCourt.nGoalY2);
		o += ",\"ballX\":";
		SimInt (o, RealCourt.nBallX);
		o += ",\"ballY\":";
		SimInt (o, RealCourt.nBallY);
		o += ",\"gateX\":";
		SimInt (o, RealCourt.nGateX);
		o += ",\"gateY\":";
		SimInt (o, RealCourt.nGateY);
		o += ",\"boards\":[{\"x\":";
		SimInt (o, anBoardX[0]);
		o += ",\"y\":";
		SimInt (o, anBoardY[0]);
		o += "},{\"x\":";
		SimInt (o, anBoardX[1]);
		o += ",\"y\":";
		SimInt (o, anBoardY[1]);
		o += "}],\"map\":";
		o += strTerrain;
		o += "},\"teams\":[";
		for (t = 0; t < 2; t ++) {
			const SOCCERTACTIC *pT = (apSide[t]->nKind == 1) ? &apSide[t]->Tactic : SoccerTacticGet (apSide[t]->nTacticID);

			if (t) {
				o += ",";
			}
			o += "{\"name\":" + SimQ (aTeam[t].strName) + ",\"label\":" + SimQ (apSide[t]->strLabel) + ",\"kind\":" + SimQ (apSide[t]->nKind == 1 ? "tactic" : "base") + ",\"roles\":[";
			for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
				if (i) {
					o += ",";
				}
				o += SimQ ((pT && !pT->aRole.empty ()) ? pT->aRole[((size_t)i < pT->aRole.size ()) ? (size_t)i : pT->aRole.size () - 1] : std::string ());
			}
			o += "]}";
		}
		o += "],\"players\":[";
		for (t = 0; t < 2; t ++) {
			for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
				snprintf (szTmp, sizeof (szTmp), "%s%c", aTeam[t].strName.c_str (), (char)('A' + i));
				if (t || i) {
					o += ",";
				}
				o += SimQ (szTmp);
			}
		}
		o += "],\"frames\":[";
		o += strFrames;
		o += "],\"events\":[";
		for (k = 0; k < (int)Scope.Rec.aEvent.size (); k ++) {
			const SimEvent &E = Scope.Rec.aEvent[k];
			long nAt = (long)(E.dwAt - dwBase);

			if (nAt < 0) {
				nAt = 0;
			}
			if (k) {
				o += ",";
			}
			o += "{\"t\":";
			SimInt (o, nAt);
			o += ",\"kind\":" + SimQ (E.strKind) + ",\"team\":";
			SimInt (o, E.nTeam);
			o += ",\"idx\":";
			SimInt (o, E.nIdx);
			o += ",\"text\":" + SimQ (E.strText);
			if (E.nBalloon > 0) {
				o += ",\"balloon\":";
				SimInt (o, E.nBalloon);
			}
			o += "}";
		}
		o += "],\"result\":{\"score\":[";
		SimInt (o, St.anScore[0]);
		o += ",";
		SimInt (o, St.anScore[1]);
		o += "],\"winner\":";
		SimInt (o, nWinner);
		o += ",\"finished\":";
		o += bFinished ? "true" : "false";
		o += ",\"truncated\":";
		o += bTruncated ? "true" : "false";
		o += ",\"forced\":";
		SimInt (o, nForced);
		o += ",\"capped\":";
		o += bCapped ? "true" : "false";
		o += ",\"playStartMs\":";
		SimInt (o, (long)dwPlayStartAt);
		o += ",\"finishMs\":";
		SimInt (o, (long)(bFinished ? dwFinishAt : dwEndRel));
		o += ",\"durationMs\":";
		SimInt (o, (long)dwDuration);
		o += ",\"limitSec\":";
		SimInt (o, (long)(dwLimitMs / 1000));
		o += ",\"configLimitSec\":";
		SimInt (o, (long)(dwCfgLimitMs / 1000));
		o += "},\"stats\":{\"push\":[";
		SimInt (o, St.anPush[0]);
		o += ",";
		SimInt (o, St.anPush[1]);
		o += "],\"possessionMs\":[";
		SimInt (o, (long)St.adwPossess[0]);
		o += ",";
		SimInt (o, (long)St.adwPossess[1]);
		o += "],\"stalemate\":";
		SimInt (o, St.nStalemate);
		o += ",\"restarts\":";
		SimInt (o, St.nStall);
		o += ",\"ballMoves\":";
		SimInt (o, St.nBallMove);
		o += ",\"ballReturn\":[";
		SimInt (o, St.anReturn[0]);
		o += ",";
		SimInt (o, St.anReturn[1]);
		o += ",";
		SimInt (o, St.anReturn[2]);
		o += "],\"board\":[";
		SimInt (o, St.anBoard[0]);
		o += ",";
		SimInt (o, St.anBoard[1]);
		o += ",";
		SimInt (o, St.anBoard[2]);
		o += "],\"steps\":[";
		for (t = 0; t < 2; t ++) {
			o += (t ? ",[" : "[");
			for (i = 0; i < SOCCER_TEAM_MAX; i ++) {
				if (i) {
					o += ",";
				}
				SimInt (o, St.anStep[t][i]);
			}
			o += "]";
		}
		o += "],\"acts\":[";
		{
			bool bFirst = true;
			int nAct;

			for (nAct = 0; nAct < SACT_MAX; nAct ++) {
				if (St.anAct[0][nAct] || St.anAct[1][nAct]) {
					if (!bFirst) {
						o += ",";
					}
					bFirst = false;
					o += "{\"act\":" + SimQ (SoccerActName (nAct)) + ",\"counts\":[";
					SimInt (o, St.anAct[0][nAct]);
					o += ",";
					SimInt (o, St.anAct[1][nAct]);
					o += "]}";
				}
			}
		}
		o += "]}";
		/* チームの頭脳スクリプトを使ったチームだけ、その記録（命令数・エラー・不正な命令・log）。使っていなければこの項目は出さない（従来の記録と同じ形） */
		if (g_Match.apBrain[0] || g_Match.apBrain[1]) {
			o += ",\"brain\":[";
			for (t = 0; t < 2; t ++) {
				if (t) {
					o += ",";
				}
				if (!g_Match.apBrain[t]) {
					o += "null";
					continue;
				}
				const SOCCERBRAINSTAT &B = g_Match.apBrain[t]->Stat ();

				o += "{\"calls\":";
				SimInt (o, B.nCalls);
				o += ",\"errors\":";
				SimInt (o, B.nErrors);
				o += ",\"badCmds\":";
				SimInt (o, B.nBadCmds);
				o += ",\"insnMax\":";
				SimInt (o, B.nInsnMax);
				o += ",\"insnAvg\":";
				SimInt (o, (B.nCalls > 0) ? (long)(B.dInsnTotal / B.nCalls) : 0);
				o += ",\"memMax\":";
				SimInt (o, B.nMemMax);
				o += ",\"disabled\":";
				o += B.bDisabled ? "true" : "false";
				o += ",\"lastError\":" + SimQ (B.strLastError) + ",\"log\":[";
				for (k = 0; k < (int)B.aLog.size (); k ++) {
					if (k) {
						o += ",";
					}
					o += SimQ (B.aLog[k]);
				}
				o += "]}";
			}
			o += "]";
		}
		o += "}";
	}
	return TRUE;
}
