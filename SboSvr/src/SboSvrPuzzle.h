/* ========================================================================= */
/* ファイル名：	SboSvrPuzzle.h												 */
/* 概要：		落ち物パズルの台（台NPC・席・ゲームの進行）の処理(定義ファイル) */
/* 作成日：		2026/11/24													 */
/* ========================================================================= */

#pragma once

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern BOOL PuzzleIsTableNpc(PCHARINFO pNpc);								/* 台詞が "@p" で始まる台NPCか */
extern void PuzzleSit(PCHARINFO pChar, PCHARINFO pNpc, BOOL bCoinUsed = FALSE, int nChoice = 0);	/* 台の座る場所のマスで席に座る（座る場所以外では何もしない）。Sキー：無料の台だけ始まる（有料の台は案内だけ）。bCoinUsed=TRUE（道具のコインから）：コインを使って始まる */
extern BOOL PuzzleAnswer(PCHARINFO pChar, DWORD dwNpcTblID, BOOL bYes);					/* 「乱入しますか？」（ペアの台でひとりが遊んでいる所へ座る時の問い）の答え。この問いへの答えなら TRUE（はい=乱入して対戦・いいえ=ひとりで遊ぶ）。そうでなければ FALSE */
extern BOOL PuzzleUseItem(PCHARINFO pChar, WORD wItem);						/* 道具を使った時の処理。座る場所のマスでその台のコインなら席に座って始める（TRUE）。当てはまらなければ FALSE */
extern BOOL PuzzleOnSeatCell(PCHARINFO pChar, PCHARINFO pNpc);				/* pChar が台NPCの「座る場所」のマスの上にいるか（同じマップ・空間。台詞の 9・10 番目。既定は台NPCの 1 つ下） */
extern BYTE PuzzleGhostForSend(PCHARINFO pChar);							/* CMD_CHARINFO に載せる byGhost（台NPCは体を描かない CHARGHOST_NAMEONLY に上書き。ほかは pChar->byGhost） */
extern BOOL PuzzleIsSeated(PCHARINFO pChar);								/* 席に座っているか（座っている間は歩けない） */
extern void PuzzleKey(PCHARINFO pChar, BYTE byKey, DWORD dwSerial = 0);							/* 座っている人のキー入力（PUZZLEKEY_*） */
extern void PuzzleProc(void);												/* 周期処理（g_dwTime の経過時間で落下を進める。メインループから毎回呼ぶ） */
extern void PuzzleOnLeave(PCHARINFO pChar);									/* 切断・マップ移動などで席を立たせて台の状態を片付ける（本人へは何も送らない） */
extern int  PuzzleIdleCount(void);											/* 表に載っている待機中の台の数（近くに人がいる台と、最後の盤面を残している台。テスト用） */
extern int  PuzzleSeatCount(void);											/* 今座っている人の数（テスト用） */
extern BOOL PuzzleIsVersus(PCHARINFO pChar);								/* 対戦中か（テスト用） */
struct PuzzleGame;
extern PuzzleGame *PuzzleGetGame(PCHARINFO pChar);							/* 座っている人のゲーム（座っていなければ NULL。テスト用） */
extern int  PuzzleWinStreak(PCHARINFO pChar);								/* 座っている人の連勝数（座っていなければ 0。テスト用） */

/* リプレイ（ひとり用のゲームのハイスコアの再生。保存・順番の選び方は SboSvrPuzzleReplay.h。再生は待機中の台の近くに人がいる間だけ） */
extern BOOL PuzzleReplayStartAt(DWORD dwNpc, DWORD dwMapID, int nMode, int nRank);	/* その台の再生の順番（PZREPLAY_MODE_*。nRank は順位指定の時の順位）を決め、待機中の台ならすぐ流し始める（流し始めたら TRUE。席に誰かいる・台が表に無い・停止・流せるリプレイが無い時は FALSE） */
extern BOOL PuzzleReplayTalk(PCHARINFO pChar, PCHARINFO pNpc);			/* 台NPCに話しかけた時、座る場所のマス以外ならリプレイの順番のメニュー（「はい・いいえ」）を出して TRUE（座らない）。座る場所のマス・台でないNPCは FALSE（今まで通り座る） */
extern int  PuzzleReplayTableState(DWORD dwNpc, DWORD dwMapID, BOOL *pbDone, int *pnPackets);	/* 台のリプレイの様子（テスト用。再生中か最後の盤面を残している間は順位（1〜）、そうでなければ 0。pbDone に終わったか、pnPackets に流したパケットの数） */

/* ハイスコア・連勝記録（落ち物パズル全体で 1 つずつ。上位 PUZZLE_RECORD_MAX 件・1 キャラ 1 件・同点は先着。保存は SaveLoad/SboSvrSaveLoadPuzzleRecord.cpp） */
struct PuzzleRecordList;
extern PuzzleRecordList g_PuzzleScoreRec;									/* ハイスコア */
extern PuzzleRecordList g_PuzzleStreakRec;									/* 連勝記録 */
extern DWORD g_dwPuzzleNowOverride;											/* 0 以外ならこれを「今の時刻（UNIX 秒）」にする（テスト用） */
extern void PuzzleRecordClear(void);										/* 記録を全部消す（終了時・読み込み前） */
extern DWORD PuzzleDateJst(void);											/* 今日の日付（日本時間の年月日。20261125 の形） */
extern int  PuzzleRecordScore(LPCSTR pszName, DWORD dwScore);				/* ハイスコアに足す（順位 1〜10 か、入らなければ 0） */
extern int  PuzzleRecordStreak(LPCSTR pszName, DWORD dwStreak);				/* 連勝記録に足す（2 連勝以上だけ。順位 1〜10 か 0） */
extern BOOL PuzzleIsRecordNpc(PCHARINFO pNpc);								/* 台詞が "@h" で始まる掲示板NPCか（ハイスコア・連勝記録を見せる） */
extern BOOL PuzzleIsRecordText(LPCSTR pszMsg);								/* マップのメッセージ（調べるマス）が "@h" で始まるか（ランキングの掲示板パーツ。ハイスコア・連勝記録を見せる） */
extern void PuzzleRecordTalk(PCHARINFO pChar, PCHARINFO pNpc);				/* 掲示板NPCに話しかけた（本人にだけ、ハイスコアと連勝記録をメッセージで出す） */
extern void PuzzleRecordMessage(char *pszOut, int nSize);					/* 掲示板に出す文を作る（テスト用に外へ出している。@1=改行・@0=入力待ち） */
extern std::string RecordShortName(LPCSTR pszName);					/* 掲示板に出す名前（表示幅 12 で切る。ピンボールのランキングも使う） */
