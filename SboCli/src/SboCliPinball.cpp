/* ========================================================================= */
/* ファイル名：	SboCliPinball.cpp											 */
/* 内容：		ピンボール（台に座って遊ぶ）のクライアント側					 */
/* 作成日：		2026/11/26													 */
/* ========================================================================= */
/*
 * 仕様は docs/pinball.md。物理は common/Pinball.h（サーバーと同じコード）。
 *
 * 本人の台（byMine）：先読み。common/Pinball.h の PinballGame を手元で回し、押した瞬間にフリッパーを動かす。
 *   サーバーの状態が届くたびに、その状態（ステップ数・ボール・速度・フリッパー・ターゲット）から作り直して
 *   （まだサーバーが処理していないキー＝dwAck より後のキーをかけ直す）、今の時刻まで進める。
 *   作り直しでボールの位置が飛ぶ分は、見た目のずれ（nOff）として持ち、1 ステップごとに 15/16 に縮めて少しずつ寄せる。
 *   得点・残り球・ターゲットを決めるのはサーバー（先読みの得点は使わない。穴に落ちたら先読みは止めてサーバーを待つ）。
 * 対戦（ペアの 2 台）：自分の盤は同じ先読み（打ち出しの乱数はサーバーと同じ種・同じ番号）。相手の盤は先読みせず、観戦と同じ補間。
 *   カウントダウン中は操作できないので先読みしない。
 * ほかの人（観戦）：先読みしない。届いた位置を補間して、PINBALL_INTERP_MS だけ遅らせて描く。
 */
#include "stdafx.h"
#include "common/Pinball.h"
#include "Glbldata.h"
#include "common/PinballInfo.h"
#include "SboCliSendCmd.h"
#include "SboCliRecvCmd.h"
#include "SboCliPinball.h"

#define PINBALL_PRED_MAX		(32)		/* 先読みで覚えておく「サーバーがまだ処理していないキー」の数 */
#define PINBALL_PRED_DROP_MS	(2000)		/* これだけ返事が来ないキーは捨てる */
#define PINBALL_INTERP_MS		(150)		/* 観戦：描画を遅らせる時間(ms)（サーバーは約 100ms ごとに送る） */
#define PINBALL_HIST_MAX		(8)
#define PINBALL_OVER_SELF_MS	(3000)		/* 本人のゲームオーバーの表示 */
#define PINBALL_OVER_LOCK_MS	(1500)		/* ゲームオーバー直後、座っているのと同じ扱いにする時間（押していたキーで歩かない） */
#define PINBALL_CAM_MS			(90)		/* 窓がボールに寄る速さ（残りの差が半分以下になるのに約この時間×0.7。小さいほど速い） */
#define PINBALL_SNAP_PX			(24)		/* 作り直しでこれ以上ずれたら、寄せずに飛ばす */
#define PINBALL_SE_GAP_MS		(60)		/* 同じ種類の効果音をこれ以内に重ねて鳴らさない */
#define PINBALL_SKILL_MS		(1500)		/* 「SKILL SHOT +n」を出す時間(ms)（PINBALL_BONUS_MS と同じ）*/
#define PINBALL_BONUS_MS		(1500)		/* 「BALL BONUS n」を出す時間(ms)。サーバーが知らせた（PINBALLSE_BALLBONUS）時から。観戦は絵の遅れ PINBALL_INTERP_MS ぶん遅らせて出し始める */

/* 効果音の割り当て（PINBALLSE_* → 既存の効果音 SOUND_*。新しい音源は作らず、ゲーム内の既存の SE を使う。差し替えはこの表だけ）。
   音は台の位置に関係なく、盤が見える距離にいる人に同じ大きさで鳴る */
static const DWORD s_adwSeSound[PINBALLSE_MAX] = {
	0,
	SOUND_HIT68,		/* PINBALLSE_BUMPER：バンパー（hit68：打撃音の短いもの） */
	SOUND_BOX,			/* PINBALLSE_TARGET：ターゲット（kachi23：宝箱を開けるカチッ） */
	SOUND_PI52,			/* PINBALLSE_AIM：狙い的（pi52：アイテムドロップのピッ） */
	SOUND_SWING14,		/* PINBALLSE_RAMP_IN：ランプに入る（swing14：風を切る音） */
	SOUND_SWING36_B,	/* PINBALLSE_RAMP_OUT：ランプから出る（swing36_b：風を切る音） */
	SOUND_SWING32,		/* PINBALLSE_FLIPPER：フリッパー（swing32：短い素振り） */
	SOUND_ATACKMISS,	/* PINBALLSE_DRAIN：球が落ちた（fm004：ミス） */
	SOUND_PUSH40,		/* PINBALLSE_LAUNCH：打ち出し（push40：押し出す音） */
	0,					/* PINBALLSE_BALLBONUS：音は鳴らさない（画面の「BALL BONUS n」だけ。RecvDataProcPINBALLSE が先に処理する） */
	SOUND_HIT67,		/* PINBALLSE_SLING：スリングショット（hit67：打撃音。バンパーの hit68 とは別の音） */
	0,					/* PINBALLSE_SKILL：音は鳴らさない（画面の「SKILL SHOT +n」だけ。RecvDataProcPINBALLSE が先に処理する） */
};
static DWORD s_adwSeLast[PINBALLSE_MAX];	/* 種類ごとに最後に鳴らした時刻 */

typedef struct _PBPRED {
	DWORD		dwTime;						/* 押した（離した）時刻 */
	DWORD		dwSerial;					/* サーバーへ送ったキーの連番 */
	BYTE		byKey;						/* PINBALLKEY_* */
	int			nHoldMs;					/* LAUNCH_UP の時：押していた時間 */
} PBPRED;

typedef struct _PBSAMPLE {
	DWORD		dwTime;						/* 届いた時刻 */
	int			nX, nY;
	BYTE		byPhase, byAngL, byAngR;
	BYTE		byRamp;						/* ランプの中（普通の球は描かない・補間しない。入口から出口へ運ぶ絵は RampBallFill） */
	BYTE		byRampNo;					/* byRamp の時、どのランプか（0・1） */
	BYTE		byRampLeft;					/* byRamp の時、その標本の時点の残りステップ数（1〜PB_RAMP_STEPS） */
} PBSAMPLE;

#define PBVIEW_FLASH2		(8)			/* PBVIEW::dwFlash2Time の数（PB_FLASH2_* は 5 ビットまで） */

