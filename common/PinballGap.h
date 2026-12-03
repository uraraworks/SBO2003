/* ========================================================================= */
/* ファイル名：	PinballGap.h												 */
/* 概要：		ピンボールの盤の配置（PinballShape）の「すき間」の検査		 */
/*				管理者ウィンドウの盤の配置の編集画面（AdminDlgEtcSubGameEditPinballBoard）と	 */
/*				テストが使う。警告を出すだけで、配置は変えない			 */
/* ========================================================================= */
/*
 * 基準は tests/server/pinball_test.cpp の「すき間」の検査と同じ（球の直径＋少し＝2*PB_BALL_R+PB_FP）。
 *   ・バンパーとバンパーの間、バンパーと的（ターゲット・狙い的）の間：縁と縁の間隔がこれより広いこと
 *   ・的と壁・ほかの的の間：これより広いか、完全に閉じている（接している。±PB_FP/8 まで許す）こと（半端に狭いと球が挟まって詰まる）
 *   ・バンパーと壁の間：これより広いか、球の直径以下（球が入れない）こと。壁にめり込んでいるのは狭い扱い
 *   ・アーチ（盤の上の半円の壁）は壁として数える。はみ出している部品は狭い扱い
 *   ・ランプの出口：球が出てくる点なので、球（半径 PB_BALL_R）が壁・的・バンパーに重ならないこと
 *   ・ランプの入口は壁でも的でもない（通り抜ける入口）ので、検査しない。ロールオーバー（通り抜けの線）も同じで、検査しない（球の通り道を塞がない）
 *   ・スリングショット（線分。太さ PB_SLING_R）は的と同じ基準（壁・ほかの的・スリングとは、閉じているか広いか。バンパーとは広いこと）で検査する。ほかの部品の相手にもなる（すき間を狭くするのはスリングショットだけ）
 *   ・使わない部品（PinballShape::dwOff）は盤に無いものとして、検査の対象からも、ほかの部品の相手からも外す（警告も出ない）
 *   ・個数を減らして使わなくなった枠（バンパー nBumpers 個・ターゲット nTargets 個の外）も、盤に無いものとして外す。足した分（バンパー 9〜・ターゲット 6〜）も同じ基準で見る
 * 位置は設計座標（ドット）。中では固定小数点（PB_FP）で計算する。
 */

#pragma once

#include "Pinball.h"

#define PBGAP_CLOSED		(PB_FP / 8)				/* 「接している」とみなす誤差（固定小数点の丸め） */
#define PBGAP_WIDE			(2 * PB_BALL_R + PB_FP)	/* 球が詰まらない広さ（これより広い） */

struct PinballGapResult {
	int		abBumper[PB_SHAPE_BUMPERS_MAX];	/* 1=すき間が狭い（赤く描く）。配列の番号は PinballShape::aBumperX と同じ（枠） */
	int		abTarget[PB_SHAPE_TARGETS_MAX];
	int		abAim[PB_SHAPE_AIMS];
	int		abRampOut[PB_SHAPE_RAMPS];		/* ランプの出口（入口は検査しない） */
	int		abSling[PB_SHAPE_SLINGS];		/* スリングショット（版 9。ロールオーバーは検査しない） */
	int		nBad;							/* 狭い部品の数 */
};

/* 点 (px,py) と線分の間の距離（固定小数点） */
static inline long long PbgSegPoint(int x1, int y1, int x2, int y2, int px, int py)
{
	int qx, qy, t;
	long long dx, dy;

	PbClosest (x1, y1, x2, y2, px, py, &qx, &qy, &t);
	dx = px - qx;
	dy = py - qy;
	return (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy));
}
/* 横線どうしの間の距離（固定小数点）。交わっていても 0（線の太さを引く前の値） */
static inline long long PbgSegSeg(const int *pA, const int *pB)
{
	long long n = PbgSegPoint (pB[0], pB[1], pB[2], pB[3], pA[0], pA[1]), m;

	m = PbgSegPoint (pB[0], pB[1], pB[2], pB[3], pA[2], pA[3]); if (m < n) n = m;
	m = PbgSegPoint (pA[0], pA[1], pA[2], pA[3], pB[0], pB[1]); if (m < n) n = m;
	m = PbgSegPoint (pA[0], pA[1], pA[2], pA[3], pB[2], pB[3]); if (m < n) n = m;
	return n;
}
/* 閉じている（接している）か、球が詰まらないほど広いか */
static inline int PbgOkClosedOrWide(long long nGap)
{
	return ((nGap >= -PBGAP_CLOSED && nGap <= PBGAP_CLOSED) || nGap > PBGAP_WIDE) ? 1 : 0;
}

