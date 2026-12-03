/* ========================================================================= */
/* ファイル名：	PinballReplay.h												 */
/* 概要：		ピンボールのリプレイ（入力の記録と再生）。サーバーと単体テストで共通	 */
/*				common/Pinball.h だけに依存（通信・時計を知らない）。				 */
/*				単体テスト: tests/server/pinball_test.cpp						 */
/* ========================================================================= */
/*
 * 考え方：ゲームは整数の固定ステップ（1/120 秒）だけで動くので、「何ステップ目に、どの入力をしたか」を残せば同じ結果を再現できる。
 *   サーバーは入力が届くたびに、まず経過時間ぶんゲームを進めてから反映する。つまり入力は「dwStep ステップ済んだ時点」で効く。
 *   記録＝その時点の dwStep ＋キーの種類（＋打ち出しの溜め時間ms）。再生は、ステップを 1 つ進める前に、dwStep が今のステップ数
 *   以下の入力を順に反映するだけ（時計は使わない。再生の速さは、呼ぶ側が渡す経過ミリ秒で決まる）。
 * 盤の種類（盤番号・設定 Cfg・形 Shape・絵 byArt）は記録に必ず含め、再生は記録側の盤で行う（再生する台の設定は使わない）。
 * 物理の版（PB_PHYSICS_VER。common/Pinball.h）も記録に含める。物理を変えた時は版を上げる。違う版の記録は再生しない
 *   （保存ファイルは消さない。PinballReplayConvert に変換を足せば、古い記録を今の版にできる）。
 */

#pragma once

#include "Pinball.h"
#include <string.h>
#include <vector>

#define PBR_GAME_PINBALL	(6)			/* ゲーム種別（SUBGAMEID_PINBALL と同じ値。ほかのゲームのリプレイを足す時の区別） */
#define PBR_KEY_MAX			(3000)		/* 1 つの記録に残す入力の数の上限（超えたら保存しない） */
#define PBR_NAME_BUF		(64)		/* 名前の欄（終端込み） */
#define PBR_DATE_BUF		(24)		/* 日時の欄（"2026/11/29 12:34" 終端込み） */
#define PBR_STEP_MAX		(PB_STEP_HZ * 3600)		/* 再生・検証で回すステップの上限（1 時間。これを超えたら壊れた記録とみなす） */
#define PBR_SHAPE_INTS		(10 + PB_SHAPE_BUMPERS * 2 + PB_SHAPE_TARGETS * 3)	/* Shape を並べた整数の数（狙い的を除く。ファイルの列の大きさを変えないため、狙い的は別の列 PBR_AIM_INTS） */
#define PBR_AIM_INTS		(PB_SHAPE_AIMS * 3)	/* 狙い的の配置を並べた整数の数（物理の版 3 から。それ以前の記録には無い） */
#define PBR_RAMP_INTS		(PB_SHAPE_RAMPS * 7)	/* ランプの配置（入口 x1・x2・y、出口 x・y、出口の速さ x・y）を並べた整数の数（物理の版 5 から。それ以前の記録には無い） */
#define PBR_OFF_INTS		(1)			/* 使わない部品のビット（PinballShape::dwOff）を並べた整数の数。古い記録には列が無く 0＝全部使う（物理は dwOff=0 で変わらないので、物理の版は上げていない） */
#define PBR_PARTS_INTS		(2 + (PB_SHAPE_BUMPERS_MAX - PB_SHAPE_BUMPERS) * 2 + (PB_SHAPE_TARGETS_MAX - PB_SHAPE_TARGETS) * 3)	/* 部品の個数（バンパー・ターゲット。0 は「記録に無い」とみなすため +1 して入れる）と、足した分（バンパー枠 9〜・ターゲット 6〜）の配置を並べた整数の数。古い記録には列が無く、全部 0＝既定の個数（物理は個数が既定なら変わらないので、物理の版は上げていない） */
#define PBR_ROLL_INTS		(3 + PB_SHAPE_ROLLS * 3 + PB_SHAPE_SLINGS * 4)	/* ロールオーバー・スリングショット（物理の版 9）を並べた整数の数：本数+1・個数+1（0 は「記録に無い」とみなすため +1 して入れる）・使わない部品のビット（dwOff の bit 19〜。OffFromInts の丸めで落ちるので別に持つ）と、配置。古い記録には列が無く全部 0＝無し */
#define PBR_KEEP_MAX		(10)		/* 保存するリプレイの数（得点の高い順に 10 件。台全体で 1 つの枠） */
#define PBR_CFG_INTS		(6)			/* Cfg を並べた整数の数 */

