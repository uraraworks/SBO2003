/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* 概要：		サブゲーム情報(SBOじゃん)ダイアログ処理実装ファイル			 */
/* ファイル名：	AdminDlgEtcSubGameEditJanjan.cpp							 */
/* 作成日：		2026/11/27													 */
/* ========================================================================= */
#include "stdafx.h"
#include "../../resource.h"
#include "../Glbldata.h"
#include "../SboCliSendCmd.h"
#include "../../../common/Janjan.h"

/* ========================================================================= */
/* グローバル変数定義														 */
/* ========================================================================= */
static HWND s_hWndDlg = NULL;									/* ダイアログのウィンドウハンドル */
static HWND s_hWndParent = NULL;								/* 親ウィンドウ */

/* 役表の編集用の作業コピー（反映・追加・削除で変え、GetData で保存用の情報へ書き戻す） */
static JANJANROLE s_aRole[JANJAN_ROLE_MAX];
static int s_nRole = 0;
/* 役の鳴ける相手の表示名（番号＝byMeld） */
static const char *s_apszRoleMeld[] = { "誰の捨て牌でも鳴ける", "左隣の人の捨て牌だけ", "鳴き不可（手の中だけ）" };

/* CPU強さの表示名（番号＝byCpuLevel。1〜3） */
static const char *s_apszCpuLevel[JANJAN_CPU_LEVEL_MAX + 1] = { "(既定=ふつう)", "よわい", "ふつう", "つよい" };

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
void ShowDlgEtcSubGameEditJanjan(HWND hWndParent);								/* ダイアログ表示(サブゲーム情報(SBOじゃん)) */
void CloseDlgEtcSubGameEditJanjan(void);										/* ダイアログ終了(サブゲーム情報(SBOじゃん)) */
void GetDataDlgEtcSubGameEditJanjan(void);										/* 入力データを取得(サブゲーム情報(SBOじゃん)) */
static LRESULT CALLBACK DlgProc(HWND, UINT, WPARAM, LPARAM);					/* ダイアログ処理 */
static BOOL OnInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam);				/* メッセージハンドラ(WM_INITDIALOG) */
static void FillItemCombo(HWND hWnd, int nID, int nValue);						/* チケットのアイテム一覧（0=なし）を作る */
static void OnCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify);		/* メッセージハンドラ(WM_COMMAND) */
static void RenewRoleList(int nSel);											/* 役表の一覧を作り直す */
static void LoadRoleEdit(void);													/* 選んでいる行を入力欄へ */
static void GetRoleEdit(JANJANROLE *pRole);										/* 入力欄の内容を 1 行に */