/* バンパーと壁：球の直径以下の（球が入れない）すき間か、球が詰まらないほど広いか（既定の盤の右のバンパーは壁との間が 8 ドットで、これに当たる） */
static inline int PbgOkBumperWall(long long nGap)
{
	return ((nGap >= -PBGAP_CLOSED && nGap <= 2 * PB_BALL_R) || nGap > PBGAP_WIDE) ? 1 : 0;
}

/* 配置の検査。S は範囲に丸めた形（Clamp 済み）にしておく */
static inline void PinballGapCheck(const PinballShape &S, PinballGapResult *pR)
{
	/* 部品を並べた表：種類 0=バンパー 1=的（ターゲット・狙い的） 2=ランプの出口 3=スリングショット（的と同じ線分。太さが PB_SLING_R） */
	struct Item { int nKind; int *pFlag; int x1, y1, x2, y2; };
	/* 形の番号（狙い的 0〜1・ランプ 0〜1）の部品が使わない指定か。バンパー・ターゲットは PinballTable::BumperOff・TargetOff で見る */
	#define PBG_OFF(nBase, i)	(((S.dwOff >> ((nBase) + (i))) & 1u) != 0)
	Item aItem[PB_SHAPE_BUMPERS_MAX + PB_SHAPE_TARGETS_MAX + PB_SHAPE_AIMS + PB_SHAPE_RAMPS + PB_SHAPE_SLINGS];
	int nItem = 0, i, j;
	PinballTable T (&S);

	memset (pR, 0, sizeof (*pR));
	for (i = 0; i < T.Shape.nBumpers; i ++) {		/* 並びの i 番目（配列の番号は枠） */
		int nSlot = PbBumperSlot (i);
		if (T.BumperOff (i)) continue;
		Item &a = aItem[nItem ++];
		a.nKind = 0; a.pFlag = &pR->abBumper[nSlot];
		a.x1 = a.x2 = PbX (S.aBumperX[nSlot]); a.y1 = a.y2 = PbY (S.aBumperY[nSlot]);
	}
	for (i = 0; i < T.Shape.nTargets; i ++) {
		if (T.TargetOff (i)) continue;
		Item &a = aItem[nItem ++];
		a.nKind = 1; a.pFlag = &pR->abTarget[i];
		a.x1 = PbX (S.aTargetX1[i]); a.x2 = PbX (S.aTargetX2[i]); a.y1 = a.y2 = PbY (S.aTargetY[i]);
	}
	for (i = 0; i < PB_SHAPE_AIMS; i ++) {
		if (PBG_OFF (PB_OFF_AIM0, i)) continue;
		Item &a = aItem[nItem ++];
		a.nKind = 1; a.pFlag = &pR->abAim[i];
		a.x1 = PbX (S.aAimX1[i]); a.x2 = PbX (S.aAimX2[i]); a.y1 = a.y2 = PbY (S.aAimY[i]);
	}
	for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
		if (PBG_OFF (PB_OFF_RAMP0, i)) continue;
		Item &a = aItem[nItem ++];
		a.nKind = 2; a.pFlag = &pR->abRampOut[i];
		a.x1 = a.x2 = PbX (S.aRampOx[i]); a.y1 = a.y2 = PbY (S.aRampOy[i]);
	}
	for (i = 0; i < T.Shape.nSlings; i ++) {
		if (T.SlingOff (i)) continue;
		Item &a = aItem[nItem ++];
		a.nKind = 3; a.pFlag = &pR->abSling[i];
		a.x1 = T.aSling[i].x1; a.y1 = T.aSling[i].y1; a.x2 = T.aSling[i].x2; a.y2 = T.aSling[i].y2;
	}

	for (i = 0; i < nItem; i ++) {
		const Item &A = aItem[i];
		int aA[4] = { A.x1, A.y1, A.x2, A.y2 };
		int nRad = (A.nKind == 0) ? PB_BUMPER_R : (A.nKind == 1) ? PB_TARGET_R : (A.nKind == 3) ? PB_SLING_R : 0;		/* 縁までの太さ（出口は点） */
		int bBad = 0;

		/* 壁・的（盤の線分）。自分自身は飛ばす */
		for (j = 0; j < T.nSeg; j ++) {
			const PBSEG &W = T.aSeg[j];
			int aW[4] = { W.x1, W.y1, W.x2, W.y2 };
			long long nGap;

			if (T.SegOff (W.nTarget)) {
				continue;		/* 使わないターゲット・狙い的は、壁として数えない */
			}
			if (W.nTarget >= 0 && (T.aSeg[j].x1 == A.x1 && T.aSeg[j].x2 == A.x2 && T.aSeg[j].y1 == A.y1 && T.aSeg[j].y2 == A.y2) && A.nKind == 1) {
				continue;		/* 自分（同じ位置の別の的とは、下の的どうしの検査で見る） */
			}
			nGap = PbgSegSeg (aA, aW) - nRad - ((W.nTarget >= 0) ? PB_TARGET_R : 0);
			if (A.nKind == 2) {
				if (nGap <= PB_BALL_R) bBad = 1;
			} else if (!((A.nKind == 0) ? PbgOkBumperWall (nGap) : PbgOkClosedOrWide (nGap))) {
				bBad = 1;
			}
		}
		/* アーチ（盤の上の半円の壁）：中心より上にある部品は、アーチの内側に収まっていること */
		{
			int k;
			for (k = 0; k < 2; k ++) {
				int px = (k == 0) ? A.x1 : A.x2, py = (k == 0) ? A.y1 : A.y2;
				long long dx = px - T.nArchCx, dy = py - T.nArchCy, nDist;

				if (py - nRad >= T.nArchCy) {
					continue;			/* 中心より下は、縦の壁（上の線分）で見る */
				}
				nDist = (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy));
				{
					long long nGap = (long long)T.nArchR - nDist - ((A.nKind == 2) ? 0 : nRad);
					if (A.nKind == 2) {
						if (nGap <= PB_BALL_R) bBad = 1;
					} else if (!((A.nKind == 0) ? PbgOkBumperWall (nGap) : PbgOkClosedOrWide (nGap))) {
						bBad = 1;
					}
				}
			}
		}
		/* バンパー・出口と、ほかの部品 */
		for (j = 0; j < nItem; j ++) {
			const Item &B = aItem[j];

			if (j == i) {
				continue;
			}
			if (A.nKind == 0 && B.nKind == 0) {				/* バンパーどうし */
				long long dx = A.x1 - B.x1, dy = A.y1 - B.y1;
				long long nGap = (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy)) - 2 * PB_BUMPER_R;
				if (nGap <= PBGAP_WIDE) bBad = 1;
			} else if ((A.nKind == 0 && (B.nKind == 1 || B.nKind == 3)) || ((A.nKind == 1 || A.nKind == 3) && B.nKind == 0)) {			/* バンパーと的・スリングショット（どちらも狭い扱い） */
				const Item &P = (A.nKind == 0) ? A : B, &Q = (A.nKind == 0) ? B : A;
				long long nGap = PbgSegPoint (Q.x1, Q.y1, Q.x2, Q.y2, P.x1, P.y1) - PB_BUMPER_R - ((Q.nKind == 3) ? PB_SLING_R : PB_TARGET_R);
				if (nGap <= PBGAP_WIDE) bBad = 1;
			} else if ((A.nKind == 1 || A.nKind == 3) && (B.nKind == 1 || B.nKind == 3) && (A.nKind == 3 || B.nKind == 3)) {			/* スリングショットと的・スリングショットどうし */
				int aB[4] = { B.x1, B.y1, B.x2, B.y2 };
				long long nGap = PbgSegSeg (aA, aB) - ((A.nKind == 3) ? PB_SLING_R : PB_TARGET_R) - ((B.nKind == 3) ? PB_SLING_R : PB_TARGET_R);
				if (!PbgOkClosedOrWide (nGap)) bBad = 1;
			} else if (A.nKind == 1 && B.nKind == 1) {			/* 的どうし（壁・的の線分の検査で済んでいる。同じ位置の的が二重にならないようここで見る） */
				int aB[4] = { B.x1, B.y1, B.x2, B.y2 };
				long long nGap = PbgSegSeg (aA, aB) - 2 * PB_TARGET_R;
				if (!PbgOkClosedOrWide (nGap)) bBad = 1;
			} else if (A.nKind == 2 && B.nKind == 0) {			/* 出口とバンパー */
				long long dx = A.x1 - B.x1, dy = A.y1 - B.y1;
				long long nGap = (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy)) - PB_BUMPER_R;
				if (nGap <= PB_BALL_R) bBad = 1;
			}
		}
		if (bBad) {
			*A.pFlag = 1;
			pR->nBad ++;
		}
	}
	#undef PBG_OFF
}