/* 記録する入力 */
enum {
	PBR_KEY_LEFT_DOWN = 1,		/* 左のフリッパーを上げる */
	PBR_KEY_LEFT_UP,
	PBR_KEY_RIGHT_DOWN,
	PBR_KEY_RIGHT_UP,
	PBR_KEY_LAUNCH_DOWN,		/* 打ち出しを溜め始める */
	PBR_KEY_LAUNCH_UP,			/* 打ち出す（wHoldMs＝溜めた時間） */
};

struct PinballReplayKey {
	unsigned int	dwStep;		/* この入力が効いた時点の固定ステップ数（Game.dwStep） */
	unsigned char	byKey;		/* PBR_KEY_* */
	unsigned short	wHoldMs;	/* PBR_KEY_LAUNCH_UP の時：溜めた時間(ms。0〜PB_CHARGE_MS) */
};

/* 遊んでいる間の入力の記録（サーバーの台が持つ。ゲームを始め直す時に Clear） */
struct PinballReplayRec {
	std::vector<PinballReplayKey>	aKey;
	int								bOverflow;		/* 上限を超えた（保存しない） */

	PinballReplayRec() : bOverflow (0) {}
	void Clear(void) { aKey.clear (); bOverflow = 0; }
	void Add(unsigned int dwStep, int nKey, int nHoldMs)
	{
		PinballReplayKey k;

		if ((int)aKey.size () >= PBR_KEY_MAX) {
			bOverflow = 1;
			return;
		}
		if (nHoldMs < 0) nHoldMs = 0;
		if (nHoldMs > PB_CHARGE_MS) nHoldMs = PB_CHARGE_MS;
		k.dwStep = dwStep;
		k.byKey = (unsigned char)nKey;
		k.wHoldMs = (unsigned short)nHoldMs;
		aKey.push_back (k);
	}
};

/* 保存するリプレイ 1 件 */
struct PinballReplayData {
	int				nPhysVer;						/* 録画した時の物理の版（PB_PHYSICS_VER） */
	int				nGame;							/* ゲーム種別（PBR_GAME_*） */
	char			szName[PBR_NAME_BUF];			/* プレイヤー名（記録した時点の文字列） */
	char			szDate[PBR_DATE_BUF];			/* 日時（記録した時点の文字列） */
	unsigned int	dwScore;						/* 得点 */
	unsigned int	dwSeed;							/* 乱数の種（ひとり用は 0。再生の盤に渡す） */
	int				nBoard;							/* 盤番号（台のサブゲーム情報の番号。盤を選べる仕組みの番号が入る） */
	int				nArt;							/* 絵のセット番号 */
	PinballConfig	Cfg;							/* 盤の設定（球数・ボールセーブ・コンボ・得点） */
	PinballShape	Shape;							/* 盤の形（配置・物理。範囲に丸めた値） */
	std::vector<PinballReplayKey>	aKey;			/* 入力の記録（dwStep の昇順） */

