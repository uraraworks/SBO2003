/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* ファイル名：	SboSvrSaveLoadPinballReplay.cpp								 */
/* 概要：		ピンボールのリプレイの読み書き処理(実装ファイル) */
/* 作成日：		2026/11/29													 */
/* ========================================================================= */
/*
 * 保存先は SBODATA/SboDataPinballReplay.dat。ハイスコアの記録と同じ「カラム単位」の形式（SboSvrSaveLoadPinballRecord.cpp と同じ作り）。
 * 1 件＝1 回のゲームのリプレイ（リプレイ自身の得点上位 10 件。台全体で 1 つの枠）。物理の版（dwPhysVer。common/Pinball.h の PB_PHYSICS_VER）・ゲーム種別・名前・日時・得点・
 * 乱数の種・盤の種類（盤番号・絵・設定 Cfg・形 Shape）・入力の記録（dwKeyCount 個。1 個＝6 バイト：ステップ数 4 ＋ キー 3 ビット・溜め時間 10 ビットの 2）。
 * 読み込み時、版が今と違うものは PinballReplayConvert で直せれば直し、直せなければそのまま持つ（再生の一覧には出ない。ファイルは消さない＝次の保存でも書き戻す）。
 * 読み込んだ後、得点の高い順（同点は読んだ順）に整えて 10 件までにする。ファイルが無い時は 0 件（1 件も無く、ファイルも無い時は保存しても作らない）。
 * 知らないカラムは読み飛ばし、無いカラムは 0 のまま読める。
 */
#include "include.h"
#include "Glbldata.h"
#include "SboSvrPinball.h"
#include "SboSvrPinballReplay.h"
#include "../../../common/PinballReplay.h"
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

#define PBREPFILE_KEYBYTES		(6)											/* 入力 1 個のバイト数 */

/* ファイルに書く 1 件ぶん */
typedef struct _PINBALLREPFILE {
	DWORD		dwPhysVer;												/* 録画した時の物理の版 */
	BYTE		byGame;													/* ゲーム種別 */
	char		szName[MAX_CHARNAMEBUF];								/* プレイヤー名（UTF-8） */
	char		szDate[PBR_DATE_BUF];									/* 日時の文字列 */
	DWORD		dwScore;												/* 得点 */
	DWORD		dwSeed;													/* 乱数の種 */
	DWORD		dwBoard;												/* 盤番号 */
	BYTE		byArt;													/* 絵のセット番号 */
	DWORD		adwCfg[PBR_CFG_INTS];									/* 盤の設定 */
	DWORD		adwShape[PBR_SHAPE_INTS];								/* 盤の形 */
	DWORD		adwAim[PBR_AIM_INTS];									/* 狙い的の配置（物理の版 3 から。古いファイルには列が無く 0） */
	DWORD		adwRamp[PBR_RAMP_INTS];									/* ランプの配置（物理の版 5 から。古いファイルには列が無く 0。出口の速さは負もあるので DWORD に入れた int のビットのまま） */
	DWORD		adwOff[PBR_OFF_INTS];									/* 使わない部品のビット（古いファイルには列が無く 0＝全部使う） */
	DWORD		adwParts[PBR_PARTS_INTS];								/* 部品の個数と足した部品（古いファイルには列が無く 0＝既定の個数。個数は +1 して入れてある） */
	DWORD		adwRoll[PBR_ROLL_INTS];									/* ロールオーバー・スリングショット（物理の版 9 から。古いファイルには列が無く 0＝無し。個数は +1 して入れてある） */
	DWORD		dwKeyCount;												/* 入力の数 */
	BYTE		abyKey[PBR_KEY_MAX * PBREPFILE_KEYBYTES];				/* 入力の記録 */
} PINBALLREPFILE;

static const COLINFO s_aPinballRepCol[] = {
	COL (PINBALLREPFILE, dwPhysVer,	COL_U32),
	COL (PINBALLREPFILE, byGame,		COL_U8),
	COLS(PINBALLREPFILE, szName,		COL_STR, MAX_CHARNAMEBUF),
	COLS(PINBALLREPFILE, szDate,		COL_STR, PBR_DATE_BUF),
	COL (PINBALLREPFILE, dwScore,	COL_U32),
	COL (PINBALLREPFILE, dwSeed,		COL_U32),
	COL (PINBALLREPFILE, dwBoard,	COL_U32),
	COL (PINBALLREPFILE, byArt,		COL_U8),
	COLS(PINBALLREPFILE, adwCfg,		COL_U32ARR, PBR_CFG_INTS),
	COLS(PINBALLREPFILE, adwShape,	COL_U32ARR, PBR_SHAPE_INTS),
	COLS(PINBALLREPFILE, adwAim,		COL_U32ARR, PBR_AIM_INTS),
	COLS(PINBALLREPFILE, adwRamp,		COL_U32ARR, PBR_RAMP_INTS),
	COLS(PINBALLREPFILE, adwOff,		COL_U32ARR, PBR_OFF_INTS),
	COLS(PINBALLREPFILE, adwParts,	COL_U32ARR, PBR_PARTS_INTS),
	COLS(PINBALLREPFILE, adwRoll,	COL_U32ARR, PBR_ROLL_INTS),
	COL (PINBALLREPFILE, dwKeyCount,	COL_U32),
	COLS(PINBALLREPFILE, abyKey,		COL_U8ARR, PBR_KEY_MAX * PBREPFILE_KEYBYTES),
};

