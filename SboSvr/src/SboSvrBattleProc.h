/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* ファイル名：	SboSvrBattleProc.h											 */
/* 概要：		戦闘処理の外部参照用定義									 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成日：		2004/07/13													 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern void BattleProcCheck		(PCHARINFO);								/* 戦闘行動チェック */
extern void SetGuard			(PCHARINFO, BOOL);							/* 構え(防御)の開始・終了 */
extern BOOL IsGuard				(PCHARINFO);								/* 構えているか */
extern BOOL BattleProc			(DWORD, DWORD);								/* 戦闘処理 */
extern BOOL BattleProcWeapon	(PCHARINFO);								/* 武器処理 */
extern BOOL DamageAfterProcPC	(PCHARINFO, PCHARINFO);						/* ダメージ受けた後の処理(PC) */
extern BOOL DamageAfterProcNPC	(PCHARINFO, PCHARINFO);						/* ダメージ受けた後の処理(NPC) */
extern void AddBattleDamage		(PCHARINFO, PCHARINFO, int);				/* 敵に与えたダメージを覚える(討伐報酬を分ける用) */
extern void ClearBattleDamage	(DWORD);									/* 覚えたダメージを消す(キャラ削除時) */
extern int  RenkeiCheck			(PCHARINFO, PCHARINFO);						/* 連携ボーナスの倍率(%)。当たった時に呼ぶ */
extern BOOL BattleProcAtack		(PCHARINFO, PCHARINFO);						/* 戦闘処理(直接攻撃) */
extern BOOL MimicReveal			(PCHARINFO, PCHARINFO);						/* 宝箱の敵が正体を現す（第2引数を狙う戦闘２になる） */
extern void ResurrectionBack	(PCHARINFO);								/* 復活位置で蘇生 */
extern void	AddStatus			(PCHARINFO pChar, BYTE byType, int nData);	/* パラメータの追加 */
extern void AddExp				(PCHARINFO, DWORD, BOOL);					/* 経験値を追加 */
extern void AddGold				(PCHARINFO, DWORD, BOOL);					/* 所持金を追加（999999 で止まる） */


/* Copyright(C)URARA-works 2003-2005 */