	PinballReplayData() : nPhysVer (0), nGame (PBR_GAME_PINBALL), dwScore (0), dwSeed (0), nBoard (0), nArt (0)
	{
		szName[0] = 0;
		szDate[0] = 0;
		Cfg.SetDefault ();
		Shape.SetDefault ();
	}
	/* Cfg・Shape を整数の並びにする／並びから戻す（保存用） */
	void CfgToInts(int *pn) const
	{
		pn[0] = Cfg.nBalls; pn[1] = Cfg.nSaveMs; pn[2] = Cfg.nComboMs;
		pn[3] = Cfg.nScoreBumper; pn[4] = Cfg.nScoreTarget; pn[5] = Cfg.nScoreBonus;
	}
	void CfgFromInts(const int *pn)
	{
		Cfg.nBalls = pn[0]; Cfg.nSaveMs = pn[1]; Cfg.nComboMs = pn[2];
		Cfg.nScoreBumper = pn[3]; Cfg.nScoreTarget = pn[4]; Cfg.nScoreBonus = pn[5];
		Cfg.Clamp ();
	}
	void ShapeToInts(int *pn) const
	{
		int i, n = 0;

		pn[n ++] = Shape.nGravity; pn[n ++] = Shape.nEWall; pn[n ++] = Shape.nEArch; pn[n ++] = Shape.nETarget;
		pn[n ++] = Shape.nEBumper; pn[n ++] = Shape.nEFlipper; pn[n ++] = Shape.nBumperKick; pn[n ++] = Shape.nFlipPower;
		pn[n ++] = Shape.nLaunchPct; pn[n ++] = Shape.nVMax;
		for (i = 0; i < PB_SHAPE_BUMPERS; i ++) { pn[n ++] = Shape.aBumperX[i]; pn[n ++] = Shape.aBumperY[i]; }
		for (i = 0; i < PB_SHAPE_TARGETS; i ++) { pn[n ++] = Shape.aTargetX1[i]; pn[n ++] = Shape.aTargetX2[i]; pn[n ++] = Shape.aTargetY[i]; }
	}
	void ShapeFromInts(const int *pn)
	{
		int i, n = 0;

		Shape.nGravity = pn[n ++]; Shape.nEWall = pn[n ++]; Shape.nEArch = pn[n ++]; Shape.nETarget = pn[n ++];
		Shape.nEBumper = pn[n ++]; Shape.nEFlipper = pn[n ++]; Shape.nBumperKick = pn[n ++]; Shape.nFlipPower = pn[n ++];
		Shape.nLaunchPct = pn[n ++]; Shape.nVMax = pn[n ++];
		for (i = 0; i < PB_SHAPE_BUMPERS; i ++) { Shape.aBumperX[i] = pn[n ++]; Shape.aBumperY[i] = pn[n ++]; }
		for (i = 0; i < PB_SHAPE_TARGETS; i ++) { Shape.aTargetX1[i] = pn[n ++]; Shape.aTargetX2[i] = pn[n ++]; Shape.aTargetY[i] = pn[n ++]; }
		Shape.Clamp ();
	}
	/* 狙い的の配置（PBR_AIM_INTS 個）。記録に無い古いデータは全部 0 なので、読まずに既定の位置のままにする（古い版は再生できない） */
	void AimToInts(int *pn) const
	{
		int i, n = 0;

		for (i = 0; i < PB_SHAPE_AIMS; i ++) { pn[n ++] = Shape.aAimX1[i]; pn[n ++] = Shape.aAimX2[i]; pn[n ++] = Shape.aAimY[i]; }
	}
	void AimFromInts(const int *pn)
	{
		int i, n = 0, bAny = 0;

		for (i = 0; i < PBR_AIM_INTS; i ++) { if (pn[i] != 0) bAny = 1; }
		if (!bAny) {
			return;
		}
		for (i = 0; i < PB_SHAPE_AIMS; i ++) { Shape.aAimX1[i] = pn[n ++]; Shape.aAimX2[i] = pn[n ++]; Shape.aAimY[i] = pn[n ++]; }
		Shape.Clamp ();
	}
	/* ランプの配置（PBR_RAMP_INTS 個）。記録に無い古いデータは全部 0 なので、読まずに既定の値のままにする（古い版は再生できない） */
	void RampToInts(int *pn) const
	{
		int i, n = 0;

		for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
			pn[n ++] = Shape.aRampX1[i]; pn[n ++] = Shape.aRampX2[i]; pn[n ++] = Shape.aRampY[i];
			pn[n ++] = Shape.aRampOx[i]; pn[n ++] = Shape.aRampOy[i]; pn[n ++] = Shape.aRampVx[i]; pn[n ++] = Shape.aRampVy[i];
		}
	}
	void RampFromInts(const int *pn)
	{
		int i, n = 0, bAny = 0;

		for (i = 0; i < PBR_RAMP_INTS; i ++) { if (pn[i] != 0) bAny = 1; }
		if (!bAny) {
			return;
		}
		for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
			Shape.aRampX1[i] = pn[n ++]; Shape.aRampX2[i] = pn[n ++]; Shape.aRampY[i] = pn[n ++];
			Shape.aRampOx[i] = pn[n ++]; Shape.aRampOy[i] = pn[n ++]; Shape.aRampVx[i] = pn[n ++]; Shape.aRampVy[i] = pn[n ++];
		}
		Shape.Clamp ();
	}
	/* 使わない部品のビット（PBR_OFF_INTS 個）。記録に無い古いデータは 0（全部使う）で、そのまま 0 が入る */
	void OffToInts(int *pn) const
	{
		pn[0] = (int)Shape.dwOff;
	}
	void OffFromInts(const int *pn)
	{
		Shape.dwOff = (unsigned int)pn[0];
		Shape.Clamp ();
	}
	/* 部品の個数と足した部品（PBR_PARTS_INTS 個）。個数は +1 して入れる（記録に無い古いデータは全部 0 なので、読まずに既定の個数のままにする） */
	void PartsToInts(int *pn) const
	{
		int i, n = 0;

		pn[n ++] = Shape.nBumpers + 1;
		pn[n ++] = Shape.nTargets + 1;
		for (i = PB_SHAPE_BUMPERS; i < PB_SHAPE_BUMPERS_MAX; i ++) { pn[n ++] = Shape.aBumperX[i]; pn[n ++] = Shape.aBumperY[i]; }
		for (i = PB_SHAPE_TARGETS; i < PB_SHAPE_TARGETS_MAX; i ++) { pn[n ++] = Shape.aTargetX1[i]; pn[n ++] = Shape.aTargetX2[i]; pn[n ++] = Shape.aTargetY[i]; }
	}
	void PartsFromInts(const int *pn)
	{
		int i, n = 0;

		if (pn[0] <= 0 || pn[1] <= 0) {
			return;
		}
		Shape.nBumpers = pn[n ++] - 1;
		Shape.nTargets = pn[n ++] - 1;
		for (i = PB_SHAPE_BUMPERS; i < PB_SHAPE_BUMPERS_MAX; i ++) { Shape.aBumperX[i] = pn[n ++]; Shape.aBumperY[i] = pn[n ++]; }
		for (i = PB_SHAPE_TARGETS; i < PB_SHAPE_TARGETS_MAX; i ++) { Shape.aTargetX1[i] = pn[n ++]; Shape.aTargetX2[i] = pn[n ++]; Shape.aTargetY[i] = pn[n ++]; }
		Shape.Clamp ();
	}
	/* ロールオーバー・スリングショット（PBR_ROLL_INTS 個。版 9）。記録に無い（先頭が 0）データは読まずに「無し」のままにする */
	void RollToInts(int *pn) const
	{
		int i, n = 0;

		pn[n ++] = Shape.nRolls + 1;
		pn[n ++] = Shape.nSlings + 1;
		pn[n ++] = (int)(Shape.dwOff >> PB_OFF_ROLL0);
		for (i = 0; i < PB_SHAPE_ROLLS; i ++) { pn[n ++] = Shape.aRollX1[i]; pn[n ++] = Shape.aRollX2[i]; pn[n ++] = Shape.aRollY[i]; }
		for (i = 0; i < PB_SHAPE_SLINGS; i ++) { pn[n ++] = Shape.aSlingX1[i]; pn[n ++] = Shape.aSlingY1[i]; pn[n ++] = Shape.aSlingX2[i]; pn[n ++] = Shape.aSlingY2[i]; }
	}
	void RollFromInts(const int *pn)
	{
		int i, n = 0;

		if (pn[0] <= 0 || pn[1] <= 0) {
			return;
		}
		Shape.nRolls = pn[n ++] - 1;
		Shape.nSlings = pn[n ++] - 1;
		Shape.dwOff |= ((unsigned int)pn[n ++] & ((1u << (PB_OFF_BITS - PB_OFF_ROLL0)) - 1u)) << PB_OFF_ROLL0;
		for (i = 0; i < PB_SHAPE_ROLLS; i ++) { Shape.aRollX1[i] = pn[n ++]; Shape.aRollX2[i] = pn[n ++]; Shape.aRollY[i] = pn[n ++]; }
		for (i = 0; i < PB_SHAPE_SLINGS; i ++) { Shape.aSlingX1[i] = pn[n ++]; Shape.aSlingY1[i] = pn[n ++]; Shape.aSlingX2[i] = pn[n ++]; Shape.aSlingY2[i] = pn[n ++]; }
		Shape.Clamp ();
	}
	/* 今の物理の版で再生できるか */
	int Playable(void) const
	{
		return (nPhysVer == PB_PHYSICS_VER) && (nGame == PBR_GAME_PINBALL) && !aKey.empty ();
	}
};

