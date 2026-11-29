/* Copyright(C)URARA-works 2003-2026 */
/* ========================================================================= */
/* ファイル名：	SboCliAmbient.cpp											 */
/* 内容：		マップの環境音												 */
/* 備考：		自キャラのまわり（半径 8 マス）のパーツと、マップに置いた音源・	 */
/*				マップ全体の薄い音から、種類ごとの音量を決めて鳴らす。		 */
/*				・同じ種類は何マス並んでも再生は 1 本（近さと並ぶ数で音量だけ変える）	 */
/*				・約 0.25 秒おきにだけ走査する。音量の変化は約 0.5 秒でなめらかに	 */
/*				・音量は「効果音」の音量設定（g_byVolSound）に従う				 */
/*				・鳴らすのは Web 版だけ（効果音と同じ AudioContext を使う）。		 */
/*				  それ以外のビルドでは何もしない									 */
/*				・音声ファイルは ambient/<名前>.ogg。無い・読めない時は黙って無音	 */
/* ========================================================================= */

#include "stdafx.h"
#include "Glbldata.h"
#include "SboCliAmbient.h"

#ifdef __EMSCRIPTEN__

#include <emscripten.h>
#include <math.h>

#define AMBIENT_SCAN_RADIUS		8									/* 走査する半径(マス) */
#define AMBIENT_SCAN_INTERVAL	250									/* 走査の間隔(ミリ秒) */
#define AMBIENT_BLOCK_WAIT		500									/* マップを移った後、新しい音を出し始めるまでの間(ミリ秒) */

/* ------------------------------------------------------------------------- */
/* JS 側（Module.SboAmb）													 */
/* 効果音の AudioContext（Module.SboSe.ctx）に、種類ごとの GainNode を 1 つずつつなぐ。 */
/* ------------------------------------------------------------------------- */

/* 種類 nKind の目標の音量(0.0〜1.0)を伝える。音を出せる状態でなければ何もしない */
EM_JS(void, SboAmbSet, (int nKind, double fVol), {
	var se = Module.SboSe;
	if (!se || !se.ctx) {
		return;
	}
	var ctx = se.ctx;
	var amb = Module.SboAmb;
	if (!amb) {
		amb = Module.SboAmb = { names: ["", "wave", "river", "wind", "rain", "fire", "cave", "insect", "forge", "bird", "tavern"], bufs: {}, state: {}, gains: {}, srcs: {}, zeroAt: {} };
	}
	/* 音を出せない（操作される前など）間は何もしない */
	if (ctx.state !== "running") {
		return;
	}
	var now = ctx.currentTime;
	var src = amb.srcs[nKind];
	if (fVol <= 0.001) {
		/* 無音。いったん 0 へフェードし、1 秒たったら止めて片づける */
		var g0 = amb.gains[nKind];
		if (g0) {
			g0.gain.setTargetAtTime(0, now, 0.15);
		}
		if (src) {
			if (amb.zeroAt[nKind] === undefined) {
				amb.zeroAt[nKind] = now;
			} else if (now - amb.zeroAt[nKind] > 1.0) {
				try {
					src.stop();
				} catch (e) {
				}
				src.disconnect();
				delete amb.srcs[nKind];
				delete amb.zeroAt[nKind];
			}
		}
		return;
	}
	delete amb.zeroAt[nKind];
	/* 初めて必要になった時に読み込む（失敗は 1 回きりで、その後は無音のまま） */
	var st = amb.state[nKind];
	if (!st) {
		amb.state[nKind] = "loading";
		var name = amb.names[nKind];
		var key = "ambient/" + name + ".ogg";
		var ver = window.SBO_ASSET_VER && window.SBO_ASSET_VER[key];
		var url = key + (ver ? "?v=" + ver : "");
		try {
			fetch(url).then(function (r) {
				if (!r.ok) {
					throw new Error("http");
				}
				return r.arrayBuffer();
			}).then(function (ab) {
				return new Promise(function (ok, ng) {
					ctx.decodeAudioData(ab, ok, ng);
				});
			}).then(function (buf) {
				amb.bufs[nKind] = buf;
				amb.state[nKind] = "ready";
			}).catch(function () {
				amb.state[nKind] = "fail";
			});
		} catch (e) {
			amb.state[nKind] = "fail";
		}
		return;
	}
	if (st !== "ready") {
		return;
	}
	var g = amb.gains[nKind];
	if (!g) {
		g = amb.gains[nKind] = ctx.createGain();
		g.gain.value = 0;
		g.connect(ctx.destination);
	}
	if (!src) {
		src = ctx.createBufferSource();
		src.buffer = amb.bufs[nKind];
		src.loop = true;
		src.connect(g);
		src.start(0);
		amb.srcs[nKind] = src;
	}
	/* 時定数 0.15 秒 → 約 0.5 秒で目標に届く */
	g.gain.setTargetAtTime(fVol, now, 0.15);
});

