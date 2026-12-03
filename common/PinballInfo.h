/* ========================================================================= */
/* ファイル名：	PinballInfo.h												 */
/* 概要：		ピンボールのサブゲーム情報（SUBGAME_PINBALLINFO / INFOSAVE）の既定値・範囲の丸め */
/*				サーバー・管理者ウィンドウ・データ API で共通。ゲームの中身は common/Pinball.h	 */
/* 日付：		2026/11/27													 */
/* ========================================================================= */
/*
 * INFO と INFOSAVE は同じ並びの別の構造体なので、どちらにも使えるようテンプレートにしてある。
 * 部品の個数（バンパー・ターゲット。配列の先頭の個数ぶんだけ使う。足した分は Ex の配列）は版 8 で足した（保存データに無い古いデータは既定の個数＝バンパー 9・ターゲット 6）。
 * 盤の形（バンパー・ターゲットの配置と物理）と絵のセット番号は版 3 で足した。狙い的（中段の的 2 つ）の配置は版 5、ランプ（入口・出口・出口の速さ 2 組）は版 6、使わない部品のビットマスク（dwPartsOff。PB_OFF_*）は版 7 で足した（保存データに無い古いデータは既定の値＝0＝全部使う）。既定値・範囲は common/Pinball.h の PinballShape（既定は今までの定数・配置）。
 * 既定値は、サブゲーム情報にする前のピンボールの定数と同じ（球 3・ボールセーブ 8 秒・100/300/1000 点・コンボ 2 秒・盤 -2,-6・席 0,+1・帯は右・無料）。
 */

#pragma once

#include "Pinball.h"
#include <stdio.h>

#define PBI_COIN_MAX		(99)		/* コインの必要枚数の上限 */
#define PBI_SAVE_SEC_MAX	(PB_CFG_MS_MAX / 1000)
#define PBI_ART_MAX			(9)			/* 絵のセット番号の上限（0〜9。0=pinball_bg.png・pinball_parts.png） */

static inline int PbiClampInt(int n, int nMin, int nMax)
{
	return (n < nMin) ? nMin : (n > nMax) ? nMax : n;
}

