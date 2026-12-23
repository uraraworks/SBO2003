/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* ファイル名：	SboSvrSaveLoadRecipeInfo.h									 */
/* 概要：		作り手情報・レシピ情報読み書き処理(定義ファイル)			 */
/* 作成日：		2026/11/07													 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern BOOL SaveMakerInfo(void);								/* 作り手情報保存 */
extern BOOL LoadMakerInfo(void);								/* 作り手情報読み込み */
extern BOOL SaveTrialRoomInfo(void);							/* お試し個室保存 */
extern BOOL LoadTrialRoomInfo(void);							/* お試し個室読み込み */
extern BOOL SaveNpcScriptInfo(void);							/* NPC の動きのスクリプト保存 */
extern BOOL LoadNpcScriptInfo(void);							/* NPC の動きのスクリプト読み込み */
extern BOOL SaveRecipeInfo(void);								/* レシピ情報保存 */
extern BOOL LoadRecipeInfo(void);								/* レシピ情報読み込み */

/* Copyright(C)URARA-works 2003-2005 */
