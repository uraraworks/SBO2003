/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* 概要：		サブゲーム情報(ピンボール)ダイアログ処理実装ファイル			 */
/* ファイル名：	AdminDlgEtcSubGameEditPinball.cpp							 */
/* 作成日：		2026/11/27													 */
/* ========================================================================= */
#include "stdafx.h"
#include "../../resource.h"
#include "../Glbldata.h"
#include "../SboCliSendCmd.h"
#include "../../../common/PinballInfo.h"
#include "AdminDlgEtcSubGameEditPinball.h"
#include "AdminDlgEtcSubGameEditPinballBoard.h"

/* ========================================================================= */
/* グローバル変数定義														 */
/* ========================================================================= */
static HWND s_hWndDlg = NULL;									/* ダイアログのウィンドウハンドル */
static HWND s_hWndParent = NULL;								/* 親ウィンドウ */
static HWND s_hWndBoardList = NULL;								/* 選べる盤の一覧の小窓 */

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
void ShowDlgEtcSubGameEditPinball(HWND hWndParent);								/* ダイアログ表示(サブゲーム情報(ピンボール)) */
void CloseDlgEtcSubGameEditPinball(void);										/* ダイアログ終了(サブゲーム情報(ピンボール)) */
void GetDataDlgEtcSubGameEditPinball(void);										/* 入力データを取得(サブゲーム情報(ピンボール)) */
void ReloadPhysDlgEtcSubGameEditPinball(void);									/* 物理の入力欄を入れ直す */
static LRESULT CALLBACK DlgProc(HWND, UINT, WPARAM, LPARAM);					/* ダイアログ処理 */
static BOOL OnInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam);				/* メッセージハンドラ(WM_INITDIALOG) */
static void OnCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify);		/* メッセージハンドラ(WM_COMMAND) */
static LRESULT CALLBACK BoardListDlgProc(HWND, UINT, WPARAM, LPARAM);			/* 選べる盤の一覧の小窓の処理 */
static BOOL OnBoardListInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam);	/* 小窓(WM_INITDIALOG) */
static void OnBoardListCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify);	/* 小窓(WM_COMMAND) */
static void ShowBoardListDlg(void);												/* 選べる盤の一覧の小窓を開く */
static void CloseBoardListDlg(void);											/* 選べる盤の一覧の小窓を閉じる（編集内容は捨てる） */
static void ApplyBoardListDlg(HWND hWnd);										/* 小窓の入力を pInfo へ反映 */
static void UpdateBoardListButton(void);										/* 「選べる盤…」ボタンに件数を出す */
static int GetNum(int nID);														/* 入力欄の数を取得 */
static void SetNum(HWND hWnd, int nID, int nNum);								/* 入力欄に数を設定 */

/* ========================================================================= */
/* 関数名：ShowDlgEtcSubGameEditPinball										 */
/* 内容：ダイアログ表示(サブゲーム情報(ピンボール))							 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
void ShowDlgEtcSubGameEditPinball(HWND hWndParent)
{
	if (s_hWndDlg) {
		return;
	}

	s_hWndParent = hWndParent;
	s_hWndDlg = CreateDialog (NULL, (LPCTSTR)IDD_ETC_SUBGAME_EDIT_PINBALL, hWndParent, (DLGPROC)DlgProc);
	if (s_hWndDlg == NULL) {
		return;
	}

	ShowWindow (s_hWndDlg, SW_SHOW);
}

/* ========================================================================= */
/* 関数名：CloseDlgEtcSubGameEditPinball									 */
/* 内容：ダイアログ終了(サブゲーム情報(ピンボール))							 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
void CloseDlgEtcSubGameEditPinball(void)
{
	CloseBoardListDlg ();											/* 選べる盤の一覧が開いていれば、編集内容を捨てて閉じる */
	CloseDlgEtcSubGameEditPinballBoard ();							/* 盤の配置の編集が開いていれば、編集内容を捨てて閉じる */
	DestroyWindow (s_hWndDlg);
	s_hWndDlg = NULL;
	s_hWndParent = NULL;
}