/* ========================================================================= */
/* 関数名：ShowDlgEtcSubGameEditJanjan										 */
/* 内容：ダイアログ表示(サブゲーム情報(SBOじゃん))							 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
void ShowDlgEtcSubGameEditJanjan(HWND hWndParent)
{
	if (s_hWndDlg) {
		return;
	}

	s_hWndParent = hWndParent;
	s_hWndDlg = CreateDialog (NULL, (LPCTSTR)IDD_ETC_SUBGAME_EDIT_JANJAN, hWndParent, (DLGPROC)DlgProc);
	if (s_hWndDlg == NULL) {
		return;
	}

	ShowWindow (s_hWndDlg, SW_SHOW);
}

/* ========================================================================= */
/* 関数名：CloseDlgEtcSubGameEditJanjan										 */
/* 内容：ダイアログ終了(サブゲーム情報(SBOじゃん))							 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
void CloseDlgEtcSubGameEditJanjan(void)
{
	if (s_hWndDlg == NULL) {
		return;
	}
	DestroyWindow (s_hWndDlg);
	s_hWndDlg = NULL;
	s_hWndParent = NULL;
}

/* ========================================================================= */
/* 関数名：GetDataDlgEtcSubGameEditJanjan									 */
/* 内容：入力データを取得(サブゲーム情報(SBOじゃん))						 */
/*       範囲外の入力は、遊べる範囲に丸める（サーバーも丸める）			 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
void GetDataDlgEtcSubGameEditJanjan(void)
{
	PSUBGAME_JANJANINFOSAVE pInfo;
	char szTmp[16];
	int nSel, nNum;

	pInfo = (PSUBGAME_JANJANINFOSAVE)g_pSubGameInfo->pInfo;
	/* 参加チケット（アイテムと必要枚数。枚数 0 は無料でSキー） */
	nSel = (int)SendMessage (GetDlgItem (s_hWndDlg, IDC_JJ_TICKET), CB_GETCURSEL, 0, 0);
	pInfo->wTicketItemID = (WORD)((nSel < 0) ? 0 : (nSel > 65535) ? 65535 : nSel);
	ZeroMemory (szTmp, sizeof (szTmp));
	GetWindowText (GetDlgItem (s_hWndDlg, IDC_JJ_TICKETNUM), szTmp, sizeof (szTmp));
	nNum = atoi (szTmp);
	pInfo->byTicketNum = (BYTE)((nNum < 0) ? 0 : (nNum > JANJAN_TICKET_MAX) ? JANJAN_TICKET_MAX : nNum);
	/* 参加募集の待ち時間（秒。0 や空は既定） */
	ZeroMemory (szTmp, sizeof (szTmp));
	GetWindowText (GetDlgItem (s_hWndDlg, IDC_JJ_WAITSEC), szTmp, sizeof (szTmp));
	nNum = atoi (szTmp);
	pInfo->wWaitSec = (WORD)((nNum < 0) ? 0 : (nNum > JANJAN_WAIT_MAX) ? JANJAN_WAIT_MAX : nNum);
	/* CPU強さ */
	nSel = (int)SendMessage (GetDlgItem (s_hWndDlg, IDC_JJ_LEVEL), CB_GETCURSEL, 0, 0);
	pInfo->byCpuLevel = (BYTE)((nSel < 0) ? 0 : (nSel > JANJAN_CPU_LEVEL_MAX) ? JANJAN_CPU_LEVEL_MAX : nSel);
	/* 役表（作業コピーを書き戻す。丸めで絵柄は昇順・点数は 1〜99 になる） */
	ZeroMemory (pInfo->aRole, sizeof (pInfo->aRole));
	CopyMemory (pInfo->aRole, s_aRole, sizeof (JANJANROLE) * s_nRole);
	pInfo->byRoleCount = (BYTE)s_nRole;
	JanjanInfoClamp (pInfo);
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
/* 関数名：OnInitDialog														 */
/* 内容：メッセージハンドラ(WM_INITDIALOG)									 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
static BOOL OnInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam)
{
	RECT rt;
	int i;
	char szTmp[16];
	HWND hWndTmp;
	PSUBGAME_JANJANINFOSAVE pInfo;

	/* ウィンドウサイズを親のクライアント領域に合わせる */
	GetClientRect (s_hWndParent, &rt);
	SetWindowPos (hWnd, NULL, 0, 0, rt.right, rt.bottom, SWP_NOZORDER | SWP_NOMOVE);

	/* 「CPU強さ」コンボボックスに項目追加 */
	hWndTmp = GetDlgItem (hWnd, IDC_JJ_LEVEL);
	for (i = 0; i <= JANJAN_CPU_LEVEL_MAX; i ++) {
		SendMessage (hWndTmp, CB_ADDSTRING, 0, (LPARAM)s_apszCpuLevel[i]);
	}

	pInfo = (PSUBGAME_JANJANINFOSAVE)g_pSubGameInfo->pInfo;
	SendMessage (hWndTmp, CB_SETCURSEL, (pInfo->byCpuLevel > JANJAN_CPU_LEVEL_MAX) ? JANJAN_CPU_LEVEL_MAX : pInfo->byCpuLevel, 0);
	FillItemCombo (hWnd, IDC_JJ_TICKET, pInfo->wTicketItemID);
	wsprintf (szTmp, "%d", pInfo->byTicketNum);
	SetWindowText (GetDlgItem (hWnd, IDC_JJ_TICKETNUM), szTmp);
	wsprintf (szTmp, "%d", pInfo->wWaitSec);
	SetWindowText (GetDlgItem (hWnd, IDC_JJ_WAITSEC), szTmp);

	/* 役表：絵柄（0〜15）・鳴ける相手の選び肢、保存してある行を作業コピーへ */
	{
		static const int s_anTile[3] = { IDC_JJ_ROLET1, IDC_JJ_ROLET2, IDC_JJ_ROLET3 };
		int j;

		for (j = 0; j < 3; j ++) {
			hWndTmp = GetDlgItem (hWnd, s_anTile[j]);
			for (i = 0; i < JANJAN_KINDS; i ++) {
				wsprintf (szTmp, "%d", i);
				SendMessage (hWndTmp, CB_ADDSTRING, 0, (LPARAM)szTmp);
			}
			SendMessage (hWndTmp, CB_SETCURSEL, j, 0);
		}
		hWndTmp = GetDlgItem (hWnd, IDC_JJ_ROLEMELD);
		for (i = 0; i <= JANJAN_ROLEMELD_NONE; i ++) {
			SendMessage (hWndTmp, CB_ADDSTRING, 0, (LPARAM)s_apszRoleMeld[i]);
		}
		SendMessage (hWndTmp, CB_SETCURSEL, 0, 0);
		SendMessage (GetDlgItem (hWnd, IDC_JJ_ROLENAME), EM_LIMITTEXT, sizeof (s_aRole[0].szName) - 1, 0);
		SetWindowText (GetDlgItem (hWnd, IDC_JJ_ROLEPT), "1");
		ZeroMemory (s_aRole, sizeof (s_aRole));
		s_nRole = min ((int)pInfo->byRoleCount, JANJAN_ROLE_MAX);
		CopyMemory (s_aRole, pInfo->aRole, sizeof (JANJANROLE) * s_nRole);
		RenewRoleList (0);
	}

	return FALSE;
}

