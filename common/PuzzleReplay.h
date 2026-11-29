/* ========================================================================= */
/* ファイル名：	PuzzleReplay.h												 */
/* 概要：		落ち物パズルのリプレイ（観戦者に送るパケットの記録と再生）。サーバーと単体テストで共通	 */
/*				common/FallingPuzzle.h だけに依存（通信・時計を知らない）。			 */
/*				単体テスト: tests/server/falling_puzzle_test.cpp				 */
/* ========================================================================= */
/*
 * 考え方：落ち物は、落下・固定の猶予が時刻（ms）に依存するので、入力だけでは同じ結果を再現しきれない。
 *   そこで、観戦者に送っている CMD_PUZZLESTATE（変わった時だけ送る。盤面全体 FULL・位置だけ MOVE・終わり OVER）を、
 *   「記録を始めてからの経過 ms ＋パケットの中身」で記録し、再生は同じパケットを時刻どおりに流すだけにする（別のゲームは動かさない）。
 *   パケットの中身のうち、遊んでいる間に変わる欄（落ち物・次・レベル・ライン・得点・盤面）だけを持つ。
 *   台の位置・帯の側・台NPCの番号・byMine・byIdle・dwAck・対戦の欄は、流す台と受け取る人で決まるので記録しない（ひとり用だけ記録する）。
 * 記録の版（PZR_REPLAY_VER）：CMD_PUZZLESTATE の形・意味が変わる（パケットから拾う欄が変わる）時や、記録の持ち方を変える時は 1 上げる。
 *   違う版の記録は再生しない（保存ファイルは消さない。PuzzleReplayConvert に変換を足せば、古い記録を今の版にできる）。
 */

#pragma once

#include "FallingPuzzle.h"
#include <string.h>
#include <vector>

#define PZR_REPLAY_VER		(1)			/* 記録の版（通信の形が変わったら上げる） */
#define PZR_GAME_PUZZLE		(1)			/* ゲーム種別（ほかのゲームのリプレイを足す時の区別） */
#define PZR_NAME_BUF		(64)		/* 名前の欄（終端込み） */
#define PZR_DATE_BUF		(24)		/* 日時の欄（"2026/11/29 12:34" 終端込み） */
#define PZR_KEEP_MAX		(10)		/* 保存するリプレイの数（得点の高い順に 10 件。落ち物全体で 1 つの枠） */
#define PZR_PKT_MAX			(20000)		/* 1 つの記録に残すパケットの数の上限（超えたら保存しない） */
#define PZR_STREAM_MAX		(160 * 1024)	/* 1 つの記録を保存用の並びにした時の大きさの上限（バイト。超えたら保存しない） */
#define PZR_MS_MAX			(3600 * 1000)	/* 1 つの記録の長さの上限（1 時間。これを超えたら壊れた記録とみなす） */

/* 記録するパケットの種類（common/TypedefCommon.h の PUZZLESTATE_* と同じ値。サーバー側で static_assert で確かめている） */
enum {
	PZR_KIND_FULL = 1,		/* 盤面全体（盤面が続く） */
	PZR_KIND_MOVE = 2,		/* 落ち物の位置・向きだけ（前の盤面を使う） */
	PZR_KIND_OVER = 3,		/* ゲームオーバー（盤面が続く。必ず最後の 1 つ） */
};

/* パケット 1 つぶんの、記録する中身 */
struct PuzzleReplayPkt {
	unsigned int	dwMs;			/* 記録を始めてからの経過 ms */
	unsigned char	byKind;			/* PZR_KIND_* */
	unsigned char	byPiece;		/* 操作中の落ち物の種類 */
	unsigned char	byRot;			/* 向き */
	unsigned char	byNext;			/* 次の落ち物 */
	unsigned char	byLevel;
	signed char		cX;				/* 落ち物の箱の左上 */
	signed char		cY;
	unsigned short	wLines;
	unsigned int	dwScore;
	int				nBoard;			/* FULL・OVER の時、盤面が aBoard の何バイト目からか（MOVE は -1） */