typedef struct _PBVIEW {
	BOOL					bUse;
	CMDPARA_PINBALLSTATE	St;				/* 最後に届いた状態 */
	BOOL					bReplay;		/* リプレイ再生中の台（byIdle に PINBALLIDLE_REPLAY が付いていた。St.byIdle は 0 にして遊んでいる台と同じに扱う） */
	BYTE					byRepSeat;		/* リプレイ再生中の台の、座る場所の案内（元の byIdle の SEAT・FREE） */
	CMDPARA_PINBALLREPLAY	Rep;			/* リプレイの順位・名前・日時 */
	BOOL					bSelect;		/* 盤の選択モード（byIdle に PINBALLIDLE_SELECT が付いていた。St.byIdle は 0 にして遊んでいる台と同じ盤を描くが、先読み・帯は出さない） */
	CMDPARA_PINBALLSELECT	Sel;			/* 選んでいる盤の番号・件数・名前 */
	BOOL					bRepSel;		/* リプレイの流し方の選択モード（byIdle に PINBALLIDLE_REPSEL が付いていた。座らない。盤は待機中の台のまま描き、画面の下に選択の表示を出す） */
	CMDPARA_PINBALLREPSEL	RepSel;			/* 選んでいるリプレイの流し方 */
	PinballShape			Shape;			/* この台の盤の形（状態に付いてきた設定。付いていなければ既定。先読みと描画に使う） */
	PinballTable			Tbl;			/* Shape から作った盤（描画が使う。先読みの Sim は自分の分を持つ） */
	int						nArt;			/* 絵のセット番号（0〜PBI_ART_MAX） */
	DWORD					dwOverTime;		/* 本人のゲームオーバーを受けた時刻（0=なし） */
	int						nBonus;			/* 直近の球ごとのボーナス点（PINBALLSE_BALLBONUS の wValue） */
	int						nSkill;			/* 直近のスキルショットの点（PINBALLSE_SKILL の wValue） */
	DWORD					dwSkillTime;	/* 「SKILL SHOT」を出し始める時刻（0=なし。観戦は受けた時刻＋PINBALL_INTERP_MS） */
	DWORD					dwBonusTime;	/* 「BALL BONUS」を出し始める時刻（0=なし。観戦は受けた時刻＋PINBALL_INTERP_MS） */
	DWORD					dwFlashTime[PB_FLASH_BITS_ALL];	/* 当たった印を受けた時刻（バンパー・ターゲット・狙い的・ランプの入口の順。足した部品の分は後ろ） */
	DWORD					dwFlash2Time[PBVIEW_FLASH2];	/* ロールオーバー（0〜2）・スリングショット（3〜4）の当たった印を受けた時刻（PB_FLASH2_*。盤の形の末尾 byFlash2 から） */
	BYTE					byRollMask, byRollLevel, bySkill;	/* 盤の形の末尾に付いてきたロールオーバーの点灯・倍率の段・スキルショットの状態（付いていなければ 0） */
	DWORD					dwFlashEx, dwTargetsEx;	/* 盤の形の末尾に付いてきた、足した部品の当たった印（PB_FLASH_BITS ビット目以降）・倒れた印（8 ビット目以降）。付いていなければ 0 */
	/* 本人の先読み */
	PinballGame				Sim;			/* 先読みの状態 */
	BOOL					bSim;			/* Sim が使える */
	DWORD					dwSimTime;		/* Sim を最後に進めた時刻 */
	int						nOffX, nOffY;	/* 見た目のずれ（1/256 ドット。描く位置＝Sim の位置＋これ） */
	PBPRED					aPred[PINBALL_PRED_MAX];
	int						nPred;
	BOOL					bCharging;		/* ↓を押している */
	DWORD					dwChargeStart;
	int						nLatMs;			/* サーバーまでの片道の時間の見積もり（ms。返事の最短から） */
	/* 観戦の補間 */
	PBSAMPLE				aHist[PINBALL_HIST_MAX];
	int						nHist;
	/* 窓の縦位置（盤が窓より高い時。クライアントだけで決める） */
	BOOL					bCam;			/* nCamFp が使える */
	int						nCamFp;			/* 窓の上端の盤上の位置（1/256 ドット） */
	DWORD					dwCamTime;
	/* 打ち出しのバネの沈み（見た目だけ。1/256 ドット） */
	int						nSpringFp;
	DWORD					dwSpringTime;
} PBVIEW;
static PBVIEW s_aView[PINBALL_VIEW_MAX];

/* 台NPCの印（dwNpc）で探す。bAlloc なら無ければ作る */
static PBVIEW *ViewFind(DWORD dwNpc, BOOL bAlloc)
{
	int i, nFree = -1;

	for (i = 0; i < PINBALL_VIEW_MAX; i ++) {
		if (s_aView[i].bUse && (s_aView[i].St.dwNpc == dwNpc)) {
			return &s_aView[i];
		}
		if (!s_aView[i].bUse && (nFree < 0)) {
			nFree = i;
		}
	}
	if (!bAlloc) {
		return NULL;
	}
	if (nFree < 0) {
		nFree = 0;
	}
	ZeroMemory ((void *)&s_aView[nFree], sizeof (PBVIEW));
	s_aView[nFree].Shape.SetDefault ();
	s_aView[nFree].Tbl = PinballGetTable ();
	s_aView[nFree].bUse = TRUE;
	s_aView[nFree].nLatMs = 40;
	return &s_aView[nFree];
}

/* 先読みできる台か（座っている本人の、遊んでいる台） */
static BOOL Predictable(const PBVIEW *pView)
{
	return pView->bUse && pView->St.byMine && !pView->St.byIdle && (pView->dwOverTime == 0) &&
		(pView->St.byPhase != PB_PHASE_OVER) && (pView->St.byCount == 0) && !pView->bSelect;		/* 対戦のカウントダウン中は操作できないので先読みしない */
}

/* サーバーの状態から先読み用のゲームを作る */
static void SimFromState(PinballGame *pG, const CMDPARA_PINBALLSTATE &St, const PinballShape &Shape, DWORD dwTargetsEx, BYTE byRollMask, BYTE byRollLevel, BYTE bySkill)
{
	PinballConfig Cfg;

	/* サーバーと同じ設定（球数・ボールセーブ・コンボ・得点。台ごとにサブゲーム情報で決まる）で始める */
	Cfg.nBalls			= St.byBallsMax;
	Cfg.nSaveMs			= (int)St.bySaveSecMax * 1000;
	Cfg.nComboMs		= St.wComboMs;
	Cfg.nScoreBumper	= St.wScoreBumper;
	Cfg.nScoreTarget	= St.wScoreTarget;
	Cfg.nScoreBonus		= St.wScoreBonus;
	pG->Start (&Cfg, &Shape);		/* 盤の形もサーバーと同じ（状態に付いてきた設定） */
	pG->nPhase = St.byPhase;
	pG->nX = St.nBallX;
	pG->nY = St.nBallY;
	pG->nVx = St.sVx;
	pG->nVy = St.sVy;
	if (St.byHeld & PB_HELD_RAMP) {
		/* ランプの中：球は止まっていて、残りステップ数が sVx に入っている（common/TypedefCommon.h） */
		pG->nRamp = (St.sVx > 0) ? ((St.sVx > PB_RAMP_STEPS) ? PB_RAMP_STEPS : St.sVx) : 1;
		pG->nRampNo = (St.byHeld & PB_HELD_RAMP_R) ? 1 : 0;
		pG->nVx = pG->nVy = 0;
	}
	pG->nAngL = St.byAngL;
	pG->nAngR = St.byAngR;
	pG->bRampOk = (St.byCharge & PB_CHARGE_RAMPOK) ? 1 : 0;
	pG->bHoldL = (St.byHeld & 1) ? 1 : 0;
	pG->bHoldR = (St.byHeld & 2) ? 1 : 0;
	pG->nTargetMask = St.byTargets | (dwTargetsEx << 8);		/* 8 ビット目以降（足したターゲット）は盤の形の末尾から */
	pG->dwScore = St.dwScore;
	pG->nBallsLeft = St.byBalls;
	pG->dwStep = St.dwStep;
	/* 対戦（球は減らない・ボールセーブは最初の球だけ・打ち出しの乱数はサーバーと同じ列）。ペアの 2 台で同じ種 */
	pG->bVs = St.byVs ? 1 : 0;
	pG->nSeed = St.dwSeed;
	pG->nLaunchNo = St.byLaunchNo;
	pG->nBallNo = St.byBallNo;
	/* ロールオーバー・スキルショット（版 9。盤の形の末尾。付いていなければ全部 0＝無し） */
	pG->nRollMask = byRollMask;
	pG->nRollLevel = (byRollLevel < PB_ROLL_MULT_MAX) ? byRollLevel : (PB_ROLL_MULT_MAX - 1);
	pG->nSkillLane = (int)(bySkill & 7) - 1;
	pG->bSkillOk = (bySkill & 8) ? 1 : 0;
	pG->bSkillGot = (bySkill & 16) ? 1 : 0;
	pG->bPredict = 1;		/* 穴に落ちたら球を減らさず、サーバーの返事を待つ */
}

/* キーを先読みのゲームへかける */
static void SimApply(PinballGame *pG, const PBPRED &P)
{
	switch (P.byKey) {
	case PINBALLKEY_LEFT_DOWN:		pG->SetFlipper (0, 1);	break;
	case PINBALLKEY_LEFT_UP:		pG->SetFlipper (0, 0);	break;
	case PINBALLKEY_RIGHT_DOWN:		pG->SetFlipper (1, 1);	break;
	case PINBALLKEY_RIGHT_UP:		pG->SetFlipper (1, 0);	break;
	case PINBALLKEY_LAUNCH_UP:		pG->Launch (P.nHoldMs);	break;
	}
}