/* 候補の部品（バンパー: 中心 (x,y)・ターゲット: 横線 (x1,y)-(x2,y)）から、ほかの部品・壁・アーチまでの一番近いすき間（固定小数点。縁と縁の間）。広いほど余裕がある */
static inline long long PbgClearance(const PinballShape &S, int nKind, int nSelf, int x1, int x2, int y)
{
	PinballTable T (&S);
	const int aA[4] = { PbX (x1), PbY (y), PbX (x2), PbY (y) };
	const int nRad = (nKind == 0) ? PB_BUMPER_R : PB_TARGET_R;
	long long nMin = 1LL << 40, nGap;
	int j;

	for (j = 0; j < T.nSeg; j ++) {			/* 壁・ターゲット・狙い的 */
		const PBSEG &W = T.aSeg[j];
		const int aW[4] = { W.x1, W.y1, W.x2, W.y2 };

		if (T.SegOff (W.nTarget)) continue;
		if (nKind == 1 && W.nTarget == PbTargetSlot (nSelf)) continue;		/* 自分自身 */
		nGap = PbgSegSeg (aA, aW) - nRad - ((W.nTarget >= 0) ? PB_TARGET_R : 0);
		if (nGap < nMin) nMin = nGap;
	}
	for (j = 0; j < T.Shape.nBumpers; j ++) {	/* バンパー */
		if (T.BumperOff (j)) continue;
		if (nKind == 0 && PbBumperSlot (j) == nSelf) continue;
		nGap = PbgSegPoint (aA[0], aA[1], aA[2], aA[3], T.aBumper[j].x, T.aBumper[j].y) - nRad - PB_BUMPER_R;
		if (nGap < nMin) nMin = nGap;
	}
	for (j = 0; j < T.Shape.nSlings; j ++) {	/* スリングショット */
		const int aS[4] = { T.aSling[j].x1, T.aSling[j].y1, T.aSling[j].x2, T.aSling[j].y2 };

		if (T.SlingOff (j)) continue;
		nGap = PbgSegSeg (aA, aS) - nRad - PB_SLING_R;
		if (nGap < nMin) nMin = nGap;
	}
	{	/* アーチ（中心より上の部分） */
		int k;
		for (k = 0; k < 2; k ++) {
			long long dx = aA[k * 2] - T.nArchCx, dy = aA[k * 2 + 1] - T.nArchCy;
			if (aA[k * 2 + 1] - nRad >= T.nArchCy) continue;
			nGap = (long long)T.nArchR - (long long)PbIsqrt ((unsigned long long)(dx * dx + dy * dy)) - nRad;
			if (nGap < nMin) nMin = nGap;
		}
	}
	return nMin;
}