	PuzzleReplayPkt() : dwMs (0), byKind (0), byPiece (0), byRot (0), byNext (0), byLevel (0), cX (0), cY (0), wLines (0), dwScore (0), nBoard (-1) {}
	/* 盤面の欄が MOVE 以外の時に続くか */
	bool HasBoard(void) const { return byKind == PZR_KIND_FULL || byKind == PZR_KIND_OVER; }
	/* 次・レベル・ライン・得点が同じか（MOVE を短く持てるか） */
	bool SameTail(const PuzzleReplayPkt &o) const { return byNext == o.byNext && byLevel == o.byLevel && wLines == o.wLines && dwScore == o.dwScore; }
	/* 中身が同じか（盤面の中身は含まない。時刻は含む） */
	bool SameFields(const PuzzleReplayPkt &o) const
	{
		return dwMs == o.dwMs && byKind == o.byKind && byPiece == o.byPiece && byRot == o.byRot && cX == o.cX && cY == o.cY && SameTail (o);
	}
};

/* パケットの並び（盤面の大きさ・パケット・盤面のバイト列）。記録・保存する 1 件・再生が持つ */
struct PuzzleReplayLog {
	int									nCols, nRows;
	std::vector<PuzzleReplayPkt>		aPkt;
	std::vector<unsigned char>			aBoard;			/* FULL・OVER の盤面を、nCols*nRows バイトずつ続けて持つ */
	size_t								nBytes;			/* 保存用の並び（Encode）にした時の大きさ */

	PuzzleReplayLog() : nCols (0), nRows (0), nBytes (0) {}
	void Clear(void) { nCols = nRows = 0; aPkt.clear (); aBoard.clear (); nBytes = 0; }
	int Cells(void) const { return nCols * nRows; }

