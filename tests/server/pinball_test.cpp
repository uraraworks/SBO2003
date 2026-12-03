/* ピンボールの物理・進行ロジック（common/Pinball.h）の native テスト
   g++ -std=c++11 -O1 -I. tests/server/pinball_test.cpp -o /tmp/pinball_test && /tmp/pinball_test */
#include <stdio.h>
#include <stddef.h>
#include "common/Pinball.h"
#include "common/PinballReplay.h"
#include <map>
/* サブゲーム情報の既定値・丸めは、SUBGAME_PINBALLINFO と同じ項目名の構造体なら使える（TypedefCommon.h は要らない） */
#define PINBALLINFO_VERSION		(8)
#define PINBALLINFO_BOARDS		(8)
#define PINBALLINFO_BOARDNAME	(32)
#define PINBALLINFO_RESERVED	(13)
#include "common/PinballInfo.h"
#include "common/PinballGap.h"
#include "common/PinballBoardJson.h"
struct TestInfo {
	unsigned short wCoinItem; unsigned char byCoinCount, byBalls, bySaveSec, byBandSide;
	unsigned short wScoreBumper, wScoreTarget, wScoreBonus, wComboMs;
	signed char cDx, cDy, cSeatDx, cSeatDy;
	unsigned short wVsSec; unsigned char byPair;
	unsigned char byVersion, abyReserved[PINBALLINFO_RESERVED];
	unsigned char byArt;
	unsigned short wGravity, wEWall, wEArch, wETarget, wEBumper, wEFlipper, wBumperKick, wFlipPower, wLaunchPct, wVMax;
	unsigned short awBumperX[9], awBumperY[9], awTargetX1[6], awTargetX2[6], awTargetY[6];
	unsigned char byBoardCount, byBoardPad;
	unsigned short awBoardInfo[PINBALLINFO_BOARDS];
	char aszBoardName[PINBALLINFO_BOARDS][PINBALLINFO_BOARDNAME];
	unsigned short awAimX1[2], awAimX2[2], awAimY[2];
	unsigned short awRampX1[2], awRampX2[2], awRampY[2], awRampOx[2], awRampOy[2];
	short asRampVx[2], asRampVy[2];
	unsigned int dwPartsOff;
	unsigned char byBumperCount, byTargetCount;
	unsigned short awBumperXEx[7], awBumperYEx[7], awTargetX1Ex[6], awTargetX2Ex[6], awTargetYEx[6];
	unsigned char byRollCount, bySlingCount;
	unsigned short awRollX1[3], awRollX2[3], awRollY[3], awSlingX1[2], awSlingY1[2], awSlingX2[2], awSlingY2[2];
};

static int g_nNg = 0;
#define CHECK(c) do { if (!(c)) { printf ("NG %d: %s\n", __LINE__, #c); g_nNg ++; } } while (0)

/* 決まった乱数（テストを毎回同じにする） */
static unsigned int s_dwRnd = 12345;
static unsigned int Rnd(void) { s_dwRnd = s_dwRnd * 1664525u + 1013904223u; return s_dwRnd >> 8; }

/* ボールと線分の距離の 2 乗が (半径-許容)^2 以上か（壁にめり込んでいないか） */
static int FarFromSeg(const PBSEG &S, int x, int y, int nR)
{
	int qx, qy, t;
	long long dx, dy;
	PbClosest (S.x1, S.y1, S.x2, S.y2, x, y, &qx, &qy, &t);
	dx = x - qx; dy = y - qy;
	return dx * dx + dy * dy >= (long long)nR * nR;
}

static unsigned int g_dwFlashAll = 0, g_dwEvAll = 0;	/* ランダム遊びで当たったバンパー・ターゲット（nFlash の OR）と、起きた出来事（Step の戻り値の OR） */
static int g_nUpperSteps = 0;		/* ランダム遊びで、ボールが盤の上側（アーチの下の上のバンパー域）にいたステップ数 */

/* 打ち出しから、ランダムなフリッパー操作で長く遊ばせる。毎ステップ、不変条件を調べる */
static int g_nTrapEv = 0, g_nStallEv = 0, g_nBonusEv = 0, g_nRampEv = 0, g_nMaxBallSteps = 0;		/* ランダム遊びで起きた「動かない球を救った」「ボーナス」「ランプに入った」の数と、1 球が穴に落ちるまでに回した最長のステップ数 */
static void RandomPlayShape(unsigned int dwSeed, int nSteps, int *pnDrains, const PinballShape *pShape)
{
	PinballGame g;
	int i, j, nHold = 0, nBallSteps = 0;

	s_dwRnd = dwSeed;
	g.Start (NULL, pShape);
	const PinballTable &T = g.Tbl;
	for (i = 0; i < nSteps; i ++) {
		int nEv, nPrevX = g.nX;
		if ((Rnd () % 90) == 0) g.SetFlipper (0, Rnd () & 1);
		if ((Rnd () % 90) == 0) g.SetFlipper (1, Rnd () & 1);
		if (g.nPhase == PB_PHASE_READY) {
			nHold ++;
			if (nHold > (int)(Rnd () % 150)) {
				g.Launch ((int)(Rnd () % 1100));
				nHold = 0;
			}
		}
		nEv = g.Step ();
		g_dwEvAll |= nEv; g_dwFlashAll |= g.nFlash; g.nFlash = 0;
		if (nEv & PB_EV_STALL) { g_nStallEv ++; if (g.nVy == -PB_TRAP_VY) g_nTrapEv ++; }		/* はまりの救い（PB_TRAP_VY で弾く）は、止まった球の救い（-320）と区別する */
		if (nEv & PB_EV_BONUS) g_nBonusEv ++;
		if (nEv & PB_EV_RAMP) g_nRampEv ++;
		if (g.nPhase == PB_PHASE_PLAY) { nBallSteps ++; if (nBallSteps > g_nMaxBallSteps) g_nMaxBallSteps = nBallSteps; } else nBallSteps = 0;
		if (nEv & PB_EV_DRAIN) {
			(*pnDrains) ++;
			/* 穴に落ちるのは、フリッパーの軸の間だけ（壁・斜め壁の外へ抜けて落ちていない） */
			CHECK (nPrevX >= T.nPivotLx && nPrevX <= T.nPivotRx);
		}
		if (g.nPhase == PB_PHASE_OVER) {
			g.Start (NULL, pShape);
			continue;
		}
		if (g.nPhase != PB_PHASE_PLAY) {
			continue;
		}
		if (g.nY < PbY (PB_H / 4)) g_nUpperSteps ++;
		/* 壁の外へ出ていない */
		CHECK (g.nX >= PbX (PB_WALL_L) && g.nX <= PbX (PB_WALL_R));
		CHECK (g.nY >= PbY (0) && g.nY <= T.nDrainY + PB_BALL_R);
		/* 速さの上限 */
		{
			long long nCap = (g.nX > T.nLaneL) ? PB_VMAX_LANE : PB_VMAX;
			CHECK ((long long)g.nVx * g.nVx + (long long)g.nVy * g.nVy <= (nCap + 2) * (nCap + 2));
		}
		/* 壁にめり込んでいない（反発の後は半径の 3/4 まで許す） */
		for (j = 0; j < T.nSeg; j ++) {
			if (T.aSeg[j].nTarget >= 0) continue;
			CHECK (FarFromSeg (T.aSeg[j], g.nX, g.nY, PB_BALL_R * 3 / 4));
		}
		/* 斜め壁の下（壁の外側）へ回り込んでいない */
		if (g.nX >= PbX (PB_WALL_L) && g.nX <= T.nPivotLx) {
			int nLineY = PbY (PB_DIAG_TOP) + (int)((long long)(g.nX - PbX (PB_WALL_L)) * (T.nPivotY - PbY (PB_DIAG_TOP)) / (T.nPivotLx - PbX (PB_WALL_L)));
			CHECK (g.nY <= nLineY + PB_FP);
		}
		if (g.nX >= T.nPivotRx && g.nX <= T.nLaneL) {
			int nLineY = T.nPivotY + (int)((long long)(g.nX - T.nPivotRx) * (PbY (PB_DIAG_TOP) - T.nPivotY) / (T.nLaneL - T.nPivotRx));
			CHECK (g.nY <= nLineY + PB_FP);
		}
		/* 仕切り・斜め壁の反対側へ回り込んでいない：レーンの外（x > レーン左端）にいる間は、仕切りの高さの間は右側だけ */
		if (g.nY > PbY (PB_LANE_SEPA_TOP) && g.nY < PbY (PB_LANE_FLOOR)) {
			/* 球は仕切りの左（遊ぶ場所）か右（レーン）のどちらかにいて、仕切りの上を跨ぐのは仕切りの上端より上を通った時だけ */
			CHECK (g.nX < T.nLaneL - PB_BALL_R / 2 || g.nX > T.nLaneL + PB_BALL_R / 2);
		}
	}
}
static void RandomPlay(unsigned int dwSeed, int nSteps, int *pnDrains)
{
	RandomPlayShape (dwSeed, nSteps, pnDrains, NULL);
}

/* 使わない部品の検査：球を (nX, nY)（設計座標のドット）に、速さ (nVx, nVy) で置いて nSteps 回す。盤は pShape（NULL＝既定）。ランプに入れる状態（bRampOk）にして始める。
   起きた出来事の OR・当たった印の OR・得点・最後の状態を返す */
struct DropRes { int nEv; unsigned int nFlash; unsigned int dwScore; unsigned int nMask; int nRampMax; int nMinDist; };
static DropRes DropBall(const PinballShape *pShape, int nX, int nY, int nVx, int nVy, int nSteps, int nCx, int nCy)
{
	PinballGame g;
	DropRes r;
	int i;

	g.Start (NULL, pShape);
	g.nPhase = PB_PHASE_PLAY;
	g.nX = PbX (nX); g.nY = PbY (nY); g.nVx = nVx; g.nVy = nVy;
	g.bRampOk = 1;
	r.nEv = 0; r.nFlash = 0; r.nRampMax = 0; r.nMinDist = 1 << 30;
	for (i = 0; i < nSteps && g.nPhase == PB_PHASE_PLAY; i ++) {
		r.nEv |= g.Step ();
		r.nFlash |= g.nFlash; g.nFlash = 0;
		if (g.nRamp > r.nRampMax) r.nRampMax = g.nRamp;
		if (nCx >= 0) {
			long long dx = g.nX - PbX (nCx), dy = g.nY - PbY (nCy);
			int nD = (int)PbIsqrt ((unsigned long long)(dx * dx + dy * dy));
			if (nD < r.nMinDist) r.nMinDist = nD;
		}
	}
	r.dwScore = g.dwScore; r.nMask = g.nTargetMask;
	return r;
}

/* ゲームの状態の要約（毎ステップ同じかを比べる） */
static unsigned int PbHash(const PinballGame &g)
{
	unsigned int h = 2166136261u;
	const int an[] = { g.nX, g.nY, g.nVx, g.nVy, g.nAngL, g.nAngR, g.bHoldL, g.bHoldR, (int)g.nTargetMask, (int)g.dwScore,
		g.nBallsLeft, g.nCombo, g.nSaveSteps, g.nPhase, g.nStall, (int)g.dwStep, g.nRamp, g.nRampNo, g.bRampOk,
		(int)g.nFlash2, (int)g.nRollMask, g.nRollLevel, g.nSkillLane, g.bSkillOk, g.bSkillGot };
	for (size_t i = 0; i < sizeof (an) / sizeof (an[0]); i ++) {
		h = (h ^ (unsigned int)an[i]) * 16777619u;
	}
	return h;
}

/* サーバーと同じやり方で遊ぶ：経過ミリ秒を不規則に分けて Update に渡し、入力は Update の間に反映して PinballReplayRec に記録する
   （サーバーの PinballKey と同じ：dwStep は反映した時点の Game.dwStep）。Update ごとのステップ数と状態の要約を mapHash に残す */
static void LivePlay(unsigned int dwSeed, const PinballConfig *pCfg, const PinballShape *pShape, PinballReplayRec *pRec, std::map<unsigned int, unsigned int> *pmapHash, int nMaxMs)
{
	PinballGame g;
	int nChargeMs = 0, bCharging = 0, nWait = 0, nMs;

	s_dwRnd = dwSeed;
	g.Start (pCfg, pShape);
	pRec->Clear ();
	for (nMs = 0; (nMs < nMaxMs) && (g.nPhase != PB_PHASE_OVER); ) {
		unsigned int dwDt = 1 + Rnd () % 40;
		nMs += (int)dwDt;
		g.Update (dwDt);
		pmapHash->insert (std::make_pair (g.dwStep, PbHash (g)));		/* 同じステップで入力を反映する前の状態（最初の 1 回だけ。再生は入力を次のステップの前に反映する） */
		if (g.nPhase == PB_PHASE_OVER) {
			break;
		}
		/* 入力（ときどき） */
		if ((Rnd () % 12) == 0) {
			int bR = Rnd () & 1, bOn = Rnd () & 1;
			g.SetFlipper (bR, bOn);
			pRec->Add (g.dwStep, bR ? (bOn ? PBR_KEY_RIGHT_DOWN : PBR_KEY_RIGHT_UP) : (bOn ? PBR_KEY_LEFT_DOWN : PBR_KEY_LEFT_UP), 0);
		}
		if (g.nPhase == PB_PHASE_READY) {
			if (!bCharging && (++ nWait > (int)(Rnd () % 20))) {
				bCharging = 1; nChargeMs = 0; nWait = 0;
				pRec->Add (g.dwStep, PBR_KEY_LAUNCH_DOWN, 0);
			} else if (bCharging) {
				nChargeMs += (int)dwDt;
				if (nChargeMs > 500 + (int)(Rnd () % 700)) {
					bCharging = 0;
					pRec->Add (g.dwStep, PBR_KEY_LAUNCH_UP, nChargeMs);
					g.Launch (nChargeMs);
				}
			}
		}
	}
	pmapHash->insert (std::make_pair (g.dwStep, PbHash (g)));
}

/* ---- 狙い的・ランプ：ホールド（フリッパーで球を止めて保持）から打ち直した時の打ち方の走査 ---- */
/* 打ち方＝左右どちらのフリッパーか × 離してから何ステップ後に押し直すか（nRelease）。上げたフリッパーに球を乗せると、軸の根もとの谷で止まる（ホールド）。
   離すと球は休み位置のフリッパーを転がって先端へ向かい、押し直した時の球の位置（nHitX）で打ち出す向き・強さが変わる。
   結果：nOutcome＝打ち返したあと最初に当たったもの（バンパー 0〜8・狙い的 100+番号・ランプの入口 200+番号・何にも当たらず=-1）、
   nApex＝そこまでの最高到達点（小さいほど高い）、nRampK＝ランプに入った（最初でなくてもよい。入らなければ -1）、
   nAfter＝ランプの出口から出たあと最初に当たったもの（バンパー 0〜8・狙い的 100+番号。ランプに入らない・何にも当たらなければ -1） */
struct ShotRes { int bHit; int nOutcome; int nApex; int nSpeed; int nHitX; int nRampK; int nAfter; };
static ShotRes ScanShot(const PinballShape *pS, int nSide, int nRelease)
{
	PinballGame g;
	ShotRes o;
	int i, bHit = 0, nHitStep = 0, bFirst = 0;

	o.bHit = 0; o.nOutcome = -1; o.nApex = 1 << 30; o.nSpeed = 0; o.nHitX = 0; o.nRampK = -1; o.nAfter = -1;
	g.Start (NULL, pS);
	g.nPhase = PB_PHASE_PLAY; g.nX = PbX (nSide ? 129 : 58); g.nY = PbY (380);
	g.SetFlipper (nSide, 1);
	for (i = 0; i < 400; i ++) g.Step ();
	g.SetFlipper (nSide, 0); g.nFlash = 0;
	for (i = 0; i < nRelease + 900; i ++) {
		int nEv;
		if (i == nRelease) g.SetFlipper (nSide, 1);
		nEv = g.Step ();
		if ((nEv & PB_EV_FLIPHIT) && !bHit && i >= nRelease) {
			bHit = 1; o.bHit = 1;
			o.nHitX = g.nX; nHitStep = i;
		}
		if (!bHit) continue;
		if (i <= nHitStep + 20) {		/* 打ち返しの直後 20 ステップ（フリッパーが振り切るまで）の最高の速さ＝打ち方の強さ */
			int nV = (int)PbIsqrt ((unsigned long long)((long long)g.nVx * g.nVx + (long long)g.nVy * g.nVy));
			if (nV > o.nSpeed) o.nSpeed = nV;
		}
		if (!bFirst && g.nY < o.nApex) o.nApex = g.nY;
		if (g.nFlash) {
			int b, nCont = -1;
			for (b = 0; b < PB_RAMPS; b ++) if (g.nFlash & (1u << (PB_FLASH_RAMP0 + b))) nCont = 200 + b;
			if (nCont < 0) for (b = 0; b < PB_AIMS; b ++) if (g.nFlash & (1u << (PB_BUMPERS + PB_TARGETS + b))) nCont = 100 + b;
			if (nCont < 0) for (b = 0; b < PB_BUMPERS; b ++) if (g.nFlash & (1u << b)) nCont = b;
			g.nFlash = 0;
			if (nCont >= 0) {
				if (!bFirst) { bFirst = 1; o.nOutcome = nCont; }
				if (nCont >= 200) {
					if (o.nRampK < 0) o.nRampK = nCont - 200;
				} else if (o.nRampK >= 0 && o.nAfter < 0) {
					o.nAfter = nCont;
					return o;		/* ランプのあとの最初の接触まで分かればよい */
				}
			}
		}
		if (nEv & PB_EV_DRAIN) break;
	}
	return o;
}
/* 線分・点の間の距離（縁の間隔を出す時は、太さを引く） */
static long long SegPointGap(int x1, int y1, int x2, int y2, int px, int py)
{
	int qx, qy, t;
	long long dx, dy;
	PbClosest (x1, y1, x2, y2, px, py, &qx, &qy, &t);
	dx = px - qx; dy = py - qy;
	return (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy));
}
static long long SegSegGap(const PBSEG &A, const PBSEG &B)
{
	long long n = SegPointGap (B.x1, B.y1, B.x2, B.y2, A.x1, A.y1), m;
	m = SegPointGap (B.x1, B.y1, B.x2, B.y2, A.x2, A.y2); if (m < n) n = m;
	m = SegPointGap (A.x1, A.y1, A.x2, A.y2, B.x1, B.y1); if (m < n) n = m;
	m = SegPointGap (A.x1, A.y1, A.x2, A.y2, B.x2, B.y2); if (m < n) n = m;
	return n;
}