/* ========================================================================= */
/* 関数名：GetDataDlgEtcSubGameEditPinball									 */
/* 内容：入力データを取得(サブゲーム情報(ピンボール))						 */
/*       範囲外の入力は、遊べる範囲に丸める（サーバーも丸める）			 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
void GetDataDlgEtcSubGameEditPinball(void)
{
	PSUBGAME_PINBALLINFOSAVE pInfo;

	pInfo = (PSUBGAME_PINBALLINFOSAVE)g_pSubGameInfo->pInfo;
	pInfo->wCoinItem		= (WORD)PbiClampInt (GetNum (IDC_PB_COINITEM), 0, 65535);
	pInfo->byCoinCount		= (BYTE)GetNum (IDC_PB_COINCOUNT);
	pInfo->byBalls			= (BYTE)GetNum (IDC_PB_BALLS);
	pInfo->bySaveSec		= (BYTE)GetNum (IDC_PB_SAVESEC);
	pInfo->wScoreBumper		= (WORD)PbiClampInt (GetNum (IDC_PB_SCOREBUMPER), 0, PB_CFG_SCORE_MAX);
	pInfo->wScoreTarget		= (WORD)PbiClampInt (GetNum (IDC_PB_SCORETARGET), 0, PB_CFG_SCORE_MAX);
	pInfo->wScoreBonus		= (WORD)PbiClampInt (GetNum (IDC_PB_SCOREBONUS), 0, PB_CFG_SCORE_MAX);
	pInfo->wComboMs			= (WORD)PbiClampInt (GetNum (IDC_PB_COMBOMS), 0, PB_CFG_MS_MAX);
	pInfo->cDx				= (signed char)PbiClampInt (GetNum (IDC_PB_DX), -PBP_SEAT_LIMIT, PBP_SEAT_LIMIT);
	pInfo->cDy				= (signed char)PbiClampInt (GetNum (IDC_PB_DY), -PBP_SEAT_LIMIT, PBP_SEAT_LIMIT);
	pInfo->cSeatDx			= (signed char)PbiClampInt (GetNum (IDC_PB_SEATDX), -PBP_SEAT_LIMIT, PBP_SEAT_LIMIT);
	pInfo->cSeatDy			= (signed char)PbiClampInt (GetNum (IDC_PB_SEATDY), -PBP_SEAT_LIMIT, PBP_SEAT_LIMIT);
	pInfo->byBandSide		= (BYTE)GetNum (IDC_PB_BANDSIDE);
	pInfo->byPair			= (BYTE)PbiClampInt (GetNum (IDC_PB_PAIR), 0, 255);
	pInfo->wVsSec			= (WORD)PbiClampInt (GetNum (IDC_PB_VSSEC), 0, 65535);	/* 範囲外は PinballInfoClamp で丸める（0=既定） */
	/* 物理のうちフリッパーの強さ・反発はここで直接編集する（ほかの物理は盤の編集の窓）。値の持ち主はこの pInfo の 1 か所 */
	pInfo->wFlipPower		= (WORD)PbiClampInt (GetNum (IDC_PB_FLIPPOW), 0, 65535);
	pInfo->wEFlipper		= (WORD)PbiClampInt (GetNum (IDC_PB_EFLIPPER), 0, 65535);
	PinballInfoClamp (pInfo);
	/* 保存の版と予約領域は、サーバーから受け取った値のまま */
}

/* ========================================================================= */
/* 関数名：ReloadPhysDlgEtcSubGameEditPinball								 */
/* 内容：物理の入力欄（フリッパーの強さ・反発）を pInfo の値で入れ直す		 */
/*       盤の配置の編集の OK（物理を pInfo へ書き戻した後）から呼ぶ			 */
/* 日付：2026/12/01														 */
/* ========================================================================= */
void ReloadPhysDlgEtcSubGameEditPinball(void)
{
	PSUBGAME_PINBALLINFOSAVE pInfo;

	if (s_hWndDlg == NULL || g_pSubGameInfo == NULL || g_pSubGameInfo->pInfo == NULL) {
		return;
	}
	pInfo = (PSUBGAME_PINBALLINFOSAVE)g_pSubGameInfo->pInfo;
	SetNum (s_hWndDlg, IDC_PB_FLIPPOW, pInfo->wFlipPower);
	SetNum (s_hWndDlg, IDC_PB_EFLIPPER, pInfo->wEFlipper);
}