/* 盤の形（PinballShape）にする。範囲に丸めた値になる。INFO・INFOSAVE のどちらにも使える */
template<class T> static inline void PinballInfoToShape(const T *p, PinballShape *pS)
{
	int i;

	pS->nGravity = p->wGravity;		pS->nEWall = p->wEWall;			pS->nEArch = p->wEArch;
	pS->nETarget = p->wETarget;		pS->nEBumper = p->wEBumper;		pS->nEFlipper = p->wEFlipper;
	pS->nBumperKick = p->wBumperKick;	pS->nFlipPower = p->wFlipPower;	pS->nLaunchPct = p->wLaunchPct;
	pS->nVMax = p->wVMax;
	pS->nBumpers = p->byBumperCount;
	pS->nTargets = p->byTargetCount;
	for (i = 0; i < PB_SHAPE_BUMPERS; i ++) {
		pS->aBumperX[i] = p->awBumperX[i];
		pS->aBumperY[i] = p->awBumperY[i];
	}
	for (i = PB_SHAPE_BUMPERS; i < PB_SHAPE_BUMPERS_MAX; i ++) {
		pS->aBumperX[i] = p->awBumperXEx[i - PB_SHAPE_BUMPERS];
		pS->aBumperY[i] = p->awBumperYEx[i - PB_SHAPE_BUMPERS];
	}
	for (i = 0; i < PB_SHAPE_TARGETS; i ++) {
		pS->aTargetX1[i] = p->awTargetX1[i];
		pS->aTargetX2[i] = p->awTargetX2[i];
		pS->aTargetY[i] = p->awTargetY[i];
	}
	for (i = PB_SHAPE_TARGETS; i < PB_SHAPE_TARGETS_MAX; i ++) {
		pS->aTargetX1[i] = p->awTargetX1Ex[i - PB_SHAPE_TARGETS];
		pS->aTargetX2[i] = p->awTargetX2Ex[i - PB_SHAPE_TARGETS];
		pS->aTargetY[i] = p->awTargetYEx[i - PB_SHAPE_TARGETS];
	}
	for (i = 0; i < PB_SHAPE_AIMS; i ++) {
		pS->aAimX1[i] = p->awAimX1[i];
		pS->aAimX2[i] = p->awAimX2[i];
		pS->aAimY[i] = p->awAimY[i];
	}
	for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
		pS->aRampX1[i] = p->awRampX1[i];
		pS->aRampX2[i] = p->awRampX2[i];
		pS->aRampY[i] = p->awRampY[i];
		pS->aRampOx[i] = p->awRampOx[i];
		pS->aRampOy[i] = p->awRampOy[i];
		pS->aRampVx[i] = p->asRampVx[i];
		pS->aRampVy[i] = p->asRampVy[i];
	}
	/* ロールオーバー・スリングショット（版 9。保存データに無い古いデータは 0＝無し） */
	pS->nRolls = p->byRollCount;
	pS->nSlings = p->bySlingCount;
	for (i = 0; i < PB_SHAPE_ROLLS; i ++) {
		pS->aRollX1[i] = p->awRollX1[i];
		pS->aRollX2[i] = p->awRollX2[i];
		pS->aRollY[i] = p->awRollY[i];
	}
	for (i = 0; i < PB_SHAPE_SLINGS; i ++) {
		pS->aSlingX1[i] = p->awSlingX1[i];
		pS->aSlingY1[i] = p->awSlingY1[i];
		pS->aSlingX2[i] = p->awSlingX2[i];
		pS->aSlingY2[i] = p->awSlingY2[i];
	}
	pS->dwOff = p->dwPartsOff;		/* 使わない部品（範囲外・この盤に無い部品のビットは Clamp が落とす） */
	pS->Clamp ();
}
/* 盤の形を INFO・INFOSAVE に書く */
template<class T> static inline void PinballInfoFromShape(T *p, const PinballShape &S)
{
	int i;

	p->wGravity = (unsigned short)S.nGravity;		p->wEWall = (unsigned short)S.nEWall;			p->wEArch = (unsigned short)S.nEArch;
	p->wETarget = (unsigned short)S.nETarget;		p->wEBumper = (unsigned short)S.nEBumper;		p->wEFlipper = (unsigned short)S.nEFlipper;
	p->wBumperKick = (unsigned short)S.nBumperKick;	p->wFlipPower = (unsigned short)S.nFlipPower;	p->wLaunchPct = (unsigned short)S.nLaunchPct;
	p->wVMax = (unsigned short)S.nVMax;
	p->byBumperCount = (unsigned char)S.nBumpers;
	p->byTargetCount = (unsigned char)S.nTargets;
	for (i = 0; i < PB_SHAPE_BUMPERS; i ++) {
		p->awBumperX[i] = (unsigned short)S.aBumperX[i];
		p->awBumperY[i] = (unsigned short)S.aBumperY[i];
	}
	for (i = PB_SHAPE_BUMPERS; i < PB_SHAPE_BUMPERS_MAX; i ++) {
		p->awBumperXEx[i - PB_SHAPE_BUMPERS] = (unsigned short)S.aBumperX[i];
		p->awBumperYEx[i - PB_SHAPE_BUMPERS] = (unsigned short)S.aBumperY[i];
	}
	for (i = 0; i < PB_SHAPE_TARGETS; i ++) {
		p->awTargetX1[i] = (unsigned short)S.aTargetX1[i];
		p->awTargetX2[i] = (unsigned short)S.aTargetX2[i];
		p->awTargetY[i] = (unsigned short)S.aTargetY[i];
	}
	for (i = PB_SHAPE_TARGETS; i < PB_SHAPE_TARGETS_MAX; i ++) {
		p->awTargetX1Ex[i - PB_SHAPE_TARGETS] = (unsigned short)S.aTargetX1[i];
		p->awTargetX2Ex[i - PB_SHAPE_TARGETS] = (unsigned short)S.aTargetX2[i];
		p->awTargetYEx[i - PB_SHAPE_TARGETS] = (unsigned short)S.aTargetY[i];
	}
	for (i = 0; i < PB_SHAPE_AIMS; i ++) {
		p->awAimX1[i] = (unsigned short)S.aAimX1[i];
		p->awAimX2[i] = (unsigned short)S.aAimX2[i];
		p->awAimY[i] = (unsigned short)S.aAimY[i];
	}
	for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
		p->awRampX1[i] = (unsigned short)S.aRampX1[i];
		p->awRampX2[i] = (unsigned short)S.aRampX2[i];
		p->awRampY[i] = (unsigned short)S.aRampY[i];
		p->awRampOx[i] = (unsigned short)S.aRampOx[i];
		p->awRampOy[i] = (unsigned short)S.aRampOy[i];
		p->asRampVx[i] = (short)S.aRampVx[i];
		p->asRampVy[i] = (short)S.aRampVy[i];
	}
	p->byRollCount = (unsigned char)S.nRolls;
	p->bySlingCount = (unsigned char)S.nSlings;
	for (i = 0; i < PB_SHAPE_ROLLS; i ++) {
		p->awRollX1[i] = (unsigned short)S.aRollX1[i];
		p->awRollX2[i] = (unsigned short)S.aRollX2[i];
		p->awRollY[i] = (unsigned short)S.aRollY[i];
	}
	for (i = 0; i < PB_SHAPE_SLINGS; i ++) {
		p->awSlingX1[i] = (unsigned short)S.aSlingX1[i];
		p->awSlingY1[i] = (unsigned short)S.aSlingY1[i];
		p->awSlingX2[i] = (unsigned short)S.aSlingX2[i];
		p->awSlingY2[i] = (unsigned short)S.aSlingY2[i];
	}
	p->dwPartsOff = S.dwOff;
}

