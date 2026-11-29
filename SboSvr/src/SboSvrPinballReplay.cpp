/* ========================================================================= */
/* ファイル名：	SboSvrPinballReplay.cpp										 */
/* 概要：		ピンボールのリプレイ（保存する一覧・再生の選び方）(実装ファイル)	 */
/* ========================================================================= */
/*
 * 仕様は docs/pinball.md の「リプレイ」。入力の記録と再生の中身は common/PinballReplay.h。
 * ランキング（ハイスコア g_PinballScoreRec）の上位 10 件のうち、ひとり用のゲームで出た得点のリプレイだけを持つ。
 * 名前と得点がランキングの 1 件と同じものだけが残る（ランキングから落ちる・同じ名前の良い記録で上書きされると消える）。
 * 再生の順番：順番（既定。1 位から順に、最後まで行ったら 1 位へ）・ランダム・順位指定。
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

/* ランキング（ハイスコア）の何位か（0=載っていない）。名前と得点が同じもの */
static int RankOf(const PinballReplayData &D)
{
	int i;

	for (i = 0; i < g_PinballScoreRec.nCount; i ++) {
		if (PuzzleRecordList::SameName (g_PinballScoreRec.aRec[i].szName, D.szName) && (g_PinballScoreRec.aRec[i].dwValue == D.dwScore)) {
			return i + 1;
		}
	}
	return 0;
}

void PinballReplaySync(void)
{
	int i;

	for (i = (int)g_aPinballReplay.size () - 1; i >= 0; i --) {
		if (RankOf (g_aPinballReplay[i]) == 0) {
			g_aPinballReplay.erase (g_aPinballReplay.begin () + i);
		}
	}
}

int PinballReplayAdd(PinballReplayData &D)
{
	int i;

	if ((D.aKey.empty ()) || ((int)D.aKey.size () > PBR_KEY_MAX) || (RankOf (D) == 0)) {
		return 0;
	}
	/* 再生して、得点が合うものだけ残す（記録に漏れがあるリプレイを出さない） */
	if (!PinballReplayVerify (D)) {
		return 0;
	}
	/* 同じ名前の古い記録は、ランキング側で置き換わっているので消える（Sync）。念のため同じ名前を先に外す */
	for (i = (int)g_aPinballReplay.size () - 1; i >= 0; i --) {
		if (PuzzleRecordList::SameName (g_aPinballReplay[i].szName, D.szName)) {
			g_aPinballReplay.erase (g_aPinballReplay.begin () + i);
		}
	}
	g_aPinballReplay.push_back (D);
	PinballReplaySync ();
	return 1;
}

int PinballReplayPlaylist(int *panIdx, int *panRank, int nMax)
{
	int nRank, i, n = 0;

	for (nRank = 1; nRank <= g_PinballScoreRec.nCount; nRank ++) {
		for (i = 0; i < (int)g_aPinballReplay.size (); i ++) {
			const PinballReplayData &D = g_aPinballReplay[i];

			if (!D.Playable () || (RankOf (D) != nRank)) {
				continue;
			}
			if (n < nMax) {
				if (panIdx) panIdx[n] = i;
				if (panRank) panRank[n] = nRank;
				n ++;
			}
			break;
		}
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
