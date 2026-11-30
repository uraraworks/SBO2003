/* ========================================================================= */
/* ファイル名：	SboSvrPuzzleReplay.cpp										 */
/* 概要：		落ち物パズルのリプレイ（保存する一覧・再生の選び方）(実装ファイル) */
/* ========================================================================= */
/*
 * 仕様は docs/falling-puzzle.md の「リプレイ」。パケットの記録と再生の中身は common/PuzzleReplay.h。
 * ひとり用のゲームで出た得点のリプレイを、リプレイ自身の上位 10 件（落ち物全体で 1 つの枠。得点の高い順、同点は古い方が上）だけ持つ。
 * 10 件未満なら必ず保存、10 件いっぱいなら最下位より高い得点の時だけ保存して最下位を押し出す。ランキング（記録）の判定とは独立。
 * 再生の順番（台ごと・メモリ上）：順番（既定。1 位から順に、最後まで行ったら 1 位へ）・ランダム・順位指定（順位はリプレイ内の順位）・停止（デモしない）。
 * 台の盤面の大きさ（横×縦）と同じ記録だけをその台で流す（台ごとに盤面の大きさを変えられるので、違う大きさの盤面は台の枠に収まらない）。
 */
#include "include.h"
#include "Glbldata.h"
#include "SboSvrPuzzle.h"
#include "SboSvrPuzzleReplay.h"
#include "../../common/FallingPuzzle.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

std::vector<PuzzleReplayData> g_aPuzzleReplay;

/* 台ごとの再生の順番（メモリ上だけ。台が少ないので配列を探す） */
struct ReplayTableMode {
	DWORD	dwNpc, dwMapID;
	int		nMode, nRank, nCursor;		/* nCursor＝順番再生で次に流すのは再生できる一覧の何番目か */
};
static std::vector<ReplayTableMode> s_aTableMode;

static ReplayTableMode *FindMode(DWORD dwNpc, DWORD dwMapID, BOOL bCreate)
{
	size_t i;
	ReplayTableMode M;

	for (i = 0; i < s_aTableMode.size (); i ++) {
		if ((s_aTableMode[i].dwNpc == dwNpc) && (s_aTableMode[i].dwMapID == dwMapID)) {
			return &s_aTableMode[i];
		}
	}
	if (!bCreate) {
		return NULL;
	}
	M.dwNpc = dwNpc; M.dwMapID = dwMapID; M.nMode = PZREPLAY_MODE_ORDER; M.nRank = 1; M.nCursor = 0;
	s_aTableMode.push_back (M);
	return &s_aTableMode.back ();
}

void PuzzleReplayClear(void)
{
	g_aPuzzleReplay.clear ();
	PuzzleReplayResetCursor ();
}

int PuzzleReplayCount(void)
{
	return (int)g_aPuzzleReplay.size ();
}

void PuzzleReplayDateString(char *pszOut, int nSize)
{
	time_t t = (time_t)((g_dwPuzzleNowOverride != 0) ? g_dwPuzzleNowOverride : (DWORD)time (NULL)) + 9 * 60 * 60;	/* 日本時間は UTC より 9 時間進んでいる */
	struct tm *pTm = gmtime (&t);

	if (pTm == NULL) {
		pszOut[0] = 0;
		return;
	}
	_snprintf (pszOut, nSize, "%04d/%02d/%02d %02d:%02d", pTm->tm_year + 1900, pTm->tm_mon + 1, pTm->tm_mday, pTm->tm_hour, pTm->tm_min);
	pszOut[nSize - 1] = 0;
}

int PuzzleReplayAdd(PuzzleReplayData &D)
{
	/* リプレイ自身の上位 10 件に入らない得点は、確かめる前に捨てる */
	{
		std::vector<PuzzleReplayData> aTry = g_aPuzzleReplay;

		if (PuzzleReplayInsert (aTry, D) == 0) {
			return 0;
		}
	}
	/* 記録が筋の通ったもの（最初から最後まで・得点が最後と一致）だけ残す */
	if (!PuzzleReplayVerify (D)) {
		return 0;
	}
	return PuzzleReplayInsert (g_aPuzzleReplay, D);
}

int PuzzleReplayPlaylist(int nCols, int nRows, int *panIdx, int *panRank, int nMax)
{
	int i, n = 0;

	/* 一覧は得点の高い順なので、添字 + 1 がリプレイ内の順位 */
	for (i = 0; (i < (int)g_aPuzzleReplay.size ()) && (n < nMax); i ++) {
		if (!g_aPuzzleReplay[i].Playable () || (g_aPuzzleReplay[i].Log.nCols != nCols) || (g_aPuzzleReplay[i].Log.nRows != nRows)) {
			continue;
		}
		if (panIdx) panIdx[n] = i;
		if (panRank) panRank[n] = i + 1;
		n ++;
	}
	return n;
}

void PuzzleReplaySetMode(DWORD dwNpc, DWORD dwMapID, int nMode, int nRank)
{
	ReplayTableMode *pM = FindMode (dwNpc, dwMapID, TRUE);

	pM->nMode = nMode;
	pM->nRank = nRank;
	pM->nCursor = 0;
}

int PuzzleReplayGetMode(DWORD dwNpc, DWORD dwMapID, int *pnRank)
{
	ReplayTableMode *pM = FindMode (dwNpc, dwMapID, FALSE);

	if (pnRank) {
		*pnRank = pM ? pM->nRank : 1;
	}
	return pM ? pM->nMode : PZREPLAY_MODE_ORDER;
}

void PuzzleReplayResetCursor(void)
{
	size_t i;

	for (i = 0; i < s_aTableMode.size (); i ++) {
		s_aTableMode[i].nCursor = 0;
	}
}

const PuzzleReplayData *PuzzleReplayPick(DWORD dwNpc, DWORD dwMapID, int nCols, int nRows, int *pnRank)
{
	int anIdx[PZR_KEEP_MAX], anRank[PZR_KEEP_MAX], n, nPick;
	ReplayTableMode *pM = FindMode (dwNpc, dwMapID, TRUE);

	n = PuzzleReplayPlaylist (nCols, nRows, anIdx, anRank, PZR_KEEP_MAX);
	nPick = PuzzleReplayChoose (pM->nMode, pM->nRank, &pM->nCursor, anRank, n, (unsigned int)rand ());
	if (nPick < 0) {
		return NULL;		/* 0 件・停止・その順位のリプレイが無い（再生しない） */
	}
	if (pnRank) {
		*pnRank = anRank[nPick];
	}
	return &g_aPuzzleReplay[anIdx[nPick]];
}