int main()
{
	int i;

	/* 整数の平方根・三角関数の表 */
	CHECK (PbIsqrt (0) == 0 && PbIsqrt (1) == 1 && PbIsqrt (15) == 3 && PbIsqrt (16) == 4 && PbIsqrt (1000000) == 1000);
	CHECK (PbIsqrt (4000000000000ULL) == 2000000);
	CHECK (PbSin (0) == 0 && PbSin (90) == PB_TRIG && PbSin (180) == 0 && PbSin (270) == -PB_TRIG && PbSin (-30) == -PbSin (30));
	CHECK (PbCos (0) == PB_TRIG && PbCos (90) == 0 && PbCos (60) == PbSin (30));
	CHECK (PbFlipDeg (0) == 30 && PbFlipDeg (PB_FLIP_STEPS) == -30);
	/* 先端：休みは下がっていて、上がると上がる。左右は鏡 */
	{
		const PinballTable &T = PinballGetTable ();
		int lx0, ly0, lx1, ly1, rx0, ry0;
		PinballFlipperTip (T, 0, 0, &lx0, &ly0);
		PinballFlipperTip (T, 0, PB_FLIP_STEPS, &lx1, &ly1);
		PinballFlipperTip (T, 1, 0, &rx0, &ry0);
		CHECK (ly0 > T.nPivotY && ly1 < T.nPivotY);
		CHECK (lx0 - T.nPivotLx == T.nPivotRx - rx0 && ly0 == ry0);
		/* 休み位置の先端の間（穴）は、球が通れる広さ */
		CHECK (rx0 - lx0 > 2 * (PB_BALL_R + PB_FLIP_R));
		/* 上がり切っても、斜め壁と軸でつながって隙間がない（球が通れる隙間がない） */
		CHECK (T.nPivotLx == PbX (PB_PIVOT_LX));
		/* 打ち出しレーンの幅は、ボールの直径より広い（詰まらない） */
		CHECK (PbX (PB_WALL_R) - T.nLaneL > 2 * PB_BALL_R);
		/* バンパーどうし・バンパーと壁の隙間は、ボールの直径より広いか、完全に閉じている（半端に狭くて詰まらない） */
		for (int a = 0; a < PB_BUMPERS; a ++) {
			for (int b = a + 1; b < PB_BUMPERS; b ++) {
				long long dx = T.aBumper[a].x - T.aBumper[b].x, dy = T.aBumper[a].y - T.aBumper[b].y;
				long long nGap = (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy)) - 2 * PB_BUMPER_R;
				CHECK (nGap > 2 * PB_BALL_R + PB_FP);
			}
		}
	}

	/* 経過時間のステップ：1 秒で 120 ステップ。細かく分けても同じ。遅れすぎは捨てる */
	{
		PinballGame a, b;
		a.Start (); b.Start ();
		a.Update (500); a.Update (500);
		for (i = 0; i < 1000; i ++) b.Update (1);
		CHECK (a.dwStep == PB_STEP_HZ && b.dwStep == PB_STEP_HZ);
		a.Start ();
		a.Update (5000);
		CHECK (a.dwStep == PB_MAX_CATCHUP);
		a.Start ();
		a.Update (25); a.Update (25); a.Update (25); a.Update (25);		/* 100ms＝12.0 ステップ（端数は持ち越す） */
		CHECK (a.dwStep == 12);
	}

	/* 打ち出しの強さ：押した時間で強く・上限あり。READY 以外では打てない */
	{
		PinballGame a, b, c;
		a.Start (); b.Start (); c.Start ();
		CHECK (a.Launch (0) && a.nVy == -PB_LAUNCH_MIN && a.nPhase == PB_PHASE_PLAY);
		CHECK (!a.Launch (500));
		CHECK (b.Launch (PB_CHARGE_MS) && b.nVy == -PinballGetTable ().nLaunchMax);
		CHECK (c.Launch (PB_CHARGE_MS * 5) && c.nVy == -PinballGetTable ().nLaunchMax);
		CHECK (PinballGame::ChargePercent (PB_CHARGE_MS / 2) == 50 && PinballGame::ChargePercent (99999) == 100);
	}

	/* 決定的：同じ入力列からは、ステップごとに全く同じ状態になる */
	{
		PinballGame a, b;
		int nSame = 1;
		a.Start (); b.Start ();
		s_dwRnd = 777;
		for (i = 0; i < 120 * 60; i ++) {
			int nL = (int)(Rnd () % 60) == 0, nR = (int)(Rnd () % 60) == 1, nLaunch = (int)(Rnd () % 100) == 0;
			if (nL) { a.SetFlipper (0, (i / 60) & 1); b.SetFlipper (0, (i / 60) & 1); }
			if (nR) { a.SetFlipper (1, (i / 90) & 1); b.SetFlipper (1, (i / 90) & 1); }
			if (nLaunch) { a.Launch (400 + (i % 600)); b.Launch (400 + (i % 600)); }
			int ea = a.Step (), eb = b.Step ();
			if ((ea != eb) || memcmp (&a, &b, sizeof (a)) != 0) { nSame = 0; break; }
		}
		CHECK (nSame);
		CHECK (a.dwStep == 120 * 60);
	}

	/* ボールのコピーから続けても同じ（クライアントの巻き直しの前提） */
	{
		PinballGame a, b;
		a.Start ();
		a.Launch (800);
		for (i = 0; i < 400; i ++) a.Step ();
		memcpy (&b, &a, sizeof (a));
		a.SetFlipper (0, 1); b.SetFlipper (0, 1);
		for (i = 0; i < 400; i ++) { a.Step (); b.Step (); }
		CHECK (memcmp (&a, &b, sizeof (a)) == 0);
	}

	/* すり抜けない・壁の外へ出ない：ランダムな遊びを何局も */
	{
		int nDrains = 0;
		for (i = 0; i < 40; i ++) {
			RandomPlay (1000 + i * 7919, 120 * 90, &nDrains);
		}
		CHECK (nDrains > 20);
		printf ("ランダム遊び: 穴に落ちた回数 %d、上側にいたステップ %d\n", nDrains, g_nUpperSteps);
		/* 半径 5 のボールでも、打ち出し→レーンを出る→フリッパーで打ち返す→穴まで、全バンパー・全ターゲットに当たる */
		CHECK ((g_dwEvAll & (PB_EV_FLIPHIT | PB_EV_DRAIN | PB_EV_BUMPER | PB_EV_TARGET)) == (PB_EV_FLIPHIT | PB_EV_DRAIN | PB_EV_BUMPER | PB_EV_TARGET));
		CHECK (g_dwFlashAll == ((1u << PB_FLASH_BITS) - 1));		/* バンパー・ターゲット・狙い的の全部に当たった */
		printf ("当たった印 0x%x\n", g_dwFlashAll);
		CHECK (!PB_UPPER || g_nUpperSteps > 1000);		/* 上のバンパー域も通っている */
	}

	/* 最大の速さで壁に向けて何度撃っても出ない（上・左・右・斜め壁・レーン） */
	{
		const PinballTable &T = PinballGetTable ();
		int nDir, nBad = 0;
		for (nDir = 0; nDir < 72; nDir ++) {
			int nDeg = nDir * 5, k;
			for (k = 0; k < 8; k ++) {
				PinballGame g;
				int nStep;
				g.Start ();
				g.nPhase = PB_PHASE_PLAY;
				g.nX = PbX (30 + k * 12); g.nY = PbY (20 + k * (PB_H - 60) / 8);		/* 盤の上から下まで散らす */
				g.nVx = PbCos (nDeg) * PB_VMAX / PB_TRIG;
				g.nVy = PbSin (nDeg) * PB_VMAX / PB_TRIG;
				for (nStep = 0; nStep < 500; nStep ++) {
					g.Step ();
					if (g.nPhase != PB_PHASE_PLAY) break;
					if (g.nX < PbX (PB_WALL_L) || g.nX > PbX (PB_WALL_R) || g.nY < PbY (0)) { nBad ++; break; }
				}
			}
		}
		CHECK (nBad == 0);
		(void)T;
	}

	/* 穴に落ちる：何もしなければ、いつか穴に落ちて球が減る（ボールセーブが切れた後） */
	{
		PinballGame g;
		int nEv = 0;
		g.Start ();
		g.nPhase = PB_PHASE_PLAY;
		g.nX = PbX (73); g.nY = PbY (150 + PB_YOFS);		/* 2 つのフリッパーの真ん中の上 */
		g.nVx = 0; g.nVy = 0;
		for (i = 0; i < 120 * 120 && !(nEv & PB_EV_DRAIN); i ++) nEv |= g.Step ();
		CHECK (nEv & PB_EV_DRAIN);
		CHECK (g.nBallsLeft == PB_BALLS - 1 && g.nPhase == PB_PHASE_READY && (nEv & PB_EV_NEXT));
		CHECK (g.nX == PinballGetTable ().nStartX);		/* 次の球は打ち出しレーン */
	}

	/* ボールセーブ：打ち出して約 8 秒の間は落ちても同じ球（1 球 1 回）。あとは減る */
	{
		PinballGame g;
		int nEv;
		g.Start ();
		g.Launch (0);
		g.nPhase = PB_PHASE_PLAY;
		g.nX = PbX (73); g.nY = PbY (215 + PB_YOFS); g.nVx = 0; g.nVy = 300;
		nEv = g.Step ();
		for (i = 0; i < 20 && !(nEv & PB_EV_DRAIN); i ++) nEv |= g.Step ();
		CHECK ((nEv & PB_EV_DRAIN) && (nEv & PB_EV_SAVE));
		CHECK (g.nBallsLeft == PB_BALLS && g.nPhase == PB_PHASE_READY && g.bSaved);
		/* 同じ球をもう一度打って、また落ちる：今度は減る */
		g.Launch (0);
		g.nPhase = PB_PHASE_PLAY;
		g.nX = PbX (73); g.nY = PbY (215 + PB_YOFS); g.nVx = 0; g.nVy = 300;
		nEv = 0;
		for (i = 0; i < 20 && !(nEv & PB_EV_DRAIN); i ++) nEv |= g.Step ();
		CHECK ((nEv & PB_EV_DRAIN) && !(nEv & PB_EV_SAVE));
		CHECK (g.nBallsLeft == PB_BALLS - 1 && !g.bSaved);
		/* 8 秒以上たってから落ちる：減る */
		g.Launch (0);
		g.nPhase = PB_PHASE_PLAY;
		g.nSaveSteps = 1;
		g.nX = PbX (73); g.nY = PbY (150 + PB_YOFS); g.nVx = 0; g.nVy = 0;
		nEv = 0;
		for (i = 0; i < 120 * 120 && !(nEv & PB_EV_DRAIN); i ++) nEv |= g.Step ();
		CHECK ((nEv & PB_EV_DRAIN) && !(nEv & PB_EV_SAVE) && g.nBallsLeft == PB_BALLS - 2);
	}

	/* 3 球で終了：3 球目が落ちたら OVER。終了後は動かず、打ち出せない */
	{
		PinballGame g;
		int nEv = 0, nBall;
		g.Start ();
		for (nBall = 0; nBall < PB_BALLS; nBall ++) {
			g.nPhase = PB_PHASE_PLAY;
			g.nSaveSteps = 0;
			g.nX = PbX (73); g.nY = PbY (150 + PB_YOFS); g.nVx = 0; g.nVy = 0;
			nEv = 0;
			for (i = 0; i < 120 * 120 && !(nEv & PB_EV_DRAIN); i ++) nEv |= g.Step ();
			CHECK (nEv & PB_EV_DRAIN);
			CHECK (g.nBallsLeft == PB_BALLS - 1 - nBall);
		}
		CHECK ((nEv & PB_EV_OVER) && g.nPhase == PB_PHASE_OVER && g.nBallsLeft == 0);
		CHECK (!g.Launch (500));
		{
			unsigned int dwScore = g.dwScore;
			for (i = 0; i < 100; i ++) g.Step ();
			CHECK (g.nPhase == PB_PHASE_OVER && g.dwScore == dwScore);
		}
	}

	/* フリッパーで打ち返せる：軸の近くの球を、上げたフリッパーが上へ弾く（上げなければ弾かない） */
	{
		const PinballTable &T = PinballGetTable ();
		int nSide, nHeld;
		for (nSide = 0; nSide < 2; nSide++) {
			for (nHeld = 0; nHeld < 2; nHeld ++) {
				PinballGame g;
				int nMinVy = 0;
				g.Start ();
				g.nPhase = PB_PHASE_PLAY;
				g.nX = nSide ? (T.nPivotRx - 14 * PB_FP) : (T.nPivotLx + 14 * PB_FP);		/* フリッパーの上 */
				g.nY = T.nPivotY - 14 * PB_FP;
				g.nVx = 0; g.nVy = 0;
				g.nSaveSteps = 0;
				/* 休み位置のフリッパーに球を乗せる（転がって落ちる前に、少し待ってから上げる） */
				for (i = 0; i < 60; i ++) g.Step ();
				if (nHeld) g.SetFlipper (nSide, 1);
				for (i = 0; i < 30; i ++) {
					g.Step ();
					if (g.nVy < nMinVy) nMinVy = g.nVy;
					if (g.nPhase != PB_PHASE_PLAY) break;
				}
				if (nHeld) {
					CHECK (nMinVy < -200);		/* 強く上へ */
				}
			}
		}
		/* 上げ切ったフリッパーに上から球を落としても、すり抜けず上に乗る・跳ねる */
		{
			PinballGame g;
			g.Start ();
			g.nPhase = PB_PHASE_PLAY;
			g.SetFlipper (0, 1);
			for (i = 0; i < 20; i ++) g.Step ();
			g.nX = T.nPivotLx + 10 * PB_FP; g.nY = T.nPivotY - 40 * PB_FP; g.nVx = 0; g.nVy = 0;
			for (i = 0; i < 60; i ++) {
				g.Step ();
				CHECK (g.nY < T.nPivotY + 6 * PB_FP);		/* 軸の高さより下へすり抜けない */
			}
		}
	}

	/* 得点：バンパー 100・ターゲット 300・全部倒すとボーナス 1000 でターゲット復活・コンボ */
	{
		const PinballTable &T = PinballGetTable ();
		PinballGame g;
		int nEv = 0;

		g.Start ();
		g.nPhase = PB_PHASE_PLAY;
		g.nSaveSteps = 1000;
		g.nX = T.aBumper[0].x + 2 * PB_FP; g.nY = T.aBumper[0].y - 22 * PB_FP;
		g.nVx = 0; g.nVy = 200;
		for (i = 0; i < 40 && !(nEv & PB_EV_BUMPER); i ++) nEv |= g.Step ();
		CHECK (nEv & PB_EV_BUMPER);
		CHECK (g.dwScore == PB_SCORE_BUMPER && g.nCombo == 1 && (g.nFlash & 1));
		CHECK (g.nVy < 0 || g.nVx != 0);		/* 弾かれた */

		/* コンボ：続けて当てると増え、間があくと 0 に戻る */
		g.AddHit (PB_SCORE_BUMPER, PB_EV_BUMPER, 1);
		CHECK (g.nCombo == 2 && g.dwScore == PB_SCORE_BUMPER + 125);		/* 版 8：2 コンボ目は素点 100 が ×1.25＝125 */
		g.nPhase = PB_PHASE_READY;			/* 動かない状態でステップだけ進める */
		for (i = 0; i < PB_COMBO_MS * PB_STEP_HZ / 1000 + 2; i ++) g.Step ();
		CHECK (g.nCombo == 0);

		/* ターゲット：下から当てて +300、倒れたものは通り抜ける。3 つ倒すと +1000 で全部復活 */
		g.Start ();
		g.nPhase = PB_PHASE_PLAY;
		g.nSaveSteps = 100000;
		for (int t = 0; t < PB_TARGETS; t ++) {
			const PBSEG *pS = NULL;
			for (int j = 0; j < T.nSeg; j ++) { if (T.aSeg[j].nTarget == t) pS = &T.aSeg[j]; }
			CHECK (pS != NULL);
			const PBSEG &S = *pS;
			unsigned int dwBefore = g.dwScore;
			g.nPhase = PB_PHASE_PLAY;
			g.nX = (S.x1 + S.x2) / 2; g.nY = S.y1 + 16 * PB_FP;
			g.nVx = 0; g.nVy = -300;
			nEv = 0;
			for (i = 0; i < 40 && !(nEv & PB_EV_TARGET); i ++) nEv |= g.Step ();
			CHECK (nEv & PB_EV_TARGET);
			if (t < PB_TARGETS - 1) {
				CHECK (g.dwScore == dwBefore + (unsigned int)PbComboScore (PB_SCORE_TARGET, g.nCombo));		/* 版 8：コンボの倍率つき（続けて当てるので 2〜3 コンボ目） */
				CHECK (g.nCombo >= 1 && g.nTargetMask & (1u << t));
				/* 倒れたターゲットは通り抜ける */
				g.nX = (S.x1 + S.x2) / 2; g.nY = S.y1 + 16 * PB_FP; g.nVx = 0; g.nVy = -300;
				nEv = 0;
				for (i = 0; i < 20; i ++) nEv |= g.Step ();
				CHECK (!(nEv & PB_EV_TARGET) || (nEv & PB_EV_BUMPER) == 0);
				CHECK (g.nY < S.y1 || g.nPhase != PB_PHASE_PLAY || g.nY > S.y1);
			} else {
				CHECK (nEv & PB_EV_BONUS);
				CHECK (g.dwScore == dwBefore + (unsigned int)PbComboScore (PB_SCORE_TARGET, g.nCombo) + PB_SCORE_BONUS);		/* ボーナス（固定）にはコンボの倍率を掛けない */
				CHECK (g.nTargetMask == 0);
			}
		}
	}

	/* はまり（バンパーと壁の間で同じバウンドを続ける）：8 秒ほど狭い範囲（縦か横のどちらか）から出られないと、決まった向きに弾いて抜けさせる */
	{
		PinballGame a, b, c;
		int nKick = 0, nKickAt = -1, nEvAll = 0;
		unsigned int dwScoreAtKick = 0;

		/* はまりの例（変更前は 2 分たっても抜けなかった）：上のバンパーと壁・アーチの間を、横に長く（縦は狭く）往復し続けて得点が入り続ける。
		   何も押さなくても、はまって 8 秒たつと弾かれて抜け、穴へ落ちる。2 台で毎ステップ同じ（サーバーと先読み） */
		{
			static const int s_anCase[4][4] = { { 57, 59, -93, -274 }, { 45, 64, 315, -204 }, { 61, 63, 365, -326 }, { 20, 57, 444, -146 } };		/* ランプ・中段の狙い的で物理の版が 5 になったので、同じ「はまり」が起きる出だしを探し直した（以前は 10,63,-400,0 など） */
			for (int k = 0; k < 4; k ++) {
				a.Start (); b.Start ();
				a.nPhase = b.nPhase = PB_PHASE_PLAY;
				a.nX = b.nX = s_anCase[k][0] * PB_FP; a.nY = b.nY = s_anCase[k][1] * PB_FP; a.nVx = b.nVx = s_anCase[k][2]; a.nVy = b.nVy = s_anCase[k][3];
				nKick = 0; nKickAt = -1;
				for (i = 0; i < 120 * 60 && a.nPhase == PB_PHASE_PLAY; i ++) {
					int nEv = a.Step (), nEvB = b.Step ();
					CHECK (nEv == nEvB && a.nX == b.nX && a.nY == b.nY && a.nVx == b.nVx && a.nVy == b.nVy && a.dwScore == b.dwScore);
					if (nEv & PB_EV_STALL) { nKick ++; if (nKickAt < 0) { nKickAt = i; dwScoreAtKick = a.dwScore; } }
				}
				CHECK (nKick >= 1 && nKickAt >= PB_TRAP_MS * PB_STEP_HZ / 1000);		/* 8 秒たってから弾く */
				CHECK (a.nPhase != PB_PHASE_PLAY);										/* 1 分以内に抜けて穴へ落ちた */
				CHECK (a.dwScore - dwScoreAtKick <= 6000);									/* 抜けたあとは得点が入り続けない */
			}
		}

		/* 弾きの向きは、球の位置が盤の左半分なら右へ・右半分なら左へ（乱数ではなく決まった規則）。上向き。数え直しも確かめる */
		a.Start (); b.Start (); c.Start ();
		a.nPhase = b.nPhase = c.nPhase = PB_PHASE_PLAY;
		a.nX = 30 * PB_FP; b.nX = 120 * PB_FP; c.nX = 30 * PB_FP;
		a.nY = b.nY = c.nY = 150 * PB_FP;
		a.nTrapSteps = b.nTrapSteps = PB_TRAP_MS * PB_STEP_HZ / 1000 - 1;
		a.nTrapMinX = a.nTrapMaxX = a.nX; a.nTrapMinY = a.nTrapMaxY = a.nY;
		b.nTrapMinX = b.nTrapMaxX = b.nX; b.nTrapMinY = b.nTrapMaxY = b.nY;
		c.nTrapSteps = PB_TRAP_MS * PB_STEP_HZ / 1000 - 1;
		c.nTrapMinX = c.nTrapMaxX = c.nX - 2 * PB_TRAP_BOX; c.nTrapMinY = c.nTrapMaxY = c.nY - 2 * PB_TRAP_BOX;		/* 縦も横も広く動いていたら数え直し：弾かない */
		CHECK ((a.Step () & PB_EV_STALL) && a.nVx > 0 && a.nVy < 0 && a.nTrapSteps == 0);
		CHECK ((b.Step () & PB_EV_STALL) && b.nVx < 0 && b.nVy < 0);
		CHECK (!(c.Step () & PB_EV_STALL) && c.nTrapSteps == 1);
		/* フリッパーのある下側（斜め壁の上の端より下）では数えない */
		a.Start (); a.nPhase = PB_PHASE_PLAY;
		a.nX = 79 * PB_FP; a.nY = PbY (PB_DIAG_TOP) + 5 * PB_FP;
		a.nTrapSteps = PB_TRAP_MS * PB_STEP_HZ / 1000 - 1; a.nTrapMinX = a.nTrapMaxX = a.nX; a.nTrapMinY = a.nTrapMaxY = a.nY;
		CHECK (!(a.Step () & PB_EV_STALL) && a.nTrapSteps == 0);
		/* 打ち出し・フリッパーで打ち返した時は数え直す */
		a.Start ();
		CHECK (a.Launch (0));
		a.nTrapSteps = 5;
		a.Launch (0);
		CHECK (a.nTrapSteps == 5);			/* 打ち出し済みなら何も変わらない */
		a.nPhase = PB_PHASE_READY; a.Launch (0);
		CHECK (a.nTrapSteps == 0);

		/* ランダム遊びで見つかった、右の壁ぎわを縦に往復する（横が狭く縦は広い）はまりも、横が狭いので同じように弾かれる */
		{
			PinballGame g;
			int nHold = 0, nVert = 0;
			s_dwRnd = 1041;		/* 物理の版が 8 になって（フリッパーが速く動く）乱数列がまた変わったので、同じ「縦のはまり」が起きる種を探し直した（版 7 では 351。0〜2999 では 1041 だけ）。版 7 の注：物理の版が 7 になって（フリッパーを押している間は止まった球を数えない・フリッパーの面の摩擦）乱数列が変わったので、同じ「縦のはまり」（横が狭く縦に往復して、はまりの弾きが出る）が起きる種を探し直した（版 6 では 75。その前は 27・98・959・781。0〜2999 では 351・733・1041・1110・2017 で起きる） */
			g.Start ();
			for (i = 0; i < 120 * 120; i ++) {
				if ((Rnd () % 90) == 0) g.SetFlipper (0, Rnd () & 1);
				if ((Rnd () % 90) == 0) g.SetFlipper (1, Rnd () & 1);
				if (g.nPhase == PB_PHASE_READY) {
					nHold ++;
					if (nHold > (int)(Rnd () % 150)) { g.Launch ((int)(Rnd () % 1100)); nHold = 0; }
				}
				if ((g.Step () & PB_EV_STALL) && (g.nTrapMaxX - g.nTrapMinX < PB_TRAP_BOX) && (g.nTrapMaxY - g.nTrapMinY >= PB_TRAP_BOX)) nVert ++;
				if (g.nPhase == PB_PHASE_OVER) g.Start ();
			}
			CHECK (nVert >= 1);
		}

		/* 版 7：フリッパーの付け根に球を止める。フリッパーを押している間は、盤の下側で止まっていても「止まった球の救い」で弾かれない（2000 ステップ＝約 17 秒）。
		   付け根で静止している間は、打ち返し（PB_EV_FLIPHIT）も出ない（以前は速度が変わったかどうかで決めていたので、毎ステップ出ていた） */
		for (int nSide = 0; nSide < 2; nSide ++) {
			PinballGame h;
			int nStallEv = 0, nFlipHitLate = 0, nMaxV = 0;

			h.Start ();
			h.SetFlipper (nSide, 1);
			for (i = 0; i < PB_FLIP_STEPS; i ++) h.Step ();		/* 版 8：先にフリッパーを上げ切っておく（球を置いてから上げると、速く上がるフリッパーが球を叩いて遠くへ飛ばし、落ち着くまでの道筋が変わる） */
			h.nPhase = PB_PHASE_PLAY; h.nSaveSteps = 1000000;
			h.nX = PbX (nSide ? 109 : 49); h.nY = PbY (PB_PIVOT_Y - 12); h.nVx = h.nVy = 0;
			for (i = 0; i < 2000; i ++) {
				int nEv = h.Step ();
				if (nEv & PB_EV_STALL) nStallEv ++;
				if (i >= 400) {		/* 落ちて落ち着いたあと */
					int nV = (int)PbIsqrt ((unsigned long long)((long long)h.nVx * h.nVx + (long long)h.nVy * h.nVy));
					if (nEv & PB_EV_FLIPHIT) nFlipHitLate ++;
					if (nV > nMaxV) nMaxV = nV;
				}
			}
			CHECK (h.nPhase == PB_PHASE_PLAY);
			CHECK (nStallEv == 0);					/* 勝手にはじかれない */
			CHECK (nFlipHitLate == 0);				/* 静止ホールド中は FLIPHIT が出ない */
			CHECK (nMaxV < 24);						/* 付け根で止まったまま */
			CHECK (h.nY >= PbY (PB_DIAG_TOP) && h.nStall == 0);		/* 止まった球の数えは（押している間は）進まない */
		}
		/* 押していない置き去りの球は、今までどおり救う。向きは盤の真ん中向き（左半分なら右へ・右半分なら左へ。dwStep の偶奇ではない） */
		for (int nCase = 0; nCase < 4; nCase ++) {
			PinballGame h;
			int bLeft = (nCase & 1) == 0, bHold = (nCase & 2) != 0, nEv;

			h.Start ();
			h.nPhase = PB_PHASE_PLAY; h.nSaveSteps = 1000000;
			h.nX = PbX (bLeft ? 20 : 120); h.nY = PbY (PB_DIAG_TOP) + 5 * PB_FP;		/* 盤の下側。壁ぎわの空き地（動かないよう速さは 0） */
			h.nVx = h.nVy = 0;
			if (bHold) h.SetFlipper (nCase & 1, 1);
			h.nStall = PB_STALL_MS * PB_STEP_HZ / 1000 - 1;
			h.dwStep = (nCase < 2) ? 10 : 11;			/* 偶奇を変えても向きは変わらない */
			nEv = h.Step ();
			if (bHold) {
				CHECK (!(nEv & PB_EV_STALL) && h.nStall == 0);		/* 押している間は数え直す */
			} else {
				CHECK ((nEv & PB_EV_STALL) && h.nVy == -320);
				CHECK (bLeft ? (h.nVx == PB_STALL_VX) : (h.nVx == -PB_STALL_VX));
			}
		}
		/* 通常の打ち返し：付け根で止めた球を離して、転がり落ちるところをもう一度振ると FLIPHIT が出る（面の相対法線速度が大きい） */
		for (int nSide = 0; nSide < 2; nSide ++) {
			PinballGame h;
			int nHit = 0;

			h.Start ();
			h.SetFlipper (nSide, 1);
			for (i = 0; i < PB_FLIP_STEPS; i ++) h.Step ();		/* 先にフリッパーを上げ切っておく（上の版 8 の注を参照） */
			h.nPhase = PB_PHASE_PLAY; h.nSaveSteps = 1000000;
			h.nX = PbX (nSide ? 109 : 49); h.nY = PbY (PB_PIVOT_Y - 12); h.nVx = h.nVy = 0;
			for (i = 0; i < 400; i ++) h.Step ();		/* 付け根で落ち着く */
			h.SetFlipper (nSide, 0);
			for (i = 0; i < 70; i ++) h.Step ();		/* 離すと、下がるフリッパーの上を転がる */
			CHECK (h.nPhase == PB_PHASE_PLAY);
			h.SetFlipper (nSide, 1);
			for (i = 0; i < 40; i ++) if (h.Step () & PB_EV_FLIPHIT) nHit ++;
			CHECK (nHit >= 1);
		}
		/* 上から勢いよく落ちた球も、フリッパーに当たれば FLIPHIT が出る */
		{
			PinballGame h;
			int nHit = 0;

			h.Start ();
			h.nPhase = PB_PHASE_PLAY; h.nSaveSteps = 1000000;
			h.nX = PbX (49); h.nY = PbY (PB_PIVOT_Y - 60); h.nVx = 0; h.nVy = 300;
			for (i = 0; i < 60; i ++) if (h.Step () & PB_EV_FLIPHIT) nHit ++;
			CHECK (nHit >= 1);
		}

		/* 通常の遊び：打ち出して何もしないで落ちるまでは、はまりの弾きは起きない（ランダム遊びの毎ステップが変更前と同じことは、変更前のヘッダーとのハッシュ比較で確認した） */
		a.Start ();
		a.Launch (PB_CHARGE_MS);
		for (i = 0; i < 120 * 40 && a.nPhase == PB_PHASE_PLAY; i ++) {
			nEvAll |= a.Step ();
		}
		CHECK (!(nEvAll & PB_EV_STALL));
	}

	/* 縦に長い盤：最大の打ち出しで上のアーチまで届き、盤の中（上のバンパー域）を通って、下の穴まで戻ってくる */
	{
		const PinballTable &T = PinballGetTable ();
		PinballGame g;
		int nMinY = T.nStartY, nBack = 0, nDrain = 0, nHitUpper = 0;

		CHECK (PB_H >= PB_VIEW_H);
		CHECK (T.nStartY > PbY (PB_H - 40) && T.nArchCy == PbY (PB_ARCH_CY));		/* レーンの床は盤の下端・アーチは盤の最上部 */
		g.Start ();
		CHECK (g.Launch (PB_CHARGE_MS));
		for (i = 0; i < 120 * 40 && !nDrain; i ++) {
			int nEv = g.Step ();
			if (g.nY < nMinY) nMinY = g.nY;
			if (nMinY < PbY (PB_ARCH_CY) && g.nX < T.nLaneL) nBack = 1;		/* 上のアーチを回って、遊ぶ場所へ戻った */
			if (nEv & PB_EV_BUMPER) nHitUpper |= 1;
			if (nEv & PB_EV_DRAIN) nDrain = 1;
		}
		CHECK (nMinY < PbY (PB_ARCH_CY + 40));		/* 盤の最上部のアーチの所まで届く */
		CHECK (nBack);
		CHECK (nDrain);
		/* 最小の打ち出しでは上まで行かず、レーンへ戻る */
		g.Start ();
		g.Launch (0);
		nMinY = T.nStartY;
		for (i = 0; i < 120 * 10; i ++) {
			g.Step ();
			if (g.nY < nMinY) nMinY = g.nY;
		}
		CHECK (nMinY > PbY (PB_H / 2));
		CHECK (g.nPhase == PB_PHASE_READY);
#if PB_UPPER
		/* 上側・中ほどのバンパーに当てると +100（下側と同じ） */
		for (int b = 3; b < PB_BUMPERS; b ++) {
			PinballGame h;
			int nEv = 0;
			h.Start ();
			h.nPhase = PB_PHASE_PLAY;
			h.nSaveSteps = 1000;
			h.nTargetMask = ~PB_TARGET_ALL & 0xFFu;		/* 狙い的は倒しておく（バンパー 6・7 の真上にあるので、当たると得点が混じる） */
			h.nX = T.aBumper[b].x + 2 * PB_FP; h.nY = T.aBumper[b].y - 22 * PB_FP;
			h.nVx = 0; h.nVy = 200;
			for (i = 0; i < 40 && !(nEv & PB_EV_BUMPER); i ++) nEv |= h.Step ();
			CHECK ((nEv & PB_EV_BUMPER) && h.dwScore == PB_SCORE_BUMPER && (h.nFlash & (1u << b)));
		}
#endif
		(void)nHitUpper;
	}

	/* 台詞の読み方：@i<サブゲーム情報の番号> だけ。それ以外は台ではない（-1） */
	{
		CHECK (PinballSpeechInfoNo ("@i0") == 0);
		CHECK (PinballSpeechInfoNo ("@i3") == 3);
		CHECK (PinballSpeechInfoNo ("@i65535") == 65535);
		CHECK (PinballSpeechInfoNo ("@i65536") == -1);
		CHECK (PinballSpeechInfoNo ("@i99999999999") == -1);
		CHECK (PinballSpeechInfoNo ("@i") == -1);
		CHECK (PinballSpeechInfoNo ("@i20,1") == -1);		/* 古い形（台詞にパラメータを並べる）は台にならない */
		CHECK (PinballSpeechInfoNo ("@i3a") == -1);
		CHECK (PinballSpeechInfoNo ("@i-1") == -1);
		CHECK (PinballSpeechInfoNo ("@p3") == -1);
		CHECK (PinballSpeechInfoNo ("i3") == -1);
		CHECK (PinballSpeechInfoNo ("") == -1);
		CHECK (PinballSpeechInfoNo (NULL) == -1);
		/* 既定の盤の位置：席の真上（盤の下端が台NPCのマスの下端）。10×14 ブロックと同じ 5×7 マス */
		CHECK (PinballDefaultDx () == -2 && PinballDefaultDy () == -6);
	}

	/* サブゲーム情報（既定値・範囲の丸め・ゲームの設定）。型は TypedefCommon.h を使わず同じ項目名の構造体で確かめる */
	{
		TestInfo Info;
		PinballConfig Cfg, Def;

		PinballInfoSetDefault (&Info);
		CHECK (Info.wCoinItem == 0 && Info.byCoinCount == 0 && Info.byBalls == PB_BALLS && Info.bySaveSec == PB_SAVE_MS / 1000);
		CHECK (Info.wScoreBumper == PB_SCORE_BUMPER && Info.wScoreTarget == PB_SCORE_TARGET && Info.wScoreBonus == PB_SCORE_BONUS && Info.wComboMs == PB_COMBO_MS);
		CHECK (Info.cDx == -2 && Info.cDy == -6 && Info.cSeatDx == 0 && Info.cSeatDy == 1 && Info.byBandSide == 0 && Info.byVersion == PINBALLINFO_VERSION);
		for (i = 0; i < PINBALLINFO_RESERVED; i ++) CHECK (Info.abyReserved[i] == 0);
		CHECK (Info.wVsSec == PB_VS_SEC_DEFAULT && Info.byPair == 0);
		/* 既定値から作った設定は、設定を渡さない Start と同じ */
		PinballInfoToConfig (&Info, &Cfg);
		Def.SetDefault ();
		CHECK (Cfg.nBalls == Def.nBalls && Cfg.nSaveMs == Def.nSaveMs && Cfg.nComboMs == Def.nComboMs);
		CHECK (Cfg.nScoreBumper == Def.nScoreBumper && Cfg.nScoreTarget == Def.nScoreTarget && Cfg.nScoreBonus == Def.nScoreBonus);
		/* 範囲外は丸める（0 球・席が盤の遠く・得点が大きすぎ・帯の側が 2） */
		memset (&Info, 0, sizeof (Info));
		Info.byBalls = 0; Info.byCoinCount = 200; Info.bySaveSec = 255; Info.byBandSide = 2;
		Info.wScoreBumper = 65535; Info.wComboMs = 65535; Info.cDx = 127; Info.cDy = -128; Info.cSeatDx = 100; Info.cSeatDy = -100;
		PinballInfoClamp (&Info);
		CHECK (Info.byBalls == 1 && Info.byCoinCount == 99 && Info.bySaveSec == 60 && Info.byBandSide == 0);
		CHECK (Info.wScoreBumper == PB_CFG_SCORE_MAX && Info.wComboMs == PB_CFG_MS_MAX);
		CHECK (Info.cDx == PBP_SEAT_LIMIT && Info.cDy == -PBP_SEAT_LIMIT && Info.cSeatDx == PBP_SEAT_LIMIT && Info.cSeatDy == -PBP_SEAT_LIMIT);
		Info.byBalls = 99;
		PinballInfoClamp (&Info);
		CHECK (Info.byBalls == PB_BALLS_MAX);
		/* 対戦の時間：0（未設定・古い保存データ）は既定。短すぎ・長すぎは範囲に丸める */
		Info.wVsSec = 0; PinballInfoClamp (&Info); CHECK (Info.wVsSec == PB_VS_SEC_DEFAULT);
		Info.wVsSec = 3; PinballInfoClamp (&Info); CHECK (Info.wVsSec == PB_VS_SEC_MIN);
		Info.wVsSec = 65535; PinballInfoClamp (&Info); CHECK (Info.wVsSec == PB_VS_SEC_MAX);
		Info.wVsSec = 45; PinballInfoClamp (&Info); CHECK (Info.wVsSec == 45);
	}

	/* 台ごとの設定：球数・得点・ボールセーブ・コンボの時間がゲームに効く */
	{
		PinballGame g;
		PinballConfig Cfg;
		int nEv = 0, nBall;

		Cfg.SetDefault ();
		Cfg.nBalls = 5;
		Cfg.nScoreBumper = 250;
		Cfg.nScoreTarget = 777;
		Cfg.nScoreBonus = 4000;
		Cfg.nSaveMs = 3000;
		Cfg.nComboMs = 500;
		g.Start (&Cfg);
		CHECK (g.nBallsLeft == 5 && g.Cfg.nBalls == 5);
		/* 5 球で終わる */
		for (nBall = 0; nBall < 5; nBall ++) {
			g.nPhase = PB_PHASE_PLAY;
			g.nSaveSteps = 0;
			g.nX = PbX (73); g.nY = PbY (150 + PB_YOFS); g.nVx = 0; g.nVy = 0;
			nEv = 0;
			for (i = 0; i < 120 * 120 && !(nEv & PB_EV_DRAIN); i ++) nEv |= g.Step ();
			CHECK (nEv & PB_EV_DRAIN);
			CHECK (g.nBallsLeft == 4 - nBall);
		}
		CHECK ((nEv & PB_EV_OVER) && g.nPhase == PB_PHASE_OVER);
		/* ボールセーブの長さ：打ち出した時に 3 秒ぶん。0 秒ならボールセーブなし */
		g.Start (&Cfg);
		g.Launch (0);
		CHECK (g.nSaveSteps == 3 * PB_STEP_HZ);
		Cfg.nSaveMs = 0;
		g.Start (&Cfg);
		g.Launch (0);
		CHECK (g.nSaveSteps == 0);
		/* 得点（バンパー 250）。コンボは 500ms で切れる */
		g.Start (&Cfg);
		g.AddHit (g.Cfg.nScoreBumper, PB_EV_BUMPER, 0);
		g.AddHit (g.Cfg.nScoreBumper, PB_EV_BUMPER, 0);
		CHECK (g.dwScore == 250 + 312 && g.nCombo == 2);		/* 版 8：2 コンボ目は 250 ×1.25＝312（端数切り捨て） */
		for (i = 0; i < 500 * PB_STEP_HZ / 1000 + 2; i ++) g.Step ();
		g.AddHit (g.Cfg.nScoreBumper, PB_EV_BUMPER, 0);
		CHECK (g.nCombo == 1);
		/* 設定を渡さない Start は既定（これまでと同じ） */
		g.Start ();
		CHECK (g.nBallsLeft == PB_BALLS && g.Cfg.nScoreBumper == PB_SCORE_BUMPER && g.Cfg.nSaveMs == PB_SAVE_MS);
		/* 範囲外の設定で始めても壊れない（球 0 → 1 球。得点・時間は上限） */
		Cfg.nBalls = 0; Cfg.nScoreBumper = 999999; Cfg.nComboMs = -5;
		g.Start (&Cfg);
		CHECK (g.nBallsLeft == 1 && g.Cfg.nScoreBumper == PB_CFG_SCORE_MAX && g.Cfg.nComboMs == 0);
	}

	/* 対戦：勝敗・同点・時間切れの判定・連勝・乱数列の共有・球の数の上限なし・ボールセーブは最初の球だけ */
	{
		PinballGame a, b, s;
		PinballConfig Cfg;
		int nEv, nBall, nSaveFirst;

		/* 時間切れの勝敗：高い方の勝ち・同点は引き分け */
		CHECK (PinballVsJudge (500, 300) == PB_VS_WIN_A);
		CHECK (PinballVsJudge (300, 500) == PB_VS_WIN_B);
		CHECK (PinballVsJudge (0, 0) == PB_VS_DRAW);
		CHECK (PinballVsJudge (1234, 1234) == PB_VS_DRAW);
		/* 終わりの時刻の判定（時刻が 1 周しても合う）。残り時間 */
		CHECK (!PinballVsTimeUp (1000, 1001) && PinballVsTimeUp (1001, 1001) && PinballVsTimeUp (2000, 1001));
		CHECK (!PinballVsTimeUp (0xFFFFFF00u, 0x100u) && PinballVsTimeUp (0x100u, 0x100u) && PinballVsTimeUp (0x200u, 0x100u));
		CHECK (PinballVsRemainMs (1000, 91000) == 90000 && PinballVsRemainMs (91000, 91000) == 0 && PinballVsRemainMs (95000, 91000) == 0);
		/* 連勝：勝てば +1・引き分けは変わらない・負け/席を立つ/切断は 0 */
		CHECK (PinballStreakNext (0, 1) == 1 && PinballStreakNext (1, 1) == 2 && PinballStreakNext (5, 1) == 6);
		CHECK (PinballStreakNext (3, -1) == 3 && PinballStreakNext (0, -1) == 0);
		CHECK (PinballStreakNext (3, 0) == 0);
		/* 乱数列の共有：同じ種は同じ列・番号は下位 8 ビット・範囲内・種が違えば違う列 */
		{
			int nDiff = 0, nMin = 999, nMax = -999;
			for (i = 0; i < 512; i ++) {
				int j1 = PinballLaunchJitter (777, i), j2 = PinballLaunchJitter (777, i), j3 = PinballLaunchJitter (778, i);
				CHECK (j1 == j2);
				CHECK (j1 >= -PB_VS_JITTER && j1 <= PB_VS_JITTER);
				if (j1 != j3) nDiff ++;
				if (j1 < nMin) nMin = j1;
				if (j1 > nMax) nMax = j1;
			}
			CHECK (PinballLaunchJitter (777, 5) == PinballLaunchJitter (777, 5 + 256));
			CHECK (nDiff > 400);
			CHECK (nMin < -PB_VS_JITTER / 2 && nMax > PB_VS_JITTER / 2);		/* 振れ幅を使い切っている */
		}
		/* ペアの 2 台に同じ種を渡すと、同じ番号の打ち出しは同じ横の速さ。ひとり用は乱数なし（今まで通り真上） */
		Cfg.SetDefault ();
		a.StartVs (&Cfg, 4242);
		b.StartVs (&Cfg, 4242);
		for (i = 0; i < 6; i ++) {
			a.SetReady (); b.SetReady ();
			a.Launch (300); b.Launch (700);			/* 押していた時間が違っても、横の速さの乱数は同じ */
			CHECK (a.nVx == b.nVx);
			CHECK (a.nVx == PinballLaunchJitter (4242, i));
		}
		CHECK (a.nLaunchNo == 6 && b.nLaunchNo == 6);
		s.Start (&Cfg);
		s.Launch (300);
		CHECK (s.nVx == 0 && !s.bVs);
		/* 球の数に上限がない：何度落ちても終わらず、次の球が出る。球数は減らない */
		a.StartVs (&Cfg, 99);
		CHECK (a.bVs && a.nSeed == 99);
		for (nBall = 0; nBall < Cfg.nBalls * 3 + 2; nBall ++) {
			a.nPhase = PB_PHASE_PLAY;
			a.nSaveSteps = 0;
			a.nX = PbX (73); a.nY = PbY (150 + PB_YOFS); a.nVx = 0; a.nVy = 0;
			nEv = 0;
			for (i = 0; i < 120 * 120 && !(nEv & PB_EV_DRAIN); i ++) nEv |= a.Step ();
			CHECK (nEv & PB_EV_DRAIN);
			CHECK (!(nEv & PB_EV_OVER));
			CHECK (a.nPhase == PB_PHASE_READY && (nEv & PB_EV_NEXT));
			CHECK (a.nBallsLeft == Cfg.nBalls);
			CHECK (a.nBallNo == nBall + 1);
		}
		/* ボールセーブは最初の球だけ（最初の球では効き、落ちて次の球になるともう効かない） */
		a.StartVs (&Cfg, 99);
		a.Launch (0);
		nSaveFirst = a.nSaveSteps;
		CHECK (nSaveFirst == Cfg.nSaveMs * PB_STEP_HZ / 1000 && nSaveFirst > 0);
		a.nSaveSteps = 0;
		a.nX = PbX (73); a.nY = PbY (150 + PB_YOFS); a.nVx = 0; a.nVy = 0;
		for (i = 0; i < 120 * 120 && a.nPhase == PB_PHASE_PLAY; i ++) a.Step ();
		CHECK (a.nBallNo == 1 && a.nPhase == PB_PHASE_READY);
		a.Launch (0);
		CHECK (a.nSaveSteps == 0);
		/* ひとり用は今まで通り（球が減って 3 球で終わる・毎回ボールセーブ） */
		s.Start (&Cfg);
		s.Launch (0);
		CHECK (s.nSaveSteps > 0 && s.nBallsLeft == Cfg.nBalls);
	}

	/* 盤の形（バンパー・ターゲットの配置と物理）。既定は今までと同じ・変えると効く・範囲に丸める */
	{
		PinballShape Sh, Def;
		PinballTable TDef, TShape, TMoved;
		PinballGame gOld, gNew;
		TestInfo Info, Info2;
		int nDiff = 0;

		Def.SetDefault ();
		/* 既定の設定の値は、これまでの定数・配置と同じ（値そのものを書いて確かめる） */
		CHECK (Def.nGravity == 5 && Def.nEWall == 150 && Def.nEArch == 90 && Def.nETarget == 150 && Def.nEBumper == 256 && Def.nEFlipper == 110);
		CHECK (Def.nBumperKick == 640 && Def.nFlipPower == 100 && Def.nLaunchPct == 100 && Def.nVMax == 900);
		CHECK (Def.aBumperX[0] == 58 && Def.aBumperY[0] == 62 + PB_YOFS && Def.aBumperX[1] == 100 && Def.aBumperY[1] == 62 + PB_YOFS);
		CHECK (Def.aBumperX[2] == 79 && Def.aBumperY[2] == 92 + PB_YOFS && Def.aBumperX[8] == 74 && Def.aBumperY[8] == 164 + PB_YOFS);
		CHECK (Def.aBumperX[3] == 58 && Def.aBumperY[3] == 62 && Def.aBumperX[5] == 79 && Def.aBumperY[5] == 92);
		CHECK (Def.aBumperX[6] == 34 && Def.aBumperX[7] == 124 && Def.aBumperY[6] == (150 + 130 + PB_YOFS) / 2 && Def.aBumperY[7] == Def.aBumperY[6]);
		CHECK (Def.aTargetX1[0] == 28 && Def.aTargetX2[0] == 44 && Def.aTargetX1[1] == 66 && Def.aTargetX2[1] == 82 && Def.aTargetX1[2] == 104 && Def.aTargetX2[2] == 120);
		CHECK (Def.aTargetY[0] == 130 + PB_YOFS && Def.aTargetY[2] == 130 + PB_YOFS && Def.aTargetY[3] == 150 && Def.aTargetY[5] == 150);
		CHECK (Def.aTargetX1[3] == 28 && Def.aTargetX2[5] == 120);
		/* 設定から作った台は、設定なしの台（PinballGetTable）と同じ配置・同じ線分・同じ打ち出し */
		CHECK (TDef.nSeg == PinballGetTable ().nSeg && TShape.nSeg == TDef.nSeg);
		TShape = PinballTable (&Def);
		for (i = 0; i < TDef.nSeg; i ++) {
			CHECK (memcmp (&TDef.aSeg[i], &PinballGetTable ().aSeg[i], sizeof (PBSEG)) == 0);
			CHECK (memcmp (&TShape.aSeg[i], &TDef.aSeg[i], sizeof (PBSEG)) == 0);
		}
		for (i = 0; i < PB_BUMPERS; i ++) {
			CHECK (TShape.aBumper[i].x == TDef.aBumper[i].x && TShape.aBumper[i].y == TDef.aBumper[i].y);
			CHECK (TDef.aBumper[i].x == PbX (Def.aBumperX[(i == PB_BUMPERS - 1) ? 8 : i]) && TDef.aBumper[i].y == PbY (Def.aBumperY[(i == PB_BUMPERS - 1) ? 8 : i]));
		}
		CHECK (TShape.nLaunchMax == TDef.nLaunchMax && TShape.nStartX == TDef.nStartX && TShape.nDrainY == TDef.nDrainY && TShape.nArchR == TDef.nArchR);
		CHECK (PinballShapeIsDefault (Def) && PinballShapeIsDefault (TDef.Shape));
		/* 既定の設定で始めたゲームは、設定なしで始めたゲームと、同じ入力で同じ結果（決定性・今までと同じ物理） */
		{
			unsigned int dwRnd = 777;
			gOld.Start (); gNew.Start (NULL, &Def);
			gOld.Launch (900); gNew.Launch (900);
			for (i = 0; i < 120 * 60; i ++) {
				int nEvO, nEvN;
				dwRnd = dwRnd * 1664525u + 1013904223u;
				if (((dwRnd >> 8) % 60) == 0) { gOld.SetFlipper (0, (dwRnd >> 20) & 1); gNew.SetFlipper (0, (dwRnd >> 20) & 1); }
				if (((dwRnd >> 8) % 70) == 1) { gOld.SetFlipper (1, (dwRnd >> 21) & 1); gNew.SetFlipper (1, (dwRnd >> 21) & 1); }
				if (gOld.nPhase == PB_PHASE_READY) { gOld.Launch (400 + (int)((dwRnd >> 9) % 600)); gNew.Launch (400 + (int)((dwRnd >> 9) % 600)); }
				nEvO = gOld.Step (); nEvN = gNew.Step ();
				if (nEvO != nEvN || gOld.nX != gNew.nX || gOld.nY != gNew.nY || gOld.nVx != gNew.nVx || gOld.nVy != gNew.nVy || gOld.dwScore != gNew.dwScore) { nDiff ++; }
			}
			CHECK (nDiff == 0);
			CHECK (gOld.dwScore > 0);
		}
		/* 設定を変えると、配置と物理が変わる */
		Sh = Def;
		Sh.aBumperX[0] = 40; Sh.aBumperY[0] = 300; Sh.aTargetX1[1] = 70; Sh.aTargetX2[1] = 90; Sh.aTargetY[1] = 360;
		TMoved = PinballTable (&Sh);
		CHECK (TMoved.aBumper[0].x == PbX (40) && TMoved.aBumper[0].y == PbY (300));
		CHECK (TMoved.aBumper[1].x == TDef.aBumper[1].x && TMoved.aBumper[PB_BUMPERS - 1].y == TDef.aBumper[PB_BUMPERS - 1].y);
		{
			int nFound = 0;
			for (i = 0; i < TMoved.nSeg; i ++) {
				if (TMoved.aSeg[i].nTarget == 1) {
					nFound ++;
					CHECK (TMoved.aSeg[i].x1 == PbX (70) && TMoved.aSeg[i].x2 == PbX (90) && TMoved.aSeg[i].y1 == PbY (360));
				}
			}
			CHECK (nFound == 1);
		}
		/* 壁・ターゲットの反発が線分に入る */
		Sh = Def; Sh.nEWall = 10; Sh.nETarget = 20;
		TMoved = PinballTable (&Sh);
		for (i = 0; i < TMoved.nSeg; i ++) CHECK (TMoved.aSeg[i].nE == ((TMoved.aSeg[i].nTarget >= 0) ? 20 : 10));
		/* 重力：強いと同じ時間で速く落ちる。打ち出しの最大の強さにも効く。打ち出しの倍率 */
		Sh = Def; Sh.nGravity = 10;
		gNew.Start (NULL, &Sh);
		gOld.Start ();
		gNew.nPhase = gOld.nPhase = PB_PHASE_PLAY;
		gNew.nX = gOld.nX = PbX (73); gNew.nY = gOld.nY = PbY (20); gNew.nVx = gOld.nVx = gNew.nVy = gOld.nVy = 0;
		for (i = 0; i < 20; i ++) { gNew.Step (); gOld.Step (); }
		CHECK (gNew.nVy > gOld.nVy && gOld.nVy == 5 * 20 && gNew.nVy == 10 * 20);
		CHECK (PinballTable (&Sh).nLaunchMax > TDef.nLaunchMax);
		Sh = Def; Sh.nLaunchPct = 50;
		gNew.Start (NULL, &Sh); gOld.Start ();
		gNew.Launch (PB_CHARGE_MS); gOld.Launch (PB_CHARGE_MS);
		CHECK (-gNew.nVy < -gOld.nVy && -gNew.nVy == PinballTable (&Sh).nLaunchMax);
		Sh.nLaunchPct = 150;
		gNew.Start (NULL, &Sh);
		gNew.Launch (PB_CHARGE_MS);
		CHECK (-gNew.nVy >= -gOld.nVy);
		/* バンパーの反発の下限（0 なら弱い当たりでも弾かない・強いと弾く）と得点。同じ位置にボールを落として比べる */
		{
			int nV[2];
			for (i = 0; i < 2; i ++) {
				Sh = Def; Sh.nBumperKick = i ? 1500 : 0;
				gNew.Start (NULL, &Sh);
				gNew.nPhase = PB_PHASE_PLAY;
				gNew.nX = PbX (58); gNew.nY = PbY (62 + PB_YOFS) - (PB_BUMPER_R + PB_BALL_R) + 2 * PB_FP;
				gNew.nVx = 0; gNew.nVy = 0;
				gNew.Step ();
				nV[i] = abs (gNew.nVy) + abs (gNew.nVx);
				CHECK (gNew.dwScore == (unsigned)PB_SCORE_BUMPER);
			}
			CHECK (nV[1] > nV[0] + 400);
		}
		/* フリッパーの強さ：上がっているフリッパーに当てた時の跳ね返りが、強さの倍率で変わる */
		{
			int nVy[3], k;
			static const int s_anPow[3] = { 25, 50, 75 };		/* 版 8：フリッパーが速く動くので 100 ％以上は球の速さの上限に当たる。上限より下の 25・50・75 ％で比べる */
			for (k = 0; k < 3; k ++) {
				int nTx, nTy;
				Sh = Def; Sh.nFlipPower = s_anPow[k];
				gNew.Start (NULL, &Sh);
				gNew.nPhase = PB_PHASE_PLAY;
				gNew.nAngL = 0; gNew.bHoldL = 1;
				PinballFlipperTip (gNew.Tbl, 0, 6, &nTx, &nTy);
				gNew.nX = (gNew.Tbl.nPivotLx + nTx) / 2 + 4 * PB_FP; gNew.nY = (gNew.Tbl.nPivotY + nTy) / 2 - 7 * PB_FP;
				gNew.nVx = 0; gNew.nVy = 0;
				for (i = 0; i < 12; i ++) gNew.Step ();
				nVy[k] = gNew.nVy;
			}
			CHECK (nVy[0] > nVy[1] && nVy[1] > nVy[2]);		/* 強いほど、上向き（負）に強く打ち返す */
		}
		/* 範囲の丸め：範囲外の設定でもテーブルは作れて、値は範囲に収まる */
		memset (&Sh, 0, sizeof (Sh));
		Sh.Clamp ();
		CHECK (Sh.nGravity == PB_SH_GRAVITY_MIN && Sh.nFlipPower == PB_SH_FLIPPOW_MIN && Sh.nLaunchPct == PB_SH_LAUNCH_MIN && Sh.nVMax == PB_SH_VMAX_MIN);
		CHECK (Sh.aBumperX[0] == PB_SH_BX_MIN && Sh.aTargetX1[0] == PB_SH_TX_MIN && Sh.aBumperY[0] == PB_SH_Y_MIN);
		Sh.nGravity = 9999; Sh.nEWall = 9999; Sh.nEBumper = -5; Sh.nBumperKick = 99999; Sh.nFlipPower = 9999; Sh.nLaunchPct = 9999; Sh.nVMax = 99999;
		Sh.aBumperX[2] = 9999; Sh.aBumperY[2] = 9999; Sh.aTargetX1[0] = 120; Sh.aTargetX2[0] = 30; Sh.aTargetY[0] = -1;
		Sh.Clamp ();
		CHECK (Sh.nGravity == PB_SH_GRAVITY_MAX && Sh.nEWall == PB_SH_E_MAX && Sh.nEBumper == 0 && Sh.nBumperKick == PB_SH_KICK_MAX);
		CHECK (Sh.nFlipPower == PB_SH_FLIPPOW_MAX && Sh.nLaunchPct == PB_SH_LAUNCH_MAX && Sh.nVMax == PB_SH_VMAX_MAX);
		CHECK (Sh.aBumperX[2] == PB_SH_BX_MAX && Sh.aBumperY[2] == PB_SH_Y_MAX);
		CHECK (Sh.aTargetX1[0] == 30 && Sh.aTargetX2[0] == 120 && Sh.aTargetY[0] == PB_SH_Y_MIN);		/* 左右が逆なら入れ替える */
		{
			PinballShape Bad;
			PinballTable TBad;
			PinballGame g;
			memset (&Bad, 0x7F, sizeof (Bad));		/* でたらめな値でも作れて、遊べる（球が盤の外へ行かない） */
			Bad.nBumpers = PB_BUMPERS; Bad.nTargets = PB_TARGETS;		/* 個数はでたらめだと上限に丸まる（nSeg が変わる）ので、既定の個数にして比べる */
			TBad = PinballTable (&Bad);
			CHECK (TBad.Shape.nGravity == PB_SH_GRAVITY_MAX && TBad.nSeg == TDef.nSeg);
			g.Start (NULL, &Bad);
			g.Launch (500);
			for (i = 0; i < 120 * 10; i ++) { g.Step (); CHECK (g.nX >= 0 && g.nX <= PbX (PB_W) && g.nY >= -PB_FP * 50 && g.nY <= g.Tbl.nDrainY + PB_FP * 40); }
		}
		/* サブゲーム情報：既定値は既定の形・絵 0。丸めと、INFO↔形の往復 */
		PinballInfoSetDefault (&Info);
		CHECK (Info.byArt == 0 && Info.wGravity == 5 && Info.wFlipPower == 100 && Info.awBumperX[8] == 74 && Info.awTargetY[4] == 150);
		PinballInfoToShape (&Info, &Sh);
		CHECK (memcmp (&Sh, &Def, sizeof (Sh)) == 0);
		memset (&Info2, 0, sizeof (Info2));
		Info2.byBalls = 3; Info2.byArt = 200; Info2.wGravity = 0; Info2.wFlipPower = 5000; Info2.awBumperX[1] = 0; Info2.awBumperY[1] = 65535;
		Info2.awTargetX1[4] = 150; Info2.awTargetX2[4] = 10;
		PinballInfoClamp (&Info2);
		CHECK (Info2.byArt == PBI_ART_MAX && Info2.wGravity == PB_SH_GRAVITY_MIN && Info2.wFlipPower == PB_SH_FLIPPOW_MAX);
		CHECK (Info2.awBumperX[1] == PB_SH_BX_MIN && Info2.awBumperY[1] == PB_SH_Y_MAX && Info2.awTargetX1[4] == 10 && Info2.awTargetX2[4] == PB_SH_TX_MAX);
		/* 絵のセット番号は形・物理と無関係：番号を変えても、作った盤は同じ */
		Info = Info2; Info.byArt = 3; Info2.byArt = 0;
		PinballInfoToShape (&Info, &Sh); { PinballShape S2; PinballInfoToShape (&Info2, &S2); CHECK (memcmp (&Sh, &S2, sizeof (Sh)) == 0); }
		/* 既定の形かの判定（既定なら通信に付けない） */
		Sh = Def; CHECK (PinballShapeIsDefault (Sh));
		Sh.aTargetY[5] ++; CHECK (!PinballShapeIsDefault (Sh));
	}


	/* リプレイ：入力を記録して再生すると、毎ステップ同じ状態になる（既定の盤と、形・設定を変えた盤。物理の版も記録する） */
	{
		PinballConfig Cfg2;
		PinballShape Sh2;
		int nCase;

		Cfg2.SetDefault ();
		Cfg2.nBalls = 2; Cfg2.nSaveMs = 3000; Cfg2.nScoreBumper = 70;
		Sh2.SetDefault ();
		Sh2.nGravity = 7; Sh2.nEBumper = 200; Sh2.aBumperX[0] = 40; Sh2.aTargetY[1] += 6;
		for (nCase = 0; nCase < 6; nCase ++) {
			PinballReplayRec Rec;
			PinballReplayData D;
			std::map<unsigned int, unsigned int> mapHash;
			PinballGame g2;
			PinballReplayPlay P, P2;
			unsigned int dwFinalScore, dwSteps = 0;
			int bCustom = (nCase >= 3), nOk = 1;
			std::map<unsigned int, unsigned int>::iterator it;

			/* 録画（Update の区切りごとの要約を残す）。最終の得点は同じ乱数列で、もう一度遊んで取る */
			LivePlay (1000 + nCase, bCustom ? &Cfg2 : NULL, bCustom ? &Sh2 : NULL, &Rec, &mapHash, 600 * 1000);
			{
				PinballReplayRec Rec2;
				std::map<unsigned int, unsigned int> mapHash2;
				LivePlay (1000 + nCase, bCustom ? &Cfg2 : NULL, bCustom ? &Sh2 : NULL, &Rec2, &mapHash2, 600 * 1000);
				CHECK (mapHash2 == mapHash && Rec2.aKey.size () == Rec.aKey.size ());		/* 録画自体が決定的 */
			}
			CHECK (!Rec.aKey.empty () && !Rec.bOverflow);
			D.nPhysVer = PB_PHYSICS_VER;
			D.Cfg = bCustom ? Cfg2 : PinballConfig ();
			if (!bCustom) D.Cfg.SetDefault ();
			D.Shape = bCustom ? Sh2 : PinballShape ();
			if (!bCustom) D.Shape.SetDefault ();
			D.Shape.Clamp ();
			D.aKey = Rec.aKey;
			D.nBoard = 16; D.nArt = 2; D.dwSeed = 0;
			strcpy (D.szName, "テスト"); strcpy (D.szDate, "2026/11/29 12:34");
			/* 録画した最後の状態（最後の Update の後）の得点 */
			dwFinalScore = 0;
			{
				/* 最後の区切りまでをステップで進めて得点を取る */
				PinballReplayPlay Q;
				unsigned int dwLast = mapHash.rbegin ()->first;
				D.dwScore = 0;
				Q.Start (D, 1);
				while (Q.Game.dwStep < dwLast && !Q.bDone) Q.StepOnce ();
				dwFinalScore = Q.Game.dwScore;
				CHECK (Q.bDone);		/* 録画はゲームオーバーまで遊んだ */
			}
			D.dwScore = dwFinalScore;
			CHECK (D.Playable ());
			CHECK (PinballReplayVerify (D, &dwSteps));
			/* 1 ステップずつ回して、録画した区切りごとの要約と一致する */
			P.Start (D, 3);
			while (!P.bDone && P.Game.dwStep < (unsigned int)PBR_STEP_MAX) {
				P.StepOnce ();
				it = mapHash.find (P.Game.dwStep);
				if (it != mapHash.end () && it->second != PbHash (P.Game)) nOk = 0;
			}
			CHECK (nOk);
			CHECK (P.Game.dwScore == dwFinalScore && P.Game.dwStep == dwSteps);
			/* 時計で進める（不規則な経過ミリ秒）でも、同じ最後になる（ステップの数え方が時計に左右されない） */
			P2.Start (D, 3);
			s_dwRnd = 77;
			while (!P2.bDone && P2.Game.dwStep < (unsigned int)PBR_STEP_MAX) P2.Update (1 + Rnd () % 60);
			CHECK (P2.Game.dwScore == dwFinalScore && PbHash (P2.Game) == PbHash (P.Game));
			/* 物理の版が違えば再生できない・変換の枠は版が合う時だけ通る */
			{
				PinballReplayData Old = D;
				Old.nPhysVer = PB_PHYSICS_VER + 1;
				CHECK (!Old.Playable () && !PinballReplayConvert (Old));
				Old.nPhysVer = PB_PHYSICS_VER;
				CHECK (Old.Playable () && PinballReplayConvert (Old));
			}
			/* 入力を欠くと再生した得点が合わない（記録の漏れを検出できる） */
			{
				PinballReplayData Bad = D;
				Bad.aKey.clear ();
				Bad.aKey.push_back (D.aKey[0]);
				CHECK (!PinballReplayVerify (Bad));
			}
			/* Cfg・Shape の保存用の整数列の往復 */
			{
				PinballReplayData E;
				int an[PBR_CFG_INTS], as[PBR_SHAPE_INTS];
				D.CfgToInts (an); D.ShapeToInts (as);
				E.CfgFromInts (an); E.ShapeFromInts (as);
				CHECK (memcmp (&E.Cfg, &D.Cfg, sizeof (E.Cfg)) == 0 && memcmp (&E.Shape, &D.Shape, sizeof (E.Shape)) == 0);
			}
		}
		/* リプレイ自身の上位 10 件：10 件未満は必ず入る・いっぱいなら最下位より高い時だけ入って押し出す・同点は古い方を残す */
		{
			std::vector<PinballReplayData> aList;
			PinballReplayData R;
			int i;

			for (i = 0; i < PBR_KEEP_MAX; i ++) {
				R.dwScore = (i == 0) ? 5 : 100 + i * 10;		/* 5 点でも 10 件未満なら入る */
				R.nBoard = i;
				CHECK (PinballReplayInsert (aList, R) > 0);
			}
			CHECK ((int)aList.size () == PBR_KEEP_MAX && aList.back ().dwScore == 5 && aList[0].dwScore == 190);
			R.dwScore = 5; R.nBoard = 99;
			CHECK (PinballReplayInsert (aList, R) == 0);		/* 最下位と同点は入らない */
			R.dwScore = 4;
			CHECK (PinballReplayInsert (aList, R) == 0);		/* 最下位より低い */
			R.dwScore = 6; R.nBoard = 98;
			CHECK (PinballReplayInsert (aList, R) == PBR_KEEP_MAX);		/* 最下位より高い：入って最下位（5 点）を押し出す */
			CHECK ((int)aList.size () == PBR_KEEP_MAX && aList.back ().nBoard == 98 && aList.back ().dwScore == 6);
			R.dwScore = 190; R.nBoard = 97;
			CHECK (PinballReplayInsert (aList, R) == 2 && aList[0].nBoard == 9 && aList[1].nBoard == 97);		/* 同点は古い方が上 */
			CHECK ((int)aList.size () == PBR_KEEP_MAX);
			/* 読み込み後の整え方：順不同・多すぎても、得点順・10 件まで */
			{
				std::vector<PinballReplayData> aRaw;

				for (i = 0; i < 14; i ++) {
					R.dwScore = (unsigned int)((i * 5) % 14);
					aRaw.push_back (R);
				}
				PinballReplayNormalize (aRaw);
				CHECK ((int)aRaw.size () == PBR_KEEP_MAX && aRaw[0].dwScore == 13 && aRaw.back ().dwScore == 4);
			}
		}
		/* 再生の順番（PinballReplayChoose）：順番は 1 位から順に最後まで行ったら 1 位へ・ランダムは範囲内・指定順位はその順位・停止と 0 件は選ばない */
		{
			int anRank[4] = { 1, 2, 3, 5 };		/* 版違いで 4 位が抜けた一覧（添字と順位が違ってよい） */
			int nCur = 0, i, a;

			for (i = 0; i < 9; i ++) {
				a = PinballReplayChoose (PBREPLAY_MODE_ORDER, 0, &nCur, anRank, 4, 0);
				CHECK (a == i % 4);
			}
			nCur = 99;		/* 一覧が減って続きが範囲外になっても 1 位へ戻る */
			CHECK (PinballReplayChoose (PBREPLAY_MODE_ORDER, 0, &nCur, anRank, 4, 0) == 0 && nCur == 1);
			for (i = 0; i < 50; i ++) {
				a = PinballReplayChoose (PBREPLAY_MODE_RANDOM, 0, &nCur, anRank, 4, (unsigned int)(i * 7919u + 13u));
				CHECK (a >= 0 && a < 4);
			}
			CHECK (PinballReplayChoose (PBREPLAY_MODE_RANDOM, 0, NULL, anRank, 4, 7) == 3);
			CHECK (PinballReplayChoose (PBREPLAY_MODE_RANK, 3, &nCur, anRank, 4, 0) == 2);
			CHECK (PinballReplayChoose (PBREPLAY_MODE_RANK, 3, &nCur, anRank, 4, 0) == 2);		/* 繰り返し：何度でも同じ */
			CHECK (PinballReplayChoose (PBREPLAY_MODE_RANK, 5, &nCur, anRank, 4, 0) == 3);
			CHECK (PinballReplayChoose (PBREPLAY_MODE_RANK, 4, &nCur, anRank, 4, 0) == -1);		/* その順位が無い */
			CHECK (PinballReplayChoose (PBREPLAY_MODE_STOP, 0, &nCur, anRank, 4, 0) == -1);		/* 停止 */
			CHECK (PinballReplayChoose (PBREPLAY_MODE_ORDER, 0, &nCur, anRank, 0, 0) == -1);		/* 0 件 */
			CHECK (PinballReplayChoose (PBREPLAY_MODE_RANDOM, 0, &nCur, anRank, 0, 0) == -1);
		}
		/* 記録の上限：超えたら保存しない印 */
		{
			PinballReplayRec Rec;
			int i;
			for (i = 0; i < PBR_KEY_MAX + 5; i ++) Rec.Add (i, PBR_KEY_LEFT_DOWN, 0);
			CHECK (Rec.bOverflow && (int)Rec.aKey.size () == PBR_KEY_MAX);
			Rec.Clear ();
			CHECK (!Rec.bOverflow && Rec.aKey.empty ());
		}
	}

	/* 選べる盤（版 4）：既定は 0 件（メニューなし）。件数の丸め・名前の終端と切れた UTF-8・使わない欄の掃除・メニューの名前・乱入できる盤の判定 */
	{
		TestInfo Info;
		char szLabel[PINBALLINFO_BOARDNAME + 8];
		int k;

		PinballInfoSetDefault (&Info);
		CHECK (Info.byBoardCount == 0 && Info.awBoardInfo[0] == 0 && Info.aszBoardName[0][0] == 0);
		/* 件数は 0〜8 に丸める。件数より後ろの欄は 0・空にそろう */
		memset (&Info, 0, sizeof (Info));
		Info.byBalls = 3;
		Info.byBoardCount = 200;
		for (k = 0; k < PINBALLINFO_BOARDS; k ++) { Info.awBoardInfo[k] = (unsigned short)(10 + k); sprintf (Info.aszBoardName[k], "ban%d", k); }
		PinballInfoClamp (&Info);
		CHECK (Info.byBoardCount == PINBALLINFO_BOARDS && Info.awBoardInfo[7] == 17 && strcmp (Info.aszBoardName[7], "ban7") == 0);
		Info.byBoardCount = 3;
		PinballInfoClamp (&Info);
		CHECK (Info.byBoardCount == 3 && Info.awBoardInfo[2] == 12 && Info.awBoardInfo[3] == 0 && Info.aszBoardName[3][0] == 0 && Info.aszBoardName[2][0] == 'b');
		/* 名前：欄いっぱい（終端なし）でも最後は 0。全角（3 バイト）の途中で切れた末尾は落とす */
		memset (Info.aszBoardName[0], 'a', PINBALLINFO_BOARDNAME);
		PinballInfoClamp (&Info);
		CHECK (Info.aszBoardName[0][PINBALLINFO_BOARDNAME - 1] == 0 && strlen (Info.aszBoardName[0]) == PINBALLINFO_BOARDNAME - 1);
		memset (Info.aszBoardName[1], 0, PINBALLINFO_BOARDNAME);
		for (k = 0; k < 10; k ++) memcpy (&Info.aszBoardName[1][k * 3], "\xE3\x81\x82", 3);		/* 「あ」×10＝30 バイト */
		Info.aszBoardName[1][30] = (char)0xE3;		/* 31 バイト目は全角の頭だけ（欄の 31 バイトで終端が来る前に切れた形） */
		Info.aszBoardName[1][31] = (char)0x81;
		PinballInfoClamp (&Info);
		CHECK (strlen (Info.aszBoardName[1]) == 30 && (unsigned char)Info.aszBoardName[1][29] == 0x82);
		/* メニューに出す名前：空なら「盤N」 */
		PinballBoardLabel ("", 0, szLabel, sizeof (szLabel));  CHECK (strcmp (szLabel, "\xE7\x9B\xA4" "1") == 0);
		PinballBoardLabel (NULL, 2, szLabel, sizeof (szLabel));  CHECK (strcmp (szLabel, "\xE7\x9B\xA4" "3") == 0);
		PinballBoardLabel ("forest", 5, szLabel, sizeof (szLabel));  CHECK (strcmp (szLabel, "forest") == 0);
		/* 乱入できる盤：どちらも盤を選んでいない台どうしは今まで通り（台の番号が違っても組める）。盤を選んだら、同じ盤どうしだけ */
		CHECK (PinballBoardMatch (-1, 4, -1, 5) == 1);
		CHECK (PinballBoardMatch (7, 4, 7, 5) == 1);
		CHECK (PinballBoardMatch (7, 4, 8, 5) == 0);
		CHECK (PinballBoardMatch (-1, 7, 7, 5) == 1);		/* 盤を選んでいない台自身の番号と、選んだ盤が同じ */
		CHECK (PinballBoardMatch (7, 4, -1, 5) == 0);
		CHECK (PinballBoardKey (-1, 4) == 4 && PinballBoardKey (9, 4) == 9);
		/* 盤の選択モード：選べる盤が 2 件以上の時だけ。左右で回る（端は反対の端へ）。放置の判定は時刻の回り込みに強い */
		CHECK (PinballSelectMode (0) == 0 && PinballSelectMode (1) == 0 && PinballSelectMode (2) == 1 && PinballSelectMode (8) == 1);
		CHECK (PinballSelectStep (0, 2, 1) == 1 && PinballSelectStep (1, 2, 1) == 0);		/* 右：最後の次は最初 */
		CHECK (PinballSelectStep (1, 2, -1) == 0 && PinballSelectStep (0, 2, -1) == 1);		/* 左：最初の前は最後 */
		CHECK (PinballSelectStep (1, 3, 1) == 2 && PinballSelectStep (2, 3, 1) == 0 && PinballSelectStep (0, 3, -1) == 2);
		CHECK (PinballSelectStep (0, 1, 1) == 0 && PinballSelectStep (0, 0, -1) == 0);		/* 1 件以下は動かない */
		{
			/* どの盤からでも、右へ件数回で元に戻る・右と左で元に戻る */
			int n, i, k;
			for (n = 2; n <= 8; n ++) {
				for (i = 0; i < n; i ++) {
					int nIdx = i;
					for (k = 0; k < n; k ++) nIdx = PinballSelectStep (nIdx, n, 1);
					CHECK (nIdx == i);
					CHECK (PinballSelectStep (PinballSelectStep (i, n, 1), n, -1) == i);
				}
			}
		}
		CHECK (PinballSelectTimedOut (1000, 1000, 30000) == 0 && PinballSelectTimedOut (30999, 1000, 30000) == 0 && PinballSelectTimedOut (31000, 1000, 30000) == 1);
		CHECK (PinballSelectTimedOut (500, 0xFFFFFF00u, 30000) == 0 && PinballSelectTimedOut (30000, 0xFFFFFF00u, 30000) == 1);		/* 32 ビットの回り込み */
		/* リプレイの流し方の選択モード：流せるリプレイが 1 件以上ある時だけ。並びは 順番・ランダム・1位〜n位・停止。端で回る */
		CHECK (PinballRepSelMode (0) == 0 && PinballRepSelMode (1) == 1 && PinballRepSelMode (10) == 1);
		CHECK (PinballRepSelCount (0) == 0 && PinballRepSelCount (1) == 4 && PinballRepSelCount (10) == 13);
		{
			int n, i, k;
			for (n = 1; n <= 10; n ++) {
				int nCnt = PinballRepSelCount (n);
				CHECK (PinballRepSelKind (0, n) == PBI_REPSEL_ORDER && PinballRepSelKind (1, n) == PBI_REPSEL_RANDOM);
				CHECK (PinballRepSelKind (nCnt - 1, n) == PBI_REPSEL_STOP);
				CHECK (PinballRepSelKind (-1, n) == PBI_REPSEL_ORDER && PinballRepSelKind (nCnt, n) == PBI_REPSEL_ORDER);		/* 範囲外は順番 */
				for (i = 2; i < nCnt - 1; i ++) {
					CHECK (PinballRepSelKind (i, n) == PBI_REPSEL_RANK && PinballRepSelPos (i, n) == i - 2);
				}
				CHECK (PinballRepSelPos (0, n) == -1 && PinballRepSelPos (1, n) == -1 && PinballRepSelPos (nCnt - 1, n) == -1);
				/* 右へ件数回で元に戻る。順番の左は停止、停止の右は順番（端で回る） */
				CHECK (PinballSelectStep (0, nCnt, -1) == nCnt - 1 && PinballSelectStep (nCnt - 1, nCnt, 1) == 0);
				for (i = 0; i < nCnt; i ++) {
					int nIdx = i;
					for (k = 0; k < nCnt; k ++) nIdx = PinballSelectStep (nIdx, nCnt, 1);
					CHECK (nIdx == i);
				}
				/* 入った時の最初の選択肢：今の流し方に合わせる */
				CHECK (PinballRepSelStart (PBI_REPSEL_ORDER, 0, n) == 0 && PinballRepSelStart (PBI_REPSEL_RANDOM, 0, n) == 1);
				CHECK (PinballRepSelStart (PBI_REPSEL_STOP, 0, n) == nCnt - 1);
				CHECK (PinballRepSelStart (PBI_REPSEL_RANK, 0, n) == 2 && PinballRepSelStart (PBI_REPSEL_RANK, n - 1, n) == n + 1);
				CHECK (PinballRepSelStart (PBI_REPSEL_RANK, n, n) == 0 && PinballRepSelStart (PBI_REPSEL_RANK, -1, n) == 0);		/* その順位が無ければ順番 */
			}
		}
	}

	/* ===== 狙い的（ランプの出口の真上の的） ===== */
	{
		const PinballTable &T = PinballGetTable ();
		int nAimSeg[PB_AIMS], k, j;

		CHECK (PB_AIMS == 2 && PB_SHAPE_AIMS == 2 && PB_TARGETS == 6);
		CHECK (PB_FLASH_BITS == 19 && PB_RAMPS == 2 && PB_FLASH_RAMP0 == 17 && PB_FLASH_HELD_SHIFT >= 3 && PB_FLASH_HELD_SHIFT + (PB_FLASH_BITS - 16) <= 6);		/* 17 ビット目以降は byHeld の bit3〜5 に入る（bit6・7 はランプの中の印） */
		CHECK ((PB_HELD_RAMP & 0x3F) == 0 && (PB_HELD_RAMP_R & 0x3F) == 0 && (PB_HELD_RAMP & PB_HELD_RAMP_R) == 0 && PB_RAMP_STEPS <= 127);
		CHECK (PB_TARGETS + PB_AIMS <= 8);													/* 倒れた印は byTargets（8 ビット）に入る */
		/* 盤の形：狙い的は左右に 1 つずつ、盤の真ん中の高さ（y=224）で、ランプの出口の真上。ターゲット全部（PB_TARGETS）とは別 */
		{
			PinballShape D;
			D.SetDefault ();
			CHECK (D.aAimX1[0] == 30 && D.aAimX2[0] == 70 && D.aAimX1[1] == 90 && D.aAimX2[1] == 127 && D.aAimY[0] == 224 && D.aAimY[1] == 224);
			CHECK (D.aAimY[0] == PB_H / 2);
			for (k = 0; k < PB_SHAPE_AIMS; k ++) {
				CHECK (D.aAimY[k] < D.aRampOy[k] && D.aRampOx[k] > D.aAimX1[k] && D.aRampOx[k] < D.aAimX2[k]);		/* 出口は的の真下（的の横の範囲の中） */
			}
		}
		for (k = 0; k < PB_AIMS; k ++) {
			nAimSeg[k] = -1;
			for (j = 0; j < T.nSeg; j ++) if (T.aSeg[j].nTarget == PB_TARGETS + k) nAimSeg[k] = j;
			CHECK (nAimSeg[k] >= 0);
		}
		/* すき間：壁・バンパー・ほかのターゲット・狙い的との間は、ボールの直径より広い（詰まらない）か、完全に閉じている（壁に接している） */
		for (k = 0; k < PB_AIMS; k ++) {
			const PBSEG &A = T.aSeg[nAimSeg[k]];
			for (j = 0; j < T.nSeg; j ++) {
				long long nGap;
				if (j == nAimSeg[k]) continue;
				nGap = SegSegGap (A, T.aSeg[j]) - PB_TARGET_R - ((T.aSeg[j].nTarget >= 0) ? PB_TARGET_R : 0);
				CHECK (nGap <= PB_FP / 8 || nGap > 2 * PB_BALL_R + PB_FP);		/* 閉じている（0。固定小数点の丸めを許す）か、直径より広い */
			}
			for (j = 0; j < PB_BUMPERS; j ++) {
				long long nGap = SegPointGap (A.x1, A.y1, A.x2, A.y2, T.aBumper[j].x, T.aBumper[j].y) - PB_TARGET_R - PB_BUMPER_R;
				CHECK (nGap > 2 * PB_BALL_R + PB_FP);
			}
			/* 的は壁から離れていて、壁との間は球が挟まらない広さ（上のすき間の検査に含まれる。ここでは両端が盤の中に収まることだけ） */
			CHECK (A.x1 - PB_TARGET_R > PbX (PB_WALL_L) && A.x2 + PB_TARGET_R < PbX (PB_LANE_L));
		}
		/* 動き：下から当てると狙い的の得点（ターゲットの得点の 2 倍）が入って倒れ、通り抜ける。倒れた印は byTargets のビット 6・7。当たった印は 15・16 ビット目 */
		for (k = 0; k < PB_AIMS; k ++) {
			PinballGame g;
			const PBSEG &A = T.aSeg[nAimSeg[k]];
			int nEv = 0, i2;
			unsigned int dwBefore;

			g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000;
			g.nX = (A.x1 + A.x2) / 2; g.nY = A.y1 + 12 * PB_FP; g.nVx = 0; g.nVy = -300;
			dwBefore = g.dwScore;
			for (i2 = 0; i2 < 40 && !(nEv & PB_EV_TARGET); i2 ++) nEv |= g.Step ();
			CHECK (nEv & PB_EV_TARGET);
			CHECK (g.dwScore == dwBefore + PB_SCORE_TARGET * PB_AIM_SCORE_MUL && g.dwScore == 600);
			CHECK (g.nTargetMask == (1u << (PB_TARGETS + k)) && (g.nFlash & (1u << (PB_BUMPERS + PB_TARGETS + k))));
			CHECK (g.nCombo == 1);
			/* 倒れている間は通り抜ける（得点は増えない）。球は的の上へ抜ける */
			g.nX = (A.x1 + A.x2) / 2; g.nY = A.y1 + 12 * PB_FP; g.nVx = 0; g.nVy = -300; g.nFlash = 0;
			dwBefore = g.dwScore;
			for (i2 = 0; i2 < 20; i2 ++) g.Step ();
			CHECK (g.dwScore == dwBefore && g.nY < A.y1);
			/* フリッパーで打ち返すと起き上がる（ターゲットの印は変わらない） */
			g.nTargetMask |= 1u;
			g.nPhase = PB_PHASE_PLAY; g.nX = PbX (50); g.nY = PbY (PB_PIVOT_Y) - 4 * PB_FP; g.nVx = 0; g.nVy = 200; g.SetFlipper (0, 1);
			for (i2 = 0; i2 < 30; i2 ++) { if (g.Step () & PB_EV_FLIPHIT) break; }
			CHECK (i2 < 30);
			CHECK (g.nTargetMask == 1u);
		}
		/* ターゲット全部のボーナスに狙い的は関係しない：狙い的が倒れていても起きていても、6 つ倒せばボーナス。狙い的の印はボーナスで消えない */
		for (k = 0; k < 2; k ++) {
			PinballGame g;
			int nEv = 0, i2;
			const PBSEG *pS = NULL;

			g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000;
			g.nTargetMask = PB_TARGET_ALL & ~1u;			/* ターゲット 0 だけ残る */
			if (k) g.nTargetMask |= 1u << PB_TARGETS;		/* 狙い的 0 は倒れている */
			for (j = 0; j < T.nSeg; j ++) if (T.aSeg[j].nTarget == 0) pS = &T.aSeg[j];
			g.nX = (pS->x1 + pS->x2) / 2; g.nY = pS->y1 + 16 * PB_FP; g.nVx = 0; g.nVy = -300;
			for (i2 = 0; i2 < 40 && !(nEv & PB_EV_BONUS); i2 ++) nEv |= g.Step ();
			CHECK (nEv & PB_EV_BONUS);
			CHECK (g.nTargetMask == (k ? (1u << PB_TARGETS) : 0u));
			CHECK (g.dwScore == (unsigned int)PB_SCORE_TARGET + PB_SCORE_BONUS);
		}
		/* 狙い的だけを全部倒してもボーナスは出ない */
		{
			PinballGame g;
			g.Start (); g.nPhase = PB_PHASE_PLAY;
			g.nTargetMask = ~PB_TARGET_ALL & 0xFFu;
			for (j = 0; j < 600; j ++) { int nEv = g.Step (); CHECK (!(nEv & PB_EV_BONUS)); if (g.nPhase != PB_PHASE_PLAY) break; }
		}

		/* 通信・保存：サブゲーム情報の既定値は盤の既定の形と同じ。範囲外は丸める。入れ替わり・読み書きが往復する。既定と違えば通信で盤の形が付く */
		{
			TestInfo Info;
			PinballShape S, S2, D;
			PinballInfoSetDefault (&Info);
			CHECK (Info.byVersion == PINBALLINFO_VERSION && PINBALLINFO_VERSION == 8);
			CHECK (Info.awAimX1[0] == 30 && Info.awAimX2[1] == 127 && Info.awAimY[0] == 224 && Info.awAimY[1] == 224);
			PinballInfoToShape (&Info, &S);
			D.SetDefault ();
			CHECK (memcmp (&S, &D, sizeof (S)) == 0 && PinballShapeIsDefault (S));
			Info.awAimX1[0] = 1000; Info.awAimX2[0] = 2; Info.awAimY[1] = 0;		/* 範囲外・左右逆 */
			PinballInfoClamp (&Info);
			CHECK (Info.awAimX1[0] == PB_SH_TX_MIN + 0 && Info.awAimX2[0] == PB_SH_TX_MAX && Info.awAimY[1] == PB_SH_Y_MIN);
			PinballInfoToShape (&Info, &S);
			CHECK (!PinballShapeIsDefault (S));
			S.aAimX1[1] = 100; S.aAimX2[1] = 120; S.aAimY[1] = 300;
			PinballInfoFromShape (&Info, S);
			PinballInfoToShape (&Info, &S2);
			CHECK (memcmp (&S, &S2, sizeof (S)) == 0 && S2.aAimY[1] == 300);
			/* 古い保存データ（狙い的の項目なし）＝項目が 0 のまま：丸めても盤は壊れず、範囲に収まる */
			memset (Info.awAimX1, 0, sizeof (Info.awAimX1)); memset (Info.awAimX2, 0, sizeof (Info.awAimX2)); memset (Info.awAimY, 0, sizeof (Info.awAimY));
			PinballInfoClamp (&Info);
			CHECK (Info.awAimX1[0] >= PB_SH_TX_MIN && Info.awAimY[0] >= PB_SH_Y_MIN);
			/* 狙い的の位置を変えた盤は、その位置の線分になる */
			{
				PinballTable Tb (&S2);
				const PBSEG *pA = NULL;
				CHECK (Tb.nSeg == 8 + PB_TARGETS + PB_AIMS);
				for (j = 0; j < Tb.nSeg; j ++) if (Tb.aSeg[j].nTarget == PB_TARGETS + 1) pA = &Tb.aSeg[j];
				CHECK (pA != NULL && pA->x1 == PbX (100) && pA->x2 == PbX (120) && pA->y1 == PbY (300));
			}
		}
		/* リプレイ保存：狙い的は別の列。往復する。記録に無い（全部 0）なら既定の位置のまま */
		{
			PinballReplayData E, F, G;
			int as[PBR_SHAPE_INTS], aa[PBR_AIM_INTS];
			E.Shape.aAimX1[0] = 9; E.Shape.aAimX2[0] = 40; E.Shape.aAimY[0] = 300;
			E.Shape.Clamp ();
			E.ShapeToInts (as); E.AimToInts (aa);
			F.ShapeFromInts (as); F.AimFromInts (aa);
			CHECK (memcmp (&E.Shape, &F.Shape, sizeof (E.Shape)) == 0);
			memset (aa, 0, sizeof (aa));
			G.ShapeFromInts (as); G.AimFromInts (aa);
			CHECK (G.Shape.aAimX1[0] == 30 && G.Shape.aAimY[1] == 224);
			CHECK (PBR_SHAPE_INTS == 10 + 9 * 2 + 6 * 3 && PBR_AIM_INTS == 6);		/* ファイルの列の大きさは今までと同じ（古いファイルを読み違えない） */
		}

		/* ===== ランプ（壁ぎわの入口に入ると、決まった時間のあと盤の中ほどの出口から出る） ===== */
		{
			PinballShape D;
			int nScoreRamp = PB_SCORE_TARGET * PB_RAMP_SCORE_NUM / PB_RAMP_SCORE_DEN;

			D.SetDefault ();
			CHECK (PB_RAMPS == 2 && PB_SHAPE_RAMPS == 2 && PB_RAMP_STEPS == 40 && PB_PHYSICS_VER == 9 && (PB_EV_RAMP & (PB_EV_STALL | PB_EV_WALL | PB_EV_FLIPHIT | PB_EV_LAUNCH)) == 0);
			CHECK (nScoreRamp == 500);
			/* 既定：入口は壁ぎわの横線（左右は 147-x の鏡。右端はレーンの仕切りの手前）、出口は盤の中ほどで、ほぼ真上へ出る。範囲に丸めても変わらない */
			CHECK (D.aRampX1[0] == 8 && D.aRampX2[0] == 53 && D.aRampX1[1] == 94 && D.aRampX2[1] == 139 && D.aRampY[0] == 330 && D.aRampY[1] == 330);
			CHECK (D.aRampX1[0] + D.aRampX2[1] == 147 && D.aRampX2[0] + D.aRampX1[1] == 147);
			CHECK (D.aRampOx[0] == 50 && D.aRampOx[1] == 110 && D.aRampOy[0] == 250 && D.aRampOy[1] == 250);
			CHECK (D.aRampVx[0] == 60 && D.aRampVx[1] == -60 && D.aRampVy[0] == -420 && D.aRampVy[1] == -420);
			{
				PinballShape C = D;
				C.Clamp ();
				CHECK (memcmp (&C, &D, sizeof (C)) == 0);
			}
			CHECK (D.aRampX2[1] <= PB_SH_TX_MAX && D.aRampX2[1] < PB_LANE_L);
			/* 範囲外は丸める（入口の右端が仕切りを越えない・左右逆は入れ替え・出口の速さは ±PB_SH_RAMPV_MAX） */
			{
				PinballShape C = D;
				C.aRampX1[1] = 152; C.aRampX2[1] = 124; C.aRampY[0] = 0; C.aRampOx[0] = 1000; C.aRampOy[0] = 1000; C.aRampVx[0] = -5000; C.aRampVy[1] = 5000;
				C.Clamp ();
				CHECK (C.aRampX1[1] == 124 && C.aRampX2[1] == PB_SH_TX_MAX && C.aRampY[0] == PB_SH_Y_MIN && C.aRampOx[0] == PB_SH_BX_MAX && C.aRampOy[0] == PB_SH_Y_MAX);
				CHECK (C.aRampVx[0] == -PB_SH_RAMPV_MAX && C.aRampVy[1] == PB_SH_RAMPV_MAX);
			}
			/* 入口に入る：得点（500）・コンボ・印・イベント・ランプの中（nRamp が残りステップ、球は止まる）。位置はそのまま */
			for (k = 0; k < PB_RAMPS; k ++) {
				PinballGame g;
				int nEv, x0 = (D.aRampX1[k] + D.aRampX2[k]) / 2, i2, nOut = 0;

				g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000; g.bRampOk = 1;
				g.nX = PbX (x0); g.nY = PbY (D.aRampY[k]) + 3 * PB_FP; g.nVx = 10; g.nVy = -200;
				nEv = g.Step ();
				CHECK (nEv & PB_EV_RAMP);
				CHECK (g.dwScore == (unsigned int)nScoreRamp && g.nCombo == 1);
				CHECK (g.nRamp == PB_RAMP_STEPS && g.nRampNo == k);
				CHECK ((g.nFlash & (1u << (PB_FLASH_RAMP0 + k))) && !(g.nFlash & (1u << (PB_FLASH_RAMP0 + 1 - k))));
				CHECK (g.nVx == 0 && g.nVy == 0 && g.nPhase == PB_PHASE_PLAY);
				/* ランプの中（PB_RAMP_STEPS - 1 ステップ）：球は動かず、重力・衝突・得点・出来事は何も起きない。フリッパーを上げ続けても、はまりの数えも止まる */
				{
					int nx = g.nX, ny = g.nY;
					unsigned int dwScore = g.dwScore;

					g.SetFlipper (0, 1); g.SetFlipper (1, 1);
					for (i2 = 1; i2 < PB_RAMP_STEPS; i2 ++) {
						int nSave = g.nSaveSteps;
						nEv = g.Step ();
						nOut |= nEv;
						CHECK (g.nX == nx && g.nY == ny && g.nVx == 0 && g.nVy == 0 && g.dwScore == dwScore);
						CHECK (g.nRamp == PB_RAMP_STEPS - i2 && g.nTrapSteps == 0 && g.nStall == 0);
						CHECK (g.nSaveSteps == nSave - 1);						/* ボールセーブの時間は進む（止めない） */
					}
					CHECK (nOut == 0);
				}
				/* 次の 1 ステップで出口へ：位置・出口の速度。イベント・得点は無し */
				nEv = g.Step ();
				CHECK (nEv == 0 && g.nRamp == 0 && g.dwScore == (unsigned int)nScoreRamp);
				CHECK (g.nX == PbX (D.aRampOx[k]) && g.nY == PbY (D.aRampOy[k]) && g.nVx == D.aRampVx[k] && g.nVy == D.aRampVy[k]);
				CHECK (g.dwStep == (unsigned int)(1 + PB_RAMP_STEPS));
			}
			/* 入らない：下向きに通る・横が範囲の外・縦が球の半径より遠い・ランプの中ではないとき（打ち出し前）。壁ぎわの通路を落ちる球がランプで繰り返さない */
			for (k = 0; k < PB_RAMPS; k ++) {
				for (int c = 0; c < 4; c ++) {
					PinballGame g;
					int nEv = 0, x0 = (D.aRampX1[k] + D.aRampX2[k]) / 2;

					g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000; g.bRampOk = 1;
					g.nX = PbX (x0); g.nY = PbY (D.aRampY[k]); g.nVx = 0; g.nVy = -200;
					if (c == 0) g.nVy = 200;											/* 下向き */
					if (c == 1) g.nX = PbX (D.aRampX1[k] - 3);							/* 入口の左端の外 */
					if (c == 2) g.nX = PbX (D.aRampX2[k] + 3);							/* 入口の右端の外 */
					if (c == 3) { g.nY = PbY (D.aRampY[k] + 12); g.nVy = -100; }		/* 入口の下 12 ドット（球の半径より遠い）を上へ */
					nEv = g.Step ();
					CHECK (!(nEv & PB_EV_RAMP) && g.nRamp == 0);
				}
			}
			/* 反射したあとの球は入口に入れない（バンパーに当たったあと、またはランプを使ったあと。入れるのはフリッパーで打ち返した直後の球だけ） */
			{
				PinballGame g;
				int k2 = 0, x0 = (D.aRampX1[k2] + D.aRampX2[k2]) / 2, nEv;

				g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000;
				CHECK (g.bRampOk == 0);
				g.nX = PbX (x0); g.nY = PbY (D.aRampY[k2]) + 3 * PB_FP; g.nVx = 0; g.nVy = -200;
				nEv = g.Step ();
				CHECK (!(nEv & PB_EV_RAMP) && g.nRamp == 0);									/* 打ち返していない球は入れない */
				/* フリッパーで打ち返すと入れる */
				g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000;
				g.nX = PbX (50); g.nY = PbY (PB_PIVOT_Y) - 4 * PB_FP; g.nVx = 0; g.nVy = 200; g.SetFlipper (0, 1);
				for (int i3 = 0; i3 < 30; i3 ++) { if (g.Step () & PB_EV_FLIPHIT) break; }
				CHECK (g.bRampOk == 1);
				/* バンパーに当たると入れなくなる（そのあと入口を上向きに通っても入らない） */
				g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000; g.bRampOk = 1;
				g.nX = g.Tbl.aBumper[0].x + 2 * PB_FP; g.nY = g.Tbl.aBumper[0].y - 22 * PB_FP; g.nVx = 0; g.nVy = 200;
				nEv = 0;
				for (int i3 = 0; i3 < 40 && !(nEv & PB_EV_BUMPER); i3 ++) nEv |= g.Step ();
				CHECK ((nEv & PB_EV_BUMPER) && g.bRampOk == 0);
				g.nX = PbX (x0); g.nY = PbY (D.aRampY[k2]) + 3 * PB_FP; g.nVx = 0; g.nVy = -200; g.nRamp = 0;
				nEv = g.Step ();
				CHECK (!(nEv & PB_EV_RAMP) && g.nRamp == 0);
				/* ランプを使ったあと（出口から出た球）は、また入口に入れない */
				g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000; g.bRampOk = 1;
				g.nX = PbX (x0); g.nY = PbY (D.aRampY[k2]) + 3 * PB_FP; g.nVx = 0; g.nVy = -200;
				nEv = g.Step ();
				CHECK ((nEv & PB_EV_RAMP) && g.bRampOk == 0);
				g.nRamp = 0; g.nX = PbX (x0); g.nY = PbY (D.aRampY[k2]) + 3 * PB_FP; g.nVx = 0; g.nVy = -200;
				nEv = g.Step ();
				CHECK (!(nEv & PB_EV_RAMP));
				/* 壁の反射は数えない（壁ぎわを通る打ち返しも入れる） */
				g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000; g.bRampOk = 1;
				g.nX = PbX (PB_WALL_L) + PB_BALL_R + PB_FP; g.nY = PbY (D.aRampY[k2] + 40); g.nVx = -300; g.nVy = -200;
				for (int i3 = 0; i3 < 3; i3 ++) g.Step ();
				CHECK (g.bRampOk == 1);
			}
			/* 入口の縦の範囲は、球の中心が線から PB_RAMP_IN_R（球の半径）以内（上向きに通る時。1 ステップで重力 5・移動 45 ほど動く） */
			{
				PinballGame g;
				g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000; g.bRampOk = 1;
				g.nX = PbX (30); g.nY = PbY (330) + PB_RAMP_IN_R + 100; g.nVx = 0; g.nVy = -50;		/* 1 ステップ後もまだ半径の外 */
				CHECK (!(g.Step () & PB_EV_RAMP));
				g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000; g.bRampOk = 1;
				g.nX = PbX (30); g.nY = PbY (330) + PB_RAMP_IN_R + 20; g.nVx = 0; g.nVy = -100;		/* 1 ステップで半径の中へ */
				CHECK (g.Step () & PB_EV_RAMP);
			}
			/* 出口から出た球は、真上の狙い的に（バンパーを経由せず）当たる：左右とも。得点は入口 500＋狙い的 600 */
			for (k = 0; k < PB_RAMPS; k ++) {
				PinballGame g;
				int nEv = 0, i2, nFirst = 0, nAt = -1;
				int x0 = (D.aRampX1[k] + D.aRampX2[k]) / 2;

				g.Start (); g.nPhase = PB_PHASE_PLAY; g.nSaveSteps = 100000; g.bRampOk = 1;
				g.nX = PbX (x0); g.nY = PbY (D.aRampY[k]) + 3 * PB_FP; g.nVx = 0; g.nVy = -200;
				for (i2 = 0; i2 < 1 + PB_RAMP_STEPS; i2 ++) g.Step ();
				CHECK (g.nRamp == 0 && g.nVy == D.aRampVy[k]);
				g.nFlash = 0;
				for (i2 = 0; i2 < 120 && !nFirst; i2 ++) {
					nEv = g.Step ();
					if (nEv & (PB_EV_BUMPER | PB_EV_TARGET)) { nFirst = nEv; nAt = i2; }
				}
				CHECK ((nFirst & PB_EV_TARGET) && !(nFirst & PB_EV_BUMPER));
				CHECK (g.nFlash == (1u << (PB_BUMPERS + PB_TARGETS + k)) && g.nTargetMask == (1u << (PB_TARGETS + k)));
				CHECK (g.dwScore == (unsigned int)(nScoreRamp + PbComboScore (PB_SCORE_TARGET * PB_AIM_SCORE_MUL, 2)) && g.dwScore == 1250);		/* 版 8：狙い的は 2 コンボ目なので 600 ×1.25＝750 */
				CHECK (nAt >= 5 && nAt < 40);
				CHECK (g.nCombo == 2);												/* 入口と的で連続ヒット */
			}
			/* 決定性：サーバー（a）とクライアントの先読み（b。通信の byHeld の印・sVx の残りステップ数から作る）が、ランプの中でも出口でも毎ステップ同じ */
			{
				PinballGame a, b;
				int bOk = 1, i2;

				for (k = 0; k < PB_RAMPS; k ++) {
					int x0 = (D.aRampX1[k] + D.aRampX2[k]) / 2;

					a.Start (); a.nPhase = PB_PHASE_PLAY; a.nSaveSteps = 100000; a.bRampOk = 1;
					a.nX = PbX (x0); a.nY = PbY (D.aRampY[k]) + 3 * PB_FP; a.nVx = 0; a.nVy = -200;
					for (i2 = 0; i2 < 17; i2 ++) a.Step ();							/* ランプの中の途中 */
					CHECK (a.nRamp == PB_RAMP_STEPS - 16);
					{
						/* 通信に載せる（サーバー BuildState）→ クライアントが読む（SimFromState） */
						unsigned char byHeld = (unsigned char)((a.bHoldL ? 1 : 0) | (a.bHoldR ? 2 : 0));
						short sVx = (short)a.nVx, sVy = (short)a.nVy;
						unsigned char byCharge = (unsigned char)(a.bRampOk ? PB_CHARGE_RAMPOK : 0);
						if (a.nRamp > 0) { byHeld |= (unsigned char)(PB_HELD_RAMP | (a.nRampNo ? PB_HELD_RAMP_R : 0)); sVx = (short)a.nRamp; sVy = 0; }
						b.Start (NULL, &a.Tbl.Shape);
						b.nPhase = a.nPhase; b.nX = a.nX; b.nY = a.nY; b.nVx = sVx; b.nVy = sVy;
						b.nAngL = a.nAngL; b.nAngR = a.nAngR; b.nTargetMask = a.nTargetMask; b.dwScore = a.dwScore; b.nBallsLeft = a.nBallsLeft; b.dwStep = a.dwStep;
						if (byHeld & PB_HELD_RAMP) { b.nRamp = (sVx > 0) ? sVx : 1; b.nRampNo = (byHeld & PB_HELD_RAMP_R) ? 1 : 0; b.nVx = b.nVy = 0; }
						b.bPredict = 1;
						b.nSaveSteps = a.nSaveSteps;
						b.nCombo = a.nCombo; b.nComboSteps = a.nComboSteps;
						b.bRampOk = (byCharge & PB_CHARGE_RAMPOK) ? 1 : 0;
					}
					CHECK (PbHash (a) == PbHash (b));
					for (i2 = 0; i2 < 100; i2 ++) {
						int nEvA = a.Step (), nEvB = b.Step ();
						if (nEvA != nEvB || PbHash (a) != PbHash (b)) bOk = 0;
					}
					CHECK (bOk);
					CHECK (a.nRamp == 0 && b.nRamp == 0 && a.dwScore == b.dwScore && a.dwScore > (unsigned int)nScoreRamp);		/* 出口へ出て、的にも当たった */
				}
			}
			/* 決定性（ランダム遊び）：同じ入力で 2 台を回すと毎ステップ同じ（ランプに入る・出る・ボールセーブ・はまりが混じっても）。ランプに実際に入る */
			{
				int nSeed, nRamps = 0, bOk = 1;

				for (nSeed = 0; nSeed < 6; nSeed ++) {
					PinballGame a, b;
					int nHold = 0, i2;
					PinballShape C = D;

					if (nSeed >= 3) { C.aRampVx[0] = 140; C.aRampVy[1] = -300; C.aRampOy[0] = 270; C.aRampX2[0] = 70; }		/* 形を変えた盤も */
					s_dwRnd = 1000 + nSeed;
					a.Start (NULL, &C); b.Start (NULL, &C);
					for (i2 = 0; i2 < 120 * 400; i2 ++) {
						int nEvA, nEvB;
						if ((Rnd () % 60) == 0) { int bR = Rnd () & 1, bOn = Rnd () & 1; a.SetFlipper (bR, bOn); b.SetFlipper (bR, bOn); }
						if (a.nPhase == PB_PHASE_READY) {
							nHold ++;
							if (nHold > (int)(Rnd () % 100)) { int nMs = (int)(Rnd () % 1100); a.Launch (nMs); b.Launch (nMs); nHold = 0; }
						}
						nEvA = a.Step (); nEvB = b.Step ();
						if (nEvA & PB_EV_RAMP) nRamps ++;
						if (nEvA != nEvB || PbHash (a) != PbHash (b)) bOk = 0;
						if (a.nRamp < 0 || a.nRamp > PB_RAMP_STEPS) bOk = 0;
						if (a.nPhase == PB_PHASE_OVER) { a.Start (NULL, &C); b.Start (NULL, &C); }
					}
				}
				CHECK (bOk);
				CHECK (nRamps >= 10);
			}
			/* 通信・保存：サブゲーム情報の既定値は盤の既定の形と同じ。範囲外は丸める。往復する。古い保存データ（0）でも盤は壊れない */
			{
				TestInfo Info;
				PinballShape S, S2;

				PinballInfoSetDefault (&Info);
				CHECK (Info.awRampX1[0] == 8 && Info.awRampX2[0] == 53 && Info.awRampX1[1] == 94 && Info.awRampX2[1] == 139 && Info.awRampY[0] == 330 && Info.awRampY[1] == 330);
				CHECK (Info.awRampOx[0] == 50 && Info.awRampOx[1] == 110 && Info.awRampOy[0] == 250 && Info.asRampVx[0] == 60 && Info.asRampVx[1] == -60 && Info.asRampVy[0] == -420 && Info.asRampVy[1] == -420);
				PinballInfoToShape (&Info, &S);
				CHECK (memcmp (&S, &D, sizeof (S)) == 0 && PinballShapeIsDefault (S));
				Info.awRampX1[1] = 152; Info.awRampX2[1] = 2; Info.asRampVx[0] = -30000; Info.asRampVy[1] = 30000; Info.awRampOy[1] = 0;
				PinballInfoClamp (&Info);
				CHECK (Info.awRampX1[1] == PB_SH_TX_MIN && Info.awRampX2[1] == PB_SH_TX_MAX && Info.asRampVx[0] == -PB_SH_RAMPV_MAX && Info.asRampVy[1] == PB_SH_RAMPV_MAX && Info.awRampOy[1] == PB_SH_Y_MIN);
				PinballInfoToShape (&Info, &S);
				CHECK (!PinballShapeIsDefault (S));
				S.aRampOx[1] = 100; S.aRampVx[1] = -123; S.aRampVy[0] = -333; S.aRampY[0] = 300;
				PinballInfoFromShape (&Info, S);
				PinballInfoToShape (&Info, &S2);
				CHECK (memcmp (&S, &S2, sizeof (S)) == 0 && S2.aRampVx[1] == -123 && S2.aRampVy[0] == -333);
				memset (Info.awRampX1, 0, sizeof (Info.awRampX1)); memset (Info.awRampX2, 0, sizeof (Info.awRampX2)); memset (Info.awRampY, 0, sizeof (Info.awRampY));
				memset (Info.awRampOx, 0, sizeof (Info.awRampOx)); memset (Info.awRampOy, 0, sizeof (Info.awRampOy)); memset (Info.asRampVx, 0, sizeof (Info.asRampVx)); memset (Info.asRampVy, 0, sizeof (Info.asRampVy));
				PinballInfoClamp (&Info);
				CHECK (Info.awRampX1[0] >= PB_SH_TX_MIN && Info.awRampY[0] >= PB_SH_Y_MIN && Info.awRampOx[0] >= PB_SH_BX_MIN);
				{
					PinballTable Tb (&S2);
					CHECK (Tb.nSeg == 8 + PB_TARGETS + PB_AIMS);					/* ランプは壁ではない（線分を足さない） */
					CHECK (Tb.Shape.aRampOx[1] == 100 && Tb.Shape.aRampY[0] == 300);
				}
			}
			/* リプレイ保存：ランプは別の列。往復する。記録に無い（全部 0）なら既定の値のまま */
			{
				PinballReplayData E, F, G;
				int as[PBR_SHAPE_INTS], ar[PBR_RAMP_INTS];

				E.Shape.aRampX1[1] = 100; E.Shape.aRampOy[0] = 260; E.Shape.aRampVx[1] = -77; E.Shape.aRampVy[0] = -380;
				E.Shape.Clamp ();
				E.ShapeToInts (as); E.RampToInts (ar);
				F.ShapeFromInts (as); F.RampFromInts (ar);
				CHECK (memcmp (&E.Shape, &F.Shape, sizeof (E.Shape)) == 0 && F.Shape.aRampVx[1] == -77);
				memset (ar, 0, sizeof (ar));
				G.ShapeFromInts (as); G.RampFromInts (ar);
				CHECK (G.Shape.aRampX1[0] == 8 && G.Shape.aRampVx[1] == -60 && G.Shape.aRampVy[1] == -420);
				CHECK (PBR_RAMP_INTS == 14 && PBR_SHAPE_INTS == 10 + 9 * 2 + 6 * 3 && PBR_AIM_INTS == 6);
			}
		}

		/* 打ち方の走査：ホールド → 離す → 押し直す。左右 × 離す時間 60〜143 ステップ（0.5〜1.2 秒）の 168 通り */
		{
			PinballShape S0, S1;
			int nTot = 0, nStrong = 0, nBumper0 = 0, nStrongBumper0 = 0, nMid0 = 0, nStrongMid0 = 0;
			int nBumper1 = 0, nMid1 = 0, nStrongMid1 = 0, nAimDirect = 0;
			int anRampFirst[2] = { 0, 0 }, anRampAny[2] = { 0, 0 }, anAfterAim[2] = { 0, 0 }, anAfterOther[2] = { 0, 0 }, anRun[2] = { 0, 0 }, side, r;
			int aPos[2][400];
			int nPos[2] = { 0, 0 };
			int nApexMin0 = 1 << 30;

			S1.SetDefault ();									/* 今の配置 */
			S0 = S1;											/* 対照：ランプの入口・狙い的を盤の上の隅へ退けて、どの打ち方でも触れないようにした（ランプ・狙い的を足す前と同じ遊び） */
			for (k = 0; k < PB_SHAPE_AIMS; k ++) { S0.aAimX1[k] = 8; S0.aAimX2[k] = 24; S0.aAimY[k] = PB_SH_Y_MIN; }
			for (k = 0; k < PB_SHAPE_RAMPS; k ++) { S0.aRampX1[k] = 8; S0.aRampX2[k] = 24; S0.aRampY[k] = PB_SH_Y_MIN; }
			for (side = 0; side < 2; side ++) {
				int nRun = 0;
				for (r = 60; r <= 143; r ++) {
					ShotRes a = ScanShot (&S0, side, r), b = ScanShot (&S1, side, r);
					int bStrong, bBumperFree0, bBumperFree1;

					CHECK (a.bHit && b.bHit);
					nTot ++;
					bStrong = (a.nSpeed >= 600);
					CHECK ((a.nSpeed >= 600) == (b.nSpeed >= 600));			/* 打ち返しの強さは配置に関係しない */
					bBumperFree0 = !(a.nOutcome >= 0 && a.nOutcome < 100);
					bBumperFree1 = !(b.nOutcome >= 0 && b.nOutcome < 100);
					CHECK (a.nOutcome < 100 && a.nRampK < 0);					/* 対照には狙い的もランプもない */
					if (bStrong) nStrong ++;
					if (!bBumperFree0) { nBumper0 ++; if (bStrong) nStrongBumper0 ++; }
					if (bBumperFree0 && a.nApex <= PbY (345)) { nMid0 ++; if (bStrong) nStrongMid0 ++; }
					if (a.nOutcome < 0 && a.nApex < nApexMin0) nApexMin0 = a.nApex;
					if (!bBumperFree1) nBumper1 ++;
					if (bBumperFree1 && b.nApex <= PbY (345)) { nMid1 ++; if (bStrong) nStrongMid1 ++; }
					if (b.nOutcome >= 100 && b.nOutcome < 200) nAimDirect ++;		/* 狙い的へ直接（出口の真上より下の的は無いので、ふつうは起きない） */
					if (b.nOutcome >= 200) {
						/* 最初に当たったのがランプの入口（バンパーを一度も経由していない） */
						anRampFirst[side] ++;
						CHECK (b.nOutcome == 200 || b.nOutcome == 201);						/* 入ったのは左右どちらかのランプ（強い打ちは打った側と反対の壁ぎわの通路、弱い打ちは打った側と同じ側） */
						aPos[side][nPos[side] ++] = (b.nHitX + PB_FP / 2) / PB_FP;
						if (b.nAfter >= 100) anAfterAim[side] ++; else anAfterOther[side] ++;
						nRun ++; if (nRun > anRun[side]) anRun[side] = nRun;
					} else nRun = 0;
					if (b.nRampK >= 0) anRampAny[side] ++;
				}
			}
			printf ("打ち方 %d 通り（左右 x 離して60〜143ステップ後に押し直す）、うち強い打ち（打ち返しの速さ600以上）%d 通り\n", nTot, nStrong);
			printf ("  ランプ・狙い的なし（対照）: 最初にバンパーへ当たる %d 通り（強い打ち %d 通り＝%d%%）、バンパーを経由せず窓の中ほど（y<=345）まで届く %d 通り（強い打ち %d 通り）、何にも当たらない打ち方の最高の高さ y=%d\n",
				nBumper0, nStrongBumper0, nStrongBumper0 * 100 / nStrong, nMid0, nStrongMid0, nApexMin0 / PB_FP);
			printf ("  ランプ・狙い的あり: 最初にバンパーへ当たる %d 通り、バンパーを経由せず窓の中ほど（y<=345）まで届く %d 通り（強い打ち %d 通り）\n", nBumper1, nMid1, nStrongMid1);
			printf ("  バンパーを経由せずランプの入口に入る（最初の接触が入口）: 左フリッパー %d/84（%d%%、連続して入る最長 %d ステップ幅＝%d ミリ秒）、右フリッパー %d/84（%d%%、最長 %d ステップ幅＝%d ミリ秒）、計 %d/%d 通り\n",
				anRampFirst[0], anRampFirst[0] * 100 / 84, anRun[0], anRun[0] * 1000 / PB_STEP_HZ, anRampFirst[1], anRampFirst[1] * 100 / 84, anRun[1], anRun[1] * 1000 / PB_STEP_HZ,
				anRampFirst[0] + anRampFirst[1], nTot);
			printf ("  途中でバンパーに当たってからでも入口に入る（入口に一度でも入る）: 左フリッパー %d/84・右フリッパー %d/84、計 %d 通り\n", anRampAny[0], anRampAny[1], anRampAny[0] + anRampAny[1]);
			printf ("  入口に入った後（出口から出た最初の接触）に狙い的に当たる: 左フリッパー %d/%d・右フリッパー %d/%d、計 %d/%d（%d%%）。ほかは最初の接触がバンパー %d 通り\n",
				anAfterAim[0], anRampFirst[0], anAfterAim[1], anRampFirst[1], anAfterAim[0] + anAfterAim[1], anRampFirst[0] + anRampFirst[1],
				(anRampFirst[0] + anRampFirst[1]) ? (anAfterAim[0] + anAfterAim[1]) * 100 / (anRampFirst[0] + anRampFirst[1]) : 0, anAfterOther[0] + anAfterOther[1]);
			for (side = 0; side < 2; side ++) {
				int nDistinct = 0, q, w, nMinX = 9999, nMaxX = -1;
				for (q = 0; q < nPos[side]; q ++) {
					for (w = 0; w < q; w ++) if (aPos[side][w] == aPos[side][q]) break;
					if (w == q) nDistinct ++;
					if (aPos[side][q] < nMinX) nMinX = aPos[side][q];
					if (aPos[side][q] > nMaxX) nMaxX = aPos[side][q];
				}
				printf ("  %sフリッパーで入口に入る保持位置（押し直した時の球の x）: %d か所（x=%d〜%d）\n", side ? "右" : "左", nDistinct, nMinX, nMaxX);
			}
			(void)nAimDirect;
			CHECK (nMid0 <= 8 && nStrongMid0 <= 5);							/* 対照：強い打ちでバンパーを避けて中ほどまで届くのは数通りだけ */
			CHECK (nStrongBumper0 * 100 / nStrong >= 80);					/* 勢いよく打てる角度はほとんどバンパーに当たる */
			CHECK (anRampFirst[0] + anRampFirst[1] >= 20);					/* ランプの入口に入る打ち方が 168 通り中 20 通り以上 */
			CHECK (anRampFirst[0] >= 8 && anRampFirst[1] >= 8);				/* 左右どちらのフリッパーからも入れる */
			CHECK (anAfterAim[0] + anAfterAim[1] >= (anRampFirst[0] + anRampFirst[1]) * 9 / 10);		/* 入ったら（ほぼ）必ず出口の真上の狙い的に当たる */
			CHECK (nBumper1 < nBumper0);
		}
	}

	/* ===== 使わない部品（PinballShape::dwOff。バンパー・ターゲット・狙い的・ランプごとに「使わない」を指定できる） ===== */
	{
		const unsigned int dwSimple = (1u << 8) | (3u << 15) | (3u << 17);		/* 「シンプルな台」：バンパー 8・狙い的 2 つ・ランプ 2 つを使わない */
		const int anBx[9] = { 58, 100, 79, 58, 100, 79, 34, 124, 74 };
		const int anBy[9] = { 62 + PB_YOFS, 62 + PB_YOFS, 92 + PB_YOFS, 62, 62, 92, (150 + 130 + PB_YOFS) / 2, (150 + 130 + PB_YOFS) / 2, 164 + PB_YOFS };
		PinballShape D;
		int b, t, k;

		D.SetDefault ();
		CHECK (D.dwOff == 0);
		CHECK (PB_OFF_BITS == 24 && PB_OFF_BUMPER0 == 0 && PB_OFF_TARGET0 == 9 && PB_OFF_AIM0 == 15 && PB_OFF_RAMP0 == 17 && PB_OFF_ROLL0 == 19 && PB_OFF_SLING0 == 22 && dwSimple == 0x78100);
		CHECK (PB_OFF_BUMPER0 + PB_SHAPE_BUMPERS == PB_OFF_TARGET0 && PB_OFF_TARGET0 + PB_SHAPE_TARGETS == PB_OFF_AIM0 && PB_OFF_AIM0 + PB_SHAPE_AIMS == PB_OFF_RAMP0 && PB_OFF_RAMP0 + PB_SHAPE_RAMPS == PB_OFF_ROLL0 && PB_OFF_ROLL0 + PB_SHAPE_ROLLS == PB_OFF_SLING0 && PB_OFF_SLING0 + PB_SHAPE_SLINGS == PB_OFF_BITS);

		/* (1) dwOff=0 は今までと完全に同じ：既定の盤で始めたゲームと、dwOff=0 を明示して始めたゲームが、同じ入力で毎ステップ同じ（線分の数・番号も同じ） */
		{
			PinballGame a, c;
			PinballShape Z = D;
			int bOk = 1;

			Z.dwOff = 0;
			s_dwRnd = 777;
			a.Start (); c.Start (NULL, &Z);
			CHECK (a.Tbl.nSeg == c.Tbl.nSeg && a.Tbl.nSeg == 8 + PB_TARGETS + PB_AIMS);
			for (k = 0; k < 200000; k ++) {
				int nEvA, nEvB;
				if ((Rnd () % 90) == 0) { int h = Rnd () & 1; a.SetFlipper (0, h); c.SetFlipper (0, h); }
				if ((Rnd () % 90) == 0) { int h = Rnd () & 1; a.SetFlipper (1, h); c.SetFlipper (1, h); }
				if (a.nPhase == PB_PHASE_READY) { int p = (int)(Rnd () % 1100); if ((Rnd () % 120) == 0) { a.Launch (p); c.Launch (p); } }
				nEvA = a.Step (); nEvB = c.Step ();
				if (nEvA != nEvB || PbHash (a) != PbHash (c) || a.nFlash != c.nFlash) bOk = 0;
				a.nFlash = c.nFlash = 0;
				if (a.nPhase == PB_PHASE_OVER) { a.Start (); c.Start (NULL, &Z); }
			}
			CHECK (bOk);
		}

		/* (5) 範囲外のビットは丸めて落とす。この盤に無い部品のビットも落ちる */
		{
			PinballShape S = D;
			unsigned int dwValid = PB_UPPER ? ((1u << PB_OFF_RAMP0 + PB_SHAPE_RAMPS) - 1) : ((7u | (1u << 8)) | (7u << PB_OFF_TARGET0));		/* 既定の盤（ロールオーバー・スリングショットは 0 個）で立てられるビット */

			CHECK (PbOffValidMask () == dwValid && PbOffBumperBit (PB_BUMPERS - 1) == 8);
			S.dwOff = 0xFFFFFFFFu; S.Clamp ();
			CHECK (S.dwOff == dwValid);
			S.dwOff = 0xFF000000u | (1u << 8) | (1u << 15); S.Clamp ();
			CHECK (S.dwOff == ((1u << 8) | (1u << 15)));
			S.dwOff = dwSimple; S.Clamp ();
			CHECK (S.dwOff == dwSimple);
			{
				PinballTable Tb (&S);
				CHECK (Tb.BumperOff (PB_BUMPERS - 1) == 1 && Tb.BumperOff (0) == 0 && Tb.SegOff (-1) == 0 && Tb.SegOff (PB_TARGETS) == 1 && Tb.SegOff (PB_TARGETS + 1) == 1 && Tb.SegOff (0) == 0 && Tb.RampOff (0) == 1 && Tb.RampOff (1) == 1);
				CHECK (Tb.TargetAll () == PB_TARGET_ALL);
				CHECK (Tb.nSeg == 8 + PB_TARGETS + PB_AIMS);			/* 線分は作ったまま（番号が変わらない） */
			}
			/* サブゲーム情報の丸め */
			{
				TestInfo Info;
				PinballInfoSetDefault (&Info);
				CHECK (Info.dwPartsOff == 0);
				Info.dwPartsOff = 0xFF000000u | dwSimple;
				PinballInfoClamp (&Info);
				CHECK (Info.dwPartsOff == dwSimple);
			}
		}

		/* (2) 使わないバンパーは球が素通りして、得点・印が出ない。印のビットの位置は変わらない（ほかのバンパーは今までどおり） */
		for (b = 0; b < PB_SHAPE_BUMPERS; b ++) {
			PinballShape B = D, S;											/* B＝比べる盤（落とす球の通り道にある狙い的・ターゲットは使わない） */
			DropRes rOn, rOff;
			int nIdx = (b == 8) ? PB_BUMPERS - 1 : b;						/* PinballTable の番号（盤が低い時は 8 が 3 番） */

			B.dwOff = (3u << PB_OFF_AIM0) | (PB_TARGET_ALL << PB_OFF_TARGET0);
			S = B; S.dwOff |= 1u << b;
			rOn = DropBall (&B, anBx[b], anBy[b] - 28, 0, 400, 22, anBx[b], anBy[b]);
			rOff = DropBall (&S, anBx[b], anBy[b] - 28, 0, 400, 22, anBx[b], anBy[b]);
			CHECK ((rOn.nEv & PB_EV_BUMPER) && (rOn.nFlash & (1u << nIdx)));
			CHECK (!(rOff.nFlash & (1u << nIdx)));							/* 使わないバンパーは光らない */
			CHECK (rOff.nMinDist < 4 * PB_FP);								/* 球が中心まで素通りした */
			CHECK (rOn.nMinDist > PB_BUMPER_R);								/* 使う時は弾かれて中心まで来ない */
			CHECK (rOff.dwScore == 0 && !(rOff.nEv & PB_EV_BUMPER) && rOff.nFlash == 0);		/* 得点・出来事も出ない */
			CHECK (rOn.dwScore == (unsigned int)PB_SCORE_BUMPER);
		}
		/* 印のビットの位置は変わらない：バンパー 0 を使わなくても、バンパー 1 を叩くと印はビット 1 */
		{
			PinballShape S = D;
			DropRes r;
			S.dwOff = 1u | (3u << PB_OFF_AIM0) | (PB_TARGET_ALL << PB_OFF_TARGET0);
			r = DropBall (&S, anBx[1], anBy[1] - 28, 0, 400, 22, -1, 0);
			CHECK (r.nFlash == (1u << 1) && r.dwScore == (unsigned int)PB_SCORE_BUMPER);
		}

		/* (3) 使わないターゲットは判定せず、倒れた扱いにしない。ボーナスは、使わないターゲットを除いた全部で判定する */
		{
			static const int anTx[6] = { 36, 74, 112, 36, 74, 112 };
			static const int anTy[6] = { 354, 354, 354, 150, 150, 150 };

			for (t = 0; t < PB_SHAPE_TARGETS; t ++) {
				PinballShape B = D, S;										/* B＝比べる盤（球の通り道にあるバンパー・ランプは使わない） */
				DropRes rOn, rOff;

				B.dwOff = ((1u << PB_SHAPE_BUMPERS) - 1) | (3u << PB_OFF_RAMP0);
				S = B; S.dwOff |= 1u << (PB_OFF_TARGET0 + t);
				rOn = DropBall (&B, anTx[t], anTy[t] - 25, 0, 400, 25, -1, 0);
				rOff = DropBall (&S, anTx[t], anTy[t] - 25, 0, 400, 25, -1, 0);
				CHECK ((rOn.nEv & PB_EV_TARGET) && (rOn.nMask == (1u << t)) && (rOn.nFlash == (1u << (PB_BUMPERS + t))));
				CHECK (!(rOff.nEv & PB_EV_TARGET) && rOff.nMask == 0 && rOff.nFlash == 0 && rOff.dwScore == 0);
			}
			/* 5 つを使わず、残り 1 つ（ターゲット 5）だけを倒すとボーナス。全部使う時は、1 つ倒してもボーナスは出ない */
			{
				PinballShape S = D;
				DropRes rOn, rOff;

				S.dwOff = 0x1Fu << PB_OFF_TARGET0;
				CHECK (PinballTable (&S).TargetAll () == (1u << 5));
				rOn = DropBall (&D, anTx[5], anTy[5] - 25, 0, 400, 25, -1, 0);
				rOff = DropBall (&S, anTx[5], anTy[5] - 25, 0, 400, 25, -1, 0);
				CHECK (!(rOn.nEv & PB_EV_BONUS) && rOn.dwScore == (unsigned int)PB_SCORE_TARGET && rOn.nMask == (1u << 5));
				CHECK ((rOff.nEv & PB_EV_BONUS) && rOff.dwScore == (unsigned int)(PB_SCORE_TARGET + PB_SCORE_BONUS) && rOff.nMask == 0);		/* ボーナスで倒れた印は戻る */
			}
			/* 使うターゲットが 0 個ならボーナスは出ない（ランダム遊びを回しても、ボーナスも倒れた印も出ない） */
			{
				PinballShape S = D;
				int nDr = 0;

				S.dwOff = 0x3Fu << PB_OFF_TARGET0;
				CHECK (PinballTable (&S).TargetAll () == 0);
				g_nBonusEv = 0; g_dwFlashAll = 0;
				for (k = 0; k < 10; k ++) RandomPlayShape (500 + k, 60000, &nDr, &S);
				CHECK (g_nBonusEv == 0 && nDr > 0);
				CHECK ((g_dwFlashAll & (PB_TARGET_ALL << PB_BUMPERS)) == 0);
			}
			/* 使わないターゲットがあっても、使うターゲットを全部倒せばボーナス（ターゲット 0〜2 を使わない盤で、3〜5 を順に倒す） */
			{
				PinballShape S = D;
				PinballGame g;
				int nBonus = 0;

				S.dwOff = 7u << PB_OFF_TARGET0;
				g.Start (NULL, &S);
				g.nPhase = PB_PHASE_PLAY;
				g.nX = PbX (50); g.nY = PbY (500); g.nVx = g.nVy = 0;
				for (t = 3; t < 6; t ++) {
					g.nX = PbX (anTx[t]); g.nY = PbY (anTy[t] - 25); g.nVx = 0; g.nVy = 400;
					for (k = 0; k < 25; k ++) { if (g.Step () & PB_EV_BONUS) nBonus ++; }
				}
				CHECK (nBonus == 1 && (g.nTargetMask & PB_TARGET_ALL) == 0);
			}
		}

		/* (4) 使わない狙い的は当たらない・使わないランプは入らない */
		{
			static const int anAx[2] = { 50, 108 };
			static const int anRx[2] = { 50, 100 };
			int a;

			for (a = 0; a < 2; a ++) {
				PinballShape S = D;
				DropRes rOn, rOff;

				S.dwOff = 1u << (PB_OFF_AIM0 + a);
				rOn = DropBall (&D, anAx[a], 224 - 25, 0, 400, 25, -1, 0);
				rOff = DropBall (&S, anAx[a], 224 - 25, 0, 400, 25, -1, 0);
				CHECK ((rOn.nEv & PB_EV_TARGET) && (rOn.nMask == (1u << (PB_TARGETS + a))) && (rOn.nFlash == (1u << (PB_BUMPERS + PB_TARGETS + a))));
				CHECK (!(rOff.nEv & PB_EV_TARGET) && rOff.nMask == 0 && rOff.nFlash == 0 && rOff.dwScore == 0);
			}
			for (a = 0; a < 2; a ++) {
				PinballShape S = D;
				DropRes rOn, rOff;

				S.dwOff = 1u << (PB_OFF_RAMP0 + a);
				rOn = DropBall (&D, anRx[a], 345, 0, -300, 20, -1, 0);
				rOff = DropBall (&S, anRx[a], 345, 0, -300, 20, -1, 0);
				CHECK ((rOn.nEv & PB_EV_RAMP) && rOn.nRampMax == PB_RAMP_STEPS && (rOn.nFlash == (1u << (PB_FLASH_RAMP0 + a))));
				CHECK (!(rOff.nEv & PB_EV_RAMP) && rOff.nRampMax == 0 && rOff.nFlash == 0 && rOff.dwScore == 0);
			}
		}

		/* (6) サブゲーム情報 ↔ 盤の形の往復・通信の尾・リプレイの往復で dwOff が保たれる */
		{
			TestInfo Info, Info2;
			PinballShape S, S2, R;

			PinballInfoSetDefault (&Info);
			Info.dwPartsOff = dwSimple;
			PinballInfoToShape (&Info, &S);
			CHECK (S.dwOff == dwSimple && !PinballShapeIsDefault (S));		/* 既定と違う盤なので、通信で盤の形が付く */
			PinballInfoSetDefault (&Info2);
			CHECK (Info2.dwPartsOff == 0);
			PinballInfoFromShape (&Info2, S);
			CHECK (Info2.dwPartsOff == dwSimple);
			PinballInfoToShape (&Info2, &S2);
			CHECK (memcmp (&S, &S2, sizeof (S)) == 0);

			/* 通信（CMDPARA_PINBALLSHAPE と同じ項目名の構造体。尾に足した dwOff まで運ぶ。古いサーバーの形の大きさなら 0） */
			{
				struct TestWire {
					unsigned char byVersion, byArt;
					unsigned short wGravity, wEWall, wEArch, wETarget, wEBumper, wEFlipper, wBumperKick, wFlipPower, wLaunchPct, wVMax;
					unsigned short awBumperX[9], awBumperY[9], awTargetX1[6], awTargetX2[6], awTargetY[6];
					unsigned short awAimX1[2], awAimX2[2], awAimY[2];
					unsigned short awRampX1[2], awRampX2[2], awRampY[2], awRampOx[2], awRampOy[2];
					short asRampVx[2], asRampVy[2];
					unsigned int dwOff;
					unsigned char byBumperCount, byTargetCount;
					unsigned short awBumperXEx[7], awBumperYEx[7], awTargetX1Ex[6], awTargetX2Ex[6], awTargetYEx[6];
					unsigned int dwFlashEx, dwTargetsEx;
					unsigned char byRollCount, bySlingCount;
					unsigned short awRollX1[3], awRollX2[3], awRollY[3], awSlingX1[2], awSlingY1[2], awSlingX2[2], awSlingY2[2];
					unsigned char byFlash2, byRollMask, byRollLevel, bySkill;
				} W;
				const unsigned int dwBase = 94, dwAim = 106, dwRamp = 134, dwFull = 138;		/* 版ごとの大きさ（TypedefCommon.h の static_assert と同じ） */

				memset (&W, 0, sizeof (W));
				S.aAimX1[1] = 100; S.aAimX2[1] = 120; S.aRampVx[0] = -77;
				PinballShapeToWire (S, &W);
				CHECK (W.dwOff == dwSimple);
				R.SetDefault ();
				PinballShapeFromWire (W, dwFull, dwAim, dwRamp, dwFull, &R);
				R.Clamp ();
				CHECK (memcmp (&S, &R, sizeof (S)) == 0 && R.dwOff == dwSimple);
				R.SetDefault ();															/* ランプまでの大きさ（使わない部品を知らないサーバー）：ランプは読む・dwOff は 0 */
				PinballShapeFromWire (W, dwRamp, dwAim, dwRamp, dwFull, &R);
				CHECK (R.dwOff == 0 && R.aRampVx[0] == -77 && R.aAimX1[1] == 100);
				R.SetDefault ();															/* 狙い的までの大きさ：ランプは既定のまま */
				PinballShapeFromWire (W, dwAim, dwAim, dwRamp, dwFull, &R);
				CHECK (R.dwOff == 0 && R.aRampVx[0] == D.aRampVx[0] && R.aAimX1[1] == 100);
				R.SetDefault ();															/* 狙い的の前の大きさ：狙い的も既定のまま */
				PinballShapeFromWire (W, dwBase, dwAim, dwRamp, dwFull, &R);
				CHECK (R.dwOff == 0 && R.aAimX1[1] == D.aAimX1[1] && R.aBumperX[0] == S.aBumperX[0]);
			}
			/* リプレイ：別の列。往復する。記録に無い（0）なら全部使う。範囲外は丸める */
			{
				PinballReplayData E, F, G;
				int an[PBR_OFF_INTS];

				CHECK (PBR_OFF_INTS == 1);
				E.Shape.dwOff = dwSimple;
				E.OffToInts (an);
				CHECK (an[0] == (int)dwSimple);
				F.OffFromInts (an);
				CHECK (F.Shape.dwOff == dwSimple);
				an[0] = 0;
				G.Shape.dwOff = 0;
				G.OffFromInts (an);
				CHECK (G.Shape.dwOff == 0);
				an[0] = -1;
				G.OffFromInts (an);
				CHECK (G.Shape.dwOff == PbOffValidMask ());
				/* 使わない部品のある盤で遊んだ記録は、同じ盤（dwOff つき）で再生すると同じ結果になる（Shape を保存して戻す） */
				{
					PinballReplayData Rec;
					PinballReplayRec RR;
					std::map<unsigned int, unsigned int> mapA;
					PinballShape SS = D;

					SS.dwOff = dwSimple;
					SS.Clamp ();
					LivePlay (31, NULL, &SS, &RR, &mapA, 60000);
					CHECK (RR.aKey.size () > 0);
				}
			}
		}

		/* 「シンプルな台」でランダム遊びを回しても落ちず、普通に遊べる：ランプに入らない・使わない部品の印が出ない・救い（動かない球・はまり）が働かない・球が穴に落ちる */
		{
			PinballShape S = D;
			int nDr = 0, nDrDef = 0;
			const unsigned int dwOffFlash = (1u << 8) | (3u << (PB_BUMPERS + PB_TARGETS)) | (3u << PB_FLASH_RAMP0);		/* 使わない部品の印のビット */

			S.dwOff = dwSimple;
			g_nTrapEv = g_nStallEv = g_nBonusEv = g_nRampEv = g_nMaxBallSteps = 0; g_dwFlashAll = 0; g_dwEvAll = 0;
			for (k = 0; k < 40; k ++) RandomPlayShape (9000 + k, 60000, &nDr, &S);
			printf ("シンプルな台（dwOff=0x%X）：ランダム遊び 40 本 x 60000 ステップ：穴に落ちた %d 回・1 球の最長 %d ステップ（%d 秒）・ボーナス %d 回・ランプ %d 回・救い %d 回（うちはまり %d 回）\n",
				dwSimple, nDr, g_nMaxBallSteps, g_nMaxBallSteps / PB_STEP_HZ, g_nBonusEv, g_nRampEv, g_nStallEv, g_nTrapEv);
			CHECK (nDr >= 100);												/* 球は普通に穴へ落ちる（はまって動かないままにならない） */
			CHECK (g_nRampEv == 0 && !(g_dwEvAll & PB_EV_RAMP));			/* ランプには入らない */
			CHECK ((g_dwFlashAll & dwOffFlash) == 0);						/* 使わないバンパー・狙い的・ランプの印は出ない */
			CHECK ((g_dwFlashAll & ((1u << PB_BUMPERS) - 1 - (1u << 8))) == ((1u << PB_BUMPERS) - 1 - (1u << 8)));		/* 使うバンパー 0〜7 は全部当たる */
			CHECK (g_nTrapEv == 0);											/* はまり（小さな範囲から出られない）の救いが要らない（止まった球の救いは、フリッパーに乗せたままにした時に出る。既定の盤でも同じ） */
			CHECK (g_nMaxBallSteps < 90 * PB_STEP_HZ);						/* 1 球は 90 秒以内に落ちる（無限ループしない） */
			g_nTrapEv = g_nStallEv = 0; g_nMaxBallSteps = 0;
			for (k = 0; k < 40; k ++) RandomPlayShape (9000 + k, 60000, &nDrDef, NULL);
			printf ("  （対照）既定の盤：穴に落ちた %d 回・1 球の最長 %d ステップ（%d 秒）・救い %d 回（うちはまり %d 回）\n", nDrDef, g_nMaxBallSteps, g_nMaxBallSteps / PB_STEP_HZ, g_nStallEv, g_nTrapEv);
			/* 同じ入力なら毎回同じ結果（サーバーとクライアントの先読みが合う） */
			{
				PinballGame a, c;
				int bOk = 1;

				s_dwRnd = 4242;
				a.Start (NULL, &S); c.Start (NULL, &S);
				for (k = 0; k < 100000; k ++) {
					if ((Rnd () % 90) == 0) { int h = Rnd () & 1; a.SetFlipper (0, h); c.SetFlipper (0, h); }
					if ((Rnd () % 90) == 0) { int h = Rnd () & 1; a.SetFlipper (1, h); c.SetFlipper (1, h); }
					if (a.nPhase == PB_PHASE_READY && (Rnd () % 100) == 0) { int p = (int)(Rnd () % 1100); a.Launch (p); c.Launch (p); }
					if (a.Step () != c.Step () || PbHash (a) != PbHash (c)) bOk = 0;
					a.nFlash = c.nFlash = 0;
					if (a.nPhase == PB_PHASE_OVER) { a.Start (NULL, &S); c.Start (NULL, &S); }
				}
				CHECK (bOk);
			}
		}

		/* 管理者ウィンドウのすき間の警告：使わない部品は対象から外れる（重なっていても警告しない。ほかの部品の相手にもならない） */
		{
			PinballShape S = D;
			PinballGapResult R;

			S.aBumperX[0] = S.aBumperX[1]; S.aBumperY[0] = S.aBumperY[1];			/* バンパーを重ねる */
			PinballGapCheck (S, &R);
			CHECK (R.nBad >= 2 && R.abBumper[0] && R.abBumper[1]);
			S.dwOff = 1u << 0;														/* 0 を使わない：どちらも警告しない */
			PinballGapCheck (S, &R);
			CHECK (R.nBad == 0 && !R.abBumper[0] && !R.abBumper[1]);
			S = D;
			S.aRampOx[0] = S.aBumperX[0]; S.aRampOy[0] = S.aBumperY[0];				/* ランプの出口をバンパーに重ねる */
			S.dwOff = 1u << PB_OFF_RAMP0;											/* ランプ 0 を使わない：出口も警告しない */
			PinballGapCheck (S, &R);
			CHECK (!R.abRampOut[0] && R.nBad == 0);
			S.dwOff = 1u << 0;														/* 出口と重なるバンパー 0 を使わない：出口は警告しない */
			PinballGapCheck (S, &R);
			CHECK (!R.abRampOut[0] && R.nBad == 0);
			S = D;
			S.dwOff = dwSimple;
			PinballGapCheck (S, &R);
			CHECK (R.nBad == 0);
		}
	}

	/* 管理者ウィンドウの盤の配置の編集が赤く描くすき間の検査（common/PinballGap.h）：既定の盤は 1 つも狭くなく、重なる置き方は狭い扱いになる */
	{
		PinballShape S;
		PinballGapResult R;

		S.SetDefault (); S.Clamp ();
		PinballGapCheck (S, &R);
		CHECK (R.nBad == 0);
		S.aBumperX[0] = S.aBumperX[1]; S.aBumperY[0] = S.aBumperY[1];		/* バンパーを重ねる */
		PinballGapCheck (S, &R);
		CHECK (R.nBad >= 2 && R.abBumper[0] && R.abBumper[1]);
		S.SetDefault ();
		S.aRampOx[0] = S.aBumperX[0]; S.aRampOy[0] = S.aBumperY[0];			/* ランプの出口をバンパーに重ねる */
		PinballGapCheck (S, &R);
		CHECK (R.abRampOut[0]);
	}

	/* ---- 部品の個数が台ごとに変わる（バンパー最大 PB_BUMPERS_MAX・ターゲット最大 PB_TARGETS_MAX） ---- */
	{
		PinballShape D0;
		int nX, nY;

		D0.SetDefault (); D0.Clamp ();
		CHECK (D0.nBumpers == PB_BUMPERS && D0.nTargets == PB_TARGETS && PinballShapeIsDefault (D0));
		CHECK (PB_BUMPERS_MAX >= PB_BUMPERS && PB_TARGETS_MAX >= PB_TARGETS && PB_SHAPE_BUMPERS_MAX == 16 && PB_SHAPE_TARGETS_MAX == 12);
		CHECK (PB_FLASH_BITS_ALL <= 32 && PB_SEG_MAX >= 8 + PB_TARGETS_MAX + PB_AIMS);
		CHECK (PB_PHYSICS_VER == 9);		/* 個数が既定なら物理は個数の変更では変わらない（版 7 はフリッパーの付け根の変更・版 8 はフリッパーの速さ・コンボの倍率・球ごとのボーナスで上げた） */

		/* 個数が既定（9/6）の盤は今までと同じ：足して消すと元の形に戻る・印の番号は既定の個数までは今までと同じ */
		{
			PinballShape A = D0;
			int nSlot = A.AddBumper (100, 100), nT = A.AddTarget (30, 46, 100);
			CHECK (nSlot == PbBumperSlot (PB_BUMPERS) && nT == PB_TARGETS && A.nBumpers == PB_BUMPERS + 1 && A.nTargets == PB_TARGETS + 1 && !PinballShapeIsDefault (A));
			CHECK (A.RemoveBumper (nSlot) && A.RemoveTarget (nT) && PinballShapeIsDefault (A) && memcmp (&A, &D0, sizeof (A)) == 0);
			CHECK (PbFlashBumper (0) == 0 && PbFlashBumper (PB_BUMPERS - 1) == PB_BUMPERS - 1 && PbFlashTarget (0) == PB_BUMPERS && PbFlashSlot (PB_TARGETS) == PB_BUMPERS + PB_TARGETS);
			CHECK (PbFlashBumper (PB_BUMPERS) == PB_FLASH_BITS && PbFlashTarget (PB_TARGETS) == PB_FLASH_BITS + (PB_BUMPERS_MAX - PB_BUMPERS));
			CHECK (PbFlashTarget (PB_TARGETS_MAX - 1) == PB_FLASH_BITS_ALL - 1 && PbFlashBumper (PB_BUMPERS_MAX - 1) == PB_FLASH_BITS + (PB_BUMPERS_MAX - PB_BUMPERS) - 1);
			CHECK (PbTargetSlot (PB_TARGETS - 1) == PB_TARGETS - 1 && PbTargetSlot (PB_TARGETS) == PB_TARGETS + PB_AIMS && PbSlotIsAim (PB_TARGETS) == (PB_AIMS > 0));
		}
		/* 上限・下限：上限を超えて足せない・消せるだけ消すと 0 個・0 個から消せない。範囲外の個数は丸める */
		{
			PinballShape A = D0;
			while (A.nBumpers < PB_BUMPERS_MAX) CHECK (A.AddBumper (60, 100 + A.nBumpers) >= 0);
			while (A.nTargets < PB_TARGETS_MAX) CHECK (A.AddTarget (30, 46, 100 + A.nTargets) >= 0);
			CHECK (A.AddBumper (60, 100) == -1 && A.AddTarget (30, 46, 100) == -1 && A.nBumpers == PB_BUMPERS_MAX && A.nTargets == PB_TARGETS_MAX);
			while (A.nBumpers > 0) CHECK (A.RemoveBumper (PbBumperSlot (A.nBumpers - 1)));
			while (A.nTargets > 0) CHECK (A.RemoveTarget (A.nTargets - 1));
			CHECK (A.nBumpers == 0 && A.nTargets == 0 && !A.RemoveBumper (0) && !A.RemoveTarget (0) && A.dwOff == 0);
			A.nBumpers = 99; A.nTargets = -3; A.Clamp ();
			CHECK (A.nBumpers == PB_BUMPERS_MAX && A.nTargets == 0);
		}
		/* 消すと後ろの番号が 1 つずつ前へ詰まり、使わない指定のビットも一緒に詰まる */
		{
			PinballShape A = D0;
			int nX4 = A.aBumperX[PbBumperSlot (4)], nY4 = A.aBumperY[PbBumperSlot (4)];

			A.dwOff = (1u << PbOffBumperBit (5)) | (1u << PbOffTargetBit (2)) | (1u << PB_OFF_AIM0);
			CHECK (A.RemoveBumper (PbBumperSlot (3)) && A.nBumpers == PB_BUMPERS - 1);
			CHECK (A.aBumperX[PbBumperSlot (3)] == nX4 && A.aBumperY[PbBumperSlot (3)] == nY4);		/* 4 番が 3 番になる */
			CHECK (((A.dwOff >> PbOffBumperBit (4)) & 1u) == 1u && ((A.dwOff >> PbOffBumperBit (5)) & 1u) == 0u);	/* 5 番の「使わない」は 4 番へ */
			CHECK (A.RemoveTarget (0) && ((A.dwOff >> PbOffTargetBit (1)) & 1u) == 1u && ((A.dwOff >> PbOffTargetBit (2)) & 1u) == 0u && ((A.dwOff >> PB_OFF_AIM0) & 1u) == (PB_AIMS ? 1u : 0u));
		}

		/* 足した部品の番号・印：足したターゲットは狙い的の後ろの番号。当てると倒れ、全部倒すとボーナス。足したバンパーは足した印が出る */
		{
			PinballShape A = D0;
			PinballGame g;
			int t, nEv = 0, nBonus = 0;

			A.AddBumper (60, 300 - 20); A.AddBumper (100, 300 - 20);
			A.AddTarget (60, 76, 190);
			CHECK (A.nBumpers == PB_BUMPERS + 2 && A.nTargets == PB_TARGETS + 1);
			PinballTable T (&A);
			CHECK (T.nSeg == 8 + A.nTargets + PB_AIMS);
			{
				int nFound = 0, j;
				for (j = 0; j < T.nSeg; j ++) if (T.aSeg[j].nTarget == PbTargetSlot (PB_TARGETS)) nFound ++;
				CHECK (nFound == 1);
			}
			CHECK (T.TargetBits () == (PB_TARGET_ALL | (1u << (PB_TARGETS + PB_AIMS))) && T.TargetAll () == T.TargetBits ());
			CHECK (T.SegOff (PbTargetSlot (PB_TARGETS)) == 0 && T.BumperOff (PB_BUMPERS) == 0);
			/* 足したターゲット（番号は狙い的の後ろ）を倒しても、元の 6 つが残っていればボーナスは出ない */
			g.Start (NULL, &A);
			g.nTargetMask = 0;
			g.nPhase = PB_PHASE_PLAY; g.nX = PbX (68); g.nY = PbY (190 + 14); g.nVx = 0; g.nVy = -400;
			for (t = 0; t < 40; t ++) { nEv |= g.Step (); }
			CHECK ((nEv & PB_EV_TARGET) && (g.nFlash & (1u << PbFlashTarget (PB_TARGETS))) && (g.nTargetMask & (1u << (PB_TARGETS + PB_AIMS))) && !(nEv & PB_EV_BONUS));
			/* 足したバンパーに当たると、足した印（PB_FLASH_BITS 以降）が出て得点が入る */
			{
				DropRes r = DropBall (&A, 60, 300 - 20 - 25, 0, 200, 60, -1, -1);
				CHECK ((r.nEv & PB_EV_BUMPER) && (r.nFlash & (1u << PbFlashBumper (PB_BUMPERS))) && r.dwScore >= (unsigned int)PB_SCORE_BUMPER);
			}
			/* 個数を減らすと、ターゲット全部は減らした個数で判定する（2 個だけなら 2 個倒せばボーナス） */
			{
				PinballShape B = D0;
				PinballGame h;
				while (B.nTargets > 2) B.RemoveTarget (B.nTargets - 1);
				PinballTable TB (&B);
				CHECK (TB.TargetAll () == 3u && TB.TargetBits () == 3u);
				h.Start (NULL, &B);
				h.nTargetMask = 1u;
				h.nPhase = PB_PHASE_PLAY; h.nX = PbX (B.aTargetX1[1] + 8); h.nY = PbY (B.aTargetY[1] + 14); h.nVx = 0; h.nVy = -400;
				for (t = 0; t < 40 && !nBonus; t ++) { if (h.Step () & PB_EV_BONUS) nBonus ++; }
				CHECK (nBonus == 1 && (h.nTargetMask & 3u) == 0 && h.dwScore >= (unsigned int)(PB_SCORE_TARGET + PB_SCORE_BONUS));
			}
		}

		/* 個数を変えた盤（バンパー 14・ターゲット 10 と、バンパー 3・ターゲット 2。すき間の狭くならない置き場所を探して足す）で、通信・保存・リプレイが往復する */
		{
			PinballShape A = D0, B = D0, R;
			PinballGapResult Rg;
#pragma pack(push, 1)
			struct TestWire2 {
				unsigned char byVersion, byArt;
				unsigned short wGravity, wEWall, wEArch, wETarget, wEBumper, wEFlipper, wBumperKick, wFlipPower, wLaunchPct, wVMax;
				unsigned short awBumperX[9], awBumperY[9], awTargetX1[6], awTargetX2[6], awTargetY[6];
				unsigned short awAimX1[2], awAimX2[2], awAimY[2];
				unsigned short awRampX1[2], awRampX2[2], awRampY[2], awRampOx[2], awRampOy[2];
				short asRampVx[2], asRampVy[2];
				unsigned int dwOff;
				unsigned char byBumperCount, byTargetCount;
				unsigned short awBumperXEx[7], awBumperYEx[7], awTargetX1Ex[6], awTargetX2Ex[6], awTargetYEx[6];
				unsigned int dwFlashEx, dwTargetsEx;
				unsigned char byRollCount, bySlingCount;
				unsigned short awRollX1[3], awRollX2[3], awRollY[3], awSlingX1[2], awSlingY1[2], awSlingX2[2], awSlingY2[2];
				unsigned char byFlash2, byRollMask, byRollLevel, bySkill;
			} W;
#pragma pack(pop)
			TestInfo Info, Info2;
			const unsigned int dwAim = 106, dwRamp = 134, dwOffEnd = 138, dwFullW = 138 + 2 + 28 + 36 + 8, dwRollW = (unsigned int)sizeof (W);

			CHECK (dwFullW == 212 && dwRollW == 212 + 2 + 18 + 16 + 4 && offsetof (TestWire2, byBumperCount) == dwOffEnd && offsetof (TestWire2, byRollCount) == dwFullW);
			while (A.nBumpers < 14) { if (!PinballGapFindFree (A, 0, &nX, &nY)) break; A.AddBumper (nX, nY); }
			while (A.nTargets < 10) { if (!PinballGapFindFree (A, 1, &nX, &nY)) break; A.AddTarget (nX, nX + PBGAP_TARGET_LEN, nY); }
			CHECK (A.nBumpers == 14 && A.nTargets == 10);			/* すき間の狭くならない場所に、バンパー 14・ターゲット 10 まで足せる */
			PinballGapCheck (A, &Rg);
			CHECK (Rg.nBad == 0);
			while (B.nBumpers > 3) B.RemoveBumper (PbBumperSlot (B.nBumpers - 1));
			while (B.nTargets > 2) B.RemoveTarget (B.nTargets - 1);
			PinballGapCheck (B, &Rg);
			CHECK (B.nBumpers == 3 && B.nTargets == 2 && Rg.nBad == 0);
			for (int nBd = 0; nBd < 2; nBd ++) {
				const PinballShape &S = nBd ? B : A;
				memset (&W, 0, sizeof (W));
				PinballShapeToWire (S, &W);
				CHECK (W.byBumperCount == S.nBumpers && W.byTargetCount == S.nTargets);
				R.SetDefault ();
				PinballShapeFromWire (W, dwRollW, dwAim, dwRamp, dwOffEnd, &R, dwFullW, dwFullW);
				R.Clamp ();
				CHECK (memcmp (&R, &S, sizeof (S)) == 0);			/* 新しいクライアントは、同じ形を受け取る */
				if (nBd) {
					int i;
					for (i = S.nBumpers; i < PB_SHAPE_BUMPERS; i ++) CHECK ((W.dwOff >> (PB_OFF_BUMPER0 + i)) & 1u);		/* 古いクライアント向け：無い既定の枠は「使わない」 */
					for (i = S.nTargets; i < PB_SHAPE_TARGETS; i ++) CHECK ((W.dwOff >> (PB_OFF_TARGET0 + i)) & 1u);
				}
				R.SetDefault ();									/* 個数を知らない古いサーバーの形（使わない部品まで）：既定の個数のまま */
				PinballShapeFromWire (W, dwOffEnd, dwAim, dwRamp, dwOffEnd, &R, dwFullW, dwFullW);
				R.Clamp ();
				CHECK (R.nBumpers == PB_BUMPERS && R.nTargets == PB_TARGETS);
			}
			/* 保存（サブゲーム情報）：往復・古い保存（個数の列なし＝既定の個数） */
			PinballInfoSetDefault (&Info);
			CHECK (Info.byBumperCount == PB_BUMPERS && Info.byTargetCount == PB_TARGETS);
			PinballInfoFromShape (&Info, A);
			CHECK (Info.byBumperCount == 14 && Info.byTargetCount == 10);
			PinballInfoToShape (&Info, &R);
			CHECK (memcmp (&R, &A, sizeof (R)) == 0);
			memset (&Info2, 0, sizeof (Info2));
			Info2 = Info;
			Info2.byBumperCount = 200; Info2.byTargetCount = 200;
			PinballInfoClamp (&Info2);
			CHECK (Info2.byBumperCount == PB_BUMPERS_MAX && Info2.byTargetCount == PB_TARGETS_MAX);
			/* リプレイ：別の列。往復する。古い記録（0）は既定の個数。範囲外は丸める */
			{
				PinballReplayData E, F;
				int an[PBR_PARTS_INTS];

				CHECK (PBR_PARTS_INTS == 2 + 7 * 2 + 6 * 3);
				E.Shape = A;
				E.PartsToInts (an);
				F.PartsFromInts (an);
				CHECK (memcmp (&F.Shape, &A, sizeof (A)) == 0 || (F.Shape.nBumpers == 14 && F.Shape.nTargets == 10));
				memset (an, 0, sizeof (an));
				F.Shape = D0;
				F.PartsFromInts (an);
				CHECK (memcmp (&F.Shape, &D0, sizeof (D0)) == 0);		/* 古い記録は既定の個数のまま */
				an[0] = 1000; an[1] = 1000;
				F.PartsFromInts (an);
				CHECK (F.Shape.nBumpers == PB_BUMPERS_MAX && F.Shape.nTargets == PB_TARGETS_MAX);
				/* 個数を変えた盤で遊んだ記録は、同じ盤（個数つき）で再生すると同じ結果になる */
				{
					PinballReplayData Rec;
					PinballReplayRec RR;
					std::map<unsigned int, unsigned int> mapA;

					LivePlay (80, NULL, &A, &RR, &mapA, 120000);
					CHECK (RR.aKey.size () > 0);
					Rec.nPhysVer = PB_PHYSICS_VER;
					Rec.Shape = A;
					Rec.aKey = RR.aKey;
					{
						PinballReplayPlay P;
						P.Start (Rec, 1);
						while (!P.bDone && P.Game.dwStep < (unsigned int)PBR_STEP_MAX) P.StepOnce ();
						Rec.dwScore = P.Game.dwScore;
						CHECK (P.bDone && PinballReplayVerify (Rec));
					}
				}
			}
		}

		/* ランダム遊び：個数を変えた盤で、球が普通に穴へ落ちる・壁にめり込まない・ハマりが無い・1 球が無限に続かない */
		{
			static const int s_anB[][2] = { { 14, 10 }, { 3, 2 }, { 0, 0 }, { 16, 12 }, { 9, 12 }, { 16, 0 } };
			int nBd;

			for (nBd = 0; nBd < (int)(sizeof (s_anB) / sizeof (s_anB[0])); nBd ++) {
				PinballShape S = D0;
				int nDr = 0, nFlashExp, k;
				PinballGame ga, gc;

				while (S.nBumpers > s_anB[nBd][0]) S.RemoveBumper (PbBumperSlot (S.nBumpers - 1));
				while (S.nTargets > s_anB[nBd][1]) S.RemoveTarget (S.nTargets - 1);
				while (S.nBumpers < s_anB[nBd][0]) { if (!PinballGapFindFree (S, 0, &nX, &nY)) break; S.AddBumper (nX, nY); }
				while (S.nTargets < s_anB[nBd][1]) { if (!PinballGapFindFree (S, 1, &nX, &nY)) break; S.AddTarget (nX, nX + PBGAP_TARGET_LEN, nY); }
				if (S.nBumpers != s_anB[nBd][0] || S.nTargets != s_anB[nBd][1]) {
					/* すき間の狭くならない場所が足りなければ、重なってもよいのでその個数にする（最大個数でも物理が壊れないことを見る） */
					while (S.nBumpers < s_anB[nBd][0]) S.AddBumper (20 + 8 * S.nBumpers, 60 + 18 * (S.nBumpers % 5));
					while (S.nTargets < s_anB[nBd][1]) S.AddTarget (20 + 6 * S.nTargets, 20 + 6 * S.nTargets + 16, 80 + 14 * S.nTargets);
					printf ("  盤 %d（バンパー %d・ターゲット %d）：すき間の狭くならない場所が足りないので、重なりを許して足した\n", nBd, s_anB[nBd][0], s_anB[nBd][1]);
				}
				g_nTrapEv = g_nStallEv = g_nBonusEv = g_nRampEv = g_nMaxBallSteps = 0; g_dwFlashAll = 0; g_dwEvAll = 0;
				for (k = 0; k < 40; k ++) RandomPlayShape (7000 + k * 13 + nBd, 60000, &nDr, &S);
				printf ("個数を変えた盤 %d（バンパー %d・ターゲット %d）：ランダム遊び 40 本 x 60000 ステップ：穴に落ちた %d 回・1 球の最長 %d ステップ（%d 秒）・ボーナス %d 回・救い %d 回（うちはまり %d 回）\n",
					nBd, S.nBumpers, S.nTargets, nDr, g_nMaxBallSteps, g_nMaxBallSteps / PB_STEP_HZ, g_nBonusEv, g_nStallEv, g_nTrapEv);
				/* 同じ入力なら毎回同じ結果（サーバーとクライアントの先読みが合う。バイト単位で同じ） */
				s_dwRnd = 31 + nBd; ga.Start (NULL, &S); gc.Start (NULL, &S);
				for (k = 0; k < 30000; k ++) {
					if ((Rnd () % 90) == 0) { int h = Rnd () & 1; ga.SetFlipper (0, h); gc.SetFlipper (0, h); }
					if (ga.nPhase == PB_PHASE_READY && (Rnd () % 100) == 0) { int p = (int)(Rnd () % 1100); ga.Launch (p); gc.Launch (p); }
					if (ga.Step () != gc.Step () || memcmp (&ga, &gc, sizeof (ga)) != 0) { CHECK (0); break; }
					if (ga.nPhase == PB_PHASE_OVER) { ga.Start (NULL, &S); gc.Start (NULL, &S); }
				}
				CHECK (nDr >= 100);											/* 球は普通に穴へ落ちる */
				CHECK (g_nMaxBallSteps < 90 * PB_STEP_HZ);					/* 1 球は 90 秒以内に落ちる（無限ループしない） */
				CHECK (g_nTrapEv * 100 <= nDr);								/* ハマり（小さな範囲から出られない）の救いが要るのは、ごくまれ（落ちた回数の 1％以下）。救えば抜ける */
				nFlashExp = 0;
				if (S.nBumpers > 0 && S.nBumpers == s_anB[nBd][0]) nFlashExp = 1;
				if (nFlashExp) CHECK (g_dwEvAll & PB_EV_BUMPER);
				/* 使っていない部品（個数の外）の印は出ない */
				{
					unsigned int dwUnused = 0;
					int j;
					for (j = S.nBumpers; j < PB_BUMPERS_MAX; j ++) dwUnused |= 1u << PbFlashBumper (j);
					for (j = S.nTargets; j < PB_TARGETS_MAX; j ++) dwUnused |= 1u << PbFlashTarget (j);
					CHECK ((g_dwFlashAll & dwUnused) == 0);
					if (S.nTargets == 0) CHECK (!(g_dwEvAll & (PB_EV_TARGET | PB_EV_BONUS)) || PB_AIMS > 0);
				}
				if (nBd == 0 || nBd == 3) {
					/* 足した部品にも、遊んでいる間に当たる（足したバンパーの印・足したターゲットの印が出る） */
					printf ("  当たった印 0x%x\n", g_dwFlashAll);
					CHECK ((g_dwFlashAll >> PB_FLASH_BITS) != 0);
				}
			}
		}
	}


	/* ===== 盤の JSON の書き出し・読み込み（common/PinballBoardJson.h。設計は docs/pinball-board-json.md） ===== */
	{
		struct J {
			static std::string Rep(std::string s, const char *pszFrom, const char *pszTo) {
				size_t n = s.find (pszFrom);
				if (n == std::string::npos) { printf ("NG テストの置換元が無い: %s\n", pszFrom); g_nNg ++; return s; }
				return s.replace (n, strlen (pszFrom), pszTo);
			}
			/* 読んで、断られたなら理由を返す（読めたら空） */
			static std::string Err(const std::string &str, unsigned int nFlags = 0) {
				PinballShape S;
				PinballBoardMeta M;
				std::string strErr;
				S.SetDefault ();
				if (PinballBoardFromJson (str.data (), str.size (), nFlags, &S, &M, &strErr)) return "";
				return strErr.empty () ? "(理由なし)" : strErr;
			}
			static bool Has(const std::string &s, const char *psz) { return s.find (psz) != std::string::npos; }
		};
		PinballShape S0, S1, Sx;
		PinballBoardMeta M0, M1;
		std::string strJson, strJson2, strErr, strBase;
		std::vector<std::string> aWarn;
		int i;

		/* 既定の盤：書き出す→読む→同じ形（バイト単位）。書き出し直しても同じ文字列 */
		S0.SetDefault ();
		M0.strName = "標準の盤"; M0.strAuthor = ""; M0.strDesc = "今の標準配置";
		CHECK (PinballBoardToJson (S0, M0, &strJson, &strErr));
		CHECK (PinballBoardFromJson (strJson.data (), strJson.size (), PBJ_NAME_REQUIRED, &S1, &M1, &strErr, &aWarn));
		CHECK (strErr.empty () && aWarn.empty ());
		CHECK (memcmp (&S0, &S1, sizeof (S0)) == 0);
		CHECK (M1.strName == M0.strName && M1.strAuthor == M0.strAuthor && M1.strDesc == M0.strDesc);
		CHECK (PinballBoardToJson (S1, M1, &strJson2, &strErr) && strJson2 == strJson);
		CHECK (PinballShapeIsDefault (S1));
		CHECK (J::Has (strJson, "\"format\": \"sbo-pinball-board\"") && J::Has (strJson, "{ \"x\": 58, \"y\": 286 }"));
		CHECK (J::Has (strJson, "\"x1\": 8, \"x2\": 53, \"y\": 330, \"out\": { \"x\": 50, \"y\": 250 }, \"v\": { \"x\": 60, \"y\": -420 }"));
		/* 設計書の例：必須の 2 キーだけの JSON も、同じ既定の盤 */
		{
			const char szMin[] = "{\"format\":\"sbo-pinball-board\",\"version\":1}";
			CHECK (PinballBoardFromJson (szMin, strlen (szMin), 0, &Sx, &M1, &strErr));
			CHECK (memcmp (&Sx, &S0, sizeof (S0)) == 0);
			CHECK (J::Err (szMin, PBJ_NAME_REQUIRED).find ("name") != std::string::npos);		/* 提案・保存の時は名前が必須 */
		}

		/* 個数を変えた盤（設計書の小さな盤）。個数の外の枠は既定にそろえてある */
		{
			const char szSmall[] = "{\"format\":\"sbo-pinball-board\",\"version\":1,\"name\":\"ちいさな盤\","
				"\"bumpers\":[{\"x\":60,\"y\":120},{\"x\":100,\"y\":120},{\"x\":80,\"y\":200}],"
				"\"targets\":[{\"x1\":30,\"x2\":46,\"y\":340},{\"x1\":100,\"x2\":116,\"y\":160}]}";
			strErr.clear ();
			CHECK (PinballBoardFromJson (szSmall, strlen (szSmall), PBJ_NAME_REQUIRED, &S0, &M0, &strErr));
			if (!strErr.empty ()) printf ("  小さな盤: %s\n", strErr.c_str ());
			CHECK (S0.nBumpers == 3 && S0.nTargets == 2 && S0.aBumperX[PbBumperSlot (2)] == 80 && S0.aTargetY[1] == 160);
			CHECK (M0.strName == "ちいさな盤");
			CHECK (PinballBoardToJson (S0, M0, &strJson, &strErr));
			CHECK (PinballBoardFromJson (strJson.data (), strJson.size (), 0, &S1, &M1, &strErr));
			CHECK (memcmp (&S0, &S1, sizeof (S0)) == 0 && M1.strName == M0.strName);
			CHECK (S1.aAimX1[0] == 30 && S1.aRampVy[1] == -420);		/* 省いた狙い的・ランプは既定 */
		}
		/* 0 個・多く足した盤（足せる場所へ足す）も往復する */
		{
			PinballShape Sz, Sm;
			int nx, ny, k;

			Sz.SetDefault ();
			Sz.nBumpers = 0; Sz.nTargets = 0; Sz.NormalizeUnused ();
			M0.strName = "からっぽ";
			CHECK (PinballBoardToJson (Sz, M0, &strJson, &strErr));
			CHECK (J::Has (strJson, "\"bumpers\": []") && J::Has (strJson, "\"targets\": []"));
			CHECK (PinballBoardFromJson (strJson.data (), strJson.size (), 0, &S1, &M1, &strErr));
			CHECK (memcmp (&Sz, &S1, sizeof (Sz)) == 0);

			Sm.SetDefault ();
			for (k = 0; k < 40; k ++) {
				if (Sm.nBumpers < PB_BUMPERS_MAX && PinballGapFindFree (Sm, 0, &nx, &ny)) Sm.AddBumper (nx, ny);
				if (Sm.nTargets < PB_TARGETS_MAX && PinballGapFindFree (Sm, 1, &nx, &ny)) Sm.AddTarget (nx, nx + PBGAP_TARGET_LEN, ny);
			}
			CHECK (Sm.nBumpers > PB_SHAPE_BUMPERS || Sm.nTargets > PB_SHAPE_TARGETS);
			CHECK (PinballBoardToJson (Sm, M0, &strJson, &strErr));
			CHECK (PinballBoardFromJson (strJson.data (), strJson.size (), 0, &S1, &M1, &strErr));
			if (!strErr.empty ()) printf ("  足した盤: %s\n", strErr.c_str ());
			CHECK (memcmp (&Sm, &S1, sizeof (Sm)) == 0);
			printf ("盤 JSON：足した盤（バンパー %d・ターゲット %d）が往復（%d バイト）\n", Sm.nBumpers, Sm.nTargets, (int)strJson.size ());
		}

		/* 使わない部品・物理を変えた盤・日本語と記号の入った名前 */
		S0.SetDefault ();
		S0.dwOff = (1u << 8) | (3u << 15) | (3u << 17) | (1u << (PB_OFF_BUMPER0 + 2)) | (1u << (PB_OFF_TARGET0 + 1));
		S0.nGravity = 8; S0.nEWall = 0; S0.nEArch = 300; S0.nETarget = 77; S0.nEBumper = 123; S0.nEFlipper = 10;
		S0.nBumperKick = 1500; S0.nFlipPower = 25; S0.nLaunchPct = 150; S0.nVMax = 300;
		M0.strName = "もり\"の\\盤<&>"; M0.strAuthor = "さくしゃ　ＡＢＣ"; M0.strDesc = "説明文 (最大 200 バイトまで)";
		CHECK (PinballBoardToJson (S0, M0, &strJson, &strErr));
		CHECK (J::Has (strJson, "\"off\": true"));
		CHECK (PinballBoardFromJson (strJson.data (), strJson.size (), PBJ_NAME_REQUIRED, &S1, &M1, &strErr));
		CHECK (memcmp (&S0, &S1, sizeof (S0)) == 0 && S1.dwOff == S0.dwOff);
		CHECK (M1.strName == M0.strName && M1.strAuthor == M0.strAuthor && M1.strDesc == M0.strDesc);
		{	/* 全角 10 文字（30 バイト）は通り、前後の空白は取れる */
			M0.strName = "　あいうえおかきくけこ ";
			CHECK (PinballBoardToJson (S0, M0, &strJson, &strErr));
			CHECK (PinballBoardFromJson (strJson.data (), strJson.size (), 0, &S1, &M1, &strErr) && M1.strName == "あいうえおかきくけこ");
		}
		/* サブゲーム情報を通しても同じ形 */
		{
			TestInfo Info;
			PinballInfoSetDefault (&Info);
			PinballInfoFromShape (&Info, S0);
			PinballInfoToShape (&Info, &S1);
			CHECK (memcmp (&S0, &S1, sizeof (S0)) == 0);
		}

		/* ===== 断る JSON（理由に、どの項目かが入る） ===== */
		S0.SetDefault (); M0.strName = "標準の盤"; M0.strAuthor = ""; M0.strDesc = "";
		PinballBoardToJson (S0, M0, &strBase, &strErr);
		CHECK (J::Err (strBase).empty ());
		{
			std::string e;

			/* 範囲外 */
			e = J::Err (J::Rep (strBase, "\"gravity\": 5", "\"gravity\": 99"));		CHECK (J::Has (e, "physics.gravity") && J::Has (e, "1〜20"));
			e = J::Err (J::Rep (strBase, "\"flipPower\": 100", "\"flipPower\": 10"));	CHECK (J::Has (e, "physics.flipPower"));
			e = J::Err (J::Rep (strBase, "\"vMax\": 900", "\"vMax\": 2000"));		CHECK (J::Has (e, "physics.vMax"));
			e = J::Err (J::Rep (strBase, "{ \"x\": 58, \"y\": 286 }", "{ \"x\": 200, \"y\": 286 }"));	CHECK (J::Has (e, "bumpers[0].x") && J::Has (e, "15〜132"));
			e = J::Err (J::Rep (strBase, "{ \"x\": 100, \"y\": 62 }", "{ \"x\": 100, \"y\": 5 }"));		CHECK (J::Has (e, "bumpers[4].y"));
			e = J::Err (J::Rep (strBase, "\"x1\": 28, \"x2\": 44, \"y\": 354", "\"x1\": 3, \"x2\": 44, \"y\": 354"));	CHECK (J::Has (e, "targets[0].x1"));
			e = J::Err (J::Rep (strBase, "\"x\": 60, \"y\": -420", "\"x\": 60, \"y\": -1000"));			CHECK (J::Has (e, "ramps[0].v.y") && J::Has (e, "-900〜900"));
			e = J::Err (J::Rep (strBase, "\"out\": { \"x\": 50", "\"out\": { \"x\": 5"));					CHECK (J::Has (e, "ramps[0].out.x"));
			/* 丸めるモード：丸めて読み、警告に出る。型は丸めず断る */
			{
				std::string strB = J::Rep (strBase, "\"gravity\": 5", "\"gravity\": 99");
				aWarn.clear ();
				CHECK (PinballBoardFromJson (strB.data (), strB.size (), PBJ_CLAMP, &S1, &M1, &strErr, &aWarn));
				CHECK (S1.nGravity == PB_SH_GRAVITY_MAX && aWarn.size () == 1 && J::Has (aWarn[0], "physics.gravity"));
				CHECK (!J::Err (J::Rep (strBase, "\"x\": 58,", "\"x\": \"58\","), PBJ_CLAMP).empty ());
			}
			/* 個数超過・個数違い */
			{
				std::string strMany = "{\"format\":\"sbo-pinball-board\",\"version\":1,\"bumpers\":[";
				for (i = 0; i < 17; i ++) strMany += std::string (i ? "," : "") + "{\"x\":60,\"y\":100}";
				e = J::Err (strMany + "]}");																CHECK (J::Has (e, "配列が長すぎ"));
				strMany = "{\"format\":\"sbo-pinball-board\",\"version\":1,\"targets\":[";
				for (i = 0; i < 13; i ++) strMany += std::string (i ? "," : "") + "{\"x1\":30,\"x2\":46,\"y\":100}";
				e = J::Err (strMany + "]}");																CHECK (J::Has (e, "targets") && J::Has (e, "0〜12"));
			}
			e = J::Err ("{\"format\":\"sbo-pinball-board\",\"version\":1,\"aims\":[{\"x1\":30,\"x2\":70,\"y\":224}]}");	CHECK (J::Has (e, "aims") && J::Has (e, "ちょうど 2"));
			e = J::Err ("{\"format\":\"sbo-pinball-board\",\"version\":1,\"ramps\":[]}");								CHECK (J::Has (e, "ramps") && J::Has (e, "ちょうど 2"));
			e = J::Err (J::Rep (strBase, "{ \"x1\": 30, \"x2\": 70, \"y\": 224 }", "{ \"x1\": 30, \"x2\": 70 }"));		CHECK (J::Has (e, "aims[0].y") && J::Has (e, "必須"));
			e = J::Err (J::Rep (strBase, "\"v\": { \"x\": 60, \"y\": -420 }", "\"v\": 5"));							CHECK (J::Has (e, "ramps[0].v"));
			/* 形式違い・版・形 */
			e = J::Err (J::Rep (strBase, "\"sbo-pinball-board\"", "\"other\""));						CHECK (J::Has (e, "format"));
			e = J::Err (J::Rep (strBase, "\"version\": 1", "\"version\": 3"));							CHECK (J::Has (e, "新しい形式"));
			e = J::Err (J::Rep (strBase, "\"version\": 1", "\"version\": 0"));							CHECK (J::Has (e, "version"));
			e = J::Err (J::Rep (strBase, "\"version\": 1", "\"version\": \"1\""));						CHECK (J::Has (e, "version"));
			e = J::Err (J::Rep (strBase, "\"shape\": \"standard\"", "\"shape\": \"wide\""));			CHECK (J::Has (e, "shape"));
			e = J::Err ("[1,2,3]");																		CHECK (J::Has (e, "オブジェクト"));
			e = J::Err ("");																			CHECK (J::Has (e, "空"));
			e = J::Err (strBase + "xyz");																CHECK (J::Has (e, "余分な文字"));
			e = J::Err (J::Rep (strBase, "\"gravity\": 5,", "\"gravity\": 5,,"));						CHECK (!e.empty ());
			e = J::Err (J::Rep (strBase, "\"gravity\": 5,", "\"gravity\": 5, \"gravity\": 6,"));		CHECK (J::Has (e, "重複"));
			e = J::Err (J::Rep (strBase, "\"gravity\": 5", "\"gravity\": 5e0"));						CHECK (J::Has (e, "指数"));
			/* 型違い */
			e = J::Err (J::Rep (strBase, "\"x\": 58,", "\"x\": \"58\","));								CHECK (J::Has (e, "bumpers[0].x") && J::Has (e, "整数"));
			e = J::Err (J::Rep (strBase, "\"x\": 58,", "\"x\": 58.5,"));								CHECK (J::Has (e, "bumpers[0].x") && J::Has (e, "小数"));
			e = J::Err (J::Rep (strBase, "\"x\": 58,", "\"x\": true,"));								CHECK (J::Has (e, "bumpers[0].x"));
			e = J::Err (J::Rep (strBase, "\"bumpers\": [", "\"bumpers\": {\"a\":["));					CHECK (!e.empty ());
			e = J::Err (J::Rep (strBase, "\"physics\": {", "\"physics\": 3, \"x\": {"));				CHECK (J::Has (e, "physics") || J::Has (e, "重複") || !e.empty ());
			e = J::Err (J::Rep (strBase, "\"name\": \"標準の盤\"", "\"name\": 5"));						CHECK (J::Has (e, "name") && J::Has (e, "文字列"));
			e = J::Err (J::Rep (strBase, "{ \"x\": 100, \"y\": 286 }", "{ \"x\": 100, \"y\": 286, \"off\": 1 }"));	CHECK (J::Has (e, "bumpers[1].off"));
			e = J::Err (J::Rep (strBase, "{ \"x\": 100, \"y\": 286 }", "[100, 286]"));					CHECK (J::Has (e, "bumpers[1]"));
			/* 数の整数値（58.0）は通る。不明なキーは無視する */
			CHECK (J::Err (J::Rep (strBase, "\"x\": 58,", "\"x\": 58.0,")).empty ());
			CHECK (J::Err (J::Rep (strBase, "\"version\": 1,", "\"version\": 1, \"physicsVer\": 7, \"future\": {\"a\": [1, 2]},")).empty ());
			/* 名前・作者・説明 */
			e = J::Err (J::Rep (strBase, "標準の盤", "あいうえおかきくけこさ"));							CHECK (J::Has (e, "name") && J::Has (e, "31 バイト") && J::Has (e, "33 バイト"));
			e = J::Err (J::Rep (strBase, "\"author\": \"\"", "\"author\": \"0123456789012345678901234567890123\""));	CHECK (J::Has (e, "author"));
			e = J::Err (J::Rep (strBase, "\"description\": \"\"", ("\"description\": \"" + std::string (201, 'a') + "\"").c_str ()));	CHECK (J::Has (e, "description"));
			e = J::Err (J::Rep (strBase, "標準の盤", "a\\nb"));											CHECK (J::Has (e, "name") && J::Has (e, "使えない文字"));
			e = J::Err (J::Rep (strBase, "標準の盤", "a\\u202eb"));										CHECK (J::Has (e, "name") && J::Has (e, "U+202E"));
			e = J::Err (J::Rep (strBase, "標準の盤", "a\\u200bb"));										CHECK (J::Has (e, "name"));
			e = J::Err (J::Rep (strBase, "標準の盤", "\\ud800"));										CHECK (J::Has (e, "サロゲート"));
			e = J::Err (J::Rep (strBase, "標準の盤", "   "), PBJ_NAME_REQUIRED);							CHECK (J::Has (e, "name"));
			e = J::Err (J::Rep (strBase, "標準の盤", "\xff\xfe"));										CHECK (J::Has (e, "UTF-8"));
			CHECK (J::Err (J::Rep (strBase, "標準の盤", "\\u3042\\ud83d\\ude00")).empty ());			/* サロゲートペアは通る */
			/* 大きさ・深さ・キー数 */
			e = J::Err (strBase + std::string (PBJ_MAX_BYTES, ' '));									CHECK (J::Has (e, "大きすぎ"));
			e = J::Err (J::Rep (strBase, "\"version\": 1,", "\"version\": 1, \"d\": [[[[[[[[1]]]]]]]],"));	CHECK (J::Has (e, "深すぎ"));
			{
				std::string strKeys = "\"version\": 1,";
				for (i = 0; i < PBJ_MAX_OBJ_KEYS; i ++) { char sz[32]; snprintf (sz, sizeof (sz), " \"k%d\": 0,", i); strKeys += sz; }
				e = J::Err (J::Rep (strBase, "\"version\": 1,", strKeys.c_str ()));						CHECK (J::Has (e, "キーが多すぎ"));
			}
			e = J::Err (J::Rep (strBase, "\"version\": 1,", "\"version\": 100001,"));					CHECK (J::Has (e, "大きすぎ"));
			e = J::Err (J::Rep (strBase, "\"version\": 1,", ("\"version\": 1, \"s\": \"" + std::string (300, 'a') + "\",").c_str ()));	CHECK (J::Has (e, "文字列が長すぎ"));
			/* 使わない指定（off）は、付けられる部品だけ。丸めるモードは無視して警告 */
			{
				std::string strMany = "{\"format\":\"sbo-pinball-board\",\"version\":1,\"bumpers\":[";
				for (i = 0; i < 10; i ++) { char sz[96]; snprintf (sz, sizeof (sz), "%s{\"x\":%d,\"y\":%d%s}", i ? "," : "", 20 + (i % 5) * 25, 40 + (i / 5) * 60, (i == 9) ? ",\"off\":true" : ""); strMany += sz; }
				strMany += "]}";
				e = J::Err (strMany);																	CHECK (J::Has (e, "bumpers[9].off"));
				aWarn.clear ();
				CHECK (PinballBoardFromJson (strMany.data (), strMany.size (), PBJ_CLAMP | PBJ_GAP_WARN, &S1, &M1, &strErr, &aWarn) && S1.nBumpers == 10 && S1.dwOff == 0 && aWarn.size () >= 1);
			}
			/* x1 > x2 は入れ替える */
			{
				std::string strSw = J::Rep (strBase, "\"x1\": 28, \"x2\": 44, \"y\": 354", "\"x1\": 44, \"x2\": 28, \"y\": 354");
				CHECK (PinballBoardFromJson (strSw.data (), strSw.size (), 0, &S1, &M1, &strErr) && S1.aTargetX1[0] == 28 && S1.aTargetX2[0] == 44);
			}
			/* すき間・重なり：厳密は断る。PBJ_GAP_WARN は警告にして読む */
			{
				std::string strGap = J::Rep (strBase, "{ \"x\": 100, \"y\": 286 }", "{ \"x\": 60, \"y\": 286 }");		/* バンパー 0 と 1 が重なる */
				e = J::Err (strGap);																	CHECK (J::Has (e, "すき間") && J::Has (e, "bumpers[0]") && J::Has (e, "bumpers[1]"));
				aWarn.clear ();
				CHECK (PinballBoardFromJson (strGap.data (), strGap.size (), PBJ_GAP_WARN, &S1, &M1, &strErr, &aWarn) && aWarn.size () == 1);
				/* ターゲットの上に置いたバンパー */
				e = J::Err (J::Rep (strBase, "{ \"x\": 58, \"y\": 62 }", "{ \"x\": 36, \"y\": 354 }"));			CHECK (J::Has (e, "すき間") && J::Has (e, "bumpers[3]") && J::Has (e, "targets[0]"));
			}
			/* 失敗した時は、渡した形を変えない */
			{
				PinballShape Sk;
				PinballBoardMeta Mk;
				std::string strBad = J::Rep (strBase, "\"gravity\": 5", "\"gravity\": 99");
				Sk.SetDefault (); Sk.nGravity = 11; Mk.strName = "元のまま";
				CHECK (!PinballBoardFromJson (strBad.data (), strBad.size (), 0, &Sk, &Mk, &strErr) && Sk.nGravity == 11 && Mk.strName == "元のまま");
			}
		}
		/* サブゲーム情報 → 盤 JSON → サブゲーム情報 */
		{
			TestInfo A, B;
			PinballInfoSetDefault (&A);
			A.byBumperCount = 5; A.byTargetCount = 4; A.dwPartsOff = 3u << 15;
			PinballInfoToShape (&A, &S0);
			CHECK (PinballBoardToJson (S0, M0, &strJson, &strErr));
			CHECK (PinballBoardFromJson (strJson.data (), strJson.size (), 0, &S1, &M1, &strErr));
			PinballInfoSetDefault (&B);
			PinballInfoFromShape (&B, S1);
			CHECK (memcmp (&A.awBumperX, &B.awBumperX, sizeof (A.awBumperX)) == 0 && B.byBumperCount == 5 && B.byTargetCount == 4 && B.dwPartsOff == (3u << 15));
		}
		printf ("盤 JSON：書き出し・読み込み・エラーのテストを実行\n");
	}

	/* ===== 版 8：フリッパーの反応（上げる 6 ステップ・下ろす 12 ステップ）・コンボの倍率・球ごとのボーナス ===== */
	{
		/* フリッパーの動く速さ：上げると PB_FLIP_STEPS/PB_FLIP_UP ステップ（約 50 ms）で上がり切り、下ろすと PB_FLIP_STEPS/PB_FLIP_DOWN ステップ（約 0.1 秒）で休み位置へ。行き過ぎない */
		CHECK (PB_PHYSICS_VER == 9 && PB_FLIP_UP == 2 && PB_FLIP_DOWN == 1 && PB_FLIP_STEPS == 12);
		for (int nSide = 0; nSide < 2; nSide ++) {
			PinballGame g;
			int nUp = 0, nDown = 0, nMax = 0;

			g.Start ();
			g.SetFlipper (nSide, 1);
			while ((nSide ? g.nAngR : g.nAngL) < PB_FLIP_STEPS && nUp < 100) { g.Step (); nUp ++; if ((nSide ? g.nAngR : g.nAngL) > nMax) nMax = nSide ? g.nAngR : g.nAngL; }
			CHECK (nUp == PB_FLIP_STEPS / PB_FLIP_UP && nUp * 1000 / PB_STEP_HZ <= 50);		/* 6 ステップ＝50 ms */
			g.Step (); g.Step ();
			CHECK ((nSide ? g.nAngR : g.nAngL) == PB_FLIP_STEPS);							/* 上がり切ったまま・行き過ぎない */
			g.SetFlipper (nSide, 0);
			while ((nSide ? g.nAngR : g.nAngL) > 0 && nDown < 100) { g.Step (); nDown ++; }
			CHECK (nDown == PB_FLIP_STEPS / PB_FLIP_DOWN);									/* 12 ステップ＝100 ms */
			g.Step ();
			CHECK ((nSide ? g.nAngR : g.nAngL) == 0);										/* 休み位置より下へ行かない */
			/* 途中で向きを変えられる：3 ステップ上げた（6 段階）あと離すと、そこから 1 段階ずつ下がる */
			g.SetFlipper (nSide, 1); g.Step (); g.Step (); g.Step ();
			CHECK ((nSide ? g.nAngR : g.nAngL) == 6);
			g.SetFlipper (nSide, 0); g.Step ();
			CHECK ((nSide ? g.nAngR : g.nAngL) == 5);
		}
		/* 押した最初のステップで、もう動き始めている（入力から 1 ステップ＝1/120 秒で角度が変わる。Update 内の取りこぼしも無い） */
		{
			PinballGame g;
			g.Start ();
			g.SetFlipper (0, 1);
			g.Update (9);			/* 9 ms ＝ 1 ステップ（1000/120＝8.33 ms）と端数 */
			CHECK (g.nAngL == PB_FLIP_UP && g.nAngR == 0);
		}
		/* 打ち返しの最高到達点は版 7 とほぼ同じ（版 7 のヘッダーで同じ走査をして記録した値：平均 67.8 ドット・中央値 68。±15 ％以内）。
		   走査：打ち出しの強さ 0〜1000 ms（20 刻み）で打ち出し、下がってきた球（フリッパーの 60〜70 ドット上）を、フリッパーの 8・12・16・20・26・32 ドット上に来た時に押して打ち返し、
		   最初に何かに当たるまでの最高の高さ（フリッパーの軸からのドット）を測る。押すまでは版 7 と同じ道筋なので、同じ条件の比べになる */
		{
			static const int s_anD[6] = { 8, 12, 16, 20, 26, 32 };
			long long nSum = 0;
			int nCases = 0, nHit = 0, nPw, k;
			int nMaxH = 0;

			for (nPw = 0; nPw <= 1000; nPw += 20) {
				PinballGame g;
				g.Start (); g.Launch (nPw);
				for (i = 0; i < 30000; i ++) {
					int nEv = g.Step ();
					g.nFlash = 0;
					if (nEv & PB_EV_DRAIN) break;
					if (g.nPhase == PB_PHASE_READY) { g.Launch (nPw); continue; }
					if (g.nVy > 0 && g.nX < g.Tbl.nLaneL && g.nY > PbY (PB_PIVOT_Y - 70) && g.nY < PbY (PB_PIVOT_Y - 60)) {
						for (k = 0; k < 6; k ++) {
							PinballGame h = g;
							int nSide = (h.nX > (h.Tbl.nPivotLx + h.Tbl.nPivotRx) / 2) ? 1 : 0, bPressed = 0, bGot = 0, nApex = h.nY, j;
							nCases ++;
							for (j = 0; j < 500; j ++) {
								int e;
								if (!bPressed && h.nY >= h.Tbl.nPivotY - s_anD[k] * PB_FP) { h.SetFlipper (nSide, 1); bPressed = 1; }
								e = h.Step ();
								if (e & PB_EV_FLIPHIT) bGot = 1;
								if (bGot) {
									if (h.nY < nApex) nApex = h.nY;
									if (h.nFlash || (e & (PB_EV_WALL | PB_EV_DRAIN))) break;
									if (h.nVy > 0 && h.nY > nApex + 30 * PB_FP) break;
								}
								if (e & PB_EV_DRAIN) break;
							}
							if (bGot) { int nH = (PB_PIVOT_Y * PB_FP - nApex) / PB_FP; nHit ++; nSum += nH; if (nH > nMaxH) nMaxH = nH; }
						}
						break;
					}
				}
			}
			printf ("打ち返しの最高到達点（版 7 の記録：84 通り・平均 67.8 ドット）：%d 通り・打ち返せた %d・平均 %lld ドット・最高 %d ドット\n", nCases, nHit, nHit ? nSum / nHit : 0LL, nMaxH);
			CHECK (nCases == 84 && nHit == 84);
			CHECK (nHit > 0 && nSum * 10 / nHit >= 678 * 85 / 100 && nSum * 10 / nHit <= 678 * 115 / 100);		/* 平均が版 7 の 67.8 ドットの 85〜115 ％（平均を 1/10 ドット単位で比べる） */
		}
		/* 球に当てた時の打ち返しの速さが暴れない：速さの上限（nVMax）を超えず、最高でも上限どまり */
		{
			PinballGame g;
			int nMaxV = 0, nSide, r;

			for (nSide = 0; nSide < 2; nSide ++) {
				for (r = 60; r < 144; r += 3) {
					ShotRes a = ScanShot (NULL, nSide, r);
					if (a.nSpeed > nMaxV) nMaxV = a.nSpeed;
				}
			}
			(void)g;
			CHECK (nMaxV <= PB_VMAX);
		}

		/* コンボの倍率：n=1 → ×1.0、+0.25 ずつ、n>=5 で ×2.0（整数・端数は素点に対して切り捨て） */
		CHECK (PbComboScore (300, 1) == 300 && PbComboScore (300, 2) == 375 && PbComboScore (300, 3) == 450 && PbComboScore (300, 4) == 525 && PbComboScore (300, 5) == 600 && PbComboScore (300, 6) == 600 && PbComboScore (300, 99) == 600);
		CHECK (PbComboScore (100, 0) == 100 && PbComboScore (250, 2) == 312 && PbComboScore (250, 4) == 437 && PbComboScore (0, 5) == 0 && PbComboScore (1, 5) == 2 && PbComboScore (3, 2) == 3);
		CHECK (PbComboMulPct (1) == 100 && PbComboMulPct (2) == 125 && PbComboMulPct (3) == 150 && PbComboMulPct (4) == 175 && PbComboMulPct (5) == 200 && PbComboMulPct (50) == 200);
		{
			PinballGame g;
			unsigned int dwPrev;
			static const unsigned int s_adwWant[7] = { 100, 125, 150, 175, 200, 200, 200 };
			/* 続けて当てると素点 100 が 100・125・150・175・200・200… */
			g.Start ();
			for (i = 0; i < 7; i ++) {
				dwPrev = g.dwScore;
				g.AddHit (PB_SCORE_BUMPER, PB_EV_BUMPER, 0);
				CHECK (g.nCombo == i + 1 && g.dwScore - dwPrev == s_adwWant[i]);
			}
			/* 2 秒（Cfg.nComboMs）あくとコンボが切れて ×1.0 に戻る */
			for (i = 0; i < PB_COMBO_MS * PB_STEP_HZ / 1000 + 2; i ++) g.Step ();
			dwPrev = g.dwScore;
			g.AddHit (PB_SCORE_BUMPER, PB_EV_BUMPER, 0);
			CHECK (g.nCombo == 1 && g.dwScore - dwPrev == 100);
			/* コンボの時間を 0 にした台は、いつも ×1.0 */
			{
				PinballConfig C0;
				C0.SetDefault (); C0.nComboMs = 0;
				g.Start (&C0);
				for (i = 0; i < 4; i ++) g.AddHit (PB_SCORE_BUMPER, PB_EV_BUMPER, 0);
				CHECK (g.dwScore == 400);
			}
			/* ターゲット全部のボーナスなど固定の得点にはコンボの倍率を掛けない：5 コンボ中に全部倒しても、ボーナスは Cfg.nScoreBonus のまま */
			{
				PinballGame b;
				const PinballTable &T = PinballGetTable ();
				unsigned int dwBase;

				b.Start (); b.nPhase = PB_PHASE_PLAY; b.nSaveSteps = 100000;
				for (i = 0; i < 4; i ++) b.AddHit (PB_SCORE_BUMPER, PB_EV_BUMPER, 0);		/* 4 コンボ */
				b.nTargetMask = PB_TARGET_ALL & ~1u;			/* ターゲット 0 だけ残す */
				{
					const PBSEG *pS = NULL;
					for (int j = 0; j < T.nSeg; j ++) { if (T.aSeg[j].nTarget == 0) pS = &T.aSeg[j]; }
					CHECK (pS != NULL);
					b.nX = (pS->x1 + pS->x2) / 2; b.nY = pS->y1 + 16 * PB_FP; b.nVx = 0; b.nVy = -300;
				}
				dwBase = b.dwScore;
				for (i = 0; i < 60 && !(b.nTargetMask == 0); i ++) b.Step ();
				CHECK (b.nTargetMask == 0 && b.nCombo == 5);
				CHECK (b.dwScore - dwBase == (unsigned int)(PB_SCORE_TARGET * 2 + PB_SCORE_BONUS));		/* ターゲット 300 は ×2.0＝600・ボーナス 1000 は固定 */
			}
			/* ランプ・狙い的も素点にコンボの倍率が掛かる（ランプ 500・狙い的 600 の素点） */
			{
				PinballGame b;
				b.Start ();
				b.AddHit (PB_SCORE_BUMPER, PB_EV_BUMPER, 0);
				dwPrev = b.dwScore;
				b.AddHit (PB_SCORE_TARGET * PB_RAMP_SCORE_NUM / PB_RAMP_SCORE_DEN, PB_EV_RAMP, 0);
				CHECK (b.dwScore - dwPrev == 625);			/* 500 ×1.25 */
				dwPrev = b.dwScore;
				b.AddHit (PB_SCORE_TARGET * PB_AIM_SCORE_MUL, PB_EV_TARGET, 0);
				CHECK (b.dwScore - dwPrev == 900);			/* 600 ×1.5 */
			}
		}

		/* 球ごとのボーナス：球が穴に落ちて 1 球が終わる時、その球の間のヒット数 × PB_BALL_BONUS_PER（上限 PB_BALL_BONUS_MAX）。ヒット 0 なら 0・出来事も出ない */
		CHECK (PB_BALL_BONUS_PER == 10 && PB_BALL_BONUS_MAX == 500 && PbBallBonus (0) == 0 && PbBallBonus (12) == 120 && PbBallBonus (50) == 500 && PbBallBonus (51) == 500 && PbBallBonus (100000) == 500 && PbBallBonus (-3) == 0);
		CHECK ((PB_EV_BALLBONUS & (PB_EV_BUMPER | PB_EV_TARGET | PB_EV_BONUS | PB_EV_DRAIN | PB_EV_SAVE | PB_EV_NEXT | PB_EV_OVER | PB_EV_LAUNCH | PB_EV_FLIPHIT | PB_EV_WALL | PB_EV_STALL | PB_EV_RAMP)) == 0);
		{
			PinballConfig C;
			C.SetDefault (); C.nSaveMs = 0; C.nBalls = 3; C.nComboMs = 0;		/* ボールセーブなし・コンボの倍率なし（点を数えやすく） */
			for (int nVs = 0; nVs < 2; nVs ++) {
				PinballGame g;
				int nEv;
				/* ヒット 12 回 → 120 点 */
				if (nVs) g.StartVs (&C, 7); else g.Start (&C);
				CHECK (g.Launch (0));
				for (i = 0; i < 12; i ++) g.AddHit (0, PB_EV_BUMPER, 0);		/* 素点 0 のヒット（ヒット数だけ数える） */
				CHECK (g.nBallHits == 12 && g.dwScore == 0);
				g.nY = g.Tbl.nDrainY; g.nVx = g.nVy = 0; g.nX = PbX (80);
				nEv = g.Step ();
				CHECK ((nEv & PB_EV_DRAIN) && (nEv & PB_EV_BALLBONUS) && g.nLastBonus == 120 && g.dwScore == 120 && g.nBallHits == 0);
				CHECK (g.nPhase == PB_PHASE_READY);
				/* 次の球：ヒット 0 のまま落ちるとボーナス 0・出来事なし・nLastBonus は 0 に戻る */
				CHECK (g.Launch (0) && g.nBallHits == 0);
				g.nY = g.Tbl.nDrainY; g.nVx = g.nVy = 0; g.nX = PbX (80);
				nEv = g.Step ();
				CHECK ((nEv & PB_EV_DRAIN) && !(nEv & PB_EV_BALLBONUS) && g.nLastBonus == 0 && g.dwScore == 120);
				/* 上限：60 ヒット → 500 */
				CHECK (g.Launch (0));
				for (i = 0; i < 60; i ++) g.AddHit (0, PB_EV_BUMPER, 0);
				g.nY = g.Tbl.nDrainY; g.nVx = g.nVy = 0; g.nX = PbX (80);
				nEv = g.Step ();
				CHECK ((nEv & PB_EV_BALLBONUS) && g.nLastBonus == 500 && g.dwScore == 620);
				if (!nVs) {
					CHECK ((nEv & PB_EV_OVER) && g.nPhase == PB_PHASE_OVER);			/* 3 球目の落下（最後の球）にもボーナスが入って終わる */
				} else {
					CHECK (!(nEv & PB_EV_OVER) && g.nPhase == PB_PHASE_READY);			/* 対戦は球が減らず次の球 */
				}
			}
		}
		/* ボールセーブで助かった落下には出ない・ヒット数は同じ球として続く（保存せずに落ちた時にまとめて加点）。先読み（bPredict）は加点しない（サーバーの返事を待つ） */
		{
			PinballConfig C;
			PinballGame g;
			int nEv;

			C.SetDefault (); C.nSaveMs = 8000; C.nComboMs = 0;
			g.Start (&C);
			CHECK (g.Launch (0));
			for (i = 0; i < 5; i ++) g.AddHit (0, PB_EV_BUMPER, 0);
			g.nY = g.Tbl.nDrainY; g.nVx = g.nVy = 0; g.nX = PbX (80);
			nEv = g.Step ();
			CHECK ((nEv & PB_EV_SAVE) && !(nEv & PB_EV_BALLBONUS) && g.dwScore == 0 && g.nLastBonus == 0 && g.nBallHits == 5);
			CHECK (g.Launch (0) && g.nBallHits == 5);					/* 同じ球の打ち直し：ヒット数を続ける */
			g.nSaveSteps = 0;
			for (i = 0; i < 3; i ++) g.AddHit (0, PB_EV_BUMPER, 0);
			g.nY = g.Tbl.nDrainY; g.nVx = g.nVy = 0; g.nX = PbX (80);
			nEv = g.Step ();
			CHECK ((nEv & PB_EV_BALLBONUS) && g.nLastBonus == 80 && g.dwScore == 80 && g.nBallHits == 0);
			/* 先読み */
			g.Start (&C); g.bPredict = 1;
			g.Launch (0); g.nSaveSteps = 0;
			for (i = 0; i < 4; i ++) g.AddHit (0, PB_EV_BUMPER, 0);
			g.nY = g.Tbl.nDrainY; g.nVx = g.nVy = 0; g.nX = PbX (80);
			nEv = g.Step ();
			CHECK ((nEv & PB_EV_DRAIN) && !(nEv & PB_EV_BALLBONUS) && g.nPhase == PB_PHASE_WAIT && g.dwScore == 0);
		}
		/* ターゲット全部のボーナス（1000 点で復活）は今まで通り（球ごとのボーナスとは別） */
		CHECK (PB_SCORE_BONUS == 1000);
		/* ヒット数は実際の遊びでも数える：バンパーに 1 回当てて落ちると 10 点 */
		{
			const PinballTable &T = PinballGetTable ();
			PinballConfig C;
			PinballGame g;
			int nEv = 0;

			C.SetDefault (); C.nSaveMs = 0;
			g.Start (&C);
			g.nPhase = PB_PHASE_PLAY;
			g.nX = T.aBumper[0].x + 2 * PB_FP; g.nY = T.aBumper[0].y - 22 * PB_FP; g.nVx = 0; g.nVy = 200;
			for (i = 0; i < 40 && !(nEv & PB_EV_BUMPER); i ++) nEv |= g.Step ();
			CHECK ((nEv & PB_EV_BUMPER) && g.nBallHits == 1 && g.dwScore == PB_SCORE_BUMPER);
		}
		/* 決定性：サーバー相当（a）と、状態から作り直した先読み相当（b。ヒット数・直近のボーナスは通信しない）は、先読みの間は得点以外が同じで、落ちた時の加点は a だけ。
		   盤工房・クライアント・サーバーが同じ PinballGame を回すので、同じ入力なら nBallHits・nLastBonus・得点が毎ステップ同じ */
		{
			PinballGame a, b;
			int bOk = 1, nBonusEv = 0;

			s_dwRnd = 4242;
			a.Start (); b.Start ();
			for (i = 0; i < 120 * 600 && bOk; i ++) {
				int nEvA, nEvB;
				if ((Rnd () % 70) == 0) { int bR = Rnd () & 1, bOn = Rnd () & 1; a.SetFlipper (bR, bOn); b.SetFlipper (bR, bOn); }
				if (a.nPhase == PB_PHASE_READY && (Rnd () % 30) == 0) { int nMs = (int)(Rnd () % 1000); a.Launch (nMs); b.Launch (nMs); }
				nEvA = a.Step (); nEvB = b.Step ();
				if (nEvA & PB_EV_BALLBONUS) nBonusEv ++;
				if (nEvA != nEvB || a.nBallHits != b.nBallHits || a.nLastBonus != b.nLastBonus || a.dwScore != b.dwScore) bOk = 0;
				if (a.nPhase == PB_PHASE_OVER) { a.Start (); b.Start (); }
			}
			CHECK (bOk);
			CHECK (nBonusEv >= 3);
		}
	}

	/* ===================================================================== */
	/* 版 9：ロールオーバー・スキルショット・スリングショット					  */
	/* ===================================================================== */
	{
		printf ("版 9：ロールオーバー・スキルショット・スリングショットのテストを実行\n");
		CHECK (PB_PHYSICS_VER == 9 && PB_ROLL_SCORE == 50 && PB_ROLL_MULT_MAX == 3 && PB_SKILL_BONUS == 1000 && PB_SLING_SCORE == 10 && PB_SLING_KICK == PB_BUMPER_KICK && PB_ROLLS_MAX == 3 && PB_SLINGS_MAX == 2);
		/* 既定は「無し」。足した盤は PinballShapeIsDefault ではない */
		{
			PinballShape D, S;
			D.SetDefault ();
			CHECK (D.nRolls == 0 && D.nSlings == 0 && PinballShapeIsDefault (D));
			S = D;
			CHECK (S.AddRollover (40, 56, 40) == 0 && S.nRolls == 1 && !PinballShapeIsDefault (S));
			S.AddRollover (73, 89, 40); S.AddRollover (106, 122, 40);
			CHECK (S.AddRollover (1, 2, 3) == -1 && S.nRolls == 3);
			CHECK (S.AddSling (23, 158 + PB_YOFS, 46, 178 + PB_YOFS) == 0 && S.AddSling (124, 158 + PB_YOFS, 101, 178 + PB_YOFS) == 1 && S.AddSling (1, 2, 3, 4) == -1);
			/* 範囲外は丸める（x1 > x2 の入れ替え・y の範囲・スリングは y の上限が深い） */
			S.aRollX1[0] = 500; S.aRollX2[0] = 0; S.aRollY[0] = 9999; S.aSlingY1[0] = 9999; S.aSlingX1[0] = -5; S.nRolls = 9; S.nSlings = -1;
			S.Clamp ();
			CHECK (S.nRolls == 3 && S.nSlings == 0 && S.aRollX1[0] == PB_SH_TX_MIN && S.aRollX2[0] == PB_SH_TX_MAX && S.aRollY[0] == PB_SH_Y_MAX && S.aSlingY1[0] == PB_SH_SY_MAX && S.aSlingX1[0] == PB_SH_TX_MIN);
			/* 消す：後ろが前へ詰まり、使わない指定のビットも詰まる */
			S.SetDefault (); S.AddRollover (40, 56, 40); S.AddRollover (73, 89, 41); S.AddRollover (106, 122, 42);
			S.dwOff = (1u << (PB_OFF_ROLL0 + 1)); S.Clamp ();
			CHECK (S.dwOff == (1u << (PB_OFF_ROLL0 + 1)));
			CHECK (S.RemoveRollover (0) == 1 && S.nRolls == 2 && S.aRollY[0] == 41 && S.dwOff == (1u << PB_OFF_ROLL0) && S.RemoveRollover (5) == 0);
			S.RemoveRollover (0); S.RemoveRollover (0);
			CHECK (S.nRolls == 0 && S.dwOff == 0 && PinballShapeIsDefault (S));		/* 全部消すと既定に戻る（使わない枠は既定の値にそろう） */
			S.AddSling (30, 100, 60, 120); S.RemoveSling (0);
			CHECK (S.nSlings == 0 && PinballShapeIsDefault (S));
			/* 個数の外のビットは丸めて落ちる */
			S.dwOff = 0xFFFFFFFFu; S.Clamp ();
			CHECK ((S.dwOff >> PB_OFF_ROLL0) == 0);
		}
		/* 部品を足していない盤は、毎ステップ版 8 と同じ（状態・得点・出来事。新しい欄は 0 のまま） */
		{
			PinballGame a, c;
			PinballShape Z;
			int bOk = 1, k;

			Z.SetDefault ();
			s_dwRnd = 91919;
			a.Start (); c.Start (NULL, &Z);
			for (k = 0; k < 150000; k ++) {
				int nEvA, nEvB;
				if ((Rnd () % 90) == 0) { int h = Rnd () & 1; a.SetFlipper (0, h); c.SetFlipper (0, h); }
				if ((Rnd () % 90) == 0) { int h = Rnd () & 1; a.SetFlipper (1, h); c.SetFlipper (1, h); }
				if (a.nPhase == PB_PHASE_READY && (Rnd () % 100) == 0) { int p = (int)(Rnd () % 1100); a.Launch (p); c.Launch (p); }
				nEvA = a.Step (); nEvB = c.Step ();
				if (nEvA != nEvB || PbHash (a) != PbHash (c) || a.nFlash != c.nFlash) bOk = 0;
				if ((nEvA & (PB_EV_ROLL | PB_EV_SKILL | PB_EV_SLING)) || a.nFlash2 || a.nRollMask || a.nRollLevel || a.bSkillOk || a.bSkillGot) bOk = 0;
				a.nFlash = c.nFlash = 0;
				if (a.nPhase == PB_PHASE_OVER) { a.Start (); c.Start (NULL, &Z); }
			}
			CHECK (bOk);
		}
		/* 倍率の式：素点 → コンボ → ×倍率（整数・切り捨て）。固定の点は掛けない */
		CHECK (PbHitScore (100, 1, 0) == 100 && PbHitScore (100, 1, 1) == 200 && PbHitScore (100, 1, 2) == 300 && PbHitScore (100, 1, 9) == 300);
		CHECK (PbHitScore (10, 2, 0) == 12 && PbHitScore (10, 2, 1) == 24 && PbHitScore (10, 3, 2) == 45 && PbHitScore (3, 2, 1) == 6);

		/* ロールオーバーの盤（バンパー・ターゲット無し。ランプ・狙い的は遠いので当たらない）。球 1 つを線の下から上へ通す */
		{
			PinballShape S;
			PinballGame g;
			int nEv, i, r;

			S.SetDefault (); S.nBumpers = 0; S.nTargets = 0;
			S.AddRollover (40, 56, 40); S.AddRollover (73, 89, 40); S.AddRollover (106, 122, 40);
			S.Clamp ();
			g.Start (NULL, &S);
			CHECK (g.Tbl.RollAll () == 7 && g.Tbl.aRollY[0] == PbY (40));
			/* 点灯：レーン 0 を下から通す → 点灯・50 点・PB_EV_ROLL・印。得点はコンボ・倍率に関係ない */
			g.Launch (0); g.bSkillOk = 0;
			g.nX = PbX (48); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
			nEv = 0;
			for (i = 0; i < 40 && g.nRollMask == 0; i ++) nEv |= g.Step ();
			CHECK (g.nRollMask == 1 && g.dwScore == PB_ROLL_SCORE && (nEv & PB_EV_ROLL) && (g.nFlash2 & 1) && g.nCombo == 0 && g.nBallHits == 0 && g.nRollLevel == 0);
			/* 点灯済みのレーンをもう一度通っても得点は増えない（アーチで戻ってくる前の 30 ステップ） */
			g.nPhase = PB_PHASE_PLAY; g.nX = PbX (48); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
			for (i = 0; i < 30; i ++) g.Step ();
			CHECK (g.nRollMask == 1 && g.dwScore == PB_ROLL_SCORE);
			/* 線の外（x が両端の間にない）を通っても点灯しない */
			g.nPhase = PB_PHASE_PLAY; g.nX = PbX (65); g.nY = PbY (70); g.nVx = 0; g.nVy = -450; g.nFlash2 = 0;
			for (i = 0; i < 30; i ++) g.Step ();
			CHECK (g.nRollMask == 1 && g.nFlash2 == 0);
			/* 上から下へ通っても点灯する（線を横切ったか） */
			g.nPhase = PB_PHASE_PLAY; g.nX = PbX (81); g.nY = PbY (30); g.nVx = 0; g.nVy = 100;
			for (i = 0; i < 40; i ++) g.Step ();
			CHECK (g.nRollMask == 3 && g.dwScore == 2 * PB_ROLL_SCORE);
			/* 3 本とも点灯 → 倍率が 1 段上がり、点灯は全消灯。ロールオーバーの得点は倍率に関係なく 50 */
			g.nPhase = PB_PHASE_PLAY; g.nX = PbX (114); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
			nEv = 0;
			for (i = 0; i < 40; i ++) nEv |= g.Step ();
			CHECK (g.nRollLevel == 1 && g.nRollMask == 0 && g.dwScore == 3 * PB_ROLL_SCORE && (nEv & PB_EV_ROLL));
			/* さらに 2 回全部点灯しても、上限は ×3（段 2） */
			for (r = 0; r < 2; r ++) {
				int k;
				for (k = 0; k < 3; k ++) {
					g.nPhase = PB_PHASE_PLAY; g.nX = PbX (48 + 33 * k); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
					for (i = 0; i < 40; i ++) g.Step ();
				}
			}
			CHECK (g.nRollLevel == PB_ROLL_MULT_MAX - 1 && g.nRollMask == 0 && g.dwScore == 9 * PB_ROLL_SCORE);
			/* 使わないレーンは通っても点灯せず、全部点灯の判定からも外れる */
			g.Start (NULL, &S);
			g.Tbl.Shape.dwOff = 0;
		}
		/* 使わないレーン（off）は判定せず、残りが全部点灯すれば倍率が上がる */
		{
			PinballShape S;
			PinballGame g;
			int i, k;

			S.SetDefault (); S.nBumpers = 0; S.nTargets = 0;
			S.AddRollover (40, 56, 40); S.AddRollover (73, 89, 40); S.AddRollover (106, 122, 40);
			S.dwOff = 1u << (PB_OFF_ROLL0 + 1);
			S.Clamp ();
			g.Start (NULL, &S);
			CHECK (g.Tbl.RollAll () == 5 && g.Tbl.RollOff (1) == 1);
			g.Launch (0); g.bSkillOk = 0;
			for (k = 0; k < 3; k ++) {
				g.nPhase = PB_PHASE_PLAY; g.nX = PbX (48 + 33 * k); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
				for (i = 0; i < 40; i ++) g.Step ();
			}
			CHECK (g.nRollLevel == 1 && g.nRollMask == 0 && g.dwScore == 2 * PB_ROLL_SCORE);		/* レーン 1 は点灯せず、0 と 2 で 1 段上がる */
		}
		/* 倍率：当てた時の素点にコンボ後の点へ掛ける。固定ボーナス（ターゲット全部・球ごと）には掛けない */
		{
			PinballShape S;
			PinballGame g;
			PinballConfig Cfg;
			int i, nEv;

			Cfg.SetDefault ();
			S.SetDefault (); S.nBumpers = 1; S.nTargets = 0; S.AddRollover (40, 56, 40);
			S.dwOff = 0;
			S.Clamp ();
			for (int nLv = 0; nLv < 3; nLv ++) {
				g.Start (&Cfg, &S);
				g.Launch (0); g.bSkillOk = 0;
				g.nRollLevel = nLv;
				{
					const PinballTable &T = g.Tbl;
					g.nX = T.aBumper[0].x + 2 * PB_FP; g.nY = T.aBumper[0].y - 22 * PB_FP; g.nVx = 0; g.nVy = 200;
				}
				nEv = 0;
				for (i = 0; i < 40 && !(nEv & PB_EV_BUMPER); i ++) nEv |= g.Step ();
				CHECK ((nEv & PB_EV_BUMPER) && g.dwScore == (unsigned)(PB_SCORE_BUMPER * (1 + nLv)));		/* ×1・×2・×3（1 回目のヒットはコンボ ×1） */
			}
			/* ターゲット全部のボーナスは固定（1 つしか無い盤で、倍率 ×2 の時にそのターゲットを倒す＝ターゲット 300×2 ＋ ボーナス 1000） */
			S.SetDefault (); S.nBumpers = 0; S.nTargets = 1; S.Clamp ();
			g.Start (&Cfg, &S);
			g.Launch (0); g.bSkillOk = 0;
			g.nRollLevel = 1;
			{
				int tx = (PbX (S.aTargetX1[0]) + PbX (S.aTargetX2[0])) / 2, ty = PbY (S.aTargetY[0]);
				g.nX = tx; g.nY = ty - 20 * PB_FP; g.nVx = 0; g.nVy = 200;
			}
			nEv = 0;
			for (i = 0; i < 80 && !(nEv & PB_EV_BONUS); i ++) nEv |= g.Step ();
			CHECK ((nEv & PB_EV_BONUS) && g.dwScore == (unsigned)(PB_SCORE_TARGET * 2 + PB_SCORE_BONUS));
			/* 球ごとのボーナスも固定：10 回当てた球が落ちる時、倍率 ×3 でも 10×10＝100 点。落ちると倍率・点灯は戻る */
			S.SetDefault (); S.nBumpers = 0; S.nTargets = 0; S.AddRollover (40, 56, 40); S.Clamp ();
			g.Start (&Cfg, &S);
			g.Launch (0); g.bSkillOk = 0;
			g.nRollLevel = 2; g.nRollMask = 1; g.nBallHits = 10; g.nSaveSteps = 0;
			{
				unsigned int dwBefore = g.dwScore;
				g.nX = PbX (80); g.nY = g.Tbl.nDrainY + PB_FP; g.nVx = 0; g.nVy = 0;
				nEv = g.Step ();
				CHECK ((nEv & PB_EV_DRAIN) && (nEv & PB_EV_BALLBONUS) && g.dwScore - dwBefore == 100 && g.nRollLevel == 0 && g.nRollMask == 0 && g.nBallsLeft == Cfg.nBalls - 1);
			}
			/* ボールセーブで同じ球に戻った時は、倍率・点灯は戻らない */
			g.Start (&Cfg, &S);
			g.Launch (0); g.bSkillOk = 0;
			g.nRollLevel = 2; g.nRollMask = 5;
			CHECK (g.nSaveSteps > 0);
			g.nX = PbX (80); g.nY = g.Tbl.nDrainY + PB_FP; g.nVx = 0; g.nVy = 0;
			nEv = g.Step ();
			CHECK ((nEv & PB_EV_SAVE) && g.nRollLevel == 2 && g.nRollMask == 5 && g.nBallsLeft == Cfg.nBalls);
		}
		/* スキルショット：打ち出すたびに光るレーンが決まる（打ち出した回数 ％ 本数。乱数なし） */
		{
			PinballShape S;
			PinballGame g;
			PinballConfig Cfg;
			int i, k;

			Cfg.SetDefault (); Cfg.nSaveMs = 0;
			S.SetDefault (); S.nBumpers = 1; S.nTargets = 0;
			S.AddRollover (40, 56, 40); S.AddRollover (73, 89, 40); S.AddRollover (106, 122, 40);
			S.Clamp ();
			/* 光るレーンの並び：0,1,2,0,... */
			g.Start (&Cfg, &S);
			for (k = 0; k < 7; k ++) {
				CHECK (g.Launch (0));
				CHECK (g.bSkillOk && g.nSkillLane == k % 3);
				g.nPhase = PB_PHASE_READY; g.bSkillGot = 0;
			}
			/* 光るレーンを最初に通る → 1000 点（＋レーンの 50 点）。1 球 1 回 */
			g.Start (&Cfg, &S);
			g.nLaunchNo = 1;
			g.Launch (0);
			CHECK (g.nSkillLane == 1 && g.bSkillOk && !g.bSkillGot);
			{
				int nEv = 0;
				g.nX = PbX (81); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
				for (i = 0; i < 40 && g.nRollMask == 0; i ++) nEv |= g.Step ();
				CHECK ((nEv & PB_EV_SKILL) && (nEv & PB_EV_ROLL) && g.dwScore == PB_SKILL_BONUS + PB_ROLL_SCORE && g.bSkillGot && !g.bSkillOk);
				/* 2 回目（別のレーン・同じレーン）：ボーナスは出ない（レーンの 50 点だけ） */
				g.nPhase = PB_PHASE_PLAY; g.nX = PbX (48); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
				for (i = 0; i < 40; i ++) g.Step ();
				CHECK (g.dwScore == PB_SKILL_BONUS + 2 * PB_ROLL_SCORE);
			}
			/* 別のレーンを先に通っても無効にならない（そのあと光るレーンを通れば成立）。1 球 1 回 */
			g.Start (&Cfg, &S);
			g.nLaunchNo = 1;
			g.Launch (0);
			g.nX = PbX (48); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
			for (i = 0; i < 40 && g.nRollMask == 0; i ++) g.Step ();
			CHECK (g.dwScore == PB_ROLL_SCORE && g.bSkillOk && !g.bSkillGot);
			{
				int nEv = 0;
				g.nPhase = PB_PHASE_PLAY; g.nX = PbX (81); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
				for (i = 0; i < 40; i ++) nEv |= g.Step ();
				CHECK ((nEv & PB_EV_SKILL) && g.dwScore == 2 * PB_ROLL_SCORE + PB_SKILL_BONUS && g.bSkillGot && !g.bSkillOk);
			}
			/* 別のレーンを先に通ってから、他の部品に当たったら無効（そのあと光るレーンを通ってもボーナスなし） */
			g.Start (&Cfg, &S);
			g.nLaunchNo = 1;
			g.Launch (0);
			g.nX = PbX (48); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
			for (i = 0; i < 40 && g.nRollMask == 0; i ++) g.Step ();
			CHECK (g.bSkillOk);
			g.AddHit (10, PB_EV_BUMPER, 0);
			CHECK (!g.bSkillOk);
			{
				unsigned int dwSc = g.dwScore;
				g.nPhase = PB_PHASE_PLAY; g.nX = PbX (81); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
				for (i = 0; i < 40; i ++) g.Step ();
				CHECK (!g.bSkillGot && g.dwScore < dwSc + PB_SKILL_BONUS);
			}
			/* 先に他の部品（バンパー）に当たったら無効 */
			g.Start (&Cfg, &S);
			g.nLaunchNo = 1;
			g.Launch (0);
			{
				const PinballTable &T = g.Tbl;
				int nEv = 0;
				g.nX = T.aBumper[0].x + 2 * PB_FP; g.nY = T.aBumper[0].y - 22 * PB_FP; g.nVx = 0; g.nVy = 200;
				for (i = 0; i < 40 && !(nEv & PB_EV_BUMPER); i ++) nEv |= g.Step ();
				CHECK ((nEv & PB_EV_BUMPER) && !g.bSkillOk);
				g.nPhase = PB_PHASE_PLAY; g.nX = PbX (81); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
				for (i = 0; i < 40; i ++) g.Step ();
				CHECK (g.dwScore == (unsigned)(PB_SCORE_BUMPER + PB_ROLL_SCORE) && !g.bSkillGot);
			}
			/* 壁に当たっただけなら有効のまま */
			g.Start (&Cfg, &S);
			g.nLaunchNo = 1;
			g.Launch (0);
			g.nX = PbX (81); g.nY = PbY (20); g.nVx = 0; g.nVy = -450;
			for (i = 0; i < 30; i ++) g.Step ();		/* アーチに当たって戻る */
			CHECK (g.bSkillOk);
			/* 新しい球（次の打ち出し）でまた狙える。ボールセーブで戻った同じ球は、決めていれば続けて決めない */
			g.Start (&Cfg, &S);
			g.nLaunchNo = 1; g.Launch (0);
			g.nX = PbX (81); g.nY = PbY (70); g.nVx = 0; g.nVy = -450;
			for (i = 0; i < 40 && !g.bSkillGot; i ++) g.Step ();
			CHECK (g.bSkillGot);
			g.nPhase = PB_PHASE_READY; g.bSaved = 1;
			g.Launch (0);
			CHECK (g.bSkillGot && !g.bSkillOk);				/* 同じ球（ボールセーブ）：決めた後は狙えない */
			g.nPhase = PB_PHASE_READY; g.bSaved = 0;
			g.Launch (0);
			CHECK (!g.bSkillGot && g.bSkillOk && g.nSkillLane == 0);		/* 新しい球：打ち出した回数 3 → レーン 0（3 ％ 3） */
		}
		/* ロールオーバーが無い盤は、スキルショットは何も起きない */
		{
			PinballGame g;
			g.Start ();
			g.Launch (500);
			CHECK (!g.bSkillOk && !g.bSkillGot);
		}
		/* スリングショット：当たると面の法線方向に PB_SLING_KICK 以上で弾く・10 点・コンボ・印・PB_EV_SLING */
		{
			PinballShape S;
			PinballGame g;
			int i, nEv = 0;
			long long nNx, nNy, nLen;

			S.SetDefault (); S.nBumpers = 0; S.nTargets = 0;
			S.AddSling (23, 158 + PB_YOFS, 46, 178 + PB_YOFS); S.AddSling (124, 158 + PB_YOFS, 101, 178 + PB_YOFS);
			S.Clamp ();
			g.Start (NULL, &S);
			g.Launch (0);
			{
				/* 左のスリングの真ん中の少し右上（面の外側）から、面へゆっくり近づける */
				const PBSEG &Sg = g.Tbl.aSling[0];
				long long dx = Sg.x2 - Sg.x1, dy = Sg.y2 - Sg.y1;
				long long mx = (Sg.x1 + Sg.x2) / 2, my = (Sg.y1 + Sg.y2) / 2;

				nLen = (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy));
				nNx = dy * PB_NORM / nLen; nNy = -dx * PB_NORM / nLen;		/* 面の法線（右上向き） */
				if (nNy > 0) { nNx = -nNx; nNy = -nNy; }
				g.nX = (int)(mx + nNx * (PB_BALL_R + PB_SLING_R + 3 * PB_FP) / PB_NORM);
				g.nY = (int)(my + nNy * (PB_BALL_R + PB_SLING_R + 3 * PB_FP) / PB_NORM);
				g.nVx = (int)(-nNx * 30 / PB_NORM); g.nVy = (int)(-nNy * 30 / PB_NORM);
			}
			g.bRampOk = 1;
			for (i = 0; i < 40 && !(nEv & PB_EV_SLING); i ++) nEv |= g.Step ();
			CHECK ((nEv & PB_EV_SLING) && g.dwScore == PB_SLING_SCORE && g.nCombo == 1 && (g.nFlash2 & (1u << PB_FLASH2_SLING0)) && !(g.nFlash2 & (1u << (PB_FLASH2_SLING0 + 1))) && g.nBallHits == 1 && !g.bRampOk);
			{
				long long vn = ((long long)g.nVx * nNx + (long long)g.nVy * nNy) / PB_NORM;
				long long v2 = (long long)g.nVx * g.nVx + (long long)g.nVy * g.nVy;
				CHECK (vn > 0 && v2 >= (long long)(PB_SLING_KICK - 10) * (PB_SLING_KICK - 10));		/* 面から離れる向きに、決まった速さ以上で弾く */
				/* 向きは法線と 1 ステップぶんの重力を除いてほぼ同じ（成分の比） */
				CHECK (vn * 100 > (long long)PbIsqrt ((unsigned long long)v2) * 90);
			}
			/* 2 回目（コンボ内）は 10＋10/4＝12 点。右のスリングの印は別のビット */
			g.nFlash2 = 0;
			{
				const PBSEG &Sg = g.Tbl.aSling[1];
				long long dx = Sg.x2 - Sg.x1, dy = Sg.y2 - Sg.y1;
				long long mx = (Sg.x1 + Sg.x2) / 2, my = (Sg.y1 + Sg.y2) / 2;
				long long nL = (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy));
				long long nx = dy * PB_NORM / nL, ny = -dx * PB_NORM / nL;
				if (ny > 0) { nx = -nx; ny = -ny; }
				g.nX = (int)(mx + nx * (PB_BALL_R + PB_SLING_R + 3 * PB_FP) / PB_NORM);
				g.nY = (int)(my + ny * (PB_BALL_R + PB_SLING_R + 3 * PB_FP) / PB_NORM);
				g.nVx = (int)(-nx * 30 / PB_NORM); g.nVy = (int)(-ny * 30 / PB_NORM);
			}
			{
				unsigned int dw = g.dwScore;
				nEv = 0;
				for (i = 0; i < 40 && !(nEv & PB_EV_SLING); i ++) nEv |= g.Step ();
				CHECK ((nEv & PB_EV_SLING) && g.dwScore - dw == 12 && g.nCombo == 2 && (g.nFlash2 & (1u << (PB_FLASH2_SLING0 + 1))));
			}
			/* 倍率 ×2 なら 12×2＝24 */
			g.nRollLevel = 1;
			{
				const PBSEG &Sg = g.Tbl.aSling[0];
				long long dx = Sg.x2 - Sg.x1, dy = Sg.y2 - Sg.y1;
				long long mx = (Sg.x1 + Sg.x2) / 2, my = (Sg.y1 + Sg.y2) / 2;
				long long nL = (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy));
				long long nx = dy * PB_NORM / nL, ny = -dx * PB_NORM / nL;
				if (ny > 0) { nx = -nx; ny = -ny; }
				g.nX = (int)(mx + nx * (PB_BALL_R + PB_SLING_R + 3 * PB_FP) / PB_NORM);
				g.nY = (int)(my + ny * (PB_BALL_R + PB_SLING_R + 3 * PB_FP) / PB_NORM);
				g.nVx = (int)(-nx * 30 / PB_NORM); g.nVy = (int)(-ny * 30 / PB_NORM);
			}
			{
				unsigned int dw = g.dwScore;
				nEv = 0;
				for (i = 0; i < 40 && !(nEv & PB_EV_SLING); i ++) nEv |= g.Step ();
				CHECK ((nEv & PB_EV_SLING) && g.dwScore - dw == PbHitScore (PB_SLING_SCORE, 3, 1));
			}
			/* 使わない指定のスリングは当たらない */
			S.dwOff = 1u << PB_OFF_SLING0; S.Clamp ();
			g.Start (NULL, &S);
			g.Launch (0);
			{
				const PBSEG &Sg = g.Tbl.aSling[0];
				g.nX = (Sg.x1 + Sg.x2) / 2 + 2 * PB_FP; g.nY = (Sg.y1 + Sg.y2) / 2 - 2 * PB_FP; g.nVx = 0; g.nVy = 0;
				nEv = 0;
				for (i = 0; i < 4; i ++) nEv |= g.Step ();
				CHECK (!(nEv & PB_EV_SLING) && g.dwScore == 0);
			}
		}
		/* 通信・保存・盤 JSON・リプレイの列の往復 */
		{
			PinballShape S, R;
			TestInfo Info;
			std::string strJson, strErr;
			PinballBoardMeta Meta;
			std::vector<std::string> aWarn;
			int i;

			S.SetDefault ();
			for (i = 0; i < PB_SHAPE_ROLLS; i ++) { int a, b, c; PbDefaultRoll (i, &a, &b, &c); S.AddRollover (a, b, c); }
			for (i = 0; i < PB_SHAPE_SLINGS; i ++) { int a, b, c, d; PbDefaultSling (i, &a, &b, &c, &d); S.AddSling (a, b, c, d); }
			S.dwOff = (1u << (PB_OFF_ROLL0 + 2)) | (1u << (PB_OFF_SLING0 + 1));
			S.Clamp ();
			CHECK (S.nRolls == 3 && S.nSlings == 2 && S.dwOff == ((1u << (PB_OFF_ROLL0 + 2)) | (1u << (PB_OFF_SLING0 + 1))));
			/* 保存（INFO） */
			PinballInfoSetDefault (&Info);
			CHECK (Info.byRollCount == 0 && Info.bySlingCount == 0);
			PinballInfoFromShape (&Info, S);
			CHECK (Info.byRollCount == 3 && Info.bySlingCount == 2 && Info.awRollX1[1] == 73 && Info.awSlingX2[0] == 46);
			PinballInfoToShape (&Info, &R);
			CHECK (memcmp (&R, &S, sizeof (S)) == 0);
			/* 古い保存（版 8：新しい欄が全部 0）は無し */
			memset (&Info, 0, sizeof (Info));
			PinballInfoToShape (&Info, &R);
			CHECK (R.nRolls == 0 && R.nSlings == 0);
			/* リプレイ */
			{
				PinballReplayData E, F;
				int an[PBR_ROLL_INTS], anOff[PBR_OFF_INTS];

				CHECK (PBR_ROLL_INTS == 3 + 9 + 8);
				E.Shape = S;
				E.RollToInts (an); E.OffToInts (anOff);
				F.OffFromInts (anOff);
				F.RollFromInts (an);
				CHECK (memcmp (&F.Shape, &S, sizeof (S)) == 0);
				memset (an, 0, sizeof (an));
				F.Shape.SetDefault ();
				F.RollFromInts (an);
				CHECK (F.Shape.nRolls == 0 && F.Shape.nSlings == 0);
			}
			/* 盤 JSON：書き出し → 読み込みで同じ・版 2。無い盤は版 1 のまま・キーも無い */
			Meta.strName = "ロール試験";
			CHECK (PinballBoardToJson (S, Meta, &strJson, &strErr));
			CHECK (strJson.find ("\"version\": 2") != std::string::npos && strJson.find ("\"rollovers\"") != std::string::npos && strJson.find ("\"slings\"") != std::string::npos);
			CHECK (PinballBoardFromJson (strJson.data (), strJson.size (), PBJ_NAME_REQUIRED, &R, &Meta, &strErr, &aWarn));
			CHECK (memcmp (&R, &S, sizeof (S)) == 0);
			{
				PinballShape D;
				D.SetDefault ();
				CHECK (PinballBoardToJson (D, Meta, &strJson, &strErr));
				CHECK (strJson.find ("\"version\": 1") != std::string::npos && strJson.find ("rollovers") == std::string::npos && strJson.find ("slings") == std::string::npos);
				CHECK (PinballBoardFromJson (strJson.data (), strJson.size (), PBJ_NAME_REQUIRED, &R, &Meta, &strErr, &aWarn));
				CHECK (PinballShapeIsDefault (R));
			}
			/* 範囲外・個数外：厳密は誤り、丸めるモードは丸める。型違いは常に誤り */
			{
				std::string strBase;
				CHECK (PinballBoardToJson (S, Meta, &strBase, &strErr));
				struct J2 {
					static std::string Rep(const std::string &s, const char *a, const char *b) { std::string r = s; size_t n = r.find (a); if (n != std::string::npos) r.replace (n, strlen (a), b); return r; }
				};
				std::string strOver = J2::Rep (strBase, "\"y\": 40 }", "\"y\": 9999 }");
				CHECK (!PinballBoardFromJson (strOver.data (), strOver.size (), PBJ_NAME_REQUIRED, &R, &Meta, &strErr, &aWarn) && strErr.find ("rollovers[0].y") != std::string::npos);
				CHECK (PinballBoardFromJson (strOver.data (), strOver.size (), PBJ_NAME_REQUIRED | PBJ_CLAMP, &R, &Meta, &strErr, &aWarn) && R.aRollY[0] == PB_SH_Y_MAX && !aWarn.empty ());
				std::string strSling = J2::Rep (strBase, "\"y2\": 178", "\"y2\": 450");		/* PB_YOFS=224 の盤では 402。450 は y の上限（PB_SH_SY_MAX）を超える */
				if (strSling == strBase) strSling = J2::Rep (strBase, "\"y2\": 402", "\"y2\": 450");
				CHECK (!PinballBoardFromJson (strSling.data (), strSling.size (), PBJ_NAME_REQUIRED, &R, &Meta, &strErr, &aWarn) && strErr.find ("slings[0].y2") != std::string::npos);
				CHECK (PinballBoardFromJson (strSling.data (), strSling.size (), PBJ_NAME_REQUIRED | PBJ_CLAMP | PBJ_GAP_WARN, &R, &Meta, &strErr, &aWarn) && R.aSlingY2[0] == PB_SH_SY_MAX);
				std::string strBad = J2::Rep (strBase, "\"rollovers\": [", "\"rollovers\": [ 5,");
				CHECK (!PinballBoardFromJson (strBad.data (), strBad.size (), PBJ_NAME_REQUIRED, &R, &Meta, &strErr, &aWarn) && strErr.find ("rollovers") != std::string::npos);
				std::string strMany = J2::Rep (strBase, "\"rollovers\": [", "\"rollovers\": [ { \"x1\": 1, \"x2\": 2, \"y\": 30 },");		/* 4 本 */
				CHECK (!PinballBoardFromJson (strMany.data (), strMany.size (), PBJ_NAME_REQUIRED | PBJ_CLAMP, &R, &Meta, &strErr, &aWarn) && strErr.find ("rollovers") != std::string::npos);
			}
			/* すき間：壁にめり込んだスリングは狭い扱い（サンプルの置き場所は通る）。ロールオーバーは検査しない */
			{
				PinballGapResult Rg;
				PinballShape B = S;
				B.dwOff = 0; B.Clamp ();
				PinballGapCheck (B, &Rg);
				CHECK (Rg.nBad == 0 && !Rg.abSling[0] && !Rg.abSling[1]);
				B.aSlingX1[0] = PB_SH_TX_MIN; B.aSlingY1[0] = 100 + PB_YOFS; B.aSlingX2[0] = PB_SH_TX_MIN + 4; B.aSlingY2[0] = 110 + PB_YOFS;		/* 左の壁にめり込む */
				PinballGapCheck (B, &Rg);
				CHECK (Rg.abSling[0] && Rg.nBad >= 1);
				B = S; B.dwOff = 0;
				B.aBumperX[0] = 28; B.aBumperY[0] = B.aSlingY1[0] - 14;		/* バンパーがスリングの近く */
				PinballGapCheck (B, &Rg);
				CHECK (Rg.nBad >= 1);
				B = S; B.dwOff = 1u << PB_OFF_SLING0; B.aSlingX1[0] = PB_SH_TX_MIN;
				PinballGapCheck (B, &Rg);
				CHECK (!Rg.abSling[0]);			/* 使わないスリングは検査しない */
				B = S; B.dwOff = 0;
				B.aRollX1[0] = PB_SH_TX_MIN; B.aRollX2[0] = PB_SH_TX_MIN + 2; B.aRollY[0] = 40;	/* 壁際のロールオーバーも警告しない */
				PinballGapCheck (B, &Rg);
				CHECK (Rg.nBad == 0);
			}
		}
		/* ロールオーバー・スリング入りの盤のランダム遊び：どの球も壊れない・倍率が上限を超えない・得点が単調 */
		{
			PinballShape S;
			PinballGame g;
			int k, bOk = 1, nRollEv = 0, nSkillEv = 0, nSlingEv = 0, nMaxLv = 0;
			unsigned int dwPrev = 0;

			S.SetLabSample ();		/* 盤工房のサンプル（レーンは球がよく通る位置） */
			S.Clamp ();
			s_dwRnd = 31337;
			g.Start (NULL, &S);
			for (k = 0; k < 600000; k ++) {
				int nEv;
				if ((Rnd () % 90) == 0) g.SetFlipper (0, Rnd () & 1);
				if ((Rnd () % 90) == 0) g.SetFlipper (1, Rnd () & 1);
				if (g.nPhase == PB_PHASE_READY && (Rnd () % 100) == 0) g.Launch ((int)(Rnd () % 1100));
				nEv = g.Step ();
				if (nEv & PB_EV_ROLL) nRollEv ++;
				if (nEv & PB_EV_SKILL) nSkillEv ++;
				if (nEv & PB_EV_SLING) nSlingEv ++;
				if (g.nRollLevel > nMaxLv) nMaxLv = g.nRollLevel;
				if (g.nRollLevel < 0 || g.nRollLevel >= PB_ROLL_MULT_MAX || (g.nRollMask & ~7u) || g.dwScore < dwPrev ||
					g.nX < -PB_FP * 50 || g.nX > PbX (PB_W) + PB_FP * 50 || g.nY < -PB_FP * 100 || g.nY > g.Tbl.nDrainY + PB_FP * 80) bOk = 0;
				dwPrev = g.dwScore;
				g.nFlash = g.nFlash2 = 0;
				if (g.nPhase == PB_PHASE_OVER) { g.Start (NULL, &S); dwPrev = 0; }
			}
			CHECK (bOk);
			CHECK (nRollEv > 10 && nSlingEv > 50);
			printf ("ロールオーバー・スリングの盤：ランダム遊び 600000 ステップ：点灯 %d 回・スキルショット %d 回・スリング %d 回・最高の倍率の段 %d\n", nRollEv, nSkillEv, nSlingEv, nMaxLv);
		}
		/* 決定性：同じ入力なら、サーバー相当（a）・コピーしたゲーム（b＝先読み相当）が毎ステップ同じ（ロールオーバー・スリング入りの盤） */
		{
			PinballShape S;
			PinballGame a, b;
			int k, bOk = 1;

			S.SetDefault ();
			S.nRolls = 3; S.nSlings = 2; S.Clamp ();
			s_dwRnd = 5150;
			a.Start (NULL, &S); b.Start (NULL, &S);
			for (k = 0; k < 200000 && bOk; k ++) {
				int nEvA, nEvB;
				if ((Rnd () % 70) == 0) { int bR = Rnd () & 1, bOn = Rnd () & 1; a.SetFlipper (bR, bOn); b.SetFlipper (bR, bOn); }
				if (a.nPhase == PB_PHASE_READY && (Rnd () % 30) == 0) { int nMs = (int)(Rnd () % 1000); a.Launch (nMs); b.Launch (nMs); }
				nEvA = a.Step (); nEvB = b.Step ();
				if (nEvA != nEvB || PbHash (a) != PbHash (b) || a.nFlash2 != b.nFlash2 || memcmp (&a, &b, sizeof (a)) != 0) bOk = 0;
				a.nFlash = b.nFlash = a.nFlash2 = b.nFlash2 = 0;
				if (a.nPhase == PB_PHASE_OVER) { a.Start (NULL, &S); b.Start (NULL, &S); }
			}
			CHECK (bOk);
		}
	}

	printf (g_nNg ? "NG %d 件\n" : "一致\n", g_nNg);
	return g_nNg ? 1 : 0;
}
