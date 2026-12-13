/* Copyright(C)URARA-works 2003-2006 */
/* ========================================================================= */
/* 登録クラス名：	SBOSVR													 */
/* 概要：			コマンド受信処理の外部参照用定義						 */
/* 作成：			年がら年中春うらら(URARA-works)							 */
/* 作成開始日：		2003/05/02												 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
extern void		MyOutputDebugString			(LPCTSTR lpszFormat, ...);						/* デバッグメッセージ出力 */
extern BOOL		CheckAdminBan				(DWORD);										/* 管理者権限かチェックして、違ってたらＢＡＮ */
extern PCHARINFO AddChar					(PCHARINFO, BOOL bCheck=TRUE);					/* キャラ追加 */
extern void		DeleteChar					(DWORD);										/* キャラ削除 */
extern int		GetCharNo					(DWORD);										/* キャラ番号取得 */
extern int		GetMapNo					(DWORD);										/* マップ番号取得 */
extern int		GetEventDataSize			(BYTE);											/* イベント種別毎のデータサイズを取得 */
extern int		GetSubGameDataSize			(BYTE);											/* サブゲーム種別毎のデータサイズを取得 */
extern int		GetItemDataSize				(BYTE);											/* アイテム種別毎のデータサイズを取得 */
extern int		GetItemCount				(DWORD);										/* アイテム数を取得 */
extern int		GetSubGameID				(PSUBGAMEINFO);									/* サブゲームIDを取得 */
extern int		SearchEvent					(DWORD, DWORD, DWORD);							/* 座標を元にイベント番号検索 */
extern void		AddCharItem					(DWORD, DWORD);									/* アイテム追加（大事な物・依頼の品は大事な物の欄へ） */
extern void		AddCharItemBag				(DWORD, DWORD);									/* 手持ちの空きにアイテム追加（大事な物の振り分けなし。取り引きの組み直し用） */
extern BOOL		IsImportantItem				(WORD);											/* 大事な物の欄に入る品か（大事な物の印・依頼の品） */
extern int		GetImportantCount			(DWORD);										/* 大事な物の数を取得 */
extern BOOL		CanAddCharItem				(DWORD, DWORD);									/* その品を今受け取れるか（大事な物は欄、他は手持ちの空き） */
extern int		CountImportantItem			(PCHARINFO, WORD);								/* 大事な物の欄にある、その品の数 */
extern BOOL		DelImportantItem			(PCHARINFO, WORD);								/* 大事な物の欄から、その品を1個取り除く（取ったら TRUE） */
extern int		MoveImportantItems			(PCHARINFO);									/* 手持ちにある大事な物・依頼の品（装備中以外）を大事な物の欄へ移す（移した数） */
extern void		DelCharItem					(DWORD, BYTE);									/* アイテム捨てる */
extern BOOL		AddLeaveItem				(PCHARINFO, WORD);								/* 預かり所にアイテムを1個入れる */
extern void		SortItemList				(WORD *, BYTE *, int, BYTE, int *);				/* アイテムの並びを種類順・50音順に並べ替える */
extern BOOL		SortMagicList				(BYTE *, BYTE, BYTE, BYTE);						/* 覚えている特技の並びを入れ替え・種類順・50音順に並べ替える */
extern void		ChangeJobMagicKey			(PCHARINFO, BYTE, BYTE);						/* 転職で特技ショートカットを職業ごとに切り替える */
extern BOOL		BotDeclare					(PCHARINFO);									/* BOT宣言を受ける（ゲームに入る前だけ） */
extern BOOL		IsBossNpc					(PCHARINFO);									/* NPC発生で湧いたボスか（発生元の byBossMode と 最大発生数1・周期300以上） */
extern BOOL		IsBotSide					(PCHARINFO);									/* BOT宣言したキャラか、持ち主が BOT の傭兵か */
extern BOOL		BossIgnores					(PCHARINFO, PCHARINFO);							/* ボスが BOT側を狙い対象にしないか（狙い探し・乗り換え・範囲攻撃の対象外） */
extern BOOL		BotCannotHitBoss			(PCHARINFO, PCHARINFO);							/* BOT宣言したキャラからボスへの攻撃は無効か（TRUE=弾く） */
extern void		BotOnlineEnter				(PCHARINFO);									/* ゲームに入った時の人数（BOT は g_dwBotOnline） */
extern void		BotOnlineLeave				(PCHARINFO);									/* ゲームから出た時の人数 */
extern BOOL		RecvCmdIsTrading			(DWORD);										/* そのキャラが取り引き中か */
extern BOOL		RecvCmdTradeClear			(DWORD);										/* そのキャラの取り引きの状態を消す（傭兵が帰る時など。取り引き中だったら TRUE） */
extern BOOL		CheckCharItem				(DWORD, DWORD, BYTE);							/* アイテム持ってるかチェック */
extern void		AddTblNoPC					(int);											/* PC番号テーブルに追加 */
extern void		DeleteTblNoPC				(int);											/* PC番号テーブルから削除 */
extern void		RenewTblNoChar				(void);											/* PC番号テーブルを更新 */
extern void		DeleteChildChar				(PCHARINFO);									/* 自分が親のキャラを削除 */
extern void		SetInitCharData				(PCHARINFO);									/* キャラの初期値を設定 */
extern void		CharNpcIdEnsure				(PCHARINFO);									/* NPC番号がまだ無ければ振る(SboSvrSaveLoadChar.cpp) */
extern void		CharNpcIdRenumberAll		(void);											/* 読み込み後に NPC番号を振り直す */
extern int		CharFindByNpcId				(DWORD);										/* NPC番号からテーブル番号を探す */
extern void		CharTargetCancelPC			(PCHARINFO);									/* キャラのついていく解除 */
extern void		CharTargetCancelPCKeepBack	(PCHARINFO);									/* ターゲットと前の人へのついていくだけ解除（後ろの列は残す） */
extern void		TailMoveChain				(PCHARINFO);									/* ついてきているキャラを順に動かす */
extern void		FloorDamageOnStep			(PCHARINFO);									/* ダメージ床に1歩入った時の処理 */
extern BOOL		IsDamageFloor				(PMAPINFO, int, int);							/* ダメージ床のマスか */
extern BOOL		IsAvoidDamageFloor			(PCHARINFO, PMAPINFO, int, int);				/* 敵・傭兵が自分からは入らないダメージ床か */
extern BOOL		IsNoFloorDamageChar			(PCHARINFO);									/* ダメージ床が効かない敵か */
extern void		CharTargetPC				(PCHARINFO, PCHARINFO, DWORD);					/* キャラのついてく設定 */
extern BOOL		CheckCharX					(PCHARINFO pChar, DWORD dwX, DWORD dwXTarget);	/* キャラサイズに合わせた当たり判定(横) */
extern int		GetCharX					(PCHARINFO, DWORD, DWORD, BOOL);				/* キャラサイズに合わせた距離を求める(横) */
extern int		GetCharDistanceX			(PCHARINFO, PCHARINFO);							/* キャラサイズに合わせた距離を求める(横) */
extern DWORD	GetCharXPos					(PCHARINFO, DWORD, BYTE);						/* キャラサイズに合わせた座標を補正(横) */
extern BOOL		CheckCharBlock				(DWORD, DWORD, DWORD);							/* キャラのぶつかり判定 */
extern BOOL		CheckCharBlock				(PCHARINFO pChar, DWORD, DWORD, DWORD);			/* キャラのぶつかり判定 */
extern BOOL		CheckCharBlockFor			(PCHARINFO pViewer, DWORD, DWORD, DWORD);		/* 同上（pViewer の印で差し替えたパーツで判定。NULL・プレイヤー以外はベースのパーツ） */
extern int		GetCharBridgeLayerSvr		(PCHARINFO pChar, BOOL *pbKnown);				/* 立体交差の橋の上(1)か下(2)か */
extern void		FitCharDirectionBridgeLayer	(PCHARINFO pChar);								/* ログアウト時の向きを橋の上か下かに合わせる */
extern DWORD	CheckCharBlockPC			(DWORD, DWORD, DWORD, DWORD dwSpaceID = 0);		/* キャラのキャラとのぶつかり判定（同じ空間のキャラとだけ） */
extern DWORD	CheckCharBlockNPC			(DWORD, DWORD, DWORD, DWORD dwSpaceID = 0, PCHARINFO pViewer = NULL);		/* キャラのキャラとのぶつかり判定(NPC。同じ空間のキャラとだけ。pViewer に見えない条件付きNPCとはぶつからない) */
extern DWORD	CheckCharBlockNPC2			(DWORD, DWORD, DWORD, DWORD, DWORD dwSpaceID = 0, PCHARINFO pViewer = NULL);	/* キャラのキャラとのぶつかり判定2(NPC。同上) */
extern BOOL		CharPushByChar				(PCHARINFO pChar, PCHARINFO pCharPush);		/* キャラが押せるキャラを1マス押す(プレイヤーの押す動作・サーバー内NPC共通。押せたら TRUE) */
extern BOOL		CheckEventBlock				(DWORD, DWORD, DWORD, BYTE bCheck = 0xFF);		/* 指定座標にイベントがあるか判定 */
extern WORD		GetMercenaryBaseDFMagic		(PCHARINFO);
extern void		RenewATDF					(DWORD);										/* 攻撃力・守備力の更新 */
extern BOOL		CheckMagicUserInfo			(BYTE, BYTE);									/* 魔法利用者情報にあるか判定 */
extern void		SubProcMapMove				(PCHARINFO, DWORD, DWORD, DWORD, BOOL bEndSpectating = FALSE);				/* マップ移動処理 */
extern void		TailReturnForget			(DWORD);										/* 戦闘で列を離れた時に覚えた先頭を消す */
extern void		TailChaseProc				(PCHARINFO);									/* 列に戻る途中のプレイヤーを歩かせる(タイマー処理から) */
extern void		TailChaseMapMove			(PCHARINFO, DWORD, DWORD, DWORD);				/* マップ出口で列へ復帰中の人を連れて行く */
extern BOOL		TailChaseIsActive			(PCHARINFO);									/* 列に戻る途中(追いかけ中)か */
extern void		SubProcMove					(PCHARINFO, DWORD, DWORD);						/* 同マップ内移動処理 */
extern void		DeleteEvent					(DWORD, int);									/* イベント情報を削除 */
extern void		LoginLimitOnConnect			(DWORD);										/* 新しい接続（ログイン失敗数の数え直し） */
extern void		RecvDataProc				(BYTE *, DWORD);								/* 受信データ処理 */
extern int		AddEvent					(DWORD);										/* イベント情報を追加 */
extern void		ProcBreakParty				(PCHARINFO);									/* パーティから抜ける */
extern void		ProcBreakUpParty			(PCHARINFO);									/* パーティを解散する */