/* 先読みのゲームを今の時刻まで進める。進んだステップぶん、見た目のずれを縮める */
static void SimAdvance(PBVIEW *pView, DWORD dwNow)
{
	DWORD dwDt = (DWORD)(dwNow - pView->dwSimTime);
	unsigned int dwStepBefore = pView->Sim.dwStep;
	unsigned int n;

	pView->dwSimTime = dwNow;
	if (dwDt == 0) {
		return;
	}
	if (dwDt > 250) {
		dwDt = 250;
	}
	pView->Sim.Update (dwDt);
	for (n = dwStepBefore; n < pView->Sim.dwStep; n ++) {
		pView->nOffX = pView->nOffX * 15 / 16;
		pView->nOffY = pView->nOffY * 15 / 16;
	}
}

/* 状態を受け取った本人の台：サーバーの状態から作り直して、まだ処理されていないキーをかけ直し、今の時刻まで進める */
static void Rebase(PBVIEW *pView, DWORD dwNow)
{
	PinballGame T;
	int i, nKeep = 0, nOldX = 0, nOldY = 0;
	BOOL bOldPlay = FALSE;
	DWORD dwVt;

	/* サーバーが処理したキー（dwAck まで）を捨てる。そのうち一番新しいキーを送ってからの時間で、片道の時間を見積もる */
	for (i = 0; i < pView->nPred; i ++) {
		if (pView->aPred[i].dwSerial <= pView->St.dwAck) {
			int nSample = (int)(dwNow - pView->aPred[i].dwTime) / 2;
			if (nSample < 0) nSample = 0;
			if (nSample > 250) nSample = 250;
			/* 返事は最大 0.1 秒の送信間隔ぶん遅れて届くので、最短を取る（ゆっくり増やして外れ値を戻す） */
			if (nSample < pView->nLatMs) pView->nLatMs = nSample; else pView->nLatMs += 1;
		} else if ((int)(dwNow - pView->aPred[i].dwTime) < PINBALL_PRED_DROP_MS) {
			pView->aPred[nKeep ++] = pView->aPred[i];
		}
	}
	pView->nPred = nKeep;

	if (pView->bSim && (pView->Sim.nPhase == PB_PHASE_PLAY)) {
		SimAdvance (pView, dwNow);
		nOldX = pView->Sim.nX + pView->nOffX;
		nOldY = pView->Sim.nY + pView->nOffY;
		bOldPlay = TRUE;
	}
	SimFromState (&T, pView->St, pView->Shape, pView->dwTargetsEx, pView->byRollMask, pView->byRollLevel, pView->bySkill);
	/* 状態は片道ぶん古い。その時刻から今まで、未処理のキーを時刻どおりにかけながら進める */
	dwVt = dwNow - (DWORD)pView->nLatMs;
	for (i = 0; i < pView->nPred; i ++) {
		const PBPRED &P = pView->aPred[i];
		if ((int)(P.dwTime - dwVt) > 0) {
			T.Update (P.dwTime - dwVt);
			dwVt = P.dwTime;
		}
		SimApply (&T, P);
	}
	if ((int)(dwNow - dwVt) > 0) {
		T.Update (dwNow - dwVt);
	}
	/* 打ち出しを溜めている最中にサーバーが「打ち出せない」状態ならやめる */
	if ((T.nPhase != PB_PHASE_READY) && pView->bCharging && (pView->St.byHeld & 4) == 0 && (pView->nPred == 0)) {
		pView->bCharging = FALSE;
	}
	/* ボールの位置の飛びは、見た目のずれとして持ち、少しずつ縮める */
	pView->nOffX = pView->nOffY = 0;
	if (bOldPlay && (T.nPhase == PB_PHASE_PLAY)) {
		int dx = nOldX - T.nX, dy = nOldY - T.nY;
		if ((abs (dx) < PINBALL_SNAP_PX * PB_FP) && (abs (dy) < PINBALL_SNAP_PX * PB_FP)) {
			pView->nOffX = dx;
			pView->nOffY = dy;
		}
	}
	pView->Sim = T;
	pView->bSim = TRUE;
	pView->dwSimTime = dwNow;
}

/* 状態の直後に付いてきた盤の形（CMDPARA_PINBALLSHAPE）を台に取り込む。付いていない・知らない版なら、既定の形・絵のセット 0。
   古いサーバー（盤の形を知らない）の状態も、これで今までどおりに遊べる */
static void ViewSetShape(PBVIEW *pView, PBYTE pData, DWORD dwDataSize)
{
	PinballShape S;
	int nArt = 0;

	S.SetDefault ();
	pView->dwFlashEx = 0;
	pView->dwTargetsEx = 0;
	pView->byRollMask = pView->byRollLevel = pView->bySkill = 0;
	if (dwDataSize >= sizeof (CMDPARA_PINBALLSTATE) + PINBALLSHAPE_BASE_SIZE) {		/* リプレイの情報が末尾に付く時は、その分を引いた大きさで渡される */
		CMDPARA_PINBALLSHAPE Sh;
		DWORD dwShapeSize = dwDataSize - (DWORD)sizeof (CMDPARA_PINBALLSTATE);

		ZeroMemory (&Sh, sizeof (Sh));
		memcpy (&Sh, pData + sizeof (CMDPARA_PINBALLSTATE), (dwShapeSize < sizeof (Sh)) ? dwShapeSize : sizeof (Sh));
		if (Sh.byVersion == PINBALLSHAPE_VERSION) {
			PinballShapeFromWire (Sh, dwShapeSize, PINBALLSHAPE_AIM_SIZE, PINBALLSHAPE_RAMP_SIZE, PINBALLSHAPE_OFF_SIZE, &S, PINBALLSHAPE_ROLL_SIZE, (DWORD)sizeof (CMDPARA_PINBALLSHAPE));
			nArt = PbiClampInt (Sh.byArt, 0, PBI_ART_MAX);
			if (dwShapeSize >= PINBALLSHAPE_ROLL_SIZE) {		/* 個数を知らない古いサーバーの形には、足した部品の印は付いていない */
				pView->dwFlashEx = Sh.dwFlashEx;
				pView->dwTargetsEx = Sh.dwTargetsEx;
			}
			if (dwShapeSize >= sizeof (CMDPARA_PINBALLSHAPE)) {		/* ロールオーバー・スリングショットを知らないサーバーの形には付いていない（版 9） */
				DWORD dwNow = timeGetTime ();
				int b;

				pView->byRollMask = Sh.byRollMask;
				pView->byRollLevel = Sh.byRollLevel;
				pView->bySkill = Sh.bySkill;
				for (b = 0; b < PBVIEW_FLASH2; b ++) {
					if (Sh.byFlash2 & (1 << b)) {
						pView->dwFlash2Time[b] = dwNow ? dwNow : 1;
					}
				}
			}
		}
	}
	S.Clamp ();
	if (memcmp (&S, &pView->Shape, sizeof (S)) != 0) {
		pView->Shape = S;
		pView->Tbl = PinballTable (&pView->Shape);
	}
	pView->nArt = nArt;
}

/* 効果音を鳴らす（同じ種類は PINBALL_SE_GAP_MS 以内に重ねない）。dwDelayMs は観戦の絵の遅れに合わせる分 */
static void SePlay(BYTE bySe, DWORD dwDelayMs)
{
	DWORD dwNow = timeGetTime ();

	if ((bySe == 0) || (bySe >= PINBALLSE_MAX) || (s_adwSeSound[bySe] >= SOUND_MAX) || (aSoundTbl[s_adwSeSound[bySe]] == NULL)) {
		return;
	}
	if ((s_adwSeLast[bySe] != 0) && ((DWORD)(dwNow - s_adwSeLast[bySe]) < PINBALL_SE_GAP_MS)) {
		return;
	}
	s_adwSeLast[bySe] = dwNow ? dwNow : 1;
	DXAudio.PlaySecoundary (&aSoundTbl[s_adwSeSound[bySe]], dwDelayMs);
}

/* ピンボールの効果音（サーバーから）：その台の盤を持っている（=盤が見える距離にいる）人だけが鳴らす。
   フリッパーの音は、座っている本人には送られない（本人は押した時に SendKey で鳴らす）。本人の台の球の音は、本人の絵が先読みで動くので遅らせず、
   観戦の人は絵を PINBALL_INTERP_MS 遅らせて補間するので、同じだけ遅らせて鳴らす */
