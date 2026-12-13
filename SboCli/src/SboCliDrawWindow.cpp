/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* 登録クラス名：	SBOCLI													 */
/* 概要：			ウィンドウ表示											 */
/* 作成：			年がら年中春うらら(URARA-works)							 */
/* 作成開始日：		2003/04/29												 */
/* ========================================================================= */
#include "stdafx.h"
#include "../../Common/Info/InfoJob.h"
#include "Glbldata.h"
#include "SboCliRecvCmd.h"
#include "SboCliSendCmd.h"
#include "SboCliMakeWindow.h"
#include "SboCliKeyProc.h"
#include "SboCliMagicExplain.h"

extern int GetWindowID(DWORD);										/* ウィンドウ番号を取得 */

/* ========================================================================= */
/* 定数定義																	 */
/* ========================================================================= */

/* ========================================================================= */
/* 構造体定義																 */
/* ========================================================================= */

/* ========================================================================= */
/* グローバル変数定義														 */
/* ========================================================================= */

/* HPが減った時にウィンドウ枠と文字の色を変える（0=いつもどおり 1=少ない 2=瀕死） */
#define HPWARN_NONE		(0)
#define HPWARN_LOW		(1)
#define HPWARN_DANGER	(2)
#define HPWARN_LOW_PERCENT		(30)		/* 最大HPのこの%以下で「少ない」（オレンジ） */
#define HPWARN_DANGER_PERCENT	(10)		/* 最大HPのこの%以下で「瀕死」（赤） */
static BYTE	s_byHpWarn			= HPWARN_NONE;	/* 今の段階 */
static BOOL	s_bDrawingWindow	= FALSE;		/* ウィンドウの中身を描いている途中？ */

/* 段階ごとの色（枠は灰色の濃さをこの色に掛ける・白い文字はこの色にする） */
static const COLORREF s_aclHpWarn[] = {
	RGB (255, 255, 255),		/* いつもどおり */
	RGB (255, 176,  64),		/* 少ない：オレンジ */
	RGB (255,  88,  80),		/* 瀕死：赤 */
};

static BYTE	GetHpWarnLevel		(void);											/* 自分のHPから段階を求める */
static void	TintWindowFrame		(CImg32 *pDib, int x, int y, int cx, int cy);	/* 枠の灰色を段階の色に染める */

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
void GetSystemGrpRect							(BYTE byType, PRECT pRect);			/* システムグラフィックの座標を取得 */
void GetSystemGrpRectStatus						(BYTE byType, PRECT pRect);			/* システムグラフィックの座標を取得（ステータス） */
void DrawWindow									(CImg32 *);							/* ウィンドウの描画 */
void DrawWindowFrame							(PWNDINFO);							/* ウィンドウ枠の描画 */
void DrawWindowFrame2							(PWNDINFO, int, int, int, int);		/* ウィンドウ枠の描画 */
void DrawCursor									(PWNDINFO, int, int);				/* カーソルの描画 */
/* ウィンドウの描画 */
void DrawWindowMSG3SEC							(PWNDINFO);			/* ３秒メッセージ */
void DrawWindowLOGIN							(PWNDINFO);			/* ログイン情報 */
void DrawWindowLOGINMENU						(PWNDINFO);			/* ログインメニュー */
void DrawWindowLOGINMENUCHARINFO				(PWNDINFO);			/* ログインメニューのキャラ情報 */
void DrawWindowLOGINMENUCHARMAKE				(PWNDINFO);			/* ログインメニューのキャラ作成 */
void DrawWindowCOMMAND							(PWNDINFO);			/* コマンド */
void DrawWindowCOMMANDETC						(PWNDINFO);			/* その他コマンド */
void DrawListScrollMark						(HDC, int, int, int, int, int);	/* スクロールする一覧の枠に▲▼を描く */
void DrawWindowCOMMANDITEM						(PWNDINFO);			/* 道具 */
void DrawWindowIMPORTANT						(PWNDINFO);			/* 大事な物の一覧 */
void DrawWindowCOMMANDITEMBATTLE				(PWNDINFO);			/* 道具(戦闘マップ) */
void DrawWindowCOMMANDITEMPROC					(PWNDINFO);			/* 道具処理選択 */
void DrawWindowSORTMENU							(PWNDINFO);			/* 並べ替え：入れ替え・種類順・50音順 */
void DrawWindowCOMMANDITEMCHAR					(PWNDINFO);			/* 道具使う相手選択 */
void DrawWindowCOMMANDITEMCHARBATTLE			(PWNDINFO);			/* 道具使う相手選択(戦闘マップ) */
void DrawWindowCOMMANDOPTION					(PWNDINFO);			/* オプション */
void DrawWindowCOMMANDOPTIONVOLSOUND			(PWNDINFO);			/* 効果音音量設定 */
void DrawWindowCOMMANDOPTIONVOLMUSIC			(PWNDINFO);			/* 曲音量設定 */
void DrawWindowCOMMANDEQU						(PWNDINFO);			/* 装備 */
void DrawWindowCOMMANDEQU2						(PWNDINFO);			/* 装備 */
void DrawWindowCOMMANDEQUSUB					(PWNDINFO);			/* 装備(種類別) */
void DrawWindowCOMMANDEQUSELECT					(PWNDINFO);			/* 装備(選択) */
void DrawWindowCOMMANDPARTY						(PWNDINFO);			/* 仲間ウィンドウ */
void DrawWindowTargetChar					(PWNDINFO);			/* 話す・誘う相手選択 */
void DrawWindowSPEECH							(PWNDINFO);			/* 発言入力ウィンドウ */
void DrawWindowMSG								(PWNDINFO);			/* メッセージ */
void DrawWindowMALEFAMALE						(PWNDINFO);			/* 男女 */
void DrawWindowDELETECONFIRM					(PWNDINFO);			/* 削除確認 */
void DrawWindowNAMECOLOR						(PWNDINFO);			/* 名前の色設定 */
void DrawWindowSHOP								(PWNDINFO);			/* 店 */
void DrawWindowSHOP_BUY							(PWNDINFO);			/* 店:売り物一覧 */
void DrawWindowSHOP_SELL						(PWNDINFO);			/* 店:売る物一覧 */
void DrawWindowSHOP_CONF						(PWNDINFO);			/* 店:確認 */
void DrawWindowSPEECHEDIT						(PWNDINFO);			/* 自己紹介設定ウィンドウ */
void DrawWindowCOMMANDSTATUS					(PWNDINFO);			/* 強さウィンドウ */
void DrawWindowLEAVE							(PWNDINFO);			/* 預かり所 */
void DrawWindowLEAVE_SELECT						(PWNDINFO);			/* 預かり所：選択 */
void DrawWindowLEAVE_ITEM						(PWNDINFO);			/* 預かり所：アイテム選択 */
void DrawWindowLEAVE_ITEMGET					(PWNDINFO);			/* 預かり所：引き取るアイテム選択 */
void DrawWindowLEAVE_GOLD						(PWNDINFO);			/* 預かり所：預ける金額設定 */
void DrawWindowLEAVE_DISPOSEMENU				(PWNDINFO);			/* 預かり所：売る・捨てる */
void DrawWindowLEAVE_DISPOSECOUNT				(PWNDINFO);			/* 預かり所：手放す個数 */
void DrawWindowCOMMANDTRADE						(PWNDINFO);			/* 取り引きコマンド */
void DrawWindowTRADE							(PWNDINFO);			/* 取り引き */
void DrawWindowTRADEITEM						(PWNDINFO);			/* 取り引き：アイテム選択 */
void DrawWindowTRADEGOLD						(PWNDINFO);			/* 取り引き：金額設定 */
void DrawWindowGOLD								(PWNDINFO);			/* 所持金表示 */
void DrawWindowSUBGAME_BOMBINFO					(PWNDINFO);			/* サブゲーム：爆弾ゲーム情報 */
void DrawWindowSUBGAME_BOMBSET					(PWNDINFO);			/* サブゲーム：爆弾ゲーム設定 */
void DrawWindowCHGPASSWORD						(PWNDINFO);			/* パスワードの変更 */
void DrawWindowCONF								(PWNDINFO);			/* 確認 */
void DrawWindowJOB								(PWNDINFO);			/* 冒険者登録所 */
void DrawWindowJOB_JOBSELECT					(PWNDINFO);			/* 冒険者登録所：職業の選択 */
void DrawWindowCOMMANDMAGIC						(PWNDINFO);			/* 魔法 */
void DrawWindowCOMMANDMAGICBATTLE				(PWNDINFO);			/* 魔法(戦闘マップ) */
void DrawWindowSUBWAR_SELECTTEAM				(PWNDINFO);			/* 戦場ゲーム：チーム選択 */
void DrawWindowSUBWAR_WAIT						(PWNDINFO);			/* 戦場ゲーム：他のプレイヤー待ち */
void DrawWindowSUBWAR_SELECTRULE				(PWNDINFO);			/* 戦場ゲーム：ルール選択 */
void DrawWindowSUBWAR_SELECTJOB					(PWNDINFO);			/* 戦場ゲーム：職業選択 */
void DrawWindowSUBWAR_SELECTTURN				(PWNDINFO);			/* 戦場ゲーム：行動順序 */
void DrawWindowSUBWAR_TURN						(PWNDINFO);			/* 戦場ゲーム：行動選択 */
void DrawWindowSUBWAR_TURN_MOVE					(PWNDINFO);			/* 戦場ゲーム：行動(移動) */
void DrawWindowSUBWAR_TURN_ATACK				(PWNDINFO);			/* 戦場ゲーム：行動(攻撃) */
void DrawWindowSUBWAR_TURN_DIFENCE_FIGHTER		(PWNDINFO);			/* 戦場ゲーム：行動(防御：戦士) */
void DrawWindowSUBWAR_TURN_DIFENCE_MARTIAL		(PWNDINFO);			/* 戦場ゲーム：行動(防御：武道家) */
void DrawWindowSUBWAR_TURN_DIFENCE_WITCH		(PWNDINFO);			/* 戦場ゲーム：行動(防御：魔法使い) */
void DrawWindowSUBWAR_TURN_DIFENCE_PRIEST		(PWNDINFO);			/* 戦場ゲーム：行動(防御：僧侶) */
void DrawWindowSUBWAR_TURN_DIFENCE_WITCH2		(PWNDINFO);			/* 戦場ゲーム：行動(魔法防御：魔法使い) */
void DrawWindowSUBWAR_TURN_MAGIC_WITCH			(PWNDINFO);			/* 戦場ゲーム：行動(魔法：魔法使い) */
void DrawWindowSUBWAR_TURN_MAGIC_TARGET			(PWNDINFO);			/* 戦場ゲーム：行動(魔法対象者選択) */
void DrawWindowSUBWAR_TURN_MAGIC_PRIEST			(PWNDINFO);			/* 戦場ゲーム：行動(魔法：僧侶) */
void DrawWindowITEMEQU							(PWNDINFO);			/* 装備アイテム */
void DrawWindowSTATUS_ATTR						(PWNDINFO);			/* ステータス表示(属性) */
void DrawWindowBATTLE_COMMAND					(PWNDINFO);			/* 戦闘：コマンド */
void DrawWindowBATTLE_TARGET					(PWNDINFO);			/* 戦闘：ターゲット選択 */
void DrawWindowITEMINFO							(PWNDINFO);			/* アイテム情報 */
void DrawWindowDEAD_COMMAND						(PWNDINFO);			/* 死亡中：コマンド */
void DrawWindowSTATUSMAGIC						(PWNDINFO);			/* 強さ：覚えている特技 */
void DrawWindowMAKER							(PWNDINFO);			/* 作り手（レシピ）：作れる物の一覧・確認 */
void DrawWindowDUNGEONSEL					(PWNDINFO);			/* 番外編ダンジョン：入る姿の選択 */
void DrawWindowTOWNWARP						(PWNDINFO);			/* 町転送：行き先の選択 */
void DrawWindowQUEST						(PWNDINFO);			/* ギルドの依頼：一覧・進み具合 */
void DrawWindowMARKET						(PWNDINFO);			/* 取引所（商人ギルドの出張所）の受付 */
void DrawWindowRECYCLE						(PWNDINFO);			/* リサイクルボックス */

void DrawWindowSUBSUGOROKU_JOINMODE				(PWNDINFO);			/* ウィンドウの描画(すごろく：参加モード選択) */
void DrawWindowSUBSUGOROKU_COMMAND				(PWNDINFO);			/* ウィンドウの描画(すごろく：行動選択) */
void DrawWindowSUBSUGOROKU_IDLE					(PWNDINFO);			/* ウィンドウの描画(すごろく：平常状態) */

void EraseWindow(PWNDINFO);											/* ウィンドウの消去 */

extern void TextOut2(HDC, int, int, char *, COLORREF);				/* 黒縁取りで文字描画 */

/* ========================================================================= */
/* 関数名：GetSystemGrpRect													 */
/* 内容：システムグラフィックの座標を取得									 */
/* 日付：2004/05/30															 */
/* ========================================================================= */
void GetSystemGrpRect(BYTE byType, PRECT pRect)
{
	int nX = 0,
		nY = 0;

	switch (byType) {
	case ITEMTYPE_WEAPON:		/* 武器 */
		nY = 16 * 6;
		break;
	case ITEMTYPE_ARMOR:		/* 鎧 */
		nX = 16 * 1;
		nY = 16 * 6;
		break;
	case ITEMTYPE_SHILD:		/* 盾 */
		nX = 16 * 2;
		nY = 16 * 6;
		break;
	case ITEMTYPE_HELMET:		/* 兜 */
		nX = 16 * 3;
		nY = 16 * 6;
		break;
	case ITEMTYPE_EQU_HAND:		/* 装備(小手) */
		nX = 16 * 4;
		nY = 16 * 6;
		break;
	case ITEMTYPE_EQU_LEG:		/* 装備(靴) */
		nX = 16 * 5;
		nY = 16 * 6;
		break;
	case ITEMTYPE_EQU_ACC1:		/* 装備(首飾り) */
		nX = 16 * 6;
		nY = 16 * 6;
		break;
	case ITEMTYPE_EQU_ACC2:		/* 装備(指輪1) */
		nX = 16 * 7;
		nY = 16 * 6;
		break;
	case ITEMTYPE_EQU_ACC3:		/* 装備(指輪2) */
		nX = 16 * 8;
		nY = 16 * 6;
		break;
	}
	SetRect (pRect, nX, nY, nX + 15, nY + 15);
}

/* ========================================================================= */
/* 関数名：GetSystemGrpRectStatus											 */
/* 内容：システムグラフィックの座標を取得（ステータス）						 */
/* 日付：2004/05/30															 */
/* ========================================================================= */
void GetSystemGrpRectStatus(BYTE byType, PRECT pRect)
{
	int nX = 0,
		nY = 0;

	switch (byType) {
	case STATUSTYPE_PW:			nX = 16 * 5;		nY = 16 * 3;	break;
	case STATUSTYPE_DEX:		nX = 16 * 6;		nY = 16 * 3;	break;
	case STATUSTYPE_ST:			nX = 16 * 7;		nY = 16 * 3;	break;
	case STATUSTYPE_IT:			nX = 16 * 8;		nY = 16 * 3;	break;
	case STATUSTYPE_LK:			nX = 16 * 9;		nY = 16 * 3;	break;
	case STATUSTYPE_MAXHP:		nX = 16 * 10;		nY = 16 * 3;	break;
	case STATUSTYPE_MAXMANA:	nX = 16 * 11;		nY = 16 * 3;	break;
	case STATUSTYPE_AT:			nX = 16 * 12;		nY = 16 * 3;	break;
	case STATUSTYPE_DF:			nX = 16 * 13;		nY = 16 * 3;	break;
	case STATUSTYPE_DFMAGIC:	nX = 16 * 14;		nY = 16 * 3;	break;
	case STATUSTYPE_ATTR_FIRE:	nX = 16 * 10;		nY = 16 * 2;	break;
	case STATUSTYPE_ATTR_WATER:	nX = 16 * 11;		nY = 16 * 2;	break;
	case STATUSTYPE_ATTR_WIND:	nX = 16 * 12;		nY = 16 * 2;	break;
	case STATUSTYPE_ATTR_EARTH:	nX = 16 * 13;		nY = 16 * 2;	break;
	case STATUSTYPE_ATTR_LIGHT:	nX = 16 * 14;		nY = 16 * 2;	break;
	case STATUSTYPE_ATTR_DARK:	nX = 16 * 15;		nY = 16 * 2;	break;
	}
	SetRect (pRect, nX, nY, nX + 15, nY + 15);
}

/* ========================================================================= */
/* 関数名：DrawWindow														 */
/* 内容：ウィンドウの描画													 */
/* 日付：2003/05/01															 */
/* ========================================================================= */
void DrawWindow(CImg32 *pDib, int x, int y)
{
	int i, nCount;
	PWNDINFO pWnd;
	if (pDib == NULL) {
		pDib = g_pDibPrimary;
	}

	nCount = g_WndInfo.GetSize ();
	if (!nCount) {
		return;
	}

	/* HPの段階が変わったら、開いているウィンドウを描き直して色を変える */
	{
		BYTE byHpWarn = GetHpWarnLevel ();
		if (byHpWarn != s_byHpWarn) {
			s_byHpWarn = byHpWarn;
			for (i = 0; i < nCount; i ++) {
				pWnd = (PWNDINFO)g_WndInfo[i];
				switch (pWnd->nType) {
				case WNDTYPE_MSGVIEW:
				case WNDTYPE_MSG3SEC:
				case WNDTYPE_CONNECTLOST:
					/* 描いた時刻で3秒後に閉じるので触らない */
					break;
				default:
					pWnd->dwTimeDrawStart = 0;
					pWnd->nMsgDrawLen = 0;		/* メッセージは文字の色が変わるので全部描き直す */
					break;
				}
			}
		}
	}

	for (i = 0; i < nCount; i ++) {
		pWnd = (PWNDINFO)g_WndInfo[i];
		if (pWnd->pDib == NULL) {
			continue;
		}
		s_bDrawingWindow = TRUE;
		switch (pWnd->nType) {
		case WNDTYPE_MSGVIEW:
		case WNDTYPE_MSG3SEC:				DrawWindowMSG3SEC (pWnd);				break;
		case WNDTYPE_CONNECTLOST:			DrawWindowMSG3SEC (pWnd);				break;
		case WNDTYPE_LOGIN:					DrawWindowLOGIN (pWnd);					break;
		case WNDTYPE_LOGINMENU:				DrawWindowLOGINMENU (pWnd);				break;
		case WNDTYPE_LOGINMENUCHARINFO:		DrawWindowLOGINMENUCHARINFO (pWnd);		break;
		case WNDTYPE_LOGINMENUCHARMAKE:		DrawWindowLOGINMENUCHARMAKE (pWnd);		break;
		case WNDTYPE_COMMAND:				DrawWindowCOMMAND (pWnd);				break;
		case WNDTYPE_COMMANDETC:			DrawWindowCOMMANDETC (pWnd);			break;
		case WNDTYPE_COMMANDITEM:
		case WNDTYPE_COMMANDITEMBATTLE:
			DrawWindowCOMMANDITEM (pWnd);
			break;
		case WNDTYPE_COMMANDITEMPROC:		DrawWindowCOMMANDITEMPROC (pWnd);		break;
		case WNDTYPE_COMMANDITEMCHAR:
		case WNDTYPE_COMMANDITEMCHARBATTLE:
			DrawWindowCOMMANDITEMCHAR (pWnd);
			break;
		case WNDTYPE_COMMANDOPTION:			DrawWindowCOMMANDOPTION (pWnd);			break;
		case WNDTYPE_COMMANDOPTIONVOLSOUND:	DrawWindowCOMMANDOPTIONVOLSOUND (pWnd);	break;
		case WNDTYPE_COMMANDOPTIONVOLMUSIC:	DrawWindowCOMMANDOPTIONVOLMUSIC (pWnd);	break;
		case WNDTYPE_COMMANDSTATUS:			DrawWindowCOMMANDSTATUS (pWnd);			break;
		case WNDTYPE_SPEECH:				DrawWindowSPEECH (pWnd);				break;
		case WNDTYPE_MSG:					DrawWindowMSG (pWnd);					break;
		case WNDTYPE_MALEFAMALE:			DrawWindowMALEFAMALE (pWnd);			break;
		case WNDTYPE_DELETECONFIRM:			DrawWindowDELETECONFIRM (pWnd);			break;
		case WNDTYPE_NAMECOLOR:				DrawWindowNAMECOLOR (pWnd);				break;
		case WNDTYPE_SHOP:
		case WNDTYPE_SHOPSELL:				DrawWindowSHOP (pWnd);					break;
		case WNDTYPE_SPEECHEDIT:			DrawWindowSPEECHEDIT (pWnd);			break;
		case WNDTYPE_COMMANDETC_CONF:		DrawWindowSHOP_CONF (pWnd);				break;
		case WNDTYPE_COMMANDEQU:			DrawWindowCOMMANDEQU2 (pWnd);			break;
		case WNDTYPE_COMMANDEQUSUB:			DrawWindowCOMMANDEQUSUB (pWnd);			break;
		case WNDTYPE_COMMANDEQUSELECT:		DrawWindowCOMMANDEQUSELECT (pWnd);		break;
		case WNDTYPE_LEAVE:					DrawWindowLEAVE (pWnd);					break;
		case WNDTYPE_COMMANDTRADE:			DrawWindowCOMMANDTRADE (pWnd);			break;
		case WNDTYPE_TRADE:					DrawWindowTRADE (pWnd);					break;
		case WNDTYPE_TRADEITEM:				DrawWindowTRADEITEM (pWnd);				break;
		case WNDTYPE_TRADEGOLD:				DrawWindowTRADEGOLD (pWnd);				break;
		case WNDTYPE_GOLD:					DrawWindowGOLD (pWnd);					break;
		case WNDTYPE_SUBGAME_BOMBINFO:		DrawWindowSUBGAME_BOMBINFO (pWnd);		break;
		case WNDTYPE_SUBGAME_BOMBSET:		DrawWindowSUBGAME_BOMBSET (pWnd);		break;
		case WNDTYPE_CHGPASSWORD:			DrawWindowCHGPASSWORD(pWnd);			break;
		case WNDTYPE_COMMANDPARTY:			DrawWindowCOMMANDPARTY(pWnd);			break;
		case WNDTYPE_COMMANDTALK:
		case WNDTYPE_COMMANDPARTYCHAR:		DrawWindowTargetChar (pWnd);		break;
		case WNDTYPE_CONF:					DrawWindowCONF (pWnd);					break;
		case WNDTYPE_JOB:					DrawWindowJOB (pWnd);					break;
		case WNDTYPE_COMMANDMAGIC:			DrawWindowCOMMANDMAGIC (pWnd);			break;
		case WNDTYPE_COMMANDMAGICBATTLE:	DrawWindowCOMMANDMAGICBATTLE (pWnd);	break;
		case WNDTYPE_SUBWAR_SELECTTEAM:		DrawWindowSUBWAR_SELECTTEAM (pWnd);		break;
		case WNDTYPE_SUBWAR_WAIT:			DrawWindowSUBWAR_WAIT (pWnd);			break;
		case WNDTYPE_SUBWAR_SELECTRULE:		DrawWindowSUBWAR_SELECTRULE (pWnd);		break;
		case WNDTYPE_SUBWAR_SELECTJOB:		DrawWindowSUBWAR_SELECTJOB (pWnd);		break;
		case WNDTYPE_SUBWAR_SELECTTURN:		DrawWindowSUBWAR_SELECTTURN (pWnd);		break;
		case WNDTYPE_SUBWAR_TURN:			DrawWindowSUBWAR_TURN (pWnd);			break;
		case WNDTYPE_SUBWAR_TURN_MOVE:		DrawWindowSUBWAR_TURN_MOVE (pWnd);		break;
		case WNDTYPE_SUBWAR_TURN_ATACK:		DrawWindowSUBWAR_TURN_ATACK (pWnd);		break;
		case WNDTYPE_SUBWAR_TURN_DIFENCE_FIGHTER:		DrawWindowSUBWAR_TURN_DIFENCE_FIGHTER (pWnd);		break;
		case WNDTYPE_SUBWAR_TURN_DIFENCE_MARTIAL:		DrawWindowSUBWAR_TURN_DIFENCE_MARTIAL (pWnd);		break;
		case WNDTYPE_SUBWAR_TURN_DIFENCE_WITCH:			DrawWindowSUBWAR_TURN_DIFENCE_WITCH (pWnd);			break;
		case WNDTYPE_SUBWAR_TURN_DIFENCE_PRIEST:		DrawWindowSUBWAR_TURN_DIFENCE_PRIEST (pWnd);		break;
		case WNDTYPE_SUBWAR_TURN_DIFENCE_WITCH2:		DrawWindowSUBWAR_TURN_DIFENCE_WITCH2 (pWnd);		break;
		case WNDTYPE_SUBWAR_TURN_MAGIC_WITCH:			DrawWindowSUBWAR_TURN_MAGIC_WITCH (pWnd);			break;
		case WNDTYPE_SUBWAR_TURN_MAGIC_TARGET:			DrawWindowSUBWAR_TURN_MAGIC_TARGET (pWnd);			break;
		case WNDTYPE_SUBWAR_TURN_MAGIC_PRIEST:			DrawWindowSUBWAR_TURN_MAGIC_PRIEST (pWnd);			break;
		case WNDTYPE_ITEMEQU:				DrawWindowITEMEQU (pWnd);				break;
		case WNDTYPE_STATUS_ATTR:			DrawWindowSTATUS_ATTR (pWnd);			break;
		case WNDTYPE_BATTLE_COMMAND:		DrawWindowBATTLE_COMMAND (pWnd);		break;
		case WNDTYPE_BATTLE_TARGET:			DrawWindowBATTLE_TARGET (pWnd);			break;
		case WNDTYPE_SUBSUGOROKU_JOINMODE:	DrawWindowSUBSUGOROKU_JOINMODE (pWnd);	break;
		case WNDTYPE_SUBSUGOROKU_COMMAND:	DrawWindowSUBSUGOROKU_COMMAND (pWnd);	break;
		case WNDTYPE_SUBSUGOROKU_IDLE:		DrawWindowSUBSUGOROKU_IDLE (pWnd);		break;
		case WNDTYPE_ITEMINFO:				DrawWindowITEMINFO (pWnd);				break;
		case WNDTYPE_DEAD_COMMAND:			DrawWindowDEAD_COMMAND (pWnd);			break;
		case WNDTYPE_STATUSMAGIC:			DrawWindowSTATUSMAGIC (pWnd);			break;
		case WNDTYPE_MAKER:					DrawWindowMAKER (pWnd);					break;
		case WNDTYPE_TOWNWARP:				DrawWindowTOWNWARP (pWnd);				break;
		case WNDTYPE_QUEST:					DrawWindowQUEST (pWnd);					break;
		case WNDTYPE_SORTMENU:				DrawWindowSORTMENU (pWnd);				break;
		case WNDTYPE_MARKET:				DrawWindowMARKET (pWnd);				break;
		case WNDTYPE_IMPORTANT:				DrawWindowIMPORTANT (pWnd);				break;
		case WNDTYPE_RECYCLE:				DrawWindowRECYCLE (pWnd);				break;
		case WNDTYPE_DUNGEONSEL:			DrawWindowDUNGEONSEL (pWnd);			break;
		}
		s_bDrawingWindow = FALSE;
		/* 一覧の横の詳細欄は、カーソルの所に品が無い時（「大事な物…」の行など）は画面に出さない（空の枠が透けて見えないように） */
		/* ボタンでログインして接続中は、空のログイン窓を出さない */
		if ((pWnd->nType == WNDTYPE_LOGIN) && g_bLoginHide) {
			continue;
		}
		/* 台詞の途中の「ここで反映」（@v）をページ送りの直後（@n@v）に置いた時は、寸劇の間、空の窓を出さない
		   （ボタンで窓が消え、寸劇が終わると次のページの窓が出る） */
		if ((pWnd->nType == WNDTYPE_MSG) && (pWnd->nData2 == MSGSTATE_TALKVIEW) && pWnd->bMsgPageBlank) {
			continue;
		}
		if ((pWnd->nType == WNDTYPE_ITEMINFO) && (pWnd->nType2 == ITEMINFOPOS_LIST) && ((pWnd->nData1 <= 0) || (pWnd->nData1 > 0xFFFF) || !ItemIDValid ((WORD)pWnd->nData1))) {
			continue;
		}
		pDib->BltAlpha2 (pWnd->nX + x, pWnd->nY + y, pWnd->nCx, pWnd->nCy, pWnd->pDib, 0, 0, 15, TRUE);
	}
}