/* 戦場ゲーム用の処理 */
extern int		SubWar_GetMemberCount		(PSUBGAME_WARINFO, BYTE);						/* 参加人数を取得 */
extern int		SubWar_CheckJoin			(PSUBGAME_WARINFO, DWORD);						/* 参加しているかチェック */
extern void		SubWar_Remove				(PSUBGAME_WARINFO, DWORD);						/* ゲームから離脱 */
extern void		SubWar_RemoveAndMove		(PSUBGAME_WARINFO, DWORD);						/* ゲームから離脱して受付位置に移動 */
extern void		SubWar_AddMember			(PSUBGAME_WARINFO, BYTE, DWORD);				/* 参加 */
extern void		SubWar_JudgeMsg				(PSUBGAME_WARINFO, LPCSTR);						/* 審判キャラ発言 */
extern void		SubWar_AllChgState			(PSUBGAME_WARINFO, BYTE);						/* 参加者全員の状態変更 */
extern void		SubWar_AllChgStateAndQuit	(PSUBGAME_WARINFO, BYTE, BYTE);					/* 参加者全員の状態変更(条件付き) */
extern void		SubWar_PrePare				(PSUBGAME_WARINFO);								/* 準備処理 */
extern void		SubWar_ChgTurn				(PSUBGAME_WARINFO);								/* ターン変更 */
extern void		SubWar_Quit					(PSUBGAME_WARINFO);								/* 試合終了 */

/* 特技ショートカットと帯の表示設定を本人へ送る（番外編・討伐チャレンジの出入りでも使う） */
extern void		SendMagicKeySetting			(PCHARINFO);

/* Copyright(C)URARA-works 2003-2006 */
