/* ========================================================================= */
/* ファイル名：	SboSvrPinballReplay.cpp										 */
/* 概要：		ピンボールのリプレイ（保存する一覧・再生の選び方）(実装ファイル)	 */
/* ========================================================================= */
/*
 * 仕様は docs/pinball.md の「リプレイ」。入力の記録と再生の中身は common/PinballReplay.h。
 * ひとり用のゲームで出た得点のリプレイを、リプレイ自身の上位 10 件（台全体で 1 つの枠。得点の高い順、同点は古い方が上）だけ持つ。
 * 10 件未満なら必ず保存、10 件いっぱいなら最下位より高い得点の時だけ保存して最下位を押し出す。ランキング（記録）の判定とは独立。
 * 再生の順番：順番（既定。1 位から順に、最後まで行ったら 1 位へ）・ランダム・順位指定（順位はリプレイ内の順位）。
 */
#include "include.h"
#include "Glbldata.h"
#include "SboSvrPinball.h"
#include "SboSvrPuzzle.h"
#include "SboSvrPinballReplay.h"
#include "../../common/FallingPuzzle.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

std::vector<PinballReplayData> g_aPinballReplay;

static int s_nMode = PBREPLAY_MODE_ORDER;
static int s_nModeRank = 1;
static int s_nCursor = 0;			/* 順番再生：次に流すのは再生できる一覧の何番目か */

void PinballReplayClear(void)
{
	g_aPinballReplay.clear ();
	s_nCursor = 0;
}

int PinballReplayCount(void)
{
	return (int)g_aPinballReplay.size ();
}

void PinballReplayDateString(char *pszOut, int nSize)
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

int PinballReplayAdd(PinballReplayData &D)
{
	if ((D.aKey.empty ()) || ((int)D.aKey.size () > PBR_KEY_MAX)) {
		return 0;
	}
	/* リプレイ自身の上位 10 件に入らない得点は、再生する前に捨てる */
	{
		std::vector<PinballReplayData> aTry = g_aPinballReplay;

		if (PinballReplayInsert (aTry, D) == 0) {
			return 0;
		}
	}
	/* 再生して、得点が合うものだけ残す（記録に漏れがあるリプレイを出さない） */
	if (!PinballReplayVerify (D)) {
		return 0;
	}
	return PinballReplayInsert (g_aPinballReplay, D);
}

int PinballReplayPlaylist(int *panIdx, int *panRank, int nMax)
{
	int i, n = 0;

	/* 一覧は得点の高い順なので、添字 + 1 がリプレイ内の順位 */
	for (i = 0; (i < (int)g_aPinballReplay.size ()) && (n < nMax); i ++) {
		if (!g_aPinballReplay[i].Playable ()) {
			continue;
		}
		if (panIdx) panIdx[n] = i;
		if (panRank) panRank[n] = i + 1;
		n ++;
	}
	return n;
}

void PinballReplaySetMode(int nMode, int nRank)
{
	s_nMode = nMode;
	s_nModeRank = nRank;
}

int PinballReplayGetMode(void)
{
	return s_nMode;
}

void PinballReplayResetCursor(void)
{
	s_nCursor = 0;
}

const PinballReplayData *PinballReplayPick(int *pnRank)
{
	int anIdx[PUZZLE_RECORD_MAX], anRank[PUZZLE_RECORD_MAX], n, nPick = 0, i;

	n = PinballReplayPlaylist (anIdx, anRank, PUZZLE_RECORD_MAX);
	if (n <= 0) {
		return NULL;
	}
	if (s_nMode == PBREPLAY_MODE_RANDOM) {
		nPick = rand () % n;
	} else if (s_nMode == PBREPLAY_MODE_RANK) {
		nPick = -1;
		for (i = 0; i < n; i ++) {
			if (anRank[i] == s_nModeRank) {
				nPick = i;
			}
		}
		if (nPick < 0) {
			return NULL;		/* その順位のリプレイが無い（再生できない） */
		}
	} else {
		if (s_nCursor >= n) {
			s_nCursor = 0;
		}
		nPick = s_nCursor;
		s_nCursor ++;
	}
	if (pnRank) {
		*pnRank = anRank[nPick];
	}
	return &g_aPinballReplay[anIdx[nPick]];
}