/* ========================================================================= */
/* 関数名：DrawWindowFrame													 */
/* 内容：ウィンドウ枠の描画													 */
/* 日付：2003/05/01															 */
/* ========================================================================= */
void DrawWindowFrame(PWNDINFO pWnd)
{
	int i;
	CImg32 *pDib = pWnd->pDib;
	if (!pDib) {
		return;
	}

	/* 背景塗りつぶし */
	pDib->FillRect (0, 0, pWnd->nCx, pWnd->nCy, RGB (40, 40, 40));	

	/* 四隅 */
	pDib->Blt (0, 0, 16, 16, g_pDibSystem, 0, 0);
	pDib->Blt (pWnd->nCx - 16, 0, 16, 16, g_pDibSystem, 32, 0);
	pDib->Blt (0, pWnd->nCy - 16, 16, 16, g_pDibSystem, 0, 32);
	pDib->Blt (pWnd->nCx - 16, pWnd->nCy - 16, 16, 16, g_pDibSystem, 32, 32);

	/* 横線 */
	for (i = 0; i < pWnd->nCx / 16 - 2; i ++) {
		pDib->Blt ((i + 1) * 16, 0, 16, 16, g_pDibSystem, 16, 0);
		pDib->Blt ((i + 1) * 16, pWnd->nCy - 16, 16, 16, g_pDibSystem, 16, 32);
	}

	/* 縦線 */
	for (i = 0; i < pWnd->nCy / 16 - 2; i ++) {
		pDib->Blt (0, (i + 1) * 16, 16, 16, g_pDibSystem, 0, 16);
		pDib->Blt (pWnd->nCx - 16, (i + 1) * 16, 16, 16, g_pDibSystem, 32, 16);
	}
	/* 高さが16の倍数でない時は、下の角の上に残るすき間も埋める */
	if ((pWnd->nCy % 16) && (pWnd->nCy >= 48)) {
		pDib->Blt (0, pWnd->nCy - 32, 16, 16, g_pDibSystem, 0, 16);
		pDib->Blt (pWnd->nCx - 16, pWnd->nCy - 32, 16, 16, g_pDibSystem, 32, 16);
	}

	/* HPが減っていたら枠を染める（上下左右の16ドット幅） */
	TintWindowFrame (pDib, 0, 0, pWnd->nCx, 16);
	TintWindowFrame (pDib, 0, pWnd->nCy - 16, pWnd->nCx, 16);
	TintWindowFrame (pDib, 0, 16, 16, pWnd->nCy - 32);
	TintWindowFrame (pDib, pWnd->nCx - 16, 16, 16, pWnd->nCy - 32);
}

/* ========================================================================= */
/* 関数名：DrawListScrollMark												 */
/* 内容：スクロールする一覧の枠に▲▼を描く（上に続きがあれば上の枠に▲、		 */
/*       下に続きがあれば下の枠に▼。枠の線から4ドット内側・右の枠寄り） */
/*       nTop=先頭の番号、nRows=窓の行数、nCount=全部の数					 */
/* ========================================================================= */
void DrawListScrollMark(HDC hDC, int nCx, int nCy, int nTop, int nRows, int nCount)
{
	if (nTop > 0) {
		TextOut2 (hDC, nCx - 24, 4, "▲", RGB (255, 255, 255));
	}
	if (nTop + nRows < nCount) {
		TextOut2 (hDC, nCx - 24, nCy - 20, "▼", RGB (255, 255, 255));
	}
}


/* ========================================================================= */
/* 関数名：DrawWindowFrame2													 */
/* 内容：ウィンドウ枠の描画													 */
/* 日付：2003/09/28															 */
/* ========================================================================= */
void DrawWindowFrame2(PWNDINFO pWnd, int nX, int nY, int nCx, int nCy)
{
	int i;
	CImg32 *pDib = pWnd->pDib;
	if (!pDib) {
		return;
	}

	/* 背景塗りつぶし */
	pDib->FillRect (nX, nY, nCx, nCy, RGB (40, 40, 40));	

	/* 四隅 */
	pDib->Blt (nX, nY, 16, 16, g_pDibSystem, 0, 0);
	pDib->Blt (nX + nCx - 16, nY, 16, 16, g_pDibSystem, 32, 0);
	pDib->Blt (nX, nY + nCy - 16, 16, 16, g_pDibSystem, 0, 32);
	pDib->Blt (nX + nCx - 16, nY + nCy - 16, 16, 16, g_pDibSystem, 32, 32);

	/* 横線 */
	for (i = 0; i < nCx / 16 - 2; i ++) {
		pDib->Blt (nX + (i + 1) * 16, nY, 16, 16, g_pDibSystem, 16, 0);
		pDib->Blt (nX + (i + 1) * 16, nY + nCy - 16, 16, 16, g_pDibSystem, 16, 32);
	}

	/* 縦線 */
	for (i = 0; i < nCy / 16 - 2; i ++) {
		pDib->Blt (nX, nY + (i + 1) * 16, 16, 16, g_pDibSystem, 0, 16);
		pDib->Blt (nX + nCx - 16, nY + (i + 1) * 16, 16, 16, g_pDibSystem, 32, 16);
	}

	/* HPが減っていたら枠を染める（上下左右の16ドット幅） */
	TintWindowFrame (pDib, nX, nY, nCx, 16);
	TintWindowFrame (pDib, nX, nY + nCy - 16, nCx, 16);
	TintWindowFrame (pDib, nX, nY + 16, 16, nCy - 32);
	TintWindowFrame (pDib, nX + nCx - 16, nY + 16, 16, nCy - 32);
}

/* ========================================================================= */
/* 関数名：GetHpWarnLevel													 */
/* 内容：自分のHPから色を変える段階を求める									 */
/* 日付：2026/11/08															 */
/* ========================================================================= */
static BYTE GetHpWarnLevel(void)
{
	PCHARINFO pChar;

	if ((g_byGameState != GAMESTATE_MOVE) || (g_nMyCharID < 0)) {
		return HPWARN_NONE;
	}
	pChar = g_aCharInfo[g_nMyCharID];
	if ((pChar == NULL) || (pChar->wMaxHP == 0)) {
		return HPWARN_NONE;
	}
	if ((DWORD)pChar->wHP * 100 <= (DWORD)pChar->wMaxHP * HPWARN_DANGER_PERCENT) {
		return HPWARN_DANGER;
	}
	if ((DWORD)pChar->wHP * 100 <= (DWORD)pChar->wMaxHP * HPWARN_LOW_PERCENT) {
		return HPWARN_LOW;
	}
	return HPWARN_NONE;
}

/* ========================================================================= */
/* 関数名：TintWindowFrame													 */
/* 内容：枠の灰色を段階の色に染める（背景色と抜き色はそのまま）				 */
/* 日付：2026/11/08															 */
/* ========================================================================= */
static void TintWindowFrame(CImg32 *pDib, int x, int y, int cx, int cy)
{
	int i, j, nW, nH;
	DWORD dwTint, dwSrc, dwGray;
	PDWORD pdwLine;
	LPBYTE pBits;

	if (s_byHpWarn == HPWARN_NONE) {
		return;
	}
	pBits = pDib->GetBits ();
	if (pBits == NULL) {
		return;
	}
	nW = pDib->Width ();
	nH = pDib->Height ();
	dwTint = s_aclHpWarn[s_byHpWarn];

	for (j = max (y, 0); j < min (y + cy, nH); j ++) {
		/* 画像は下から上へ並んでいる */
		pdwLine = (PDWORD)(pBits + (nH - 1 - j) * nW * 4);
		for (i = max (x, 0); i < min (x + cx, nW); i ++) {
			dwSrc = pdwLine[i] & 0x00FFFFFF;
			/* 抜き色(黒)とウィンドウの背景(40,40,40)は染めない */
			if ((dwSrc == 0) || (dwSrc == 0x00282828)) {
				continue;
			}
			/* 枠は灰色なので緑の濃さを明るさとして使う */
			dwGray = (dwSrc >> 8) & 0xFF;
			pdwLine[i] = (pdwLine[i] & 0xFF000000)
					| ((dwGray * GetRValue (dwTint) / 255) << 16)
					| ((dwGray * GetGValue (dwTint) / 255) << 8)
					| ((dwGray * GetBValue (dwTint) / 255));
		}
	}
}

/* ========================================================================= */
/* 関数名：HpWarnTextColor													 */
/* 内容：HPが減った時、ウィンドウの白・灰色の文字を段階の色に変える			 */
/* 日付：2026/11/08															 */
/* ========================================================================= */
COLORREF HpWarnTextColor(COLORREF cl)
{
	COLORREF clTint;
	BYTE byGray;

	if ((s_bDrawingWindow == FALSE) || (s_byHpWarn == HPWARN_NONE)) {
		return cl;
	}
	/* 白や灰色（R=G=B）だけ。見出しなどの色付き文字はそのまま */
	byGray = GetRValue (cl);
	if ((GetGValue (cl) != byGray) || (GetBValue (cl) != byGray) || (byGray < 128)) {
		return cl;
	}
	clTint = s_aclHpWarn[s_byHpWarn];
	return RGB (GetRValue (clTint) * byGray / 255, GetGValue (clTint) * byGray / 255, GetBValue (clTint) * byGray / 255);
}

/* ========================================================================= */
/* 関数名：DrawCursor														 */
/* 内容：カーソルの描画														 */
/* 日付：2003/09/28															 */
/* ========================================================================= */
void DrawCursor(PWNDINFO pWnd, int nX, int nY)
{
	int nSx, nSy, nNo;

	nNo = 0;
	if (g_dwActiveMsgID == pWnd->dwID) {
		nNo = g_byCursorAnime;
	}

	nSx = 16 * (9 + nNo);
	nSy = 16 * 8;

	pWnd->pDib->Blt (nX, nY, 16, 16, g_pDibSystem, nSx, nSy, TRUE);
}