/* 既定値に戻す（新しく作る時・管理者ウィンドウで種別をピンボールにした時） */
template<class T> static inline void PinballInfoSetDefault(T *p)
{
	memset (p, 0, sizeof (*p));
	p->wCoinItem		= 0;
	p->byCoinCount		= 0;
	p->byBalls			= (unsigned char)PB_BALLS;
	p->bySaveSec		= (unsigned char)(PB_SAVE_MS / 1000);
	p->byBandSide		= 0;
	p->wScoreBumper		= (unsigned short)PB_SCORE_BUMPER;
	p->wScoreTarget		= (unsigned short)PB_SCORE_TARGET;
	p->wScoreBonus		= (unsigned short)PB_SCORE_BONUS;
	p->wComboMs			= (unsigned short)PB_COMBO_MS;
	p->cDx				= (signed char)PinballDefaultDx ();
	p->cDy				= (signed char)PinballDefaultDy ();
	p->cSeatDx			= 0;
	p->cSeatDy			= 1;
	p->wVsSec			= (unsigned short)PB_VS_SEC_DEFAULT;
	p->byPair			= 0;
	p->byVersion		= PINBALLINFO_VERSION;
	p->byArt			= 0;
	{
		PinballShape S;
		S.SetDefault ();
		PinballInfoFromShape (p, S);
	}
}

/* 選べる盤の名前を、終端のある短い文字列にする（欄の最後は必ず 0。途中で切れた UTF-8 の末尾は落とす）。
   空の名前は、メニューに出す時に PinballBoardLabel が「盤N」にする */
static inline void PinballBoardNameFix(char *psz)
{
	int n;

	psz[PINBALLINFO_BOARDNAME - 1] = 0;
	n = (int)strlen (psz);
	/* 末尾が UTF-8 の途中で切れていたら、その文字ぶんを落とす */
	while (n > 0 && (((unsigned char)psz[n - 1] & 0xC0) == 0x80)) {
		n --;
	}
	if (n > 0) {
		unsigned char c = (unsigned char)psz[n - 1];
		int nNeed = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
		int nHave = (int)strlen (psz) - (n - 1);

		if (nHave < nNeed) {
			n --;
		} else {
			n = (int)strlen (psz);
		}
	}
	psz[n] = 0;
}

/* メニューに出す盤の名前（nIndex は 0 から。名前が空なら「盤1」「盤2」…） */
static inline void PinballBoardLabel(const char *pszName, int nIndex, char *pszOut, int nSize)
{
	if (pszName != NULL && pszName[0] != 0) {
		snprintf (pszOut, nSize, "%s", pszName);
	} else {
		snprintf (pszOut, nSize, "盤%d", nIndex + 1);
	}
}

