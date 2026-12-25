/* Copyright(C)URARA-works 2026 */
/* ========================================================================= */
/* ファイル名：	CharProcMERCENARY.h											 */
/* 内容：		キャラ処理(傭兵)クラス 定義ファイル							 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2026/11/08													 */
/* ========================================================================= */

#pragma once

#include "CharProcBase.h"
#include <vector>

class NpcBrain;

/* ========================================================================= */
/* クラス宣言																 */
/* ========================================================================= */

typedef class CCharProcMERCENARY : public CCharProcBase
{
public:
	CCharProcMERCENARY();								/* コンストラクタ */

	BOOL Proc		(DWORD dwTime);								/* 処理 */

protected:
	BOOL	ProcFollow		(PCHARINFO pOwner, DWORD dwTime);		/* 雇い主についていく */
	BOOL	ProcBattle		(PCHARINFO pOwner, DWORD dwTime);		/* 近くの敵と戦う */
	DWORD	FindEnemy		(PCHARINFO pOwner);						/* 戦う相手を探す */
	BOOL	IsEnemyValid	(DWORD dwTblID);						/* 戦える敵か */
	BOOL	IsFront			(PCHARINFO pCharTmp);					/* 目の前にいるか */
	BOOL	CanWalk			(int x, int y, BOOL bDoor = FALSE);	/* 地形として歩けるマスか(人は見ない。bDoor=閉まった扉も通れる扱い) */
	BOOL	OpenDoor		(int x, int y);							/* そのマスの閉まった扉を開ける */
	void	FinishWarp		(PCHARINFO pOwner, DWORD dwTime);		/* 消えてから雇い主のとなりに出る */
	BOOL	CanStep			(int x, int y);							/* そのマスへ1歩進めるか */
	int		PathDir			(int nX, int nY, int nMaxDist, int *pnDist = NULL, BOOL bChars = TRUE);	/* 目標のとなりへ行く道の最初の向き */
	BOOL	StepToward		(int nX, int nY);						/* 目標のマスへ1歩近づく */
	BOOL	StepDirection	(int nDirection);						/* 指定の向きへ1歩進む */
	BOOL	WarpNearOwner	(PCHARINFO pOwner);						/* 雇い主のとなりへ移る */
	void	SyncParty		(PCHARINFO pOwner, DWORD dwTime);		/* 仲間の一覧とHP・Manaを知らせる */
	BOOL	IsInTail		(PCHARINFO pOwner);						/* 雇い主の「ついていく」の列に入っているか */
	PCHARINFO GetTailEnd	(PCHARINFO pOwner);						/* 雇い主の列のいちばん後ろ */
	void	BuildPathField	(int nMaxDist, BOOL bChars);			/* 自分のまわりの道のりの表を作る */
	BOOL	ProcUseItem		(PCHARINFO pOwner, DWORD dwTime);		/* 持たせてもらった回復の道具を使う */
	NpcBrain *BrainFor		(int nHook);							/* 使えるスクリプトの頭脳（nHook：0=merc_pick_enemy 1=merc_giveup 2=merc_use_item。NULL=スクリプトが無い・フックが無い・失敗が続いて使わない。段階 3c） */
	void	BrainFailed		(void);									/* スクリプトの失敗を数える（続けて失敗したらスクリプトが変わるまで使わない） */
	DWORD	PickEnemyByScript(NpcBrain *pBrain, PCHARINFO pOwner, const void *pvCand, DWORD dwDefault);	/* 戦う相手をスクリプトの merc_pick_enemy に聞く（戻り：選んだ敵。聞けない・失敗は既定） */
	BOOL	GiveUpByScript	(PCHARINFO pOwner, PCHARINFO pEnemy, DWORD dwTime);		/* 戦っている敵をあきらめるかスクリプトの merc_giveup に聞く（TRUE=あきらめる） */
	BOOL	WalkByScript	(int nKind, PCHARINFO pTarget, int nTX, int nTY, DWORD dwEnemyID, DWORD dwTime, BOOL &bStepped, BOOL &bWarp);	/* 歩く 1 歩をスクリプトの merc_follow・merc_approach に聞く（段階 3d。TRUE＝答えがあった。FALSE＝今までの歩き方のまま） */
	BOOL	StepScript		(int nDirection, BOOL bDoor);			/* スクリプトが選んだ向きへ 1 歩（行けない時、開けられる扉なら開ける） */
	BOOL	RejoinByScript	(PCHARINFO pEnd, DWORD dwTime);			/* 列に入り直すかスクリプトの merc_rejoin に聞く（TRUE＝入り直す。段階 3d） */
	static int BrainPathDir	(void *pCtx);							/* スクリプトの path_dir() の元 */
	static int BrainCanStep	(void *pCtx, int x, int y);				/* スクリプトの can_walk() の元 */
	PCHARINFO ItemTargetByScript(PCHARINFO pOwner, PCHARINFO pDefault, DWORD dwTime);	/* 回復の道具を使う相手をスクリプトの merc_use_item に聞く（戻り：使う相手。NULL=使わない） */

protected:
	DWORD	m_dwOwnerX;									/* 前に見た雇い主の位置(横) */
	DWORD	m_dwOwnerY;									/* 前に見た雇い主の位置(縦) */
	DWORD	m_dwEnemy;									/* 戦っている敵 */
	DWORD	m_dwLastSearch;								/* 最後に敵を探した時間 */
	DWORD	m_dwNoEnemyTime;							/* 敵が見つからなくなった時間 */
	DWORD	m_dwLastAtack;								/* 最後に攻撃した時間 */
	DWORD	m_dwStuckTime;								/* 雇い主に近づけなくなった時間 */
	DWORD	m_dwWarpTime;								/* 雇い主のとなりへ移るため消え始めた時間(0=移動中でない) */
	DWORD	m_dwLastOwnerPath;							/* 戦闘中に雇い主まで行けるか最後に調べた時間 */
	DWORD	m_dwBattleProgress;							/* 戦いで最後に殴った・近づけた時間 */
	DWORD	m_dwIgnoreEnemy;							/* しばらく相手にしない敵(近づけなかった) */
	DWORD	m_dwIgnoreUntil;							/* その敵を相手にしない時間の終わり */
	DWORD	m_dwDeadTime;								/* 倒れた時間 */
	DWORD	m_dwLastSync;								/* 最後に仲間へ知らせた時間 */
	WORD	m_wSyncHP;									/* 最後に知らせたHP */
	WORD	m_wSyncMana;								/* 最後に知らせたMana */
	BYTE	m_bySyncState;								/* 最後に知らせた状態 */
	DWORD	m_dwLastItemCheck;							/* 最後に道具を使うか考えた時間 */
	DWORD	m_dwBattleStart;							/* 今の敵と戦い始めた時間（スクリプトに教えるだけ） */
	int		m_nWalkTX, m_nWalkTY;						/* スクリプトの path_dir() が道さがしする行き先 */
	DWORD	m_dwRejoinLast;								/* 最後に merc_rejoin に聞いた時間（0=まだ） */
	BOOL	m_bRejoinNo;								/* その時の答えが「入り直さない」か */
	DWORD	m_dwGiveUpLast;								/* 最後に merc_giveup に聞いた時間（0=まだ） */

	/* 道のりの表（道さがしの結果を少しの間使い回す。敵の候補ごとに道さがしをし直さないため） */
	struct PATHFIELD {
		BOOL	bValid;									/* 作ってあるか */
		DWORD	dwMapID;								/* 作った時のマップ */
		int		nSX, nSY;								/* 作った時の自分の位置 */
		int		nMaxDist;								/* 調べた広さ(歩数) */
		DWORD	dwTime;									/* 作った時間 */
		int		nOX, nOY, nW;							/* 表の左上と幅 */
		std::vector<short> anFirst;						/* そのマスへ行く最初の向き(-1=行けない) */
		std::vector<short> anDist;						/* そのマスまでの歩数 */
	} m_aPathField[2];									/* [0]=人を見ない [1]=人のマスは通れない */
} CCharProcMERCENARY, *PCCharProcMERCENARY;