void RecvDataProcPINBALLSE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_PINBALLSE pPara = (PCMDPARA_PINBALLSE)pData;
	PBVIEW *pView;

	if (dwDataSize < offsetof (CMDPARA_PINBALLSE, wValue)) {		/* wValue は版 8 で末尾に足した欄。古いサーバーはそれを付けない（0 とみなす） */
		return;
	}
	pView = ViewFind (pPara->dwNpc, FALSE);
	if ((pView == NULL) || pView->St.byIdle || pView->bSelect) {
		return;		/* 盤を持っていない・待機中（リプレイ再生を含む）・選択中は鳴らさない */
	}
	if (pPara->bySe == PINBALLSE_BALLBONUS) {
		/* 球ごとのボーナス：音は鳴らさず（落ちた音は PINBALLSE_DRAIN のまま）、画面の「BALL BONUS n」を約 1.5 秒出す。観戦・対戦相手の盤は絵が PINBALL_INTERP_MS 遅れるので、同じだけ遅らせて出し始める */
		WORD wValue = (dwDataSize >= sizeof (CMDPARA_PINBALLSE)) ? pPara->wValue : 0;
		if (wValue > 0) {
			DWORD dwStart = timeGetTime () + (Predictable (pView) ? 0 : PINBALL_INTERP_MS);
			pView->nBonus = wValue;
			pView->dwBonusTime = dwStart ? dwStart : 1;
			g_bDraw = TRUE;
		}
		return;
	}
	if (pPara->bySe == PINBALLSE_SKILL) {
		/* スキルショット：音は鳴らさず、画面の「SKILL SHOT +n」を約 1.5 秒出す（BALL BONUS と同じ。観戦は絵の遅れに合わせる） */
		WORD wValue = (dwDataSize >= sizeof (CMDPARA_PINBALLSE)) ? pPara->wValue : 0;
		if (wValue > 0) {
			DWORD dwStart = timeGetTime () + (Predictable (pView) ? 0 : PINBALL_INTERP_MS);
			pView->nSkill = wValue;
			pView->dwSkillTime = dwStart ? dwStart : 1;
			g_bDraw = TRUE;
		}
		return;
	}
	SePlay (pPara->bySe, Predictable (pView) ? 0 : PINBALL_INTERP_MS);
}

void RecvDataProcPINBALLSTATE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_PINBALLSTATE pPara = (PCMDPARA_PINBALLSTATE)pData;
	PBVIEW *pView;
	DWORD dwNow = timeGetTime ();
	int i;

	if (dwDataSize < sizeof (CMDPARA_PINBALLSTATE)) {
		return;
	}
	switch (pPara->byKind) {
	case PINBALLSTATE_NONE:
		pView = ViewFind (pPara->dwNpc, FALSE);
		if (pView) {
			pView->bUse = FALSE;
		}
		break;
	case PINBALLSTATE_FULL:
	case PINBALLSTATE_OVER:
		pView = ViewFind (pPara->dwNpc, TRUE);
		memcpy (&pView->St, pData, sizeof (CMDPARA_PINBALLSTATE));
		/* リプレイ再生中の台：末尾の再生の情報を読み、盤の形の有無は残りの大きさで決める。盤は遊んでいる台と同じに扱う（byIdle を 0 にして、座る場所の案内だけ別に持つ） */
		pView->bReplay = FALSE;
		pView->byRepSeat = 0;
		if ((pPara->byKind == PINBALLSTATE_FULL) && (pPara->byIdle & PINBALLIDLE_REPLAY) &&
			(dwDataSize >= sizeof (CMDPARA_PINBALLSTATE) + sizeof (CMDPARA_PINBALLREPLAY))) {
			memcpy (&pView->Rep, pData + dwDataSize - sizeof (CMDPARA_PINBALLREPLAY), sizeof (CMDPARA_PINBALLREPLAY));
			pView->Rep.szName[PINBALLREPLAY_NAME - 1] = 0;
			pView->Rep.szDate[PINBALLREPLAY_DATE - 1] = 0;
			if (pView->Rep.byVersion == PINBALLREPLAY_VERSION) {
				pView->bReplay = TRUE;
				pView->byRepSeat = (BYTE)(pPara->byIdle & (PINBALLIDLE_SEAT | PINBALLIDLE_FREE));
				pView->St.byIdle = 0;
				dwDataSize -= sizeof (CMDPARA_PINBALLREPLAY);
			}
		}
		/* 盤の選択モード：末尾の選択の情報（盤の名前・何番目か）を読む。盤の形・絵は左右で切り替えるたびに状態に付いてくる（ViewSetShape が取り込む）。
		   選択モードの印が無い（古いサーバー・本人以外）状態では、選択モードを抜ける */
		pView->bSelect = FALSE;
		if ((pPara->byKind == PINBALLSTATE_FULL) && (pPara->byIdle & PINBALLIDLE_SELECT) &&
			(dwDataSize >= sizeof (CMDPARA_PINBALLSTATE) + sizeof (CMDPARA_PINBALLSELECT))) {
			memcpy (&pView->Sel, pData + dwDataSize - sizeof (CMDPARA_PINBALLSELECT), sizeof (CMDPARA_PINBALLSELECT));
			pView->Sel.szName[PINBALLSELECT_NAME - 1] = 0;
			if ((pView->Sel.byVersion == PINBALLSELECT_VERSION) && pView->St.byMine) {
				pView->bSelect = TRUE;
				pView->St.byIdle = 0;
				dwDataSize -= sizeof (CMDPARA_PINBALLSELECT);
			}
		}
		/* リプレイの流し方の選択モード：リプレイの情報を外した後の末尾から選択の情報を読む。印が無い（古いサーバー・選び終わった・やめた）状態では選択モードを抜ける */
		pView->bRepSel = FALSE;
		if ((pPara->byKind == PINBALLSTATE_FULL) && (pPara->byIdle & PINBALLIDLE_REPSEL) &&
			(dwDataSize >= sizeof (CMDPARA_PINBALLSTATE) + sizeof (CMDPARA_PINBALLREPSEL))) {
			memcpy (&pView->RepSel, pData + dwDataSize - sizeof (CMDPARA_PINBALLREPSEL), sizeof (CMDPARA_PINBALLREPSEL));
			pView->RepSel.szName[PINBALLREPLAY_NAME - 1] = 0;
			pView->RepSel.szDate[PINBALLREPLAY_DATE - 1] = 0;
			if ((pView->RepSel.byVersion == PINBALLREPSEL_VERSION) && !pView->St.byMine) {
				pView->bRepSel = TRUE;
				dwDataSize -= sizeof (CMDPARA_PINBALLREPSEL);
			}
		}
		pView->St.byIdle = (BYTE)(pView->St.byIdle & ~PINBALLIDLE_REPSEL);
		ViewSetShape (pView, pData, dwDataSize);
		/* 当たった印（光らせる） */
		for (i = 0; i < PB_FLASH_BITS_ALL; i ++) {
			/* 16 ビット目まで（0〜15）は wFlash、17 ビット目〜PB_FLASH_BITS 番目は byHeld の bit3〜（PB_FLASH_HELD_SHIFT）、それより上（足したバンパー・ターゲット）は盤の形の末尾の dwFlashEx */
			BOOL bHit = (i < 16) ? ((pPara->wFlash & (1 << i)) ? TRUE : FALSE) :
				(i < PB_FLASH_BITS) ? ((pPara->byHeld & (1 << (PB_FLASH_HELD_SHIFT + i - 16))) ? TRUE : FALSE) :
				((pView->dwFlashEx & (1u << (i - PB_FLASH_BITS))) ? TRUE : FALSE);
			if (bHit) {
				pView->dwFlashTime[i] = dwNow ? dwNow : 1;
			}
		}
		if (pPara->byKind == PINBALLSTATE_OVER) {
			pView->dwOverTime = dwNow ? dwNow : 1;
			pView->bSim = FALSE;
			pView->nPred = 0;
			pView->bCharging = FALSE;
		} else {
			pView->dwOverTime = 0;
			if (Predictable (pView)) {
				Rebase (pView, dwNow);
			} else {
				pView->bSim = FALSE;
				pView->nPred = 0;
				pView->bCharging = FALSE;
			}
			/* 観戦用の履歴 */
			if (pView->nHist >= PINBALL_HIST_MAX) {
				memmove (&pView->aHist[0], &pView->aHist[1], sizeof (PBSAMPLE) * (PINBALL_HIST_MAX - 1));
				pView->nHist = PINBALL_HIST_MAX - 1;
			}
			pView->aHist[pView->nHist].dwTime = dwNow;
			pView->aHist[pView->nHist].nX = pPara->nBallX;
			pView->aHist[pView->nHist].nY = pPara->nBallY;
			pView->aHist[pView->nHist].byPhase = pPara->byPhase;
			pView->aHist[pView->nHist].byAngL = pPara->byAngL;
			pView->aHist[pView->nHist].byAngR = pPara->byAngR;
			pView->aHist[pView->nHist].byRamp = (BYTE)((pPara->byHeld & PB_HELD_RAMP) ? 1 : 0);
			pView->aHist[pView->nHist].byRampNo = (BYTE)((pPara->byHeld & PB_HELD_RAMP_R) ? 1 : 0);
			pView->aHist[pView->nHist].byRampLeft = (BYTE)((pPara->sVx > 0) ? ((pPara->sVx > PB_RAMP_STEPS) ? PB_RAMP_STEPS : pPara->sVx) : 1);
			pView->nHist ++;
		}
		break;
	default:
		return;
	}
	g_bDraw = TRUE;
}

