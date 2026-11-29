/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* ファイル名：	SboSvrSaveLoadPuzzleReplay.cpp								 */
/* 概要：		落ち物パズルのリプレイの読み書き処理(実装ファイル) */
/* 作成日：		2026/11/29													 */
/* ========================================================================= */
/*
 * 保存先は SBODATA/SboDataPuzzleReplay.dat。ハイスコアの記録と同じ「カラム単位」の形式（SboSvrSaveLoadPuzzleRecord.cpp と同じ作り）。
 * 1 件＝1 回のゲームのリプレイ（リプレイ自身の得点上位 10 件。落ち物全体で 1 つの枠）。記録の版（dwVer。common/PuzzleReplay.h の PZR_REPLAY_VER）・ゲーム種別・名前・日時・得点・
 * 盤面の大きさ（byCols・byRows）・パケットの記録（dwStreamLen バイトの並び。common/PuzzleReplay.h の PuzzleReplayLog::Encode の形。欄は固定長 PZR_STREAM_MAX）。
 * 読み込み時、版が今と違うものは PuzzleReplayConvert で直せれば直し、直せなければそのまま持つ（再生の一覧には出ない。ファイルは消さない＝次の保存でも書き戻す）。
 * 並びが壊れているもの・筋の通らないもの（PuzzleReplayVerify。版が合うものだけ確かめる）は捨てる。
 * 読み込んだ後、得点の高い順（同点は読んだ順）に整えて 10 件までにする。ファイルが無い時は 0 件（1 件も無く、ファイルも無い時は保存しても作らない）。
 * 知らないカラムは読み飛ばし、無いカラムは 0 のまま読める。
 */
#include "include.h"
#include "Glbldata.h"
#include "SboSvrPuzzle.h"
#include "SboSvrPuzzleReplay.h"
#include "../../../common/PuzzleReplay.h"
#include "../../../common/FallingPuzzle.h"
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <vector>

/* ========================================================================= */
/* 構造体定義																 */
/* ========================================================================= */

/* ヘッダ情報 */
typedef struct _HEADERINFO {
	char		szName[64];							/* カラム名 */
	DWORD		dwOffset;							/* オフセット */
} HEADERINFO, *LPHEADERINFO;

/* カラムの種類 */
enum {
	COL_U8 = 0,							/* BYTE */
	COL_U16,							/* WORD */
	COL_U32,							/* DWORD */
	COL_STR,							/* 文字列（nSize は終端込みのバイト数。保存は終端まで） */
	COL_U8ARR,							/* BYTE の配列（nSize は要素数） */
	COL_U16ARR,							/* WORD の配列（nSize は要素数） */
	COL_U32ARR,							/* DWORD の配列（nSize は要素数） */
};

/* カラムの定義 */
typedef struct _COLINFO {
	const char	*pszName;							/* カラム名 */
	int			nType;								/* 種類(COL_*) */
	size_t		nOffset;							/* 構造体の中の位置 */
	size_t		nSize;								/* 大きさ */
} COLINFO, *PCOLINFO;

#define COL(st, name, type)			{ #name, type, offsetof(st, name), 0 }
#define COLS(st, name, type, size)	{ #name, type, offsetof(st, name), size }

/* ========================================================================= */
/* グローバル変数定義														 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
static void MakeFileName(char *pszOut, const char *pszName);	/* 保存先のファイル名を作る */
static size_t ColDataSize(const COLINFO *pCol, const BYTE *pRec);	/* 1 件ぶんのデータの大きさ */
static BOOL SaveColumns(const char *pszFile, const COLINFO *paCol, int nColCount, const BYTE *pData, size_t nRecSize, int nCount);	/* カラム形式で保存 */
static BOOL LoadColumns(const char *pszFile, const COLINFO *paCol, int nColCount, size_t nRecSize, int nMax, std::vector<BYTE> &aOut, int *pnCount);	/* カラム形式で読み込み */