/* 遊んでいる盤の見分け：盤を選んだ（nBoard が 0 以上＝盤のサブゲーム情報の番号）ならその番号、選んでいない（-1）ならその台自身のサブゲーム情報の番号 */
static inline int PinballBoardKey(int nBoard, int nInfo)
{
	return (nBoard >= 0) ? nBoard : nInfo;
}

/* ペアの 2 台が対戦できる盤か。両方とも盤を選んでいない台どうしは、今まで通り（盤の見分けは見ない＝常に組める）。
   どちらかが盤を選んでいれば、同じ盤どうしだけ（違う盤を選んだら、それぞれひとり用で遊ぶ） */
static inline int PinballBoardMatch(int nBoardA, int nInfoA, int nBoardB, int nInfoB)
{
	if ((nBoardA < 0) && (nBoardB < 0)) {
		return 1;
	}
	return (PinballBoardKey (nBoardA, nInfoA) == PinballBoardKey (nBoardB, nInfoB)) ? 1 : 0;
}

/* 盤の選択モード（座った時に、選べる盤が 2 件以上ならはい・いいえの問いではなく、左右キーで盤を切り替えて X で始める）。
   選択モードにするか：選べる盤（有効な盤だけ詰めた数）が 2 件以上の時だけ（1 件以下は今まで通り） */
static inline int PinballSelectMode(int nBoards)
{
	return (nBoards >= 2) ? 1 : 0;
}

/* 左右で切り替えた次の盤の添字（nDir=-1 で左・+1 で右。端は反対の端へ回る。nCount が 1 以下なら 0） */
static inline int PinballSelectStep(int nIdx, int nCount, int nDir)
{
	if (nCount <= 1) {
		return 0;
	}
	nIdx += (nDir < 0) ? -1 : 1;
	if (nIdx < 0) {
		nIdx = nCount - 1;
	} else if (nIdx >= nCount) {
		nIdx = 0;
	}
	return nIdx;
}

/* 選択モードの放置で席を立たせるか（最後に操作した時刻 dwLast から nTimeoutMs 以上たった。時刻は 32 ビットの回り込みに強い引き算で比べる） */
static inline int PinballSelectTimedOut(unsigned int dwNow, unsigned int dwLast, unsigned int dwTimeoutMs)
{
	return ((unsigned int)(dwNow - dwLast) >= dwTimeoutMs) ? 1 : 0;
}

/* リプレイの流し方の選択モード（台NPCに S キーで話しかけると、座らずに左右キーで「順番／ランダム／1位・2位…／停止」を回して選ぶ。盤の選択モードと同じ見た目・操作）。
   選択肢の並び：0=順番、1=ランダム、2〜nPlayable+1=流せるリプレイの 1 件目〜（得点の高い順）、nPlayable+2=停止。端は回る（PinballSelectStep）。
   放置の判定は盤の選択モードと同じ（PinballSelectTimedOut）。種類（PBI_REPSEL_*）の値は common/PinballReplay.h の PBREPLAY_MODE_* と同じ */
#define PBI_REPSEL_ORDER	(0)		/* 上位から順番に */
#define PBI_REPSEL_RANDOM	(1)		/* ランダム */
#define PBI_REPSEL_RANK		(2)		/* 順位を指定（その 1 件を繰り返し） */
#define PBI_REPSEL_STOP		(3)		/* 停止 */

/* 選択モードにできるか：流せるリプレイが 1 件以上ある時だけ（無ければ「リプレイはまだありません」） */
static inline int PinballRepSelMode(int nPlayable)
{
	return (nPlayable >= 1) ? 1 : 0;
}

/* 選択肢の数（順番・ランダム・流せる件数・停止）。選択モードにできない時は 0 */
static inline int PinballRepSelCount(int nPlayable)
{
	return PinballRepSelMode (nPlayable) ? (nPlayable + 3) : 0;
}

/* 選択肢の添字の種類（範囲外は PBI_REPSEL_ORDER） */
static inline int PinballRepSelKind(int nIdx, int nPlayable)
{
	if ((nIdx < 0) || (nIdx >= PinballRepSelCount (nPlayable))) {
		return PBI_REPSEL_ORDER;
	}
	if (nIdx == 0) return PBI_REPSEL_ORDER;
	if (nIdx == 1) return PBI_REPSEL_RANDOM;
	return (nIdx == nPlayable + 2) ? PBI_REPSEL_STOP : PBI_REPSEL_RANK;
}