/* 再生の順番（台ごとに持つ。サーバーのメニューから選ぶ） */
enum {
	PBREPLAY_MODE_ORDER = 0,		/* リプレイの上位から順番に（既定） */
	PBREPLAY_MODE_RANDOM,			/* ランダム */
	PBREPLAY_MODE_RANK,				/* 順位を指定（その順位を繰り返し） */
	PBREPLAY_MODE_STOP,				/* 停止（デモしない） */
};

/* 再生できる一覧（得点順。panRank[i] はリプレイ内の順位）n 件から、次に流すものの添字を選ぶ。選べない（0 件・停止・指定の順位が無い）時は -1。
   順番は *pnCursor（次に流す添字。最後まで行ったら 0 へ戻る）を進める。ランダムは uRand（乱数）を件数で割った余り */
static inline int PinballReplayChoose(int nMode, int nRank, int *pnCursor, const int *panRank, int n, unsigned int uRand)
{
	int i, nCur;

	if ((n <= 0) || (nMode == PBREPLAY_MODE_STOP)) {
		return -1;
	}
	if (nMode == PBREPLAY_MODE_RANDOM) {
		return (int)(uRand % (unsigned int)n);
	}
	if (nMode == PBREPLAY_MODE_RANK) {
		for (i = 0; i < n; i ++) {
			if (panRank[i] == nRank) {
				return i;
			}
		}
		return -1;
	}
	nCur = pnCursor ? *pnCursor : 0;
	if ((nCur < 0) || (nCur >= n)) {
		nCur = 0;
	}
	if (pnCursor) {
		*pnCursor = nCur + 1;
	}
	return nCur;
}