/* ========================================================================= */
/* 関数名：RoleLine															 */
/* 内容：役表の 1 行の一覧表示用の文字列を作る								 */
/* ========================================================================= */
static void RoleLine(int nNo, char *pszOut, int nSize)
{
	const JANJANROLE *pRole = &s_aRole[nNo];

	snprintf (pszOut, nSize, "%d: %s [%d,%d,%d] %d点 %s", nNo + 1, pRole->szName[0] ? pRole->szName : "(名前なし)",
			pRole->abyTile[0], pRole->abyTile[1], pRole->abyTile[2], pRole->byPoint,
			s_apszRoleMeld[(pRole->byMeld > JANJAN_ROLEMELD_NONE) ? 0 : pRole->byMeld]);
}

/* ========================================================================= */
/* 関数名：RenewRoleList													 */
/* 内容：役表の一覧を作り直す（nSel の行を選ぶ。行が無ければ入力欄は今のまま）	 */
/* ========================================================================= */
static void RenewRoleList(int nSel)
{
	HWND hWndList = GetDlgItem (s_hWndDlg, IDC_JJ_ROLELIST);
	char szTmp[160];
	int i;

	SendMessage (hWndList, LB_RESETCONTENT, 0, 0);
	for (i = 0; i < s_nRole; i ++) {
		RoleLine (i, szTmp, sizeof (szTmp));
		SendMessage (hWndList, LB_ADDSTRING, 0, (LPARAM)szTmp);
	}
	wsprintf (szTmp, "役表：%d行（最大%d行）。なければ今まで通り（上がりは1点）", s_nRole, JANJAN_ROLE_MAX);
	SetWindowText (GetDlgItem (s_hWndDlg, IDC_JJ_ROLEINFO), szTmp);
	if (s_nRole > 0) {
		SendMessage (hWndList, LB_SETCURSEL, max (0, min (nSel, s_nRole - 1)), 0);
		LoadRoleEdit ();
	}
}

/* 選んでいる行を入力欄へ */
static void LoadRoleEdit(void)
{
	int nSel = (int)SendMessage (GetDlgItem (s_hWndDlg, IDC_JJ_ROLELIST), LB_GETCURSEL, 0, 0);
	char szTmp[16];

	if ((nSel < 0) || (nSel >= s_nRole)) {
		return;
	}
	SetWindowText (GetDlgItem (s_hWndDlg, IDC_JJ_ROLENAME), s_aRole[nSel].szName);
	wsprintf (szTmp, "%d", s_aRole[nSel].byPoint);
	SetWindowText (GetDlgItem (s_hWndDlg, IDC_JJ_ROLEPT), szTmp);
	SendMessage (GetDlgItem (s_hWndDlg, IDC_JJ_ROLET1), CB_SETCURSEL, min ((int)s_aRole[nSel].abyTile[0], JANJAN_KINDS - 1), 0);
	SendMessage (GetDlgItem (s_hWndDlg, IDC_JJ_ROLET2), CB_SETCURSEL, min ((int)s_aRole[nSel].abyTile[1], JANJAN_KINDS - 1), 0);
	SendMessage (GetDlgItem (s_hWndDlg, IDC_JJ_ROLET3), CB_SETCURSEL, min ((int)s_aRole[nSel].abyTile[2], JANJAN_KINDS - 1), 0);
	SendMessage (GetDlgItem (s_hWndDlg, IDC_JJ_ROLEMELD), CB_SETCURSEL, min ((int)s_aRole[nSel].byMeld, (int)JANJAN_ROLEMELD_NONE), 0);
}

