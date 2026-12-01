/* Copyright(C)URARA-works 2026 */
/* ========================================================================= */
/* 概要：		盤の配置の編集ダイアログ処理定義ファイル					 */
/* ファイル名：	AdminDlgEtcSubGameEditPinballBoard.h						 */
/* 作成日：		2026/12/01													 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern void ShowDlgEtcSubGameEditPinballBoard(HWND hWndParent);			/* ダイアログ表示(盤の配置の編集) */
extern void CloseDlgEtcSubGameEditPinballBoard(void);					/* ダイアログ終了(盤の配置の編集。編集内容は捨てる) */
extern BOOL ShowDlgPinballPlayerEditor(HWND hWndParent);				/* ダイアログ表示(プレイヤー用の盤工房。サブゲーム情報には触れない。スマホ表示では開けず FALSE) */
extern void ClosePinballPlayerEditor(void);							/* ダイアログ終了(プレイヤー用の盤工房。作りかけは残す) */

/* Copyright(C)URARA-works 2026 */
