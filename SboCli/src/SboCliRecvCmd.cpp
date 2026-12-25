/* Copyright(C)URARA-works 2003-2006 */
/* ========================================================================= */
/* ファイル名：	SboCliRecvCmd.cpp											 */
/* 内容：		コマンド受信処理											 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2003/04/29													 */
/* ========================================================================= */

#include "stdafx.h"
#include "../../common/DungeonReception.h"
#include "common/BowFlight.h"
#include "common/FallingPuzzle.h"
#include "SboCliPinball.h"
#include "common/Janjan.h"
#include "common/MazeAttack.h"
#include "common/MazeTable.h"
#include <string>
#include <vector>
#include <map>
#include "SboCliRecvCmd.h"
#include "SboCliScene.h"
#include "../Common/Info/InfoJob.h"
#include "../Common/Info/SubGame/InfoSubGameBase.h"
#include "../Common/Command/Command.h"
#include "Proc/ProcSubGame.h"
#include "Glbldata.h"
#include "SboCliAdminWindow.h"
#include "SboCliMakeWindow.h"
#include "SboCliDrawWindow.h"
#include "SboCliSendCmd.h"
#include "SboCliMain.h"
#include "SboCliDrawScreen.h"
#include "SboAdminWindow.h"
#include "AdminWindowOld/AdminDlgNpcRoute.h"
#include "AdminWindowOld/AdminDlgMapSwap.h"
#include "AdminWindowOld/AdminDlgQuestInfo.h"
#include "AdminWindowOld/AdminDlgStoryInfo.h"
#include "AdminWindowOld/AdminDlgTrialRoom.h"
#include "AdminWindowOld/AdminFlagTalk.h"
#include "SboCliDebugWindow.h"
#include "SboCliMsgLogWindow.h"
#include "SboCliBalloonWindow.h"
#include "SboCliAutoMap.h"
extern void PruneItemKeys (PCHARINFO pChar);					/* 手持ちから無くなった装備品・道具をショートカットの枠から外す（SboCliKeyProc.cpp） */
#ifdef __EMSCRIPTEN__
extern void SboWebCloseMapInput(void);
extern void SboWebChatNotify(void);								/* 発言が来たことをシェルに知らせる（タブの題名で新着を知らせる） */
#endif


/* ========================================================================= */
/* 定数定義																	 */
/* ========================================================================= */

typedef void (*RECVDATAPROC)(PBYTE, DWORD);


/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
int		GetCharNo							(DWORD);												/* キャラ番号取得 */
int		GetCharNo2							(DWORD);												/* キャラ番号取得 */
int		GetEventDataSize					(BYTE);													/* イベント種別毎のデータサイズを取得 */
int		GetSubGameDataSize					(BYTE);													/* サブゲーム種別毎のデータサイズを取得 */
int		GetItemDataSize						(BYTE);													/* アイテム種別毎のデータサイズを取得 */
int		GetItemCount						(DWORD);												/* アイテム数を取得 */
int		GetItemCountType					(DWORD, BYTE);											/* 種類指定でアイテム数を取得 */
int		GetItemCountTypeEqu					(DWORD, BYTE, int *);							/* 種類指定でアイテム数を取得(装備不可は除く) */
int		GetItemCountTypeID					(DWORD, BYTE, BYTE);									/* 種類指定でアイテムIDを取得 */
int		GetItemCountTypeIDEqu				(DWORD, BYTE, BYTE);									/* 種類指定でアイテムIDを取得(装備不可は除く) */
int		GetItemCountTypeNo					(DWORD, BYTE, BYTE);									/* 種類指定でアイテム番号を取得 */
int		GetItemCountTypeNoEqu				(DWORD, BYTE, BYTE);									/* 種類指定でアイテム番号を取得(装備不可は除く) */
int		GetCharDistance						(PCHARINFO pCharTarget, DWORD dwMapID, int x, int y, BYTE byDirection);		/* 指定キャラとの距離を求める */
void	RenewATDF							(DWORD);												/* 攻撃力・守備力の更新 */
void	RenewCharPosInfo					(void);													/* キャラ座標情報更新 */
void	RenewUseMagicInfo					(void);													/* 使用できる魔法一覧更新 */
void	RenewMapDark						(PCHARINFO pChar);										/* 暗闇描画情報を更新 */
void	RenewMapDarkWork					(PCHARINFO, int x, int y, int nCount);					/* 暗闇描画情報を更新処理 */
int		GetMapDarkLevel						(PCHARINFO pChar, int x, int y);						/* 灯りの明るさを取得 */
void	RenewMapDarkCorner					(PCHARINFO pChar);										/* 灯りの角の壁を照らす */
void	RenewMapDarkParts					(void);													/* 光るマップパーツで照らす */
void	RenewMapDarkHideArea				(void);													/* 明るく壁で隠す範囲の中を全部見せる */
BOOL	IsMapHideArea						(void);													/* 明るいが壁の向こうは見えない所か */
static BOOL IsHideAreaCross				(int nFromX, int nFromY, int x, int y);		/* 灯りが隠す範囲の境目を越えたか */
static BOOL IsMapHasHideArea				(void);												/* 明るく壁で隠す範囲があるか */
BOOL	IsLightOtherRoom					(int x, int y);										/* 自分と違う部屋(隠す範囲)にある灯りか */
static void RenewMapViewLights			(void);												/* 見える範囲のマップで光源の所も見せる */
static void RenewMapDarkLightFlood		(int mx, int my, int nRange);							/* 灯りの位置から照らす */
static void RenewMySight					(void);												/* 自分から見えるマスを作る */
static void LightBeginSight				(void);												/* ほかの灯りで照らす前の明るさを覚える */
static void LightEndSight				(void);												/* 自分から見えないマスに足した明るさを戻す */
int	GetMapPosLight						(int mx, int my, BYTE *pbyPower, BYTE *pbyFlg);										/* マスの灯りの範囲(パーツ・光源) */

/* 光るマップパーツの灯り(GetMapDarkLevel に pChar=NULL で渡した時に使う) */
static int s_nPartsLightX = 0;			/* 灯りのマップ座標(X) */
static int s_nPartsLightY = 0;			/* 灯りのマップ座標(Y) */
static int s_nPartsLightRange = 0;		/* 灯りの範囲(マス) */

/* 灯りごとに照らせたマス(DrawMapLight で、その灯りが届いたマスだけを明るくする)。
   見えるマス全体だけで決めていると、壁や棚にさえぎられて照らせていないマスにも
   ほかの灯りの丸が描かれ、そこだけ黒い四角になっていた */
#define LIGHTMASK_MAX	48
typedef struct _LIGHTMASK {
	const void	*pKey;						/* キャラの灯り(キャラ情報) */
	int			nX, nY;						/* マップの灯り(パーツ・光源)の位置 */
	BYTE		abyMask[SCRMARTSSIZE];		/* 1=照らせたマス */
} LIGHTMASK, *PLIGHTMASK;
static LIGHTMASK	s_aLightMask[LIGHTMASK_MAX];
static int			s_nLightMaskCount = 0;

/* 自分から見えるマス(1=見える)。壁の向こうの部屋のたいまつ・人の灯りで、
   見えないはずの部屋がぼんやり見えていたので、ほかの灯りはここだけ照らす */
static BYTE			s_abyMySight[SCRMARTSSIZE];
static BOOL			s_bMySight = FALSE;						/* s_abyMySight を使う */
static char			s_acLightSave[SCRMARTSSIZE];			/* ほかの灯りで照らす前の明るさ */

static void SaveLightMask(const void *pKey, int x, int y)
{
	int i;
	PLIGHTMASK pMask;

	if (s_nLightMaskCount >= LIGHTMASK_MAX) {
		return;
	}
	pMask = &s_aLightMask[s_nLightMaskCount ++];
	pMask->pKey = pKey;
	pMask->nX = x;
	pMask->nY = y;
	for (i = 0; i < SCRMARTSSIZE; i ++) {
		pMask->abyMask[i] = g_pMapDarkTmpPos[i] ? 1 : 0;
	}
}

/* 灯りが照らせたマスを取得(キャラの灯りは pKey、マップの灯りは pKey=NULL と位置。無ければ NULL) */
const BYTE *GetLightMask(const void *pKey, int x, int y)
{
	int i;

	for (i = 0; i < s_nLightMaskCount; i ++) {
		if (s_aLightMask[i].pKey != pKey) {
			continue;
		}
		if ((pKey == NULL) && ((s_aLightMask[i].nX != x) || (s_aLightMask[i].nY != y))) {
			continue;
		}
		return s_aLightMask[i].abyMask;
	}
	return NULL;
}
BOOL	CheckEquUserInfo					(WORD, BYTE);											/* 装備職業情報にあるか判定 */
BOOL	CheckItemSexDistinction				(PITEMINFO, PCHARINFO);									/* 性別による使えるかチェック */
BOOL	CheckCharBlock						(DWORD, DWORD);											/* キャラのぶつかり判定 */
BOOL	IsSightWall							(int, int);												/* 灯りを止めるマス？ */
int		CheckCharBlockPC					(DWORD, DWORD);											/* キャラのキャラとのぶつかり判定 */
BOOL	CheckBlockEventFront				(PCHARINFO pChar, int x, int y, BYTE byDirection);		/* 1歩前にイベントがあるか判定 */
BOOL	IsBlock								(int x, int y, BOOL bHide);								/* ぶつかり判定 */
BOOL	CheckCharX							(PCHARINFO pChar, DWORD dwX, DWORD dwXTarget);			/* キャラサイズに合わせた当たり判定(横) */
int		GetCharCenterX						(PCHARINFO pChar);										/* キャラの中心位置を取得 */
BOOL	CheckTargetPos						(int nXFrom, int nYFrom, int nXTo, int nYTo, int nCount);					/* 指定座標までたどり着けるかチェック */
void	CheckTargetPosWork					(int nXFrom, int nYFrom, int nXTo, int nYTo, int nCount, BOOL *pbCheck);	/* 指定座標までたどり着けるかチェック処理 */
int		GetUseCharInfo						(int nArea, PCHARINFO pMyChar, BOOL bSelf, int nType, BOOL bMerc, ARRAYUSECHARINFO &aDst, int &nLen);	/* 誰に使うか一覧を取得 */
int		GetAttackType						(PCHARINFO pChar);										/* 攻撃種別を取得 */
void	StartTurnGage						(PCHARINFO pChar, DWORD dwAtackTblID);										/* ターンゲージ開始 */
void	CancelTurnGage						(PCHARINFO pChar);										/* ターンゲージをキャンセル */
int		FindNextAttackTarget				(PCHARINFO pChar);										/* 連続攻撃の次の相手を探す */
void	ContinueTurnGage					(PCHARINFO pChar);										/* 連続攻撃：次のターンゲージを溜め始める */
int		FindFrontAttackTarget				(PCHARINFO pChar, BOOL bAllowOverlap);					/* 攻撃できる敵を探す */
void	RecvDataProc						(PBYTE, DWORD);			/* 受信データ処理 */
void	RecvDataProcCONNECT					(PBYTE, DWORD);			/* 受信データ処理(接続応答) */
void	RecvDataProcLOGINRES				(PBYTE, DWORD);			/* 受信データ処理(ログイン応答) */
void	RecvDataProcWEBACCOUNT				(PBYTE, DWORD);			/* 受信データ処理(ブラウザ版のアカウント関係) */
void	RecvDataProcMAGICKEY				(PBYTE, DWORD);			/* 受信データ処理(特技ショートカット) */
void	RecvDataProcADMINUNDO				(PBYTE, DWORD);			/* 受信データ処理(管理者画面の「元に戻す」) */
void	RecvDataProcADMINSPACE				(PBYTE, DWORD);			/* 受信データ処理(管理者の空間の切り替え) */
void	RecvDataProcADMINQUEST				(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウのギルドの依頼の編集) */
void	RecvDataProcADMINFLAGNAME			(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウのフラグの名前表の編集) */
void	RecvDataProcADMINTALK				(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウの会話データの編集) */
void	RecvDataProcADMINSTORY				(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウの思い出の本の編集) */
void	RecvDataProcADMINFLAGGROUP			(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウのフラグのグループの編集) */
void	RecvDataProcADMINTRIALROOM			(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウのお試し個室の編集) */
void	RecvDataProcADMINCHARFLAG			(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウのキャラのフラグ) */
void	RecvDataProcTALKMSG					(PBYTE, DWORD);			/* 受信データ処理(会話データで選ばれた台詞) */
void	RecvDataProcMAPSWAP					(PBYTE, DWORD);			/* 受信データ処理(印で変わるマスの差し替え一覧) */
void	RecvDataProcMAPLAYER				(PBYTE, DWORD);			/* 受信データ処理(印・数値で変わる範囲＝レイヤーの一覧) */
void	RecvDataProcHASTE					(PBYTE, DWORD);			/* 受信データ処理(加速の状態) */
void	RecvDataProcDGDEFSTATUS				(PBYTE, DWORD);			/* 受信データ処理(拠点防衛の状態) */
void	RecvDataProcDGSTATUS				(PBYTE, DWORD);			/* 受信データ処理(番外編ダンジョンの状況パネル) */
void	RecvDataProcPUZZLESE				(PBYTE, DWORD);			/* 受信データ処理(落ち物パズルの効果音) */
void	RecvDataProcPUZZLESTATE				(PBYTE, DWORD);			/* 受信データ処理(落ち物パズルの盤面・落ち物・得点) */
void	RecvDataProcPINBALLSE				(PBYTE, DWORD);			/* 受信データ処理(ピンボールの効果音。SboCliPinball.cpp) */
void	RecvDataProcSCENE					(PBYTE, DWORD);			/* 受信データ処理(寸劇。SboCliScene.cpp) */
void	RecvDataProcTALKCLOSE				(PBYTE, DWORD);			/* 受信データ処理(台詞の途中の「ここで反映」への返事) */
void	RecvDataProcPINBALLSTATE			(PBYTE, DWORD);			/* 受信データ処理(ピンボールのボール・フリッパー・得点。SboCliPinball.cpp) */
void	RecvDataProcJANSTATE				(PBYTE, DWORD);			/* 受信データ処理(SBOじゃんの卓の状態) */
void	RecvDataProcMAZESTATE				(PBYTE, DWORD);			/* 受信データ処理(迷路対戦の盤面・コマ・壁。今は空のスタブ。クライアント担当が実装する) */
void	RecvDataProcLANDSTATE				(PBYTE, DWORD);			/* 受信データ処理(土地取りすごろくの盤の状態) */
void	RecvDataProcCHARBUFF				(PBYTE, DWORD);			/* 受信データ処理(攻撃力・守備力アップの残り) */
void	RecvDataProcMAKERINFO				(PBYTE, DWORD);			/* 受信データ処理(作り手情報) */
void	RecvDataProcRECIPEINFO				(PBYTE, DWORD);			/* 受信データ処理(レシピ情報) */
void	RecvDataProcRECIPEMAKE				(PBYTE, DWORD);			/* 受信データ処理(作ってもらった結果) */
void	RecvDataProcAFFIXINFO				(PBYTE, DWORD);			/* 受信データ処理(付与表の1行) */
void	RecvDataProcITEMDERIVE				(PBYTE, DWORD);			/* 受信データ処理(派生アイテム表の行) */
void	RecvDataProcAPPRAISE				(PBYTE, DWORD);			/* 受信データ処理(鑑定の結果) */
void	RecvDataProcNPCROUTE				(PBYTE, DWORD);			/* 受信データ処理(NPCの巡回ルート) */
void	RecvDataProcDUNGEONSEL				(PBYTE, DWORD);			/* 受信データ処理(番外編ダンジョンの入る姿の一覧) */
void	RecvDataProcTOWNWARP				(PBYTE, DWORD);			/* 受信データ処理(町転送の行き先一覧) */
void	RecvDataProcQUEST					(PBYTE, DWORD);			/* 受信データ処理(ギルドの仕事依頼：一覧・結果) */
void	RecvDataProcQUESTSTATE				(PBYTE, DWORD);			/* 受信データ処理(依頼の進み具合) */
void	RecvDataProcMARKETLIST				(PBYTE, DWORD);			/* 受信データ処理(取引所の一覧) */
void	RecvDataProcMARKETPUT				(PBYTE, DWORD);			/* 受信データ処理(取引所に出品した結果) */
void	RecvDataProcMARKETBUY				(PBYTE, DWORD);			/* 受信データ処理(取引所で買った結果) */
void	RecvDataProcMARKETTAKEBACK			(PBYTE, DWORD);			/* 受信データ処理(取引所の出品を引き取った結果) */
void	RecvDataProcMARKETGOLDGET			(PBYTE, DWORD);			/* 受信データ処理(取引所の売上を受け取った結果) */
void	RecvDataProcRECYCLELIST				(PBYTE, DWORD);			/* 受信データ処理(リサイクルボックスの中身) */
void	RecvDataProcRECYCLEPUT				(PBYTE, DWORD);			/* 受信データ処理(リサイクルボックスに入れた結果) */
void	RecvDataProcRECYCLETAKE				(PBYTE, DWORD);			/* 受信データ処理(リサイクルボックスからもらった結果) */
void	RecvDataProcADMINCHEST				(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウのキャラの開けた宝箱の記録) */
void	RecvDataProcADMINSWAP				(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウの「印で変わるマス・宝箱」) */
/* ブラウザ版のアカウント関係（web/client_impl/SboCliWebAccount_web.cpp） */
void	WebAccSaveToken						(LPCSTR);				/* 端末トークンをページへ渡す */
void	WebAccOnTokenNG						(void);					/* 端末トークンが無効だった */
void	WebAccOpenSheet						(void);					/* サッカーの指示書の登録ページ（ゲーム内のポップアップ）を開く */
void	RecvDataProcCHGSTATE				(PBYTE, DWORD);			/* 受信データ処理(状態遷移) */
void	RecvDataProcMAPINFO					(PBYTE, DWORD);			/* 受信データ処理(マップ情報通知) */
void	RecvDataProcMAPPARTSINFO			(PBYTE, DWORD);			/* 受信データ処理(マップパーツ情報通知) */
void	RecvDataProcCHARINFO				(PBYTE, DWORD);			/* 受信データ処理(キャラ情報通知) */
void	RecvDataProcCHARINFO2				(PBYTE, DWORD);			/* 受信データ処理(キャラ情報通知2) */
void	RecvDataProcCHGDIRECTION			(PBYTE, DWORD);			/* 受信データ処理(向き変更通知) */
void	RecvDataProcCHARPOS					(PBYTE, DWORD);			/* 受信データ処理(座標通知) */
void	RecvDataProcSPEECH					(PBYTE, DWORD);			/* 受信データ処理(発言通知) */
void	RecvDataProcONLINE					(PBYTE, DWORD);			/* 受信データ処理(オンライン数通知) */
void	RecvDataProcMAPPARTS				(PBYTE, DWORD);			/* 受信データ処理(マップパーツ更新) */
void	RecvDataProcCHGMAP					(PBYTE, DWORD);			/* 受信データ処理(マップ更新) */
void	RecvDataProcADDDELMAP				(PBYTE, DWORD);			/* 受信データ処理(マップ幅増減) */
void	RecvDataProcCHGEVENT				(PBYTE, DWORD);			/* 受信データ処理(イベント情報更新) */
void	RecvDataProcCOUNTEVENT				(PBYTE, DWORD);			/* 受信データ処理(イベント数通知) */
void	RecvDataProcEVENTPOS				(PBYTE, DWORD);			/* 受信データ処理(イベント座標通知) */
void	RecvDataProcHARTBEAT				(PBYTE, DWORD);			/* 受信データ処理(生存確認応答) */
void	RecvDataProcCHGBGM					(PBYTE, DWORD);			/* 受信データ処理(BGM変更) */
void	RecvDataProcMSG						(PBYTE, DWORD);			/* 受信データ処理(メッセージ変更) */
void	RecvDataProcVIEWMSG					(PBYTE, DWORD);			/* 受信データ処理(メッセージ表示) */
void	RecvDataProcPLAYSOUND				(PBYTE, DWORD);			/* 受信データ処理(効果音再生) */
void	RecvDataProcMAPMSG					(PBYTE, DWORD);			/* 受信データ処理(メッセージ通知) */
void	RecvDataProcMAPMSGREQ				(PBYTE, DWORD);			/* 受信データ処理(メッセージ通知) */
void	RecvDataProcSYSMSG					(PBYTE, DWORD);			/* 受信データ処理(システムメッセージ) */
void	RecvDataProcEFECTCHG				(PBYTE, DWORD);			/* 受信データ処理(エフェクト変更) */
void	RecvDataProcMAIN_CHAR				(PBYTE, DWORD);			/* 受信データ処理(キャラ系コマンド) */
void	RecvDataProcCOMEFC					(PBYTE, DWORD);			/* 受信データ処理(吹き出し通知) */
void	RecvDataProcERR						(PBYTE, DWORD);			/* 受信データ処理(エラー通知) */
void	RecvDataProcGETACC					(PBYTE, DWORD);			/* 受信データ処理(アカウント・パスワード取得) */
void	RecvDataProcGETACCINFO				(PBYTE, DWORD);			/* 受信データ処理(アカウント情報要求) */
void	RecvDataProcCEFINFO					(PBYTE, DWORD);			/* 受信データ処理(吹き出し情報) */
void	RecvDataProcCHGCEF					(PBYTE, DWORD);			/* 受信データ処理(吹き出し情報更新) */
void	RecvDataProcFADEINOUT				(PBYTE, DWORD);			/* 受信データ処理(フェードイン・アウト) */
void	RecvDataProcCHGITEM					(PBYTE, DWORD);			/* 受信データ処理(アイテム情報更新) */
void	RecvDataProcITEMINFO				(PBYTE, DWORD);			/* 受信データ処理(アイテム情報) */
void	RecvDataProcCHARITEM				(PBYTE, DWORD);			/* 受信データ処理(所持アイテム情報) */
void	RecvDataProcSVRINFO					(PBYTE, DWORD);			/* 受信データ処理(サーバー情報) */
void	RecvDataProcMAPCHARINFO				(PBYTE, DWORD);			/* 受信データ処理(マップ内キャラ数通知) */
void	RecvDataProcNAMECOLOR				(PBYTE, DWORD);			/* 受信データ処理(名前の色設定) */
void	RecvDataProcSHOP					(PBYTE, DWORD);			/* 受信データ処理(店情報) */
void	RecvDataProcEFC						(PBYTE, DWORD);			/* 受信データ処理(エフェクト情報更新) */
void	RecvDataProcEFCINFO					(PBYTE, DWORD);			/* 受信データ処理(エフェクト情報通知) */
void	RecvDataProcCHARSTATUS				(PBYTE, DWORD);			/* 受信データ処理(キャラステータス通知) */
void	RecvDataProcTARGETCHAR				(PBYTE, DWORD);			/* 受信データ処理(ターゲット要求) */
void	RecvDataProcCHARSTATUSHP			(PBYTE, DWORD);			/* 受信データ処理(キャラステータス(HPのみ)通知) */
void	RecvDataProcCHARSTATUSGOLD			(PBYTE, DWORD);			/* 受信データ処理(キャラステータス(GOLDのみ)通知) */
void	RecvDataProcTARGETCHARPC			(PBYTE, DWORD);			/* 受信データ処理(ついていく通知) */
void	RecvDataProcADDCHAREFC				(PBYTE, DWORD);			/* 受信データ処理(文字エフェクト追加) */
void	RecvDataProcCHGMAPCOLOR				(PBYTE, DWORD);			/* 受信データ処理(マップ色変換) */
void	RecvDataProcMAPLOOK					(PBYTE, DWORD);			/* 受信データ処理(マップの時間帯・季節) */
void	RecvDataProcSTTMPLATE				(PBYTE, DWORD);			/* 受信データ処理(ステータステンプレート情報) */
void	RecvDataProcLEAVEITEM				(PBYTE, DWORD);			/* 受信データ処理(預けた結果) */
static void ShopRedrawItemInfo			(void);					/* お店の買う一覧のアイテム情報を描き直す */
static BOOL ShopIsWindowOpen			(void);					/* お店の画面の窓が出ているか */
void	RecvDataProcLEAVEITEMGET			(PBYTE, DWORD);			/* 受信データ処理(預けてるアイテム一覧) */
void	RecvDataProcCOUNTSUBGAME			(PBYTE, DWORD);			/* 受信データ処理(サブゲーム数通知) */
void	RecvDataProcSUBGAMEINFO				(PBYTE, DWORD);			/* 受信データ処理(サブゲーム情報更新) */
void	RecvDataProcSUBGAMEINFOALL			(PBYTE, DWORD);			/* 受信データ処理(全サブゲーム情報通知) */
void	RecvDataProcSUBSTATUS				(PBYTE, DWORD);			/* 受信データ処理(サブステータス情報) */
void	RecvDataProcTRADE					(PBYTE, DWORD);			/* 受信データ処理(取り引きコマンド) */
void	RecvDataProcTRADEINFO				(PBYTE, DWORD);			/* 受信データ処理(取り引き情報) */
void	RecvDataProcSYSMSG2					(PBYTE, DWORD);			/* 受信データ処理(ID指定システムメッセージ) */
void	RecvDataProcLEAVEGOLDGET			(PBYTE, DWORD);			/* 受信データ処理(預けてる金額) */
void	RecvDataProcLEAVEINFO				(PBYTE, DWORD);			/* 受信データ処理(預かり所情報) */
void	RecvDataProcACCSEARCH				(PBYTE, DWORD);			/* 受信データ処理(アカウント検索) */
void	RecvDataProcADMINWINDOW				(PBYTE, DWORD);			/* 受信データ処理(管理者ウィンドウ表示) */
void	RecvDataProcPARTY					(PBYTE, DWORD);			/* 受信データ処理(仲間コマンド) */
void	RecvDataProcCHARSTATUSHPMANA		(PBYTE, DWORD);			/* 受信データ処理(キャラステータス(HPとMANA)通知) */
void	RecvDataProcJOBINFO					(PBYTE, DWORD);			/* 受信データ処理(職業情報) */
void	RecvDataProcMAGICINFO				(PBYTE, DWORD);			/* 受信データ処理(魔法情報) */
void	RecvDataProcMAGICUSERINFO			(PBYTE, DWORD);			/* 受信データ処理(魔法利用者情報) */
void	RecvDataProcEQUUSERINFO				(PBYTE, DWORD);			/* 受信データ処理(装備職業情報) */
void	RecvDataProcSUBGAME					(PBYTE, DWORD);			/* 受信データ処理(サブゲーム用コマンド) */
void	RecvDataProcSubGameBOMB_TIME		(PBYTE, DWORD);			/* 受信データ処理(残り時間) */
void	RecvDataProcSubGameBOMB_INFO		(PBYTE, DWORD);			/* 受信データ処理(設定) */
void	RecvDataProcSubGameBOMB_STOP		(PBYTE, DWORD);			/* 受信データ処理(試合中止) */
void	RecvDataProcSubGameBOMB_SETBOMB		(PBYTE, DWORD);			/* 受信データ処理(爆弾設置) */
void	RecvDataProcSubGameWAR_CHGSTATE		(PBYTE, DWORD);			/* 受信データ処理(戦場ゲーム：状態遷移) */
void	RecvDataProcSubGameWAR_SELECTTURN	(PBYTE, DWORD);			/* 受信データ処理(戦場ゲーム：順番選択) */
void	RecvDataProcSubGameWAR_MAGIC_TARGET	(PBYTE, DWORD);			/* 受信データ処理(戦場ゲーム：魔法対象者一覧) */
void	RecvDataProcSubGameSUGOROKU_CHGSTATE(PBYTE, DWORD);			/* 受信データ処理(すごろく：状態遷移) */
void	RecvDataProcMAIN_CHAR_STATEINFO		(PBYTE, DWORD);			/* 受信データ処理(キャラ系:状態通知) */
void	RecvDataProcMAIN_CHAR_TAIL			(PBYTE, DWORD);			/* 受信データ処理(キャラ系:ついていく要求) */

extern int	GetWindowID	(DWORD);									/* ウィンドウ番号を取得 */
extern void	DeleteChar	(int);										/* キャラ削除 */
extern int	GetCharID	(DWORD);									/* キャラ番号を取得 */

/* ========================================================================= */
/* グローバル変数定義														 */
/* ========================================================================= */
/* 関数ジャンプテーブル */
const RECVDATAPROC RecvDataProcTbl[] = {
	NULL,
	RecvDataProcCONNECT,				/* CMD_CONNECT */
	NULL,								/* CMD_LOGINREQ */
	RecvDataProcLOGINRES,				/* CMD_LOGINRES */
	RecvDataProcCHGSTATE,				/* CMD_CHGSTATE */
	RecvDataProcCHARINFO2,				/* CMD_CHARINFO2 */
	RecvDataProcMAPINFO,				/* CMD_MAPINFO */
	RecvDataProcMAPPARTSINFO,			/* CMD_MAPPARTSINFO */
	RecvDataProcCHGDIRECTION,			/* CMD_CHGDIRECTION */
	RecvDataProcCHARPOS,				/* CMD_CHARPOS */
	NULL,								/* CMD_CHARINFOREQ */
	RecvDataProcSPEECH,					/* CMD_SPEECH */
	RecvDataProcONLINE,					/* CMD_ONLINE */
	RecvDataProcHARTBEAT,				/* CMD_HARTBEAT */
	RecvDataProcCOUNTEVENT,				/* CMD_COUNTEVENT */
	RecvDataProcEVENTPOS,				/* CMD_EVENTPOS */
	NULL,								/* CMD_CHECKEVENT */
	RecvDataProcCHGBGM,					/* CMD_CHGBGM */
	RecvDataProcVIEWMSG,				/* CMD_VIEWMSG */
	RecvDataProcPLAYSOUND,				/* CMD_PLAYSOUND */
	RecvDataProcMAPMSG,					/* CMD_MAPMSG */
	NULL,								/* CMD_OPENDOOR */
	NULL,								/* CMD_CHGCHARGRP */
	NULL,								/* CMD_CHGNAMESEX */
	RecvDataProcSYSMSG,					/* CMD_SYSMSG */
	NULL,								/* CMD_GMCALL */
	NULL,								/* CMD_CHARPUSH */
	RecvDataProcCOMEFC,					/* CMD_COMEFC */
	RecvDataProcERR,					/* CMD_ERR */
	NULL,								/* CMD_ADDSCORE */
	NULL,								/* CMD_TALKRAND */
	NULL,								/* CMD_STOPRAND */
	RecvDataProcCEFINFO,				/* CMD_CEFINFO */
	RecvDataProcFADEINOUT,				/* CMD_FADEINOUT */
	RecvDataProcITEMINFO,				/* CMD_ITEMINFO */
	NULL,								/* CMD_GETITEM */
	RecvDataProcCHARITEM,				/* CMD_CHARITEM */
	NULL,								/* CMD_DROPITEM */
	NULL,								/* CMD_USEITEM */
	RecvDataProcMAPCHARINFO,			/* CMD_MAPCHARINFO */
	RecvDataProcNAMECOLOR,				/* CMD_NAMECOLOR */
	RecvDataProcSHOP,					/* CMD_SHOP */
	RecvDataProcEFC,					/* CMD_EFC */
	RecvDataProcEFCINFO,				/* CMD_EFCINFO */
	NULL,								/* CMD_EFCREQ */
	RecvDataProcTARGETCHAR,				/* CMD_TARGETCHAR */
	RecvDataProcCHARSTATUSHP,			/* CMD_CHARSTATUSHP */
	RecvDataProcCHARSTATUSGOLD,			/* CMD_CHARSTATUSGOLD */
	RecvDataProcTARGETCHARPC,			/* CMD_TARGETCHARPC */
	RecvDataProcADDCHAREFC,				/* CMD_ADDCHAREFC */
	NULL,								/* CMD_CHGEQU */
	RecvDataProcCHGMAPCOLOR,			/* CMD_CHGMAPCOLOR */
	RecvDataProcLEAVEITEM,				/* CMD_LEAVEITEM */
	RecvDataProcLEAVEITEMGET,			/* CMD_LEAVEITEMGET */
	RecvDataProcCOUNTSUBGAME,			/* CMD_COUNTSUBGAME */
	RecvDataProcSUBSTATUS,				/* CMD_SUBSTATUS */
	RecvDataProcSUBGAME,				/* CMD_SUBGAME */
	RecvDataProcTRADE,					/* CMD_TRADE */
	RecvDataProcTRADEINFO,				/* CMD_TRADEINFO */
	NULL,								/* CMD_TRADEPROC */
	RecvDataProcSYSMSG2,				/* CMD_SYSMSG2 */
	NULL,								/* CMD_LEAVEGOLD */
	RecvDataProcLEAVEGOLDGET,			/* CMD_LEAVEGOLDGET */
	NULL,								/* CMD_SETSTARTPOS */
	NULL,								/* CMD_CHGPASSWORD */
	NULL,								/* CMD_CHGCHARGRPBACK */
	NULL,								/* CMD_MSGCMD */
	RecvDataProcPARTY,					/* CMD_PARTY */
	RecvDataProcCHARSTATUSHPMANA,		/* CMD_CHARSTATUSHPMANA */
	NULL,								/* CMD_JOBCHG */
	NULL,								/* CMD_USEMAGIC */
	NULL,								/* CMD_TARGETCHG */
	NULL,								/* CMD_SHOPBUY */
	NULL,								/* CMD_DIFENCE */
	NULL,								/* CMD_THROWSNOW */
	RecvDataProcEFECTCHG,				/* CMD_EFECTCHG */
	NULL,								/* CMD_RESURRECTION */
	NULL,								/* CMD_REQ_ATTACK */
	RecvDataProcMAIN_CHAR,				/* CMD_MAIN_CHAR */
/* 以下、管理者用コマンド CMD_MAPPARTSADD より上には置かない事。判別に使ってるので。 */
	NULL,								/* CMD_MAPPARTSADD */
	RecvDataProcCHARSTATUS,				/* CMD_CHARSTATUS */
	RecvDataProcMAPPARTS,				/* CMD_MAPPARTS */
	NULL,								/* CMD_MAPPARTSRELOAD */
	NULL,								/* CMD_MAPPARTSADDANIME */
	NULL,								/* CMD_ADDMAP */
	RecvDataProcMAPMSGREQ,				/* CMD_MAPMSGREQ */
	NULL,								/* CMD_CHGMSG */
	RecvDataProcCHARINFO,				/* CMD_CHARINFO */
	RecvDataProcCHGMAP,					/* CMD_CHGMAP */
	RecvDataProcADDDELMAP,				/* CMD_ADDDELMAP */
	NULL,								/* CMD_SAVEMAP */
	NULL,								/* CMD_CHGMAPINFO */
	NULL,								/* CMD_EVENTADD */
	NULL,								/* CMD_EVENTGET */
	RecvDataProcCHGEVENT,				/* CMD_CHGEVENT */
	NULL,								/* CMD_ADDCHAR */
	NULL,								/* CMD_BANCHAR */
	NULL,								/* CMD_ADDMSG */
	RecvDataProcMSG,					/* CMD_MSG */
	NULL,								/* CMD_MAPMOVE */
	NULL,								/* CMD_DELCHAR */
	NULL,								/* CMD_ACCADD */
	RecvDataProcGETACC,					/* CMD_GETACC */
	NULL,								/* CMD_CHGACC */
	RecvDataProcGETACCINFO,				/* CMD_GETACCINFO */
	NULL,								/* CMD_CHGACCSTATE */
	NULL,								/* CMD_CLIVERSION */
	RecvDataProcCHGCEF,					/* CMD_CHGCEF */
	NULL,								/* CMD_CHGADMINON */
	NULL,								/* CMD_ADDITEM */
	RecvDataProcCHGITEM,				/* CMD_CHGITEM */
	NULL,								/* CMD_REQCHARITEM */
	NULL,								/* CMD_PLAYSOUNDALL */
	RecvDataProcSVRINFO,				/* CMD_SVRINFO */
	NULL,								/* CMD_ADDSHOP */
	NULL,								/* CMD_CHGSHOP */
	NULL,								/* CMD_ADDEFC */
	NULL,								/* CMD_CHGEFC */
	NULL,								/* CMD_REQCHARSTATUS */
	RecvDataProcSTTMPLATE,				/* CMD_STTMPLATE */
	NULL,								/* CMD_SUBGAMEGET */
	NULL,								/* CMD_SUBGAMEADD */
	RecvDataProcSUBGAMEINFO,			/* CMD_SUBGAMEINFO */
	RecvDataProcSUBGAMEINFOALL,			/* CMD_SUBGAMEINFOALL */
	NULL,								/* CMD_LEAVEINFOGET */
	RecvDataProcLEAVEINFO,				/* CMD_LEAVEINFO */
	RecvDataProcACCSEARCH,				/* CMD_ACCSEARCH */
	RecvDataProcADMINWINDOW,			/* CMD_ADMINWINDOW */
	RecvDataProcJOBINFO,				/* CMD_JOBINFO */
	NULL,								/* CMD_JOBINFOREQ */
	RecvDataProcMAGICINFO,				/* CMD_MAGICINFO */
	NULL,								/* CMD_MAGICINFOREQ */
	RecvDataProcMAGICUSERINFO,			/* CMD_MAGICUSERINFO */
	NULL,								/* CMD_MAGICUSERINFOREQ */
	RecvDataProcEQUUSERINFO,			/* CMD_EQUUSERINFO */
	NULL,								/* CMD_EQUUSERINFOREQ */
	RecvDataProcWEBACCOUNT,				/* CMD_WEBACCOUNT */
	RecvDataProcADMINUNDO,				/* CMD_ADMINUNDO */
	NULL,								/* CMD_REQ_GUARD */
	RecvDataProcHASTE,					/* CMD_HASTE */
	RecvDataProcMAKERINFO,				/* CMD_MAKERINFO */
	RecvDataProcRECIPEINFO,				/* CMD_RECIPEINFO */
	RecvDataProcRECIPEMAKE,				/* CMD_RECIPEMAKE */
	NULL,								/* CMD_BATTLEMODE */
	RecvDataProcNPCROUTE,				/* CMD_NPCROUTE */
	RecvDataProcTOWNWARP,				/* CMD_TOWNWARP */
	RecvDataProcQUEST,					/* CMD_QUEST */
	RecvDataProcQUESTSTATE,				/* CMD_QUESTSTATE */
	NULL,								/* CMD_SORTITEM(クライアント→サーバーのみ) */
	NULL,								/* CMD_LEAVEITEMDISPOSE(クライアント→サーバーのみ) */
	RecvDataProcCHARBUFF,				/* CMD_CHARBUFF */
	RecvDataProcADMINSPACE,				/* CMD_ADMINSPACE */
	RecvDataProcADMINQUEST,				/* CMD_ADMINQUEST */
	NULL,								/* CMD_ADMINRESURRECT(クライアント→サーバーのみ) */
	RecvDataProcMAGICKEY,				/* CMD_MAGICKEY */
	RecvDataProcTALKMSG,				/* CMD_TALKMSG */
	RecvDataProcADMINFLAGNAME,			/* CMD_ADMINFLAGNAME */
	RecvDataProcADMINTALK,				/* CMD_ADMINTALK */
	RecvDataProcADMINCHARFLAG,			/* CMD_ADMINCHARFLAG */
	RecvDataProcMARKETLIST,				/* CMD_MARKETLIST */
	RecvDataProcMARKETPUT,				/* CMD_MARKETPUT */
	RecvDataProcMARKETBUY,				/* CMD_MARKETBUY */
	RecvDataProcMARKETTAKEBACK,			/* CMD_MARKETTAKEBACK */
	RecvDataProcMARKETGOLDGET,			/* CMD_MARKETGOLDGET */
	RecvDataProcADMINSTORY,				/* CMD_ADMINSTORY */
	NULL,								/* CMD_TALKANSWER(クライアント→サーバーのみ) */
	NULL,								/* CMD_ADMINVIEWALL(クライアント→サーバーのみ) */
	RecvDataProcADMINFLAGGROUP,			/* CMD_ADMINFLAGGROUP */
	RecvDataProcMAPSWAP,				/* CMD_MAPSWAP */
	RecvDataProcRECYCLELIST,			/* CMD_RECYCLELIST */
	RecvDataProcRECYCLEPUT,				/* CMD_RECYCLEPUT */
	RecvDataProcRECYCLETAKE,			/* CMD_RECYCLETAKE */
	NULL,								/* CMD_RECYCLECLOSE(クライアント→サーバーのみ) */
	RecvDataProcADMINCHEST,				/* CMD_ADMINCHEST */
	RecvDataProcADMINSWAP,				/* CMD_ADMINSWAP */
	RecvDataProcAFFIXINFO,				/* CMD_AFFIXINFO */
	RecvDataProcITEMDERIVE,				/* CMD_ITEMDERIVE */
	RecvDataProcAPPRAISE,				/* CMD_APPRAISE */
	RecvDataProcDUNGEONMAP,				/* CMD_DUNGEONMAP */
	RecvDataProcDUNGEONSEL,				/* CMD_DUNGEONSEL */
	RecvDataProcDGDEFSTATUS,			/* CMD_DGDEFSTATUS */
	RecvDataProcDGDEFMAP,				/* CMD_DGDEFMAP */
	RecvDataProcDGSTATUS,				/* CMD_DGSTATUS */
	NULL,								/* CMD_PUZZLEKEY(クライアント→サーバーのみ) */
	RecvDataProcPUZZLESTATE,			/* CMD_PUZZLESTATE */
	RecvDataProcPUZZLESE,				/* CMD_PUZZLESE */
	NULL,								/* CMD_PINBALLKEY(クライアント→サーバーのみ) */
	RecvDataProcPINBALLSTATE,			/* CMD_PINBALLSTATE */
	NULL,								/* CMD_MAZEKEY(クライアント→サーバーのみ) */
	RecvDataProcMAZESTATE,				/* CMD_MAZESTATE */
	RecvDataProcJANSTATE,				/* CMD_JANSTATE */
	NULL,								/* CMD_JANKEY(クライアント→サーバーのみ) */
	RecvDataProcADMINTRIALROOM,			/* CMD_ADMINTRIALROOM */
	RecvDataProcLANDSTATE,				/* CMD_LANDSTATE */
	NULL,								/* CMD_BOTDECLARE(クライアント→サーバーのみ) */
	RecvDataProcMAPLOOK,				/* CMD_MAPLOOK */
	RecvDataProcMAPLAYER,				/* CMD_MAPLAYER */
	RecvDataProcPINBALLSE,				/* CMD_PINBALLSE */
	RecvDataProcSCENE,					/* CMD_SCENE */
	RecvDataProcTALKCLOSE,				/* CMD_TALKCLOSE（サーバー→クライアントは、台詞の途中の「ここで反映」への返事。クライアント→サーバーは窓を閉じた知らせ・「ここで反映」） */
	NULL
};
/* 番号とテーブルの並びがずれていないか */
static_assert (sizeof (RecvDataProcTbl) / sizeof (RecvDataProcTbl[0]) == CMD_MAX + 1, "RecvDataProcTbl");

/* 関数ジャンプテーブル(爆弾ゲーム) */
const RECVDATAPROC RecvDataProcSubGameTblBomb[] = {
	NULL,
	RecvDataProcSubGameBOMB_SETBOMB,	/* CMDSUBBOMB_SETBOMB */
	RecvDataProcSubGameBOMB_TIME,		/* CMDSUBBOMB_TIME */
	RecvDataProcSubGameBOMB_INFO,		/* CMDSUBBOMB_INFO */
	NULL,								/* CMDSUBBOMB_START */
	RecvDataProcSubGameBOMB_STOP,		/* CMDSUBBOMB_STOP */
	NULL,								/* CNDSUBBOMB_GETITEM */
	NULL,								/* CNDSUBBOMB_REMOCON */
	NULL
};

/* 関数ジャンプテーブル(迷路) */
const RECVDATAPROC RecvDataProcSubGameTblMaze[] = {
	NULL,
	NULL,								/* CMDSUBBOMB_MAZERENEW */
	NULL,								/* CMDSUBBOMB_DUNGEONRENEW */
};

/* 関数ジャンプテーブル(戦場ゲーム) */
const RECVDATAPROC RecvDataProcSubGameTblWar[] = {
	NULL,
	RecvDataProcSubGameWAR_CHGSTATE,		/* CMDSUBWAR_CHGSTATE */
	NULL,									/* CMDSUBWAR_SELECTTEAM */
	NULL,									/* CMDSUBWAR_QUIT */
	NULL,									/* CMDSUBWAR_SELECTRULE */
	NULL,									/* CMDSUBWAR_SELECTJOB */
	RecvDataProcSubGameWAR_SELECTTURN,		/* CMDSUBWAR_SELECTTURN */
	NULL,									/* CMDSUBWAR_WAIT */
	NULL,									/* CMDSUBWAR_ATACK */
	NULL,									/* CMDSUBWAR_DIFENCE */
	NULL,									/* CMDSUBWAR_MAGIC */
	RecvDataProcSubGameWAR_MAGIC_TARGET,	/* CMDSUBWAR_MAGIC_TARGET */
};

/* 関数ジャンプテーブル(すごろく) */
const RECVDATAPROC RecvDataProcSubGameTblSugoroku[] = {
	NULL,
	RecvDataProcSubGameSUGOROKU_CHGSTATE,	/* CMDSUBSUGOROKU_CHGSTATE */
	NULL,									/* CMDSUBSUGOROKU_JOINMODE */
	NULL,									/* CMDSUBSUGOROKU_QUIT */
	NULL,									/* CMDSUBSUGOROKU_DICE */
};

/* 関数ジャンプテーブル(キャラ系コマンド) */
const RECVDATAPROC RecvDataProcTblCHAR[] = {
	NULL,
	RecvDataProcMAIN_CHAR_STATEINFO,			/* CMDCHAR_STATEINFO */
	RecvDataProcMAIN_CHAR_TAIL,					/* CMDCHAR_TAIL */
};


/* ========================================================================= */
/* 関数名：GetCharNo														 */
/* 内容：キャラ番号取得														 */
/* 日付：2003/05/02															 */
/* ========================================================================= */
int GetCharNo(DWORD pID)
{
	int i;

	for (i = 0; i < (int)g_aCharInfo.GetSize (); i ++) {
		if (g_aCharInfo[i]->pID == pID) {
			return i;
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：GetCharNo2														 */
/* 内容：キャラ番号取得2													 */
/* 日付：2003/11/16															 */
/* ========================================================================= */
int GetCharNo2(DWORD dwTblID)
{
	int i;

	for (i = 0; i < (int)g_aCharInfo.GetSize (); i ++) {
		if (g_aCharInfo[i]->dwTblID == dwTblID) {
			return i;
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：GetEventDataSize													 */
/* 内容：イベント種別毎のデータサイズを取得									 */
/* 日付：2003/06/02															 */
/* ========================================================================= */
int GetEventDataSize(BYTE byType)
{
	int nSize = 0;

	switch (byType) {
	case EVENTTYPE_MOVE:		nSize = sizeof (EVENTINFO_MOVE);		break;
	case EVENTTYPE_MAPCHG:		nSize = sizeof (EVENTINFO_MAPCHG);		break;
	case EVENTTYPE_MSG:			nSize = sizeof (EVENTINFO_MSG);			break;
	case EVENTTYPE_DOOR:		nSize = sizeof (EVENTINFO_DOOR);		break;
	case EVENTTYPE_HPMANA:		nSize = sizeof (EVENTINFO_HPMANA);		break;
	case EVENTTYPE_ONCHARMAP:	nSize = sizeof (EVENTINFO_ONCHARMAP);	break;
	}
	return nSize;
}

/* ========================================================================= */
/* 関数名：GetSubGameDataSize												 */
/* 内容：サブゲーム種別毎のデータサイズを取得								 */
/* 日付：2003/11/08															 */
/* ========================================================================= */
int GetSubGameDataSize(BYTE byType)
{
	int nSize = 0;

	switch (byType) {
	case SUBGAMEID_BOMB:		nSize = sizeof (SUBGAME_BOMBINFOSAVE);		break;
	case SUBGAMEID_MAZE:		nSize = sizeof (SUBGAME_MAZEINFOSAVE);		break;
	case SUBGAMEID_DUNGEON:		nSize = sizeof (SUBGAME_DUNGEONINFOSAVE);	break;
	case SUBGAMEID_WAR:			nSize = sizeof (SUBGAME_WARINFOSAVE);		break;
	case SUBGAMEID_SUGOROKU:	nSize = sizeof (SUBGAME_SUGOROKUINFOSAVE);	break;
	case SUBGAMEID_PINBALL:		nSize = sizeof (SUBGAME_PINBALLINFOSAVE);	break;
	case SUBGAMEID_JANJAN:		nSize = sizeof (SUBGAME_JANJANINFOSAVE);	break;
	case SUBGAMEID_MAZETABLE:	nSize = sizeof (SUBGAME_MAZETABLEINFOSAVE);	break;
	}
	return nSize;
}

/* ========================================================================= */
/* 関数名：GetItemDataSize													 */
/* 内容：アイテム種別毎のデータサイズを取得									 */
/* 日付：2003/09/13															 */
/* ========================================================================= */
int GetItemDataSize(BYTE byType)
{
	int nSize = 0;

	switch (byType) {
	case ITEMTYPE_NONE:			nSize = 0;								break;
	case ITEMTYPE_RURA:			nSize = sizeof (ITEMINFO_RURA);			break;
	case ITEMTYPE_HPUP:			nSize = sizeof (ITEMINFO_HPUP);			break;
	case ITEMTYPE_WEAPON:		nSize = sizeof (ITEMINFO_WEAPON);		break;
	case ITEMTYPE_ARMOR:		nSize = sizeof (ITEMINFO_ARMOR);		break;
	case ITEMTYPE_SHILD:		nSize = sizeof (ITEMINFO_SHILD);		break;
	case ITEMTYPE_HELMET:		nSize = sizeof (ITEMINFO_HELMET);		break;
	case ITEMTYPE_SEED:			nSize = sizeof (ITEMINFO_SEED);			break;
	case ITEMTYPE_SUBGAME:		nSize = sizeof (ITEMINFO_SUBGAME);		break;
	case ITEMTYPE_SAKE:			nSize = sizeof (ITEMINFO_SAKE);			break;
	case ITEMTYPE_MSG:			nSize = sizeof (ITEMINFO_MSG);			break;
	case ITEMTYPE_GRPCHG:		nSize = sizeof (ITEMINFO_GRPCHG);		break;
	case ITEMTYPE_LIGHT:		nSize = sizeof (ITEMINFO_LIGHT);		break;
	case ITEMTYPE_HPDOWN:		nSize = sizeof (ITEMINFO_HPDOWN);		break;
	case ITEMTYPE_MAGIC:		nSize = sizeof (ITEMINFO_MAGIC);		break;
	case ITEMTYPE_USEMAGIC:		nSize = sizeof (ITEMINFO_MAGIC);		break;
	case ITEMTYPE_MANAUP:		nSize = sizeof (ITEMINFO_MANAUP);		break;
	case ITEMTYPE_HPMANAUP:		nSize = sizeof (ITEMINFO_HPMANAUP);		break;
	case ITEMTYPE_EQU_HAND:		nSize = sizeof (ITEMTYPE_EQU_HAND);		break;
	case ITEMTYPE_EQU_LEG:		nSize = sizeof (ITEMTYPE_EQU_LEG);		break;
	case ITEMTYPE_EQU_ACC1:		nSize = sizeof (ITEMTYPE_EQU_ACC1);		break;
	case ITEMTYPE_EQU_ACC2:		nSize = sizeof (ITEMTYPE_EQU_ACC2);		break;
	case ITEMTYPE_EQU_ACC3:		nSize = sizeof (ITEMTYPE_EQU_ACC3);		break;
	case ITEMTYPE_RESURRECTION:	nSize = sizeof (ITEMTYPE_RESURRECTION);	break;
	default:					nSize = 0;								break;
	}
	return nSize;
}

/* ========================================================================= */
/* 関数名：GetItemCount														 */
/* 内容：アイテム数を取得													 */
/* 日付：2003/09/13															 */
/* ========================================================================= */
/* 大事な物の数を取得 */
int GetImportantCount(DWORD dwID)
{
	int i, nRet = 0;
	PCHARINFO pChar = g_aCharInfo[dwID];

	for (i = 0; i < MAX_IMPORTANT; i ++) {
		if (pChar->waImportant[i]) {
			nRet ++;
		}
	}
	return nRet;
}

/* 大事な物の n 番目（0〜。空きを飛ばして数える）の品の種類ID */
int GetImportantItem(DWORD dwID, int nNo)
{
	int i, n = 0;
	PCHARINFO pChar = g_aCharInfo[dwID];

	for (i = 0; i < MAX_IMPORTANT; i ++) {
		if (pChar->waImportant[i] == 0) {
			continue;
		}
		if (n == nNo) {
			return pChar->waImportant[i];
		}
		n ++;
	}
	return 0;
}

/* 道具の一覧の行数（手持ち＋、大事な物を持っている時だけ最後に「大事な物…」の行） */
int GetItemListRows(DWORD dwID)
{
	return GetItemCount (dwID) + ((GetImportantCount (dwID) > 0) ? 1 : 0);
}

int GetItemCount(DWORD dwID)
{
	PCHARINFO pChar = g_aCharInfo[dwID];
	int i, nRet = 0;

	for (i = 0; i < MAX_MYITEM; i ++) {
		if (pChar->waItem[i]) {
			nRet ++;
		}
	}
	return nRet;
}

/* ========================================================================= */
/* 関数名：GetItemCountType													 */
/* 内容：種類指定でアイテム数を取得											 */
/* 日付：2003/10/13															 */
/* ========================================================================= */
int GetItemCountType(DWORD dwID, BYTE byType)
{
	PCHARINFO pChar = g_aCharInfo[dwID];
	int i, nRet = 0;

	for (i = 0; i < MAX_MYITEM; i ++) {
		if (pChar->waItem[i]) {
			PITEMINFO pItem = g_aItemInfo[pChar->waItem[i]];
			if (pItem->byType == byType) {
				nRet ++;
			}
		}
	}
	return nRet;
}

/* ========================================================================= */
/* 関数名：GetItemCountTypeEqu												 */
/* 内容：種類指定でアイテム数を取得(装備不可は除く)							 */
/* 日付：2004/07/17															 */
/* ========================================================================= */
int GetItemCountTypeEqu(DWORD dwID, BYTE byType, int *pnMaxWidth)
{
	PCHARINFO pChar = g_aCharInfo[dwID];
	int i, nRet = 0;

	for (i = 0; i < MAX_MYITEM; i ++) {
		if (pChar->waItem[i]) {
			PITEMINFO pItem = g_aItemInfo[pChar->waItem[i]];
			WORD wNo;

			/* 性別による使えるかチェック */
			if (CheckItemSexDistinction (pItem, pChar) == FALSE) {
				continue;
			}

			wNo = 0xFFFF;
			switch (pItem->byType) {
			case ITEMTYPE_WEAPON:	/* 武器 */
				{
					PITEMINFO_WEAPON pInfo;

					pInfo = (PITEMINFO_WEAPON)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;

			case ITEMTYPE_ARMOR:	/* 鎧 */
				{
					PITEMINFO_ARMOR pInfo;

					pInfo = (PITEMINFO_ARMOR)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;

			case ITEMTYPE_SHILD:	/* 盾 */
				{
					PITEMINFO_SHILD pInfo;

					pInfo = (PITEMINFO_SHILD)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;

			case ITEMTYPE_HELMET:	/* 兜 */
				{
					PITEMINFO_HELMET pInfo;

					pInfo = (PITEMINFO_HELMET)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;
			}
			if (wNo != 0xFFFF) {
				BOOL bEqu;
				bEqu = CheckEquUserInfo (wNo, pChar->byJOB);
				if (bEqu == FALSE) {
					continue;
				}
			}
			if (pItem->byType == byType) {
				nRet ++;
				/* 付与で伸びた名前も入る幅を呼び出し側が決められるよう、一番長い名前の幅を返す */
				if (pnMaxWidth) {
					*pnMaxWidth = max (*pnMaxWidth, SboTextWidth (ItemNameOf (pChar->waItem[i])));
				}
			}
		}
	}
	return nRet;
}

/* ========================================================================= */
/* 関数名：GetItemCountTypeID												 */
/* 内容：種類指定でアイテムIDを取得											 */
/* 日付：2003/10/13															 */
/* ========================================================================= */
int GetItemCountTypeID(DWORD dwID, BYTE byType, BYTE byNo)
{
	PCHARINFO pChar = g_aCharInfo[dwID];
	int i, nRet = 0;

	for (i = 0; i < MAX_MYITEM; i ++) {
		if (pChar->waItem[i]) {
			PITEMINFO pItem = g_aItemInfo[pChar->waItem[i]];
			if (pItem->byType == byType) {
				if (nRet == (int)byNo) {
					return ((int)pChar->waItem[i]);
				}
				nRet ++;
			}
		}
	}
	return nRet;
}

/* ========================================================================= */
/* 関数名：GetItemCountTypeIDEqu											 */
/* 内容：種類指定でアイテムIDを取得(装備不可は除く)							 */
/* 日付：2004/07/17															 */
/* ========================================================================= */
int GetItemCountTypeIDEqu(DWORD dwID, BYTE byType, BYTE byNo)
{
	PCHARINFO pChar = g_aCharInfo[dwID];
	int i, nRet = 0;

	for (i = 0; i < MAX_MYITEM; i ++) {
		if (pChar->waItem[i]) {
			WORD wNo;
			PITEMINFO pItem;

			wNo = 0xFFFF;
			pItem = g_aItemInfo[pChar->waItem[i]];

			/* 性別による使えるかチェック */
			if (CheckItemSexDistinction (pItem, pChar) == FALSE) {
				continue;
			}

			switch (pItem->byType) {
			case ITEMTYPE_WEAPON:	/* 武器 */
				{
					PITEMINFO_WEAPON pInfo;

					pInfo = (PITEMINFO_WEAPON)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;

			case ITEMTYPE_ARMOR:	/* 鎧 */
				{
					PITEMINFO_ARMOR pInfo;

					pInfo = (PITEMINFO_ARMOR)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;

			case ITEMTYPE_SHILD:	/* 盾 */
				{
					PITEMINFO_SHILD pInfo;

					pInfo = (PITEMINFO_SHILD)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;

			case ITEMTYPE_HELMET:	/* 兜 */
				{
					PITEMINFO_HELMET pInfo;

					pInfo = (PITEMINFO_HELMET)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;
			}

			if (wNo != 0xFFFF) {
				BOOL bEqu;
				bEqu = CheckEquUserInfo (wNo, pChar->byJOB);
				if (bEqu == FALSE) {
					continue;
				}
			}
			if (pItem->byType == byType) {
				if (nRet == (int)byNo) {
					return ((int)pChar->waItem[i]);
				}
				nRet ++;
			}
		}
	}
	return nRet;
}

/* ========================================================================= */
/* 関数名：GetItemCountTypeNo												 */
/* 内容：種類指定でアイテム番号を取得										 */
/* 日付：2003/10/13															 */
/* ========================================================================= */
int GetItemCountTypeNo(DWORD dwID, BYTE byType, BYTE byNo)
{
	PCHARINFO pChar = g_aCharInfo[dwID];
	int i, nRet = 0;

	for (i = 0; i < MAX_MYITEM; i ++) {
		if (pChar->waItem[i]) {
			PITEMINFO pItem = g_aItemInfo[pChar->waItem[i]];
			if (pItem->byType == byType) {
				if (nRet == (int)byNo) {
					return i;
				}
				nRet ++;
			}
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：GetItemCountTypeNoEqu											 */
/* 内容：種類指定でアイテム番号を取得(装備不可は除く)						 */
/* 日付：2004/07/17															 */
/* ========================================================================= */
int GetItemCountTypeNoEqu(DWORD dwID, BYTE byType, BYTE byNo)
{
	PCHARINFO pChar = g_aCharInfo[dwID];
	int i, nRet = 0;

	for (i = 0; i < MAX_MYITEM; i ++) {
		if (pChar->waItem[i]) {
			PITEMINFO pItem = g_aItemInfo[pChar->waItem[i]];
			WORD wNo;

			/* 性別による使えるかチェック */
			if (CheckItemSexDistinction (pItem, pChar) == FALSE) {
				continue;
			}

			wNo = 0xFFFF;
			switch (pItem->byType) {
			case ITEMTYPE_WEAPON:	/* 武器 */
				{
					PITEMINFO_WEAPON pInfo;

					pInfo = (PITEMINFO_WEAPON)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;

			case ITEMTYPE_ARMOR:	/* 鎧 */
				{
					PITEMINFO_ARMOR pInfo;

					pInfo = (PITEMINFO_ARMOR)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;

			case ITEMTYPE_SHILD:	/* 盾 */
				{
					PITEMINFO_SHILD pInfo;

					pInfo = (PITEMINFO_SHILD)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;

			case ITEMTYPE_HELMET:	/* 兜 */
				{
					PITEMINFO_HELMET pInfo;

					pInfo = (PITEMINFO_HELMET)pItem->pData;
					wNo = pInfo->wEqu;
				}
				break;
			}
			if (wNo != 0xFFFF) {
				BOOL bEqu;
				bEqu = CheckEquUserInfo (wNo, pChar->byJOB);
				if (bEqu == FALSE) {
					continue;
				}
			}
			if (pItem->byType == byType) {
				if (nRet == (int)byNo) {
					return i;
				}
				nRet ++;
			}
		}
	}
	return -1;
}


/* ========================================================================= */
/* 関数名：	GetCharDistance													 */
/* 内容：	指定キャラとの距離を求める										 */
/* 日付：	2006/07/23														 */
/* ========================================================================= */

int GetCharDistance(
	PCHARINFO pCharTarget,		/* [in] ターゲットとなるキャラ */
	DWORD dwMapID,				/* [in] 元の位置(マップID) */
	int x,						/* [in] 元の位置(X座標) */
	int y,						/* [in] 元の位置(Y座標) */
	BYTE byDirection)			/* [in] 向き(-1で向き関係無し) */
{
	BOOL bResult;
	int nRet, nXtmp, nYtmp;

	nRet = -1;

	if (pCharTarget->dwMapID != dwMapID) {
		goto Exit;
	}

	nXtmp = abs (x - pCharTarget->dwX);
	nYtmp = abs (y - pCharTarget->dwY);

	if (nXtmp <= 3) {
		bResult = CheckCharX (pCharTarget, pCharTarget->dwX, x);
		if (bResult) {
			nXtmp = 0;
		}
	}

	/* 向きを指定した時は、サーバー(BattleProcCheckPC)と同じく「向いている方向の1マス先」に
	   いる時だけ距離1にする。以前は前後・左右の区別をしていなかったので、背中側の敵も
	   目の前と見なしてしまい、そちらを狙った攻撃要求がサーバーで空振りしていた */
	if (byDirection < 4) {
		int nFrontX = x + anPosAddTblX[byDirection];
		int nFrontY = y + anPosAddTblY[byDirection];

		if ((nFrontX >= 0) && (nFrontY == (int)pCharTarget->dwY) &&
				CheckCharX (pCharTarget, pCharTarget->dwX, (DWORD)nFrontX)) {
			nRet = 1;
			goto Exit;
		}
	}

	if (byDirection != -1) {
		if (byDirection == 2) {
			bResult = CheckCharX (pCharTarget, pCharTarget->dwX, x - 1);
			if (bResult) {
				nXtmp = 1;
			}
		}
		if (nXtmp == 0) {
			if (!((byDirection <= 1) && (nYtmp == 1))) {
				goto Exit;
			}
		} else if (nYtmp == 0) {
			if (!((byDirection >= 2) && (nXtmp == 1))) {
				goto Exit;
			}
		}
	}

	nRet = nXtmp + nYtmp;
	/* 向き指定で隣にいても目の前ではない(背中側など)なら、距離1とは言わない */
	if ((byDirection < 4) && (nRet == 1)) {
		nRet = -1;
	}
Exit:
	return nRet;
}


/* ========================================================================= */
/* 関数名：RenewATDF														 */
/* 内容：攻撃力・守備力の更新												 */
/* 日付：2003/10/13															 */
/* ========================================================================= */
void RenewATDF(DWORD dwID)
{
	PCHARINFO pChar = g_aCharInfo[dwID];
	PITEMINFO pItem;
	int nAffixDFMagic;
	pChar->wAT = pChar->byPW;
	if (pChar->waEqu[0] != 0xFFFF) {
		/* 強さは付与込み（未鑑定の派生アイテムは元のまま） */
		pChar->wAT += ItemValueOf (pChar->waItem[pChar->waEqu[0]]);
	}

	if (pChar->byNpcType == 0) {
		pChar->wDFMagic = 0;
	}
	pChar->wDF = pChar->byST / 2;
	nAffixDFMagic = 0;
	for (int i = 0; i < MAX_EQUTYPE; i ++) {
		if (pChar->waEqu[i] != 0xFFFF) {
			WORD wEquItem = pChar->waItem[pChar->waEqu[i]];
			int nValue = ItemValueOf (wEquItem);
			pItem = g_aItemInfo[wEquItem];
			nAffixDFMagic += ItemAffixDFMagic (wEquItem);
			switch (pItem->byType) {
//			case ITEMTYPE_WEAPON:		/* 武器 */
//				break;
			case ITEMTYPE_ARMOR:		/* 鎧 */
			case ITEMTYPE_SHILD:		/* 盾 */
			case ITEMTYPE_HELMET:		/* 兜 */
			case ITEMTYPE_SEED:			/* 種 */
			case ITEMTYPE_EQU_HAND:		/* 装備(小手) */
			case ITEMTYPE_EQU_LEG:		/* 装備(靴) */
				pChar->wDF += nValue;
				break;
			case ITEMTYPE_EQU_ACC1:		/* 装備(首飾り) */
				{
					PITEMINFO_EQU_ACC1 pInfo = (PITEMINFO_EQU_ACC1)pItem->pData;
					switch (pInfo->byEquType) {
					case EQUTYPE_DF:
						pChar->wDF += nValue;
						break;
					case EQUTYPE_DFMAGIC:
						pChar->wDFMagic += nValue;
						break;
					}
				}
				break;
			case ITEMTYPE_EQU_ACC2:		/* 装備(指輪1) */
				{
					PITEMINFO_EQU_ACC2 pInfo = (PITEMINFO_EQU_ACC2)pItem->pData;
					switch (pInfo->byEquType) {
					case EQUTYPE_DF:
						pChar->wDF += nValue;
						break;
					case EQUTYPE_DFMAGIC:
						pChar->wDFMagic += nValue;
						break;
					}
				}
				break;
			case ITEMTYPE_EQU_ACC3:		/* 装備(指輪2) */
				{
					PITEMINFO_EQU_ACC3 pInfo = (PITEMINFO_EQU_ACC3)pItem->pData;
					switch (pInfo->byEquType) {
					case EQUTYPE_DF:
						pChar->wDF += nValue;
						break;
					case EQUTYPE_DFMAGIC:
						pChar->wDFMagic += nValue;
						break;
					}
				}
				break;
			}
		}
	}

	/* 付与による魔法防御の加算（プレイヤーだけ） */
	if (pChar->byNpcType == 0) {
		pChar->wDFMagic = (WORD)max (0, min (65535, (int)pChar->wDFMagic + nAffixDFMagic));
	}

	/* 酔いレベルの調整 */
	pChar->byDrunkPoint = min (pChar->byDrunkPoint, (CHARSTATEDRUNK_MAX - 1) * 10);
	pChar->byDrunkLV = pChar->byDrunkPoint / 10;
}

/* ========================================================================= */
/* 関数名：RenewCharPosInfo													 */
/* 内容：キャラ座標情報更新													 */
/* 日付：2004/07/03															 */
/* ========================================================================= */
static BOOL s_bCharPosInfoDirty = FALSE;							/* 受信中にキャラ座標情報が変わった */

void RenewCharPosInfo(void)
{
	int i, nNo, nCount;

	s_bCharPosInfoDirty = FALSE;

	/* まずは消去 */
	for (i = 0; i < DRAW_PARTS_Y * 2 + 3; i ++) {
		g_aCharPos[i].RemoveAll ();
	}

	if (g_nMyCharID < 0) {
		return;
	}

	PCHARINFO pMyChar = g_aCharInfo[g_nMyCharID];

	nCount = g_aCharInfo.GetSize ();

	ZeroMemory (g_pMapDarkTmp, SCRMARTSSIZE);
	s_nLightMaskCount = 0;
	RenewMySight ();

	for (i = 0; i < nCount; i ++) {
		PCHARINFO pChar;

		pChar = g_aCharInfo[i];
		nNo = DRAW_PARTS_Y + 1;
		nNo += (pChar->dwY - pMyChar->dwY);

		if (nNo < 0 || nNo >= DRAW_PARTS_Y * 2 + 3) {
			continue;
		}

		/* 依頼の見える物（宝箱・光）は同じ行の中で先に描く（上に乗った人が宝箱に隠れていた） */
		if (pChar->byNpcType == NPCTYPE_QUESTNPC) {
			g_aCharPos[nNo].InsertAt (0, i);
		} else {
			g_aCharPos[nNo].Add (i);
		}
		if (pMyChar != pChar) {
			RenewMapDark (pChar);
		}
	}
	RenewMapDark (NULL);
	RenewMapDarkParts ();
	RenewMapDarkHideArea ();

	/* 探索マップ：自分の位置の部屋を開け、見えたマスを記録する */
	AutoMapUpdate ();
}

/* ========================================================================= */
/* 関数名：RenewMapDarkHideArea												 */
/* 内容：「明るく壁で隠す」範囲にいる時は、範囲の中を壁や家具まで全部見せる	 */
/* ========================================================================= */
static BYTE s_abyHideShow[SCRMARTSSIZE];								/* 隠す範囲の中で全部見せるマス(画面のマス) */

/* 隠す範囲の中で全部見せるマス(DrawMapLight で全部明るく描く)。範囲の外にいる時は使わない */
BOOL IsMapHideShowTile(int nPos)
{
	if ((nPos < 0) || (nPos >= SCRMARTSSIZE)) {
		return FALSE;
	}
	return s_abyHideShow[nPos] ? TRUE : FALSE;
}

void RenewMapDarkHideArea(void)
{
	int x, y, mx, my, nPos, nMyNo, nWidth;
	const MAPDARKAREA *pArea;
	PCHARINFO pMyChar;

	ZeroMemory (s_abyHideShow, sizeof (s_abyHideShow));
	if ((g_nMyCharID < 0) || !IsMapHideArea ()) {
		return;
	}
	pMyChar = g_aCharInfo[g_nMyCharID];
	nMyNo = GetMapHideAreaNo (g_pMapInfo, pMyChar->dwX, pMyChar->dwY);
	nWidth = DRAW_PARTS_X * 2 + 3;
	/* 自分のいる範囲の四角の中のマス(重なっている所は優先されない範囲でも見せる。
	   隣の部屋との間の壁を両方の範囲に入れておけば、どちらの部屋からも見える) */
	pArea = &g_pMapInfo->aDarkArea[nMyNo - 1];
	for (y = 0; y < DRAW_PARTS_Y * 2 + 3; y ++) {
		my = (int)pMyChar->dwY + y - (1 + DRAW_PARTS_Y);
		for (x = 0; x < nWidth; x ++) {
			mx = (int)pMyChar->dwX + x - (1 + DRAW_PARTS_X);
			if ((mx < 0) || (my < 0) || (mx >= g_pMapInfo->nCX) || (my >= g_pMapInfo->nCY)) {
				continue;
			}
			if ((mx >= pArea->wX1) && (mx <= pArea->wX2) && (my >= pArea->wY1) && (my <= pArea->wY2)) {
				s_abyHideShow[x + nWidth * y] = 1;
			}
		}
	}
	for (nPos = 0; nPos < SCRMARTSSIZE; nPos ++) {
		if (s_abyHideShow[nPos]) {
			g_pMapDarkTmp[nPos] = 100;
			g_pMapDarkTmpPos[nPos] = 1;
		}
	}
}


/* ========================================================================= */
/* 関数名：	RenewUseMagicInfo												 */
/* 内容：	使用できる魔法一覧更新											 */
/* 日付：	2004/07/12														 */
/* ========================================================================= */

void RenewUseMagicInfo(void)
{
	int i, nCount;
	PCHARINFO pChar;

	if (g_nMyCharID < 0) {
		return;
	}

	pChar = g_aCharInfo[g_nMyCharID];
	g_aMagicInfoWalk.RemoveAll ();
	g_aMagicInfoBattle.RemoveAll ();

	nCount = g_aMagicInfo.GetSize ();
	if (nCount <= 0) {
		return;
	}

	/* 平常状態で使える魔法一覧作成 */
	for (i = 0; i < MAX_USEMAGIC; i ++) {
		PMAGICINFO pInfo;

		if (pChar->abyMagic[i] == 0) {
			break;
		}

		pInfo = g_aMagicInfo[pChar->abyMagic[i]];
		switch (pInfo->byTypeInfoID) {
		case MAGICUSETYPE_WALK:			/* 平常状態 */
		case MAGICUSETYPE_WALKBATTLE:	/* 平常状態と戦闘状態 */
			g_aMagicInfoWalk.Add (pChar->abyMagic[i]);
			break;
		}
	}

	/* 戦闘状態で使える魔法一覧作成 */
	for (i = 0; i < MAX_USEMAGIC; i ++) {
		PMAGICINFO pInfo;

		if (pChar->abyMagic[i] == 0) {
			break;
		}

		pInfo = g_aMagicInfo[pChar->abyMagic[i]];
		switch (pInfo->byTypeInfoID) {
		case MAGICUSETYPE_BATTLE:		/* 戦闘状態 */
		case MAGICUSETYPE_WALKBATTLE:	/* 平常状態と戦闘状態 */
			g_aMagicInfoBattle.Add (pChar->abyMagic[i]);
			break;
		}
	}
}

/* ========================================================================= */
/* 関数名：RenewMapDark														 */
/* 内容：暗闇描画情報を更新													 */
/* 日付：2004/10/08															 */
/* ========================================================================= */
/* 関数名：GetMyPosDarkType													 */
/* 内容：自分のいる所の範囲の種類(MAPDARK_*)								 */
/*       範囲の無いマップはどこでも暗い(マップ全体が明るさの設定どおり)		 */
/* ========================================================================= */
static BYTE GetMyPosDarkType(void)
{
	PCHARINFO pChar;

	if (g_pMapInfo->byDarkAreaCount == 0) {
		return MAPDARK_DARK;
	}
	if ((g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ())) {
		return MAPDARK_DARK;
	}
	pChar = g_aCharInfo[g_nMyCharID];
	return GetMapDarkType (g_pMapInfo, pChar->dwX, pChar->dwY);
}


/* 灯りの元(nFromX,nFromY)から見て (x,y) が別の「明るく壁で隠す」範囲(または範囲の外)か
   灯りは境目を越えた1マス目(境目の壁・カーテン・扉)までは照らし、その先へは広がらない */
static BOOL IsHideAreaCross(int nFromX, int nFromY, int x, int y)
{
	if (!IsMapHasHideArea ()) {
		return FALSE;
	}
	return (GetMapHideAreaNo (g_pMapInfo, nFromX, nFromY) != GetMapHideAreaNo (g_pMapInfo, x, y)) ? TRUE : FALSE;
}

/* マップに「明るく壁で隠す」範囲があるか */
static BOOL IsMapHasHideArea(void)
{
	int i;

	for (i = 0; (i < g_pMapInfo->byDarkAreaCount) && (i < MAX_MAPDARKAREA); i ++) {
		if (g_pMapInfo->aDarkArea[i].byDark == MAPDARK_HIDE) {
			return TRUE;
		}
	}
	return FALSE;
}


/* ========================================================================= */
/* 関数名：IsMapHideArea													 */
/* 内容：自分のいる所が「明るい。ただし壁の向こうは見えない」範囲か			 */
/* ========================================================================= */
BOOL IsMapHideArea(void)
{
	return (GetMyPosDarkType () == MAPDARK_HIDE) ? TRUE : FALSE;
}


/* ========================================================================= */
/* 関数名：GetMapLightLevel													 */
/* 内容：今の場所で使うマップの明るさレベル(暗くしない場所なら 0)			 */
/* ========================================================================= */
BYTE GetMapLightLevel(void)
{
	switch (GetMyPosDarkType ()) {
	case MAPDARK_BRIGHT:
		return 0;
	case MAPDARK_HIDE:
		/* 範囲の中は RenewMapDarkHideArea・DrawMapLight で全部明るくする。
		   範囲の外はマップの暗さどおり(明るいマップなら見えない) */
		return g_pMapInfo->byLightLevel ? g_pMapInfo->byLightLevel : 100;
	}
	return g_pMapInfo->byLightLevel;
}


/* ========================================================================= */
/* 関数名：IsMapDarkFlg														 */
/* 内容：今の場所で「暗闇」(壁の向こうが見えない)が効くか					 */
/* ========================================================================= */
BOOL IsMapDarkFlg(void)
{
	switch (GetMyPosDarkType ()) {
	case MAPDARK_BRIGHT:
		return FALSE;
	case MAPDARK_HIDE:
		return TRUE;		/* 壁や扉の向こうは見えない */
	}
	return (g_pMapInfo->byFlg & MAPFLG_DARK) ? TRUE : FALSE;
}


/* ========================================================================= */
/* 見える範囲(視界)のマップ													 */
/*   暗くはならないが、自分から見える範囲の外と壁の向こうは見えない。		 */
/*   一度見たマスは覚えておき、見えていない間は薄暗く描く					 */
/*   (そこにいるキャラは見えない)											 */
/* ========================================================================= */
#define VIEW_SEEN_LEVEL		40											/* 一度見た所の明るさ */
#define VIEW_SEEN_LEVEL_PARTS	70										/* 一度見た所の明るさ(見えない所をパーツで描くマップ) */
#define VIEW_RANGE_MAX		DRAW_PARTS_X								/* 見える範囲の上限(画面の端まで) */

static PBYTE	s_pbyViewSeen = NULL;									/* 一度見たマス(1マス1バイト) */
static DWORD	s_dwViewSeenMapID = (DWORD)-1;							/* 記録しているマップ */
static int		s_nViewSeenCX = 0;										/* 記録しているマップの大きさ */
static int		s_nViewSeenCY = 0;

/* 今の場所で見える範囲(視界)が効くか(暗いマップでは灯りのほうを使う) */
BOOL IsMapViewMode(void)
{
	if ((g_pMapInfo == NULL) || (g_pMapInfo->byViewRange == 0)) {
		return FALSE;
	}
	if (GetMapLightLevel ()) {
		return FALSE;
	}
	return (GetMyPosDarkType () != MAPDARK_BRIGHT) ? TRUE : FALSE;
}

/* キャラ通知が続く間は、一覧と灯りの作り直しをまとめる(ブラウザ版)。
   視界モードは途中の位置で見たマスも記録するので、その場で更新する */
static void RequestCharPosInfo(void)
{
#ifdef __EMSCRIPTEN__
	if ((g_nMyCharID >= 0) && !IsMapViewMode ()) {
		s_bCharPosInfoDirty = TRUE;
		return;
	}
#endif
	RenewCharPosInfo ();
}

/* 描画・別の受信処理・タイマー処理の前に、保留していた分を反映する */
void FlushCharPosInfo(void)
{
	if (s_bCharPosInfoDirty) {
		RenewCharPosInfo ();
	}
}

/* 別の通知で入力が変わる前にも確定する(扉・マップ切り替えなど)。
   キャラ通知の中で使う衝突判定・橋判定は一覧や灯りを参照しない */
static void PrepareRecvCharPosInfo(BYTE byCmd)
{
	if ((byCmd != CMD_CHARINFO) && (byCmd != CMD_CHARINFO2) && (byCmd != CMD_CHARPOS)) {
		FlushCharPosInfo ();
	}
}

/* 見える範囲(マス) */
static int GetMapViewRange(void)
{
	return min ((int)g_pMapInfo->byViewRange, VIEW_RANGE_MAX);
}

/* 壁で視界(灯り)が止まるか */
static BOOL IsSightBlock(void)
{
	/* 「明るく壁で隠す」範囲があるマップ(建物の中)も、暗闇OFFのまま壁で灯りを止める
	   (止めないと壁の外の何もない所を通って、別の部屋の壁まで回り込んでいた) */
	return (IsMapDarkFlg () || IsMapViewMode () || IsMapHasHideArea ());
}

static BOOL s_bLightIgnoreViewRange = FALSE;							/* マップの光源で照らし中(見える範囲の外でも照らす) */

/* 自分から (x,y) が見える範囲の中か(丸く見えるように半マス足す) */
static BOOL IsInViewRange(int x, int y)
{
	PCHARINFO pMyChar;
	int dx, dy, nRange;

	if (!IsMapViewMode () || s_bLightIgnoreViewRange) {
		return TRUE;
	}
	pMyChar = g_aCharInfo[g_nMyCharID];
	dx = x - (int)pMyChar->dwX;
	dy = y - (int)pMyChar->dwY;
	nRange = GetMapViewRange ();
	return ((dx * dx + dy * dy) <= (nRange * nRange + nRange));
}

/* 自分からずれたマス(xTmp=自分のX-そのX)が暗くて(見えなくて)隠すか */
BOOL IsMapDarkHidePos(int xTmp, int yTmp)
{
	int nPos;
	char nDark;

	if (!GetMapLightLevel () && !IsMapViewMode ()) {
		return FALSE;
	}
	if ((abs (xTmp) > DRAW_PARTS_X + 1) || (abs (yTmp) > DRAW_PARTS_Y + 1)) {
		return TRUE;
	}
	nPos = (DRAW_PARTS_X + 1 - xTmp) + (DRAW_PARTS_X * 2 + 3) * (DRAW_PARTS_Y + 1 - yTmp);
	nDark = g_pMapDarkTmp[nPos];
	if (IsMapViewMode ()) {
		/* 一度見ただけの所(薄暗い)にいるキャラも見えない */
		return (nDark < 100);
	}
	return (nDark <= 1);
}

/* ========================================================================= */
/* 橋(立体交差)																 */
/*   地面から橋の向きに乗った人は橋の上、横切って入った人は橋の下を通る。	 */
/*   上か下かは橋から降りるまで覚えておく(広い橋の上で横にずれられる)		 */
/* ========================================================================= */

/* マス(x,y)の橋の向き(1=縦に渡る 2=横に渡る 0=橋ではない) */
static int GetMapBridgeAxis(int x, int y)
{
	WORD wParts;

	if ((g_pMapInfo == NULL) || (g_pMapInfo->pwMap == NULL) || (g_pMapPartsInfo == NULL)) {
		return 0;
	}
	if ((x < 0) || (x >= g_pMapInfo->nCX) || (y < 0) || (y >= g_pMapInfo->nCY)) {
		return 0;
	}
	wParts = g_pMapInfo->pwMap[x + y * g_pMapInfo->nCX];
	if (wParts >= g_wCountMapParts) {
		return 0;
	}
	return GetBridgeAxis (g_pMapPartsInfo[wParts].byHitType);
}

/* 今いるマスで橋の上(1)か下(2)か(0=橋ではない)
   覚えている時はそれを、覚えていない時(画面に入ってきた・ログインした)は向きで決める */
static int GetCharBridgeLayerNow(PCHARINFO pChar)
{
	int nAxis;

	nAxis = GetMapBridgeAxis ((int)pChar->dwX, (int)pChar->dwY);
	if (nAxis == 0) {
		return 0;
	}
	if (pChar->byBridgeLayer && (g_pMapInfo->dwID == pChar->dwBridgeMapID) &&
		(pChar->dwX == pChar->dwBridgeX) && (pChar->dwY == pChar->dwBridgeY)) {
		return pChar->byBridgeLayer;
	}
	/* 向きで決めたらすぐ覚える(自分のキャラはキーを押すと先に向きが変わるので、
	   そのまま向きで決め直すと、橋の下でログインして縦に歩くと上に変わってしまう) */
	pChar->byBridgeLayer	= (BYTE)GetBridgeLayerByDirection (nAxis, pChar->byDirection);
	pChar->byBridgeLayerBack = 0;
	pChar->dwBridgeMapID	= g_pMapInfo->dwID;
	pChar->dwBridgeX		= pChar->dwX;
	pChar->dwBridgeY		= pChar->dwY;
	return pChar->byBridgeLayer;
}

/* キャラが (x,y) へ動いた後に橋の上(1)か下(2)か */
int GetBridgeLayerPos(PCHARINFO pChar, int x, int y)
{
	int nAxisFrom, nAxisTo, nMoveAxis, dx, dy;

	if (pChar == NULL) {
		return 0;
	}
	nAxisTo = GetMapBridgeAxis (x, y);
	if (nAxisTo == 0) {
		return 0;
	}
	dx = x - (int)pChar->dwX;
	dy = y - (int)pChar->dwY;
	if (abs (dx) + abs (dy) != 1) {
		/* となりではない(ワープ・初めて見た)時は向きで決める */
		return GetBridgeLayerByDirection (nAxisTo, pChar->byDirection);
	}
	nAxisFrom = GetMapBridgeAxis ((int)pChar->dwX, (int)pChar->dwY);
	nMoveAxis = (dy != 0) ? 1 : 2;
	return GetBridgeLayerNext (GetCharBridgeLayerNow (pChar), nAxisFrom, nAxisTo, nMoveAxis);
}

/* キャラが (x,y) へ動く時に、橋の上か下かを覚え直す(位置を変える前に呼ぶ) */
void RenewCharBridgeLayer(PCHARINFO pChar, int x, int y)
{
	if ((pChar == NULL) || (g_pMapInfo == NULL)) {
		return;
	}
	pChar->byBridgeLayerBack = (BYTE)GetCharBridgeLayerNow (pChar);
	pChar->byBridgeLayer	= (BYTE)GetBridgeLayerPos (pChar, x, y);
	pChar->dwBridgeMapID	= g_pMapInfo->dwID;
	pChar->dwBridgeX		= (DWORD)x;
	pChar->dwBridgeY		= (DWORD)y;
}

/* キャラが橋の上(1)か下(2)か(0=橋とは関係ない)
   橋のマスにいる時と、橋のマスから出ていく途中(歩いている間)は橋の扱い */
int GetCharBridgeLayer(PCHARINFO pChar)
{
	int nLayer;

	if ((pChar == NULL) || (g_pMapInfo == NULL)) {
		return 0;
	}
	nLayer = GetCharBridgeLayerNow (pChar);
	if ((nLayer == 0) && pChar->byDotMove && pChar->byBridgeLayerBack &&
		(g_pMapInfo->dwID == pChar->dwBridgeMapID) &&
		(pChar->dwX == pChar->dwBridgeX) && (pChar->dwY == pChar->dwBridgeY)) {
		nLayer = pChar->byBridgeLayerBack;
	}
	return nLayer;
}

/* 橋のマスからその向きへ進めないか
   (上を渡っている人は橋から横へ落ちない・下をくぐっている人は橋の端から上へ出ない) */
BOOL IsBridgeMoveBlock(PCHARINFO pChar, BYTE byDirection)
{
	int x, y, nAxisFrom;

	if ((pChar == NULL) || (byDirection >= 4) || (g_pMapInfo == NULL)) {
		return FALSE;
	}
	nAxisFrom = GetMapBridgeAxis ((int)pChar->dwX, (int)pChar->dwY);
	if (nAxisFrom == 0) {
		return FALSE;
	}
	x = (int)pChar->dwX + anPosAddTblX[byDirection];
	y = (int)pChar->dwY + anPosAddTblY[byDirection];
	return IsBridgeMoveBlock (GetCharBridgeLayerNow (pChar), nAxisFrom,
			GetMapBridgeAxis (x, y), GetDirectionAxis (byDirection));
}

/* 一度見た所の記録を消す(マップを受け取った時。迷路の作り直しで形が変わるので) */
void ResetMapViewSeen(void)
{
	SAFE_DELETE_ARRAY (s_pbyViewSeen);
	s_dwViewSeenMapID = (DWORD)-1;
	s_nViewSeenCX = s_nViewSeenCY = 0;
}

/* 見えているマスを覚え、見えていないが一度見たマスを薄暗くする */
static void RenewMapViewSeen(void)
{
	int x, y, mx, my, nPos, nWidth;
	PCHARINFO pMyChar;

	pMyChar = g_aCharInfo[g_nMyCharID];
	if ((s_pbyViewSeen == NULL) || (s_dwViewSeenMapID != g_pMapInfo->dwID) ||
		(s_nViewSeenCX != g_pMapInfo->nCX) || (s_nViewSeenCY != g_pMapInfo->nCY)) {
		ResetMapViewSeen ();
		if ((g_pMapInfo->nCX <= 0) || (g_pMapInfo->nCY <= 0)) {
			return;
		}
		s_pbyViewSeen = new BYTE[g_pMapInfo->nCX * g_pMapInfo->nCY];
		ZeroMemory (s_pbyViewSeen, g_pMapInfo->nCX * g_pMapInfo->nCY);
		s_dwViewSeenMapID = g_pMapInfo->dwID;
		s_nViewSeenCX = g_pMapInfo->nCX;
		s_nViewSeenCY = g_pMapInfo->nCY;
	}

	nWidth = DRAW_PARTS_X * 2 + 3;
	for (y = 0; y < DRAW_PARTS_Y * 2 + 3; y ++) {
		my = (int)pMyChar->dwY + y - (1 + DRAW_PARTS_Y);
		if ((my < 0) || (my >= g_pMapInfo->nCY)) {
			continue;
		}
		for (x = 0; x < nWidth; x ++) {
			mx = (int)pMyChar->dwX + x - (1 + DRAW_PARTS_X);
			if ((mx < 0) || (mx >= g_pMapInfo->nCX)) {
				continue;
			}
			nPos = x + nWidth * y;
			if (g_pMapDarkTmp[nPos] > 1) {
				g_pMapDarkTmp[nPos] = 100;
				s_pbyViewSeen[mx + my * g_pMapInfo->nCX] = 1;
			} else if (s_pbyViewSeen[mx + my * g_pMapInfo->nCX]) {
				/* 見えない所をパーツで描くマップは、一度見た所を少しだけ暗く(暗くしすぎると穴のように見える) */
				g_pMapDarkTmp[nPos] = g_pMapInfo->wViewHideParts ? VIEW_SEEN_LEVEL_PARTS : VIEW_SEEN_LEVEL;
			}
		}
	}
}


/* ========================================================================= */
/* 関数名：RenewMapViewLights												 */
/* 内容：見える範囲(視界)のマップで、マップの光源が照らす所も見えるようにする */
/*       (カウンターの中など、壁や家具の向こうでも灯りがあれば見える)		 */
/* ========================================================================= */
static void RenewMapViewLights(void)
{
	int i, x, y, nRange;
	PCHARINFO pMyChar;

	pMyChar = g_aCharInfo[g_nMyCharID];
	for (i = 0; (i < g_pMapInfo->byLightCount) && (i < MAX_MAPLIGHT); i ++) {
		PMAPLIGHT pLight = &g_pMapInfo->aLight[i];

		nRange = min ((int)pLight->byRange, MAPLIGHT_RANGE_MAX);
		if (nRange <= 0) {
			continue;
		}
		if ((pLight->wX >= g_pMapInfo->nCX) || (pLight->wY >= g_pMapInfo->nCY)) {
			continue;
		}
		if (IsLightOtherRoom (pLight->wX, pLight->wY)) {
			continue;
		}
		x = (int)pLight->wX - (int)pMyChar->dwX;
		y = (int)pLight->wY - (int)pMyChar->dwY;
		/* 灯りが画面に届かない？ */
		if ((abs (x) > DRAW_PARTS_X + 1 + nRange) || (abs (y) > DRAW_PARTS_Y + 1 + nRange)) {
			continue;
		}
		s_nPartsLightX = pLight->wX;
		s_nPartsLightY = pLight->wY;
		s_nPartsLightRange = nRange;
		s_bLightIgnoreViewRange = TRUE;
		ZeroMemory (g_pMapDarkTmpPos, SCRMARTSSIZE);
		RenewMapDarkLightFlood (pLight->wX, pLight->wY, nRange);
		RenewMapDarkCorner (NULL);
		s_bLightIgnoreViewRange = FALSE;
	}
}


/* ========================================================================= */
void RenewMapDark(PCHARINFO pChar)
{
	if (g_nMyCharID < 0) {
		return;
	}

	if (pChar == NULL) {
		pChar = g_aCharInfo[g_nMyCharID];
	}
	/* 自分と違う部屋(隠す範囲)にいる人の灯りは見えない */
	if ((pChar != g_aCharInfo[g_nMyCharID]) && IsLightOtherRoom ((int)pChar->dwX, (int)pChar->dwY)) {
		return;
	}

	/* 見える範囲(視界)のマップは自分から見える所だけ(ほかの人の視界は使わない) */
	if (IsMapViewMode ()) {
		if (pChar != g_aCharInfo[g_nMyCharID]) {
			return;
		}
		ZeroMemory (g_pMapDarkTmpPos, SCRMARTSSIZE);
		RenewMapDarkWork (pChar, pChar->dwX, pChar->dwY, DRAW_PARTS_X);
		RenewMapDarkCorner (pChar);
		RenewMapViewLights ();
		RenewMapViewSeen ();
		return;
	}

	/* 暗闇表示ではない？ */
	if ((!(IsMapDarkFlg ())) && (GetMapLightLevel () == 0)) {
		return;
	}
	ZeroMemory (g_pMapDarkTmpPos, SCRMARTSSIZE);

	/* ほかの人の灯りは、自分から見えるマスだけ照らす */
	if (pChar != g_aCharInfo[g_nMyCharID]) {
		LightBeginSight ();
	}
	RenewMapDarkWork (pChar, pChar->dwX, pChar->dwY, DRAW_PARTS_X);
	RenewMapDarkCorner (pChar);
	if (pChar != g_aCharInfo[g_nMyCharID]) {
		LightEndSight ();
	}
	SaveLightMask (pChar, 0, 0);
}

/* ========================================================================= */
/* 関数名：RenewMySight														 */
/* 内容：自分から見えるマスを作る											 */
/*       自分の位置から通れるマスを伝って画面いっぱいまで広げる(明るさは	 */
/*       見ない)。壁・閉まった扉・隠す範囲の境目で止まる(そのマス自体は		 */
/*       見える)。壁は自分の側から見えるので、見える床の近く(2マス)の壁も	 */
/*       見えるマスにする(壁の天井・角の壁を照らせるように)					 */
/* ========================================================================= */
static void RenewMySight(void)
{
	enum { W = DRAW_PARTS_X * 2 + 3, H = DRAW_PARTS_Y * 2 + 3 };
	BYTE abyFloor[SCRMARTSSIZE];
	int anQ[SCRMARTSSIZE], nHead, nTail, i, x, y, mx, my, nPos, bx, by;
	PCHARINFO pMyChar;
	static const int anDX[4] = { 0, 0, -1, 1 }, anDY[4] = { -1, 1, 0, 0 };

	s_bMySight = FALSE;
	if (g_nMyCharID < 0) {
		return;
	}
	/* 壁で灯りが止まらないマップは全部見える。見える範囲(視界)のマップは別の作り */
	if (!IsSightBlock () || IsMapViewMode ()) {
		return;
	}
	pMyChar = g_aCharInfo[g_nMyCharID];
	ZeroMemory (s_abyMySight, sizeof (s_abyMySight));
	ZeroMemory (abyFloor, sizeof (abyFloor));

	nHead = nTail = 0;
	nPos = (1 + DRAW_PARTS_X) + W * (1 + DRAW_PARTS_Y);
	anQ[nTail ++] = nPos;
	s_abyMySight[nPos] = 1;
	while (nHead < nTail) {
		nPos = anQ[nHead ++];
		x = nPos % W;
		y = nPos / W;
		mx = (int)pMyChar->dwX + x - (1 + DRAW_PARTS_X);
		my = (int)pMyChar->dwY + y - (1 + DRAW_PARTS_Y);
		/* 自分の足元は壁でも先へ広げる */
		if (nHead > 1) {
			if (IsSightWall (mx, my)) {
				continue;
			}
			if (IsHideAreaCross ((int)pMyChar->dwX, (int)pMyChar->dwY, mx, my)) {
				continue;
			}
		}
		abyFloor[nPos] = 1;
		for (i = 0; i < 4; i ++) {
			bx = x + anDX[i];
			by = y + anDY[i];
			if ((bx < 0) || (by < 0) || (bx >= W) || (by >= H)) {
				continue;
			}
			if (s_abyMySight[bx + W * by]) {
				continue;
			}
			s_abyMySight[bx + W * by] = 1;
			anQ[nTail ++] = bx + W * by;
		}
	}

	/* 見える床の近く(2マス)の壁も見える */
	for (y = 0; y < H; y ++) {
		for (x = 0; x < W; x ++) {
			int dx, dy;
			BOOL bNear;

			nPos = x + W * y;
			if (s_abyMySight[nPos]) {
				continue;
			}
			mx = (int)pMyChar->dwX + x - (1 + DRAW_PARTS_X);
			my = (int)pMyChar->dwY + y - (1 + DRAW_PARTS_Y);
			if (!IsSightWall (mx, my)) {
				continue;
			}
			bNear = FALSE;
			for (dy = -2; (dy <= 2) && !bNear; dy ++) {
				for (dx = -2; dx <= 2; dx ++) {
					bx = x + dx;
					by = y + dy;
					if ((bx < 0) || (by < 0) || (bx >= W) || (by >= H)) {
						continue;
					}
					if (abyFloor[bx + W * by]) {
						bNear = TRUE;
						break;
					}
				}
			}
			if (bNear) {
				s_abyMySight[nPos] = 2;
			}
		}
	}
	s_bMySight = TRUE;
}

/* ほかの灯り(パーツ・光源・ほかの人)で照らす前の明るさを覚える */
static void LightBeginSight(void)
{
	if (!s_bMySight) {
		return;
	}
	CopyMemory (s_acLightSave, g_pMapDarkTmp, SCRMARTSSIZE);
}

/* 自分から見えないマスに足した明るさを戻し、照らせたマスからも外す */
static void LightEndSight(void)
{
	int i;

	if (!s_bMySight) {
		return;
	}
	for (i = 0; i < SCRMARTSSIZE; i ++) {
		if (s_abyMySight[i]) {
			continue;
		}
		g_pMapDarkTmp[i] = s_acLightSave[i];
		g_pMapDarkTmpPos[i] = 0;
	}
}

/* ========================================================================= */
/* 関数名：RenewMapDarkParts												 */
/* 内容：光るマップパーツ(たいまつ・かがり火など)で照らす					 */
/*       パーツの「灯りの範囲」が 1 以上なら、そのマスから範囲のマスまで	 */
/*       キャラの灯りと同じように照らす(壁や閉まった扉の向こうは暗いまま)	 */
/* ========================================================================= */
void RenewMapDarkParts(void)
{
	int x, y, mx, my;
	PCHARINFO pMyChar;

	if (g_nMyCharID < 0) {
		return;
	}
	/* 明るさレベルのある暗いマップだけ */
	if (GetMapLightLevel () == 0) {
		return;
	}
	if ((g_pMapInfo->pwMap == NULL) && (g_pMapInfo->byLightCount == 0)) {
		return;
	}
	pMyChar = g_aCharInfo[g_nMyCharID];

	/* 画面の外にある灯りでも、照らす範囲が画面に入っていれば使う */
	for (y = -(DRAW_PARTS_Y + 1 + MAPLIGHT_RANGE_MAX); y <= DRAW_PARTS_Y + 1 + MAPLIGHT_RANGE_MAX; y ++) {
		my = (int)pMyChar->dwY + y;
		if ((my < 0) || (my >= g_pMapInfo->nCY)) {
			continue;
		}
		for (x = -(DRAW_PARTS_X + 1 + MAPLIGHT_RANGE_MAX); x <= DRAW_PARTS_X + 1 + MAPLIGHT_RANGE_MAX; x ++) {
			int nRange;

			mx = (int)pMyChar->dwX + x;
			if ((mx < 0) || (mx >= g_pMapInfo->nCX)) {
				continue;
			}
			nRange = GetMapPosLight (mx, my, NULL, NULL);
			if (nRange == 0) {
				continue;
			}
			if (IsLightOtherRoom (mx, my)) {
				continue;
			}
			s_nPartsLightX = mx;
			s_nPartsLightY = my;
			s_nPartsLightRange = nRange;
			/* 灯りが画面に届かない？ */
			if ((abs (x) > DRAW_PARTS_X + 1 + nRange) || (abs (y) > DRAW_PARTS_Y + 1 + nRange)) {
				continue;
			}
			ZeroMemory (g_pMapDarkTmpPos, SCRMARTSSIZE);
			/* 壁の向こうの部屋の灯りは見えない(照らしたマスのうち自分から見えるマスだけ明るくする。
			   灯りの位置で決めると、出入口の1歩外のたいまつの光がもれてこなくなる) */
			LightBeginSight ();
			RenewMapDarkLightFlood (mx, my, nRange);
			RenewMapDarkCorner (NULL);
			LightEndSight ();
			SaveLightMask (NULL, mx, my);
		}
	}
}

/* ========================================================================= */
/* 関数名：IsLightOtherRoom													 */
/* 内容：マス(x,y)の灯りが自分と違う部屋(「明るく壁で隠す」範囲)にあるか	 */
/*       部屋の中の灯りは外から見えない・外の灯りは部屋の中から見えない		 */
/*       (範囲の外どうしは同じ部屋あつかい)									 */
/* ========================================================================= */
BOOL IsLightOtherRoom(int x, int y)
{
	PCHARINFO pMyChar;

	if ((g_nMyCharID < 0) || !IsMapHasHideArea ()) {
		return FALSE;
	}
	pMyChar = g_aCharInfo[g_nMyCharID];
	return (GetMapHideAreaNo (g_pMapInfo, x, y) != GetMapHideAreaNo (g_pMapInfo, pMyChar->dwX, pMyChar->dwY));
}

/* ========================================================================= */
/* 関数名：RenewMapDarkLightFlood											 */
/* 内容：灯り(パーツ・光源)の位置から、通れるマスを伝って照らす			 */
/*       灯りが画面の外にあっても、画面の外のマスを通って画面の中まで届く	 */
/*       (壁で止まる・範囲のマスまで、は RenewMapDarkWork と同じ)			 */
/* ========================================================================= */
static void RenewMapDarkLightFlood(int mx, int my, int nRange)
{
	/* 丸い灯りが少しでもかかるマス(範囲+2マス)まで照らす(IsInLightCircle) */
	enum { W = (MAPLIGHT_RANGE_MAX + 2) * 2 + 1 };
	BYTE abyDone[W * W];
	int anQX[W * W], anQY[W * W];
	int nHead, nTail, i, nSize;
	PCHARINFO pMyChar;
	static const int anDX[4] = { 0, 0, -1, 1 }, anDY[4] = { -1, 1, 0, 0 };

	nRange = min (nRange, MAPLIGHT_RANGE_MAX) + 2;
	nSize = nRange * 2 + 1;
	ZeroMemory (abyDone, sizeof (abyDone));
	pMyChar = g_aCharInfo[g_nMyCharID];

	nHead = nTail = 0;
	anQX[nTail] = mx;
	anQY[nTail] = my;
	nTail ++;
	abyDone[nRange + nRange * nSize] = 1;

	while (nHead < nTail) {
		int x, y, dx, dy, nTmp, nPos;
		BOOL bWall;

		x = anQX[nHead];
		y = anQY[nHead];
		nHead ++;

		/* 見える範囲(視界)の外？ */
		if (!IsInViewRange (x, y)) {
			continue;
		}
		nTmp = GetMapDarkLevel (NULL, x, y);
		if (nTmp <= 1) {
			continue;
		}
		/* 壁(灯りのマス自身は壁に付いたたいまつでも照らす) */
		bWall = FALSE;
		/* 灯りのすぐ下のマスも、ふさがっていても越えて照らす
		   (壁のたいまつの前に棚などが置いてあると、部屋が照らされなかった) */
		if (((x != mx) || (y != my)) && ((x != mx) || (y != my + 1)) && IsSightBlock ()) {
			bWall = IsSightWall (x, y);
		}
		/* 隠す範囲の境目を越えたマスは照らすが、その先へは広げない */
		if (!bWall && IsHideAreaCross (mx, my, x, y)) {
			bWall = TRUE;
		}

		/* 画面の中なら明るさを足す */
		dx = x - (int)pMyChar->dwX;
		dy = y - (int)pMyChar->dwY;
		if ((abs (dx) <= DRAW_PARTS_X + 1) && (abs (dy) <= DRAW_PARTS_Y + 1)) {
			nPos = (1 + DRAW_PARTS_X + dx) + ((DRAW_PARTS_X * 2 + 3) * (1 + DRAW_PARTS_Y + dy));
			if (g_pMapDarkTmpPos[nPos] == 0) {
				if (g_pMapDarkTmp[nPos] + nTmp > 100) {
					nTmp = 100 - g_pMapDarkTmp[nPos];
				}
				g_pMapDarkTmp[nPos] += (char)nTmp;
			}
			/* 灯りが通ったマスは 2 (斜め隣の壁を照らす目印) */
			g_pMapDarkTmpPos[nPos] = bWall ? 1 : 2;
		}
		if (bWall) {
			continue;
		}

		for (i = 0; i < 4; i ++) {
			int nx = x + anDX[i], ny = y + anDY[i];
			int bx = nx - mx + nRange, by = ny - my + nRange;
			if ((bx < 0) || (by < 0) || (bx >= nSize) || (by >= nSize)) {
				continue;
			}
			if ((nx < 0) || (ny < 0) || (nx >= g_pMapInfo->nCX) || (ny >= g_pMapInfo->nCY)) {
				continue;
			}
			if (abyDone[bx + by * nSize]) {
				continue;
			}
			abyDone[bx + by * nSize] = 1;
			anQX[nTail] = nx;
			anQY[nTail] = ny;
			nTail ++;
		}
	}
}

/* ========================================================================= */
/* 関数名：GetMapPosLight													 */
/* 内容：マス(mx,my)の灯りの範囲(光るパーツとマップの光源の大きい方。0=無し) */
/*       光るパーツの範囲はマップの上書き表(aPartsLight)があればそちらを使う */
/*       pbyPower・pbyFlg に強さ(%)とフラグ(マップの光源のもの)を返す		 */
/* ========================================================================= */
int GetMapPosLight(int mx, int my, BYTE *pbyPower, BYTE *pbyFlg)
{
	int i, nRange;

	nRange = 0;
	if (pbyPower) {
		*pbyPower = 100;
	}
	if (pbyFlg) {
		*pbyFlg = 0;
	}
	if ((mx < 0) || (my < 0) || (mx >= g_pMapInfo->nCX) || (my >= g_pMapInfo->nCY)) {
		return 0;
	}
	if (g_pMapInfo->pwMap && g_pMapPartsInfo) {
		WORD wMap = g_pMapInfo->pwMap[mx + my * g_pMapInfo->nCX];
		if (wMap < g_wCountMapParts) {
			nRange = g_pMapPartsInfo[wMap].byLight;
			/* このマップだけの上書き（0=このマップでは光らない） */
			for (i = 0; (i < g_pMapInfo->byPartsLightCount) && (i < MAX_MAPPARTSLIGHT); i ++) {
				if (g_pMapInfo->aPartsLight[i].wParts == wMap) {
					nRange = min ((int)g_pMapInfo->aPartsLight[i].byLight, (int)MAPLIGHT_RANGE_MAX);
					break;
				}
			}
		}
	}
	for (i = 0; (i < g_pMapInfo->byLightCount) && (i < MAX_MAPLIGHT); i ++) {
		PMAPLIGHT pLight = &g_pMapInfo->aLight[i];
		if ((pLight->wX == mx) && (pLight->wY == my)) {
			nRange = max (nRange, (int)pLight->byRange);
			if (pbyPower && pLight->byPower) {
				*pbyPower = min (pLight->byPower, 100);
			}
			if (pbyFlg) {
				*pbyFlg = pLight->byFlg;
			}
		}
	}
	return min (nRange, DRAW_PARTS_X);
}

/* ========================================================================= */
/* 丸い灯りと見えるマス														 */
/*   見えるマスは灯りから縦横斜め同じ距離(四角)で決めていたので、			 */
/*   DrawMapLight の丸い灯りが四角の辺で平らに切れてカクカクに見えた。		 */
/*   丸い灯りが少しでもかかるマスも見えるマスにして、丸を最後まで描く		 */
/* ========================================================================= */
#define LIGHTCIRCLE_FLICKER_CHAR	1.07f		/* キャラの灯りのゆらめきで一番大きくなる時(DrawMapLight) */
#define LIGHTCIRCLE_FLICKER_PARTS	1.07f		/* パーツ・光源の灯りのゆらめきで一番大きくなる時(DrawMapLight) */

/* 灯りの中心からずれたマス(dx,dy)に半径 fR マスの丸い灯りが少しでもかかるか
   (マスの中で灯りに一番近い所までの距離で比べる) */
static BOOL IsInLightCircle(int dx, int dy, float fR)
{
	float fX, fY;

	fX = max (0.0f, (float)abs (dx) - 0.5f);
	fY = max (0.0f, (float)abs (dy) - 0.5f);
	return ((fX * fX + fY * fY) < fR * fR) ? TRUE : FALSE;
}

/* ========================================================================= */
/* 関数名：GetCharLightTiles												 */
/* 内容：キャラの丸い灯りの半径(マス。ゆらめき無し)							 */
/*       0 なら暗くならない(灯りが強くて全部見える)							 */
/*       灯りの半径は 100 / (マップの暗さ - 明かりの強さ) なので、暗いマップ	 */
/*       ほど明かりの道具の差が小さかった(暗黒の道は暗さ 50 でランタン 11 だと	 */
/*       2.2 マス → 2.8 マス)。明かりを持っている時は、持っていない時より		 */
/*       最低でも LIGHTITEM_ADD_MIN マス広く照らす								 */
/*       明かり無しは昔の見え方に合わせて1マス小さくする(LIGHT_NONE_SUB)		 */
/* ========================================================================= */
#define LIGHTITEM_ADD_MIN	2.5f		/* 明かりの道具・特技で最低これだけ灯りを広げる(マス) */
#define LIGHT_NONE_SUB		1.0f		/* 明かり無しの丸を小さくする量(マス)。昔のマス単位の暗さでは見えるのが 100/暗さ 未満の距離までだったのに、丸がかかるマスも見えるようにしたので約1マス広く見えていた */
#define LIGHT_NONE_MIN		1.2f		/* 明かり無しの丸の最小(マス) */

float GetCharLightTiles(PCHARINFO pChar)
{
	int nMap, nLevel;
	float fR, fBase;

	nMap = GetMapLightLevel ();
	nLevel = nMap - pChar->byLightLevel;
	if (nLevel <= 0) {
		return 0.0f;			/* 暗くならない(もともと全部見える) */
	}
	fBase = 100.0f / nMap + 0.2f;		/* 明かり無しの丸(昔の計算) */
	if (pChar->byLightLevel == 0) {
		return max (LIGHT_NONE_MIN, fBase - LIGHT_NONE_SUB);
	}
	fR = 100.0f / nLevel + 0.2f;
	return max (fR, fBase + LIGHTITEM_ADD_MIN);
}

/* キャラの丸い灯りの半径(マス。DrawMapLight と同じ計算。0=照らさない) */
static float GetCharLightRadius(PCHARINFO pChar)
{
	if (pChar == g_aCharInfo[g_nMyCharID]) {
		if ((g_pMapInfo->byFlg & MAPFLG_NOCHARLIGHT) && (pChar->byLightLevel == 0)) {
			return 1.2f;		/* 足元がうっすら見えるだけ(ゆらめかない) */
		}
	} else if (pChar->byLightLevel == 0) {
		return 0.0f;			/* ほかの人は灯りを持っている時だけ */
	}
	return GetCharLightTiles (pChar) * LIGHTCIRCLE_FLICKER_CHAR;
}

/* ========================================================================= */
/* 関数名：GetMapDarkLevel													 */
/* 内容：灯り(pChar)から見たマス(x,y)の明るさを取得							 */
/*       1 以下なら暗くて見えない											 */
/* ========================================================================= */
int GetMapDarkLevel(PCHARINFO pChar, int x, int y)
{
	int nTmp, nLevel;
	PCHARINFO pMyChar = g_aCharInfo[g_nMyCharID];

	nTmp = 100;
	/* 「明るく壁で隠す」範囲の中にいる時は範囲の外は見えない(外の光源で照らされていても)。
	   境目を越えた灯りは IsHideAreaCross で1マス目(境目の壁・カーテン・扉)で止める */
	if (IsMapHasHideArea ()) {
		int nHere;

		nHere = GetMapHideAreaNo (g_pMapInfo, x, y);
		if (IsMapHideArea () && (nHere != GetMapHideAreaNo (g_pMapInfo, pMyChar->dwX, pMyChar->dwY))) {
			return 1;
		}
	}
	/* 光るマップパーツ？(範囲のマスまで見え、その先は暗い) */
	if (pChar == NULL) {
		nLevel = max (abs (x - s_nPartsLightX), abs (y - s_nPartsLightY));
		nTmp = 100 - 100 * nLevel / (s_nPartsLightRange + 1);
		nTmp = max (1, nTmp);
		nTmp = min (100, nTmp);
		/* 丸い灯りが少しでもかかるマスは見えるようにする(DrawMapLight と同じ半径) */
		if ((nTmp <= 1) && GetMapLightLevel () &&
			IsInLightCircle (x - s_nPartsLightX, y - s_nPartsLightY, (s_nPartsLightRange + 1 + 0.2f) * LIGHTCIRCLE_FLICKER_PARTS)) {
			nTmp = 2;
		}
		return nTmp;
	}
	if (GetMapLightLevel ()) {
		nLevel = max (abs (x - (int)pChar->dwX), abs (y - (int)pChar->dwY));
		if (pChar != pMyChar) {
			nTmp = 0;
		} else if (g_pMapInfo->byFlg & MAPFLG_NOCHARLIGHT) {
			nTmp = (nLevel == 0) ? 60 : 0;	/* キャラの灯り無しのマップでは自分の足元だけ見える */
		} else {
			nTmp = 100 - GetMapLightLevel () * nLevel;
		}
		if (pChar->byLightLevel) {
			nTmp = 100 - (GetMapLightLevel () - pChar->byLightLevel) * nLevel;
		}
		nTmp = max (1, nTmp);
		nTmp = min (100, nTmp);
		/* 丸い灯りが少しでもかかるマスは見えるようにする(DrawMapLight と同じ半径) */
		if (nTmp <= 1) {
			float fR = GetCharLightRadius (pChar);
			if ((fR > 0.0f) && IsInLightCircle (x - (int)pChar->dwX, y - (int)pChar->dwY, fR)) {
				nTmp = 2;
			}
		}
	}
	return nTmp;
}

/* 壁をたどって照らす時、その壁(表の bx,by・マップの mx,my)が
   「灯りの丸の中なのに灯りが届いていない床(閉まった扉の向こうの通路など)」の方に近ければ TRUE。
   灯りの届いた床と同じ近さなら照らす(部屋の壁はそのまま見せる)。
   見ない所(3マスより遠く)に暗い床が無ければ照らす。表の外の床は暗い床として数える */
#define TRACEWALL_DARK_RANGE	(3)									/* 壁をたどる時に暗い床を探すマス数 */
static BOOL IsTraceWallNearDarkFloor(PCHARINFO pChar, int bx, int by, int mx, int my)
{
	int dx, dy, nx, ny, nWidth, nDist, nLit, nDark, i, nLitCnt, nDarkCnt;
	int anLitCnt[TRACEWALL_DARK_RANGE + 1], anDarkCnt[TRACEWALL_DARK_RANGE + 1];

	/* 「ぶつかる(音無し)」のマス(水面・何も無い所など)は低い物が多いので、
	   向こうの床が暗くても照らす(島のまわりの水が黒い影になっていた) */
	if ((mx >= 0) && (mx < g_pMapInfo->nCX) && (my >= 0) && (my < g_pMapInfo->nCY)) {
		int nPartsID = g_pMapInfo->pwMap[mx + my * g_pMapInfo->nCX];
		if ((nPartsID < g_wCountMapParts) && (g_pMapPartsInfo[nPartsID].byHitType == PARTSHIT_BLOCK2)) {
			return FALSE;
		}
	}

	nWidth = DRAW_PARTS_X * 2 + 3;
	nLit = nDark = TRACEWALL_DARK_RANGE + 1;
	ZeroMemory (anLitCnt, sizeof (anLitCnt));
	ZeroMemory (anDarkCnt, sizeof (anDarkCnt));
	for (dy = -TRACEWALL_DARK_RANGE; dy <= TRACEWALL_DARK_RANGE; dy ++) {
		for (dx = -TRACEWALL_DARK_RANGE; dx <= TRACEWALL_DARK_RANGE; dx ++) {
			nx = bx + dx;
			ny = by + dy;
			nDist = max (abs (dx), abs (dy));
			if (IsSightWall (mx + dx, my + dy)) {
				continue;
			}
			/* 表の外(灯りを広げていない所)の床は、灯りの丸の中なら暗い床として数える。
			   数えないと、1歩動いて扉の向こうの床が表に入ったとたん壁が消えていた */
			if ((nx < 0) || (nx >= nWidth) || (ny < 0) || (ny >= DRAW_PARTS_Y * 2 + 3)) {
				if (GetMapDarkLevel (pChar, mx + dx, my + dy) > 1) {
					nDark = min (nDark, nDist);
					anDarkCnt[nDist] ++;
				}
				continue;
			}
			if (g_pMapDarkTmpPos[nx + nWidth * ny] == 2) {
				nLit = min (nLit, nDist);
				anLitCnt[nDist] ++;
			} else if (g_pMapDarkTmpPos[nx + nWidth * ny] == 0) {
				/* 灯りの丸の外で暗いだけの床は数えない */
				if (GetMapDarkLevel (pChar, mx + dx, my + dy) > 1) {
					nDark = min (nDark, nDist);
					anDarkCnt[nDist] ++;
				}
			}
		}
	}
	if (nDark != nLit) {
		return (nDark < nLit) ? TRUE : FALSE;
	}
	if (nDark > TRACEWALL_DARK_RANGE) {
		return FALSE;
	}
	/* 同じ近さなら、その近さまでの明るい床と暗い床の数を比べて多い方に合わせる。
	   (扉の2マス横の壁が、部屋の中からは見え、扉の外からは出っ張りに見えていた) */
	for (i = 0, nLitCnt = nDarkCnt = 0; i <= nDark; i ++) {
		nLitCnt += anLitCnt[i];
		nDarkCnt += anDarkCnt[i];
	}
	return (nDarkCnt > nLitCnt) ? TRUE : FALSE;
}

/* ========================================================================= */
/* 関数名：RenewMapDarkCorner												 */
/* 内容：灯りの角の壁を照らす												 */
/*       灯りは通れるマスを伝って広がるので、斜めにある壁の角や				 */
/*       灯りの四隅の壁が真っ黒になり、壁の続きが見えなかった。				 */
/*       灯りが通ったマスの斜め隣までは照らして、壁の形が分かるようにする	 */
/* ========================================================================= */
void RenewMapDarkCorner(PCHARINFO pChar)
{
	int x, y, dx, dy, mx, my, nPos, nTmp, nWidth;
	PCHARINFO pMyChar;
	BOOL bLight;
	char abyAdd[SCRMARTSSIZE];

	/* 壁で灯りが止まるのは暗闇マップ・見える範囲(視界)のマップだけ。
	   「明るく壁で隠す」範囲があるマップは、範囲の境目で灯りが止まるので角も照らす */
	if (!(IsSightBlock ()) && !IsMapHasHideArea ()) {
		return;
	}

	pMyChar = g_aCharInfo[g_nMyCharID];
	nWidth = DRAW_PARTS_X * 2 + 3;
	ZeroMemory (abyAdd, sizeof (abyAdd));

	/* 画面の端の1マス(歩いてずれる時に見える所)も照らす */
	for (y = 0; y < DRAW_PARTS_Y * 2 + 3; y ++) {
		for (x = 0; x < nWidth; x ++) {
			nPos = x + nWidth * y;
			/* もう照らしたマス？ */
			if (g_pMapDarkTmpPos[nPos]) {
				continue;
			}
			/* 灯りが通ったマス(2)の斜め隣か調べる */
			bLight = FALSE;
			for (dy = -1; (dy <= 1) && (bLight == FALSE); dy ++) {
				for (dx = -1; dx <= 1; dx ++) {
					if ((x + dx < 0) || (x + dx >= nWidth) || (y + dy < 0) || (y + dy >= DRAW_PARTS_Y * 2 + 3)) {
						continue;
					}
					if (g_pMapDarkTmpPos[(x + dx) + nWidth * (y + dy)] == 2) {
						bLight = TRUE;
						break;
					}
				}
			}
			if (bLight == FALSE) {
				continue;
			}
			mx = (int)pMyChar->dwX + x - (1 + DRAW_PARTS_X);
			my = (int)pMyChar->dwY + y - (1 + DRAW_PARTS_Y);
			if (!IsInViewRange (mx, my)) {
				continue;
			}
			nTmp = GetMapDarkLevel (pChar, mx, my);
			if (GetMapLightLevel () && (nTmp <= 1)) {
				continue;
			}
			abyAdd[nPos] = (char)nTmp;
		}
	}

	/* 照らした結果を足す(足しながらだと照らした範囲が広がってしまうので後で) */
	for (nPos = 0; nPos < SCRMARTSSIZE; nPos ++) {
		if (abyAdd[nPos] == 0) {
			continue;
		}
		nTmp = abyAdd[nPos];
		if (g_pMapDarkTmp[nPos] + nTmp > 100) {
			nTmp = 100 - g_pMapDarkTmp[nPos];
		}
		g_pMapDarkTmp[nPos] += (char)nTmp;
		g_pMapDarkTmpPos[nPos] = 1;
	}

	/* 壁は「上のマス=天井・下のマス=側面」の縦2マスで描かれていることが多い。
	   灯りは側面(下)で止まるので天井(上)が真っ黒になり不自然だった。
	   灯りが当たった壁(斜めの角として照らした壁も)のすぐ上も壁なら、その1マスだけ照らす */
	ZeroMemory (abyAdd, sizeof (abyAdd));
	for (y = 1; y < DRAW_PARTS_Y * 2 + 3; y ++) {
		for (x = 0; x < nWidth; x ++) {
			int nPosUp;

			nPos = x + nWidth * y;
			/* 照らしていないマス・灯りが通った(壁ではない)マス？ */
			if ((g_pMapDarkTmpPos[nPos] == 0) || (g_pMapDarkTmpPos[nPos] == 2)) {
				continue;
			}
			nPosUp = nPos - nWidth;
			if (g_pMapDarkTmpPos[nPosUp]) {
				continue;
			}
			mx = (int)pMyChar->dwX + x - (1 + DRAW_PARTS_X);
			my = (int)pMyChar->dwY + y - (1 + DRAW_PARTS_Y);
			/* 自分が壁で、上も壁の時だけ */
			if (!IsSightWall (mx, my) || !IsSightWall (mx, my - 1)) {
				continue;
			}
			if (!IsInViewRange (mx, my - 1)) {
				continue;
			}
			/* 天井の向こうが閉まった扉の先の暗い床なら照らさない
			   (扉の横の壁の上が出っ張りのように見えていた) */
			if (GetMapLightLevel () && IsTraceWallNearDarkFloor (pChar, x, y - 1, mx, my - 1)) {
				continue;
			}
			nTmp = GetMapDarkLevel (pChar, mx, my - 1);
			if (GetMapLightLevel () && (nTmp <= 1)) {
				continue;
			}
			abyAdd[nPosUp] = (char)nTmp;
		}
	}
	for (nPos = 0; nPos < SCRMARTSSIZE; nPos ++) {
		if (abyAdd[nPos] == 0) {
			continue;
		}
		nTmp = abyAdd[nPos];
		if (g_pMapDarkTmp[nPos] + nTmp > 100) {
			nTmp = 100 - g_pMapDarkTmp[nPos];
		}
		g_pMapDarkTmp[nPos] += (char)nTmp;
		g_pMapDarkTmpPos[nPos] = 1;
	}

	/* 照らした壁につながっている壁(縦横)も、丸い灯りの中なら照らす。
	   灯りは壁で止まるので、壁の続き(壁の1マス下・柵の先など)が黒く途切れて見えていた。
	   壁の中だけをたどるので、壁の向こうの床は見えないまま */
	if (GetMapLightLevel ()) {
		int anQ[SCRMARTSSIZE], nHead, nTail, i, nFromX, nFromY;
		static const int anDX[4] = { 0, 0, -1, 1 }, anDY[4] = { -1, 1, 0, 0 };

		if (pChar) {
			nFromX = (int)pChar->dwX;
			nFromY = (int)pChar->dwY;
		} else {
			nFromX = s_nPartsLightX;
			nFromY = s_nPartsLightY;
		}
		nHead = nTail = 0;
		for (nPos = 0; nPos < SCRMARTSSIZE; nPos ++) {
			if (g_pMapDarkTmpPos[nPos] == 1) {
				anQ[nTail ++] = nPos;
			}
		}
		while (nHead < nTail) {
			nPos = anQ[nHead ++];
			x = nPos % nWidth;
			y = nPos / nWidth;
			mx = (int)pMyChar->dwX + x - (1 + DRAW_PARTS_X);
			my = (int)pMyChar->dwY + y - (1 + DRAW_PARTS_Y);
			/* たどるのは壁からだけ(カーテンや扉の向こうへは行かない) */
			if (!IsSightWall (mx, my)) {
				continue;
			}
			for (i = 0; i < 4; i ++) {
				int nx = x + anDX[i], ny = y + anDY[i], nPosNext;

				if ((nx < 0) || (nx >= nWidth) || (ny < 0) || (ny >= DRAW_PARTS_Y * 2 + 3)) {
					continue;
				}
				nPosNext = nx + nWidth * ny;
				if (g_pMapDarkTmpPos[nPosNext]) {
					continue;
				}
				if (!IsSightWall (mx + anDX[i], my + anDY[i])) {
					continue;
				}
				if (IsHideAreaCross (nFromX, nFromY, mx + anDX[i], my + anDY[i])) {
					continue;
				}
				/* 閉まった扉の向こうの通路の壁のように、灯りの届かない床の方に近い壁は照らさない
				   (壁だけ見えて床が真っ黒な通路になっていた) */
				if (IsTraceWallNearDarkFloor (pChar, nx, ny, mx + anDX[i], my + anDY[i])) {
					continue;
				}
				nTmp = GetMapDarkLevel (pChar, mx + anDX[i], my + anDY[i]);
				if (nTmp <= 1) {
					continue;
				}
				if (g_pMapDarkTmp[nPosNext] + nTmp > 100) {
					nTmp = 100 - g_pMapDarkTmp[nPosNext];
				}
				g_pMapDarkTmp[nPosNext] += (char)nTmp;
				g_pMapDarkTmpPos[nPosNext] = 1;
				anQ[nTail ++] = nPosNext;
			}
		}
	}
}

/* ========================================================================= */
/* 関数名：RenewMapDarkWork													 */
/* 内容：暗闇描画情報を更新処理												 */
/* 日付：2004/10/08															 */
/* ========================================================================= */
void RenewMapDarkWork(PCHARINFO pChar, int x, int y, int nCount)
{
	/* 通れるマスを伝って広がる灯り。
	   昔は伝う歩数を nCount(7歩)までにしていたので、杭や柵をぐるっと回りこむ道の先は
	   丸い灯りの中でも届かず、その先の壁が黒いままだった。
	   歩数では止めず、灯りが届かなくなる所(明るさ 1)・壁・画面の外で止める */
	enum { W = DRAW_PARTS_X * 2 + 3 };
	BYTE abyDone[SCRMARTSSIZE];
	int anQX[SCRMARTSSIZE], anQY[SCRMARTSSIZE];
	int nHead, nTail, i;
	PCHARINFO pMyChar;
	static const int anDX[4] = { 0, 0, -1, 1 }, anDY[4] = { -1, 1, 0, 0 };

	if (nCount <= 0) {
		return;
	}
	pMyChar = g_aCharInfo[g_nMyCharID];
	ZeroMemory (abyDone, sizeof (abyDone));

	nHead = nTail = 0;
	/* 画面の端の1マス(歩いてずれる時に見える所)まで */
	if ((abs ((int)pMyChar->dwX - x) > DRAW_PARTS_X + 1) ||
		(abs ((int)pMyChar->dwY - y) > DRAW_PARTS_Y + 1)) {
		return;
	}
	anQX[nTail] = x;
	anQY[nTail] = y;
	nTail ++;
	abyDone[(1 + DRAW_PARTS_X + (x - (int)pMyChar->dwX)) + W * (1 + DRAW_PARTS_Y + (y - (int)pMyChar->dwY))] = 1;

	while (nHead < nTail) {
		BOOL bResult, bStart;
		int nTmp, nPos, nMapDarkTmpPos, cx, cy;

		cx = anQX[nHead];
		cy = anQY[nHead];
		bStart = (nHead == 0);
		nHead ++;

		/* 見える範囲(視界)の外？ */
		if (!IsInViewRange (cx, cy)) {
			continue;
		}
		nTmp = GetMapDarkLevel (pChar, cx, cy);
		if (GetMapLightLevel () && (nTmp == 1)) {
			continue;
		}

		nPos = (1 + DRAW_PARTS_X + (cx - (int)pMyChar->dwX)) + (W * (1 + DRAW_PARTS_Y + (cy - (int)pMyChar->dwY)));
		nMapDarkTmpPos = g_pMapDarkTmpPos[nPos];

		if (g_pMapDarkTmp[nPos] + (char)nTmp > 100) {
			nTmp = 100 - g_pMapDarkTmp[nPos];
		}

		bResult = TRUE;
		/* 灯りの元のマスは壁でも照らして広げる */
		if (!bStart && (IsSightBlock ())) {
			bResult = !IsSightWall (cx, cy);
		}
		/* 隠す範囲の境目を越えたマスは照らすが、その先へは広げない */
		if (bResult && IsHideAreaCross ((int)pChar->dwX, (int)pChar->dwY, cx, cy)) {
			bResult = FALSE;
		}
		if (bResult == FALSE) {
			if (nMapDarkTmpPos == 0) {
				g_pMapDarkTmp[nPos] += nTmp;
			}
			g_pMapDarkTmpPos[nPos] = 1;
			continue;
		}

		if (g_pMapDarkTmp[nPos] < 0) {
			g_pMapDarkTmp[nPos] = 1;
			continue;
		}

		if (nMapDarkTmpPos == 0) {
			g_pMapDarkTmp[nPos] += (char)nTmp;
		}

		/* 灯りが通ったマスは 2 (斜め隣の壁を照らす目印) */
		g_pMapDarkTmpPos[nPos] = 2;

		for (i = 0; i < 4; i ++) {
			int nx = cx + anDX[i], ny = cy + anDY[i], bx, by;

			bx = 1 + DRAW_PARTS_X + (nx - (int)pMyChar->dwX);
			by = 1 + DRAW_PARTS_Y + (ny - (int)pMyChar->dwY);
			if ((bx < 0) || (by < 0) || (bx >= W) || (by >= DRAW_PARTS_Y * 2 + 3)) {
				continue;
			}
			if (abyDone[bx + W * by]) {
				continue;
			}
			abyDone[bx + W * by] = 1;
			anQX[nTail] = nx;
			anQY[nTail] = ny;
			nTail ++;
		}
	}
}

/* ========================================================================= */
/* 関数名：CheckEquUserInfo													 */
/* 内容：装備職業情報にあるか判定											 */
/* 日付：2004/07/17															 */
/* ========================================================================= */
BOOL CheckEquUserInfo(WORD wNo, BYTE byJobID)
{
	BOOL bRet;
	int i, nCount;
	PEQUUSERINFO pInfo;

	bRet = FALSE;
	if (wNo >= g_aEquUserInfo.GetSize ()) {
		goto Exit;
	}

	pInfo = g_aEquUserInfo[wNo];
	nCount = pInfo->byCount;

	for (i = 0; i < nCount; i ++) {
		if (pInfo->paJobIDTbl[i] == byJobID) {
			break;
		}
	}

	/* 見つからなかった？ */
	if (i >= nCount) {
		goto Exit;
	}

	bRet = TRUE;
Exit:
	return bRet;
}

/* ========================================================================= */
/* 関数名：CheckItemSexDistinction											 */
/* 内容：性別による使えるかチェック											 */
/* 日付：2004/07/18															 */
/* ========================================================================= */
BOOL CheckItemSexDistinction(PITEMINFO pItem, PCHARINFO pChar)
{
	BOOL bRet;

	bRet = FALSE;
	if (pItem->bySexDistinction == SEXDISTINCTION_ALL) {
		bRet = TRUE;

	/* 女性？ */
	} else if (pChar->bySaveFlg & CHARINFOSAVEFLG_FEMALE) {
		if (pItem->bySexDistinction == SEXDISTINCTION_FEMALE) {
			bRet = TRUE;
		}

	/* 男性 */
	} else {
		if (pItem->bySexDistinction == SEXDISTINCTION_MALE) {
			bRet = TRUE;
		}
	}

	return bRet;
}

/* ========================================================================= */
/* 関数名：CheckCharBlock													 */
/* 内容：キャラのぶつかり判定												 */
/* 日付：2003/10/11															 */
/* ========================================================================= */
BOOL CheckCharBlock(DWORD dwX, DWORD dwY)
{
	BYTE byHitType;
	int nPartsID, nX, nY;
	PMAPINFO pMap;
	PMAPPARTSINFO pInfo;

	nX = (int)dwX;
	nY = (int)dwY;

	pMap = g_pMapInfo;
	if ((nX < 0) || (nX >= pMap->nCX) || (nY < 0) || (nY >= pMap->nCY)) {
		return FALSE;
	}

	nPartsID = pMap->pwMap[nX + nY * pMap->nCX];
	if (nPartsID >= g_wCountMapParts) {
		return FALSE;
	}

	pInfo = &g_pMapPartsInfo[nPartsID];
	byHitType = pInfo->byHitType;

	switch (byHitType) {
	case PARTSHIT_BLOCK1:
	case PARTSHIT_HIDE2:
	case PARTSHIT_HIDE4:
	case PARTSHIT_HIDE6:
	case PARTSHIT_COUNTER:
	case PARTSHIT_BLOCK2:
		return FALSE;
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：IsSightWall														 */
/* 内容：灯りを止めるマス？(ぶつかるマスのうちカウンターは灯りを通す)		 */
/* 日付：2026/11/09															 */
/* ========================================================================= */
BOOL IsSightWall(int x, int y)
{
	int nPartsID;
	PMAPINFO pMap;

	if (CheckCharBlock ((DWORD)x, (DWORD)y)) {
		return FALSE;
	}
	pMap = g_pMapInfo;
	if ((x < 0) || (x >= pMap->nCX) || (y < 0) || (y >= pMap->nCY)) {
		return TRUE;
	}
	nPartsID = pMap->pwMap[x + y * pMap->nCX];
	if (nPartsID >= g_wCountMapParts) {
		return TRUE;
	}
	/* カウンターと「低い」パーツは低い物なので灯りが越えていく */
	if ((g_pMapPartsInfo[nPartsID].byHitType == PARTSHIT_COUNTER) || g_pMapPartsInfo[nPartsID].byLow) {
		return FALSE;
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：CheckCharBlockPC													 */
/* 内容：キャラのキャラとのぶつかり判定										 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
int CheckCharBlockPC(DWORD dwX, DWORD dwY)
{
	int i, nCount;

	nCount = g_aCharInfo.GetSize ();

	for (i = 0; i < nCount; i ++) {
		PCHARINFO pCharTmp = g_aCharInfo[i];
		/* キャラと重なる？ */
		if ((pCharTmp->dwX == dwX) && (pCharTmp->dwY == dwY)) {
			return (int)pCharTmp->dwTblID;
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：CheckBlockEventFront												 */
/* 内容：1歩前にイベントがあるか判定										 */
/* 日付：2005/03/13															 */
/* 戻り値：TRUE:イベントあり FALSE:イベント無し								 */
/* ========================================================================= */
BOOL CheckBlockEventFront(PCHARINFO pChar, int x, int y, BYTE byDirection)
{
	BOOL bRet;
	int xTmp, yTmp;

	bRet = FALSE;

	xTmp = x + anPosAddTblX[byDirection];
	yTmp = y + anPosAddTblY[byDirection];

	/* はみ出しチェック */
	if ((xTmp < 0) || (xTmp >= g_pMapInfo->nCX) ||
		(yTmp < 0) || (yTmp >= g_pMapInfo->nCY)) {
		goto Exit;
	}

	/* イベントのチェック */
	if ((g_pMapInfo->pbyFlg[xTmp + g_pMapInfo->nCX * yTmp] & MAPFLG_EVENT) == 0) {
		goto Exit;
	}

	bRet = TRUE;
Exit:
	return bRet;
}


/* ========================================================================= */
/* 関数名：	IsBlock															 */
/* 内容：	ぶつかり判定													 */
/* 日付：	2006/01/19														 */
/* 戻り値：	TRUE:ぶつかる FALSE:ぶつからない								 */
/* ========================================================================= */

BOOL IsBlock(
	int x,			/* [in] 座標(横) */
	int y,			/* [in] 座標(縦) */
	BOOL bHide)		/* [in] TRUE:隠れるパーツをぶつかり判定にする */
{
	BOOL bRet;
	BYTE byHitType;
	int nPartsID;
	PMAPINFO pMap;
	PMAPPARTSINFO pInfo;

	bRet = TRUE;
	pMap = g_pMapInfo;

	if ((x < 0) || (x >= pMap->nCX) || (y < 0) || (y >= pMap->nCY)) {
		goto Exit;
	}

	nPartsID = pMap->pwMap[x + y * pMap->nCX];
	if (nPartsID >= g_wCountMapParts) {
		goto Exit;
	}

	pInfo		= &g_pMapPartsInfo[nPartsID];
	byHitType	= pInfo->byHitType;

	switch (byHitType) {
	case PARTSHIT_BLOCK1:						/* ぶつかる(音付き) */
	case PARTSHIT_BLOCK2:						/* ぶつかる(音無し) */
	case PARTSHIT_COUNTER:						/* カウンター */
	case PARTSHIT_HIDE2:						/* 隠れる(ぶつかる) */
	case PARTSHIT_HIDE4:						/* 隠れる4(ぶつかる) */
	case PARTSHIT_HIDE6:						/* 隠れる6(ぶつかる/音無し) */
		goto Exit;

	case PARTSHIT_HIDE1:						/* 隠れる */
	case PARTSHIT_HIDE3:						/* 隠れる3 */
	case PARTSHIT_HIDE5:						/* 隠れる5(背景ごと隠れる) */
	case PARTSHIT_HIDE7:						/* 隠れる7(隠れる3で背景ごと隠れる) */
		if (bHide) {
			goto Exit;
		}
		break;

	case PARTSHIT_NONE:							/* ぶつからない */
	case PARTSHIT_FOOTMARK_SNOW:				/* 足跡(雪) */
	case PARTSHIT_FOOTMARK_SAND:				/* 足跡(砂) */
	case PARTSHIT_MOVEFRONT:					/* 一歩前へ進む */
	case PARTSHIT_MOVEUP:						/* 一歩上へ進む */
	case PARTSHIT_MOVEDOWN:						/* 一歩下へ進む */
	case PARTSHIT_MOVERIGHT:					/* 一歩左へ進む */
	case PARTSHIT_MOVELEFT:						/* 一歩右へ進む */
	case PARTSHIT_WATERRIPPLE:					/* 水の波紋 */
		break;
	}

	bRet = FALSE;
Exit:
	return bRet;
}


/* ========================================================================= */
/* 関数名：CheckCharX														 */
/* 内容：キャラサイズに合わせた当たり判定(横)								 */
/* 日付：2004/09/27															 */
/* ========================================================================= */
BOOL CheckCharX(PCHARINFO pChar, DWORD dwX, DWORD dwXTarget)
{
	BOOL bRet;

	bRet = FALSE;

	switch (pChar->wGrpMain) {
	case CHARGRP_MAIN_NORMAL:
	case CHARGRP_MAIN_SUBWAR:
	case CHARGRP_MAIN_1632:
		if (dwX != dwXTarget) {
			goto Exit;
		}
		break;

	case CHARGRP_MAIN_3232:
		if (!((dwX <= dwXTarget) && (dwXTarget <= dwX + 1))) {
			goto Exit;
		}
		break;

	case CHARGRP_MAIN_4848:
		if (!((dwX <= dwXTarget) && (dwXTarget <= dwX + 2))) {
			goto Exit;
		}
		break;
	}

	bRet = TRUE;
Exit:
	return bRet;
}

/* ========================================================================= */
/* 関数名：GetCharCenterX													 */
/* 内容：キャラの中心位置を取得												 */
/* 日付：2004/09/29															 */
/* ========================================================================= */
int GetCharCenterX(PCHARINFO pChar)
{
	int nRet;

	nRet = 16;

	switch (pChar->wGrpMain) {
	case CHARGRP_MAIN_NORMAL:
	case CHARGRP_MAIN_SUBWAR:
	case CHARGRP_MAIN_1632:
		break;

	case CHARGRP_MAIN_3232:
		nRet = 32;
		break;

	case CHARGRP_MAIN_4848:
		nRet = 48;
		break;
	}

	return nRet;
}

/* ========================================================================= */
/* 関数名：CheckTargetPos													 */
/* 内容：指定座標までたどり着けるかチェック									 */
/* 日付：2004/10/31															 */
/* ========================================================================= */
BOOL CheckTargetPos(int nXFrom, int nYFrom, int nXTo, int nYTo, int nCount)
{
	BOOL bRet;

	bRet = FALSE;

	CheckTargetPosWork (nXFrom, nYFrom, nXTo, nYTo, nCount, &bRet);
	if (bRet == FALSE) {
		CheckTargetPosWork (nXFrom - 1, nYFrom, nXTo, nYTo, nCount, &bRet);
	}
	if (bRet == FALSE) {
		CheckTargetPosWork (nXFrom + 1, nYFrom, nXTo, nYTo, nCount, &bRet);
	}
	if (bRet == FALSE) {
		CheckTargetPosWork (nXFrom, nYFrom - 1, nXTo, nYTo, nCount, &bRet);
	}
	if (bRet == FALSE) {
		CheckTargetPosWork (nXFrom, nYFrom + 1, nXTo, nYTo, nCount, &bRet);
	}

	return bRet;
}

/* ========================================================================= */
/* 関数名：CheckTargetPosWork												 */
/* 内容：指定座標までたどり着けるかチェック処理								 */
/* 日付：2004/10/31															 */
/* ========================================================================= */
void CheckTargetPosWork(int nXFrom, int nYFrom, int nXTo, int nYTo, int nCount, BOOL *pbCheck)
{
	BYTE byHitType;
	int nPartsID;
	PMAPPARTSINFO pInfo;

	if (*pbCheck == TRUE) {
		goto Exit;
	}
	if (nCount <= 0) {
		goto Exit;
	}

	/* 到達？ */
	if ((nXFrom == nXTo) & (nYFrom == nYTo)) {
		*pbCheck = TRUE;
		goto Exit;
	}

	if (nXFrom < 0 || nXFrom >= g_pMapInfo->nCX ||
		nYFrom < 0 || nYFrom >= g_pMapInfo->nCY) {
		goto Exit;
	}

	nPartsID = g_pMapInfo->pwMap[nXFrom + nYFrom * g_pMapInfo->nCX];
	pInfo = &g_pMapPartsInfo[nPartsID];
	byHitType = pInfo->byHitType;

	switch (byHitType) {
	case PARTSHIT_BLOCK1:
	case PARTSHIT_HIDE2:
	case PARTSHIT_HIDE4:
	case PARTSHIT_HIDE6:
	case PARTSHIT_COUNTER:
	case PARTSHIT_BLOCK2:
		goto Exit;
	}

	CheckTargetPosWork (nXFrom - 1, nYFrom, nXTo, nYTo, nCount - 1, pbCheck);
	CheckTargetPosWork (nXFrom + 1, nYFrom, nXTo, nYTo, nCount - 1, pbCheck);
	CheckTargetPosWork (nXFrom, nYFrom - 1, nXTo, nYTo, nCount - 1, pbCheck);
	CheckTargetPosWork (nXFrom, nYFrom + 1, nXTo, nYTo, nCount - 1, pbCheck);

Exit:
	return;
}


/* ========================================================================= */
/* 関数名：	GetUseCharInfo													 */
/* 内容：	誰に使うか一覧を取得											 */
/* 日付：	2006/02/20														 */
/* 戻り値：	一覧に登録されたキャラ数										 */
/* ========================================================================= */

int GetUseCharInfo(
	int nArea,					/* [in] 範囲 */
	PCHARINFO pMyChar,			/* [in] 一覧に含めないキャラ情報 */
	BOOL bSelf,					/* [in] 自分を含めるか */
	int nType,					/* [in] 種別 */
	BOOL bMerc,					/* [in] 傭兵も含めるか(回復・蘇生の特技) */
	ARRAYUSECHARINFO &aDst,		/* [ou] 作成した一覧 */
	int &nLen)					/* [ou] 最大文字列長 */
{
	BOOL bResult;
	int i, nCount, nRet;
	PCHARINFO pCharTmp;
	PUSECHARINFO pInfo;

	nRet = 0;
	nLen = 0;

	nCount = g_aCharInfo.GetSize ();
	for (i = 0; i < nCount; i ++) {
		pCharTmp = g_aCharInfo[i];
		if ((bSelf == FALSE) && (pMyChar == pCharTmp)) {
			continue;
		}
        /* -1 は弓の攻撃相手選択専用。特技・近接の候補条件は変えない。 */
        if (nArea == -1) {
            if (!IsBowAttackTarget(pMyChar, pCharTmp)) continue;
        } else {
		switch (pCharTmp->byNpcType) {
		case NPCTYPE_INIT:
			if (!((nType == MAGICTARGET_PC) || (nType == MAGICTARGET_ALL))) {
				continue;
			}
			break;
		case NPCTYPE_BATTLE1:				/* ランダム移動、最初に攻撃してきたキャラをターゲットに。追いかけない。 */
		case NPCTYPE_BATTLE2:				/* 周り２キャラの範囲で検索してついていって攻撃 */
			if (!((nType == MAGICTARGET_NPC) || (nType == MAGICTARGET_ALL))) {
				continue;
			}
			break;
		case NPCTYPE_MERCENARY:				/* 傭兵(プレイヤーの回復・蘇生の特技だけ) */
			if (!bMerc || (nType == MAGICTARGET_NPC)) {
				continue;
			}
			break;
		default:
			continue;
		}
		bResult = CheckTargetPos ((int)pMyChar->dwX, (int)pMyChar->dwY,
				(int)pCharTmp->dwX, (int)pCharTmp->dwY, nArea);
		if (bResult == FALSE) {
			continue;
		}

        }

		pInfo = new USECHARINFO;
		ZeroMemory (pInfo, sizeof (USECHARINFO));
		pInfo->dwTblID = pCharTmp->dwTblID;
		strcat (pInfo->szName, pCharTmp->szName);
		nLen = max (SboTextWidth (pInfo->szName), nLen);
		aDst.Add (pInfo);
	}

	nRet = aDst.GetSize ();
	return nRet;
}


/* ========================================================================= */
/* 関数名：	DeleteUseCharInfo												 */
/* 内容：	誰に使うか一覧を削除											 */
/* 日付：	2006/02/21														 */
/* ========================================================================= */

void DeleteUseCharInfo(PARRAYUSECHARINFO pSrc)
{
	int i, nCount;
	PUSECHARINFO pUseCharInfo;

	nCount = pSrc->GetSize ();
	for (i = 0; i < nCount; i ++) {
		pUseCharInfo = pSrc->GetAt (i);
		SAFE_DELETE (pUseCharInfo);
	}
	pSrc->RemoveAll ();
}


/* ========================================================================= */
/* 関数名：	GetAttackType													 */
/* 内容：	攻撃種別を取得													 */
/* 日付：	2006/02/26														 */
/* ========================================================================= */

int GetAttackType(PCHARINFO pChar)
{
	int nRet;
	PITEMINFO pItem;
	PITEMINFO_WEAPON pWeapon;

	nRet = ATACKTYPE_NORMAL;

	/* 武器を装備していない？ */
	if (pChar->waEqu[0] == 0xFFFF) {
		goto Exit;
	}

	pItem = g_aItemInfo[pChar->waItem[pChar->waEqu[0]]];
	if (pItem->pData == NULL) {
		goto Exit;
	}

	pWeapon = (PITEMINFO_WEAPON)pItem->pData;

	switch (pWeapon->byAtackType) {
	case ATACKTYPE_BOW:
	case ATACKTYPE_ARROW:		/* 矢 */
		nRet = pWeapon->byAtackType;
		break;
	}

Exit:
	return nRet;
}


/* ========================================================================= */
/* 関数名：	StartTurnGage													 */
/* 内容：	ターンゲージ開始												 */
/* 日付：	2006/03/12														 */
/* ========================================================================= */

BOOL	g_bAutoGage				= FALSE;		/* 目の前の敵で自動で溜め始めたゲージ(相手を選んだゲージは FALSE) */
DWORD	g_dwAutoGageLastFront	= 0;			/* 自動ゲージで最後に目の前に敵がいた時間 */
DWORD	g_dwAutoGageSuppress	= (DWORD)-1;	/* Z でやめた相手(目の前から離れるまで自動で溜め直さない) */

static DWORD s_dwBowGageX, s_dwBowGageY;

void StartTurnGage(PCHARINFO pChar, DWORD dwAtackTblID)
{
    if (GetBowWeapon(pChar)) {
        if (!g_pTargetSelectInfo) {
            g_pTargetSelectInfo = new TARGETSELECTINFO;
            ZeroMemory(g_pTargetSelectInfo, sizeof(TARGETSELECTINFO));
        }
        g_pTargetSelectInfo->dwTblID = dwAtackTblID;
        s_dwBowGageX = pChar->dwX;
        s_dwBowGageY = pChar->dwY;
    }
	pChar->byTurnLV		= 0;
	pChar->dwAtackTblID	= dwAtackTblID;
	pChar->dwTimeTurnLV = timeGetTime ();
	g_bAutoGage			= FALSE;
    if (GetBowWeapon(pChar) && (pChar->byDotMove || g_bReqestPos || FindBowAttackTarget(pChar, 0) < 0))
        PauseBowTurnGage(pChar);
}


/* ========================================================================= */
/* 関数名：	CancelTurnGage													 */
/* 内容：	ターンゲージをキャンセル										 */
/* 日付：	2006/03/12														 */
/* ========================================================================= */

void CancelTurnGage(PCHARINFO pChar)
{
    if (GetBowWeapon(pChar) && g_nMyCharID >= 0 && pChar == g_aCharInfo[g_nMyCharID]) {
        if (pChar->dwAtackTblID && pChar->dwAtackTblID != (DWORD)-1)
            SendCmdTARGETCHAR((DWORD)-1);
        SAFE_DELETE(g_pTargetSelectInfo);
        g_bDraw = TRUE;
    }
	pChar->byTurnLV		= 0;
	pChar->dwAtackTblID	= 0;
	pChar->dwTimeTurnLV = 0;
}


/* ========================================================================= */
/* 関数名：	FindNextAttackTarget											 */
/* 内容：	連続攻撃の次の相手を探す										 */
/*			周り2マス以内にいる敵のうち、一番近いもの						 */
/*			戻り値：キャラ番号（いなければ -1）								 */
/* ========================================================================= */

PITEMINFO_WEAPON GetBowWeapon(PCHARINFO c)
{
    if (c->waEqu[0] >= MAX_MYITEM) return NULL;
    int id = c->waItem[c->waEqu[0]];
    if (id < 0 || id > 0xFFFF || !ItemIDValid((WORD)id)) return NULL;
    return BowWeapon(c, g_aItemInfo[id]);
}

/* クライアントのマップには、その空間の扉の開閉画像が反映されている。 */
static BOOL IsBowWall(int x, int y)
{
    if (!g_pMapInfo || x < 0 || y < 0 || x >= g_pMapInfo->nCX || y >= g_pMapInfo->nCY) return TRUE;
    for (int i = 0; i < g_pMapInfo->nEventCount; ++i) {
        PEVENTINFO e = &g_pMapInfo->pEvent[i];
        if (e->byType != EVENTTYPE_DOOR || !e->pData || e->dwX != (DWORD)x || e->dwY != (DWORD)y) continue;
        PEVENTINFO_DOOR d = (PEVENTINFO_DOOR)e->pData;
        if (g_pMapInfo->pwMap[x + y * g_pMapInfo->nCX] == d->wGrpID) return TRUE;
    }
    return IsSightWall(x, y);
}

/* 縦横の射程内で、途中に壁・閉じた扉がない相手だけを候補にする。 */
BOOL IsBowAttackTarget(PCHARINFO c, PCHARINFO t)
{
    PITEMINFO_WEAPON w = GetBowWeapon(c);
    if (!w || !BowEnemy(t) || t->dwTimeDelete || t->dwMapID != c->dwMapID ||
        !g_pMapInfo || !BowInLineRange(c, t, w->byData1)) return FALSE;
    int x = c->dwX, y = c->dwY;
    int sx = ((int)t->dwX > x) - ((int)t->dwX < x);
    int sy = ((int)t->dwY > y) - ((int)t->dwY < y);
    while (TRUE) {
        x += sx; y += sy;
        if (IsBowWall(x, y)) return FALSE;
        if (x == (int)t->dwX && y == (int)t->dwY) return TRUE;
    }
}

/* 自動選択しない。選んだ相手だけを発射時にも検証する。 */
int FindBowAttackTarget(PCHARINFO c, BYTE rate)
{
    if (c->dwAtackTblID == 0 || c->dwAtackTblID == (DWORD)-1) return -1;
    int target = GetCharNo2(c->dwAtackTblID);
    return target >= 0 && BowFacingTarget(c, g_aCharInfo[target]) &&
        IsBowAttackTarget(c, g_aCharInfo[target]) ? target : -1;
}

/* ロックを保ったまま溜め直す。移動・方向変更の送信時にも呼ぶ。 */
void PauseBowTurnGage(PCHARINFO c)
{
    c->byTurnLV = 0;
    c->dwTimeTurnLV = 0;
    c->dwLastTurnLV = 0;
    g_dwGuardGageElapse = 0;
    g_bDraw = TRUE;
}

void UpdateBowTurnGage(PCHARINFO c)
{
    if (c->dwAtackTblID == 0 || c->dwAtackTblID == (DWORD)-1) {
        if (c->byTurnLV || c->dwTimeTurnLV) PauseBowTurnGage(c);
        return;
    }
    int target = GetCharNo2(c->dwAtackTblID);
    if (!g_bBattleMode || !g_pMapInfo || !(g_pMapInfo->byFlg & MAPFLG_BATTLE) ||
        !c->wHP || c->byCharState == CHARSTATE_DEAD || c->dwTimeTurnMagicLV ||
        target < 0 || !BowEnemy(g_aCharInfo[target]) || g_aCharInfo[target]->dwTimeDelete ||
        g_aCharInfo[target]->dwMapID != c->dwMapID) {
        CancelTurnGage(c);
        g_bDraw = TRUE;
        return;
    }
    BOOL changed = s_dwBowGageX != c->dwX || s_dwBowGageY != c->dwY;
    s_dwBowGageX = c->dwX;
    s_dwBowGageY = c->dwY;
    if (changed || c->byDotMove || g_bReqestPos || FindBowAttackTarget(c, 0) < 0) {
        PauseBowTurnGage(c);
        return;
    }
    if (!c->dwTimeTurnLV && !g_bGuard && !g_FadeInOutInfo.byFadeIn && !g_FadeInOutInfo.byFadeOut) {
        StartTurnGage(c, c->dwAtackTblID);
    }
}

/* 接触による自動切替は、次のゲージの進行を保つ。手動解除後は再ロックしない。 */
static void RecvBowHitTarget(DWORD targetID)
{
    if (g_nMyCharID < 0 || g_nMyCharID >= g_aCharInfo.GetSize()) return;
    PCHARINFO c = g_aCharInfo[g_nMyCharID];
    if (!GetBowWeapon(c) || !c->dwAtackTblID || c->dwAtackTblID == (DWORD)-1) return;
    int target = GetCharNo2(targetID);
    if (target < 0 || g_aCharInfo[target]->dwMapID != c->dwMapID) return;
    c->dwAtackTblID = targetID;
    if (!g_pTargetSelectInfo) {
        g_pTargetSelectInfo = new TARGETSELECTINFO;
        ZeroMemory(g_pTargetSelectInfo, sizeof(TARGETSELECTINFO));
    }
    g_pTargetSelectInfo->dwTblID = targetID;
    SendCmdTARGETCHAR(targetID);
    UpdateBowTurnGage(c); // 死亡なら解除、線上の射程外なら従来どおり停止する。
    g_bDraw = TRUE;
}

int FindNextAttackTarget(PCHARINFO pChar)
{
	int i, nCount, nDist, nDistMin, nRet;
	PCHARINFO pCharTmp;

	nRet		= -1;
	nDistMin	= 3;
	nCount		= g_aCharInfo.GetSize ();
	for (i = 0; i < nCount; i ++) {
		pCharTmp = g_aCharInfo[i];
		if (pCharTmp == pChar) {
			continue;
		}
		if (!((pCharTmp->byNpcType == NPCTYPE_BATTLE1) || (pCharTmp->byNpcType == NPCTYPE_BATTLE2))) {
			continue;
		}
		if (pCharTmp->dwMapID != pChar->dwMapID) {
			continue;
		}
		if (pCharTmp->byCharState == CHARSTATE_DEAD) {
			continue;
		}
		nDist = abs ((int)pCharTmp->dwX - (int)pChar->dwX) + abs ((int)pCharTmp->dwY - (int)pChar->dwY);
		if (nDist < nDistMin) {
			nDistMin	= nDist;
			nRet		= i;
		}
	}

	return nRet;
}


/* ========================================================================= */
/* 関数名：	FindFrontAttackTarget											 */
/* 内容：	目の前（向いている方向の1マス先）にいる敵を探す					 */
/*			戻り値：キャラ番号（いなければ -1）								 */
/* ========================================================================= */

int FindFrontAttackTarget(PCHARINFO pChar, BOOL bAllowOverlap)
{
	int i, nCount;
	int nOverlap = -1;
	PCHARINFO pCharTmp;

	nCount = g_aCharInfo.GetSize ();
	for (i = 0; i < nCount; i ++) {
		pCharTmp = g_aCharInfo[i];
		if (pCharTmp == pChar) {
			continue;
		}
		if (!((pCharTmp->byNpcType == NPCTYPE_BATTLE1) || (pCharTmp->byNpcType == NPCTYPE_BATTLE2))) {
			continue;
		}
		if (pCharTmp->byCharState == CHARSTATE_DEAD) {
			continue;
		}
		if (GetCharDistance (pCharTmp, pChar->dwMapID, pChar->dwX, pChar->dwY, pChar->byDirection) == 1) {
			return i;
		}
		if (bAllowOverlap && (nOverlap == -1) && (pCharTmp->dwMapID == pChar->dwMapID) &&
			(pCharTmp->dwX == pChar->dwX) && (pCharTmp->dwY == pChar->dwY)) {
			nOverlap = i;
		}
	}
	return nOverlap;
}


BOOL	g_bGuard			= FALSE;		/* Z を押し続けて構えている */
DWORD	g_dwGuardGageElapse	= 0;			/* 構えた時に溜まっていたゲージの時間(構えている間は止める) */
BYTE	g_byHasteRate		= 0;			/* 加速の率(%)。0なら加速していない */
DWORD	g_dwHasteEnd		= 0;			/* 加速が切れる時間(サーバーからの通知が届かなくても止まるように) */

/* ========================================================================= */
/* 関数名：	GetTurnGageTime													 */
/* 内容：	ターンゲージが満タンになるまでの時間(ms)						 */
/*			素早さ 0 で 3 秒～255 で 1 秒（サーバーも同じ計算）				 */
/* ========================================================================= */

DWORD GetTurnGageTime(PCHARINFO pChar)
{
	DWORD dwTmp;

	dwTmp = pChar->byDEX;
	dwTmp = dwTmp * 100 / 255;
	dwTmp = max (dwTmp, 1);
	dwTmp = 1000 + (2000 - ((2000 * dwTmp) / 100));
	/* 自分が加速していれば速く溜まる(サーバーも同じ計算) */
	if (g_byHasteRate && (g_nMyCharID >= 0) && (pChar == g_aCharInfo[g_nMyCharID])) {
		if ((int)(timeGetTime () - g_dwHasteEnd) < 0) {
			dwTmp = dwTmp * 100 / (100 + g_byHasteRate);
		} else {
			g_byHasteRate = 0;
		}
	}
	return dwTmp;
}


/* ========================================================================= */
/* 関数名：	IsTurnGageJust													 */
/* 内容：	ゲージが満タンになってすぐ（ジャストで押せる時間）か			 */
/* ========================================================================= */

BOOL IsTurnGageJust(PCHARINFO pChar)
{
	DWORD dwTime, dwFull;

	if ((pChar->dwTimeTurnLV == 0) || (pChar->byTurnLV < 100)) {
		return FALSE;
	}
	dwTime = timeGetTime ();
	dwFull = pChar->dwTimeTurnLV + GetTurnGageTime (pChar);
	return (dwTime < dwFull + TURNGAGE_JUSTTIME) ? TRUE : FALSE;
}


/* ========================================================================= */
/* 関数名：	ContinueTurnGage												 */
/* 内容：	連続攻撃：殴った後、同じ相手に向けて次のゲージを溜め始める		 */
/*			（毎回コマンド→攻撃→相手選択をしなくて済むように）			 */
/*			止める時は B キー（今までどおりゲージのキャンセル）				 */
/* ========================================================================= */

DWORD	g_dwTurnGageContinue = 0;		/* 殴って次のゲージを溜め始めた時間(押すのが遅れた X でコマンドを開かないように) */

void ContinueTurnGage(PCHARINFO pChar)
{
    if (GetBowWeapon(pChar)) {
        // 発射後はロックと枠を保持し、条件が揃った時だけ次を溜める。
        PauseBowTurnGage(pChar);
        g_dwTurnGageContinue = timeGetTime();
        UpdateBowTurnGage(pChar);
        return;
    }
	DWORD dwAtackTblID;
	BOOL bAutoGage;

	dwAtackTblID = pChar->dwAtackTblID;
	bAutoGage = g_bAutoGage;
	CancelTurnGage (pChar);
	g_dwTurnGageContinue = timeGetTime ();

	/* 戦闘モードではない・戦闘マップではない？ */
	if ((g_bBattleMode == FALSE) || (g_pMapInfo == NULL) || ((g_pMapInfo->byFlg & MAPFLG_BATTLE) == 0)) {
		return;
	}
	/* 倒れている・特技の詠唱中？ */
	if ((pChar->byCharState == CHARSTATE_DEAD) || (pChar->wHP == 0) || pChar->dwTimeTurnMagicLV) {
		return;
	}
	StartTurnGage (pChar, dwAtackTblID);
	g_bAutoGage = bAutoGage;
}


/* ========================================================================= */
/* 受信データの保留															 */
/* マップ切り替えなどでフェードアウトの指示が来たら、画面が暗くなりきる	 */
/* までそれ以降の受信データを処理せずに取っておく。						 */
/* 先に次のマップを読み込んでしまうと、読み込み中は移動前の画面で止まり、*/
/* 読み込みが終わってからフェードアウトが始まってしまうため。			 */
/* ========================================================================= */
#define RECVHOLD_TIMEOUT	3000		/* 念のため、これ以上は待たない(ms) */

static BOOL s_bRecvHold = FALSE;						/* 受信データを保留中 */
static DWORD s_dwTimeRecvHold = 0;						/* 保留を始めた時間 */
static CmyArray<PBYTE, PBYTE> s_aRecvHoldData;			/* 保留中の受信データ */
static CmyArray<DWORD, DWORD> s_aRecvHoldSize;			/* 保留中の受信データのサイズ */

/* ========================================================================= */
/* 関数名：RecvDataHoldStart												 */
/* 内容：受信データの保留を始める											 */
/* ========================================================================= */
static void RecvDataHoldStart(void)
{
	s_bRecvHold = TRUE;
	s_dwTimeRecvHold = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：RecvDataHoldProc													 */
/* 内容：フェードアウトが終わっていたら保留中の受信データを処理する			 */
/*		 TimerProc から毎回呼ばれる											 */
/* ========================================================================= */
void RecvDataHoldProc(void)
{
	int i, nCount;

	if (!s_bRecvHold) {
		return;
	}

	if (timeGetTime () - s_dwTimeRecvHold < RECVHOLD_TIMEOUT) {
		/* まだ始まっていないフェードアウトが予約されている？ */
		nCount = g_aFadeInOutTbl.GetSize ();
		for (i = 0; i < nCount; i ++) {
			if (g_aFadeInOutTbl[i] == 0) {
				return;
			}
		}
		/* フェードイン中か、フェードアウトの途中？ */
		if (g_FadeInOutInfo.byFadeIn || (g_FadeInOutInfo.byFadeOut > 1)) {
			return;
		}
	}

	/* 画面が暗くなりきったので、取っておいた分を届いた順に処理する。
	   途中でまたフェードアウトの指示が来たら、残りは次のフェードアウト後に回す */
	s_bRecvHold = FALSE;
	while (!s_bRecvHold && s_aRecvHoldData.GetSize ()) {
		PBYTE pData = s_aRecvHoldData[0];
		DWORD dwDataSize = s_aRecvHoldSize[0];
		s_aRecvHoldData.RemoveAt (0);
		s_aRecvHoldSize.RemoveAt (0);
		RecvDataProc (pData, dwDataSize);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataHoldClear												 */
/* 内容：保留中の受信データを捨てる(切断時など)								 */
/* ========================================================================= */
void RecvDataHoldClear(void)
{
	int i, nCount;

	nCount = s_aRecvHoldData.GetSize ();
	for (i = 0; i < nCount; i ++) {
		PBYTE pData = s_aRecvHoldData[i];
		SAFE_DELETE_ARRAY (pData);
	}
	s_aRecvHoldData.RemoveAll ();
	s_aRecvHoldSize.RemoveAll ();
	s_bRecvHold = FALSE;
}


extern BOOL	TalkViewWaiting	(PWNDINFO);				/* 台詞の途中の「ここで反映」（@v）の返事を待っているか（SboCliMain.cpp） */
static BOOL	MapPendHold		(void);					/* マップの差し替えを溜める時か */
static void	MapPendAdd		(PBYTE, DWORD);			/* 溜める（pData の持ち主が移る） */
static void	MapPendClear	(void);					/* 溜めたものを捨てる */

/* ========================================================================= */
/* 関数名：RecvDataProc														 */
/* 内容：データ受信処理														 */
/* 日付：2003/05/02															 */
/* ========================================================================= */
void RecvDataProc(PBYTE pData, DWORD dwDataSize)
{
	/* 台詞の窓が開いている間に来た印によるマップの差し替え（レイヤー・マス）と寸劇は、溜めて、窓を閉じてから届いた順に反映する。
	   会話（会話データ）で動いた分は、サーバーが窓を閉じた知らせ（CMD_TALKCLOSE）を受けてから送ってくるので、ここでは溜まらない。
	   ここで溜めるのは、ほかの経路（依頼・宝箱・管理者ウィンドウなど）の分と、念のための取りこぼし防止 */
	if (((*pData == CMD_MAPLAYER) || (*pData == CMD_MAPSWAP) || (*pData == CMD_SCENE)) && !s_bRecvHold && MapPendHold ()) {
		MapPendAdd (pData, dwDataSize);
		return;
	}

	/* フェードアウトが終わるまでは処理せずに取っておく */
	if (s_bRecvHold) {
		s_aRecvHoldData.Add (pData);
		s_aRecvHoldSize.Add (dwDataSize);
		return;
	}

	if ((*pData >= CMD_MAX) || (RecvDataProcTbl[*pData] == NULL)) {
		return;
	}

	PrepareRecvCharPosInfo (*pData);
	RecvDataProcTbl[*pData](pData, dwDataSize);
	SAFE_DELETE_ARRAY (pData);
}

/* ========================================================================= */
/* 関数名：RecvDataProcCONNECT												 */
/* 内容：受信データ処理(接続応答)											 */
/* 日付：2003/05/02															 */
/* ========================================================================= */
void RecvDataProcCONNECT(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;
	KillTimer (g_hWndMain, 0);

	int nNo = GetWindowID (g_dwMsgIDConnect);
	if (nNo < 0) {
		return;
	}
	PWNDINFO pWnd = (PWNDINFO)g_WndInfo[nNo];
	EraseWindow (pWnd);
	g_dwMsgIDConnect = 0;

	/* バージョンが一致しない？ */
	if (pPara->byData != VERSIONVAL) {
		pWnd = MakeWindowMSG3SEC ("バージョンが違います。再読み込みしてください");
		pWnd->nData1 = MSG3SEC_ACC;
		g_WndInfo.Add (pWnd);
		g_bDraw = TRUE;
		InvalidateRect (g_hWndMain, NULL, FALSE);
		UpdateWindow (g_hWndMain);
		return;
	}
	g_pMyID = pPara->pID;
	/* ログイン要求（端末トークンがあればそれで、無ければ ID・パスワードで） */
	if (g_szWebToken[0]) {
		SendCmdWEBACCOUNT (WEBACC_TOKENLOGIN);
	} else {
		SendCmdLOGINREQ ();
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcLOGINRES												 */
/* 内容：受信データ処理(ログイン応答)										 */
/* 日付：2003/05/02															 */
/* ========================================================================= */
void RecvDataProcLOGINRES(PBYTE pData, DWORD dwDataSize)
{
	PWNDINFO pWnd;
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;

	switch (pPara->byData) {
	case 0:
		pWnd = MakeWindowMSG3SEC ("一致するアカウントが見つかりません");
		break;

	case 1:
		pWnd = MakeWindowMSG3SEC ("パスワードが間違っています");
		break;

	/* ログイン成功 */
	case 2:
		{
			int nNo = GetWindowID (g_dwMsgIDLogin);
			PWNDINFO pWnd = (PWNDINFO)g_WndInfo[nNo];
			EraseWindow (pWnd);
			g_dwMsgIDLogin = 0;
			/* 入り直した時は通常モードから（サーバーもログアウトで戦闘モードの覚えを消している） */
			g_bBattleMode = FALSE;

			pWnd = MakeWindowLOGINMENU ();
			g_WndInfo.Add (pWnd);
			g_dwActiveMsgID = pWnd->dwID;
			pWnd = MakeWindowLOGINMENUCHARINFO ();
			g_WndInfo.Add (pWnd);
			/* ID・パスワードで入れたら、次からボタンで入れるよう端末トークンをもらう */
			if (g_szWebToken[0] == 0) {
				SendCmdWEBACCOUNT (WEBACC_TOKENREQ);
			}
			return;
		}
		break;

	case 3:
		pWnd = MakeWindowMSG3SEC ("すでにログインしています");
		break;

	case 4:
		pWnd = MakeWindowMSG3SEC ("サーバーの定員オーバーです");
		break;

	case 5:
		pWnd = MakeWindowMSG3SEC ("アカウント作成が拒否されました");
		break;

	case 6:
		pWnd = MakeWindowMSG3SEC ("ログイン要求が拒否されました");
		break;

	case 7:
		pWnd = MakeWindowMSG3SEC ("この端末の記憶が無効です");
		WebAccOnTokenNG ();
		break;

	default:
		pWnd = MakeWindowMSG3SEC ("ログインできませんでした");
		break;
	}
	ZeroMemory (g_szWebToken, sizeof (g_szWebToken));
	g_bDraw = TRUE;
	pWnd->nData1 = MSG3SEC_ACC;
	g_WndInfo.Add (pWnd);
	InvalidateRect (g_hWndMain, NULL, FALSE);
	UpdateWindow (g_hWndMain);
	cliSock.Destroy ();
}

/* ========================================================================= */
/* 関数名：RecvDataProcHASTE												 */
/* 内容：受信データ処理(加速の状態。byData=率%、dwData=続く時間ms)			 */
/* ========================================================================= */
void RecvDataProcHASTE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA4 pPara = (PCMDPARA_DATA4)pData;

	if (dwDataSize < sizeof (CMDPARA_DATA4)) {
		return;
	}
	g_byHasteRate	= pPara->byData;
	g_dwHasteEnd	= timeGetTime () + pPara->dwData;
	if (pPara->dwData == 0) {
		g_byHasteRate = 0;
	}
}


/* ========================================================================= */
/* 関数名：RecvDataProcCHARBUFF / GetCharBuffEnd							 */
/* 内容：攻撃力・守備力アップの残り(本人とパーティの仲間の分)				 */
/*		 届いた時刻＋残りを、切れる時刻として覚えておく(HP の枠のアイコン用) */
/* ========================================================================= */
#define MAX_CHARBUFF	16
static struct {
	DWORD	dwTblID;
	DWORD	adwEnd[2];		/* 0=攻撃力アップ 1=守備力アップ が切れる時刻(0=かかっていない) */
} s_aCharBuff[MAX_CHARBUFF];

void RecvDataProcCHARBUFF(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_CHARBUFF pPara = (PCMDPARA_CHARBUFF)pData;
	DWORD dwNow;
	int i, nNo;

	if (dwDataSize < sizeof (CMDPARA_CHARBUFF)) {
		return;
	}
	dwNow = timeGetTime ();
	/* 同じ人の分か、空いている(切れている)所を使う */
	nNo = -1;
	for (i = 0; i < MAX_CHARBUFF; i ++) {
		if (s_aCharBuff[i].dwTblID == pPara->dwTblID) {
			nNo = i;
			break;
		}
	}
	if (nNo < 0) {
		for (i = 0; i < MAX_CHARBUFF; i ++) {
			if (((int)(s_aCharBuff[i].adwEnd[0] - dwNow) <= 0) && ((int)(s_aCharBuff[i].adwEnd[1] - dwNow) <= 0)) {
				nNo = i;
				break;
			}
		}
	}
	if (nNo < 0) {
		return;
	}
	s_aCharBuff[nNo].dwTblID	= pPara->dwTblID;
	s_aCharBuff[nNo].adwEnd[0]	= pPara->dwATUP ? (dwNow + pPara->dwATUP) : 0;
	s_aCharBuff[nNo].adwEnd[1]	= pPara->dwDFUP ? (dwNow + pPara->dwDFUP) : 0;
	g_bDraw = TRUE;
}

/* 残り(ms)。かかっていなければ 0。nType 0=攻撃力アップ 1=守備力アップ */
DWORD GetCharBuffRest(DWORD dwTblID, int nType)
{
	int i, nRest;

	for (i = 0; i < MAX_CHARBUFF; i ++) {
		if ((s_aCharBuff[i].dwTblID == dwTblID) && s_aCharBuff[i].adwEnd[nType]) {
			nRest = (int)(s_aCharBuff[i].adwEnd[nType] - timeGetTime ());
			return (nRest > 0) ? (DWORD)nRest : 0;
		}
	}
	return 0;
}


/* ========================================================================= */
/* 関数名：RecvDataProcMAKERINFO											 */
/* 内容：受信データ処理(作り手情報。ログイン時と管理画面での変更時)			 */
/* ========================================================================= */
void RecvDataProcMAKERINFO(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_MAKERINFO pPara = (PCMDPARA_MAKERINFO)pData;

	if (dwDataSize < sizeof (CMDPARA_MAKERINFO)) {
		return;
	}
	if ((pPara->wID >= MAX_MAKER) || (pPara->wCount > MAX_MAKER)) {
		return;
	}
	g_aMakerInfo[pPara->wID] = pPara->Info;
	/* 文字列は必ず終端させる */
	g_aMakerInfo[pPara->wID].szName[MAX_MAKERNAME - 1] = 0;
	g_aMakerInfo[pPara->wID].szMsgTalk[MAX_MAKERMSG - 1] = 0;
	g_aMakerInfo[pPara->wID].szMsgDone[MAX_MAKERMSG - 1] = 0;
	g_aMakerInfo[pPara->wID].szMsgLack[MAX_MAKERMSG - 1] = 0;
	g_aMakerInfo[pPara->wID].szMsgNone[MAX_MAKERMSG - 1] = 0;
	g_aMakerInfo[pPara->wID].szMsgMore[MAX_MAKERMSG - 1] = 0;
	g_aMakerInfo[pPara->wID].szMsgEnd[MAX_MAKERMSG - 1] = 0;
	g_nMakerCount = pPara->wCount;
	g_bDraw = TRUE;
}


/* ========================================================================= */
/* 関数名：RecvDataProcRECIPEINFO											 */
/* 内容：受信データ処理(レシピ情報。ログイン時と管理画面での変更時)			 */
/* ========================================================================= */
void RecvDataProcRECIPEINFO(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_RECIPEINFO pPara = (PCMDPARA_RECIPEINFO)pData;

	if (dwDataSize < sizeof (CMDPARA_RECIPEINFO)) {
		return;
	}
	if ((pPara->wID >= MAX_RECIPE) || (pPara->wCount > MAX_RECIPE)) {
		return;
	}
	g_aRecipeInfo[pPara->wID] = pPara->Info;
	g_nRecipeCount = pPara->wCount;
	/* 開いている画面は描画の時に内容の変化を見つけて作り直す */
	g_bDraw = TRUE;
}


/* ========================================================================= */
/* 関数名：RecvDataProcAFFIXINFO											 */
/* 内容：受信データ処理(付与表の1行。ログイン時と管理画面での変更時)		 */
/* ========================================================================= */
void RecvDataProcAFFIXINFO(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_AFFIXINFO pPara = (PCMDPARA_AFFIXINFO)pData;
	PITEMAFFIXINFO pInfo;

	if (dwDataSize < sizeof (CMDPARA_AFFIXINFO)) {
		return;
	}
	if ((pPara->wIndex >= MAX_AFFIX) || (pPara->wCount > MAX_AFFIX) || (pPara->wIndex >= pPara->wCount)) {
		return;
	}
	while (g_aAffixInfo.GetSize () < (int)pPara->wCount) {
		pInfo = new ITEMAFFIXINFO;
		ZeroMemory (pInfo, sizeof (ITEMAFFIXINFO));
		g_aAffixInfo.Add (pInfo);
	}
	*g_aAffixInfo[pPara->wIndex] = pPara->Info;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcITEMDERIVE											 */
/* 内容：受信データ処理(派生アイテム表の行。ログイン時はまとめて、新しく振った時は1行)	 */
/* ========================================================================= */
void RecvDataProcITEMDERIVE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ITEMDERIVE pPara = (PCMDPARA_ITEMDERIVE)pData;
	PITEMDERIVEINFO pInfo;
	int i, nIndex;

	if (dwDataSize < offsetof (CMDPARA_ITEMDERIVE, aInfo)) {
		return;
	}
	if ((pPara->byCount > ITEMDERIVE_PERPACKET) ||
		(dwDataSize < offsetof (CMDPARA_ITEMDERIVE, aInfo) + sizeof (ITEMDERIVEINFO) * pPara->byCount)) {
		return;
	}
	for (i = 0; i < (int)pPara->byCount; i ++) {
		nIndex = (int)pPara->wStart + i;
		if (nIndex >= MAX_ITEMDERIVE) {
			return;
		}
		while (g_aItemDerive.GetSize () <= nIndex) {
			pInfo = new ITEMDERIVEINFO;
			ZeroMemory (pInfo, sizeof (ITEMDERIVEINFO));
			g_aItemDerive.Add (pInfo);
		}
		*g_aItemDerive[nIndex] = pPara->aInfo[i];
	}
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcRECIPEMAKE											 */
/* 内容：受信データ処理(作ってもらった結果)									 */
/*		 作り手の画面を開いていれば、結果に合わせた台詞を出す				 */
/* ========================================================================= */
void RecvDataProcRECIPEMAKE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_RECIPEMAKE pPara = (PCMDPARA_RECIPEMAKE)pData;
	PWNDINFO pWndList = NULL;
	LPCSTR pszMsg;
	int i;

	if (dwDataSize < sizeof (CMDPARA_RECIPEMAKE)) {
		return;
	}
	g_bProcMakerWait = FALSE;
	if ((g_nProcMakerID < 0) || (g_nProcMakerID >= MAX_MAKER)) {
		return;
	}
	for (i = 0; i < g_WndInfo.GetSize (); i ++) {
		if ((g_WndInfo[i]->nType == WNDTYPE_MAKER) && (g_WndInfo[i]->nType2 == MAKERWND_LIST)) {
			pWndList = g_WndInfo[i];
			break;
		}
	}
	if (pWndList == NULL) {
		return;
	}

	switch (pPara->byResult) {
	case RECIPERESULT_OK:
		pszMsg = g_aMakerInfo[g_nProcMakerID].szMsgDone;
		if (pszMsg[0] == 0) {
			pszMsg = "できました。@2";
		}
		break;
	case RECIPERESULT_LACKMAT:
		pszMsg = g_aMakerInfo[g_nProcMakerID].szMsgLack;
		if (pszMsg[0] == 0) {
			pszMsg = "材料が足りないようです。@2";
		}
		break;
	case RECIPERESULT_LACKGOLD:
		pszMsg = "手数料が足りないようです。@2";
		break;
	case RECIPERESULT_NOROOM:
		pszMsg = "持ち物も預かり所もいっぱいで、お渡しできません。@2";
		break;
	case RECIPERESULT_UNKNOWN:
		pszMsg = "まだ鑑定されていません。@1先に鑑定をお願いします。@2";
		break;
	case RECIPERESULT_MAXED:
		pszMsg = "これ以上は鍛えられません。@2";
		break;
	case RECIPERESULT_SAME:
		pszMsg = "もう同じ付与が付いています。@2";
		break;
	default:
		pszMsg = "それは作れないようです。@2";
		break;
	}
	MakerSetMsg (pWndList, pszMsg);
	g_dwActiveMsgID = pWndList->dwID;
	pWndList->dwTimeDrawStart = 0;
	g_bDraw = TRUE;
}


/* ========================================================================= */
/* 関数名：RecvDataProcAPPRAISE												 */
/* 内容：受信データ処理(鑑定の結果)											 */
/* ========================================================================= */
void RecvDataProcAPPRAISE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_APPRAISE pPara = (PCMDPARA_APPRAISE)pData;
	PWNDINFO pWndList = NULL;
	LPCSTR pszMsg;
	char szMsgDone[MAX_MAKERMSG + 64];
	int i;

	if (dwDataSize < sizeof (CMDPARA_APPRAISE)) {
		return;
	}
	g_bProcMakerWait = FALSE;
	if ((g_nProcMakerID < 0) || (g_nProcMakerID >= MAX_MAKER)) {
		return;
	}
	for (i = 0; i < g_WndInfo.GetSize (); i ++) {
		if ((g_WndInfo[i]->nType == WNDTYPE_MAKER) && (g_WndInfo[i]->nType2 == MAKERWND_APPRAISE)) {
			pWndList = g_WndInfo[i];
			break;
		}
	}
	if (pWndList == NULL) {
		return;
	}

	switch (pPara->byResult) {
	case APPRAISERESULT_OK:
		/* 鑑定が済んだ行は、鑑定後の名前を残す（代金は消す）。台詞の後に、まだ未鑑定があれば聞き、無ければ見送る */
		AppraiseMarkDone (g_nAppraiseSlot);
		strncpy (szMsgDone, g_aMakerInfo[g_nProcMakerID].szMsgDone[0] ? g_aMakerInfo[g_nProcMakerID].szMsgDone : "鑑定できました。@2", MAX_MAKERMSG - 1);
		szMsgDone[MAX_MAKERMSG - 1] = 0;
		{
			int nLen = (int)strlen (szMsgDone);
			if ((nLen >= 2) && (szMsgDone[nLen - 2] == '@') && (szMsgDone[nLen - 1] == '2')) {
				szMsgDone[nLen - 2] = 0;
			}
		}
		{
			/* 続ける台詞は作り手のデータ（無ければ既定）。頭に @1 を足して前の文の次の行にする */
			const char *pszNext = (AppraiseCountUnknown () > 0) ? g_aMakerInfo[g_nProcMakerID].szMsgMore : g_aMakerInfo[g_nProcMakerID].szMsgEnd;
			if (pszNext[0] == 0) {
				pszNext = (AppraiseCountUnknown () > 0) ? "他にも鑑定するものはあるかい？@2" : "また何かあればもっておいで。@2";
			}
			strncat (szMsgDone, "@1", sizeof (szMsgDone) - strlen (szMsgDone) - 1);
			strncat (szMsgDone, pszNext, sizeof (szMsgDone) - strlen (szMsgDone) - 1);
		}
		pszMsg = szMsgDone;
		break;
	case APPRAISERESULT_LACKGOLD:
		pszMsg = g_aMakerInfo[g_nProcMakerID].szMsgLack[0] ? g_aMakerInfo[g_nProcMakerID].szMsgLack : "代金が足りないようです。@2";
		break;
	default:
		pszMsg = "それは鑑定できないようです。@2";
		break;
	}
	MakerSetMsg (pWndList, pszMsg);
	/* 鑑定済みになった分、一覧から減る */
	{
		int anList[MAX_MYITEM];
		int nCount = AppraiseGetList (anList, MAX_MYITEM);
		MakerScrollFit (pWndList, (int)pWndList->byData1 + pWndList->nData1, nCount);
	}
	g_dwActiveMsgID = pWndList->dwID;
	pWndList->dwTimeDrawStart = 0;
	g_bDraw = TRUE;
}


/* ========================================================================= */
/* 関数名：RecvDataProcNPCROUTE												 */
/* 内容：受信データ処理(NPCの巡回ルート)									 */
/* ========================================================================= */
void RecvDataProcNPCROUTE(PBYTE pData, DWORD dwDataSize)
{
	if (dwDataSize < sizeof (CMDPARA_NPCROUTE)) {
		return;
	}
	NpcRouteOnRecv (pData);
}

/* ========================================================================= */
/* 関数名：RecvDataProcDUNGEONSEL											 */
/* 内容：受信データ処理(番外編ダンジョンの入る姿の一覧を開く・閉じる)		 */
/* ========================================================================= */
void RecvDataProcDUNGEONSEL(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DUNGEONSEL pPara = (PCMDPARA_DUNGEONSEL)pData;
	int i;

	if (dwDataSize < offsetof (CMDPARA_DUNGEONSEL, szTitle)) {
		return;
	}
	/* 開始マスを踏んだ時の「ダンジョンから抜けますか？」：姿選びの窓とは別に、はい・いいえだけを出す・閉じる */
	if ((pPara->byType == DUNGEONSEL_LEAVEASK) || (pPara->byType == DUNGEONSEL_LEAVECLOSE)) {
		/* 開いている同じ確認は閉じる（踏み直した時は出し直し） */
		for (i = g_WndInfo.GetSize () - 1; i >= 0; i --) {
			PWNDINFO pOld = g_WndInfo[i];
			if ((pOld->nType == WNDTYPE_CONF) && (pOld->nType2 == IDCONFIRMTYPE_DGLEAVE)) {
				EraseWindow (pOld);
				i = min (i, g_WndInfo.GetSize ());
			}
		}
		if ((pPara->byType == DUNGEONSEL_LEAVEASK) && (g_nMyCharID >= 0) && (dwDataSize > offsetof (CMDPARA_DUNGEONSEL, szTitle))) {
			char szTmp[sizeof (pPara->szTitle) + 4];

			pPara->szTitle[sizeof (pPara->szTitle) - 1] = 0;
			_snprintf (szTmp, sizeof (szTmp) - 1, "%s@2", pPara->szTitle);
			szTmp[sizeof (szTmp) - 1] = 0;
			/* 初めは「いいえ」にカーソルを置く。出てから0.4秒は決定を受け付けない（連打対策） */
			PWNDINFO pConf = MakeWindowCONF (16 * 20, 16 * 10, IDCONFIRMTYPE_DGLEAVE);
			pConf->nData1 = 1;
			pConf->nData2 = (int)(((g_aCharInfo[g_nMyCharID]->dwX & 0xFFFF) << 16) | (g_aCharInfo[g_nMyCharID]->dwY & 0xFFFF));
			pConf->dwData = timeGetTime ();
			g_WndInfo.Add (pConf);
			g_dwActiveMsgID = pConf->dwID;

			PWNDINFO pMsg = MakeWindowMSG (szTmp, FALSE);
			pMsg->pParent = pConf;
			pConf->pChild = pMsg;
			g_WndInfo.Add (pMsg);
		}
		g_bDraw = TRUE;
		return;
	}
	/* 台詞はお店と同じく一覧の子にする。残り時間の更新では前の台詞を引き継ぐ。 */
	PWNDINFO pReception = NULL;
	if (pPara->byType == DUNGEONSEL_OPEN) {
		for (i = 0; i < g_WndInfo.GetSize (); i ++) {
			PWNDINFO pMsg = g_WndInfo[i];
			if ((pMsg->nType == WNDTYPE_MSG) && pMsg->bDungeonReception) {
				pReception = pMsg;
				if (pMsg->pParent) ((PWNDINFO)pMsg->pParent)->pChild = NULL;
				pMsg->pParent = NULL;
				break;
			}
		}
	}
	/* 開いている選択窓は一度閉じる */
	for (i = g_WndInfo.GetSize () - 1; i >= 0; i --) {
		if (((PWNDINFO)g_WndInfo[i])->nType == WNDTYPE_DUNGEONSEL) {
			EraseWindow ((PWNDINFO)g_WndInfo[i]);
			i = min (i, g_WndInfo.GetSize ());
		}
	}
	/* 入口のワープの返事待ちで歩けなくなっているのを解く（選んでいる間は入口の近くにいれば歩いてもよい） */
	g_bEnableMove = TRUE;
	if (pPara->byType == DUNGEONSEL_OPEN) {
		ZeroMemory (&g_DungeonSelInfo, sizeof (g_DungeonSelInfo));
		CopyMemory (&g_DungeonSelInfo, pPara, min (dwDataSize, (DWORD)sizeof (CMDPARA_DUNGEONSEL)));
		g_DungeonSelInfo.szTitle[sizeof (g_DungeonSelInfo.szTitle) - 1] = 0;
		if (g_DungeonSelInfo.byCount > MAX_DGTMPL) {
			g_DungeonSelInfo.byCount = MAX_DGTMPL;
		}
		for (i = 0; i < MAX_DGTMPL; i ++) {
			g_DungeonSelInfo.aszName[i][MAX_DGTMPLNAME - 1] = 0;
		}
		if (g_DungeonSelInfo.byCount > 0) {
			PWNDINFO pWnd = MakeWindowDUNGEONSEL ();
			if (pReception) {
				pReception->pParent = pWnd;
				pWnd->pChild = pReception;
			}
			g_WndInfo.Add (pWnd);
			g_dwActiveMsgID = pWnd->dwID;
		}
	}
	if (pReception && !pReception->pParent) EraseWindow (pReception);
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcTOWNWARP												 */
/* 内容：受信データ処理(町転送の行き先一覧)									 */
/* ========================================================================= */
void RecvDataProcTOWNWARP(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_TOWNWARP pPara = (PCMDPARA_TOWNWARP)pData;
	int i;

	if (dwDataSize < sizeof (CMDPARA_TOWNWARP)) {
		return;
	}
	CopyMemory (&g_TownWarpInfo, pPara, sizeof (CMDPARA_TOWNWARP));
	if (g_TownWarpInfo.byCount > MAX_TOWNWARP + 1) {
		g_TownWarpInfo.byCount = MAX_TOWNWARP + 1;
	}
	/* 名前は必ず終端させる */
	for (i = 0; i <= MAX_TOWNWARP; i ++) {
		g_TownWarpInfo.aszName[i][MAX_TOWNWARPNAME - 1] = 0;
	}
}

/* ========================================================================= */
/* 関数名：QuestListOpen													 */
/* 内容：依頼の一覧（ギルド・思い出の本）の窓を開く							 */
/* ========================================================================= */
PWNDINFO QuestListOpen(BOOL bBook)
{
	/* 返事を待つ間に開いたコマンドが残っていたら閉じる（一覧の下に隠れて閉じられなくなる） */
	for (int nNo = g_WndInfo.GetSize () - 1; nNo >= 0; nNo --) {
		PWNDINFO pWndCmd = (PWNDINFO)g_WndInfo[nNo];
		if ((pWndCmd->nType == WNDTYPE_COMMAND) && (pWndCmd->pParent == NULL)) {
			EraseWindow (pWndCmd);
			nNo = min (nNo, g_WndInfo.GetSize ());
		}
	}
	g_dwMsgIDCommand = 0;
	g_dwQuestWaitTime = 0;
	g_dwQuestStoryMsgID = 0;
	g_szQuestMsg[0] = 0;
	g_bQuestBook = bBook;
	PWNDINFO pWndList = MakeWindowQUEST (QUESTWND_LIST);
	g_WndInfo.Add (pWndList);
	g_dwActiveMsgID = pWndList->dwID;
	return pWndList;
}

/* ========================================================================= */
/* 関数名：QuestStoryGreet													 */
/* 内容：語り部の台詞をメッセージの窓で出す（思い出の本の一覧を開く前）		 */
/*       台詞は NPC の台詞「@r」の後ろの文。空なら既定文。ボタンで送ると一覧が開く */
/* ========================================================================= */
static BOOL s_bQuestGreetBook = FALSE;							/* 台詞を送り終えたら開く一覧が、思い出の本の一覧か（FALSE=ギルドの一覧） */

/* ギルドの窓口の台詞を、一覧の窓といっしょに出す（お店と同じ：台詞を出したまま一覧を操作できる）。
   NPC の台詞「@gNN」の NN の後ろに文があればそれを、無ければサーバーが添えた一言（pszDefault。レベルで依頼を絞った人にだけ届く）を出す。
   どちらも無ければ出さない。台詞の窓は一覧の汎用窓（pWndTmp）に持たせ、一覧を閉じる時にいっしょに消える。入力は一覧のまま */
static void QuestGuildGreet(DWORD dwNpcTblID, const char *pszDefault, PWNDINFO pWndList)
{
	std::string strMsg;
	int nNo;

	nNo = GetCharNo2 (dwNpcTblID);
	if ((nNo >= 0) && (g_aCharInfo[nNo]->pszNpcSpeech != NULL) &&
		(g_aCharInfo[nNo]->pszNpcSpeech[0] == '@') && (g_aCharInfo[nNo]->pszNpcSpeech[1] == 'g')) {
		const char *p = &g_aCharInfo[nNo]->pszNpcSpeech[2];
		while ((*p >= '0') && (*p <= '9')) {
			p ++;
		}
		strMsg = p;
	}
	if (strMsg.empty ()) {
		strMsg = pszDefault;
	}
	if (strMsg.empty () || (pWndList == NULL) || (pWndList->pWndTmp != NULL)) {
		return;
	}
	/* 入力待ちにはせず、出したままにする（台詞の最後が @0・@2 なら @2 にそろえ、無ければ足す） */
	if ((strMsg.size () >= 2) && (strMsg[strMsg.size () - 2] == '@') &&
		((strMsg[strMsg.size () - 1] == '0') || (strMsg[strMsg.size () - 1] == '2'))) {
		strMsg.resize (strMsg.size () - 2);
	}
	strMsg += "@2";
	PWNDINFO pWndMsg = MakeWindowMSG ((LPSTR)strMsg.c_str (), TRUE);
	g_WndInfo.Add (pWndMsg);
	pWndList->pWndTmp = pWndMsg;
	g_dwActiveMsgID = pWndList->dwID;
	g_bDraw = TRUE;
}

void QuestStoryGreet(DWORD dwNpcTblID)
{
	std::string strMsg;
	int nNo;

	g_dwQuestStoryMsgID = 0;
	s_bQuestGreetBook = TRUE;
	nNo = GetCharNo2 (dwNpcTblID);
	if ((nNo < 0) || (g_aCharInfo[nNo]->pszNpcSpeech == NULL) ||
		(g_aCharInfo[nNo]->pszNpcSpeech[0] != '@') || (g_aCharInfo[nNo]->pszNpcSpeech[1] != 'r')) {
		return;
	}
	strMsg = &g_aCharInfo[nNo]->pszNpcSpeech[2];
	if (strMsg.empty ()) {
		strMsg = "思い出の本を開いてみましょうか。";
	}
	/* 送るまで待つ（台詞の最後が入力待ちでなければ足す） */
	if ((strMsg.size () < 2) || (strMsg[strMsg.size () - 2] != '@') ||
		((strMsg[strMsg.size () - 1] != '0') && (strMsg[strMsg.size () - 1] != '2'))) {
		strMsg += "@0";
	}

	/* 返事を待つ間に開いたコマンドが残っていたら閉じる */
	nNo = GetWindowID (g_dwMsgIDCommand);
	if (nNo >= 0) {
		EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
	}
	g_dwMsgIDCommand = 0;
	g_dwQuestWaitTime = 0;

	PWNDINFO pWndMsg = MakeWindowMSG ((LPSTR)strMsg.c_str (), TRUE);
	g_WndInfo.Add (pWndMsg);
	g_dwActiveMsgID = pWndMsg->dwID;
	g_dwQuestStoryMsgID = pWndMsg->dwID;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：QuestStoryGreetEnd												 */
/* 内容：語り部の台詞の窓が閉じられた時（台詞を送り終わった時）、一覧を開く	 */
/* ========================================================================= */
void QuestStoryGreetEnd(DWORD dwMsgID)
{
	if ((g_dwQuestStoryMsgID == 0) || (g_dwQuestStoryMsgID != dwMsgID)) {
		return;
	}
	g_dwQuestStoryMsgID = 0;
	if (QuestFindWindow (QUESTWND_LIST) == NULL) {
		PWNDINFO pWndList = QuestListOpen (s_bQuestGreetBook);
		/* カーソルと表示位置を一覧の中に収める */
		pWndList->nData1 = 0;
		pWndList->nData2 = 0;
		pWndList->dwTimeDrawStart = 0;
	}
	g_bDraw = TRUE;
}

/* 窓口のあいさつの窓が出ていたら閉じる（導入・受けた/達成の台詞の窓が同じ場所に重なって、下にあいさつが透けるため） */
static void QuestGreetClose(PWNDINFO pWndList)
{
	if ((pWndList != NULL) && (pWndList->pWndTmp != NULL)) {
		EraseWindow ((PWNDINFO)pWndList->pWndTmp);
		pWndList->pWndTmp = NULL;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcQUEST												 */
/* 内容：受信データ処理(ギルドの仕事依頼：一覧・結果)						 */
/* ========================================================================= */
void RecvDataProcQUEST(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_QUEST pPara = (PCMDPARA_QUEST)pData;
	PWNDINFO pWndList;

	if (dwDataSize < sizeof (CMDPARA_QUEST)) {
		return;
	}
	/* 文字列は必ず終端させる */
	pPara->szName[MAX_QUESTNAME - 1] = 0;
	pPara->szExplain[MAX_QUESTMSG - 1] = 0;
	pPara->szGoal[MAX_QUESTGOAL - 1] = 0;
	pPara->szReward[MAX_QUESTGOAL - 1] = 0;
	pPara->szMsg[MAX_QUESTMSG - 1] = 0;

	pWndList = QuestFindWindow (QUESTWND_LIST);

	switch (pPara->byType) {
	case QUESTCMD_LISTITEM:
	case QUESTCMD_STORYITEM:	/* 思い出の本の一覧（語り部に話した返事）。ギルドの一覧と同じ窓に出す */
		/* 頼んでいない（開いていない・返事待ちでもない）のに届いた一覧は捨てる */
		if ((pWndList == NULL) && !((g_dwQuestStoryMsgID != 0) && (GetWindowID (g_dwQuestStoryMsgID) >= 0)) &&
			((g_dwQuestWaitTime == 0) || (timeGetTime () - g_dwQuestWaitTime > QUEST_WAITMAX))) {
			g_dwQuestWaitTime = 0;
			return;
		}
		g_dwQuestGuildTblID = pPara->dwNpcTblID;
		if (pPara->byCount == 0) {
			g_nQuestListCount = 0;
		} else {
			if ((pPara->byIndex >= MAX_QUESTLIST) || (pPara->byIndex >= pPara->byCount)) {
				return;
			}
			/* 一覧の先頭が来たら作り直し */
			if (pPara->byIndex == 0) {
				g_nQuestListCount = 0;
			}
			PQUESTLISTITEM pItem = &g_aQuestList[pPara->byIndex];
			pItem->byMark = pPara->byMark;
			pItem->wQuestID = pPara->wQuestID;
			strcpy (pItem->szName, pPara->szName);
			strcpy (pItem->szExplain, pPara->szExplain);
			strcpy (pItem->szGoal, pPara->szGoal);
			strcpy (pItem->szReward, pPara->szReward);
			pItem->byIntro = pPara->byIntro;
			if ((int)pPara->byIndex + 1 > g_nQuestListCount) {
				g_nQuestListCount = (int)pPara->byIndex + 1;
			}
		}
		if (pWndList == NULL) {
			if (pPara->byType == QUESTCMD_STORYITEM) {
				/* 語り部に話した最初の返事：先に語り部の台詞を出し、送ったら（閉じたら）一覧を開く。
				   一覧の続きのデータは、台詞を出している間もここで溜めておく */
				if ((g_dwQuestStoryMsgID == 0) || (GetWindowID (g_dwQuestStoryMsgID) < 0)) {
					QuestStoryGreet (pPara->dwNpcTblID);
				}
				if (g_dwQuestStoryMsgID != 0) {
					g_bDraw = TRUE;
					return;
				}
			}
			/* ギルドの人に話した返事：一覧の窓を開く */
			pWndList = QuestListOpen (pPara->byType == QUESTCMD_STORYITEM);
			/* ギルドの窓口の台詞は、一覧を開くのといっしょに出す（先頭のデータが来た時だけ） */
			if ((pPara->byType == QUESTCMD_LISTITEM) && (pPara->byIndex == 0)) {
				QuestGuildGreet (pPara->dwNpcTblID, pPara->szMsg, pWndList);
			}
		}
		/* カーソルと表示位置を一覧の中に収める */
		if (pWndList->nData1 >= g_nQuestListCount) {
			pWndList->nData1 = max (g_nQuestListCount - 1, 0);
		}
		if (pWndList->nData2 > pWndList->nData1) {
			pWndList->nData2 = pWndList->nData1;
		}
		if (pWndList->nData1 >= pWndList->nData2 + QUEST_LISTROWS) {
			pWndList->nData2 = pWndList->nData1 - QUEST_LISTROWS + 1;
		}
		pWndList->dwTimeDrawStart = 0;
		g_bDraw = TRUE;
		break;

	case QUESTCMD_INTRO:
		/* 導入のお話：一覧を開いたまま、メッセージの窓で 1 ページずつ読ませる。読み終わったら受けるかの確認（QuestIntroEnd）。
		   一覧が閉じている・すでに読んでいる最中・本文が無い時は捨てる。本文は構造体の後ろに終端付きで続く */
		if ((pWndList != NULL) && (pWndList->pChild == NULL) && (g_dwQuestIntroMsgID == 0) && !g_bQuestBook &&
			(dwDataSize > sizeof (CMDPARA_QUEST))) {
			const char *pszIntro = (const char *)(pData + sizeof (CMDPARA_QUEST));
			size_t nLen = strnlen (pszIntro, dwDataSize - sizeof (CMDPARA_QUEST));
			std::string strMsg (pszIntro, nLen);

			if (nLen > 0) {
				/* 送り終わるまで待つ（最後が入力待ち・終わりでなければ入力待ちを足す） */
				if ((strMsg.size () < 2) || (strMsg[strMsg.size () - 2] != '@') ||
					((strMsg[strMsg.size () - 1] != '0') && (strMsg[strMsg.size () - 1] != '2'))) {
					strMsg += "@0";
				}
				QuestGreetClose (pWndList);
				PWNDINFO pWndMsg = MakeWindowMSG ((LPSTR)strMsg.c_str (), TRUE);
				pWndMsg->wMsgQuestIntro = pPara->wQuestID;
				/* 一覧の子にして、閉じたら入力先が一覧に戻るようにする */
				pWndMsg->pParent = pWndList;
				pWndList->pChild = pWndMsg;
				g_WndInfo.Add (pWndMsg);
				g_dwActiveMsgID = pWndMsg->dwID;
				g_dwQuestIntroMsgID = pWndMsg->dwID;
				g_wQuestIntroID = pPara->wQuestID;
				g_bDraw = TRUE;
			}
		}
		break;

	case QUESTCMD_RESULT:
		{
			/* 受けた時・達成した時の台詞は、一覧の子のメッセージ窓（導入のお話と同じ作り）で 1 ページずつ読ませる。
			   一覧が閉じている・ほかのメッセージ窓が出ている・思い出の本・台詞が空の時は出せないので、システムメッセージに出す。
			   取り消し・思い出・断り（NG）は今までどおりシステムメッセージと詳細欄 */
			BOOL bMsgWnd = FALSE;

			if (pPara->szMsg[0] && (pWndList != NULL) && (pWndList->pChild == NULL) && (g_dwQuestIntroMsgID == 0) && !g_bQuestBook &&
				((pPara->byResult == QUESTRESULT_ACCEPT) || (pPara->byResult == QUESTRESULT_DONE))) {
				std::string strMsg (pPara->szMsg);

				/* 送り終わるまで待つ（最後が入力待ち・終わりでなければ入力待ちを足す） */
				if ((strMsg.size () < 2) || (strMsg[strMsg.size () - 2] != '@') ||
					((strMsg[strMsg.size () - 1] != '0') && (strMsg[strMsg.size () - 1] != '2'))) {
					strMsg += "@0";
				}
				QuestGreetClose (pWndList);
				PWNDINFO pWndMsg = MakeWindowMSG ((LPSTR)strMsg.c_str (), TRUE);
				pWndMsg->wMsgQuestIntro = pPara->wQuestID;		/* キャンセル（B・ESC）で閉じられるようにする（g_dwQuestIntroMsgID は 0 のままなので、閉じても確認は出ない） */
				/* 一覧の子にして、閉じたら入力先が一覧に戻るようにする */
				pWndMsg->pParent = pWndList;
				pWndList->pChild = pWndMsg;
				g_WndInfo.Add (pWndMsg);
				g_dwActiveMsgID = pWndMsg->dwID;
				bMsgWnd = TRUE;
				/* 達成のお礼は、読み終わったら（キャンセルでも）一覧の窓も閉じる */
				g_dwQuestDoneMsgID = (pPara->byResult == QUESTRESULT_DONE) ? pWndMsg->dwID : 0;
			}
			if (!bMsgWnd && pPara->szMsg[0]) {
				AddSysMsg (pPara->szMsg, (pPara->byResult == QUESTRESULT_NG) ? RGB (255, 200, 200) : RGB (255, 255, 255));
			}
			if (pWndList) {
				/* 窓の詳細欄にも出して（メッセージ窓で出した時は空にして）、一覧を取り直す（印が変わるため） */
				_snprintf (g_szQuestMsg, sizeof (g_szQuestMsg) - 1, "%s", bMsgWnd ? "" : pPara->szMsg);
				g_szQuestMsg[sizeof (g_szQuestMsg) - 1] = 0;
				pWndList->dwTimeDrawStart = 0;
				SendCmdQUEST (g_bQuestBook ? QUESTCMD_STORYREQ : QUESTCMD_LISTREQ, 0, g_dwQuestGuildTblID);
			}
			g_bDraw = TRUE;
		}
		break;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcQUESTSTATE											 */
/* 内容：受信データ処理(依頼の進み具合。自分と仲間の分)						 */
/* ========================================================================= */
void RecvDataProcQUESTSTATE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_QUESTSTATE pPara = (PCMDPARA_QUESTSTATE)pData;
	PWNDINFO pWnd;
	int i;

	/* 依頼の分（byStoryCount の手前まで）は必ず届く。物語の分は可変長（古いサーバーからは届かない） */
	if (dwDataSize < offsetof (CMDPARA_QUESTSTATE, byStoryCount)) {
		return;
	}
	ZeroMemory (&g_QuestState, sizeof (CMDPARA_QUESTSTATE));
	CopyMemory (&g_QuestState, pPara, min (dwDataSize, (DWORD)sizeof (CMDPARA_QUESTSTATE)));
	if (g_QuestState.byCount > MAX_PARTYMEMBER) {
		g_QuestState.byCount = MAX_PARTYMEMBER;
	}
	/* 物語の目的は、届いたバイト数に収まる件数だけ使う */
	if (dwDataSize < offsetof (CMDPARA_QUESTSTATE, aStory)) {
		g_QuestState.byStoryCount = 0;
	}
	if (g_QuestState.byStoryCount > MAX_STORYGOAL) {
		g_QuestState.byStoryCount = MAX_STORYGOAL;
	}
	if (offsetof (CMDPARA_QUESTSTATE, aStory) + sizeof (STORYGOALENTRY) * g_QuestState.byStoryCount > dwDataSize) {
		g_QuestState.byStoryCount = (BYTE)((dwDataSize - offsetof (CMDPARA_QUESTSTATE, aStory)) / sizeof (STORYGOALENTRY));
	}
	/* 文字列は必ず終端させる */
	for (i = 0; i < MAX_PARTYMEMBER; i ++) {
		g_QuestState.aEntry[i].szCharName[MAX_CHARNAMEBUF - 1] = 0;
		g_QuestState.aEntry[i].szQuestName[MAX_QUESTNAME - 1] = 0;
		g_QuestState.aEntry[i].szGoal[MAX_QUESTGOAL - 1] = 0;
	}
	for (i = 0; i < MAX_STORYGOAL; i ++) {
		g_QuestState.aStory[i].szName[MAX_QUESTNAME - 1] = 0;
		g_QuestState.aStory[i].szGoal[MAX_QUESTGOAL - 1] = 0;
	}
	pWnd = QuestFindWindow (QUESTWND_STATE);
	if (pWnd) {
		pWnd->dwTimeDrawStart = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINQUEST											 */
/* 内容：受信データ処理(管理者ウィンドウのギルドの依頼の編集)				 */
/*       一覧の 1 件・書き込みの結果が届く									 */
/* ========================================================================= */
void RecvDataProcADMINQUEST(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINQUEST pPara = (PCMDPARA_ADMINQUEST)pData;

	if (dwDataSize < sizeof (CMDPARA_ADMINQUEST)) {
		return;
	}
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	AdminQuestOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINSTORY											 */
/* 内容：受信データ処理(管理者ウィンドウの思い出の本の編集)					 */
/*       一覧の 1 件・書き込みの結果が届く									 */
/* ========================================================================= */
void RecvDataProcADMINSTORY(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINSTORY pPara = (PCMDPARA_ADMINSTORY)pData;

	if (dwDataSize < sizeof (CMDPARA_ADMINSTORY)) {
		return;
	}
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	AdminStoryOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINFLAGGROUP										 */
/* 内容：受信データ処理(管理者ウィンドウのフラグのグループの編集)			 */
/*       一覧の 1 件・書き込みの結果が届く									 */
/* ========================================================================= */
void RecvDataProcADMINFLAGGROUP(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINFLAGGROUP pPara = (PCMDPARA_ADMINFLAGGROUP)pData;

	if (dwDataSize < sizeof (CMDPARA_ADMINFLAGGROUP)) {
		return;
	}
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	AdminFlagGroupOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINTRIALROOM										 */
/* 内容：受信データ処理(管理者ウィンドウのお試し個室の編集)					 */
/*       一覧の 1 件・書き込みの結果が届く									 */
/* ========================================================================= */
void RecvDataProcADMINTRIALROOM(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINTRIALROOM pPara = (PCMDPARA_ADMINTRIALROOM)pData;

	if (dwDataSize < sizeof (CMDPARA_ADMINTRIALROOM)) {
		return;
	}
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	AdminTrialRoomOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINFLAGNAME										 */
/* 内容：受信データ処理(管理者ウィンドウのフラグの名前表の編集)				 */
/*       一覧の続き・書き込みの結果が届く（画面は無いので覚えておくだけ）		 */
/* ========================================================================= */
void RecvDataProcADMINFLAGNAME(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINFLAGNAME pPara = (PCMDPARA_ADMINFLAGNAME)pData;

	if (dwDataSize < sizeof (CMDPARA_ADMINFLAGNAME)) {
		return;
	}
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	AdminFlagNameOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINTALK											 */
/* 内容：受信データ処理(管理者ウィンドウの会話データの編集)					 */
/*       一覧の 1 件・書き込みの結果が届く（画面は無いので覚えておくだけ）		 */
/* ========================================================================= */
void RecvDataProcADMINTALK(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINTALK pPara = (PCMDPARA_ADMINTALK)pData;

	/* マップの名前・使用先は小さい別の形（会話セット 1 件を載せない） */
	if ((dwDataSize >= sizeof (CMDPARA_ADMINTALKUSE)) &&
		((pPara->byCmdSub == ADMINTALK_MAP) || (pPara->byCmdSub == ADMINTALK_USE))) {
		AdminTalkOnRecv (pPara);
		return;
	}
	if (dwDataSize < sizeof (CMDPARA_ADMINTALK)) {
		return;
	}
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	AdminTalkOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINCHARFLAG										 */
/* 内容：受信データ処理(管理者ウィンドウのキャラのフラグ)					 */
/*       キャラの印・数値・変更の結果が届く（画面は無いので覚えておくだけ）	 */
/* ========================================================================= */
void RecvDataProcADMINCHARFLAG(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINCHARFLAG pPara = (PCMDPARA_ADMINCHARFLAG)pData;

	if (dwDataSize < sizeof (CMDPARA_ADMINCHARFLAG)) {
		return;
	}
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	AdminCharFlagOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINCHEST											 */
/* 内容：受信データ処理(管理者ウィンドウのキャラの開けた宝箱の記録)			 */
/*       全宝箱の一覧・キャラの記録・変更の結果が届く（画面は覚えた物を見る）*/
/* ========================================================================= */
void RecvDataProcADMINCHEST(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINCHEST pPara = (PCMDPARA_ADMINCHEST)pData;

	if (dwDataSize < sizeof (CMDPARA_ADMINCHEST)) {
		return;
	}
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	AdminChestOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINSWAP											 */
/* 内容：受信データ処理(管理者ウィンドウの「印で変わるマス・宝箱」)			 */
/*       マップの差し替え表・変更の結果が届く（画面が開いていれば更新する）	 */
/* ========================================================================= */
void RecvDataProcADMINSWAP(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINSWAP pPara = (PCMDPARA_ADMINSWAP)pData;

	if (dwDataSize < sizeof (CMDPARA_ADMINSWAP)) {
		return;
	}
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	MapSwapDlgOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcTALKMSG												 */
/* 内容：受信データ処理(会話データで選ばれた台詞)							 */
/*       普通の町の人に話しかけた時と同じ会話の窓（ページ送りあり）で出す。	 */
/*       台詞はサーバーが話しかけた本人にだけ送ってくる						 */
/* ========================================================================= */
void RecvDataProcTALKMSG(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_TALKMSG pPara = (PCMDPARA_TALKMSG)pData;
	PWNDINFO pWndTmp;
	DWORD dwSize;

	if (g_byGameState < GAMESTATE_MOVE) {
		return;
	}
	if (dwDataSize < sizeof (CMDPARA_TALKMSG)) {
		return;
	}
	/* 届いた大きさより長い申告は、届いた分までにする */
	dwSize = pPara->wSize;
	if (dwSize > dwDataSize - sizeof (CMDPARA_TALKMSG)) {
		dwSize = dwDataSize - sizeof (CMDPARA_TALKMSG);
	}
	if (dwSize == 0) {
		return;
	}

	LPSTR pszTmp = new char[dwSize + 1];
	ZeroMemory (pszTmp, dwSize + 1);
	memcpy (pszTmp, pData + sizeof (CMDPARA_TALKMSG), dwSize);

	BOOL bDungeonReception = DungeonReceptionMessage (pszTmp);
	/* 開いたままの前の会話の窓は、この窓に置き換わる。前の窓の「閉じた知らせ」は送らない
	   （サーバーが今の話で保留した見え直し・寸劇を、今の台詞を読み終える前に送らせないため。閉じた知らせはこの窓が閉じる時に送る） */
	for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
		if (g_WndInfo[i]->nType == WNDTYPE_MSG) {
			g_WndInfo[i]->bTalkClose = FALSE;
		}
	}
	pWndTmp = MakeWindowMSG (pszTmp, TRUE);
	pWndTmp->bDungeonReception = bDungeonReception;
	/* 窓を閉じたらサーバーへ CMD_TALKCLOSE を送る（会話で印・数値が動いた時、サーバーは人の出入り・マス・レイヤー・目的・寸劇を、窓を閉じてから送ってくる） */
	pWndTmp->bTalkClose = !bDungeonReception;
	SAFE_DELETE_ARRAY (pszTmp);
	/* 台詞の最後に「@y」（はい・いいえで聞く行）があった時、答えを送る相手になる NPC を覚えておく */
	pWndTmp->dwData = pPara->dwTblID;
	/* NPC の長い話は、キャンセルで残りを早送りできる（音・アイテム取得などの制御コードは順に処理し、はい・いいえや項目選びで止まる） */
	pWndTmp->bMsgSkip = TRUE;
	g_WndInfo.Add (pWndTmp);
	g_dwActiveMsgID = pWndTmp->dwID;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcTALKCLOSE											 */
/* 内容：受信データ処理(台詞の途中の「ここで反映」（@v）への返事)			 */
/*       サーバーが保留していた見え直し・寸劇を送り終えた合図。寸劇が始まって	 */
/*       いれば先に届いている（同じ通信路で順に届く）。待っている窓の数を 1 つ	 */
/*       減らす（窓の側が、寸劇の終わりも待ってから台詞の続きを流す）			 */
/* ========================================================================= */
void RecvDataProcTALKCLOSE(PBYTE pData, DWORD dwDataSize)
{
	for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
		if ((g_WndInfo[i]->nType == WNDTYPE_MSG) && (g_WndInfo[i]->nTalkViewWait > 0)) {
			g_WndInfo[i]->nTalkViewWait --;
			g_bDraw = TRUE;
			return;
		}
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINUNDO											 */

/* 内容：受信データ処理(管理者画面の「元に戻す」)							 */
/* ========================================================================= */
void RecvDataProcADMINUNDO(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINUNDO pPara = (PCMDPARA_ADMINUNDO)pData;

	/* 案内文を必ず終端させる */
	pPara->szMsg[sizeof (pPara->szMsg) - 1] = 0;
	AdminUndoOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINSPACE											 */
/* 内容：受信データ処理(管理者の空間の切り替え)								 */
/*       空間の一覧と、いま居る空間・切り替えの結果が届く					 */
/* ========================================================================= */
void RecvDataProcADMINSPACE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ADMINSPACE pPara = (PCMDPARA_ADMINSPACE)pData;
	int i;

	if (dwDataSize < sizeof (CMDPARA_ADMINSPACE)) {
		return;
	}
	/* 一覧の数と文字列を必ず範囲内・終端させる */
	if (pPara->byCount > MAX_ADMINSPACE) {
		pPara->byCount = MAX_ADMINSPACE;
	}
	for (i = 0; i < MAX_ADMINSPACE; i ++) {
		pPara->aEntry[i].szQuest[sizeof (pPara->aEntry[i].szQuest) - 1] = 0;
		pPara->aEntry[i].szMap[sizeof (pPara->aEntry[i].szMap) - 1] = 0;
	}
	AdminSpaceOnRecv (pPara);
}

/* ========================================================================= */
/* 関数名：RecvDataProcWEBACCOUNT											 */
/* 内容：受信データ処理(ブラウザ版のアカウント関係)							 */
/* ========================================================================= */
void RecvDataProcWEBACCOUNT(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_WEBACCOUNT pPara = (PCMDPARA_WEBACCOUNT)pData;

	switch (pPara->byCmdSub) {
	case WEBACC_TOKEN:			/* 端末トークン通知 */
		pPara->szToken[MAX_WEBTOKEN] = 0;
		if (strlen (pPara->szToken) == MAX_WEBTOKEN) {
			WebAccSaveToken (pPara->szToken);
		}
		break;

	case WEBACC_OPTBGM:			/* 音楽ON/OFFのアカウント設定 */
		/*
		 * ログインした直後に届く。ログイン画面の曲は設定に関係なく鳴らしているので、
		 * ここでは覚えるだけで、マップに入った時の PlayBGM (0) から効く。
		 * 端末の ini にも書いておき、次のログイン画面までの既定にする。
		 */
		if ((pPara->byData == OPTBGM_ON) || (pPara->byData == OPTBGM_OFF)) {
			g_bBGMONOFF = (pPara->byData == OPTBGM_ON) ? TRUE : FALSE;
			if (!g_bBGMONOFF && (g_byGameState != GAMESTATE_LOGIN)) {
				StopBGM ();
			}
			SaveIniOption ();
		}
		break;

	case WEBACC_OPENSHEET:		/* サッカーの指示書の登録ページを開く（受付に「指示書登録」と話した時に届く） */
		WebAccOpenSheet ();
		break;

	case WEBACC_OPTMAGICBAR:	/* 特技ショートカットの帯の表示設定（ログインした直後に届く） */
		g_bMagicBar = (pPara->byData == OPTMAGICBAR_HIDE) ? FALSE : TRUE;
		g_bDraw = TRUE;
		break;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAGICKEY												 */
/* 内容：受信データ処理(特技ショートカット)									 */
/*       ログインした直後に、登録している全枠が届く							 */
/* ========================================================================= */
void RecvDataProcMAGICKEY(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_MAGICKEY pPara = (PCMDPARA_MAGICKEY)pData;

	if (pPara->byCmdSub == MAGICKEY_ALL) {
		CopyMemory (g_abyMagicKey, pPara->abyMagicKey, sizeof (g_abyMagicKey));
		CopyMemory (g_awKeyItem, pPara->awKeyItem, sizeof (g_awKeyItem));
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHGSTATE												 */
/* 内容：受信データ処理(状態遷移)											 */
/* 日付：2003/05/05															 */
/* ========================================================================= */
void RecvDataProcCHGSTATE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;

	g_byGameState = pPara->byData;
	if (g_byGameState != GAMESTATE_MOVE) {
		AutoMapReset ();		/* 探索マップ：ゲームの中でなくなったら（ログアウトなど）全部消す */
	}
	if (g_byGameState == GAMESTATE_MOVE) {
		MakeMsgLogWindow ();
		MakeDebugWindow ();
		MakeBalloonWindow ();
	}
	int i;
	/* マップパーツのアニメーションカウンタを初期化 */
	DWORD dwTmp = timeGetTime ();
	for (i = 0; i < g_wCountMapParts; i ++) {
		PMAPPARTSINFO pParts = (PMAPPARTSINFO)&g_pMapPartsInfo[i];
		g_dwTimeLastMapParts = timeGetTime ();
		pParts->dwLastAnime = g_dwTimeLastMapParts;
		pParts->byAnimeNo = 0;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAPINFO												 */
/* 内容：受信データ処理(マップ情報通知)										 */
/* 日付：2003/05/04															 */
/* ========================================================================= */
/* マップ情報を受け取ったら、自分のキャラ情報が届いた時に戦闘モードをサーバーへ知らせ直す。
   サーバーとクライアントで戦闘モードの覚えが食い違うと、Z の「ついていく」が効かなくなるので、
   マップを移るたびにクライアントの状態に合わせ直す */
static BOOL s_bBattleModeResync = FALSE;
static void BattleModeResync(void)
{
	if (s_bBattleModeResync && (g_nMyCharID >= 0)) {
		s_bBattleModeResync = FALSE;
		/* 戦闘のないマップ（町など）へ入ったら戦闘モードを解除する
		   （戦闘モードのまま町へ戻ると、冒険者登録所で転職できなかった） */
		if (g_bBattleMode && g_pMapInfo && ((g_pMapInfo->byFlg & MAPFLG_BATTLE) == 0)) {
			g_bBattleMode = FALSE;
		}
		SendCmdBATTLEMODE (g_bBattleMode);
	}
}

void RecvDataProcMAPINFO(PBYTE pData, DWORD dwDataSize)
{
	/* 取り引き中？ */
	if (g_pTradeInfo) {
		SendCmdTRADE (g_pTradeInfo->dwTblID, CMDTRADE_OUT);
		if (g_nMyCharID >= 0) {
			SendCmdTRADE (g_aCharInfo[g_nMyCharID]->dwTblID, CMDTRADE_OUT);
		}
	}

	/* 入退場・帰還・空間切替もここを通る。コマンドの子窓・発言欄も通常の後始末で閉じる。
	   別管理のメッセージログ・吹き出し・デバッグ窓は残す。 */
	AllEraseWindow ();
	g_dwActiveMsgID = 0;
	g_dwMsgIDSubGame = 0;
	g_bEnableMove = TRUE;
	g_nProcShopID = -1;
#ifdef __EMSCRIPTEN__
	SboWebCloseMapInput ();
#endif

	BOOL bClChg = FALSE;
	if (g_pMapInfo->clChg) {
		bClChg = TRUE;
	}

	int i, j;
	/* キャラ情報を全て消去 */
	for (i = 0; i < g_aCharInfo.GetSize (); i ++) {
		DeleteChar (i);
	}
	g_aCharInfo.RemoveAll ();
	g_nMyCharID = -1;
	s_bBattleModeResync = TRUE;
	g_wLastProcSecond = 0xFFFF;
	/* 参加中のサブゲーム情報をクリア */
	if (g_pSubGameInfoPlay) {
		SAFE_DELETE_ARRAY (g_pSubGameInfoPlay->pInfo);
	}
	SAFE_DELETE (g_pSubGameInfoPlay);

	i = GetWindowID (g_dwMsgIDSubGame);
	if (i >= 0) {
		EraseWindow ((PWNDINFO)g_WndInfo[i]);
	}
	if (g_dwMsgIDCommand > 0) {
		i = GetWindowID (g_dwMsgIDCommand);
		if (i >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[i]);
		}
	}
	g_nProcMsg = 0;
	SAFE_DELETE (g_pTargetSelectInfo);

	/* オブジェクト情報を開放 */
	for (i = 0; i < g_aObjInfo.GetSize (); i ++) {
		POBJINFO pObj = g_aObjInfo[i];
		if (pObj->pAnimeInfo) {
			SAFE_DELETE_ARRAY (pObj->pAnimeInfo);
		}
	}
	g_aObjInfo.RemoveAll ();
	g_nProcObj = 0;
	/* 放送はマップごとに許可が違うので普通に戻す。パーティ発言はマップを移っても続ける */
	if (g_bySpeechMode != 3) {
		g_bySpeechMode = 0;
	}
	g_bMoving = FALSE;

	StopBGM ();

	/* 現在のマップ情報を開放 */
	if (g_pMapInfo) {
		if (g_pMapInfo->pShopInfo) {
			for (int j = 0; j < g_pMapInfo->byCountShop; j ++) {
				PSHOPINFO pShop = &g_pMapInfo->pShopInfo[j];
				for (int k = 0; k < MAX_SHOPMSG; k ++) {
					SAFE_DELETE_ARRAY (pShop->apMsg[k]);
				}
			}
		}
		SAFE_DELETE_ARRAY (g_pMapInfo->pszName);
		SAFE_DELETE_ARRAY (g_pMapInfo->pShopInfo);
		SAFE_DELETE_ARRAY (g_pMapInfo->pwMap);
		SAFE_DELETE_ARRAY (g_pMapInfo->pbyFlg);
		SAFE_DELETE_ARRAY (g_pMapInfo->pdwMapChar);
	}
	MapPendClear ();		/* 台詞の窓の間に溜めた差し替え・寸劇は前のマップの分なので捨てる */
	SceneEnd ();			/* 再生中の寸劇も、前のマップの分なので捨てる */
	MapSwapReset ();		/* 印で変わるマスの差し替え（マップ情報を作り直すので、置き換えた記録は捨てる） */
	MapLayerReset ();		/* レイヤーの差し替えも同じ */

	/* 一度見た所の記録を消す(迷路の作り直しなどで形が変わるので) */
	ResetMapViewSeen ();

	PMAPINFO pMap = &((PCMDPARA_MAPINFO)pData)->MapInfo;
	CopyMemory (g_pMapInfo, pMap, sizeof (MAPINFO));
	g_pMapInfo->pszName = NULL;
	g_pMapInfo->pbyRoofLV = NULL;
	g_pMapInfo->bySwapCount = 0;		/* サーバーは 0 で送ってくる。念のため */
	AutoMapOnMapInfo (g_pMapInfo->dwID);	/* 探索マップ：別のマップへ移ったら消す */

	g_pMapInfo->pwMap = new WORD[pMap->nCX * pMap->nCY];
	CopyMemory ((PBYTE)g_pMapInfo->pwMap, (PBYTE)pData + sizeof (CMDPARA_MAPINFO),
			pMap->nCX * pMap->nCY * sizeof (WORD));

	g_pMapInfo->pdwMapChar = new DWORD[pMap->nCX * pMap->nCY];
	ZeroMemory ((PBYTE)g_pMapInfo->pdwMapChar, pMap->nCX * pMap->nCY * sizeof (DWORD));

	g_pMapInfo->pbyFlg = new BYTE[pMap->nCX * pMap->nCY];
	ZeroMemory ((PBYTE)g_pMapInfo->pbyFlg, pMap->nCX * pMap->nCY);

	PBYTE pDataTmp = pData + sizeof (CMDPARA_MAPINFO) + (pMap->nCX * pMap->nCY * sizeof (WORD));

	/* 店がある？ */
	if (g_pMapInfo->byCountShop) {
		g_pMapInfo->pShopInfo = new SHOPINFO[g_pMapInfo->byCountShop];
		ZeroMemory (g_pMapInfo->pShopInfo, sizeof (SHOPINFO) * g_pMapInfo->byCountShop);

		for (i = 0; i < g_pMapInfo->byCountShop; i ++) {
			PSHOPINFO pShop = &g_pMapInfo->pShopInfo[i];
			CopyMemory (pShop, pDataTmp, sizeof (SHOPINFO));
			pShop->dwItemCRC = g_crc.GetCRC ((PBYTE)pShop->awItem, sizeof (pShop->awItem));
			pDataTmp += sizeof (SHOPINFO);
			for (j = 0; j < MAX_SHOPMSG; j ++) {
				int nLen = strlen ((LPSTR)pDataTmp);
				pShop->apMsg[j] = new char[nLen + 1];
				ZeroMemory (pShop->apMsg[j], nLen + 1);
				strcat (pShop->apMsg[j], (LPSTR)pDataTmp);
				pDataTmp += (nLen + 1);
				pShop->dwMsgCRC[j] = g_crc.GetCRC ((PBYTE)pShop->apMsg[j], nLen + 1);
			}
		}
	}

	/* マップ名あり？ */
	if (pDataTmp) {
		g_pMapInfo->pszName = new char[strlen ((LPSTR)pDataTmp) + 1];
		ZeroMemory (g_pMapInfo->pszName, strlen ((LPSTR)pDataTmp) + 1);
		strcat ((LPSTR)g_pMapInfo->pszName, (LPSTR)pDataTmp);
	}

	/* マップパーツのアニメーションカウンタを初期化 */
	DWORD dwTmp = timeGetTime ();
	for (i = 0; i < g_wCountMapParts; i ++) {
		PMAPPARTSINFO pParts = (PMAPPARTSINFO)&g_pMapPartsInfo[i];
		g_dwTimeLastMapParts = timeGetTime ();
		pParts->dwLastAnime = g_dwTimeLastMapParts;
		pParts->byAnimeNo = 0;
	}

	delete g_pDibMapParts;
	g_pDibMapParts = new CImg32;
	g_pDibMapParts->CreateWithoutGdi (16 * 32, (g_wCountMapParts / 16 + 1) * 32);
	g_pDibMapParts->Clear ();

	for (i = 0; i < g_wCountMapParts; i ++) {
		PMAPPARTSINFO pParts = &g_pMapPartsInfo[i];
		int no, xx, yy;
		DWORD dwID;
		if (pParts->wBackID) {
			no = pParts->wBackID / (g_byMapGrpCountX * g_byMapGrpCountY);
			dwID = pParts->wBackID % (g_byMapGrpCountX * g_byMapGrpCountY);
			xx = (dwID % g_byMapGrpCountX) * 32;
			yy = dwID / g_byMapGrpCountX * 32;
			g_pDibMapParts->Blt ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy);
		}
		no = pParts->wGrpID / (g_byMapGrpCountX * g_byMapGrpCountY);
		dwID = pParts->wGrpID % (g_byMapGrpCountX * g_byMapGrpCountY);
		xx = (dwID % g_byMapGrpCountX) * 32;
		yy = dwID / g_byMapGrpCountX * 32;
		if (pParts->byLevel) {
			g_pDibMapParts->BltAlpha ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy, pParts->byLevel, TRUE);
		} else {
			g_pDibMapParts->Blt ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy, TRUE);
		}
	}
	if (g_pMapInfo->clChg) {
		g_pDibMapParts->ChgColor (0, 0, 0, 0, g_pMapInfo->clChg);
	}

	for (i = 0; i < g_wCountMapPartsGrp; i ++) {
		g_apDibMap[i]->Blt (0, 0, 0, 0, g_apDibMapBack[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibMap[i]->ChgColor (0, 0, 0, 0, g_pMapInfo->clChg);
		}
	}
	for (i = 0; i < g_wCountCharGrp; i ++) {
		g_apDibChar[i]->Blt (0, 0, 0, 0, g_apDibCharBack[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibChar[i]->ChgColor (0, 0, 0, 0, g_pMapInfo->clChg);
		}
	}
	for (i = 0; i < g_wCountCharGrp1632; i ++) {
		g_apDibChar1632[i]->Blt (0, 0, 0, 0, g_apDibChar1632Back[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibChar1632[i]->ChgColor (0, 0, 0, 0, g_pMapInfo->clChg);
		}
	}
	for (i = 0; i < g_wCountCharGrp3232; i ++) {
		g_apDibChar3232[i]->Blt (0, 0, 0, 0, g_apDibChar3232Back[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibChar3232[i]->ChgColor (0, 0, 0, 0, g_pMapInfo->clChg);
		}
	}
	for (i = 0; i < g_wCountCharGrp4848; i ++) {
		g_apDibChar4848[i]->Blt (0, 0, 0, 0, g_apDibChar4848Back[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibChar4848[i]->ChgColor (0, 0, 0, 0, g_pMapInfo->clChg);
		}
	}

	if (g_pMapInfo->wBGM && IsValidBgmNo (g_pMapInfo->wBGM)) {
		PlayBGM (0);
	}

	char szTmp[256] = {0};
	if (g_pMapInfo->pszName && strlen ((LPSTR)g_pMapInfo->pszName)) {
		wsprintf (szTmp, "%s - %s%s", g_pMapInfo->pszName, WNDTITLE, VERTEXT);
	} else {
		wsprintf (szTmp, "%s%s", WNDTITLE, VERTEXT);
	}
	SetWindowText (g_hWndMain, szTmp);

	ZeroMemory (g_pMapDarkTmp, SCRMARTSSIZE);

	g_aFadeInOutTbl.Add (1);
	g_byTextFadeInOut = 1;
	g_dwTimeTextFadeInOut = 0;
	g_FadeInOutInfo.dwLastTime = timeGetTime ();

	/* 時間帯・季節の見た目を、届いた MAPINFO の値で作り直す（描画側） */
	MapSeasonRenew ();

	/* 管理者ウィンドウのマップ情報画面を新しい中身で作り直す（古いまま送ると作り直した暗さなどを戻してしまう） */
	AdminMapInfoOnRecv ();
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAPPARTSINFO											 */
/* 内容：受信データ処理(マップパーツ情報通知)								 */
/* 日付：2003/05/11															 */
/* ========================================================================= */
void RecvDataProcMAPPARTSINFO(PBYTE pData, DWORD dwDataSize)
{
	PMAPPARTSINFO pParts;
	PMAPPARTSINFOSAVE pRecv;
	PBYTE pRead;
	DWORD i, no, xx, yy, dwID;
	PANIMEINFO pAnime;

	/* 現在のマップ情報を開放 */
	for (i = 0; i < g_wCountMapParts; i ++) {
		pParts = &g_pMapPartsInfo[i];
		if (pParts->pAnimeInfo) {
			SAFE_DELETE_ARRAY (pParts->pAnimeInfo);
		}
	}
	SAFE_DELETE_ARRAY (g_pMapPartsInfo);

	g_wCountMapParts = ((PCMDPARA_MAPPARTSINFO)pData)->wCount;
	g_pMapPartsInfo = new MAPPARTSINFO [g_wCountMapParts];
	ZeroMemory (g_pMapPartsInfo, g_wCountMapParts * sizeof (MAPPARTSINFO));
	pRead = pData + sizeof (CMDPARA_MAPPARTSINFO);

	for (i = 0; i < g_wCountMapParts; i ++) {
		pRecv = (PMAPPARTSINFOSAVE)pRead;
		pParts = &g_pMapPartsInfo[i];
		pParts->byViewType = pRecv->byViewType;
		pParts->byHitType = pRecv->byHitType;
		pParts->byAnimeType = pRecv->byAnimeType;
		pParts->byAnimeCount = pRecv->byAnimeCount;
		pParts->wGrpID = pRecv->wGrpID;
		pParts->wBackID = pRecv->wBackID;
		pParts->pAnimeInfo = pRecv->pAnimeInfo;
		pParts->byLevel = pRecv->byLevel;
		pParts->byLight = MAPPARTS_SAVE_LIGHT (pRecv);
		pParts->byLow = MAPPARTS_SAVE_LOW (pRecv);
		pParts->byAmbient = MAPPARTS_SAVE_AMBIENT (pRecv);
		pParts->byDamage = pRecv->byDamage;
		pParts->byPoison = pRecv->byPoison;
		pRead += sizeof (MAPPARTSINFOSAVE);

		if (pRecv->pAnimeInfo) {
			pAnime = new ANIMEINFO[pRecv->byAnimeCount];
			CopyMemory (pAnime, pRead, pRecv->byAnimeCount * sizeof (ANIMEINFO));
			pParts->pAnimeInfo = pAnime;
			pRead += (pRecv->byAnimeCount * sizeof (ANIMEINFO));
		}
	}
	RebuildAnimatedMapParts ();
	delete g_pDibMapParts;
	g_pDibMapParts = new CImg32;
	g_pDibMapParts->CreateWithoutGdi (16 * 32, (g_wCountMapParts / 16 + 1) * 32);
	g_pDibMapParts->Clear ();

	for (i = 0; i < g_wCountMapParts; i ++) {
		pParts = &g_pMapPartsInfo[i];
		if (pParts->wBackID) {
			no = pParts->wBackID / (g_byMapGrpCountX * g_byMapGrpCountY);
			dwID = pParts->wBackID % (g_byMapGrpCountX * g_byMapGrpCountY);
			xx = (dwID % g_byMapGrpCountX) * 32;
			yy = dwID / g_byMapGrpCountX * 32;
			g_pDibMapParts->Blt ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy);
		}
		no = pParts->wGrpID / (g_byMapGrpCountX * g_byMapGrpCountY);
		dwID = pParts->wGrpID % (g_byMapGrpCountX * g_byMapGrpCountY);
		xx = (dwID % g_byMapGrpCountX) * 32;
		yy = dwID / g_byMapGrpCountX * 32;
		if (pParts->byLevel) {
			g_pDibMapParts->BltAlpha ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy, pParts->byLevel, TRUE);
		} else {
			g_pDibMapParts->Blt ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy, TRUE);
		}
	}

	/* マップパーツのアニメーションカウンタを初期化 */
	DWORD dwTmp = timeGetTime ();
	for (i = 0; i < g_wCountMapParts; i ++) {
		PMAPPARTSINFO pParts = (PMAPPARTSINFO)&g_pMapPartsInfo[i];
		g_dwTimeLastMapParts = timeGetTime ();
		pParts->dwLastAnime = g_dwTimeLastMapParts;
		pParts->byAnimeNo = 0;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHARINFO												 */
/* 内容：受信データ処理(キャラ情報通知)										 */
/* 日付：2003/05/12															 */
/* ========================================================================= */
void RecvDataProcCHARINFO(PBYTE pData, DWORD dwDataSize)
{
	int i, x, y, nNo, nCount = g_aCharInfo.GetSize ();
	CMDPARA_CHARINFO Para;
	PCMDPARA_CHARINFO pChar = &Para;
	PCHARINFO pCharDst;
	/* 名前は可変長で届くので構造体に戻す（後ろに NPC 発言が続く） */
	PBYTE pDataNext = SboPackGetCHARINFO (&Para, pData, NULL);

	for (i = 0; i < g_aRecTbl.GetSize (); i ++) {
		DWORD dwTmp = g_aRecTbl[i];
		if (dwTmp == pChar->dwTblID) {
			g_aRecTbl.RemoveAt (i);
			break;
		}
	}

	if ((g_byGameState >= GAMESTATE_MOVE) && (!g_pMapInfo->pwMap)) {
		return;
	}

	nNo = GetCharNo (pChar->pID);

	/* 登録済み？ */
	if (nNo >= 0) {
		pCharDst = g_aCharInfo[nNo];
		if (g_pMapInfo->pdwMapChar) {
			if ((pCharDst->dwX <= (DWORD)g_pMapInfo->nCX) && (pCharDst->dwY <= (DWORD)g_pMapInfo->nCY)) {
				g_pMapInfo->pdwMapChar[g_pMapInfo->nCX * pCharDst->dwY + pCharDst->dwX] --;
			}
		}
		/* 削除中、または別のキャラに入れ替わった（倒れて消えかけの敵の番号を、
		   雇ったばかりの傭兵などがもらった）？ 前のキャラのダメージ表示などは引き継がない */
		if (pCharDst->dwTimeDelete || (strcmp (pCharDst->szName, pChar->szName) != 0)) {
			ZeroMemory (pCharDst->aCharEfcInfo, sizeof (pCharDst->aCharEfcInfo));
		}
		/* 削除中？ */
		if (pCharDst->dwTimeDelete) {
			pCharDst->dwTimeDelete = 0;
			pCharDst->dwTimeAdd = timeGetTime ();
		}

	} else {
		pCharDst = new CHARINFO;
		ZeroMemory ((PBYTE)pCharDst, sizeof (CHARINFO));
		pCharDst->dwTimeAdd = timeGetTime ();
		pCharDst->dwTargetTblID3	= -1;
		pCharDst->dwTailTblID		= -1;
		pCharDst->dwTailBackTblID	= -1;
	}

	pCharDst->dwBowDuration = 0;
	pCharDst->pID					= pChar->pID;
	pCharDst->dwTblID				= pChar->dwTblID;
	pCharDst->byAdminLV				= pChar->byAdminLV;
	pCharDst->byCharState			= pChar->byCharState;
	pCharDst->byDirection			= pChar->byDirection;
	pCharDst->byRoofLV				= pChar->byRoofLV;
	pCharDst->byEfect				= pChar->byEfect;
	pCharDst->byEfectIdle			= pChar->byEfectIdle;
	pCharDst->byNpcType				= pChar->byNpcType;
	pCharDst->wGrpID				= pChar->wGrpID;
	pCharDst->wGrpMain				= pChar->wGrpMain;
	pCharDst->wGrpSub				= pChar->wGrpSub;
	pCharDst->wGrpTmpID				= pChar->wGrpTmpID;
	pCharDst->wGrpTmpMain			= pChar->wGrpTmpMain;
	pCharDst->wGrpTmpSub			= pChar->wGrpTmpSub;
	pCharDst->wMaxHP				= pChar->wMaxHP;
	pCharDst->wHP					= pChar->wHP;
	pCharDst->wMaxMana				= pChar->wMaxMana;
	pCharDst->wMana					= pChar->wMana;
	pCharDst->wMakeYear				= pChar->wMakeYear;
	pCharDst->wMakeMonth			= pChar->wMakeMonth;
	pCharDst->wMakeDay				= pChar->wMakeDay;
	pCharDst->dwMapID				= pChar->dwMapID;
	pCharDst->dwStartMapID			= pChar->dwStartMapID;
	pCharDst->dwStartX				= pChar->dwStartX;
	pCharDst->dwStartY				= pChar->dwStartY;
	pCharDst->dwX					= pChar->dwX;
	pCharDst->dwY					= pChar->dwY;
	pCharDst->dwXBack				= pChar->dwX;
	pCharDst->dwYBack				= pChar->dwY;
	pCharDst->dwLoginCount			= pChar->dwLoginCount;
	pCharDst->dwPlayTime			= pChar->dwPlayTime;
	pCharDst->dwStTmplateID			= pChar->dwStTmplateID;
	pCharDst->dwTailTblID			= pChar->dwTailTblID;
	pCharDst->dwTailBackTblID		= pChar->dwTailBackTblID;
	pCharDst->dwNpcID				= pChar->dwNpcID;
	pCharDst->wShowFlag				= CharFlagWireFix (pChar->wShowFlagNo);
	pCharDst->wHideFlag				= CharFlagWireFix (pChar->wHideFlagNo);
	if (pCharDst->byVoluntaryWalk) {
		AccumulateMagicCast (pCharDst, timeGetTime ());
		pCharDst->byVoluntaryWalk = 0;
	}
	pCharDst->byDotMove				= 0;
	pCharDst->byAreaX				= pChar->byAreaX;
	pCharDst->byAreaY				= pChar->byAreaY;
	pCharDst->byPutCount			= pChar->byPutCount;
	pCharDst->byPutOnce				= pChar->byPutOnce;
	pCharDst->byPutWave				= pChar->byPutWave;
	pCharDst->byDropProbability		= pChar->byDropProbability;
	pCharDst->byMoveProbabilityX	= pChar->byMoveProbabilityX;
	pCharDst->byMoveProbabilityY	= pChar->byMoveProbabilityY;
	pCharDst->byLightLevel			= pChar->byLightLevel;
	pCharDst->byHide				= pChar->byHide;
	pCharDst->byGhost				= pChar->byGhost;
	pCharDst->bySearchCx			= pChar->bySearchCx;
	pCharDst->bySearchCy			= pChar->bySearchCy;
	pCharDst->wTimePutInterval		= pChar->wTimePutInterval;
	pCharDst->clName				= pChar->clName;
	pCharDst->clSpeech				= pChar->clSpeech;
	pCharDst->byEfcAnime			= 0;
	pCharDst->dwTimeEfc				= 0;
	if (pCharDst->byEfectIdle) {
		pCharDst->dwTimeEfc = timeGetTime ();

	} else if (pCharDst->byEfect) {
		switch (pCharDst->byNpcType) {
		case NPCTYPE_USEMAGIC:
		case NPCTYPE_USEMAGICPARENT:
		case NPCTYPE_ATACK:
			pCharDst->dwTimeEfc = timeGetTime ();
			break;
		}
	} else if (pCharDst->byEfectIdle) {
		pCharDst->dwTimeEfc = timeGetTime ();
	}

	pCharDst->dwStTmplateID = pChar->dwStTmplateID;

	pCharDst->dwSpeechCRC = 0;
	SAFE_DELETE_ARRAY (pCharDst->pszNpcSpeech);
	pCharDst->pszNpcSpeech = pChar->pszNpcSpeech;
	CopyMemory (pCharDst->szName, pChar->szName, sizeof (pCharDst->szName));
	CopyMemory (pCharDst->szAcc, pChar->szAcc, MAX_ACCNAME);
	CopyMemory (pCharDst->szPas, pChar->szPas, MAX_ACCNAME);
	if (pChar->pszNpcSpeech) {
		LPSTR pszTmp = (LPSTR)pDataNext;
		int nSize = strlen (pszTmp) + 1;

		pCharDst->pszNpcSpeech = new char[nSize];
		CopyMemory (pCharDst->pszNpcSpeech, pszTmp, nSize);
		pCharDst->dwSpeechCRC = g_crc.GetCRC ((PBYTE)pCharDst->pszNpcSpeech, nSize);
	}

	if (nNo < 0) {
		g_aCharInfo.Add (pCharDst);
	}

	if (g_pMapInfo->pdwMapChar) {
		if ((pCharDst->dwX < (DWORD)g_pMapInfo->nCX) && (pCharDst->dwY < (DWORD)g_pMapInfo->nCY)) {
			g_pMapInfo->pdwMapChar[g_pMapInfo->nCX * pCharDst->dwY + pCharDst->dwX] ++;
		}
	}

	g_nMyCharID = GetCharID (g_pMyID);
	BattleModeResync ();

	if (g_nMyCharID >= 0) {
		/* 画面内にいるキャラ情報のチェック */
		for (i = 0; i < g_aCharInfo.GetSize (); i ++) {
			if (i == g_nMyCharID) {
				continue;
			}
			if (g_aCharInfo[i]->dwTimeDelete) {
				continue;
			}
			x = abs (g_aCharInfo[g_nMyCharID]->dwX - g_aCharInfo[i]->dwX);
			y = abs (g_aCharInfo[g_nMyCharID]->dwY - g_aCharInfo[i]->dwY);
			if (g_aCharInfo[i]->byDirection == 99) {
				g_aCharInfo[i]->dwTimeDelete = timeGetTime ();

			} else if ((g_aCharInfo[g_nMyCharID]->dwMapID != g_aCharInfo[i]->dwMapID) ||
				(x > DRAW_PARTS_X + 2) || (y > DRAW_PARTS_Y + 2)) {
				DeleteChar (i);
				i = -1;
			}
		}
	}

	/* キャラ座標情報更新 */
	RequestCharPosInfo ();
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHARINFO2											 */
/* 内容：受信データ処理(キャラ情報通知2)									 */
/* 日付：2003/06/17															 */
/* ========================================================================= */
void RecvDataProcCHARINFO2(PBYTE pData, DWORD dwDataSize)
{
	int i, x, y, nNo, nCount = g_aCharInfo.GetSize ();
	CMDPARA_CHARINFO2 Para;
	PCMDPARA_CHARINFO2 pChar = &Para;
	PCHARINFO pCharDst;
	/* 名前は可変長で届くので構造体に戻す（後ろに NPC 発言が続く） */
	PBYTE pDataNext = SboPackGetCHARINFO2 (&Para, pData, NULL);

	for (i = 0; i < g_aRecTbl.GetSize (); i ++) {
		DWORD dwTmp = g_aRecTbl[i];
		if (dwTmp == pChar->dwTblID) {
			g_aRecTbl.RemoveAt (i);
			break;
		}
	}

	if (g_nMyCharID < 0) {
		return;
	}

	if ((g_byGameState >= GAMESTATE_MOVE) && (!g_pMapInfo->pwMap)) {
		return;
	}

	if (g_aCharInfo[g_nMyCharID]->dwMapID != pChar->dwMapID) {
		return;
	}

	nNo = GetCharNo (pChar->pID);
	/* 登録済み？ */
	if (nNo >= 0) {
		pCharDst = g_aCharInfo[nNo];
		if (g_pMapInfo->pdwMapChar) {
			if ((pCharDst->dwX <= (DWORD)g_pMapInfo->nCX) && (pCharDst->dwY <= (DWORD)g_pMapInfo->nCY)) {
				g_pMapInfo->pdwMapChar[g_pMapInfo->nCX * pCharDst->dwY + pCharDst->dwX] --;
			}
		}
		/* 削除中、または別のキャラに入れ替わった（倒れて消えかけの敵の番号を、
		   雇ったばかりの傭兵などがもらった）？ 前のキャラのダメージ表示などは引き継がない */
		if (pCharDst->dwTimeDelete || (strcmp (pCharDst->szName, pChar->szName) != 0)) {
			ZeroMemory (pCharDst->aCharEfcInfo, sizeof (pCharDst->aCharEfcInfo));
		}
		/* 削除中？ */
		if (pCharDst->dwTimeDelete) {
			pCharDst->dwTimeDelete = 0;
			pCharDst->dwTimeAdd = timeGetTime ();
		}

	} else {
		pCharDst = new CHARINFO;
		ZeroMemory ((PBYTE)pCharDst, sizeof (CHARINFO));
		pCharDst->dwTimeAdd = timeGetTime ();
		pCharDst->dwTargetTblID3	= -1;
		pCharDst->dwTailTblID		= -1;
		pCharDst->dwTailBackTblID	= -1;
	}

	pCharDst->pID			= pChar->pID;
	pCharDst->dwTblID		= pChar->dwTblID;
	pCharDst->dwMapID		= pChar->dwMapID;
	pCharDst->byAdminLV		= pChar->byAdminLV;
	pCharDst->byCharState	= pChar->byCharState;
	pCharDst->byDirection	= pChar->byDirection;
	pCharDst->byRoofLV		= pChar->byRoofLV;
	pCharDst->byEfect		= pChar->byEfect;
	pCharDst->byEfectIdle	= pChar->byEfectIdle;
	pCharDst->byNpcType		= pChar->byNpcType;
	pCharDst->byLightLevel	= pChar->byLightLevel;
	pCharDst->byHide		= pChar->byHide;
	pCharDst->byGhost		= pChar->byGhost;
	pCharDst->wGrpID		= pChar->wGrpID;
	pCharDst->wGrpMain		= pChar->wGrpMain;
	pCharDst->wGrpSub		= pChar->wGrpSub;
	pCharDst->wGrpTmpID		= pChar->wGrpTmpID;
	pCharDst->wGrpTmpMain	= pChar->wGrpTmpMain;
	pCharDst->wGrpTmpSub	= pChar->wGrpTmpSub;
	pCharDst->wMaxHP		= pChar->wMaxHP;
	pCharDst->wHP			= pChar->wHP;
	pCharDst->wMaxMana		= pChar->wMaxMana;
	pCharDst->wMana			= pChar->wMana;
	pCharDst->dwXBack		= pChar->dwX;
	pCharDst->dwYBack		= pChar->dwY;
	pCharDst->dwX			= pChar->dwX;
	pCharDst->dwY			= pChar->dwY;
	if (pCharDst->byVoluntaryWalk) {
		AccumulateMagicCast (pCharDst, timeGetTime ());
		pCharDst->byVoluntaryWalk = 0;
	}
	pCharDst->byDotMove		= 0;
	pCharDst->clName		= pChar->clName;
	pCharDst->clSpeech		= pChar->clSpeech;
	pCharDst->byEfcAnime	= 0;
	pCharDst->dwTimeEfc		= 0;
	pCharDst->dwStTmplateID	= -1;

	pCharDst->dwSpeechCRC = 0;
	SAFE_DELETE_ARRAY (pCharDst->pszNpcSpeech);
	pCharDst->pszNpcSpeech = pChar->pszNpcSpeech;
	CopyMemory (pCharDst->szName, pChar->szName, sizeof (pCharDst->szName));
	if (pChar->pszNpcSpeech) {
		LPSTR pszTmp = (LPSTR)pDataNext;
		int nSize = strlen (pszTmp) + 1;

		pCharDst->pszNpcSpeech = new char[nSize];
		CopyMemory (pCharDst->pszNpcSpeech, pszTmp, nSize);
		pCharDst->dwSpeechCRC = g_crc.GetCRC ((PBYTE)pCharDst->pszNpcSpeech, nSize);
	}
	if (pCharDst->byEfectIdle) {
		pCharDst->dwTimeEfc = timeGetTime ();

	} else if (pCharDst->byEfect) {
		switch (pCharDst->byNpcType) {
		case NPCTYPE_USEMAGIC:
		case NPCTYPE_USEMAGICPARENT:
		case NPCTYPE_ATACK:
			pCharDst->dwTimeEfc = timeGetTime ();
			break;
		}
	}

	if (nNo < 0) {
		g_aCharInfo.Add (pCharDst);
	}

	if (g_pMapInfo->pdwMapChar) {
		if ((pCharDst->dwX <= (DWORD)g_pMapInfo->nCX) && (pCharDst->dwY <= (DWORD)g_pMapInfo->nCY)) {
			g_pMapInfo->pdwMapChar[g_pMapInfo->nCX * pCharDst->dwY + pCharDst->dwX] ++;
		}
	}

	g_nMyCharID = GetCharID (g_pMyID);
	BattleModeResync ();

	if (g_nMyCharID >= 0) {
		/* 画面内にいるキャラ情報のチェック */
		for (i = 0; i < g_aCharInfo.GetSize (); i ++) {
			if (i == g_nMyCharID) {
				continue;
			}
			x = abs (g_aCharInfo[g_nMyCharID]->dwX - g_aCharInfo[i]->dwX);
			y = abs (g_aCharInfo[g_nMyCharID]->dwY - g_aCharInfo[i]->dwY);
			/* 画面外へ出てる？ */
			if (g_aCharInfo[i]->byDirection == 99) {
				g_aCharInfo[i]->dwTimeDelete = timeGetTime ();

			} else if ((x > DRAW_PARTS_X + 2) || (y > DRAW_PARTS_Y + 2)) {
				DeleteChar (i);
			}
		}
	}

	/* キャラ座標情報更新 */
	RequestCharPosInfo ();
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHGDIRECTION											 */
/* 内容：受信データ処理(向き変更通知)										 */
/* 日付：2003/05/14															 */
/* ========================================================================= */
void RecvDataProcCHGDIRECTION(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;
	int nNo = GetCharNo (pPara->pID);

	if (g_nMyCharID < 0) {
		return;
	}

	if ((g_byGameState >= GAMESTATE_MOVE) && (!g_pMapInfo->pwMap)) {
		return;
	}

	if (g_aCharInfo.GetSize () == 0) {
		return;
	}

	if (nNo < 0) {
		SendCmdCHARINFOREQ (pPara->dwTblID);
		return;
	}

	int i;
	for (i = 0; i < g_aRecTbl.GetSize (); i ++) {
		DWORD dwTmp = g_aRecTbl[i];
		if (dwTmp == pPara->dwTblID) {
			g_aRecTbl.RemoveAt (i);
			break;
		}
	}

	if (nNo == g_nMyCharID) {
		g_bReqestPos = FALSE;
	}
	g_aCharInfo[nNo]->byDirection = ((PCMDPARA_DATA1)pData)->byData;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHARPOS												 */
/* 内容：受信データ処理(座標通知)											 */
/* 日付：2003/05/17															 */
/* ========================================================================= */
void RecvDataProcCHARPOS(PBYTE pData, DWORD dwDataSize)
{
    if (dwDataSize < sizeof(CMDPARA_CHARPOS)) return;
	PCMDPARA_CHARPOS pChar = (PCMDPARA_CHARPOS)pData;
    if (pChar->byFlg & FLGCHARPOS_BOWHIT) {
        RecvBowHitTarget(pChar->dwTblID);
        return;
    }
	int x = 0, y = 0, nNo = GetCharNo (pChar->pID);
	PCHARINFO pMyChar;

	if (nNo == g_nMyCharID) {
		g_bEnableMove = TRUE;
	}

	if (g_nMyCharID < 0) {
		return;
	}

	if ((g_byGameState >= GAMESTATE_MOVE) && (!g_pMapInfo->pwMap)) {
		return;
	}

	if (g_aCharInfo.GetSize () == 0) {
		return;
	}

	pMyChar = g_aCharInfo[g_nMyCharID];
	if (pMyChar->dwMapID != pChar->dwMapID) {
		return;
	}

	/* 知らないキャラ？ */
	if (nNo < 0) {
		SendCmdCHARINFOREQ (pChar->dwTblID);
		return;
	}

	int i;
	for (i = 0; i < g_aRecTbl.GetSize (); i ++) {
		DWORD dwTmp = g_aRecTbl[i];
		if (dwTmp == pChar->dwTblID) {
			g_aRecTbl.RemoveAt (i);
			break;
		}
	}

	if ((pChar->byX >= (BYTE)g_pMapInfo->nCX) || (pChar->byY >= (BYTE)g_pMapInfo->nCY)) {
		DeleteChar (nNo);
		return;
	}

	PCHARINFO pCharDst = g_aCharInfo[nNo];
	BOOL bPosChanged = (pCharDst->dwX != pChar->byX || pCharDst->dwY != pChar->byY);
	BOOL bVoluntaryWalk = (nNo == g_nMyCharID) && bPosChanged && (pChar->byDirection < 4) &&
		(pChar->byFlg & FLGCHARPOS_LOCAL_WALK) && !(pChar->byFlg & FLGCHARPOS_NOANIME);
	if (nNo == g_nMyCharID) {
		g_bReqestPos = FALSE;
		if (bVoluntaryWalk && pMyChar->dwTimeTurnMagicLV &&
			g_aMagicInfo[g_byComSelectMagic]->byCancelCastOnMove == 1) {
			/* 詠唱中止 */
			ResetMagicCast (pMyChar, FALSE);
			pMyChar->byTurnLV		= 0;
			pMyChar->dwTimeTurnLV = 0;
			SendCmdEFECTCHG (0, TRUE);
			SAFE_DELETE (g_pTargetSelectInfo);
			AddSysMsg ("集中力が途切れた為、特技の実行は中断されました。", RGB (255, 255, 255));
		}

	} else {
		x = abs (pMyChar->dwX - pChar->byX);
		y = abs (pMyChar->dwY - pChar->byY);
		/* 画面外へ出た？ */
		if ((x > DRAW_PARTS_X + 2) || (y > DRAW_PARTS_Y + 2)) {
			DeleteChar (nNo);
			return;
		}
	}

    if ((pChar->byFlg & FLGCHARPOS_BOW) && pCharDst->byNpcType == NPCTYPE_ATACK &&
        dwDataSize >= sizeof(CMDPARA_CHARPOS) + sizeof(BOWFLIGHTINFO)) {
        BOWFLIGHTINFO flight;
        CopyMemory(&flight, pData + sizeof(CMDPARA_CHARPOS), sizeof(flight));
        if (flight.dwDuration > 0 && flight.dwDuration <= 60000 && flight.dwElapsed <= flight.dwDuration) {
            pCharDst->nBowStartX = flight.nStartX; pCharDst->nBowStartY = flight.nStartY;
            pCharDst->nBowEndX = flight.nEndX; pCharDst->nBowEndY = flight.nEndY;
            pCharDst->dwBowDuration = flight.dwDuration;
            pCharDst->dwBowElapsed = flight.dwElapsed;
            pCharDst->dwBowStartTime = timeGetTime();
            double t = (double)flight.dwElapsed / flight.dwDuration;
            pCharDst->nBowDrawX = (int)(flight.nStartX + (flight.nEndX - flight.nStartX) * t);
            pCharDst->nBowDrawY = (int)(flight.nStartY + (flight.nEndY - flight.nStartY) * t);
        }
    }

    if (pChar->byDirection == 99) {
        if (pCharDst->dwBowDuration) {
            pCharDst->nBowEndX = pCharDst->nBowStartX = pCharDst->nBowDrawX;
            pCharDst->nBowEndY = pCharDst->nBowStartY = pCharDst->nBowDrawY;
            pCharDst->dwBowElapsed = pCharDst->dwBowDuration;
            pCharDst->byDotMove = 0;
        }
        pCharDst->dwTimeDelete = timeGetTime();
        return;
    }
	/* 削除中？ */
	if (pCharDst->dwTimeDelete) {
		pCharDst->dwTimeDelete = 0;
		pCharDst->dwTimeAdd = timeGetTime ();
	}

	if (bPosChanged) {
		if (nNo == g_nMyCharID) {
			AccumulateMagicCast (pCharDst, timeGetTime ());
			pCharDst->byVoluntaryWalk = (BYTE)bVoluntaryWalk;
		}
		pCharDst->byDotMove = 0;
		if (!(pChar->byFlg & FLGCHARPOS_NOANIME)) {
			/* 1マスは32ドット。以前は31にしていたので、歩き出しの1コマ目で
			   1ドット飛んで、マスの区切りでひっかかって見えていた */
			pCharDst->byDotMove = 32;
		}
	}
	/* 座標が変わった？ */
	if ((pCharDst->dwX != (DWORD)pChar->byX) || (pCharDst->dwY != (DWORD)pChar->byY)) {
		int nMapParts = g_pMapInfo->pwMap[pCharDst->dwX + pCharDst->dwY * g_pMapInfo->nCX];
		BYTE byHitType = (&g_pMapPartsInfo[nMapParts])->byHitType;
		/* 足跡の座標？ */
//Todo:画像ID設定
		if ((
			(pCharDst->byNpcType != NPCTYPE_USEMAGIC) &&
			(pCharDst->byNpcType != NPCTYPE_USEMAGICPARENT) &&
			(pCharDst->byNpcType != NPCTYPE_ATACK)) && (
			(byHitType == PARTSHIT_FOOTMARK_SNOW) ||
			(byHitType == PARTSHIT_FOOTMARK_SAND) ||
			(byHitType == PARTSHIT_WATERRIPPLE))) {
			POBJINFO pObj = new OBJINFO;
			ZeroMemory (pObj, sizeof (OBJINFO));

			switch (byHitType) {
			case PARTSHIT_FOOTMARK_SNOW:	/* 雪 */
				pObj->byTypeMain = OBJTYPE_FOOTMARK_SNOW;
				pObj->byLevel = 10;
				if (pCharDst->byDirection >= 2) {
					pObj->wGrpID = 1;
				}
				break;

			case PARTSHIT_FOOTMARK_SAND:	/* 砂 */
				pObj->byTypeMain = OBJTYPE_FOOTMARK_SAND;
				pObj->wGrpID = 2;
				pObj->byLevel = 10;
				if (pCharDst->byDirection >= 2) {
					pObj->wGrpID = 3;
				}
				break;

			case PARTSHIT_WATERRIPPLE:		/* 水の波紋 */
				pObj->byTypeMain = OBJTYPE_WATERRIPPLE;
				pObj->byLevel = 30;
				break;
			}
			pObj->byX = (BYTE)pCharDst->dwX;
			pObj->byY = (BYTE)pCharDst->dwY;

			/* 足跡用オブジェクトを追加 */
			g_aObjInfo.Add (pObj);
		}

		if (nNo == g_nMyCharID) {
			/* 戦場ゲーム中？ */
			if (pCharDst->abySubStatus[0] == SUBGAMEID_WAR) {
				g_pWarInfo->byMove --;
			}
		}
	}

	g_pMapInfo->pdwMapChar[g_pMapInfo->nCX * pCharDst->dwY + pCharDst->dwX] --;
	/* 立体交差の橋の上か下かを覚え直す(動く前の位置と向きから) */
	if ((pCharDst->dwX != (DWORD)pChar->byX) || (pCharDst->dwY != (DWORD)pChar->byY)) {
		RenewCharBridgeLayer (pCharDst, (int)pChar->byX, (int)pChar->byY);
	}
	pCharDst->byDirection = pChar->byDirection;
	if (pCharDst->dwXBack == -1) {
		pCharDst->dwXBack = (DWORD)pChar->byX;
		pCharDst->dwYBack = (DWORD)pChar->byY;
	} else {
		pCharDst->dwXBack = pCharDst->dwX;
		pCharDst->dwYBack = pCharDst->dwY;
	}
	/* 自分がサーバーに2マス以上戻された（回線が遅れて先に歩きすぎた・まとめて届いて速さの見張りに引っかかった等）時は、
	   SendCmdCHARPOS の「前回位置から2歩以上移動する」確認が戻された距離を移動と見て、
	   自分で接続を閉じていた（遅い回線で長く歩くと固まる）。サーバーの補正なので前回位置も合わせる */
	BOOL bFar = (nNo == g_nMyCharID) &&
		((abs ((int)pCharDst->dwX - (int)pChar->byX) > 1) || (abs ((int)pCharDst->dwY - (int)pChar->byY) > 1));
	pCharDst->dwX = (DWORD)pChar->byX;
	pCharDst->dwY = (DWORD)pChar->byY;
	if (bFar) {
		pCharDst->dwXBack = pCharDst->dwX;
		pCharDst->dwYBack = pCharDst->dwY;
	}
	/* 同じ座標の通知では進行中の自発歩行の終了時刻を維持する。 */
	if (!pCharDst->byVoluntaryWalk || bPosChanged) {
		pCharDst->dwLastDotMove = 0;
	}
	g_pMapInfo->pdwMapChar[g_pMapInfo->nCX * pCharDst->dwY + pCharDst->dwX] ++;
	g_bDraw = TRUE;

	/* キャラ座標情報更新 */
	RequestCharPosInfo ();
}

/* ========================================================================= */
/* 関数名：RecvDataProcSPEECH												 */
/* 内容：受信データ処理(発言通知)											 */
/* 日付：2003/05/24															 */
/* ========================================================================= */
void RecvDataProcSPEECH(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_SPEECH pPara = (PCMDPARA_SPEECH)pData;
	int nNo = GetCharNo (((PCMDPARA_DATA1)pData)->pID);
	BOOL bFlg = FALSE;
	BOOL bSpeech = FALSE;		/* プレイヤーの発言（発言の音を鳴らす） */
	int nLogKind = 1;			/* メッセージログの種類（0=システム 1=周り 2=PT。普通のキャラ発言は周り） */

	LPSTR pszTmp = (LPSTR)new BYTE[pPara->wSize + 1], pszTmp2;
	ZeroMemory (pszTmp, pPara->wSize + 1);
	memcpy (pszTmp, pData + sizeof (CMDPARA_SPEECH), pPara->wSize);

	if ((g_byGameState >= GAMESTATE_MOVE) && (!g_pMapInfo->pwMap)) {
		SAFE_DELETE_ARRAY (pszTmp);
		return;
	}

	if (g_aCharInfo.GetSize () == 0) {
		SAFE_DELETE_ARRAY (pszTmp);
		return;
	}

	COLORREF cl = RGB(255, 255, 255);
	/* 全員に配信メッセージ？ */
	if (pPara->byType == SPEECHCMD_ALL) {
		nLogKind = 0;
		cl = RGB (0, 200, 255);
		bFlg = TRUE;
		bSpeech = TRUE;

	} else if (pPara->byType == SPEECHCMD_GM) {
		nLogKind = 0;
		cl = RGB (255, 255, 255);
		bFlg = TRUE;

	/* 自己紹介文更新？ */
	} else if (pPara->byType == SPEECHCMD_SPEECHEDIT) {
		if (nNo >= 0) {
			g_aCharInfo[nNo]->dwSpeechCRC = 0;
			SAFE_DELETE_ARRAY (g_aCharInfo[nNo]->pszNpcSpeech);
			g_aCharInfo[nNo]->pszNpcSpeech = pszTmp;
			g_aCharInfo[nNo]->dwSpeechCRC = g_crc.GetCRC ((PBYTE)pszTmp, strlen (pszTmp) + 1);
		}
		return;

	/* マップ内放送？ */
	} else if (pPara->byType == SPEECHCMD_MAP) {
		bFlg = TRUE;
		cl = pPara->color;

	/* 画面内放送？ */
	} else if (pPara->byType == SPEECHCMD_SCREENCHAR) {
		bFlg = TRUE;
		cl = pPara->color;

	/* 仲間のパーティ発言？（文字は「[PT]名前：発言」で届く。仲間にはどこにいても届く） */
	} else if (pPara->byType == SPEECHCMD_PARTY) {
		nLogKind = 2;
		bFlg = TRUE;
		bSpeech = TRUE;
		cl = pPara->color;
		/* 見えている仲間なら、普通の発言と同じく吹き出しも出す（画面に文字は流さない） */
		if ((nNo >= 0) && (g_nMyCharID >= 0)) {
			PCHARINFO pCharSpeech = g_aCharInfo[nNo];
			int nName = strlen (pCharSpeech->szName);
			int nHead = 4 + nName;
			int nSep = strlen ("：");
			if ((strncmp (pszTmp, "[PT]", 4) == 0) &&
				(strncmp (&pszTmp[4], pCharSpeech->szName, nName) == 0) &&
				(strncmp (&pszTmp[nHead], "：", nSep) == 0) &&
				(abs ((int)g_aCharInfo[g_nMyCharID]->dwX - (int)pCharSpeech->dwX) <= DRAW_PARTS_X) &&
				(abs ((int)g_aCharInfo[g_nMyCharID]->dwY - (int)pCharSpeech->dwY) <= DRAW_PARTS_Y)) {
				LPCSTR pszBody = &pszTmp[nHead + nSep];
				SAFE_DELETE_ARRAY (pCharSpeech->pszSpeech);
				pCharSpeech->pszSpeech = new char[strlen (pszBody) + 1];
				strcpy (pCharSpeech->pszSpeech, pszBody);
				pCharSpeech->dwLastSpeech = timeGetTime ();
				bFlg = FALSE;
			}
		}

	} else if (nNo >= 0) {

		int x, y;
		x = abs (g_aCharInfo[g_nMyCharID]->dwX - g_aCharInfo[nNo]->dwX);
		y = abs (g_aCharInfo[g_nMyCharID]->dwY - g_aCharInfo[nNo]->dwY);

		SAFE_DELETE_ARRAY (g_aCharInfo[nNo]->pszSpeech);
		g_aCharInfo[nNo]->pszSpeech = pszTmp;
		g_aCharInfo[nNo]->dwLastSpeech = timeGetTime ();
		int nSize = pPara->wSize + strlen (g_aCharInfo[nNo]->szName) + 3;
		pszTmp2 = (LPSTR)new BYTE[nSize];
		ZeroMemory (pszTmp2, nSize);
		wsprintf (pszTmp2, "%s：%s", g_aCharInfo[nNo]->szName, pszTmp);
		pszTmp = pszTmp2;
		cl = g_aCharInfo[nNo]->clSpeech;
		if (cl == 0) {
			cl = RGB (255, 255, 255);
		}
		bSpeech = TRUE;

	} else {
		goto Exit;
	}

	/* 画面に文字を流す？ */
	if (bFlg) {
		AddSysMsg (pszTmp, cl);
	}

	AddMsgLog (pszTmp, cl, nLogKind);

	/* 発言の音（SBOP2 と同じく、キャラの発言と全体発言で鳴らす。お知らせ類は鳴らさない） */
	if (bSpeech) {
		if (g_bChatSound) {
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CHAT]);
		}
#ifdef __EMSCRIPTEN__
		SboWebChatNotify ();
#endif
	}
Exit:
	SAFE_DELETE_ARRAY (pszTmp);
}

/* ========================================================================= */
/* 関数名：RecvDataProcONLINE												 */
/* 内容：受信データ処理(オンライン数通知)									 */
/* 日付：2003/05/24															 */
/* ========================================================================= */
void RecvDataProcONLINE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_ONLINE pPara = (PCMDPARA_ONLINE)pData;

	g_byAdminCount = pPara->byAdmin;
	g_dwOnilne = pPara->dwData;
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAPPARTS												 */
/* 内容：受信データ処理(マップパーツ更新)									 */
/* 日付：2003/05/31															 */
/* ========================================================================= */
void RecvDataProcMAPPARTS(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_MAPPARTSINFO pParts = (PCMDPARA_MAPPARTSINFO)pData;
	PMAPPARTSINFO pPartsTmp;
	PMAPPARTSINFOSAVE pRecv;

	/* 追加？ */
	if (pParts->wCount >= g_wCountMapParts) {
		if (g_byGameState < GAMESTATE_MOVE) {
			return;
		}
		PMAPPARTSINFO pParts = new MAPPARTSINFO [g_wCountMapParts + 1];
		ZeroMemory (pParts, sizeof (MAPPARTSINFO) * (g_wCountMapParts + 1));
		CopyMemory (pParts, g_pMapPartsInfo, sizeof (MAPPARTSINFO) * (g_wCountMapParts + 1));

		pPartsTmp = &pParts[g_wCountMapParts];
		pRecv = (PMAPPARTSINFOSAVE)(pData + sizeof (CMDPARA_MAPPARTSINFO));
		pPartsTmp->byViewType = pRecv->byViewType;
		pPartsTmp->byHitType = pRecv->byHitType;
		pPartsTmp->byAnimeType = pRecv->byAnimeType;
		pPartsTmp->byAnimeCount = pRecv->byAnimeCount;
		pPartsTmp->wGrpID = pRecv->wGrpID;
		pPartsTmp->wBackID = pRecv->wBackID;
		pPartsTmp->pAnimeInfo = pRecv->pAnimeInfo;
		pPartsTmp->byLevel = pRecv->byLevel;
		pPartsTmp->byLight = MAPPARTS_SAVE_LIGHT (pRecv);
		pPartsTmp->byLow = MAPPARTS_SAVE_LOW (pRecv);
		pPartsTmp->byAmbient = MAPPARTS_SAVE_AMBIENT (pRecv);
		pPartsTmp->byDamage = pRecv->byDamage;
		pPartsTmp->byPoison = pRecv->byPoison;
		pRecv += sizeof (MAPPARTSINFOSAVE);
		if (pPartsTmp->pAnimeInfo) {
			pPartsTmp->pAnimeInfo = new ANIMEINFO[pPartsTmp->byAnimeCount];
			CopyMemory (pPartsTmp->pAnimeInfo, pRecv, pPartsTmp->byAnimeCount * sizeof (ANIMEINFO));
		}

		SAFE_DELETE_ARRAY (g_pMapPartsInfo);
		g_pMapPartsInfo = pParts;
		g_wCountMapParts ++;

	} else {
		pPartsTmp = &g_pMapPartsInfo[pParts->wCount];
		if (pPartsTmp->pAnimeInfo) {
			SAFE_DELETE_ARRAY (pPartsTmp->pAnimeInfo);
		}

		pRecv = (PMAPPARTSINFOSAVE)(pData + sizeof (CMDPARA_MAPPARTSINFO));
		pPartsTmp->byViewType = pRecv->byViewType;
		pPartsTmp->byHitType = pRecv->byHitType;
		pPartsTmp->byAnimeType = pRecv->byAnimeType;
		pPartsTmp->byAnimeCount = pRecv->byAnimeCount;
		pPartsTmp->wGrpID = pRecv->wGrpID;
		pPartsTmp->wBackID = pRecv->wBackID;
		pPartsTmp->pAnimeInfo = pRecv->pAnimeInfo;
		pPartsTmp->byLevel = pRecv->byLevel;
		pPartsTmp->byLight = MAPPARTS_SAVE_LIGHT (pRecv);
		pPartsTmp->byLow = MAPPARTS_SAVE_LOW (pRecv);
		pPartsTmp->byAmbient = MAPPARTS_SAVE_AMBIENT (pRecv);
		pPartsTmp->byDamage = pRecv->byDamage;
		pPartsTmp->byPoison = pRecv->byPoison;
		pRecv ++;
		if (pPartsTmp->pAnimeInfo) {
			pPartsTmp->pAnimeInfo = new ANIMEINFO[pPartsTmp->byAnimeCount];
			CopyMemory (pPartsTmp->pAnimeInfo, pRecv, pPartsTmp->byAnimeCount * sizeof (ANIMEINFO));
		}
	}

	RebuildAnimatedMapParts ();
	delete g_pDibMapParts;
	g_pDibMapParts = new CImg32;
	g_pDibMapParts->CreateWithoutGdi (16 * 32, (g_wCountMapParts / 16 + 1) * 32);
	g_pDibMapParts->Clear ();

	int i, no, xx, yy;
	DWORD dwID;
	for (i = 0; i < g_wCountMapParts; i ++) {
		PMAPPARTSINFO pParts = &g_pMapPartsInfo[i];
		if (pParts->wBackID) {
			no = pParts->wBackID / (g_byMapGrpCountX * g_byMapGrpCountY);
			dwID = pParts->wBackID % (g_byMapGrpCountX * g_byMapGrpCountY);
			xx = (dwID % g_byMapGrpCountX) * 32;
			yy = dwID / g_byMapGrpCountX * 32;
			g_pDibMapParts->Blt ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy);
		}
		no = pParts->wGrpID / (g_byMapGrpCountX * g_byMapGrpCountY);
		dwID = pParts->wGrpID % (g_byMapGrpCountX * g_byMapGrpCountY);
		xx = (dwID % g_byMapGrpCountX) * 32;
		yy = dwID / g_byMapGrpCountX * 32;
		if (pParts->byLevel) {
			g_pDibMapParts->BltAlpha ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy, pParts->byLevel, TRUE);
		} else {
			g_pDibMapParts->Blt ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy, TRUE);
		}
	}

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_MAPPARTSCOUNT, 0, 0);
	}

	/* マップパーツのアニメーションカウンタを初期化 */
	DWORD dwTmp = timeGetTime ();
	for (i = 0; i < g_wCountMapParts; i ++) {
		PMAPPARTSINFO pParts = (PMAPPARTSINFO)&g_pMapPartsInfo[i];
		g_dwTimeLastMapParts = timeGetTime ();
		pParts->dwLastAnime = g_dwTimeLastMapParts;
		pParts->byAnimeNo = 0;
	}
}

/* ========================================================================= */
/* 印で変わるマス															 */
/*   サーバーが送る、この人の分の差し替え一覧を、手元のマップ(pwMap)に直接	 */
/*   書き込む（描画・移動の先読みなど pwMap を見る所が全部そのまま効く）。	 */
/*   元のパーツは覚えておき、次の一覧が来た時・マップが変わる時に戻す		 */
/* ========================================================================= */
typedef struct _MAPSWAPSAVE {
	WORD	wX;
	WORD	wY;
	WORD	wBase;						/* 差し替える前（元）のパーツ */
	BYTE	byApplied;					/* pwMap に差し替えを書いてある */
	BYTE	byExamine;					/* 目の前で調べると開くマス */
} MAPSWAPSAVE;
static MAPSWAPSAVE s_aMapSwap[MAX_MAPSWAP];
static int s_nMapSwap = 0;

/* 差し替えを元に戻す（一覧は空にする） */
void MapSwapRestore(void)
{
	int i;

	for (i = 0; i < s_nMapSwap; i ++) {
		if (s_aMapSwap[i].byApplied && g_pMapInfo && g_pMapInfo->pwMap &&
			(s_aMapSwap[i].wX < g_pMapInfo->nCX) && (s_aMapSwap[i].wY < g_pMapInfo->nCY)) {
			g_pMapInfo->pwMap[s_aMapSwap[i].wX + s_aMapSwap[i].wY * g_pMapInfo->nCX] = s_aMapSwap[i].wBase;
		}
	}
	s_nMapSwap = 0;
}

/* 差し替えの記録を捨てる（マップ情報を作り直す時。pwMap はもう無いので書き戻さない） */
void MapSwapReset(void)
{
	s_nMapSwap = 0;
}

/* 目の前で調べると開くマスか（調べる問い合わせを送ってよいか） */
BOOL MapSwapIsExamine(int nX, int nY)
{
	int i;

	for (i = 0; i < s_nMapSwap; i ++) {
		if (s_aMapSwap[i].byExamine && (s_aMapSwap[i].wX == nX) && (s_aMapSwap[i].wY == nY)) {
			return TRUE;
		}
	}
	return FALSE;
}

/* マップのパーツが書き換わった時。差し替え中のマスなら、元のパーツだけ覚え直して TRUE（pwMap は書かない） */
BOOL MapSwapOnChg(int nX, int nY, WORD wMap)
{
	int i;

	for (i = 0; i < s_nMapSwap; i ++) {
		if (s_aMapSwap[i].byApplied && (s_aMapSwap[i].wX == nX) && (s_aMapSwap[i].wY == nY)) {
			s_aMapSwap[i].wBase = wMap;
			return TRUE;
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAPSWAP												 */
/* 内容：受信データ処理(印で変わるマスの差し替え一覧)						 */
/* ========================================================================= */
void RecvDataProcMAPSWAP(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_MAPSWAP pPara = (PCMDPARA_MAPSWAP)pData;
	PMAPSWAPSEND paSend;
	int i, nCount;

	if ((g_pMapInfo == NULL) || (g_pMapInfo->pwMap == NULL) || (g_pMapInfo->dwID != pPara->dwMapID)) {
		return;
	}
	nCount = pPara->wCount;
	if ((dwDataSize < sizeof (CMDPARA_MAPSWAP)) ||
		((DWORD)nCount * sizeof (MAPSWAPSEND) > dwDataSize - sizeof (CMDPARA_MAPSWAP))) {
		return;
	}
	if (nCount > MAX_MAPSWAP) {
		nCount = MAX_MAPSWAP;
	}
	MapSwapRestore ();
	paSend = (PMAPSWAPSEND)(pData + sizeof (CMDPARA_MAPSWAP));
	for (i = 0; i < nCount; i ++) {
		MAPSWAPSAVE *pSave = &s_aMapSwap[s_nMapSwap];
		DWORD dwPos;

		if ((paSend[i].wX >= g_pMapInfo->nCX) || (paSend[i].wY >= g_pMapInfo->nCY)) {
			continue;
		}
		dwPos = paSend[i].wX + paSend[i].wY * g_pMapInfo->nCX;
		pSave->wX = paSend[i].wX;
		pSave->wY = paSend[i].wY;
		pSave->wBase = g_pMapInfo->pwMap[dwPos];
		pSave->byApplied = 0;
		pSave->byExamine = (paSend[i].byFlg & MAPSWAPSEND_EXAMINE) ? 1 : 0;
		if ((paSend[i].byFlg & MAPSWAPSEND_APPLY) && (g_wCountMapParts > paSend[i].wParts)) {
			g_pMapInfo->pwMap[dwPos] = paSend[i].wParts;
			pSave->byApplied = 1;
		}
		s_nMapSwap ++;
	}
	g_bDraw = TRUE;
	/* 灯り(見える所)を作り直す（壁が通れる・橋がかかるなどで変わるため） */
	RequestCharPosInfo ();
}

/* ========================================================================= */
/* 印・数値で変わる範囲（レイヤー）											 */
/*   サーバーが送る、この人の分の一覧（いま条件を満たしているレイヤーだけ）を、	 */
/*   印で変わるマスと同じく手元のマップ(pwMap)に直接書き込む。				 */
/*   書き換えたマスの元のパーツは覚えておき、次の一覧が来た時・マップが変わる時に戻す。 */
/*   必ずレイヤー → 印で変わるマスの順に重ねる（サーバーは一覧のあとに CMD_MAPSWAP を続けて送る） */
/* ========================================================================= */
static std::map<DWORD, WORD> s_mapLayerBase;		/* 書き換えたマスの位置 → 元のパーツ */

/* レイヤーの差し替えを元に戻す（先に MapSwapRestore を呼ぶ。印で変わるマスの「元」はレイヤーを書いた後の絵なので） */
void MapLayerRestore(void)
{
	std::map<DWORD, WORD>::iterator it;

	for (it = s_mapLayerBase.begin (); it != s_mapLayerBase.end (); ++ it) {
		if (g_pMapInfo && g_pMapInfo->pwMap && (it->first < (DWORD)(g_pMapInfo->nCX * g_pMapInfo->nCY))) {
			g_pMapInfo->pwMap[it->first] = it->second;
		}
	}
	s_mapLayerBase.clear ();
}

/* レイヤーの記録を捨てる（マップ情報を作り直す時。pwMap はもう無いので書き戻さない） */
void MapLayerReset(void)
{
	s_mapLayerBase.clear ();
}

/* マップのパーツが書き換わった時。レイヤーで書き換え中のマスなら、元のパーツだけ覚え直して TRUE（pwMap は書かない） */
BOOL MapLayerOnChg(int nX, int nY, WORD wMap)
{
	std::map<DWORD, WORD>::iterator it;

	if (s_mapLayerBase.empty () || (g_pMapInfo == NULL) || (nX < 0) || (nY < 0) || (nX >= g_pMapInfo->nCX) || (nY >= g_pMapInfo->nCY)) {
		return FALSE;
	}
	it = s_mapLayerBase.find ((DWORD)(nX + nY * g_pMapInfo->nCX));
	if (it == s_mapLayerBase.end ()) {
		return FALSE;
	}
	it->second = wMap;
	return TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAPLAYER												 */
/* 内容：受信データ処理(印・数値で変わる範囲＝レイヤーの一覧)				 */
/* ========================================================================= */
void RecvDataProcMAPLAYER(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_MAPLAYER pPara = (PCMDPARA_MAPLAYER)pData;
	DWORD dwPos;
	int i, nCount, x, y;

	if ((g_pMapInfo == NULL) || (g_pMapInfo->pwMap == NULL) || (dwDataSize < sizeof (CMDPARA_MAPLAYER)) || (g_pMapInfo->dwID != pPara->dwMapID)) {
		return;
	}
	nCount = pPara->wCount;
	if (nCount > MAX_MAPLAYER) {
		nCount = MAX_MAPLAYER;
	}
	MapSwapRestore ();			/* 印で変わるマスを先に戻す（このあとサーバーが差し替え一覧を続けて送る） */
	MapLayerRestore ();
	dwPos = sizeof (CMDPARA_MAPLAYER);
	for (i = 0; i < nCount; i ++) {
		MAPLAYERSEND Send;
		const WORD *pawCells = NULL;
		DWORD dwCells = 0;

		if (dwPos + sizeof (MAPLAYERSEND) > dwDataSize) {
			break;
		}
		memcpy (&Send, pData + dwPos, sizeof (MAPLAYERSEND));
		dwPos += sizeof (MAPLAYERSEND);
		if ((Send.byW < 1) || (Send.byW > MAX_MAPLAYERSIZE) || (Send.byH < 1) || (Send.byH > MAX_MAPLAYERSIZE)) {
			break;
		}
		if (Send.byMode == MAPLAYERMODE_CELLS) {
			dwCells = (DWORD)Send.byW * Send.byH;
			if (dwPos + dwCells * sizeof (WORD) > dwDataSize) {
				break;
			}
			pawCells = (const WORD *)(pData + dwPos);
			dwPos += dwCells * sizeof (WORD);
		}
		for (y = 0; y < Send.byH; y ++) {
			for (x = 0; x < Send.byW; x ++) {
				int nMapX = Send.wX + x, nMapY = Send.wY + y;
				WORD wParts;
				DWORD dwMapPos;

				if ((nMapX >= g_pMapInfo->nCX) || (nMapY >= g_pMapInfo->nCY)) {
					continue;
				}
				if (pawCells) {
					memcpy (&wParts, &pawCells[x + y * Send.byW], sizeof (WORD));
					if (wParts == 0) {
						continue;		/* 0 のマスは差し替えない */
					}
				} else {
					wParts = Send.wParts;
				}
				if (wParts >= g_wCountMapParts) {
					continue;
				}
				dwMapPos = (DWORD)(nMapX + nMapY * g_pMapInfo->nCX);
				if (s_mapLayerBase.find (dwMapPos) == s_mapLayerBase.end ()) {
					s_mapLayerBase[dwMapPos] = g_pMapInfo->pwMap[dwMapPos];		/* 最初に書く時だけ元を覚える（重なりは後の層が上） */
				}
				g_pMapInfo->pwMap[dwMapPos] = wParts;
			}
		}
	}
	g_bDraw = TRUE;
	RequestCharPosInfo ();
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHGMAP												 */
/* 内容：受信データ処理(マップ更新)											 */
/* 日付：2003/05/31															 */
/* ========================================================================= */
void RecvDataProcCHGMAP(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_CHGMAP pMap = (PCMDPARA_CHGMAP)pData;
	if (g_pMapInfo->dwID != pMap->dwID) {
		return;
	}

	/* レイヤー・印で変わるマスで差し替え中のマスは、差し替えたまま、元のパーツだけ覚え直す
	   （レイヤーのマスなら、その上の印で変わるマスの「元」はレイヤーの絵のままにしておく） */
	if (!MapLayerOnChg (pMap->nX, pMap->nY, pMap->wMap) && !MapSwapOnChg (pMap->nX, pMap->nY, pMap->wMap)) {
		g_pMapInfo->pwMap[pMap->nX + pMap->nY * g_pMapInfo->nCX] = pMap->wMap;
	}
	g_bDraw = TRUE;

	/* 扉が開いた・閉まった時などに、灯り(見える所)を作り直す。
	   作り直さないと、扉が閉まってもその場から動くまで向こうが見えたままだった */
	RequestCharPosInfo ();
}

/* ========================================================================= */
/* 関数名：RecvDataProcADDDELMAP											 */
/* 内容：受信データ処理(マップ幅増減)										 */
/* 日付：2003/06/01															 */
/* ========================================================================= */
void RecvDataProcADDDELMAP(PBYTE pData, DWORD dwDataSize)
{
	int i, nSize;
	WORD *pNewMap;
	DWORD *pdwNewMap;
	PBYTE pbyNewMap;
	PCMDPARA_ADDDELMAP pMap = (PCMDPARA_ADDDELMAP)pData;

	if (g_pMapInfo->dwID != pMap->dwID) {
		return;
	}
	MapSwapRestore ();		/* 座標がずれるので、印で変わるマスの差し替えは元に戻す（サーバーが送り直す） */
	MapLayerRestore ();		/* レイヤーも同じ（印で変わるマスを先に戻してから） */

	switch (pMap->byType) {
	case 0:
		nSize = g_pMapInfo->nCX * (g_pMapInfo->nCY + pMap->byCount);
		pNewMap = new WORD[nSize];
		ZeroMemory (pNewMap, nSize * sizeof (WORD));
		CopyMemory (pNewMap + g_pMapInfo->nCX * pMap->byCount,
				g_pMapInfo->pwMap,
				(g_pMapInfo->nCX * g_pMapInfo->nCY) * sizeof (WORD));
		SAFE_DELETE_ARRAY (g_pMapInfo->pwMap);
		g_pMapInfo->pwMap = pNewMap;

		pdwNewMap = new DWORD[nSize];
		ZeroMemory (pdwNewMap, nSize * sizeof (DWORD));
		CopyMemory (pdwNewMap + (g_pMapInfo->nCX * pMap->byCount),
				g_pMapInfo->pdwMapChar,
				(g_pMapInfo->nCX * g_pMapInfo->nCY) * sizeof (DWORD));
		SAFE_DELETE_ARRAY (g_pMapInfo->pdwMapChar);
		g_pMapInfo->pdwMapChar = pdwNewMap;

		pbyNewMap = new BYTE[nSize];
		ZeroMemory (pbyNewMap, nSize);
		CopyMemory (pbyNewMap + (g_pMapInfo->nCX * pMap->byCount),
				g_pMapInfo->pbyFlg,
				g_pMapInfo->nCX * g_pMapInfo->nCY);
		SAFE_DELETE_ARRAY (g_pMapInfo->pbyFlg);
		g_pMapInfo->pbyFlg = pbyNewMap;

/*
			BYTE *pbyNewMap = new BYTE[nSize];
			ZeroMemory (pbyNewMap, nSize);
			CopyMemory (pbyNewMap + g_pMapInfo->nCX * pMap->byCount, g_pMapInfo->pbyRoofLV,
					g_pMapInfo->nCX * g_pMapInfo->nCY);
			SAFE_DELETE_ARRAY (g_pMapInfo->pbyRoofLV);
			g_pMapInfo->pbyRoofLV = pbyNewMap;
*/
		g_pMapInfo->nCY += pMap->byCount;
		break;

	case 1:
		nSize = g_pMapInfo->nCX * (g_pMapInfo->nCY + pMap->byCount);
		pNewMap = new WORD[nSize];
		ZeroMemory (pNewMap, nSize * sizeof (WORD));
		CopyMemory (pNewMap, g_pMapInfo->pwMap,
				(g_pMapInfo->nCX * g_pMapInfo->nCY) * sizeof (WORD));
		SAFE_DELETE_ARRAY (g_pMapInfo->pwMap);
		g_pMapInfo->pwMap = pNewMap;

		pdwNewMap = new DWORD[nSize];
		ZeroMemory (pdwNewMap, nSize * sizeof (DWORD));
		CopyMemory (pdwNewMap, g_pMapInfo->pdwMapChar,
				(g_pMapInfo->nCX * g_pMapInfo->nCY) * sizeof (DWORD));
		SAFE_DELETE_ARRAY (g_pMapInfo->pdwMapChar);
		g_pMapInfo->pdwMapChar = pdwNewMap;

		pbyNewMap = new BYTE[nSize];
		ZeroMemory (pbyNewMap, nSize);
		CopyMemory (pbyNewMap, g_pMapInfo->pbyFlg, g_pMapInfo->nCX * g_pMapInfo->nCY);
		SAFE_DELETE_ARRAY (g_pMapInfo->pbyFlg);
		g_pMapInfo->pbyFlg = pbyNewMap;
/*
			BYTE *pbyNewMap = new BYTE[nSize];
			ZeroMemory (pbyNewMap, nSize);
			CopyMemory (pbyNewMap, g_pMapInfo->pbyRoofLV,
					g_pMapInfo->nCX * g_pMapInfo->nCY);
			SAFE_DELETE_ARRAY (g_pMapInfo->pbyRoofLV);
			g_pMapInfo->pbyRoofLV = pbyNewMap;
*/
		g_pMapInfo->nCY += pMap->byCount;
		break;

	case 2:
		nSize = (g_pMapInfo->nCX + pMap->byCount) * g_pMapInfo->nCY;
		pNewMap = new WORD[nSize];
		ZeroMemory (pNewMap, nSize * sizeof (WORD));
		for (i = 0; i < g_pMapInfo->nCY; i ++) {
			CopyMemory (pNewMap + pMap->byCount + (g_pMapInfo->nCX + pMap->byCount) * i,
					g_pMapInfo->pwMap + g_pMapInfo->nCX * i,
					g_pMapInfo->nCX * sizeof (WORD));
		}
		SAFE_DELETE_ARRAY (g_pMapInfo->pwMap);
		g_pMapInfo->pwMap = pNewMap;

		pdwNewMap = new DWORD[nSize];
		ZeroMemory (pdwNewMap, nSize * sizeof (DWORD));
		for (i = 0; i < g_pMapInfo->nCY; i ++) {
			CopyMemory (pdwNewMap + pMap->byCount + (g_pMapInfo->nCX + pMap->byCount) * i,
					g_pMapInfo->pdwMapChar + g_pMapInfo->nCX * i,
					g_pMapInfo->nCX * sizeof (DWORD));
		}
		SAFE_DELETE_ARRAY (g_pMapInfo->pdwMapChar);
		g_pMapInfo->pdwMapChar = pdwNewMap;

		pbyNewMap = new BYTE[nSize];
		ZeroMemory (pbyNewMap, nSize);
		for (i = 0; i < g_pMapInfo->nCY; i ++) {
			CopyMemory (pbyNewMap + pMap->byCount + (g_pMapInfo->nCX + pMap->byCount) * i,
					g_pMapInfo->pbyFlg + g_pMapInfo->nCX * i, g_pMapInfo->nCX);
		}
		SAFE_DELETE_ARRAY (g_pMapInfo->pbyFlg);
		g_pMapInfo->pbyFlg = pbyNewMap;

		g_pMapInfo->nCX += pMap->byCount;
		break;

	case 3:
		nSize = (g_pMapInfo->nCX + pMap->byCount) * g_pMapInfo->nCY;
		pNewMap = new WORD[nSize];
		ZeroMemory (pNewMap, nSize * sizeof (WORD));
		for (i = 0; i < g_pMapInfo->nCY; i ++) {
			CopyMemory (pNewMap + (g_pMapInfo->nCX + pMap->byCount) * i,
					g_pMapInfo->pwMap + g_pMapInfo->nCX * i,
					g_pMapInfo->nCX * sizeof (WORD));
		}
		SAFE_DELETE_ARRAY (g_pMapInfo->pwMap);
		g_pMapInfo->pwMap = pNewMap;

		pdwNewMap = new DWORD[nSize];
		ZeroMemory (pdwNewMap, nSize * sizeof (DWORD));
		for (i = 0; i < g_pMapInfo->nCY; i ++) {
			CopyMemory (pdwNewMap + (g_pMapInfo->nCX + pMap->byCount) * i,
					g_pMapInfo->pdwMapChar + g_pMapInfo->nCX * i,
					g_pMapInfo->nCX * sizeof (DWORD));
		}
		SAFE_DELETE_ARRAY (g_pMapInfo->pdwMapChar);
		g_pMapInfo->pdwMapChar = pdwNewMap;

		pbyNewMap = new BYTE[nSize];
		ZeroMemory (pbyNewMap, nSize);
		for (i = 0; i < g_pMapInfo->nCY; i ++) {
			CopyMemory (pbyNewMap + (g_pMapInfo->nCX + pMap->byCount) * i,
					g_pMapInfo->pbyFlg + g_pMapInfo->nCX * i,
					g_pMapInfo->nCX);
		}
		SAFE_DELETE_ARRAY (g_pMapInfo->pbyFlg);
		g_pMapInfo->pbyFlg = pbyNewMap;

		g_pMapInfo->nCX += pMap->byCount;
		break;
	}

	if (g_hWndAdmin) {
		InvalidateRect (g_hWndAdmin, NULL, TRUE);
	}

	g_aCharInfo[g_nMyCharID]->dwXBack = -1;
	g_aCharInfo[g_nMyCharID]->dwYBack = -1;
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHGEVENT												 */
/* 内容：受信データ処理(イベント情報更新)									 */
/* 日付：2003/06/03															 */
/* ========================================================================= */
void RecvDataProcCHGEVENT(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_CHGEVENT pEvent = (PCMDPARA_CHGEVENT)pData;
	int nSize;
	if (dwDataSize < sizeof (*pEvent)) return;

	if (g_hWndAdmin == NULL) {
		return;
	}
	/* イベント画面で選んでいるイベントの返事だけ受け取る。
	   マップを送り直す時（気まぐれダンジョンの作り直しなど）は全部のイベントが届くので、
	   ほかの画面（マップ情報など）の上にイベントの入力欄が作られて重なっていた */
	if (!AdminEventAcceptReply (pEvent->dwDataID, pEvent->dwX, pEvent->dwY)) {
		return;
	}

	if (g_pEventInfo) {
		SAFE_DELETE_ARRAY (g_pEventInfo->pData);
		SAFE_DELETE (g_pEventInfo);
	}
	g_pEventInfo = new EVENTINFO;
	g_pEventInfo->dwX = pEvent->dwX;
	g_pEventInfo->dwY = pEvent->dwY;
	g_pEventInfo->byType = pEvent->byType;
	g_pEventInfo->pData = pEvent->pData;
	if (pEvent->pData) {
		nSize = GetEventDataSize (pEvent->byType);
		g_pEventInfo->pData = new BYTE[nSize];
		CopyMemory (g_pEventInfo->pData, pEvent + 1, nSize);
	}

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINCHGEVENT, pEvent->dwDataID, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcCOUNTEVENT											 */
/* 内容：受信データ処理(イベント数通知)										 */
/* 日付：2003/06/03															 */
/* ========================================================================= */
void RecvDataProcCOUNTEVENT(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA2 pEvent = (PCMDPARA_DATA2)pData;

	g_nEventCount = pEvent->nData;

	if (g_hWndAdmin) {
		InvalidateRect (g_hWndAdmin, NULL, TRUE);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcEVENTPOS												 */
/* 内容：受信データ処理(イベント座標通知)									 */
/* 日付：2003/06/04															 */
/* ========================================================================= */
void RecvDataProcEVENTPOS(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_EVENTPOS pEventPos = (PCMDPARA_EVENTPOS)pData;
	PXYINFO pEvent;
	int i;
	DWORD j;

	if (!g_pMapInfo->pbyFlg) {
		return;
	}

	/* 現在のイベント座標データをクリア */
	for (j = 0; j < (DWORD)(g_pMapInfo->nCX * g_pMapInfo->nCY); j ++) {
		g_pMapInfo->pbyFlg[j] &= ~MAPFLG_EVENT;
	}

	pEvent = (PXYINFO)((PBYTE)pEventPos + sizeof (CMDPARA_EVENTPOS));
	for (i = 0; i < (int)pEventPos->dwCount; i ++) {
		g_pMapInfo->pbyFlg[pEvent->dwX + g_pMapInfo->nCX * pEvent->dwY] |= MAPFLG_EVENT;
		pEvent ++;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcHARTBEAT												 */
/* 内容：受信データ処理(生存確認応答)										 */
/* 日付：2003/06/17															 */
/* ========================================================================= */
void RecvDataProcHARTBEAT(PBYTE pData, DWORD dwDataSize)
{
	if (g_nMyCharID >= 0) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		pChar->dwLastHartBeat = timeGetTime ();
	}
	g_dwTimeHartbeat = timeGetTime () - g_dwTimeHartbeatReq;
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHGBGM												 */
/* 内容：受信データ処理(BGM変更)											 */
/* 日付：2003/07/13															 */
/* ========================================================================= */
void RecvDataProcCHGBGM(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_CHGBGM pPara = (PCMDPARA_CHGBGM)pData;

	if (dwDataSize < sizeof (CMDPARA_CHGBGM)) {
		return;
	}
	StopBGM ();
	g_pMapInfo->wBGM = pPara->wBGM;

	if (pPara->wBGM && IsValidBgmNo (pPara->wBGM)) {
		PlayBGM (0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcMSG													 */
/* 内容：受信データ処理(メッセージ変更)										 */
/* 日付：2003/07/15															 */
/* ========================================================================= */
void RecvDataProcMSG(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;
	PMAPINFO pMap = g_pMapInfo;

	LPSTR *pNew = new LPSTR[pMap->nMsgCount + 1];
	ZeroMemory (pNew, sizeof (LPSTR) * (pMap->nMsgCount + 1));
	if (pMap->nMsgCount) {
		CopyMemory (pNew, pMap->pMsg, sizeof (LPSTR) * pMap->nMsgCount);
		SAFE_DELETE_ARRAY (pMap->pMsg);
	}

	LPSTR pMsg, pNewMsg;
	pMsg = (LPSTR)pData + sizeof (CMDPARA_DATA1);
	pNewMsg = new char[strlen ((LPSTR)pMsg) + 1];
	ZeroMemory (pNewMsg, strlen ((LPSTR)pMsg) + 1);
	strcat ((LPSTR)pNewMsg, (LPSTR)pMsg);

	pNew[pMap->nMsgCount] = pNewMsg;
	pMap->pMsg = pNew;
	pMap->nMsgCount ++;

	if (g_hWndAdmin) {
		InvalidateRect (g_hWndAdmin, NULL, TRUE);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcVIEWMSG												 */
/* 内容：受信データ処理(メッセージ表示)										 */
/* 日付：2003/07/16															 */
/* ========================================================================= */
void RecvDataProcVIEWMSG(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA3 pPara = (PCMDPARA_DATA3)pData;

	PWNDINFO pWndTmp;
	pWndTmp = MakeWindowMSG ((LPSTR)g_pMapInfo->pMsg[pPara->dwData], FALSE);
	g_WndInfo.Add (pWndTmp);
	g_dwActiveMsgID = pWndTmp->dwID;
	g_bEnableMove = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcPLAYSOUND											 */
/* 内容：受信データ処理(効果音再生)											 */
/* 日付：2003/07/20															 */
/* ========================================================================= */
void RecvDataProcPLAYSOUND(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;

	DXAudio.PlaySecoundary (&aSoundTbl[pPara->byData]);
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAPMSG												 */
/* 内容：受信データ処理(メッセージ通知)										 */
/* 日付：2003/07/21															 */
/* ========================================================================= */
void RecvDataProcMAPMSG(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA3 pPara = (PCMDPARA_DATA3)pData;

	PWNDINFO pWndTmp;
	pWndTmp = MakeWindowMSG ((LPSTR)(pPara + 1), FALSE);
	/* サーバーから届くお話（NPC 等）は、キャンセルで早送りできる */
	pWndTmp->bMsgSkip = TRUE;
	/* アイテムを使って 5 秒以内に届いた文は、キャンセルで残りを飛ばして閉じられる（読み物用） */
	if (g_dwTimeUseItemSend && (timeGetTime () - g_dwTimeUseItemSend < 5000)) {
		pWndTmp->bMsgSkip = TRUE;
		g_dwTimeUseItemSend = 0;
	}
	g_WndInfo.Add (pWndTmp);
	g_dwActiveMsgID = pWndTmp->dwID;
	g_bEnableMove = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAPMSGREQ											 */
/* 内容：受信データ処理(メッセージ通知)										 */
/* 日付：2003/07/21															 */
/* ========================================================================= */
void RecvDataProcMAPMSGREQ(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA3 pPara = (PCMDPARA_DATA3)pData;

	if (g_hWndAdmin) {
		DWORD dwSize = strlen ((LPSTR)(pPara + 1)) + 1;
		PBYTE pMsg = new BYTE[dwSize];
		ZeroMemory (pMsg, dwSize);
		strcat ((LPSTR)pMsg, (LPSTR)(pPara + 1));
		PostMessage (g_hWndAdmin, WM_ADMINMSGREQ, (WPARAM)pMsg, 0);
	}
}

/* メッセージ窓（セリフ・文の窓）が開いている間に来た戦闘関連の白文字は、ここへ溜めて、窓を閉じてから流す */
static std::vector<std::string> s_vSysMsgPend;

/* 白文字を溜めておく時か（セリフ・文の窓が開いていて、お店・作り手の窓の最中ではない） */
static BOOL SysMsgPendNeed(void)
{
	if ((g_nProcShopID >= 0) || (g_nProcMakerID >= 0)) {
		return FALSE;
	}
	for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
		if (g_WndInfo[i]->nType == WNDTYPE_MSG) {
			return TRUE;
		}
	}
	return FALSE;
}

/* メッセージ窓が開いている間に来た CMD_MAPLAYER・CMD_MAPSWAP・CMD_SCENE（寸劇）は、ここへ溜めて、窓を閉じてから届いた順に反映する。
   （台詞の最後のページを読む前にマップの見た目が変わらないように。窓の間は歩けないので反映が遅れても支障はない。
   会話データで動いた分は、サーバーが窓を閉じた知らせ（CMD_TALKCLOSE）まで送らないので、窓が閉じた後に届いてここでは溜まらない） */
static std::vector<std::pair<PBYTE, DWORD> > s_vMapPend;

/* 溜める時か（すでに溜めてあれば順番を守るため続けて溜める。ダンジョン受付の常駐の窓は数えない） */
static BOOL MapPendHold(void)
{
	if (g_byGameState < GAMESTATE_MOVE) {
		return FALSE;
	}
	/* 台詞の途中の「ここで反映」（@v）の返事を待っている間は溜めず、すぐ反映する（レイヤー・差し替え・寸劇を、台詞の続きの前に見せるため） */
	for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
		if ((g_WndInfo[i]->nType == WNDTYPE_MSG) && TalkViewWaiting (g_WndInfo[i])) {
			return FALSE;
		}
	}
	if (!s_vMapPend.empty ()) {
		return TRUE;
	}
	if ((g_nProcShopID >= 0) || (g_nProcMakerID >= 0)) {
		return FALSE;
	}
	for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
		if ((g_WndInfo[i]->nType == WNDTYPE_MSG) && !g_WndInfo[i]->bDungeonReception) {
			return TRUE;
		}
	}
	return FALSE;
}

static void MapPendAdd(PBYTE pData, DWORD dwDataSize)
{
	s_vMapPend.push_back (std::make_pair (pData, dwDataSize));
}

static void MapPendClear(void)
{
	for (size_t i = 0; i < s_vMapPend.size (); i ++) {
		SAFE_DELETE_ARRAY (s_vMapPend[i].first);
	}
	s_vMapPend.clear ();
}

/* 窓が閉じていれば（bForce なら閉じていなくても）溜めた順に反映する */
static void MapPendFlush(BOOL bForce)
{
	if (s_vMapPend.empty ()) {
		return;
	}
	if (!bForce) {
		BOOL bOpen = FALSE;
		if ((g_nProcShopID < 0) && (g_nProcMakerID < 0)) {
			for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
				if ((g_WndInfo[i]->nType == WNDTYPE_MSG) && !g_WndInfo[i]->bDungeonReception) {
					bOpen = TRUE;
					break;
				}
			}
		}
		if (bOpen) {
			return;
		}
	}
	std::vector<std::pair<PBYTE, DWORD> > vTmp;
	vTmp.swap (s_vMapPend);
	for (size_t i = 0; i < vTmp.size (); i ++) {
		if (g_byGameState >= GAMESTATE_MOVE) {
			PrepareRecvCharPosInfo (*vTmp[i].first);
			RecvDataProcTbl[*vTmp[i].first](vTmp[i].first, vTmp[i].second);
		}
		SAFE_DELETE_ARRAY (vTmp[i].first);
	}
}

/* 溜めた白文字を、溜めた順に流す。毎回の処理から呼ぶ（bForce=TRUE なら窓が開いていても流す）。
   ゲーム画面でなくなった（切断・ログイン画面へ戻った）時は、流しても意味がないので捨てる */
void SysMsgPendFlush(BOOL bForce)
{
	MapPendFlush (bForce);
	if (s_vSysMsgPend.empty ()) {
		return;
	}
	if (!bForce && SysMsgPendNeed ()) {
		return;
	}
	std::vector<std::string> vTmp;
	vTmp.swap (s_vSysMsgPend);
	if (g_byGameState < GAMESTATE_MOVE) {
		return;
	}
	for (size_t i = 0; i < vTmp.size (); i ++) {
		AddSysMsg ((LPSTR)vTmp[i].c_str (), RGB (255, 255, 255));
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcSYSMSG												 */
/* 内容：受信データ処理(システムメッセージ)									 */
/* 日付：2003/08/03															 */
/* ========================================================================= */
void RecvDataProcSYSMSG(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_SPEECH pPara = (PCMDPARA_SPEECH)pData;

	if (g_byGameState < GAMESTATE_MOVE) {
		return;
	}

	LPSTR pszTmp = (LPSTR)new BYTE[pPara->wSize + 1];
	ZeroMemory (pszTmp, pPara->wSize + 1);
	memcpy (pszTmp, pData + sizeof (CMDPARA_SPEECH), pPara->wSize);

	switch (pPara->byType) {
	case SPEECHCMD_BATTLE1:	/* 戦闘関連(ログ保存しない) */
		/* セリフ・文の窓が開いている間は、重ならないよう溜めて、窓を閉じてから流す */
		if (SysMsgPendNeed ()) {
			s_vSysMsgPend.push_back (pszTmp);
		} else {
			AddSysMsg (pszTmp, RGB (255, 255, 255));
		}
		break;

	case SPEECHCMD_SCREEN:	/* 画面内放送 */
		AddSysMsg (pszTmp, RGB (255, 255, 255));
		AddMsgLog (pszTmp, RGB (255, 255, 255), 0);
		break;

	default:
		AddSysMsg (pszTmp, RGB (0, 200, 255));
		AddMsgLog (pszTmp, RGB (0, 200, 255), 0);
		break;
	}
	SAFE_DELETE_ARRAY (pszTmp);
}

/* ========================================================================= */
/* 関数名：RecvDataProcEFECTCHG												 */
/* 内容：受信データ処理(エフェクト変更)										 */
/* 日付：2003/08/11															 */
/* ========================================================================= */
void RecvDataProcEFECTCHG(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA4 pPara = (PCMDPARA_DATA4)pData;
	int nNo = GetCharNo (((PCMDPARA_DATA4)pData)->pID);
	PCHARINFO pChar;

	if (nNo < 0) {
		return;
	}

	pChar = g_aCharInfo[nNo];
	if (pPara->dwData) {
		pChar->byEfectIdle = pPara->byData;
		if (pChar->byEfectIdle == 0) {
			pChar->dwTimeEfc = 0;
			pChar->byEfcAnime = 0;
		}
		return;
	} else {
		pChar->byEfect = pPara->byData;
	}
	pChar->dwTimeEfc = 0;
	pChar->byEfcAnime = 0;

	if (pChar->byNpcType) {
		switch (pChar->byNpcType) {
		case NPCTYPE_NOMOVE:
		case NPCTYPE_MOVERAND:
		case NPCTYPE_BLOCK:
		case NPCTYPE_BATTLE1:
		case NPCTYPE_BATTLE2:
		case NPCTYPE_USEMAGIC:
		case NPCTYPE_USEMAGICPARENT:
		case NPCTYPE_ATACK:
			break;
		case NPCTYPE_BOMB:
		case NPCTYPE_BOMBBLOCK:
		case NPCTYPE_BOMBITEM:
			pChar->dwLastAnime = timeGetTime ();
			if (pChar->byEfect != 0) {
				pChar->byAnime = 0;
				g_bDraw = TRUE;
			}
			return;
		default:
			return;
		}
	}
	pChar->dwTimeEfc = timeGetTime ();
	PEFCINFO pEfc = g_EfcInfo.GetPtr (pChar->byEfect - 1);
	/* 音付き？ */
	if (pEfc && pEfc->bySound) {
		if (g_bComEfcONOFF) {
			BYTE byNo = 0;
			for (int i = 0; ; i ++) {
				if (adwSoundNoTbl[i] == -1) {
					break;
				}
				if (pEfc->bySound == adwSoundNoTbl[i]) {
					byNo = i;
					break;
				}
			}
			DXAudio.PlaySecoundary (&aSoundTbl[adwSoundNoTbl[byNo]]);
		}
	}
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcCOMEFC												 */
/* 内容：受信データ処理(吹き出し通知)										 */
/* 日付：2003/08/12															 */
/* ========================================================================= */
void RecvDataProcCOMEFC(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;
	int nNo = GetCharNo (((PCMDPARA_DATA1)pData)->pID);
	PCHARINFO pChar;

	if (nNo < 0) {
		return;
	}

	pChar = g_aCharInfo[nNo];
	pChar->byComEfc = pPara->byData;
	pChar->byComEfcAnime = 0;
	pChar->dwTimeComEfc = timeGetTime ();

	PCOMEFCINFO pComEfc = &g_pComEfcInfo[pPara->byData - 1];

	/* 効果音あり？ */
	if (pComEfc->bySound) {
		if (g_bComEfcONOFF) {
			BYTE byNo = 0;
			for (int i = 0; ; i ++) {
				if (adwSoundNoTbl[i] == -1) {
					break;
				}
				if (pComEfc->bySound == adwSoundNoTbl[i]) {
					byNo = i;
					break;
				}
			}
			DXAudio.PlaySecoundary (&aSoundTbl[adwSoundNoTbl[byNo]]);
		}
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcERR													 */
/* 内容：受信データ処理(エラー通知)											 */
/* 日付：2003/08/14															 */
/* ========================================================================= */
void RecvDataProcERR(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;
	PWNDINFO pWnd = NULL;

	switch (pPara->byData) {
	case SBOERR_NAME:
		if (g_byGameState < GAMESTATE_MOVE) {
			pWnd = MakeWindowMSG3SEC ("その名前はすでに使われています。");
			pWnd->pParent = g_WndInfo[GetWindowID (g_dwActiveMsgID)];
			g_dwActiveMsgID = pWnd->dwID;
			PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
			ZeroMemory (pChar->szName, sizeof (pChar->szName));
			int nNo = GetWindowID (g_dwMsgIDMENUCHARINFO);
			g_WndInfo[nNo]->dwTimeDrawStart = 0;
		}
		break;
	}
	if (pWnd) {
		g_bDraw = TRUE;
		pWnd->nData1 = MSG3SEC_ACC;
		g_WndInfo.Add (pWnd);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcGETACC												 */
/* 内容：受信データ処理(アカウント・パスワード取得)							 */
/* 日付：2003/08/23															 */
/* ========================================================================= */
void RecvDataProcGETACC(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_ACCADD pPara = (PCMDPARA_ACCADD)pData;

	if (!g_hWndAdmin) {
		return;
	}

	LPSTR pszAcc, pszPas;
	pszAcc = new char[MAX_ACCNAME];
	pszPas = new char[MAX_ACCNAME];
	ZeroMemory (pszAcc, MAX_ACCNAME);
	ZeroMemory (pszPas, MAX_ACCNAME);
	wsprintf (pszAcc, "%s", pPara->szAcc);
	wsprintf (pszPas, "%s", pPara->szPas);
	PostMessage (g_hWndAdmin, WM_ADMINGETACC, (WPARAM)pszAcc, (WPARAM)pszPas);
}

/* ========================================================================= */
/* 関数名：RecvDataProcGETACCINFO											 */
/* 内容：受信データ処理(アカウント情報要求)									 */
/* 日付：2003/08/30															 */
/* ========================================================================= */
void RecvDataProcGETACCINFO(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_CHARINFO pTmp;

	if (!g_hWndAdmin) {
		return;
	}

	pTmp = new CMDPARA_CHARINFO;
	ZeroMemory (pTmp, sizeof (CMDPARA_CHARINFO));
	SboPackGetCHARINFO (pTmp, pData, NULL);

	PostMessage (g_hWndAdmin, WM_ADMINGETACCINFO, (WPARAM)pTmp, 0);
}

/* ========================================================================= */
/* 関数名：RecvDataProcCEFINFO												 */
/* 内容：受信データ処理(吹き出し情報)										 */
/* 日付：2003/09/06															 */
/* ========================================================================= */
void RecvDataProcCEFINFO(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_CHGCEF pPara = (PCMDPARA_CHGCEF)pData;
	PCOMEFCINFO pComEfcNew;
	PBYTE pRead = (PBYTE)((PBYTE)pPara + sizeof (PCMDPARA_CHGCEF));

	for (int i = 0; i < 99; i ++) {
		PCOMEFCINFO pComEfc = &g_pComEfcInfo[i];
		SAFE_DELETE_ARRAY (pComEfc->pAnime);
		pComEfcNew = (PCOMEFCINFO)pRead;

		pComEfc->byAnimeCount = pComEfcNew->byAnimeCount;
		pComEfc->pAnime = pComEfcNew->pAnime;
		pComEfc->bySound = pComEfcNew->bySound;
		pRead += sizeof (COMEFCINFO);
		if (pComEfc->pAnime) {
			pComEfc->pAnime = new COMEFCANIMEINFO[pComEfc->byAnimeCount];
			CopyMemory (pComEfc->pAnime, pRead, sizeof (COMEFCANIMEINFO) * pComEfc->byAnimeCount);
			pRead += sizeof (COMEFCANIMEINFO) * pComEfc->byAnimeCount;
		}
	}
	if (g_hWndBalloon) {
		InvalidateRect (g_hWndBalloon, NULL, TRUE);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHGCEF												 */
/* 内容：受信データ処理(吹き出し情報更新)									 */
/* 日付：2003/09/06															 */
/* ========================================================================= */
void RecvDataProcCHGCEF(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_CHGCEF pRecv = (PCMDPARA_CHGCEF)pData;
	PCOMEFCINFO pComEfc = &g_pComEfcInfo[pRecv->wCount], pComEfcNew;

	if (pComEfc->pAnime) {
		if (pComEfc->byAnimeCount == 1) {
			SAFE_DELETE (pComEfc->pAnime);
		} else {
			SAFE_DELETE_ARRAY (pComEfc->pAnime);
		}
	}

	pComEfcNew = (PCOMEFCINFO)(pData + sizeof (PCMDPARA_CHGCEF));
	pComEfc->byAnimeCount = pComEfcNew->byAnimeCount;
	pComEfc->pAnime = pComEfcNew->pAnime;
	pComEfcNew ++;
	if (pComEfc->pAnime) {
		pComEfc->pAnime = new COMEFCANIMEINFO[pComEfc->byAnimeCount];
		CopyMemory (pComEfc->pAnime, pComEfcNew, pComEfc->byAnimeCount * sizeof (COMEFCANIMEINFO));
	}
	if (g_hWndBalloon) {
		InvalidateRect (g_hWndBalloon, NULL, TRUE);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcFADEINOUT											 */
/* 内容：受信データ処理(フェードインアウト)									 */
/* 日付：2003/09/11															 */
/* ========================================================================= */
void RecvDataProcFADEINOUT(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;

	/* フェードアウト？ */
	if (pPara->byData == 0) {
		g_aFadeInOutTbl.Add (0);
		/* 暗くなりきるまで、続きの受信データ(次のマップ情報など)は処理しない */
		RecvDataHoldStart ();

	} else {
		g_aFadeInOutTbl.Add (1);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHGITEM												 */
/* 内容：受信データ処理(アイテム情報更新)									 */
/* 日付：2003/09/13															 */
/* ========================================================================= */
void RecvDataProcCHGITEM(PBYTE pData, DWORD dwDataSize)
{
	CMDPARA_CHGITEM Para;
	PCMDPARA_CHGITEM pPara = &Para;
	PBYTE pDataPtr;

	/* 名前は可変長で届くので構造体に戻す（後ろにメッセージ・詳細データが続く） */
	pDataPtr = SboPackGetCHGITEM (&Para, pData, NULL);
	if (pDataPtr == NULL) {
		return;
	}

	DWORD dwCount = g_aItemInfo.GetSize ();
	PITEMINFO pItem = NULL;
	/* 追加？ */
	if (dwCount <= pPara->dwID) {
		if (dwCount + 2 <= pPara->dwID) {
			return;
		}
		PITEMINFO pItemNew = new ITEMINFO;
		ZeroMemory (pItemNew, sizeof (ITEMINFO));
		g_aItemInfo.Add (pItemNew);
		pItem = g_aItemInfo[dwCount];

	/* 更新 */
	} else {
		pItem = g_aItemInfo[pPara->dwID];
	}

	if (pItem->byType == ITEMTYPE_MSG) {
		PITEMINFO_MSG pInfo = (PITEMINFO_MSG)pItem->pData;
		if (pInfo) {
			SAFE_DELETE_ARRAY (pInfo->pMsgMe);
			SAFE_DELETE_ARRAY (pInfo->pMsgTo);
		}
	}
	SAFE_DELETE_ARRAY (pItem->pMsg);
	SAFE_DELETE_ARRAY (pItem->pData);
	ZeroMemory (pItem->szName, sizeof (pItem->szName));
	SboTextCopy (pItem->szName, sizeof (pItem->szName), pPara->szName);
	pItem->byType = pPara->byType;
	pItem->byData = pPara->byData;
	pItem->byFlg = pPara->byFlg;
	pItem->bySound = pPara->bySound;
	pItem->bySexDistinction = pPara->bySexDistinction;
	pItem->byEraseProbability = pPara->byEraseProbability;
	pItem->wGrpID = pPara->wGrpID;
	pItem->dwGold = pPara->dwGold;
	pItem->pData = pPara->pData;

	/* 使った時のメッセージ */
	if (pPara->pMsg) {
		int nLen = strlen ((LPSTR)pDataPtr) + 1;
		pItem->pMsg = new char[nLen];
		ZeroMemory (pItem->pMsg, nLen);
		strcat ((LPSTR)pItem->pMsg, (LPSTR)pDataPtr);
		pDataPtr += nLen;
	}

	/* 詳細データ */
	if (pItem->pData) {
		DWORD dwSize = GetItemDataSize (pItem->byType);
		pItem->pData = new BYTE[dwSize];
		ZeroMemory (pItem->pData, dwSize);
		pDataPtr = SboPackGetItemData (pItem->pData, pItem->byType, dwSize, pDataPtr, NULL);
		if (pItem->byType == ITEMTYPE_MSG) {
			PITEMINFO_MSG pInfo = (PITEMINFO_MSG)pItem->pData;
			if (pInfo) {
				if (pInfo->pMsgMe) {
					pInfo->pMsgMe = new char[strlen ((LPSTR)pDataPtr) + 1];
					strcpy ((LPSTR)pInfo->pMsgMe, (LPSTR)pDataPtr);
					pDataPtr += (strlen ((LPSTR)pDataPtr) + 1);
				}
				if (pInfo->pMsgTo) {
					pInfo->pMsgTo = new char[strlen ((LPSTR)pDataPtr) + 1];
					strcpy ((LPSTR)pInfo->pMsgTo, (LPSTR)pDataPtr);
					pDataPtr += (strlen ((LPSTR)pDataPtr) + 1);
				}
			}
		}
	}

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINITEMCHG, pPara->dwID, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcITEMINFO												 */
/* 内容：受信データ処理(アイテム情報)										 */
/* 日付：2003/09/13															 */
/* ========================================================================= */
void RecvDataProcITEMINFO(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA3 pPara = (PCMDPARA_DATA3)pData;
	int i;

	/* 今持ってる情報をクリア */
	for (i = 0; i < g_aItemInfo.GetSize (); i ++) {
		if (g_aItemInfo[i]->byType == ITEMTYPE_MSG) {
			PITEMINFO_MSG pInfo = (PITEMINFO_MSG)g_aItemInfo[i]->pData;
			if (pInfo) {
				SAFE_DELETE_ARRAY (pInfo->pMsgMe);
				SAFE_DELETE_ARRAY (pInfo->pMsgTo);
			}
		}
		SAFE_DELETE_ARRAY (g_aItemInfo[i]->pData);
		SAFE_DELETE_ARRAY (g_aItemInfo[i]->pMsg);
		SAFE_DELETE (g_aItemInfo[i]);
	}

	PITEMINFO pItem = NULL;
	PBYTE pDataNew = (PBYTE)pPara + sizeof (CMDPARA_DATA3);
	for (i = 0; i < (int)pPara->dwData; i ++) {
		PITEMINFO pItemNew = new ITEMINFO;
		/* 名前は可変長で届くので構造体に戻す */
		ZeroMemory (pItemNew, sizeof (ITEMINFO));
		pDataNew = SboPackGetITEMINFO (pItemNew, pDataNew, NULL);

		/* 使った時のメッセージ */
		if (pItemNew->pMsg) {
			int nLen = strlen ((LPSTR)pDataNew) + 1;
			pItemNew->pMsg = new char[nLen];
			ZeroMemory (pItemNew->pMsg, nLen);
			strcat ((LPSTR)pItemNew->pMsg, (LPSTR)pDataNew);
			pDataNew += nLen;
		}
		/* 詳細データ */
		if (pItemNew->pData) {
			DWORD dwSize = GetItemDataSize (pItemNew->byType);
			PVOID pDataTmp = new BYTE[dwSize];
			ZeroMemory (pDataTmp, dwSize);
			pDataNew = SboPackGetItemData (pDataTmp, pItemNew->byType, dwSize, pDataNew, NULL);
			pItemNew->pData = pDataTmp;
			if (pItemNew->byType == ITEMTYPE_MSG) {
				PITEMINFO_MSG pInfo = (PITEMINFO_MSG)pItemNew->pData;
				if (pInfo) {
					if (pInfo->pMsgMe) {
						pInfo->pMsgMe = new char[strlen ((LPSTR)pDataNew) + 1];
						strcpy ((LPSTR)pInfo->pMsgMe, (LPSTR)pDataNew);
						pDataNew += (strlen ((LPSTR)pDataNew) + 1);
					}
					if (pInfo->pMsgTo) {
						pInfo->pMsgTo = new char[strlen ((LPSTR)pDataNew) + 1];
						strcpy ((LPSTR)pInfo->pMsgTo, (LPSTR)pDataNew);
						pDataNew += (strlen ((LPSTR)pDataNew) + 1);
					}
				}
			}
		}
		g_aItemInfo.Add (pItemNew);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHARITEM												 */
/* 内容：受信データ処理(所持アイテム情報)									 */
/* 日付：2003/09/13															 */
/* ========================================================================= */
void RecvDataProcCHARITEM(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_CHARITEM pPara = (PCMDPARA_CHARITEM)pData;
	int nNo = GetCharNo (pPara->pID);
	PCHARINFO pChar;

	if (nNo < 0) {
		return;
	}

	pChar = g_aCharInfo[nNo];
	CopyMemory (pChar->waItem, pPara->waItem, sizeof (pChar->waItem));
	CopyMemory (pChar->waEqu, pPara->waEqu, sizeof (pChar->waEqu));
	CopyMemory (pChar->waImportant, pPara->waImportant, sizeof (pChar->waImportant));
	RenewATDF (nNo);

	/* 自分の手持ちが変わったら（並べ替えなど）、開いている道具の一覧を描き直す */
	if (nNo == g_nMyCharID) {
		int i, nCount = GetItemListRows (nNo);
		/* 手持ちから無くなった種類の装備品・道具は、ショートカットの枠から外す */
		PruneItemKeys (pChar);
		if ((g_nProcShopID >= 0) && (g_nProcMakerID < 0)) {
			ShopRedrawItemInfo ();	/* お店の買う一覧の「手持ち○個」 */
		}
		for (i = 0; i < g_WndInfo.GetSize (); i ++) {
			PWNDINFO pWnd = g_WndInfo[i];
			if (pWnd->nType == WNDTYPE_IMPORTANT) {
				/* 大事な物の一覧は大事な物の数に収める */
				ListScrollFitMargin (pWnd, (int)pWnd->byData1 + pWnd->nData1, GetImportantCount (nNo), LISTSCROLL_MARGIN);
				pWnd->dwTimeDrawStart = 0;
				g_bDraw = TRUE;
				UpdateWindowITEMINFOList (pWnd);
				continue;
			}
			if (pWnd->nType != WNDTYPE_COMMANDITEM) {
				continue;
			}
			/* カーソルの番号は一覧の先頭(byData1)からの数。持ち物の数に収める */
			ListScrollFitMargin (pWnd, (int)pWnd->byData1 + pWnd->nData1, nCount, LISTSCROLL_MARGIN);
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
			UpdateWindowITEMINFOList (pWnd);
		}
	}

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINCHARITEM, nNo, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcSVRINFO												 */
/* 内容：受信データ処理(サーバー情報)										 */
/* 日付：2003/09/18															 */
/* ========================================================================= */
void RecvDataProcSVRINFO(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_SVRINFO pPara = (PCMDPARA_SVRINFO)pData;

	if (g_hWndAdmin == NULL) {
		return;
	}
	PCMDPARA_SVRINFO pNew = new CMDPARA_SVRINFO;
	CopyMemory (pNew, pPara, sizeof (CMDPARA_SVRINFO));
	PostMessage (g_hWndAdmin, WM_ADMINSVRINFO, (WPARAM)pNew, 0);
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAPCHARINFO											 */
/* 内容：受信データ処理(マップ内キャラ数通知)								 */
/* 日付：2003/09/20															 */
/* ========================================================================= */
void RecvDataProcMAPCHARINFO(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_MAPCHARINFO pPara = (PCMDPARA_MAPCHARINFO)pData;

	g_dwCountPC = pPara->dwCountPC;
	g_dwCountNPC = pPara->dwCountNPC;
}

/* ========================================================================= */
/* 関数名：RecvDataProcNAMECOLOR											 */
/* 内容：受信データ処理(名前の色設定)										 */
/* 日付：2003/09/20															 */
/* ========================================================================= */
void RecvDataProcNAMECOLOR(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_NAMECOLOR pPara = (PCMDPARA_NAMECOLOR)pData;
	PCHARINFO pChar;

	int nNo = GetCharNo (pPara->pID);

	if (nNo < 0) {
		return;
	}

	pChar = g_aCharInfo[nNo];
	pChar->clName = pPara->clName;
	pChar->clSpeech = pPara->clSpeech;
}

/* ========================================================================= */
/* 関数名：RecvDataProcSHOP													 */
/* 内容：受信データ処理(店情報)												 */
/* 日付：2003/09/21															 */
/* ========================================================================= */
void RecvDataProcSHOP(PBYTE pData, DWORD dwDataSize)
{
	int i;
	PCMDPARA_SHOP pPara = (PCMDPARA_SHOP)pData;
	PBYTE pszMsg = pData + sizeof (CMDPARA_SHOP);

	if (g_byGameState < GAMESTATE_MOVE) {
		return;
	}

	/* 追加？ */
	if ((g_pMapInfo->byCountShop == 0) || (pPara->byID >= g_pMapInfo->byCountShop)) {
		/* 更新用のデータ作成 */
		PSHOPINFO pShopNew = new SHOPINFO;
		ZeroMemory (pShopNew, sizeof (SHOPINFO));

		pShopNew->byCountItem = pPara->byCountItem;
		CopyMemory (pShopNew->awItem, pPara->awItem, sizeof (pPara->awItem));
		pShopNew->dwItemCRC = g_crc.GetCRC ((PBYTE)pShopNew->awItem, sizeof (pShopNew->awItem));
		for (i = 0; i < MAX_SHOPMSG; i ++) {
			if (pPara->apMsg[i]) {
				pShopNew->apMsg[i] = new char[strlen ((LPSTR)pszMsg) + 1];
				ZeroMemory (pShopNew->apMsg[i], strlen ((LPSTR)pszMsg) + 1);
				strcat (pShopNew->apMsg[i], (LPSTR)pszMsg);
				pszMsg += (strlen ((LPSTR)pszMsg) + 1);
				pShopNew->dwMsgCRC[i] = g_crc.GetCRC ((PBYTE)pShopNew->apMsg[i], strlen ((LPSTR)pShopNew->apMsg[i]) + 1);
			}
		}
	
		g_pMapInfo->byCountShop ++;
		PSHOPINFO pShopInfoNew = new SHOPINFO[g_pMapInfo->byCountShop];
		ZeroMemory (pShopInfoNew, sizeof (SHOPINFO) * g_pMapInfo->byCountShop);
		CopyMemory (pShopInfoNew, g_pMapInfo->pShopInfo, sizeof (SHOPINFO) * (g_pMapInfo->byCountShop - 1));
		pShopInfoNew[g_pMapInfo->byCountShop - 1] = *pShopNew;

		if (g_pMapInfo->byCountShop == 2) {
			SAFE_DELETE (g_pMapInfo->pShopInfo);
		} else {
			SAFE_DELETE_ARRAY (g_pMapInfo->pShopInfo);
		}
		g_pMapInfo->pShopInfo = pShopInfoNew;

	/* 更新？ */
	} else {
		PSHOPINFO pShop = &g_pMapInfo->pShopInfo[pPara->byID];
		pShop->byCountItem = pPara->byCountItem;
		CopyMemory (pShop->awItem, pPara->awItem, sizeof (pPara->awItem));
		pShop->dwItemCRC = g_crc.GetCRC ((PBYTE)pShop->awItem, sizeof (pShop->awItem));
		for (int i = 0; i < MAX_SHOPMSG; i ++) {
			SAFE_DELETE_ARRAY (pShop->apMsg[i]);
			pShop->apMsg[i] = new char[strlen ((LPSTR)pszMsg) + 1];
			ZeroMemory (pShop->apMsg[i], strlen ((LPSTR)pszMsg) + 1);
			strcat (pShop->apMsg[i], (LPSTR)pszMsg);
			pszMsg += (strlen ((LPSTR)pszMsg) + 1);
			pShop->dwMsgCRC[i] = g_crc.GetCRC ((PBYTE)pShop->apMsg[i], strlen ((LPSTR)pShop->apMsg[i]) + 1);
		}
	}
	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINSHOPINFO, (WPARAM)pPara->byID, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcEFC													 */
/* 内容：受信データ処理(エフェクト情報更新)									 */
/* 日付：2003/09/23															 */
/* ========================================================================= */
void RecvDataProcEFC(BYTE *pData, DWORD dwDataSize)
{
	DWORD dwSizeTmp;
	PCMDPARA_CHGEFC pRecv = (PCMDPARA_CHGEFC)pData;
	PEFCINFO pEfcInfo, pEfcInfoTmp;

	if (g_byGameState < GAMESTATE_MOVE) {
		return;
	}

	pEfcInfoTmp	= g_EfcInfo.SetSendData ((PBYTE)(pRecv + 1), dwSizeTmp);
	pEfcInfo	= g_EfcInfo.GetPtr (pRecv->wData);
	/* 追加？ */
	if (pEfcInfo == NULL) {
		g_EfcInfo.Add (pEfcInfoTmp);

	/* 更新 */
	} else {
		g_EfcInfo.Renew (pRecv->wData, pEfcInfoTmp);
	}

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINEFCINFO, (WPARAM)pRecv->wData, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcEFCINFO												 */
/* 内容：受信データ処理(エフェクト情報通知)									 */
/* 日付：2003/09/23															 */
/* ========================================================================= */
void RecvDataProcEFCINFO(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_CHGEFC pPara = (PCMDPARA_CHGEFC)pData;

	g_EfcInfo.SetAllSendData ((PBYTE)(pPara + 1));

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINEFCINFO, (WPARAM)pPara->wData, 0);
	}
}


/* ========================================================================= */
/* 関数名：	RecvDataProcMAIN_CHAR											 */
/* 内容：	受信データ処理(キャラ系コマンド)								 */
/* 日付：	2006/07/26														 */
/* ========================================================================= */

void RecvDataProcMAIN_CHAR(PBYTE pData, DWORD dwDataSize)
{
	if (RecvDataProcTblCHAR[pData[1]]) {
		RecvDataProcTblCHAR[pData[1]](pData, dwDataSize);
	}
}


/* ========================================================================= */
/* 関数名：RecvDataProcCHARSTATUS											 */
/* 内容：受信データ処理(キャラステータス通知)								 */
/* 日付：2003/09/30															 */
/* ========================================================================= */
void RecvDataProcCHARSTATUS(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_CHARSTATUS pPara = (PCMDPARA_CHARSTATUS)pData;
	int nNo = GetCharNo (pPara->pID);
	PCHARINFO pChar;

	if (nNo < 0) {
		return;
	}

	pChar = g_aCharInfo[nNo];
	pChar->bySaveFlg		= pPara->bySaveFlg;
	pChar->byPW				= pPara->byPW;
	pChar->byDEX			= pPara->byDEX;
	pChar->byST				= pPara->byST;
	pChar->byIT				= pPara->byIT;
	pChar->byLK				= pPara->byLK;
	pChar->byNpcType		= pPara->byNpcType;
	pChar->byJOB			= pPara->byJOB;
	pChar->byLevel			= pPara->byLevel;
	pChar->chAttrFire		= pPara->chAttrFire;
	pChar->chAttrWater		= pPara->chAttrWater;
	pChar->chAttrWind		= pPara->chAttrWind;
	pChar->chAttrEarth		= pPara->chAttrEarth;
	pChar->chAttrLight		= pPara->chAttrLight;
	pChar->chAttrDark		= pPara->chAttrDark;
	pChar->wAT				= pPara->wAT;
	pChar->wDF				= pPara->wDF;
	pChar->wMaxHP			= pPara->wMaxHP;
	pChar->wHP				= pPara->wHP;
	pChar->wMaxMana			= pPara->wMaxMana;
	pChar->wMana			= pPara->wMana;
	pChar->wDFMagic			= pPara->wDFMagic;
	pChar->dwGold			= pPara->dwGold;
	pChar->dwExp			= pPara->dwExp;
	pChar->byDrunkPoint		= pPara->byDrunkPoint;
	pChar->byDrunkLV		= pPara->byDrunkLV;
	pChar->byDropProbability = pPara->byDropProbability;
	CopyMemory (pChar->waEqu, pPara->waEqu, sizeof (pChar->waEqu));
	CopyMemory (pChar->abyMagic, pPara->abyMagic, sizeof (pChar->abyMagic));
	RenewATDF (nNo);
	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINCHARSTATUS, nNo, 0);
	}

	if (nNo == g_nMyCharID) {
		if (g_aCharInfo[g_nMyCharID]->wHP == 0) {
			int nNoCmd = GetWindowID (g_dwMsgIDCommand);
			if (nNoCmd >= 0) {
				EraseWindow ((PWNDINFO)g_WndInfo[nNoCmd]);
				g_dwMsgIDCommand = 0;
				g_bDraw = TRUE;
			}
		}
		RenewUseMagicInfo ();

		/* 「強さ」の特技の一覧を開いていたら、並べ替えた後の順で描き直す */
		for (int iWnd = 0; iWnd < g_WndInfo.GetSize (); iWnd ++) {
			PWNDINFO pWndMagic = (PWNDINFO)g_WndInfo[iWnd];
			if (pWndMagic->nType == WNDTYPE_STATUSMAGIC) {
				pWndMagic->dwTimeDrawStart = 0;
				g_bDraw = TRUE;
			}
		}
	}

	int nNoTmp = GetWindowID (g_dwMsgIDGold);
	if (nNoTmp >= 0) {
		PWNDINFO pWndTmp = (PWNDINFO)g_WndInfo[nNoTmp];
		pWndTmp->dwTimeDrawStart = 0;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcTARGETCHAR											 */
/* 内容：受信データ処理(ターゲット要求)										 */
/* 日付：2004/11/21															 */
/* ========================================================================= */
void RecvDataProcTARGETCHAR(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA3 pPara = (PCMDPARA_DATA3)pData;

	/* ターゲット指定？ */
	if (pPara->dwData != -1) {

	/* ターゲット解除 */
	} else {
		if (g_dwActiveMsgID == 0) {
			SAFE_DELETE (g_pTargetSelectInfo);
		}
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHARSTATUSHP											 */
/* 内容：受信データ処理(キャラステータス(HPのみ)通知)						 */
/* 日付：2003/10/05															 */
/* ========================================================================= */
void RecvDataProcCHARSTATUSHP(BYTE *pData, DWORD dwDataSize)
{
	BYTE byCharStateBack;
	PCMDPARA_CHARSTATUSHP pPara = (PCMDPARA_CHARSTATUSHP)pData;
	int nNo = GetCharNo (pPara->pID);
	PCHARINFO pChar;

	if (nNo < 0) {
		return;
	}

	pChar = g_aCharInfo[nNo];
	byCharStateBack		= pChar->byCharState;
	pChar->byCharState	= pPara->byCharState;
	pChar->wHP			= pPara->wHP;
	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINCHARSTATUS, nNo, 0);
	}

	if (nNo == g_nMyCharID) {
		if (byCharStateBack == CHARSTATE_DEAD) {
			/* 蘇生した？ */
			if (pChar->byCharState != CHARSTATE_DEAD) {
				AllEraseWindow ();
			}
		}
		if (g_aCharInfo[g_nMyCharID]->wHP == 0) {
			AllEraseWindow ();
		}
		/* 倒れた？(溜めていたターンゲージ・詠唱は取りやめる) */
		if ((pChar->byCharState == CHARSTATE_DEAD) || (pChar->wHP == 0)) {
			CancelTurnGage (pChar);
			if (pChar->dwTimeTurnMagicLV) {
				/* 詠唱エフェクトを消す */
				SendCmdEFECTCHG (0, TRUE);
			}
			ResetMagicCast (pChar, FALSE);
			SAFE_DELETE (g_pTargetSelectInfo);
		}
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHARSTATUSGOLD										 */
/* 内容：受信データ処理(キャラステータス(所持金と経験値)通知)				 */
/* 日付：2003/11/19															 */
/* ========================================================================= */
void RecvDataProcCHARSTATUSGOLD(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA5 pPara = (PCMDPARA_DATA5)pData;
	int nNo = GetCharNo (pPara->pID);
	PCHARINFO pChar;

	if (nNo < 0) {
		return;
	}

	pChar = g_aCharInfo[nNo];
	pChar->dwGold	= pPara->dwData1;
	pChar->dwExp	= pPara->dwData2;
	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINCHARSTATUS, nNo, 0);
	}
	int nNoTmp = GetWindowID (g_dwMsgIDGold);
	if (nNoTmp >= 0) {
		PWNDINFO pWndTmp = (PWNDINFO)g_WndInfo[nNoTmp];
		pWndTmp->dwTimeDrawStart = 0;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcTARGETCHARPC											 */
/* 内容：受信データ処理(ついていく通知)										 */
/* 日付：2003/10/07															 */
/* ========================================================================= */
void RecvDataProcTARGETCHARPC(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA3 pPara = (PCMDPARA_DATA3)pData;
	int nNo = GetCharNo (pPara->pID);

	if (nNo < 0) {
		return;
	}

	if (nNo != g_nMyCharID) {
		return;
	}

	PCHARINFO pChar = g_aCharInfo[nNo];
	pChar->dwTargetTblID3 = pPara->dwData;
}

/* ========================================================================= */
/* 関数名：RecvDataProcADDCHAREFC											 */
/* 内容：受信データ処理(文字エフェクト追加)									 */
/* 日付：2003/10/13															 */
/* ========================================================================= */
void RecvDataProcADDCHAREFC(BYTE *pData, DWORD dwDataSize)
{
	CMDPARA_ADDCHAREFC Para;
	PCMDPARA_ADDCHAREFC pPara = &Para;
	/* 文字列は可変長で届くので構造体に戻す */
	SboPackGetADDCHAREFC (&Para, pData, NULL);
	int nNo = GetCharNo (pPara->pID);

	if (nNo < 0) {
		return;
	}

	PCHARINFO pChar = g_aCharInfo[nNo];
	PCHAREFCINFO pCharEfc = NULL;
	int i;
	for (i = 0; i < MAX_COUNTCHAREFC; i ++) {
		pCharEfc = &pChar->aCharEfcInfo[i];
		if (pCharEfc->szMsg[0] == 0) {
			break;
		}
	}
	/* 空きがなかった？ */
	if (i >= MAX_COUNTCHAREFC) {
		/* 最初のを上書き */
		i = 0;
	}

	pCharEfc = &pChar->aCharEfcInfo[i];
	ZeroMemory (pCharEfc, sizeof (CHAREFCINFO));
	strcat (pCharEfc->szMsg, pPara->szMsg);
	pCharEfc->color = pPara->color;
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAPLOOK												 */
/* 内容：受信データ処理(マップの時間帯・季節・環境音)								 */
/*       MAPINFO は送り直さず、時間帯・季節・置き換え表・環境音だけを書き換える。	 */
/*       描き直しは描画側の MapSeasonRenew に任せる							 */
/* ========================================================================= */
void RecvDataProcMAPLOOK(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_MAPLOOK pPara = (PCMDPARA_MAPLOOK)pData;

	if (dwDataSize < sizeof (CMDPARA_MAPLOOK)) {
		return;
	}
	if ((g_pMapInfo == NULL) || (g_nMyCharID < 0) || (g_aCharInfo[g_nMyCharID]->dwMapID != pPara->dwMapID)) {
		return;
	}

	g_pMapInfo->byTimeZone = (pPara->byTimeZone <= MAPTIMEZONE_NIGHT) ? pPara->byTimeZone : (BYTE)MAPTIMEZONE_NONE;
	g_pMapInfo->bySeason = (pPara->bySeason <= MAPSEASON_WINTER) ? pPara->bySeason : (BYTE)MAPSEASON_NONE;
	g_pMapInfo->bySeasonPartsCount = min (pPara->bySeasonPartsCount, (BYTE)MAX_MAPSEASONPARTS);
	ZeroMemory (g_pMapInfo->aSeasonParts, sizeof (g_pMapInfo->aSeasonParts));
	CopyMemory (g_pMapInfo->aSeasonParts, pPara->aSeasonParts, sizeof (MAPSEASONPARTS) * g_pMapInfo->bySeasonPartsCount);
	/* 環境音（再生は SboCliAmbient が g_pMapInfo を読んで行う。ここでは値を写すだけ） */
	g_pMapInfo->byPartsAmbientCount = min (pPara->byPartsAmbientCount, (BYTE)MAX_MAPPARTSAMBIENT);
	ZeroMemory (g_pMapInfo->aPartsAmbient, sizeof (g_pMapInfo->aPartsAmbient));
	CopyMemory (g_pMapInfo->aPartsAmbient, pPara->aPartsAmbient, sizeof (MAPPARTSAMBIENT) * g_pMapInfo->byPartsAmbientCount);
	g_pMapInfo->byAmbientSrcCount = min (pPara->byAmbientSrcCount, (BYTE)MAX_MAPAMBIENTSRC);
	ZeroMemory (g_pMapInfo->aAmbientSrc, sizeof (g_pMapInfo->aAmbientSrc));
	CopyMemory (g_pMapInfo->aAmbientSrc, pPara->aAmbientSrc, sizeof (MAPAMBIENTSRC) * g_pMapInfo->byAmbientSrcCount);
	g_pMapInfo->byAmbientBase = (pPara->byAmbientBase <= AMBIENT_MAX) ? pPara->byAmbientBase : (BYTE)AMBIENT_NONE;
	g_pMapInfo->byAmbientBaseVol = min (pPara->byAmbientBaseVol, (BYTE)100);
	MapSeasonRenew ();
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHGMAPCOLOR											 */
/* 内容：受信データ処理(マップ色変換)										 */
/* 日付：2003/10/18															 */
/* ========================================================================= */
void RecvDataProcCHGMAPCOLOR(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_CHGMAPCOLOR pPara = (PCMDPARA_CHGMAPCOLOR)pData;

	if (g_aCharInfo[g_nMyCharID]->dwMapID != pPara->dwMapID) {
		return;
	}

	g_pMapInfo->clChg = pPara->color;
	int i;

	delete g_pDibMapParts;
	g_pDibMapParts = new CImg32;
	g_pDibMapParts->CreateWithoutGdi (16 * 32, (g_wCountMapParts / 16 + 1) * 32);
	g_pDibMapParts->Clear ();

	for (i = 0; i < g_wCountMapParts; i ++) {
		PMAPPARTSINFO pParts = &g_pMapPartsInfo[i];
		int no, xx, yy;
		DWORD dwID;
		if (pParts->wBackID) {
			no = pParts->wBackID / (g_byMapGrpCountX * g_byMapGrpCountY);
			dwID = pParts->wBackID % (g_byMapGrpCountX * g_byMapGrpCountY);
			xx = (dwID % g_byMapGrpCountX) * 32;
			yy = dwID / g_byMapGrpCountX * 32;
			g_pDibMapParts->Blt ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy);
		}
		no = pParts->wGrpID / (g_byMapGrpCountX * g_byMapGrpCountY);
		dwID = pParts->wGrpID % (g_byMapGrpCountX * g_byMapGrpCountY);
		xx = (dwID % g_byMapGrpCountX) * 32;
		yy = dwID / g_byMapGrpCountX * 32;
		if (pParts->byLevel) {
			g_pDibMapParts->BltAlpha ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy, pParts->byLevel, TRUE);
		} else {
			g_pDibMapParts->Blt ((i % 16) * 32, i / 16 * 32, 32, 32, g_apDibMapBack[no], xx, yy, TRUE);
		}
	}
	if (g_pMapInfo->clChg) {
		g_pDibMapParts->ChgColor (0, 0, 0, 0, pPara->color);
	}

	for (i = 0; i < g_wCountMapPartsGrp; i ++) {
		g_apDibMap[i]->Blt (0, 0, 0, 0, g_apDibMapBack[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibMap[i]->ChgColor (0, 0, 0, 0, pPara->color);
		}
	}
	for (i = 0; i < g_wCountCharGrp; i ++) {
		g_apDibChar[i]->Blt (0, 0, 0, 0, g_apDibCharBack[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibChar[i]->ChgColor (0, 0, 0, 0, pPara->color);
		}
	}
	for (i = 0; i < g_wCountCharGrp1632; i ++) {
		g_apDibChar1632[i]->Blt (0, 0, 0, 0, g_apDibChar1632Back[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibChar1632[i]->ChgColor (0, 0, 0, 0, pPara->color);
		}
	}
	for (i = 0; i < g_wCountCharGrp3232; i ++) {
		g_apDibChar3232[i]->Blt (0, 0, 0, 0, g_apDibChar3232Back[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibChar3232[i]->ChgColor (0, 0, 0, 0, pPara->color);
		}
	}
	for (i = 0; i < g_wCountCharGrp4848; i ++) {
		g_apDibChar4848[i]->Blt (0, 0, 0, 0, g_apDibChar4848Back[i], 0, 0);
		if (g_pMapInfo->clChg) {
			g_apDibChar4848[i]->ChgColor (0, 0, 0, 0, pPara->color);
		}
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcSTTMPLATE											 */
/* 内容：受信データ処理(ステータステンプレート情報)							 */
/* 日付：2003/10/25															 */
/* ========================================================================= */
void RecvDataProcSTTMPLATE(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;
	int i;

	switch (pPara->byData) {
	case CMDSTTMPLATETYPE_ADD:	/* 追加 */
		{
			PSTATUSTEMPLATEINFO pInfo = new STATUSTEMPLATEINFO;
			ZeroMemory (pInfo, sizeof (STATUSTEMPLATEINFO));
			SboPackGetSTATUSTEMPLATEINFO (pInfo, (PBYTE)(pPara + 1), NULL);
			g_aStTmpInfo.Add (pInfo);
		}
		break;

	case CMDSTTMPLATETYPE_CHG:	/* 変更 */
		{
			PSTATUSTEMPLATEINFO pInfo = g_aStTmpInfo[pPara->dwTblID];
			SboPackGetSTATUSTEMPLATEINFO (pInfo, (PBYTE)(pPara + 1), NULL);
		}
		break;

	case CMDSTTMPLATETYPE_ALL:	/* 全て更新 */
		{
			for (i = 0; i < g_aStTmpInfo.GetSize (); i ++) {
				SAFE_DELETE (g_aStTmpInfo[i]);
			}
			g_aStTmpInfo.RemoveAll ();

			PBYTE pTmp = (PBYTE)(pPara + 1);
			for (i = 0; i < (int)pPara->dwTblID; i ++) {
				PSTATUSTEMPLATEINFO pInfo = new STATUSTEMPLATEINFO;
				ZeroMemory (pInfo, sizeof (STATUSTEMPLATEINFO));
				/* 名前は可変長で届くので構造体に戻す */
				pTmp = SboPackGetSTATUSTEMPLATEINFO (pInfo, pTmp, NULL);
				g_aStTmpInfo.Add (pInfo);
			}
		}
		break;
	}
	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINSTTMPLATE, 0, 0);
	}
}

/* ========================================================================= */
/* 関数名：ShopIsWindowOpen													 */
/* 内容：お店の画面（買う・売る）の窓が出ているか							 */
/* ========================================================================= */
static BOOL ShopIsWindowOpen(void)
{
	int i;

	for (i = 0; i < g_WndInfo.GetSize (); i ++) {
		PWNDINFO pWndInfo = g_WndInfo[i];
		if ((pWndInfo->nType == WNDTYPE_SHOP) || (pWndInfo->nType == WNDTYPE_SHOPSELL)) {
			return TRUE;
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：ShopRedrawItemInfo												 */
/* 内容：お店を開いている間、アイテム情報を描き直す（手持ち・預かり所の数が変わった時） */
/* ========================================================================= */
static void ShopRedrawItemInfo(void)
{
	int i;

	for (i = 0; i < g_WndInfo.GetSize (); i ++) {
		PWNDINFO pWndInfo = g_WndInfo[i];
		if (pWndInfo->nType == WNDTYPE_ITEMINFO) {
			pWndInfo->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcLEAVEITEMGET											 */
/* 内容：受信データ処理(預けてるアイテム一覧)								 */
/* 日付：2003/11/07															 */
/* ========================================================================= */
void RecvDataProcLEAVEITEMGET(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_LEAVEITEMGET pPara = (PCMDPARA_LEAVEITEMGET)pData;
	
	SAFE_DELETE (g_pLeaveInfo);
	g_pLeaveInfo = new LEAVEINFO;
	ZeroMemory (g_pLeaveInfo, sizeof (LEAVEINFO));
	g_pLeaveInfo->byCount = pPara->byCount;
	CopyMemory (g_pLeaveInfo->waItem, pPara->waItem, sizeof (g_pLeaveInfo->waItem));
	CopyMemory (g_pLeaveInfo->byItemCount, pPara->byItemCount, sizeof (g_pLeaveInfo->byItemCount));

	/* お店の画面を開いている間は、アイテム情報の「預かり所○個」に使う */
	/* （g_nProcShopID は閉じ方によって残ることがあるので、お店の窓が本当に出ているかも見る。 */
	/*   残っていると預かり所の画面が開かなくなるため） */
	if ((g_nProcShopID >= 0) && (g_nProcMakerID < 0) && ShopIsWindowOpen ()) {
		g_bProcShopLeaveOK = TRUE;
		ShopRedrawItemInfo ();
		return;
	}

	/* 作り手の画面を開いている間は、預かり所の画面ではなく材料の数え直しに使う */
	if (g_nProcMakerID >= 0) {
		g_bProcMakerLeaveOK = TRUE;
		g_bDraw = TRUE;
		return;
	}

	/* 並べ替え中に一覧が返ってきた：開いている窓をそのまま描き直す（カーソル・スクロール位置を保つ） */
	if (g_nProcShopState == LEAVESTATE_ITEMSORTSWAP) {
		int i;
		for (i = 0; i < g_WndInfo.GetSize (); i ++) {
			PWNDINFO pWndList = g_WndInfo[i];
			if (pWndList->nType != WNDTYPE_LEAVE) {
				continue;
			}
			pWndList->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
			g_bEnableMove = TRUE;
			UpdateWindowITEMINFOList (pWndList);
			return;
		}
	}

	/* 手放すよう頼んだ結果：その品の預かり数がいくつ減ったかで、セリフを決める */
	if ((g_nProcShopState == LEAVESTATE_ITEMSELECTDISPOSE) && g_wLeaveDisposeItem) {
		int i, nAfter = 0, nDone;
		for (i = 0; (i < g_pLeaveInfo->byCount) && (i < MAX_LEAVEITEM); i ++) {
			if (g_pLeaveInfo->waItem[i] == g_wLeaveDisposeItem) {
				nAfter += g_pLeaveInfo->byItemCount[i];
			}
		}
		nDone = g_nLeaveDisposeBefore - nAfter;
		LPCSTR pszName = ItemIDValid (g_wLeaveDisposeItem) ? ItemNameOf (g_wLeaveDisposeItem) : "";
		if (nDone <= 0) {
			if (g_byLeaveDisposeMode == LEAVEDISPOSE_SELL) {
				wsprintf (g_szLeaveResult, "＊｢申し訳ありませんが、%sは@1　 お引き取りできないお品です。", pszName);
			} else {
				wsprintf (g_szLeaveResult, "＊｢申し訳ありませんが、%sは@1　 手放せないお品です。", pszName);
			}
		} else if (g_byLeaveDisposeMode == LEAVEDISPOSE_SELL) {
			DWORD dwSell = 1;
			if (ItemIDValid (g_wLeaveDisposeItem)) {
				dwSell = max (ItemGoldOf (g_wLeaveDisposeItem) / 4, (DWORD)1);
			}
			wsprintf (g_szLeaveResult, "＊｢%sを%d個、%uゴールドで@1　 買い取りました。", pszName, nDone, dwSell * nDone);
		} else {
			wsprintf (g_szLeaveResult, "＊｢%sを%d個、処分しておきました。", pszName, nDone);
		}
		g_wLeaveDisposeItem = 0;
	}

	if ((g_nProcShopState == LEAVESTATE_ITEMSELECTGET) || (g_nProcShopState == LEAVESTATE_ITEMSORTSWAP) || (g_nProcShopState == LEAVESTATE_ITEMSELECTDISPOSE)) {

		PWNDINFO pWndTmp;
		if ((g_pLeaveInfo->byCount == 0) && (g_nProcShopState == LEAVESTATE_ITEMSELECTDISPOSE) && g_szLeaveResult[0]) {
			pWndTmp = MakeWindowLEAVE (11);
			g_WndInfo.Add (pWndTmp);
		} else if (g_pLeaveInfo->byCount == 0) {
			g_szLeaveResult[0] = 0;
			pWndTmp = MakeWindowLEAVE (4);
			g_WndInfo.Add (pWndTmp);
		} else {
			pWndTmp = MakeWindowLEAVE_ITEMGET ();
			g_WndInfo.Add (pWndTmp);
			/* 一覧の横にカーソルのアイテムの詳細を出す */
			MakeWindowITEMINFOList (pWndTmp);
		}
		g_dwActiveMsgID = pWndTmp->dwID;
		g_bEnableMove = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcLEAVEITEM											 */
/* 内容：受信データ処理(預けた結果)											 */
/*       いっぱい・依頼の品の時は預かり所の人が断る							 */
/* ========================================================================= */
void RecvDataProcLEAVEITEM(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pRecv = (PCMDPARA_DATA1)pData;
	PWNDINFO pWndTmp;
	BYTE bySelect = 1;

	if (g_nProcShopState != LEAVESTATE_ITEMPUTWAIT) {
		return;
	}
	if (pRecv->byData == LEAVEITEMRES_FULL) {
		bySelect = 3;
	} else if (pRecv->byData == LEAVEITEMRES_QUEST) {
		bySelect = 13;
	}
	pWndTmp = MakeWindowLEAVE (bySelect);
	g_WndInfo.Add (pWndTmp);
	g_dwActiveMsgID = pWndTmp->dwID;
	g_bEnableMove = TRUE;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcCOUNTSUBGAME											 */
/* 内容：受信データ処理(サブゲーム数通知)									 */
/* 日付：2003/11/08															 */
/* ========================================================================= */
void RecvDataProcCOUNTSUBGAME(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_DATA2 pRecv = (PCMDPARA_DATA2)pData;

	g_nSubGameCount = pRecv->nData;

	if (g_hWndAdmin && (g_nAdminWindowType == IDM_ETC_SUBGAME)) {
		PostMessage (g_hWndAdmin, WM_ADMINSUBGAMEINFO, 0, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcSUBGAMEINFO											 */
/* 内容：受信データ処理(サブゲーム情報更新)									 */
/* 日付：2003/11/09															 */
/* ========================================================================= */
void RecvDataProcSUBGAMEINFO(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pRecv = (PCMDPARA_DATA1)pData;

	/* 選択中のサブゲーム画面だけに反映する（マップ更新でも届く） */
	if ((g_nAdminWindowType != IDM_ETC_SUBGAME) || (g_pSubGameInfo == NULL) ||
			((int)pRecv->dwTblID != g_nSelectSubGameID)) {
		return;
	}

	SAFE_DELETE_ARRAY (g_pSubGameInfo->pInfo);

	int nSize = GetSubGameDataSize (pRecv->byData);

	g_pSubGameInfo->byType = pRecv->byData;
	if (nSize) {
		g_pSubGameInfo->pInfo = new BYTE[nSize];
		ZeroMemory (g_pSubGameInfo->pInfo, nSize);

		switch (g_pSubGameInfo->byType) {
		case SUBGAMEID_BOMB:		/* 爆弾ゲーム */
			{
				PSUBGAME_BOMBINFOSAVE pBombInfo = (PSUBGAME_BOMBINFOSAVE)g_pSubGameInfo->pInfo;
				PSUBGAME_BOMBINFOSAVE pBomb = (PSUBGAME_BOMBINFOSAVE)(pRecv + 1);
				pBombInfo->dwMapID = pBomb->dwMapID;
				pBombInfo->dwX = pBomb->dwX;
				pBombInfo->dwY = pBomb->dwY;
				pBombInfo->dwStartX = pBomb->dwStartX;
				pBombInfo->dwStartY = pBomb->dwStartY;
				pBombInfo->byX1 = pBomb->byX1;
				pBombInfo->byY1 = pBomb->byY1;
				pBombInfo->byX2 = pBomb->byX2;
				pBombInfo->byY2 = pBomb->byY2;
			}
			break;

		case SUBGAMEID_MAZE:		/* 迷路 */
			{
				PSUBGAME_MAZEINFOSAVE pMazeInfo = (PSUBGAME_MAZEINFOSAVE)g_pSubGameInfo->pInfo;
				PSUBGAME_MAZEINFOSAVE pMaze = (PSUBGAME_MAZEINFOSAVE)(pRecv + 1);
				pMazeInfo->dwMapID = pMaze->dwMapID;
				pMazeInfo->byX1 = pMaze->byX1;
				pMazeInfo->byY1 = pMaze->byY1;
				pMazeInfo->byX2 = pMaze->byX2;
				pMazeInfo->byY2 = pMaze->byY2;
				pMazeInfo->byCharX = pMaze->byCharX;
				pMazeInfo->byCharY = pMaze->byCharY;
				pMazeInfo->byStartX = pMaze->byStartX;
				pMazeInfo->byStartY = pMaze->byStartY;
				pMazeInfo->byGoalToX = pMaze->byGoalToX;
				pMazeInfo->byGoalToY = pMaze->byGoalToY;
				pMazeInfo->wChipIDStart = pMaze->wChipIDStart;
				pMazeInfo->wChipIDGoal = pMaze->wChipIDGoal;
				pMazeInfo->wChipIDRoad = pMaze->wChipIDRoad;
				pMazeInfo->wChipIDBlock = pMaze->wChipIDBlock;
			}		
			break;

		case SUBGAMEID_DUNGEON:		/* ダンジョン */
			{
				PSUBGAME_DUNGEONINFOSAVE pDungeonInfo = (PSUBGAME_DUNGEONINFOSAVE)g_pSubGameInfo->pInfo;
				PSUBGAME_DUNGEONINFOSAVE pDungeon = (PSUBGAME_DUNGEONINFOSAVE)(pRecv + 1);
				pDungeonInfo->dwMapID = pDungeon->dwMapID;
				pDungeonInfo->byX1 = pDungeon->byX1;
				pDungeonInfo->byY1 = pDungeon->byY1;
				pDungeonInfo->byX2 = pDungeon->byX2;
				pDungeonInfo->byY2 = pDungeon->byY2;
				pDungeonInfo->byCharX = pDungeon->byCharX;
				pDungeonInfo->byCharY = pDungeon->byCharY;
				pDungeonInfo->byStartX = pDungeon->byStartX;
				pDungeonInfo->byStartY = pDungeon->byStartY;
				pDungeonInfo->byGoalX = pDungeon->byGoalX;
				pDungeonInfo->byGoalY = pDungeon->byGoalY;
				pDungeonInfo->wChipIDStart = pDungeon->wChipIDStart;
				pDungeonInfo->wChipIDGoal = pDungeon->wChipIDGoal;
				pDungeonInfo->wChipIDRoad = pDungeon->wChipIDRoad;
				pDungeonInfo->wChipIDBlock = pDungeon->wChipIDBlock;
				pDungeonInfo->dwThemeID = pDungeon->dwThemeID;
				pDungeonInfo->byTmplCount = pDungeon->byTmplCount;
				CopyMemory (pDungeonInfo->wTmplID, pDungeon->wTmplID, sizeof (pDungeonInfo->wTmplID));
				CopyMemory (pDungeonInfo->szTmplName, pDungeon->szTmplName, sizeof (pDungeonInfo->szTmplName));
				pDungeonInfo->byRebuildMode = pDungeon->byRebuildMode;
				pDungeonInfo->byClearMode = pDungeon->byClearMode;
				pDungeonInfo->wDefBaseHP = pDungeon->wDefBaseHP;
				pDungeonInfo->wDefBaseStTmp = pDungeon->wDefBaseStTmp;
				pDungeonInfo->byDefWaveCount = pDungeon->byDefWaveCount;
				pDungeonInfo->byDefPrepSec = pDungeon->byDefPrepSec;
				pDungeonInfo->wDefWaveMaxSec = pDungeon->wDefWaveMaxSec;
				pDungeonInfo->byDefSpringRange = pDungeon->byDefSpringRange;
				pDungeonInfo->byDefSpringX = pDungeon->byDefSpringX;
				pDungeonInfo->byDefSpringY = pDungeon->byDefSpringY;
				pDungeonInfo->byFixStartX = pDungeon->byFixStartX;
				pDungeonInfo->byFixStartY = pDungeon->byFixStartY;
				pDungeonInfo->byDefSpringPct = pDungeon->byDefSpringPct;
				pDungeonInfo->byDefArena = pDungeon->byDefArena;
				pDungeonInfo->byViewX1 = pDungeon->byViewX1;
				pDungeonInfo->byViewY1 = pDungeon->byViewY1;
				pDungeonInfo->byViewX2 = pDungeon->byViewX2;
				pDungeonInfo->byViewY2 = pDungeon->byViewY2;
				if (dwDataSize >= sizeof (CMDPARA_DATA1) + sizeof (SUBGAME_DUNGEONINFOSAVE)) {
					CopyMemory (pDungeonInfo->szMessages, pDungeon->szMessages, sizeof (pDungeonInfo->szMessages));
				}
				pDungeonInfo->szMessages[MAX_DGTEXT - 1] = 0;
			}		
			break;

		case SUBGAMEID_WAR:			/* 戦場ゲーム */
			{
				PSUBGAME_WARINFOSAVE pInfo = (PSUBGAME_WARINFOSAVE)g_pSubGameInfo->pInfo;
				PSUBGAME_WARINFOSAVE pInfoRecv = (PSUBGAME_WARINFOSAVE)(pRecv + 1);

				CopyMemory (pInfo, pInfoRecv, sizeof (SUBGAME_WARINFOSAVE));
			}
			break;

		case SUBGAMEID_PINBALL:		/* ピンボール */
			CopyMemory (g_pSubGameInfo->pInfo, pRecv + 1, sizeof (SUBGAME_PINBALLINFOSAVE));
			break;
		case SUBGAMEID_JANJAN:		/* SBOじゃん */
			CopyMemory (g_pSubGameInfo->pInfo, pRecv + 1, sizeof (SUBGAME_JANJANINFOSAVE));
			break;

		case SUBGAMEID_MAZETABLE:	/* 迷路対戦の台 */
			{
				PSUBGAME_MAZETABLEINFOSAVE pInfo = (PSUBGAME_MAZETABLEINFOSAVE)g_pSubGameInfo->pInfo;

				CopyMemory (pInfo, pRecv + 1, sizeof (SUBGAME_MAZETABLEINFOSAVE));
			}
			break;

		case SUBGAMEID_SUGOROKU:	/* すごろく */
			{
				PSUBGAME_SUGOROKUINFOSAVE pInfo = (PSUBGAME_SUGOROKUINFOSAVE)g_pSubGameInfo->pInfo;
				PSUBGAME_SUGOROKUINFOSAVE pInfoRecv = (PSUBGAME_SUGOROKUINFOSAVE)(pRecv + 1);
				SUGOROKUEVENTINFO EventInfo;
				SUGOROKUPARTSINFO PartsInfo;
				PBYTE pTmp;
				DWORD i, dwCountTmp;

				pInfo->dwMapID = pInfoRecv->dwMapID;
				pInfo->byRule = pInfoRecv->byRule;
				pInfo->byX = pInfoRecv->byX;
				pInfo->byY = pInfoRecv->byY;
				pInfo->byMaxCount = pInfoRecv->byMaxCount;
				pInfo->byLandLaps = pInfoRecv->byLandLaps;
				pInfo->wLandScriptID = pInfoRecv->wLandScriptID;

				pTmp = (PBYTE)(pInfoRecv + 1);

				pInfo->aEventInfo.RemoveAll ();
				CopyMemory (&dwCountTmp, pTmp, sizeof (dwCountTmp));
				pTmp += sizeof (dwCountTmp);

				for (i = 0; i < dwCountTmp; i ++) {
					CopyMemory (&EventInfo, pTmp, sizeof (SUGOROKUEVENTINFO));
					pInfo->aEventInfo.Add (EventInfo);
					pTmp += sizeof (SUGOROKUEVENTINFO);
				}

				pInfo->aPartsInfo.RemoveAll ();
				CopyMemory (&dwCountTmp, pTmp, sizeof (dwCountTmp));
				pTmp += sizeof (dwCountTmp);

				for (i = 0; i < dwCountTmp; i ++) {
					CopyMemory (&PartsInfo, pTmp, sizeof (SUGOROKUPARTSINFO));
					pInfo->aPartsInfo.Add (PartsInfo);
					pTmp += sizeof (SUGOROKUPARTSINFO);
				}
			}
			break;
		}
	}
	if (g_hWndAdmin && (g_nAdminWindowType == IDM_ETC_SUBGAME)) {
		PostMessage (g_hWndAdmin, WM_ADMINSUBGAMEINFO, 0, 0);
	}
}


/* ========================================================================= */
/* 関数名：	RecvDataProcSUBGAMEINFOALL										 */
/* 内容：	受信データ処理(全サブゲーム情報更新)							 */
/* 日付：	2006/04/19														 */
/* ========================================================================= */

void RecvDataProcSUBGAMEINFOALL(BYTE *pData, DWORD dwDataSize)
{
	int i, nCount;
	BYTE byType;
	PBYTE pDataTmp;
	DWORD dwTmp;
	PCMDPARA_DATA1 pRecv = (PCMDPARA_DATA1)pData;
	PCInfoSubGameBase pInfo;

	/* 全てのサブゲーム情報を削除 */
	g_ProcSubGame.DeleteAll ();

	pDataTmp	= (PBYTE)(pRecv + 1);
	nCount		= pRecv->byData;

	for (i = 0; i < nCount; i ++) {
		CopyMemory (&byType, pDataTmp, sizeof (byType));
		pDataTmp += sizeof (byType);

		pInfo	= g_ProcSubGame.GetNew (byType);
		dwTmp	= pInfo->SetSendData (pDataTmp);
		pDataTmp += dwTmp;

		g_ProcSubGame.Add (pInfo);
	}
}


/* ========================================================================= */
/* 関数名：RecvDataProcSUBSTATUS											 */
/* 内容：受信データ処理(サブステータス情報)									 */
/* 日付：2003/11/09															 */
/* ========================================================================= */
void RecvDataProcSUBSTATUS(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pRecv = (PCMDPARA_DATA1)pData;
	int nNo = GetCharNo (pRecv->pID);
	if (nNo < 0) {
		return;
	}
	PCHARINFO pChar = g_aCharInfo[nNo];
	CopyMemory (pChar->abySubStatus, pRecv + 1, sizeof (pChar->abySubStatus));
}

/* ========================================================================= */
/* 関数名：RecvDataProcTRADE												 */
/* 内容：受信データ処理(取り引きコマンド)									 */
/* 日付：2003/11/16															 */
/* ========================================================================= */
void RecvDataProcTRADE(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pRecv = (PCMDPARA_DATA1)pData;
	int nNo = GetCharNo (pRecv->pID);
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	/* 傭兵など、番号でしか分からない相手 */
	if (nNo < 0) {
		nNo = GetCharNo2 (pRecv->dwTblID);
	}

	switch (pRecv->byData) {
	case CMDTRADE_IN:	/* 取り引き開始 */
		{
			/* 相手のキャラを知らない？ */
			if (nNo < 0) {
				/* 取り引き終了 */
				SendCmdTRADE (pRecv->dwTblID, CMDTRADE_OUT);
				break;
			}
			/* ウィンドウ表示中？ */
			if (g_dwActiveMsgID) {
				/* 取り引き終了 */
				SendCmdTRADE (pRecv->dwTblID, CMDTRADE_OUT);
				break;
			}
			/* チャット窓表示中？ */
			if (g_hWndSpeech) {
				/* 取り引き終了 */
				SendCmdTRADE (pRecv->dwTblID, CMDTRADE_OUT);
				break;
			}
			/* 取り引き中？ */
			if (g_pTradeInfo) {
				/* 取り引き終了 */
				SendCmdTRADE (pRecv->dwTblID, CMDTRADE_OUT);
				break;
			}
			/* 戦闘モード？ */
			if (pChar->byTurnLV) {
				/* 取り引き終了 */
				SendCmdTRADE (pRecv->dwTblID, CMDTRADE_OUT);
				break;
			}
			PWNDINFO pWndNew = MakeWindowTRADE (pRecv->dwTblID);
			g_WndInfo.Add (pWndNew);
			g_dwActiveMsgID = pWndNew->dwID;
			g_bDraw = TRUE;
		}
		break;

	case CMDTRADE_OUT:	/* 取り引き終了 */
		{
			g_bEnableMove = TRUE;
			if (g_pTradeInfo == NULL) {
				break;
			}

			/* 取り引きウィンドウを閉じる */
			int nNo = GetWindowID (g_dwMsgIDTRADE);
			if (nNo >= 0) {
				EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
				g_dwMsgIDCommand = 0;
				g_bDraw = TRUE;
			}
		}
		break;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcTRADEINFO											 */
/* 内容：受信データ処理(取り引き情報)										 */
/* 日付：2003/11/16															 */
/* ========================================================================= */
void RecvDataProcTRADEINFO(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_TRADEINFO pRecv = (PCMDPARA_TRADEINFO)pData;
	if (g_pTradeInfo == NULL) {
		return;
	}

	g_pTradeInfo->dwGold2 = pRecv->dwGold;
	g_pTradeInfo->byMode2 = pRecv->byMode;
	g_pTradeInfo->bySum2 = pRecv->bySum;
	CopyMemory (g_pTradeInfo->waItem2, pRecv->waItem, sizeof (pRecv->waItem));
	g_bDraw = TRUE;

	/* 両方決定済み？ */
	if ((g_pTradeInfo->byMode1 == 1) &&
		(g_pTradeInfo->byMode2 == 1)) {
		SendCmdTRADEPROC ();
		int nNo = GetWindowID (g_dwMsgIDTRADE);
		if (nNo >= 0) {
			/* 終了 */
			EraseWindow (g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
		}
		g_bEnableMove = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcSYSMSG2												 */
/* 内容：受信データ処理(ID指定システムメッセージ)							 */
/* 日付：2003/11/24															 */
/* ========================================================================= */
void RecvDataProcSYSMSG2(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA6 pRecv = (PCMDPARA_DATA6)pData;
	char szTmp[1024];
	int nNo;
	PCHARINFO pChar, pChar2;
	PMAGICINFO pMagicInfo;

	switch (pRecv->pID) {
	case SYSMSG_ATACK1:
	case SYSMSG_ATACK2:
	case SYSMSG_BATTLEEND1:
	case SYSMSG_DEAD:
	case SYSMSG_NOPROC:
	case SYSMSG_HPMAX:
	case SYSMSG_RESURRECTION:
		nNo = GetCharNo (pRecv->dwData1);
		if (nNo < 0) {
			return;
		}
		pChar = g_aCharInfo[nNo];
		wsprintf (szTmp, aSysMsgTbl[pRecv->pID], pChar->szName);
		break;

	case SYSMSG_DAMAGE1:
	case SYSMSG_BATTLEEND3:
	case SYSMSG_TARGET1:
	case SYSMSG_HPADD:
	case SYSMSG_GETEXP:
		nNo = GetCharNo (pRecv->dwData1);
		if (nNo < 0) {
			return;
		}
		pChar = g_aCharInfo[nNo];
		wsprintf (szTmp, aSysMsgTbl[pRecv->pID], pChar->szName, pRecv->dwData2);
		break;

	case SYSMSG_BATTLEEND2:
		nNo = GetCharNo (pRecv->dwData1);
		if (nNo < 0) {
			return;
		}
		pChar = g_aCharInfo[nNo];
		nNo = GetCharNo (pRecv->dwData2);
		if (nNo < 0) {
			return;
		}
		pChar2 = g_aCharInfo[nNo];
		wsprintf (szTmp, aSysMsgTbl[pRecv->pID], pChar->szName, pChar2->szName);
		break;

	case SYSMSG_GETITEM1:
	case SYSMSG_GETITEM3:
		nNo = GetCharNo (pRecv->dwData1);
		if (nNo < 0) {
			return;
		}
		pChar = g_aCharInfo[nNo];
		if (pRecv->pID == SYSMSG_GETITEM1) {
			/* 敵の今の位置を覚えて、アイテムの絵が飛び出す演出を始める(敵はまだ消えていない) */
			AddDropEffect (pChar->dwMapID, (int)pChar->dwX * 32 - BowOffsetX (pChar),
					(int)pChar->dwY * 32 - BowOffsetY (pChar), pRecv->dwData2);
			wsprintf (szTmp, aSysMsgTbl[pRecv->pID], pChar->szName, ItemNameOf ((WORD)pRecv->dwData2));
		} else {
			/* もらった人が分かったので、その人の頭上へ移す */
			SetDropEffectOwner (pRecv->dwData2, pRecv->dwData1);
			strcpy (szTmp, "★");
			wsprintf (szTmp + strlen (szTmp), aSysMsgTbl[pRecv->pID], pChar->szName, ItemNameOf ((WORD)pRecv->dwData2));
		}
		AddSysMsg (szTmp, RGB (255, 215, 64));	/* ドロップは目立つように金色 */
		return;

	case SYSMSG_USESPECIALTY:
		nNo = GetCharNo (pRecv->dwData1);
		if (nNo < 0) {
			return;
		}
		pChar = g_aCharInfo[nNo];
		pMagicInfo = g_aMagicInfo[pRecv->dwData2];
		wsprintf (szTmp, aSysMsgTbl[pRecv->pID], pChar->szName, pMagicInfo->szName);
		break;

	default:
		wsprintf (szTmp, aSysMsgTbl[pRecv->pID]);
		break;
	}
	AddSysMsg (szTmp, RGB (255, 255, 255));
}

/* ========================================================================= */
/* 関数名：RecvDataProcLEAVEGOLDGET											 */
/* 内容：受信データ処理(預けてる金額)										 */
/* 日付：2003/12/13															 */
/* ========================================================================= */
void RecvDataProcLEAVEGOLDGET(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA3 pPara = (PCMDPARA_DATA3)pData;
	
	SAFE_DELETE (g_pLeaveInfo);
	g_pLeaveInfo = new LEAVEINFO;
	ZeroMemory (g_pLeaveInfo, sizeof (LEAVEINFO));
	g_pLeaveInfo->dwGold = pPara->dwData;

	if (g_nProcShopState == LEAVESTATE_GOLDGET) {
		PWNDINFO pWndTmp = NULL;
		if (g_pLeaveInfo->dwGold == 0) {
			pWndTmp = MakeWindowLEAVE (6);
		} else {
			pWndTmp = MakeWindowGOLD ();
			g_WndInfo.Add (pWndTmp);
			pWndTmp = MakeWindowLEAVE_GOLD (1);
		}
		if (pWndTmp) {
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
			g_bEnableMove = TRUE;
		}
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcLEAVEINFO											 */
/* 内容：受信データ処理(預かり所情報)										 */
/* 日付：2004/02/07															 */
/* ========================================================================= */
void RecvDataProcLEAVEINFO(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_LEAVEINFO pPara = (PCMDPARA_LEAVEINFO)pData;

	SAFE_DELETE (g_pLeaveInfo);
	g_pLeaveInfo = new LEAVEINFO;
	ZeroMemory (g_pLeaveInfo, sizeof (LEAVEINFO));
	g_pLeaveInfo->byCount = pPara->byCount;
	g_pLeaveInfo->dwGold = pPara->dwGold;
	CopyMemory (g_pLeaveInfo->waItem, pPara->waItem, sizeof (g_pLeaveInfo->waItem));
	CopyMemory (g_pLeaveInfo->byItemCount, pPara->byItemCount, sizeof (g_pLeaveInfo->byItemCount));
	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINLEAVEINFO, 0, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcACCSEARCH											 */
/* 内容：受信データ処理(アカウント検索)										 */
/* 日付：2004/02/08															 */
/* ========================================================================= */
void RecvDataProcACCSEARCH(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINACCSEARCH, (WPARAM)pPara->dwTblID, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcADMINWINDOW											 */
/* 内容：受信データ処理(管理者ウィンドウ表示)								 */
/* 日付：2004/05/30															 */
/* ========================================================================= */
void RecvDataProcADMINWINDOW(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_DATA1 pPara = (PCMDPARA_DATA1)pData;

	if (pPara->byData == 1) {
		if (g_aCharInfo[g_nMyCharID]->byAdminLV == ADMINLV_ADMINISTRATOR) {
			MakeAdminWindow ();
			/* MFC 版の「管理者ウィンドウ」(CAdminWindow) は実装途中のため出さない。
			 * 使うのは従来の「管理者用ウィンドウ」だけ */
		}
	} else {
		SAFE_DESTROYWND (g_hWndAdmin);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcPARTY												 */
/* 内容：受信データ処理(仲間コマンド)										 */
/* 日付：2004/06/20															 */
/* ========================================================================= */
void RecvDataProcPARTY(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_PARTYCMD pPara = (PCMDPARA_PARTYCMD)pData;
	PCHARINFO pCharFrom = NULL;
	int i, nNo, nCount;

	nNo = GetCharNo2 (pPara->dwTblIDFrom);
	if (nNo >= 0) {
		pCharFrom = g_aCharInfo[nNo];
	}

	/* 各コマンド処理 */
	switch (pPara->byCmdSub) {
	case CMDPARTY_JOIN:			/* 誘う */
		{
			if (pCharFrom == NULL) {
				SendCMDPARTY (CMDPARTY_JOINNO, pPara->dwTblIDFrom, 0);
			}
			/* ウィンドウ表示中？ */
			if (g_WndInfo.GetSize ()) {
				SendCMDPARTY (CMDPARTY_JOINCANCEL, pPara->dwTblIDFrom, 0);
				break;
			}

			char szTmp[128];
			PWNDINFO pWndTmp = NULL, pWndTmp2 = NULL;
			/* 確認ウィンドウ作成 */
			pWndTmp = MakeWindowCONF (16 * 20, 16 * 10, IDCONFIRMTYPE_PARTYJOIN);
			pWndTmp->nData1 = 1;
			pWndTmp->nData2 = (int)pPara->dwTblIDFrom;
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;

			wsprintf (szTmp, "%sのパーティに参加しますか？@2", pCharFrom->szName);
			pWndTmp2 = MakeWindowMSG (szTmp, FALSE);
			pWndTmp2->pParent = pWndTmp;
			pWndTmp->pChild = pWndTmp2;
			g_WndInfo.Add (pWndTmp2);
		}
		break;

	case CMDPARTY_JOINOK:		/* 参加する */
		if (g_aPartyInfo.GetSize () == 0) {
			g_aPartyInfo.Add (g_aCharInfo[g_nMyCharID]->dwTblID);
		}
		nCount = g_aPartyInfo.GetSize ();
		for (i = 0; i < nCount; i ++) {
			/* すでに参加している？ */
			if (g_aPartyInfo[i] == pPara->dwTblIDFrom) {
				break;
			}
		}
		if (i >= nCount) {
			g_aPartyInfo.Add (pPara->dwTblIDFrom);
		}
		break;

	case CMDPARTY_JOINNO:		/* 参加しない */
		break;

	case CMDPARTY_BREAKUP:		/* 解散 */
		g_aPartyInfo.RemoveAll ();
		break;

	case CMDPARTY_BREAK:		/* 抜ける */
		nCount = g_aPartyInfo.GetSize ();
		for (i = 0; i < nCount; i ++) {
			/* 参加している？ */
			if (g_aPartyInfo[i] == pPara->dwTblIDFrom) {
				g_aPartyInfo.RemoveAt (i);
				if (g_aPartyInfo.GetSize () == 1) {
					g_aPartyInfo.RemoveAll ();
				}
				break;
			}
		}
		break;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcCHARSTATUSHPMANA										 */
/* 内容：受信データ処理(キャラステータス(HPとMANA)通知)						 */
/* 日付：2004/06/20															 */
/* ========================================================================= */
void RecvDataProcCHARSTATUSHPMANA(BYTE *pData, DWORD dwDataSize)
{
	PCHARINFO pChar;
	PCMDPARA_CHARSTATUSHPMANA pPara = (PCMDPARA_CHARSTATUSHPMANA)pData;
	int nNo = GetCharNo (pPara->pID);

	if (nNo < 0) {
		return;
	}

	pChar = g_aCharInfo[nNo];
	pChar->byCharState	= pPara->byCharState;
	pChar->wHP			= pPara->wHP;
	pChar->wMaxHP		= pPara->wMaxHP;
	pChar->wMana		= pPara->wMana;
	pChar->wMaxMana		= pPara->wMaxMana;

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINCHARSTATUS, nNo, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcJOBINFO												 */
/* 内容：受信データ処理(職業情報)											 */
/* 日付：2004/07/11															 */
/* ========================================================================= */
void RecvDataProcJOBINFO(BYTE *pData, DWORD dwDataSize)
{
	DWORD dwSize;
	PCMDPARA_JOBINFO pPara = (PCMDPARA_JOBINFO)pData;
	PJOBINFO pInfo, pInfoTmp;

	pInfo = g_JobInfo.GetPtr ((int)pPara->byID);
	/* 知らない情報？ */
	if (pInfo == NULL) {
		/* 情報を追加 */
		pInfo = g_JobInfo.GetNew ();
		g_JobInfo.Add (pInfo);
	}

	dwSize	 = 0;
	pInfoTmp = g_JobInfo.SetSendData ((PBYTE)(pPara + 1), dwSize);
	g_JobInfo.Copy (pInfo, pInfoTmp);
	g_JobInfo.Delete (pInfoTmp);

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINJOBINFO, (WPARAM)pPara->byID, 0);
	}
	if (g_pAdminWindow) {
		g_pAdminWindow->PostMessage (WM_ADMINJOBINFO, (WPARAM)pPara->byID, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAGICINFO											 */
/* 内容：受信データ処理(魔法情報)											 */
/* 日付：2004/07/12															 */
/* ========================================================================= */
void RecvDataProcMAGICINFO(BYTE *pData, DWORD dwDataSize)
{
	CMDPARA_MAGICINFO Para;
	PCMDPARA_MAGICINFO pPara = &Para;
	PMAGICINFO pInfo;
	int nCount;

	/* 名前と説明文は可変長で届くので構造体に戻す */
	if (SboPackGetMAGICINFO (&Para, pData, pData + dwDataSize) == NULL) {
		return;
	}

	nCount = g_aMagicInfo.GetSize ();
	/* 知っている情報よりも大きいID？ */
	if (pPara->byID >= nCount) {
		/* 情報を追加 */
		pInfo = new MAGICINFO;
		ZeroMemory (pInfo, sizeof (MAGICINFO));
		g_aMagicInfo.Add (pInfo);

	} else {
		pInfo = g_aMagicInfo[pPara->byID];
	}

	SboTextCopy (pInfo->szName, sizeof (pInfo->szName), pPara->szName);
	pInfo->byType = pPara->byType;
	pInfo->byTypeInfoID = pPara->byTypeInfoID;
	pInfo->byUserInfo = pPara->byUserInfo;
	pInfo->byTarget = pPara->byTarget;
	pInfo->byTargetType = pPara->byTargetType;
	pInfo->byTargetArea = pPara->byTargetArea;
	pInfo->byTargetCount = pPara->byTargetCount;
	pInfo->byTargetEfectID = pPara->byTargetEfectID;
	pInfo->byUserEfectID = pPara->byUserEfectID;
	pInfo->byTime = pPara->byTime;
	pInfo->byCancelCastOnMove = pPara->byCancelCastOnMove;
	pInfo->byAttr = pPara->byAttr;
	pInfo->wData1 = pPara->wData1;
	pInfo->wData2 = pPara->wData2;
	pInfo->wData3 = pPara->wData3;
	pInfo->wData4 = pPara->wData4;
	pInfo->wMana = pPara->wMana;
	/* 説明文（空なら数値から自動の説明を出す） */
	SboTextCopy (pInfo->szExplain, sizeof (pInfo->szExplain), pPara->szExplain);

	RenewUseMagicInfo ();

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINMAGICINFO, (WPARAM)pPara->byID, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAGICUSERINFO										 */
/* 内容：受信データ処理(魔法利用者情報)										 */
/* 日付：2004/07/15															 */
/* ========================================================================= */
void RecvDataProcMAGICUSERINFO(BYTE *pData, DWORD dwDataSize)
{
	CMDPARA_MAGICUSERINFO Para;
	PCMDPARA_MAGICUSERINFO pPara = &Para;
	PMAGICUSERINFO pInfo;
	int nCount;
	PBYTE pDataNext;

	/* 名前は可変長で届くので構造体に戻す（後ろに職業 ID の表が続く） */
	pDataNext = SboPackGetMAGICUSERINFO (&Para, pData, NULL);
	if (pDataNext == NULL) {
		return;
	}

	nCount = g_aMagicUserInfo.GetSize ();
	/* 知っている情報よりも大きいID？ */
	if (pPara->byID >= nCount) {
		/* 情報を追加 */
		pInfo = new MAGICUSERINFO;
		ZeroMemory (pInfo, sizeof (MAGICUSERINFO));

		g_aMagicUserInfo.Add (pInfo);

	} else {
		pInfo = g_aMagicUserInfo[pPara->byID];
	}

	SboTextCopy (pInfo->szName, sizeof (pInfo->szName), pPara->szName);

	SAFE_DELETE_ARRAY (pInfo->paJobIDTbl);
	if (pPara->byCount) {
		pInfo->byCount = pPara->byCount;
		pInfo->paJobIDTbl = new BYTE[pPara->byCount];
		ZeroMemory (pInfo->paJobIDTbl, pPara->byCount);
		CopyMemory (pInfo->paJobIDTbl, pDataNext, pPara->byCount);
	}

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINMAGICUSERINFO, (WPARAM)pPara->byID, 0);
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcEQUUSERINFO											 */
/* 内容：受信データ処理(装備職業情報)										 */
/* 日付：2004/07/15															 */
/* ========================================================================= */
void RecvDataProcEQUUSERINFO(BYTE *pData, DWORD dwDataSize)
{
	CMDPARA_EQUUSERINFO Para;
	PCMDPARA_EQUUSERINFO pPara = &Para;
	PEQUUSERINFO pInfo;
	int nCount;
	PBYTE pDataNext;

	/* 名前は可変長で届くので構造体に戻す（後ろに職業 ID の表が続く） */
	pDataNext = SboPackGetEQUUSERINFO (&Para, pData, NULL);
	if (pDataNext == NULL) {
		return;
	}

	nCount = g_aEquUserInfo.GetSize ();
	/* 知っている情報よりも大きいID？ */
	if (pPara->byID >= nCount) {
		/* 情報を追加 */
		pInfo = new EQUUSERINFO;
		ZeroMemory (pInfo, sizeof (EQUUSERINFO));

		g_aEquUserInfo.Add (pInfo);

	} else {
		pInfo = g_aEquUserInfo[pPara->byID];
	}

	SboTextCopy (pInfo->szName, sizeof (pInfo->szName), pPara->szName);

	SAFE_DELETE_ARRAY (pInfo->paJobIDTbl);
	if (pPara->byCount) {
		pInfo->byCount = pPara->byCount;
		pInfo->paJobIDTbl = new BYTE[pPara->byCount];
		ZeroMemory (pInfo->paJobIDTbl, pPara->byCount);
		CopyMemory (pInfo->paJobIDTbl, pDataNext, pPara->byCount);
	}

	if (g_hWndAdmin) {
		PostMessage (g_hWndAdmin, WM_ADMINEQUUSERINFO, (WPARAM)pPara->byID, 0);
	}
}


/* ========================================================================= */
/* 関数名：RecvDataProcSUBGAME												 */
/* 内容：受信データ処理(サブゲーム用コマンド)								 */
/* 日付：2003/12/20															 */
/* ========================================================================= */
void RecvDataProcSUBGAME(BYTE *pData, DWORD dwDataSize)
{
	switch (pData[1]) {
	case SUBGAMEID_BOMB:	/* 爆弾ゲーム */
		if (RecvDataProcSubGameTblBomb[pData[2]]) {
			RecvDataProcSubGameTblBomb[pData[2]](pData, dwDataSize);
		}
		break;

	case SUBGAMEID_MAZE:	/* 迷路 */
		if (RecvDataProcSubGameTblMaze[pData[2]]) {
			RecvDataProcSubGameTblMaze[pData[2]](pData, dwDataSize);
		}
		break;

	case SUBGAMEID_WAR:		/* 戦場ゲーム */
		if (RecvDataProcSubGameTblWar[pData[2]]) {
			RecvDataProcSubGameTblWar[pData[2]](pData, dwDataSize);
		}
		break;

	case SUBGAMEID_SUGOROKU:	/* すごろく */
		if (RecvDataProcSubGameTblSugoroku[pData[2]]) {
			RecvDataProcSubGameTblSugoroku[pData[2]](pData, dwDataSize);
		}
		break;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcDGDEFSTATUS / GetDefenseStatus						 */
/* 内容：受信データ処理(番外編の拠点防衛：拠点HP・波の状態)					 */
/*		 サーバーは変わった時と数秒ごとに送る。途中で切れた・つなぎ直した時も	 */
/*		 古い帯が残らないよう、一定時間届かなければ消す						 */
/* ========================================================================= */
#define DGDEFSTATUS_EXPIRE	(15000)								/* この時間(ms)届かなければ帯を消す */
static CMDPARA_DGDEFSTATUS	s_DefStatus;						/* 最後に届いた状態（byState が DGDEFSTATUS_NONE なら帯なし） */
static DWORD				s_dwDefStatusTime;					/* 最後に届いた時刻 */

void RecvDataProcDGDEFSTATUS(PBYTE pData, DWORD dwDataSize)
{
	if (dwDataSize < sizeof (CMDPARA_DGDEFSTATUS)) {
		return;
	}
	memcpy (&s_DefStatus, pData, sizeof (CMDPARA_DGDEFSTATUS));
	s_dwDefStatusTime = timeGetTime ();
	if (s_DefStatus.byState == DGDEFSTATUS_NONE) {
		AutoMapClearDefense ();
	}
	g_bDraw = TRUE;
}

/* 拠点防衛の状態を取得（帯を出す時だけ TRUE） */
BOOL GetDefenseStatus(PCMDPARA_DGDEFSTATUS pOut)
{
	if (s_DefStatus.byState == DGDEFSTATUS_NONE) {
		return FALSE;
	}
	if ((int)(timeGetTime () - s_dwDefStatusTime) >= DGDEFSTATUS_EXPIRE) {
		ZeroMemory (&s_DefStatus, sizeof (s_DefStatus));
		return FALSE;
	}
	*pOut = s_DefStatus;
	return TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcDGSTATUS / GetDungeonStatus							 */
/* 内容：受信データ処理(番外編ダンジョン：拠点防衛以外の状況パネル)			 */
/*		 サーバーは変わった時と数秒ごとに送る。一定時間届かなければ消す		 */
/*		 経過秒は、届いた時刻からこちらで進める（挑戦中だけ）					 */
/* ========================================================================= */
#define DGSTATUS_EXPIRE		(12000)								/* この時間(ms)届かなければパネルを消す */
static CMDPARA_DGSTATUS		s_DgStatus;							/* 最後に届いた状態（byState が DGSTATUS_NONE ならパネルなし） */
static DWORD				s_dwDgStatusTime;					/* 最後に届いた時刻 */

void RecvDataProcDGSTATUS(PBYTE pData, DWORD dwDataSize)
{
	if (dwDataSize < sizeof (CMDPARA_DGSTATUS)) {
		return;
	}
	memcpy (&s_DgStatus, pData, sizeof (CMDPARA_DGSTATUS));
	s_DgStatus.szTitle[sizeof (s_DgStatus.szTitle) - 1] = 0;
	s_dwDgStatusTime = timeGetTime ();
	g_bDraw = TRUE;
}

/* 番外編ダンジョンの状況を取得（パネルを出す時だけ TRUE。挑戦中は経過秒を今に合わせて返す） */
BOOL GetDungeonStatus(PCMDPARA_DGSTATUS pOut)
{
	DWORD dwAge;

	if (s_DgStatus.byState == DGSTATUS_NONE) {
		return FALSE;
	}
	dwAge = timeGetTime () - s_dwDgStatusTime;
	if ((int)dwAge >= DGSTATUS_EXPIRE) {
		ZeroMemory (&s_DgStatus, sizeof (s_DgStatus));
		return FALSE;
	}
	*pOut = s_DgStatus;
	if (s_DgStatus.byState == DGSTATUS_RUN) {
		pOut->dwElapsedSec += dwAge / 1000;
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcMAZESTATE / IsMazeSeated / GetMazeState				 */
/* 内容：受信データ処理(迷路対戦の盤面・コマ・壁)							 */
/*		 サーバーは、変わるたびに盤面全体(FULL)を台ごとに送る（小さいので差分なし）。	 */
/*		 台は dwNpc で見分け、MAZE_VIEW_MAX 台ぶんを覚える。						 */
/*		 NONE はその台から離れた（見えなくなった）時で、その台の重ね描きを消す。		 */
/*		 席を立った時は、待機中(IDLE)の FULL が本人にも届く（SEAT の bit が消える）。	 */
/* ========================================================================= */
typedef struct _MAZEVIEW {
	BOOL					bUse;									/* 使っているか */
	CMDPARA_MAZESTATE		St;										/* 最後に届いた状態 */
	DWORD					dwWalkStart[2];							/* コマが歩き始めた時刻（timeGetTime。0=歩いていない） */
	BYTE					byFromX[2], byFromY[2];					/* 歩く前のマス */
	BYTE					byDir[2];								/* コマの向き（0=上 1=下 2=左 3=右。止まったあとも直前の進行方向のまま） */
} MAZEVIEW;
#define MAZE_WALK_MS		(250)									/* 1 マス歩く時間（ミリ秒） */
static MAZEVIEW				s_aMazeView[MAZE_VIEW_MAX];
/* 壁を置くカーソル（本人の操作状態。座るたびに MOVE・中央・横壁に戻す。キー処理が書き、描画が読む） */
static int					s_nMazeMode = MAZEMODE_MOVE;
static int					s_nMazeCurX = 2, s_nMazeCurY = 2, s_nMazeCurOrient = MAZE_H;

void RecvDataProcMAZESTATE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_MAZESTATE pPara = (PCMDPARA_MAZESTATE)pData;
	int i, nFree = -1, nFind = -1;

	if (dwDataSize < sizeof (CMDPARA_MAZESTATE)) {
		return;
	}
	for (i = 0; i < MAZE_VIEW_MAX; i ++) {
		if (s_aMazeView[i].bUse && (s_aMazeView[i].St.dwNpc == pPara->dwNpc)) {
			nFind = i;
			break;
		}
		if (!s_aMazeView[i].bUse && (nFree < 0)) {
			nFree = i;
		}
	}
	switch (pPara->byKind) {
	case MAZEKIND_NONE:
		if (nFind >= 0) {
			s_aMazeView[nFind].bUse = FALSE;
		}
		break;
	case MAZEKIND_FULL:
		if ((pPara->byWallCount > MAZEPARA_WALL_MAX) || (pPara->byTurn > 1)) {
			return;
		}
		if (nFind < 0) {
			nFind = (nFree >= 0) ? nFree : 0;		/* 空きが無ければ先頭を上書き */
		}
		/* 新しく座った（この台で SEAT が付いていなかった）ら、操作の状態を初期に戻す */
		if (!(s_aMazeView[nFind].bUse && (s_aMazeView[nFind].St.byState & MAZESTATE_SEAT)) && (pPara->byState & MAZESTATE_SEAT)) {
			s_nMazeMode = MAZEMODE_MOVE;
			s_nMazeCurX = s_nMazeCurY = 2;
			s_nMazeCurOrient = MAZE_H;
		}
		{
			MAZEVIEW *pView = &s_aMazeView[nFind];
			BOOL bOld = (pView->bUse && (pView->St.dwNpc == pPara->dwNpc)) ? TRUE : FALSE;
			int p;

			for (p = 0; p < 2; p ++) {
				int nDx = (int)pPara->byPosX[p] - (int)pView->St.byPosX[p];
				int nDy = (int)pPara->byPosY[p] - (int)pView->St.byPosY[p];
				int nDist = abs (nDx) + abs (nDy);

				/* 歩くのは、同じ台・同じ参加者で、壁が減らず（勝敗のリセットでない）、1〜2 マス動いた時だけ。
				   再送（位置が同じ）・壁を置いただけ・席の入れ替わり・リセットは歩かず、向きも初期に戻す */
				if (bOld && (nDist >= 1) && (nDist <= 2) && (pPara->byPosX[p] < MAZE_SIZE) && (pPara->byPosY[p] < MAZE_SIZE) &&
					(pPara->byWallCount >= pView->St.byWallCount) && !(pView->St.byState & MAZESTATE_WIN) &&
					(pPara->dwChar[p] == pView->St.dwChar[p])) {
					pView->byFromX[p] = pView->St.byPosX[p];
					pView->byFromY[p] = pView->St.byPosY[p];
					pView->byDir[p] = (abs (nDy) >= abs (nDx)) ? (BYTE)((nDy < 0) ? 0 : 1) : (BYTE)((nDx < 0) ? 2 : 3);
					pView->dwWalkStart[p] = timeGetTime ();
				} else if (!bOld || (nDist != 0)) {
					pView->dwWalkStart[p] = 0;
					pView->byDir[p] = (BYTE)p;
				}
			}
			memcpy (&pView->St, pData, sizeof (CMDPARA_MAZESTATE));
			pView->bUse = TRUE;
		}
		break;
	default:
		return;
	}
	g_bDraw = TRUE;
}

/* 自分がこの台のどちらの席か（0=席 1=プレイヤー 0・1=席 2=プレイヤー 1・-1=どちらでもない）。dwChar に自分のキャラのテーブルIDがあるかで決める */
int GetMazeMySeat(const CMDPARA_MAZESTATE *pSt)
{
	DWORD dwMe;

	if ((g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ())) {
		return -1;
	}
	dwMe = ((PCHARINFO)g_aCharInfo[g_nMyCharID])->dwTblID;
	if (pSt->dwChar[0] == dwMe) {
		return 0;
	}
	if (pSt->dwChar[1] == dwMe) {
		return 1;
	}
	return (pSt->byState & MAZESTATE_SEAT) ? 0 : -1;		/* 座っているのに見つからない時（古いサーバー）は席 1 */
}

/* 席に座って遊んでいるか（座っている間は歩かず、キーはゲーム側へ送る） */
BOOL IsMazeSeated(void)
{
	int i;

	if (g_byGameState != GAMESTATE_MOVE) {
		return FALSE;
	}
	for (i = 0; i < MAZE_VIEW_MAX; i ++) {
		if (s_aMazeView[i].bUse && (s_aMazeView[i].St.byState & MAZESTATE_SEAT)) {
			return TRUE;
		}
	}
	return FALSE;
}

/* 重ね描きする状態を取得（nIdx は 0〜MAZE_VIEW_MAX-1。見えている台だけ TRUE） */
BOOL GetMazeState(int nIdx, PCMDPARA_MAZESTATE pOut)
{
	if ((nIdx < 0) || (nIdx >= MAZE_VIEW_MAX) || (g_byGameState != GAMESTATE_MOVE) || !s_aMazeView[nIdx].bUse) {
		return FALSE;
	}
	*pOut = s_aMazeView[nIdx].St;
	return TRUE;
}

/* コマ p の歩き。向き（0=上 1=下 2=左 3=右）は常に返す。歩いている間だけ TRUE を返し、
   盤の座標 48 ドット単位の「今の位置 - 行き先のマス」のずれ（ドット）と、歩行アニメのコマ（0/1）も返す */
BOOL GetMazePieceWalk(int nIdx, int nPlayer, int *pnOfsX, int *pnOfsY, int *pnDir, int *pnAnime)
{
	MAZEVIEW *pView;
	DWORD dwEl;
	int nRest;

	*pnOfsX = *pnOfsY = *pnAnime = 0;
	*pnDir = nPlayer;
	if ((nIdx < 0) || (nIdx >= MAZE_VIEW_MAX) || (nPlayer < 0) || (nPlayer > 1) || !s_aMazeView[nIdx].bUse) {
		return FALSE;
	}
	pView = &s_aMazeView[nIdx];
	*pnDir = pView->byDir[nPlayer];
	if (pView->dwWalkStart[nPlayer] == 0) {
		return FALSE;
	}
	dwEl = timeGetTime () - pView->dwWalkStart[nPlayer];
	if (dwEl >= MAZE_WALK_MS) {
		pView->dwWalkStart[nPlayer] = 0;
		return FALSE;
	}
	nRest = (int)(MAZE_WALK_MS - dwEl);
	*pnOfsX = ((int)pView->byFromX[nPlayer] - (int)pView->St.byPosX[nPlayer]) * MAZE_PITCH_DOT * nRest / MAZE_WALK_MS;
	*pnOfsY = ((int)pView->byFromY[nPlayer] - (int)pView->St.byPosY[nPlayer]) * MAZE_PITCH_DOT * nRest / MAZE_WALK_MS;
	*pnAnime = (int)((dwEl / 300) % 2);
	return TRUE;
}

/* 座っている台の状態を取得（座っていなければ FALSE） */
BOOL GetMazeSeatState(PCMDPARA_MAZESTATE pOut)
{
	int i;

	for (i = 0; i < MAZE_VIEW_MAX; i ++) {
		if (GetMazeState (i, pOut) && (pOut->byState & MAZESTATE_SEAT)) {
			return TRUE;
		}
	}
	return FALSE;
}

/* 壁を置くカーソルの状態（キー処理と描画で共有） */
void GetMazeCursor(int *pnMode, int *pnX, int *pnY, int *pnOrient)
{
	*pnMode = s_nMazeMode;
	*pnX = s_nMazeCurX;
	*pnY = s_nMazeCurY;
	*pnOrient = s_nMazeCurOrient;
}

void SetMazeCursor(int nMode, int nX, int nY, int nOrient)
{
	s_nMazeMode = nMode;
	s_nMazeCurX = nX;
	s_nMazeCurY = nY;
	s_nMazeCurOrient = nOrient;
	g_bDraw = TRUE;
}

/* 状態から盤面（MazeGame）を作って、(x, y, orient) に壁を置けるか調べる（common/MazeAttack.h の CanPlaceWall。サーバーと同じ判定） */
BOOL MazeCanPlaceWall(const CMDPARA_MAZESTATE *pSt, int nX, int nY, int nOrient)
{
	MazeGame Game;
	int i;

	Game.Init ();
	for (i = 0; i < 2; i ++) {
		Game.nPosX[i] = pSt->byPosX[i];
		Game.nPosY[i] = pSt->byPosY[i];
		Game.nWallLeft[i] = pSt->byWallLeft[i];
	}
	Game.nWallCount = (pSt->byWallCount > MAZE_WALL_MAX) ? MAZE_WALL_MAX : pSt->byWallCount;
	for (i = 0; i < Game.nWallCount; i ++) {
		Game.aWall[i].nX = pSt->aWall[i].byX;
		Game.aWall[i].nY = pSt->aWall[i].byY;
		Game.aWall[i].nOrient = pSt->aWall[i].byOrient;
	}
	Game.byTurn = pSt->byTurn;
	Game.nWinner = pSt->cWinner;
	return Game.CanPlaceWall (nX, nY, nOrient);
}

/* 画面の基準点（カメラ）。通常は自分のキャラのマス＋歩きずれ。迷路対戦の席に座っている間は
   盤の中央（盤ドット(160,160)）で固定。画面の中央はタイルの中心なので、タイル(5,5)の左上＝盤の中央に合わせるため歩きずれ +16 で画面の中身を右下へ 16 ドット寄せる。地図・キャラ・NPC・盤・天気などの描画は全部これを基準にする。
   pnX, pnY=基準のマス座標 / pnOfsX, pnOfsY=歩きずれ(ドット。座っている間は盤の中央に合わせる固定値) */
static BOOL JanSeatCameraBase(int *pnX, int *pnY);

void GetCameraBase(int *pnX, int *pnY, int *pnOfsX, int *pnOfsY)
{
	PCHARINFO pMy = NULL;
	CMDPARA_MAZESTATE St;

	if ((g_nMyCharID >= 0) && (g_nMyCharID < g_aCharInfo.GetSize ())) {
		pMy = g_aCharInfo[g_nMyCharID];
	}
	if (pMy == NULL) {
		*pnX = *pnY = *pnOfsX = *pnOfsY = 0;
		return;
	}
	if (GetMazeSeatState (&St)) {
		/* 盤の左上はタイル単位（32 ドットの倍数）。盤の中央（ドット 160）はタイル 5 の左上＝その中心より 16 ドット左上 */
		*pnX = ((int)St.sBoardX >> 5) + MAZE_TABLE_TILES / 2;
		*pnY = ((int)St.sBoardY >> 5) + MAZE_TABLE_TILES / 2;
		*pnOfsX = *pnOfsY = MAZE_TABLE_TILE_DOT / 2;
		return;
	}
	if (JanSeatCameraBase (pnX, pnY)) {
		/* SBOじゃんの席に座っている間は、卓の中心を画面の横の中心・縦は 32 ドット上（描画用の画面は上下 32 ドットの余白しか無いので、これが限度。手牌の別枠の上に卓全体が収まる）に固定する */
		*pnOfsX = 0;
		*pnOfsY = -32;
		return;
	}
	*pnX = (int)pMy->dwX;
	*pnY = (int)pMy->dwY;
	*pnOfsX = BowOffsetX (pMy);
	*pnOfsY = BowOffsetY (pMy);
}


/* ========================================================================= */
/* 関数名：RecvDataProcPUZZLESTATE / IsPuzzleSeated / GetPuzzleState		 */
/* 内容：受信データ処理(落ち物パズル)										 */
/*		 サーバーは、盤面・次の落ち物・得点・待ちお邪魔が変わった時に盤面全体(FULL)を、	 */
/*		 動いただけの時は落ち物の位置(MOVE)だけを、台ごとに送ってくる。			 */
/*		 台は dwNpc で見分け、PUZZLE_VIEW_MAX 台ぶん（自分の台・対戦相手の台・		 */
/*		 近くで遊んでいる台）の盤面を覚える。盤面は FULL の時に覚え、MOVE では位置などだけ差し替える。 */
/*		 終わり(OVER)は座っていた本人にだけ届き、最後の盤面を 3 秒見せたあと待機中の台の見え方に変わる。	 */
/*		 ほかの人（観覧者・対戦相手の席の人）には、待機中の最後の盤面に byOver=1 が付いて届き、		 */
/*		 その間は盤面の上に GAME OVER を出す（消える時はサーバーが byOver=0 の盤面を送る）。			 */
/*		 先読み：座っている本人の盤面だけ、キーを送る時に PuzzlePredictKey で落ち物を先に動かして描く。	 */
/*		 サーバーが正解なので、サーバーの FULL・MOVE が届いたら、その位置にそろえ（nSv*）、まだ処理されていない	 */
/*		 キー（dwAck より後の連番）だけをもう一度かける。こうすると、押した直後は先に動き、サーバーの通知が		 */
/*		 少し遅れて届いても巻き戻らない。サーバーが取り合わなかったキーは PUZZLE_PRED_MS で捨てる。		 */
/*		 待機中の台（byIdle の bit0。席が空）は FULL で届き、枠と井戸（空か最後の盤面）だけ描く。		 */
/*		 待機中の台に PUZZLEIDLE_SEAT の bit が付いていれば、自分がその台の座る場所のマスに立っている	 */
/*		 （サーバーが本人にだけ付ける）。盤面の中央に「INSERT COIN」「道具→コイン」を点滅させる（必要な枚数が 0 なら FREE の bit で「PUSH START」）。 */
/*		 連勝数 byStreak は勝ち残りの側の盤面にだけ付き、盤面の横に「N連勝」を出す（2 以上）。			 */
/*		 NONE はその台から離れた（見えなくなった）時で、その台の重ね描きを消す			 */
/* ========================================================================= */
#define PUZZLE_PRED_MAX		(16)								/* 先読みで覚えておく「サーバーがまだ処理していないキー」の数 */
#define PUZZLE_PRED_MS		(1000)								/* サーバーからの返事がこれ以上来ないキーは、先読みを捨てる(ms) */
typedef struct _PUZZLEPRED {
	DWORD					dwSerial;								/* キーの連番 */
	BYTE					byKey;									/* PUZZLEKEY_* */
	DWORD					dwTime;									/* 先読みした時刻 */
} PUZZLEPRED;
typedef struct _PUZZLEVIEW {
	BOOL					bUse;									/* 使っているか */
	CMDPARA_PUZZLESTATE		St;										/* 最後に届いた状態 */
	BYTE					abyBoard[PUZZLE_MAX_COLS * PUZZLE_MAX_ROWS];	/* 最後に届いた盤面 */
	BOOL					bBoard;									/* 盤面を持っているか */
	BOOL					bReplay;								/* リプレイ再生中の台（byIdle に PUZZLEIDLE_REPLAY が付く FULL の末尾に再生の情報が付いていた。St.byIdle は 0 にして、遊んでいる台を見ているのと同じに描く） */
	BYTE					byRepSeat;								/* リプレイ再生中の台で、自分が座る場所に立っている時の案内（PUZZLEIDLE_SEAT・PUZZLEIDLE_FREE の bit） */
	CMDPARA_PUZZLEREPLAY	Rep;									/* リプレイの順位・名前・日時 */
	DWORD					dwOverTime;								/* ゲームオーバーを受けた時刻（0=まだ） */
	int						nSvRot, nSvX, nSvY;						/* サーバーが最後に知らせた操作中の落ち物の向き・位置（St の位置は先読みで先に進んでいることがある） */
	int						nPred;									/* 先読み中のキーの数 */
	PUZZLEPRED				aPred[PUZZLE_PRED_MAX];
} PUZZLEVIEW;
static PUZZLEVIEW			s_aPuzView[PUZZLE_VIEW_MAX];

/* 台の盤面を探す（無ければ bAlloc で空きを使う。空きが無ければ、終わった盤面か先頭を上書き） */
static PUZZLEVIEW *PuzzleViewFind(DWORD dwNpc, BOOL bAlloc)
{
	int i, nFree = -1;

	for (i = 0; i < PUZZLE_VIEW_MAX; i ++) {
		if (s_aPuzView[i].bUse && (s_aPuzView[i].St.dwNpc == dwNpc)) {
			return &s_aPuzView[i];
		}
		if (!s_aPuzView[i].bUse && (nFree < 0)) {
			nFree = i;
		}
	}
	if (!bAlloc) {
		return NULL;
	}
	if (nFree < 0) {
		for (i = 0; i < PUZZLE_VIEW_MAX; i ++) {
			if (s_aPuzView[i].dwOverTime != 0) {
				nFree = i;
				break;
			}
		}
	}
	if (nFree < 0) {
		nFree = 0;
	}
	ZeroMemory (&s_aPuzView[nFree], sizeof (PUZZLEVIEW));
	s_aPuzView[nFree].bUse = TRUE;
	return &s_aPuzView[nFree];
}

/* 先読みできる盤面か（座っている本人の遊んでいる盤面。カウントダウン中・ゲームオーバー中・待機中は先読みしない） */
static BOOL PuzzleViewPredictable(const PUZZLEVIEW *pView)
{
	return pView->bUse && pView->bBoard && pView->St.byMine && !pView->St.byIdle && (pView->St.byCount == 0) &&
		(pView->dwOverTime == 0) && (pView->St.byPiece < PUZZLE_KINDS);
}

/* 落ち物（St の位置）を 1 キーぶん動かす。動けた時だけ TRUE（サーバーと同じ common/FallingPuzzle.h の判定。動けなければ何もしない） */
static BOOL PuzzleViewApplyKey(PUZZLEVIEW *pView, BYTE byKey)
{
	PuzzleBoard Board;
	int nRot = pView->St.byRot, nX = pView->St.cX, nY = pView->St.cY, nKind = pView->St.byPiece;
	BOOL bMoved;

	Board.Init (pView->St.byCols, pView->St.byRows);
	memcpy (Board.abyCell, pView->abyBoard, (int)pView->St.byCols * (int)pView->St.byRows);
	switch (byKey) {
	case PUZZLEKEY_LEFT:	bMoved = PuzzleTryMove (Board, nKind, nRot, &nX, nY, -1);	break;
	case PUZZLEKEY_RIGHT:	bMoved = PuzzleTryMove (Board, nKind, nRot, &nX, nY, 1);	break;
	case PUZZLEKEY_DOWN:	bMoved = PuzzleTryDown (Board, nKind, nRot, nX, &nY);		break;	/* 詰まった時の固定はサーバーの通知を待つ */
	case PUZZLEKEY_ROTATE:	bMoved = PuzzleTryRotate (Board, nKind, &nRot, &nX, &nY, 1);	break;
	case PUZZLEKEY_ROTATE_L:	bMoved = PuzzleTryRotate (Board, nKind, &nRot, &nX, &nY, -1);	break;
	default:				return FALSE;
	}
	if (bMoved) {
		pView->St.byRot = (BYTE)nRot;
		pView->St.cX = (signed char)nX;
		pView->St.cY = (signed char)nY;
	}
	return bMoved;
}

/* サーバーの通知（St の位置・向き）にそろえ、まだ処理されていないキー（dwAck より後）だけもう一度かける */
static void PuzzleViewReconcile(PUZZLEVIEW *pView, DWORD dwAck)
{
	int i, nKeep = 0;

	pView->nSvRot = pView->St.byRot;
	pView->nSvX = pView->St.cX;
	pView->nSvY = pView->St.cY;
	if (!PuzzleViewPredictable (pView)) {
		pView->nPred = 0;
		return;
	}
	for (i = 0; i < pView->nPred; i ++) {
		if ((int)(pView->aPred[i].dwSerial - dwAck) > 0) {
			pView->aPred[nKeep ++] = pView->aPred[i];
		}
	}
	pView->nPred = nKeep;
	for (i = 0; i < pView->nPred; i ++) {
		PuzzleViewApplyKey (pView, pView->aPred[i].byKey);
	}
}

/* キーを送った時に呼ぶ：座っている本人の落ち物を先に動かす（動けなければ何もしない。サーバーの通知が来たら上書きされる） */
void PuzzlePredictKey(BYTE byKey, DWORD dwSerial)
{
	int i;

	if ((g_byGameState != GAMESTATE_MOVE) || (dwSerial == 0)) {
		return;
	}
	for (i = 0; i < PUZZLE_VIEW_MAX; i ++) {
		PUZZLEVIEW *pView = &s_aPuzView[i];

		if (!PuzzleViewPredictable (pView)) {
			continue;
		}
		if (PuzzleViewApplyKey (pView, byKey)) {
			/* 向きが変わったら、サーバーの返事を待たずにすぐ鳴らす（見ている人には、サーバーが別に知らせる） */
			if ((byKey == PUZZLEKEY_ROTATE) || (byKey == PUZZLEKEY_ROTATE_L)) {
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUZZLE_ROTATE]);
			}
			if (pView->nPred >= PUZZLE_PRED_MAX) {
				memmove (&pView->aPred[0], &pView->aPred[1], sizeof (PUZZLEPRED) * (PUZZLE_PRED_MAX - 1));
				pView->nPred = PUZZLE_PRED_MAX - 1;
			}
			pView->aPred[pView->nPred].dwSerial = dwSerial;
			pView->aPred[pView->nPred].byKey = byKey;
			pView->aPred[pView->nPred].dwTime = timeGetTime ();
			pView->nPred ++;
			g_bDraw = TRUE;
		}
		return;
	}
}

void RecvDataProcPUZZLESTATE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_PUZZLESTATE pPara = (PCMDPARA_PUZZLESTATE)pData;
	PUZZLEVIEW *pView;
	int nCells;
	BOOL bRepTail;

	if (dwDataSize < sizeof (CMDPARA_PUZZLESTATE)) {
		return;
	}
	switch (pPara->byKind) {
	case PUZZLESTATE_NONE:
		pView = PuzzleViewFind (pPara->dwNpc, FALSE);
		if (pView) {
			pView->bUse = FALSE;
		}
		break;
	case PUZZLESTATE_FULL:
	case PUZZLESTATE_OVER:
		nCells = (int)pPara->byCols * (int)pPara->byRows;
		/* リプレイ再生中の台の FULL は、盤面の後ろに再生の情報（CMDPARA_PUZZLEREPLAY）が付く */
		bRepTail = (pPara->byKind == PUZZLESTATE_FULL) && (pPara->byIdle & PUZZLEIDLE_REPLAY) &&
			(dwDataSize == sizeof (CMDPARA_PUZZLESTATE) + nCells + sizeof (CMDPARA_PUZZLEREPLAY));
		if ((pPara->byCols < 4) || (pPara->byCols > PUZZLE_MAX_COLS) || (pPara->byRows < 4) || (pPara->byRows > PUZZLE_MAX_ROWS) ||
			((dwDataSize != sizeof (CMDPARA_PUZZLESTATE) + nCells) && !bRepTail)) {
			return;
		}
		pView = PuzzleViewFind (pPara->dwNpc, TRUE);
		memcpy (&pView->St, pData, sizeof (CMDPARA_PUZZLESTATE));
		memcpy (pView->abyBoard, pData + sizeof (CMDPARA_PUZZLESTATE), nCells);
		pView->bBoard = TRUE;
		pView->bReplay = FALSE;
		pView->byRepSeat = 0;
		if (bRepTail) {
			memcpy (&pView->Rep, pData + sizeof (CMDPARA_PUZZLESTATE) + nCells, sizeof (CMDPARA_PUZZLEREPLAY));
			pView->Rep.szName[PUZZLEREPLAY_NAME - 1] = 0;
			pView->Rep.szDate[PUZZLEREPLAY_DATE - 1] = 0;
			if (pView->Rep.byVersion == PUZZLEREPLAY_VERSION) {
				pView->bReplay = TRUE;
				pView->byRepSeat = (BYTE)(pPara->byIdle & (PUZZLEIDLE_SEAT | PUZZLEIDLE_FREE));
				pView->St.byIdle = 0;		/* 遊んでいる台を見ているのと同じに描く（座る場所の案内だけ別に持つ） */
			}
		}
		if (pPara->byKind == PUZZLESTATE_OVER) {
			pView->dwOverTime = timeGetTime ();
			if (pView->dwOverTime == 0) {
				pView->dwOverTime = 1;
			}
		} else {
			pView->dwOverTime = 0;
		}
		if (pPara->byKind == PUZZLESTATE_FULL) {
			PuzzleViewReconcile (pView, pPara->dwAck);
		} else {
			pView->nPred = 0;
		}
		break;
	case PUZZLESTATE_MOVE:
		pView = PuzzleViewFind (pPara->dwNpc, FALSE);
		if ((pView == NULL) || !pView->bBoard || (pPara->byCols != pView->St.byCols) || (pPara->byRows != pView->St.byRows)) {
			return;
		}
		pView->St.byPiece = pPara->byPiece;
		pView->St.byRot = pPara->byRot;
		pView->St.cX = pPara->cX;
		pView->St.cY = pPara->cY;
		pView->St.byMine = pPara->byMine;
		pView->St.byVs = pPara->byVs;
		pView->St.byGarbage = pPara->byGarbage;
		pView->St.byCount = pPara->byCount;
		if (!(pPara->byIdle & PUZZLEIDLE_REPLAY)) {
			pView->bReplay = FALSE;
			pView->byRepSeat = 0;
		}
		pView->St.byIdle = pView->bReplay ? 0 : pPara->byIdle;		/* リプレイ再生中の台は、遊んでいる台と同じ扱い（0） */
		pView->St.byOver = pPara->byOver;
		pView->St.byStreak = pPara->byStreak;
		PuzzleViewReconcile (pView, pPara->dwAck);
		break;
	default:
		return;
	}
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcLANDSTATE / GetLandState								 */
/* 内容：受信データ処理(土地取りすごろくの盤の状態)							 */
/*		 サーバーは状態が変わるたびに盤の全体（各マスの持ち主・各自の所持金・周回・手番）を送ってくる。	 */
/*		 最後に届いたものを覚え、DrawScreen が盤の各マスの上と帯に重ね描きする（DrawLand）。	 */
/*		 開始前（待機中）や参加していない人には、盤の近くに来た時に LANDSTATE_IDLE（参加者 0・全部未購入）が届く。	 */
/*		 盤の絵と 28 コマの一覧だけ描き、帯は「参加待ち」。離れると NONE が届いて消える	 */
/*		 byAsk が付いていれば、本人に「買いますか？」の確認を出す（はい・いいえ。IDCONFIRMTYPE_LANDBUY）。	 */
/*		 手番や段階が変わって byAsk が付かなくなったら（時間切れ・他の人の脱落など）その確認を閉じる。	 */
/*		 自分の番でなくなったらコマンド（サイコロ）の窓も閉じる。NONE が届いたら全部消す	 */
/* ========================================================================= */
static BOOL					s_bLandValid;									/* 状態を持っているか */
static CMDPARA_LANDSTATE	s_Land;											/* 最後に届いた状態 */
static DWORD				s_dwLandRecv;									/* 届いた時刻 */
static DWORD				s_dwLandMapID;									/* 届いた時のマップ（別のマップへ移ったら重ね描きを消す。再ログインで古い状態が残らないように） */

static void LandEraseWindows(BOOL bConfirm, BOOL bCommand, int nKeepAskCell)
{
	int i;

	for (i = g_WndInfo.GetSize () - 1; i >= 0; i --) {
		PWNDINFO pOld = g_WndInfo[i];
		if ((bConfirm && (pOld->nType == WNDTYPE_CONF) && (pOld->nType2 == IDCONFIRMTYPE_LANDBUY) && (pOld->nData2 != nKeepAskCell)) ||
			(bCommand && (pOld->nType == WNDTYPE_SUBSUGOROKU_COMMAND))) {
			EraseWindow (pOld);
			i = min (i, g_WndInfo.GetSize ());
		}
	}
}

void RecvDataProcLANDSTATE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_LANDSTATE pPara = (PCMDPARA_LANDSTATE)pData;
	int i;

	if (dwDataSize != sizeof (CMDPARA_LANDSTATE)) {
		return;
	}
	if (pPara->byKind == LANDSTATE_NONE) {
		s_bLandValid = FALSE;
		LandEraseWindows (TRUE, FALSE, -1);
		g_bDraw = TRUE;
		return;
	}
	/* 開始前（待機中）の盤は参加者 0 で届く（盤の絵・土地名・値段・一覧だけ見せる。手番も確認も無い） */
	if (pPara->byKind == LANDSTATE_IDLE) {
		if (pPara->byPlayers != 0) {
			return;
		}
	} else if ((pPara->byKind != LANDSTATE_FULL) || (pPara->byPlayers < 1) || (pPara->byPlayers > LAND_MAX_PLAYERS) ||
		(pPara->byTurn >= pPara->byPlayers)) {
		return;
	}
	memcpy (&s_Land, pData, sizeof (CMDPARA_LANDSTATE));
	/* 文字は終端を保証する（描画は終端まで読む） */
	for (i = 0; i < LAND_MAX_PLAYERS; i ++) {
		s_Land.aPlayer[i].szName[LANDSTATE_NAME_LEN - 1] = 0;
	}
	for (i = 0; i < LAND_CELLS; i ++) {
		s_Land.aCell[i].szShort[LAND_SHORT_BUF - 1] = 0;
		s_Land.aCell[i].szName[LAND_NAME_BUF - 1] = 0;
	}
	s_Land.szAskName[LAND_NAME_BUF - 1] = 0;
	s_bLandValid = TRUE;
	s_dwLandRecv = timeGetTime ();
	s_dwLandMapID = g_pMapInfo ? g_pMapInfo->dwID : 0;

	/* 待機中の盤は見せるだけ。前のゲームの購入の確認が残っていれば閉じる（ほかの窓には触らない） */
	if (s_Land.byKind == LANDSTATE_IDLE) {
		LandEraseWindows (TRUE, FALSE, -1);
		g_bDraw = TRUE;
		return;
	}

	/* 自分の番でサイコロ待ちではない間は、コマンドの窓（サイコロ）を閉じる（時間切れで自動で振られた時など） */
	if (!((s_Land.byMe == s_Land.byTurn) && (s_Land.byPhase == LANDPHASE_ROLL))) {
		LandEraseWindows (FALSE, TRUE, -1);
	}
	/* 買うかの確認 */
	if (s_Land.byAsk && (g_nMyCharID >= 0)) {
		BOOL bExist = FALSE;

		for (i = 0; i < g_WndInfo.GetSize (); i ++) {
			PWNDINFO pOld = g_WndInfo[i];
			if ((pOld->nType == WNDTYPE_CONF) && (pOld->nType2 == IDCONFIRMTYPE_LANDBUY) && (pOld->nData2 == (int)s_Land.byAskCell)) {
				bExist = TRUE;
			}
		}
		LandEraseWindows (TRUE, TRUE, (int)s_Land.byAskCell);
		if (!bExist) {
			char szTmp[LAND_NAME_BUF + 96];
			PWNDINFO pConf, pMsg;

			_snprintf (szTmp, sizeof (szTmp) - 1, "「%s」を%dGで買いますか？（所持金%dG）@2",
				s_Land.szAskName, (int)s_Land.wAskPrice, s_Land.aPlayer[s_Land.byMe < LAND_MAX_PLAYERS ? s_Land.byMe : 0].nGold);
			szTmp[sizeof (szTmp) - 1] = 0;
			/* 出てから0.4秒は決定を受け付けない（連打対策） */
			pConf = MakeWindowCONF (16 * 20, 16 * 10, IDCONFIRMTYPE_LANDBUY);
			pConf->nData1 = 0;
			pConf->nData2 = (int)s_Land.byAskCell;
			pConf->dwData = timeGetTime ();
			g_WndInfo.Add (pConf);
			g_dwActiveMsgID = pConf->dwID;

			pMsg = MakeWindowMSG (szTmp, FALSE);
			pMsg->pParent = pConf;
			pConf->pChild = pMsg;
			g_WndInfo.Add (pMsg);
		}
	} else {
		LandEraseWindows (TRUE, FALSE, -1);
	}
	g_bDraw = TRUE;
}

/* 重ね描きする状態を取得（遊んでいる間・観戦中・盤の近くで待機中の盤を見ている間だけ TRUE） */
BOOL GetLandState(PCMDPARA_LANDSTATE pOut, DWORD *pdwRecvTime)
{
	if (!s_bLandValid || (g_byGameState != GAMESTATE_MOVE)) {
		return FALSE;
	}
	if (g_pMapInfo && (g_pMapInfo->dwID != s_dwLandMapID)) {
		s_bLandValid = FALSE;
		return FALSE;
	}
	*pOut = s_Land;
	*pdwRecvTime = s_dwLandRecv;
	return TRUE;
}

/* 落ち物パズルの効果音（サーバーから）：その台の盤面を持っている（=盤面が見える距離にいる）人だけが鳴らす。
   向きを変えた音は、座っている本人には送られない（本人は PuzzlePredictKey で押した時に鳴らす）。定着の音は本人にも届く */
void RecvDataProcPUZZLESE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_PUZZLESE pPara = (PCMDPARA_PUZZLESE)pData;
	PUZZLEVIEW *pView;

	if (dwDataSize < sizeof (CMDPARA_PUZZLESE)) {
		return;
	}
	pView = PuzzleViewFind (pPara->dwNpc, FALSE);
	if ((pView == NULL) || !pView->bBoard) {
		return;
	}
	switch (pPara->bySe) {
	case PUZZLESE_ROTATE:	DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUZZLE_ROTATE]);	break;
	case PUZZLESE_LOCK:		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUZZLE_LOCK]);	break;
	case PUZZLESE_CLEAR:	DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUZZLE_CLEAR]);	break;
	}
}

/* 席に座って遊んでいるか（座っている間は歩かず、キーはゲーム側へ送る）。
   ゲームオーバーになった直後も PUZZLE_OVER_LOCK_MS の間は座っているのと同じ扱い（押していたキーで終わった直後に歩いてしまわないように） */
BOOL IsPuzzleSeated(void)
{
	int i;

	if (g_byGameState != GAMESTATE_MOVE) {
		return FALSE;
	}
	/* ピンボールの席も同じ扱い（座っている間は歩かない・ショートカットや仮想パッドの扱いが落ち物と同じ） */
	if (IsPinballSeated ()) {
		return TRUE;
	}
	for (i = 0; i < PUZZLE_VIEW_MAX; i ++) {
		if (s_aPuzView[i].bUse && s_aPuzView[i].bBoard && s_aPuzView[i].St.byMine &&
			((s_aPuzView[i].dwOverTime == 0) || ((int)(timeGetTime () - s_aPuzView[i].dwOverTime) < PUZZLE_OVER_LOCK_MS))) {
			return TRUE;
		}
	}
	return FALSE;
}

/* 重ね描きする状態を取得（nIdx は 0〜PUZZLE_VIEW_MAX-1。遊んでいる台と、ゲームオーバー後の少しの間だけ TRUE） */
BOOL GetPuzzleState(int nIdx, PCMDPARA_PUZZLESTATE pOut, const BYTE **ppBoard, BOOL *pbOver)
{
	PUZZLEVIEW *pView;

	if ((nIdx < 0) || (nIdx >= PUZZLE_VIEW_MAX)) {
		return FALSE;
	}
	pView = &s_aPuzView[nIdx];
	if (!pView->bUse || !pView->bBoard || (g_byGameState != GAMESTATE_MOVE)) {
		return FALSE;
	}
	/* 返事の来ない先読みは捨てて、サーバーの位置に戻す（サーバーが取り合わなかったキー） */
	if (pView->nPred > 0) {
		DWORD dwNow = timeGetTime ();

		if ((DWORD)(dwNow - pView->aPred[0].dwTime) >= PUZZLE_PRED_MS) {
			pView->St.byRot = (BYTE)pView->nSvRot;
			pView->St.cX = (signed char)pView->nSvX;
			pView->St.cY = (signed char)pView->nSvY;
			pView->nPred = 0;
		} else {
			g_bDraw = TRUE;
		}
	}
	if (pView->dwOverTime != 0) {
		if ((int)(timeGetTime () - pView->dwOverTime) >= PUZZLE_OVER_SELF_MS) {
			/* 3 秒たったら、ほかの人に見えているのと同じ待機中の台（最後の盤面だけ。帯・落ち物・GAME OVER なし）にする。
			   台から離れて NONE が届くまで残る */
			pView->dwOverTime = 0;
			pView->St.byMine = 0;
			pView->St.byIdle = 1;
			pView->St.byPiece = pView->St.byNext = 255;
			pView->St.byVs = pView->St.byGarbage = pView->St.byCount = 0;
			pView->St.byStreak = 0;
		} else {
			g_bDraw = TRUE;		/* 切り替わる時まで描き続ける */
		}
	}
	*pOut = pView->St;
	*ppBoard = pView->abyBoard;
	*pbOver = (pView->dwOverTime != 0) || (pView->St.byOver != 0);
	return TRUE;
}

/* GetPuzzleState で取れた台 nIdx の、リプレイ再生の情報（リプレイ再生中でなければ bReplay=FALSE）。
   座る場所に立っている人には GAME OVER の代わりに INSERT COIN の案内を出すので、その時は pbOver を FALSE にする */
void GetPuzzleReplay(int nIdx, PPUZZLEREPLAYDRAW pOut, BOOL *pbOver)
{
	PUZZLEVIEW *pView;

	ZeroMemory (pOut, sizeof (PUZZLEREPLAYDRAW));
	if ((nIdx < 0) || (nIdx >= PUZZLE_VIEW_MAX)) {
		return;
	}
	pView = &s_aPuzView[nIdx];
	if (!pView->bUse || !pView->bBoard || !pView->bReplay) {
		return;
	}
	pOut->bReplay = TRUE;
	pOut->bySeatHint = pView->byRepSeat;
	pOut->nRank = pView->Rep.byRank;
	memcpy (pOut->szName, pView->Rep.szName, sizeof (pOut->szName));
	memcpy (pOut->szDate, pView->Rep.szDate, sizeof (pOut->szDate));
	if (pView->byRepSeat) {
		*pbOver = FALSE;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcJANSTATE / IsJanSeated / GetJanState / JanKeyInput	 */
/* 内容：SBOじゃんの卓の状態の受信と、座っている本人の操作					 */
/*		 卓は dwNpc で見分け、JAN_VIEW_MAX 台ぶん（近くの台）覚える。				 */
/*		 JANSTATE_NONE で消す。CMD_JANSTATE は毎回全体の上書きなので、届いたものを丸ごと置き換える。	 */
/*		 手牌のカーソル・操作の行のカーソルはクライアントだけで動かす（サーバーへは送らない）。	 */
/*		 サーバーへ送るのは「牌を捨てる・上がる・鳴く・見送る・席を立つ」だけ。			 */
/*		 状況（手番・段階・できる操作・直前の捨て牌）が変わった時だけ、カーソルを既定の位置へ戻す	 */
/*		 （自分が捨てる番は手牌の行・引いた牌、他人の捨て牌への申し出待ちは操作の行）			 */
/* ========================================================================= */
#define JAN_VIEW_MAX		(16)
#define JAN_CALL_SHOW_MS	(1500)		/* 鳴いた時の「○○さん そろい」を出す時間(ms) */
static_assert (sizeof (CMDPARA_JANSTATE) == 392, "CMDPARA_JANSTATE");
static_assert (sizeof (CMDPARA_JANROLES) == 487, "CMDPARA_JANROLES");
typedef struct _JANVIEW {
	BOOL			bUse;
	DWORD			dwRecv;				/* 最後に受け取った時刻（待ち残りを減らす・古い順に捨てる） */
	DWORD			dwLimitMax;			/* この待ちの最初の長さ(ms) */
	DWORD			dwCallTime;			/* 最後に鳴きを見た時刻（「○○さん そろい」を出す間の起点） */
	int				nCallSeat;			/* その席（なければ -1） */
	int				nCallKind;			/* その鳴き（JANJAN_MELD_*） */
	JANDRAW			Draw;				/* 状態（St）・席名・カーソル */
} JANVIEW;
static JANVIEW			s_aJanView[JAN_VIEW_MAX];

static JANVIEW *JanViewFind(DWORD dwNpc, BOOL bAlloc)
{
	int i, nFree = -1, nOld = 0;

	for (i = 0; i < JAN_VIEW_MAX; i ++) {
		if (s_aJanView[i].bUse && (s_aJanView[i].Draw.St.dwNpc == dwNpc)) {
			return &s_aJanView[i];
		}
		if (!s_aJanView[i].bUse && (nFree < 0)) {
			nFree = i;
		}
		if ((int)(s_aJanView[nOld].dwRecv - s_aJanView[i].dwRecv) > 0) {
			nOld = i;
		}
	}
	if (!bAlloc) {
		return NULL;
	}
	if (nFree < 0) {
		nFree = nOld;		/* 満杯なら一番古いものを捨てる */
	}
	ZeroMemory (&s_aJanView[nFree], sizeof (JANVIEW));
	s_aJanView[nFree].bUse = TRUE;
	return &s_aJanView[nFree];
}

/* 自分が座っている卓（無ければ NULL） */
static JANVIEW *JanViewMine(void)
{
	int i;

	for (i = 0; i < JAN_VIEW_MAX; i ++) {
		if (s_aJanView[i].bUse && (s_aJanView[i].Draw.St.byKind == JANSTATE_STATE) && (s_aJanView[i].Draw.St.byMySeat < JANJAN_SEATS)) {
			return &s_aJanView[i];
		}
	}
	return NULL;
}

/* SBOじゃんの席に座っている時の画面の基準のマス（卓の中心＝台のマス）。座っていなければ FALSE */
static BOOL JanSeatCameraBase(int *pnX, int *pnY)
{
	JANVIEW *pView;

	if (g_byGameState != GAMESTATE_MOVE) {
		return FALSE;
	}
	pView = JanViewMine ();
	if (pView == NULL) {
		return FALSE;
	}
	*pnX = (pView->Draw.St.nFieldX >> 5) + JANJAN_TABLE_HALF;
	*pnY = (pView->Draw.St.nFieldY >> 5) + JANJAN_TABLE_HALF;
	return TRUE;
}

/* 今できる操作を、操作の行のボタンの並び（ツモ・ロン・そろい・組そろい（選び方ごと）・見送り）にする */
static int JanBuildOps(const CMDPARA_JANSTATE &St, JANOP *pOp)
{
	int n = 0, i, nGumi;

	if (St.byMySeat >= JANJAN_SEATS) {
		return 0;
	}
	if (St.byCanAct & JAN_CAN_TSUMO) {
		pOp[n].byAct = JAN_ACT_TSUMO;	pOp[n].byParam = 0;	n ++;
	}
	if (St.byCanAct & JAN_CAN_RON) {
		pOp[n].byAct = JAN_ACT_RON;		pOp[n].byParam = 0;	n ++;
	}
	if (St.byCanAct & JAN_CAN_SOROI) {
		pOp[n].byAct = JAN_ACT_SOROI;	pOp[n].byParam = 0;	n ++;
	}
	if (St.byCanAct & JAN_CAN_GUMI) {
		nGumi = min ((int)St.byGumiNum, JAN_GUMI_WIRE);
		for (i = 0; i < nGumi; i ++) {		/* 組そろいは選び方ごとに別々のボタン */
			pOp[n].byAct = JAN_ACT_GUMI;	pOp[n].byParam = (BYTE)i;	n ++;
		}
	}
	if (St.byCanAct & JAN_CAN_PASS) {
		pOp[n].byAct = JAN_ACT_PASS;	pOp[n].byParam = 0;	n ++;
	}
	return n;
}

/* 自分が今、牌を捨てる番か */
static BOOL JanCanDiscard(const CMDPARA_JANSTATE &St)
{
	return (St.byKind == JANSTATE_STATE) && (St.byMySeat < JANJAN_SEATS) && (St.byPhase == JANPHASE_PLAY) &&
		(St.byLogicPhase == JANJAN_PHASE_DISCARD) && (St.byTurn == St.byMySeat);
}

/* 状況が変わったか（変わったらカーソルの既定の位置へ戻す） */
static BOOL JanSituationChanged(const CMDPARA_JANSTATE &Old, const CMDPARA_JANSTATE &New)
{
	return (Old.byKind != New.byKind) || (Old.byMySeat != New.byMySeat) || (Old.byPhase != New.byPhase) ||
		(Old.byTurn != New.byTurn) || (Old.byLogicPhase != New.byLogicPhase) || (Old.byCanAct != New.byCanAct) ||
		(Old.byGumiNum != New.byGumiNum) || (Old.byLastSeat != New.byLastSeat) || (Old.byLastTile != New.byLastTile) ||
		(Old.byResult != New.byResult);
}

void RecvDataProcJANSTATE(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_JANSTATE pPara = (PCMDPARA_JANSTATE)pData;
	JANVIEW *pView;
	CMDPARA_JANSTATE Old;
	BOOL bOld, bChanged;
	int i, nOldHand = 0, nHand = 0;

	/* 役表（別の長さの通信。卓の状態を受け取った後で届く。状態がまだ無い卓の役表は覚えない） */
	if ((dwDataSize == sizeof (CMDPARA_JANROLES)) && (((PCMDPARA_JANROLES)pData)->byKind == JANSTATE_ROLES)) {
		PCMDPARA_JANROLES pRoles = (PCMDPARA_JANROLES)pData;
		int nNum = min ((int)pRoles->byRoleNum, JANJAN_ROLE_MAX), nOut = 0, j;

		pView = JanViewFind (pRoles->dwNpc, FALSE);
		if (pView) {
			ZeroMemory (pView->Draw.aRole, sizeof (pView->Draw.aRole));
			for (i = 0; i < nNum; i ++) {
				BOOL bOk = TRUE;
				for (j = 0; j < 3; j ++) {
					if (pRoles->aRole[i].abyTile[j] >= JANJAN_KINDS) {
						bOk = FALSE;		/* 範囲外の絵柄の行は覚えない（描く側が牌の絵の表を越えて読まない） */
					}
				}
				if (!bOk) {
					continue;
				}
				pView->Draw.aRole[nOut] = pRoles->aRole[i];
				pView->Draw.aRole[nOut].szName[JANJAN_ROLE_NAME - 1] = '\0';
				if (pView->Draw.aRole[nOut].byMeld > JANJAN_ROLEMELD_NONE) {
					pView->Draw.aRole[nOut].byMeld = JANJAN_ROLEMELD_ANY;
				}
				nOut ++;
			}
			pView->Draw.byRoleCount = (BYTE)nOut;
			g_bDraw = TRUE;
		}
		return;
	}
	if (dwDataSize != sizeof (CMDPARA_JANSTATE)) {
		return;
	}
	if (pPara->byKind == JANSTATE_NONE) {
		pView = JanViewFind (pPara->dwNpc, FALSE);
		if (pView) {
			pView->bUse = FALSE;
		}
		g_bDraw = TRUE;
		return;
	}
	if (pPara->byKind == JANSTATE_HELP) {
		/* S キーで座れなかった（チケットの台など）時に、役の一覧を開く（開いていれば開いたまま） */
		if (!IsJanHelpOpen () && JanHelpCanOpen ()) {
			JanHelpToggle ();
		}
		return;
	}
	if (pPara->byKind != JANSTATE_STATE) {
		return;
	}
	pView = JanViewFind (pPara->dwNpc, FALSE);
	bOld = (pView != NULL);
	pView = JanViewFind (pPara->dwNpc, TRUE);
	if (bOld) {
		Old = pView->Draw.St;
		if (Old.byMySeat < JANJAN_SEATS) {
			nOldHand = Old.aSeat[Old.byMySeat].byHandNum;
		}
	}
	memcpy (&pView->Draw.St, pData, sizeof (CMDPARA_JANSTATE));
	pView->dwRecv = timeGetTime ();
	if (!bOld) {
		pView->nCallSeat = -1;
	}
	/* 進行中に鳴きの組が増えた席があれば、「○○さん そろい／組そろい」を出す起点にする（見え始めの 1 回目は出さない） */
	if (bOld && (Old.byPhase == JANPHASE_PLAY) && (pPara->byPhase == JANPHASE_PLAY)) {
		for (i = 0; i < JANJAN_SEATS; i ++) {
			int nNew = min ((int)pPara->aSeat[i].byMeldNum, JAN_MELD_WIRE);
			if ((nNew > (int)Old.aSeat[i].byMeldNum) && (nNew > 0)) {
				pView->nCallSeat = i;
				pView->nCallKind = pPara->aSeat[i].aMeld[nNew - 1].byKind;
				pView->dwCallTime = pView->dwRecv;
			}
		}
	}
	for (i = 0; i < JANJAN_SEATS; i ++) {
		pView->Draw.St.aSeat[i].szName[JAN_NAME_LEN - 1] = '\0';
		/* 席名はサーバーが UTF-8 で送ってくる。ゲーム内の文字列も UTF-8 なのでそのまま使う（変換すると全角が文字化けする） */
		memcpy (pView->Draw.aszName[i], pView->Draw.St.aSeat[i].szName, JAN_NAME_LEN);
		pView->Draw.aszName[i][JAN_NAME_LEN] = '\0';
	}
	/* 手牌・組・捨て牌の枚数は、欄の大きさを超えないようにしておく（描く側が欄を越えて読まない） */
	for (i = 0; i < JANJAN_SEATS; i ++) {
		JANSEATWIRE &Seat = pView->Draw.St.aSeat[i];
		Seat.byHandNum = (BYTE)min ((int)Seat.byHandNum, JAN_HAND_WIRE);
		Seat.byMeldNum = (BYTE)min ((int)Seat.byMeldNum, JAN_MELD_WIRE);
		Seat.byRiverNum = (BYTE)min ((int)Seat.byRiverNum, JAN_RIVER_WIRE);
	}
	pView->Draw.St.byGumiNum = (BYTE)min ((int)pView->Draw.St.byGumiNum, JAN_GUMI_WIRE);

	/* カーソル：状況が変わった時だけ既定の位置へ。待ちの長さは、状況が変わった時の最初の値を覚える */
	pView->Draw.nOpNum = JanBuildOps (pView->Draw.St, pView->Draw.aOp);
	bChanged = !bOld || JanSituationChanged (Old, pView->Draw.St);
	if (pView->Draw.St.byMySeat < JANJAN_SEATS) {
		nHand = pView->Draw.St.aSeat[pView->Draw.St.byMySeat].byHandNum;
	}
	if (bChanged) {
		pView->Draw.nOpSel = 0;
		/* 自分の捨てる番は手牌の行、他人の捨て牌への申し出待ちは操作の行が既定 */
		pView->Draw.nFocus = ((pView->Draw.nOpNum > 0) && !JanCanDiscard (pView->Draw.St)) ? 1 : 0;
		pView->dwLimitMax = pView->Draw.St.dwLimitMs;
	} else if (pView->Draw.St.dwLimitMs > pView->dwLimitMax) {
		pView->dwLimitMax = pView->Draw.St.dwLimitMs;
	}
	if (pView->Draw.nOpNum <= 0) {
		pView->Draw.nFocus = 0;
	}
	pView->Draw.nOpSel = max (0, min (pView->Draw.nOpSel, pView->Draw.nOpNum - 1));
	/* 引いた牌（最後）が増えた時は、そこへカーソルを置く。それ以外は今の位置を保つ */
	if (!bOld || (nHand > nOldHand)) {
		pView->Draw.nCursor = max (0, nHand - 1);
	}
	pView->Draw.nCursor = max (0, min (pView->Draw.nCursor, nHand - 1));
	g_bDraw = TRUE;
}

/* 役の一覧（遊び方）に出す役表。座っている卓を先に、なければ見えている卓のうち役表のある最初のもの */
int GetJanHelpRoles(JANJANROLE *pOut)
{
	JANVIEW *pView = JanViewMine ();
	int i;

	if ((pView == NULL) || (pView->Draw.byRoleCount == 0)) {
		pView = NULL;
		for (i = 0; i < JAN_VIEW_MAX; i ++) {
			if (s_aJanView[i].bUse && (s_aJanView[i].Draw.byRoleCount > 0)) {
				pView = &s_aJanView[i];
				break;
			}
		}
	}
	if (pView == NULL) {
		return 0;
	}
	memcpy (pOut, pView->Draw.aRole, sizeof (JANJANROLE) * JANJAN_ROLE_MAX);
	return pView->Draw.byRoleCount;
}

/* 席に座っているか（座っている間は歩かず、キーはゲーム側へ送る） */
BOOL IsJanSeated(void)
{
	if (g_byGameState != GAMESTATE_MOVE) {
		return FALSE;
	}
	return JanViewMine () != NULL;
}

/* 役の一覧（遊び方）を開いているか。開ける間（座っている・近くに卓の状態がある）だけ TRUE。
   開いている間はキーをここで受け、歩かず打牌もしない（手番のゲージは進み、下の別枠にそのまま見える） */
static BOOL s_bJanHelp = FALSE;
BOOL JanHelpCanOpen(void)
{
	int i;

	if (g_byGameState != GAMESTATE_MOVE) {
		return FALSE;
	}
	for (i = 0; i < JAN_VIEW_MAX; i ++) {
		if (s_aJanView[i].bUse && (s_aJanView[i].Draw.St.byKind == JANSTATE_STATE)) {
			return TRUE;
		}
	}
	return FALSE;
}
BOOL IsJanHelpOpen(void)
{
	if (s_bJanHelp && !JanHelpCanOpen ()) {
		s_bJanHelp = FALSE;
	}
	return s_bJanHelp;
}
void JanHelpToggle(void)
{
	s_bJanHelp = (!s_bJanHelp && JanHelpCanOpen ()) ? TRUE : FALSE;
	g_bDraw = TRUE;
}

/* 重ね描きする状態を取得（nIdx は 0〜JAN_VIEW_MAX-1。見えている卓だけ TRUE） */
BOOL GetJanState(int nIdx, JANDRAW *pOut)
{
	JANVIEW *pView;
	DWORD dwNow = timeGetTime ();

	if ((nIdx < 0) || (nIdx >= JAN_VIEW_MAX)) {
		return FALSE;
	}
	pView = &s_aJanView[nIdx];
	if (!pView->bUse || (g_byGameState != GAMESTATE_MOVE)) {
		return FALSE;
	}
	*pOut = pView->Draw;
	pOut->bCanDiscard = JanCanDiscard (pView->Draw.St);
	pOut->nLeftMs = 0;
	pOut->nLimitMax = (int)pView->dwLimitMax;
	/* 演出の経過：サーバーの残り（dwLimitMs）を受信時刻から減らして、演出の長さから引く。残りが無ければ演出は終わっている */
	pOut->nStageMs = 0;
	if ((pView->Draw.St.byPhase == JANPHASE_DEAL) || (pView->Draw.St.byPhase == JANPHASE_OVER)) {
		int nTotal = (pView->Draw.St.byPhase == JANPHASE_DEAL) ? JANJAN_DEAL_MS : JANJAN_OVER_MS;
		int nLeft = max (0, (int)pView->Draw.St.dwLimitMs - (int)(dwNow - pView->dwRecv));
		pOut->nStageMs = max (0, min (nTotal, nTotal - nLeft));
		g_bDraw = TRUE;		/* めくる・宣言の演出を描き続ける */
	}
	pOut->nCallSeat = -1;
	pOut->nCallKind = 0;
	pOut->nCallMs = 0;
	if ((pView->nCallSeat >= 0) && ((int)(dwNow - pView->dwCallTime) < JAN_CALL_SHOW_MS) && (pView->Draw.St.byPhase == JANPHASE_PLAY)) {
		pOut->nCallSeat = pView->nCallSeat;
		pOut->nCallKind = pView->nCallKind;
		pOut->nCallMs = (int)(dwNow - pView->dwCallTime);
		g_bDraw = TRUE;
	}
	if (pView->Draw.St.dwLimitMs > 0) {
		int nElapsed = (int)(dwNow - pView->dwRecv);
		pOut->nLeftMs = max (0, (int)pView->Draw.St.dwLimitMs - nElapsed);
		g_bDraw = TRUE;		/* 残り時間を減らして描き続ける */
	}
	return TRUE;
}

/* 座っている本人の操作。左右＝手牌（操作の行にいる時は操作）のカーソル、上＝手牌の行と操作の行を行き来、
   下＝手牌の行へ、決定＝牌を捨てる／選んだ操作をする、席を立つ。カーソルを動かすだけならサーバーへは送らない */
void JanKeyInput(int nKey)
{
	JANVIEW *pView = JanViewMine ();
	JANDRAW *pD;
	int nHand;

	if (pView == NULL) {
		return;
	}
	pD = &pView->Draw;
	nHand = pD->St.aSeat[pD->St.byMySeat].byHandNum;
	switch (nKey) {
	case JANKEY_LEFT:
	case JANKEY_RIGHT:
		{
			int nDir = (nKey == JANKEY_LEFT) ? -1 : 1;
			if (pD->nFocus == 1) {
				pD->nOpSel = max (0, min (pD->nOpSel + nDir, pD->nOpNum - 1));
			} else {
				pD->nCursor = max (0, min (pD->nCursor + nDir, nHand - 1));
			}
		}
		break;
	case JANKEY_UP:
		if (pD->nOpNum > 0) {
			pD->nFocus = 1 - pD->nFocus;
		}
		break;
	case JANKEY_DOWN:
		pD->nFocus = 0;
		break;
	case JANKEY_DECIDE:
		if ((pD->St.byPhase == JANPHASE_RECRUIT) && (pD->St.byCanAct & JAN_CAN_START)) {
			SendCmdJANKEY (JAN_ACT_START, 0);		/* 募集中の開始役：待たずに開始 */
		} else if ((pD->nFocus == 1) && (pD->nOpNum > 0)) {
			SendCmdJANKEY (pD->aOp[pD->nOpSel].byAct, pD->aOp[pD->nOpSel].byParam);
		} else if (JanCanDiscard (pD->St) && (pD->nCursor >= 0) && (pD->nCursor < nHand)) {
			BYTE byTile = pD->St.aSeat[pD->St.byMySeat].abyHand[pD->nCursor];
			if (byTile < JANJAN_KINDS) {
				SendCmdJANKEY (JAN_ACT_DISCARD, byTile);
			}
		}
		break;
	case JANKEY_LEAVE:
		SendCmdJANKEY (JAN_ACT_LEAVE, 0);
		break;
	}
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：RecvDataProcSubGameBOMB_TIME										 */
/* 内容：受信データ処理(残り時間)											 */
/* 日付：2003/12/20															 */
/* ========================================================================= */
void RecvDataProcSubGameBOMB_TIME(BYTE *pData, DWORD dwDataSize)
{
	PSUBCMDPARA_DATA1 pRecv = (PSUBCMDPARA_DATA1)pData;
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	PSUBGAMECLIENT_BOMBINFO pInfo;

	/* 爆弾ゲームに参加中？ */
	if (pChar->abySubStatus[0] != SUBGAMEID_BOMB) {
		return;
	}

	/* 情報が無い？ */
	if (g_pSubGameInfoPlay == NULL) {
		g_pSubGameInfoPlay = new SUBGAMEINFO;
		ZeroMemory (g_pSubGameInfoPlay, sizeof (SUBGAMEINFO));

		int nSize = sizeof (SUBGAMECLIENT_BOMBINFO);
		g_pSubGameInfoPlay->pInfo = new BYTE[nSize];
		ZeroMemory (g_pSubGameInfoPlay->pInfo, nSize);
		g_pSubGameInfoPlay->byType = SUBGAMEID_BOMB;
		pInfo = (PSUBGAMECLIENT_BOMBINFO)g_pSubGameInfoPlay->pInfo;
		pInfo->dwTblIDGameMaster = -1;
		pInfo->byMaxBomb = 1;
		pInfo->byMaxFire = 3;

		if (GetWindowID (g_dwMsgIDSubGame) < 0) {
			g_WndInfo.Add (MakeWindowSUBGAME_BOMBINFO ());
		}

	} else {
		pInfo = (PSUBGAMECLIENT_BOMBINFO)g_pSubGameInfoPlay->pInfo;
	}

	pInfo->byGameTimeNow = pRecv->byData;
	int i = GetWindowID (g_dwMsgIDSubGame);
	if (i >= 0) {
		g_WndInfo[i]->dwTimeDrawStart = 0;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcSubGameBOMB_INFO										 */
/* 内容：受信データ処理(設定)												 */
/* 日付：2003/12/21															 */
/* ========================================================================= */
void RecvDataProcSubGameBOMB_INFO(BYTE *pData, DWORD dwDataSize)
{
	PSUBCMDPARA_BOMBINFO pRecv = (PSUBCMDPARA_BOMBINFO)pData;
	PSUBGAMECLIENT_BOMBINFO pBomb;

	/* 情報が無い？ */
	if (g_pSubGameInfoPlay == NULL) {
		g_pSubGameInfoPlay = new SUBGAMEINFO;
		ZeroMemory (g_pSubGameInfoPlay, sizeof (SUBGAMEINFO));

		int nSize = sizeof (SUBGAMECLIENT_BOMBINFO);
		g_pSubGameInfoPlay->pInfo = new BYTE[nSize];
		ZeroMemory (g_pSubGameInfoPlay->pInfo, nSize);
		g_pSubGameInfoPlay->byType = SUBGAMEID_BOMB;
	}
	pBomb = (PSUBGAMECLIENT_BOMBINFO)g_pSubGameInfoPlay->pInfo;
	pBomb->byGameTime = pRecv->byGameTime;
	pBomb->byMaxBomb = pRecv->byMaxBomb;
	pBomb->byMaxFire = pRecv->byMaxFire;
	pBomb->byFlgGameNow = pRecv->byFlgGameNow;
	pBomb->byFlgUseBlock = pRecv->byFlgUseBlock;
	pBomb->byFlgUseItem = pRecv->byFlgUseItem;
	pBomb->byFlgProgress = pRecv->byFlgProgress;
	pBomb->dwTblIDGameMaster = pRecv->dwTblIDGameMaster;
	/* マスターの名前（古いサーバーからは届かないので大きさを見る） */
	ZeroMemory (pBomb->szGameMasterName, sizeof (pBomb->szGameMasterName));
	if ((pRecv->dwTblIDGameMaster != (DWORD)-1) && (dwDataSize >= sizeof (SUBCMDPARA_BOMBINFO))) {
		strncpy (pBomb->szGameMasterName, pRecv->szGameMasterName, MAX_CHARNAMEBUF - 1);
	}
	int i = GetWindowID (g_dwMsgIDSubGame);
	if (i >= 0) {
		g_WndInfo[i]->dwTimeDrawStart = 0;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcSubGameBOMB_STOP										 */
/* 内容：受信データ処理(試合中止)											 */
/* 日付：2003/12/21															 */
/* ========================================================================= */
void RecvDataProcSubGameBOMB_STOP(BYTE *pData, DWORD dwDataSize)
{
	PSUBCMDPARA_DATA1 pRecv = (PSUBCMDPARA_DATA1)pData;
	int nNo;

	nNo = GetWindowID (g_dwMsgIDSubGame);
	if (nNo >= 0) {
		EraseWindow (g_WndInfo[nNo]);
	}
	nNo = GetWindowID (g_dwMsgIDCommand);
	if (nNo >= 0) {
		EraseWindow (g_WndInfo[nNo]);
	}
	if (g_pSubGameInfoPlay) {
		SAFE_DELETE_ARRAY (g_pSubGameInfoPlay->pInfo);
	}
	SAFE_DELETE (g_pSubGameInfoPlay);
}

/* ========================================================================= */
/* 関数名：RecvDataProcSubGameBOMB_SETBOMB									 */
/* 内容：受信データ処理(爆弾設置)											 */
/* 日付：2004/04/11															 */
/* ========================================================================= */
void RecvDataProcSubGameBOMB_SETBOMB(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_BOMBSETBOMB pRecv = (PCMDPARA_BOMBSETBOMB)pData;
	PCHARINFO pCharDst, pMyChar = g_aCharInfo[g_nMyCharID];

	pCharDst = new CHARINFO;
	ZeroMemory ((PBYTE)pCharDst, sizeof (CHARINFO));
	pCharDst->dwTargetTblID3 = -1;

	pCharDst->pID = pRecv->pID;
	pCharDst->dwTblID = pRecv->dwTblID;
	pCharDst->byNpcType = pRecv->byNpcType;
	pCharDst->dwMapID = pMyChar->dwMapID;
	pCharDst->dwX = pRecv->dwX;
	pCharDst->dwY = pRecv->dwY;
	pCharDst->byGameState = GAMESTATE_NPC;
	g_aCharInfo.Add (pCharDst);

	RenewCharPosInfo ();
	if (g_pMapInfo->pdwMapChar) {
		if ((pCharDst->dwX < (DWORD)g_pMapInfo->nCX) && (pCharDst->dwY < (DWORD)g_pMapInfo->nCY)) {
			g_pMapInfo->pdwMapChar[g_pMapInfo->nCX * pCharDst->dwY + pCharDst->dwX] ++;
		}
	}
}



/* ========================================================================= */
/* 関数名：RecvDataProcSubGameWAR_CHGSTATE									 */
/* 内容：受信データ処理(戦場ゲーム：状態遷移)								 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void RecvDataProcSubGameWAR_CHGSTATE(BYTE *pData, DWORD dwDataSize)
{
	PSUBCMDPARA_DATA1 pRecv;
	PCHARINFO pChar;
	PSUBSTATUS_WAR pSubStatus;

	pRecv = (PSUBCMDPARA_DATA1)pData;
	pChar = g_aCharInfo[g_nMyCharID];
	pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

	pSubStatus->byState = pRecv->byData;

	switch (pSubStatus->byState) {
	case SUBGAME_WAR_STATE_INIT:			/* 初期化 */
		AllEraseWindow ();
		ZeroMemory (pSubStatus, sizeof (SUBSTATUS_WAR));
		SAFE_DELETE (g_pWarInfo);
		SAFE_DELETE (g_pWarMagicTarget);
		break;

	case SUBGAME_WAR_STATE_TURN:			/* 行動選択 */
		SAFE_DELETE (g_pWarInfo);
		SAFE_DELETE (g_pWarMagicTarget);
		g_pWarInfo = new SUBGAMECLIENT_WARINFO;
		ZeroMemory (g_pWarInfo, sizeof (SUBGAMECLIENT_WARINFO));
		g_pWarInfo->byMove = 2;
		break;

	case SUBGAME_WAR_STATE_TURNCONTINUE:	/* 行動選択続行 */
		pSubStatus->byState = SUBGAME_WAR_STATE_TURN;
		break;

	case SUBGAME_WAR_STATE_SELECTDIFENCE:	/* 防御行動選択 */
		break;
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcSubGameWAR_SELECTTURN								 */
/* 内容：受信データ処理(戦場ゲーム：順番選択)								 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void RecvDataProcSubGameWAR_SELECTTURN(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_WARSELECTTURN pRecv;
	int i, nCount;
	PWNDINFO pWnd;

	pRecv = (PCMDPARA_WARSELECTTURN)pData;

	SAFE_DELETE (g_pWarSelectTurn);
	g_pWarSelectTurn = new CMDPARA_WARSELECTTURN;
	ZeroMemory (g_pWarSelectTurn, sizeof (CMDPARA_WARSELECTTURN));
	/* 名前は可変長で届くので構造体に戻す */
	SboPackGetWARSELECTTURN (g_pWarSelectTurn, (PBYTE)pRecv, NULL);

	nCount = g_WndInfo.GetSize ();
	for (i = 0; i < nCount; i ++) {
		pWnd = (PWNDINFO)g_WndInfo[i];
		if (pWnd->nType == WNDTYPE_SUBWAR_SELECTTURN) {
			pWnd->dwTimeDrawStart = 0;
		}
	}
}

/* ========================================================================= */
/* 関数名：RecvDataProcSubGameWAR_MAGIC_TARGET								 */
/* 内容：受信データ処理(戦場ゲーム：魔法対象者一覧)							 */
/* 日付：2004/08/15															 */
/* ========================================================================= */
void RecvDataProcSubGameWAR_MAGIC_TARGET(BYTE *pData, DWORD dwDataSize)
{
	PCMDPARA_WARSELECTMAGICTARGET pRecv;
	PWNDINFO pWnd, pWndTmp, pWndNew;
	PCHARINFO pChar;
	PSUBSTATUS_WAR pSubStatus;

	pRecv = (PCMDPARA_WARSELECTMAGICTARGET)pData;
	pChar = g_aCharInfo[g_nMyCharID];
	pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

	SAFE_DELETE (g_pWarMagicTarget);
	g_pWarMagicTarget = new CMDPARA_WARSELECTMAGICTARGET;
	ZeroMemory (g_pWarMagicTarget, sizeof (CMDPARA_WARSELECTMAGICTARGET));
	/* 名前は可変長で届くので構造体に戻す */
	SboPackGetWARSELECTMAGICTARGET (g_pWarMagicTarget, (PBYTE)pRecv, NULL);

	pWnd = (PWNDINFO)g_WndInfo[GetWindowID (g_dwActiveMsgID)];
	pWndTmp = (PWNDINFO)pWnd->pChild;
	EraseWindow (pWndTmp);

	pWndNew = MakeWindowSUBWAR_TURN_MAGIC_TARGET ();
	pWndNew->pParent = pWnd;
	pWnd->pChild = pWndNew;
	g_WndInfo.Add (pWndNew);
	g_dwActiveMsgID = pWndNew->dwID;

	pSubStatus->byState = SUBGAME_WAR_STATE_TURN;
}


/* ========================================================================= */
/* 関数名：RecvDataProcSubGameSUGOROKU_CHGSTATE								 */
/* 内容：受信データ処理(すごろく：状態遷移)									 */
/* 日付：2004/12/23															 */
/* ========================================================================= */
void RecvDataProcSubGameSUGOROKU_CHGSTATE(BYTE *pData, DWORD dwDataSize)
{
	PSUBCMDPARA_DATA1 pRecv;
	PCHARINFO pChar;
	PSUBSTATUS_SUGOROKU pSubStatus;

	pRecv = (PSUBCMDPARA_DATA1)pData;
	pChar = g_aCharInfo[g_nMyCharID];
	pSubStatus = (PSUBSTATUS_SUGOROKU)pChar->abySubStatus;

	pSubStatus->byState = pRecv->byData;

	switch (pSubStatus->byState) {
	case SUBGAME_SUGOROKU_STATE_INIT:		/* 初期化 */
		ZeroMemory (pSubStatus, sizeof (SUBSTATUS_SUGOROKU));
		break;

	case SUBGAME_SUGOROKU_STATE_COMMAND:	/* 行動選択 */
		break;
	}
}


/* ========================================================================= */
/* 関数名：	RecvDataProcMAIN_CHAR_STATEINFO									 */
/* 内容：	受信データ処理(キャラ系:状態通知)								 */
/* 日付：	2006/07/26														 */
/* ========================================================================= */

void RecvDataProcMAIN_CHAR_STATEINFO(PBYTE pData, DWORD dwDataSize)
{
	CCHAR_STATEINFO Packet;

	Packet.Set (pData);
}


/* ========================================================================= */
/* 関数名：	RecvDataProcMAIN_CHAR_TAIL										 */
/* 内容：	受信データ処理(キャラ系:ついていく要求)							 */
/* 日付：	2006/08/06														 */
/* ========================================================================= */

void RecvDataProcMAIN_CHAR_TAIL(PBYTE pData, DWORD dwDataSize)
{
	char szTmp[256];
	int nNo;
	PCHARINFO pChar, pCharTarget;
	CCHAR_TAIL Packet;

	ZeroMemory (szTmp, sizeof (szTmp));

	pChar		= g_aCharInfo[g_nMyCharID];
	pCharTarget	= NULL;

	Packet.Set (pData);

	if (Packet.m_dwTailTblID != -1) {
		nNo = GetCharNo2 (Packet.m_dwTailTblID);
		if (nNo != -1) {
			pCharTarget = g_aCharInfo[nNo];
		}
	}

	switch (Packet.m_dwResult) {
	case CHAR_TAIL_BACK:		/* ○○がついてきます */
		if (pCharTarget == NULL) {
			break;
		}
		/* つなぎ直し（傭兵が列を抜けた等）の時はメッセージを出さない */
		if (pChar->dwTailBackTblID == -1) {
			wsprintf (szTmp, "%sがついてきます。", pCharTarget->szName);
		}
		pChar->dwTailBackTblID = pCharTarget->dwTblID;
		break;
	case CHAR_TAIL_ON:			/* ○○についていきます */
		if (pCharTarget == NULL) {
			break;
		}
		/* つなぎ直し（前の傭兵が列を抜けた等）の時はメッセージを出さない。
		   自分から Z でついていった時は、送る時に「とりあえずついていっている」
		   ことにして相手の番号を入れているので、同じ番号ならメッセージを出す */
		if ((pChar->dwTailTblID == -1) || (pChar->dwTailTblID == pCharTarget->dwTblID)) {
			wsprintf (szTmp, "%sについていきます。", pCharTarget->szName);
		}
		pChar->dwTailTblID = pCharTarget->dwTblID;
		break;
	case CHAR_TAIL_OFF:			/* ついていくのを解除しました */
		pChar->dwTailTblID = -1;
		wsprintf (szTmp, "ついていくのを解除しました。");
		break;
	case CHAR_TAIL_OFF2:		/* ついていくのが解除されました */
		pChar->dwTailTblID = -1;
		wsprintf (szTmp, "ついていくのが解除されました。");
		break;
	case CHAR_TAIL_NG:			/* ○○は最後尾ではありません */
		pChar->dwTailTblID = -1;
		if (pCharTarget == NULL) {
			break;
		}
		wsprintf (szTmp, "%sは最後尾ではありません。", pCharTarget->szName);
		break;
	case CHAR_TAIL_NG2:			/* ○○にはついていけません */
		pChar->dwTailTblID = -1;
		if (pCharTarget == NULL) {
			break;
		}
		wsprintf (szTmp, "%sにはついていけません。", pCharTarget->szName);
		break;
	case CHAR_TAIL_BATTLE:		/* 戦闘のため、一時的に列を離れます */
		pChar->dwTailTblID = -1;
		wsprintf (szTmp, "戦闘のため、一時的に列を離れます。");
		break;
	case CHAR_TAIL_BACKOFF:		/* 後ろの人が列を離れた（後ろが空になっただけ） */
		pChar->dwTailBackTblID = -1;
		break;
	case CHAR_TAIL_RETURN:		/* 列に戻りました */
		if (pCharTarget == NULL) {
			break;
		}
		pChar->dwTailTblID = pCharTarget->dwTblID;
		wsprintf (szTmp, "列に戻りました。");
		break;
	case CHAR_TAIL_CHASE:		/* ○○を追いかけています（列に戻る途中。動かさず、サーバーが歩かせる） */
		if (pCharTarget == NULL) {
			break;
		}
		/* 追いかける相手が変わった時だけメッセージを出す */
		if (pChar->dwTailTblID != pCharTarget->dwTblID) {
			wsprintf (szTmp, "%sを追いかけています。", pCharTarget->szName);
		}
		pChar->dwTailTblID = pCharTarget->dwTblID;
		break;
	case CHAR_TAIL_NG3:			/* ○○の列は戦闘でばらけているので、今はついていけません */
		pChar->dwTailTblID = -1;
		if (pCharTarget == NULL) {
			break;
		}
		wsprintf (szTmp, "%sの列は戦闘でばらけているので、今はついていけません。", pCharTarget->szName);
		break;
	case CHAR_TAIL_CHASEEND:	/* 追いかけるのをやめた（自分で動けるように戻すだけ） */
		pChar->dwTailTblID = -1;
		break;
	}

	if (strlen (szTmp) > 0) {
		AddSysMsg (szTmp, RGB (255, 255, 255));
	}
}

/* ========================================================================= */
/* 取引所（商人ギルドの出張所）の受信処理                                    */
/* 一覧が届いたら、頼んだ画面（買う・自分の出品・売上）に切り替える。          */
/* 結果が届いたら、結果の台詞を出す。買う・引き取りは一覧を取り直す。          */
/* 結果の後に CMD_CHARITEM・所持金の更新が続けて届く（ここでは触らない）。    */
/* ========================================================================= */

/* ========================================================================= */
/* 関数名：MarketResultText													 */
/* 内容：取引所：結果のコード(byResult)に合わせた台詞を作る（@2 は付けない）	 */
/* ========================================================================= */
static void MarketResultText(BYTE byCmd, PCMDPARA_MARKET pPara, char *pszDst, int nDstSize)
{
	char szTmp[512];
	LPCSTR pszName = MarketItemName (pPara->wItemID);

	switch (pPara->byResult) {
	case MARKETRES_OK:
		switch (byCmd) {
		case CMD_MARKETPUT:
			wsprintf (szTmp, "＊｢%sを%dゴールドで@1　 お預かりしました。@1　 売れたら手取り%dゴールドです。",
					pszName, (int)pPara->dwPrice, (int)pPara->dwGold);
			break;
		case CMD_MARKETBUY:
			wsprintf (szTmp, "＊｢%sを%dゴールドで@1　 お買い上げ、ありがとうございます。", pszName, (int)pPara->dwPrice);
			break;
		case CMD_MARKETTAKEBACK:
			wsprintf (szTmp, "＊｢%sをお返ししました。", pszName);
			break;
		default:	/* 売上の受け取り */
			if (pPara->dwPrice > 0) {
				wsprintf (szTmp, "＊｢%dゴールドをお渡ししました。@1　 残りの%dゴールドは、@1　 このまま預かっておきます。", (int)pPara->dwGold, (int)pPara->dwPrice);
			} else {
				wsprintf (szTmp, "＊｢%dゴールドをお渡ししました。", (int)pPara->dwGold);
			}
			break;
		}
		break;

	case MARKETRES_NOGOLD:
		lstrcpy (szTmp, "＊｢所持金が足りないようですね。");
		break;
	case MARKETRES_ITEMFULL:
		lstrcpy (szTmp, "＊｢持ち物がいっぱいです。@1　 整理してからお越しください。");
		break;
	case MARKETRES_GONE:
		if (byCmd == CMD_MARKETBUY) {
			lstrcpy (szTmp, "＊｢その品は、もう売れてしまったか、@1　 値段が変わったようです。");
		} else {
			lstrcpy (szTmp, "＊｢その出品は、もうありません。");
		}
		break;
	case MARKETRES_LIMIT:
		wsprintf (szTmp, "＊｢出品は%d件までです。@1　 （期限切れの品も数えます）@1　 引き取ってからお越しください。", MARKET_MAXPUT);
		break;
	case MARKETRES_NGITEM:
		lstrcpy (szTmp, "＊｢その品はお預かりできません。@1　 （装備中・取り引きできない品・@1　 依頼の品）");
		break;
	case MARKETRES_PRICE:
		wsprintf (szTmp, "＊｢その値段では出せません。@1　 %dゴールド以上、%dゴールド以下で@1　 お願いします。",
				(int)MarketPriceMin (pPara->wItemID), MARKET_PRICEMAX);
		break;
	case MARKETRES_OWN:
		lstrcpy (szTmp, "＊｢ご自分の出品はお買いになれません。");
		break;
	case MARKETRES_GOLDMAX:
		lstrcpy (szTmp, "＊｢これ以上お金を持てません。@1　 使ってからお越しください。");
		break;
	case MARKETRES_NOGOLDSALE:
		lstrcpy (szTmp, "＊｢売上はありません。");
		break;
	case MARKETRES_FAR:
		lstrcpy (szTmp, "＊｢もう少し近くへお越しください。");
		break;
	default:
		lstrcpy (szTmp, "＊｢うまくいきませんでした。");
		break;
	}
	lstrcpyn (pszDst, szTmp, nDstSize);
}

/* ========================================================================= */
/* 関数名：MarketOnResult													 */
/* 内容：取引所：結果を受け取った時の共通処理								 */
/*       出品・売上の受け取りは、結果の台詞とともにメニューへ戻る。			 */
/*       買う・引き取りは、台詞をとっておいて一覧を取り直す（一覧に台詞を付ける）*/
/* ========================================================================= */
static void MarketOnResult(BYTE byCmd, PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_MARKET pPara = (PCMDPARA_MARKET)pData;
	char szTmp[640], szResult[384];

	if (dwDataSize < sizeof (CMDPARA_MARKET)) {
		return;
	}
	/* 受付を閉じた後に届いた結果は、台詞を出さない */
	if (!MarketIsOpen ()) {
		return;
	}
	g_nMarketWait = MARKETWAIT_NONE;
	MarketResultText (byCmd, pPara, szResult, sizeof (szResult));

	/* 買う・引き取り：近くにいない時以外は、一覧を取り直す */
	if (((byCmd == CMD_MARKETBUY) || (byCmd == CMD_MARKETTAKEBACK)) && (pPara->byResult != MARKETRES_FAR)) {
		lstrcpyn (g_szMarketResult, szResult, sizeof (g_szMarketResult));
		SendCmdMARKET (CMD_MARKETLIST, (byCmd == CMD_MARKETBUY) ? MARKETLIST_BUY : MARKETLIST_MINE, 0, 0, 0, 0);
		g_nMarketWait = (byCmd == CMD_MARKETBUY) ? MARKETWAIT_BUYLIST : MARKETWAIT_MINELIST;
		g_dwMarketWaitTime = timeGetTime ();
		return;
	}

	wsprintf (szTmp, "%s@1　 他に御用は？@2", szResult);
	MarketShowMenu (szTmp);
}

/* ========================================================================= */
/* 関数名：RecvDataProcMARKETLIST											 */
/* 内容：受信データ処理(取引所の一覧)										 */
/*       頼んだ画面（買う・自分の出品・売上）に切り替える。頼んでいない一覧は捨てる */
/* ========================================================================= */
void RecvDataProcMARKETLIST(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_MARKETLIST pPara = (PCMDPARA_MARKETLIST)pData;
	int i, nCount, nKind;
	char szTmp[256];

	if (dwDataSize < offsetof (CMDPARA_MARKETLIST, aEntry)) {
		return;
	}
	if (!MarketIsOpen ()) {
		return;
	}
	/* 頼んだ種類の一覧か */
	nKind = (g_nMarketWait == MARKETWAIT_BUYLIST) ? MARKETLIST_BUY : MARKETLIST_MINE;
	if (((g_nMarketWait != MARKETWAIT_BUYLIST) && (g_nMarketWait != MARKETWAIT_MINELIST) && (g_nMarketWait != MARKETWAIT_SALE)) ||
		(pPara->byType != nKind)) {
		return;
	}

	/* 届いた件数ぶんだけ写す（サイズ不足・多すぎる件数は切る） */
	nCount = min ((int)pPara->byCount, MARKET_LISTMAX);
	nCount = min (nCount, (int)((dwDataSize - offsetof (CMDPARA_MARKETLIST, aEntry)) / sizeof (MARKETENTRY)));
	ZeroMemory (&g_MarketList, sizeof (g_MarketList));
	g_MarketList.byCmd		= pPara->byCmd;
	g_MarketList.byType		= pPara->byType;
	g_MarketList.byCount	= (BYTE)nCount;
	g_MarketList.dwTblID	= pPara->dwTblID;
	g_MarketList.dwSale		= pPara->dwSale;
	for (i = 0; i < nCount; i ++) {
		CopyMemory (&g_MarketList.aEntry[i], &pPara->aEntry[i], sizeof (MARKETENTRY));
		g_MarketList.aEntry[i].szSeller[MAX_CHARNAMEBUF - 1] = 0;
	}

	if (g_nMarketWait == MARKETWAIT_SALE) {
		/* 売上：額を見せて確認 */
		g_nMarketWait = MARKETWAIT_NONE;
		if (g_MarketList.dwSale == 0) {
			MarketShowMenu ("＊｢売上はありません。@1　 他に御用は？@2");
			return;
		}
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		if (pChar->dwGold + g_MarketList.dwSale > MARKET_PRICEMAX) {
			wsprintf (szTmp, "＊｢%dゴールドを受け取りますか？@1　 （持ちきれない分は残しておきます）@2", (int)g_MarketList.dwSale);
		} else {
			wsprintf (szTmp, "＊｢%dゴールドを受け取りますか？@2", (int)g_MarketList.dwSale);
		}
		MarketShowConf (MARKETCONF_GOLDGET, szTmp);
		return;
	}
	g_nMarketWait = MARKETWAIT_NONE;
	MarketShowList (nKind, 0);
}

/* 出品した結果 */
void RecvDataProcMARKETPUT(PBYTE pData, DWORD dwDataSize)
{
	MarketOnResult (CMD_MARKETPUT, pData, dwDataSize);
}

/* 買った結果 */
void RecvDataProcMARKETBUY(PBYTE pData, DWORD dwDataSize)
{
	MarketOnResult (CMD_MARKETBUY, pData, dwDataSize);
}

/* 出品を引き取った結果 */
void RecvDataProcMARKETTAKEBACK(PBYTE pData, DWORD dwDataSize)
{
	MarketOnResult (CMD_MARKETTAKEBACK, pData, dwDataSize);
}

/* 売上を受け取った結果 */
void RecvDataProcMARKETGOLDGET(PBYTE pData, DWORD dwDataSize)
{
	MarketOnResult (CMD_MARKETGOLDGET, pData, dwDataSize);
}

/* ========================================================================= */
/* リサイクルボックス（おすそわけの共有の箱）の受信処理                       */
/* 中身が届いたら、頼んだ画面（話しかけた時のメニュー・「もらう」の一覧）に切り替える。*/
/* 結果が届いたら、結果の台詞を出す。もらった時は中身を取り直す。              */
/* 結果の後に CMD_CHARITEM の更新が続けて届く（ここでは触らない）。           */
/* ========================================================================= */

/* ========================================================================= */
/* 関数名：RecycleResultText												 */
/* 内容：リサイクルボックス：結果のコード(byResult)に合わせた台詞を作る		 */
/* ========================================================================= */
static void RecycleResultText(BYTE byCmd, PCMDPARA_RECYCLE pPara, char *pszDst, int nDstSize)
{
	char szTmp[512];
	LPCSTR pszName = MarketItemName (pPara->wItemID);

	switch (pPara->byResult) {
	case RECYCLERES_OK:
		if (byCmd == CMD_RECYCLEPUT) {
			wsprintf (szTmp, "%sを%d個入れました。@1　 ありがとう。", pszName, (int)pPara->byCount);
		} else {
			wsprintf (szTmp, "%sをもらいました。", pszName);
		}
		break;
	case RECYCLERES_FAR:
		lstrcpy (szTmp, "もう少し近くへ行ってください。");
		break;
	case RECYCLERES_NGITEM:
		lstrcpy (szTmp, "その品は入れられません。@1　 （装備中・依頼の品・大事な物・@1　 取り引きできない品）");
		break;
	case RECYCLERES_NOHAVE:
		lstrcpy (szTmp, "手持ちの数が足りません。");
		break;
	case RECYCLERES_KINDFULL:
		wsprintf (szTmp, "この箱はいっぱいです。@1　 （%d種類まで入ります）", RECYCLE_MAXKIND);
		break;
	case RECYCLERES_COUNTFULL:
		wsprintf (szTmp, "その品はこれ以上入りません。@1　 （1種類%d個まで）", RECYCLE_MAXCOUNT);
		break;
	case RECYCLERES_EMPTY:
		lstrcpy (szTmp, "その品は、もうありません。");
		break;
	case RECYCLERES_ITEMFULL:
		lstrcpy (szTmp, "持ち物がいっぱいです。@1　 整理してからもらってください。");
		break;
	case RECYCLERES_DAILY:
		wsprintf (szTmp, "もらえるのは1日%d個までです。@1　 また明日（0時から）どうぞ。", RECYCLE_DAYLIMIT);
		break;
	default:
		lstrcpy (szTmp, "うまくいきませんでした。");
		break;
	}
	lstrcpyn (pszDst, szTmp, nDstSize);
}

/* ========================================================================= */
/* 関数名：RecycleOnResult													 */
/* 内容：リサイクルボックス：結果を受け取った時の共通処理					 */
/*       入れた結果はメニューへ戻る。もらった結果は、台詞をとっておいて中身を取り直す */
/* ========================================================================= */
static void RecycleOnResult(BYTE byCmd, PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_RECYCLE pPara = (PCMDPARA_RECYCLE)pData;
	char szTmp[640], szResult[384];

	if (dwDataSize < sizeof (CMDPARA_RECYCLE)) {
		return;
	}
	/* 閉じた後に届いた結果は、台詞を出さない */
	if (!RecycleIsOpen ()) {
		return;
	}
	g_nRecycleWait = RECYCLEWAIT_NONE;
	g_nRecycleLeft = (int)pPara->byLeft;
	RecycleResultText (byCmd, pPara, szResult, sizeof (szResult));

	/* 箱から離れた：サーバーが箱を閉じているので、窓も閉じる */
	if (pPara->byResult == RECYCLERES_FAR) {
		wsprintf (szTmp, "%s@2", szResult);
		RecycleClose (szTmp);
		return;
	}

	/* もらった：近くにいない時以外は、中身を取り直して一覧に台詞を付ける */
	if (byCmd == CMD_RECYCLETAKE) {
		lstrcpyn (g_szRecycleResult, szResult, sizeof (g_szRecycleResult));
		SendCmdRECYCLE (CMD_RECYCLELIST, 0, 0);
		g_nRecycleWait = RECYCLEWAIT_TAKELIST;
		g_dwRecycleWaitTime = timeGetTime ();
		return;
	}

	wsprintf (szTmp, "%s@1　 他に御用は？@2", szResult);
	RecycleShowMenu (szTmp);
}

/* ========================================================================= */
/* 関数名：RecvDataProcRECYCLELIST											 */
/* 内容：受信データ処理(リサイクルボックスの中身)							 */
/*       箱が開いた知らせ（byOpen=1）ならメニューの窓を開く。頼んだ画面（「もらう」）に切り替える。頼んでいない中身は捨てる */
/* ========================================================================= */
void RecvDataProcRECYCLELIST(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_RECYCLELIST pPara = (PCMDPARA_RECYCLELIST)pData;
	int i, nCount, nWait = g_nRecycleWait;

	if (dwDataSize < offsetof (CMDPARA_RECYCLELIST, aEntry)) {
		return;
	}
	if (pPara->byOpen) {
		nWait = RECYCLEWAIT_OPEN;			/* 調べて開いた知らせ：窓はまだ無い */
	} else {
		if (!RecycleIsOpen ()) {
			return;
		}
		if ((nWait != RECYCLEWAIT_OPEN) && (nWait != RECYCLEWAIT_TAKELIST)) {
			return;
		}
	}

	/* 届いた件数ぶんだけ写す（サイズ不足・多すぎる件数は切る） */
	nCount = min ((int)pPara->byKind, RECYCLE_MAXKIND);
	nCount = min (nCount, (int)((dwDataSize - offsetof (CMDPARA_RECYCLELIST, aEntry)) / sizeof (RECYCLEENTRY)));
	ZeroMemory (&g_RecycleList, sizeof (g_RecycleList));
	g_RecycleList.byCmd			= pPara->byCmd;
	g_RecycleList.byKind		= (BYTE)nCount;
	g_RecycleList.byLeft		= pPara->byLeft;
	g_RecycleList.dwTblID		= pPara->dwTblID;
	g_RecycleList.byOpen		= pPara->byOpen;
	for (i = 0; i < nCount; i ++) {
		CopyMemory (&g_RecycleList.aEntry[i], &pPara->aEntry[i], sizeof (RECYCLEENTRY));
	}
	g_nRecycleLeft = (int)pPara->byLeft;

	g_nRecycleWait = RECYCLEWAIT_NONE;
	if (pPara->byOpen) {
		RecycleOpen ();
	} else if (nWait == RECYCLEWAIT_OPEN) {
		RecycleShowMenu (NULL);
	} else {
		RecycleShowList (0);
	}
}

/* 入れた結果 */
void RecvDataProcRECYCLEPUT(PBYTE pData, DWORD dwDataSize)
{
	RecycleOnResult (CMD_RECYCLEPUT, pData, dwDataSize);
}

/* もらった結果 */
void RecvDataProcRECYCLETAKE(PBYTE pData, DWORD dwDataSize)
{
	RecycleOnResult (CMD_RECYCLETAKE, pData, dwDataSize);
}

/* Copyright(C)URARA-works 2003-2006 */