/* S キーで座れる台：今立っているマスが、台の座る場所（台NPCのマス＋サーバーが送ってきた座る場所）の台NPCのキャラ番号 */
int PinballSeatNpcHere(PCHARINFO pChar)
{
	int i;

	for (i = 0; i < PINBALL_VIEW_MAX; i ++) {
		int nNo;
		PCHARINFO pNpc;

		if (!s_aView[i].bUse || s_aView[i].St.byMine) {
			continue;
		}
		nNo = GetCharNo2 (s_aView[i].St.dwNpc);
		if (nNo < 0) {
			continue;
		}
		pNpc = (PCHARINFO)g_aCharInfo[nNo];
		if ((pNpc == NULL) || (pNpc == pChar)) {
			continue;
		}
		if (((int)pNpc->dwX + s_aView[i].St.cSeatDx == (int)pChar->dwX) && ((int)pNpc->dwY + s_aView[i].St.cSeatDy == (int)pChar->dwY)) {
			return nNo;
		}
	}
	return -1;
}

/* 盤の選択モード中か（本人の台）。リプレイの流し方の選択モードも同じ操作（左右で選ぶ・X で決める）なので含む */
BOOL IsPinballSelecting(void)
{
	PBVIEW *pView;

	if (g_byGameState != GAMESTATE_MOVE) {
		return FALSE;
	}
	pView = NULL;
	for (int i = 0; i < PINBALL_VIEW_MAX; i ++) {
		if (s_aView[i].bUse && ((s_aView[i].St.byMine && s_aView[i].bSelect) || (s_aView[i].bRepSel && !s_aView[i].St.byMine))) {
			pView = &s_aView[i];
		}
	}
	return pView != NULL;
}

/* 席に座って遊んでいるか。ゲームオーバーの直後も PINBALL_OVER_LOCK_MS の間は座っているのと同じ扱い。
   リプレイの流し方の選択モード（座らずに選んでいる間）も同じ扱い（歩かず、キーはここへ送る） */
BOOL IsPinballSeated(void)
{
	int i;

	if (g_byGameState != GAMESTATE_MOVE) {
		return FALSE;
	}
	for (i = 0; i < PINBALL_VIEW_MAX; i ++) {
		if (s_aView[i].bUse && s_aView[i].bRepSel && !s_aView[i].St.byMine) {
			return TRUE;
		}
		if (s_aView[i].bUse && s_aView[i].St.byMine &&
			((s_aView[i].dwOverTime == 0) || ((int)(timeGetTime () - s_aView[i].dwOverTime) < PINBALL_OVER_LOCK_MS))) {
			return TRUE;
		}
	}
	return FALSE;
}

/* 本人の台（座っている台。なければ、リプレイの流し方を選んでいる台） */
static PBVIEW *MyView(void)
{
	int i;

	for (i = 0; i < PINBALL_VIEW_MAX; i ++) {
		if (s_aView[i].bUse && s_aView[i].St.byMine) {
			return &s_aView[i];
		}
	}
	for (i = 0; i < PINBALL_VIEW_MAX; i ++) {
		if (s_aView[i].bUse && s_aView[i].bRepSel) {
			return &s_aView[i];
		}
	}
	return NULL;
}

/* キーを送って、先読みにもかける */
static void SendKey(PBVIEW *pView, BYTE byKey)
{
	PBPRED P;
	DWORD dwNow = timeGetTime ();

	ZeroMemory (&P, sizeof (P));
	P.dwTime = dwNow;
	P.byKey = byKey;
	if ((byKey == PINBALLKEY_LAUNCH_UP) && pView->bCharging) {
		P.nHoldMs = (int)(dwNow - pView->dwChargeStart);
	}
	P.dwSerial = SendCmdPINBALLKEY (byKey);
	if (byKey == PINBALLKEY_LEAVE) {
		return;
	}
	if (((byKey == PINBALLKEY_LEFT_DOWN) || (byKey == PINBALLKEY_RIGHT_DOWN)) && Predictable (pView)) {
		SePlay (PINBALLSE_FLIPPER, 0);		/* 本人のフリッパーの音は押した時にすぐ鳴らす（サーバーは本人には送らない） */
	}
	if (byKey == PINBALLKEY_LAUNCH_DOWN) {
		/* 溜め始め（打ち出しレーンで待っている時だけ。サーバーへは常に送る） */
		if (pView->bSim && (pView->Sim.nPhase == PB_PHASE_READY)) {
			pView->bCharging = TRUE;
			pView->dwChargeStart = dwNow;
		}
	}
	if (pView->bSim && Predictable (pView)) {
		SimAdvance (pView, dwNow);
		if (byKey == PINBALLKEY_LAUNCH_UP) {
			if (!pView->bCharging || (pView->Sim.nPhase != PB_PHASE_READY)) {
				pView->bCharging = FALSE;
				return;		/* 打ち出さない（溜めていない・レーンに球がない）。サーバーも同じ判断 */
			}
			pView->bCharging = FALSE;
		}
		SimApply (&pView->Sim, P);
		if (pView->nPred >= PINBALL_PRED_MAX) {
			memmove (&pView->aPred[0], &pView->aPred[1], sizeof (PBPRED) * (PINBALL_PRED_MAX - 1));
			pView->nPred = PINBALL_PRED_MAX - 1;
		}
		pView->aPred[pView->nPred ++] = P;
	}
	g_bDraw = TRUE;
}

/* 座っている間のキー処理。左右（と X・Z）＝フリッパー、下＝打ち出し、ESC＝席を立つ。押した時・離した時だけ送る。
   盤の選択モード中は、← ＝前の盤・→ ＝次の盤・X ＝開始（押した時だけ送る）・ESC ＝席を立つ。フリッパーのキーは送らない */