/* ========================================================================= */
/* 関数名：GetNum															 */
/* 内容：入力欄の数を取得（空・数字でない時は 0。負の数も読む）				 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
static int GetNum(int nID)
{
	char szTmp[64];

	ZeroMemory (szTmp, sizeof (szTmp));
	GetWindowText (GetDlgItem (s_hWndDlg, nID), szTmp, sizeof (szTmp));
	return atoi (szTmp);
}

/* ========================================================================= */
/* 関数名：SetNum															 */
/* 内容：入力欄に数を設定													 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
static void SetNum(HWND hWnd, int nID, int nNum)
{
	char szTmp[64];

	wsprintf (szTmp, "%d", nNum);
	SetWindowText (GetDlgItem (hWnd, nID), szTmp);
}

/* ========================================================================= */
/* 関数名：DlgProc															 */
/* 内容：ダイアログ処理														 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
static LRESULT CALLBACK DlgProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
	HANDLE_MSG (hWnd, WM_INITDIALOG, OnInitDialog);
	HANDLE_MSG (hWnd, WM_COMMAND, OnCommand);

	default:
		return 0;
	}
	return 1;
}

/* ========================================================================= */
/* 関数名：OnCommand														 */
/* 内容：メッセージハンドラ(WM_COMMAND)										 */
/*       「盤の配置を編集…」で、盤の配置の編集ダイアログを開く				 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void OnCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify)
{
	switch (nID) {
	case IDC_PB_BOARDEDIT:
		/* 開く前に今の入力欄を pInfo へ取り込み（範囲に丸めた値を欄へ戻す）、盤の編集の窓は pInfo の値から始める。
		   物理の値の持ち主は pInfo の 1 か所で、窓の OK で pInfo へ書き戻した後に欄を入れ直す */
		GetDataDlgEtcSubGameEditPinball ();
		ReloadPhysDlgEtcSubGameEditPinball ();
		ShowDlgEtcSubGameEditPinballBoard (g_hWndAdmin);
		break;
	case IDC_PB_BOARDLIST:
		/* 盤の一覧は pInfo がそのまま持つ。開く前に今の入力欄を取り込んで丸めた値を欄へ戻す（盤の配置の編集と同じ） */
		GetDataDlgEtcSubGameEditPinball ();
		ReloadPhysDlgEtcSubGameEditPinball ();
		ShowBoardListDlg ();
		break;
	}
}

/* ========================================================================= */
/* 関数名：OnInitDialog														 */
/* 内容：メッセージハンドラ(WM_INITDIALOG)									 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
static BOOL OnInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam)
{
	RECT rt;
	PSUBGAME_PINBALLINFOSAVE pInfo;

	/* ウィンドウサイズを親のクライアント領域に合わせる */
	GetClientRect (s_hWndParent, &rt);
	SetWindowPos (hWnd, NULL, 0, 0, rt.right, rt.bottom, SWP_NOZORDER | SWP_NOMOVE);

	pInfo = (PSUBGAME_PINBALLINFOSAVE)g_pSubGameInfo->pInfo;
	SetNum (hWnd, IDC_PB_COINITEM, pInfo->wCoinItem);
	SetNum (hWnd, IDC_PB_COINCOUNT, pInfo->byCoinCount);
	SetNum (hWnd, IDC_PB_BALLS, pInfo->byBalls);
	SetNum (hWnd, IDC_PB_SAVESEC, pInfo->bySaveSec);
	SetNum (hWnd, IDC_PB_SCOREBUMPER, pInfo->wScoreBumper);
	SetNum (hWnd, IDC_PB_SCORETARGET, pInfo->wScoreTarget);
	SetNum (hWnd, IDC_PB_SCOREBONUS, pInfo->wScoreBonus);
	SetNum (hWnd, IDC_PB_COMBOMS, pInfo->wComboMs);
	SetNum (hWnd, IDC_PB_DX, pInfo->cDx);
	SetNum (hWnd, IDC_PB_DY, pInfo->cDy);
	SetNum (hWnd, IDC_PB_SEATDX, pInfo->cSeatDx);
	SetNum (hWnd, IDC_PB_SEATDY, pInfo->cSeatDy);
	SetNum (hWnd, IDC_PB_BANDSIDE, pInfo->byBandSide);
	SetNum (hWnd, IDC_PB_PAIR, pInfo->byPair);
	SetNum (hWnd, IDC_PB_VSSEC, pInfo->wVsSec);
	SetNum (hWnd, IDC_PB_FLIPPOW, pInfo->wFlipPower);
	SetNum (hWnd, IDC_PB_EFLIPPER, pInfo->wEFlipper);
	UpdateBoardListButton ();

	return FALSE;
}