	/* 保存用の並びにした時の、パケット 1 つの大きさ（MOVE で次・レベル・ライン・得点が前と同じなら短く持つ。pPrev は 1 つ前。無ければ NULL） */
	size_t PktBytes(const PuzzleReplayPkt &P, const PuzzleReplayPkt *pPrev) const
	{
		if (P.byKind == PZR_KIND_MOVE && pPrev && P.SameTail (*pPrev)) {
			return 1 + 4 + 4;
		}
		return 1 + 4 + 4 + 2 + 2 + 4 + (P.HasBoard () ? (size_t)Cells () : 0);
	}
	/* パケットを 1 つ足す（盤面は FULL・OVER の時 nCols*nRows バイト）。上限を超えたら足さずに false */
	bool Add(const PuzzleReplayPkt &P, const unsigned char *pBoard)
	{
		PuzzleReplayPkt N = P;
		size_t nAdd = PktBytes (P, aPkt.empty () ? (const PuzzleReplayPkt *)0 : &aPkt.back ());

		if ((int)aPkt.size () >= PZR_PKT_MAX || nBytes + nAdd > (size_t)PZR_STREAM_MAX) {
			return false;
		}
		if (N.HasBoard ()) {
			N.nBoard = (int)aBoard.size ();
			aBoard.insert (aBoard.end (), pBoard, pBoard + Cells ());
		} else {
			N.nBoard = -1;
		}
		aPkt.push_back (N);
		nBytes += nAdd;
		return true;
	}
	/* 保存用のバイト列にする（先頭の 1 バイトの最上位ビット＝MOVE の短い形） */
	void Encode(std::vector<unsigned char> &aOut) const
	{
		size_t i;

		aOut.clear ();
		for (i = 0; i < aPkt.size (); i ++) {
			const PuzzleReplayPkt &P = aPkt[i];
			bool bShort = (P.byKind == PZR_KIND_MOVE) && (i > 0) && P.SameTail (aPkt[i - 1]);

			aOut.push_back ((unsigned char)(P.byKind | (bShort ? 0x80 : 0)));
			PutU32 (aOut, P.dwMs);
			aOut.push_back (P.byPiece);
			aOut.push_back (P.byRot);
			if (!bShort) {
				aOut.push_back (P.byNext);
				aOut.push_back (P.byLevel);
			}
			aOut.push_back ((unsigned char)P.cX);
			aOut.push_back ((unsigned char)P.cY);
			if (!bShort) {
				aOut.push_back ((unsigned char)(P.wLines & 0xFF));
				aOut.push_back ((unsigned char)(P.wLines >> 8));
				PutU32 (aOut, P.dwScore);
			}
			if (P.HasBoard ()) {
				aOut.insert (aOut.end (), aBoard.begin () + P.nBoard, aBoard.begin () + P.nBoard + Cells ());
			}
		}
	}
	/* 保存用のバイト列から戻す（nCols・nRows は先に決めておく）。形がおかしければ false（中身は捨てる） */
	bool Decode(const unsigned char *pData, size_t nLen)
	{
		size_t nPos = 0;
		bool bOk = true;

		aPkt.clear ();
		aBoard.clear ();
		nBytes = 0;
		if (nCols < 4 || nCols > PUZZLE_MAX_COLS || nRows < 4 || nRows > PUZZLE_MAX_ROWS) {
			return false;
		}
		while (nPos < nLen) {
			PuzzleReplayPkt P, *pPrev = aPkt.empty () ? (PuzzleReplayPkt *)0 : &aPkt.back ();
			unsigned char byHead = pData[nPos ++];
			bool bShort = (byHead & 0x80) != 0;
			size_t nNeed;

			P.byKind = (unsigned char)(byHead & 0x7F);
			if (P.byKind < PZR_KIND_FULL || P.byKind > PZR_KIND_OVER || (bShort && (P.byKind != PZR_KIND_MOVE || pPrev == 0))) {
				bOk = false;
				break;
			}
			nNeed = bShort ? (4 + 2 + 2) : (4 + 2 + 2 + 2 + 2 + 4);
			if (P.HasBoard ()) {
				nNeed += (size_t)Cells ();
			}
			if (nPos + nNeed > nLen) {
				bOk = false;
				break;
			}
			P.dwMs = GetU32 (pData + nPos); nPos += 4;
			P.byPiece = pData[nPos ++];
			P.byRot = pData[nPos ++];
			if (bShort) {
				P.byNext = pPrev->byNext; P.byLevel = pPrev->byLevel; P.wLines = pPrev->wLines; P.dwScore = pPrev->dwScore;
			} else {
				P.byNext = pData[nPos ++];
				P.byLevel = pData[nPos ++];
			}
			P.cX = (signed char)pData[nPos ++];
			P.cY = (signed char)pData[nPos ++];
			if (!bShort) {
				P.wLines = (unsigned short)(pData[nPos] | (pData[nPos + 1] << 8)); nPos += 2;
				P.dwScore = GetU32 (pData + nPos); nPos += 4;
			}
			if (P.HasBoard ()) {
				P.nBoard = (int)aBoard.size ();
				aBoard.insert (aBoard.end (), pData + nPos, pData + nPos + Cells ());
				nPos += (size_t)Cells ();
			}
			if ((int)aPkt.size () >= PZR_PKT_MAX) {
				bOk = false;
				break;
			}
			nBytes += PktBytes (P, pPrev);
			aPkt.push_back (P);
		}
		if (!bOk || nPos != nLen) {
			aPkt.clear ();
			aBoard.clear ();
			nBytes = 0;
			return false;
		}
		return true;
	}

private:
	static void PutU32(std::vector<unsigned char> &a, unsigned int dw)
	{
		a.push_back ((unsigned char)(dw & 0xFF));
		a.push_back ((unsigned char)((dw >> 8) & 0xFF));
		a.push_back ((unsigned char)((dw >> 16) & 0xFF));
		a.push_back ((unsigned char)((dw >> 24) & 0xFF));
	}
	static unsigned int GetU32(const unsigned char *p)
	{
		return (unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
	}
};

/* 遊んでいる間の記録（サーバーの台が持つ。席に座って始めた時に新しい台の表ごと作り直されるので、前のゲームの記録は残らない） */
struct PuzzleReplayRec {
	PuzzleReplayLog		Log;
	int					bStarted;		/* 最初のパケットを記録した（この時刻が 0 ms） */
	unsigned int		dwStart;		/* 最初のパケットの時刻（サーバーの g_dwTime） */
	int					bOverflow;		/* 上限を超えた（保存しない） */
	int					bInvalid;		/* ひとり用でなかった（対戦があった。保存しない） */