void PinballKeyPoll(const BYTE *abyKeyState)
{
	static BOOL s_bL, s_bR, s_bD, s_bEsc, s_bX, s_bSelPrev;
	PBVIEW *pView = MyView ();
	BOOL bL, bR, bD, bEsc;

	/* 座っていなければ、押している状態を忘れる（次に座った時に押しっぱなしでも押した扱いにする） */
	if (pView == NULL) {
		s_bL = s_bR = s_bD = s_bEsc = s_bX = s_bSelPrev = FALSE;
		return;
	}
	/* 盤の選択モード・リプレイの流し方の選択モード（どちらも同じ操作）：押した瞬間だけ切り替え・決定を送る。モードが変わった時は、押しっぱなしのキーを新しい押下にしない
	   （X で始めた直後に押したままの X が左フリッパーを上げない・選択モードに入る時に押していた左右で盤が動かない） */
	BOOL bSelecting = (pView->bSelect || pView->bRepSel) ? TRUE : FALSE;

	if (bSelecting != s_bSelPrev) {
		s_bSelPrev = bSelecting;
		s_bL = ((abyKeyState[VK_LEFT] & 0x80) || (abyKeyState['X'] & 0x80)) ? TRUE : FALSE;
		s_bR = (abyKeyState[VK_RIGHT] & 0x80) ? TRUE : FALSE;
		s_bD = (abyKeyState[VK_DOWN] & 0x80) ? TRUE : FALSE;
		s_bEsc = (abyKeyState[VK_ESCAPE] & 0x80) ? TRUE : FALSE;
		s_bX = (abyKeyState['X'] & 0x80) ? TRUE : FALSE;
		if (bSelecting) {
			s_bL = (abyKeyState[VK_LEFT] & 0x80) ? TRUE : FALSE;
		}
		return;
	}
	if (bSelecting) {
		BOOL bSelL = (abyKeyState[VK_LEFT] & 0x80) ? TRUE : FALSE;
		BOOL bSelR = (abyKeyState[VK_RIGHT] & 0x80) ? TRUE : FALSE;
		BOOL bSelX = (abyKeyState['X'] & 0x80) ? TRUE : FALSE;
		BOOL bSelEsc = (abyKeyState[VK_ESCAPE] & 0x80) ? TRUE : FALSE;

		if (bSelEsc && !s_bEsc) {
			SendKey (pView, PINBALLKEY_LEAVE);
		} else if (bSelX && !s_bX) {
			SendKey (pView, PINBALLKEY_SELECT_START);
		} else if (bSelL && !s_bL) {
			SendKey (pView, PINBALLKEY_SELECT_PREV);
		} else if (bSelR && !s_bR) {
			SendKey (pView, PINBALLKEY_SELECT_NEXT);
		}
		s_bL = bSelL; s_bR = bSelR; s_bX = bSelX; s_bEsc = bSelEsc;
		s_bD = (abyKeyState[VK_DOWN] & 0x80) ? TRUE : FALSE;
		return;
	}
	s_bX = (abyKeyState['X'] & 0x80) ? TRUE : FALSE;
	/* X ＝ 左フリッパー（左手）・→ ＝ 右フリッパー（右手）。← も左（Z は使わない）。左右同時押しは両方上がる。
	   スマホの決定ボタンは、ピンボールの席の間だけ → を送る（web/shell/sbocli.html の padTarget） */
	bL = ((abyKeyState[VK_LEFT] & 0x80) || (abyKeyState['X'] & 0x80)) ? TRUE : FALSE;
	bR = (abyKeyState[VK_RIGHT] & 0x80) ? TRUE : FALSE;
	bD = (abyKeyState[VK_DOWN] & 0x80) ? TRUE : FALSE;
	bEsc = (abyKeyState[VK_ESCAPE] & 0x80) ? TRUE : FALSE;
	/* ゲームオーバー後の少しの間（座っている扱いのまま）は何も送らない */
	if (pView->dwOverTime != 0) {
		s_bL = bL; s_bR = bR; s_bD = bD; s_bEsc = bEsc;
		return;
	}
	if (bEsc && !s_bEsc) {
		SendKey (pView, PINBALLKEY_LEAVE);
	}
	if (bL != s_bL) {
		SendKey (pView, bL ? PINBALLKEY_LEFT_DOWN : PINBALLKEY_LEFT_UP);
	}
	if (bR != s_bR) {
		SendKey (pView, bR ? PINBALLKEY_RIGHT_DOWN : PINBALLKEY_RIGHT_UP);
	}
	if (bD != s_bD) {
		SendKey (pView, bD ? PINBALLKEY_LAUNCH_DOWN : PINBALLKEY_LAUNCH_UP);
	}
	s_bL = bL; s_bR = bR; s_bD = bD; s_bEsc = bEsc;
}

/* ランプの中の球を、入口から出口へ運ぶ途中の位置に置く（描画だけ。物理の球の位置・先読み・補間は変えない）。
   nLeft は残りステップ数（PB_RAMP_STEPS で入口・0 で出口）。入口は球の止まっている位置（nEntX/Y）、出口は盤の形のランプの出口。
   位置はゆるやかに加減速（smoothstep）し、持ち上がりは途中で最大の放物線にする（入口と出口で 0） */
static void RampBallFill(const PBVIEW *pView, PPINBALLDRAW pOut, int nRampNo, int nEntX, int nEntY, int nLeft)
{
	const PinballShape &Sh = pView->Shape;
	int nProg, nSm, nExX, nExY;

	if ((nRampNo < 0) || (nRampNo >= PB_RAMPS)) {
		return;
	}
	nLeft = PbiClampInt (nLeft, 0, PB_RAMP_STEPS);
	nProg = (PB_RAMP_STEPS - nLeft) * 1000 / PB_RAMP_STEPS;		/* 進み具合（0〜1000） */
	nSm = nProg * nProg * (3000 - 2 * nProg) / 1000000;			/* smoothstep（0〜1000） */
	nExX = PbX (Sh.aRampOx[nRampNo]);
	nExY = PbY (Sh.aRampOy[nRampNo]);
	pOut->nBallX = nEntX + (int)((long long)(nExX - nEntX) * nSm / 1000);
	pOut->nBallY = nEntY + (int)((long long)(nExY - nEntY) * nSm / 1000);
	pOut->nRampLift = 5 * 4 * nProg * (1000 - nProg) / 1000000;	/* 最大 5 ドット */
	pOut->bRampBall = TRUE;
}

/* 観戦：描画を遅らせた時刻のボール位置を補間する */
static void Interpolate(PBVIEW *pView, DWORD dwNow, PPINBALLDRAW pOut)
{
	DWORD dwRt = dwNow - PINBALL_INTERP_MS;
	int i, nOld = -1;

	pOut->bBallShow = FALSE;
	pOut->nAngL = pView->St.byAngL;
	pOut->nAngR = pView->St.byAngR;
	if (pView->nHist == 0) {
		return;
	}
	/* dwRt 以前で一番新しい標本 */
	for (i = 0; i < pView->nHist; i ++) {
		if ((int)(pView->aHist[i].dwTime - dwRt) <= 0) {
			nOld = i;
		}
	}
	if (nOld < 0) {
		nOld = 0;		/* まだ遅らせた時刻に届いていない：一番古い標本のまま */
	}
	pOut->nAngL = pView->aHist[nOld].byAngL;
	pOut->nAngR = pView->aHist[nOld].byAngR;
	pOut->nBallX = pView->aHist[nOld].nX;
	pOut->nBallY = pView->aHist[nOld].nY;
	pOut->bBallShow = ((pView->aHist[nOld].byPhase == PB_PHASE_PLAY) || (pView->aHist[nOld].byPhase == PB_PHASE_READY)) && !pView->aHist[nOld].byRamp;		/* ランプの中の球は描かない */
	if (pView->aHist[nOld].byRamp && (pView->aHist[nOld].byPhase == PB_PHASE_PLAY)) {
		/* ランプの中：標本の時点の残りステップ数から、経過した時間ぶん減らして進み具合を出す（出口から出る時はサーバーが知らせないので、0 で止めて次の標本を待つ） */
		int nElapsed = ((int)(dwRt - pView->aHist[nOld].dwTime) > 0) ? (int)(dwRt - pView->aHist[nOld].dwTime) * PB_STEP_HZ / 1000 : 0;
		RampBallFill (pView, pOut, pView->aHist[nOld].byRampNo, pView->aHist[nOld].nX, pView->aHist[nOld].nY, (int)pView->aHist[nOld].byRampLeft - nElapsed);
	}
	if ((nOld + 1 < pView->nHist) && (pView->aHist[nOld].byPhase == PB_PHASE_PLAY) && (pView->aHist[nOld + 1].byPhase == PB_PHASE_PLAY) &&
		!pView->aHist[nOld].byRamp && !pView->aHist[nOld + 1].byRamp) {
		const PBSAMPLE &A = pView->aHist[nOld], &B = pView->aHist[nOld + 1];
		int nSpan = (int)(B.dwTime - A.dwTime), nT = (int)(dwRt - A.dwTime);
		int dx = B.nX - A.nX, dy = B.nY - A.nY;
		/* 近い時だけ補間（壁で跳ねた・飛んだ時は新しい方へ） */
		if ((nSpan > 0) && (nT > 0) && (abs (dx) < 40 * PB_FP) && (abs (dy) < 40 * PB_FP)) {
			if (nT > nSpan) nT = nSpan;
			pOut->nBallX = A.nX + (int)((long long)dx * nT / nSpan);
			pOut->nBallY = A.nY + (int)((long long)dy * nT / nSpan);
		}
	}
	g_bDraw = TRUE;	/* 補間のため、見えている間は描き続ける */
}

