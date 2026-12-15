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
void RebuildAnimatedMapParts(void);
extern int GetCharID(DWORD);										/* キャラ番号を取得 */
extern void StopBGM();												/* BGM停止 */
extern void PlayBGM(DWORD, BOOL bPlay = FALSE);					/* BGM演奏 */
extern void SaveIniOption(void);									/* オプション設定をiniへ保存 */
extern void SaveVolumeOption(BOOL bMusic);
/* Copyright(C)URARA-works 2003-2005 */

/* SendCmdCHARPOS がローカルに返す歩行通知だけに付ける。通信には載せない。 */
#define FLGCHARPOS_LOCAL_WALK 0x10
BOOL RejectTailingMagic(PCHARINFO pChar);
void ResetMagicCast(PCHARINFO pChar, BOOL bStart);
void AccumulateMagicCast(PCHARINFO pChar, DWORD dwNow);