/* ------------------------------------------------------------------------- */
/* 音量の計算																 */
/* ------------------------------------------------------------------------- */

/* パーツの音の種類（パーツ共通の設定）。MAPPARTSINFO に byAmbient があればそれを、無ければ 0 を返す。
   取得はここ 1 か所に閉じ込める */
template <class T>
static auto GetPartsAmbientImpl(const T &info, int) -> decltype((int)info.byAmbient)
{
	return (int)info.byAmbient;
}
template <class T>
static int GetPartsAmbientImpl(const T &, long)
{
	return 0;
}
static int GetPartsAmbient(WORD wParts)
{
	if ((g_pMapPartsInfo == NULL) || (wParts >= g_wCountMapParts)) {
		return AMBIENT_NONE;
	}
	/* このマップの上書き表を優先（byAmbient=0 はこのマップでは鳴らさない） */
	if (g_pMapInfo) {
		for (int i = 0; i < (int)g_pMapInfo->byPartsAmbientCount && i < MAX_MAPPARTSAMBIENT; i ++) {
			if (g_pMapInfo->aPartsAmbient[i].wParts == wParts) {
				return (int)g_pMapInfo->aPartsAmbient[i].byAmbient;
			}
		}
	}
	return GetPartsAmbientImpl (g_pMapPartsInfo[wParts], 0);
}

/* 時間帯でこの種類を鳴らしてよいか（0=設定なしは全種類いつでも） */
static BOOL IsKindEnabled(int nKind, BYTE byTimeZone)
{
	if (byTimeZone == MAPTIMEZONE_NONE) {
		return TRUE;
	}
	switch (nKind) {
	case AMBIENT_INSECT:	/* 虫は夕・夜だけ */
		return (byTimeZone == MAPTIMEZONE_EVENING) || (byTimeZone == MAPTIMEZONE_NIGHT);
	case AMBIENT_BIRD:		/* 鳥は朝・昼・夕だけ */
		return (byTimeZone != MAPTIMEZONE_NIGHT);
	}
	return TRUE;
}

/* 効果音の音量設定（dB）を倍率にする */
static double GetSeGain(void)
{
	int nDb = anVolTbl[min ((int)g_byVolSound, 4)];
	if (nDb <= -100) {
		return 0.0;
	}
	double fGain = pow (10.0, (double)nDb / 20.0);
	return (fGain > 1.0) ? 1.0 : fGain;
}