/* ========================================================================= */
/* 傭兵の管理（雇い主1人につき1人まで）										 */
/* ========================================================================= */

extern BOOL			IsMercenary			(PCHARINFO pChar);						/* 傭兵か */
extern PCHARINFO	GetMercenaryOwner	(PCHARINFO pMerc);						/* 傭兵の雇い主(いなければ NULL) */
extern PCHARINFO	GetMercenaryFront	(PCHARINFO pChar);						/* 目の前にいる生きた傭兵(いなければ NULL) */
extern void			MercenaryTalk		(PCHARINFO pChar, PCHARINFO pCharNpc);	/* 傭兵所のNPCに話しかけた(雇う・別れる) */
extern void			MercenaryDismiss	(PCHARINFO pChar);						/* 雇っている傭兵と別れる(仲間コマンドから) */
extern BOOL			MercenaryDamaged	(PCHARINFO pChar, PCHARINFO pMerc);		/* 傭兵が攻撃を受けた後の処理(倒れたら TRUE) */
extern BOOL			MercenaryItemCheck	(PCHARINFO pMerc, BYTE byItemType);		/* その種類の道具を傭兵に使えるか */
extern void			MercenaryTailOff	(PCHARINFO pMerc);						/* 傭兵を「ついていく」の列から外す */
extern void			MercenaryTailOffBack(PCHARINFO pChar);						/* すぐ後ろに並んでいる傭兵を列から外す */
extern BOOL			FindPosNearChar		(PCHARINFO pChar, PCHARINFO pTarget, int &x, int &y);		/* 相手のとなりの空いたマス */
extern void			MercenarySetBattleMode(PCHARINFO pChar, BOOL bBattle);		/* 雇い主の戦闘モードを覚える */
extern void			MercenaryClearBattleMode(DWORD dwTblID);					/* 戦闘モードの覚えを消す(マップ移動・ログアウト) */
extern BOOL			IsCharBattleMode	(PCHARINFO pChar);						/* そのプレイヤーが今、戦闘モードか */

/* 道具を持たせる（取り引き画面で渡す。傭兵は持っている道具を全部返そうとする） */
#define MERC_MAXITEM		(5)													/* 傭兵が持てる道具の数 */
#define MERC_TRADERANGE		(10)												/* 向き合わなくても道具を渡せる範囲(仲間のHPが見える範囲) */
extern BOOL			MercenaryCanHold	(PITEMINFO pItem);						/* 傭兵に持たせられる道具か(HP回復だけ) */
extern BOOL			MercenaryIsFighting	(PCHARINFO pMerc);						/* 傭兵が敵と戦っている最中か */
extern BOOL			MercenaryTradeCheck	(PCHARINFO pOwner, PCHARINFO pMerc, const WORD *pwaItem, DWORD dwGold, LPSTR pszMsg, int nMsgSize);	/* 取り引きで渡すものを傭兵が受け取れるか */
extern void			MercenaryTellItems	(PCHARINFO pOwner, PCHARINFO pMerc);	/* 傭兵の持ち物を雇い主に知らせる */
extern void			MercenaryOwnerLogout(PCHARINFO pOwner);						/* 雇い主がログアウトする(道具を返してから帰る) */
extern void			MercenaryRemoveAll	(void);									/* 全部の傭兵を帰す(サーバーを止める前。道具は雇い主へ) */

/* Copyright(C)URARA-works 2026 */
