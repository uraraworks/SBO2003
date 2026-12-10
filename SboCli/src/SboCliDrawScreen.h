/* Copyright(C)URARA-works 2003-2006 */
/* ========================================================================= */
/* ファイル名：	SboCliDrawScreen.h											 */
/* 内容：		画面表示の外部参照用定義									 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2003/04/29													 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern void TextOut2	(HDC, int, int, char *, COLORREF);			/* 黒縁取りで文字描画 */
BOOL ScreenUsesMapPart(WORD wPart);
BOOL ScreenNeedsPeriodicDraw(void);
extern void DrawScreen	(HWND, HDC);								/* 画面の描画 */
extern int GetSysMsgBottomOfs	(void);										/* 戦闘ログを上へ持ち上げる量(特技の帯が出ている間) */
extern void AddSysMsg	(LPSTR, COLORREF);							/* システムメッセージの追加 */
extern void AddDropEffect	(DWORD dwMapID, int nWorldX, int nWorldY, DWORD dwItemNo);	/* アイテムドロップ演出の追加 */
extern void SetDropEffectOwner	(DWORD dwItemNo, DWORD dwCharID);	/* 演出のアイテムをもらった人を設定 */

/* Copyright(C)URARA-works 2003-2006 */