/* リプレイの一覧（得点の高い順。同点は古い方が上）に 1 件足す：10 件未満なら必ず入り、10 件いっぱいなら最下位より高い時だけ
   入って最下位を押し出す（同点は古い方を残すので入らない）。入った順位（1〜）を返し、入らなければ 0。ランキング（記録）とは無関係 */
static inline int PinballReplayInsert(std::vector<PinballReplayData> &aList, const PinballReplayData &D)
{
	int nPos = 0;

	while ((nPos < (int)aList.size ()) && (aList[nPos].dwScore >= D.dwScore)) {
		nPos ++;
	}
	if (nPos >= PBR_KEEP_MAX) {
		return 0;
	}
	aList.insert (aList.begin () + nPos, D);
	if ((int)aList.size () > PBR_KEEP_MAX) {
		aList.resize (PBR_KEEP_MAX);
	}
	return nPos + 1;
}

/* 読み込んだ一覧を整える（得点の高い順・同点は読んだ順＝古い方が上・10 件まで） */
static inline void PinballReplayNormalize(std::vector<PinballReplayData> &aList)
{
	std::vector<PinballReplayData> aNew;
	size_t i;

	for (i = 0; i < aList.size (); i ++) {
		PinballReplayInsert (aNew, aList[i]);
	}
	aList.swap (aNew);
}

/* 古い版の記録を今の版に直す枠。直せたら 1。今は変換が無いので、版が合うものだけ 1。
   物理を変えて版を上げる時、古い版の入力をそのまま今の物理で再生して同じ結果になる（＝変換不要）と確かめられたものは、
   ここで nPhysVer を書き換えてよい（再生の結果が得点と合うかは PinballReplayVerify で確かめる） */
static inline int PinballReplayConvert(PinballReplayData &D)
{
	return (D.nPhysVer == PB_PHYSICS_VER) ? 1 : 0;
}

/* 再生（仮想のゲーム 1 つ）。サーバーは台ごとに持つ。記録した盤（Cfg・Shape）で始め、入力を流す */
struct PinballReplayPlay {
	int				bOn;				/* 再生中か、終わった盤を残している（見えない仮想の盤が有効） */
	int				bDone;				/* 最後まで流した（ゲームオーバー。最後の盤面を残している） */
	PinballGame		Game;				/* 仮想のゲーム */
	std::vector<PinballReplayKey>	aKey;
	int				nNext;				/* 次に流す入力 */
	int				bCharging;			/* 打ち出しを溜めている（見た目用） */
	unsigned int	dwChargeStep;		/* 溜め始めたステップ */
	int				nRank;				/* ランキングの順位（1〜） */
	int				nBoard, nArt;
	unsigned int	dwScore;
	char			szName[PBR_NAME_BUF];
	char			szDate[PBR_DATE_BUF];