/* ========================================================================= */
/* 選べる盤の一覧の小窓（番号と名前を 8 行まで）							 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数名：UpdateBoardListButton											 */
/* 内容：「選べる盤…」ボタンに今の件数を出す								 */
/* 日付：2026/12/03															 */
/* ========================================================================= */
static void UpdateBoardListButton(void)
{
	char szTmp[64];
	PSUBGAME_PINBALLINFOSAVE pInfo;

	if (s_hWndDlg == NULL || g_pSubGameInfo == NULL || g_pSubGameInfo->pInfo == NULL) {
		return;
	}
	pInfo = (PSUBGAME_PINBALLINFOSAVE)g_pSubGameInfo->pInfo;
	wsprintf (szTmp, "選べる盤(%d)…", (int)PbiClampInt (pInfo->byBoardCount, 0, PINBALLINFO_BOARDS));
	SetWindowText (GetDlgItem (s_hWndDlg, IDC_PB_BOARDLIST), szTmp);
}

/* ========================================================================= */
/* 関数名：ShowBoardListDlg													 */
/* 内容：選べる盤の一覧の小窓を開く（盤 JSON の小窓と同じく CreateDialog のモードレス）	 */
/*       開いている間は、このダイアログの入力欄は触れない					 */
/* 日付：2026/12/03															 */
/* ========================================================================= */
static void ShowBoardListDlg(void)
{
	RECT rc;

	if (s_hWndBoardList || s_hWndDlg == NULL) {
		return;
	}
	s_hWndBoardList = CreateDialog (NULL, (LPCTSTR)IDD_ETC_SUBGAME_PINBALL_BOARDLIST, g_hWndAdmin, (DLGPROC)BoardListDlgProc);
	if (s_hWndBoardList == NULL) {
		return;
	}
	GetWindowRect (s_hWndDlg, &rc);
	SetWindowPos (s_hWndBoardList, NULL, rc.left + 40, rc.top + 40, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
	EnableWindow (s_hWndDlg, FALSE);
	ShowWindow (s_hWndBoardList, SW_SHOW);
}

/* ========================================================================= */
/* 関数名：CloseBoardListDlg												 */
/* 内容：選べる盤の一覧の小窓を閉じる（開いていなければ何もしない）			 */
/* 日付：2026/12/03															 */
/* ========================================================================= */
static void CloseBoardListDlg(void)
{
	if (s_hWndBoardList == NULL) {
		return;
	}
	if (s_hWndDlg) {
		EnableWindow (s_hWndDlg, TRUE);
	}
	DestroyWindow (s_hWndBoardList);
	s_hWndBoardList = NULL;
}

/* ========================================================================= */
/* 関数名：BoardListDlgProc													 */
/* 内容：選べる盤の一覧の小窓の処理											 */
/* 日付：2026/12/03															 */
/* ========================================================================= */
static LRESULT CALLBACK BoardListDlgProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	HANDLE_MSG (hWnd, WM_INITDIALOG, OnBoardListInitDialog);
	HANDLE_MSG (hWnd, WM_COMMAND, OnBoardListCommand);
	default:
		return 0;
	}
	return 1;
}