/* 入力欄の内容を 1 行に（範囲外は丸める。絵柄は昇順にそろえる） */
static void GetRoleEdit(JANJANROLE *pRole)
{
	char szTmp[16];
	int j, nNum, nSel, aTile[3];
	static const int s_anTile[3] = { IDC_JJ_ROLET1, IDC_JJ_ROLET2, IDC_JJ_ROLET3 };

	ZeroMemory (pRole, sizeof (JANJANROLE));
	GetWindowText (GetDlgItem (s_hWndDlg, IDC_JJ_ROLENAME), pRole->szName, sizeof (pRole->szName));
	pRole->szName[sizeof (pRole->szName) - 1] = '\0';
	ZeroMemory (szTmp, sizeof (szTmp));
	GetWindowText (GetDlgItem (s_hWndDlg, IDC_JJ_ROLEPT), szTmp, sizeof (szTmp));
	nNum = atoi (szTmp);
	pRole->byPoint = (BYTE)((nNum < 1) ? 1 : (nNum > JANJAN_ROLE_POINT_MAX) ? JANJAN_ROLE_POINT_MAX : nNum);
	for (j = 0; j < 3; j ++) {
		nSel = (int)SendMessage (GetDlgItem (s_hWndDlg, s_anTile[j]), CB_GETCURSEL, 0, 0);
		aTile[j] = (nSel < 0) ? 0 : (nSel >= JANJAN_KINDS) ? JANJAN_KINDS - 1 : nSel;
	}
	JanjanSort3 (aTile);
	for (j = 0; j < 3; j ++) {
		pRole->abyTile[j] = (BYTE)aTile[j];
	}
	nSel = (int)SendMessage (GetDlgItem (s_hWndDlg, IDC_JJ_ROLEMELD), CB_GETCURSEL, 0, 0);
	pRole->byMeld = (BYTE)((nSel < 0) ? 0 : (nSel > JANJAN_ROLEMELD_NONE) ? JANJAN_ROLEMELD_NONE : nSel);
}

/* ========================================================================= */
/* 関数名：OnCommand														 */
/* 内容：メッセージハンドラ(WM_COMMAND)（役表の行の選択・追加・削除・反映）	 */
/* ========================================================================= */
static void OnCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify)
{
	int nSel = (int)SendMessage (GetDlgItem (hWnd, IDC_JJ_ROLELIST), LB_GETCURSEL, 0, 0);

	switch (nID) {
	case IDC_JJ_ROLELIST:
		if (nCodeNotify == LBN_SELCHANGE) {
			LoadRoleEdit ();
		}
		break;

	case IDC_JJ_ROLEADD:		/* 入力欄の内容を新しい行として足す */
		if (nCodeNotify != BN_CLICKED) {
			break;
		}
		if (s_nRole >= JANJAN_ROLE_MAX) {
			MessageBox (hWnd, "役表はこれ以上足せません（最大16行）。", "SBOじゃん", MB_OK);
			break;
		}
		GetRoleEdit (&s_aRole[s_nRole]);
		s_nRole ++;
		RenewRoleList (s_nRole - 1);
		break;

	case IDC_JJ_ROLEDEL:		/* 選んでいる行を消す */
		if ((nCodeNotify != BN_CLICKED) || (nSel < 0) || (nSel >= s_nRole)) {
			break;
		}
		if (nSel < s_nRole - 1) {
			MoveMemory (&s_aRole[nSel], &s_aRole[nSel + 1], sizeof (JANJANROLE) * (s_nRole - 1 - nSel));
		}
		s_nRole --;
		ZeroMemory (&s_aRole[s_nRole], sizeof (JANJANROLE));
		RenewRoleList (nSel);
		break;

	case IDC_JJ_ROLESET:		/* 入力欄の内容で選んでいる行を直す */
		if ((nCodeNotify != BN_CLICKED) || (nSel < 0) || (nSel >= s_nRole)) {
			break;
		}
		GetRoleEdit (&s_aRole[nSel]);
		RenewRoleList (nSel);
		break;
	}
}

/* ========================================================================= */
/* 関数名：FillItemCombo													 */
/* 内容：チケットのアイテム一覧（0=なし）を作る								 */
/* 日付：2026/11/27															 */
/* ========================================================================= */
static void FillItemCombo(HWND hWnd, int nID, int nValue)
{
	HWND hWndCombo = GetDlgItem (hWnd, nID);
	char szTmp[160];
	int i, nCount = g_aItemInfo.GetSize ();

	SendMessage (hWndCombo, CB_RESETCONTENT, 0, 0);
	SendMessage (hWndCombo, CB_ADDSTRING, 0, (LPARAM)"0: なし");
	for (i = 1; (i < nCount) || (i <= nValue); i ++) {
		PITEMINFO pItem = (i < nCount) ? g_aItemInfo[i] : NULL;
		snprintf (szTmp, sizeof (szTmp), "%d: %s", i, pItem ? pItem->szName : "(不明)");
		SendMessage (hWndCombo, CB_ADDSTRING, 0, (LPARAM)szTmp);
	}
	SendMessage (hWndCombo, CB_SETCURSEL, nValue, 0);
}

/* Copyright(C)URARA-works 2003-2005 */