/* 部品（nKind: 0=バンパー・1=ターゲット）を 1 つ足せる場所を探して *pnX・*pnY（設計座標。ターゲットは左端 x。横線の長さは PBGAP_TARGET_LEN）に返す。
   4 ドット刻みの候補のうち、足してもほかの部品の警告が増えず、足した部品自身も警告されない場所で、ほかの部品・壁から一番離れた（余裕のある）所を選ぶ
   （上から順・左から順の最初の場所だと、上の隅に寄せ集まって球が出てこなくなるため）。個数が上限・場所が無ければ 0。
   管理者ウィンドウの「バンパーを足す」「ターゲットを足す」とテストが使う */
#define PBGAP_TARGET_LEN	(16)		/* 足すターゲットの横線の長さ（既定のターゲットと同じ 16 ドット） */
static inline int PinballGapFindFree(const PinballShape &S, int nKind, int *pnX, int *pnY)
{
	PinballShape Base = S;
	PinballGapResult R0, R;
	int x, y, nXMin, nXMax, bFound = 0;
	long long nBest = -(1LL << 40);

	Base.Clamp ();
	PinballGapCheck (Base, &R0);
	nXMin = (nKind == 0) ? PB_SH_BX_MIN : PB_SH_TX_MIN;
	nXMax = (nKind == 0) ? PB_SH_BX_MAX : PB_SH_TX_MAX - PBGAP_TARGET_LEN;
	for (y = PB_SH_Y_MIN; y <= PB_SH_Y_MAX; y += 4) {
		for (x = nXMin; x <= nXMax; x += 4) {
			PinballShape T = Base;
			int nNew, bOwn;

			nNew = (nKind == 0) ? T.AddBumper (x, y) : T.AddTarget (x, x + PBGAP_TARGET_LEN, y);
			if (nNew < 0) {
				return 0;		/* 個数が上限 */
			}
			PinballGapCheck (T, &R);
			bOwn = (nKind == 0) ? R.abBumper[nNew] : R.abTarget[nNew];
			if (!bOwn && R.nBad <= R0.nBad) {
				long long nClear = PbgClearance (Base, nKind, -1, x, (nKind == 0) ? x : x + PBGAP_TARGET_LEN, y);
				if (!bFound || nClear > nBest) {
					nBest = nClear;
					*pnX = x;
					*pnY = y;
					bFound = 1;
				}
			}
		}
	}
	return bFound;
}