	PuzzleReplayRec() : bStarted (0), dwStart (0), bOverflow (0), bInvalid (0) {}
	void Clear(void) { Log.Clear (); bStarted = 0; dwStart = 0; bOverflow = 0; bInvalid = 0; }
	/* 時刻 dwNow に送ったパケット P（dwMs は無視して付け直す）を記録する。盤面の大きさは最初のパケットで決める */
	void Add(unsigned int dwNow, PuzzleReplayPkt P, const unsigned char *pBoard, int nCols, int nRows)
	{
		if (bInvalid || bOverflow) {
			return;
		}
		if (!bStarted) {
			if (P.byKind != PZR_KIND_FULL || nCols < 4 || nCols > PUZZLE_MAX_COLS || nRows < 4 || nRows > PUZZLE_MAX_ROWS) {
				bInvalid = 1;		/* 最初は盤面全体のはず（それ以外は始まりを見逃している） */
				return;
			}
			bStarted = 1;
			dwStart = dwNow;
			Log.nCols = nCols;
			Log.nRows = nRows;
		} else if (nCols != Log.nCols || nRows != Log.nRows) {
			bInvalid = 1;
			return;
		}
		P.dwMs = (unsigned int)(dwNow - dwStart);
		if (!Log.Add (P, pBoard)) {
			bOverflow = 1;
		}
	}
};

/* 保存するリプレイ 1 件 */
struct PuzzleReplayData {
	int				nVer;							/* 記録した時の版（PZR_REPLAY_VER） */
	int				nGame;							/* ゲーム種別（PZR_GAME_*） */
	char			szName[PZR_NAME_BUF];			/* プレイヤー名（記録した時点の文字列） */
	char			szDate[PZR_DATE_BUF];			/* 日時（記録した時点の文字列） */
	unsigned int	dwScore;						/* 得点 */
	PuzzleReplayLog	Log;							/* パケットの記録 */
	std::vector<unsigned char>	aRaw;				/* 今の版で読めなかった古い版の記録の中身（保存ファイルへそのまま書き戻す用。ある時は Log は空） */