/* マップを走査して、種類ごとの音量(0.0〜1.0)を求める */
static void ScanMap(double *pfVol)
{
	int i, x, y, nKind, nCX, nCY, nMyX, nMyY;
	double fNear[AMBIENT_MAX + 1];
	int anCount[AMBIENT_MAX + 1];

	for (i = 0; i <= AMBIENT_MAX; i ++) {
		pfVol[i] = 0.0;
		fNear[i] = 1.0e9;
		anCount[i] = 0;
	}
	if ((g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ())) {
		return;
	}
	PCHARINFO pMyChar = g_aCharInfo[g_nMyCharID];
	nMyX = (int)pMyChar->dwX;
	nMyY = (int)pMyChar->dwY;
	nCX = g_pMapInfo->nCX;
	nCY = g_pMapInfo->nCY;

	/* パーツ：自キャラのまわりだけ見て、種類ごとに一番近い距離と並ぶ数を数える */
	for (y = max (0, nMyY - AMBIENT_SCAN_RADIUS); y <= min (nCY - 1, nMyY + AMBIENT_SCAN_RADIUS); y ++) {
		for (x = max (0, nMyX - AMBIENT_SCAN_RADIUS); x <= min (nCX - 1, nMyX + AMBIENT_SCAN_RADIUS); x ++) {
			double fDist = sqrt ((double)((x - nMyX) * (x - nMyX) + (y - nMyY) * (y - nMyY)));
			if (fDist > AMBIENT_SCAN_RADIUS) {
				continue;
			}
			nKind = GetPartsAmbient (g_pMapInfo->pwMap[x + y * nCX]);
			if ((nKind <= AMBIENT_NONE) || (nKind > AMBIENT_MAX)) {
				continue;
			}
			anCount[nKind] ++;
			if (fDist < fNear[nKind]) {
				fNear[nKind] = fDist;
			}
		}
	}
	for (nKind = 1; nKind <= AMBIENT_MAX; nKind ++) {
		if (anCount[nKind] == 0) {
			continue;
		}
		/* 近いほど大きい。並ぶ数は対数で少しだけ足す（上限あり） */
		double fNearVol = 1.0 - fNear[nKind] / (AMBIENT_SCAN_RADIUS + 1.0);
		double fBonus = min (0.5, 0.15 * (log ((double)anCount[nKind]) / log (2.0)));
		pfVol[nKind] = min (1.0, fNearVol * (1.0 + fBonus)) * 0.8;
	}

	/* マスに置く音源：range までの距離で音量。同じ種類は「最大」で合成する */
	for (i = 0; i < (int)g_pMapInfo->byAmbientSrcCount && i < MAX_MAPAMBIENTSRC; i ++) {
		const MAPAMBIENTSRC *pSrc = &g_pMapInfo->aAmbientSrc[i];
		nKind = (int)pSrc->byKind;
		if ((nKind <= AMBIENT_NONE) || (nKind > AMBIENT_MAX)) {
			continue;
		}
		int nRange = max (1, min (16, (int)pSrc->byRange));
		double fDist = sqrt ((double)(((int)pSrc->wX - nMyX) * ((int)pSrc->wX - nMyX) + ((int)pSrc->wY - nMyY) * ((int)pSrc->wY - nMyY)));
		if (fDist > nRange) {
			continue;
		}
		double fVol = min (100, (int)pSrc->byVolume) / 100.0 * (1.0 - fDist / (nRange + 1.0));
		pfVol[nKind] = max (pfVol[nKind], fVol);
	}

	/* マップ全体の薄い音（常にこの音量） */
	nKind = (int)g_pMapInfo->byAmbientBase;
	if ((nKind > AMBIENT_NONE) && (nKind <= AMBIENT_MAX)) {
		pfVol[nKind] = max (pfVol[nKind], min (100, (int)g_pMapInfo->byAmbientBaseVol) / 100.0);
	}

	/* 時間帯で鳴らない種類は消す */
	for (nKind = 1; nKind <= AMBIENT_MAX; nKind ++) {
		if (!IsKindEnabled (nKind, g_pMapInfo->byTimeZone)) {
			pfVol[nKind] = 0.0;
		}
	}
}

void AmbientProc(void)
{
	static DWORD s_dwNext = 0, s_dwMapID = 0xFFFFFFFF, s_dwBlockEnd = 0;
	static BOOL s_bHasMap = FALSE;
	double afVol[AMBIENT_MAX + 1];
	DWORD dwTime;
	int nKind;

	dwTime = timeGetTime ();
	if ((LONG)(dwTime - s_dwNext) < 0) {
		return;
	}
	s_dwNext = dwTime + AMBIENT_SCAN_INTERVAL;

	BOOL bMap = (g_pMapInfo != NULL) && (g_pMapInfo->pwMap != NULL) && (g_pMapPartsInfo != NULL);
	if (!bMap) {
		/* マップが無い（ログイン前など）：全部フェードアウト */
		if (s_bHasMap) {
			s_bHasMap = FALSE;
			s_dwMapID = 0xFFFFFFFF;
		}
		for (nKind = 1; nKind <= AMBIENT_MAX; nKind ++) {
			SboAmbSet (nKind, 0.0);
		}
		return;
	}
	/* マップを移動したら、全部フェードアウトしてから新しいマップの音を出し始める */
	if (!s_bHasMap || (g_pMapInfo->dwID != s_dwMapID)) {
		s_bHasMap = TRUE;
		s_dwMapID = g_pMapInfo->dwID;
		s_dwBlockEnd = dwTime + AMBIENT_BLOCK_WAIT;
	}
	if ((LONG)(dwTime - s_dwBlockEnd) < 0) {
		for (nKind = 1; nKind <= AMBIENT_MAX; nKind ++) {
			SboAmbSet (nKind, 0.0);
		}
		return;
	}

	ScanMap (afVol);
	double fSe = GetSeGain ();
	for (nKind = 1; nKind <= AMBIENT_MAX; nKind ++) {
		SboAmbSet (nKind, afVol[nKind] * fSe);
	}
}

#else	/* Web 版以外では何もしない */

void AmbientProc(void)
{
}

#endif