/* ========================================================================= */
/* 関数名：DrawWindowMSG3SEC												 */
/* 内容：ウィンドウの描画(３秒メッセージ)									 */
/* 日付：2003/05/02															 */
/* ========================================================================= */
void DrawWindowMSG3SEC(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 16, 16, pWnd->pszMsg, RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowLOGIN													 */
/* 内容：ウィンドウの描画(ログイン情報)										 */
/* 日付：2003/05/01															 */
/* ========================================================================= */
void DrawWindowLOGIN(PWNDINFO pWnd)
{
	/* ボタンでログインして接続中は、入力欄・接続ボタンも隠す（枠は DrawWindow で描かない） */
	if (g_bLoginHide) {
		ShowWindow (g_hWndAcc, SW_HIDE);
		ShowWindow (g_hWndPas, SW_HIDE);
		ShowWindow (g_hWndCon, SW_HIDE);
		pWnd->dwTimeDrawStart = 0;		/* 出す時に描き直して入力欄を出す */
		return;
	}
	if (pWnd->dwTimeDrawStart) {
		InvalidateRect (g_hWndAcc, NULL, FALSE);
		InvalidateRect (g_hWndPas, NULL, FALSE);
		InvalidateRect (g_hWndCon, NULL, FALSE);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 16, 16, "アカウント名", RGB (255, 255, 255));
	TextOut2 (hDC, 16, 32, "パスワード", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();

	ShowWindow (g_hWndAcc, SW_SHOW);
	ShowWindow (g_hWndPas, SW_SHOW);
	ShowWindow (g_hWndCon, SW_SHOW);
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowLOGINMENU												 */
/* 内容：ウィンドウの描画(ログインメニュー)									 */
/* 日付：2003/05/02															 */
/* ========================================================================= */
void DrawWindowLOGINMENU(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	if (g_nMyCharID < 0) {
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	if (!pChar->szName[0]) {
		clText = RGB (128, 128, 128);
	}
	TextOut2 (hDC, 32, 16, "冒険をする", clText);
	TextOut2 (hDC, 32, 48, "冒険の書をけす", clText);

	clText = RGB (255, 255, 255);
	if (pChar->szName[0]) {
		clText = RGB (128, 128, 128);
	}
	TextOut2 (hDC, 32, 32, "冒険の書をつくる", clText);
	pWnd->dwTimeDrawStart = timeGetTime ();

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowLOGINMENUCHARINFO										 */
/* 内容：ウィンドウの描画(ログインメニューのキャラ情報)						 */
/* 日付：2003/07/27															 */
/* ========================================================================= */
void DrawWindowLOGINMENUCHARINFO(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	if (g_nMyCharID < 0) {
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "ログイン情報", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "ログイン情報", RGB (255, 255, 255));

	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	if (pChar->szName[0]) {
		char szTmp[64];
		TextOut2 (hDC, 16, 16, "名前:", RGB (200, 200, 200));
		TextOut2 (hDC, 16 + 8 * 6, 16, pChar->szName, RGB (150, 255, 200));

		TextOut2 (hDC, 16, 32, "ログイン回数:", RGB (200, 200, 200));
		wsprintf (szTmp, "%10ld", pChar->dwLoginCount);
		TextOut2 (hDC, 16 + 8 * 14, 32, szTmp, RGB (150, 255, 200));
		TextOut2 (hDC, 16, 48, "プレイ時間:", RGB (200, 200, 200));
		wsprintf (szTmp, "%04d:%02d",
				pChar->dwPlayTime / 60, pChar->dwPlayTime % 60);
		TextOut2 (hDC, 16 + 8 * 17, 48, szTmp, RGB (150, 255, 200));
		TextOut2 (hDC, 16, 64, "キャラ作成日:", RGB (200, 200, 200));
		wsprintf (szTmp, "%04d/%02d/%02d",
				pChar->wMakeYear, pChar->wMakeMonth, pChar->wMakeDay);
		TextOut2 (hDC, 16 + 8 * 14, 64, szTmp, RGB (150, 255, 200));

	} else {
		TextOut2 (hDC, 16, 16, "未作成です。", RGB (255, 255, 255));
	}
	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowLOGINMENUCHARMAKE										 */
/* 内容：ウィンドウの描画(ログインメニューのキャラ作成)						 */
/* 日付：2003/07/28															 */
/* ========================================================================= */
void DrawWindowLOGINMENUCHARMAKE(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 16, "名前(半角14字以内)：", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMAND												 */
/* 内容：ウィンドウの描画(コマンド)											 */
/* 日付：2003/05/05															 */
/* ========================================================================= */
void DrawWindowCOMMAND(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16 + (pWnd->nData1 % 2) * 64, 16 + pWnd->nData1 / 2 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 48, 0, "コマンド", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 48, 0, "コマンド", RGB (255, 255, 255));
	COLORREF cl;

	if (pChar->byGhost == CHARGHOST_DEFSPECTATOR) {
		TextOut2 (hDC, 32, 16, "観戦をやめる", RGB (255, 255, 255));
		SelectObject (hDC, hFontOld);
		pWnd->pDib->Unlock ();
		pWnd->dwTimeDrawStart = timeGetTime ();
		DrawCursor (pWnd, 16, 16);
		return;
	}
	TextOut2 (hDC, 16 * 2, 16, "話す",		RGB (255, 255, 255));
	cl = RGB (255, 255, 255);
	if (pChar->dwTimeTurnMagicLV) {
		cl = RGB (128, 128, 128);
	}
	TextOut2 (hDC, 16 * 6, 16, "特技",		cl);
	TextOut2 (hDC, 16 * 2, 32, "強さ",		RGB (255, 255, 255));
	TextOut2 (hDC, 16 * 6, 32, "道具",		RGB (255, 255, 255));
	TextOut2 (hDC, 16 * 2, 48, "装備",		RGB (255, 255, 255));
	TextOut2 (hDC, 16 * 6, 48, "調べる",	RGB (255, 255, 255));
	TextOut2 (hDC, 16 * 2, 64, "仲間",		RGB (255, 255, 255));
	TextOut2 (hDC, 16 * 6, 64, "取引",		RGB (255, 255, 255));
	TextOut2 (hDC, 16 * 2, 80, "扉",		RGB (255, 255, 255));
	TextOut2 (hDC, 16 * 6, 80, "その他",	RGB (255, 255, 255));
	if (pWnd->nData2) {
		TextOut2 (hDC, 16 * 2, 96, "目的",		RGB (255, 255, 255));
	}

	SelectObject (hDC, hFontOld);

	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16 + (pWnd->nData1 % 2) * 64, 16 + pWnd->nData1 / 2 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDETC												 */
/* 内容：ウィンドウの描画(その他コマンド)									 */
/* 日付：2003/08/03															 */
/* ========================================================================= */
void DrawWindowCOMMANDETC(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 48, 0, "その他", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 48, 0, "その他", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 * 1, "ログ保存", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 2, "自己紹介メッセージ確認", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 3, "自己紹介メッセージ設定", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 4, "名前の色設定", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 5, "パスワードの変更", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 6, "管理人呼び出し", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 7, "人の多い場所", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 8, "オプション", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDOPTION											 */
/* 内容：ウィンドウの描画(オプションコマンド)								 */
/* 日付：2003/09/07															 */
/* ========================================================================= */
void DrawWindowCOMMANDOPTION(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 48, 0, "オプション", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 48, 0, "オプション", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 * 1, "発言徐々に消えるON/OFF", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 2, "音楽ON/OFF", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 3, "吹き出し効果音ON/OFF", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 4, "吹き出しウィンドウON/OFF", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 5, "CPU活動具合切り替え", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 6, "音量(曲)", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 7, "音量(効果音)", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 8, "天候の描画ON/OFF", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 9, "タイトル画面のスキップ", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 10, "発言の音ON/OFF", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 11, "特技ショートカットの帯", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDOPTIONVOLSOUND									 */
/* 内容：ウィンドウの描画(効果音音量設定)									 */
/* 日付：2003/11/30															 */
/* ========================================================================= */
static void DrawVolumeWindow(PWNDINFO pWnd, char *pszTitle)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame (pWnd);
	pWnd->pDib->FillRect (16, 36, 152, 6, RGB (80, 80, 80));
	if (pWnd->nData1 > 0) {
		pWnd->pDib->FillRect (16, 36, 152 * pWnd->nData1 / VOLUME_LEVEL_MAX, 6, RGB (160, 208, 255));
	}

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	COLORREF crText = RGB (255, 255, 255);
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 48, 0, pszTitle, crText);
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 48, 0, pszTitle, crText);
	TextOut2 (hDC, 16, 16, "X:保存 Z/Enter:閉じる", crText);

	char szValue[16];
	wsprintf (szValue, "%2d / %d", pWnd->nData1, VOLUME_LEVEL_MAX);
	TextOut2 (hDC, 176, 32, szValue, crText);
	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

void DrawWindowCOMMANDOPTIONVOLSOUND(PWNDINFO pWnd)
{
	DrawVolumeWindow (pWnd, "音量(効果音)");
}

void DrawWindowCOMMANDOPTIONVOLMUSIC(PWNDINFO pWnd)
{
	DrawVolumeWindow (pWnd, "音量(曲)");
}

/* ========================================================================= */
/* 関数名：DrawWindowSPEECH													 */
/* 内容：ウィンドウの描画(発言入力ウィンドウ)								 */
/* 日付：2003/05/05															 */
/* ========================================================================= */
void DrawWindowSPEECH(PWNDINFO pWnd)
{
	char szTmp[64];

	if (pWnd->dwTimeDrawStart) {
		InvalidateRect (g_hWndSpeech, NULL, FALSE);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	strcpy (szTmp, "チャット");
	switch (g_bySpeechMode) {
	case 1:
		strcat (szTmp, "(画面内放送)");
		break;
	case 2:
		strcat (szTmp, "(マップ内放送)");
		break;
	case 3:
		/* パーティを抜けた後は普通の発言になる（ChatMsgProc） */
		if (g_aPartyInfo.GetSize () > 0) {
			strcat (szTmp, "(パーティ)");
		}
		break;
	}
	TextOut2 (hDC, 16, 0, szTmp, RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, szTmp, RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowMSG													 */
/* 内容：ウィンドウの描画(メッセージ)										 */
/* 日付：2003/06/11															 */
/* ========================================================================= */
/* メッセージの先頭 nLen バイトの目印（描き足してよいか確かめる用） */
static DWORD MsgDrawHash(LPCSTR pszMsg, int nLen)
{
	DWORD dwHash = 2166136261u;
	for (int i = 0; i < nLen; i ++) {
		dwHash = (dwHash ^ (BYTE)pszMsg[i]) * 16777619u;
	}
	return dwHash;
}

void DrawWindowMSG(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	char szTmp[8];			/* 1 文字ぶん（UTF-8 でも入る大きさ） */
	int nChar;
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	/* 以前は行があふれるたびに描いた画像を16ドット上へずらしていたが、
	 * 黒縁取りやフォントのはみ出し（Web版のフォントは下に2ドットほどはみ出す）が
	 * マスの外に残り、ウィンドウの上下にゴミが出ていた。
	 * そこで1回目は描かずに何行ずれるかだけ数え、2回目にずれた後の位置へ直接描く */
	int i, x, y, nCount, nPass;
	int nScrollTotal = 0;		/* 全部描き終わった時点でずれた行数 */
	int nDrawFrom = 0;			/* ここ（pszMsg のバイト位置）より前の文字は描いてあるので描かない */
	int nBack = 0;				/* 入力待ちの間に読み返している行数（上へ戻した分だけ下にずらして描く） */
	int nPageFrom = 0;			/* 最後の「@n」（ページ切り替え）の後ろ（pszMsg のバイト位置）。これより前の文字は消えているので描かない */
	int nPagePos = 0;
	int nPageChars = 0;			/* 今のページに出した文字の数（@n で新しいページに進んだら 0 から） */
	for (nPass = 0; nPass < 2; nPass ++) {
		BOOL bDraw = (nPass == 1);
		int nScroll = 0;		/* その文字を描く時点でずれた行数 */
		x = 16;
		y = 16;
		nCount = 0;
		nPagePos = 0;
		nPageChars = 0;
		for (i = 0; i < pWnd->nData1; i ++) {
			if (pWnd->pszMsg[i] == '@') {
				switch (pWnd->pszMsg[i + 1]) {
				case 'n':		/* ページ切り替え（入力待ちの後、窓を空にして次の文字を 1 行目から書く） */
					i ++;
					if (i + 1 < pWnd->nData1) {
						/* 次のページに進んだ：ずれた行数・行の数えも新しいページとして数え直す */
						x = 16;
						y = 16;
						nCount = 0;
						nScroll = 0;
						nPagePos = i + 1;
						nPageChars = 0;
					} else {
						/* まだ入力待ちの間は今のページを見せたままにして、入力待ちの印だけ次の行に出す（@0 と同じ） */
						nCount ++;
					}
					continue;

				case '0':		/* 入力待ち */
					i ++;
					x = 16;
					y += 16;
					nCount ++;
					continue;

				case '1':		/* 改行 */
					i ++;
					x = 16;
					y += 16;
					nCount ++;
					if (y > pWnd->nCy - 32) {
						nScroll ++;
						y = pWnd->nCy - 32;
						nCount = pWnd->nCy / 16 - 3;
					}
					continue;

				case '2':		/* 点滅無しで入力待ち */
					i ++;
					continue;

				case '3':		/* 効果音 */
					i += 3;
					continue;

				case '4':		/* アイテム取得 */
					i += 6;
					continue;

				case '8':		/* 復活座標指定 */
					i += 10;
					continue;

				case 'k':		/* 復活位置の「はい・いいえ」待ち（クライアントで差し込む） */
					i ++;
					continue;

				case 'y':		/* 会話データの「はい・いいえ」待ち（サーバーが台詞の最後に付ける） */
					i ++;
					continue;

				case 'v':		/* 台詞の途中の「ここで反映」（字は出さない。行・ページの長さにも数えない） */
					i ++;
					continue;

				case '9':		/* キャラ画像記録 */
					i += 6;
					continue;
				}
			}
			/* 1 文字ぶん取り出す */
			nChar = max (SboTextCharLen (&pWnd->pszMsg[i]), 1);
			ZeroMemory (szTmp, sizeof (szTmp));
			CopyMemory (szTmp, &pWnd->pszMsg[i], nChar);
			i += (nChar - 1);
			if (x > pWnd->nCx - 32) {
				x = 16;
				y += 16;
				nCount ++;
			}
			if (y > pWnd->nCy - 32) {
				nScroll ++;
				y = pWnd->nCy - 32;
				nCount = pWnd->nCy / 16 - 3;
			}
			if (bDraw && (i - (nChar - 1) >= nDrawFrom) && (i - (nChar - 1) >= nPageFrom)) {
				/* この後にずれる行数だけ上に描く。上へはみ出す行は描かない */
				int yDraw = y - (nScrollTotal - nBack - nScroll) * 16;
				if ((yDraw >= 16) && (yDraw <= pWnd->nCy - 32)) {
					TextOut2 (hDC, x, yDraw, szTmp, RGB (255, 255, 255));
				}
			}
			/* 半角は 8 ドット、全角は 16 ドット進む */
			x += 8 * SboTextCharWidth (szTmp);
			nPageChars ++;
		}
		nScrollTotal = nScroll;
		pWnd->bMsgPageBlank = (nPageChars == 0);

		if (nPass == 0) {
			nPageFrom = nPagePos;
			/* 読み返せるのは入力待ちの間だけ。上にずれた行数より多くは戻さない */
			pWnd->nMsgScrollMax = nScrollTotal;
			if ((pWnd->nData2 == 1) || (pWnd->nData2 == 2)) {
				pWnd->nMsgBackLine = min (max (pWnd->nMsgBackLine, 0), nScrollTotal);
			} else {
				pWnd->nMsgBackLine = 0;
			}
			nBack = pWnd->nMsgBackLine;

			/* ページが変わっていたら（描いた時と @n の後ろの位置が違う）必ず窓を空にする。
			   描いた後に @n の先へ文字が進み、新しいページが同じ行数だけずれていると、
			   ずれた行数だけでは前のページと見分けられず、空にしないまま重ねて描いていた。
			   1 文字ずつ流している途中で、前に描いた後ろへ文字が増えただけなら、増えた文字だけ描き足す。
			   これまでは 1 文字増えるたびに枠から全部の文字を描き直していて、
			   長いメッセージほど重く、スマホでは文字の流れや効果音が遅れていた */
			nDrawFrom = 0;
			if ((nBack == 0) && (pWnd->nMsgDrawLen > 0) && (pWnd->nMsgDrawLen <= pWnd->nData1) &&
					((pWnd->nData2 == 0) || (pWnd->nData2 == MSGSTATE_TALKVIEW)) && (pWnd->nMsgDrawScroll == nScrollTotal) && (nPageFrom == pWnd->nMsgDrawPage) &&
					(pWnd->dwMsgDrawHash == MsgDrawHash (pWnd->pszMsg, pWnd->nMsgDrawLen))) {
				nDrawFrom = pWnd->nMsgDrawLen;
			} else {
				DrawWindowFrame (pWnd);
			}
		}
	}

	/* 入力待ちの印は点滅で消すので、待っている間は毎回全部描き直す */
	if (((pWnd->nData2 == 0) || (pWnd->nData2 == MSGSTATE_TALKVIEW)) && (pWnd->nData1 > 0)) {
		pWnd->nMsgDrawLen		= pWnd->nData1;
		pWnd->nMsgDrawScroll	= nScrollTotal;
		pWnd->nMsgDrawPage		= nPageFrom;
		pWnd->dwMsgDrawHash		= MsgDrawHash (pWnd->pszMsg, pWnd->nData1);
	} else {
		pWnd->nMsgDrawLen = 0;
	}

	/* 入力待ちの間は、上下キーで読み返せることを枠の▲▼で知らせる
	   （上に隠れた行があれば▲、読み返していて下に続きがあれば▼）。
	   「はい・いいえ」など別の窓がキーを受けている時は読み返せないので出さない */
	if (((pWnd->nData2 == 1) || (pWnd->nData2 == 2)) && (g_dwActiveMsgID == pWnd->dwID)) {
		DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, nScrollTotal - nBack, 1, 1 + nScrollTotal);
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	/* 入力待ち？（読み返している間は最後の行が見えないので印も出さない） */
	if ((pWnd->nData2 == 1) && (nBack == 0)) {
		if (pWnd->byAnime) {
			pWnd->pDib->Blt (16 * 11, 16 + nCount * 16, 16, 16, g_pDibSystem, 48, 48, TRUE);
		}
	}
}

/* ========================================================================= */
/* 関数名：DrawWindowMALEFAMALE												 */
/* 内容：ウィンドウの描画(男女)												 */
/* 日付：2003/07/29															 */
/* ========================================================================= */
void DrawWindowMALEFAMALE(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 32, 16, "おとこ", clText);
	TextOut2 (hDC, 32, 32, "おんな", clText);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowDELETECONFIRM											 */
/* 内容：ウィンドウの描画(削除確認)											 */
/* 日付：2004/01/16															 */
/* ========================================================================= */
void DrawWindowDELETECONFIRM(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "削除？", clText);
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "削除？", clText);
	TextOut2 (hDC, 32, 16, "はい", clText);
	TextOut2 (hDC, 32, 32, "いいえ", clText);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowNAMECOLOR												 */
/* 内容：ウィンドウの描画(名前の色設定)										 */
/* 日付：2003/09/20															 */
/* ========================================================================= */
void DrawWindowNAMECOLOR(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 32, 0, "名前の色設定", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 32, 0, "名前の色設定", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 * 1, "赤", aColorTbl[0]);
	TextOut2 (hDC, 32, 16 * 2, "黄", aColorTbl[1]);
	TextOut2 (hDC, 32, 16 * 3, "緑", aColorTbl[2]);
	TextOut2 (hDC, 32, 16 * 4, "青緑", aColorTbl[3]);
	TextOut2 (hDC, 32, 16 * 5, "青", aColorTbl[4]);
	TextOut2 (hDC, 32, 16 * 6, "紫", aColorTbl[5]);
	TextOut2 (hDC, 32, 16 * 7, "白", aColorTbl[6]);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDITEM											 */
/* 内容：ウィンドウの描画(道具)												 */
/* 日付：2003/08/26															 */
/* ========================================================================= */
void DrawWindowCOMMANDITEM(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	/* 入れ替え中(dwData=1+選んだ番号)は題字を「入れ替え」にして、選んだ行を黄色で描く */
	char szTitle[16];
	wsprintf (szTitle, "%s", pWnd->dwData ? "入れ替え" : "道具");
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, pWnd->dwData ? 32 : 48, 0, szTitle, RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, pWnd->dwData ? 32 : 48, 0, szTitle, RGB (255, 255, 255));

	char szTmp[128];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	int i, nEquNo = -1, nCount = GetItemCount (g_nMyCharID), nRows = GetItemListRows (g_nMyCharID);
	/* 手持ちは byData1 から窓の行数ぶんだけ描く（10行を超える分はスクロール） */
	for (i = 0; i < pWnd->nData2; i ++) {
		int nNo = pWnd->byData1 + i;
		if (nNo >= nRows) {
			break;
		}
		/* 大事な物を持っている時だけ、最後の行に「大事な物…」 */
		if (nNo >= nCount) {
			TextOut2 (hDC, 32, 16 + i * 16, "大事な物…", RGB (255, 255, 255));
			break;
		}
		PITEMINFO pItem = g_aItemInfo[pChar->waItem[nNo]];
		wsprintf (szTmp, "%s", ItemNameOf (pChar->waItem[nNo]));
		TextOut2 (hDC, 32, 16 + i * 16, szTmp,
				((pWnd->dwData != 0) && ((int)pWnd->dwData - 1 == nNo)) ? RGB (255, 255, 0) : RGB (255, 255, 255));

		/* ショートカットに登録している番号（1〜5キーで登録・解除。種類IDで覚えているので同じ品は全部に付く） */
		int nKey = GetItemKeyNo (pChar->waItem[nNo]);
		if (nKey >= 0) {
			wsprintf (szTmp, "%d", nKey + 1);
			TextOut2 (hDC, pWnd->nCx - 24, 16 + i * 16, szTmp, RGB (255, 230, 100));
		}

		for (int j = 0; j < 10; j ++) {
			if (pChar->waEqu[j] == nNo) {
				nEquNo = 16 + i * 16;
				pWnd->pDib->Blt (16, nEquNo, 8, 16, g_pDibSystem, 64, 16, TRUE);
			}
		}
	}

	/* 上や下にまだ品がある時は、枠の上下に▲▼を出す */
	DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, pWnd->byData1, pWnd->nData2, nRows);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowIMPORTANT												 */
/* 内容：ウィンドウの描画(大事な物の一覧。見るだけ)							 */
/* ========================================================================= */
void DrawWindowIMPORTANT(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 32, 0, "大事な物", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 32, 0, "大事な物", RGB (255, 255, 255));

	char szTmp[128];
	int i, nCount = GetImportantCount (g_nMyCharID);
	/* byData1 から窓の行数ぶんだけ描く（10行を超える分はスクロール） */
	for (i = 0; i < pWnd->nData2; i ++) {
		int nNo = pWnd->byData1 + i;
		if (nNo >= nCount) {
			break;
		}
		int nItemID = GetImportantItem (g_nMyCharID, nNo);
		if ((nItemID <= 0) || (nItemID >= g_aItemInfo.GetSize ())) {
			continue;
		}
		wsprintf (szTmp, "%s", g_aItemInfo[nItemID]->szName);
		TextOut2 (hDC, 32, 16 + i * 16, szTmp, RGB (255, 255, 255));
	}

	/* 上や下にまだ品がある時は、枠の上下に▲▼を出す */
	DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, pWnd->byData1, pWnd->nData2, nCount);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDITEMPROC										 */
/* 内容：ウィンドウの描画(道具処理選択)										 */
/* 日付：2003/08/26															 */
/* ========================================================================= */
void DrawWindowCOMMANDITEMPROC(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16, "使う", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 32, "捨てる", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 48, "並べ替え", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSORTMENU												 */
/* 内容：ウィンドウの描画(並べ替え：入れ替え・種類順・50音順)				 */
/* 日付：2026/11/11															 */
/* ========================================================================= */
void DrawWindowSORTMENU(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16, "入れ替え", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 32, "種類順", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 48, "50音順", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDITEMCHAR										 */
/* 内容：ウィンドウの描画(道具使う相手選択)									 */
/* 日付：2003/11/11															 */
/* ========================================================================= */
void DrawWindowCOMMANDITEMCHAR(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "誰に？", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "誰に？", RGB (255, 255, 255));
	int i;
	for (i = 0; i < g_aUseCharInfo.GetSize (); i ++) {
		TextOut2 (hDC, 32, 16 + 16 * i, g_aUseCharInfo[i]->szName, RGB (255, 255, 255));
	}
	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSHOP													 */
/* 内容：ウィンドウの描画(店)												 */
/* 日付：2003/09/21															 */
/* ========================================================================= */
void DrawWindowSHOP(PWNDINFO pWnd)
{
	if (g_bProcShopConfirm) {
		DrawWindowSHOP_CONF (pWnd);
		return;

	} else {
		switch (g_nProcShopState) {
		case SHOPMSG_BUY:	DrawWindowSHOP_BUY (pWnd);		return;
		case SHOPMSG_SELL:	DrawWindowSHOP_SELL (pWnd);		return;
		}
	}

	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16, "買いにきた", clText);
	TextOut2 (hDC, 32, 32, "売りにきた", clText);
	TextOut2 (hDC, 32, 48, "やめる", clText);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSHOP_BUY												 */
/* 内容：ウィンドウの描画(店:売り物一覧)									 */
/* 日付：2003/09/21															 */
/* ========================================================================= */
void DrawWindowSHOP_BUY(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	PSHOPINFO pShop = &g_pMapInfo->pShopInfo[g_nProcShopID];
	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	char szTmp[128];
	for (int i = 0; i < pShop->byCountItem; i ++) {
		PITEMINFO pItem = g_aItemInfo[pShop->awItem[i]];
		wsprintf (szTmp, "%s", ItemNameOf (pShop->awItem[i]));
		TextOut2 (hDC, 32, 16 + i * 16, szTmp, clText);

		wsprintf (szTmp, "%6dG", pItem->dwGold);
		TextOut2 (hDC, 32 + 16 * 15, 16 + i * 16, szTmp, clText);
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSHOP_SELL												 */
/* 内容：ウィンドウの描画(店:売る物一覧)									 */
/* 日付：2003/11/22															 */
/* ========================================================================= */
void DrawWindowSHOP_SELL(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	PSHOPINFO pShop = &g_pMapInfo->pShopInfo[g_nProcShopID];
	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	char szTmp[128];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	int i, nEquNo = -1, nCount = GetItemCount (g_nMyCharID);
	/* 手持ちは byData1 から窓の行数ぶんだけ描く（10行を超える分はスクロール） */
	for (i = 0; i < pWnd->nData2; i ++) {
		int nNo = pWnd->byData1 + i;
		if (nNo >= nCount) {
			break;
		}
		PITEMINFO pItem = g_aItemInfo[pChar->waItem[nNo]];
		wsprintf (szTmp, "%s", ItemNameOf (pChar->waItem[nNo]));
		TextOut2 (hDC, 32, 16 + i * 16, szTmp, RGB (255, 255, 255));

		for (int j = 0; j < 10; j ++) {
			if (pChar->waEqu[j] == nNo) {
				nEquNo = 16 + i * 16;
				pWnd->pDib->Blt (16, nEquNo, 8, 16, g_pDibSystem, 64, 16, TRUE);
			}
		}
	}

	/* 上や下にまだ品がある時は、枠の上下に▲▼を出す */
	DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, pWnd->byData1, pWnd->nData2, nCount);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSHOP_CONF												 */
/* 内容：ウィンドウの描画(店:確認)											 */
/* 日付：2003/09/21															 */
/* ========================================================================= */
void DrawWindowSHOP_CONF(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16, "はい", clText);
	TextOut2 (hDC, 32, 32, "いいえ", clText);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSPEECHEDIT												 */
/* 内容：ウィンドウの描画(自己紹介設定入力ウィンドウ)						 */
/* 日付：2003/09/26															 */
/* ========================================================================= */
void DrawWindowSPEECHEDIT(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		InvalidateRect (g_hWndSpeech, NULL, FALSE);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "自己紹介メッセージ設定", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "自己紹介メッセージ設定", RGB (255, 255, 255));
	COLORREF clText = RGB (255, 255, 255);

	TextOut2 (hDC, 32, 16, "ESCキーでキャンセル", clText);
	TextOut2 (hDC, 32, 32, "改行は｢@1｣､入力待ちは｢@0｣か｢@2｣", clText);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDSTATUS											 */
/* 内容：ウィンドウの描画(強さ)												 */
/* 日付：2003/09/28															 */
/* ========================================================================= */
void DrawWindowCOMMANDSTATUS(PWNDINFO pWnd)
{
	char szTmp[128];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	PJOBINFO pInfo = NULL;

	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame2 (pWnd, 0, 0, 16 * 10, 16 * 7);
	DrawWindowFrame2 (pWnd, 0, 16 * 7, 16 * 10, 16 * 13);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	if (pChar->byJOB < g_JobInfo.GetCount ()) {
		pInfo = g_JobInfo.GetPtr (pChar->byJOB);
	}

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 32, 0, pChar->szName, RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 7, "強さ", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 32, 0, pChar->szName, RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 7, "強さ", RGB (255, 255, 255));

	wsprintf (szTmp, "職業:");
	TextOut2 (hDC, 16, 16, szTmp, RGB (200, 200, 200));
	if (pInfo) {
		TextOut2 (hDC, 16 + 8 * 6, 16, pInfo->pszName, RGB (150, 255, 200));
	}

	TextOut2 (hDC, 16, 16 + 16 * 1, "性別:", RGB (200, 200, 200));
	if (pChar->bySaveFlg & CHARINFOSAVEFLG_FEMALE) {
		TextOut2 (hDC, 16 + 8 * 6, 16 + 16 * 1, "女", RGB (150, 255, 200));
	} else {
		TextOut2 (hDC, 16 + 8 * 6, 16 + 16 * 1, "男", RGB (150, 255, 200));
	}
	TextOut2 (hDC, 16, 16 + 16 * 2, "レベル:", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->byLevel);
	TextOut2 (hDC, 16 + 8 * 8, 16 + 16 * 2, szTmp, RGB (150, 255, 200));
	TextOut2 (hDC, 16, 16 + 16 * 3, "HP    :", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->wHP);
	TextOut2 (hDC, 16 + 8 * 8, 16 + 16 * 3, szTmp, RGB (150, 255, 200));
	TextOut2 (hDC, 16, 16 + 16 * 4, "Mana  :", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->wMana);
	TextOut2 (hDC, 16 + 8 * 8, 16 + 16 * 4, szTmp, RGB (150, 255, 200));

	RECT rect;
	int x, y;

	x = 32 + 16 * 0;
	y = 16 + 16 * 7;
	TextOut2 (hDC, x, y, "力      :", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->byPW);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_PW, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "素早さ  :", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->byDEX);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_DEX, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "体力    :", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->byST);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_ST, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "賢さ    :", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->byIT);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_IT, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "運のよさ:", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->byLK);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_LK, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "最大HP  :", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->wMaxHP);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_MAXHP, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "最大Mana:", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->wMaxMana);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_MAXMANA, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "攻撃力　:", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->wAT);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_AT, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "守備力　:", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->wDF);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_DF, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "魔法防御:", RGB (200, 200, 200));
	wsprintf (szTmp, "%d", pChar->wDFMagic);
	TextOut2 (hDC, x + 8 * 10, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_DFMAGIC, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "Exp:", RGB (200, 200, 200));
	wsprintf (szTmp, "%u", pChar->dwExp);
	TextOut2 (hDC, x + 8 * 5, y, szTmp, RGB (150, 255, 200));
//	GetSystemGrpRectStatus (STATUSTYPE_DFMAGIC, &rect);
//	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDEQU												 */
/* 内容：ウィンドウの描画(装備)												 */
/* 日付：2003/10/13															 */
/* ========================================================================= */
void DrawWindowCOMMANDEQU(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame2 (pWnd, 0, 0, 16 * 12, 16 * 8);
	DrawWindowFrame2 (pWnd, 0, 16 * 8, 16 * 12, 16 * 11);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	int i;
	char szTmp[128];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	SetBkColor (hDC, RGB (40, 40, 40));
	SetBkMode (hDC, TRANSPARENT);

	wsprintf (szTmp, "　　攻撃力:%3d", pChar->wAT);
	TextOut2 (hDC, 32, 16 + 16 * 0, szTmp, RGB (255, 255, 255));
	wsprintf (szTmp, "　守備力:%3d", pChar->wDF);
	TextOut2 (hDC, 48, 16 + 16 * 3, szTmp, RGB (255, 255, 255));

	PITEMINFO pItem;
	PWNDINFO pWndSub = (PWNDINFO)pWnd->pChild;
	/* 武器 */
	if (pWndSub->byData1 == 0) {
		if (pWndSub->nData1 == pWndSub->nData2 - 1) {
			wsprintf (szTmp, "%3d", pChar->byPW);
		} else {
			WORD wWeapon = pChar->waItem[GetItemCountTypeNoEqu (g_nMyCharID, ITEMTYPE_WEAPON, pWndSub->nData1)];
			pItem = g_aItemInfo[wWeapon];
			wsprintf (szTmp, "%3d", pChar->byPW + ItemValueOf (wWeapon));
		}
		TextOut2 (hDC, 124 + 2, 16 + 16 * 2, szTmp, RGB (255, 255, 255));

	/* 武器以外 */
	} else {
		int nTmp = pChar->byST / 2, nCount = GetItemCount (g_nMyCharID);

		for (i = 0; i < nCount; i ++) {
			PITEMINFO pItem = g_aItemInfo[pChar->waItem[i]];
			BYTE byType;
			switch (pItem->byType) {
			case ITEMTYPE_ARMOR:
			case ITEMTYPE_SHILD:
			case ITEMTYPE_HELMET:
			case ITEMTYPE_EQU_HAND:
			case ITEMTYPE_EQU_LEG:
			case ITEMTYPE_EQU_ACC1:
			case ITEMTYPE_EQU_ACC2:
			case ITEMTYPE_EQU_ACC3:
				break;
			default:
				continue;
			}
			switch (pWndSub->byData1) {
			case 1:	byType = ITEMTYPE_ARMOR;	break;
			case 2:	byType = ITEMTYPE_SHILD;	break;
			case 3:	byType = ITEMTYPE_HELMET;	break;
			case 4:	byType = ITEMTYPE_EQU_HAND;	break;
			case 5:	byType = ITEMTYPE_EQU_LEG;	break;
			case 6:	byType = ITEMTYPE_EQU_ACC1;	break;
			case 7:	byType = ITEMTYPE_EQU_ACC2;	break;
			case 8:	byType = ITEMTYPE_EQU_ACC3;	break;
			default:
				continue;
			}
			if (i == GetItemCountTypeNoEqu (g_nMyCharID, byType, pWndSub->nData1)) {
				nTmp += ItemValueOf (pChar->waItem[i]);
				continue;
			}
			if (byType == pItem->byType) {
				continue;
			}
			for (int j = 0; j < 9; j ++) {
				if (i == pChar->waEqu[j]) {
					if (byType != pItem->byType) {
						nTmp += ItemValueOf (pChar->waItem[i]);
						break;
					}
				}
			}
		}
		wsprintf (szTmp, "%3d", nTmp);
		TextOut2 (hDC, 124 + 2, 16 + 16 * 5, szTmp, RGB (255, 255, 255));
	}

	/* 装備品の表示 */
	for (i = 0; i < 9; i ++) {
		if (pChar->waEqu[i] != 0xFFFF) {
			pItem = g_aItemInfo[pChar->waItem[pChar->waEqu[i]]];
			wsprintf (szTmp, "%s", ItemNameOf (pChar->waItem[pChar->waEqu[i]]));
			TextOut2 (hDC, 32, 16 * (9 + i), szTmp, RGB (255, 255, 255));

			RECT rect;
			GetSystemGrpRect (pItem->byType, &rect);
			pWnd->pDib->Blt (16, 16 * (9 + i), 16, 16, g_pDibSystem,
					rect.left, rect.top, TRUE);
		}
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();

	int nY = 32;
	if (pWndSub->byData1 >= 1) {
		nY = 80;
	}
	pWnd->pDib->Blt (134, nY, 16, 9, g_pDibSystem, 48, 48, TRUE);

	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDEQUSUB											 */
/* 内容：ウィンドウの描画(装備(種類別))										 */
/* 日付：2003/10/13															 */
/* ========================================================================= */
void DrawWindowCOMMANDEQUSUB(PWNDINFO pWnd)
{
#if 0
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	char szTmp[64];
	RECT rect;
	int nX = 0;

	switch (pWnd->byData1) {
	case 0:		strcpy (szTmp, "武器");
				GetSystemGrpRect (ITEMTYPE_WEAPON, &rect);
				nX = 16 * 4 + 8;
				break;
	case 1:		strcpy (szTmp, "鎧");
				GetSystemGrpRect (ITEMTYPE_ARMOR, &rect);
				nX = 16 * 5;
				break;
	case 2:		strcpy (szTmp, "盾");
				GetSystemGrpRect (ITEMTYPE_SHILD, &rect);
				nX = 16 * 5;
				break;
	case 3:		strcpy (szTmp, "兜");
				GetSystemGrpRect (ITEMTYPE_HELMET, &rect);
				nX = 16 * 5;
				break;
	case 4:		strcpy (szTmp, "小手");
				GetSystemGrpRect (ITEMTYPE_EQU_HAND, &rect);
				nX = 16 * 4 + 8;
				break;
	case 5:		strcpy (szTmp, "靴");
				GetSystemGrpRect (ITEMTYPE_EQU_LEG, &rect);
				nX = 16 * 5;
				break;
	case 6:		strcpy (szTmp, "首飾り");
				GetSystemGrpRect (ITEMTYPE_EQU_ACC1, &rect);
				nX = 16 * 4;
				break;
	case 7:		strcpy (szTmp, "指輪１");
				GetSystemGrpRect (ITEMTYPE_EQU_ACC2, &rect);
				nX = 16 * 4;
				break;
	case 8:		strcpy (szTmp, "指輪２");
				GetSystemGrpRect (ITEMTYPE_EQU_ACC3, &rect);
				nX = 16 * 4;
				break;
	}
	TextOut2 (hDC, nX + 16, 0, szTmp, RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, nX + 16, 0, szTmp, RGB (255, 255, 255));

	if (nX) {
		pWnd->pDib->Blt (nX, 0, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);
	}

	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	int i, nY = 16, nEquNo = -1, nCount = GetItemCount (g_nMyCharID);
	for (i = 0; i < nCount; i ++) {
		BYTE byType;
		PITEMINFO pItem = g_aItemInfo[pChar->waItem[i]];
		switch (pWnd->byData1) {
		case 0:	byType = ITEMTYPE_WEAPON;	break;
		case 1:	byType = ITEMTYPE_ARMOR;	break;
		case 2:	byType = ITEMTYPE_SHILD;	break;
		case 3:	byType = ITEMTYPE_HELMET;	break;
		case 4:	byType = ITEMTYPE_EQU_HAND;	break;
		case 5:	byType = ITEMTYPE_EQU_LEG;	break;
		case 6:	byType = ITEMTYPE_EQU_ACC1;	break;
		case 7:	byType = ITEMTYPE_EQU_ACC2;	break;
		case 8:	byType = ITEMTYPE_EQU_ACC3;	break;
		default:
			continue;
		}
		if (pItem->byType != byType) {
			continue;
		}

		/* 性別による使えるかチェック */
		if (CheckItemSexDistinction (pItem, pChar) == FALSE) {
			continue;
		}

		WORD wNo;
		BOOL bEqu;

		bEqu = FALSE;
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

		case ITEMTYPE_EQU_HAND:	/* 装備(小手) */
			{
				PITEMINFO_EQU_HAND pInfo;

				pInfo = (PITEMINFO_EQU_HAND)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;

		case ITEMTYPE_EQU_LEG:	/* 装備(靴) */
			{
				PITEMINFO_EQU_LEG pInfo;

				pInfo = (PITEMINFO_EQU_LEG)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;

		case ITEMTYPE_EQU_ACC1:	/* 装備(首飾り) */
			{
				PITEMINFO_EQU_ACC1 pInfo;

				pInfo = (PITEMINFO_EQU_ACC1)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;

		case ITEMTYPE_EQU_ACC2:	/* 装備(指輪1) */
			{
				PITEMINFO_EQU_ACC2 pInfo;

				pInfo = (PITEMINFO_EQU_ACC2)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;

		case ITEMTYPE_EQU_ACC3:	/* 装備(指輪2) */
			{
				PITEMINFO_EQU_ACC3 pInfo;

				pInfo = (PITEMINFO_EQU_ACC3)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;
		}

		bEqu = CheckEquUserInfo (wNo, pChar->byJOB);
		if (bEqu == FALSE) {
			continue;
		}

		wsprintf (szTmp, "%s", ItemNameOf (pChar->waItem[i]));
		TextOut2 (hDC, 32, nY, szTmp, RGB (255, 255, 255));

		if (pChar->waEqu[pWnd->byData1] == i) {
			pWnd->pDib->Blt (16, nY, 8, 16, g_pDibSystem, 64, 16, TRUE);
			nEquNo = nY;
		}
			
		nY += 16;
	}

	TextOut2 (hDC, 16 * 2, nY, "装備しない", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16 * 2, nY, "装備しない", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	
	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
	pWnd->dwTimeDrawStart = timeGetTime ();
#else
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	char szTmp[128];

	SetBkMode (hDC, TRANSPARENT);

	wsprintf (szTmp, "攻撃力:%d 守備力:%d", pWnd->nData1, pWnd->nData2);
	TextOut2 (hDC, 16, 16, szTmp, RGB (255, 255, 255));
	/* 魔法防御（首飾り・指輪で上がる） */
	wsprintf (szTmp, "魔法防御:%d", (int)pWnd->dwData);
	TextOut2 (hDC, 16, 32, szTmp, RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	
	pWnd->dwTimeDrawStart = timeGetTime ();
#endif
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDEQUSELECT										 */
/* 内容：ウィンドウの描画(装備(選択))										 */
/* 日付：2005/04/12															 */
/* ========================================================================= */
void DrawWindowCOMMANDEQUSELECT(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	char szTmp[64];
	RECT rect;
	int nX = 0;

	switch (pWnd->byData1) {
	case ITEMTYPE_WEAPON:		strcpy (szTmp, "武器");
				GetSystemGrpRect (ITEMTYPE_WEAPON, &rect);
				nX = 16 * 4 + 8;
				break;
	case ITEMTYPE_ARMOR:		strcpy (szTmp, "鎧");
				GetSystemGrpRect (ITEMTYPE_ARMOR, &rect);
				nX = 16 * 5;
				break;
	case ITEMTYPE_SHILD:		strcpy (szTmp, "盾");
				GetSystemGrpRect (ITEMTYPE_SHILD, &rect);
				nX = 16 * 5;
				break;
	case ITEMTYPE_HELMET:		strcpy (szTmp, "兜");
				GetSystemGrpRect (ITEMTYPE_HELMET, &rect);
				nX = 16 * 5;
				break;
	case ITEMTYPE_EQU_HAND:		strcpy (szTmp, "小手");
				GetSystemGrpRect (ITEMTYPE_EQU_HAND, &rect);
				nX = 16 * 4 + 8;
				break;
	case ITEMTYPE_EQU_LEG:		strcpy (szTmp, "靴");
				GetSystemGrpRect (ITEMTYPE_EQU_LEG, &rect);
				nX = 16 * 5;
				break;
	case ITEMTYPE_EQU_ACC1:		strcpy (szTmp, "首飾り");
				GetSystemGrpRect (ITEMTYPE_EQU_ACC1, &rect);
				nX = 16 * 4;
				break;
	case ITEMTYPE_EQU_ACC2:		strcpy (szTmp, "指輪１");
				GetSystemGrpRect (ITEMTYPE_EQU_ACC2, &rect);
				nX = 16 * 4;
				break;
	case ITEMTYPE_EQU_ACC3:		strcpy (szTmp, "指輪２");
				GetSystemGrpRect (ITEMTYPE_EQU_ACC3, &rect);
				nX = 16 * 4;
				break;
	}
	TextOut2 (hDC, nX + 16, 0, szTmp, RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, nX + 16, 0, szTmp, RGB (255, 255, 255));

	if (nX) {
		pWnd->pDib->Blt (nX, 0, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);
	}

	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	int i, nY = 16, nEquNo = -1, nCount = GetItemCount (g_nMyCharID);
	for (i = 0; i < nCount; i ++) {
		PITEMINFO pItem = g_aItemInfo[pChar->waItem[i]];
		if (pItem->byType != pWnd->byData1) {
			continue;
		}

		/* 性別による使えるかチェック */
		if (CheckItemSexDistinction (pItem, pChar) == FALSE) {
			continue;
		}

		WORD wNo;
		BOOL bEqu;

		bEqu = FALSE;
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

		case ITEMTYPE_EQU_HAND:	/* 装備(小手) */
			{
				PITEMINFO_EQU_HAND pInfo;

				pInfo = (PITEMINFO_EQU_HAND)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;

		case ITEMTYPE_EQU_LEG:	/* 装備(靴) */
			{
				PITEMINFO_EQU_LEG pInfo;

				pInfo = (PITEMINFO_EQU_LEG)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;

		case ITEMTYPE_EQU_ACC1:	/* 装備(首飾り) */
			{
				PITEMINFO_EQU_ACC1 pInfo;

				pInfo = (PITEMINFO_EQU_ACC1)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;

		case ITEMTYPE_EQU_ACC2:	/* 装備(指輪1) */
			{
				PITEMINFO_EQU_ACC2 pInfo;

				pInfo = (PITEMINFO_EQU_ACC2)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;

		case ITEMTYPE_EQU_ACC3:	/* 装備(指輪2) */
			{
				PITEMINFO_EQU_ACC3 pInfo;

				pInfo = (PITEMINFO_EQU_ACC3)pItem->pData;
				wNo = pInfo->wEqu;
			}
			break;
		}

		bEqu = CheckEquUserInfo (wNo, pChar->byJOB);
		if (bEqu == FALSE) {
			continue;
		}

		wsprintf (szTmp, "%s", ItemNameOf (pChar->waItem[i]));
		TextOut2 (hDC, 32, nY, szTmp, RGB (255, 255, 255));

		BYTE byTmp;
		switch (pWnd->byData1) {
		case ITEMTYPE_WEAPON:	byTmp = 0;	break;
		case ITEMTYPE_ARMOR:	byTmp = 1;	break;
		case ITEMTYPE_SHILD:	byTmp = 2;	break;
		case ITEMTYPE_HELMET:	byTmp = 3;	break;
		case ITEMTYPE_EQU_HAND:	byTmp = 4;	break;
		case ITEMTYPE_EQU_LEG:	byTmp = 5;	break;
		case ITEMTYPE_EQU_ACC1:	byTmp = 6;	break;
		case ITEMTYPE_EQU_ACC2:	byTmp = 7;	break;
		case ITEMTYPE_EQU_ACC3:	byTmp = 8;	break;
		}
		if (pChar->waEqu[byTmp] == i) {
			pWnd->pDib->Blt (16, nY, 8, 16, g_pDibSystem, 64, 16, TRUE);
			nEquNo = nY;
		}
			
		nY += 16;
	}

	TextOut2 (hDC, 16 * 2, nY, "装備しない", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16 * 2, nY, "装備しない", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	
	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDEQU												 */
/* 内容：ウィンドウの描画(装備)												 */
/* 日付：2005/04/11															 */
/* ========================================================================= */
void DrawWindowCOMMANDEQU2(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	int i;
	char szTmp[128], szTmp2[128];
	RECT rect;
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	PITEMINFO pItem;
	SetBkColor (hDC, RGB (40, 40, 40));
	SetBkMode (hDC, TRANSPARENT);

	for (i = 0; i < 9; i ++) {
		switch (i) {
		case 0:		strcpy (szTmp, "武器　　");
					GetSystemGrpRect (ITEMTYPE_WEAPON, &rect);
					break;
		case 1:		strcpy (szTmp, "鎧　　　");
					GetSystemGrpRect (ITEMTYPE_ARMOR, &rect);
					break;
		case 2:		strcpy (szTmp, "盾　　　");
					GetSystemGrpRect (ITEMTYPE_SHILD, &rect);
					break;
		case 3:		strcpy (szTmp, "兜　　　");
					GetSystemGrpRect (ITEMTYPE_HELMET, &rect);
					break;
		case 4:		strcpy (szTmp, "小手　　");
					GetSystemGrpRect (ITEMTYPE_EQU_HAND, &rect);
					break;
		case 5:		strcpy (szTmp, "靴　　　");
					GetSystemGrpRect (ITEMTYPE_EQU_LEG, &rect);
					break;
		case 6:		strcpy (szTmp, "首飾り　");
					GetSystemGrpRect (ITEMTYPE_EQU_ACC1, &rect);
					break;
		case 7:		strcpy (szTmp, "指輪１　");
					GetSystemGrpRect (ITEMTYPE_EQU_ACC2, &rect);
					break;
		case 8:		strcpy (szTmp, "指輪２　");
					GetSystemGrpRect (ITEMTYPE_EQU_ACC3, &rect);
					break;
		}
		if (pChar->waEqu[i] != 0xFFFF) {
			pItem = g_aItemInfo[pChar->waItem[pChar->waEqu[i]]];
			wsprintf (szTmp2, "%s%s", szTmp, ItemNameOf (pChar->waItem[pChar->waEqu[i]]));
		} else {
			strcpy (szTmp2, szTmp);
		}
		TextOut2 (hDC, 48, 16 + i * 16, szTmp2, RGB (255, 255, 255));
		SetBkMode (hDC, TRANSPARENT);
		TextOut2 (hDC, 48, 16 + i * 16, szTmp2, RGB (255, 255, 255));
		pWnd->pDib->Blt (32, 16 + i * 16, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);
	}


	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDPARTY											 */
/* 内容：ウィンドウの描画(仲間ウィンドウ)									 */
/* 日付：2004/05/30															 */
/* ========================================================================= */
void DrawWindowCOMMANDPARTY(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 32, 0, "仲間", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 32, 0, "仲間", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 * 1, "仲間に誘う", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 2, "抜ける", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 3, "分配方法", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 4, "解散", RGB (255, 255, 255));
	if (pWnd->nData2 >= 5) {
		TextOut2 (hDC, 32, 16 * 5, "傭兵と別れる", RGB (255, 255, 255));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANPARTYCHAR										 */
/* 内容：ウィンドウの描画(誘う相手選択)										 */
/* 日付：2004/05/30															 */
/* ========================================================================= */
void DrawWindowTargetChar(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	char szTitle[32];
	strcpy (szTitle, pWnd->nType == WNDTYPE_COMMANDTALK ? "誰と話す？" : "誰を？");
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, szTitle, RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, szTitle, RGB (255, 255, 255));
	int nFirst = 0;
	int nRows = pWnd->nData2;
	if (pWnd->nType == WNDTYPE_COMMANDTALK) {
		nRows = min (nRows, TALK_TARGET_VISIBLE_ROWS);
		nFirst = max (0, pWnd->nData1 - nRows + 1);
	}
	for (int i = nFirst; i < nFirst + nRows; i ++) {
		TextOut2 (hDC, 32, 16 + 16 * (i - nFirst), g_aUseCharInfo[i]->szName, RGB (255, 255, 255));
	}
	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	if (pWnd->byAnime) {
		pWnd->pDib->Blt (16, 16 + (pWnd->nData1 - nFirst) * 16, 16, 16, g_pDibSystem, 48, 0, TRUE);
	}
}

/* ========================================================================= */
/* 関数名：DrawWindowLEAVE													 */
/* 内容：ウィンドウの描画(預かり所)											 */
/* 日付：2003/11/06															 */
/* ========================================================================= */
void DrawWindowLEAVE(PWNDINFO pWnd)
{
	if (g_bProcShopConfirm) {
		return;

	} else {
		switch (g_nProcShopState) {
		case LEAVESTATE_SELECT:
		case LEAVESTATE_SELECTGET:		DrawWindowLEAVE_SELECT (pWnd);		return;
		case LEAVESTATE_ITEM:			DrawWindowLEAVE_ITEM (pWnd);		return;
		case LEAVESTATE_ITEMSELECTGET:
		case LEAVESTATE_ITEMSORTSWAP:
		case LEAVESTATE_ITEMSELECTDISPOSE:	DrawWindowLEAVE_ITEMGET (pWnd);	return;
		case LEAVESTATE_GOLD:
		case LEAVESTATE_GOLDGET:		DrawWindowLEAVE_GOLD (pWnd);		return;
		case LEAVESTATE_DISPOSEMENU:	DrawWindowLEAVE_DISPOSEMENU (pWnd);	return;
		case LEAVESTATE_DISPOSECOUNT:	DrawWindowLEAVE_DISPOSECOUNT (pWnd);	return;
		}
	}

	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16, "預ける", clText);
	TextOut2 (hDC, 32, 32, "引き取る", clText);
	TextOut2 (hDC, 32, 48, "手放す", clText);
	TextOut2 (hDC, 32, 64, "並べ替え", clText);
	TextOut2 (hDC, 32, 80, "やめる", clText);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowLEAVE_SELECT											 */
/* 内容：ウィンドウの描画(預かり所：どちらか選択)							 */
/* 日付：2003/11/06															 */
/* ========================================================================= */
void DrawWindowLEAVE_SELECT(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16, "持ち物", clText);
	TextOut2 (hDC, 32, 32, "お金", clText);
	TextOut2 (hDC, 32, 48, "やめる", clText);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowLEAVE_ITEM												 */
/* 内容：ウィンドウの描画(預かり所：アイテム選択)							 */
/* 日付：2003/11/06															 */
/* ========================================================================= */
void DrawWindowLEAVE_ITEM(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	char szTmp[128];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	int i, nEquNo = -1, nCount = GetItemCount (g_nMyCharID);
	/* 手持ちは byData1 から窓の行数ぶんだけ描く（10行を超える分はスクロール） */
	for (i = 0; i < pWnd->nData2; i ++) {
		int nNo = pWnd->byData1 + i;
		if (nNo >= nCount) {
			break;
		}
		PITEMINFO pItem = g_aItemInfo[pChar->waItem[nNo]];
		wsprintf (szTmp, "%s", ItemNameOf (pChar->waItem[nNo]));
		TextOut2 (hDC, 32, 16 + i * 16, szTmp, RGB (255, 255, 255));

		for (int j = 0; j < 10; j ++) {
			if (pChar->waEqu[j] == nNo) {
				nEquNo = 16 + i * 16;
				pWnd->pDib->Blt (16, nEquNo, 8, 16, g_pDibSystem, 64, 16, TRUE);
			}
		}
	}

	/* 上や下にまだ品がある時は、枠の上下に▲▼を出す */
	DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, pWnd->byData1, pWnd->nData2, nCount);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowLEAVE_ITEMGET											 */
/* 内容：ウィンドウの描画(預かり所：引き取るアイテム選択)					 */
/* 日付：2003/11/07															 */
/* ========================================================================= */
void DrawWindowLEAVE_ITEMGET(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	char szTmp[128];
	int i, nNo = (int)pWnd->byData1, nLen = 0;
	/* 窓の幅は預かっている全部の品の中で一番長い名前に合わせる */
	/* （見えている行だけで決めるとスクロールのたびに幅が変わってガタガタするため） */
	for (i = 0; (i < (int)g_pLeaveInfo->byCount) && (i < MAX_LEAVEITEM); i ++) {
		if (!ItemIDValid (g_pLeaveInfo->waItem[i])) {
			continue;
		}
		PITEMINFO pItem = g_aItemInfo[g_pLeaveInfo->waItem[i]];
		if (g_pLeaveInfo->byItemCount[i] > 1) {
			wsprintf (szTmp, "%s(%d)", ItemNameOf (g_pLeaveInfo->waItem[i]), g_pLeaveInfo->byItemCount[i]);
		} else {
			wsprintf (szTmp, "%s", ItemNameOf (g_pLeaveInfo->waItem[i]));
		}
		if (SboTextWidth (szTmp) > nLen) {
			nLen = SboTextWidth (szTmp);
		}
	}
	/* 見えている行数（先頭 nNo から最大10行。途中に壊れた品番があればそこまで） */
	for (i = 0; i < 10; i ++) {
		if (i + nNo >= g_pLeaveInfo->byCount) {
			break;
		}
		if (!ItemIDValid (g_pLeaveInfo->waItem[i + nNo])) {
			break;
		}
	}
	nLen += 2;
	if (nLen % 2) {
		nLen ++;
	}
	if (((g_nProcShopState == LEAVESTATE_ITEMSORTSWAP) || (g_nProcShopState == LEAVESTATE_ITEMSELECTDISPOSE)) && (nLen < 10)) {
		nLen = 10;													/* 題字「入れ替え」「手放す」と右上の▲が重ならない幅 */
	}
	SAFE_DELETE (pWnd->pDib);
	pWnd->pDib = new CImg32;
	pWnd->pDib->Create (nLen * 8 + 48, 16 * i + 32);
	pWnd->pDib->SetColorKey (RGB (40, 40, 40));
	pWnd->nData2 = i;
	DrawWindowFrame2 (pWnd, 0, 0, nLen * 8 + 48, 16 * i + 32);

	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);
	/* 並べ替え中は題字を「入れ替え」にして、選んだ行(dwData=1+絶対番号)を黄色で描く */
	if (g_nProcShopState == LEAVESTATE_ITEMSORTSWAP) {
		TextOut2 (hDC, 32, 0, "入れ替え", clText);
	} else if (g_nProcShopState == LEAVESTATE_ITEMSELECTDISPOSE) {
		TextOut2 (hDC, 32, 0, "手放す", clText);
	}
	for (i = 0; i < 10; i ++) {
		if (i + nNo >= g_pLeaveInfo->byCount) {
			break;
		}
		PITEMINFO pItem = g_aItemInfo[g_pLeaveInfo->waItem[i + nNo]];
		if (g_pLeaveInfo->byItemCount[i + nNo] > 1) {
			wsprintf (szTmp, "%s(%d)", ItemNameOf (g_pLeaveInfo->waItem[i + nNo]), g_pLeaveInfo->byItemCount[i + nNo]);
		} else {
			wsprintf (szTmp, "%s", ItemNameOf (g_pLeaveInfo->waItem[i + nNo]));
		}
		if (SboTextWidth (szTmp) > nLen) {
			nLen = SboTextWidth (szTmp);
		}
		TextOut2 (hDC, 32, 16 + i * 16, szTmp,
				((g_nProcShopState == LEAVESTATE_ITEMSORTSWAP) && (pWnd->dwData != 0) && ((int)pWnd->dwData - 1 == i + nNo)) ?
				RGB (255, 255, 0) : RGB (255, 255, 255));
	}

	/* 上や下にまだ品がある時は、枠の上下に▲▼を出す */
	DrawListScrollMark (hDC, pWnd->pDib->Width (), pWnd->pDib->Height (), nNo, pWnd->nData2, (int)g_pLeaveInfo->byCount);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowLEAVE_GOLD												 */
/* 内容：ウィンドウの描画(預かり所：預ける金額設定)							 */
/* 日付：2003/11/07															 */
/* ========================================================================= */
void DrawWindowLEAVE_GOLD(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame (pWnd);
	char szTmp[128];
	int nNo = (int)pWnd->byData1, nLen = 0;

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);
	SetBkColor (hDC, RGB (40, 40, 40));

	int nTmp = pWnd->nData1;
	if (nTmp >= 1000000) {
		nTmp -= 1000000;
	}
	wsprintf (szTmp, "%06dG", nTmp);
	if (pWnd->byAnime == 1) {
		szTmp[pWnd->byData1] = '*';
	}
	TextOut2 (hDC, 16, 16, szTmp, RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowLEAVE_DISPOSEMENU										 */
/* 内容：ウィンドウの描画(預かり所：手放す品を売る・捨てる)					 */
/* 日付：2026/11/11															 */
/* ========================================================================= */
void DrawWindowLEAVE_DISPOSEMENU(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	/* 値打ちの無い品は「売る」を灰色に */
	BOOL bSell = TRUE;
	if (g_pLeaveInfo && (g_nProcShopSelect >= 0) && (g_nProcShopSelect < g_pLeaveInfo->byCount)) {
		WORD wItem = g_pLeaveInfo->waItem[g_nProcShopSelect];
		if (ItemIDValid (wItem) && (ItemGoldOf (wItem) == 0)) {
			bSell = FALSE;
		}
	}
	TextOut2 (hDC, 32, 16, "売る", bSell ? RGB (255, 255, 255) : RGB (128, 128, 128));
	TextOut2 (hDC, 32, 32, "捨てる", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 48, "やめる", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowLEAVE_DISPOSECOUNT										 */
/* 内容：ウィンドウの描画(預かり所：手放す個数)								 */
/*       nData1=個数、nData2=最大、byData1=方法(LEAVEDISPOSE_*)				 */
/* 日付：2026/11/11															 */
/* ========================================================================= */
void DrawWindowLEAVE_DISPOSECOUNT(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame (pWnd);
	char szTmp[128];
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	wsprintf (szTmp, "%3d/%d個", pWnd->nData1, pWnd->nData2);
	TextOut2 (hDC, 16, 16, szTmp, RGB (255, 255, 255));
	if (pWnd->byData1 == LEAVEDISPOSE_SELL) {
		DWORD dwSell = 1;
		if (g_pLeaveInfo && (g_nProcShopSelect >= 0) && (g_nProcShopSelect < g_pLeaveInfo->byCount)) {
			WORD wItem = g_pLeaveInfo->waItem[g_nProcShopSelect];
			if (ItemIDValid (wItem)) {
				dwSell = max (ItemGoldOf (wItem) / 4, (DWORD)1);
			}
		}
		wsprintf (szTmp, "%7uG", dwSell * pWnd->nData1);
		TextOut2 (hDC, 16, 32, szTmp, RGB (255, 255, 0));
	} else if (pWnd->byData1 == LEAVEDISPOSE_BUY) {
		/* 買う合計金額 */
		DWORD dwPrice = 0;
		if ((g_nProcShopID >= 0) && (g_nProcShopSelect >= 0) && (g_nProcShopSelect < MAX_SHOPITEM)) {
			WORD wItem = g_pMapInfo->pShopInfo[g_nProcShopID].awItem[g_nProcShopSelect];
			if (ItemIDValid (wItem)) {
				dwPrice = g_aItemInfo[wItem]->dwGold;
			}
		}
		wsprintf (szTmp, "%7uG", dwPrice * pWnd->nData1);
		TextOut2 (hDC, 16, 32, szTmp, RGB (255, 255, 0));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDTRADE											 */
/* 内容：ウィンドウの描画(取り引きコマンド)									 */
/* 日付：2003/11/16															 */
/* ========================================================================= */
void DrawWindowCOMMANDTRADE(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "誰と？", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "誰と？", RGB (255, 255, 255));
	int i;
	for (i = 0; i < g_aUseCharInfo.GetSize (); i ++) {
		TextOut2 (hDC, 32, 16 + 16 * i, g_aUseCharInfo[i]->szName, RGB (255, 255, 255));
	}
	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowTRADE													 */
/* 内容：ウィンドウの描画(取り引き)											 */
/* 日付：2003/11/16															 */
/* ========================================================================= */
void DrawWindowTRADE(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		int x = 80, y = 32 + pWnd->nData1 * 16;
		if (pWnd->nData1 >= 2) {
			x = 16;
			y += 16;
		}
		DrawCursor (pWnd, x, y);
		return;
	}

	if (g_pTradeInfo == NULL) {
		return;
	}

	char szTmp[128];
	int i, nNo = GetCharNo2 (g_pTradeInfo->dwTblID);
	if (nNo < 0) {
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "取り引き", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "取り引き", RGB (255, 255, 255));

	PCHARINFO pChar = g_aCharInfo[g_nMyCharID],
			  pCharTrade = g_aCharInfo[nNo];

	TextOut2 (hDC, 16, 16, pChar->szName, RGB (255, 255, 255));
	if (g_pTradeInfo->byMode1 == 0) {
		TextOut2 (hDC, 16 + 16 * 5, 32, "設定中", RGB (255, 255, 255));
	} else {
		TextOut2 (hDC, 16 + 16 * 5, 32, "決定", RGB (255, 255, 255));
	}
	TextOut2 (hDC, 16, 32, "状態：", RGB (255, 255, 255));
	TextOut2 (hDC, 16, 48, "お金：", RGB (255, 255, 255));
	TextOut2 (hDC, 16, 64, "持ち物：", RGB (255, 255, 255));
	wsprintf (szTmp, "%06dG", g_pTradeInfo->dwGold1);
	if ((pWnd->byAnime == 0) && (pWnd->nData1 == 1) && (pWnd->byData1 > 0)) {
		szTmp[pWnd->byData1 - 1] = '*';
	}
	TextOut2 (hDC, 16 + 16 * 5, 48, szTmp, RGB (255, 255, 255));
	for (i = 0; i < MAX_MYITEM; i ++) {
		if (g_pTradeInfo->waItem1[i] == 0xFFFF) {
			break;
		}
		PITEMINFO pItem = g_aItemInfo[pChar->waItem[g_pTradeInfo->waItem1[i]]];
		wsprintf (szTmp, "%s", ItemNameOf (pChar->waItem[g_pTradeInfo->waItem1[i]]));
		TextOut2 (hDC, 32, 80 + i * 16, szTmp, RGB (255, 255, 255));
	}
	if (i < MAX_MYITEM) {
		TextOut2 (hDC, 32, 80 + i * 16, "追加", RGB (255, 255, 255));
	}

	if (g_pTradeInfo->byMode2 == 0) {
		TextOut2 (hDC, 16 + 16 * 5 + 16 * 12, 32, "設定中", RGB (255, 255, 255));
	} else {
		TextOut2 (hDC, 16 + 16 * 5 + 16 * 12, 32, "決定", RGB (255, 255, 255));
	}
	TextOut2 (hDC, 16 + 16 * 12, 16, pCharTrade->szName, RGB (255, 255, 255));
	TextOut2 (hDC, 16 + 16 * 12, 32, "状態：", RGB (255, 255, 255));
	TextOut2 (hDC, 16 + 16 * 12, 48, "お金：", RGB (255, 255, 255));
	TextOut2 (hDC, 16 + 16 * 12, 64, "持ち物：", RGB (255, 255, 255));
	wsprintf (szTmp, "%06dG", g_pTradeInfo->dwGold2);
	TextOut2 (hDC, 16 + 16 * 17, 48, szTmp, RGB (255, 255, 255));
	for (i = 0; i < MAX_MYITEM; i ++) {
		if (g_pTradeInfo->waItem2[i] == 0xFFFF) {
			break;
		}
		PITEMINFO pItem = g_aItemInfo[pCharTrade->waItem[g_pTradeInfo->waItem2[i]]];
		wsprintf (szTmp, "%s", ItemNameOf (pCharTrade->waItem[g_pTradeInfo->waItem2[i]]));
		TextOut2 (hDC, 32 + 16 * 12, 80 + i * 16, szTmp, RGB (255, 255, 255));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	{
		int x = 80, y = 32 + pWnd->nData1 * 16;
		if (pWnd->nData1 >= 2) {
			x = 16;
			y += 16;
		}
		DrawCursor (pWnd, x, y);
	}
}

/* ========================================================================= */
/* 関数名：DrawWindowTRADEITEM												 */
/* 内容：ウィンドウの描画(取り引き：アイテム選択)							 */
/* 日付：2003/11/16															 */
/* ========================================================================= */
void DrawWindowTRADEITEM(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	char szTmp[128];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	int i, j, nEquNo = -1, nCount = GetItemCount (g_nMyCharID);
	/* 手持ちは byData1 から窓の行数ぶんだけ描く（10行を超える分はスクロール） */
	for (i = 0; i < pWnd->nData2; i ++) {
		int nNo = pWnd->byData1 + i;
		if (nNo >= nCount) {
			break;
		}
		PITEMINFO pItem = g_aItemInfo[pChar->waItem[nNo]];
		wsprintf (szTmp, "%s", ItemNameOf (pChar->waItem[nNo]));
		COLORREF cl = RGB (255, 255, 255);
		for (j = 0; j < MAX_MYITEM; j ++) {
			if (nNo == g_pTradeInfo->waItem1[j]) {
				cl = RGB (128, 128, 128);
			}
		}
		TextOut2 (hDC, 32, 16 + i * 16, szTmp, cl);

		for (int j = 0; j < 10; j ++) {
			if (pChar->waEqu[j] == nNo) {
				nEquNo = 16 + i * 16;
				pWnd->pDib->Blt (16, nEquNo, 8, 16, g_pDibSystem, 64, 16, TRUE);
			}
		}
	}

	/* 上や下にまだ品がある時は、枠の上下に▲▼を出す */
	DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, pWnd->byData1, pWnd->nData2, nCount);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowTRADEGOLD												 */
/* 内容：ウィンドウの描画(取り引き：金額設定)								 */
/* 日付：2004/01/03															 */
/* ========================================================================= */
void DrawWindowTRADEGOLD(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame (pWnd);
	char szTmp[128];

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);
	SetBkColor (hDC, RGB (40, 40, 40));

	int nTmp = pWnd->nData1;
	if (nTmp >= 1000000) {
		nTmp -= 1000000;
	}
	wsprintf (szTmp, "%06dG", nTmp);
	if (pWnd->byAnime == 1) {
		szTmp[pWnd->byData1] = '*';
	}
	TextOut2 (hDC, 16, 16, szTmp, RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowGOLD													 */
/* 内容：ウィンドウの描画(所持金表示)										 */
/* 日付：2003/12/13															 */
/* ========================================================================= */
void DrawWindowGOLD(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame (pWnd);
	char szTmp[10];
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "所持金", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "所持金", RGB (255, 255, 255));

	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	int nTmp = pChar->dwGold;
	if (nTmp >= 1000000) {
		nTmp -= 1000000;
	}
	wsprintf (szTmp, "%6dG", nTmp);
	TextOut2 (hDC, 16, 16, szTmp, RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBGAME_BOMBINFO										 */
/* 内容：ウィンドウの描画(サブゲーム：爆弾ゲーム情報)						 */
/* 日付：2003/12/20															 */
/* ========================================================================= */
void DrawWindowSUBGAME_BOMBINFO(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		return;
	}

	/* 情報が無い？ */
	if (g_pSubGameInfoPlay == NULL) {
		return;
	}
	PSUBGAMECLIENT_BOMBINFO pInfo = (PSUBGAMECLIENT_BOMBINFO)g_pSubGameInfoPlay->pInfo;

	DrawWindowFrame (pWnd);
	char szTmp[10];
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 16, "マスター:", RGB (255, 255, 255));
	TextOut2 (hDC, 16, 32, "残り時間:", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 16, "マスター:", RGB (255, 255, 255));
	TextOut2 (hDC, 16, 32, "残り時間:", RGB (255, 255, 255));

	PCHARINFO pChar = NULL;
	if (pInfo->dwTblIDGameMaster != -1) {
		int nNo = GetCharNo2 (pInfo->dwTblIDGameMaster);
		if (nNo >= 0) {
			pChar = g_aCharInfo[nNo];
		}
	}
	if (pChar) {
		TextOut2 (hDC, 16 + 16 * 5, 16, pChar->szName, RGB (255, 255, 255));
	} else if ((pInfo->dwTblIDGameMaster != -1) && pInfo->szGameMasterName[0]) {
		/* マスターが画面の外にいてキャラ情報が無い時は、サーバーから届いた名前を出す */
		TextOut2 (hDC, 16 + 16 * 5, 16, pInfo->szGameMasterName, RGB (255, 255, 255));
	}

	if (pInfo->byGameTime == 0) {
		wsprintf (szTmp, "無制限");
	} else if (pInfo->byGameTimeNow == pInfo->byGameTime) {
		wsprintf (szTmp, "開始前");
	} else {
		wsprintf (szTmp, "%d 秒", pInfo->byGameTimeNow);
	}
	TextOut2 (hDC, 16 + 16 * 5, 32, szTmp, RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBGAME_BOMBSET										 */
/* 内容：ウィンドウの描画(サブゲーム：爆弾ゲーム設定)						 */
/* 日付：2003/12/20															 */
/* ========================================================================= */
void DrawWindowSUBGAME_BOMBSET(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	/* 情報が無い？ */
	if (g_pSubGameInfoPlay == NULL) {
		return;
	}
	PSUBGAMECLIENT_BOMBINFO pInfo = (PSUBGAMECLIENT_BOMBINFO)g_pSubGameInfoPlay->pInfo;

	DrawWindowFrame (pWnd);
	char szTmp[10];
	COLORREF cl = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 16 * 0, "爆弾ゲーム設定", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 16 * 0, "爆弾ゲーム設定", RGB (255, 255, 255));
	cl = RGB (255, 255, 255);
	if (pInfo->byFlgGameNow) {
		cl = RGB (128, 128, 128);
	}
	TextOut2 (hDC, 32, 16 * 1, "試合開始", cl);
	TextOut2 (hDC, 32, 16 * 2, "制限時間:", cl);
	if (pInfo->byGameTime == 0) {
		wsprintf (szTmp, "無制限");
	} else {
		wsprintf (szTmp, "%d 秒", pInfo->byGameTime);
	}
	TextOut2 (hDC, 32 + 16 * 7, 16 * 2, szTmp, cl);

	TextOut2 (hDC, 32, 16 * 3, "最大設置数:", cl);
	wsprintf (szTmp, "%2d 個", pInfo->byMaxBomb);
	TextOut2 (hDC, 32 + 16 * 7, 16 * 3, szTmp, cl);

	TextOut2 (hDC, 32, 16 * 4, "最大火力:", cl);
	if (pInfo->byMaxFire == 0) {
		wsprintf (szTmp, "ランダム");
	} else {
		wsprintf (szTmp, "%d", pInfo->byMaxFire);
	}
	TextOut2 (hDC, 32 + 16 * 7, 16 * 4, szTmp, cl);

	TextOut2 (hDC, 32, 16 * 5, "壊れる壁:", cl);
	if (pInfo->byFlgUseBlock) {
		wsprintf (szTmp, "あり");
	} else {
		wsprintf (szTmp, "なし");
	}
	TextOut2 (hDC, 32 + 16 * 7, 16 * 5, szTmp, cl);

	TextOut2 (hDC, 32, 16 * 6, "アイテム:", cl);
	if (pInfo->byFlgUseItem) {
		wsprintf (szTmp, "あり");
	} else {
		wsprintf (szTmp, "なし");
	}
	TextOut2 (hDC, 32 + 16 * 7, 16 * 6, szTmp, cl);

	TextOut2 (hDC, 32, 16 * 7, "途中参加:", cl);
	if (pInfo->byFlgProgress) {
		wsprintf (szTmp, "できない");
	} else {
		wsprintf (szTmp, "できる");
	}
	TextOut2 (hDC, 32 + 16 * 7, 16 * 7, szTmp, cl);

	cl = RGB (128, 128, 128);
	if (pInfo->byFlgGameNow) {
		cl = RGB (255, 255, 255);
	}
	TextOut2 (hDC, 32, 16 * 8, "試合中止", cl);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCHGPASSWORD											 */
/* 内容：ウィンドウの描画(パスワードの変更)									 */
/* 日付：2004/02/01															 */
/* ========================================================================= */
void DrawWindowCHGPASSWORD(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		InvalidateRect (g_hWndSpeech, NULL, FALSE);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "パスワードの変更", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "パスワードの変更", RGB (255, 255, 255));
	COLORREF clText = RGB (255, 255, 255);

	TextOut2 (hDC, 16, 16, "ESCキーでキャンセル", clText);
	TextOut2 (hDC, 16, 32, "最大13文字（半角）", clText);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowCONF													 */
/* 内容：ウィンドウの描画(確認)												 */
/* 日付：2004/06/20															 */
/* ========================================================================= */
void DrawWindowCONF(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	if (pWnd->nType2 == IDCONFIRMTYPE_TALKMENU) {
		/* 会話データの項目メニュー：pszMsg の項目名（改行区切り）を上から並べる */
		int nRow = 0;
		const char *p = pWnd->pszMsg ? pWnd->pszMsg : "";

		while ((nRow < pWnd->nData2) && (nRow < TALKMENU_MAX)) {
			const char *pEnd = strchr (p, '\n');
			char szItem[128];
			size_t nItem = pEnd ? (size_t)(pEnd - p) : strlen (p);

			nItem = min (nItem, sizeof (szItem) - 1);
			memcpy (szItem, p, nItem);
			szItem[nItem] = 0;
			TextOut2 (hDC, 32, 16 + nRow * 16, szItem, clText);
			nRow ++;
			if (pEnd == NULL) {
				break;
			}
			p = pEnd + 1;
		}
	} else {
		TextOut2 (hDC, 32, 16, "はい", clText);
		TextOut2 (hDC, 32, 32, "いいえ", clText);
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowJOB													 */
/* 内容：ウィンドウの描画(冒険者登録所)										 */
/* 日付：2004/07/11															 */
/* ========================================================================= */
void DrawWindowJOB(PWNDINFO pWnd)
{
	if (g_bProcShopConfirm) {
		return;

	} else {
		switch (g_nProcShopState) {
		case JOBSTATE_JOBSELECT:		DrawWindowJOB_JOBSELECT (pWnd);		return;
		}
	}

	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16, "職業の変更", clText);
	TextOut2 (hDC, 32, 32, "やめる", clText);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowJOB_JOBSELECT											 */
/* 内容：ウィンドウの描画(冒険者登録所：職業の選択)							 */
/* 日付：2004/07/11															 */
/* ========================================================================= */
void DrawWindowJOB_JOBSELECT(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	COLORREF clText = RGB (255, 255, 255);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	int i, y, nCount;
	char szTmp[128];

	y = 16;
	nCount = g_JobInfo.GetCount ();
	for (i = 0; i < nCount; i ++) {
		PJOBINFO pInfo;

		pInfo = g_JobInfo.GetPtr (i);
		wsprintf (szTmp, "%s", pInfo->pszName);
		TextOut2 (hDC, 32, y, szTmp, clText);
		y += 16;
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDMAGIC											 */
/* 内容：ウィンドウの描画(魔法)												 */
/* 日付：2004/07/12															 */
/* ========================================================================= */
void DrawWindowCOMMANDMAGIC(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 48, 0, "特技", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 48, 0, "特技", RGB (255, 255, 255));

	char szTmp[128];
	int i, nCount = g_aMagicInfoWalk.GetSize ();

	for (i = 0; i < nCount; i ++) {
		PMAGICINFO pInfo = g_aMagicInfo[g_aMagicInfoWalk[i]];
		wsprintf (szTmp, "%s", pInfo->szName);
		TextOut2 (hDC, 32, 16 + i * 16, szTmp, RGB (255, 255, 255));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowTOWNWARP												 */
/* 内容：ウィンドウの描画(町転送：行き先の選択)								 */
/* ========================================================================= */
void DrawWindowTOWNWARP(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 48, 0, (LPSTR)GetTownWarpTitle (pWnd->nType2), RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 48, 0, (LPSTR)GetTownWarpTitle (pWnd->nType2), RGB (255, 255, 255));

	char szTmp[MAX_TOWNWARPNAME + 32];
	int i;

	for (i = 0; i < pWnd->nData2; i ++) {
		GetTownWarpLabel (i, szTmp, sizeof (szTmp));
		TextOut2 (hDC, 32, 16 + i * 16, szTmp, RGB (255, 255, 255));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowDUNGEONSEL												 */
/* 内容：ウィンドウの描画(番外編ダンジョン：入る姿の選択)					 */
/* ========================================================================= */
void DrawWindowDUNGEONSEL(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 48, 0, (LPSTR)(g_DungeonSelInfo.szTitle[0] ? g_DungeonSelInfo.szTitle : "どの姿で入る？"), RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 48, 0, (LPSTR)(g_DungeonSelInfo.szTitle[0] ? g_DungeonSelInfo.szTitle : "どの姿で入る？"), RGB (255, 255, 255));

	for (int i = 0; i < pWnd->nData2; i ++) {
		TextOut2 (hDC, 32, 16 + i * 16, g_DungeonSelInfo.aszName[i], RGB (255, 255, 255));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowQUEST													 */
/* 内容：ウィンドウの描画(ギルドの依頼：一覧・進み具合)						 */
/* ========================================================================= */
void DrawWindowQUEST(PWNDINFO pWnd)
{
	BOOL bList = (pWnd->nType2 == QUESTWND_LIST);

	if (pWnd->dwTimeDrawStart) {
		if (bList && (g_nQuestListCount > 0)) {
			DrawCursor (pWnd, 16, 16 + (pWnd->nData1 - pWnd->nData2) * 16);
		}
		return;
	}

	DrawWindowFrame (pWnd);
	if (bList) {
		/* 一覧と詳細欄の仕切り */
		pWnd->pDib->FillRect (16, QUEST_DETAILY - 4, pWnd->nCx - 32, 1, RGB (160, 160, 160));
	}

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	static char aszLine[64][QUESTWRAP_LINEBYTES];
	int i, nLines;
	LPCSTR pszTitle = bList ? (g_bQuestBook ? "思い出の本" : "ギルドの依頼") : "目的";

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 48, 0, (LPSTR)pszTitle, RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 48, 0, (LPSTR)pszTitle, RGB (255, 255, 255));

	if (bList) {
		static const char *apszMark[] = {"・", "◎", "×", "★"};
		int nWidth = (pWnd->nCx - 48 - 16) / 8;

		if (g_nQuestListCount <= 0) {
			TextOut2 (hDC, 32, 16, (LPSTR)(g_bQuestBook ? "まだ思い出はありません。" : "いま出せる依頼はありません。"), RGB (255, 255, 255));
		}
		for (i = 0; i < QUEST_LISTROWS; i ++) {
			int nNo = pWnd->nData2 + i;
			char szTmp[MAX_QUESTNAME + 8];
			COLORREF cl = RGB (255, 255, 255);
			PQUESTLISTITEM pItem;

			if (nNo >= g_nQuestListCount) {
				break;
			}
			pItem = &g_aQuestList[nNo];
			if (pItem->byMark == QUESTMARK_MINE) {
				cl = RGB (255, 255, 128);
			} else if (pItem->byMark == QUESTMARK_READY) {
				cl = RGB (128, 255, 128);
			} else if (pItem->byMark == QUESTMARK_LOCKED) {
				cl = RGB (128, 128, 128);
			}
			_snprintf (szTmp, sizeof (szTmp) - 1, "%s%s", apszMark[pItem->byMark & 3], pItem->szName);
			szTmp[sizeof (szTmp) - 1] = 0;
			szTmp[SboTextFitWidth (szTmp, nWidth)] = 0;
			TextOut2 (hDC, 32, 16 + i * 16, szTmp, cl);
		}
		/* 続きがあるしるし */
		if (pWnd->nData2 > 0) {
			TextOut2 (hDC, pWnd->nCx - 32, 16, "▲", RGB (255, 255, 255));
		}
		if (pWnd->nData2 + QUEST_LISTROWS < g_nQuestListCount) {
			TextOut2 (hDC, pWnd->nCx - 32, 16 + (QUEST_LISTROWS - 1) * 16, "▼", RGB (255, 255, 255));
		}
		/* 詳細欄 */
		nLines = QuestMakeDetailLines (pWnd, aszLine, QUEST_DETAILROWS);
		for (i = 0; i < nLines; i ++) {
			TextOut2 (hDC, QUEST_TEXTX, QUEST_DETAILY + i * 16, aszLine[i], RGB (255, 255, 255));
		}

	} else {
		int nRows = QUEST_LISTROWS + QUEST_DETAILROWS;

		nLines = QuestMakeDetailLines (pWnd, aszLine, 64);
		if (pWnd->nData2 > max (nLines - nRows, 0)) {
			pWnd->nData2 = max (nLines - nRows, 0);
		}
		for (i = 0; i < nRows; i ++) {
			int nNo = pWnd->nData2 + i;
			if (nNo >= nLines) {
				break;
			}
			TextOut2 (hDC, QUEST_TEXTX, 16 + i * 16, aszLine[nNo], RGB (255, 255, 255));
		}
		if (pWnd->nData2 > 0) {
			TextOut2 (hDC, pWnd->nCx - 32, 16, "▲", RGB (255, 255, 255));
		}
		if (pWnd->nData2 + nRows < nLines) {
			TextOut2 (hDC, pWnd->nCx - 32, 16 + (nRows - 1) * 16, "▼", RGB (255, 255, 255));
		}
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	if (bList && (g_nQuestListCount > 0)) {
		DrawCursor (pWnd, 16, 16 + (pWnd->nData1 - pWnd->nData2) * 16);
	}
}

/* ========================================================================= */
/* 関数名：DrawWindowCOMMANDMAGICBATTLE										 */
/* 内容：ウィンドウの描画(魔法(戦闘マップ))									 */
/* 日付：2004/09/25															 */
/* ========================================================================= */
void DrawWindowCOMMANDMAGICBATTLE(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 48, 0, "特技", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 48, 0, "特技", RGB (255, 255, 255));

	char szTmp[128];
	int i, nCount = g_aMagicInfoBattle.GetSize ();

	for (i = 0; i < nCount; i ++) {
		PMAGICINFO pInfo = g_aMagicInfo[g_aMagicInfoBattle[i]];
		wsprintf (szTmp, "%s", pInfo->szName);
		TextOut2 (hDC, 32, 16 + i * 16, szTmp, RGB (255, 255, 255));
		/* 特技ショートカットに登録している番号（1〜5キーで登録・解除） */
		int nKey = GetMagicKeyNo ((BYTE)g_aMagicInfoBattle[i]);
		if (nKey >= 0) {
			wsprintf (szTmp, "%d", nKey + 1);
			TextOut2 (hDC, pWnd->nCx - 16 - 16, 16 + i * 16, szTmp, RGB (255, 230, 100));
		}
	}
	pWnd->pDib->Blt (16, 16 + g_byComSelectMagic * 16, 8, 16, g_pDibSystem, 64, 16, TRUE);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_SELECTTEAM										 */
/* 内容：ウィンドウの描画(戦場ゲーム：チーム選択)							 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void DrawWindowSUBWAR_SELECTTEAM(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "チーム選択", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "チーム選択", RGB (255, 255, 255));

	int nCount = g_aMagicInfoWalk.GetSize ();

	TextOut2 (hDC, 32, 16 + 0 * 16, "赤チーム", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 1 * 16, "青チーム", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_WAIT											 */
/* 内容：ウィンドウの描画(戦場ゲーム：他のプレイヤー待ち)					 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void DrawWindowSUBWAR_WAIT(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	SetBkMode (hDC, TRANSPARENT);

	int nCount = g_aMagicInfoWalk.GetSize ();

	TextOut2 (hDC, 32, 16 + 0 * 16, "戦場ゲームから抜ける", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_SELECTRULE										 */
/* 内容：ウィンドウの描画(戦場ゲーム：ルール選択)							 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void DrawWindowSUBWAR_SELECTRULE(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "勝利条件", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "勝利条件", RGB (255, 255, 255));

	int nCount = g_aMagicInfoWalk.GetSize ();

	TextOut2 (hDC, 32, 16 + 0 * 16, "全滅させる", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 1 * 16, "城へ到達", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_SELECTJOB										 */
/* 内容：ウィンドウの描画(戦場ゲーム：職業選択)								 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void DrawWindowSUBWAR_SELECTJOB(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "職業", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "職業", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "戦士", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 1 * 16, "武道家", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 2 * 16, "魔法使い", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 3 * 16, "僧侶", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_SELECTTURN										 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動順序)								 */
/* 日付：2004/08/11															 */
/* ========================================================================= */
void DrawWindowSUBWAR_SELECTTURN(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	if (g_pWarSelectTurn == NULL) {
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "行動順序", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "行動順序", RGB (255, 255, 255));

	int i;

	for (i = 0; i < MAX_SUBGAME_WARMEMBER; i ++) {
		TextOut2 (hDC, 32, 16 + i * 16, g_pWarSelectTurn->aszName[i], RGB (255, 255, 255));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN											 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動選択)								 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}
	if (g_pWarInfo == NULL) {
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "行動選択", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "行動選択", RGB (255, 255, 255));

	PCHARINFO pChar;
	PSUBSTATUS_WAR pSubStatus;
	COLORREF cl;

	pChar = g_aCharInfo[g_nMyCharID];
	pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

	cl = RGB (255, 255, 255);
	if (g_pWarInfo->byMove == 0) {
		cl = RGB (128, 128, 128);
	}
	TextOut2 (hDC, 32, 16 + 0 * 16, "移動", cl);
	TextOut2 (hDC, 32, 16 + 1 * 16, "攻撃", cl);

	cl = RGB (128, 128, 128);
	switch (pSubStatus->byJob) {
	case SUBGAME_WAR_JOB_WITCH:		/* 魔法使い */
	case SUBGAME_WAR_JOB_PRIEST:	/* 僧侶 */
		if (g_pWarInfo->byMove > 0) {
			cl = RGB (255, 255, 255);
		}
		break;
	}

	TextOut2 (hDC, 32, 16 + 2 * 16, "魔法", cl);
	TextOut2 (hDC, 32, 16 + 3 * 16, "待機", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_MOVE										 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(移動))							 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_MOVE(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "移動", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "移動", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "↑", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 1 * 16, "↓", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 2 * 16, "←", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 3 * 16, "→", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_ATACK										 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(攻撃))							 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_ATACK(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "攻撃", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "攻撃", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "↑", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 1 * 16, "↓", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 2 * 16, "←", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 3 * 16, "→", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_DIFENCE_FIGHTER							 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(防御：戦士))						 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_DIFENCE_FIGHTER(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "通常防御", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 1 * 16, "見切り", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_DIFENCE_MARTIAL							 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(防御：武道家))					 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_DIFENCE_MARTIAL(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "通常防御", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 1 * 16, "受け身", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 2 * 16, "カウンター", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_DIFENCE_WITCH								 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(防御：魔法使い))					 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_DIFENCE_WITCH(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "通常防御", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_DIFENCE_PRIEST								 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(防御：僧侶))						 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_DIFENCE_PRIEST(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "通常防御", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_DIFENCE_WITCH2								 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(魔法防御：魔法使い))				 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_DIFENCE_WITCH2(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "防御", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "跳ね返し", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_MAGIC_WITCH								 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(魔法：魔法使い))					 */
/* 日付：2004/08/15															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_MAGIC_WITCH(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "魔法", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "魔法", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "炎", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_MAGIC_TARGET								 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(魔法対象者選択))					 */
/* 日付：2004/08/15															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_MAGIC_TARGET(PWNDINFO pWnd)
{
	int i;

	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "誰に？", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "誰に？", RGB (255, 255, 255));

	for (i = 0; i < g_pWarMagicTarget->byCount; i ++) {
		TextOut2 (hDC, 32, 16 + i * 16, g_pWarMagicTarget->aszName[i], RGB (255, 255, 255));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBWAR_TURN_MAGIC_PRIEST								 */
/* 内容：ウィンドウの描画(戦場ゲーム：行動(魔法：僧侶))						 */
/* 日付：2004/08/15															 */
/* ========================================================================= */
void DrawWindowSUBWAR_TURN_MAGIC_PRIEST(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 16, 0, "魔法", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 16, 0, "魔法", RGB (255, 255, 255));

	TextOut2 (hDC, 32, 16 + 0 * 16, "回復", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 + 1 * 16, "蘇生", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowITEMEQU												 */
/* 内容：ウィンドウの描画(装備アイテム)										 */
/* 日付：2004/09/18															 */
/* ========================================================================= */
void DrawWindowITEMEQU(PWNDINFO pWnd)
{
	char szTmp[128];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	RECT rect;

	if (pWnd->dwTimeDrawStart) {
		return;
	}

	int i, nCount = GetItemCount (g_nMyCharID), nLen = 0, nLenTmp;
	for (i = 0; i < MAX_EQUTYPE; i ++) {
		if (pChar->waEqu[i] == 0xFFFF) {
			continue;
		}
		PITEMINFO pItem = g_aItemInfo[pChar->waItem[pChar->waEqu[i]]];
		nLenTmp = SboTextWidth (ItemNameOf (pChar->waItem[pChar->waEqu[i]]));
		nLen = max (nLen, nLenTmp);
	}
	if (nLen % 2) {
		nLen ++;
	}
	if (nLen < 2) {
		nLen = 4;
	}

	DrawWindowFrame2 (pWnd, 0, 0, 16 * 2 + (nLen * 8) + 32, 16 * 12);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 32, 0, "装備", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 32, 0, "装備", RGB (255, 255, 255));

	/* 装備品の表示 */
	PITEMINFO pItem;
	for (i = 0; i < MAX_EQUTYPE; i ++) {
		if (pChar->waEqu[i] != 0xFFFF) {
			pItem = g_aItemInfo[pChar->waItem[pChar->waEqu[i]]];
			wsprintf (szTmp, "%s", ItemNameOf (pChar->waItem[pChar->waEqu[i]]));
			TextOut2 (hDC, 32, 16 * (1 + i), szTmp, RGB (255, 255, 255));

			GetSystemGrpRect (pItem->byType, &rect);
			pWnd->pDib->Blt (16, 16 * (1 + i), 16, 16, g_pDibSystem,
					rect.left, rect.top, TRUE);
		}
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowSTATUS_ATTR											 */
/* 内容：ウィンドウの描画(ステータス表示(属性))								 */
/* 日付：2004/09/19															 */
/* ========================================================================= */
void DrawWindowSTATUS_ATTR(PWNDINFO pWnd)
{
	char szTmp[128];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	RECT rect;

	if (pWnd->dwTimeDrawStart) {
		return;
	}

	DrawWindowFrame2 (pWnd, 0, 0, 16 * 2 + 16 * 18, 16 * 2 + 16 * 2);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 32, 0, "属性", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 32, 0, "属性", RGB (255, 255, 255));

	int x, y;

	x = 32;
	y = 16;
	TextOut2 (hDC, x, y, "火:", RGB (200, 200, 200));
	wsprintf (szTmp, "%4d%%", pChar->chAttrFire);
	TextOut2 (hDC, x + 8 * 3, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_ATTR_FIRE, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "水:", RGB (200, 200, 200));
	wsprintf (szTmp, "%4d%%", pChar->chAttrWater);
	TextOut2 (hDC, x + 8 * 3, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_ATTR_WATER, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	x += (12 * 8);
	y = 16;
	TextOut2 (hDC, x, y, "風:", RGB (200, 200, 200));
	wsprintf (szTmp, "%4d%%", pChar->chAttrWind);
	TextOut2 (hDC, x + 8 * 3, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_ATTR_WIND, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "土:", RGB (200, 200, 200));
	wsprintf (szTmp, "%4d%%", pChar->chAttrEarth);
	TextOut2 (hDC, x + 8 * 3, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_ATTR_EARTH, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	x += (12 * 8);
	y = 16;
	TextOut2 (hDC, x, y, "光:", RGB (200, 200, 200));
	wsprintf (szTmp, "%4d%%", pChar->chAttrLight);
	TextOut2 (hDC, x + 8 * 3, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_ATTR_LIGHT, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	y += 16;
	TextOut2 (hDC, x, y, "闇:", RGB (200, 200, 200));
	wsprintf (szTmp, "%4d%%", pChar->chAttrDark);
	TextOut2 (hDC, x + 8 * 3, y, szTmp, RGB (150, 255, 200));
	GetSystemGrpRectStatus (STATUSTYPE_ATTR_DARK, &rect);
	pWnd->pDib->Blt (x - 16, y, 16, 16, g_pDibSystem, rect.left, rect.top, TRUE);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}

/* ========================================================================= */
/* 関数名：DrawWindowBATTLE_COMMAND											 */
/* 内容：ウィンドウの描画(戦闘：コマンド)									 */
/* 日付：2004/10/31															 */
/* ========================================================================= */
void DrawWindowBATTLE_COMMAND(PWNDINFO pWnd)
{
	HDC hDC;
	HFONT hFontOld;
	PCHARINFO pChar;
	COLORREF cl;

	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	hDC			= pWnd->pDib->Lock ();
	hFontOld	= (HFONT)SelectObject (hDC, g_hFontBasic);
	pChar		= g_aCharInfo[g_nMyCharID];

	SetBkColor (hDC, RGB (40, 40, 40));
//	TextOut2 (hDC, 48, 0, "コマンド", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);

	cl = RGB (255, 255, 255);
//	if (pChar->byTurnLV < 100) {
//		cl = RGB (127, 127, 127);
//	}

	TextOut2 (hDC, 16 * 2, 16, "攻撃",	cl);
	TextOut2 (hDC, 16 * 2, 32, "特技",	cl);
	TextOut2 (hDC, 16 * 2, 48, "道具",	cl);

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowBATTLE_TARGET											 */
/* 内容：ウィンドウの描画(戦闘：ターゲット選択)								 */
/* 日付：2004/10/31															 */
/* ========================================================================= */
void DrawWindowBATTLE_TARGET(PWNDINFO pWnd)
{
	int i, nCount;

	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 32, 0, "対象", RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 32, 0, "対象", RGB (255, 255, 255));

	nCount = g_aUseCharInfo.GetSize ();
	for (i = 0; i < nCount; i ++) {
		TextOut2 (hDC, 32, 16 + 16 * i, g_aUseCharInfo[i]->szName, RGB (255, 255, 255));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBSUGOROKU_JOINMODE									 */
/* 内容：ウィンドウの描画(すごろく：参加モード選択)							 */
/* 日付：2004/12/23															 */
/* ========================================================================= */
void DrawWindowSUBSUGOROKU_JOINMODE(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	SetBkColor (hDC, RGB (40, 40, 40));
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16, "参加する", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 32, "観戦する", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 48, "CPU1人と参加", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 64, "CPU2人と参加", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 80, "CPU3人と参加", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBSUGOROKU_COMMAND									 */
/* 内容：ウィンドウの描画(すごろく：行動選択)								 */
/* 日付：2004/12/28															 */
/* ========================================================================= */
void DrawWindowSUBSUGOROKU_COMMAND(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	SetBkColor (hDC, RGB (40, 40, 40));
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16 * 1, "サイコロを振る", RGB (255, 255, 255));
	TextOut2 (hDC, 32, 16 * 2, "すごろくから抜ける", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowSUBSUGOROKU_IDLE										 */
/* 内容：ウィンドウの描画(すごろく：平常状態)								 */
/* 日付：2004/12/25															 */
/* ========================================================================= */
void DrawWindowSUBSUGOROKU_IDLE(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	SetBkColor (hDC, RGB (40, 40, 40));
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 32, 16, "すごろくから抜ける", RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowAPPRAISE												 */
/* 内容：ウィンドウの描画(鑑定屋：未鑑定の持ち物の一覧と代金)				 */
/* ========================================================================= */
static void DrawWindowAPPRAISE(PWNDINFO pWnd)
{
	int anList[MAX_MYITEM], nCount, i, nIndex;
	char szTmp[128];

	if ((g_nProcMakerID < 0) || (g_nProcMakerID >= MAX_MAKER)) {
		return;
	}
	nCount = AppraiseGetList (anList, MAX_MYITEM);

	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	for (i = 0; i < pWnd->nData2; i ++) {
		nIndex = (int)pWnd->byData1 + i;
		if (nIndex >= nCount) {
			break;
		}
		WORD wID = g_aCharInfo[g_nMyCharID]->waItem[anList[nIndex]];
		if (!ItemIsUnknown (wID)) {
			/* 鑑定が済んだ行：鑑定後の名前だけ（代金は出さない） */
			TextOut2 (hDC, 32, 16 + i * 16, (char *)ItemNameOf (wID), RGB (150, 255, 200));
			continue;
		}
		COLORREF clText = (g_aCharInfo[g_nMyCharID]->dwGold >= AppraiseCost (wID)) ? RGB (255, 255, 255) : RGB (150, 150, 150);
		TextOut2 (hDC, 32, 16 + i * 16, (char *)ItemNameOf (wID), clText);
		wsprintf (szTmp, "%dG", (int)AppraiseCost (wID));
		TextOut2 (hDC, pWnd->nCx - 16 - SboTextWidth (szTmp) * 8, 16 + i * 16, szTmp, clText);
	}
	if (nCount == 0) {
		/* 全部鑑定した後の空の一覧 */
		TextOut2 (hDC, 32, 16, "鑑定する物はもうありません", RGB (150, 150, 150));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowFORGE													 */
/* 内容：ウィンドウの描画(鍛冶屋：鍛える・付け替えの対象になる持ち物の一覧)	 */
/*		 名前の右に装備中の印。できない物（未鑑定・これ以上鍛えられない・同じ付与・ */
/*		 材料か手数料が足りない）は灰色											 */
/* ========================================================================= */
static void DrawWindowFORGE(PWNDINFO pWnd)
{
	int anList[MAX_MYITEM], nCount, i, j, nIndex, nRecipe = (int)pWnd->dwData;
	WORD wBase, wPre, wSuf;

	if ((g_nProcMakerID < 0) || (g_nProcMakerID >= MAX_MAKER) || (nRecipe < 0) || (nRecipe >= MAX_RECIPE)) {
		return;
	}
	nCount = ForgeGetList (nRecipe, anList, MAX_MYITEM);

	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	for (i = 0; i < pWnd->nData2; i ++) {
		nIndex = (int)pWnd->byData1 + i;
		if (nIndex >= nCount) {
			break;
		}
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		WORD wID = pChar->waItem[anList[nIndex]];
		BOOL bOK = (ItemForgeCalc (&g_aRecipeInfo[nRecipe], wID, &wBase, &wPre, &wSuf) == FORGE_OK) && MakerCanMake (nRecipe, anList[nIndex]);
		COLORREF clText = bOK ? RGB (255, 255, 255) : RGB (150, 150, 150);
		TextOut2 (hDC, 32, 16 + i * 16, (char *)ItemNameOf (wID), clText);
		for (j = 0; j < 10; j ++) {
			if (pChar->waEqu[j] == anList[nIndex]) {
				TextOut2 (hDC, pWnd->nCx - 16 - SboTextWidth ("装備中") * 8, 16 + i * 16, "装備中", clText);
				break;
			}
		}
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}

/* ========================================================================= */
/* 関数名：DrawWindowMAKER													 */
/* 内容：ウィンドウの描画(作り手（レシピ）：作れる物の一覧・確認)			 */
/*		 一覧：できる物の名前（材料と手数料が足りない物は灰色）				 */
/*		 持ち物・預かり所・所持金・レシピが変わったら、一覧と横の詳細を描き直す */
/* ========================================================================= */
void DrawWindowMAKER(PWNDINFO pWnd)
{
	int anList[MAX_RECIPE], nCount, i, nIndex;
	char szTmp[128];
	COLORREF clText;

	/* 鑑定屋の一覧 */
	if (pWnd->nType2 == MAKERWND_APPRAISE) {
		DrawWindowAPPRAISE (pWnd);
		return;
	}
	/* 鍛冶屋の対象の一覧 */
	if (pWnd->nType2 == MAKERWND_FORGE) {
		DrawWindowFORGE (pWnd);
		return;
	}

	/* 確認（はい／いいえ） */
	if ((pWnd->nType2 == MAKERWND_CONF) || (pWnd->nType2 == MAKERWND_APPRAISE_CONF) || (pWnd->nType2 == MAKERWND_FORGE_CONF)) {
		if (pWnd->dwTimeDrawStart) {
			DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
			return;
		}
		DrawWindowFrame (pWnd);
		HDC hDC = pWnd->pDib->Lock ();
		HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
		SetBkMode (hDC, TRANSPARENT);
		TextOut2 (hDC, 32, 16, "はい", RGB (255, 255, 255));
		TextOut2 (hDC, 32, 32, "いいえ", RGB (255, 255, 255));
		SelectObject (hDC, hFontOld);
		pWnd->pDib->Unlock ();
		pWnd->dwTimeDrawStart = timeGetTime ();
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	if ((g_nProcMakerID < 0) || (g_nProcMakerID >= MAX_MAKER)) {
		return;
	}
	nCount = MakerGetRecipeList (g_nProcMakerID, anList, MAX_RECIPE);

	/* 内容が変わった？ */
	DWORD dwHash = MakerStateHash (g_nProcMakerID);
	if (dwHash != pWnd->dwData) {
		pWnd->dwData = dwHash;
		pWnd->dwTimeDrawStart = 0;
		MakerScrollFit (pWnd, (int)pWnd->byData1 + pWnd->nData1, nCount);
		UpdateWindowITEMINFOList (pWnd);
		if (pWnd->pWndTmp) {
			((PWNDINFO)pWnd->pWndTmp)->dwTimeDrawStart = 0;
		}
	}

	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);

	for (i = 0; i < pWnd->nData2; i ++) {
		nIndex = (int)pWnd->byData1 + i;
		if (nIndex >= nCount) {
			break;
		}
		PRECIPEINFO pRecipe = &g_aRecipeInfo[anList[nIndex]];
		if ((pRecipe->byKind == RECIPEKIND_NORMAL) && (pRecipe->byCount > 1)) {
			wsprintf (szTmp, "%s x%d", ItemNameOf (pRecipe->wItem), (int)pRecipe->byCount);
		} else {
			MakerRecipeTitle (anList[nIndex], szTmp, sizeof (szTmp));
		}
		/* 鍛える・付け替えるは、対象を選んでから材料を調べる（対象は材料に数えないため）ので、ここでは手数料だけで灰色にする */
		if (pRecipe->byKind == RECIPEKIND_NORMAL) {
			clText = MakerCanMake (anList[nIndex]) ? RGB (255, 255, 255) : RGB (150, 150, 150);
		} else {
			clText = (g_aCharInfo[g_nMyCharID]->dwGold >= pRecipe->dwGold) ? RGB (255, 255, 255) : RGB (150, 150, 150);
		}
		TextOut2 (hDC, 32, 16 + i * 16, szTmp, clText);
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}


/* ========================================================================= */
/* 関数名：IsWindowOverlapRect												 */
/* 内容：四角とウィンドウが重なるか											 */
/* ========================================================================= */
static BOOL IsWindowOverlapRect(int x, int y, int cx, int cy, PWNDINFO pWndHit)
{
	if (pWndHit == NULL) {
		return FALSE;
	}
	return ((x < pWndHit->nX + pWndHit->nCx) && (pWndHit->nX < x + cx) &&
			(y < pWndHit->nY + pWndHit->nCy) && (pWndHit->nY < y + cy)) ? TRUE : FALSE;
}

/* 指定の種類のウィンドウのどれかと重なるか */
static BOOL IsWindowOverlapType(int x, int y, int cx, int cy, int nType)
{
	for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
		PWNDINFO pWndHit = (PWNDINFO)g_WndInfo[i];
		if ((pWndHit->nType == nType) && IsWindowOverlapRect (x, y, cx, cy, pWndHit)) {
			return TRUE;
		}
	}
	return FALSE;
}

/* 指定のIDのウィンドウと重なるか（無ければ重ならない） */
static BOOL IsWindowOverlapID(int x, int y, int cx, int cy, DWORD dwID)
{
	int nNo = GetWindowID (dwID);
	if (nNo < 0) {
		return FALSE;
	}
	return IsWindowOverlapRect (x, y, cx, cy, (PWNDINFO)g_WndInfo[nNo]);
}

/* 首飾り・指輪の値の名前（装備効果 byEquType で守備力か魔法防御かが変わる） */
static LPCSTR GetEquTypeLabel(BYTE byEquType)
{
	switch (byEquType) {
	case EQUTYPE_DF:		return "守備力：";
	case EQUTYPE_DFMAGIC:	return "魔法防御：";
	}
	return "効果：";
}

/* 守備力の装備と、元から魔法防御を持つ装備を区別する */
static BYTE GetItemDefenseType(PITEMINFO pItem)
{
	if (!pItem->pData) {
		return EQUTYPE_NONE;
	}
	switch (pItem->byType) {
	case ITEMTYPE_ARMOR:
	case ITEMTYPE_SHILD:
	case ITEMTYPE_HELMET:
	case ITEMTYPE_EQU_HAND:
	case ITEMTYPE_EQU_LEG:
		return EQUTYPE_DF;
	case ITEMTYPE_EQU_ACC1: return ((PITEMINFO_EQU_ACC1)pItem->pData)->byEquType;
	case ITEMTYPE_EQU_ACC2: return ((PITEMINFO_EQU_ACC2)pItem->pData)->byEquType;
	case ITEMTYPE_EQU_ACC3: return ((PITEMINFO_EQU_ACC3)pItem->pData)->byEquType;
	}
	return EQUTYPE_NONE;
}

/* 長い説明でも詠唱中の移動の扱いが切れないよう、末尾の1行を確保する */
static int MakeMagicExplainLines(PMAGICINFO pMagic, int nCx, char aszLines[][128], int nMaxLine)
{
	char szExplain[MAX_MAGICEXPLAIN + 64];
	BOOL bCast = pMagic && pMagic->byTime;
	GetMagicExplain (pMagic, szExplain, sizeof (szExplain));
	/* 左右の枠と「。」のぶら下げ分を引いた幅で折り返す */
	int nLine = SplitMagicExplain (szExplain, (nCx - 32 - 16) / 8, aszLines, nMaxLine - (bCast ? 1 : 0));
	if (bCast) {
		strcpy (aszLines[nLine++], pMagic->byCancelCastOnMove == 1 ?
			"移動で詠唱が中断します。" : "移動中は詠唱が半分の速さになります。");
	}
	return nLine;
}

/* 回復量の説明を作る（固定幅は「30〜50」、割合は「最大HPの30%」） */
static void MakeHealText(char *pszDst, size_t nSize, const char *pszName, BYTE byRate, WORD wMin, WORD wMax)
{
	if (byRate) {
		snprintf (pszDst, nSize, "最大%sの%d%%", pszName, (int)wMin);
	} else if (wMax <= wMin) {
		snprintf (pszDst, nSize, "%d", (int)wMin);
	} else {
		snprintf (pszDst, nSize, "%d〜%d", (int)wMin, (int)wMax);
	}
}


/* ========================================================================= */
/* 関数名：DrawWindowITEMINFO												 */
/* 内容：ウィンドウの描画(アイテム情報)										 */
/* 日付：2005/03/12															 */
/* ========================================================================= */
void DrawWindowITEMINFO(PWNDINFO pWnd)
{
	PITEMINFO pItem;
	WORD wEqu;
	int nLen;
	char szTmp[256];

	if (pWnd->dwTimeDrawStart) {
		return;
	}

	if ((pWnd->nData1 <= 0) || (pWnd->nData1 > 0xFFFF) || !ItemIDValid ((WORD)pWnd->nData1)) {
		if (pWnd->nType2 == ITEMINFOPOS_LIST) {
			/* 一覧の横に出す時：アイテムが無い所ではウィンドウを消しておく */
			pWnd->pDib->FillRect (0, 0, pWnd->pDib->Width (), pWnd->pDib->Height (), RGB (40, 40, 40));
			pWnd->dwTimeDrawStart = timeGetTime ();
		}
		return;
	}

	pItem = g_aItemInfo[pWnd->nData1];

	/* 作り手の一覧の横なら、できる個数・必要な材料（持っている数/必要な数）・手数料を足す */
	PRECIPEINFO pRecipe = NULL;
	int nMatLine = 0, nFooterLine = 0;
	if (pWnd->nType2 == ITEMINFOPOS_LIST) {
		int nNoList = GetWindowID ((DWORD)pWnd->nData2);
		if (nNoList >= 0) {
			PWNDINFO pWndListTmp = (PWNDINFO)g_WndInfo[nNoList];
			if (pWndListTmp->nType == WNDTYPE_MAKER) {
				int nRecipe = MakerGetCursorRecipe (pWndListTmp);
				if (nRecipe >= 0) {
					pRecipe = &g_aRecipeInfo[nRecipe];
				}
			}
		}
	}
	/* 鍛える・付け替えるレシピは、できる物が無いので材料のアイテムを出さず、レシピの名前と説明を出す */
	static ITEMINFO s_ItemForge;
	BOOL bForge = (pRecipe && (pRecipe->byKind != RECIPEKIND_NORMAL)) ? TRUE : FALSE;
	char szForgeTitle[96], szForgeLine1[96], szForgeLine2[96];
	szForgeTitle[0] = szForgeLine1[0] = szForgeLine2[0] = 0;
	if (bForge) {
		ZeroMemory (&s_ItemForge, sizeof (s_ItemForge));
		pItem = &s_ItemForge;
		RecipeKindName (pRecipe, szForgeTitle, sizeof (szForgeTitle));
		{
			PITEMAFFIXINFO pAf = ItemAffixFind (pRecipe->wAffix);
			PITEMAFFIXINFO pNx = pAf ? ItemAffixFind (pAf->wNext) : NULL;
			if (pRecipe->byKind == RECIPEKIND_FORGE) {
				if (pAf && pNx) {
					snprintf (szForgeLine1, sizeof (szForgeLine1), "名前の後ろの%sを%sに上げます。", pAf->szName, pNx->szName);
					snprintf (szForgeLine2, sizeof (szForgeLine2), "（例）木の剣%s → 木の剣%s", pAf->szName, pNx->szName);
				} else if (pAf) {
					snprintf (szForgeLine1, sizeof (szForgeLine1), "名前の後ろに%sをつけます。", pAf->szName);
					snprintf (szForgeLine2, sizeof (szForgeLine2), "（例）木の剣 → 木の剣%s", pAf->szName);
				}
			} else if (pAf) {
				if (pAf->byPos == AFFIXPOS_FRONT) {
					snprintf (szForgeLine1, sizeof (szForgeLine1), "名前の前の言葉を「%s」に取り替えます。", pAf->szName);
					snprintf (szForgeLine2, sizeof (szForgeLine2), "（例）古びた木の剣 → %s木の剣", pAf->szName);
				} else {
					snprintf (szForgeLine1, sizeof (szForgeLine1), "名前の後ろの言葉を「%s」に取り替えます。", pAf->szName);
					snprintf (szForgeLine2, sizeof (szForgeLine2), "（例）木の剣＋1 → 木の剣%s", pAf->szName);
				}
			}
			if (pRecipe->byAllowPlain) {
				strcpy (szForgeLine2, "お店の普通の装備にも使えます。");
			}
		}
	}
	if (pRecipe) {
		for (int k = 0; k < MAX_RECIPEMAT; k ++) {
			if ((pRecipe->awMatItem[k] != 0) && (pRecipe->abyMatCount[k] != 0) &&
				((int)pRecipe->awMatItem[k] < g_aItemInfo.GetSize ())) {
				nMatLine ++;
			}
		}
		/* （できる個数）（必要な材料の見出し）（材料…）（手数料） */
		nFooterLine = ((pRecipe->byCount > 1) ? 1 : 0) + 1 + nMatLine + 1;
	}

	/* 特技の書・特技発動の道具なら、特技の名前と説明を出せるようにウィンドウを広げる */
	PMAGICINFO pMagic = NULL;
	char aszExplain[ITEMINFO_EXPLAIN_MAXLINE][128];
	int nExplainLine = 0, nCxNew = ITEMINFO_CX, nCyNew = ITEMINFO_CY;
	if (((pItem->byType == ITEMTYPE_MAGIC) || (pItem->byType == ITEMTYPE_USEMAGIC)) && pItem->pData) {
		BYTE byMagicID = ((PITEMINFO_MAGIC)pItem->pData)->byID;
		if (byMagicID < g_aMagicInfo.GetSize ()) {
			pMagic = g_aMagicInfo[byMagicID];
			nCxNew = ITEMINFO_MAGIC_CX;
			nExplainLine = MakeMagicExplainLines (pMagic, nCxNew, aszExplain, ITEMINFO_EXPLAIN_MAXLINE);
			/* 枠の絵は16ドット単位なので高さも16の倍数にする */
			nCyNew = 16 * 2 + ITEMINFO_LINE * (3 + nExplainLine);
			nCyNew = (nCyNew + 15) / 16 * 16;
			nCyNew = max (nCyNew, ITEMINFO_CY);
		}
	}
	/* 性別限定の装備品は「性別：」の行を足す（「装備：」の次の行）ので1行分広げる */
	BOOL bSexLine = FALSE;
	PCHARINFO pCharSex = ((g_nMyCharID >= 0) && (g_nMyCharID < g_aCharInfo.GetSize ())) ? g_aCharInfo[g_nMyCharID] : NULL;
	if (pCharSex && pItem->pData && (pItem->bySexDistinction != SEXDISTINCTION_ALL) &&
		((pItem->byType == ITEMTYPE_WEAPON) || (pItem->byType == ITEMTYPE_ARMOR) ||
		 (pItem->byType == ITEMTYPE_SHILD) || (pItem->byType == ITEMTYPE_HELMET) ||
		 (pItem->byType == ITEMTYPE_EQU_HAND) || (pItem->byType == ITEMTYPE_EQU_LEG) ||
		 (pItem->byType == ITEMTYPE_EQU_ACC1) || (pItem->byType == ITEMTYPE_EQU_ACC2) ||
		 (pItem->byType == ITEMTYPE_EQU_ACC3))) {
		bSexLine = TRUE;
		nCyNew += ITEMINFO_LINE;
		nCyNew = (nCyNew + 15) / 16 * 16;
	}
	/* 付与付きの装備（派生アイテム）は「付与：」の行を足す（鑑定済みは付与の名前、未鑑定は「未鑑定」） */
	BOOL bAffixLine = FALSE, bAffixBad = FALSE, bAffixUnknown = FALSE;
	int nAffixRow = 0, nDFMagic = 0;
	BYTE byDefense = GetItemDefenseType (pItem);
	char szAffix[128];
	szAffix[0] = 0;
	if (ItemDeriveGet ((WORD)pWnd->nData1)) {
		PITEMDERIVEINFO pDerive = ItemDeriveGet ((WORD)pWnd->nData1);
		PITEMAFFIXINFO pPre = ItemAffixFind (pDerive->wPre), pSuf = ItemAffixFind (pDerive->wSuf);

		bAffixLine = TRUE;
		nAffixRow = bSexLine ? 5 : 4;
		if (pDerive->byUnknown) {
			bAffixUnknown = TRUE;
			strcpy (szAffix, "未鑑定（効果は鑑定後）");
		} else {
			nDFMagic = ItemAffixDFMagic ((WORD)pWnd->nData1);

			snprintf (szAffix, sizeof (szAffix), "%s%s%s", pPre ? pPre->szName : "", (pPre && pSuf) ? "・" : "", pSuf ? pSuf->szName : "");
			if (nDFMagic && (byDefense == EQUTYPE_DF)) {
				nAffixRow ++;
				nCyNew += ITEMINFO_LINE;
			} else if (nDFMagic && (byDefense != EQUTYPE_DFMAGIC)) {
				snprintf (szAffix + strlen (szAffix), sizeof (szAffix) - strlen (szAffix), "（魔防%+d）", nDFMagic);
			}
			bAffixBad = ((pPre && pPre->byBad) || (pSuf && pSuf->byBad)) ? TRUE : FALSE;
		}
		nCyNew += ITEMINFO_LINE;
		nCyNew = (nCyNew + 15) / 16 * 16;
		nCxNew = max (nCxNew, 16 + ITEMINFO_LINE * 3 + SboTextWidth (szAffix) * 8 + 16);
	}
	/* お店の買う一覧から出ている時は、手持ち・預かり所の数の行を本体の一番下に足す */
	BOOL bShopLine = FALSE;
	int nShopRow = 0, nHaveHand = 0, nHaveLeave = 0;
	if (pWnd->nType2 != ITEMINFOPOS_LIST) {
		for (int w = 0; w < g_WndInfo.GetSize (); w ++) {
			PWNDINFO pWndShop = g_WndInfo[w];
			if (((pWndShop->nType == WNDTYPE_SHOP) || (pWndShop->nType == WNDTYPE_SHOPSELL)) && (pWndShop->pWndTmp == (void *)pWnd)) {
				bShopLine = TRUE;
				break;
			}
		}
	}
	if (bShopLine) {
		nShopRow = (nCyNew - 16 * 2) / ITEMINFO_LINE;
		nCyNew += ITEMINFO_LINE;
		nCyNew = (nCyNew + 15) / 16 * 16;
		if (pCharSex) {
			for (int h = 0; h < MAX_MYITEM; h ++) {
				if (pCharSex->waItem[h] == (WORD)pWnd->nData1) {
					nHaveHand ++;
				}
			}
		}
		if (g_bProcShopLeaveOK && g_pLeaveInfo) {
			for (int h = 0; (h < (int)g_pLeaveInfo->byCount) && (h < MAX_LEAVEITEM); h ++) {
				if (g_pLeaveInfo->waItem[h] == (WORD)pWnd->nData1) {
					nHaveLeave += g_pLeaveInfo->byItemCount[h];
				}
			}
		}
	}
	/* 作り手の一覧の横：本体の下に足す欄の分だけ広げる */
	int nFooterTop = nCyNew - 16;
	if (pRecipe) {
		nCxNew = max (nCxNew, MAKERINFO_CX);
		nCyNew = nFooterTop + 4 + ITEMINFO_LINE * nFooterLine + 16;
		nCyNew = (nCyNew + 15) / 16 * 16;
		/* 長い材料名でも「持っている数/必要な数」と重ならない幅にする */
		for (int m = 0; m < MAX_RECIPEMAT; m ++) {
			WORD wMat = pRecipe->awMatItem[m];
			if ((wMat == 0) || (wMat >= g_aItemInfo.GetSize ())) {
				continue;
			}
			nCxNew = max (nCxNew, 16 + 8 + SboTextWidth (g_aItemInfo[wMat]->szName) * 8 + 8 * 8 + 16);
		}
	}
	/* 長いアイテム名でも切れない幅にする（画面の幅まで） */
	nCxNew = max (nCxNew, 16 + SboTextWidth (bForge ? szForgeTitle : ItemNameOf (pWnd->nData1)) * 8 + 16);
	if (bForge) {
		nCxNew = max (nCxNew, 16 + SboTextWidth (szForgeLine1) * 8 + 16);
		nCxNew = max (nCxNew, 16 + SboTextWidth (szForgeLine2) * 8 + 16);
	}
	nCxNew = (nCxNew + 15) / 16 * 16;
	nCxNew = min (nCxNew, SCRSIZEX);
	if ((pWnd->nCx != nCxNew) || (pWnd->nCy != nCyNew)) {
		/* 右端の位置はそのままで大きさを変える */
		int nRight = pWnd->nX + pWnd->nCx;
		pWnd->nCx = nCxNew;
		pWnd->nCy = nCyNew;
		pWnd->nX = max (0, nRight - nCxNew);
		/* 画面の下にはみ出す時は上にずらす */
		if (pWnd->nY + pWnd->nCy > SCRSIZEY) {
			pWnd->nY = max (0, SCRSIZEY - pWnd->nCy);
		}
		SAFE_DELETE (pWnd->pDib);
		pWnd->pDib = new CImg32;
		pWnd->pDib->Create (pWnd->nCx, pWnd->nCy);
		pWnd->pDib->SetColorKey (RGB (40, 40, 40));
	}
	/* 画面の右にはみ出す時は左にずらす（お店の買う画面は置き場所が固定なので、大きさが変わらない時も毎回見る） */
	if (pWnd->nX + pWnd->nCx > SCRSIZEX) {
		pWnd->nX = max (0, SCRSIZEX - pWnd->nCx);
	}
	if (pWnd->nType2 == ITEMINFOPOS_LIST) {
		/* 一覧ウィンドウの横（入らなければ下）に置く */
		int nNo = GetWindowID ((DWORD)pWnd->nData2);
		if (nNo >= 0) {
			PWNDINFO pWndList = (PWNDINFO)g_WndInfo[nNo];
			int nListCx = pWndList->nCx, nListCy = pWndList->nCy;
			/* 一覧の絵の大きさが描画で変わるウィンドウもあるので、絵の大きさを見る */
			if (pWndList->pDib) {
				nListCx = min (nListCx, pWndList->pDib->Width ());
				nListCy = min (nListCy, pWndList->pDib->Height ());
			}
			int nListRight = pWndList->nX + nListCx;
			int nListBottom = pWndList->nY + nListCy;

			if ((pWndList->nType == WNDTYPE_LEAVE) && (nListCx + pWnd->nCx <= SCRSIZEX)) {
				/* 預かり所：一覧と詳細を横に並べて、2つまとめて画面の真ん中に寄せる */
				/* （詳細は一覧の右下＝下端をそろえる。一覧より背が高い時は上端をそろえる） */
				/* 一覧の位置は詳細のふつうの幅で決める（特技の書などで詳細が広がって画面からはみ出す時だけ左へずらす） */
				pWndList->nX = max (0, (SCRSIZEX - (nListCx + ITEMINFO_CX)) / 2);
				pWndList->nX = min (pWndList->nX, SCRSIZEX - (nListCx + pWnd->nCx));
				pWnd->nX = pWndList->nX + nListCx;
				pWnd->nY = max (pWndList->nY, nListBottom - pWnd->nCy);
			} else if (nListRight + pWnd->nCx <= SCRSIZEX) {
				/* 右隣に入る */
				pWnd->nX = nListRight;
				pWnd->nY = pWndList->nY;
			} else {
				/* 右に入らない時は一覧の下に出す（右に寄せる） */
				pWnd->nX = max (0, SCRSIZEX - pWnd->nCx);
				pWnd->nY = nListBottom;

				/* 下だとセリフ（メッセージ欄）に重なる時は、一覧の上に入れば上に出す */
				/* （一覧の右端にそろえる。右上の所持金の窓と重なる時は下のまま） */
				int nAboveY = pWndList->nY - pWnd->nCy;
				int nAboveX = max (0, min (nListRight, SCRSIZEX) - pWnd->nCx);
				if ((nAboveY >= 0) &&
					IsWindowOverlapType (pWnd->nX, pWnd->nY, pWnd->nCx, pWnd->nCy, WNDTYPE_MSG) &&
					!IsWindowOverlapID (nAboveX, nAboveY, pWnd->nCx, pWnd->nCy, g_dwMsgIDGold)) {
					pWnd->nX = nAboveX;
					pWnd->nY = nAboveY;
				}
			}
			/* 右上の所持金の窓と重なる時は、その下に出す */
			int nNoGold = GetWindowID (g_dwMsgIDGold);
			if (nNoGold >= 0) {
				PWNDINFO pWndGold = (PWNDINFO)g_WndInfo[nNoGold];
				if ((pWnd->nX < pWndGold->nX + pWndGold->nCx) && (pWndGold->nX < pWnd->nX + pWnd->nCx) &&
					(pWnd->nY < pWndGold->nY + pWndGold->nCy) && (pWndGold->nY < pWnd->nY + pWnd->nCy)) {
					pWnd->nY = pWndGold->nY + pWndGold->nCy;
				}
			}
			/* 画面の下にはみ出す時は上にずらす */
			if (pWnd->nY + pWnd->nCy > SCRSIZEY) {
				pWnd->nY = max (0, SCRSIZEY - pWnd->nCy);
			}
		}
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	SetBkColor (hDC, RGB (40, 40, 40));
	wsprintf (szTmp, "%s", bForge ? szForgeTitle : ItemNameOf (pWnd->nData1));
	TextOut2 (hDC, 16, 0, szTmp, RGB (255, 255, 255));
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 16, 0, szTmp, RGB (255, 255, 255));
	if (bForge) {
		TextOut2 (hDC, 16, 16, szForgeLine1, RGB (255, 255, 255));
		TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * 1, szForgeLine2, RGB (255, 255, 255));
	} else {
		TextOut2 (hDC, 16, 16, "種類：", RGB (200, 200, 200));
		wsprintf (szTmp, "%s", aItemeTypeNameTbl[pItem->byType]);
		TextOut2 (hDC, 16 + ITEMINFO_LINE * 3, 16, szTmp, RGB (150, 255, 200));

		TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * 1, "価値：", RGB (200, 200, 200));
		wsprintf (szTmp, "%d", ItemGoldOf ((WORD)pWnd->nData1));
		TextOut2 (hDC, 16 + ITEMINFO_LINE * 3, 16 + ITEMINFO_LINE * 1, szTmp, RGB (150, 255, 200));
	}

	wEqu = 0xFFFF;
	switch (pItem->byType) {
	case ITEMTYPE_WEAPON:		/* 武器 */
		if (pItem->pData) {
			wEqu = ((PITEMINFO_WEAPON)pItem->pData)->wEqu;
			strcpy (szTmp, "攻撃力：");
		}
		break;
	case ITEMTYPE_ARMOR:		/* 鎧 */
		if (pItem->pData) {
			wEqu = ((PITEMINFO_ARMOR)pItem->pData)->wEqu;
			strcpy (szTmp, "守備力：");
		}
		break;
	case ITEMTYPE_SHILD:		/* 盾 */
		if (pItem->pData) {
			wEqu = ((PITEMINFO_SHILD)pItem->pData)->wEqu;
			strcpy (szTmp, "守備力：");
		}
		break;
	case ITEMTYPE_HELMET:		/* 兜 */
		if (pItem->pData) {
			wEqu = ((PITEMINFO_HELMET)pItem->pData)->wEqu;
			strcpy (szTmp, "守備力：");
		}
		break;
	case ITEMTYPE_EQU_HAND:		/* 装備(小手) */
		if (pItem->pData) {
			wEqu = ((PITEMINFO_EQU_HAND)pItem->pData)->wEqu;
			strcpy (szTmp, "守備力：");
		}
		break;
	case ITEMTYPE_EQU_LEG:		/* 装備(靴) */
		if (pItem->pData) {
			wEqu = ((PITEMINFO_EQU_LEG)pItem->pData)->wEqu;
			strcpy (szTmp, "守備力：");
		}
		break;
	case ITEMTYPE_EQU_ACC1:		/* 装備(首飾り) */
		if (pItem->pData) {
			wEqu = ((PITEMINFO_EQU_ACC1)pItem->pData)->wEqu;
			strcpy (szTmp, GetEquTypeLabel (byDefense));
		}
		break;
	case ITEMTYPE_EQU_ACC2:		/* 装備(指輪1) */
		if (pItem->pData) {
			wEqu = ((PITEMINFO_EQU_ACC2)pItem->pData)->wEqu;
			strcpy (szTmp, GetEquTypeLabel (byDefense));
		}
		break;
	case ITEMTYPE_EQU_ACC3:		/* 装備(指輪2) */
		if (pItem->pData) {
			wEqu = ((PITEMINFO_EQU_ACC3)pItem->pData)->wEqu;
			strcpy (szTmp, GetEquTypeLabel (byDefense));
		}
		break;
	}

	if (wEqu != 0xFFFF) {
		nLen = SboTextWidth (szTmp) / 2;
		TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * 2, szTmp, RGB (200, 200, 200));
		/* 鑑定済みの付与付きは「12（+2）」のように付与分も出す */
		if (ItemIsAppraised ((WORD)pWnd->nData1)) {
			int nValue = ItemValueOf ((WORD)pWnd->nData1);
			if (byDefense == EQUTYPE_DFMAGIC) {
				nValue += nDFMagic;
			}
			wsprintf (szTmp, "%d（%+d）", nValue, nValue - (int)pItem->byData);
		} else {
			wsprintf (szTmp, "%d", pItem->byData);
		}
		TextOut2 (hDC, 16 + ITEMINFO_LINE * nLen, 16 + ITEMINFO_LINE * 2, szTmp, RGB (150, 255, 200));
		int nEquipRow = 3;
		if (nDFMagic && (byDefense == EQUTYPE_DF)) {
			TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * nEquipRow, "魔法防御：", RGB (200, 200, 200));
			wsprintf (szTmp, "%d", nDFMagic);
			TextOut2 (hDC, 16 + ITEMINFO_LINE * 5, 16 + ITEMINFO_LINE * nEquipRow, szTmp, RGB (150, 255, 200));
			nEquipRow ++;
		}
		TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * nEquipRow, "装備：", RGB (200, 200, 200));
		wsprintf (szTmp, "%s", g_aEquUserInfo[wEqu]);
		/* 今の職業で装備できない時は赤（転職すれば使えるので注意だけ） */
		BOOL bJobOk = (pCharSex == NULL) || (wEqu >= g_aEquUserInfo.GetSize ()) || CheckEquUserInfo (wEqu, pCharSex->byJOB);
		TextOut2 (hDC, 16 + ITEMINFO_LINE * 3, 16 + ITEMINFO_LINE * nEquipRow, szTmp,
			bJobOk ? RGB (150, 255, 200) : RGB (255, 130, 130));
		/* 性別限定：装備できる時は他の値と同じ色、できない時は赤 */
		if (bSexLine) {
			BOOL bOk = CheckItemSexDistinction (pItem, pCharSex);
			TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * (nEquipRow + 1), "性別：", RGB (200, 200, 200));
			strcpy (szTmp, (pItem->bySexDistinction == SEXDISTINCTION_FEMALE) ? "女性のみ" : "男性のみ");
			TextOut2 (hDC, 16 + ITEMINFO_LINE * 3, 16 + ITEMINFO_LINE * (nEquipRow + 1), szTmp,
				bOk ? RGB (150, 255, 200) : RGB (255, 130, 130));
		}
	}

	if ((pItem->byType == ITEMTYPE_LIGHT) && pItem->pData) {
		PITEMINFO_LIGHT pLight = (PITEMINFO_LIGHT)pItem->pData;
		int nSec = pLight->wTime;
		TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * 2, "明るさ：", RGB (200, 200, 200));
		wsprintf (szTmp, "%d", pLight->byLevel);
		TextOut2 (hDC, 16 + ITEMINFO_LINE * 4, 16 + ITEMINFO_LINE * 2, szTmp, RGB (150, 255, 200));
		TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * 3, "維持時間：", RGB (200, 200, 200));
		if (!nSec) {
			strcpy (szTmp, "マップ移動まで");
		} else if (nSec < 60) {
			wsprintf (szTmp, "%d秒", nSec);
		} else if (nSec % 60 == 0) {
			wsprintf (szTmp, "%d分", nSec / 60);
		} else {
			wsprintf (szTmp, "%d分%d秒", nSec / 60, nSec % 60);
		}
		TextOut2 (hDC, 16 + ITEMINFO_LINE * 5, 16 + ITEMINFO_LINE * 3, szTmp, RGB (150, 255, 200));
	}

	/* 回復の道具：回復量（HP・Mana。固定幅か最大値に対する割合） */
	if (!bForge && pItem->pData) {
		char szHeal[64];
		int nRow = 2;

		if (pItem->byType == ITEMTYPE_HPUP) {
			PITEMINFO_HPUP pInfo = (PITEMINFO_HPUP)pItem->pData;
			MakeHealText (szHeal, sizeof (szHeal), "HP", pInfo->byRate, pInfo->wMin, pInfo->wMax);
			TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * nRow, "HP回復：", RGB (200, 200, 200));
			TextOut2 (hDC, 16 + ITEMINFO_LINE * 4, 16 + ITEMINFO_LINE * nRow, szHeal, RGB (150, 255, 200));
		} else if (pItem->byType == ITEMTYPE_MANAUP) {
			PITEMINFO_MANAUP pInfo = (PITEMINFO_MANAUP)pItem->pData;
			MakeHealText (szHeal, sizeof (szHeal), "Mana", pInfo->byRate, pInfo->wMin, pInfo->wMax);
			TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * nRow, "Mana回復：", RGB (200, 200, 200));
			TextOut2 (hDC, 16 + ITEMINFO_LINE * 5, 16 + ITEMINFO_LINE * nRow, szHeal, RGB (150, 255, 200));
		} else if (pItem->byType == ITEMTYPE_HPMANAUP) {
			PITEMINFO_HPMANAUP pInfo = (PITEMINFO_HPMANAUP)pItem->pData;
			MakeHealText (szHeal, sizeof (szHeal), "HP", pInfo->byRateHP, pInfo->wMinHP, pInfo->wMaxHP);
			TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * nRow, "HP回復：", RGB (200, 200, 200));
			TextOut2 (hDC, 16 + ITEMINFO_LINE * 4, 16 + ITEMINFO_LINE * nRow, szHeal, RGB (150, 255, 200));
			nRow ++;
			MakeHealText (szHeal, sizeof (szHeal), "Mana", pInfo->byRateMana, pInfo->wMinMana, pInfo->wMaxMana);
			TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * nRow, "Mana回復：", RGB (200, 200, 200));
			TextOut2 (hDC, 16 + ITEMINFO_LINE * 5, 16 + ITEMINFO_LINE * nRow, szHeal, RGB (150, 255, 200));
		}
	}

	/* 付与付きの装備：付与の名前（ハズレは赤、未鑑定は黄色） */
	if (bAffixLine) {
		TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * nAffixRow, "付与：", RGB (200, 200, 200));
		TextOut2 (hDC, 16 + ITEMINFO_LINE * 3, 16 + ITEMINFO_LINE * nAffixRow, szAffix,
			bAffixUnknown ? RGB (255, 230, 100) : bAffixBad ? RGB (255, 130, 130) : RGB (150, 255, 200));
	}

	/* お店の買う一覧：持っている数（手持ち・預かり所。預かり所は届くまで「?」） */
	if (bShopLine) {
		TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * nShopRow, "所持：", RGB (200, 200, 200));
		if (g_bProcShopLeaveOK && g_pLeaveInfo) {
			wsprintf (szTmp, "手持ち%d 預かり%d", nHaveHand, nHaveLeave);
		} else {
			wsprintf (szTmp, "手持ち%d 預かり?", nHaveHand);
		}
		TextOut2 (hDC, 16 + ITEMINFO_LINE * 3, 16 + ITEMINFO_LINE * nShopRow, szTmp, RGB (150, 255, 200));
	}

	/* 特技の書：覚える特技と説明 */
	if (pMagic) {
		int i;

		TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * 2, "特技：", RGB (200, 200, 200));
		wsprintf (szTmp, "%s", pMagic->szName);
		TextOut2 (hDC, 16 + ITEMINFO_LINE * 3, 16 + ITEMINFO_LINE * 2, szTmp, RGB (150, 255, 200));
		for (i = 0; i < nExplainLine; i ++) {
			TextOut2 (hDC, 16, 16 + ITEMINFO_LINE * (3 + i), aszExplain[i], RGB (255, 255, 255));
		}
	}

	/* 作り手の一覧の横：できる個数・材料・手数料 */
	if (pRecipe) {
		int nY = nFooterTop + 4, k;
		PCHARINFO pCharMy = g_aCharInfo[g_nMyCharID];

		if (pRecipe->byCount > 1) {
			TextOut2 (hDC, 16, nY, "できる数：", RGB (200, 200, 200));
			wsprintf (szTmp, "%d個", (int)pRecipe->byCount);
			TextOut2 (hDC, 16 + ITEMINFO_LINE * 5, nY, szTmp, RGB (150, 255, 200));
			nY += ITEMINFO_LINE;
		}
		TextOut2 (hDC, 16, nY, "必要な材料", RGB (200, 200, 200));
		nY += ITEMINFO_LINE;
		for (k = 0; k < MAX_RECIPEMAT; k ++) {
			if ((pRecipe->awMatItem[k] == 0) || (pRecipe->abyMatCount[k] == 0) ||
				((int)pRecipe->awMatItem[k] >= g_aItemInfo.GetSize ())) {
				continue;
			}
			int nHave = MakerCountHave (pRecipe->awMatItem[k]);
			COLORREF clMat = (nHave >= (int)pRecipe->abyMatCount[k]) ? RGB (150, 255, 200) : RGB (255, 130, 130);
			TextOut2 (hDC, 16 + 8, nY, g_aItemInfo[pRecipe->awMatItem[k]]->szName, RGB (255, 255, 255));
			wsprintf (szTmp, "%d/%d", nHave, (int)pRecipe->abyMatCount[k]);
			TextOut2 (hDC, pWnd->nCx - 16 - 8 * (int)strlen (szTmp), nY, szTmp, clMat);
			nY += ITEMINFO_LINE;
		}
		TextOut2 (hDC, 16, nY, "手数料：", RGB (200, 200, 200));
		wsprintf (szTmp, "%dG", (int)pRecipe->dwGold);
		TextOut2 (hDC, 16 + ITEMINFO_LINE * 4, nY, szTmp, (pCharMy->dwGold >= pRecipe->dwGold) ? RGB (150, 255, 200) : RGB (255, 130, 130));
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();
}


/* ========================================================================= */
/* 関数名：	DrawWindowDEAD_COMMAND											 */
/* 内容：	ウィンドウの描画(死亡中：コマンド)								 */
/* 日付：	2005/11/01														 */
/* ========================================================================= */

void DrawWindowDEAD_COMMAND(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	SetBkColor (hDC, RGB (40, 40, 40));
	SetBkMode (hDC, TRANSPARENT);

	TextOut2 (hDC, 16 * 2, 16, "この場で助けを待つ",		RGB (255, 255, 255));
	TextOut2 (hDC, 16 * 2, 32, "記録した場所で復活する",	RGB (255, 255, 255));

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
}


/* ========================================================================= */
/* 関数名：	DrawWindowSTATUSMAGIC											 */
/* 内容：	ウィンドウの描画(強さ：覚えている特技)							 */
/* 			上に特技の一覧、下にカーソルのある特技の説明を出す				 */
/* 日付：	2026/11/07														 */
/* ========================================================================= */

void DrawWindowSTATUSMAGIC(PWNDINFO pWnd)
{
	if (pWnd->dwTimeDrawStart) {
		if (pWnd->nData2 > 0) {
			DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		}
		return;
	}

	int i, nNo = 0;
	int nListCy = STATUSMAGIC_LIST_CY (pWnd->nData2);
	int xUse = pWnd->nCx - 16 - 8 * 8 - 8 - 8 * 8;		/* 使える場面の位置 */
	int xMana = pWnd->nCx - 16 - 8 * 8;					/* 消費Manaの位置 */
	char szTmp[128];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	PMAGICINFO pSelect = NULL;

	DrawWindowFrame2 (pWnd, 0, 0, pWnd->nCx, nListCy);
	DrawWindowFrame2 (pWnd, 0, nListCy, pWnd->nCx, STATUSMAGIC_EXPLAIN_CY);

	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);

	/* 枠の上に載る見出しは背景を塗ってから重ねて描く（「強さ」と同じ） */
	/* 入れ替え中(dwData=1+選んだ行)は見出しを「入れ替え」にして、選んだ行を黄色で描く */
	LPSTR pszTitle = (LPSTR)(pWnd->dwData ? "入れ替え" : "特技");
	LPSTR pszHint = (LPSTR)(pWnd->dwData ? "入れ替える先を選んでね" : "決定で並べ替え・1〜5キーで登録");
	int xHint = 32 + SboTextWidth (pszTitle) * 8 + 16;
	SetBkColor (hDC, RGB (40, 40, 40));
	TextOut2 (hDC, 32, 0, pszTitle, RGB (255, 255, 255));
	TextOut2 (hDC, 32, nListCy, "説明", RGB (255, 255, 255));
	TextOut2 (hDC, xHint, 0, pszHint, RGB (255, 230, 100));
	SetBkMode (hDC, TRANSPARENT);
	TextOut2 (hDC, 32, 0, pszTitle, RGB (255, 255, 255));
	TextOut2 (hDC, 32, nListCy, "説明", RGB (255, 255, 255));
	TextOut2 (hDC, xHint, 0, pszHint, RGB (255, 230, 100));

	if (pWnd->nData2 == 0) {
		TextOut2 (hDC, 32, 16, "覚えている特技はありません", RGB (200, 200, 200));
	}

	for (i = 0; i < MAX_USEMAGIC; i ++) {
		BYTE byMagicID = pChar->abyMagic[i];
		if (byMagicID == 0) {
			break;
		}
		if (byMagicID >= g_aMagicInfo.GetSize ()) {
			continue;
		}
		if (nNo >= pWnd->nData2) {
			break;
		}
		PMAGICINFO pInfo = g_aMagicInfo[byMagicID];
		int y = 16 + nNo * 16;

		TextOut2 (hDC, 32, y, pInfo->szName,
				((pWnd->dwData != 0) && ((int)pWnd->dwData - 1 == nNo)) ? RGB (255, 255, 0) : RGB (255, 255, 255));

		/* 特技ショートカットに登録している番号 */
		int nKey = GetMagicKeyNo (byMagicID);
		if (nKey >= 0) {
			wsprintf (szTmp, "%d", nKey + 1);
			TextOut2 (hDC, xUse - 16, y, szTmp, RGB (255, 230, 100));
		}

		/* 使える場面（「特技」コマンドに出るのは「ふだん」と「いつでも」） */
		LPCSTR pszUse = "ふだん";
		COLORREF clUse = RGB (150, 220, 255);
		switch (pInfo->byTypeInfoID) {
		case MAGICUSETYPE_BATTLE:		pszUse = "戦闘中";		clUse = RGB (255, 180, 150);	break;
		case MAGICUSETYPE_WALKBATTLE:	pszUse = "いつでも";	clUse = RGB (150, 255, 200);	break;
		}
		TextOut2 (hDC, xUse, y, (LPSTR)pszUse, clUse);

		wsprintf (szTmp, "Mana%4d", pInfo->wMana);
		TextOut2 (hDC, xMana, y, szTmp, RGB (200, 200, 200));

		if (nNo == pWnd->nData1) {
			pSelect = pInfo;
		}
		nNo ++;
	}

	/* カーソルのある特技の説明（16ドットの字） */
	if (pSelect) {
		char aszExplain[STATUSMAGIC_EXPLAIN_LINE][128];
		int nLine;

		SelectObject (hDC, g_hFontBasic);
		nLine = MakeMagicExplainLines (pSelect, pWnd->nCx, aszExplain, STATUSMAGIC_EXPLAIN_LINE);
		for (i = 0; i < nLine; i ++) {
			TextOut2 (hDC, 16, nListCy + 16 + 16 * i, aszExplain[i], RGB (255, 255, 255));
		}
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	if (pWnd->nData2 > 0) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
	}
}


/* ========================================================================= */
/* 関数名：DrawWindowMARKET													 */
/* 内容：ウィンドウの描画(取引所の受付：メニュー・一覧・品選び・値段・確認)	 */
/*       見た目は預かり所・お店の一覧と同じ（白い字・カーソル・枠）			 */
/* ========================================================================= */
void DrawWindowMARKET(PWNDINFO pWnd)
{
	char szTmp[160], szTmp2[160];
	int i, nNo;
	COLORREF clText;
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	/* 値段の入力は、描き終わっていればカーソルも要らない */
	if (pWnd->dwTimeDrawStart) {
		if (pWnd->nType2 != MARKETWND_PRICE) {
			DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		}
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);
	SetBkColor (hDC, RGB (40, 40, 40));

	switch (pWnd->nType2) {
	case MARKETWND_MENU:
		TextOut2 (hDC, 32, 16, "買う", RGB (255, 255, 255));
		TextOut2 (hDC, 32, 32, "出品する", RGB (255, 255, 255));
		TextOut2 (hDC, 32, 48, "自分の出品", RGB (255, 255, 255));
		TextOut2 (hDC, 32, 64, "売上を受け取る", RGB (255, 255, 255));
		TextOut2 (hDC, 32, 80, "やめる", RGB (255, 255, 255));
		break;

	case MARKETWND_LIST:
		{
			int nKind = (int)pWnd->dwData;
			int nNameUnit, nPriceChar, nThirdUnit;
			MarketGetLayout (nKind, &nNameUnit, &nPriceChar, &nThirdUnit);
			int xPrice = 32 + (nNameUnit + 1) * 8;
			int xThird = xPrice + (nPriceChar + 1) * 8;

			for (i = 0; i < pWnd->nData2; i ++) {
				nNo = (int)pWnd->byData1 + i;
				if (nNo >= (int)g_MarketList.byCount) {
					break;
				}
				const MARKETENTRY *pEntry = &g_MarketList.aEntry[nNo];
				/* 買う一覧：所持金が足りない品は灰色。自分の出品：期限切れの品は灰色 */
				if (nKind == MARKETLIST_BUY) {
					clText = (pChar->dwGold >= pEntry->dwPrice) ? RGB (255, 255, 255) : RGB (150, 150, 150);
				} else {
					clText = (pEntry->byState == MARKETSTATE_EXPIRED) ? RGB (150, 150, 150) : RGB (255, 255, 255);
				}
				MarketCutText (szTmp, sizeof (szTmp), MarketItemName (pEntry->wItemID), nNameUnit);
				TextOut2 (hDC, 32, 16 + i * 16, szTmp, clText);

				/* 値段は右にそろえる（左を空白で埋める） */
				wsprintf (szTmp, "%dG", (int)pEntry->dwPrice);
				int nPad = max (nPriceChar - (int)strlen (szTmp), 0);
				FillMemory (szTmp2, nPad, ' ');
				lstrcpy (&szTmp2[nPad], szTmp);
				TextOut2 (hDC, xPrice, 16 + i * 16, szTmp2, clText);

				MarketThirdText (nKind, pEntry, szTmp, sizeof (szTmp));
				TextOut2 (hDC, xThird, 16 + i * 16, szTmp, clText);
			}
			/* 上下に続きがあれば枠に▲▼（道具・預かり所と同じ） */
			DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, pWnd->byData1, pWnd->nData2, (int)g_MarketList.byCount);
		}
		break;

	case MARKETWND_ITEM:
		{
			int nCount = GetItemCount (g_nMyCharID);
			for (i = 0; i < pWnd->nData2; i ++) {
				nNo = (int)pWnd->byData1 + i;
				if (nNo >= nCount) {
					break;
				}
				PITEMINFO pItem = g_aItemInfo[pChar->waItem[nNo]];
				/* 取引できない品は灰色（装備中の印は預かり所と同じ） */
				clText = (pItem->byFlg & ITEMFLG_TRADE) ? RGB (150, 150, 150) : RGB (255, 255, 255);
				TextOut2 (hDC, 32, 16 + i * 16, (char *)ItemNameOf (pChar->waItem[nNo]), clText);
				for (int j = 0; j < 10; j ++) {
					if (pChar->waEqu[j] == nNo) {
						pWnd->pDib->Blt (16, 16 + i * 16, 8, 16, g_pDibSystem, 64, 16, TRUE);
					}
				}
			}
			DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, pWnd->byData1, pWnd->nData2, nCount);
		}
		break;

	case MARKETWND_PRICE:
		wsprintf (szTmp, "%06dG", pWnd->nData1);
		if (pWnd->byAnime == 1) {
			szTmp[pWnd->byData1] = '*';
		}
		TextOut2 (hDC, 16, 16, szTmp, RGB (255, 255, 255));
		break;

	case MARKETWND_CONF:
		TextOut2 (hDC, 32, 16, "はい", RGB (255, 255, 255));
		TextOut2 (hDC, 32, 32, "いいえ", RGB (255, 255, 255));
		break;
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	if (pWnd->nType2 != MARKETWND_PRICE) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
	}
}


/* ========================================================================= */
/* 関数名：DrawWindowRECYCLE												 */
/* 内容：ウィンドウの描画(リサイクルボックス：メニュー・中身の一覧・品選び・個数) */
/*       見た目は取引所・預かり所の一覧と同じ（白い字・カーソル・枠・▲▼）	 */
/* ========================================================================= */
void DrawWindowRECYCLE(PWNDINFO pWnd)
{
	char szTmp[160], szTmp2[160];
	int i, nNo;
	COLORREF clText;
	int xCount = 32 + (RECYCLE_NAMEUNIT + 1) * 8;

	/* 個数の入力は、描き終わっていればカーソルも要らない */
	if (pWnd->dwTimeDrawStart) {
		if (pWnd->nType2 != RECYCLEWND_COUNT) {
			DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
		}
		return;
	}

	DrawWindowFrame (pWnd);
	HDC hDC = pWnd->pDib->Lock ();
	HFONT hFontOld = (HFONT)SelectObject (hDC, g_hFontBasic);
	SetBkMode (hDC, TRANSPARENT);
	SetBkColor (hDC, RGB (40, 40, 40));

	switch (pWnd->nType2) {
	case RECYCLEWND_MENU:
		TextOut2 (hDC, 32, 16, "入れる", RGB (255, 255, 255));
		TextOut2 (hDC, 32, 32, "もらう", RGB (255, 255, 255));
		TextOut2 (hDC, 32, 48, "やめる", RGB (255, 255, 255));
		break;

	case RECYCLEWND_LIST:
		for (i = 0; i < pWnd->nData2; i ++) {
			nNo = (int)pWnd->byData1 + i;
			if (nNo >= (int)g_RecycleList.byKind) {
				break;
			}
			const RECYCLEENTRY *pEntry = &g_RecycleList.aEntry[nNo];
			/* 今日もう もらえない時は灰色 */
			clText = (g_nRecycleLeft > 0) ? RGB (255, 255, 255) : RGB (150, 150, 150);
			MarketCutText (szTmp, sizeof (szTmp), MarketItemName (pEntry->wItemID), RECYCLE_NAMEUNIT);
			TextOut2 (hDC, 32, 16 + i * 16, szTmp, clText);
			/* 個数は右にそろえる（左を空白で埋める） */
			wsprintf (szTmp, "x%d", (int)pEntry->byCount);
			int nPad = max (RECYCLE_COUNTCHAR - (int)strlen (szTmp), 0);
			FillMemory (szTmp2, nPad, ' ');
			lstrcpy (&szTmp2[nPad], szTmp);
			TextOut2 (hDC, xCount, 16 + i * 16, szTmp2, clText);
		}
		/* 上下に続きがあれば枠に▲▼（道具・預かり所と同じ） */
		DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, pWnd->byData1, pWnd->nData2, (int)g_RecycleList.byKind);
		break;

	case RECYCLEWND_ITEM:
		for (i = 0; i < pWnd->nData2; i ++) {
			nNo = (int)pWnd->byData1 + i;
			if (nNo >= g_nRecycleHandCount) {
				break;
			}
			const RECYCLEHAND *pHand = &g_aRecycleHand[nNo];
			/* 入れられる品が 1 つも無い（全部装備中・取り引き不可）は灰色 */
			clText = (pHand->byOk > 0) ? RGB (255, 255, 255) : RGB (150, 150, 150);
			MarketCutText (szTmp, sizeof (szTmp), MarketItemName (pHand->wItemID), RECYCLE_NAMEUNIT);
			TextOut2 (hDC, 32, 16 + i * 16, szTmp, clText);
			/* 持っている数を右にそろえる（入れられる数が違う時は入れられる数） */
			wsprintf (szTmp, "x%d", (int)pHand->byOk);
			int nPad = max (RECYCLE_COUNTCHAR - (int)strlen (szTmp), 0);
			FillMemory (szTmp2, nPad, ' ');
			lstrcpy (&szTmp2[nPad], szTmp);
			TextOut2 (hDC, xCount, 16 + i * 16, szTmp2, clText);
		}
		DrawListScrollMark (hDC, pWnd->nCx, pWnd->nCy, pWnd->byData1, pWnd->nData2, g_nRecycleHandCount);
		break;

	case RECYCLEWND_COUNT:
		wsprintf (szTmp, "%2d / %2d個", pWnd->nData1, pWnd->nData2);
		TextOut2 (hDC, 16, 16, szTmp, RGB (255, 255, 255));
		break;
	}

	SelectObject (hDC, hFontOld);
	pWnd->pDib->Unlock ();
	pWnd->dwTimeDrawStart = timeGetTime ();

	if (pWnd->nType2 != RECYCLEWND_COUNT) {
		DrawCursor (pWnd, 16, 16 + pWnd->nData1 * 16);
	}
}


/* ========================================================================= */
/* 関数名：EraseWindow														 */
/* 内容：ウィンドウの消去													 */
/* 日付：2003/05/01															 */
/* ========================================================================= */
void EraseWindow(PWNDINFO pWnd)
{
	int i;

	if (pWnd == NULL) {
		return;
	}

	if (pWnd->pChild) {
		EraseWindow ((PWNDINFO)pWnd->pChild);
	}

	if (pWnd->pWndTmp) {
		EraseWindow ((PWNDINFO)pWnd->pWndTmp);
		pWnd->pWndTmp = NULL;
	}

	switch (pWnd->nType) {
	case WNDTYPE_COMMAND:
	case WNDTYPE_BATTLE_COMMAND:
	case WNDTYPE_SUBGAME_BOMBSET:
	case WNDTYPE_DEAD_COMMAND:
		g_dwMsgIDCommand = 0;
		break;

	case WNDTYPE_MSG:
	case WNDTYPE_MSGVIEW:
	case WNDTYPE_MSG3SEC:
		/* 会話データの台詞の窓を閉じたら、サーバーへ知らせる（保留していた見え直し・寸劇を送ってもらう） */
		if ((pWnd->nType == WNDTYPE_MSG) && pWnd->bTalkClose && (g_byGameState >= GAMESTATE_MOVE)) {
			pWnd->bTalkClose = FALSE;
			SendCmdTALKCLOSE (0);
		}
		SAFE_DELETE_ARRAY (pWnd->pszMsg);
		break;

	case WNDTYPE_CONF:
		if (pWnd->nType2 == IDCONFIRMTYPE_TALKMENU) {
			SAFE_DELETE_ARRAY (pWnd->pszMsg);					/* 項目メニューが持つ項目名 */
		}
		break;

	case WNDTYPE_LOGIN:
		if (g_hWndAcc) {
			SetWindowLong (g_hWndAcc, GWL_WNDPROC, (LONG)g_OrgWndProcAcc);
			DestroyWindow (g_hWndAcc);
			g_hWndAcc = NULL;
		}
		if (g_hWndPas) {
			SetWindowLong (g_hWndPas, GWL_WNDPROC, (LONG)g_OrgWndProcPas);
			DestroyWindow (g_hWndPas);
			g_hWndPas = NULL;
		}
		if (g_hWndCon) {
			SetWindowLong (g_hWndCon, GWL_WNDPROC, (LONG)g_OrgWndProcCon);
			DestroyWindow (g_hWndCon);
			g_hWndCon = NULL;
		}
		SetFocus (g_hWndMain);
		break;

	case WNDTYPE_LOGINMENUCHARMAKE:
		SetWindowLong (g_hWndName, GWL_WNDPROC, (LONG)g_OrgWndProcName);
		DestroyWindow (g_hWndName);
		SetWindowLong (g_hWndMake, GWL_WNDPROC, (LONG)g_OrgWndProcMake);
		DestroyWindow (g_hWndMake);
		break;

	case WNDTYPE_SPEECH:
	case WNDTYPE_SPEECHEDIT:
	case WNDTYPE_CHGPASSWORD:
		if (g_hWndSpeech) {
			/* IMEをオフにする */
			HIMC hImc = ImmGetContext (g_hWndSpeech);
			ImmSetOpenStatus (hImc, FALSE);
			ImmReleaseContext (g_hWndSpeech, hImc);

			SetWindowLong (g_hWndSpeech, GWL_WNDPROC, (LONG)g_OrgWndProcSpeech);
			DestroyWindow (g_hWndSpeech);
			g_hWndSpeech = NULL;
			g_bSpeech = FALSE;
			SetFocus (g_hWndMain);
		}
		break;

	case WNDTYPE_COMMANDITEMCHAR:
	case WNDTYPE_COMMANDITEMBATTLE:
	case WNDTYPE_COMMANDTRADE:
	case WNDTYPE_BATTLE_TARGET:
	case WNDTYPE_COMMANDTALK:
	case WNDTYPE_COMMANDPARTYCHAR:
		for (i = 0; i < g_aUseCharInfo.GetSize (); i ++) {
			SAFE_DELETE (g_aUseCharInfo[i]);
		}
		g_aUseCharInfo.RemoveAll ();
		break;

	case WNDTYPE_TRADE:
		SAFE_DELETE (g_pTradeInfo);
		g_dwMsgIDTRADE = 0;
		break;

	case WNDTYPE_GOLD:
		g_dwMsgIDGold = 0;
		break;

	case WNDTYPE_QUEST:
		/* 閉じたら、お知らせ・返事待ちは捨てる */
		g_szQuestMsg[0] = 0;
		g_dwQuestWaitTime = 0;
		break;

	case WNDTYPE_MAKER:
		/* 一覧を閉じたら作り手の画面は終わり（確認ウィンドウだけでは終わらない） */

		if ((pWnd->nType2 == MAKERWND_LIST) || (pWnd->nType2 == MAKERWND_APPRAISE)) {
			g_nProcMakerID = -1;
			g_bProcMakerLeaveOK = FALSE;
			g_bProcMakerWait = FALSE;
			/* 一緒に出していた所持金の窓も消す */
			int nNoGold = GetWindowID (g_dwMsgIDGold);
			if (nNoGold >= 0) {
				EraseWindow ((PWNDINFO)g_WndInfo[nNoGold]);
			}
		}
		break;
	}

	/* 別の窓（発言欄など）を閉じても、後から開いた一覧の入力先は残す。 */
	BOOL bActive = (g_dwActiveMsgID == pWnd->dwID);
	if (bActive) {
		g_dwActiveMsgID = 0;
	}
	if (pWnd->pParent) {
		PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;
		pWndParent->pChild = NULL;
		if (bActive) {
			g_dwActiveMsgID = pWndParent->dwID;
		}
	}

	int nCount = g_WndInfo.GetSize ();
	for (i = 0; i < g_WndInfo.GetSize (); i ++) {
		if (g_WndInfo[i]->dwID == pWnd->dwID) {
			g_WndInfo.RemoveAt (i);
			break;
		}
	}
	SAFE_DELETE (pWnd->pDib);
	SAFE_DELETE (pWnd);
	g_nProcMsg = 0;
}


/* ========================================================================= */
/* 関数名：	AllEraseWindow													 */
/* 内容：	全てのウィンドウ消去											 */
/* 日付：	2003/11/02														 */
/* ========================================================================= */

void AllEraseWindow(void)
{
	int nCount;
	PWNDINFO pWnd;

	while (1) {
		nCount = g_WndInfo.GetSize ();
		if (nCount == 0) {
			break;
		}
		pWnd = g_WndInfo[0];
		EraseWindow (pWnd);
	}
}

/* Copyright(C)URARA-works 2003-2005 */