/* ========================================================================= */
/* 関数名：MakeFileName														 */
/* 内容：保存先のファイル名を作る											 */
/* ========================================================================= */
static void MakeFileName(char *pszOut, const char *pszName)
{
	int i;

	GetModuleFileName (NULL, pszOut, MAX_PATH);
	for (i = strlen (pszOut) - 1; i > 0; i --) {
		if (pszOut[i] == '\\') {
			pszOut[i + 1] = 0;
			break;
		}
	}
	strcat (pszOut, "SBODATA");
	CreateDirectory (pszOut, NULL);
	strcat (pszOut, "\\");
	strcat (pszOut, pszName);
}

/* ========================================================================= */
/* 関数名：ColDataSize														 */
/* 内容：1 件ぶんのカラムのデータの大きさ									 */
/* ========================================================================= */
static size_t ColDataSize(const COLINFO *pCol, const BYTE *pRec)
{
	switch (pCol->nType) {
	case COL_U8:		return 1;
	case COL_U16:		return 2;
	case COL_U32:		return 4;
	case COL_STR:
		{
			size_t n = 0;
			const char *psz = (const char *)(pRec + pCol->nOffset);
			while ((n < pCol->nSize - 1) && psz[n]) {
				n ++;
			}
			return n + 1;
		}
	case COL_U8ARR:		return pCol->nSize;
	case COL_U16ARR:	return pCol->nSize * 2;
	case COL_U32ARR:	return pCol->nSize * 4;
	}
	return 0;
}