#define PINBALLREPFILE_MAX		(100)								/* 読み込む件数の上限 */

BOOL SavePinballReplay(void);										/* ピンボールのリプレイ保存 */
BOOL LoadPinballReplay(void);										/* ピンボールのリプレイ読み込み */

/* ========================================================================= */
/* 関数名：SavePinballReplay													 */
/* 内容：ピンボールのリプレイの保存											 */
/* ========================================================================= */
BOOL SavePinballReplay(void)
{
	char szFile[MAX_PATH + 1];
	std::vector<PINBALLREPFILE> aData;
	int i, j, nCount;

	nCount = (int)g_aPinballReplay.size ();
	MakeFileName (szFile, "SboDataPinballReplay.dat");
	/* 1 件も無く、ファイルも無い時は作らない（公開リポジトリにはデータを置かない） */
	if (nCount == 0) {
		HANDLE hFile = CreateFile (szFile, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
		if (hFile == INVALID_HANDLE_VALUE) {
			return TRUE;
		}
		CloseHandle (hFile);
	}
	aData.resize (nCount ? nCount : 1);
	memset (&aData[0], 0, sizeof (PINBALLREPFILE) * aData.size ());
	for (i = 0; i < nCount; i ++) {
		const PinballReplayData &D = g_aPinballReplay[i];
		PINBALLREPFILE *p = &aData[i];
		int anCfg[PBR_CFG_INTS], anShape[PBR_SHAPE_INTS], anAim[PBR_AIM_INTS], anRamp[PBR_RAMP_INTS], anOff[PBR_OFF_INTS], anParts[PBR_PARTS_INTS];

		p->dwPhysVer = (DWORD)D.nPhysVer;
		p->byGame = (BYTE)D.nGame;
		memcpy (p->szName, D.szName, sizeof (p->szName));
		p->szName[MAX_CHARNAMEBUF - 1] = 0;
		memcpy (p->szDate, D.szDate, sizeof (p->szDate));
		p->szDate[PBR_DATE_BUF - 1] = 0;
		p->dwScore = D.dwScore;
		p->dwSeed = D.dwSeed;
		p->dwBoard = (DWORD)D.nBoard;
		p->byArt = (BYTE)D.nArt;
		D.CfgToInts (anCfg);
		for (j = 0; j < PBR_CFG_INTS; j ++) {
			p->adwCfg[j] = (DWORD)anCfg[j];
		}
		D.ShapeToInts (anShape);
		for (j = 0; j < PBR_SHAPE_INTS; j ++) {
			p->adwShape[j] = (DWORD)anShape[j];
		}
		D.AimToInts (anAim);
		for (j = 0; j < PBR_AIM_INTS; j ++) {
			p->adwAim[j] = (DWORD)anAim[j];
		}
		D.RampToInts (anRamp);
		for (j = 0; j < PBR_RAMP_INTS; j ++) {
			p->adwRamp[j] = (DWORD)anRamp[j];
		}
		D.OffToInts (anOff);
		for (j = 0; j < PBR_OFF_INTS; j ++) {
			p->adwOff[j] = (DWORD)anOff[j];
		}
		D.PartsToInts (anParts);
		for (j = 0; j < PBR_PARTS_INTS; j ++) {
			p->adwParts[j] = (DWORD)anParts[j];
		}
		{
			int anRoll[PBR_ROLL_INTS];

			D.RollToInts (anRoll);
			for (j = 0; j < PBR_ROLL_INTS; j ++) {
				p->adwRoll[j] = (DWORD)anRoll[j];
			}
		}
		p->dwKeyCount = (DWORD)D.aKey.size ();
		if (p->dwKeyCount > PBR_KEY_MAX) {
			p->dwKeyCount = PBR_KEY_MAX;
		}
		for (j = 0; j < (int)p->dwKeyCount; j ++) {
			BYTE *pb = &p->abyKey[j * PBREPFILE_KEYBYTES];
			DWORD dwStep = D.aKey[j].dwStep;
			WORD wKey = (WORD)(D.aKey[j].byKey | (D.aKey[j].wHoldMs << 3));

			pb[0] = (BYTE)(dwStep & 0xFF);
			pb[1] = (BYTE)((dwStep >> 8) & 0xFF);
			pb[2] = (BYTE)((dwStep >> 16) & 0xFF);
			pb[3] = (BYTE)((dwStep >> 24) & 0xFF);
			pb[4] = (BYTE)(wKey & 0xFF);
			pb[5] = (BYTE)(wKey >> 8);
		}
	}
	return SaveColumns (szFile, s_aPinballRepCol, sizeof (s_aPinballRepCol) / sizeof (s_aPinballRepCol[0]), (const BYTE *)&aData[0], sizeof (PINBALLREPFILE), nCount);
}

/* ========================================================================= */
/* 関数名：LoadPinballReplay													 */
/* 内容：ピンボールのリプレイの読み込み（ファイルが無い時は 0 件）。	 */
/* ========================================================================= */
BOOL LoadPinballReplay(void)
{
	char szFile[MAX_PATH + 1];
	std::vector<BYTE> aData;
	int i, j, nCount = 0;

	PinballReplayClear ();
	MakeFileName (szFile, "SboDataPinballReplay.dat");
	if (!LoadColumns (szFile, s_aPinballRepCol, sizeof (s_aPinballRepCol) / sizeof (s_aPinballRepCol[0]), sizeof (PINBALLREPFILE), PINBALLREPFILE_MAX, aData, &nCount)) {
		return FALSE;
	}
	for (i = 0; i < nCount; i ++) {
		const PINBALLREPFILE *p = (const PINBALLREPFILE *)&aData[sizeof (PINBALLREPFILE) * i];
		PinballReplayData D;
		int anCfg[PBR_CFG_INTS], anShape[PBR_SHAPE_INTS], anAim[PBR_AIM_INTS], anRamp[PBR_RAMP_INTS], anOff[PBR_OFF_INTS], anParts[PBR_PARTS_INTS];
		DWORD dwKeys = p->dwKeyCount, dwPrev = 0;
		BOOL bOK = TRUE;

		if ((dwKeys == 0) || (dwKeys > PBR_KEY_MAX)) {
			continue;			/* 入力が無い・壊れている */
		}
		D.nPhysVer = (int)p->dwPhysVer;
		D.nGame = p->byGame;
		memcpy (D.szName, p->szName, sizeof (D.szName));
		D.szName[PBR_NAME_BUF - 1] = 0;
		memcpy (D.szDate, p->szDate, sizeof (D.szDate));
		D.szDate[PBR_DATE_BUF - 1] = 0;
		D.dwScore = p->dwScore;
		D.dwSeed = p->dwSeed;
		D.nBoard = (int)p->dwBoard;
		D.nArt = p->byArt;
		for (j = 0; j < PBR_CFG_INTS; j ++) {
			anCfg[j] = (int)p->adwCfg[j];
		}
		D.CfgFromInts (anCfg);
		for (j = 0; j < PBR_SHAPE_INTS; j ++) {
			anShape[j] = (int)p->adwShape[j];
		}
		D.ShapeFromInts (anShape);
		for (j = 0; j < PBR_AIM_INTS; j ++) {
			anAim[j] = (int)p->adwAim[j];
		}
		D.AimFromInts (anAim);
		for (j = 0; j < PBR_RAMP_INTS; j ++) {
			anRamp[j] = (int)p->adwRamp[j];
		}
		D.RampFromInts (anRamp);
		for (j = 0; j < PBR_OFF_INTS; j ++) {
			anOff[j] = (int)p->adwOff[j];
		}
		D.OffFromInts (anOff);
		for (j = 0; j < PBR_PARTS_INTS; j ++) {
			anParts[j] = (int)p->adwParts[j];
		}
		D.PartsFromInts (anParts);		/* 個数・足した部品（使わない部品のビットは、この個数で丸め直す） */
		{
			int anRoll[PBR_ROLL_INTS];

			for (j = 0; j < PBR_ROLL_INTS; j ++) {
				anRoll[j] = (int)p->adwRoll[j];
			}
			D.RollFromInts (anRoll);		/* ロールオーバー・スリングショット（版 9。古いファイルは全部 0＝無し） */
		}
		for (j = 0; j < (int)dwKeys; j ++) {
			const BYTE *pb = &p->abyKey[j * PBREPFILE_KEYBYTES];
			PinballReplayKey k;
			WORD wKey = (WORD)(pb[4] | (pb[5] << 8));

			k.dwStep = (DWORD)pb[0] | ((DWORD)pb[1] << 8) | ((DWORD)pb[2] << 16) | ((DWORD)pb[3] << 24);
			k.byKey = (BYTE)(wKey & 7);
			k.wHoldMs = (WORD)(wKey >> 3);
			if ((k.dwStep < dwPrev) || (k.byKey < PBR_KEY_LEFT_DOWN) || (k.byKey > PBR_KEY_LAUNCH_UP) || (k.wHoldMs > PB_CHARGE_MS)) {
				bOK = FALSE;
				break;
			}
			dwPrev = k.dwStep;
			D.aKey.push_back (k);
		}
		if (!bOK) {
			continue;
		}
		PinballReplayConvert (D);	/* 古い版を今の版に直せるなら直す（今は変換なし。直せなくても持つ＝再生の一覧に出ないだけ） */
		g_aPinballReplay.push_back (D);
	}
	PinballReplayNormalize (g_aPinballReplay);	/* 得点順・10 件まで */
	return TRUE;
}

/* Copyright(C)URARA-works 2003-2005 */
