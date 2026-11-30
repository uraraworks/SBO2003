/* ========================================================================= */
/* ファイル名：	SboSvrPinballReplay.h										 */
/* 概要：		ピンボールのリプレイ（保存する一覧・再生の選び方）(定義ファイル)	 */
/* ========================================================================= */

#pragma once

#include "../../common/PinballReplay.h"

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern std::vector<PinballReplayData> g_aPinballReplay;						/* 持っているリプレイ全部（版が合わないものも持つ。保存する） */

/* 再生の順番（PBREPLAY_MODE_*）は common/PinballReplay.h。台ごとに持つ（台＝台NPC＋マップ。サーバーが動いている間だけ。再起動で既定の「順番」に戻る）。リプレイの一覧は全体で 1 つ */

extern void PinballReplayClear(void);										/* 全部消す（終了時・読み込み前。ファイルは消さない） */
extern void PinballReplayDateString(char *pszOut, int nSize);				/* 今の日時（日本時間）の文字列 "2026/11/29 12:34" */
extern int  PinballReplayAdd(PinballReplayData &D);							/* ゲーム終了時：リプレイ自身の上位 10 件に入り、再生して得点が合えば保存して順位（1〜）。入らない・合わない時は 0。いっぱいなら最下位を押し出す */
extern int  PinballReplayPlaylist(int *panIdx, int *panRank, int nMax);	/* 再生できる一覧（得点順。g_aPinballReplay の添字とリプレイ内の順位）。数を返す */
extern const PinballReplayData *PinballReplayPick(DWORD dwNpc, DWORD dwMapID, int *pnRank);	/* その台の次に再生するもの（台のモードに従う。無い・停止なら NULL。順位を pnRank へ） */
extern void PinballReplaySetMode(DWORD dwNpc, DWORD dwMapID, int nMode, int nRank = 0);	/* その台の再生の順番を決める（順番の続きは 1 位に戻る） */
extern int  PinballReplayGetMode(DWORD dwNpc, DWORD dwMapID, int *pnRank = NULL);	/* その台の再生の順番（決めていなければ PBREPLAY_MODE_ORDER） */
extern void PinballReplayResetCursor(void);									/* 順番再生の続きを全台とも最初（1 位）に戻す */
extern int  PinballReplayCount(void);										/* 持っている数（テスト用） */
