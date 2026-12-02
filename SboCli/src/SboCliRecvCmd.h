/* Copyright(C)URARA-works 2003-2006 */
/* ========================================================================= */
/* ファイル名：	SboCliRecvCmd.cpp											 */
/* 内容：		コマンド受信処理の外部参照用定義							 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2003/04/29													 */
/* ========================================================================= */

#pragma once

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern void	SysMsgPendFlush			(BOOL);													/* メッセージ窓が開いている間に溜めた白文字を流す（TRUE=窓が開いていても流す） */
extern int	GetCharNo				(DWORD);													/* キャラ番号取得 */
extern PWNDINFO	QuestListOpen			(BOOL);														/* 依頼の一覧の窓を開く */
extern void	QuestStoryGreet			(DWORD);													/* 語り部の台詞を出す */
extern void	QuestIntroEnd			(DWORD);													/* 依頼の導入のお話を読み終わった（受けるかの確認を出す） */
extern void	QuestStoryGreetEnd		(DWORD);													/* 語り部の台詞が終わった（一覧を開く） */
extern int	GetCharNo2				(DWORD);													/* キャラ番号取得2 */
extern BOOL		IsPuzzleSeated			(void);														/* 落ち物パズルの席に座って遊んでいるか */
extern void		PuzzlePredictKey		(BYTE byKey, DWORD dwSerial);																	/* 落ち物パズルの先読み（キーを送った時に、座っている本人の落ち物を先に動かす） */
extern BOOL		GetLandState			(PCMDPARA_LANDSTATE pOut, DWORD *pdwRecvTime);												/* 土地取りすごろくの重ね描きの状態（遊んでいる間・観戦中だけ TRUE。pdwRecvTime=届いた時刻） */
extern BOOL		GetPuzzleState			(int nIdx, PCMDPARA_PUZZLESTATE pOut, const BYTE **ppBoard, BOOL *pbOver);			/* 落ち物パズルの重ね描きの状態（nIdx は 0〜PUZZLE_VIEW_MAX-1。見えている台とゲームオーバー後の少しの間だけ TRUE） */
typedef struct _PUZZLEREPLAYDRAW {
	BOOL		bReplay;							/* リプレイ再生中の台（遊んでいる台と同じに描き、右下に再生中の表示を出す） */
	BYTE		bySeatHint;							/* 自分が座る場所に立っている時の案内（PUZZLEIDLE_SEAT・PUZZLEIDLE_FREE の bit） */
	int			nRank;								/* リプレイ内の順位 */
	char		szName[PUZZLEREPLAY_NAME];			/* 記録したプレイヤー名 */
	char		szDate[PUZZLEREPLAY_DATE];			/* 記録した日時 */
} PUZZLEREPLAYDRAW, *PPUZZLEREPLAYDRAW;
extern void		GetPuzzleReplay			(int nIdx, PPUZZLEREPLAYDRAW pOut, BOOL *pbOver);											/* GetPuzzleState で取れた台のリプレイ再生の情報（再生中でなければ bReplay=FALSE。座る場所に立っていれば *pbOver を FALSE にする） */
/* SBOじゃん（クライアント側の卓の状態・操作） */
#define JAN_OP_MAX			(8)			/* 操作の行のボタンの最大数（ツモ・ロン・そろい・組そろい3・見送り） */
#define JANKEY_LEFT			(1)			/* JanKeyInput の引数 */
#define JANKEY_RIGHT		(2)
#define JANKEY_UP			(3)
#define JANKEY_DOWN			(4)
#define JANKEY_DECIDE		(5)
#define JANKEY_LEAVE		(6)
typedef struct _JANOP {
	BYTE		byAct;					/* JAN_ACT_* */
	BYTE		byParam;				/* GUMI の時は abyGumi の添字 */
} JANOP;
typedef struct _JANDRAW {
	CMDPARA_JANSTATE	St;				/* 最後に届いた状態 */
	char		aszName[4][JAN_NAME_LEN + 1];	/* 席名（ゲーム内の文字コード） */
	int			nCursor;				/* 自分の手牌のカーソル（0〜手牌の枚数-1。引いた牌も選べる） */
	int			nFocus;					/* 0=手牌の行 1=操作の行 */
	int			nOpSel;					/* 操作の行で選んでいるボタン */
	int			nOpNum;					/* 操作の行のボタンの数（0=操作の行なし） */
	JANOP		aOp[JAN_OP_MAX];
	int			nLeftMs;				/* 自分の待ち時間の残り（ms。待ちが無ければ 0） */
	int			nLimitMax;				/* この待ちの最初の長さ（ms。バーの割合用） */
	BOOL		bCanDiscard;			/* 今、自分が牌を捨てる番か */
	int			nStageMs;				/* 演出の経過(ms)。JANPHASE_DEAL は配牌の演出の頭から（JANJAN_DEAL_MS で終わり）・JANPHASE_OVER は局が終わってから（JANJAN_OVER_MS で終わり）。サーバーの dwLimitMs（残り）から逆算 */
	int			nCallSeat;				/* 直前に鳴いた席（0〜3。出す時間が過ぎたら -1。「○○さん そろい」の表示用） */
	int			nCallKind;				/* その鳴き（JANJAN_MELD_*） */
	int			nCallMs;				/* 鳴いてからの経過(ms) */
	BYTE		byRoleCount;			/* この卓の役表の行の数（JANSTATE_ROLES で届いたもの。0=役表なし）。common/Janjan.h の JanjanRolesFromInfo がそのまま読める並び */
	BYTE		byRolePad;
	JANJANROLE	aRole[JANJAN_ROLE_MAX];
} JANDRAW;
extern BOOL		IsJanSeated				(void);														/* SBOじゃんの席に座っているか */
extern BOOL		GetJanState				(int nIdx, JANDRAW *pOut);									/* SBOじゃんの重ね描きの状態（nIdx は 0〜15。見えている卓だけ TRUE） */
extern int		GetJanHelpRoles			(JANJANROLE *pOut);											/* 役の一覧（遊び方）に出す役表（座っている卓、なければ見えている卓の最初の役表のある卓）。行数を返す（0=なし） */
extern BOOL		JanHelpCanOpen			(void);														/* 役の一覧（遊び方）を開ける（座っている・近くに卓がある）か */
extern BOOL		IsJanHelpOpen			(void);														/* 役の一覧を開いているか（開いている間はキーをここで受ける。座っていなければ FALSE に戻る） */
extern void		JanHelpToggle			(void);														/* 役の一覧の開閉（？・H・スマホの「遊び方」） */
extern void		JanKeyInput				(int nKey);													/* SBOじゃんの操作（JANKEY_*。カーソルはクライアントだけで動かし、決定・席を立つだけサーバーへ送る） */
#define MAZE_VIEW_MAX			(8)															/* 迷路対戦で同時に覚える台の数 */
#define MAZEMODE_MOVE			(0)															/* 迷路対戦の操作：コマを動かす */
#define MAZEMODE_WALL			(1)															/* 迷路対戦の操作：壁を置く場所を選ぶ */
extern BOOL		IsMazeSeated			(void);														/* 迷路対戦の席に座って遊んでいるか */
extern BOOL		GetMazeState			(int nIdx, PCMDPARA_MAZESTATE pOut);							/* 迷路対戦の重ね描きの状態（nIdx は 0〜MAZE_VIEW_MAX-1。見えている台だけ TRUE） */
extern BOOL		GetMazePieceWalk		(int nIdx, int nPlayer, int *pnOfsX, int *pnOfsY, int *pnDir, int *pnAnime);	/* コマの歩き（向きは常に返し、歩いている間だけ TRUE。ずれはドット） */
extern int		GetMazeMySeat			(const CMDPARA_MAZESTATE *pSt);									/* 自分がどちらの席か（0/1。どちらでもなければ -1） */
extern BOOL		GetMazeSeatState		(PCMDPARA_MAZESTATE pOut);										/* 迷路対戦の座っている台の状態（座っていなければ FALSE） */
extern void		GetMazeCursor			(int *pnMode, int *pnX, int *pnY, int *pnOrient);				/* 壁を置くカーソルの状態（MAZEMODE_*・交点 0〜5・向き 0=横 1=縦） */
extern void		SetMazeCursor			(int nMode, int nX, int nY, int nOrient);						/* 壁を置くカーソルの状態を変える */
extern BOOL		MazeCanPlaceWall		(const CMDPARA_MAZESTATE *pSt, int nX, int nY, int nOrient);	/* 状態から盤面を復元して、壁を置けるか（サーバーと同じ判定） */
extern void		GetCameraBase			(int *pnX, int *pnY, int *pnOfsX, int *pnOfsY);				/* 描画の基準点（通常は自分のマス＋歩きずれ。迷路対戦の席に座っている間は盤の中央・ずれ 0） */
extern BOOL		GetDungeonStatus		(PCMDPARA_DGSTATUS pOut);									/* 番外編ダンジョン（拠点防衛以外）の状況（パネルを出す時だけ TRUE。しばらく届かなければ消える） */
extern BOOL		GetDefenseStatus		(PCMDPARA_DGDEFSTATUS pOut);								/* 拠点防衛の状態（帯を出す時だけ TRUE。しばらく届かなければ消える） */
extern DWORD	GetCharBuffRest			(DWORD dwTblID, int nType);									/* 攻撃力(0)・守備力(1)アップの残り(ms)。0=かかっていない */
extern int	GetEventDataSize		(BYTE);														/* イベント種別毎のデータサイズを取得 */
extern int	GetSubGameDataSize		(BYTE);														/* サブゲーム種別毎のデータサイズを取得 */
extern int	GetItemDataSize			(BYTE);														/* アイテム種別毎のデータサイズを取得 */
extern int	GetItemCount			(DWORD);													/* アイテム数を取得 */
extern int	GetImportantCount		(DWORD);													/* 大事な物の数を取得 */
extern int	GetImportantItem		(DWORD, int);												/* 大事な物の n 番目（0〜）の品の種類ID（無ければ 0） */
extern int	GetItemListRows			(DWORD);													/* 道具の一覧の行数（手持ち＋「大事な物…」の行） */
extern int	GetItemCountType		(DWORD, BYTE);												/* 種類指定でアイテム数を取得 */
extern int	GetItemCountTypeEqu		(DWORD, BYTE, int * = NULL);												/* 種類指定でアイテム数を取得(装備不可は除く) */
extern int	GetItemCountTypeID		(DWORD, BYTE, BYTE);										/* 種類指定でアイテムIDを取得 */
extern int	GetItemCountTypeIDEqu	(DWORD, BYTE, BYTE);										/* 種類指定でアイテムIDを取得(装備不可は除く) */
extern int	GetItemCountTypeNo		(DWORD, BYTE, BYTE);										/* 種類指定でアイテム番号を取得 */
extern int	GetItemCountTypeNoEqu	(DWORD, BYTE, BYTE);										/* 種類指定でアイテム番号を取得(装備不可は除く) */
extern int	GetCharDistance			(PCHARINFO pCharTarget, DWORD dwMapID, int x, int y, BYTE byDirection);		/* 指定キャラとの距離を求める */
extern void	RenewATDF				(DWORD);													/* 攻撃力・守備力の更新 */
extern void	RenewCharPosInfo		(void);														/* キャラ座標情報更新 */
extern void	FlushCharPosInfo		(void);														/* 保留中のキャラ座標情報を反映 */
extern void	RenewUseMagicInfo		(void);														/* 使用できる魔法一覧更新 */
extern void	RenewMapDark			(PCHARINFO pChar);											/* 暗闇描画情報を更新 */
extern BYTE	GetMapLightLevel		(void);														/* 今の場所で使うマップの明るさレベル */
extern float	GetCharLightTiles		(PCHARINFO pChar);											/* キャラの丸い灯りの半径(マス。0=全部見える) */
extern BOOL	IsMapDarkFlg			(void);														/* 今の場所で暗闇が効くか */
extern BOOL	IsMapHideArea			(void);														/* 明るいが壁の向こうは見えない所か */
extern void	RenewMapDarkHideArea	(void);														/* 明るく壁で隠す範囲の中を全部見せる */
extern BOOL	IsMapHideShowTile		(int nPos);												/* 隠す範囲の中で全部見せるマスか */
extern const BYTE *GetLightMask		(const void *pKey, int x, int y);						/* 灯りが照らせたマス */
extern BOOL	IsLightOtherRoom		(int x, int y);											/* 自分と違う部屋(隠す範囲)にある灯りか */
extern int	GetMapPosLight			(int mx, int my, BYTE *pbyPower, BYTE *pbyFlg);											/* マスの灯りの範囲(パーツ・光源) */														/* 今の場所で暗闇が効くか */
extern BOOL	IsMapViewMode			(void);														/* 今の場所で見える範囲(視界)が効くか */
extern BOOL	IsMapDarkHidePos		(int xTmp, int yTmp);										/* 自分からずれたマスが暗くて(見えなくて)隠すか */
extern void	ResetMapViewSeen		(void);														/* 一度見た所の記録を消す */
extern int	GetBridgeLayerPos		(PCHARINFO pChar, int x, int y);							/* キャラが (x,y) へ動いた後に橋の上(1)か下(2)か */
extern void	RenewCharBridgeLayer	(PCHARINFO pChar, int x, int y);							/* 動く時に橋の上か下かを覚え直す */
extern int	GetCharBridgeLayer		(PCHARINFO pChar);											/* 橋の上(1)か下(2)か(0=橋とは関係ない) */
extern BOOL	IsBridgeMoveBlock		(PCHARINFO pChar, BYTE byDirection);						/* 橋のマスからその向きへ進めないか */
extern BOOL	CheckEquUserInfo		(WORD, BYTE);												/* 装備職業情報にあるか判定 */
extern BOOL	CheckItemSexDistinction	(PITEMINFO, PCHARINFO);										/* 性別による使えるかチェック */
extern int	CheckCharBlockPC		(DWORD, DWORD);												/* キャラのキャラとのぶつかり判定 */
extern BOOL	CheckBlockEventFront	(PCHARINFO pChar, int x, int y, BYTE byDirection);			/* 1歩前にイベントがあるか判定 */
extern BOOL	IsBlock					(int x, int y, BOOL bHide);									/* ぶつかり判定 */
extern BOOL	CheckCharX				(PCHARINFO pChar, DWORD dwX, DWORD dwXTarget);				/* キャラサイズに合わせた当たり判定(横) */
extern int	GetCharCenterX			(PCHARINFO pChar);											/* キャラの中心位置を取得 */
extern BOOL	CheckTargetPos			(int nXFrom, int nYFrom, int nXTo, int nYTo, int nCount);	/* 指定座標までたどり着けるかチェック */
extern int	GetUseCharInfo			(int nArea, PCHARINFO pMyChar, BOOL bSelf, int nType, BOOL bMerc, ARRAYUSECHARINFO &aDst, int &nLen);	/* 誰に使うか一覧を取得 */
extern void	DeleteUseCharInfo		(PARRAYUSECHARINFO pSrc);									/* 誰に使うか一覧を削除 */
extern int	GetAttackType			(PCHARINFO pChar);											/* 攻撃種別を取得 */
extern void	StartTurnGage			(PCHARINFO pChar, DWORD dwAtackTblID);						/* ターンゲージ開始 */
extern void	CancelTurnGage			(PCHARINFO pChar);											/* ターンゲージをキャンセル */
extern PITEMINFO_WEAPON GetBowWeapon(PCHARINFO pChar);
extern BOOL IsBowAttackTarget(PCHARINFO pChar, PCHARINFO pTarget);
extern void PauseBowTurnGage(PCHARINFO pChar);
extern void UpdateBowTurnGage(PCHARINFO pChar);
extern int FindBowAttackTarget(PCHARINFO pChar, BYTE byRate);
extern int	FindNextAttackTarget	(PCHARINFO pChar);											/* 連続攻撃の次の相手を探す */
extern BOOL	g_bGuard;																			/* Z を押し続けて構えている */
extern DWORD	g_dwGuardGageElapse;																/* 構えた時に溜まっていたゲージの時間(構えている間は止める) */
extern DWORD	GetTurnGageTime			(PCHARINFO pChar);											/* ターンゲージが満タンになるまでの時間(ms) */
extern BOOL	IsTurnGageJust			(PCHARINFO pChar);											/* ゲージ満タン直後(ジャストで押せる時間)か */
extern BOOL	g_bAutoGage;																		/* 目の前の敵で自動で溜め始めたゲージ */
extern DWORD	g_dwAutoGageLastFront;																/* 自動ゲージで最後に目の前に敵がいた時間 */
extern DWORD	g_dwAutoGageSuppress;																/* Z でやめた相手 */
extern DWORD	g_dwTurnGageContinue;																/* 殴って次のゲージを溜め始めた時間 */
extern void	ContinueTurnGage		(PCHARINFO pChar);											/* 連続攻撃：次のターンゲージを溜め始める */
extern int	FindFrontAttackTarget	(PCHARINFO pChar, BOOL bAllowOverlap = FALSE);				/* 攻撃できる敵を探す */
extern void	RecvDataProc			(PBYTE, DWORD);												/* 受信データ処理 */
extern void	RecvDataHoldProc		(void);														/* 保留中の受信データを処理 */
extern void	RecvDataHoldClear		(void);														/* 保留中の受信データを捨てる */
extern void	MapSwapRestore			(void);														/* 印で変わるマスの差し替えを元に戻す */
extern void	MapSwapReset			(void);														/* 印で変わるマスの差し替えの記録を捨てる */
extern void	MapSeasonRenew			(void);														/* 時間帯・季節が変わった後の再計算（実体は SboCliDrawScreen.cpp。入室時・MAPLOOK 受信後に呼ぶ） */
extern void	MapLayerRestore			(void);														/* 印・数値で変わる範囲（レイヤー）の差し替えを元に戻す（先に MapSwapRestore を呼ぶこと） */
extern void	MapLayerReset			(void);														/* レイヤーの差し替えの記録を捨てる */
extern BOOL	MapLayerOnChg			(int nX, int nY, WORD wMap);								/* パーツが書き換わった時（レイヤーで差し替え中のマスなら、元のパーツだけ覚え直して TRUE） */
extern BOOL	MapSwapIsExamine		(int nX, int nY);											/* 目の前で調べると開くマスか */
extern BOOL	MapSwapOnChg			(int nX, int nY, WORD wMap);								/* パーツが書き換わった時（差し替え中なら元のパーツだけ覚え直して TRUE） */

/* Copyright(C)URARA-works 2003-2006 */