/* 順位の選択肢が、流せる一覧の何件目か（0 から。順位の選択肢でなければ -1） */
static inline int PinballRepSelPos(int nIdx, int nPlayable)
{
	return (PinballRepSelKind (nIdx, nPlayable) == PBI_REPSEL_RANK) ? (nIdx - 2) : -1;
}

/* 今の流し方から、選択モードに入った時の最初の添字。順位指定は流せる一覧の nPos 件目（0 から。無ければ 0 番＝順番） */
static inline int PinballRepSelStart(int nKind, int nPos, int nPlayable)
{
	if (nKind == PBI_REPSEL_RANDOM) return 1;
	if (nKind == PBI_REPSEL_STOP) return PinballRepSelMode (nPlayable) ? (nPlayable + 2) : 0;
	if ((nKind == PBI_REPSEL_RANK) && (nPos >= 0) && (nPos < nPlayable)) return nPos + 2;
	return 0;
}

/* 範囲に丸める（保存データ・管理者ウィンドウの入力が範囲外でも、遊べる値にする） */
template<class T> static inline void PinballInfoClamp(T *p)
{
	p->byCoinCount	= (unsigned char)PbiClampInt (p->byCoinCount, 0, PBI_COIN_MAX);
	p->byBalls		= (unsigned char)PbiClampInt (p->byBalls, 1, PB_BALLS_MAX);
	p->bySaveSec	= (unsigned char)PbiClampInt (p->bySaveSec, 0, PBI_SAVE_SEC_MAX);
	p->byBandSide	= (unsigned char)((p->byBandSide == 1) ? 1 : 0);
	p->wScoreBumper	= (unsigned short)PbiClampInt (p->wScoreBumper, 0, PB_CFG_SCORE_MAX);
	p->wScoreTarget	= (unsigned short)PbiClampInt (p->wScoreTarget, 0, PB_CFG_SCORE_MAX);
	p->wScoreBonus	= (unsigned short)PbiClampInt (p->wScoreBonus, 0, PB_CFG_SCORE_MAX);
	p->wComboMs		= (unsigned short)PbiClampInt (p->wComboMs, 0, PB_CFG_MS_MAX);
	p->cDx			= (signed char)PbiClampInt (p->cDx, -PBP_SEAT_LIMIT, PBP_SEAT_LIMIT);
	p->cDy			= (signed char)PbiClampInt (p->cDy, -PBP_SEAT_LIMIT, PBP_SEAT_LIMIT);
	p->cSeatDx		= (signed char)PbiClampInt (p->cSeatDx, -PBP_SEAT_LIMIT, PBP_SEAT_LIMIT);
	p->cSeatDy		= (signed char)PbiClampInt (p->cSeatDy, -PBP_SEAT_LIMIT, PBP_SEAT_LIMIT);
	p->byArt		= (unsigned char)PbiClampInt (p->byArt, 0, PBI_ART_MAX);
	{
		PinballShape S;
		PinballInfoToShape (p, &S);		/* 範囲に丸めた形 */
		PinballInfoFromShape (p, S);
	}
	/* 選べる盤：件数は 0〜8。使わない欄は 0・空にそろえる */
	p->byBoardCount	= (unsigned char)PbiClampInt (p->byBoardCount, 0, PINBALLINFO_BOARDS);
	p->byBoardPad	= 0;
	{
		int i;

		for (i = 0; i < PINBALLINFO_BOARDS; i ++) {
			PinballBoardNameFix (p->aszBoardName[i]);
			if (i >= p->byBoardCount) {
				p->awBoardInfo[i] = 0;
				memset (p->aszBoardName[i], 0, PINBALLINFO_BOARDNAME);
			}
		}
	}
	/* 対戦の時間：0（古い保存データ・未設定）は既定の秒数。それ以外は範囲に丸める */
	p->wVsSec		= (unsigned short)((p->wVsSec == 0) ? PB_VS_SEC_DEFAULT : PbiClampInt (p->wVsSec, PB_VS_SEC_MIN, PB_VS_SEC_MAX));
}