	PuzzleReplayData() : nVer (0), nGame (PZR_GAME_PUZZLE), dwScore (0)
	{
		szName[0] = 0;
		szDate[0] = 0;
	}
	/* 今の版で再生できるか */
	int Playable(void) const
	{
		return (nVer == PZR_REPLAY_VER) && (nGame == PZR_GAME_PUZZLE) && !Log.aPkt.empty ();
	}
};

/* 再生の順番（台ごとに持つ。サーバーのメニューから選ぶ） */
enum {
	PZREPLAY_MODE_ORDER = 0,		/* リプレイの上位から順番に（既定） */
	PZREPLAY_MODE_RANDOM,			/* ランダム */
	PZREPLAY_MODE_RANK,				/* 順位を指定（その順位を繰り返し） */
	PZREPLAY_MODE_STOP,				/* 停止（デモしない） */
};

/* 再生できる一覧（得点順。panRank[i] はリプレイ内の順位）n 件から、次に流すものの添字を選ぶ。選べない（0 件・停止・指定の順位が無い）時は -1。
   順番は *pnCursor（次に流す添字。最後まで行ったら 0 へ戻る）を進める。ランダムは uRand（乱数）を件数で割った余り */
static inline int PuzzleReplayChoose(int nMode, int nRank, int *pnCursor, const int *panRank, int n, unsigned int uRand)
{
	int i, nCur;

	if ((n <= 0) || (nMode == PZREPLAY_MODE_STOP)) {
		return -1;
	}
	if (nMode == PZREPLAY_MODE_RANDOM) {
		return (int)(uRand % (unsigned int)n);
	}
	if (nMode == PZREPLAY_MODE_RANK) {
		for (i = 0; i < n; i ++) {
			if (panRank[i] == nRank) {
				return i;
			}
		}
		return -1;
	}
	nCur = pnCursor ? *pnCursor : 0;
	if ((nCur < 0) || (nCur >= n)) {
		nCur = 0;
	}
	if (pnCursor) {
		*pnCursor = nCur + 1;
	}
	return nCur;
}

/* リプレイの一覧（得点の高い順。同点は古い方が上）に 1 件足す：10 件未満なら必ず入り、10 件いっぱいなら最下位より高い時だけ
   入って最下位を押し出す（同点は古い方を残すので入らない）。入った順位（1〜）を返し、入らなければ 0。ランキング（記録）とは無関係 */
static inline int PuzzleReplayInsert(std::vector<PuzzleReplayData> &aList, const PuzzleReplayData &D)
{
	int nPos = 0;

	while ((nPos < (int)aList.size ()) && (aList[nPos].dwScore >= D.dwScore)) {
		nPos ++;
	}
	if (nPos >= PZR_KEEP_MAX) {
		return 0;
	}
	aList.insert (aList.begin () + nPos, D);
	if ((int)aList.size () > PZR_KEEP_MAX) {
		aList.resize (PZR_KEEP_MAX);
	}
	return nPos + 1;
}

/* 読み込んだ一覧を整える（得点の高い順・同点は読んだ順＝古い方が上・10 件まで） */
static inline void PuzzleReplayNormalize(std::vector<PuzzleReplayData> &aList)
{
	std::vector<PuzzleReplayData> aNew;
	size_t i;

	for (i = 0; i < aList.size (); i ++) {
		PuzzleReplayInsert (aNew, aList[i]);
	}
	aList.swap (aNew);
}

/* 古い版の記録を今の版に直す枠。直せたら 1。今は変換が無いので、版が合うものだけ 1。
   通信の形を変えて版を上げる時、古い記録のパケットをそのまま流して同じ見た目になる（＝変換不要）と確かめられたものは、
   ここで nVer を書き換えてよい */
static inline int PuzzleReplayConvert(PuzzleReplayData &D)
{
	return (D.nVer == PZR_REPLAY_VER) ? 1 : 0;
}

/* 記録が筋の通ったものか確かめる（保存の前・読み込みの後・テスト用）。通れば 1。
   盤面の大きさ・最初が FULL で 0 ms・時刻が戻らない・MOVE は盤面の後・OVER は最後に 1 つだけ・盤面の中身・得点が最後の OVER と一致 */
static inline int PuzzleReplayVerify(const PuzzleReplayData &D)
{
	const PuzzleReplayLog &L = D.Log;
	size_t i, nCells = (size_t)L.Cells ();
	unsigned int dwPrev = 0;

	if (L.nCols < 4 || L.nCols > PUZZLE_MAX_COLS || L.nRows < 4 || L.nRows > PUZZLE_MAX_ROWS) {
		return 0;
	}
	if (L.aPkt.size () < 2 || (int)L.aPkt.size () > PZR_PKT_MAX) {
		return 0;
	}
	if (L.aPkt[0].byKind != PZR_KIND_FULL || L.aPkt[0].dwMs != 0) {
		return 0;
	}
	for (i = 0; i < L.aPkt.size (); i ++) {
		const PuzzleReplayPkt &P = L.aPkt[i];

		if (P.dwMs < dwPrev || P.dwMs > (unsigned int)PZR_MS_MAX) {
			return 0;
		}
		dwPrev = P.dwMs;
		if (P.byKind < PZR_KIND_FULL || P.byKind > PZR_KIND_OVER) {
			return 0;
		}
		if ((P.byKind == PZR_KIND_OVER) != (i + 1 == L.aPkt.size ())) {
			return 0;
		}
		if (P.HasBoard ()) {
			size_t j;

			if (P.nBoard < 0 || (size_t)P.nBoard + nCells > L.aBoard.size ()) {
				return 0;
			}
			for (j = 0; j < nCells; j ++) {
				if (L.aBoard[(size_t)P.nBoard + j] > PUZZLE_CELL_GARBAGE) {
					return 0;
				}
			}
		} else if (P.nBoard != -1) {
			return 0;
		}
		if (P.byKind != PZR_KIND_OVER && P.byPiece >= PUZZLE_KINDS) {
			return 0;
		}
	}
	return (L.aPkt.back ().dwScore == D.dwScore) ? 1 : 0;
}

/* 再生（1 つ）。サーバーは台ごとに持つ。パケットを、記録した時刻どおりに 1 つずつ取り出す */
struct PuzzleReplayPlay {
	int						bOn;				/* 再生中か、終わった盤面を残している */
	int						bDone;				/* 最後（OVER）まで流した。最後の盤面を残している */
	PuzzleReplayLog			Log;				/* 流すもの（記録のコピー） */
	size_t					nNext;				/* 次に流すパケット */
	unsigned int			dwStart;			/* 流し始めた時刻（サーバーの g_dwTime） */
	PuzzleReplayPkt			Cur;				/* 今の盤面の状態（最後に流したパケットの中身。落ち物・次・得点など） */
	std::vector<unsigned char>	aCur;			/* 今の盤面（最後に流した FULL・OVER の盤面） */
	int						nRank;				/* リプレイ内の順位（1〜） */
	unsigned int			dwScore;
	char					szName[PZR_NAME_BUF];
	char					szDate[PZR_DATE_BUF];