/* 窓の縦位置：ボールを窓の中央に置く位置へ、滑らかに寄る。bFollow が FALSE（待機中・打ち出し前・穴に落ちて返事待ち）なら下端
   ボールの位置は、本人は先読み・観戦者は補間した位置（pOut->nBallY）なので、同じ式で決まる */
static void CamUpdate(PBVIEW *pView, PPINBALLDRAW pOut, DWORD dwNow, BOOL bFollow)
{
	const int nBottom = PB_YOFS * PB_FP;
	int nTarget = nBottom;

	if (bFollow) {
		nTarget = pOut->nBallY - PB_VIEW_H * PB_FP / 2;
		if (nTarget < 0) nTarget = 0;
		if (nTarget > nBottom) nTarget = nBottom;
	}
	if (!pView->bCam) {
		pView->nCamFp = nTarget;
		pView->bCam = TRUE;
	} else {
		int nDt = (int)(dwNow - pView->dwCamTime);
		if (nDt < 0) nDt = 0;
		if (nDt > 200) nDt = 200;
		pView->nCamFp += (int)((long long)(nTarget - pView->nCamFp) * nDt / (nDt + PINBALL_CAM_MS));
	}
	pView->dwCamTime = dwNow;
	if (abs (pView->nCamFp - nTarget) > PB_FP / 2) {
		g_bDraw = TRUE;		/* 寄っている間は描き続ける */
	}
	pOut->nCamY = (pView->nCamFp + PB_FP / 2) / PB_FP;
	if (pOut->nCamY < 0) pOut->nCamY = 0;
	if (pOut->nCamY > PB_YOFS) pOut->nCamY = PB_YOFS;
}

/* 差し替え絵を読む（絵のセット番号ごとに、初めて使う時に 1 回だけ。0=pinball_bg・pinball_parts、1〜=pinball_bg<番号>・pinball_parts<番号>。
   リソースが無い・形式違い・大きさ違いなら、その番号は使わず 0 番へ、0 番も使えなければ図形で描く） */
extern void ReadGrpData2(LPSTR pszName, CImg32 **pDib, int nSize);	/* SboCliMain.cpp */

typedef struct _PBART {
	int			nState;				/* 0=未読み込み・1=使える・2=使わない */
	CImg32		*pBg, *pParts;
	BOOL		bSpring;			/* 部品シートにバネの絵がある */
} PBART;
static PBART s_aArt[PBI_ART_MAX + 1];

/* 部品シートの四角（x,y,w,h）に、透明（黒）でないドットが 1 つでもあるか */
static BOOL ArtCellUsed(CImg32 *pImg, int x, int y, int w, int h)
{
	int i, j;

	for (j = y; j < y + h; j ++) {
		PDWORD pRow = (PDWORD)(pImg->GetBits () + (size_t)(pImg->Height () - 1 - j) * pImg->Width () * 4);
		for (i = x; i < x + w; i ++) {
			if (pRow[i] & 0x00FFFFFF) {
				return TRUE;
			}
		}
	}
	return FALSE;
}

/* 番号 nArt の絵を（まだなら）読む。使えれば TRUE */
static BOOL ArtLoad(int nArt)
{
	PBART &A = s_aArt[nArt];

	if (A.nState == 0) {
		char szBg[32], szParts[32];

		A.nState = 2;
		if (nArt == 0) {
			strcpy (szBg, "IDP_PINBALL_BG");
			strcpy (szParts, "IDP_PINBALL_PARTS");
		} else {
			sprintf (szBg, "IDP_PINBALL_BG%d", nArt);
			sprintf (szParts, "IDP_PINBALL_PARTS%d", nArt);
		}
		ReadGrpData2 (szBg, &A.pBg, 1);
		ReadGrpData2 (szParts, &A.pParts, 1);
		if (A.pBg && A.pParts && (A.pBg->Width () == PB_W) && (A.pBg->Height () == PB_H) &&
			(A.pParts->Width () >= PBART_PARTS_W) && (A.pParts->Height () >= PBART_PARTS_H)) {
			A.nState = 1;
			A.bSpring = ArtCellUsed (A.pParts, PBART_SPRING_X, PBART_SPRING_HEAD_Y, PBART_SPRING_HEAD_W, PBART_SPRING_HEAD_H) &&
				ArtCellUsed (A.pParts, PBART_SPRING_X, PBART_SPRING_COIL_Y, PBART_SPRING_COIL_W, PBART_SPRING_COIL_H);
		}
	}
	return (A.nState == 1) ? TRUE : FALSE;
}

/* 使う絵の番号（nArt が使えればそれ、使えなければ 0 番。どちらも使えなければ -1＝図形） */
static int ArtResolve(int nArt)
{
	if ((nArt < 0) || (nArt > PBI_ART_MAX)) {
		nArt = 0;
	}
	if (ArtLoad (nArt)) {
		return nArt;
	}
	if ((nArt != 0) && ArtLoad (0)) {
		return 0;
	}
	return -1;
}

BOOL GetPinballArt(int nArt, CImg32 **ppBg, CImg32 **ppParts)
{
	int n = ArtResolve (nArt);

	if (n < 0) {
		return FALSE;
	}
	*ppBg = s_aArt[n].pBg;
	*ppParts = s_aArt[n].pParts;
	return TRUE;
}

BOOL PinballArtHasSpring(int nArt)
{
	int n = ArtResolve (nArt);

	return (n >= 0) && s_aArt[n].bSpring;
}

/* 打ち出しのバネの沈み（見た目だけ。物理・サーバーは関係ない）。
   球が待っていて↓で溜めている間は、溜め量（nCharge 0〜100）に応じて沈む。観戦者の nCharge は約 0.1 秒ごとの段なので、沈むほうは
   少しずつ追いかけて滑らかにする。離したら PBART_SPRING_BACK_MS で元まで戻る（球は元の待機位置から出ていく） */
static void SpringUpdate(PBVIEW *pView, PPINBALLDRAW pOut, DWORD dwNow, BOOL bReady)
{
	const int nMax = PBART_SPRING_DEPTH * PB_FP;
	int nTarget = 0, nDt = (int)(dwNow - pView->dwSpringTime);

	if (nDt < 0) nDt = 0;
	if (nDt > 200) nDt = 200;
	if (bReady && (pOut->nCharge > 0)) {
		nTarget = nMax * pOut->nCharge / 100;
	}
	if (nTarget >= pView->nSpringFp) {
		/* 沈む：溜め切るまでの時間（PB_CHARGE_MS）の半分ほどの速さまで。自分の押した瞬間はすぐ沈み始める */
		int nStep = (int)((long long)nMax * nDt * 2 / PB_CHARGE_MS) + PB_FP / 2;
		pView->nSpringFp = min (nTarget, pView->nSpringFp + nStep);
	} else {
		pView->nSpringFp = max (nTarget, pView->nSpringFp - (int)((long long)nMax * nDt / PBART_SPRING_BACK_MS));
	}
	pView->dwSpringTime = dwNow;
	if (pView->nSpringFp != nTarget) {
		g_bDraw = TRUE;
	}
	pOut->nSpring = (pView->nSpringFp + PB_FP / 2) / PB_FP;
	pOut->bBallReady = bReady;
}