/* ゲームの設定（球数・ボールセーブ・コンボ・得点）にする */
template<class T> static inline void PinballInfoToConfig(const T *p, PinballConfig *pCfg)
{
	pCfg->nBalls		= p->byBalls;
	pCfg->nSaveMs		= (int)p->bySaveSec * 1000;
	pCfg->nComboMs		= p->wComboMs;
	pCfg->nScoreBumper	= p->wScoreBumper;
	pCfg->nScoreTarget	= p->wScoreTarget;
	pCfg->nScoreBonus	= p->wScoreBonus;
	pCfg->Clamp ();
}

/* 通信の盤の形（CMDPARA_PINBALLSHAPE。T は同じ項目名の構造体）に書く（byVersion・byArt は呼ぶ側が入れる）。サーバーとテストが同じものを使う */
template<class T> static inline void PinballShapeToWire(const PinballShape &S, T *pSh)
{
	int i;

	pSh->wGravity	= (unsigned short)S.nGravity;		pSh->wEWall		= (unsigned short)S.nEWall;		pSh->wEArch		= (unsigned short)S.nEArch;
	pSh->wETarget	= (unsigned short)S.nETarget;		pSh->wEBumper	= (unsigned short)S.nEBumper;	pSh->wEFlipper	= (unsigned short)S.nEFlipper;
	pSh->wBumperKick = (unsigned short)S.nBumperKick;	pSh->wFlipPower	= (unsigned short)S.nFlipPower;	pSh->wLaunchPct	= (unsigned short)S.nLaunchPct;
	pSh->wVMax		= (unsigned short)S.nVMax;
	for (i = 0; i < PB_SHAPE_BUMPERS; i ++) {
		pSh->awBumperX[i] = (unsigned short)S.aBumperX[i];
		pSh->awBumperY[i] = (unsigned short)S.aBumperY[i];
	}
	for (i = 0; i < PB_SHAPE_TARGETS; i ++) {
		pSh->awTargetX1[i] = (unsigned short)S.aTargetX1[i];
		pSh->awTargetX2[i] = (unsigned short)S.aTargetX2[i];
		pSh->awTargetY[i] = (unsigned short)S.aTargetY[i];
	}
	/* 部品の個数と足した部品（古いクライアントは読まない） */
	pSh->byBumperCount = (unsigned char)S.nBumpers;
	pSh->byTargetCount = (unsigned char)S.nTargets;
	for (i = PB_SHAPE_BUMPERS; i < PB_SHAPE_BUMPERS_MAX; i ++) {
		pSh->awBumperXEx[i - PB_SHAPE_BUMPERS] = (unsigned short)S.aBumperX[i];
		pSh->awBumperYEx[i - PB_SHAPE_BUMPERS] = (unsigned short)S.aBumperY[i];
	}
	for (i = PB_SHAPE_TARGETS; i < PB_SHAPE_TARGETS_MAX; i ++) {
		pSh->awTargetX1Ex[i - PB_SHAPE_TARGETS] = (unsigned short)S.aTargetX1[i];
		pSh->awTargetX2Ex[i - PB_SHAPE_TARGETS] = (unsigned short)S.aTargetX2[i];
		pSh->awTargetYEx[i - PB_SHAPE_TARGETS] = (unsigned short)S.aTargetY[i];
	}
	for (i = 0; i < PB_SHAPE_AIMS; i ++) {
		pSh->awAimX1[i] = (unsigned short)S.aAimX1[i];
		pSh->awAimX2[i] = (unsigned short)S.aAimX2[i];
		pSh->awAimY[i] = (unsigned short)S.aAimY[i];
	}
	for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
		pSh->awRampX1[i] = (unsigned short)S.aRampX1[i];
		pSh->awRampX2[i] = (unsigned short)S.aRampX2[i];
		pSh->awRampY[i] = (unsigned short)S.aRampY[i];
		pSh->awRampOx[i] = (unsigned short)S.aRampOx[i];
		pSh->awRampOy[i] = (unsigned short)S.aRampOy[i];
		pSh->asRampVx[i] = (short)S.aRampVx[i];
		pSh->asRampVy[i] = (short)S.aRampVy[i];
	}
	/* 使わない部品。個数を減らして無くなった既定の枠（バンパー 0〜8・ターゲット 0〜5）も立てて送る（個数を知らない古いクライアントが、描かず判定しないように） */
	pSh->dwOff = S.dwOff;
	for (i = 0; i < PB_SHAPE_BUMPERS; i ++) {
		if (!S.BumperUsed (i)) pSh->dwOff |= 1u << (PB_OFF_BUMPER0 + i);
	}
	for (i = S.nTargets; i < PB_SHAPE_TARGETS; i ++) {
		pSh->dwOff |= 1u << (PB_OFF_TARGET0 + i);
	}
	pSh->dwFlashEx = 0;			/* 毎回の状態（呼ぶ側が入れる） */
	pSh->dwTargetsEx = 0;
	/* ロールオーバー・スリングショット（版 9。古いクライアントは読まない）。使わない部品のビットは dwOff にそのまま入る（古いクライアントは、知らないビットを丸めて落とす） */
	pSh->byRollCount = (unsigned char)S.nRolls;
	pSh->bySlingCount = (unsigned char)S.nSlings;
	for (i = 0; i < PB_SHAPE_ROLLS; i ++) {
		pSh->awRollX1[i] = (unsigned short)S.aRollX1[i];
		pSh->awRollX2[i] = (unsigned short)S.aRollX2[i];
		pSh->awRollY[i] = (unsigned short)S.aRollY[i];
	}
	for (i = 0; i < PB_SHAPE_SLINGS; i ++) {
		pSh->awSlingX1[i] = (unsigned short)S.aSlingX1[i];
		pSh->awSlingY1[i] = (unsigned short)S.aSlingY1[i];
		pSh->awSlingX2[i] = (unsigned short)S.aSlingX2[i];
		pSh->awSlingY2[i] = (unsigned short)S.aSlingY2[i];
	}
	pSh->byFlash2 = 0;			/* 毎回の状態（呼ぶ側が入れる） */
	pSh->byRollMask = 0;
	pSh->byRollLevel = 0;
	pSh->bySkill = 0;
}
/* 通信の盤の形から PinballShape にする。*pS は先に SetDefault しておく（届いた大きさに無い項目は既定のまま）。
   dwShapeSize は届いた形の大きさ、dwAimSize・dwRampSize・dwFullSize は PINBALLSHAPE_AIM_SIZE・PINBALLSHAPE_RAMP_SIZE・PINBALLSHAPE_OFF_SIZE（使わない部品までの大きさ）。
   dwCountSize は部品の個数まで入った大きさ（PINBALLSHAPE_ROLL_SIZE。省くと使わない部品までの大きさ＝個数は読まない）。
   dwRollSize はロールオーバー・スリングショットまで入った大きさ（sizeof (CMDPARA_PINBALLSHAPE)。省くと読まない＝無し）。
   狙い的は dwAimSize 以上、ランプは dwRampSize 以上、使わない部品は dwFullSize 以上、部品の個数・足した部品は dwCountSize 以上の時だけ読む（古いサーバーの形には無い）。範囲には丸めない（呼ぶ側が Clamp する） */
