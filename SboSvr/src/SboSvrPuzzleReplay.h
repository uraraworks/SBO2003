/* ========================================================================= */
/* ファイル名：	SboSvrPuzzleReplay.h										 */
/* 概要：		落ち物パズルのリプレイ（保存する一覧・再生の選び方）(定義ファイル) */
/* ========================================================================= */

#pragma once

#include "../../common/PuzzleReplay.h"

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern std::vector<PuzzleReplayData> g_aPuzzleReplay;						/* 持っているリプレイ全部（版が合わないものも持つ。保存する） */

/* 再生の順番（PZREPLAY_MODE_*）は common/PuzzleReplay.h。台ごとに持つ（台＝台NPC＋マップ。サーバーが動いている間だけ。再起動で既定の「順番」に戻る）。リプレイの一覧は全体で 1 つ */

extern void PuzzleReplayClear(void);										/* 全部消す（終了時・読み込み前。ファイルは消さない） */
extern void PuzzleReplayDateString(char *pszOut, int nSize);				/* 今の日時（日本時間）の文字列 "2026/11/29 12:34" */
extern int  PuzzleReplayAdd(PuzzleReplayData &D);							/* ゲーム終了時：記録が筋の通ったもので、リプレイ自身の上位 10 件に入れば保存して順位（1〜）。入らない・通らない時は 0。いっぱいなら最下位を押し出す */
extern int  PuzzleReplayPlaylist(int nCols, int nRows, int *panIdx, int *panRank, int nMax);	/* 再生できる一覧（得点順。盤面の大きさが nCols×nRows のものだけ。g_aPuzzleReplay の添字とリプレイ内の順位）。数を返す */
extern const PuzzleReplayData *PuzzleReplayPick(DWORD dwNpc, DWORD dwMapID, int nCols, int nRows, int *pnRank);	/* その台の次に再生するもの（台のモードに従う。無い・停止なら NULL。順位を pnRank へ） */
extern void PuzzleReplaySetMode(DWORD dwNpc, DWORD dwMapID, int nMode, int nRank = 0);	/* その台の再生の順番を決める（順番の続きは 1 位に戻る） */
extern int  PuzzleReplayGetMode(DWORD dwNpc, DWORD dwMapID, int *pnRank = NULL);	/* その台の再生の順番（決めていなければ PZREPLAY_MODE_ORDER） */
extern void PuzzleReplayResetCursor(void);									/* 順番再生の続きを全台とも最初（1 位）に戻す */
extern int  PuzzleReplayCount(void);										/* 持っている数（盤面の大きさ・版に関係なく全部。メニューの順位の数・テスト用） */