	PuzzleReplayPlay() : bOn (0), bDone (0), nNext (0), dwStart (0), nRank (0), dwScore (0)
	{
		szName[0] = 0;
		szDate[0] = 0;
	}
	void Stop(void)
	{
		bOn = 0; bDone = 0; nNext = 0; Log.Clear (); aCur.clear (); Cur = PuzzleReplayPkt ();
	}
	/* 記録 D を最初から流し始める（nRankNo は表示用の順位。dwNow はサーバーの時刻）。最初のパケット（0 ms）はまだ流していない */
	void Start(const PuzzleReplayData &D, int nRankNo, unsigned int dwNow)
	{
		Log = D.Log;
		nNext = 0;
		dwStart = dwNow;
		Cur = PuzzleReplayPkt ();
		aCur.assign ((size_t)Log.Cells (), 0);
		bOn = 1;
		bDone = 0;
		nRank = nRankNo;
		dwScore = D.dwScore;
		memcpy (szName, D.szName, sizeof (szName));
		memcpy (szDate, D.szDate, sizeof (szDate));
	}
	/* 時刻 dwNow までに流す時刻になったパケットを 1 つ取り出す（無ければ NULL。何度も呼んで全部取り出す）。
	   取り出したら Cur・aCur を、そのパケットを流した後の状態にする。OVER を取り出したら bDone */
	const PuzzleReplayPkt *Pop(unsigned int dwNow)
	{
		const PuzzleReplayPkt *pP;

		if (!bOn || bDone || nNext >= Log.aPkt.size ()) {
			return NULL;
		}
		pP = &Log.aPkt[nNext];
		if ((unsigned int)(dwNow - dwStart) < pP->dwMs) {
			return NULL;
		}
		Cur = *pP;
		if (pP->HasBoard ()) {
			memcpy (&aCur[0], &Log.aBoard[(size_t)pP->nBoard], (size_t)Log.Cells ());
		}
		nNext ++;
		if (pP->byKind == PZR_KIND_OVER) {
			bDone = 1;
		}
		return pP;
	}
};