/* ========================================================================= */
/* 関数名：OnBoardListInitDialog											 */
/* 内容：小窓(WM_INITDIALOG)。pInfo の盤の一覧を行へ入れる（空き行は空欄）	 */
/* 日付：2026/12/03															 */
/* ========================================================================= */
static BOOL OnBoardListInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam)
{
	PSUBGAME_PINBALLINFOSAVE pInfo;
	int i, nCount;
	char szName[PINBALLINFO_BOARDNAME];

	s_hWndBoardList = hWnd;			/* CreateDialog の戻り値より先にここへ来るので、先に覚える */
	SetDlgItemText (hWnd, IDC_PBL_HELP, "座る時に盤を選ぶ一覧です。番号はピンボールのサブゲーム情報の番号（自分自身も可）。名前が空なら「盤N」と表示します。空欄の行は使いません。上から詰めて入れてください。");

	pInfo = (PSUBGAME_PINBALLINFOSAVE)g_pSubGameInfo->pInfo;
	nCount = PbiClampInt (pInfo->byBoardCount, 0, PINBALLINFO_BOARDS);
	for (i = 0; i < PINBALLINFO_BOARDS; i ++) {
		if (i < nCount && pInfo->awBoardInfo[i] != 0) {
			char szNum[16];

			wsprintf (szNum, "%d", (int)pInfo->awBoardInfo[i]);
			SetDlgItemText (hWnd, IDC_PBL_NUM1 + i, szNum);
			ZeroMemory (szName, sizeof (szName));
			memcpy (szName, pInfo->aszBoardName[i], PINBALLINFO_BOARDNAME - 1);
			SetDlgItemText (hWnd, IDC_PBL_NAME1 + i, szName);
		} else {
			SetDlgItemText (hWnd, IDC_PBL_NUM1 + i, "");
			SetDlgItemText (hWnd, IDC_PBL_NAME1 + i, "");
		}
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：OnBoardListCommand												 */
/* 内容：小窓(WM_COMMAND)。OK で pInfo へ反映、キャンセルは何も変えず閉じる	 */
/* 日付：2026/12/03															 */
/* ========================================================================= */
static void OnBoardListCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify)
{
	switch (nID) {
	case IDOK:
		ApplyBoardListDlg (hWnd);
		CloseBoardListDlg ();
		UpdateBoardListButton ();
		break;
	case IDCANCEL:
		CloseBoardListDlg ();
		break;
	}
}

/* ========================================================================= */
/* 関数名：ApplyBoardListDlg												 */
/* 内容：小窓の入力を pInfo の 1 か所へ反映する							 */
/*       番号が 0・空の行は使わず、上から詰めて入れる。名前は編集欄の文字列	 */
/*       （他の管理画面と同じ UTF-8）のまま 31 バイトに丸める				 */
/* 日付：2026/12/03															 */
/* ========================================================================= */
static void ApplyBoardListDlg(HWND hWnd)
{
	PSUBGAME_PINBALLINFOSAVE pInfo;
	int i, nCount, nNum;
	char szNum[32], szName[PINBALLINFO_BOARDNAME];

	pInfo = (PSUBGAME_PINBALLINFOSAVE)g_pSubGameInfo->pInfo;
	nCount = 0;
	for (i = 0; i < PINBALLINFO_BOARDS; i ++) {
		ZeroMemory (szNum, sizeof (szNum));
		GetDlgItemText (hWnd, IDC_PBL_NUM1 + i, szNum, sizeof (szNum) - 1);
		nNum = PbiClampInt (atoi (szNum), 0, 65535);
		if (nNum == 0) {
			continue;				/* 空欄・0 の行は使わない */
		}
		ZeroMemory (szName, sizeof (szName));
		GetDlgItemText (hWnd, IDC_PBL_NAME1 + i, szName, sizeof (szName));	/* 31 バイトで切れる */
		PinballBoardNameFix (szName);
		pInfo->awBoardInfo[nCount] = (WORD)nNum;
		memcpy (pInfo->aszBoardName[nCount], szName, PINBALLINFO_BOARDNAME);
		nCount ++;
	}
	pInfo->byBoardCount = (BYTE)nCount;
	for (i = nCount; i < PINBALLINFO_BOARDS; i ++) {
		pInfo->awBoardInfo[i] = 0;
		ZeroMemory (pInfo->aszBoardName[i], PINBALLINFO_BOARDNAME);
	}
	PinballInfoClamp (pInfo);
}

/* Copyright(C)URARA-works 2003-2005 */
