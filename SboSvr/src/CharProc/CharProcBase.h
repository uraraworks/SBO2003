/* Copyright(C)URARA-works 2006 */
/* ========================================================================= */
/* ファイル名：	CharProcBase.h												 */
/* 内容：		キャラ処理基底クラス 定義ファイル							 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2006/01/16													 */
/* ========================================================================= */

#pragma once

/* ========================================================================= */
/* クラス宣言																 */
/* ========================================================================= */

struct _NPCBRAINOBS;
struct _NPCBRAINCMD;

/* 動きのスクリプト(Lua。docs/npc-brain.md)を使う NPC の状態（動かない・止まるかランダムの NPC が使う。村人・敵は各自で持つ） */
typedef struct _CHARPROCBRAIN {
	int		nFail;										/* 続けて失敗した回数 */
	BOOL	bOff;										/* 失敗が続いたので、スクリプトが変わるまで使わない */
	DWORD	dwGen;										/* 覚えているスクリプトの世代（読み直されたら失敗の数えを戻す） */
	DWORD	dwKey;										/* 記憶(mem)の引き出しの番号（キャラのテーブル番号） */
	BOOL	bKeyed;										/* dwKey に記憶を作った */
	BOOL	bWait;										/* wait の最中 */
	DWORD	dwWaitEnd;									/* wait が終わる時間 */
} CHARPROCBRAIN;

typedef class CCharProcBase
{
public:
			CCharProcBase();									/* コンストラクタ */
	virtual ~CCharProcBase();									/* デストラクタ */

			void Create		(PCHARINFO pChar);							/* 作成 */
	virtual BOOL Proc		(DWORD dwTime);								/* 処理 */
	virtual void GetPos		(BYTE &byPosX, BYTE &byPosY);				/* 座標を取得 */
			void SetProc	(PCHARINFO pChar);							/* 処理を設定 */
	virtual void ChgTarget	(DWORD dwTblID, BYTE byDirection);			/* ターゲット変更 */


protected:
	BOOL NpcProcSEARCH_Check(PCHARINFO pChar, PCHARINFO pCharTmp, int nX, int nY, PDWORD pdwBlockPC = NULL);	/* 検索処理チェック（PC判定結果も返せる） */
	BOOL PartsMoveProc		(PCHARINFO pChar);										/* 移動パーツにのっていれば移動させる */
	void MoveStartPosProc	(PCHARINFO pChar);										/* 開始位置に移動 */
	BOOL TalkPCScan			(BOOL bApply, int *pnPcDir);							/* 目の前で向かい合っているプレイヤーがいるか（bApply=TRUE ならそちらを向く。pnPcDir にそのプレイヤーの向き） */
	BOOL BrainDecide		(struct _NPCBRAINOBS &Obs, int nAllow, struct _NPCBRAINCMD &Cmd);	/* 動きのスクリプトの decide に聞く（TRUE=命令を受け取った。FALSE=スクリプトが無い・使えない・失敗したので今までの動き） */


protected:
	int				m_nPosX;							/* 座標(横) */
	int				m_nPosY;							/* 座標(縦) */
	DWORD			m_dwLastTimeProc;					/* 最後に処理した時間 */
	PCHARINFO		m_pChar;							/* キャラ情報 */
	CHARPROCBRAIN	m_Brain;							/* 動きのスクリプトの状態（BrainDecide が使う） */
} CCharProcBase, *PCCharProcBase;

/* Copyright(C)URARA-works 2006 */
