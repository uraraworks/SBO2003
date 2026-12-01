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
 *   ・ランプの入口は壁でも的でもない（通り抜ける入口）ので、検査しない
 *   ・使わない部品（PinballShape::dwOff）は盤に無いものとして、検査の対象からも、ほかの部品の相手からも外す（警告も出ない）
 * 位置は設計座標（ドット）。中では固定小数点（PB_FP）で計算する。
 */

#pragma once

#include "Pinball.h"

#define PBGAP_CLOSED		(PB_FP / 8)				/* 「接している」とみなす誤差（固定小数点の丸め） */
#define PBGAP_WIDE			(2 * PB_BALL_R + PB_FP)	/* 球が詰まらない広さ（これより広い） */

struct PinballGapResult {
	int		abBumper[PB_SHAPE_BUMPERS];		/* 1=すき間が狭い（赤く描く） */
	int		abTarget[PB_SHAPE_TARGETS];
	int		abAim[PB_SHAPE_AIMS];
	int		abRampOut[PB_SHAPE_RAMPS];		/* ランプの出口（入口は検査しない） */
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
	/* 部品を並べた表：種類 0=バンパー 1=的（ターゲット・狙い的） 2=ランプの出口 */
	struct Item { int nKind; int *pFlag; int x1, y1, x2, y2; };
	/* 形の番号（バンパー 0〜8・ターゲット 0〜5・狙い的 0〜1・ランプ 0〜1）の部品が使わない指定か */
	#define PBG_OFF(nBase, i)	(((S.dwOff >> ((nBase) + (i))) & 1u) != 0)
	Item aItem[PB_SHAPE_BUMPERS + PB_SHAPE_TARGETS + PB_SHAPE_AIMS + PB_SHAPE_RAMPS];
	int nItem = 0, i, j;
	PinballTable T (&S);

	memset (pR, 0, sizeof (*pR));
	for (i = 0; i < PB_SHAPE_BUMPERS; i ++) {
		if (PBG_OFF (PB_OFF_BUMPER0, i)) continue;
		Item &a = aItem[nItem ++];
		a.nKind = 0; a.pFlag = &pR->abBumper[i];
		a.x1 = a.x2 = PbX (S.aBumperX[i]); a.y1 = a.y2 = PbY (S.aBumperY[i]);
	}
	for (i = 0; i < PB_SHAPE_TARGETS; i ++) {
		if (PBG_OFF (PB_OFF_TARGET0, i)) continue;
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

	for (i = 0; i < nItem; i ++) {
		const Item &A = aItem[i];
		int aA[4] = { A.x1, A.y1, A.x2, A.y2 };
		int nRad = (A.nKind == 0) ? PB_BUMPER_R : (A.nKind == 1) ? PB_TARGET_R : 0;		/* 縁までの太さ（出口は点） */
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
			} else if ((A.nKind == 0 && B.nKind == 1) || (A.nKind == 1 && B.nKind == 0)) {			/* バンパーと的（どちらも狭い扱い） */
				const Item &P = (A.nKind == 0) ? A : B, &Q = (A.nKind == 0) ? B : A;
				long long nGap = PbgSegPoint (Q.x1, Q.y1, Q.x2, Q.y2, P.x1, P.y1) - PB_BUMPER_R - PB_TARGET_R;
				if (nGap <= PBGAP_WIDE) bBad = 1;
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