	PinballReplayPlay() : bOn (0), bDone (0), nNext (0), bCharging (0), dwChargeStep (0), nRank (0), nBoard (0), nArt (0), dwScore (0)
	{
		szName[0] = 0;
		szDate[0] = 0;
		memset ((void *)&Game, 0, sizeof (Game));
	}
	void Stop(void)
	{
		bOn = 0; bDone = 0; nNext = 0; bCharging = 0; aKey.clear ();
	}
	/* 記録 D の盤で最初から始める（nRankNo は表示用の順位） */
	void Start(const PinballReplayData &D, int nRankNo)
	{
		Game.Start (&D.Cfg, &D.Shape);
		Game.nSeed = D.dwSeed;
		aKey = D.aKey;
		nNext = 0;
		bCharging = 0;
		dwChargeStep = 0;
		bOn = 1;
		bDone = 0;
		nRank = nRankNo;
		nBoard = D.nBoard;
		nArt = D.nArt;
		dwScore = D.dwScore;
		memcpy (szName, D.szName, sizeof (szName));
		memcpy (szDate, D.szDate, sizeof (szDate));
	}
	/* 入力を 1 つ反映する */
	void Apply(const PinballReplayKey &k)
	{
		switch (k.byKey) {
		case PBR_KEY_LEFT_DOWN:		Game.SetFlipper (0, 1);	break;
		case PBR_KEY_LEFT_UP:		Game.SetFlipper (0, 0);	break;
		case PBR_KEY_RIGHT_DOWN:	Game.SetFlipper (1, 1);	break;
		case PBR_KEY_RIGHT_UP:		Game.SetFlipper (1, 0);	break;
		case PBR_KEY_LAUNCH_DOWN:
			if ((Game.nPhase == PB_PHASE_READY) && !bCharging) {
				bCharging = 1;
				dwChargeStep = Game.dwStep;
			}
			break;
		case PBR_KEY_LAUNCH_UP:
			if (bCharging) {
				bCharging = 0;
				Game.Launch ((int)k.wHoldMs);
			}
			break;
		}
	}
	/* 固定ステップを 1 つ進める（その前に、今のステップ数以下の入力を反映する）。出来事のビットを返す */
	int StepOnce(void)
	{
		int nEv;

		if (!bOn || bDone) {
			return 0;
		}
		while ((nNext < (int)aKey.size ()) && (aKey[nNext].dwStep <= Game.dwStep)) {
			Apply (aKey[nNext]);
			nNext ++;
		}
		nEv = Game.Step ();
		if (Game.nPhase == PB_PHASE_OVER) {
			bDone = 1;
			bCharging = 0;
		}
		return nEv;
	}
	/* 経過ミリ秒ぶん進める（PinballGame::Update と同じ端数の持ち越し・遅れの捨て方） */
	int Update(unsigned int dwMs)
	{
		int nEv = 0, nSteps = 0;

		if (!bOn || bDone) {
			return 0;
		}
		if (dwMs > 5000) dwMs = 5000;
		Game.nAcc += dwMs * PB_STEP_HZ;
		while ((Game.nAcc >= 1000) && !bDone) {
			Game.nAcc -= 1000;
			if (nSteps >= PB_MAX_CATCHUP) {
				Game.nAcc %= 1000;
				break;
			}
			nEv |= StepOnce ();
			nSteps ++;
		}
		return nEv;
	}
	/* 溜めている打ち出しの強さ（0〜100 ％。見た目用） */
	int ChargePercent(void) const
	{
		if (!bCharging) return 0;
		return PinballGame::ChargePercent ((int)((Game.dwStep - dwChargeStep) * 1000 / PB_STEP_HZ));
	}
};

/* 記録を最後まで流して、得点が合うか確かめる（保存の前・テスト用）。合えば 1。pnSteps に必要だったステップ数 */
static inline int PinballReplayVerify(const PinballReplayData &D, unsigned int *pdwSteps = NULL)
{
	PinballReplayPlay P;

	P.Start (D, 1);
	while (!P.bDone && (P.Game.dwStep < (unsigned int)PBR_STEP_MAX)) {
		P.StepOnce ();
	}
	if (pdwSteps) {
		*pdwSteps = P.Game.dwStep;
	}
	return (P.bDone && (P.Game.dwScore == D.dwScore)) ? 1 : 0;
}