/* ========================================================================= */
/* 関数名：SaveColumns														 */
/* 内容：カラム形式で保存（別名で書いてから置き換える）					 */
/* ========================================================================= */
static BOOL SaveColumns(const char *pszFile, const COLINFO *paCol, int nColCount, const BYTE *pData, size_t nRecSize, int nCount)
{
	std::vector<BYTE> aBody, aHead;
	std::vector<DWORD> aOffset;
	DWORD dwHeaderSize, dwTmp;
	int i, j;
	char szTmp[MAX_PATH + 8];
	HANDLE hFile;
	DWORD dwBytes;

	/* データ部分（カラムごとに全件分） */
	for (i = 0; i < nColCount; i ++) {
		aOffset.push_back ((DWORD)aBody.size ());
		for (j = 0; j < nCount; j ++) {
			const BYTE *pRec = pData + nRecSize * j;
			size_t nSize = ColDataSize (&paCol[i], pRec);
			if (paCol[i].nType == COL_STR) {
				/* 文字列は終端まで書き、終端の 0 を付ける */
				aBody.insert (aBody.end (), pRec + paCol[i].nOffset, pRec + paCol[i].nOffset + nSize - 1);
				aBody.push_back (0);
			} else {
				aBody.insert (aBody.end (), pRec + paCol[i].nOffset, pRec + paCol[i].nOffset + nSize);
			}
		}
	}

	/* ヘッダ部分 */
	dwHeaderSize = sizeof (DWORD) * 2;
	for (i = 0; i < nColCount; i ++) {
		dwHeaderSize += (DWORD)(strlen (paCol[i].pszName) + 1 + sizeof (DWORD));
	}
	dwTmp = (DWORD)nColCount;
	aHead.insert (aHead.end (), (BYTE *)&dwTmp, (BYTE *)&dwTmp + sizeof (dwTmp));
	dwTmp = (DWORD)nCount;
	aHead.insert (aHead.end (), (BYTE *)&dwTmp, (BYTE *)&dwTmp + sizeof (dwTmp));
	for (i = 0; i < nColCount; i ++) {
		aHead.insert (aHead.end (), (const BYTE *)paCol[i].pszName, (const BYTE *)paCol[i].pszName + strlen (paCol[i].pszName) + 1);
		dwTmp = dwHeaderSize + aOffset[i];
		aHead.insert (aHead.end (), (BYTE *)&dwTmp, (BYTE *)&dwTmp + sizeof (dwTmp));
	}

	/* 途中で止まっても元のファイルが壊れないよう、別名で書いてから置き換える */
	strcpy (szTmp, pszFile);
	strcat (szTmp, ".tmp");
	hFile = CreateFile (szTmp, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
	if (hFile == INVALID_HANDLE_VALUE) {
		return FALSE;
	}
	WriteFile (hFile, &aHead[0], (DWORD)aHead.size (), &dwBytes, NULL);
	if (!aBody.empty ()) {
		WriteFile (hFile, &aBody[0], (DWORD)aBody.size (), &dwBytes, NULL);
	}
	CloseHandle (hFile);
	DeleteFile (pszFile);
	if (!MoveFile (szTmp, pszFile)) {
		return FALSE;
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：LoadColumns														 */
/* 内容：カラム形式で読み込み（ファイルが無い・壊れている時は FALSE で 0 件）	 */
/* ========================================================================= */
static BOOL LoadColumns(const char *pszFile, const COLINFO *paCol, int nColCount, size_t nRecSize, int nMax, std::vector<BYTE> &aOut, int *pnCount)
{
	HANDLE hFile;
	DWORD dwSize, dwBytes, dwOffset, dwColumnCount, dwDataCount, i, j;
	std::vector<BYTE> aFile;
	BOOL bRet = FALSE;

	*pnCount = 0;
	aOut.clear ();
	hFile = CreateFile (pszFile, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
	if (hFile == INVALID_HANDLE_VALUE) {
		return FALSE;
	}
	dwSize = GetFileSize (hFile, NULL);
	if (((int)dwSize == -1) || (dwSize < sizeof (DWORD) * 2)) {
		CloseHandle (hFile);
		return FALSE;
	}
	aFile.resize (dwSize);
	ReadFile (hFile, &aFile[0], dwSize, &dwBytes, NULL);
	CloseHandle (hFile);
	if (dwBytes != dwSize) {
		return FALSE;
	}

	dwOffset = 0;
	memcpy (&dwColumnCount, &aFile[dwOffset], sizeof (DWORD));
	dwOffset += sizeof (DWORD);
	memcpy (&dwDataCount, &aFile[dwOffset], sizeof (DWORD));
	dwOffset += sizeof (DWORD);
	if ((dwColumnCount > 64) || (dwDataCount > (DWORD)nMax)) {
		return FALSE;
	}

	aOut.assign (nRecSize * dwDataCount, 0);

	for (i = 0; i < dwColumnCount; i ++) {
		char szName[64];
		DWORD dwColOffset;
		int nCol = -1;
		size_t nLen;

		/* カラム名と開始位置 */
		for (nLen = 0; (dwOffset + nLen < dwSize) && aFile[dwOffset + nLen]; nLen ++) {
		}
		if ((dwOffset + nLen + 1 + sizeof (DWORD) > dwSize) || (nLen >= sizeof (szName))) {
			aOut.clear ();
			return FALSE;
		}
		memcpy (szName, &aFile[dwOffset], nLen + 1);
		dwOffset += (DWORD)(nLen + 1);
		memcpy (&dwColOffset, &aFile[dwOffset], sizeof (DWORD));
		dwOffset += sizeof (DWORD);

		for (j = 0; j < (DWORD)nColCount; j ++) {
			if (strcmp (szName, paCol[j].pszName) == 0) {
				nCol = (int)j;
				break;
			}
		}
		if (nCol < 0) {
			continue;		/* 知らないカラムは読み飛ばす */
		}

		/* 全件分を読む */
		for (j = 0; j < dwDataCount; j ++) {
			BYTE *pRec = &aOut[nRecSize * j];
			const COLINFO *pCol = &paCol[nCol];
			size_t nSizeOne = 0;

			switch (pCol->nType) {
			case COL_U8:		nSizeOne = 1;						break;
			case COL_U16:		nSizeOne = 2;						break;
			case COL_U32:		nSizeOne = 4;						break;
			case COL_U8ARR:		nSizeOne = pCol->nSize;				break;
			case COL_U16ARR:	nSizeOne = pCol->nSize * 2;			break;
			case COL_U32ARR:	nSizeOne = pCol->nSize * 4;			break;
			case COL_STR:
				for (nSizeOne = 0; (dwColOffset + nSizeOne < dwSize) && aFile[dwColOffset + nSizeOne]; nSizeOne ++) {
				}
				if (dwColOffset + nSizeOne >= dwSize) {
					aOut.clear ();
					return FALSE;
				}
				break;
			}
			if ((size_t)dwColOffset + nSizeOne + ((pCol->nType == COL_STR) ? 1 : 0) > dwSize) {
				aOut.clear ();
				return FALSE;
			}
			if (pCol->nType == COL_STR) {
				/* 欄より長い文字列は欄に収まるところまで（終端は必ず付ける） */
				size_t nCopy = min (nSizeOne, pCol->nSize - 1);
				memcpy (pRec + pCol->nOffset, &aFile[dwColOffset], nCopy);
				pRec[pCol->nOffset + nCopy] = 0;
				dwColOffset += (DWORD)(nSizeOne + 1);
			} else {
				memcpy (pRec + pCol->nOffset, &aFile[dwColOffset], nSizeOne);
				dwColOffset += (DWORD)nSizeOne;
			}
		}
	}

	*pnCount = (int)dwDataCount;
	bRet = TRUE;
	return bRet;
}

static_assert (PZR_NAME_BUF == MAX_CHARNAMEBUF, "名前の欄の大きさ");

#define PUZZLEREPFILE_MAX		(100)								/* 読み込む件数の上限 */

/* ファイルに書く 1 件ぶん */
typedef struct _PUZZLEREPFILE {
	DWORD		dwVer;													/* 記録した時の版 */
	BYTE		byGame;													/* ゲーム種別 */
	char		szName[MAX_CHARNAMEBUF];								/* プレイヤー名（UTF-8） */
	char		szDate[PZR_DATE_BUF];									/* 日時の文字列 */
	DWORD		dwScore;												/* 得点 */
	BYTE		byCols;													/* 盤面の横 */
	BYTE		byRows;													/* 盤面の縦 */
	DWORD		dwStreamLen;											/* パケットの記録の長さ（バイト） */
	BYTE		abyStream[PZR_STREAM_MAX];								/* パケットの記録 */
} PUZZLEREPFILE;

static const COLINFO s_aPuzzleRepCol[] = {
	COL (PUZZLEREPFILE, dwVer,			COL_U32),
	COL (PUZZLEREPFILE, byGame,			COL_U8),
	COLS(PUZZLEREPFILE, szName,			COL_STR, MAX_CHARNAMEBUF),
	COLS(PUZZLEREPFILE, szDate,			COL_STR, PZR_DATE_BUF),
	COL (PUZZLEREPFILE, dwScore,		COL_U32),
	COL (PUZZLEREPFILE, byCols,			COL_U8),
	COL (PUZZLEREPFILE, byRows,			COL_U8),
	COL (PUZZLEREPFILE, dwStreamLen,	COL_U32),
	COLS(PUZZLEREPFILE, abyStream,		COL_U8ARR, PZR_STREAM_MAX),
};

BOOL SavePuzzleReplay(void);										/* 落ち物パズルのリプレイ保存 */
BOOL LoadPuzzleReplay(void);										/* 落ち物パズルのリプレイ読み込み */

/* ========================================================================= */
/* 関数名：SavePuzzleReplay													 */
/* 内容：落ち物パズルのリプレイの保存										 */
/* ========================================================================= */
BOOL SavePuzzleReplay(void)
{
	char szFile[MAX_PATH + 1];
	std::vector<BYTE> aData;
	int i, nCount;

	nCount = (int)g_aPuzzleReplay.size ();
	MakeFileName (szFile, "SboDataPuzzleReplay.dat");
	/* 1 件も無く、ファイルも無い時は作らない（公開リポジトリにはデータを置かない） */
	if (nCount == 0) {
		HANDLE hFile = CreateFile (szFile, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
		if (hFile == INVALID_HANDLE_VALUE) {
			return TRUE;
		}
		CloseHandle (hFile);
	}
	aData.assign (sizeof (PUZZLEREPFILE) * (nCount ? nCount : 1), 0);
	for (i = 0; i < nCount; i ++) {
		const PuzzleReplayData &D = g_aPuzzleReplay[i];
		PUZZLEREPFILE *p = (PUZZLEREPFILE *)&aData[sizeof (PUZZLEREPFILE) * i];
		std::vector<unsigned char> aStream;

		p->dwVer = (DWORD)D.nVer;
		p->byGame = (BYTE)D.nGame;
		memcpy (p->szName, D.szName, sizeof (p->szName));
		p->szName[MAX_CHARNAMEBUF - 1] = 0;
		memcpy (p->szDate, D.szDate, sizeof (p->szDate));
		p->szDate[PZR_DATE_BUF - 1] = 0;
		p->dwScore = D.dwScore;
		p->byCols = (BYTE)D.Log.nCols;
		p->byRows = (BYTE)D.Log.nRows;
		if (!D.aRaw.empty ()) {
			aStream = D.aRaw;		/* 今の版で読めなかった古い版の記録は、中身をそのまま書き戻す */
		} else {
			D.Log.Encode (aStream);
		}
		if (aStream.size () > (size_t)PZR_STREAM_MAX) {
			aStream.clear ();		/* 上限を超える記録は持たない（通常は記録する時に弾いている） */
			p->byCols = p->byRows = 0;
		}
		p->dwStreamLen = (DWORD)aStream.size ();
		if (!aStream.empty ()) {
			memcpy (p->abyStream, &aStream[0], aStream.size ());
		}
	}
	return SaveColumns (szFile, s_aPuzzleRepCol, sizeof (s_aPuzzleRepCol) / sizeof (s_aPuzzleRepCol[0]), &aData[0], sizeof (PUZZLEREPFILE), nCount);
}

/* ========================================================================= */
/* 関数名：LoadPuzzleReplay													 */
/* 内容：落ち物パズルのリプレイの読み込み（ファイルが無い時は 0 件）。	 */
/* ========================================================================= */
BOOL LoadPuzzleReplay(void)
{
	char szFile[MAX_PATH + 1];
	std::vector<BYTE> aData;
	int i, nCount = 0;

	PuzzleReplayClear ();
	MakeFileName (szFile, "SboDataPuzzleReplay.dat");
	if (!LoadColumns (szFile, s_aPuzzleRepCol, sizeof (s_aPuzzleRepCol) / sizeof (s_aPuzzleRepCol[0]), sizeof (PUZZLEREPFILE), PUZZLEREPFILE_MAX, aData, &nCount)) {
		return FALSE;
	}
	for (i = 0; i < nCount; i ++) {
		const PUZZLEREPFILE *p = (const PUZZLEREPFILE *)&aData[sizeof (PUZZLEREPFILE) * i];
		PuzzleReplayData D;

		if ((p->dwStreamLen == 0) || (p->dwStreamLen > (DWORD)PZR_STREAM_MAX)) {
			continue;			/* 記録が無い・壊れている */
		}
		D.nVer = (int)p->dwVer;
		D.nGame = p->byGame;
		memcpy (D.szName, p->szName, sizeof (D.szName));
		D.szName[PZR_NAME_BUF - 1] = 0;
		memcpy (D.szDate, p->szDate, sizeof (D.szDate));
		D.szDate[PZR_DATE_BUF - 1] = 0;
		D.dwScore = p->dwScore;
		D.Log.nCols = p->byCols;
		D.Log.nRows = p->byRows;
		if (!D.Log.Decode (p->abyStream, p->dwStreamLen)) {
			if (D.nVer == PZR_REPLAY_VER) {
				continue;		/* 今の版なのに並びが壊れている */
			}
			/* 古い版（並びの形が今と違うかもしれない）は読まずに中身をそのまま持つ（再生の一覧には出ない。次の保存でも書き戻す） */
			D.Log.Clear ();
			D.Log.nCols = p->byCols;
			D.Log.nRows = p->byRows;
			D.aRaw.assign (p->abyStream, p->abyStream + p->dwStreamLen);
		}
		PuzzleReplayConvert (D);	/* 古い版を今の版に直せるなら直す（今は変換なし。直せなくても持つ＝再生の一覧に出ないだけ） */
		if (D.Playable () && !PuzzleReplayVerify (D)) {
			continue;			/* 今の版なのに筋が通らない記録は捨てる */
		}
		g_aPuzzleReplay.push_back (D);
	}
	PuzzleReplayNormalize (g_aPuzzleReplay);	/* 得点順・10 件まで */
	return TRUE;
}

/* Copyright(C)URARA-works 2003-2005 */
