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

/* 再生の順番（S キーのメニューなどから選ぶ。台ごとではなく全体の既定） */
enum {
	PBREPLAY_MODE_ORDER = 0,			/* ランキング上位から順番に（既定） */
	PBREPLAY_MODE_RANDOM,				/* ランダム */
	PBREPLAY_MODE_RANK,					/* 順位を指定（PinballReplaySetMode の nRank） */
};

extern void PinballReplayClear(void);										/* 全部消す（終了時・読み込み前。ファイルは消さない） */
extern void PinballReplayDateString(char *pszOut, int nSize);				/* 今の日時（日本時間）の文字列 "2026/11/29 12:34" */
extern int  PinballReplayAdd(PinballReplayData &D);							/* ゲーム終了時：ランキング（ハイスコア）に載っていて、再生して得点が合えば保存して 1。載らない・合わない時は 0。ランキングから落ちたリプレイは自動で消す */
extern void PinballReplaySync(void);										/* ランキングに載っていないリプレイを消す（読み込み後・追加後） */
extern int  PinballReplayPlaylist(int *panIdx, int *panRank, int nMax);	/* 再生できる一覧（ランキング順。g_aPinballReplay の添字と順位）。数を返す */
extern const PinballReplayData *PinballReplayPick(int *pnRank);			/* 次に再生するもの（モードに従う。無ければ NULL。順位を pnRank へ） */
extern void PinballReplaySetMode(int nMode, int nRank = 0);				/* 再生の順番を決める */
extern int  PinballReplayGetMode(void);
extern void PinballReplayResetCursor(void);									/* 順番再生の続きを最初（1 位）に戻す */
extern int  PinballReplayCount(void);										/* 持っている数（テスト用） */