template<class T> static inline void PinballShapeFromWire(const T &Sh, unsigned int dwShapeSize, unsigned int dwAimSize, unsigned int dwRampSize, unsigned int dwFullSize, PinballShape *pS, unsigned int dwCountSize = 0xFFFFFFFFu, unsigned int dwRollSize = 0xFFFFFFFFu)
{
	int i;

	pS->nGravity = Sh.wGravity;		pS->nEWall = Sh.wEWall;		pS->nEArch = Sh.wEArch;
	pS->nETarget = Sh.wETarget;		pS->nEBumper = Sh.wEBumper;	pS->nEFlipper = Sh.wEFlipper;
	pS->nBumperKick = Sh.wBumperKick;	pS->nFlipPower = Sh.wFlipPower;	pS->nLaunchPct = Sh.wLaunchPct;
	pS->nVMax = Sh.wVMax;
	for (i = 0; i < PB_SHAPE_BUMPERS; i ++) {
		pS->aBumperX[i] = Sh.awBumperX[i];
		pS->aBumperY[i] = Sh.awBumperY[i];
	}
	for (i = 0; i < PB_SHAPE_TARGETS; i ++) {
		pS->aTargetX1[i] = Sh.awTargetX1[i];
		pS->aTargetX2[i] = Sh.awTargetX2[i];
		pS->aTargetY[i] = Sh.awTargetY[i];
	}
	/* 狙い的（古いサーバーの形には付いていない。その時は既定の位置のまま） */
	if (dwShapeSize >= dwAimSize) {
		for (i = 0; i < PB_SHAPE_AIMS; i ++) {
			pS->aAimX1[i] = Sh.awAimX1[i];
			pS->aAimX2[i] = Sh.awAimX2[i];
			pS->aAimY[i] = Sh.awAimY[i];
		}
	}
	/* ランプ（狙い的までのサーバーの形には付いていない。その時は既定の値のまま） */
	if (dwShapeSize >= dwRampSize) {
		for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
			pS->aRampX1[i] = Sh.awRampX1[i];
			pS->aRampX2[i] = Sh.awRampX2[i];
			pS->aRampY[i] = Sh.awRampY[i];
			pS->aRampOx[i] = Sh.awRampOx[i];
			pS->aRampOy[i] = Sh.awRampOy[i];
			pS->aRampVx[i] = Sh.asRampVx[i];
			pS->aRampVy[i] = Sh.asRampVy[i];
		}
	}
	/* 使わない部品（ランプまでのサーバーの形には付いていない。その時は 0＝全部使う） */
	if (dwShapeSize >= dwFullSize) {
		pS->dwOff = Sh.dwOff;
	}
	/* 部品の個数と足した部品（使わない部品までのサーバーの形には付いていない。その時は既定の個数）。
	   個数を減らして使わない既定の枠は、サーバーが dwOff に立てて送ってくる（古いクライアント向け）が、個数の外なので Clamp が丸めて落とす */
	if (dwShapeSize >= dwCountSize) {
		pS->nBumpers = Sh.byBumperCount;
		pS->nTargets = Sh.byTargetCount;
		for (i = PB_SHAPE_BUMPERS; i < PB_SHAPE_BUMPERS_MAX; i ++) {
			pS->aBumperX[i] = Sh.awBumperXEx[i - PB_SHAPE_BUMPERS];
			pS->aBumperY[i] = Sh.awBumperYEx[i - PB_SHAPE_BUMPERS];
		}
		for (i = PB_SHAPE_TARGETS; i < PB_SHAPE_TARGETS_MAX; i ++) {
			pS->aTargetX1[i] = Sh.awTargetX1Ex[i - PB_SHAPE_TARGETS];
			pS->aTargetX2[i] = Sh.awTargetX2Ex[i - PB_SHAPE_TARGETS];
			pS->aTargetY[i] = Sh.awTargetYEx[i - PB_SHAPE_TARGETS];
		}
	}
	/* ロールオーバー・スリングショット（版 8 までのサーバーの形には付いていない。その時は 0＝無し） */
	if (dwShapeSize >= dwRollSize) {
		pS->nRolls = Sh.byRollCount;
		pS->nSlings = Sh.bySlingCount;
		for (i = 0; i < PB_SHAPE_ROLLS; i ++) {
			pS->aRollX1[i] = Sh.awRollX1[i];
			pS->aRollX2[i] = Sh.awRollX2[i];
			pS->aRollY[i] = Sh.awRollY[i];
		}
		for (i = 0; i < PB_SHAPE_SLINGS; i ++) {
			pS->aSlingX1[i] = Sh.awSlingX1[i];
			pS->aSlingY1[i] = Sh.awSlingY1[i];
			pS->aSlingX2[i] = Sh.awSlingX2[i];
			pS->aSlingY2[i] = Sh.awSlingY2[i];
		}
	}
}

/* 盤の形が既定と同じか（同じなら通信で盤の形を付けない。既定のままの台は今までと同じ大きさのパケット） */
static inline int PinballShapeIsDefault(const PinballShape &S)
{
	PinballShape D;

	D.SetDefault ();
	return (memcmp (&S, &D, sizeof (S)) == 0) ? 1 : 0;
}
