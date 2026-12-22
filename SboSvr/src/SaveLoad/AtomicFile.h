/* Copyright(C)URARA-works 2026 */
/* ========================================================================= */
/* 概要：		データファイルを壊れにくく書く道具							 */
/* 内容：		別名（.tmp）に全部書いて、ディスクへ流してから置き換える。	 */
/*				途中で落ちても、元のファイルは前の完全な状態のまま残る。		 */
/* ========================================================================= */

#pragma once

#include <string.h>

/* 書き込み用の別名ファイルを作る（pszTmp は MAX_PATH + 8 バイト以上） */
static inline HANDLE AtomicFileCreate(LPCSTR pszFile, char *pszTmp)
{
	if (strlen (pszFile) > MAX_PATH) {
		return INVALID_HANDLE_VALUE;
	}
	strcpy (pszTmp, pszFile);
	strcat (pszTmp, ".tmp");
	return CreateFile (pszTmp, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
}

/* 別名ファイルを閉じて本来の名前へ置き換える。bOK が FALSE なら別名を捨てて元を残す */
static inline BOOL AtomicFileCommit(HANDLE hFile, LPCSTR pszFile, LPCSTR pszTmp, BOOL bOK)
{
	if (bOK) {
		FlushFileBuffers (hFile);
	}
	CloseHandle (hFile);
	if (!bOK) {
		DeleteFile (pszTmp);
		return FALSE;
	}
	/* MoveFile は同じ名前があれば上書きする（先に消すと落ちた時に何も残らない） */
	if (!MoveFile (pszTmp, pszFile)) {
		DeleteFile (pszTmp);
		return FALSE;
	}
	return TRUE;
}

/* 1つの塊を丸ごと書く（書けた時だけ置き換える） */
static inline BOOL AtomicWriteFile(LPCSTR pszFile, const void *pData, DWORD dwSize)
{
	char szTmp[MAX_PATH + 8];
	DWORD dwBytes = 0;
	BOOL bOK;
	HANDLE hFile;

	hFile = AtomicFileCreate (pszFile, szTmp);
	if (hFile == INVALID_HANDLE_VALUE) {
		return FALSE;
	}
	bOK = WriteFile (hFile, pData, dwSize, &dwBytes, NULL) && (dwBytes == dwSize);
	return AtomicFileCommit (hFile, pszFile, szTmp, bOK);
}
