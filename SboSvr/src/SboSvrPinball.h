/* ========================================================================= */
/* ファイル名：	SboSvrPinball.h												 */
/* 概要：		ピンボールの台（台NPC・席・ゲームの進行）の処理(定義ファイル)	 */
/* 作成日：		2026/11/26													 */
/* ========================================================================= */

#pragma once

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern BOOL PinballIsTableNpc(PCHARINFO pNpc);								/* 台詞が "@i<番号>" で、その番号のサブゲーム情報がピンボールの台NPCか */
extern BOOL PinballIsMarkedNpc(PCHARINFO pNpc);								/* 台詞が "@i" で始まるNPCか（台にならない時も、台詞を読み上げないために使う） */
extern BOOL PinballAnswer(PCHARINFO pChar, DWORD dwNpcTblID, BOOL bYes);		/* 「乱入しますか？」「乱入されてもよいですか？」などへの答え（CMD_TALKANSWER。問いを出していなければ FALSE） */
extern void PinballSit(PCHARINFO pChar, PCHARINFO pNpc, BOOL bCoinUsed = FALSE, int nChoice = 0, int nBoard = -1);	/* 台の座る場所のマスで席に座る（座る場所以外では何もしない）。Sキー：無料の台だけ始まる（有料の台は案内だけ）。bCoinUsed=TRUE（道具のコインから）：コインを使って始まる。nChoice は PinballAnswer が渡す（0=最初の呼び出し・1=乱入する・2=ひとりで遊ぶ・3=乱入OK・4=乱入NG）。nBoard は選んだ盤（選べる盤の並びの添字。-1=まだ選んでいない。選べる盤が 2 件以上なら盤の選択モードにして座る。選択モードの X で、選んだ盤を付けてやり直される） */
extern BOOL PinballUseItem(PCHARINFO pChar, WORD wItem);					/* 道具を使った時の処理。座る場所のマスでその台のコインなら席に座って始める（TRUE）。当てはまらなければ FALSE */
extern BOOL PinballIsSeated(PCHARINFO pChar);								/* 席に座っているか（座っている間は歩けない） */
extern void PinballKey(PCHARINFO pChar, BYTE byKey, DWORD dwSerial = 0);	/* 座っている人のキー入力（PINBALLKEY_*。押した時・離した時）。リプレイの流し方を選んでいる人（座っていない）の ←→・X・ESC もここで受ける */
extern void PinballProc(void);												/* 周期処理（g_dwTime の経過時間で固定ステップを進める。メインループから毎回呼ぶ） */
extern void PinballOnLeave(PCHARINFO pChar);								/* 切断・マップ移動などで席を立たせて台の状態を片付ける（本人へは何も送らない） */
extern int  PinballSeatCount(void);											/* 今座っている人の数（テスト用） */
extern int  PinballIdleCount(void);											/* 表に載っている待機中の台の数（テスト用） */

/* ランキング（ピンボール全体で 1 つずつ。上位 PUZZLE_RECORD_MAX 件・1 キャラ 1 件・同点は先着。型は落ち物と同じ PuzzleRecordList。保存は SaveLoad/SboSvrSaveLoadPinballRecord.cpp） */
struct PuzzleRecordList;
extern PuzzleRecordList g_PinballScoreRec;									/* ハイスコア（ひとり練習のゲームオーバー時の得点） */
extern PuzzleRecordList g_PinballStreakRec;									/* 連勝記録（対戦の連勝数） */
extern void PinballRecordClear(void);										/* 記録を全部消す（終了時・読み込み前） */
extern int  PinballRecordScore(LPCSTR pszName, DWORD dwScore);				/* ハイスコアに足す（順位 1〜10 か、入らなければ 0） */
extern int  PinballRecordStreak(LPCSTR pszName, DWORD dwStreak);			/* 連勝記録に足す（2 連勝以上だけ。順位 1〜10 か 0） */
extern BOOL PinballIsRecordNpc(PCHARINFO pNpc);								/* 台詞が "@l" で始まる掲示板NPCか（ハイスコア・連勝記録を見せる） */
extern BOOL PinballIsRecordText(LPCSTR pszMsg);								/* マップのメッセージ（調べるマス）が "@l" で始まるか */
extern void PinballRecordTalk(PCHARINFO pChar, PCHARINFO pNpc);				/* 掲示板NPCに話しかけた（本人にだけメッセージで出す） */
extern void PinballRecordMessage(char *pszOut, int nSize);					/* 掲示板に出す文を作る（テスト用に外へ出している。@1=改行・@0=入力待ち） */
/* リプレイ（保存・順番の選び方は SboSvrPinballReplay.h。再生は待機中の台の近くに人がいる間だけ） */
extern BOOL PinballReplayStartAt(DWORD dwNpc, DWORD dwMapID, int nMode, int nRank);	/* その台の再生の順番（PBREPLAY_MODE_*。nRank は順位指定の時の順位）を決め、待機中ならその順番で始める（停止なら今の再生を止める）。始めた時 TRUE */
extern BOOL PinballReplayTalk(PCHARINFO pChar, PCHARINFO pNpc);			/* 台NPCに話しかけた時、座る場所のマス以外ならリプレイの流し方の選択（←→で切り替え・Xで決定。選んでいる人のキーは PinballKey が先に受ける）を始めて TRUE。座る場所のマスなら何もせず FALSE（呼んだ側が PinballSit する） */
extern int  PinballReplayTableState(DWORD dwNpc, DWORD dwMapID, BOOL *pbDone, DWORD *pdwStep);	/* 台のリプレイの様子（テスト用。再生中か最後の盤面を残している間は順位、そうでなければ 0） */
struct PinballGame;
extern PinballGame *PinballGetGame(PCHARINFO pChar);						/* 座っている人のゲーム（座っていなければ NULL。テスト用） */
