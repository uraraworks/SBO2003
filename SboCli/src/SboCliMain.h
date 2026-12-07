/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* 登録クラス名：	SBOCLI													 */
/* 概要：			外部参照用定義											 */
/* 作成：			年がら年中春うらら(URARA-works)							 */
/* 作成開始日：		2003/04/29												 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern int GetCharID(DWORD);										/* キャラ番号を取得 */
extern void StopBGM();												/* BGM停止 */
extern void PlayBGM(DWORD, BOOL bPlay = FALSE);					/* BGM演奏 */
extern void SaveIniOption(void);									/* オプション設定をiniへ保存 */
extern void SaveVolumeOption(BOOL bMusic);
/* Copyright(C)URARA-works 2003-2005 */