BOOL GetPinballView(int nIdx, PPINBALLDRAW pOut)
{
	PBVIEW *pView;
	DWORD dwNow = timeGetTime ();
	int i;
	BOOL bPlay = FALSE, bReady = FALSE, bRamp = FALSE;

	if ((nIdx < 0) || (nIdx >= PINBALL_VIEW_MAX) || (g_byGameState != GAMESTATE_MOVE)) {
		return FALSE;
	}
	pView = &s_aView[nIdx];
	if (!pView->bUse) {
		return FALSE;
	}
	/* 返事の来ない先読みのキーは捨てる（サーバーが取り合わなかったキー） */
	if (pView->nPred > 0) {
		while ((pView->nPred > 0) && ((int)(dwNow - pView->aPred[0].dwTime) >= PINBALL_PRED_DROP_MS)) {
			memmove (&pView->aPred[0], &pView->aPred[1], sizeof (PBPRED) * (pView->nPred - 1));
			pView->nPred --;
		}
	}
	/* 本人のゲームオーバーの表示を終える（ほかの人と同じ待機中の台にする） */
	if (pView->dwOverTime != 0) {
		if ((int)(dwNow - pView->dwOverTime) >= PINBALL_OVER_SELF_MS) {
			pView->dwOverTime = 0;
			pView->St.byMine = 0;
			pView->St.byIdle = PINBALLIDLE_ON;
			pView->St.byOver = 0;
		} else {
			g_bDraw = TRUE;
		}
	}
	ZeroMemory (pOut, sizeof (PINBALLDRAW));
	pOut->St = pView->St;
	pOut->pTbl = &pView->Tbl;
	pOut->nArt = pView->nArt;
	pOut->nTargetMask = pView->St.byTargets | (pView->dwTargetsEx << 8);
	pOut->bOver = (pView->dwOverTime != 0) || (pView->St.byOver != 0);
	if (pView->bSelect && pView->St.byMine) {
		pOut->bSelect = TRUE;
		pOut->nSelIndex = pView->Sel.byIndex;
		pOut->nSelCount = pView->Sel.byCount;
		pOut->bSelMark = (pView->Sel.byFlag & PINBALLSELECT_MARK) ? TRUE : FALSE;
		memcpy (pOut->szSelName, pView->Sel.szName, sizeof (pOut->szSelName));
	}
	if (pView->bRepSel && !pView->St.byMine) {
		pOut->bRepSel = TRUE;
		pOut->RepSel = pView->RepSel;
	}
	if (pView->bReplay) {
		/* リプレイ：最後の盤面を残す。座る場所に立っている人には GAME OVER の代わりに INSERT COIN の案内を出す */
		pOut->bReplay = TRUE;
		pOut->bySeatHint = pView->byRepSeat;
		pOut->nReplayRank = pView->Rep.byRank;
		memcpy (pOut->szReplayName, pView->Rep.szName, sizeof (pOut->szReplayName));
		memcpy (pOut->szReplayDate, pView->Rep.szDate, sizeof (pOut->szReplayDate));
		if (pView->byRepSeat) {
			pOut->bOver = FALSE;
		}
	}
	for (i = 0; i < PBVIEW_FLASH2; i ++) {
		pOut->dwFlash2Age[i] = pView->dwFlash2Time[i] ? (DWORD)(dwNow - pView->dwFlash2Time[i]) : 0xFFFFFFFF;
		if (pOut->dwFlash2Age[i] < PINBALL_FLASH_MS) {
			g_bDraw = TRUE;
		}
	}
	pOut->nRollMask = pView->byRollMask;
	pOut->nRollLevel = (pView->byRollLevel < PB_ROLL_MULT_MAX) ? pView->byRollLevel : (PB_ROLL_MULT_MAX - 1);
	pOut->nSkillLane = (int)(pView->bySkill & 7) - 1;
	pOut->bSkillOk = (pView->bySkill & 8) ? TRUE : FALSE;
	for (i = 0; i < PB_FLASH_BITS_ALL; i ++) {
		pOut->dwFlashAge[i] = pView->dwFlashTime[i] ? (DWORD)(dwNow - pView->dwFlashTime[i]) : 0xFFFFFFFF;
		if (pOut->dwFlashAge[i] < PINBALL_FLASH_MS) {
			g_bDraw = TRUE;
		}
	}
	/* スキルショット（出し始める時刻から PINBALL_SKILL_MS の間だけ nSkill に入れる） */
	if (pView->dwSkillTime != 0) {
		int nAge = (int)(dwNow - pView->dwSkillTime);
		if (nAge < PINBALL_SKILL_MS) {
			g_bDraw = TRUE;
			if (nAge >= 0) {
				pOut->nSkill = pView->nSkill;
			}
		} else {
			pView->dwSkillTime = 0;
		}
	}
	/* 球ごとのボーナス（出し始める時刻から PINBALL_BONUS_MS の間だけ nBonus に入れる。出し始める前は 0 のまま、描き続ける） */
	if (pView->dwBonusTime != 0) {
		int nAge = (int)(dwNow - pView->dwBonusTime);
		if (nAge < PINBALL_BONUS_MS) {
			g_bDraw = TRUE;
			if (nAge >= 0) {
				pOut->nBonus = pView->nBonus;
			}
		} else {
			pView->dwBonusTime = 0;
		}
	}
	if (pView->St.byIdle || (pView->dwOverTime != 0)) {
		pOut->bBallShow = FALSE;
		if (pView->St.byIdle) {
			pView->bCam = FALSE;		/* 待機中の台は下端を映す（次に遊ぶ時も下端から） */
		}
		pView->nSpringFp = 0;
		CamUpdate (pView, pOut, dwNow, FALSE);
		return TRUE;
	}
	if (Predictable (pView) && pView->bSim) {
		SimAdvance (pView, dwNow);
		pOut->nBallX = pView->Sim.nX + pView->nOffX;
		pOut->nBallY = pView->Sim.nY + pView->nOffY;
		pOut->bBallShow = ((pView->Sim.nPhase == PB_PHASE_PLAY) || (pView->Sim.nPhase == PB_PHASE_READY)) && (pView->Sim.nRamp == 0);		/* ランプの中の球は描かない */
		bPlay = (pView->Sim.nPhase == PB_PHASE_PLAY);
		bReady = (pView->Sim.nPhase == PB_PHASE_READY);
		bRamp = (pView->Sim.nRamp > 0);
		if (bRamp) {
			pOut->nInRamp = pView->Sim.nRampNo + 1;
			RampBallFill (pView, pOut, pView->Sim.nRampNo, pView->Sim.nX + pView->nOffX, pView->Sim.nY + pView->nOffY, pView->Sim.nRamp);
		}
		pOut->nAngL = pView->Sim.nAngL;
		pOut->nAngR = pView->Sim.nAngR;
		pOut->nTargetMask = pView->Sim.nTargetMask;
		pOut->nRollMask = pView->Sim.nRollMask;		/* ロールオーバー・倍率・スキルショットも先読みの分（本人の絵はすぐ変わる） */
		pOut->nRollLevel = pView->Sim.nRollLevel;
		pOut->nSkillLane = pView->Sim.bSkillOk ? pView->Sim.nSkillLane : -1;
		pOut->bSkillOk = pView->Sim.bSkillOk ? TRUE : FALSE;
		pOut->nCharge = pView->bCharging ? PinballGame::ChargePercent ((int)(dwNow - pView->dwChargeStart)) : 0;
		g_bDraw = TRUE;		/* 先読みの動きを描き続ける */
	} else {
		Interpolate (pView, dwNow, pOut);
		pOut->nCharge = (pView->St.byHeld & 4) ? (pView->St.byCharge & ~PB_CHARGE_RAMPOK) : 0;
		bPlay = (pView->St.byPhase == PB_PHASE_PLAY);
		bReady = (pView->St.byPhase == PB_PHASE_READY);
		bRamp = (pView->St.byHeld & PB_HELD_RAMP) ? TRUE : FALSE;
		if (bRamp) pOut->nInRamp = (pView->St.byHeld & PB_HELD_RAMP_R) ? 2 : 1;
	}
	if (bReady) {
		/* 打ち出す前は、次の球で光らせるレーンを出す（打ち出した回数から決まる。サーバー・先読みと同じ PbSkillLane） */
		BOOL bSim = Predictable (pView) && pView->bSim;
		int nLane = PbSkillLane (pView->Tbl, bSim ? pView->Sim.nLaunchNo : (int)pView->St.byLaunchNo);
		BOOL bGot = bSim ? (pView->Sim.bSkillGot ? TRUE : FALSE) : ((pView->bySkill & 16) ? TRUE : FALSE);

		pOut->nSkillLane = (nLane >= 0 && !bGot) ? nLane : -1;
		pOut->bSkillOk = (pOut->nSkillLane >= 0) ? TRUE : FALSE;
	}
	if (pOut->bSkillOk && (pOut->nSkillLane >= 0) && !pView->St.byIdle) {
		g_bDraw = TRUE;		/* 光るレーンの点滅 */
	}
	SpringUpdate (pView, pOut, dwNow, bReady);
	CamUpdate (pView, pOut, dwNow, (pOut->bBallShow || bRamp) && bPlay);		/* ランプの中（球を描かない間）も窓は球の位置のまま */
	return TRUE;
}
