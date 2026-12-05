/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* ファイル名：	SboSvrTalk.h												 */
/* 概要：		キャラのフラグと会話データの処理(定義ファイル)				 */
/* 作成日：		2026/11/15													 */
/* ========================================================================= */

#pragma once

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
/* フラグ（印 0〜1023・数値 0〜127）。範囲の外の番号は何もしない（読むと 0） */
extern BOOL FlagBitGet(const BYTE *pbyFlag, int nNo);					/* 印が立っているか */
extern void FlagBitSet(BYTE *pbyFlag, int nNo, BOOL bOn);				/* 印を立てる・消す */
extern BYTE FlagNumGet(const BYTE *pbyFlagNum, int nNo);				/* 数値を読む */
extern void FlagNumSet(BYTE *pbyFlagNum, int nNo, int nVal);			/* 数値を ○にする（0〜255 に収める） */
extern void FlagNumAdd(BYTE *pbyFlagNum, int nNo, int nVal);			/* 数値に ○足す（255 で止まる） */
extern void FlagNumAct(BYTE *pbyFlagNum, int nNo, BYTE byOp, BYTE byVal);	/* 数値を動かす（byOp は TALKNUMOP_*。番号が「無し」なら何もしない） */
extern void FlagApplyQuestDone(PCHARINFO pChar, const QUESTINFO *pQuest);	/* 依頼を完了した時の印・数値の動きを反映する */

extern BOOL FlagCondMatch(const WORD *pawNeed, const WORD *pawNot, const BYTE *pbyCondNo, const BYTE *pbyCondCmp, const BYTE *pbyCondVal, const BYTE *pbyFlag, const BYTE *pbyFlagNum);	/* 印・数値の条件（会話データの行と物語の目的で共通）に全部合うか */

/* 会話データ */
extern BOOL TalkIsNpc(PCHARINFO pNpc);									/* 台詞が "@t" と数字で始まるか（会話データの NPC） */
extern int  TalkGetNo(PCHARINFO pNpc);									/* 会話セット番号（"@tNNN" の NNN） */
extern PTALKINFO TalkFind(int nNo);										/* 会話セット番号から探す（無い・削除済みは NULL） */
extern int  TalkPickLine(const TALKINFO *pTalk, const BYTE *pbyFlag, const BYTE *pbyFlagNum, int nLevel, WORD wQuestID, BYTE byQuestStep, const WORD *pwItem, const WORD *pwImportant, DWORD dwRand);	/* 条件に合う行を選ぶ（無ければ -1。wQuestID・byQuestStep は話した人が今受けている依頼と段（0=受けていない）。dwRand は同じ順位が複数ある時のくじ） */
extern void TalkApplyLine(const TALKLINEINFO *pLine, BYTE *pbyFlag, BYTE *pbyFlagNum);	/* 話した後の印・数値の動きを反映する */
extern PSCENEINFO SceneFind(int nNo);									/* 寸劇番号から探す（無い・使わない状態は NULL） */
extern BOOL SceneSend(PCHARINFO pChar, WORD wScene);					/* 寸劇を本人にだけ送る（番号が 0・無い・使わない状態・手順が無い時は送らず FALSE） */
extern void TalkNpcTalk(PCHARINFO pChar, PCHARINFO pNpc);				/* 会話データの NPC に話しかけた（行を選び、印を動かし、本人にだけ台詞を送る） */
extern void TalkAnswer(PCHARINFO pChar, DWORD dwNpcTblID, BOOL bYes);	/* 「はい・いいえ」の答え（保留中の問いが有効な時だけ、はい=反映・いいえ=返事。無効なら黙って捨てる） */

/* 「はい・いいえ」で聞く行の保留中の問い（キャラごとに 1 つ。保存しない） */
typedef struct _TALKPEND {
	WORD		wTalkNo;											/* 会話セット番号 */
	BYTE		byLine;												/* 行の番号 */
	DWORD		dwNpcTblID;											/* 話しかけた NPC のテーブルID */
	DWORD		dwTime;												/* 問いかけた時刻（timeGetTime） */
	DWORD		dwMapID;											/* 問いかけた時にいたマップ */
	DWORD		dwSpaceID;											/* 問いかけた時にいた空間 */
} TALKPEND;
/* 会話で印・数値が動いた時の「見え直し・寸劇」の保留（台詞の窓を閉じるまで送らない。キャラごとに 1 つ。保存しない） */
extern BOOL TalkViewPending(DWORD dwTblID);							/* 保留があるか */
extern void TalkViewFlush(PCHARINFO pChar);							/* 保留していた見え直し・目的・寸劇を本人に送る（窓を閉じた知らせ CMD_TALKCLOSE・別の NPC に話した時。保留が無ければ何もしない） */
extern void TalkViewMid(PCHARINFO pChar);							/* 台詞の途中の「ここで反映」（@v）：保留を送り、送り終えた合図 CMD_TALKCLOSE（byData=1）を返す */
extern void TalkViewProc(PCHARINFO pChar);							/* 毎回の処理から呼ぶ（歩いた・マップや空間が変わった・TALK_VIEW_TIMEOUT 経った時に送る） */
extern void TalkViewClear(DWORD dwTblID);							/* 保留を捨てる（切断した時。送らない） */
extern TALKPEND *TalkPendGet(DWORD dwTblID);							/* 保留中の問い（無ければ NULL） */
extern void TalkPendClear(DWORD dwTblID);								/* 保留中の問いを消す（ログアウト・別の NPC に話した時） */

/* Copyright(C)URARA-works 2003-2005 */
