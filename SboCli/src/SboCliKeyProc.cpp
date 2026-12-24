/* Copyright(C)URARA-works 2003-2005 */
/* ========================================================================= */
/* 登録クラス名：	SBOCLI													 */
/* 概要：			キー入力処理											 */
/* 作成：			年がら年中春うらら(URARA-works)							 */
/* 作成開始日：		2003/04/29												 */
/* ========================================================================= */
#include "stdafx.h"
#include "../../Common/Info/InfoJob.h"
#include "Glbldata.h"
#include "SboCliMain.h"
#include "common/ItemUseRules.h"
#include "SboCliMakeWindow.h"
#include "SboCliDrawWindow.h"
#include "SboCliSendCmd.h"
#include "SboCliRecvCmd.h"
#include "SboCliMsgLogWindow.h"
#include "SboCliDrawScreen.h"
#include "SboCliAutoMap.h"
#include "SboCliScene.h"
#include "common/FallingPuzzle.h"
#include "common/Pinball.h"
#include "SboCliPinball.h"
#include "common/Janjan.h"
#include "common/MazeAttack.h"
#include "common/MazeTable.h"
#include <vector>

/* 装備品の装備職業情報の番号を返す（装備品でなければ 0xFFFF） */
static WORD ShopGetItemEquNo(PITEMINFO pItem)
{
	if (pItem->pData == NULL) {
		return 0xFFFF;
	}
	switch (pItem->byType) {
	case ITEMTYPE_WEAPON:	return ((PITEMINFO_WEAPON)pItem->pData)->wEqu;
	case ITEMTYPE_ARMOR:	return ((PITEMINFO_ARMOR)pItem->pData)->wEqu;
	case ITEMTYPE_SHILD:	return ((PITEMINFO_SHILD)pItem->pData)->wEqu;
	case ITEMTYPE_HELMET:	return ((PITEMINFO_HELMET)pItem->pData)->wEqu;
	case ITEMTYPE_EQU_HAND:	return ((PITEMINFO_EQU_HAND)pItem->pData)->wEqu;
	case ITEMTYPE_EQU_LEG:	return ((PITEMINFO_EQU_LEG)pItem->pData)->wEqu;
	case ITEMTYPE_EQU_ACC1:	return ((PITEMINFO_EQU_ACC1)pItem->pData)->wEqu;
	case ITEMTYPE_EQU_ACC2:	return ((PITEMINFO_EQU_ACC2)pItem->pData)->wEqu;
	case ITEMTYPE_EQU_ACC3:	return ((PITEMINFO_EQU_ACC3)pItem->pData)->wEqu;
	}
	return 0xFFFF;
}

/* お店の「買う」確認文：自分が装備できない品（性別・今の職業）なら注意書きを足す（買うこと自体は止めない） */
static void ShopAddEquWarn(LPSTR pszMsg, int nSize, PITEMINFO pItem, PCHARINFO pChar)
{
	/* @1 は次の行へ */
	if ((pItem->bySexDistinction != SEXDISTINCTION_ALL) && !CheckItemSexDistinction (pItem, pChar)) {
		strcat (pszMsg, (pItem->bySexDistinction == SEXDISTINCTION_FEMALE) ?
			"@1※この品は女性しか装備できません。" : "@1※この品は男性しか装備できません。");
	}
	/* 職業は転職すれば使えるので「今の職業では」とする */
	WORD wEqu = ShopGetItemEquNo (pItem);
	if ((wEqu != 0xFFFF) && (wEqu < g_aEquUserInfo.GetSize ()) && !CheckEquUserInfo (wEqu, pChar->byJOB)) {
		strcat (pszMsg, "@1※今の職業では装備できません。");
	}
	pszMsg[nSize - 1] = 0;
}

/* お店で一度に買える最大個数（所持金/単価・手持ちの空き・99 の一番小さい数。大事な物は大事な物の欄の空き） */
static int ShopBuyMaxCount(PSHOPINFO pShop, int nSel, PCHARINFO pChar)
{
	WORD wItem = pShop->awItem[nSel];
	if (!ItemIDValid (wItem)) {
		return 1;
	}
	PITEMINFO pItem = g_aItemInfo[wItem];
	int nMax = 99;
	if (pItem->dwGold > 0) {
		nMax = min (nMax, (int)min (pChar->dwGold / pItem->dwGold, (DWORD)99));
	}
	int nSpace = (pItem->byFlg & ITEMFLG_IMPORTANT) ?
			(MAX_IMPORTANT - GetImportantCount (g_nMyCharID)) : (MAX_MYITEM - GetItemCount (g_nMyCharID));
	nMax = min (nMax, nSpace);
	return max (nMax, 0);
}

/* お店の「買う」確認窓（はい・いいえ＋確認文）を出す。確認文の品名には個数を、金額には合計を入れる */
static void ShopMakeBuyConfirm(PSHOPINFO pShop, int nSel, int nCount, BOOL bSellShop, PCHARINFO pChar)
{
	PWNDINFO pWndTmp = MakeWindowSHOP_CONF ();
	if (bSellShop) {
		pWndTmp->nType = WNDTYPE_SHOPSELL;
	}
	g_WndInfo.Add (pWndTmp);
	g_dwActiveMsgID = pWndTmp->dwID;
	g_nProcShopSelect = nSel;
	g_nProcShopBuyCount = nCount;

	char szMsgTmp[2048], szName[256];
	PITEMINFO pItem = g_aItemInfo[pShop->awItem[nSel]];
	if (nCount > 1) {
		wsprintf (szName, "%s×%d個", ItemNameOf (pShop->awItem[nSel]), nCount);
	} else {
		wsprintf (szName, "%s", ItemNameOf (pShop->awItem[nSel]));
	}
	wsprintf (szMsgTmp, pShop->apMsg[SHOPMSG_BUYCONF], szName, pItem->dwGold * nCount);
	ShopAddEquWarn (szMsgTmp, sizeof (szMsgTmp), pItem, pChar);
	PWNDINFO pWndNew = MakeWindowMSG (szMsgTmp, TRUE);
	pWndNew->pParent = pWndTmp;
	pWndTmp->pChild = pWndNew;
	g_WndInfo.Add (pWndNew);
}

/* ========================================================================= */
/* 関数名：ViewModeNext														 */
/* 内容：Tab の表示切り替え（なし→名前→HP→名前とHP→［地図］→なし）		 */
/*       地図は探索マップが使える場所だけ。地図の間は名前とHPも出したまま	 */
/* ========================================================================= */
static void ViewModeNext(void)
{
	if (AutoMapIsShown ()) {
		AutoMapToggleKey ();			/* 地図を閉じて最初へ */
		g_byViewMode = 0;
	} else if ((g_byViewMode >= 3) && AutoMapIsAvailable ()) {
		AutoMapToggleKey ();			/* 名前とHPの次は地図 */
		g_byViewMode = 3;
	} else {
		g_byViewMode ++;
		if (g_byViewMode >= 4) {
			g_byViewMode = 0;
		}
	}
	SaveIniOption ();
}

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
/* キー入力処理 */
void KeyProc								(void);						/* キー入力処理 */
void KeyProcMove							(BYTE, BYTE);				/* 歩き中 */
void KeyProcMoveNext						(void);						/* 歩き終わった時の続けて歩く処理 */
void KeyProcDead							(BYTE, BYTE);				/* 死亡中 */
void KeyProcLOGINMENU						(PWNDINFO, BYTE, BYTE);		/* ログインメニュー */
void KeyProcCOMMAND							(PWNDINFO, BYTE, BYTE);		/* コマンド */
void KeyProcCOMMANDETC						(PWNDINFO, BYTE, BYTE);		/* その他コマンド */
void KeyProcCOMMANDETC_CONF					(PWNDINFO, BYTE, BYTE);		/* 管理人呼び出し確認 */
void KeyProcCOMMANDITEM						(PWNDINFO, BYTE, BYTE);		/* 道具コマンド */
void KeyProcIMPORTANT						(PWNDINFO, BYTE, BYTE);		/* 大事な物の一覧（見るだけ） */
void KeyProcCOMMANDITEMBATTLE				(PWNDINFO, BYTE, BYTE);		/* 道具コマンド(戦闘マップ) */
void KeyProcCOMMANDITEMPROC					(PWNDINFO, BYTE, BYTE);		/* 道具処理選択 */
void KeyProcSORTMENU						(PWNDINFO, BYTE, BYTE);		/* 並べ替え：入れ替え・種類順・50音順 */
void KeyProcCOMMANDITEMCHAR					(PWNDINFO, BYTE, BYTE);		/* 道具使う相手選択 */
void KeyProcCOMMANDOPTION					(PWNDINFO, BYTE, BYTE);		/* オプションコマンド */
void KeyProcCOMMANDOPTIONVOLSOUND			(PWNDINFO, BYTE, BYTE);		/* 効果音音量設定 */
void KeyProcCOMMANDOPTIONVOLMUSIC			(PWNDINFO, BYTE, BYTE);		/* 曲音量設定 */
void KeyProcCOMMANDSTATUS					(PWNDINFO, BYTE, BYTE);		/* 強さコマンド */
void KeyProcMSG								(PWNDINFO, BYTE, BYTE);		/* メッセージ */
extern BOOL MsgProc							(PWNDINFO);					/* メッセージ処理（SboCliMain.cpp） */
void KeyProcMALEFAMALE						(PWNDINFO, BYTE, BYTE);		/* 男女 */
void KeyProcDELETECONFIRM					(PWNDINFO, BYTE, BYTE);		/* 削除確認 */
void KeyProcNAMECOLOR						(PWNDINFO, BYTE, BYTE);		/* 名前の色設定 */
void KeyProcSHOP							(PWNDINFO, BYTE, BYTE);		/* 店 */
void KeyProcSHOPSELL						(PWNDINFO, BYTE, BYTE);		/* 店(売るだけ) */
void KeyProcSPEECHEDIT						(PWNDINFO, BYTE, BYTE);		/* 自己紹介設定 */
void KeyProcCOMMANDEQU						(PWNDINFO, BYTE, BYTE);		/* 装備 */
void KeyProcCOMMANDEQUSUB					(PWNDINFO, BYTE, BYTE);		/* 装備(種類別) */
void KeyProcLEAVE							(PWNDINFO, BYTE, BYTE);		/* 預かり所 */
void KeyProcCOMMANDTRADE					(PWNDINFO, BYTE, BYTE);		/* 取り引きコマンド */
void KeyProcTRADE							(PWNDINFO, BYTE, BYTE);		/* 取り引き */
void KeyProcTRADEITEM						(PWNDINFO, BYTE, BYTE);		/* 取り引き：アイテム選択 */
void KeyProcTRADEGOLD						(PWNDINFO, BYTE, BYTE);		/* 取り引き：金額設定 */
void KeyProcSUBGAME_BOMBSET					(PWNDINFO, BYTE, BYTE);		/* サブゲーム：爆弾ゲーム設定 */
void KeyProcCHGPASSWORD						(PWNDINFO, BYTE, BYTE);		/* パスワードの変更 */
void KeyProcCOMMANDPARTY					(PWNDINFO, BYTE, BYTE);		/* 仲間ウィンドウ */
void KeyProcTargetChar				(PWNDINFO, BYTE, BYTE);		/* 話す・誘う相手選択 */
void KeyProcCONF							(PWNDINFO, BYTE, BYTE);		/* 確認 */
void StartPosConfirmEnd					(PWNDINFO, BOOL);			/* 復活位置の確認の後処理 */
void StartPosFinish						(PWNDINFO, BOOL, int, int);	/* 復活位置を記録する・しないを決めてセリフの続きへ */
void KeyProcJOB								(PWNDINFO, BYTE, BYTE);		/* 冒険者登録所 */
void KeyProcCOMMANDMAGIC					(PWNDINFO, BYTE, BYTE);		/* 魔法コマンド */
void KeyProcCOMMANDMAGICBATTLE				(PWNDINFO, BYTE, BYTE);		/* 魔法コマンド(戦闘マップ) */
void KeyProcSUBWAR_SELECTTEAM				(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：チーム選択 */
void KeyProcSUBWAR_WAIT						(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：他のプレイヤー待ち */
void KeyProcSUBWAR_SELECTRULE				(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：ルール選択 */
void KeyProcSUBWAR_SELECTJOB				(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：職業選択 */
void KeyProcSUBWAR_SELECTTURN				(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：行動順序 */
void KeyProcSUBWAR_TURN						(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：行動選択 */
void KeyProcSUBWAR_TURN_MOVE				(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：行動(移動) */
void KeyProcSUBWAR_TURN_ATACK				(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：行動(攻撃) */
void KeyProcSUBWAR_TURN_DIFENCE_FIGHTER		(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：防御：戦士 */
void KeyProcSUBWAR_TURN_DIFENCE_MARTIAL		(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：防御：武道家 */
void KeyProcSUBWAR_TURN_DIFENCE_WITCH		(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：防御：魔法使い */
void KeyProcSUBWAR_TURN_DIFENCE_PRIEST		(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：防御：僧侶 */
void KeyProcSUBWAR_TURN_DIFENCE_WITCH2		(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：魔法防御：魔法使い */
void KeyProcSUBWAR_TURN_MAGIC_WITCH			(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：魔法：魔法使い */
void KeyProcSUBWAR_TURN_MAGIC_TARGET		(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：魔法対象者選択 */
void KeyProcSUBWAR_TURN_MAGIC_PRIEST		(PWNDINFO, BYTE, BYTE);		/* 戦場ゲーム：魔法：僧侶 */
static BOOL ShotTurnGage						(PCHARINFO);				/* ゲージが溜まっていれば殴る(ジャスト・早撃ち) */
static BOOL HandleBowLockKey(PCHARINFO, BYTE);
void KeyProcBATTLE_COMMAND					(PWNDINFO, BYTE, BYTE);		/* 戦闘：コマンド */
void KeyProcBATTLE_TARGET					(PWNDINFO, BYTE, BYTE);		/* 戦闘：ターゲット選択 */
void KeyProcSUBSUGOROKU_JOINMODE			(PWNDINFO, BYTE, BYTE);		/* すごろく：参加モード選択 */
void KeyProcSUBSUGOROKU_COMMAND				(PWNDINFO, BYTE, BYTE);		/* すごろく：行動選択 */
void KeyProcSUBSUGOROKU_IDLE				(PWNDINFO, BYTE, BYTE);		/* すごろく：平常状態 */
void KeyProcDEAD_COMMAND					(PWNDINFO, BYTE, BYTE);		/* 死亡中：コマンド */
void KeyProcSTATUSMAGIC					(PWNDINFO, BYTE, BYTE);		/* 強さ：覚えている特技 */
void KeyProcMAKER							(PWNDINFO, BYTE, BYTE);		/* 作り手（レシピ）：作れる物の一覧・確認 */
void KeyProcDUNGEONSEL					(PWNDINFO, BYTE, BYTE);		/* 番外編ダンジョン：入る姿の選択 */
void KeyProcTOWNWARP						(PWNDINFO, BYTE, BYTE);		/* 町転送：行き先の選択 */
void KeyProcQUEST							(PWNDINFO, BYTE, BYTE);		/* ギルドの依頼：一覧・進み具合 */
void KeyProcMARKET							(PWNDINFO, BYTE, BYTE);		/* 取引所（商人ギルドの出張所）の受付 */
void KeyProcRECYCLE							(PWNDINFO, BYTE, BYTE);		/* リサイクルボックス */

LRESULT CALLBACK AccWndProc					(HWND, UINT, WPARAM, LPARAM);	/* アカウント名入力用メッセージ処理 */
LRESULT CALLBACK PasWndProc					(HWND, UINT, WPARAM, LPARAM);	/* パスワード入力用メッセージ処理 */
LRESULT CALLBACK ConWndProc					(HWND, UINT, WPARAM, LPARAM);	/* 接続ボタン用メッセージ処理 */
LRESULT CALLBACK NameWndProc				(HWND, UINT, WPARAM, LPARAM);	/* キャラ名入力用メッセージ処理 */
LRESULT CALLBACK MakeWndProc				(HWND, UINT, WPARAM, LPARAM);	/* 作成ボタン用メッセージ処理 */
LRESULT CALLBACK SpeechWndProc				(HWND, UINT, WPARAM, LPARAM);	/* 発言入力欄用メッセージ処理 */
static BOOL IsSpeechModeEnable				(BYTE);							/* 発言の種類が今選べるか */
static BOOL IsMercMagic						(PMAGICINFO pInfo);			/* 雇った傭兵にも使える特技か(回復・蘇生) */
int  GetMagicKeyNo							(BYTE);						/* 特技ショートカットの登録枠(無ければ -1) */
BOOL IsMagicLearned							(PCHARINFO, BYTE);			/* 今の職業でその特技を覚えているか */
int  GetMagicKeyKind						(PMAGICINFO);				/* 帯の色分けの種類 */
BOOL IsMagicKeyUsable						(PCHARINFO, BYTE);			/* 特技が今使えるか */
BOOL IsMagicKeyMode							(PCHARINFO);				/* 1〜5 キーで特技を使える状態か */
void RegisterMagicKey						(int, BYTE);				/* 特技を枠に登録する・外す */
void UseMagicKey							(PCHARINFO, int);			/* 枠の特技を使う */
BOOL IsMagicBandShown						(PCHARINFO);				/* 帯（スマホのボタン）を出す状態か */
int  GetItemKeyNo							(WORD);						/* 装備品・道具のショートカットの登録枠(無ければ -1) */
void RegisterItemKey						(int, WORD);				/* 装備品・道具を枠に登録する・外す */
void RegisterItemKeyAtCursor				(PWNDINFO, int);			/* 道具の一覧のカーソルの品を枠に登録する */
void UseItemKey								(PCHARINFO, int);			/* 枠の装備品に持ち替える・道具を使う */
BOOL IsItemKeyMode							(PCHARINFO);				/* 戦闘モードでなくても 1〜5 キーで装備品・道具を使える状態か */
BOOL HasItemKey								(void);						/* 装備品・道具の枠が1つでもあるか */
void PruneItemKeys							(PCHARINFO);				/* 手持ちから無くなった装備品・道具を枠から外す */
static BOOL IsBattleModeNow					(void);						/* 戦闘マップで戦闘モード中か */
static int  GetItemEquSlot					(PITEMINFO);				/* 装備品が入る場所(waEqu の番号。装備品でなければ -1) */
static BOOL CanEquipItem					(PCHARINFO, PITEMINFO);		/* 今の性別・職業で装備できるか */
static int  FindItemInHand					(PCHARINFO, WORD);			/* 手持ちからアイテムの種類IDを探す */
BOOL GetMagicKeySlotLabel					(PCHARINFO, int, LPSTR, int, int *, BOOL *);	/* 帯・ボタンの1枠ぶんの文字と色分け */
static BOOL IsMagicListOpen					(void);							/* 特技の一覧（登録できる画面）を開いているか */
#define SPEECHMODE_MAX	(4)															/* 発言の種類の数(g_bySpeechMode) */
LRESULT CALLBACK SpeechEditWndProc			(HWND, UINT, WPARAM, LPARAM);	/* 自己紹介設定欄用メッセージ処理 */
LRESULT CALLBACK ChgPasswordWndProc			(HWND, UINT, WPARAM, LPARAM);	/* パスワード変更用メッセージ処理 */

static void ConfirmTalkTarget (PWNDINFO pWnd);
static void StartTalk (PCHARINFO pChar2);
void CmdProcHanasu		(PWNDINFO);											/* コマンド処理(話す) */
LPSTR MakeNpcSpeechNextExp	(LPCSTR);											/* 神父さんのセリフに次のレベルまでのお告げを足す */
BOOL CmdProcSiraberu	(PWNDINFO);											/* コマンド処理(調べる) */
int GetFrontTalkChar		(void);												/* 話しかけられる目の前のキャラを探す */
int GetSKeyTalkChar		(void);												/* Sキーで話しかける相手を探す */
BOOL IsSKeyCounterTalk	(void);												/* Sキーでカウンター越しに話す相手がいるか */
int GetFrontScoreChar	(void);												/* 目の前の得点板を探す */
BOOL CmdProcSKey		(void);												/* Sキー(調べる・話す・扉) */
void ChatMsgProc		(LPCTSTR);											/* 発言メッセージ処理 */
#ifdef __EMSCRIPTEN__
extern void SboWebSpeechSubmit(LPCSTR pszSjis, int nKeyMod);					/* 発言（ブラウザ版の分割送信） */
/* ブラウザ版：発言した時のキー（0:なし 1:Shift 2:Ctrl）。-1 ならキーの状態を見る。
   チャット欄からの発言や、分けて後から送る発言は入力した時の状態をここに入れて渡す */
int g_nWebSpeechKeyMod = -1;
#endif

extern int GetWindowID(DWORD);										/* ウィンドウ番号を取得 */


/* ========================================================================= */
/* 定数定義																	 */
/* ========================================================================= */
typedef void (*KEYPROC)(PWNDINFO, BYTE, BYTE);

/* ========================================================================= */
/* 構造体定義																 */
/* ========================================================================= */

/* ========================================================================= */
/* グローバル変数定義														 */
/* ========================================================================= */
BYTE g_abyKeyState[256];
BYTE m_byKeyOnX = 0,
	 m_byKeyOnZ = 0,
	 m_byKeyOnS = 0,
	 m_byKeyOnC = 0,
	 m_byKeyOnM = 0,
	 m_byKeyOnReturn = 0,
	 m_byKeyOnUp = 0,
	 m_byKeyOnDown = 0,
	 m_byKeyOnLeft = 0,
	 m_byKeyOnRight = 0,
	 m_byKeyOnTab = 0,
	 m_byKeyOn1 = 0,
	 m_byKeyOn2 = 0,
	 m_byKeyOn3 = 0,
	 m_byKeyOn4 = 0,
	 m_byKeyOn5 = 0,
	 m_byKeyOnEsc = 0,
	 m_byKeyOnCtrl = 0;

/* 関数ジャンプテーブル */
const KEYPROC KeyProcTbl[] = {
	NULL,
	KeyProcMSG,							/* WNDTYPE_MSG							メッセージ表示 */
	NULL,								/* WNDTYPE_MSGVIEW						常に表示メッセージ表示 */
	NULL,								/* WNDTYPE_MSG3SEC						３秒メッセージ表示 */
	NULL,								/* WNDTYPE_LOGIN						ログイン情報 */
	KeyProcLOGINMENU,					/* WNDTYPE_LOGINMENU					ログインメニュー */
	NULL,								/* WNDTYPE_CONNECTLOST					接続途切れた */
	KeyProcCOMMAND,						/* WNDTYPE_COMMAND						コマンド表示 */
	KeyProcCOMMANDETC,					/* WNDTYPE_COMMANDETC					その他コマンド */
	KeyProcCOMMANDITEM,					/* WNDTYPE_COMMANDITEM					道具 */
	KeyProcCOMMANDITEMBATTLE,			/* WNDTYPE_COMMANDITEMBATTLE			道具(戦闘マップ) */
	KeyProcCOMMANDITEMPROC,				/* WNDTYPE_COMMANDITEMPROC				道具処理選択 */
	KeyProcCOMMANDITEMCHAR,				/* WNDTYPE_COMMANDITEMCHAR				道具使う相手選択 */
	KeyProcCOMMANDITEMCHAR,				/* WNDTYPE_COMMANDITEMCHARBATTLE		道具使う相手選択(戦闘マップ) */
	KeyProcCOMMANDOPTION,				/* WNDTYPE_COMMANDOPTION				オプションコマンド */
	KeyProcCOMMANDOPTIONVOLSOUND,		/* WNDTYPE_COMMANDOPTIONVOLSOUND		効果音音量設定 */
	KeyProcCOMMANDOPTIONVOLMUSIC,		/* WNDTYPE_COMMANDOPTIONVOLMUSIC		曲音量設定 */
	NULL,								/* WNDTYPE_SPEECH						発言入力欄 */
	NULL,								/* WNDTYPE_LOGINMENUCHARINFO			ログインメニューのキャラ情報 */
	NULL,								/* WNDTYPE_LOGINMENUCHARMAKE			ログインメニューのキャラ作成 */
	KeyProcMALEFAMALE,					/* WNDTYPE_MALEFAMALE					男女 */
	KeyProcDELETECONFIRM,				/* WNDTYPE_DELETECONFIRM				削除確認 */
	KeyProcNAMECOLOR,					/* WNDTYPE_NAMECOLOR					名前の色設定 */
	KeyProcSHOP,						/* WNDTYPE_SHOP							店 */
	KeyProcSHOPSELL,					/* WNDTYPE_SHOPSELL						店(売るだけ) */
	KeyProcSPEECHEDIT,					/* WNDTYPE_SPEECHEDIT					自己紹介設定 */
	KeyProcCOMMANDETC_CONF,				/* WNDTYPE_COMMANDETC_CONF				管理人呼び出し確認 */
	KeyProcCOMMANDSTATUS,				/* WNDTYPE_COMMANDSTATUS				強さコマンド */
	KeyProcCOMMANDEQU,					/* WNDTYPE_COMMANDEQU					装備 */
	NULL,								/* WNDTYPE_COMMANDEQUSUB				装備(種類別) */
	KeyProcCOMMANDEQUSUB,				/* WNDTYPE_COMMANDEQUSELECT				装備(選択) */
	KeyProcLEAVE,						/* WNDTYPE_LEAVE						預かり所 */
	KeyProcCOMMANDTRADE,				/* WNDTYPE_COMMANDTRADE					取り引きコマンド */
	KeyProcTRADE,						/* WNDTYPE_TRADE						取り引き */
	KeyProcTRADEITEM,					/* WNDTYPE_TRADEITEM					取り引き：アイテム選択 */
	KeyProcTRADEGOLD,					/* WNDTYPE_TRADEGOLD					取り引き：金額設定 */
	NULL,								/* WNDTYPE_GOLD							所持金表示 */
	NULL,								/* WNDTYPE_SUBGAME_BOMBINFO				サブゲーム：爆弾ゲーム情報 */
	KeyProcSUBGAME_BOMBSET,				/* WNDTYPE_SUBGAME_BOMBSET				サブゲーム：爆弾ゲーム設定 */
	KeyProcCHGPASSWORD,					/* WNDTYPE_CHGPASSWORD					パスワードの変更 */
	KeyProcCOMMANDPARTY,				/* WNDTYPE_COMMANDPARTY					仲間ウィンドウ */
	KeyProcTargetChar,			/* WNDTYPE_COMMANDPARTYCHAR				誘う相手選択 */
	KeyProcCONF,						/* WNDTYPE_CONF							確認 */
	KeyProcJOB,							/* WNDTYPE_JOB							冒険者登録所 */
	KeyProcCOMMANDMAGIC,				/* WNDTYPE_COMMANDMAGIC					魔法コマンド */
	KeyProcCOMMANDMAGICBATTLE,			/* WNDTYPE_COMMANDMAGICBATTLE			魔法コマンド(戦闘マップ) */
	KeyProcSUBWAR_SELECTTEAM,			/* WNDTYPE_SUBWAR_SELECTTEAM			戦場ゲーム：チーム選択 */
	KeyProcSUBWAR_WAIT,					/* WNDTYPE_SUBWAR_WAIT					戦場ゲーム：他のプレイヤー待ち */
	KeyProcSUBWAR_SELECTRULE,			/* WNDTYPE_SUBWAR_SELECTRULE			戦場ゲーム：ルール選択 */
	KeyProcSUBWAR_SELECTJOB,			/* WNDTYPE_SUBWAR_SELECTJOB				戦場ゲーム：職業選択 */
	KeyProcSUBWAR_SELECTTURN,			/* WNDTYPE_SUBWAR_SELECTTURN			戦場ゲーム：行動順序 */
	KeyProcSUBWAR_TURN,					/* WNDTYPE_SUBWAR_TURN					戦場ゲーム：行動選択 */
	KeyProcSUBWAR_TURN_MOVE,			/* WNDTYPE_SUBWAR_TURN_MOVE				戦場ゲーム：行動(移動) */
	KeyProcSUBWAR_TURN_ATACK,			/* WNDTYPE_SUBWAR_TURN_ATACK			戦場ゲーム：行動(攻撃) */
	KeyProcSUBWAR_TURN_DIFENCE_FIGHTER,	/* WNDTYPE_SUBWAR_TURN_DIFENCE_FIGHTER	戦場ゲーム：防御：戦士 */
	KeyProcSUBWAR_TURN_DIFENCE_MARTIAL,	/* WNDTYPE_SUBWAR_TURN_DIFENCE_MARTIAL	戦場ゲーム：防御：武道家 */
	KeyProcSUBWAR_TURN_DIFENCE_WITCH,	/* WNDTYPE_SUBWAR_TURN_DIFENCE_WITCH	戦場ゲーム：防御：魔法使い */
	KeyProcSUBWAR_TURN_DIFENCE_PRIEST,	/* WNDTYPE_SUBWAR_TURN_DIFENCE_PRIEST	戦場ゲーム：防御：僧侶 */
	KeyProcSUBWAR_TURN_DIFENCE_WITCH2,	/* WNDTYPE_SUBWAR_TURN_DIFENCE_WITCH2	戦場ゲーム：魔法防御：魔法使い */
	KeyProcSUBWAR_TURN_MAGIC_WITCH,		/* WNDTYPE_SUBWAR_TURN_MAGIC_WITCH		戦場ゲーム：魔法：魔法使い */
	KeyProcSUBWAR_TURN_MAGIC_TARGET,	/* WNDTYPE_SUBWAR_TURN_MAGIC_TARGET		戦場ゲーム：魔法対象者選択 */
	KeyProcSUBWAR_TURN_MAGIC_PRIEST,	/* WNDTYPE_SUBWAR_TURN_MAGIC_PRIEST		戦場ゲーム：魔法：僧侶 */
	NULL,								/* WNDTYPE_ITEMEQU						装備アイテム */
	NULL,								/* WNDTYPE_STATUS_ATTR					ステータス表示(属性) */
	KeyProcBATTLE_COMMAND,				/* WNDTYPE_BATTLE_COMMAND				戦闘：コマンド */
	KeyProcBATTLE_TARGET,				/* WNDTYPE_BATTLE_TARGET				戦闘：ターゲット選択 */
	KeyProcSUBSUGOROKU_JOINMODE,		/* WNDTYPE_SUBSUGOROKU_JOINMODE			すごろく：参加モード選択 */
	KeyProcSUBSUGOROKU_COMMAND,			/* WNDTYPE_SUBSUGOROKU_COMMAND			すごろく：行動選択 */
	KeyProcSUBSUGOROKU_IDLE,			/* WNDTYPE_SUBSUGOROKU_IDLE				すごろく：平常状態 */
	NULL,								/* WNDTYPE_ITEMINFO						アイテム情報 */
	KeyProcDEAD_COMMAND,				/* WNDTYPE_DEAD_COMMAND					死亡中：コマンド */
	KeyProcSTATUSMAGIC,					/* WNDTYPE_STATUSMAGIC					強さ：覚えている特技 */
	KeyProcMAKER,						/* WNDTYPE_MAKER						作り手（レシピ）：作れる物の一覧・確認 */
	KeyProcTOWNWARP,					/* WNDTYPE_TOWNWARP					町転送：行き先の選択 */
	KeyProcQUEST,						/* WNDTYPE_QUEST					ギルドの依頼：一覧・進み具合 */
	KeyProcSORTMENU,					/* WNDTYPE_SORTMENU					並べ替え：入れ替え・種類順・50音順 */
	KeyProcMARKET,						/* WNDTYPE_MARKET					取引所（商人ギルドの出張所）の受付 */
	KeyProcIMPORTANT,					/* WNDTYPE_IMPORTANT				大事な物の一覧（見るだけ） */
	KeyProcRECYCLE,						/* WNDTYPE_RECYCLE					リサイクルボックス（おすそわけの共有の箱） */
	KeyProcDUNGEONSEL,					/* WNDTYPE_DUNGEONSEL				番外編ダンジョン：入る姿の選択 */
	KeyProcTargetChar,					/* WNDTYPE_COMMANDTALK				話す相手選択 */
};


/* ========================================================================= */
/* 関数名：KeyProc															 */
/* 内容：キー入力処理														 */
/* 日付：2003/05/01															 */
/* ========================================================================= */
/* ========================================================================= */
/* 関数名：	GuardStart / GuardEnd / CanGuard								 */
/* 内容：	構え(防御)：戦闘モードで Z を GUARD_HOLDTIME 押し続けると構える	 */
/*			構えている間は受けるダメージが半分・会心を受けない。ゲージは止まる	 */
/* ========================================================================= */
static DWORD m_dwTimeZDown = 0;		/* Z を押し始めた時間 */
static BOOL m_bGuardThisHold = FALSE;	/* 今の Z の押し続けで一度でも構えたか(構えたまま殴って解けた時も離した時に「攻撃をやめる」をしない) */

static BOOL CanGuard(void)
{
	PCHARINFO pChar;

	if ((g_nMyCharID < 0) || g_dwActiveMsgID || g_bSpeech || (g_bBattleMode == FALSE)) {
		return FALSE;
	}
	if ((g_pMapInfo == NULL) || ((g_pMapInfo->byFlg & MAPFLG_BATTLE) == 0)) {
		return FALSE;
	}
	pChar = g_aCharInfo[g_nMyCharID];
	if ((pChar->byCharState == CHARSTATE_DEAD) || (pChar->wHP == 0) || pChar->dwTimeTurnMagicLV) {
		return FALSE;
	}
	if (pChar->abySubStatus[0] != 0) {
		return FALSE;
	}
	return TRUE;
}

static void GuardStart(void)
{
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	g_bGuard = TRUE;
	m_bGuardThisHold = TRUE;
	g_dwGuardGageElapse = 0;
	if (pChar->dwTimeTurnLV) {
		g_dwGuardGageElapse = timeGetTime () - pChar->dwTimeTurnLV;
	}
	SendCmdREQ_GUARD (TRUE);
	g_bDraw = TRUE;
}

void GuardEnd(void)
{
	if (!g_bGuard) {
		return;
	}
	g_bGuard = FALSE;
	SendCmdREQ_GUARD (FALSE);
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 同じキー処理の中で起きたキーの押した・離したを、起きた順に全部処理する		 */
/* 今までは最後に判定したキーのイベントだけが残るため、X を離した直後に		 */
/* Z を押すなど、2つのキーが同じキー処理に重なると X の攻撃が消えていた。	 */
/* (方向キーの押しっぱなしは今までどおり毎回1つだけ)							 */
/* ========================================================================= */
#define KEYEV_MAX	32
static BYTE m_abyKeyEvEvent[KEYEV_MAX];		/* 起きたキーイベント */
static BYTE m_abyKeyEvCode[KEYEV_MAX];		/* 起きたキー */
static int  m_nKeyEvCount = 0;				/* 起きたキーイベントの数 */

static void KeyEvPush(BYTE byEvent, BYTE byCode)
{
	if (m_nKeyEvCount < KEYEV_MAX) {
		m_abyKeyEvEvent[m_nKeyEvCount] = byEvent;
		m_abyKeyEvCode[m_nKeyEvCount] = byCode;
		m_nKeyEvCount ++;
	}
}

/* キーイベントを、開いているウィンドウか歩き中の処理へ渡す */
/* ========================================================================= */
/* 関数名：PuzzleKeyProc													 */
/* 内容：落ち物パズルの席に座っている間のキー入力（歩かず、すべてゲーム側へ送る）	 */
/*		 左右＝移動、下＝落下(ソフトドロップ)、X＝右回し、Z＝左回し、ESC＝席を立つ（S では立たない）	 */
/*		 方向キーは押し続けている間 KEY_DOWN が何度も来るので、最初の一回は	 */
/*		 すぐ、それからは間隔をあけて送る。特技ショートカットなど他のキーは捨てる	 */
/* ========================================================================= */
#define PUZZLE_REPEAT_DELAY_SIDE	(170)		/* 左右を押し続けて繰り返し始めるまで(ms) */
#define PUZZLE_REPEAT_MS_SIDE		(70)		/* 左右の繰り返し間隔(ms) */
#define PUZZLE_REPEAT_MS_DOWN		(55)		/* 下の繰り返し間隔(ms) */
static void PuzzleKeyProc(BYTE byEvent, BYTE byCode)
{
	static DWORD s_dwHoldStart[256];		/* 押し始めた時刻（0=押していない） */
	static DWORD s_dwSent[256];				/* 最後に送った時刻 */
	DWORD dwNow = timeGetTime ();
	BYTE byKey = 0;

	if (byEvent == KEY_UP) {
		s_dwHoldStart[byCode] = 0;
		return;
	}
	if (byEvent != KEY_DOWN) {
		return;
	}
	switch (byCode) {
	case VK_LEFT:		byKey = PUZZLEKEY_LEFT;		break;
	case VK_RIGHT:		byKey = PUZZLEKEY_RIGHT;	break;
	case VK_DOWN:		byKey = PUZZLEKEY_DOWN;		break;
	case 'A':			byKey = PUZZLEKEY_ROTATE;	break;		/* X キー（右回し。スマホの決定） */
	case 'B':			byKey = PUZZLEKEY_ROTATE_L;	break;		/* Z キー（左回し。スマホのキャンセル） */
	case VK_ESCAPE:		byKey = PUZZLEKEY_LEAVE;	break;		/* ESC キー（S では立たない。ゲームオーバーで自動で立つ） */
	}
	if (byKey == 0) {
		return;
	}
	if ((byKey == PUZZLEKEY_LEFT) || (byKey == PUZZLEKEY_RIGHT) || (byKey == PUZZLEKEY_DOWN)) {
		DWORD dwInterval = (byKey == PUZZLEKEY_DOWN) ? PUZZLE_REPEAT_MS_DOWN : PUZZLE_REPEAT_MS_SIDE;

		if (s_dwHoldStart[byCode] == 0) {
			s_dwHoldStart[byCode] = (dwNow == 0) ? 1 : dwNow;
		} else {
			if ((byKey != PUZZLEKEY_DOWN) && (dwNow - s_dwHoldStart[byCode] < PUZZLE_REPEAT_DELAY_SIDE)) {
				return;
			}
			if (dwNow - s_dwSent[byCode] < dwInterval) {
				return;
			}
		}
		s_dwSent[byCode] = dwNow;
	}
	/* 先読み：サーバーの返事を待たずに、自分の落ち物を先に動かして描く（動けなければ何もしない） */
	{
		DWORD dwSerial = SendCmdPUZZLEKEY (byKey);
		if (byKey != PUZZLEKEY_LEAVE) {
			PuzzlePredictKey (byKey, dwSerial);
		}
	}
}

/* ========================================================================= */
/* 関数名：JanKeyProc														 */
/* 内容：SBOじゃんの席に座っている間のキー入力（歩かず、他のキー・ショートカットも使えない）	 */
/*		 左右＝手牌のカーソル（操作の行にいる時は操作を選ぶ）、上＝手牌の行と操作の行を行き来、	 */
/*		 下＝手牌の行へ、X＝決定（牌を捨てる・選んだ操作）、ESC＝席を立つ（落ち物と同じ。Z では立たない）	 */
/*		 左右は押し続けると繰り返す。ほかのキーは押し続けても 1 回だけ				 */
/* ========================================================================= */
#define JAN_REPEAT_DELAY	(300)		/* 左右を押し続けて繰り返し始めるまで(ms) */
#define JAN_REPEAT_MS		(120)		/* 左右の繰り返し間隔(ms) */
static void JanKeyProc(BYTE byEvent, BYTE byCode)
{
	static DWORD s_dwHoldStart[256];		/* 押し始めた時刻（0=押していない） */
	static DWORD s_dwSent[256];				/* 最後に動かした時刻 */
	DWORD dwNow = timeGetTime ();
	int nKey = 0;

	if (byEvent == KEY_UP) {
		s_dwHoldStart[byCode] = 0;
		return;
	}
	if (byEvent != KEY_DOWN) {
		return;
	}
	switch (byCode) {
	case VK_LEFT:		nKey = JANKEY_LEFT;		break;
	case VK_RIGHT:		nKey = JANKEY_RIGHT;	break;
	case VK_UP:			nKey = JANKEY_UP;		break;
	case VK_DOWN:		nKey = JANKEY_DOWN;		break;
	case 'A':			nKey = JANKEY_DECIDE;	break;		/* X キー（スマホの決定） */
	case VK_ESCAPE:		nKey = JANKEY_LEAVE;	break;		/* ESC キー（スマホのキャンセルも ESC を送る） */
	case 'Y':			JanHelpToggle ();	return;			/* S キー（役の一覧。スマホの「遊び方」も同じ） */
	}
	if (nKey == 0) {
		return;
	}
	if (s_dwHoldStart[byCode] == 0) {
		s_dwHoldStart[byCode] = (dwNow == 0) ? 1 : dwNow;
	} else {
		/* 押し続けている間：左右だけ間隔をあけて繰り返す */
		if ((nKey != JANKEY_LEFT) && (nKey != JANKEY_RIGHT)) {
			return;
		}
		if ((dwNow - s_dwHoldStart[byCode] < JAN_REPEAT_DELAY) || (dwNow - s_dwSent[byCode] < JAN_REPEAT_MS)) {
			return;
		}
	}
	s_dwSent[byCode] = dwNow;
	JanKeyInput (nKey);
}

/* ========================================================================= */
/* 関数名：MazeKeyProc														 */
/* 内容：迷路対戦の席に座っている間のキー入力（歩かず、すべてゲーム側へ送る）		 */
/*		 MOVE モード：矢印＝コマを 1 マス動かす、X＝壁モードへ、ESC＝席を立つ			 */
/*		 WALL モード：矢印＝カーソル（6×6 の交点）、Z＝向き（横/縦）、X＝その位置に壁を置く	 */
/*					 （置けない位置・壁が残っていない時は送らず音も鳴らさない。置いたら MOVE に戻る）、	 */
/*					 ESC＝MOVE に戻る											 */
/*		 スマホの仮想パッドには ESC が無いので、S（調べる。コード 'Y'）も ESC と同じに扱う	 */
/*		 矢印は押し続けている間 KEY_DOWN が何度も来るので、最初の一回はすぐ、それからは間隔をあけて処理する */
/* ========================================================================= */
#define MAZE_REPEAT_DELAY		(220)		/* 矢印を押し続けて繰り返し始めるまで(ms) */
#define MAZE_REPEAT_MS			(110)		/* 矢印の繰り返し間隔(ms) */
static void MazeKeyProc(BYTE byEvent, BYTE byCode)
{
	static DWORD s_dwHoldStart[256];		/* 押し始めた時刻（0=押していない） */
	static DWORD s_dwSent[256];				/* 最後に処理した時刻 */
	DWORD dwNow = timeGetTime ();
	CMDPARA_MAZESTATE St;
	int nMode, nCurX, nCurY, nCurO, nDir = -1, nSeat;
	BOOL bEsc = FALSE;

	if (byEvent == KEY_UP) {
		s_dwHoldStart[byCode] = 0;
		return;
	}
	if (byEvent != KEY_DOWN) {
		return;
	}
	if (!GetMazeSeatState (&St)) {
		return;
	}
	switch (byCode) {
	case VK_UP:			nDir = MAZE_UP;		break;
	case VK_DOWN:		nDir = MAZE_DOWN;	break;
	case VK_LEFT:		nDir = MAZE_LEFT;	break;
	case VK_RIGHT:		nDir = MAZE_RIGHT;	break;
	case VK_ESCAPE:		bEsc = TRUE;		break;
	case 'Y':			bEsc = TRUE;		break;		/* S キー（スマホの「やめる」） */
	case 'A':			break;							/* X キー（スマホの決定） */
	case 'B':			break;							/* Z キー（スマホのキャンセル） */
	default:			return;
	}
	if (nDir >= 0) {
		if (s_dwHoldStart[byCode] == 0) {
			s_dwHoldStart[byCode] = (dwNow == 0) ? 1 : dwNow;
		} else {
			if ((dwNow - s_dwHoldStart[byCode] < MAZE_REPEAT_DELAY) || (dwNow - s_dwSent[byCode] < MAZE_REPEAT_MS)) {
				return;
			}
		}
		s_dwSent[byCode] = dwNow;
	}
	/* 勝ちを見せている間・開始前のカウントダウン中・2 人対戦で相手の番の間は操作を受けない（ESC で席を立つのだけ通す。
	   壁モードの途中で相手の番になった時は、カーソルを消して MOVE に戻す） */
	nSeat = max (0, GetMazeMySeat (&St));
	if (!bEsc && ((St.byState & (MAZESTATE_WIN | MAZESTATE_COUNT)) || ((St.byState & MAZESTATE_VS) && ((int)St.byTurn != nSeat)))) {
		return;
	}
	GetMazeCursor (&nMode, &nCurX, &nCurY, &nCurO);
	if (nMode == MAZEMODE_WALL) {
		if (nDir >= 0) {
			nCurX = max (0, min (MAZE_SIZE - 2, nCurX + g_anMazeDx[nDir]));
			nCurY = max (0, min (MAZE_SIZE - 2, nCurY + g_anMazeDy[nDir]));
			SetMazeCursor (nMode, nCurX, nCurY, nCurO);
		} else if (byCode == 'B') {
			SetMazeCursor (nMode, nCurX, nCurY, (nCurO == MAZE_H) ? MAZE_V : MAZE_H);		/* 向き（横/縦）切り替え */
		} else if (byCode == 'A') {
			/* 置けない位置・壁が残っていない時は、送らず効果音もなし */
			if ((St.byWallLeft[nSeat] > 0) && MazeCanPlaceWall (&St, nCurX, nCurY, nCurO)) {
				SendCmdMAZEKEY (MAZEACT_WALL, 0, (BYTE)nCurX, (BYTE)nCurY, (BYTE)nCurO);
				SetMazeCursor (MAZEMODE_MOVE, nCurX, nCurY, nCurO);
			}
		} else if (bEsc) {
			SetMazeCursor (MAZEMODE_MOVE, nCurX, nCurY, nCurO);
		}
		return;
	}
	/* MOVE モード */
	if (nDir >= 0) {
		SendCmdMAZEKEY (MAZEACT_MOVE, (BYTE)nDir, 0, 0, 0);
	} else if (byCode == 'A') {
		SetMazeCursor (MAZEMODE_WALL, nCurX, nCurY, nCurO);
	} else if (bEsc) {
		SendCmdMAZEKEY (MAZEACT_LEAVE, 0, 0, 0, 0);
	}
}

static void KeyProcDispatch(BYTE byEvent, BYTE byCode)
{
	/* 寸劇（その人の画面の中だけの演出）の再生中は、キーを全部ここで受ける（歩かない・コマンドも開かない。Esc・決定で飛ばせる） */
	if (SceneKeyProc (byEvent, byCode)) {
		return;
	}
	/* SBOじゃんの役の一覧（遊び方）を開いている間は、キーをここで受ける（歩かない・打牌しない。ESC・S・決定で閉じる。
	   手番のゲージは進むので、閉じたあとすぐ打てる）。観戦中（座っていない）も、近くの卓があれば S で開ける（CmdProcSKey） */
	static BOOL s_bSkipUpY = FALSE;		/* S キーで閉じた時、離した時の「調べる」で開き直さない */
	if (IsJanHelpOpen ()) {
		if ((byEvent == KEY_DOWN) && ((byCode == VK_ESCAPE) || (byCode == 'Y') || (byCode == 'A') || (byCode == 'B'))) {
			s_bSkipUpY = (byCode == 'Y');
			JanHelpToggle ();
		}
		return;
	}
	if ((byEvent == KEY_UP) && (byCode == 'Y') && s_bSkipUpY) {
		s_bSkipUpY = FALSE;
		return;
	}
	if ((byEvent == KEY_DOWN) && (byCode == 'Y')) {
		s_bSkipUpY = FALSE;
	}
	/* SBOじゃんの席に座っている間も、キーを全部ゲーム側へ送る */
	if (IsJanSeated ()) {
		JanKeyProc (byEvent, byCode);
		return;
	}
	/* 迷路対戦の席に座っている間も、キーを全部ゲーム側へ送る（歩かない・ショートカットも使えない） */
	if (IsMazeSeated ()) {
		MazeKeyProc (byEvent, byCode);
		return;
	}
	/* 落ち物パズルの席に座っている間は、キーを全部ゲーム側へ送る（歩かない・ショートカットも使えない） */
	if (IsPuzzleSeated ()) {
		if (!IsPinballSeated ()) {
			PuzzleKeyProc (byEvent, byCode);		/* ピンボールの席は KeyProc の先頭で PinballKeyPoll が見る */
		}
		return;
	}
	if (byEvent == KEY_UP && byCode == 'M' && g_byGameState == GAMESTATE_MOVE &&
		!g_bSpeech && g_nMyCharID >= 0 && g_nMyCharID < g_aCharInfo.GetSize () &&
		g_aCharInfo[g_nMyCharID]->byGhost == CHARGHOST_DEFSPECTATOR) {
		AutoMapToggleDefenseKey ();
		return;
	}
	if (!g_dwActiveMsgID) {
		if (g_nMyCharID >= 0) {
			if ((g_FadeInOutInfo.byFadeIn == 0) && (g_FadeInOutInfo.byFadeOut == 0)) {
				KeyProcMove (byEvent, byCode);
			}
		}

	} else {
		int nNo = GetWindowID (g_dwActiveMsgID);
		if (nNo < 0) {
			return;
		}
		PWNDINFO pWnd = (PWNDINFO)g_WndInfo[nNo];
		if (KeyProcTbl[pWnd->nType]) {
			KeyProcTbl[pWnd->nType] (pWnd, byEvent, byCode);
		}
	}
}

void KeyProc(void)
{
	BYTE byEvent = 0, byCode, byKeyOnZBack;
	int i;

	m_nKeyEvCount = 0;

	if (!g_bWindowActive) {
		/* 画面から離れたら構えもやめる(キーを離したのが分からないため) */
		GuardEnd ();
		m_dwTimeZDown = 0;
		return;
	}

	GetKeyboardState (g_abyKeyState);

	/* ピンボールの席に座っている間は、キーの状態を見て押した時・離した時だけサーバーへ送る
	   （方向キーのイベントは 1 回に 1 つしか残らず、離したイベントを取りこぼしてフリッパーが上がりっぱなしになるため、状態で見る） */
	if (IsPinballSeated ()) {
		PinballKeyPoll (g_abyKeyState);
		return;
	}

	/* ↑キー押した */
	if (g_abyKeyState[VK_UP] & 0x80) {
		m_byKeyOnUp = 1;
		byEvent = KEY_DOWN;
		byCode = VK_UP;

	/* ↑キー離した */
	} else if (((g_abyKeyState[VK_UP] & 0x80) == 0) && (m_byKeyOnUp == 1)) {
		m_byKeyOnUp = 0;
		byEvent = KEY_UP;
		byCode = VK_UP;
	}

	/* ↓キー押した */
	if (g_abyKeyState[VK_DOWN] & 0x80) {
		m_byKeyOnDown = 1;
		byEvent = KEY_DOWN;
		byCode = VK_DOWN;

	/* ↓キー離した */
	} else if (((g_abyKeyState[VK_DOWN] & 0x80) == 0) && (m_byKeyOnDown == 1)) {
		m_byKeyOnDown = 0;
		byEvent = KEY_UP;
		byCode = VK_DOWN;
	}

	/* ←キー押した */
	if (g_abyKeyState[VK_LEFT] & 0x80) {
		m_byKeyOnLeft = 1;
		byEvent = KEY_DOWN;
		byCode = VK_LEFT;

	/* ←キー離した */
	} else if (((g_abyKeyState[VK_LEFT] & 0x80) == 0) && (m_byKeyOnLeft == 1)) {
		m_byKeyOnLeft = 0;
		byEvent = KEY_UP;
		byCode = VK_LEFT;
	}

	/* →キー押した */
	if (g_abyKeyState[VK_RIGHT] & 0x80) {
		m_byKeyOnRight = 1;
		byEvent = KEY_DOWN;
		byCode = VK_RIGHT;

	/* →キー離した */
	} else if (((g_abyKeyState[VK_RIGHT] & 0x80) == 0) && (m_byKeyOnRight == 1)) {
		m_byKeyOnRight = 0;
		byEvent = KEY_UP;
		byCode = VK_RIGHT;
	}

	/* Xキー押した */
	if ((g_abyKeyState['X'] & 0x80) && (m_byKeyOnX == 0)) {
		m_byKeyOnX = 1;
		byEvent = KEY_DOWN;
		byCode = 'A';
		KeyEvPush (byEvent, byCode);

	/* Xキー離した */
	} else if (((g_abyKeyState['X'] & 0x80) == 0) && (m_byKeyOnX == 1)) {
		m_byKeyOnX = 0;
		byEvent = KEY_UP;
		byCode = 'A';
		KeyEvPush (byEvent, byCode);
	}

	byKeyOnZBack = m_byKeyOnZ;
	/* Zキー押した */
	if ((g_abyKeyState['Z'] & 0x80) && (m_byKeyOnZ == 0)) {
		m_byKeyOnZ = 1;
		byEvent = KEY_DOWN;
		byCode = 'B';
		KeyEvPush (byEvent, byCode);

	/* Zキー離した */
	} else if (((g_abyKeyState['Z'] & 0x80) == 0) && (m_byKeyOnZ == 1)) {
		m_byKeyOnZ = 0;
		byEvent = KEY_UP;
		byCode = 'B';
		KeyEvPush (byEvent, byCode);
	}

	/* Sキー押した */
	if ((g_abyKeyState['S'] & 0x80) && (m_byKeyOnS == 0)) {
		m_byKeyOnS = 1;
		byEvent = KEY_DOWN;
		byCode = 'Y';
		KeyEvPush (byEvent, byCode);

	/* Sキー離した */
	} else if (((g_abyKeyState['S'] & 0x80) == 0) && (m_byKeyOnS == 1)) {
		m_byKeyOnS = 0;
		byEvent = KEY_UP;
		byCode = 'Y';
		KeyEvPush (byEvent, byCode);
	}

	/* Cキー押した */
	if ((g_abyKeyState['C'] & 0x80) && (m_byKeyOnC == 0)) {
		m_byKeyOnC = 1;
		byEvent = KEY_DOWN;
		byCode = 'C';
		KeyEvPush (byEvent, byCode);

	/* Cキー離した */
	} else if (((g_abyKeyState['C'] & 0x80) == 0) && (m_byKeyOnC == 1)) {
		m_byKeyOnC = 0;
		byEvent = KEY_UP;
		byCode = 'C';
		KeyEvPush (byEvent, byCode);
	}

	/* Mキー（探索マップの出し入れ） */
	if ((g_abyKeyState['M'] & 0x80) && (m_byKeyOnM == 0)) {
		m_byKeyOnM = 1;
		byEvent = KEY_DOWN;
		byCode = 'M';
		KeyEvPush (byEvent, byCode);
	} else if (((g_abyKeyState['M'] & 0x80) == 0) && (m_byKeyOnM == 1)) {
		m_byKeyOnM = 0;
		byEvent = KEY_UP;
		byCode = 'M';
		KeyEvPush (byEvent, byCode);
	}

	/* 1キー押した */
	if ((g_abyKeyState['1'] & 0x80) && (m_byKeyOn1 == 0)) {
		m_byKeyOn1 = 1;
		byEvent = KEY_DOWN;
		byCode = '1';
		KeyEvPush (byEvent, byCode);

	/* 1キー離した */
	} else if (((g_abyKeyState['1'] & 0x80) == 0) && (m_byKeyOn1 == 1)) {
		m_byKeyOn1 = 0;
		byEvent = KEY_UP;
		byCode = '1';
		KeyEvPush (byEvent, byCode);
	}

	/* 2キー押した */
	if ((g_abyKeyState['2'] & 0x80) && (m_byKeyOn2 == 0)) {
		m_byKeyOn2 = 1;
		byEvent = KEY_DOWN;
		byCode = '2';
		KeyEvPush (byEvent, byCode);

	/* 2キー離した */
	} else if (((g_abyKeyState['2'] & 0x80) == 0) && (m_byKeyOn2 == 1)) {
		m_byKeyOn2 = 0;
		byEvent = KEY_UP;
		byCode = '2';
		KeyEvPush (byEvent, byCode);
	}

	/* 3キー押した */
	if ((g_abyKeyState['3'] & 0x80) && (m_byKeyOn3 == 0)) {
		m_byKeyOn3 = 1;
		byEvent = KEY_DOWN;
		byCode = '3';
		KeyEvPush (byEvent, byCode);

	/* 3キー離した */
	} else if (((g_abyKeyState['3'] & 0x80) == 0) && (m_byKeyOn3 == 1)) {
		m_byKeyOn3 = 0;
		byEvent = KEY_UP;
		byCode = '3';
		KeyEvPush (byEvent, byCode);
	}

	/* 4キー押した */
	if ((g_abyKeyState['4'] & 0x80) && (m_byKeyOn4 == 0)) {
		m_byKeyOn4 = 1;
		byEvent = KEY_DOWN;
		byCode = '4';
		KeyEvPush (byEvent, byCode);

	/* 4キー離した */
	} else if (((g_abyKeyState['4'] & 0x80) == 0) && (m_byKeyOn4 == 1)) {
		m_byKeyOn4 = 0;
		byEvent = KEY_UP;
		byCode = '4';
		KeyEvPush (byEvent, byCode);
	}

	/* 5キー押した */
	if ((g_abyKeyState['5'] & 0x80) && (m_byKeyOn5 == 0)) {
		m_byKeyOn5 = 1;
		byEvent = KEY_DOWN;
		byCode = '5';
		KeyEvPush (byEvent, byCode);

	/* 5キー離した */
	} else if (((g_abyKeyState['5'] & 0x80) == 0) && (m_byKeyOn5 == 1)) {
		m_byKeyOn5 = 0;
		byEvent = KEY_UP;
		byCode = '5';
		KeyEvPush (byEvent, byCode);
	}

	/* Enterキー押した */
	if ((g_abyKeyState[VK_RETURN] & 0x80) && (m_byKeyOnReturn == 0)) {
		m_byKeyOnReturn = 1;
		byEvent = KEY_DOWN;
		byCode = VK_RETURN;
		KeyEvPush (byEvent, byCode);

	/* Enterキー離した */
	} else if (((g_abyKeyState[VK_RETURN] & 0x80) == 0) && (m_byKeyOnReturn == 1)) {
		m_byKeyOnReturn = 0;
		byEvent = KEY_UP;
		byCode = VK_RETURN;
		KeyEvPush (byEvent, byCode);
	}

	/* ESCキー押した */
	if ((g_abyKeyState[VK_ESCAPE] & 0x80) && (m_byKeyOnEsc == 0)) {
		m_byKeyOnEsc = 1;
		byEvent = KEY_DOWN;
		byCode = VK_ESCAPE;
		KeyEvPush (byEvent, byCode);

	/* ESCキー離した */
	} else if (((g_abyKeyState[VK_ESCAPE] & 0x80) == 0) && (m_byKeyOnEsc == 1)) {
		m_byKeyOnEsc = 0;
		byEvent = KEY_UP;
		byCode = VK_ESCAPE;
		KeyEvPush (byEvent, byCode);
	}

	/* Tabキー押した */
	if ((g_abyKeyState[VK_TAB] & 0x80) && (m_byKeyOnTab == 0)) {
		m_byKeyOnTab = 1;
		byEvent = KEY_DOWN;
		byCode = VK_TAB;
		KeyEvPush (byEvent, byCode);

	/* Tabキー離した */
	} else if (((g_abyKeyState[VK_TAB] & 0x80) == 0) && (m_byKeyOnTab == 1)) {
		m_byKeyOnTab = 0;
		byEvent = KEY_UP;
		byCode = VK_TAB;
		KeyEvPush (byEvent, byCode);
	}

	/* Ctrlキー押した */
	if ((g_abyKeyState[VK_CONTROL] & 0x80) && (m_byKeyOnCtrl == 0)) {
		m_byKeyOnCtrl = 1;
		byEvent = KEY_DOWN;
		byCode = VK_CONTROL;
		KeyEvPush (byEvent, byCode);

	/* Ctrlキー離した */
	} else if (((g_abyKeyState[VK_CONTROL] & 0x80) == 0) && (m_byKeyOnCtrl == 1)) {
		m_byKeyOnCtrl = 0;
		byEvent = KEY_UP;
		byCode = VK_CONTROL;
		KeyEvPush (byEvent, byCode);
	}

	/* 構え：Z を押し続けたら構え、離したらやめる */
	if (m_byKeyOnZ && !byKeyOnZBack) {
		m_dwTimeZDown = timeGetTime ();
	}
	if (m_byKeyOnZ) {
		if (g_bGuard) {
			if (!CanGuard ()) {
				GuardEnd ();
			}
		} else if (m_dwTimeZDown && (timeGetTime () - m_dwTimeZDown >= GUARD_HOLDTIME) && CanGuard ()) {
			GuardStart ();
		}
	} else if (byKeyOnZBack) {
		m_dwTimeZDown = 0;
		if (g_bGuard || m_bGuardThisHold) {
			m_bGuardThisHold = FALSE;
			GuardEnd ();
			/* 構えをやめた時は、Z を離した時の「攻撃をやめる」はしない */
			if ((byEvent == KEY_UP) && (byCode == 'B')) {
				byEvent = 0;
			}
			for (i = 0; i < m_nKeyEvCount; i ++) {
				if ((m_abyKeyEvEvent[i] == KEY_UP) && (m_abyKeyEvCode[i] == 'B')) {
					m_abyKeyEvEvent[i] = 0;
				}
			}
		}
	}

	/* 方向キー以外のキーが押された・離された？(起きた順に全部処理する) */
	if (m_nKeyEvCount > 0) {
		for (i = 0; i < m_nKeyEvCount; i ++) {
			if (m_abyKeyEvEvent[i]) {
				KeyProcDispatch (m_abyKeyEvEvent[i], m_abyKeyEvCode[i]);
			}
		}
		return;
	}

	/* キーイベント無し？ */
	if (!byEvent) {
		return;
	}
	KeyProcDispatch (byEvent, byCode);
}

/* ========================================================================= */
/* 関数名：KeyProcMoveNext													 */
/* 内容：歩き終わった時の続けて歩く処理										 */
/*		 キー処理は 66ms ごとにしか回らないため、1マス歩き終わってから		 */
/*		 次の一歩が出るまで最大 66ms 待たされ、マスの区切りごとに一瞬止まって	 */
/*		 見えていた。歩き終わったその場で方向キーを見て、すぐ次の一歩を出す。	 */
/* ========================================================================= */
void KeyProcMoveNext(void)
{
	BYTE byCode = 0;

	/* KeyProc と同じ条件の時だけ処理する */
	if (!g_bWindowActive) {
		return;
	}
	if (SceneIsPlaying ()) {
		return;		/* 寸劇の再生中は続けて歩かない */
	}
	if (g_FadeInOutInfo.dwLastTime != 0) {
		return;
	}
	if (g_dwActiveMsgID) {
		return;
	}
	if (g_nMyCharID < 0) {
		return;
	}
	if ((g_FadeInOutInfo.byFadeIn != 0) || (g_FadeInOutInfo.byFadeOut != 0)) {
		return;
	}
	if (IsPuzzleSeated () || IsJanSeated () || IsMazeSeated ()) {
		return;
	}

	GetKeyboardState (g_abyKeyState);

	/* 複数押されている時は KeyProc と同じく後に判定するキーを優先する */
	if (g_abyKeyState[VK_RIGHT] & 0x80) {
		byCode = VK_RIGHT;
	} else if (g_abyKeyState[VK_LEFT] & 0x80) {
		byCode = VK_LEFT;
	} else if (g_abyKeyState[VK_DOWN] & 0x80) {
		byCode = VK_DOWN;
	} else if (g_abyKeyState[VK_UP] & 0x80) {
		byCode = VK_UP;
	}
	if (byCode == 0) {
		return;
	}

	/* 歩きながら別の方向キーに変えた（曲がる）時は、向きを変えてそのまま次の一歩を出す。
	   以前は向きを変えるだけで止まり、次のキー処理（最大 66ms 後）でやっと歩き出したので、
	   曲がり角で一瞬ひっかかって見えていた。向きは移動の通知(CHARPOS)でサーバーにも届く。
	   止まっている時に向きだけ変えられるのは今までどおり（ここは歩き終わった時だけ来る）。
	   酔っている・戦場ゲームやすごろくの最中など、方向キーの扱いが変わる時は今までどおり */
	if (g_aCharInfo.GetSize () > g_nMyCharID) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		BYTE byDirection = 0xFF;
		switch (byCode) {
		case VK_UP:		byDirection = 0;	break;
		case VK_DOWN:	byDirection = 1;	break;
		case VK_LEFT:	byDirection = 2;	break;
		case VK_RIGHT:	byDirection = 3;	break;
		}
		if ((byDirection != 0xFF) && (pChar->byDirection != byDirection) &&
			(pChar->byDrunkLV < CHARSTATEDRUNK_COMA) &&
			(pChar->abySubStatus[0] != SUBGAMEID_WAR) &&
			(pChar->abySubStatus[0] != SUBGAMEID_SUGOROKU) &&
			!g_bSpeech && (g_dwMsgIDCommand == 0)) {
			BYTE byDirectionBack = pChar->byDirection;
			pChar->byDirection = byDirection;
			g_bSendCharPosDone = FALSE;
			SendCmdCHARPOS (byDirection, FALSE);
			if (g_bSendCharPosDone) {
				g_bDraw = TRUE;
				return;
			}
			/* 壁などで進めなかった時は元に戻し、今までどおり向きだけ変える */
			pChar->byDirection = byDirectionBack;
		}
	}

	KeyProcMove (KEY_DOWN, byCode);
}

/* X（スマホの決定/攻撃ボタンも同じ）でコマンドを開く時だけ抑止する。 */
static PWNDINFO OpenXCommandMenu(PCHARINFO pChar, BOOL bBattle)
{
	if (pChar->dwTailTblID != (DWORD)-1) {
		AddSysMsg ("ついていく中はコマンドを開けません。", RGB (255, 255, 255));
		return NULL;
	}
	return bBattle ? MakeWindowBATTLE_COMMAND () : MakeWindowCOMMAND ();
}

/* ========================================================================= */
/* 関数名：KeyProcMove														 */
/* 内容：キー入力処理(歩き中)												 */
/* 日付：2003/05/03															 */
/* ========================================================================= */
void KeyProcMove(BYTE byEvent, BYTE byCode)
{
	static BYTE m_byKeyOnReturn = 0;
	static DWORD m_dwTimeLastTarget = 0;
	BOOL bCommand;
	PCHARINFO pChar;

	if (g_byGameState < GAMESTATE_MOVE) {
		return;
	}

	if ((g_byGameState >= GAMESTATE_MOVE) && (!g_pMapInfo->pwMap)) {
		return;
	}

	if (g_aCharInfo.GetSize () == 0) {
		return;
	}

	if (g_nMyCharID < 0) {
		return;
	}

	pChar = g_aCharInfo[g_nMyCharID];
	if (pChar->byCharState == CHARSTATE_DEAD) {
		KeyProcDead (byEvent, byCode);
		return;
	}

	bCommand = TRUE;
	if ((g_aFadeInOutTbl.GetSize () != 0) ||
		(pChar->byDotMove != 0) ||
		(g_bEnableMove == FALSE) ||
		(g_dwMsgIDCommand != 0)) {
		bCommand = FALSE;
	}
	/* ギルドの受付に話して一覧の返事を待っている間は、コマンドを開かない
	   （X を続けて押すと、一覧が届く前にコマンドが開き、一覧の下に残って閉じられなくなっていた） */
	if (g_dwQuestWaitTime && (timeGetTime () - g_dwQuestWaitTime <= QUEST_WAITMAX)) {
		bCommand = FALSE;
	}

	if ((byEvent == KEY_DOWN) && (byCode == VK_RETURN)) {
		if (!g_bMoving && !g_bSpeech && !m_byKeyOnReturn && !g_dwActiveMsgID) {
			PWNDINFO pWnd = MakeWindowSPEECH ();
			g_WndInfo.Add (pWnd);
			g_bSpeech = TRUE;
		}
		m_byKeyOnReturn = 1;

	/* 自分にエフェクト発動？（以前は 1 キー。1〜5 はショートカットに使うので Q キーへ移した） */
	} else if ((byEvent == KEY_DOWN) && (byCode == 'Q') && (g_bEnableMove)) {
		if (!g_bSpeech && !m_byKeyOnReturn && !g_dwActiveMsgID) {
			SendCmdEFCREQ (0, g_byUseEfcID);
		}

	/* 目の前のキャラにエフェクト発動？（以前は 2 キー。W キーへ移した） */
	} else if ((byEvent == KEY_DOWN) && (byCode == 'W') && (g_bEnableMove)) {
		if (!g_bSpeech && !m_byKeyOnReturn && !g_dwActiveMsgID) {
			SendCmdEFCREQ (1, g_byUseEfcID);
		}

	/* 1〜5 キー：登録した装備品・道具は戦闘モードでなくても使う。特技の枠は戦闘モード中だけ */
	} else if ((byEvent == KEY_DOWN) && (byCode >= '1') && (byCode <= '5') && (g_bEnableMove)) {
		if (!g_bSpeech && !m_byKeyOnReturn && !g_dwActiveMsgID) {
			if (g_awKeyItem[byCode - '1'] != 0) {
				if (IsItemKeyMode (pChar)) {
					UseItemKey (pChar, byCode - '1');
				}
			} else if (IsMagicKeyMode (pChar)) {
				UseMagicKey (pChar, byCode - '1');
			}
		}
	}

	if ((byEvent == KEY_UP) && (byCode == VK_RETURN)) {
		if (!g_bSpeech) {
			m_byKeyOnReturn = 0;
		}
	}

	if (g_bSpeech) {
		return;
	}

	if ((byCode == VK_UP) ||
		(byCode == VK_DOWN) ||
		(byCode == VK_LEFT) ||
		(byCode == VK_RIGHT)) {
		/* 狂酔状態？ */
		if (pChar->byDrunkLV >= CHARSTATEDRUNK_COMA2) {
			if ((rand () % 100) > 40) {
				switch (rand () % 4) {
				case 0:
					byCode = VK_DOWN;
					break;
				case 1:
					byCode = VK_UP;
					break;
				case 2:
					byCode = VK_LEFT;
					break;
				default:
					byCode = VK_RIGHT;
					break;
				}
			}

		/* 泥酔状態？ */
		} else if (pChar->byDrunkLV >= CHARSTATEDRUNK_COMA) {
			switch (byCode) {
			case VK_UP:
				byCode = VK_DOWN;
				break;
			case VK_DOWN:
				byCode = VK_UP;
				break;
			case VK_RIGHT:
				byCode = VK_LEFT;
				break;
			case VK_LEFT:
				byCode = VK_RIGHT;
				break;
			}
		}

		/* 戦場ゲームに参加中？ */
		if (pChar->abySubStatus[0] == SUBGAMEID_WAR) {
			PSUBSTATUS_WAR pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

			/* ウィンドウ表示中ではない？ */
			if (g_dwActiveMsgID == FALSE) {
				/* 移動禁止 */
				byCode = 0;
			}

		/* すごろくに参加中？ */
		} else if (pChar->abySubStatus[0] == SUBGAMEID_SUGOROKU) {
			PSUBSTATUS_SUGOROKU pSubStatus = (PSUBSTATUS_SUGOROKU)pChar->abySubStatus;

			/* 観戦者ではない？ */
			if (pSubStatus->byFlgViewer == 0) {
				/* ウィンドウ表示中ではない？ */
				if (g_dwActiveMsgID == FALSE) {
					/* 移動禁止 */
					byCode = 0;
				}
			}
		}
	}

	if ((byEvent == KEY_DOWN) && (byCode == VK_UP)) {
		if (g_aCharInfo[g_nMyCharID]->byDirection != 0) {
			SendCmdCHGDIRECTION (0);

		} else {
			SendCmdCHARPOS (0, TRUE);
		}

	} else if ((byEvent == KEY_DOWN) && (byCode == VK_DOWN)) {
		if (g_aCharInfo[g_nMyCharID]->byDirection != 1) {
			SendCmdCHGDIRECTION (1);

		} else {
			SendCmdCHARPOS (1, TRUE);
		}

	} else if ((byEvent == KEY_DOWN) && (byCode == VK_LEFT)) {
		if (g_aCharInfo[g_nMyCharID]->byDirection != 2) {
			SendCmdCHGDIRECTION (2);

		} else {
			SendCmdCHARPOS (2, TRUE);
		}

	} else if ((byEvent == KEY_DOWN) && (byCode == VK_RIGHT)) {
		if (g_aCharInfo[g_nMyCharID]->byDirection != 3) {
			SendCmdCHGDIRECTION (3);

		} else {
			SendCmdCHARPOS (3, TRUE);
		}
	}

    /* ロック中の X/C はコマンドを開かない。既存ウィンドウの決定は別経路。 */
    if ((byEvent == KEY_UP) && bCommand && pChar->byGhost != CHARGHOST_DEFSPECTATOR &&
        HandleBowLockKey(pChar, byCode)) return;

	if ((byEvent == KEY_UP) && (byCode == 'A') && (bCommand == TRUE)) {
		PWNDINFO pWnd = NULL;
		/* 爆弾ゲームに参加中？ */
		if (pChar->byGhost == CHARGHOST_DEFSPECTATOR) {
			pWnd = OpenXCommandMenu (pChar, FALSE);
		} else if (pChar->abySubStatus[0] == SUBGAMEID_BOMB) {
			PSUBSTATUS_BOMB pSubStatus = (PSUBSTATUS_BOMB)pChar->abySubStatus;
			/* 試合中ではない？ */
			if (!pSubStatus->byFlgEntry) {
				pWnd = OpenXCommandMenu (pChar, FALSE);
				if (pWnd) DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CURSOR08]);
			/* 試合中 */
			} else {
				/* リモコン中？ */
				if (pSubStatus->byFlgRemocon) {
					SendCmdSubBOMBREMOCON ();
				} else {
					DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CURSOR08]);
				}
			}

		/* 戦場ゲームに参加中？ */
		} else if (pChar->abySubStatus[0] == SUBGAMEID_WAR) {
			PSUBSTATUS_WAR pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CURSOR08]);
			switch (pSubStatus->byState) {
			case SUBGAME_WAR_STATE_SELECTTEAM:		/* チーム選択 */
				pWnd = MakeWindowSUBWAR_SELECTTEAM ();
				break;

			case SUBGAME_WAR_STATE_WAIT:			/* 他のプレイヤー待ち */
				pWnd = MakeWindowSUBWAR_WAIT ();
				break;

			case SUBGAME_WAR_STATE_SELECTRULE:		/* ルール選択 */
				pWnd = MakeWindowSUBWAR_SELECTRULE ();
				break;

			case SUBGAME_WAR_STATE_SELECTJOB:		/* 職業選択 */
				pWnd = MakeWindowSUBWAR_SELECTJOB ();
				break;

			case SUBGAME_WAR_STATE_SELECTTURN:		/* 行動順序選択 */
				pWnd = MakeWindowSUBWAR_SELECTTURN ();
				break;

			case SUBGAME_WAR_STATE_TURN:			/* 行動選択 */
				pWnd = MakeWindowSUBWAR_TURN ();
				break;

			case SUBGAME_WAR_STATE_SELECTDIFENCE:	/* 防御行動選択 */
				switch (pSubStatus->byJob) {
				case SUBGAME_WAR_JOB_FIGHTER:		/* 戦士 */
					pWnd = MakeWindowSUBWAR_TURN_DIFENCE_FIGHTER ();
					break;
				case SUBGAME_WAR_JOB_MARTIAL:		/* 武道家 */
					pWnd = MakeWindowSUBWAR_TURN_DIFENCE_MARTIAL ();
					break;
				case SUBGAME_WAR_JOB_WITCH:			/* 魔法使い */
					pWnd = MakeWindowSUBWAR_TURN_DIFENCE_WITCH ();
					break;
				case SUBGAME_WAR_JOB_PRIEST:		/* 僧侶 */
					pWnd = MakeWindowSUBWAR_TURN_DIFENCE_PRIEST ();
					break;
				}
				break;
			}

		/* すごろくに参加中？ */
		} else if (pChar->abySubStatus[0] == SUBGAMEID_SUGOROKU) {
			PSUBSTATUS_SUGOROKU pSubStatus = (PSUBSTATUS_SUGOROKU)pChar->abySubStatus;

			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CURSOR08]);
			switch (pSubStatus->byState) {
			case SUBGAME_SUGOROKU_STATE_JOINMODE:		/* 参加モード選択 */
				pWnd = MakeWindowSUBSUGOROKU_JOINMODE ();
				break;

			case SUBGAME_SUGOROKU_STATE_COMMAND:		/* 行動選択 */
				pWnd = MakeWindowSUBSUGOROKU_COMMAND ();
				break;

			case SUBGAME_SUGOROKU_STATE_IDLE:			/* 平常状態 */
				pWnd = MakeWindowSUBSUGOROKU_IDLE ();
				break;
			}

		} else if (pChar->dwTimeTurnMagicLV == 0) {
			/* 戦闘マップ？ */
			if (g_pMapInfo->byFlg & MAPFLG_BATTLE) {
				/* 戦闘モード？ */
				if (g_bBattleMode) {
					/* ターンゲージ溜まり中？(ジャスト・早撃ち) */
					if (ShotTurnGage (pChar)) {
					/* 殴った直後？(ジャストに押し遅れた X でコマンドを開かない。
					   1周目の後半はコマンドを開けるように、待つのは1周の半分まで) */
					} else if (pChar->dwTimeTurnLV && (timeGetTime () - g_dwTurnGageContinue <
							min ((DWORD)TURNGAGE_LATETIME, GetTurnGageTime (pChar) / TURNGAGE_LAPMAX / 2))) {
					} else {
						/* ゲージ1周目の途中なら戦闘コマンドを開く(連続攻撃中に特技・道具を選べるように) */
						pWnd = OpenXCommandMenu (pChar, TRUE);
					}
				} else {
					pWnd = OpenXCommandMenu (pChar, FALSE);
				}
			} else {
				pWnd = OpenXCommandMenu (pChar, FALSE);
			}
			/* コマンドを開いた時だけ決定音(ゲージで殴った時は攻撃音とかぶるので鳴らさない) */
			if (pWnd) {
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CURSOR08]);
			}
		}

		if (pWnd) {
			g_WndInfo.Add (pWnd);
			g_dwActiveMsgID = pWnd->dwID;
		}

	/* Cキー：戦闘モード中は、殴らずに戦闘コマンドを「特技」にカーソルを合わせて開く
	   (目の前に敵がいるとゲージが溜まっていて X は攻撃になるので、特技・道具はこちらから) */
	} else if ((byEvent == KEY_UP) && (byCode == 'C') && (bCommand == TRUE)) {
		if ((pChar->abySubStatus[0] == 0) && (pChar->dwTimeTurnMagicLV == 0) &&
			(g_pMapInfo->byFlg & MAPFLG_BATTLE) && g_bBattleMode) {
			PWNDINFO pWnd = MakeWindowBATTLE_COMMAND ();
			pWnd->nData1 = 1;
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CURSOR08]);
			g_WndInfo.Add (pWnd);
			g_dwActiveMsgID = pWnd->dwID;
		}

	} else if ((byEvent == KEY_UP) && (byCode == 'Y') && (bCommand == TRUE)) {
		PWNDINFO pWnd = NULL;
		/* 爆弾ゲームに参加中？ */
		if (pChar->abySubStatus[0] == SUBGAMEID_BOMB) {
			PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
			PSUBSTATUS_BOMB pSubStatus = (PSUBSTATUS_BOMB)pChar->abySubStatus;
			/* ゲームマスター？ */
			if (pSubStatus->byFlgGameMaster) {
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CURSOR08]);
				/* 試合中ではない？ */
				if (!pSubStatus->byFlgEntry) {
					pWnd = MakeWindowSUBGAME_BOMBSET ();
				}
			}
		} else {
			BOOL bResult;

			/* 調べる・話す・扉 */
			bResult = CmdProcSKey ();
			if (bResult) {
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
			}
		}

		if (pWnd) {
			g_WndInfo.Add (pWnd);
			g_dwActiveMsgID = pWnd->dwID;
		}

	/* ターゲット指定？ */
	} else if ((byEvent == KEY_UP) && ((byCode == 'B') || (byCode == VK_ESCAPE && GetBowWeapon(pChar))) && (!g_dwMsgIDCommand) && (g_bEnableMove)) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		/* 爆弾ゲームに参加中？ */
		if (pChar->abySubStatus[0] == SUBGAMEID_BOMB) {
			PSUBSTATUS_BOMB pSubStatus = (PSUBSTATUS_BOMB)pChar->abySubStatus;
			if (pSubStatus->byFlgEntry) {
				SendCmdSubSETBOMB ();
			}

		/* 戦場ゲームに参加中？ */
		} else if (pChar->abySubStatus[0] == SUBGAMEID_WAR) {

		/* ターンゲージ溜まり中？(連続攻撃もここで止める) */
		} else if ((pChar->byTurnLV > 0) || pChar->dwTimeTurnLV ||
            (GetBowWeapon(pChar) && pChar->dwAtackTblID && pChar->dwAtackTblID != (DWORD)-1)) {
			/* 目の前の敵で自動で溜め直さないように覚えておく(離れるか別の敵が来るまで) */
			g_dwAutoGageSuppress = pChar->dwAtackTblID;
			CancelTurnGage (pChar);
			SAFE_DELETE (g_pTargetSelectInfo);
			if (!GetBowWeapon(pChar)) SendCmdTARGETCHAR ((DWORD)-1);

		/* 詠唱中？ */
		} else if (pChar->dwTimeTurnMagicLV) {
			/* 詠唱中止 */
			ResetMagicCast (pChar, FALSE);
			CancelTurnGage (pChar);
			SendCmdEFECTCHG (0, TRUE);
			SAFE_DELETE (g_pTargetSelectInfo);
			AddSysMsg ("特技の実行を中断しました。", RGB (255, 255, 255));

		} else {
			DWORD dwTime = timeGetTime ();
			if (m_dwTimeLastTarget < dwTime - 2000) {
				m_dwTimeLastTarget = dwTime;
				int nScore = GetFrontScoreChar ();
				/* 目の前が得点板（雪合戦場の HP パネルなど）？ */
				if (nScore >= 0) {
					/* 昔のターゲット要求で、パネルに名前を付ける（付いていれば外す） */
					SendCmdTARGETCHAR (g_aCharInfo[nScore]->dwTblID);
				} else if (!g_bBattleMode && pChar->byGhost != CHARGHOST_DEFSPECTATOR) {
					/* ついていく要求（ついていく・解除は通常モードの時だけ。
					   戦闘モード中の Z はふつうのキャンセルだけにして、戦闘で列を離れた人の戻り先も消さない） */
					SendCmdCHAR_TAIL (-1);
				}
				CancelTurnGage (pChar);
				SAFE_DELETE (g_pTargetSelectInfo);
			}
		}
	}

	/* Tab は表示切り替え。探索マップが使える場所（テーマで作ったダンジョンの範囲の中）では、
	   いつもの 4 つの後ろに「地図」を足す。M は地図だけを出し入れする */
	if ((byEvent == KEY_UP) && (byCode == 'M')) {
		AutoMapToggleKey ();
	}
	if ((byEvent == KEY_UP) && (byCode == VK_TAB)) {
		ViewModeNext ();
	}
	if ((byEvent == KEY_UP) && (byCode == VK_CONTROL)) {
		/* 戦闘マップ？ */
		if (g_pMapInfo->byFlg & MAPFLG_BATTLE) {
			if (g_bBattleMode) {
				g_bBattleMode = FALSE;
                if (GetBowWeapon(pChar)) CancelTurnGage(pChar);
				AddSysMsg ("戦闘モードを解除しました。", RGB (255, 255, 255));
			} else {
				g_bBattleMode = TRUE;
				AddSysMsg ("戦闘モードに切り替えました。", RGB (255, 255, 255));
			}
			/* 傭兵は戦闘モードの時だけ自分から戦うので、サーバーへ知らせる */
			SendCmdBATTLEMODE (g_bBattleMode);
		}
	}
}


/* ========================================================================= */
/* 関数名：	KeyProcDead														 */
/* 内容：	キー入力処理(死亡中)											 */
/* 日付：	2005/10/31														 */
/* ========================================================================= */

void KeyProcDead(BYTE byEvent, BYTE byCode)
{
	static BYTE m_byKeyOnReturn = 0;
	static DWORD m_dwTimeLastTarget = 0;
	BOOL bCommand;
	PCHARINFO pChar;

	pChar = g_aCharInfo[g_nMyCharID];
	bCommand = TRUE;
	if ((g_aFadeInOutTbl.GetSize () != 0) ||
		(pChar->byDotMove != 0) ||
		(g_bEnableMove == FALSE) ||
		(g_dwMsgIDCommand != 0)) {
		bCommand = FALSE;
	}

	if ((byEvent == KEY_DOWN) && (byCode == VK_RETURN)) {
		if (!g_bMoving && !g_bSpeech && !m_byKeyOnReturn && !g_dwActiveMsgID) {
			PWNDINFO pWnd = MakeWindowSPEECH ();
			g_WndInfo.Add (pWnd);
			g_bSpeech = TRUE;
		}
		m_byKeyOnReturn = 1;
	}

	if ((byEvent == KEY_UP) && (byCode == VK_RETURN)) {
		if (!g_bSpeech) {
			m_byKeyOnReturn = 0;
		}
	}

	if (g_bSpeech) {
		return;
	}

	if ((byEvent == KEY_UP) && (byCode == 'A') && (bCommand == TRUE)) {
		PWNDINFO pWnd = NULL;

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CURSOR08]);
		pWnd = MakeWindowDEAD_COMMAND ();
		g_WndInfo.Add (pWnd);
		g_dwActiveMsgID = pWnd->dwID;
	}

	/* Tab は表示切り替え。探索マップが使える場所（テーマで作ったダンジョンの範囲の中）では、
	   いつもの 4 つの後ろに「地図」を足す。M は地図だけを出し入れする */
	if ((byEvent == KEY_UP) && (byCode == 'M')) {
		AutoMapToggleKey ();
	}
	if ((byEvent == KEY_UP) && (byCode == VK_TAB)) {
		ViewModeNext ();
	}
}

/* ========================================================================= */
/* 関数名：KeyProcLOGINMENU													 */
/* 内容：キー入力処理(ログインメニュー)										 */
/* 日付：2003/05/04															 */
/* ========================================================================= */
void KeyProcLOGINMENU(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'A')) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		switch (pWnd->nData1) {
		case 0:	/* 冒険をする */
			if (!pChar->szName[0]) {
				break;
			}
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
			{
				int nNo = GetWindowID (g_dwMsgIDMENU);
				EraseWindow ((PWNDINFO)g_WndInfo[nNo]);

				nNo = GetWindowID (g_dwMsgIDMENUCHARINFO);
				EraseWindow ((PWNDINFO)g_WndInfo[nNo]);

				SendCmdCHGSTATE (GAMESTATE_MOVE);
				g_dwMsgIDMENU = 0;
			}
			break;

		case 1:	/* 冒険の書をつくる */
			if (pChar->szName[0]) {
				break;
			}
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
			{
				PWNDINFO pWndNew = MakeWindowLOGINMENUCHARMAKE ();
				pWndNew->pParent = pWnd;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
				SetFocus (g_hWndName);
				InvalidateRect (g_hWndMain, NULL, FALSE);
			}
			break;

		case 2:	/* 冒険の書をけす */
			if (!pChar->szName[0]) {
				break;
			}
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_CONFIRM]);
			{
				PWNDINFO pWndNew = MakeWindowDELETECONFIRM ();
				pWndNew->nData1 = 1;
				pWndNew->pParent = pWnd;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < 2)) {
			pWnd->nData1 ++;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMAND													 */
/* 内容：キー入力処理(コマンド)												 */
/* 日付：2003/05/05															 */
/* ========================================================================= */
void KeyProcCOMMAND(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	PCHARINFO pPlayer = g_aCharInfo[g_nMyCharID];
	if (pPlayer->byGhost == CHARGHOST_DEFSPECTATOR) {
		if (byEvent == KEY_UP && (byCode == 'A' || byCode == 'B')) {
			if (byCode == 'A') SendCmdTALKANSWERNo (pPlayer->dwTblID, DEFSPECTATOR_LEAVE);
			EraseWindow (pWnd);
			g_bDraw = TRUE;
		}
		return;
	}
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (g_dwMsgIDCommand);
		EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;

		pChar = g_aCharInfo[g_nMyCharID];
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		switch (pWnd->nData1) {
		/* 話す */
		case 0:
			CmdProcHanasu (pWnd);
			break;

		/* 魔法 */
		case 1:
			{
				PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

				/* 詠唱中？ */
				if (pChar->dwTimeTurnMagicLV) {
					break;
				}
				if (g_aMagicInfoWalk.GetSize () == 0) {
					PWNDINFO pWndTmp;
					pWndTmp = MakeWindowMSG ("現在使える特技はありません。@2", FALSE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					break;
				}

				PWNDINFO pWndNew = MakeWindowCOMMANDMAGIC ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
				g_bDraw = TRUE;
			}
			break;

		/* 強さ */
		case 2:
			{
				PWNDINFO pWndNew = MakeWindowCOMMANDSTATUS ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
				g_bDraw = TRUE;
			}
			break;

		/* 道具 */
		case 3:
			{
				if ((GetItemCount (g_nMyCharID) == 0) && (GetImportantCount (g_nMyCharID) == 0)) {
					PWNDINFO pWndTmp;
					pWndTmp = MakeWindowMSG ("何も持っていません。@2", FALSE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					break;
				}

				PWNDINFO pWndNew = MakeWindowCOMMANDITEM ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);

				g_dwActiveMsgID = pWndNew->dwID;
				g_bDraw = TRUE;

				/* 一覧の横にカーソルのアイテムの詳細を出す */
				/* （以前は職業の「アイテム情報を見られる」フラグがある時だけだった） */
				MakeWindowITEMINFOList (pWndNew);
			}
			break;

		/* 装備 */
		case 4:
			{
				PWNDINFO pWndNew = MakeWindowCOMMANDEQU ();
				PWNDINFO pWndSub = MakeWindowCOMMANDEQUSub ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				pWndNew->pChild = pWndSub;
				pWndSub->pParent = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_WndInfo.Add (pWndSub);
//				g_dwActiveMsgID = ((PWNDINFO)(pWndNew->pChild))->dwID;
				g_dwActiveMsgID = pWndNew->dwID;
				g_bDraw = TRUE;
			}
			break;

		/* 調べる */
		case 5:
			CmdProcSiraberu (pWnd);
			break;

		/* 仲間 */
		case 6:
			{
				PWNDINFO pWndNew = MakeWindowCOMMANDPARTY ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
				g_bDraw = TRUE;
			}
			break;

		/* 取り引き */
		case 7:
			{
				/* 目の前の人か、HPが見えている範囲の仲間(傭兵も) */
				DWORD adwTblID[10];
				int nCount = GetTradeTargets (adwTblID, 10);
				if (nCount == 0) {
					PWNDINFO pWndTmp;
					pWndTmp = MakeWindowMSG ("取り引きする相手がいません。@2", FALSE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					g_bDraw = TRUE;
					break;
				}
				PWNDINFO pWndNew = MakeWindowCOMMANDTRADE ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;

		/* 扉 */
		case 8:
			{
				g_bEnableMove = FALSE;
				SendCmdOPENDOOR ();

				int nNo = GetWindowID (g_dwMsgIDCommand);
				if (nNo >= 0) {
					EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
					g_dwMsgIDCommand = 0;
					g_bDraw = TRUE;
				}
			}
			break;

		/* その他 */
		case 9:
			{
				PWNDINFO pWndNew = MakeWindowCOMMANDETC ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;

		/* 目的（自分と仲間の依頼の進み具合と、自分の物語の「いまの目的」） */
		case 10:
			if (pWnd->nData2) {
				PWNDINFO pWndNew = MakeWindowQUEST (QUESTWND_STATE);
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 - 1 > 0)) {
			pWnd->nData1 -= 2;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 + 2 <= (pWnd->nData2 ? 10 : 9))) {
			pWnd->nData1 += 2;
			bMove = TRUE;

		} else if ((byCode == VK_LEFT) && (pWnd->nData1 % 2)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_RIGHT) && (pWnd->nData1 % 2 == 0) && (pWnd->nData1 < 10)) {

			pWnd->nData1 ++;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDETC												 */
/* 内容：キー入力処理(その他コマンド)										 */
/* 日付：2003/08/03															 */
/* ========================================================================= */
void KeyProcCOMMANDETC(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		switch (pWnd->nData1) {
		/* ログ保存 */	
		case 0:
			{
				SaveMsgLog ();
				PWNDINFO pWndTmp;
				pWndTmp = MakeWindowMSG ("メッセージログを保存しました。@2", FALSE);
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
				g_bDraw = TRUE;
			}
			break;

		/* 自己紹介メッセージ確認 */
		case 1:
			{
				PWNDINFO pWndTmp;
				if ((g_aCharInfo[g_nMyCharID]->pszNpcSpeech) && (strlen (g_aCharInfo[g_nMyCharID]->pszNpcSpeech))) {
					pWndTmp = MakeWindowMSG (g_aCharInfo[g_nMyCharID]->pszNpcSpeech, TRUE);
				} else {
					pWndTmp = MakeWindowMSG ("自己紹介メッセージは登録されていません。@2", FALSE);
				}
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
				g_bDraw = TRUE;
			}
			break;

		/* 自己紹介メッセージ設定 */
		case 2:
			{
				PWNDINFO pWndNew = MakeWindowSPEECHEDIT ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;

		/* 名前の色設定 */
		case 3:
			{
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
				pWnd->byAnime = 1;
				pWnd->dwTimeDrawStart = 0;
				g_bDraw = TRUE;

				PWNDINFO pWndNew = MakeWindowNAMECOLOR ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;

		/* パスワードの変更 */
		case 4:
			{
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
				pWnd->byAnime = 1;
				pWnd->dwTimeDrawStart = 0;
				g_bDraw = TRUE;

				PWNDINFO pWndNew = MakeWindowCHGPASSWORD ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;

		/* 管理人呼び出し */
		case 5:
			{
				PWNDINFO pWndTmp, pWndTmp2;
				pWndTmp = MakeWindowCOMMANDETC_CONF ();
				g_WndInfo.Add (pWndTmp);
				pWndTmp->pParent = pWnd;
				pWnd->pChild = pWndTmp;

				pWndTmp2 = MakeWindowMSG ("管理人呼び出しをしますか？@2", TRUE);
				pWndTmp2->pParent = pWndTmp;
				pWndTmp->pChild = pWndTmp2;
				g_WndInfo.Add (pWndTmp2);

				g_dwActiveMsgID = pWndTmp->dwID;
				g_bDraw = TRUE;
			}
			break;

		/* 人の多い場所（チャットの /where と同じ。返事はメッセージログに出る） */
		case 6:
			SendCmdMSGCMD_0 (MSGCMD_WHERE);
			g_bDraw = TRUE;
			break;

		/* オプション */
		case 7:
			{
				PWNDINFO pWndNew = MakeWindowCOMMANDOPTION ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDETC_CONF											 */
/* 内容：キー入力処理(管理人呼び出し確認)									 */
/* 日付：2003/09/26															 */
/* ========================================================================= */
void KeyProcCOMMANDETC_CONF(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		if (pWnd->nData1 == 0) {
			EraseWindow ((PWNDINFO)pWnd->pChild);

			PWNDINFO pWndTmp;
			pWndTmp = MakeWindowMSG ("管理人呼び出しをしました。@1しばらくその場でお待ちください。@0"
					"多忙の為すぐには来られない場合がありま　す。@1ご了承くださいませ。@2", FALSE);
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
			SendCmdGMCALL ();
			g_bDraw = TRUE;

		} else {
			EraseWindow (pWnd);
			g_bDraw = TRUE;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDITEM												 */
/* 内容：キー入力処理(道具コマンド)											 */
/* 日付：2003/08/26															 */
/* ========================================================================= */
void KeyProcCOMMANDITEM(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		/* 入れ替え中は、選んだのをやめるだけ（窓は閉じない） */
		if (pWnd->dwData) {
			pWnd->dwData = 0;
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
			return;
		}
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->byAnime = 1;
		pWnd->dwTimeDrawStart = 0;
		g_bDraw = TRUE;

		/* 入れ替え中：2つ目を決めたら入れ替える（同じ行なら何もしない。「大事な物…」の行は入れ替えられない） */
		if (pWnd->dwData) {
			int nNo1 = (int)pWnd->dwData - 1, nNo2 = pWnd->byData1 + pWnd->nData1;
			pWnd->dwData = 0;
			if ((nNo1 != nNo2) && (nNo2 < GetItemCount (g_nMyCharID))) {
				SendCmdSORTITEM (SORTITEMTARGET_MYITEM, SORTITEMMODE_SWAP, (BYTE)nNo1, (BYTE)nNo2);
			}
			return;
		}

		/* 最後の行「大事な物…」：大事な物の一覧を開く（使う・捨てるなどは無し） */
		if (((int)pWnd->byData1 + pWnd->nData1 >= GetItemCount (g_nMyCharID)) && (GetImportantCount (g_nMyCharID) > 0)) {
			PWNDINFO pWndImp = MakeWindowIMPORTANT ();
			/* 道具の横の詳細欄は、大事な物の一覧の横に出し直す */
			if (pWnd->pWndTmp) {
				EraseWindow ((PWNDINFO)pWnd->pWndTmp);
				pWnd->pWndTmp = NULL;
			}
			pWndImp->pParent = pWnd;
			pWnd->pChild = pWndImp;
			g_WndInfo.Add (pWndImp);
			g_dwActiveMsgID = pWndImp->dwID;
			g_bDraw = TRUE;
			MakeWindowITEMINFOList (pWndImp);
			return;
		}

		PWNDINFO pWndNew = MakeWindowCOMMANDITEMPROC ();
		pWndNew->pParent = pWnd;
		pWnd->pChild = pWndNew;
		g_WndInfo.Add (pWndNew);
		g_dwActiveMsgID = pWndNew->dwID;

	} else if ((byEvent == KEY_DOWN) && (byCode >= '1') && (byCode <= '5')) {
		/* 1〜5 キー：カーソルの品をその枠に登録する（同じ品が入っていれば外す） */
		RegisterItemKeyAtCursor (pWnd, byCode - '1');

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		/* 一覧は10行ずつ見せ、上下に余白を残してスクロールする */
		if (ListScrollKey (pWnd, byCode, GetItemListRows (g_nMyCharID))) {
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;

			/* アイテムの詳細を出し直す */
			UpdateWindowITEMINFOList (pWnd);
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcIMPORTANT													 */
/* 内容：キー入力処理(大事な物の一覧。決定で使う＝読み物を読む)				 */
/*       ESC・キャンセルで道具の一覧に戻る（道具の横の詳細欄も出し直す）	 */
/* ========================================================================= */
void KeyProcIMPORTANT(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		EraseWindow (pWnd);
		/* 道具の一覧に戻ったら、横の詳細欄を出し直す */
		if (pWndParent && (pWndParent->pWndTmp == NULL)) {
			MakeWindowITEMINFOList (pWndParent);
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		/* 決定：選んだ品を使う（読み物なら文が出る。減らない。使えるかはサーバーが決める） */
		int nNo = pWnd->byData1 + pWnd->nData1;
		int nItemID = GetImportantItem (g_nMyCharID, nNo);

		if (nItemID == 0) {
			return;
		}
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		SendCmdUSEITEM ((BYTE)(IMPORTANT_USEBASE + nNo), (DWORD)nItemID);
		/* コマンドウィンドウを閉じる（文は窓が閉じてから出る） */
		int nWnd = GetWindowID (g_dwMsgIDCommand);
		if (nWnd >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nWnd]);
			g_dwMsgIDCommand = 0;
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		/* 一覧は10行ずつ見せ、上下に余白を残してスクロールする */
		if (ListScrollKey (pWnd, byCode, GetImportantCount (g_nMyCharID))) {
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;

			/* アイテムの詳細を出し直す */
			UpdateWindowITEMINFOList (pWnd);
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* 移動・帰還と特技の道具のみ。回復や装備の操作は妨げない。 */
static BOOL RejectTailingItem(PCHARINFO pChar, PITEMINFO pItem)
{
	if (pItem->byType == ITEMTYPE_USEMAGIC) {
		return RejectTailingMagic (pChar);
	}
	if (ItemUseMovesUser (pItem) && (pChar->dwTailTblID != (DWORD)-1)) {
		AddSysMsg ("ついていく中は移動・帰還の道具を使えません。", RGB (255, 255, 255));
		return TRUE;
	}
	return FALSE;
}

/* 道具一覧を開いた後に持ち物が更新されていることもある。 */
static BOOL CanUseCommandItem(PCHARINFO pChar, int nNo)
{
	if ((nNo < 0) || (nNo >= MAX_MYITEM)) {
		return FALSE;
	}
	WORD wID = pChar->waItem[nNo];
	if (!wID || !ItemIDValid (wID)) {
		return FALSE;
	}
	PITEMINFO pItem = g_aItemInfo[wID];
	return pItem && !RejectTailingItem (pChar, pItem);
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDITEMBATTLE											 */
/* 内容：キー入力処理(道具コマンド(戦闘マップ))								 */
/* 日付：2005/02/01															 */
/* ========================================================================= */
void KeyProcCOMMANDITEMBATTLE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		BYTE byNo = pWnd->byData1 + pWnd->nData1;
		if (!CanUseCommandItem (pChar, byNo)) {
			return;
		}
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->byAnime = 1;
		pWnd->dwTimeDrawStart = 0;
		g_bDraw = TRUE;

		int i;
		DWORD dwX = pChar->dwX + anPosAddTblX[pChar->byDirection],
			  dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];
		for (i = 0; i < g_aCharInfo.GetSize (); i ++) {
			PCHARINFO pCharTmp = g_aCharInfo[i];
			/* 目の前にいる？ */
			if (CheckCharX (pCharTmp, pCharTmp->dwX, dwX) && (dwY == pCharTmp->dwY)) {
				if ((pCharTmp->byNpcType == 0) ||
					(pCharTmp->byNpcType == NPCTYPE_BATTLE1) ||
					(pCharTmp->byNpcType == NPCTYPE_BATTLE2) ||
					(pCharTmp->byNpcType == NPCTYPE_MERCENARY)
					) {
					if (pCharTmp != pChar) {
						break;
					}
				}
			}
		}
		if (i < g_aCharInfo.GetSize ()) {
			PWNDINFO pWndNew = MakeWindowCOMMANDITEMCHARBATTLE ();
			pWndNew->pParent = pWnd;
			pWnd->pChild = pWndNew;
			g_WndInfo.Add (pWndNew);
			g_dwActiveMsgID = pWndNew->dwID;

		} else {
			SendCmdUSEITEM (byNo, pChar->dwTblID);
			/* コマンドウィンドウを閉じる */
			int nNo = GetWindowID (g_dwMsgIDCommand);
			if (nNo >= 0) {
				EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
				g_dwMsgIDCommand = 0;
				g_bDraw = TRUE;
			}
			CancelTurnGage (pChar);
		}

	} else if ((byEvent == KEY_DOWN) && (byCode >= '1') && (byCode <= '5')) {
		/* 1〜5 キー：カーソルの品をその枠に登録する（同じ品が入っていれば外す） */
		RegisterItemKeyAtCursor (pWnd, byCode - '1');

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		/* 一覧は10行ずつ見せ、上下に余白を残してスクロールする */
		if (ListScrollKey (pWnd, byCode, GetItemCount (g_nMyCharID))) {
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDITEMPROC											 */
/* 内容：キー入力処理(道具処理選択)											 */
/* 日付：2003/08/26															 */
/* ========================================================================= */
void KeyProcCOMMANDITEMPROC(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		/* 使う時だけ。捨てる・並べ替えるなどの操作はそのまま。 */
		if (pWnd->nData1 == 0) {
			PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
			PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;
			BYTE byNo = pWndParent->byData1 + pWndParent->nData1;
			if (!CanUseCommandItem (pChar, byNo)) {
				return;
			}
		}
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;

		PWNDINFO pWndTmp = NULL, pWndTmp2 = NULL;
		switch (pWnd->nData1) {
		/* 使う */
		case 0:
			{
				int i;
				PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
				DWORD dwX = pChar->dwX + anPosAddTblX[pChar->byDirection],
					  dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];
				for (i = 0; i < g_aCharInfo.GetSize (); i ++) {
					PCHARINFO pCharTmp = g_aCharInfo[i];
					/* 目の前にいる？ */
					if (CheckCharX (pCharTmp, pCharTmp->dwX, dwX) && (dwY == pCharTmp->dwY)) {
						if ((pCharTmp->byNpcType == 0) ||
							(pCharTmp->byNpcType == NPCTYPE_BATTLE1) ||
							(pCharTmp->byNpcType == NPCTYPE_BATTLE2) ||
							(pCharTmp->byNpcType == NPCTYPE_MERCENARY)
							) {
							if (pCharTmp != pChar) {
								break;
							}
						}
					}
				}
				if (i < g_aCharInfo.GetSize ()) {
					PWNDINFO pWndNew = MakeWindowCOMMANDITEMCHAR ();
					pWndNew->pParent = pWnd;
					pWnd->pChild = pWndNew;
					g_WndInfo.Add (pWndNew);
					g_dwActiveMsgID = pWndNew->dwID;
					break;
				}

				PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;
				BYTE byNo = pWndParent->byData1 + pWndParent->nData1;
				SendCmdUSEITEM (byNo, pChar->dwTblID);
				/* コマンドウィンドウを閉じる */
				int nNo = GetWindowID (g_dwMsgIDCommand);
				if (nNo >= 0) {
					EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
					g_dwMsgIDCommand = 0;
					g_bDraw = TRUE;
				}
			}
			break;

		/* 捨てる */
		case 1:
			{
				PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;
				PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
				BYTE byNo = pWndParent->byData1 + pWndParent->nData1;
				PITEMINFO pItem = g_aItemInfo[pChar->waItem[byNo]];
				char szTmp[128];
				ZeroMemory (szTmp, sizeof (szTmp));

				int i;
				for (i = 0; i < 10; i ++) {
					if (pChar->waEqu[i] == byNo) {
						wsprintf (szTmp, "装備しているので捨てられません。@2");
						pWndTmp = MakeWindowMSG (szTmp, FALSE);
						break;
					}
				}
				if (i < 10) {
					break;
				}
				/* 捨てられる判定 */
				if (pItem->byFlg & ITEMFLG_DROP) {
					wsprintf (szTmp, "%sを捨てるなんてとんでもない！@2", ItemNameOf (pChar->waItem[byNo]));
					pWndTmp = MakeWindowMSG (szTmp, FALSE);

				} else {
					/* 確認ウィンドウ作成 */
					pWndTmp = MakeWindowCONF (16 * 13, 16 * 10, IDCONFIRMTYPE_DROP);
					pWndTmp->byData1 = byNo;
					pWndTmp->nData1 = 1;
					pWndTmp->pParent = pWnd;
					pWnd->pChild = pWndTmp;
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;

					wsprintf (szTmp, "%sを捨てますか？@2", ItemNameOf (pChar->waItem[byNo]));
					pWndTmp2 = MakeWindowMSG (szTmp, FALSE);
					pWndTmp2->pParent = pWndTmp;
					pWndTmp->pChild = pWndTmp2;
					g_WndInfo.Add (pWndTmp2);
					pWndTmp = NULL;
				}
			}
			break;

		/* 並べ替え */
		case 2:
			pWndTmp = MakeWindowSORTMENU (SORTITEMTARGET_MYITEM);
			pWndTmp->pParent = pWnd;
			pWnd->pChild = pWndTmp;
			break;

		default:
			pWndTmp = MakeWindowMSG ("未実装。@2", FALSE);
			break;
		}

		if (pWndTmp) {
			g_bDraw = TRUE;
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSORTMENU													 */
/* 内容：キー入力処理(並べ替え：入れ替え・種類順・50音順)					 */
/*       手持ちの道具・預かり所で共用（byData1=対象）						 */
/* 日付：2026/11/11															 */
/* ========================================================================= */
void KeyProcSORTMENU(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		if (pWnd->byData1 == SORTITEMTARGET_LEAVE) {
			/* 預かり所：最初のメニューへ */
			EraseWindow (pWnd);
			PWNDINFO pWndTmp = MakeWindowLEAVE (1);
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
		} else if (pWnd->byData1 == SORTITEMTARGET_MAGIC) {
			/* 特技：一覧へ戻る */
			PWNDINFO pWndList = (PWNDINFO)pWnd->pParent;
			EraseWindow (pWnd);
			if (pWndList) {
				pWndList->dwTimeDrawStart = 0;
				g_dwActiveMsgID = pWndList->dwID;
			}
		} else {
			/* 手持ち：親の「使う/捨てる/並べ替え」へ戻る */
			EraseWindow (pWnd);
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;

		BYTE byMode = (BYTE)(SORTITEMMODE_SWAP + pWnd->nData1);

		if (pWnd->byData1 == SORTITEMTARGET_MAGIC) {
			/* 覚えている特技（「強さ」の特技の一覧 → この窓） */
			PWNDINFO pWndList = (PWNDINFO)pWnd->pParent;
			if (byMode == SORTITEMMODE_SWAP) {
				/* 一覧を入れ替えモードにする（1+選んだ行） */
				if (pWndList) {
					pWndList->dwData = 1 + pWndList->nData1;
				}
			} else {
				SendCmdSORTITEM (SORTITEMTARGET_MAGIC, byMode, 0, 0);
			}
			EraseWindow (pWnd);
			if (pWndList) {
				pWndList->dwTimeDrawStart = 0;
				g_dwActiveMsgID = pWndList->dwID;
			}

		} else if (pWnd->byData1 == SORTITEMTARGET_LEAVE) {
			/* 預かり所 */
			EraseWindow (pWnd);
			if (byMode == SORTITEMMODE_SWAP) {
				/* 引き取る時と同じ一覧を頼む。返ってきたら RecvDataProcLEAVEITEMGET が窓を作る */
				g_nProcShopState = LEAVESTATE_ITEMSORTSWAP;
				SAFE_DELETE (g_pLeaveInfo);
				SendCmdLEAVEITEMGET (-1);
				g_bEnableMove = FALSE;
			} else {
				SendCmdSORTITEM (SORTITEMTARGET_LEAVE, byMode, 0, 0);
				PWNDINFO pWndTmp = MakeWindowLEAVE (10);
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
			}

		} else {
			/* 手持ちの道具：親の「使う/捨てる/並べ替え」と一覧の関係（一覧 → 処理選択 → この窓） */
			PWNDINFO pWndProc = (PWNDINFO)pWnd->pParent;
			PWNDINFO pWndList = pWndProc ? (PWNDINFO)pWndProc->pParent : NULL;
			if (byMode == SORTITEMMODE_SWAP) {
				/* 一覧を入れ替えモードにする（1+選んだ番号） */
				if (pWndList) {
					pWndList->dwData = 1 + pWndList->byData1 + pWndList->nData1;
				}
			} else {
				SendCmdSORTITEM (SORTITEMTARGET_MYITEM, byMode, 0, 0);
			}
			/* この窓と処理選択を閉じて、一覧に戻る（閉じると一覧がアクティブになる） */
			EraseWindow (pWndProc ? pWndProc : pWnd);
			if (pWndList) {
				pWndList->dwTimeDrawStart = 0;
				g_dwActiveMsgID = pWndList->dwID;
			}
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDITEMCHAR											 */
/* 内容：キー入力処理(道具使う相手選択)										 */
/* 日付：2003/11/11															 */
/* ========================================================================= */
void KeyProcCOMMANDITEMCHAR(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;

		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		BYTE byNo = ((PWNDINFO)pWndParent->pParent)->byData1 + ((PWNDINFO)pWndParent->pParent)->nData1;
		if (pWndParent->nType == WNDTYPE_COMMANDITEMBATTLE) {
			byNo = (BYTE)(pWndParent->byData1 + pWndParent->nData1);
		}
		if (!CanUseCommandItem (pChar, byNo)) {
			return;
		}
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;
		SendCmdUSEITEM (byNo, g_aUseCharInfo[pWnd->nData1]->dwTblID);
		CancelTurnGage (pChar);

		/* コマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDOPTION												 */
/* 内容：キー入力処理(オプションコマンド)									 */
/* 日付：2003/09/07															 */
/* ========================================================================= */
void KeyProcCOMMANDOPTION(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	// Enter activates the selected volume row and toggles its child.
	if (byEvent == KEY_UP && byCode == VK_RETURN && (pWnd->nData1 == 5 || pWnd->nData1 == 6)) {
		if (pWnd->pChild) {
			EraseWindow ((PWNDINFO)pWnd->pChild);
			g_bDraw = TRUE;
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
			return;
		}
		byCode = 'A';
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		switch (pWnd->nData1) {
		/* 発言徐々に消えるON/OFF */
		case 0:
			{
				PWNDINFO pWndTmp;
				if (g_bSpeechView) {
					g_bSpeechView = FALSE;
					pWndTmp = MakeWindowMSG ("発言は１０秒間消えません。@2", FALSE);
				} else {
					g_bSpeechView = TRUE;
					pWndTmp = MakeWindowMSG ("発言は５秒後から徐々に消えます。@2", FALSE);
				}
				g_bDraw = TRUE;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
			}
			break;

		/* 音楽ON/OFF */
		case 1:
			{
				PWNDINFO pWndTmp;
				if (g_bBGMONOFF) {
					g_bBGMONOFF = FALSE;
					StopBGM ();
					pWndTmp = MakeWindowMSG ("音楽停止しました。@2", FALSE);
				} else {
					g_bBGMONOFF = TRUE;
					PlayBGM (0);
					pWndTmp = MakeWindowMSG ("音楽再生再開しました。@2", FALSE);
				}
				/* アカウントごとに覚えてもらう（次にこのアカウントで入った時もこの設定） */
				SendCmdWEBACCOUNT (WEBACC_OPTBGM, g_bBGMONOFF ? OPTBGM_ON : OPTBGM_OFF);
				g_bDraw = TRUE;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
			}
			break;

		/* 吹き出し効果音ON/OFF */
		case 2:
			{
				PWNDINFO pWndTmp;
				if (g_bComEfcONOFF) {
					g_bComEfcONOFF = FALSE;
					pWndTmp = MakeWindowMSG ("吹き出し効果音をOFFにしました。@2", FALSE);
				} else {
					g_bComEfcONOFF = TRUE;
					pWndTmp = MakeWindowMSG ("吹き出し効果音をONにしました。@2", FALSE);
				}
				g_bDraw = TRUE;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
			}
			break;

		/* 吹き出しウィンドウON/OFF */
		case 3:
			if (g_bBalloonWindowView) {
				g_bBalloonWindowView = FALSE;
				ShowWindow (g_hWndBalloon, SW_HIDE);
			} else {
				g_bBalloonWindowView = TRUE;
				ShowWindow (g_hWndBalloon, SW_SHOWNOACTIVATE);
			}
			break;

		/* CPUフル活用 */
		case 4:
			{
				PWNDINFO pWndTmp;
				if (g_bCpuMax) {
					g_bCpuMax = FALSE;
					pWndTmp = MakeWindowMSG ("CPUのんびりモードに切り替えました。@2", FALSE);
				} else {
					g_bCpuMax = TRUE;
					pWndTmp = MakeWindowMSG ("CPUフル活動モードに切り替えました。@2", FALSE);
				}
				g_bDraw = TRUE;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
			}
			break;

		/* 音量(曲) */
		case 5:
			{
				PWNDINFO pWndNew = MakeWindowCOMMANDOPTIONVOLMUSIC ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;

		/* 音量(効果音) */
		case 6:
			{
				PWNDINFO pWndNew = MakeWindowCOMMANDOPTIONVOLSOUND ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;

		/* 天候の描画 */
		case 7:
			{
				PWNDINFO pWndTmp;
				if (g_bWeatherDraw) {
					g_bWeatherDraw = FALSE;
					pWndTmp = MakeWindowMSG ("天候の描画をやめます。@2", FALSE);
				} else {
					g_bWeatherDraw = TRUE;
					pWndTmp = MakeWindowMSG ("天候を描画します。@2", FALSE);
				}
				g_bDraw = TRUE;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
			}
			break;

		/* タイトル画面のスキップ */
		case 8:
			{
				PWNDINFO pWndTmp;
				if (g_bTitleSkip) {
					g_bTitleSkip = FALSE;
					pWndTmp = MakeWindowMSG ("タイトル画面を表示します。@2", FALSE);
				} else {
					g_bTitleSkip = TRUE;
					pWndTmp = MakeWindowMSG ("ログイン画面から表示します。@2", FALSE);
				}
				g_bDraw = TRUE;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
			}
			break;

		/* 発言の音ON/OFF（SBOP2 のように、誰かが発言したら音を鳴らす） */
		case 9:
			{
				PWNDINFO pWndTmp;
				if (g_bChatSound) {
					g_bChatSound = FALSE;
					pWndTmp = MakeWindowMSG ("発言の音をOFFにしました。@2", FALSE);
				} else {
					g_bChatSound = TRUE;
					pWndTmp = MakeWindowMSG ("発言の音をONにしました。@2", FALSE);
				}
				g_bDraw = TRUE;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
			}
			break;

		/* 特技ショートカットの帯の表示/非表示（戦闘モード中に画面の下に出す帯。キーでの発動はどちらでもできる） */
		case 10:
			{
				PWNDINFO pWndTmp;
				if (g_bMagicBar) {
					g_bMagicBar = FALSE;
					pWndTmp = MakeWindowMSG ("特技ショートカットの帯を出さなくしました。@2", FALSE);
				} else {
					g_bMagicBar = TRUE;
					pWndTmp = MakeWindowMSG ("特技ショートカットの帯を出します。@2", FALSE);
				}
				/* アカウントごとに覚えてもらう */
				SendCmdWEBACCOUNT (WEBACC_OPTMAGICBAR, g_bMagicBar ? OPTMAGICBAR_SHOW : OPTMAGICBAR_HIDE);
				g_bDraw = TRUE;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
			}
			break;
		}
		/* 変えた設定をその場で保存する（ブラウザ版は終了時の保存が来ないため） */
		SaveIniOption ();

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDOPTIONVOLSOUND										 */
/* 内容：キー入力処理(効果音音量設定)										 */
/* 日付：2003/11/30															 */
/* ========================================================================= */
static void KeyProcVolume(PWNDINFO pWnd, BYTE byEvent, BYTE byCode, BOOL bMusic)
{
	if (byEvent == KEY_UP) {
		if (byCode == VK_RETURN && pWnd->pParent) {
			KeyProcCOMMANDOPTION ((PWNDINFO)pWnd->pParent, byEvent, byCode);
			return;
		}
		if (byCode == 'B') {
			EraseWindow (pWnd);
			g_bDraw = TRUE;
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
			return;
		}
		if (byCode == 'A' && g_bEnableMove) {
			SaveVolumeOption (bMusic);
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		}

		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		return;
	}

	DWORD dwTime = pWnd->byRepeate > 1 ? 125 : 250;
	DWORD dwNow = timeGetTime ();
	if (byEvent != KEY_DOWN || dwNow - pWnd->dwTimeKey < dwTime) {
		return;
	}

	int nLevel = pWnd->nData1;
	switch (byCode) {
	case VK_UP:    nLevel = 0; break;
	case VK_DOWN:  nLevel = VOLUME_LEVEL_MAX; break;
	case VK_LEFT:  nLevel = max (0, nLevel - 1); break;
	case VK_RIGHT: nLevel = min (VOLUME_LEVEL_MAX, nLevel + 1); break;
	}
	if (nLevel == pWnd->nData1) {
		return;
	}

	pWnd->nData1 = nLevel;
	if (bMusic) {
		g_byVolMusic = (BYTE)nLevel;
		ApplyMusicVolume ();
	} else {
		g_byVolSound = (BYTE)nLevel;
		ApplySoundVolume ();
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
	}

	pWnd->dwTime = dwNow;
	if (pWnd->byRepeate < 2) {
		pWnd->byRepeate ++;
	}
	pWnd->dwTimeKey = dwNow;
	pWnd->dwTimeDrawStart = 0;
	g_bDraw = TRUE;
}

void KeyProcCOMMANDOPTIONVOLSOUND(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	KeyProcVolume (pWnd, byEvent, byCode, FALSE);
}

void KeyProcCOMMANDOPTIONVOLMUSIC(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	KeyProcVolume (pWnd, byEvent, byCode, TRUE);
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDSTATUS												 */
/* 内容：キー入力処理(強さコマンド)											 */
/* 日付：2003/09/28															 */
/* ========================================================================= */
void KeyProcCOMMANDSTATUS(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A')) {
		/* ステータスの次は、覚えている特技の一覧を出す */
		PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;

		EraseWindow (pWnd);
		if (pWndParent) {
			PWNDINFO pWndNew = MakeWindowSTATUSMAGIC ();
			pWndNew->pParent = pWndParent;
			pWndParent->pChild = pWndNew;
			g_WndInfo.Add (pWndNew);
			g_dwActiveMsgID = pWndNew->dwID;
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：	KeyProcAPPRAISE													 */
/* 内容：	キー入力処理(鑑定屋：未鑑定の持ち物の一覧・確認)				 */
/*			一覧：上下で選び、決定で確認へ、取消で閉じる					 */
/*			確認：はい→鑑定要求を出す、いいえ・取消→一覧へ戻る				 */
/* ========================================================================= */
static void KeyProcAPPRAISE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	PWNDINFO pWndList = NULL;
	int i, anList[MAX_MYITEM], nCount;

	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}
	if ((g_nProcMakerID < 0) || (g_nProcMakerID >= MAX_MAKER)) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		return;
	}
	for (i = 0; i < g_WndInfo.GetSize (); i ++) {
		if ((g_WndInfo[i]->nType == WNDTYPE_MAKER) && (g_WndInfo[i]->nType2 == MAKERWND_APPRAISE)) {
			pWndList = g_WndInfo[i];
			break;
		}
	}
	if (pWndList == NULL) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		return;
	}
	nCount = AppraiseGetList (anList, MAX_MYITEM);

	/* 鑑定要求の返事待ち（一定時間たったらあきらめる） */
	if (g_bProcMakerWait) {
		if (timeGetTime () > g_dwProcMakerWaitTime + MAKER_WAITMAX) {
			g_bProcMakerWait = FALSE;
			MakerSetMsg (pWndList, "うまく伝わらなかったようです。もう一度お願いします。@2");
			g_dwActiveMsgID = pWndList->dwID;
			g_bDraw = TRUE;
		}
		return;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		if (pWnd->nType2 == MAKERWND_APPRAISE_CONF) {
			EraseWindow (pWnd);
			MakerSetMsg (pWndList, "どれを鑑定しましょうか？@2");
			g_dwActiveMsgID = pWndList->dwID;
			pWndList->dwTimeDrawStart = 0;
		} else {
			EraseWindow (pWnd);
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		if (pWnd->nType2 == MAKERWND_APPRAISE) {
			int nIndex = (int)pWnd->byData1 + pWnd->nData1;
			if ((nIndex < 0) || (nIndex >= nCount)) {
				if (nCount == 0) {
					/* 全部鑑定して選ぶ物が無くなったら、決定でも閉じる（取消だけだと分かりにくい） */
					EraseWindow (pWnd);
					g_bDraw = TRUE;
				}
				return;
			}
			WORD wID = g_aCharInfo[g_nMyCharID]->waItem[anList[nIndex]];
			if (!ItemIsUnknown (wID)) {
				/* 鑑定が済んだ行（名前だけ残している）。もう鑑定する物が無ければ決定でも閉じる */
				if (AppraiseCountUnknown () == 0) {
					EraseWindow (pWnd);
					g_bDraw = TRUE;
				}
				return;
			}
			DWORD dwCost = AppraiseCost (wID);
			char szTmp[256];

			if (g_aCharInfo[g_nMyCharID]->dwGold < dwCost) {
				MakerSetMsg (pWnd, g_aMakerInfo[g_nProcMakerID].szMsgLack[0] ? g_aMakerInfo[g_nProcMakerID].szMsgLack : "代金が足りないようです。@2");
				g_dwActiveMsgID = pWnd->dwID;
				g_bDraw = TRUE;
				return;
			}
			wsprintf (szTmp, "%sを鑑定してもらいますか？@1代金は%dGです。@2", ItemNameOf (wID), (int)dwCost);
			MakerSetMsg (pWnd, szTmp);

			PWNDINFO pWndConf = MakeWindowMAKER_CONF (-1);
			pWndConf->nType2 = MAKERWND_APPRAISE_CONF;
			pWndConf->dwData = (DWORD)anList[nIndex];
			g_WndInfo.Add (pWndConf);
			g_dwActiveMsgID = pWndConf->dwID;

		} else {
			int nNo = (int)pWnd->dwData;
			BOOL bYes = (pWnd->nData1 == 0);

			EraseWindow (pWnd);
			g_dwActiveMsgID = pWndList->dwID;
			if (bYes && (nNo >= 0) && (nNo < MAX_MYITEM)) {
				g_nAppraiseSlot = nNo;
				SendCmdAPPRAISE ((BYTE)g_nProcMakerID, (BYTE)nNo);
				g_bProcMakerWait = TRUE;
				g_dwProcMakerWaitTime = timeGetTime ();
				MakerSetMsg (pWndList, "少々お待ちください。@2");
			} else {
				MakerSetMsg (pWndList, "どれを鑑定しましょうか？@2");
			}
			pWndList->dwTimeDrawStart = 0;
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if (pWnd->nType2 == MAKERWND_APPRAISE_CONF) {
			if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
				pWnd->nData1 --;
				bMove = TRUE;
			} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
				pWnd->nData1 ++;
				bMove = TRUE;
			}
		} else {
			int nIndex = (int)pWnd->byData1 + pWnd->nData1;
			int nIndexNew = nIndex;

			if ((byCode == VK_UP) && (nIndex > 0)) {
				nIndexNew = nIndex - 1;
			} else if ((byCode == VK_DOWN) && (nIndex < nCount - 1)) {
				nIndexNew = nIndex + 1;
			} else if (byCode == VK_LEFT) {
				nIndexNew = 0;
			} else if (byCode == VK_RIGHT) {
				nIndexNew = max (nCount - 1, 0);
			}
			if (nIndexNew != nIndex) {
				MakerScrollFit (pWnd, nIndexNew, nCount);
				bMove = TRUE;
			}
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：	KeyProcFORGE													 */
/* 内容：	キー入力処理(鍛冶屋：鍛える・付け替えの対象になる持ち物の一覧・確認)	 */
/*			一覧：上下で選び、決定で確認へ（未鑑定・これ以上鍛えられない・同じ付与・ */
/*			材料か手数料が足りない時は断る）、取消でレシピの一覧へ戻る			 */
/*			確認：はい→要求を出す（レシピの一覧へ戻って返事を待つ）、いいえ→一覧へ */
/* ========================================================================= */
static void KeyProcFORGE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	PWNDINFO pWndRecipe = NULL, pWndForge = NULL;
	int i, anList[MAX_MYITEM], nCount, nRecipe;

	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}
	if ((g_nProcMakerID < 0) || (g_nProcMakerID >= MAX_MAKER)) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		return;
	}
	for (i = 0; i < g_WndInfo.GetSize (); i ++) {
		if (g_WndInfo[i]->nType != WNDTYPE_MAKER) {
			continue;
		}
		if (g_WndInfo[i]->nType2 == MAKERWND_LIST) {
			pWndRecipe = g_WndInfo[i];
		} else if (g_WndInfo[i]->nType2 == MAKERWND_FORGE) {
			pWndForge = g_WndInfo[i];
		}
	}
	if ((pWndRecipe == NULL) || (pWndForge == NULL)) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		return;
	}
	nRecipe = (int)pWndForge->dwData;
	if ((nRecipe < 0) || (nRecipe >= MAX_RECIPE) || (g_aRecipeInfo[nRecipe].byState != RECIPESTATE_ON)) {
		/* レシピが無くなった */
		EraseWindow (pWndForge);
		g_dwActiveMsgID = pWndRecipe->dwID;
		g_bDraw = TRUE;
		return;
	}
	nCount = ForgeGetList (nRecipe, anList, MAX_MYITEM);

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		if (pWnd->nType2 == MAKERWND_FORGE_CONF) {
			EraseWindow (pWnd);
			MakerSetMsg (pWndForge, "どの装備にしますか？@2");
			g_dwActiveMsgID = pWndForge->dwID;
			pWndForge->dwTimeDrawStart = 0;
		} else {
			/* レシピの一覧へ戻る */
			EraseWindow (pWnd);
			MakerSetTalkMsg (pWndRecipe);
			g_dwActiveMsgID = pWndRecipe->dwID;
			pWndRecipe->dwTimeDrawStart = 0;
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		if (pWnd->nType2 == MAKERWND_FORGE) {
			int nIndex = (int)pWnd->byData1 + pWnd->nData1;
			if ((nIndex < 0) || (nIndex >= nCount)) {
				return;
			}
			PRECIPEINFO pRecipe = &g_aRecipeInfo[nRecipe];
			int nNo = anList[nIndex];
			WORD wID = g_aCharInfo[g_nMyCharID]->waItem[nNo], wBase, wPre, wSuf;
			char szTmp[512], szNew[MAX_ITEMNAME + MAX_AFFIXNAME * 2 + 8], szMat[256];

			switch (ItemForgeCalc (pRecipe, wID, &wBase, &wPre, &wSuf)) {
			case FORGE_OK:
				break;
			case FORGE_UNKNOWN:
				MakerSetMsg (pWnd, "まだ鑑定されていません。@1先に鑑定をお願いします。@2");
				g_dwActiveMsgID = pWnd->dwID;
				g_bDraw = TRUE;
				return;
			case FORGE_MAXED:
				MakerSetMsg (pWnd, "これ以上は鍛えられません。@2");
				g_dwActiveMsgID = pWnd->dwID;
				g_bDraw = TRUE;
				return;
			case FORGE_SAME:
				MakerSetMsg (pWnd, "もう同じ付与が付いています。@2");
				g_dwActiveMsgID = pWnd->dwID;
				g_bDraw = TRUE;
				return;
			default:
				MakerSetMsg (pWnd, "それはできないようです。@2");
				g_dwActiveMsgID = pWnd->dwID;
				g_bDraw = TRUE;
				return;
			}
			/* 材料・手数料が足りない時は、確認せずに断る（預かり所の中身が届く前は待ってもらう） */
			if (!MakerCanMake (nRecipe, nNo)) {
				if (!g_bProcMakerLeaveOK && (g_aCharInfo[g_nMyCharID]->dwGold >= pRecipe->dwGold)) {
					MakerSetMsg (pWnd, "預かり所を確かめています。@1少々お待ちください。@2");
				} else if (g_aCharInfo[g_nMyCharID]->dwGold < pRecipe->dwGold) {
					MakerSetMsg (pWnd, "手数料が足りないようです。@2");
				} else if (g_aMakerInfo[g_nProcMakerID].szMsgLack[0]) {
					MakerSetMsg (pWnd, g_aMakerInfo[g_nProcMakerID].szMsgLack);
				} else {
					MakerSetMsg (pWnd, "材料が足りないようです。@2");
				}
				g_dwActiveMsgID = pWnd->dwID;
				g_bDraw = TRUE;
				return;
			}
			/* 「◯◯ → △△ にします。材料…、手数料…G」 */
			szMat[0] = 0;
			for (i = 0; i < MAX_RECIPEMAT; i ++) {
				if ((pRecipe->awMatItem[i] == 0) || (pRecipe->abyMatCount[i] == 0) || ((int)pRecipe->awMatItem[i] >= g_aItemInfo.GetSize ())) {
					continue;
				}
				size_t nLen = strlen (szMat);
				snprintf (szMat + nLen, sizeof (szMat) - nLen, "%s%sx%d", nLen ? "、" : "", g_aItemInfo[pRecipe->awMatItem[i]]->szName, (int)pRecipe->abyMatCount[i]);
			}
			ItemNameParts (wBase, wPre, wSuf, szNew, sizeof (szNew));
			snprintf (szTmp, sizeof (szTmp), "%s → %s にします。@1材料：%s@1手数料は%dGです。@2", ItemNameOf (wID), szNew, szMat, (int)pRecipe->dwGold);
			MakerSetMsg (pWnd, szTmp);

			PWNDINFO pWndConf = MakeWindowMAKER_CONF (-1);
			pWndConf->nType2 = MAKERWND_FORGE_CONF;
			pWndConf->dwData = ((DWORD)nRecipe << 16) | (DWORD)nNo;
			g_WndInfo.Add (pWndConf);
			g_dwActiveMsgID = pWndConf->dwID;

		} else {
			int nNo = (int)(pWnd->dwData & 0xFFFF);
			BOOL bYes = (pWnd->nData1 == 0);

			EraseWindow (pWnd);
			if (bYes && (nNo >= 0) && (nNo < MAX_MYITEM)) {
				/* 一覧を閉じてレシピの一覧へ戻り、返事（RecvDataProcRECIPEMAKE）を待つ */
				EraseWindow (pWndForge);
				g_dwActiveMsgID = pWndRecipe->dwID;
				SendCmdRECIPEMAKE ((BYTE)g_nProcMakerID, (WORD)nRecipe, (BYTE)nNo);
				g_bProcMakerWait = TRUE;
				g_dwProcMakerWaitTime = timeGetTime ();
				MakerSetMsg (pWndRecipe, "少々お待ちください。@2");
				pWndRecipe->dwTimeDrawStart = 0;
			} else {
				g_dwActiveMsgID = pWndForge->dwID;
				MakerSetMsg (pWndForge, "どの装備にしますか？@2");
				pWndForge->dwTimeDrawStart = 0;
			}
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if (pWnd->nType2 == MAKERWND_FORGE_CONF) {
			if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
				pWnd->nData1 --;
				bMove = TRUE;
			} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
				pWnd->nData1 ++;
				bMove = TRUE;
			}
		} else {
			int nIndex = (int)pWnd->byData1 + pWnd->nData1;
			int nIndexNew = nIndex;

			if ((byCode == VK_UP) && (nIndex > 0)) {
				nIndexNew = nIndex - 1;
			} else if ((byCode == VK_DOWN) && (nIndex < nCount - 1)) {
				nIndexNew = nIndex + 1;
			} else if (byCode == VK_LEFT) {
				nIndexNew = 0;
			} else if (byCode == VK_RIGHT) {
				nIndexNew = max (nCount - 1, 0);
			}
			if (nIndexNew != nIndex) {
				MakerScrollFit (pWnd, nIndexNew, nCount);
				bMove = TRUE;
			}
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：	KeyProcMAKER													 */
/* 内容：	キー入力処理(作り手（レシピ）：作れる物の一覧・確認)			 */
/*			一覧：上下で選び、決定で確認へ、取消で閉じる					 */
/*			確認：はい→作成要求を出す、いいえ・取消→一覧へ戻る				 */
/* ========================================================================= */
void KeyProcMAKER(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	if ((pWnd->nType2 == MAKERWND_APPRAISE) || (pWnd->nType2 == MAKERWND_APPRAISE_CONF)) {
		KeyProcAPPRAISE (pWnd, byEvent, byCode);
		return;
	}
	if ((pWnd->nType2 == MAKERWND_FORGE) || (pWnd->nType2 == MAKERWND_FORGE_CONF)) {
		KeyProcFORGE (pWnd, byEvent, byCode);
		return;
	}

	DWORD dwTime = 250;
	PWNDINFO pWndList = NULL;
	int i, nNo;

	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}
	if ((g_nProcMakerID < 0) || (g_nProcMakerID >= MAX_MAKER)) {
		/* 作り手がいない（画面の外から閉じられた） */
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		return;
	}

	/* 一覧のウィンドウ */
	for (i = 0; i < g_WndInfo.GetSize (); i ++) {
		if ((g_WndInfo[i]->nType == WNDTYPE_MAKER) && (g_WndInfo[i]->nType2 == MAKERWND_LIST)) {
			pWndList = g_WndInfo[i];
			break;
		}
	}
	if (pWndList == NULL) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		return;
	}

	/* 作成要求の返事待ち（一定時間たったらあきらめる） */
	if (g_bProcMakerWait) {
		if (timeGetTime () > g_dwProcMakerWaitTime + MAKER_WAITMAX) {
			g_bProcMakerWait = FALSE;
			MakerSetMsg (pWndList, "うまく伝わらなかったようです。もう一度お願いします。@2");
			g_dwActiveMsgID = pWndList->dwID;
			g_bDraw = TRUE;
		}
		return;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		if (pWnd->nType2 == MAKERWND_CONF) {
			/* 確認をやめて一覧へ戻る */
			EraseWindow (pWnd);
			MakerSetTalkMsg (pWndList);
			g_dwActiveMsgID = pWndList->dwID;
			pWndList->dwTimeDrawStart = 0;
		} else {
			/* 閉じる（台詞と横の詳細も一緒に消える） */
			EraseWindow (pWnd);
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		if (pWnd->nType2 == MAKERWND_LIST) {
			int nRecipe = MakerGetCursorRecipe (pWnd);
			if (nRecipe < 0) {
				return;
			}
			PRECIPEINFO pRecipe = &g_aRecipeInfo[nRecipe];
			char szTmp[256];

			/* 鍛える・付け替える：対象の装備を持ち物から選ぶ画面へ（材料は対象を選んでから調べる） */
			if (pRecipe->byKind != RECIPEKIND_NORMAL) {
				int anTarget[MAX_MYITEM];

				if (g_aCharInfo[g_nMyCharID]->dwGold < pRecipe->dwGold) {
					MakerSetMsg (pWnd, "手数料が足りないようです。@2");
				} else if (ForgeGetList (nRecipe, anTarget, MAX_MYITEM) == 0) {
					MakerSetMsg (pWnd, "対象になる装備がないようです。@2");
				} else {
					PWNDINFO pWndForge = MakeWindowFORGE (nRecipe);
					g_WndInfo.Add (pWndForge);
					MakerSetMsg (pWndForge, "どの装備にしますか？@2");
					g_dwActiveMsgID = pWndForge->dwID;
					g_bDraw = TRUE;
					return;
				}
				g_dwActiveMsgID = pWnd->dwID;
				g_bDraw = TRUE;
				return;
			}

			/* 足りない時は、確認せずに断る。持ち物だけで足りず預かり所の中身がまだ届いていない時は、
			   届くまで確認を出さない（通信が遅い時に決定キーを連打すると、材料が無いのに確認が出ていた） */
			if (!MakerCanMake (nRecipe)) {
				if (!g_bProcMakerLeaveOK && (g_aCharInfo[g_nMyCharID]->dwGold >= pRecipe->dwGold)) {
					MakerSetMsg (pWnd, "預かり所を確かめています。@1少々お待ちください。@2");
				} else if (g_aCharInfo[g_nMyCharID]->dwGold < pRecipe->dwGold) {
					MakerSetMsg (pWnd, "手数料が足りないようです。@2");
				} else if (g_aMakerInfo[g_nProcMakerID].szMsgLack[0]) {
					MakerSetMsg (pWnd, g_aMakerInfo[g_nProcMakerID].szMsgLack);
				} else {
					MakerSetMsg (pWnd, "材料が足りないようです。@2");
				}
				g_dwActiveMsgID = pWnd->dwID;
				g_bDraw = TRUE;
				return;
			}

			if (pRecipe->byCount > 1) {
				wsprintf (szTmp, "%sを%d個、作ってもらいますか？@1手数料は%dGです。@2", ItemNameOf (pRecipe->wItem), (int)pRecipe->byCount, (int)pRecipe->dwGold);
			} else {
				wsprintf (szTmp, "%sを作ってもらいますか？@1手数料は%dGです。@2", ItemNameOf (pRecipe->wItem), (int)pRecipe->dwGold);
			}
			MakerSetMsg (pWnd, szTmp);

			PWNDINFO pWndConf = MakeWindowMAKER_CONF (nRecipe);
			g_WndInfo.Add (pWndConf);
			g_dwActiveMsgID = pWndConf->dwID;

		} else {
			/* 確認：はい／いいえ */
			int nRecipe = (int)pWnd->dwData;
			BOOL bYes = (pWnd->nData1 == 0);

			EraseWindow (pWnd);
			g_dwActiveMsgID = pWndList->dwID;
			if (bYes && (nRecipe >= 0) && (nRecipe < MAX_RECIPE) && (g_aRecipeInfo[nRecipe].byState == RECIPESTATE_ON)) {
				SendCmdRECIPEMAKE ((BYTE)g_nProcMakerID, (WORD)nRecipe, 0);
				g_bProcMakerWait = TRUE;
				g_dwProcMakerWaitTime = timeGetTime ();
				MakerSetMsg (pWndList, "少々お待ちください。@2");
			} else {
				MakerSetTalkMsg (pWndList);
			}
			pWndList->dwTimeDrawStart = 0;
		}
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if (pWnd->nType2 == MAKERWND_CONF) {
			if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
				pWnd->nData1 --;
				bMove = TRUE;
			} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
				pWnd->nData1 ++;
				bMove = TRUE;
			}

		} else {
			int anList[MAX_RECIPE];
			int nCount = MakerGetRecipeList (g_nProcMakerID, anList, MAX_RECIPE);
			int nIndex = (int)pWnd->byData1 + pWnd->nData1;
			int nIndexNew = nIndex;

			if ((byCode == VK_UP) && (nIndex > 0)) {
				nIndexNew = nIndex - 1;
			} else if ((byCode == VK_DOWN) && (nIndex < nCount - 1)) {
				nIndexNew = nIndex + 1;
			} else if (byCode == VK_LEFT) {
				nIndexNew = 0;
			} else if (byCode == VK_RIGHT) {
				nIndexNew = max (nCount - 1, 0);
			}
			if (nIndexNew != nIndex) {
				MakerScrollFit (pWnd, nIndexNew, nCount);
				UpdateWindowITEMINFOList (pWnd);
				bMove = TRUE;
			}
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：	StatusMagicRowToIndex											 */
/* 内容：	「強さ」の特技の一覧の行番号を、サーバーが空きを詰めた時の		 */
/* 			覚えている特技の番号（並べ替えの入れ替えで送る番号）にする		 */
/* 			見つからなければ -1												 */
/* 日付：	2026/11/17														 */
/* ========================================================================= */
static int StatusMagicRowToIndex(int nRow)
{
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	int i, nRowTmp = 0, nIndex = 0;

	for (i = 0; i < MAX_USEMAGIC; i ++) {
		BYTE byMagicID = pChar->abyMagic[i];
		if (byMagicID == 0) {
			break;
		}
		/* 一覧に出ない（知らない）特技も、サーバーでは数に入る */
		if (byMagicID < g_aMagicInfo.GetSize ()) {
			if (nRowTmp == nRow) {
				return nIndex;
			}
			nRowTmp ++;
		}
		nIndex ++;
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：	KeyProcSTATUSMAGIC												 */
/* 内容：	キー入力処理(強さ：覚えている特技)								 */
/* 			上下で特技を選ぶと下の欄に説明が出る。決定で並べ替え（使いはしない） */
/* 日付：	2026/11/07														 */
/* ========================================================================= */
void KeyProcSTATUSMAGIC(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		g_bDraw = TRUE;
		if (pWnd->dwData) {
			/* 入れ替え中：入れ替えをやめて一覧に戻る */
			pWnd->dwData = 0;
			pWnd->dwTimeDrawStart = 0;
			return;
		}
		/* コマンドメニューに戻る */
		EraseWindow (pWnd);

	} else if ((byEvent == KEY_DOWN) && (byCode >= '1') && (byCode <= '5') && (pWnd->dwData == 0)) {
		/* 1〜5 キー：カーソルの特技をその枠に登録する（同じ特技が入っていれば外す） */
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		int i, nNo = 0;

		for (i = 0; i < MAX_USEMAGIC; i ++) {
			BYTE byMagicID = pChar->abyMagic[i];
			if (byMagicID == 0) {
				break;
			}
			if (byMagicID >= g_aMagicInfo.GetSize ()) {
				continue;
			}
			if (nNo == pWnd->nData1) {
				RegisterMagicKey (byCode - '1', byMagicID);
				pWnd->dwTimeDrawStart = 0;
				break;
			}
			nNo ++;
		}

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		g_bDraw = TRUE;
		if (pWnd->dwData) {
			/* 入れ替え中：2つ目を決めたら入れ替える（同じ行なら何もしない） */
			int nNo1 = StatusMagicRowToIndex ((int)pWnd->dwData - 1), nNo2 = StatusMagicRowToIndex (pWnd->nData1);
			pWnd->dwData = 0;
			pWnd->dwTimeDrawStart = 0;
			if ((nNo1 >= 0) && (nNo2 >= 0) && (nNo1 != nNo2)) {
				SendCmdSORTITEM (SORTITEMTARGET_MAGIC, SORTITEMMODE_SWAP, (BYTE)nNo1, (BYTE)nNo2);
			}
			return;
		}
		if (pWnd->nData2 <= 1) {
			/* 並べ替える物が無い：全部閉じる（「強さ」で決定を押した時の元の動きと同じ） */
			EraseWindow ((PWNDINFO)g_WndInfo[GetWindowID (g_dwMsgIDCommand)]);
			return;
		}
		/* 並べ替え（入れ替え・種類順・50音順。道具の並べ替えと同じ窓） */
		PWNDINFO pWndTmp = MakeWindowSORTMENU (SORTITEMTARGET_MAGIC);
		pWndTmp->pParent = pWnd;
		pWnd->pChild = pWndTmp;
		g_WndInfo.Add (pWndTmp);
		g_dwActiveMsgID = pWndTmp->dwID;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if (pWnd->nData2 <= 1) {
			/* 動かす先が無い */
		} else if (byCode == VK_UP) {
			pWnd->nData1 = (pWnd->nData1 > 0) ? pWnd->nData1 - 1 : pWnd->nData2 - 1;
			bMove = TRUE;

		} else if (byCode == VK_DOWN) {
			pWnd->nData1 = (pWnd->nData1 < pWnd->nData2 - 1) ? pWnd->nData1 + 1 : 0;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;		/* 説明欄も描き直す */
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcMSG														 */
/* 内容：キー入力処理(メッセージ)											 */
/* 日付：2003/06/11															 */
/* ========================================================================= */
void KeyProcMSG(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	/* 依頼の導入のお話：キャンセルで何も起きずに閉じて、一覧に戻る（受けるかの確認は出さない） */
	if (pWnd->wMsgQuestIntro && (byEvent == KEY_UP) && ((byCode == 'B') || (byCode == VK_ESCAPE))) {
		g_dwQuestIntroMsgID = 0;
		BOOL bQuestDone = (g_dwQuestDoneMsgID == pWnd->dwID);
		g_dwQuestDoneMsgID = 0;
		EraseWindow (pWnd);
		if (bQuestDone) {
			/* 達成のお礼をキャンセルで閉じた時も、依頼の一覧の窓を閉じる */
			EraseWindow (QuestFindWindow (QUESTWND_LIST));
		}
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		return;
	}
	/* アイテムの読み物：キャンセルで残りのページを飛ばして閉じる
	   （音・アイテム取得などの制御コードは順に処理する。復活位置の「はい・いいえ」が出たらそこで止まる） */
	if (pWnd->bMsgSkip && (byEvent == KEY_UP) && ((byCode == 'B') || (byCode == VK_ESCAPE)) && (pWnd->nData2 != MSGSTATE_STARTPOSCONF) && (pWnd->nData2 != MSGSTATE_TALKASK) && (pWnd->nData2 != MSGSTATE_TALKVIEW) && pWnd->pszMsg) {
		BYTE byBak = pWnd->byData1;
		int nLen = (int)strlen (pWnd->pszMsg);

		pWnd->byData1 = 0;		/* 1 文字ごとの音は鳴らさない */
		pWnd->nData2 = 0;
		while (pWnd->nData1 < nLen) {
			/* 制御コードの直後に続く制御コードを読み飛ばさない（TimerProc と同じ） */
			if (pWnd->pszMsg[pWnd->nData1] != '@') {
				pWnd->nData1 += max (SboTextCharLen (&pWnd->pszMsg[pWnd->nData1]), 1);
			}
			MsgProc (pWnd);
			if ((pWnd->nData2 == MSGSTATE_STARTPOSCONF) || (pWnd->nData2 == MSGSTATE_TALKASK)) {
				break;
			}
			pWnd->nData2 = 0;
		}
		pWnd->byData1 = byBak;
		pWnd->nMsgBackLine = 0;
		pWnd->nMsgDrawLen = 0;
		pWnd->dwTimeDrawStart = 0;
		g_bDraw = TRUE;
		return;
	}
	if ((pWnd->nData2 == 0) || (pWnd->nData2 == MSGSTATE_TALKVIEW)) {
		return;		/* 流している間・台詞の途中の「ここで反映」（@v）を待つ間（寸劇の再生中を含む）は、キーで進めない */
	}
	/* 復活位置・会話データの「はい・いいえ」を選ぶまでは進めない */
	if ((pWnd->nData2 == MSGSTATE_STARTPOSCONF) || (pWnd->nData2 == MSGSTATE_TALKASK)) {
		return;
	}

	/* 入力待ちの間は上下キーで前の行を読み返せる（上=1行前へ、下=1行先へ。最新の行より先へは行かない） */
	if ((byEvent == KEY_DOWN) && ((byCode == VK_UP) || (byCode == VK_DOWN))) {
		DWORD dwTime = (pWnd->byRepeate > 1) ? 125 : 250;
		int nBack = pWnd->nMsgBackLine;
		if (timeGetTime () <= pWnd->dwTimeKey + dwTime) {
			return;
		}
		if (byCode == VK_UP) {
			nBack = min (nBack + 1, pWnd->nMsgScrollMax);
		} else {
			nBack = max (nBack - 1, 0);
		}
		pWnd->byRepeate ++;
		pWnd->dwTimeKey = timeGetTime ();
		if (nBack != pWnd->nMsgBackLine) {
			pWnd->nMsgBackLine = nBack;
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}
		return;
	}
	if ((byEvent == KEY_UP) && ((byCode == VK_UP) || (byCode == VK_DOWN))) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		return;
	}

	if ((byEvent == KEY_UP) && ((byCode == 'A') || (byCode == 'Y'))) {
		if (pWnd->nData2 == 1) {
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		}
		pWnd->nData2 = 0;
		pWnd->nMsgBackLine = 0;		/* 読み返していたら最新の行に戻して続きを流す */
		pWnd->dwTimeDrawStart = 0;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		if (pWnd->nData2 == 1) {
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		}
//		if (pWnd->nData2 == 2) {
			pWnd->nData2 = 0;
			pWnd->nMsgBackLine = 0;
			pWnd->dwTimeDrawStart = 0;
//		}
	}
}

/* ========================================================================= */
/* 関数名：KeyProcMALEFAMALE												 */
/* 内容：キー入力処理(男女)													 */
/* 日付：2003/07/29															 */
/* ========================================================================= */
void KeyProcMALEFAMALE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'A')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

		switch (pWnd->nData1) {
		case 0:
			SendCmdCHGCHARGRP (2);
			pChar->bySaveFlg &= ~CHARINFOSAVEFLG_FEMALE;
			break;

		case 1:
			SendCmdCHGCHARGRP (3);
			pChar->bySaveFlg |= CHARINFOSAVEFLG_FEMALE;
			break;
		}
		/* 入力先は窓の ID。閉じた後の親への復帰は EraseWindow に任せる。 */
		int nNo = GetWindowID (g_dwActiveMsgID);
		EraseWindow ((PWNDINFO)g_WndInfo[nNo]);

		nNo = GetWindowID (g_dwActiveMsgID);
		EraseWindow ((PWNDINFO)g_WndInfo[nNo]);

		nNo = GetWindowID (g_dwMsgIDMENUCHARINFO);
		g_WndInfo[nNo]->dwTimeDrawStart = 0;

		SendCmdNAMESEX (pChar);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (!pWnd->nData1)) {
			pWnd->nData1 ++;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcDELETECONFIRM												 */
/* 内容：キー入力処理(削除確認)												 */
/* 日付：2004/01/16															 */
/* ========================================================================= */
void KeyProcDELETECONFIRM(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

		switch (pWnd->nData1) {
		case 0:	/* はい */
			{
				ZeroMemory (pChar->szName, sizeof (pChar->szName));
				int nNo = GetWindowID (g_dwMsgIDMENUCHARINFO);
				g_WndInfo[nNo]->dwTimeDrawStart = 0;
				SendCmdNAMESEX (g_aCharInfo[g_nMyCharID]);
			}
			break;
		}
		EraseWindow (pWnd);
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (!pWnd->nData1)) {
			pWnd->nData1 ++;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcNAMECOLOR													 */
/* 内容：キー入力処理(名前の色設定)											 */
/* 日付：2003/09/20															 */
/* ========================================================================= */
void KeyProcNAMECOLOR(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		SendCmdNAMECOLOR (g_aCharInfo[g_nMyCharID]->dwTblID, aColorTbl[pWnd->nData1], aColorTbl[pWnd->nData1]);
		int nNo = GetWindowID (g_dwMsgIDCommand);
		EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSHOP														 */
/* 内容：キー入力処理(店)													 */
/* 日付：2003/09/21															 */
/* ========================================================================= */
void KeyProcSHOP(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	PSHOPINFO pShop = &g_pMapInfo->pShopInfo[g_nProcShopID];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		PWNDINFO pWndTmp = NULL, pWndNew = NULL;
		switch (g_nProcShopState) {
		case SHOPMSG_OPEN:
			{
				int nNo = GetWindowID (g_dwMsgIDGold);
				if (nNo >= 0) {
					EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
				}
				EraseWindow (pWnd);
				g_nProcShopID = -1;

				pWndTmp = MakeWindowMSG (pShop->apMsg[SHOPMSG_CLOSE], TRUE);
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
				g_bDraw = TRUE;
			}
			break;

		case SHOPMSG_BUY:
		case SHOPMSG_SELL:
			EraseWindow (pWnd);
			g_bProcShopConfirm = FALSE;

			pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_CONTINUE);
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
			g_bDraw = TRUE;
			break;
		}

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		PWNDINFO pWndTmp = NULL, pWndNew = NULL;
		int nTmp = 0;
		switch (g_nProcShopState) {
		case SHOPMSG_OPEN:
			switch (pWnd->nData1) {
			case 0:		/* 買いにきた */
				EraseWindow (pWnd);
				pWndTmp = MakeWindowSHOP_BUY (SHOPMSG_BUY);
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
				g_bDraw = TRUE;

				if (pShop->awItem[0] > 0) {
					PWNDINFO pWndItemInfo = MakeWindowITEMINFO (16 * 19, 16 * (pShop->byCountItem + 5));
					pWndTmp->pWndTmp = pWndItemInfo;
					pWndItemInfo->nData1 = pShop->awItem[0];
					g_WndInfo.Add (pWndItemInfo);
				}
				break;

			case 1:		/* 売りにきた */
				EraseWindow (pWnd);
				/* 何も持ってない？ */
				if (GetItemCount (g_nMyCharID) == 0) {
					pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_CONTINUE);

				} else {
					pWndTmp = MakeWindowSHOP_SELL ();
					pWndNew = pWndTmp;
				}
				g_WndInfo.Add (pWndTmp);
				if (pWndNew) {
					/* 売る物の一覧の横にカーソルのアイテムの詳細を出す */
					MakeWindowITEMINFOList (pWndNew);
				}
				g_dwActiveMsgID = pWndTmp->dwID;
				g_bDraw = TRUE;
				break;

			case 2:		/* やめる */
				{
					int nNo = GetWindowID (g_dwMsgIDGold);
					if (nNo >= 0) {
						EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
					}
					EraseWindow (pWnd);
					g_nProcShopID = -1;

					pWndTmp = MakeWindowMSG (pShop->apMsg[SHOPMSG_CLOSE], TRUE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					g_bDraw = TRUE;
				}
				break;
			}
			break;

		/* 買う */
		case SHOPMSG_BUY:
			nTmp = pWnd->nData1;
			EraseWindow (pWnd);

			/* 初回表示？ */
			if (g_bProcShopConfirm == FALSE) {
				g_nProcShopSelect = nTmp;
				/* 2個以上買えるなら、先に個数を聞く（1個しか買えない時は聞かない） */
				if (ShopBuyMaxCount (pShop, nTmp, pChar) >= 2) {
					pWndTmp = MakeWindowSHOP_COUNT (ShopBuyMaxCount (pShop, nTmp, pChar), FALSE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
				} else {
					ShopMakeBuyConfirm (pShop, nTmp, 1, FALSE, pChar);
				}

			/* 買う確認中 */
			} else {
				/* はい */
				if (nTmp == 0) {
					PITEMINFO pItem = g_aItemInfo[pShop->awItem[g_nProcShopSelect]];
					/* お金が足りない？（合計金額で見る） */
					if (pChar->dwGold < pItem->dwGold * (DWORD)g_nProcShopBuyCount) {
						pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_BUYGOLD);

					/* もう持てない？ */
					} else if (ShopBuyMaxCount (pShop, g_nProcShopSelect, pChar) < g_nProcShopBuyCount) {
						pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_BUYTAKE);

					} else {
						SendCMDSHOPBUY ((DWORD)g_nProcShopID, (DWORD)g_nProcShopSelect, g_nProcShopBuyCount);
						pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_BUYCLOSE);
					}
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					g_bDraw = TRUE;

				} else {
					pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_CONTINUE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					g_bDraw = TRUE;
				}
			}

			g_bDraw = TRUE;
			break;

		/* 売る */
		case SHOPMSG_SELL:
			nTmp = pWnd->nData1;
			if (g_bProcShopConfirm == FALSE) {
				nTmp += pWnd->byData1;							/* 一覧のスクロール分 */
			}
			EraseWindow (pWnd);
			char szMsgTmp[256];

			/* 初回表示？ */
			if (g_bProcShopConfirm == FALSE) {
				PITEMINFO pItem = g_aItemInfo[pChar->waItem[nTmp]];
				DWORD dwTmp = ItemGoldOf (pChar->waItem[nTmp]) / 4;
				int i;

				/* 装備しているかチェック */
				for (i = 0; i < 10; i ++) {
					if (pChar->waEqu[i] == nTmp) {
						break;
					}
				}
				/* 価値が無い？ */
				if ((ItemGoldOf (pChar->waItem[nTmp]) == 0) ||
				/* 捨てられない */
					(pItem->byFlg & ITEMFLG_DROP)) {
					pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_SELLNO);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;

				/* 装備してない */
				} else if (i == 10) {
					pWndTmp = MakeWindowSHOP_CONF ();
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					g_nProcShopSelect = nTmp;

					dwTmp = max (dwTmp, 1);
					wsprintf (szMsgTmp, pShop->apMsg[SHOPMSG_SELLCONF], ItemNameOf (pChar->waItem[nTmp]), dwTmp);
					pWndNew = MakeWindowMSG (szMsgTmp, TRUE);
					pWndNew->pParent = pWndTmp;
					pWndTmp->pChild = pWndNew;
					g_WndInfo.Add (pWndNew);

				} else {
					pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_SELLNO);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
				}

			/* 売る確認中 */
			} else {
				PITEMINFO pItem = g_aItemInfo[pChar->waItem[g_nProcShopSelect]];
				/* はい */
				if (nTmp == 0) {
					DWORD dwTmp = ItemGoldOf (pChar->waItem[g_nProcShopSelect]) / 4;
					dwTmp = max (dwTmp, 1);
					SendCmdDROPITEM (g_nProcShopSelect, dwTmp, pChar->waItem[g_nProcShopSelect]);
					pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_SELLCLOSE);

					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;

				} else {
					pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_CONTINUE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
				}
			}
			g_bDraw = TRUE;
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		/* 売る物の一覧は手持ちを10行ずつ見せ、上下に余白を残してスクロールする */
		if (ListScrollKey (pWnd, byCode, ((g_nProcShopState == SHOPMSG_SELL) && (g_bProcShopConfirm == FALSE)) ? GetItemCount (g_nMyCharID) : pWnd->nData2)) {
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;

			if (g_nProcShopState == SHOPMSG_SELL) {
				/* 売る物の一覧：自分の持ち物の詳細 */
				UpdateWindowITEMINFOList (pWnd);

			} else if (pWnd->pWndTmp) {
				PWNDINFO pWndTmp;

				pWndTmp = (PWNDINFO)pWnd->pWndTmp;
				pWndTmp->nData1 = pShop->awItem[pWnd->nData1];
				pWndTmp->dwTimeDrawStart = 0;
			}
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSHOPSELL													 */
/* 内容：キー入力処理(店(売るだけ))											 */
/* 日付：2003/12/06															 */
/* ========================================================================= */
void KeyProcSHOPSELL(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	PSHOPINFO pShop = &g_pMapInfo->pShopInfo[g_nProcShopID];
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		PWNDINFO pWndTmp = NULL, pWndNew = NULL;
		EraseWindow (pWnd);
		if (g_bProcShopConfirm) {
			pWndTmp = MakeWindowSHOP_BUY (SHOPMSG_CONTINUE);
			pWndTmp->nType = WNDTYPE_SHOPSELL;
			g_bProcShopConfirm = FALSE;
			g_WndInfo.Add (pWndTmp);

			if (pShop->awItem[0] > 0) {
				PWNDINFO pWndItemInfo = MakeWindowITEMINFO (16 * 19, 16 * (pShop->byCountItem + 5));
				pWndTmp->pWndTmp = pWndItemInfo;
				pWndItemInfo->nData1 = pShop->awItem[0];
				g_WndInfo.Add (pWndItemInfo);
			}
		} else {
			int nNo = GetWindowID (g_dwMsgIDGold);
			if (nNo >= 0) {
				EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			}
			g_nProcShopID = -1;
			pWndTmp = MakeWindowMSG (pShop->apMsg[SHOPMSG_CLOSE], TRUE);
			g_WndInfo.Add (pWndTmp);
		}
		g_dwActiveMsgID = pWndTmp->dwID;
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		PWNDINFO pWndTmp = NULL, pWndNew = NULL;
		int nTmp = 0;
		switch (g_nProcShopState) {
		case SHOPMSG_BUY:
			nTmp = pWnd->nData1;
			EraseWindow (pWnd);

			/* 初回表示？ */
			if (g_bProcShopConfirm == FALSE) {
				g_nProcShopSelect = nTmp;
				/* 2個以上買えるなら、先に個数を聞く（1個しか買えない時は聞かない） */
				if (ShopBuyMaxCount (pShop, nTmp, pChar) >= 2) {
					pWndTmp = MakeWindowSHOP_COUNT (ShopBuyMaxCount (pShop, nTmp, pChar), TRUE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
				} else {
					ShopMakeBuyConfirm (pShop, nTmp, 1, TRUE, pChar);
				}

			/* 買う確認中 */
			} else {
				g_bProcShopConfirm = FALSE;
				/* はい */
				if (nTmp == 0) {
					PITEMINFO pItem = g_aItemInfo[pShop->awItem[g_nProcShopSelect]];
					/* お金が足りない？（合計金額で見る） */
					if (pChar->dwGold < pItem->dwGold * (DWORD)g_nProcShopBuyCount) {
						pWndTmp = MakeWindowSHOP_BUY (SHOPMSG_BUYGOLD);

					/* もう持てない？ */
					} else if (ShopBuyMaxCount (pShop, g_nProcShopSelect, pChar) < g_nProcShopBuyCount) {
						pWndTmp = MakeWindowSHOP_BUY (SHOPMSG_BUYTAKE);

					} else {
						SendCMDSHOPBUY ((DWORD)g_nProcShopID, (DWORD)g_nProcShopSelect, g_nProcShopBuyCount);
						pWndTmp = MakeWindowSHOP_BUY (SHOPMSG_BUYCLOSE);
					}
					pWndTmp->nType = WNDTYPE_SHOPSELL;
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					g_bDraw = TRUE;

					if (pShop->awItem[0] > 0) {
						PWNDINFO pWndItemInfo = MakeWindowITEMINFO (16 * 19, 16 * (pShop->byCountItem + 5));
						pWndTmp->pWndTmp = pWndItemInfo;
						pWndItemInfo->nData1 = pShop->awItem[0];
						g_WndInfo.Add (pWndItemInfo);
					}

				} else {
					pWndTmp = MakeWindowSHOP_BUY (SHOPMSG_CONTINUE);
					pWndTmp->nType = WNDTYPE_SHOPSELL;
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					g_bDraw = TRUE;

					if (pShop->awItem[0] > 0) {
						PWNDINFO pWndItemInfo = MakeWindowITEMINFO (16 * 19, 16 * (pShop->byCountItem + 5));
						pWndTmp->pWndTmp = pWndItemInfo;
						pWndItemInfo->nData1 = pShop->awItem[0];
						g_WndInfo.Add (pWndItemInfo);
					}
				}
			}

			g_bDraw = TRUE;
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;

			if (pWnd->pWndTmp) {
				PWNDINFO pWndTmp;

				pWndTmp = (PWNDINFO)pWnd->pWndTmp;
				pWndTmp->nData1 = pShop->awItem[pWnd->nData1];
				pWndTmp->dwTimeDrawStart = 0;
			}
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDEQU												 */
/* 内容：キー入力処理(装備)													 */
/* 日付：2005/04/11															 */
/* ========================================================================= */
void KeyProcCOMMANDEQU(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		EraseWindow (pWnd);
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		BYTE byType;

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;

		switch (pWnd->nData1) {
		case 0:	byType = ITEMTYPE_WEAPON;	break;
		case 1:	byType = ITEMTYPE_ARMOR;	break;
		case 2:	byType = ITEMTYPE_SHILD;	break;
		case 3:	byType = ITEMTYPE_HELMET;	break;
		case 4:	byType = ITEMTYPE_EQU_HAND;	break;
		case 5:	byType = ITEMTYPE_EQU_LEG;	break;
		case 6:	byType = ITEMTYPE_EQU_ACC1;	break;
		case 7:	byType = ITEMTYPE_EQU_ACC2;	break;
		case 8:	byType = ITEMTYPE_EQU_ACC3;	break;
		}

		PWNDINFO pWndNew = MakeWindowCOMMANDEQUSelect (byType);
		PWNDINFO pWndParent;
		int nTmp;
		pWndNew->pParent = pWnd->pChild;
		pWndParent = (PWNDINFO)pWnd->pChild;
		((PWNDINFO)pWnd->pChild)->pChild = pWndNew;
		g_WndInfo.Add (pWndNew);
		g_dwActiveMsgID = pWndNew->dwID;

		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		nTmp = pChar->waEqu[pWnd->nData1];
		pChar->waEqu[pWnd->nData1] = GetItemCountTypeNoEqu (g_nMyCharID, byType, 0);

		/* 攻撃力・守備力の計算 */
		RenewATDF (g_nMyCharID);
		pWndParent->dwTimeDrawStart = 0;
		pWndParent->nData1 = (int)pChar->wAT;
		pWndParent->nData2 = (int)pChar->wDF;
		pWndParent->dwData = (DWORD)pChar->wDFMagic;

		pChar->waEqu[pWnd->nData1] = nTmp;
		RenewATDF (g_nMyCharID);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDEQUSUB												 */
/* 内容：キー入力処理(装備(種類別))											 */
/* 日付：2003/10/13															 */
/* ========================================================================= */
void KeyProcCOMMANDEQUSUB(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	PWNDINFO pWndParent;
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		pWndParent = (PWNDINFO)pWnd->pParent;
		pWndParent->dwTimeDrawStart = 0;
		pWndParent->nData1 = (int)pChar->wAT;
		pWndParent->nData2 = (int)pChar->wDF;
		pWndParent->dwData = (DWORD)pChar->wDFMagic;

		EraseWindow (pWnd);
		g_dwActiveMsgID = ((PWNDINFO)pWndParent->pParent)->dwID;
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		int nTmp;
		/* 装備しない？ */
		if (pWnd->nData1 == pWnd->nData2 - 1) {
			nTmp = 0xFFFF;
		} else {
			nTmp = GetItemCountTypeNoEqu (g_nMyCharID, pWnd->byData1, pWnd->nData1);
		}
		BYTE byType;
		switch (pWnd->byData1) {
		case ITEMTYPE_WEAPON:	byType = 0;	break;
		case ITEMTYPE_ARMOR:	byType = 1;	break;
		case ITEMTYPE_SHILD:	byType = 2;	break;
		case ITEMTYPE_HELMET:	byType = 3;	break;
		case ITEMTYPE_EQU_HAND:	byType = 4;	break;
		case ITEMTYPE_EQU_LEG:	byType = 5;	break;
		case ITEMTYPE_EQU_ACC1:	byType = 6;	break;
		case ITEMTYPE_EQU_ACC2:	byType = 7;	break;
		case ITEMTYPE_EQU_ACC3:	byType = 8;	break;
		}
		pChar->waEqu[byType] = nTmp;

		/* 攻撃力・守備力の計算 */
		RenewATDF (g_nMyCharID);
		/* サーバーに通知 */
		SendCmdCHGEQU (g_nMyCharID, byType);

		pWndParent = (PWNDINFO)pWnd->pParent;
		pWndParent->dwTimeDrawStart = 0;
		EraseWindow (pWnd);
		g_dwActiveMsgID = ((PWNDINFO)pWndParent->pParent)->dwID;
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;

			PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
			int nTmp, nTmp2;
			/* 装備しない？ */
			if (pWnd->nData1 == pWnd->nData2 - 1) {
				nTmp = 0xFFFF;
			} else {
				nTmp = GetItemCountTypeNoEqu (g_nMyCharID, pWnd->byData1, pWnd->nData1);
			}
			BYTE byType;
			switch (pWnd->byData1) {
			case ITEMTYPE_WEAPON:	byType = 0;	break;
			case ITEMTYPE_ARMOR:	byType = 1;	break;
			case ITEMTYPE_SHILD:	byType = 2;	break;
			case ITEMTYPE_HELMET:	byType = 3;	break;
			case ITEMTYPE_EQU_HAND:	byType = 4;	break;
			case ITEMTYPE_EQU_LEG:	byType = 5;	break;
			case ITEMTYPE_EQU_ACC1:	byType = 6;	break;
			case ITEMTYPE_EQU_ACC2:	byType = 7;	break;
			case ITEMTYPE_EQU_ACC3:	byType = 8;	break;
			}
			nTmp2 = pChar->waEqu[byType];
			pChar->waEqu[byType] = nTmp;

			/* 攻撃力・守備力の計算 */
			RenewATDF (g_nMyCharID);
			pWndParent = (PWNDINFO)pWnd->pParent;
			pWndParent->dwTimeDrawStart = 0;
			pWndParent->nData1 = (int)pChar->wAT;
			pWndParent->nData2 = (int)pChar->wDF;
			pWndParent->dwData = (DWORD)pChar->wDFMagic;

			pChar->waEqu[byType] = nTmp2;
			RenewATDF (g_nMyCharID);
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcLEAVE_DisposeList											 */
/* 内容：預かり所の「手放す」の品の一覧を、手元の一覧から作り直す			 */
/*       （売る・捨てるの選択から戻る時。カーソルは選んでいた品に合わせる）	 */
/* 日付：2026/11/11															 */
/* ========================================================================= */
static void KeyProcLEAVE_DisposeList(void)
{
	PWNDINFO pWndTmp;

	g_nProcShopState = LEAVESTATE_ITEMSELECTDISPOSE;
	g_szLeaveResult[0] = 0;
	if ((g_pLeaveInfo == NULL) || (g_pLeaveInfo->byCount == 0)) {
		pWndTmp = MakeWindowLEAVE (4);
		g_WndInfo.Add (pWndTmp);
	} else {
		g_nLeaveListPos = g_nProcShopSelect;
		pWndTmp = MakeWindowLEAVE_ITEMGET ();
		g_WndInfo.Add (pWndTmp);
		MakeWindowITEMINFOList (pWndTmp);
	}
	g_dwActiveMsgID = pWndTmp->dwID;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：KeyProcLEAVE														 */
/* 内容：キー入力処理(預かり所)												 */
/* 日付：2003/11/06															 */
/* ========================================================================= */
void KeyProcLEAVE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		PWNDINFO pWndTmp = NULL, pWndNew = NULL;

		/* 並べ替え中に1つ選んでいたら、選んだのをやめるだけ */
		if ((g_nProcShopState == LEAVESTATE_ITEMSORTSWAP) && pWnd->dwData) {
			pWnd->dwData = 0;
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
			return;
		}

		switch (g_nProcShopState) {
		case LEAVESTATE_OPEN:
			EraseWindow (pWnd);

			pWndTmp = MakeWindowMSG ("＊｢ありがとうございました。またどうぞ。@2", TRUE);
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
			g_bDraw = TRUE;
			break;

		case LEAVESTATE_GOLD:
		case LEAVESTATE_GOLDGET:
			{
				int nNo = GetWindowID (g_dwMsgIDGold);
				if (nNo >= 0) {
					EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
				}
			}
		case LEAVESTATE_SELECT:
		case LEAVESTATE_SELECTGET:
		case LEAVESTATE_ITEM:
		case LEAVESTATE_ITEMSELECTGET:
		case LEAVESTATE_ITEMSORTSWAP:
		case LEAVESTATE_ITEMSELECTDISPOSE:
			EraseWindow (pWnd);

			pWndTmp = MakeWindowLEAVE (1);
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
			g_bDraw = TRUE;
			break;

		/* 手放す：売る・捨てるの選択 → 品の一覧へ戻る */
		case LEAVESTATE_DISPOSEMENU:
			EraseWindow (pWnd);
			KeyProcLEAVE_DisposeList ();
			break;

		/* 手放す：個数 → 売る・捨てるの選択へ戻る */
		case LEAVESTATE_DISPOSECOUNT:
			{
				BYTE byMode = pWnd->byData1;
				BOOL bSellShop = (pWnd->nType2 == 1);
				EraseWindow (pWnd);
				/* 店で買う個数の窓：買う品を選び直す前の画面（店の最初／売るだけの店の一覧）へ戻る */
				if (byMode == LEAVEDISPOSE_BUY) {
					PSHOPINFO pShop = &g_pMapInfo->pShopInfo[g_nProcShopID];
					g_bProcShopConfirm = FALSE;
					if (bSellShop) {
						pWndTmp = MakeWindowSHOP_BUY (SHOPMSG_CONTINUE);
						pWndTmp->nType = WNDTYPE_SHOPSELL;
						g_WndInfo.Add (pWndTmp);
						if (pShop->awItem[0] > 0) {
							PWNDINFO pWndItemInfo = MakeWindowITEMINFO (16 * 19, 16 * (pShop->byCountItem + 5));
							pWndTmp->pWndTmp = pWndItemInfo;
							pWndItemInfo->nData1 = pShop->awItem[0];
							g_WndInfo.Add (pWndItemInfo);
						}
					} else {
						pWndTmp = MakeWindowSHOP (g_nProcShopID, SHOPMSG_CONTINUE);
						g_WndInfo.Add (pWndTmp);
					}
					g_dwActiveMsgID = pWndTmp->dwID;
					g_bDraw = TRUE;
					break;
				}
				/* 引き取る個数の窓：引き取る品の一覧へ戻る（一覧を頼み直す。返ってきたら窓を作る） */
				if (byMode == LEAVEDISPOSE_TAKE) {
					g_nProcShopState = LEAVESTATE_ITEMSELECTGET;
					g_nLeaveListPos = g_nProcShopSelect;
					SAFE_DELETE (g_pLeaveInfo);
					SendCmdLEAVEITEMGET (-1);
					g_bEnableMove = FALSE;
					break;
				}
				pWndTmp = MakeWindowLEAVE_DISPOSEMENU ();
				pWndTmp->nData1 = (byMode == LEAVEDISPOSE_SELL) ? 0 : 1;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;
				g_bDraw = TRUE;
			}
			break;
		}

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		PWNDINFO pWndTmp = NULL;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;
		int i;
		BOOL bItemInfo = FALSE;

		switch (g_nProcShopState) {
		/* 最初 */
		case LEAVESTATE_OPEN:
			switch (pWnd->nData1) {
			case 0:		/* 預ける */
				EraseWindow (pWnd);
				pWndTmp = MakeWindowLEAVE_SELECT (0);
				break;

			case 1:		/* 引き取る */
				EraseWindow (pWnd);
				pWndTmp = MakeWindowLEAVE_SELECT (1);
				g_nProcShopState = LEAVESTATE_SELECTGET;
				break;

			case 2:		/* 手放す（引き取らずに売る・捨てる） */
				EraseWindow (pWnd);
				/* 引き取る時と同じ一覧を頼む。返ってきたら RecvDataProcLEAVEITEMGET が窓を作る */
				g_nProcShopState = LEAVESTATE_ITEMSELECTDISPOSE;
				g_szLeaveResult[0] = 0;
				g_wLeaveDisposeItem = 0;
				g_nLeaveListPos = -1;
				SAFE_DELETE (g_pLeaveInfo);
				SendCmdLEAVEITEMGET (-1);
				g_bEnableMove = FALSE;
				break;

			case 3:		/* 並べ替え */
				EraseWindow (pWnd);
				pWndTmp = MakeWindowSORTMENU (SORTITEMTARGET_LEAVE);
				break;

			default:	/* やめる */
				EraseWindow (pWnd);
				pWndTmp = MakeWindowMSG ("＊｢ありがとうございました。またどうぞ。@2", TRUE);
				break;
			}
			break;

		/* どちらを預けるか選択 */
		case LEAVESTATE_SELECT:
			switch (pWnd->nData1) {
			case 0:		/* もちもの */
				if (GetItemCount (g_nMyCharID) == 0) {
					pWndTmp = MakeWindowLEAVE (7);
					break;
				}
				pWndTmp = MakeWindowLEAVE_ITEM ();
				/* 一覧の横にカーソルのアイテムの詳細を出す（一覧を登録した後で付ける） */
				bItemInfo = TRUE;
				break;

			case 1:		/* お金 */
				if (pChar->dwGold == 0) {
					pWndTmp = MakeWindowLEAVE (8);
					break;
				}
				pWndTmp = MakeWindowGOLD ();
				g_WndInfo.Add (pWndTmp);
				pWndTmp = MakeWindowLEAVE_GOLD (0);
				break;

			default:	/* やめる */
				pWndTmp = MakeWindowLEAVE (1);
				break;
			}
			EraseWindow (pWnd);
			break;

		/* どちらを引き取るか選択 */
		case LEAVESTATE_SELECTGET:
			switch (pWnd->nData1) {
			case 0:		/* もちもの */
				if (GetItemCount (g_nMyCharID) == MAX_MYITEM) {
					pWndTmp = MakeWindowLEAVE (9);
					break;
				}
				g_nProcShopState = LEAVESTATE_ITEMSELECTGET;
				SAFE_DELETE (g_pLeaveInfo);
				SendCmdLEAVEITEMGET (-1);
				g_bEnableMove = FALSE;
				break;

			case 1:		/* お金 */
				/* これ以上持てない？ */
				if (pChar->dwGold > 999999) {
					pWndTmp = MakeWindowLEAVE (9);
					break;
				}
				g_nProcShopState = LEAVESTATE_GOLDGET;
				SendCmdLEAVEGOLDGET (-1);
				g_bEnableMove = FALSE;
				break;

			default:	/* やめる */
				pWndTmp = MakeWindowLEAVE (1);
				break;
			}
			EraseWindow (pWnd);
			break;

		case LEAVESTATE_ITEM:
			/* 装備中？ */
			for (i = 0; i < 10; i ++) {
				if (pChar->waEqu[i] == pWnd->byData1 + pWnd->nData1) {
					break;
				}
			}
			if (i < 10) {
				pWndTmp = MakeWindowLEAVE (2);

			} else {
				/* 預かり所がいっぱい・依頼の品は断られるので、サーバーの返事を待ってから返事を出す */
				SendCmdLEAVEITEM (pWnd->byData1 + pWnd->nData1);
				g_nProcShopState = LEAVESTATE_ITEMPUTWAIT;
				g_bEnableMove = FALSE;
			}
			EraseWindow (pWnd);
			break;

		/* 並べ替え：1回目で選び、2回目で入れ替える（窓は閉じない） */
		case LEAVESTATE_ITEMSORTSWAP:
			if (g_pLeaveInfo == NULL) {
				break;
			}
			{
				int nNo = pWnd->nData1 + pWnd->byData1;
				if (nNo >= g_pLeaveInfo->byCount) {
					break;
				}
				if (pWnd->dwData == 0) {
					pWnd->dwData = 1 + nNo;
				} else {
					int nNo1 = (int)pWnd->dwData - 1;
					pWnd->dwData = 0;
					if (nNo1 != nNo) {
						SendCmdSORTITEM (SORTITEMTARGET_LEAVE, SORTITEMMODE_SWAP, (BYTE)nNo1, (BYTE)nNo);
					}
				}
			}
			break;

		/* 手放す：品を選んだ → 売る・捨てるの選択へ */
		case LEAVESTATE_ITEMSELECTDISPOSE:
			if (g_pLeaveInfo == NULL) {
				break;
			}
			{
				int nNo = pWnd->nData1 + pWnd->byData1;
				if ((nNo >= g_pLeaveInfo->byCount) || (nNo >= MAX_LEAVEITEM) ||
						!ItemIDValid (g_pLeaveInfo->waItem[nNo])) {
					break;
				}
				EraseWindow (pWnd);
				/* 捨てられない品は売るのも捨てるのもだめ */
				if (g_aItemInfo[g_pLeaveInfo->waItem[nNo]]->byFlg & ITEMFLG_DROP) {
					pWndTmp = MakeWindowLEAVE (12);
					break;
				}
				g_nProcShopSelect = nNo;
				pWndTmp = MakeWindowLEAVE_DISPOSEMENU ();
			}
			break;

		/* 手放す：売る・捨てるを選んだ → 個数へ */
		case LEAVESTATE_DISPOSEMENU:
			if (g_pLeaveInfo == NULL) {
				break;
			}
			{
				PITEMINFO pItem = g_aItemInfo[g_pLeaveInfo->waItem[g_nProcShopSelect]];
				switch (pWnd->nData1) {
				case 0:		/* 売る */
					/* 値打ちの無い品は売れない（灰色の時は何もしない） */
					if (ItemGoldOf (g_pLeaveInfo->waItem[g_nProcShopSelect]) == 0) {
						break;
					}
					EraseWindow (pWnd);
					/* もうお金を持てない？ */
					if (pChar->dwGold + max (ItemGoldOf (g_pLeaveInfo->waItem[g_nProcShopSelect]) / 4, (DWORD)1) > 999999) {
						pWndTmp = MakeWindowLEAVE (9);
						break;
					}
					pWndTmp = MakeWindowLEAVE_DISPOSECOUNT (LEAVEDISPOSE_SELL);
					break;

				case 1:		/* 捨てる */
					EraseWindow (pWnd);
					pWndTmp = MakeWindowLEAVE_DISPOSECOUNT (LEAVEDISPOSE_DROP);
					break;

				default:	/* やめる：品の一覧へ戻る */
					EraseWindow (pWnd);
					KeyProcLEAVE_DisposeList ();
					break;
				}
			}
			break;

		/* 手放す：個数を決めた → サーバーへ頼む。結果は預かり所の一覧で返ってくる */
		case LEAVESTATE_DISPOSECOUNT:
			if (((g_pLeaveInfo == NULL) && (pWnd->byData1 != LEAVEDISPOSE_BUY)) || (pWnd->nData1 <= 0)) {
				break;
			}
			/* 店で買う個数を決めた → 合計金額の入った確認窓へ */
			if (pWnd->byData1 == LEAVEDISPOSE_BUY) {
				int nCount = pWnd->nData1;
				BOOL bSellShop = (pWnd->nType2 == 1);
				EraseWindow (pWnd);
				g_nProcShopState = SHOPMSG_BUY;
				ShopMakeBuyConfirm (&g_pMapInfo->pShopInfo[g_nProcShopID], g_nProcShopSelect, nCount, bSellShop, pChar);
				g_bDraw = TRUE;
				break;
			}
			/* 引き取る個数を決めた → 個数を付けて頼む（結果は手持ちの更新で返る） */
			if (pWnd->byData1 == LEAVEDISPOSE_TAKE) {
				SendCmdLEAVEITEMTAKE ((DWORD)g_nProcShopSelect, pWnd->nData1);
				EraseWindow (pWnd);
				g_nProcShopState = LEAVESTATE_ITEMSELECTGET;
				SAFE_DELETE (g_pLeaveInfo);
				pWndTmp = MakeWindowLEAVE (1);
				break;
			}
			{
				WORD wItem = g_pLeaveInfo->waItem[g_nProcShopSelect];
				int nBefore = 0;
				for (i = 0; (i < g_pLeaveInfo->byCount) && (i < MAX_LEAVEITEM); i ++) {
					if (g_pLeaveInfo->waItem[i] == wItem) {
						nBefore += g_pLeaveInfo->byItemCount[i];
					}
				}
				g_wLeaveDisposeItem = wItem;
				g_nLeaveDisposeBefore = nBefore;
				g_byLeaveDisposeMode = pWnd->byData1;
				g_nLeaveListPos = g_nProcShopSelect;
				SendCmdLEAVEITEMDISPOSE (pWnd->byData1, (BYTE)g_nProcShopSelect, (BYTE)pWnd->nData1, wItem);

				EraseWindow (pWnd);
				g_nProcShopState = LEAVESTATE_ITEMSELECTDISPOSE;
				SAFE_DELETE (g_pLeaveInfo);
				g_bEnableMove = FALSE;
			}
			break;

		case LEAVESTATE_ITEMSELECTGET:
			if (g_pLeaveInfo == NULL) {
				break;
			}
			{
				int nNo = pWnd->nData1 + pWnd->byData1;
				if ((nNo < 0) || (nNo >= g_pLeaveInfo->byCount) || (nNo >= MAX_LEAVEITEM) ||
						!ItemIDValid (g_pLeaveInfo->waItem[nNo])) {
					break;
				}
				/* 受け取れる数：大事な物は大事な物の欄、他は手持ちの空き枠 */
				int nSpace = (g_aItemInfo[g_pLeaveInfo->waItem[nNo]]->byFlg & ITEMFLG_IMPORTANT) ?
						(MAX_IMPORTANT - GetImportantCount (g_nMyCharID)) : (MAX_MYITEM - GetItemCount (g_nMyCharID));
				int nMax = min ((int)g_pLeaveInfo->byItemCount[nNo], nSpace);

				if (nMax <= 0) {
					EraseWindow (pWnd);
					pWndTmp = MakeWindowLEAVE (5);

				} else if (nMax == 1) {
					/* 1個だけ：従来どおりすぐ引き取る */
					SendCmdLEAVEITEMGET (nNo);
					EraseWindow (pWnd);
					pWndTmp = MakeWindowLEAVE (1);

				} else {
					/* 2個以上：個数を聞く（手放す時と同じ窓） */
					EraseWindow (pWnd);
					g_nProcShopSelect = nNo;
					pWndTmp = MakeWindowLEAVE_DISPOSECOUNT (LEAVEDISPOSE_TAKE);
				}
			}
			break;

		/* 預ける金額設定 */
		case LEAVESTATE_GOLD:
			i = GetWindowID (g_dwMsgIDGold);
			if (i >= 0) {
				EraseWindow ((PWNDINFO)g_WndInfo[i]);
			}
			SendCmdLEAVEGOLD ((DWORD)pWnd->nData1);
			EraseWindow (pWnd);
			pWndTmp = MakeWindowLEAVE (1);
			break;

		/* 引き取る金額設定 */
		case LEAVESTATE_GOLDGET:
			i = GetWindowID (g_dwMsgIDGold);
			if (i >= 0) {
				EraseWindow ((PWNDINFO)g_WndInfo[i]);
			}
			SendCmdLEAVEGOLDGET ((DWORD)pWnd->nData1);
			EraseWindow (pWnd);
			pWndTmp = MakeWindowLEAVE (1);
			break;
		}

		if (pWndTmp) {
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
			if (bItemInfo) {
				MakeWindowITEMINFOList (pWndTmp);
			}
		}

	} else if ((byEvent == KEY_DOWN) && (g_bEnableMove) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		/* 手放す個数？（↑↓で1個ずつ・1と最大でひと回り、←→で10個ずつ） */
		if (g_nProcShopState == LEAVESTATE_DISPOSECOUNT) {
			int nMax = max (pWnd->nData2, 1);
			if (byCode == VK_UP) {
				pWnd->nData1 = (pWnd->nData1 >= nMax) ? 1 : pWnd->nData1 + 1;
				bMove = TRUE;
			} else if (byCode == VK_DOWN) {
				pWnd->nData1 = (pWnd->nData1 <= 1) ? nMax : pWnd->nData1 - 1;
				bMove = TRUE;
			} else if (byCode == VK_RIGHT) {
				pWnd->nData1 = min (pWnd->nData1 + 10, nMax);
				bMove = TRUE;
			} else if (byCode == VK_LEFT) {
				pWnd->nData1 = max (pWnd->nData1 - 10, 1);
				bMove = TRUE;
			}

		/* 預ける金額設定？ */
		} else if ((g_nProcShopState == LEAVESTATE_GOLD) ||
			(g_nProcShopState == LEAVESTATE_GOLDGET)) {
			if (byCode == VK_UP) {
				int nTmp = 1, nTmpGold;
				char szTmp[7], szTmp2[2];
				nTmpGold = pWnd->nData1;
				if (nTmpGold >= 1000000) {
					nTmpGold -= 1000000;
				}
				wsprintf (szTmp, "%06d", nTmpGold);
				szTmp2[0] = szTmp[pWnd->byData1];
				szTmp2[1] = 0;
				for (int i = 0; i < 5 - pWnd->byData1; i ++) {
					nTmp *= 10;
				}
				if (atoi (szTmp2) + 1 >= 10) {
					nTmp -= ((atoi (szTmp2) + 1) * nTmp);
				}
				pWnd->nData1 += nTmp;
				if (g_nProcShopState == LEAVESTATE_GOLD) {
					pWnd->nData1 = min (pWnd->nData1, (int)pChar->dwGold);
				} else {
					pWnd->nData1 = min (pWnd->nData1, (int)g_pLeaveInfo->dwGold);
					if (pWnd->nData1 + (int)pChar->dwGold > 999999) {
						pWnd->nData1 = 999999 - pChar->dwGold;
					}
				}
				bMove = TRUE;
				pWnd->byAnime = 0;

			} else if (byCode == VK_DOWN) {
				int nTmp = 1, nTmpGold;
				char szTmp[7], szTmp2[2];
				nTmpGold = pWnd->nData1;
				if (nTmpGold >= 1000000) {
					nTmpGold -= 1000000;
				}
				wsprintf (szTmp, "%06d", nTmpGold);
				szTmp2[0] = szTmp[pWnd->byData1];
				szTmp2[1] = 0;
				for (int i = 0; i < 5 - pWnd->byData1; i ++) {
					nTmp *= 10;
				}
				if (atoi (szTmp2) - 1 < 0) {
					nTmp += ((atoi (szTmp2) - 1) * nTmp * 10);
				}
				pWnd->nData1 -= nTmp;
				if (g_nProcShopState == LEAVESTATE_GOLD) {
					pWnd->nData1 = min (pWnd->nData1, (int)pChar->dwGold);
				} else {
					pWnd->nData1 = min (pWnd->nData1, (int)g_pLeaveInfo->dwGold);
					if (pWnd->nData1 + (int)pChar->dwGold >= 999999) {
						pWnd->nData1 = 999999 - pChar->dwGold;
					}
				}
				bMove = TRUE;
				pWnd->byAnime = 0;

			} else if ((byCode == VK_LEFT) && (pWnd->byData1 > 0)) {
				pWnd->byData1 --;
				bMove = TRUE;
				pWnd->byAnime = 1;

			} else if ((byCode == VK_RIGHT) && (pWnd->byData1 < 5)) {
				pWnd->byData1 ++;
				bMove = TRUE;
				pWnd->byAnime = 1;
			}

		} else {
			/* 引き取る・並べ替え・手放す・預ける一覧は10行ずつ見せ、上下に余白を残してスクロールする */
			int nListCount = -1;
			if ((g_nProcShopState == LEAVESTATE_ITEMSELECTGET) || (g_nProcShopState == LEAVESTATE_ITEMSORTSWAP) || (g_nProcShopState == LEAVESTATE_ITEMSELECTDISPOSE)) {
				nListCount = g_pLeaveInfo ? (int)g_pLeaveInfo->byCount : 0;
			} else if (g_nProcShopState == LEAVESTATE_ITEM) {
				nListCount = GetItemCount (g_nMyCharID);
			}

			if (nListCount >= 0) {
				if (ListScrollKey (pWnd, byCode, nListCount)) {
					bMove = TRUE;
					pWnd->byAnime = 1;
				}

			} else if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
				pWnd->nData1 --;
				bMove = TRUE;
				pWnd->byAnime = 1;

			} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
				pWnd->nData1 ++;
				bMove = TRUE;
				pWnd->byAnime = 1;

			} else if (byCode == VK_LEFT) {
				pWnd->nData1 = 0;
				bMove = TRUE;
				pWnd->byAnime = 1;

			} else if ((byCode == VK_RIGHT) && (pWnd->nData1 < pWnd->nData2 - 1)) {
				pWnd->nData1 = pWnd->nData2 - 1;
				bMove = TRUE;
				pWnd->byAnime = 1;
			}
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;

			/* アイテムの詳細を出し直す（アイテム一覧の時だけ付いている） */
			UpdateWindowITEMINFOList (pWnd);
		}

	} else if ((byEvent == KEY_UP) && (g_bEnableMove)) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDTRADE												 */
/* 内容：キー入力処理(取り引きコマンド)										 */
/* 日付：2003/11/16															 */
/* ========================================================================= */
void KeyProcCOMMANDTRADE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;
		PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;

		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		SendCmdTRADE (g_aUseCharInfo[pWnd->nData1]->dwTblID, CMDTRADE_IN);

		/* コマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		g_bEnableMove = FALSE;

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcTRADE														 */
/* 内容：キー入力処理(取り引き)												 */
/* 日付：2003/11/16															 */
/* ========================================================================= */
void KeyProcTRADE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	/* 取り引き終了 */
	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		/* 取り引き終了 */
		SendCmdTRADE (g_pTradeInfo->dwTblID, CMDTRADE_OUT);
		EraseWindow (pWnd);
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;
		PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;

		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		/* 決定 */
		if (pWnd->nData1 == 0) {
			if (g_pTradeInfo->byMode1 == 0) {
				g_pTradeInfo->byMode1 = 1;
			} else {
				g_pTradeInfo->byMode1 = 0;
			}
			SendCmdTRADEINFO ();

		/* 金額設定 */
		} else if (pWnd->nData1 == 1) {
			PWNDINFO pWndNew = MakeWindowTRADEGOLD ();
			pWndNew->pParent = pWnd;
			pWnd->pChild = pWndNew;
			pWndNew->nData1 = g_pTradeInfo->dwGold1;
			g_WndInfo.Add (pWndNew);
			g_dwActiveMsgID = pWndNew->dwID;

		/* アイテム追加 */
		} else if (pWnd->nData1 >= 2) {
			if (GetItemCount (g_nMyCharID) >= 1) {
				PWNDINFO pWndNew = MakeWindowTRADEITEM ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcTRADEITEM													 */
/* 内容：キー入力処理(取り引き：アイテム選択)								 */
/* 日付：2003/11/16															 */
/* ========================================================================= */
void KeyProcTRADEITEM(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		EraseWindow (pWnd);
		g_bDraw = TRUE;

		PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;
		if ((pWndParent->nData1 < pWndParent->nData2 - 1) ||
			(((pWndParent->nData1 == pWndParent->nData2 - 1) && (pWndParent->nData2 == MAX_MYITEM + 2)))) {
			int i;
			for (i = pWndParent->nData1 - 2; i < MAX_MYITEM - 1; i ++) {
				g_pTradeInfo->waItem1[i] = g_pTradeInfo->waItem1[i + 1];
			}
			g_pTradeInfo->waItem1[i] = 0xFFFF;
			if (pWndParent->nData2 < MAX_MYITEM + 2) {
				pWndParent->nData2 --;
			}
			SendCmdTRADEINFO ();
		}

	} else if ((byEvent == KEY_UP) && (byCode == 'A')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;
		PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

		int i, j, nSel = pWnd->byData1 + pWnd->nData1;				/* 選んだ品の番号（スクロール分を足す） */
		for (i = 0; i < MAX_MYITEM; i ++) {
			if (g_pTradeInfo->waItem1[i] == nSel) {
				break;
			}
		}
		if (i == MAX_MYITEM) {
			/* 装備しているかチェック */
			for (j = 0; j < 10; j ++) {
				if (pChar->waEqu[j] == nSel) {
					break;
				}
			}
			if (j == 10) {
				g_pTradeInfo->waItem1[pWndParent->nData1 - 2] = nSel;
				if (pWndParent->nData1 == pWndParent->nData2 - 1) {
					if (pWndParent->nData2 < MAX_MYITEM + 2) {
						pWndParent->nData2 ++;
					}
				}
			}
		}

		SendCmdTRADEINFO ();
		EraseWindow (pWnd);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		/* 手持ちは10行ずつ見せ、上下に余白を残してスクロールする */
		if (ListScrollKey (pWnd, byCode, GetItemCount (g_nMyCharID))) {
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcTRADEGOLD													 */
/* 内容：キー入力処理(取り引き：金額設定)									 */
/* 日付：2004/01/03															 */
/* ========================================================================= */
void KeyProcTRADEGOLD(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		EraseWindow (pWnd);
		g_bDraw = TRUE;

	} else if ((byEvent == KEY_UP) && (byCode == 'A')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;
		g_pTradeInfo->dwGold1 = (DWORD)pWnd->nData1;
		g_pTradeInfo->dwGold1 = min (g_pTradeInfo->dwGold1, pChar->dwGold);

		SendCmdTRADEINFO ();
		EraseWindow (pWnd);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if (byCode == VK_UP) {
			int nTmp = 1, nTmpGold;
			char szTmp[7], szTmp2[2];
			nTmpGold = pWnd->nData1;
			if (nTmpGold >= 1000000) {
				nTmpGold -= 1000000;
			}
			wsprintf (szTmp, "%06d", nTmpGold);
			szTmp2[0] = szTmp[pWnd->byData1];
			szTmp2[1] = 0;
			for (int i = 0; i < 5 - pWnd->byData1; i ++) {
				nTmp *= 10;
			}
			if (atoi (szTmp2) + 1 >= 10) {
				nTmp -= ((atoi (szTmp2) + 1) * nTmp);
			}
			pWnd->nData1 += nTmp;
			bMove = TRUE;
			pWnd->byAnime = 0;

		} else if (byCode == VK_DOWN) {
			int nTmp = 1, nTmpGold;
			char szTmp[7], szTmp2[2];
			nTmpGold = pWnd->nData1;
			if (nTmpGold >= 1000000) {
				nTmpGold -= 1000000;
			}
			wsprintf (szTmp, "%06d", nTmpGold);
			szTmp2[0] = szTmp[pWnd->byData1];
			szTmp2[1] = 0;
			for (int i = 0; i < 5 - pWnd->byData1; i ++) {
				nTmp *= 10;
			}
			if (atoi (szTmp2) - 1 < 0) {
				nTmp += ((atoi (szTmp2) - 1) * nTmp * 10);
			}
			pWnd->nData1 -= nTmp;
			bMove = TRUE;
			pWnd->byAnime = 0;

		} else if ((byCode == VK_LEFT) && (pWnd->byData1 > 0)) {
			pWnd->byData1 --;
			bMove = TRUE;
			pWnd->byAnime = 1;

		} else if ((byCode == VK_RIGHT) && (pWnd->byData1 < 5)) {
			pWnd->byData1 ++;
			bMove = TRUE;
			pWnd->byAnime = 1;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBGAME_BOMBSET											 */
/* 内容：キー入力処理(サブゲーム：爆弾ゲーム設定)							 */
/* 日付：2003/12/20															 */
/* ========================================================================= */
void KeyProcSUBGAME_BOMBSET(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;
		if (g_pSubGameInfoPlay == NULL) {
			return;
		}
		PSUBGAMECLIENT_BOMBINFO pInfo = (PSUBGAMECLIENT_BOMBINFO)g_pSubGameInfoPlay->pInfo;

		switch (pWnd->nData1) {
		case 0:		/* 試合開始 */
			if (pInfo->byFlgGameNow) {
				break;
			}
			SendCmdSubBOMBINFO ();
			SendCmdSubBOMBSTART ();
			EraseWindow (pWnd);
			break;

		case 1:		/* 制限時間 */
			if (pInfo->byFlgGameNow) {
				break;
			}
			if (pInfo->byGameTime == 240) {
				pInfo->byGameTime = 0;
				break;
			}
			pInfo->byGameTime += 30;
			break;

		case 2:		/* 設置数 */
			if (pInfo->byFlgGameNow) {
				break;
			}
			pInfo->byMaxBomb ++;
			if (pInfo->byMaxBomb > 5) {
				pInfo->byMaxBomb = 1;
			}
			break;

		case 3:		/* 火力 */
			if (pInfo->byFlgGameNow) {
				break;
			}
			pInfo->byMaxFire ++;
			if (pInfo->byMaxFire == 1) {
				pInfo->byMaxFire = 3;
			} else if (pInfo->byMaxFire > 10) {
				pInfo->byMaxFire = 0;
			}
			break;

		case 4:		/* 壊れる壁 */
			if (pInfo->byFlgGameNow) {
				break;
			}
			pInfo->byFlgUseBlock = 1 - pInfo->byFlgUseBlock;
			SendCmdSubBOMBINFO ();
			break;

		case 5:		/* アイテム */
			if (pInfo->byFlgGameNow) {
				break;
			}
			pInfo->byFlgUseItem = 1 - pInfo->byFlgUseItem;
			break;

		case 6:		/* 途中参加 */
			if (pInfo->byFlgGameNow) {
				break;
			}
			pInfo->byFlgProgress = 1 - pInfo->byFlgProgress;
			break;

		case 7:		/* 試合中止 */
			if (!pInfo->byFlgGameNow) {
				break;
			}
			SendCmdSubBOMBSTOP ();
			EraseWindow (pWnd);
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSPEECHEDIT												 */
/* 内容：キー入力処理(自己紹介設定)											 */
/* 日付：2003/09/26															 */
/* ========================================================================= */
void KeyProcSPEECHEDIT(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == VK_ESCAPE)) {
		EraseWindow (pWnd);
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCHGPASSWORD												 */
/* 内容：キー入力処理(パスワードの変更)										 */
/* 日付：2004/02/01															 */
/* ========================================================================= */
void KeyProcCHGPASSWORD(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == VK_ESCAPE)) {
		EraseWindow (pWnd);
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDPARTY												 */
/* 内容：キー入力処理(仲間ウィンドウ)										 */
/* 日付：2004/05/30															 */
/* ========================================================================= */
void KeyProcCOMMANDPARTY(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;

		switch (pWnd->nData1) {
		/* 仲間に誘う */
		case 0:
			{
				int i;
				DWORD dwX = pChar->dwX + anPosAddTblX[pChar->byDirection],
					  dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];
				for (i = 0; i < g_aCharInfo.GetSize (); i ++) {
					PCHARINFO pCharTmp = g_aCharInfo[i];
					/* 目の前にいる？ */
					if ((dwX == pCharTmp->dwX) && (dwY == pCharTmp->dwY)) {
						if (pCharTmp->byNpcType == 0) {
							if (pCharTmp != pChar) {
								break;
							}
						}
					}
				}
				if (i < g_aCharInfo.GetSize ()) {
					PWNDINFO pWndNew = MakeWindowCOMMANDPARTYCHAR ();
					pWndNew->pParent = pWnd;
					pWnd->pChild = pWndNew;
					g_WndInfo.Add (pWndNew);
					g_dwActiveMsgID = pWndNew->dwID;
					break;
				}
			}
			break;

		/* 抜ける */
		case 1:
			SendCMDPARTY (CMDPARTY_BREAK, pChar->dwTblID, 0);
			EraseWindow ((PWNDINFO)g_WndInfo[GetWindowID (g_dwMsgIDCommand)]);
			break;

		/* 分配方法 */
		case 2:
			SendCMDPARTY (CMDPARTY_GOLD, pChar->dwTblID, 0);
			EraseWindow ((PWNDINFO)g_WndInfo[GetWindowID (g_dwMsgIDCommand)]);
			break;

		/* 解散 */
		case 3:
			{
				char szTmp[128];
				PWNDINFO pWndTmp = NULL, pWndTmp2 = NULL;
				/* 確認ウィンドウ作成 */
				pWndTmp = MakeWindowCONF (16 * 20, 16 * 10, IDCONFIRMTYPE_BREAKUP);
				pWndTmp->nData1 = 1;
				pWndTmp->pParent = pWnd;
				pWnd->pChild = pWndTmp;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;

				wsprintf (szTmp, "パーティを解散しますか？@2");
				pWndTmp2 = MakeWindowMSG (szTmp, FALSE);
				pWndTmp2->pParent = pWndTmp;
				pWndTmp->pChild = pWndTmp2;
				g_WndInfo.Add (pWndTmp2);
			}
			break;

		/* 傭兵と別れる(傭兵がいる時だけ出る) */
		case 4:
			{
				PWNDINFO pWndTmp = NULL, pWndTmp2 = NULL;
				pWndTmp = MakeWindowCONF (16 * 20, 16 * 10, IDCONFIRMTYPE_MERCOUT);
				pWndTmp->nData1 = 1;
				pWndTmp->pParent = pWnd;
				pWnd->pChild = pWndTmp;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;

				pWndTmp2 = MakeWindowMSG ("傭兵と別れますか？@1（持たせた道具は返してもらえます）@2", FALSE);
				pWndTmp2->pParent = pWndTmp;
				pWndTmp->pChild = pWndTmp2;
				g_WndInfo.Add (pWndTmp2);
			}
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcTargetChar											 */
/* 内容：キー入力処理(話す・誘う相手選択)											 */
/* 日付：2004/05/30															 */
/* ========================================================================= */
void KeyProcTargetChar(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		if (pWnd->nType == WNDTYPE_COMMANDTALK) {
			ConfirmTalkTarget (pWnd);
			return;
		}
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;
		PWNDINFO pWndParent = (PWNDINFO)pWnd->pParent;

		SendCMDPARTY (CMDPARTY_JOIN, g_aUseCharInfo[pWnd->nData1]->dwTblID, 0);

		/* コマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：StartPosConfirmEnd												 */
/* 内容：復活位置の「はい・いいえ」を選んだ後の処理							 */
/*		 はい：記録してセリフの続き（「復活位置が記録されました。」など）へ	 */
/*		 いいえ：記録せず、続きを「記録しませんでした」に差し替える			 */
/* ========================================================================= */
void StartPosConfirmEnd(PWNDINFO pWnd, BOOL bYes)
{
	PWNDINFO pWndMsg = (PWNDINFO)pWnd->pParent;
	int nPos = pWnd->nData2;

	/* 町転送の行き先がいっぱいで、新しい町なら、忘れる町を選んでもらう */
	if (bYes && pWndMsg && TownWarpNeedForget ((DWORD)((nPos >> 16) & 0xFF))) {
		PWNDINFO pWndForget;

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);
		pWndForget = MakeWindowTOWNWARP (TOWNWARPWND_FORGET);
		pWndForget->dwData = (DWORD)nPos;
		/* メッセージ欄の左上に出す */
		pWndForget->nX = pWndMsg->nX + 16;
		pWndForget->nY = max (0, pWndMsg->nY - pWndForget->nCy - 8);
		pWndForget->pParent = pWndMsg;
		pWndMsg->pChild = pWndForget;
		g_WndInfo.Add (pWndForget);
		g_dwActiveMsgID = pWndForget->dwID;
		g_bDraw = TRUE;
		return;
	}

	EraseWindow (pWnd);
	StartPosFinish (pWndMsg, bYes, nPos, -1);
}

/* ========================================================================= */
/* 関数名：StartPosFinish													 */
/* 内容：復活位置を記録する（bYes）・しないを決めて、セリフの続きを流す		 */
/*		 nForgetMapID：町転送の行き先から忘れる町（-1 なら指定なし）		 */
/* ========================================================================= */
void StartPosFinish(PWNDINFO pWndMsg, BOOL bYes, int nPos, int nForgetMapID)
{
	if (bYes) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		SendCmdSETSTARTPOS ((BYTE)((nPos >> 16) & 0xFF), (BYTE)((nPos >> 8) & 0xFF), (BYTE)(nPos & 0xFF), nForgetMapID);

	} else {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		if (pWndMsg && pWndMsg->pszMsg) {
			/* 問いかけ（「@k」まで）は残して、続きだけ差し替える */
			static const char *pszNo = "@1@1復活位置はそのままにしました。@2";
			int nLenHead = pWndMsg->nData1 + 1;
			LPSTR pszNew = new char[nLenHead + strlen (pszNo) + 1];
			CopyMemory (pszNew, pWndMsg->pszMsg, nLenHead);
			strcpy (&pszNew[nLenHead], pszNo);
			SAFE_DELETE_ARRAY (pWndMsg->pszMsg);
			pWndMsg->pszMsg = pszNew;
		}
	}

	/* メッセージの続きを流す */
	if (pWndMsg) {
		pWndMsg->nData2 = 0;
		pWndMsg->dwTime = 0;		/* 1 文字ずつ流し直す */
		pWndMsg->dwTimeDrawStart = 0;
	}
	g_bDraw = TRUE;
}


/* ========================================================================= */
/* 関数名：KeyProcCONF														 */
/* 内容：キー入力処理(確認)													 */
/* 日付：2004/06/20															 */
/* ========================================================================= */
void KeyProcCONF(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	/* 復活位置の確認は専用の処理 */
	if (pWnd->nType2 == IDCONFIRMTYPE_STARTPOS) {
		if ((byEvent == KEY_UP) && ((byCode == 'A') || (byCode == 'B'))) {
			/* セリフを読み進める決定ボタンの連打で選ばれないよう、出た直後は受け付けない */
			PWNDINFO pWndMsg = (PWNDINFO)pWnd->pParent;
			if (pWndMsg && (timeGetTime () < pWndMsg->dwTime + 400)) {
				return;
			}
			StartPosConfirmEnd (pWnd, (byCode == 'A') && (pWnd->nData1 == 0));
			return;
		}
	}

	/* 番外編の「ダンジョンから抜けますか？」：答えをサーバーへ送る。はいなら抜け、いいえならそのまま残る */
	if (pWnd->nType2 == IDCONFIRMTYPE_DGLEAVE) {
		if ((byEvent == KEY_UP) && ((byCode == 'A') || (byCode == 'B'))) {
			BOOL bYes = (byCode == 'A') && (pWnd->nData1 == 0);

			/* 出た直後は決定ボタンの連打で選ばれないよう受け付けない */
			if (timeGetTime () < pWnd->dwData + 400) {
				return;
			}
			SendCmdDUNGEONSEL (bYes ? DUNGEONSEL_LEAVEYES : DUNGEONSEL_LEAVENO, 0);
			DXAudio.PlaySecoundary (&aSoundTbl[bYes ? SOUND_OK : SOUND_PUSH51_C]);
			EraseWindow (pWnd);
			g_bDraw = TRUE;
			return;
		}
	}

	/* 土地取りすごろくの「買いますか？」：答えをサーバーへ送る（はいなら買い、いいえならやめる。
	   制限時間内に答えないとサーバーが「やめる」にして、次の状態の通知でこの窓は閉じる） */
	if (pWnd->nType2 == IDCONFIRMTYPE_LANDBUY) {
		if ((byEvent == KEY_UP) && ((byCode == 'A') || (byCode == 'B'))) {
			BOOL bYes = (byCode == 'A') && (pWnd->nData1 == 0);

			/* 出た直後は決定ボタンの連打で選ばれないよう受け付けない */
			if (timeGetTime () < pWnd->dwData + 400) {
				return;
			}
			SendCmdSubSUGOROKULANDBUY (bYes);
			DXAudio.PlaySecoundary (&aSoundTbl[bYes ? SOUND_OK : SOUND_PUSH51_C]);
			EraseWindow (pWnd);
			g_bDraw = TRUE;
			return;
		}
	}

	/* 会話データの「はい・いいえ」：答えをサーバーへ送り、会話の窓は閉じる（いいえの返事は新しい台詞として届く）。
	   キーボードは決定（A）・キャンセル（B）、スマホは仮想パッドの同じボタン。キャンセルはいいえ */
	if (pWnd->nType2 == IDCONFIRMTYPE_TALKASK) {
		if ((byEvent == KEY_UP) && ((byCode == 'A') || (byCode == 'B'))) {
			PWNDINFO pWndMsg = (PWNDINFO)pWnd->pParent;
			DWORD dwNpcTblID = pWnd->dwData;
			BOOL bYes = (byCode == 'A') && (pWnd->nData1 == 0);

			/* セリフを読み進める決定ボタンの連打で選ばれないよう、出た直後は受け付けない */
			if (pWndMsg && (timeGetTime () < pWndMsg->dwTime + 400)) {
				return;
			}
			SendCmdTALKANSWER (dwNpcTblID, bYes);
			DXAudio.PlaySecoundary (&aSoundTbl[bYes ? SOUND_OK : SOUND_PUSH51_C]);
			EraseWindow (pWnd);
			if (pWndMsg) {
				/* 会話の窓は台詞の最後まで出ているので、待ちを解いて閉じさせる */
				pWndMsg->nData2 = 0;
				pWndMsg->dwTime = 0;
				pWndMsg->dwTimeDrawStart = 0;
			}
			g_bDraw = TRUE;
			return;
		}
	}

	/* 会話データの項目メニュー：A で選んだ番号（0 始まり）をサーバーへ送る。最後の項目（やめる）と B は何も送らず閉じるだけ。
	   上下は項目の端で止まる（キーボード・スマホの仮想パッドとも同じ A/B/上/下） */
	if (pWnd->nType2 == IDCONFIRMTYPE_TALKMENU) {
		if ((byEvent == KEY_UP) && ((byCode == 'A') || (byCode == 'B'))) {
			PWNDINFO pWndMsg = (PWNDINFO)pWnd->pParent;
			DWORD dwNpcTblID = pWnd->dwData;
			int nNo = pWnd->nData1;
			BOOL bSelect = (byCode == 'A') && (nNo < pWnd->nData2 - 1);	/* 最後の項目は「やめる」 */

			/* セリフを読み進める決定ボタンの連打で選ばれないよう、出た直後は受け付けない */
			if (pWndMsg && (timeGetTime () < pWndMsg->dwTime + 400)) {
				return;
			}
			if (bSelect) {
				SendCmdTALKANSWERNo (dwNpcTblID, (BYTE)nNo);
			}
			DXAudio.PlaySecoundary (&aSoundTbl[bSelect ? SOUND_OK : SOUND_PUSH51_C]);
			EraseWindow (pWnd);
			if (pWndMsg) {
				/* 会話の窓は台詞の最後まで出ているので、待ちを解いて閉じさせる */
				pWndMsg->nData2 = 0;
				pWndMsg->dwTime = 0;
				pWndMsg->dwTimeDrawStart = 0;
			}
			g_bDraw = TRUE;
			return;
		}
		if ((byEvent == KEY_DOWN) && ((byCode == VK_UP) || (byCode == VK_DOWN)) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
			int nNew = pWnd->nData1 + ((byCode == VK_DOWN) ? 1 : -1);

			if ((nNew >= 0) && (nNew < pWnd->nData2)) {
				pWnd->nData1 = nNew;
				pWnd->dwTime = timeGetTime ();
				pWnd->byAnime = 1;
				pWnd->byRepeate ++;
				pWnd->dwTimeKey = timeGetTime ();
				pWnd->dwTimeDrawStart = 0;
				g_bDraw = TRUE;
			}
			return;
		}
		if (byEvent == KEY_UP) {
			pWnd->dwTimeKey = timeGetTime () - 250;
			pWnd->byRepeate = 0;
			g_bDraw = TRUE;
		}
		return;
	}

	/* ギルドの依頼の確認：はいならサーバーに頼む。質問の文は依頼の窓の詳細欄に出している */
	if ((pWnd->nType2 >= IDCONFIRMTYPE_QUESTACCEPT) && (pWnd->nType2 <= IDCONFIRMTYPE_STORYRESET)) {
		if ((byEvent == KEY_UP) && ((byCode == 'A') || (byCode == 'B'))) {
			PWNDINFO pWndList = (PWNDINFO)pWnd->pParent;
			BOOL bYes = (byCode == 'A') && (pWnd->nData1 == 0);

			if (bYes) {
				BYTE byType = QUESTCMD_ACCEPT;
				if (pWnd->nType2 == IDCONFIRMTYPE_QUESTCANCEL) {
					byType = QUESTCMD_CANCEL;
				} else if (pWnd->nType2 == IDCONFIRMTYPE_QUESTHANDIN) {
					byType = QUESTCMD_HANDIN;
				} else if (pWnd->nType2 == IDCONFIRMTYPE_STORYRESET) {
					byType = QUESTCMD_STORYRESET;
				}
				SendCmdQUEST (byType, (WORD)pWnd->dwData, g_dwQuestGuildTblID);
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
			} else {
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
			}
			if (bYes) {
				/* 返事（ありがとう！など）が届くまで、依頼の説明を出さずに待つ
				   （一瞬だけ説明が見えてから返事に変わっていた） */
				_snprintf (g_szQuestMsg, sizeof (g_szQuestMsg) - 1, "……");
				g_szQuestMsg[sizeof (g_szQuestMsg) - 1] = 0;
			} else {
				g_szQuestMsg[0] = 0;
			}
			EraseWindow (pWnd);
			if (pWndList) {
				pWndList->dwTimeDrawStart = 0;
			}
			g_bDraw = TRUE;
			return;
		}
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		switch (pWnd->nType2) {
		case IDCONFIRMTYPE_PARTYJOIN:	/* 仲間に入る確認 */

			SendCMDPARTY (CMDPARTY_JOINNO, (DWORD)pWnd->nData2, 0);
			EraseWindow (pWnd);
			break;

		case IDCONFIRMTYPE_GRPCHANGE:	/* 着せ替え確認 */
		case IDCONFIRMTYPE_DROP:		/* 捨てる確認 */
			EraseWindow (pWnd);
			break;

		default:
			EraseWindow (pWnd);
			break;
		}
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A')) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

		switch (pWnd->nData1) {
		case 0:	/* はい */
			{
				char szTmp[128];
				PWNDINFO pWndTmp = NULL;
				PITEMINFO pItem = g_aItemInfo[pChar->waItem[pWnd->byData1]];

				ZeroMemory (szTmp, sizeof (szTmp));
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);

				switch (pWnd->nType2) {
				case IDCONFIRMTYPE_DROP:		/* 捨てる確認 */
					EraseWindow ((PWNDINFO)g_WndInfo[GetWindowID (g_dwMsgIDCommand)]);

					wsprintf (szTmp, "%sは%sを捨てました。@2", pChar->szName, ItemNameOf (pChar->waItem[pWnd->byData1]));
					SendCmdDROPITEM (pWnd->byData1, 0, pChar->waItem[pWnd->byData1]);

					pWndTmp = MakeWindowMSG (szTmp, FALSE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					break;

				case IDCONFIRMTYPE_GRPCHANGE:	/* 着せ替え確認 */
					SendCmdCHGCHARGRP ((DWORD)pWnd->nData2);
					{
						/* Sキーで話した時はコマンドウィンドウが無いので確認ウィンドウだけ閉じる */
						int nNoCommand = GetWindowID (g_dwMsgIDCommand);
						if (nNoCommand >= 0) {
							EraseWindow ((PWNDINFO)g_WndInfo[nNoCommand]);
						} else {
							EraseWindow (pWnd);
						}
					}
					break;

				case IDCONFIRMTYPE_PARTYJOIN:	/* 仲間に入る確認 */
					SendCMDPARTY (CMDPARTY_JOINOK, (DWORD)pWnd->nData2, 0);
					EraseWindow (pWnd);
					break;

				case IDCONFIRMTYPE_BREAKUP:		/* パーティ解散 */
					SendCMDPARTY (CMDPARTY_BREAKUP, pChar->dwTblID, 0);
					EraseWindow ((PWNDINFO)g_WndInfo[GetWindowID (g_dwMsgIDCommand)]);
					break;

				case IDCONFIRMTYPE_MERCOUT:		/* 傭兵と別れる */
					SendCMDPARTY (CMDPARTY_MERCOUT, pChar->dwTblID, 0);
					EraseWindow ((PWNDINFO)g_WndInfo[GetWindowID (g_dwMsgIDCommand)]);
					break;

				case IDCONFIRMTYPE_BREAKSUGOROKU:	/* すごろくを抜ける */
					{
						PSUBSTATUS_SUGOROKU pSubStatus = (PSUBSTATUS_SUGOROKU)pChar->abySubStatus;

						SendCmdSubSUGOROKUQUIT ();
						pSubStatus->byState = SUBGAME_SUGOROKU_STATE_IDLE;
						EraseWindow ((PWNDINFO)pWnd->pParent);
					}
					break;

				default:
					EraseWindow (pWnd);
					break;
				}
			}
			break;

		case 1:	/* いいえ */
			{
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

				switch (pWnd->nType2) {
				case IDCONFIRMTYPE_PARTYJOIN:	/* 仲間に入る確認 */
					SendCMDPARTY (CMDPARTY_JOINNO, (DWORD)pWnd->nData2, 0);
					EraseWindow (pWnd);
					break;

				case IDCONFIRMTYPE_GRPCHANGE:	/* 着せ替え確認 */
				case IDCONFIRMTYPE_DROP:		/* 捨てる確認 */
				default:
					EraseWindow (pWnd);
					g_bDraw = TRUE;
					break;
				}
			}
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (!pWnd->nData1)) {
			pWnd->nData1 ++;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcJOB														 */
/* 内容：キー入力処理(冒険者登録所)											 */
/* 日付：2004/07/11															 */
/* ========================================================================= */
void KeyProcJOB(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		PWNDINFO pWndTmp = NULL, pWndNew = NULL;
		switch (g_nProcShopState) {
		case JOBSTATE_OPEN:			/* 選択メニュー */
			EraseWindow (pWnd);

			pWndTmp = MakeWindowMSG ("＊｢ご苦労様でした。よい旅を。@2", TRUE);
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
			g_bDraw = TRUE;
			break;

		case JOBSTATE_JOBSELECT:	/* 職業選択 */
			EraseWindow (pWnd);

			pWndTmp = MakeWindowJOB (1);
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
			g_bDraw = TRUE;
			break;
		}

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		PWNDINFO pWndTmp = NULL;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;

		switch (g_nProcShopState) {
		case JOBSTATE_OPEN:			/* 選択メニュー */
			switch (pWnd->nData1) {
			case 0:		/* 職業の変更 */
				EraseWindow (pWnd);
				pWndTmp = MakeWindowJOB_JOBSELECT ();
				break;

			default:	/* やめる */
				EraseWindow (pWnd);
				pWndTmp = MakeWindowMSG ("＊｢ご苦労様でした。お気をつけて。@2", TRUE);
				break;
			}
			break;

		case JOBSTATE_JOBSELECT:	/* 職業選択 */
			SendCMDJOBCHG ((BYTE)(pWnd->nData1));
			EraseWindow (pWnd);
			pWndTmp = MakeWindowJOB (2);
			break;
		}

		if (pWndTmp) {
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
		}

	} else if ((byEvent == KEY_DOWN) && (g_bEnableMove) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;
			pWnd->byAnime = 1;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;
			pWnd->byAnime = 1;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			pWnd->byData1 = 0;
			bMove = TRUE;
			pWnd->byAnime = 1;

		} else if ((byCode == VK_RIGHT) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
			pWnd->byAnime = 1;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if ((byEvent == KEY_UP) && (g_bEnableMove)) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDMAGIC												 */
/* 内容：キー入力処理(魔法コマンド)											 */
/* 日付：2004/07/12															 */
/* ========================================================================= */
void KeyProcCOMMANDMAGIC(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		int			nData1;
		char		szTmp[128];
		PWNDINFO	pWndTmp;
		PCHARINFO	pChar;
		PMAGICINFO	pInfo;
		BOOL		bClose;

		bClose = TRUE;
		g_bDraw = TRUE;
		nData1 = pWnd->nData1;

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);

		pWndTmp = NULL;
		pChar = g_aCharInfo[g_nMyCharID];
		if (RejectTailingMagic (pChar)) {
			return;
		}
		pInfo = g_aMagicInfo[g_aMagicInfoWalk[nData1]];

		switch (pInfo->byTypeInfoID) {
		case MAGICUSETYPE_WALK:			/* 平常状態 */
		case MAGICUSETYPE_WALKBATTLE:	/* 平常状態と戦闘状態 */
			/* Manaチェック */
			if (pInfo->byType == MAGICTYPE_HPDOWNHPCOST) {
				if (pChar->wHP <= pInfo->wMana) {
					wsprintf (szTmp, "HPが足りません。@2");
					pWndTmp = MakeWindowMSG (szTmp, FALSE);
					SAFE_DELETE (g_pTargetSelectInfo);
				}
			} else if (pChar->wMana < pInfo->wMana) {
				wsprintf (szTmp, "Manaが足りません。@2");
				pWndTmp = MakeWindowMSG (szTmp, FALSE);
				SAFE_DELETE (g_pTargetSelectInfo);

			} else {
				/* 発動種別が「選択」？ */
				if ((pInfo->byTargetType == MAGICTARGETTYPE_SELECT) ||
					(pInfo->byTargetType == MAGICTARGETTYPE_SELECT2)) {
					BOOL bTmp;

					bTmp = TRUE;
					if (pInfo->byTargetType == MAGICTARGETTYPE_SELECT2) {
						bTmp = FALSE;
					}

					/* キャラ選択 */
					pWndTmp = MakeWindowBATTLE_TARGET (pInfo->byTargetArea, bTmp, pInfo->byTarget, IsMercMagic (pInfo));
					if (pWndTmp == NULL) {
						pWndTmp = MakeWindowMSG ("対象者がいません。@2", FALSE);
						break;
					}
					pWndTmp->pParent = pWnd;
					pWnd->pChild = pWndTmp;
					bClose = FALSE;
				/* 町転送で、選べる行き先が2つ以上 */
				} else if (IsTownWarpMagic ((BYTE)g_aMagicInfoWalk[nData1]) && (GetTownWarpSelectCount () >= 2)) {
					/* 行き先の選択（決まったら子ウィンドウ側で詠唱開始） */
					pWndTmp = MakeWindowTOWNWARP (TOWNWARPWND_USE);
					pWndTmp->pParent = pWnd;
					pWnd->pChild = pWndTmp;
					bClose = FALSE;
				} else {
					/* 詠唱開始 */
					g_byTownWarpSel = 0;
					g_byComSelectMagic = (BYTE)g_aMagicInfoWalk[nData1];
					ResetMagicCast (pChar, TRUE);
					SendCmdEFECTCHG (pInfo->byUserEfectID, TRUE);
				}
			}
			break;
		}

		if (bClose) {
			EraseWindow ((PWNDINFO)g_WndInfo[GetWindowID (g_dwMsgIDCommand)]);
		}

		if (pWndTmp) {
			g_bDraw = TRUE;
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcCOMMANDMAGICBATTLE										 */
/* 内容：キー入力処理(魔法コマンド(戦闘マップ))								 */
/* 日付：2004/09/25															 */
/* ========================================================================= */
void KeyProcCOMMANDMAGICBATTLE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_DOWN) && (byCode >= '1') && (byCode <= '5')) {
		/* 1〜5 キー：カーソルの特技をその枠に登録する（同じ特技が入っていれば外す） */
		if ((pWnd->nData1 >= 0) && (pWnd->nData1 < g_aMagicInfoBattle.GetSize ())) {
			RegisterMagicKey (byCode - '1', (BYTE)g_aMagicInfoBattle[pWnd->nData1]);
			pWnd->dwTimeDrawStart = 0;
		}

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		int			nData1;
		char		szTmp[128];
		PWNDINFO	pWndTmp;
		PCHARINFO	pChar;
		PMAGICINFO	pInfo;
		BOOL		bClose;

		bClose = TRUE;
		g_bDraw = TRUE;
		nData1 = pWnd->nData1;

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWndTmp = NULL;
		pChar = g_aCharInfo[g_nMyCharID];
		if (RejectTailingMagic (pChar)) {
			return;
		}
		pInfo = g_aMagicInfo[g_aMagicInfoBattle[nData1]];

		switch (pInfo->byTypeInfoID) {
		case MAGICUSETYPE_BATTLE:		/* 戦闘状態 */
		case MAGICUSETYPE_WALKBATTLE:	/* 平常状態と戦闘状態 */
			/* Manaチェック */
			if (pInfo->byType == MAGICTYPE_HPDOWNHPCOST) {
				if (pChar->wHP <= pInfo->wMana) {
					wsprintf (szTmp, "HPが足りません。@2");
					pWndTmp = MakeWindowMSG (szTmp, FALSE);
					SAFE_DELETE (g_pTargetSelectInfo);
				}
			} else if (pChar->wMana < pInfo->wMana) {
				wsprintf (szTmp, "Manaが足りません。@2");
				pWndTmp = MakeWindowMSG (szTmp, FALSE);
				SAFE_DELETE (g_pTargetSelectInfo);
				CancelTurnGage (pChar);

			} else {
				/* 発動種別が「選択」？ */
				if ((pInfo->byTargetType == MAGICTARGETTYPE_SELECT) ||
					(pInfo->byTargetType == MAGICTARGETTYPE_SELECT2)) {
					PWNDINFO pWndNew;
					BOOL bTmp;

					bTmp = TRUE;
					if (pInfo->byTargetType == MAGICTARGETTYPE_SELECT2) {
						bTmp = FALSE;
					}

					if (pWnd->pChild) {
						/* メッセージウィンドウを削除 */
						EraseWindow ((PWNDINFO)pWnd->pChild);
					}

					/* キャラ選択 */
                    // 弓の枠は特技の選択枠を作る前に消す。
                    if (GetBowWeapon(pChar)) CancelTurnGage(pChar);
					pWndNew = MakeWindowBATTLE_TARGET (pInfo->byTargetArea, bTmp, pInfo->byTarget, IsMercMagic (pInfo));
					if (pWndNew == NULL) {
						pWndTmp = MakeWindowMSG ("対象者がいません。@2", FALSE);
						break;
					}
					pWndNew->pParent = pWnd;
					pWnd->pChild = pWndNew;
					g_WndInfo.Add (pWndNew);
					g_dwActiveMsgID = pWndNew->dwID;
					bClose = FALSE;
					if (!GetBowWeapon(pChar)) CancelTurnGage (pChar);
				/* 町転送で、選べる行き先が2つ以上 */
				} else if (IsTownWarpMagic ((BYTE)g_aMagicInfoBattle[nData1]) && (GetTownWarpSelectCount () >= 2)) {
					if (pWnd->pChild) {
						/* メッセージウィンドウを削除 */
						EraseWindow ((PWNDINFO)pWnd->pChild);
					}
					CancelTurnGage (pChar);
					/* 行き先の選択（決まったら子ウィンドウ側で詠唱開始） */
					pWndTmp = MakeWindowTOWNWARP (TOWNWARPWND_USE);
					pWndTmp->pParent = pWnd;
					pWnd->pChild = pWndTmp;
					bClose = FALSE;
				/* その他 */
				} else {
					/* 詠唱開始 */
					g_byTownWarpSel = 0;
					g_byComSelectMagic = (BYTE)g_aMagicInfoBattle[nData1];
					ResetMagicCast (pChar, TRUE);
					SendCmdEFECTCHG (pInfo->byUserEfectID, TRUE);
				}
			}
			break;
		}

		if (bClose && g_dwMsgIDCommand) {
			EraseWindow ((PWNDINFO)g_WndInfo[GetWindowID (g_dwMsgIDCommand)]);
			g_dwMsgIDCommand = 0;
		}

		if (pWndTmp) {
			g_bDraw = TRUE;
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_SELECTTEAM											 */
/* 内容：キー入力処理(戦場ゲーム：チーム選択)								 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void KeyProcSUBWAR_SELECTTEAM(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO	pChar;

		pChar = g_aCharInfo[g_nMyCharID];
		g_bDraw = TRUE;

		SendCmdSubWARSELECTTEAM ((BYTE)pWnd->nData1);

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_WAIT												 */
/* 内容：キー入力処理(戦場ゲーム：他のプレイヤー待ち)						 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void KeyProcSUBWAR_WAIT(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO	pChar;

		pChar = g_aCharInfo[g_nMyCharID];
		g_bDraw = TRUE;

		switch (pWnd->nData1) {
		case 0:
			SendCmdSubWARQUIT ();
			break;
		}

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_SELECTRULE											 */
/* 内容：キー入力処理(戦場ゲーム：ルール選択)								 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void KeyProcSUBWAR_SELECTRULE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO	pChar;

		pChar = g_aCharInfo[g_nMyCharID];
		g_bDraw = TRUE;

		SendCmdSubWARSELECTRULE ((BYTE)pWnd->nData1);

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_SELECTJOB											 */
/* 内容：キー入力処理(戦場ゲーム：職業選択)									 */
/* 日付：2004/08/10															 */
/* ========================================================================= */
void KeyProcSUBWAR_SELECTJOB(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO	pChar;

		pChar = g_aCharInfo[g_nMyCharID];
		g_bDraw = TRUE;

		SendCmdSubWARSELECTJOB ((BYTE)pWnd->nData1);

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_SELECTTURN											 */
/* 内容：キー入力処理(戦場ゲーム：行動順序)									 */
/* 日付：2004/08/11															 */
/* ========================================================================= */
void KeyProcSUBWAR_SELECTTURN(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO	pChar;

		pChar = g_aCharInfo[g_nMyCharID];
		g_bDraw = TRUE;

		SendCmdSubWARSELECTTURN ((BYTE)pWnd->nData1);

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < g_pWarSelectTurn->byCount - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = g_pWarSelectTurn->byCount - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN												 */
/* 内容：キー入力処理(戦場ゲーム：行動選択)									 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		PSUBSTATUS_WAR pSubStatus;
		PWNDINFO pWndNew;
		BYTE byData;

		pChar = g_aCharInfo[g_nMyCharID];
		pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

		pWndNew = NULL;
		g_bDraw = TRUE;

		switch (pWnd->nData1) {
		case 0:			/* 移動 */
			/* もう歩けない？ */
			if (g_pWarInfo->byMove == 0) {
				break;
			}
			pWndNew = MakeWindowSUBWAR_TURN_MOVE ();
			pWndNew->pParent = pWnd;
			pWnd->pChild = pWndNew;
			g_WndInfo.Add (pWndNew);
			g_dwActiveMsgID = pWndNew->dwID;
			break;

		case 1:			/* 攻撃 */
			/* もう歩けない？ */
			if (g_pWarInfo->byMove == 0) {
				break;
			}
			pWndNew = MakeWindowSUBWAR_TURN_ATACK ();
			pWndNew->pParent = pWnd;
			pWnd->pChild = pWndNew;
			g_WndInfo.Add (pWndNew);
			g_dwActiveMsgID = pWndNew->dwID;
			break;

		case 2:			/* 魔法 */
			if (g_pWarInfo->byMove == 0) {
				break;
			}
			/* 魔法使い？ */
			if (pSubStatus->byJob == SUBGAME_WAR_JOB_WITCH) {
				pWndNew = MakeWindowSUBWAR_TURN_MAGIC_WITCH ();

			/* 僧侶？ */
			} else if (pSubStatus->byJob == SUBGAME_WAR_JOB_PRIEST) {
				pWndNew = MakeWindowSUBWAR_TURN_MAGIC_PRIEST ();
			}
			if (pWndNew) {
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
			}
			break;

		case 3:			/* 待機 */
			byData = 0;
			/* 歩いていない？ */
			if (g_pWarInfo->byMove == 2) {
				byData = 1;
			}
			SendCmdSubWARCOMMAND (CMDSUBWAR_WAIT, byData);
			EraseWindow (pWnd);
			break;
		}

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_MOVE											 */
/* 内容：キー入力処理(戦場ゲーム：行動(移動))								 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_MOVE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		BOOL bResult;
		PCHARINFO	pChar;
		PSUBSTATUS_WAR pSubStatus;

		pChar = g_aCharInfo[g_nMyCharID];
		pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

		g_bDraw = TRUE;

		/* 移動先にイベントがあるかチェック */
		bResult = CheckBlockEventFront (pChar, pChar->dwX, pChar->dwY, pWnd->nData1);
		/* 橋の上から横へ落ちる・橋の下から橋の端へ出る？ */
		if (IsBridgeMoveBlock (pChar, (BYTE)pWnd->nData1)) {
			bResult = TRUE;
		}
		if (bResult == FALSE) {
			/* イベントが無い時だけ移動させる */
			pChar->byDirection = (BYTE)pWnd->nData1;
			SendCmdCHARPOS (pChar->byDirection, FALSE);
		}

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_ATACK											 */
/* 内容：キー入力処理(戦場ゲーム：行動(攻撃))								 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_ATACK(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		PSUBSTATUS_WAR pSubStatus;
		int nTmp;

		pChar = g_aCharInfo[g_nMyCharID];
		pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

		g_bDraw = TRUE;

		nTmp = CheckCharBlockPC (
						pChar->dwX + anPosAddTblX[pWnd->nData1],
						pChar->dwY + anPosAddTblY[pWnd->nData1]);

		if (nTmp >= 0) {
			SendCmdSubWARCOMMAND (CMDSUBWAR_ATACK, (BYTE)pWnd->nData1);
			pSubStatus->byState = SUBGAME_WAR_STATE_WAIT;
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
			EraseWindow ((PWNDINFO)pWnd->pParent);
		}


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_DIFENCE_FIGHTER								 */
/* 内容：キー入力処理(戦場ゲーム：行動(防御：戦士))							 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_DIFENCE_FIGHTER(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		PSUBSTATUS_WAR pSubStatus;
		BYTE byData;

		pChar = g_aCharInfo[g_nMyCharID];
		pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

		g_bDraw = TRUE;
		byData = SUBGAME_WAR_DIFENCE_NORMAL;

		switch (pWnd->nData1) {
		case 0:			/* 通常防御 */
			byData = SUBGAME_WAR_DIFENCE_NORMAL;
			break;
		case 1:			/* 見切り */
			byData = SUBGAME_WAR_DIFENCE_AVOID;
			break;
		}
		SendCmdSubWARCOMMAND (CMDSUBWAR_DIFENCE, byData);
		pSubStatus->byState = SUBGAME_WAR_STATE_WAIT;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_DIFENCE_MARTIAL								 */
/* 内容：キー入力処理(戦場ゲーム：行動(防御：武道家))						 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_DIFENCE_MARTIAL(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		PSUBSTATUS_WAR pSubStatus;
		BYTE byData;

		pChar = g_aCharInfo[g_nMyCharID];
		pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

		g_bDraw = TRUE;
		byData = SUBGAME_WAR_DIFENCE_NORMAL;

		switch (pWnd->nData1) {
		case 0:			/* 通常防御 */
			byData = SUBGAME_WAR_DIFENCE_NORMAL;
			break;
		case 1:			/* 受け身 */
			byData = SUBGAME_WAR_DIFENCE_PASSIVE;
			break;
		case 2:			/* カウンター */
			byData = SUBGAME_WAR_DIFENCE_COUNTER;
			break;
		}
		SendCmdSubWARCOMMAND (CMDSUBWAR_DIFENCE, byData);
		pSubStatus->byState = SUBGAME_WAR_STATE_WAIT;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_DIFENCE_WITCH									 */
/* 内容：キー入力処理(戦場ゲーム：行動(防御：魔法使い))						 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_DIFENCE_WITCH(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		PSUBSTATUS_WAR pSubStatus;
		BYTE byData;

		pChar = g_aCharInfo[g_nMyCharID];
		pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

		g_bDraw = TRUE;
		byData = SUBGAME_WAR_DIFENCE_NORMAL;

		switch (pWnd->nData1) {
		case 0:			/* 通常防御 */
			byData = SUBGAME_WAR_DIFENCE_NORMAL;
			break;
		}
		SendCmdSubWARCOMMAND (CMDSUBWAR_DIFENCE, byData);
		pSubStatus->byState = SUBGAME_WAR_STATE_WAIT;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_DIFENCE_PRIEST								 */
/* 内容：キー入力処理(戦場ゲーム：行動(防御：僧侶))							 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_DIFENCE_PRIEST(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		PSUBSTATUS_WAR pSubStatus;
		BYTE byData;

		pChar = g_aCharInfo[g_nMyCharID];
		pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

		g_bDraw = TRUE;
		byData = SUBGAME_WAR_DIFENCE_NORMAL;

		switch (pWnd->nData1) {
		case 0:			/* 通常防御 */
			byData = SUBGAME_WAR_DIFENCE_NORMAL;
			break;
		}
		SendCmdSubWARCOMMAND (CMDSUBWAR_DIFENCE, byData);
		pSubStatus->byState = SUBGAME_WAR_STATE_WAIT;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_DIFENCE_WITCH2								 */
/* 内容：キー入力処理(戦場ゲーム：行動(魔法防御：魔法使い))					 */
/* 日付：2004/08/13															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_DIFENCE_WITCH2(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		PSUBSTATUS_WAR pSubStatus;
		BYTE byData;

		pChar = g_aCharInfo[g_nMyCharID];
		pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

		g_bDraw = TRUE;
		byData = SUBGAME_WAR_DIFENCE_NORMAL;

		switch (pWnd->nData1) {
		case 0:			/* 魔法跳ね返し */
			byData = SUBGAME_WAR_DIFENCE_MAGICCOUNTER;
			break;
		}
		SendCmdSubWARCOMMAND (CMDSUBWAR_DIFENCE, byData);
		pSubStatus->byState = SUBGAME_WAR_STATE_WAIT;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_MAGIC_WITCH									 */
/* 内容：キー入力処理(戦場ゲーム：行動(魔法：魔法使い))						 */
/* 日付：2004/08/15															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_MAGIC_WITCH(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	PCHARINFO pChar;
	PSUBSTATUS_WAR pSubStatus;
	DWORD dwTime = 250;

	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	pChar = g_aCharInfo[g_nMyCharID];
	pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

	/* 一覧待ち？ */
	if (pSubStatus->byState == SUBGAME_WAR_STATE_WAITMAGICINFO) {
		return;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		BYTE byData;

		g_bDraw = TRUE;
		byData = SUBGAME_WAR_DIFENCE_NORMAL;

		switch (pWnd->nData1) {
		case 0:			/* 炎 */
			byData = SUBGAME_WAR_MAGIC_FIRE;
			break;
		}
		SendCmdSubWARCOMMAND (CMDSUBWAR_MAGIC_TARGET, byData);
		pSubStatus->byState = SUBGAME_WAR_STATE_WAITMAGICINFO;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_MAGIC_TARGET									 */
/* 内容：キー入力処理(戦場ゲーム：行動(魔法対象者選択))						 */
/* 日付：2004/08/15															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_MAGIC_TARGET(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		PSUBSTATUS_WAR pSubStatus;

		pChar = g_aCharInfo[g_nMyCharID];
		pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

		g_bDraw = TRUE;

		SendCmdSubWARUSEMAGIC (g_pWarMagicTarget->byMagic, g_pWarMagicTarget->abyNo[pWnd->nData1]);
		pSubStatus->byState = SUBGAME_WAR_STATE_WAIT;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow ((PWNDINFO)((PWNDINFO)pWnd->pParent)->pParent);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBWAR_TURN_MAGIC_PRIEST									 */
/* 内容：キー入力処理(戦場ゲーム：行動(魔法：僧侶))							 */
/* 日付：2004/08/15															 */
/* ========================================================================= */
void KeyProcSUBWAR_TURN_MAGIC_PRIEST(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	PCHARINFO pChar;
	PSUBSTATUS_WAR pSubStatus;
	DWORD dwTime = 250;

	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	pChar = g_aCharInfo[g_nMyCharID];
	pSubStatus = (PSUBSTATUS_WAR)pChar->abySubStatus;

	/* 一覧待ち？ */
	if (pSubStatus->byState == SUBGAME_WAR_STATE_WAITMAGICINFO) {
		return;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		BYTE byData;

		g_bDraw = TRUE;
		byData = SUBGAME_WAR_DIFENCE_NORMAL;

		switch (pWnd->nData1) {
		case 0:			/* 回復 */
			byData = SUBGAME_WAR_MAGIC_QURE;
			break;
		case 1:			/* 蘇生 */
			byData = SUBGAME_WAR_MAGIC_RESUSCITATION;
			break;
		}
		SendCmdSubWARCOMMAND (CMDSUBWAR_MAGIC_TARGET, byData);
		pSubStatus->byState = SUBGAME_WAR_STATE_WAITMAGICINFO;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);


	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：ShotTurnGage													 */
/* 内容：ゲージが1周以上溜まっていれば殴る(満タン直後ならジャスト、		 */
/*		 それより前なら早撃ち)。殴ったら TRUE								 */
/* ========================================================================= */
/* 内部キー A/B は実キー X/Z。ロック中は溜まった X だけを発射に渡す。 */
static BOOL HandleBowLockKey(PCHARINFO pChar, BYTE byCode)
{
    if (!GetBowWeapon(pChar) || !pChar->dwAtackTblID || pChar->dwAtackTblID == (DWORD)-1 ||
        (byCode != 'A' && byCode != 'C')) return FALSE;
    if (byCode == 'A') ShotTurnGage(pChar);
    return TRUE;
}

static BOOL ShotTurnGage(PCHARINFO pChar)
{
    if (GetBowWeapon(pChar)) UpdateBowTurnGage(pChar);
	if ((pChar->dwTimeTurnLV == 0) || (pChar->byTurnLV < TURNGAGE_LAP)) {
		return FALSE;
	}
	/* 構えたまま殴った：殴ると構えは解ける(サーバーも解く)ので、こちらも解く。
	   解かないと次のゲージが止まったままになり、Z を離した瞬間に満タンになっていた。
	   Z を押したままなら、また GUARD_HOLDTIME たってから構え直す */
	if (g_bGuard) {
		GuardEnd ();
		m_dwTimeZDown = timeGetTime ();
	}
	if (IsTurnGageJust (pChar)) {
		/* ジャスト：満タン直後に押した(会心が出やすく、外れない) */
		SendCmdREQ_ATTACK (pChar->dwAtackTblID, ATACKRATE_JUST);
	} else {
		/* 早撃ち：攻撃要求(威力は溜まりきった周の数×20%) */
		SendCmdREQ_ATTACK (pChar->dwAtackTblID, (BYTE)(pChar->byTurnLV / TURNGAGE_LAP * TURNGAGE_LAP));
	}
	/* 連続攻撃：次のゲージを溜め始める */
	ContinueTurnGage (pChar);
	return TRUE;
}


/* ========================================================================= */
/* 関数名：KeyProcBATTLE_COMMAND											 */
/* 内容：キー入力処理(戦闘：コマンド)										 */
/* 日付：2004/10/31															 */
/* ========================================================================= */
void KeyProcBATTLE_COMMAND(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	int nTmp;
	PCHARINFO pChar;
	DWORD dwTime = 250;

	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}
	pChar = g_aCharInfo[g_nMyCharID];

	if ((byEvent == KEY_UP) && ((byCode == 'B') ||
        (byCode == VK_ESCAPE && GetBowWeapon(g_aCharInfo[g_nMyCharID])))) {
        PCHARINFO bowChar = g_aCharInfo[g_nMyCharID];
        if (GetBowWeapon(bowChar)) {
            CancelTurnGage(bowChar);
        }
		int nNo = GetWindowID (g_dwMsgIDCommand);
		EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
		g_bDraw = TRUE;
		g_dwMsgIDCommand = 0;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		/* 連続攻撃中なら、コマンドを閉じてもゲージはそのまま続ける */

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove) &&
				(pWnd->nData1 == 0) && ShotTurnGage (pChar)) {
		/* 「攻撃」：連続攻撃中でゲージが1周以上溜まっていれば、相手を選び直さずにそのまま殴る
		   (攻撃音とかぶるので決定音は鳴らさない) */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
		g_bDraw = TRUE;
		g_dwMsgIDCommand = 0;

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		switch (pWnd->nData1) {
		/* 攻撃 */
		case 0:
			{
				int nResult, nLen;
				ARRAYUSECHARINFO aUseCharInfoTmp;
//				PUSECHARINFO pUseCharInfo;

				int nArea = GetBowWeapon(pChar) ? -1 : 3;

				nResult = GetUseCharInfo (nArea, pChar, FALSE, MAGICTARGET_NPC, FALSE, aUseCharInfoTmp, nLen);
				if (nResult == 0) {
					DeleteUseCharInfo (&aUseCharInfoTmp);
					break;
				}
#if 0
				if (nResult == 1) {
					pUseCharInfo = aUseCharInfoTmp[0];
					StartTurnGage (pChar, pUseCharInfo->dwTblID);
					DeleteUseCharInfo (&aUseCharInfoTmp);

					int nNo = GetWindowID (g_dwMsgIDCommand);
					EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
					g_bDraw = TRUE;
					g_dwMsgIDCommand = 0;
					break;
				}
#endif
				DeleteUseCharInfo (&aUseCharInfoTmp);
				PWNDINFO pWndNew = MakeWindowBATTLE_TARGET (nArea, FALSE, MAGICTARGET_NPC, FALSE);
				if (pWndNew == NULL) {
					break;
				}
				pWndNew->pParent	= pWnd;
				pWnd->pChild		= pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
				g_bDraw = TRUE;
			}
			break;

		/* 特技 */
		case 1:
			{
				if (pChar->dwTimeTurnMagicLV) {
					break;
				}
				if (g_aMagicInfoBattle.GetSize () == 0) {
					PWNDINFO pWndTmp;
					pWndTmp = MakeWindowMSG ("現在使える特技はありません。@2", FALSE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					CancelTurnGage (pChar);
					break;
				}

				PWNDINFO pWndNew = MakeWindowCOMMANDMAGICBATTLE ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
				g_bDraw = TRUE;
			}
			break;

		/* 道具 */
		case 2:
			{
				if (GetItemCount (g_nMyCharID) == 0) {
					PWNDINFO pWndTmp;
					pWndTmp = MakeWindowMSG ("何も持っていません。@2", FALSE);
					g_WndInfo.Add (pWndTmp);
					g_dwActiveMsgID = pWndTmp->dwID;
					CancelTurnGage (pChar);
					break;
				}

				PWNDINFO pWndNew = MakeWindowCOMMANDITEMBATTLE ();
				pWndNew->pParent = pWnd;
				pWnd->pChild = pWndNew;
				g_WndInfo.Add (pWndNew);
				g_dwActiveMsgID = pWndNew->dwID;
				g_bDraw = TRUE;
			}
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 + 1 < 3)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = 2;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcBATTLE_TARGET												 */
/* 内容：キー入力処理(戦闘：ターゲット選択)									 */
/* 日付：2004/10/31															 */
/* ========================================================================= */
void KeyProcBATTLE_TARGET(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	PUSECHARINFO pInfo;
	PWNDINFO pWndTmp;
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && ((byCode == 'B') ||
        (byCode == VK_ESCAPE && GetBowWeapon(g_aCharInfo[g_nMyCharID])))) {
        PCHARINFO bowChar = g_aCharInfo[g_nMyCharID];
        if (GetBowWeapon(bowChar)) {
            CancelTurnGage(bowChar);
        }
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		SAFE_DELETE (g_pTargetSelectInfo);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		int nNo = GetWindowID (g_dwMsgIDCommand);

		pWndTmp = (PWNDINFO)pWnd->pParent;
		pChar = g_aCharInfo[g_nMyCharID];

		/* 親ウィンドウは戦闘コマンド？ */
		if (pWndTmp->nType == WNDTYPE_BATTLE_COMMAND) {
			/* 攻撃 */
			if (pWndTmp->nData1 == 0) {
				pInfo = g_aUseCharInfo[pWnd->nData1];
                if (GetBowWeapon(pChar)) {
                    int target = GetCharNo2(pInfo->dwTblID);
                    if (target < 0 || !IsBowAttackTarget(pChar, g_aCharInfo[target])) return;
                }
				StartTurnGage (pChar, pInfo->dwTblID);
				SendCmdTARGETCHAR (pInfo->dwTblID);
			}
		/* 親ウィンドウは魔法選択？ */
		} else if ((pWndTmp->nType == WNDTYPE_COMMANDMAGICBATTLE) ||
					(pWndTmp->nType == WNDTYPE_COMMANDMAGIC)) {
			PMAGICINFO pMagicInfo;

			if (RejectTailingMagic (pChar)) {
				return;
			}
			/* 詠唱開始 */
			g_byTownWarpSel = 0;
			switch (pWndTmp->nType) {
			case WNDTYPE_COMMANDMAGICBATTLE:
				g_byComSelectMagic = (BYTE)g_aMagicInfoBattle[pWndTmp->nData1];
				break;
			case WNDTYPE_COMMANDMAGIC:
				g_byComSelectMagic = (BYTE)g_aMagicInfoWalk[pWndTmp->nData1];
				break;
			}
			ResetMagicCast (pChar, TRUE);
			pMagicInfo = g_aMagicInfo[g_byComSelectMagic];
			SendCmdEFECTCHG (pMagicInfo->byUserEfectID, TRUE);
		}

		EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
		g_bDraw = TRUE;
		g_dwMsgIDCommand = 0;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 + 1 < pWnd->nData2)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pInfo = g_aUseCharInfo[pWnd->nData1];
            if (!g_pTargetSelectInfo) {
                g_pTargetSelectInfo = new TARGETSELECTINFO;
                ZeroMemory(g_pTargetSelectInfo, sizeof(TARGETSELECTINFO));
            }
			g_pTargetSelectInfo->dwTblID = pInfo->dwTblID;

			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：QuestConfirmOpen													 */
/* 内容：依頼の一覧の確認（受ける・取り消す・渡す・やり直す）を開く			 */
/*       確認の文は詳細欄に出す。いいえを先に選んでおく						 */
/* ========================================================================= */
static void QuestConfirmOpen(PWNDINFO pWnd, int nType, WORD wQuestID, const char *pszMsg)
{
	PWNDINFO pWndConf;

	_snprintf (g_szQuestMsg, sizeof (g_szQuestMsg) - 1, "%s", pszMsg);
	g_szQuestMsg[sizeof (g_szQuestMsg) - 1] = 0;

	pWndConf = MakeWindowCONF (pWnd->nX + pWnd->nCx - 16 * 7, pWnd->nY + 16, nType);
	pWndConf->nData1 = 1;
	pWndConf->dwData = wQuestID;
	pWndConf->pParent = pWnd;
	pWnd->pChild = pWndConf;
	g_WndInfo.Add (pWndConf);
	g_dwActiveMsgID = pWndConf->dwID;
	pWnd->dwTimeDrawStart = 0;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：QuestIntroEnd													 */
/* 内容：依頼の導入のお話の窓が閉じた時（最後まで読んだ時）、受けるかの確認を出す */
/*       途中でキャンセルした時は KeyProcMSG が先に閉じるので、ここへは来ない	 */
/* ========================================================================= */
void QuestIntroEnd(DWORD dwMsgID)
{
	PWNDINFO pWndList = QuestFindWindow (QUESTWND_LIST);
	char szTmp[MAX_QUESTNAME + 64];

	/* 達成のお礼を読み終わったら、依頼の一覧の窓も閉じる */
	if ((g_dwQuestDoneMsgID != 0) && (g_dwQuestDoneMsgID == dwMsgID)) {
		g_dwQuestDoneMsgID = 0;
		if (pWndList != NULL) {
			EraseWindow (pWndList);
			g_bDraw = TRUE;
		}
		return;
	}
	if ((g_dwQuestIntroMsgID == 0) || (g_dwQuestIntroMsgID != dwMsgID)) {
		return;
	}
	g_dwQuestIntroMsgID = 0;
	if ((pWndList == NULL) || (pWndList->pChild != NULL) || g_bQuestBook) {
		return;
	}
	for (int i = 0; i < g_nQuestListCount; i ++) {
		if ((g_aQuestList[i].wQuestID == g_wQuestIntroID) && (g_aQuestList[i].byMark == QUESTMARK_FREE)) {
			pWndList->nData1 = i;
			if (pWndList->nData1 < pWndList->nData2) {
				pWndList->nData2 = pWndList->nData1;
			} else if (pWndList->nData1 >= pWndList->nData2 + QUEST_LISTROWS) {
				pWndList->nData2 = pWndList->nData1 - QUEST_LISTROWS + 1;
			}
			_snprintf (szTmp, sizeof (szTmp) - 1, "「%s」を受けますか？", g_aQuestList[i].szName);
			szTmp[sizeof (szTmp) - 1] = 0;
			QuestConfirmOpen (pWndList, IDCONFIRMTYPE_QUESTACCEPT, g_aQuestList[i].wQuestID, szTmp);
			break;
		}
	}
}

/* ========================================================================= */
/* 関数名：KeyProcQUEST														 */
/* 内容：キー入力処理(ギルドの依頼：一覧・進み具合)							 */
/*		 一覧：決定で、印に合わせて「受ける」「取り消す」「渡す」の確認		 */
/*		 状態：上下で文を送る												 */
/* ========================================================================= */
void KeyProcQUEST(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (pWnd->nType2 == QUESTWND_STATE) && g_dwMsgIDCommand) {
		/* 目的の窓でXキー：コマンドごと閉じる（Zキーはコマンドに戻る） */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		}

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (pWnd->nType2 == QUESTWND_LIST)) {
		PQUESTLISTITEM pItem;
		int nType = 0;
		char szTmp[MAX_QUESTNAME + MAX_QUESTGOAL + 64];

		if ((pWnd->nData1 < 0) || (pWnd->nData1 >= g_nQuestListCount)) {
			return;
		}
		pItem = &g_aQuestList[pWnd->nData1];
		if (g_bQuestBook) {
			/* 思い出の本：選んだお話を最初からやり直すか確認（続きのお話があれば、いっしょに戻ることも伝える） */
			nType = IDCONFIRMTYPE_STORYRESET;
			if (pItem->szGoal[0]) {
				_snprintf (szTmp, sizeof (szTmp) - 1, "「%s」を最初からやり直しますか？\n%sもいっしょに最初に戻ります。", pItem->szName, pItem->szGoal);
			} else {
				_snprintf (szTmp, sizeof (szTmp) - 1, "「%s」を最初からやり直しますか？", pItem->szName);
			}
		} else switch (pItem->byMark) {
		case QUESTMARK_FREE:
			/* 導入のお話がある依頼は、まずサーバーに文を頼む（届いたらメッセージの窓で読ませ、読み終わったら確認を出す） */
			if (pItem->byIntro) {
				SendCmdQUEST (QUESTCMD_INTROREQ, pItem->wQuestID, g_dwQuestGuildTblID);
				DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
				return;
			}
			nType = IDCONFIRMTYPE_QUESTACCEPT;
			_snprintf (szTmp, sizeof (szTmp) - 1, "「%s」を受けますか？", pItem->szName);
			break;
		case QUESTMARK_MINE:
			nType = IDCONFIRMTYPE_QUESTCANCEL;
			_snprintf (szTmp, sizeof (szTmp) - 1, "「%s」を取り消しますか？（ばつはありません）", pItem->szName);
			break;
		case QUESTMARK_READY:
			nType = IDCONFIRMTYPE_QUESTHANDIN;
			_snprintf (szTmp, sizeof (szTmp) - 1, "「%s」が終わりました。報酬を受け取りますか？", pItem->szName);
			break;
		default:
			/* 受けられない：理由（あと○時間・別の依頼を受けている・仲間が別の依頼を受けている）はサーバーが知っているので、
			   受ける操作を送って、断りの返事（QUESTCMD_RESULT）を詳細欄に出してもらう。受けられる状態になっていた時は
			   そのまま受けてしまうので、サーバー側の「受けられない」の条件と一覧の鍵の条件は同じにしてある
			   （どちらも：別の依頼を受けている・仲間の依頼と食い違う・再受注の待ち） */
			SendCmdQUEST (QUESTCMD_ACCEPT, pItem->wQuestID, g_dwQuestGuildTblID);
			_snprintf (g_szQuestMsg, sizeof (g_szQuestMsg) - 1, "……");
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
			return;
		}
		szTmp[sizeof (szTmp) - 1] = 0;

		/* 確認（いいえを先に選んでおく） */
		QuestConfirmOpen (pWnd, nType, pItem->wQuestID, szTmp);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if (pWnd->nType2 == QUESTWND_LIST) {
			if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
				pWnd->nData1 --;
				if (pWnd->nData1 < pWnd->nData2) {
					pWnd->nData2 = pWnd->nData1;
				}
				bMove = TRUE;

			} else if ((byCode == VK_DOWN) && (pWnd->nData1 + 1 < g_nQuestListCount)) {
				pWnd->nData1 ++;
				if (pWnd->nData1 >= pWnd->nData2 + QUEST_LISTROWS) {
					pWnd->nData2 = pWnd->nData1 - QUEST_LISTROWS + 1;
				}
				bMove = TRUE;
			}
			if (bMove) {
				/* 選び直したら、お知らせは消して説明に戻す */
				g_szQuestMsg[0] = 0;
			}
		} else {
			/* 状態：1行ずつ送る（行数を超える分は描画側で止める） */
			if ((byCode == VK_UP) && (pWnd->nData2 > 0)) {
				pWnd->nData2 --;
				bMove = TRUE;
			} else if (byCode == VK_DOWN) {
				pWnd->nData2 ++;
				bMove = TRUE;
			}
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcTOWNWARP													 */

/* 内容：キー入力処理(町転送：行き先の選択)									 */
/* ========================================================================= */
void KeyProcTOWNWARP(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	/* 教会で記録する時の「どの町を忘れますか？」：決定で記録、キャンセルで記録しない */
	if ((pWnd->nType2 == TOWNWARPWND_FORGET) && (byEvent == KEY_UP) && ((byCode == 'A') || (byCode == 'B'))) {
		PWNDINFO pWndMsg = (PWNDINFO)pWnd->pParent;
		int nPos = (int)pWnd->dwData, nForget = -1;

		if ((byCode == 'A') && (pWnd->nData1 >= 0) && (pWnd->nData1 <= MAX_TOWNWARP)) {
			nForget = (int)g_TownWarpInfo.adwMapID[pWnd->nData1];
		}
		EraseWindow (pWnd);
		StartPosFinish (pWndMsg, (byCode == 'A'), nPos, nForget);
		return;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		/* この窓だけ閉じて、特技の一覧に戻る */
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar;
		PWNDINFO pWndTmp;
		PMAGICINFO pMagicInfo;
		int nNo = GetWindowID (g_dwMsgIDCommand);
		BOOL bStart = FALSE;

		pWndTmp = (PWNDINFO)pWnd->pParent;
		pChar = g_aCharInfo[g_nMyCharID];

		if (RejectTailingMagic (pChar)) {
			return;
		}
		/* 親ウィンドウは魔法選択？ */
		if (pWndTmp) {
			switch (pWndTmp->nType) {
			case WNDTYPE_COMMANDMAGICBATTLE:
				if ((pWndTmp->nData1 >= 0) && (pWndTmp->nData1 < g_aMagicInfoBattle.GetSize ())) {
					g_byComSelectMagic = (BYTE)g_aMagicInfoBattle[pWndTmp->nData1];
					bStart = TRUE;
				}
				break;
			case WNDTYPE_COMMANDMAGIC:
				if ((pWndTmp->nData1 >= 0) && (pWndTmp->nData1 < g_aMagicInfoWalk.GetSize ())) {
					g_byComSelectMagic = (BYTE)g_aMagicInfoWalk[pWndTmp->nData1];
					bStart = TRUE;
				}
				break;
			}
		}
		if (bStart) {
			/* 選んだ行き先で詠唱開始 */
			g_byTownWarpSel = (BYTE)pWnd->nData1;
			ResetMagicCast (pChar, TRUE);
			pMagicInfo = g_aMagicInfo[g_byComSelectMagic];
			SendCmdEFECTCHG (pMagicInfo->byUserEfectID, TRUE);
		}

		/* コマンドごと閉じる（この窓も親の窓も一緒に消える） */
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
		} else {
			EraseWindow (pWnd);
		}
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 + 1 < pWnd->nData2)) {
			pWnd->nData1 ++;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcDUNGEONSEL												 */
/* 内容：キー入力処理(番外編ダンジョン：入る姿の選択)						 */
/* ========================================================================= */
void KeyProcDUNGEONSEL(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		/* やめる（窓はサーバーからの閉じる通知でも消える） */
		SendCmdDUNGEONSEL (DUNGEONSEL_CANCEL, 0);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A')) {
		if ((pWnd->nData1 >= 0) && (pWnd->nData1 < pWnd->nData2)) {
			SendCmdDUNGEONSEL (DUNGEONSEL_PICK, (BYTE)pWnd->nData1);
			EraseWindow (pWnd);
			g_bDraw = TRUE;
			DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;
		} else if ((byCode == VK_DOWN) && (pWnd->nData1 + 1 < pWnd->nData2)) {
			pWnd->nData1 ++;
			bMove = TRUE;
		}
		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBSUGOROKU_JOINMODE										 */
/* 内容：キー入力処理(すごろく：参加モード選択)								 */
/* 日付：2004/12/23															 */
/* ========================================================================= */
void KeyProcSUBSUGOROKU_JOINMODE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		PSUBSTATUS_SUGOROKU pSubStatus = (PSUBSTATUS_SUGOROKU)pChar->abySubStatus;
		g_bDraw = TRUE;

		SendCmdSubSUGOROKUJOINMODE ((BYTE)pWnd->nData1);
		pSubStatus->byState = SUBGAME_SUGOROKU_STATE_IDLE;

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBSUGOROKU_COMMAND										 */
/* 内容：キー入力処理(すごろく：行動選択)									 */
/* 日付：2004/12/28															 */
/* ========================================================================= */
void KeyProcSUBSUGOROKU_COMMAND(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		PSUBSTATUS_SUGOROKU pSubStatus = (PSUBSTATUS_SUGOROKU)pChar->abySubStatus;
		g_bDraw = TRUE;

		switch (pWnd->nData1) {
		case 0:		/* サイコロを振る */
			SendCmdSubSUGOROKUDICE ();
			pSubStatus->byState = SUBGAME_SUGOROKU_STATE_IDLE;
			break;

		case 1:		/* すごろくから抜ける */
			{
				char szTmp[128];
				PWNDINFO pWndTmp = NULL, pWndTmp2 = NULL;
				/* 確認ウィンドウ作成 */
				pWndTmp = MakeWindowCONF (16 * 20, 16 * 10, IDCONFIRMTYPE_BREAKSUGOROKU);
				pWndTmp->nData1 = 1;
				pWndTmp->pParent = pWnd;
				pWnd->pChild = pWndTmp;
				g_WndInfo.Add (pWndTmp);
				g_dwActiveMsgID = pWndTmp->dwID;

				wsprintf (szTmp, "すごろくから抜けますか？@2");
				pWndTmp2 = MakeWindowMSG (szTmp, FALSE);
				pWndTmp2->pParent = pWndTmp;
				pWndTmp->pChild = pWndTmp2;
				g_WndInfo.Add (pWndTmp2);
			}
			break;
		}

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		EraseWindow (pWnd);

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcSUBSUGOROKU_IDLE											 */
/* 内容：キー入力処理(すごろく：平常状態)									 */
/* 日付：2004/12/25															 */
/* ========================================================================= */
void KeyProcSUBSUGOROKU_IDLE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		int nNo = GetWindowID (pWnd->dwID);
		EraseWindow (pWnd);
		g_bDraw = TRUE;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
		PSUBSTATUS_SUGOROKU pSubStatus = (PSUBSTATUS_SUGOROKU)pChar->abySubStatus;
		g_bDraw = TRUE;

		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);

		{
			char szTmp[128];
			PWNDINFO pWndTmp = NULL, pWndTmp2 = NULL;
			/* 確認ウィンドウ作成 */
			pWndTmp = MakeWindowCONF (16 * 20, 16 * 10, IDCONFIRMTYPE_BREAKSUGOROKU);
			pWndTmp->nData1 = 1;
			pWndTmp->pParent = pWnd;
			pWnd->pChild = pWndTmp;
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;

			wsprintf (szTmp, "すごろくから抜けますか？@2");
			pWndTmp2 = MakeWindowMSG (szTmp, FALSE);
			pWndTmp2->pParent = pWndTmp;
			pWndTmp->pChild = pWndTmp2;
			g_WndInfo.Add (pWndTmp2);
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = pWnd->nData2 - 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}


/* ========================================================================= */
/* 関数名：	KeyProcDEAD_COMMAND												 */
/* 内容：	キー入力処理(死亡中：コマンド)									 */
/* 日付：	2005/11/01														 */
/* ========================================================================= */

void KeyProcDEAD_COMMAND(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	int nNo;
	DWORD dwTime = 250;

	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		nNo = GetWindowID (g_dwMsgIDCommand);
		EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
		g_bDraw = TRUE;
		g_dwMsgIDCommand = 0;
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;

		switch (pWnd->nData1) {
		/* この場で助けを待つ */
		case 0:
			nNo = GetWindowID (g_dwMsgIDCommand);
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_bDraw = TRUE;
			g_dwMsgIDCommand = 0;
			break;

		/* 記録した場所で復活する */
		case 1:
			SendCmdRESURRECTION ();
			nNo = GetWindowID (g_dwMsgIDCommand);
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_bDraw = TRUE;
			g_dwMsgIDCommand = 0;
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
			pWnd->nData1 --;
			bMove = TRUE;

		} else if ((byCode == VK_DOWN) && (pWnd->nData1 + 1 < 2)) {
			pWnd->nData1 ++;
			bMove = TRUE;

		} else if (byCode == VK_LEFT) {
			pWnd->nData1 = 0;
			bMove = TRUE;

		} else if (byCode == VK_RIGHT) {
			pWnd->nData1 = 1;
			bMove = TRUE;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byAnime = 1;
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}


/* ========================================================================= */
/* 関数名：AccWndProc														 */
/* 内容：アカウント名入力用メッセージ処理									 */
/* 日付：2003/05/01															 */
/* ========================================================================= */
LRESULT CALLBACK AccWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_CHAR:
		if (wp == VK_TAB) {
			if (GetKeyState (VK_SHIFT) & 0x8000) {
				SetFocus (g_hWndCon);
			} else {
				SetFocus (g_hWndPas);
			}
			return 0;

		} else if (wp == VK_RETURN) {
			PostMessage (g_hWndMain, WM_COMMAND, IDC_CONNECT, 0);
			return 0;
		}
	}
	return (CallWindowProc (g_OrgWndProcAcc, hWnd, msg, wp, lp));
}

/* ========================================================================= */
/* 関数名：PasWndProc														 */
/* 内容：パスワード入力用メッセージ処理										 */
/* 日付：2003/05/01															 */
/* ========================================================================= */
LRESULT CALLBACK PasWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_CHAR:
		if (wp == VK_TAB) {
			if (GetKeyState (VK_SHIFT) & 0x8000) {
				SetFocus (g_hWndAcc);
			} else {
				SetFocus (g_hWndCon);
			}
			return 0;

		} else if (wp == VK_RETURN) {
			PostMessage (g_hWndMain, WM_COMMAND, IDC_CONNECT, 0);
			return 0;
		}
	}
	return (CallWindowProc (g_OrgWndProcPas, hWnd, msg, wp, lp));
}

/* ========================================================================= */
/* 関数名：ConWndProc														 */
/* 内容：接続ボタン用メッセージ処理											 */
/* 日付：2003/05/01															 */
/* ========================================================================= */
LRESULT CALLBACK ConWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_CHAR:
		if (wp == VK_TAB) {
			if (GetKeyState (VK_SHIFT) & 0x8000) {
				SetFocus (g_hWndPas);
			} else {
				SetFocus (g_hWndAcc);
			}
		}
	}
	return (CallWindowProc (g_OrgWndProcCon, hWnd, msg, wp, lp));
}

/* ========================================================================= */
/* 関数名：NameWndProc														 */
/* 内容：キャラ名入力用メッセージ処理										 */
/* 日付：2003/07/29															 */
/* ========================================================================= */
LRESULT CALLBACK NameWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_CHAR:
		if (wp == VK_TAB) {
			SetFocus (g_hWndMake);
			return 0;

		} else if (wp == VK_RETURN) {
			PostMessage (g_hWndMain, WM_COMMAND, IDC_MAKE, 0);
			return 0;
		}
	}
	return (CallWindowProc (g_OrgWndProcAcc, hWnd, msg, wp, lp));
}

/* ========================================================================= */
/* 関数名：MakeWndProc														 */
/* 内容：作成ボタン用メッセージ処理											 */
/* 日付：2003/07/29															 */
/* ========================================================================= */
LRESULT CALLBACK MakeWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_CHAR:
		if (wp == VK_TAB) {
			SetFocus (g_hWndName);
		}
	}
	return (CallWindowProc (g_OrgWndProcCon, hWnd, msg, wp, lp));
}

/* ========================================================================= */
/* 関数名：	IsSpeechModeEnable												 */
/* 内容：	発言の種類(g_bySpeechMode)が今選べるか							 */
/*			0:普通 1:画面内放送 2:マップ内放送 3:パーティ					 */
/* 日付：	2026/11/09														 */
/* ========================================================================= */
static BOOL IsSpeechModeEnable(BYTE byMode)
{
	switch (byMode) {
	case 1:
	case 2:
		/* 放送できるマップだけ */
		return ((g_pMapInfo != NULL) && (g_pMapInfo->byFlg & MAPFLG_SPEECH)) ? TRUE : FALSE;
	case 3:
		/* パーティに入っている時だけ */
		return (g_aPartyInfo.GetSize () > 0) ? TRUE : FALSE;
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：SpeechWndProc													 */
/* 内容：発言入力欄用メッセージ処理											 */
/* 日付：2003/05/24															 */
/* ========================================================================= */
LRESULT CALLBACK SpeechWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_CHAR:
		if (wp == VK_RETURN) {
			return 0;
		}
		break;

	case WM_KEYDOWN:
		if (wp == VK_RETURN) {
			PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
			int i;
			for (i = 0; i < g_WndInfo.GetSize (); i ++) {
				/* 発言ウィンドウ検索 */
				if (g_WndInfo[i]->nType == WNDTYPE_SPEECH) {
#ifdef __EMSCRIPTEN__
					/* ブラウザ版：長い発言はチャット欄と同じように分けて順に送る */
					{
						int nLen = GetWindowTextLength (hWnd);
						LPSTR pszBuf = new char[nLen + 2];
						ZeroMemory (pszBuf, nLen + 2);
						GetWindowText (hWnd, pszBuf, nLen + 1);
						/* 全体発言（Shift）・管理者用内線（Ctrl）は、分けた発言すべてに効かせる */
						int nKeyMod = 0;
						if (GetKeyState (VK_SHIFT) & 0x8000) {
							nKeyMod = 1;
						} else if (GetKeyState (VK_CONTROL) & 0x8000) {
							nKeyMod = 2;
						}
						SboWebSpeechSubmit (pszBuf, nKeyMod);
						SAFE_DELETE_ARRAY (pszBuf);
					}
#else
					char szBuf[42];
					ZeroMemory (szBuf, sizeof (szBuf));
					GetWindowText (hWnd, szBuf, 41);
					ChatMsgProc (szBuf);
#endif

					EraseWindow (g_WndInfo[i]);
					g_bSpeech = FALSE;
					KeyProc ();
					break;
				}
			}

		} else if (wp == VK_ESCAPE) {
			for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
				/* 発言ウィンドウ検索 */
				if (g_WndInfo[i]->nType == WNDTYPE_SPEECH) {
					EraseWindow (g_WndInfo[i]);
					g_bSpeech = FALSE;
					KeyProcMove (KEY_UP, VK_RETURN);
					break;
				}
			}
			break;

		} else if ((wp == VK_UP) || (wp == VK_DOWN)) {
			/* 発言の種類を切り替える。0:普通 1:画面内放送 2:マップ内放送 3:パーティ
			   放送は放送できるマップだけ、パーティはパーティに入っている時だけ選べる */
			{
				int nMode = g_bySpeechMode, nTry;
				for (nTry = 0; nTry < SPEECHMODE_MAX; nTry ++) {
					if (wp == VK_UP) {
						nMode = (nMode + SPEECHMODE_MAX - 1) % SPEECHMODE_MAX;
					} else {
						nMode = (nMode + 1) % SPEECHMODE_MAX;
					}
					if (IsSpeechModeEnable ((BYTE)nMode)) {
						break;
					}
				}
				if (nMode != g_bySpeechMode) {
					g_bySpeechMode = (BYTE)nMode;
					int i;
					for (i = 0; i < g_WndInfo.GetSize (); i ++) {
						/* 発言ウィンドウ検索 */
						if (g_WndInfo[i]->nType == WNDTYPE_SPEECH) {
							g_WndInfo[i]->dwTimeDrawStart = 0;
						}
					}
				}
			}
		}
	}
	return (CallWindowProc (g_OrgWndProcSpeech, hWnd, msg, wp, lp));
}

/* ========================================================================= */
/* 関数名：SpeechEditWndProc												 */
/* 内容：自己紹介設定欄用メッセージ処理										 */
/* 日付：2003/09/26															 */
/* ========================================================================= */
LRESULT CALLBACK SpeechEditWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_CHAR:
		if (wp == VK_RETURN) {
			return 0;
		}
		break;

	case WM_KEYDOWN:
		if (wp == VK_RETURN) {
			for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
				/* 発言ウィンドウ検索 */
				if (g_WndInfo[i]->nType == WNDTYPE_SPEECHEDIT) {
					int k, j, nSize = 601;
					LPSTR pszTmp = new char[nSize], pszTmp2 = new char[nSize];
					ZeroMemory (pszTmp, nSize);
					ZeroMemory (pszTmp2, nSize);

					GetWindowText (g_hWndSpeech, pszTmp, 601);
					pszTmp[600] = 0;

					for (k = 0, j = 0; k < 600; k ++, j ++) {
						pszTmp2[j] = pszTmp[k];
						/* 使ってはいけない@チェック */
						if (pszTmp[k] == '@') {
							switch (pszTmp[k + 1]) {
							case '0':
							case '1':
							case '2':
								break;
							default:
								{
									/* @を空白に置き換え */
									pszTmp2[j] = ' ';
								}
								break;
							}
						}
						/* 2 バイト目以降は文字の一部なのでそのまま写す */
						for (int n = SboTextCharLen (&pszTmp[k]); n > 1; n --) {
							j ++;
							k ++;
							pszTmp2[j] = pszTmp[k];
						}
					}

					pszTmp[600] = 0;
					PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
					SAFE_DELETE_ARRAY (pChar->pszNpcSpeech);
					pChar->pszNpcSpeech = pszTmp2;
					SendCmdSPEECH (pszTmp2, SPEECHCMD_SPEECHEDIT);

					SAFE_DELETE_ARRAY (pszTmp);
					EraseWindow (g_WndInfo[i]);
					g_bDraw = TRUE;
					break;
				}
			}

		} else if (wp == VK_ESCAPE) {
			for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
				/* 発言ウィンドウ検索 */
				if (g_WndInfo[i]->nType == WNDTYPE_SPEECHEDIT) {
					EraseWindow (g_WndInfo[i]);
					break;
				}
			}
			break;
		}
	}
	return (CallWindowProc (g_OrgWndProcSpeech, hWnd, msg, wp, lp));
}

/* ========================================================================= */
/* 関数名：ChgPasswordWndProc												 */
/* 内容：パスワード変更用メッセージ処理										 */
/* 日付：2004/02/01															 */
/* ========================================================================= */
LRESULT CALLBACK ChgPasswordWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_CHAR:
		if (wp == VK_RETURN) {
			return 0;
		}
		break;

	case WM_KEYDOWN:
		if (wp == VK_RETURN) {
			for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
				/* ウィンドウ検索 */
				if (g_WndInfo[i]->nType == WNDTYPE_CHGPASSWORD) {
					char szTmp[MAX_ACCNAME];
					ZeroMemory (szTmp, MAX_ACCNAME);

					GetWindowText (g_hWndSpeech, szTmp, MAX_ACCNAME);
					PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
					SendCmdCHGPASSWORD (pChar->dwTblID, szTmp);

					EraseWindow ((PWNDINFO)g_WndInfo[i]);
					g_bDraw = TRUE;
				}
			}
			break;

		} else if (wp == VK_ESCAPE) {
			for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
				/* 発言ウィンドウ検索 */
				if (g_WndInfo[i]->nType == WNDTYPE_CHGPASSWORD) {
					EraseWindow (g_WndInfo[i]);
					break;
				}
			}
			break;
		}
	}
	return (CallWindowProc (g_OrgWndProcSpeech, hWnd, msg, wp, lp));
}

/* ========================================================================= */
/* 関数名：MakeNpcSpeechNextExp												 */
/* 内容：復活地点を記録する神父さん（セリフに「@8」がある人）のセリフの		 */
/*		 「@8」の直前に、次のレベルまでに必要な経験値のお告げを足す			 */
/*		 「はい・いいえ」で記録を選ぶ場合も、聞く前に言うのでどちらでも聞ける */
/*		 戻り値：新しいセリフ（呼んだ側で delete[]）。足さない時は NULL		 */
/* ========================================================================= */
LPSTR MakeNpcSpeechNextExp(LPCSTR pszSpeech)
{
	char szMsg[256];
	int i, nPos, nLen;
	PCHARINFO pChar;
	PJOBINFO pJobInfo;

	if ((pszSpeech == NULL) || (g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ())) {
		return NULL;
	}

	/* 「@8」＋数字 9 桁（マップ・X・Y）を探す */
	nLen = (int)strlen (pszSpeech);
	nPos = -1;
	for (i = 0; i + 11 <= nLen; i ++) {
		if ((pszSpeech[i] == '@') && (pszSpeech[i + 1] == '8')) {
			int j;
			for (j = 0; j < 9; j ++) {
				if ((pszSpeech[i + 2 + j] < '0') || (pszSpeech[i + 2 + j] > '9')) {
					break;
				}
			}
			if (j == 9) {
				nPos = i;
				break;
			}
		}
	}
	if (nPos < 0) {
		return NULL;
	}

	pChar = g_aCharInfo[g_nMyCharID];
	if (pChar->byJOB >= g_JobInfo.GetCount ()) {
		return NULL;
	}
	pJobInfo = g_JobInfo.GetPtr (pChar->byJOB);
	if (pJobInfo == NULL) {
		return NULL;
	}

	if (pChar->byLevel >= pJobInfo->aLevelUpInfo.GetSize ()) {
		/* 最高レベル（これ以上は経験値も増えない） */
		_snprintf (szMsg, sizeof (szMsg), "@0%sさんは、もうこれ以上ないほど@1修行を積まれましたね。", pChar->szName);
	} else {
		/* aLevelUpInfo[今のレベル] が次のレベルに必要な累計経験値（サーバーの AddExp と同じ） */
		PLVUPINFO pLvUpInfo = pJobInfo->aLevelUpInfo[pChar->byLevel];
		DWORD dwRest = 0;
		if (pLvUpInfo && (pLvUpInfo->dwExp > pChar->dwExp)) {
			dwRest = pLvUpInfo->dwExp - pChar->dwExp;
		}
		_snprintf (szMsg, sizeof (szMsg), "@0%sさんが次のレベルになるには、@1あと %u の経験値が必要です。", pChar->szName, (unsigned)dwRest);
	}
	szMsg[sizeof (szMsg) - 1] = 0;

	/* 「(ここまでのセリフ)(お告げ)@8...(続き)」に組み替える */
	int nLenMsg = (int)strlen (szMsg);
	LPSTR pszNew = new char[nLen + nLenMsg + 1];
	CopyMemory (pszNew, pszSpeech, nPos);
	CopyMemory (&pszNew[nPos], szMsg, nLenMsg);
	CopyMemory (&pszNew[nPos + nLenMsg], &pszSpeech[nPos], nLen - nPos);
	pszNew[nLen + nLenMsg] = 0;
	return pszNew;
}

static void GetTalkTargets(std::vector<PCHARINFO>& targets)
{
	if ((g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ()) ||
		!g_pMapInfo || !g_pMapInfo->pwMap) {
		return;
	}

	PCHARINFO pMyChar = g_aCharInfo[g_nMyCharID];
	int nStepX = anPosAddTblX[pMyChar->byDirection];
	int nStepY = anPosAddTblY[pMyChar->byDirection];
	DWORD dwX = pMyChar->dwX + nStepX;
	DWORD dwY = pMyChar->dwY + nStepY;

	for (int nPass = 0; nPass < 2; nPass ++) {
		if ((dwX >= (DWORD)g_pMapInfo->nCX) || (dwY >= (DWORD)g_pMapInfo->nCY)) {
			return;
		}
		for (int i = 0; i < g_aCharInfo.GetSize (); i ++) {
			PCHARINFO pChar = g_aCharInfo[i];
			if ((i != g_nMyCharID) && (pChar->dwX == dwX) && (pChar->dwY == dwY) &&
				(pChar->byNpcType != NPCTYPE_PUT) && (pChar->byNpcType != NPCTYPE_MIMIC)) {
				targets.push_back (pChar);
			}
		}
		if (!targets.empty () || (nPass == 1)) {
			return;
		}
		PMAPPARTSINFO pParts = &g_pMapPartsInfo[g_pMapInfo->pwMap[dwX + dwY * g_pMapInfo->nCX]];
		if (pParts->byHitType != PARTSHIT_COUNTER) {
			return;
		}
		dwX += nStepX;
		dwY += nStepY;
	}
}

static void ConfirmTalkTarget(PWNDINFO pWnd)
{
	DWORD dwTblID = g_aUseCharInfo[pWnd->nData1]->dwTblID;
	POINT ptTarget = pWnd->ptTalkTarget;
	EraseWindow (pWnd);
	g_bDraw = TRUE;

	int nNo = GetCharNo2 (dwTblID);
	if (nNo >= 0) {
		PCHARINFO pChar = g_aCharInfo[nNo];
		if ((pChar->dwX == (DWORD)ptTarget.x) && (pChar->dwY == (DWORD)ptTarget.y)) {
			std::vector<PCHARINFO> targets;
			GetTalkTargets (targets);
			for (size_t i = 0; i < targets.size (); i ++) {
				if (targets[i] == pChar) {
					StartTalk (pChar);
					return;
				}
			}
		}
	}
	StartTalk (NULL);
}

/* ========================================================================= */
/* 関数名：CmdProcHanasu													 */
/* 内容：コマンド処理(話す)													 */
/* 日付：2003/07/12															 */
/* ========================================================================= */
void CmdProcHanasu(PWNDINFO pWnd)
{
	if (pWnd) {
		pWnd->byAnime = 1;
		pWnd->dwTimeDrawStart = 0;

		std::vector<PCHARINFO> targets;
		GetTalkTargets (targets);
		if (targets.size () <= 1) {
			StartTalk (targets.empty () ? NULL : targets[0]);
			return;
		}

		DeleteUseCharInfo (&g_aUseCharInfo);
		for (size_t i = 0; i < targets.size (); i ++) {
			PUSECHARINFO pInfo = new USECHARINFO;
			pInfo->dwTblID = targets[i]->dwTblID;
			strcpy (pInfo->szName, targets[i]->szName);
			g_aUseCharInfo.Add (pInfo);
		}

		PWNDINFO pWndNew = MakeWindowCOMMANDTALK ();
		pWndNew->ptTalkTarget.x = targets[0]->dwX;
		pWndNew->ptTalkTarget.y = targets[0]->dwY;
		pWndNew->pParent = pWnd;
		pWnd->pChild = pWndNew;
		g_WndInfo.Add (pWndNew);
		g_dwActiveMsgID = pWndNew->dwID;
		g_bDraw = TRUE;
		return;
	}

	/* Sキーの相手の探し方は従来どおり */
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID], pChar2;
	DWORD dwX = pChar->dwX + anPosAddTblX[pChar->byDirection];
	DWORD dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];

	int i, nCount = g_aCharInfo.GetSize ();
	for (i = 0; i < nCount; i ++) {
		pChar2 = (PCHARINFO)g_aCharInfo[i];
		if ((dwX == pChar2->dwX) && (dwY == pChar2->dwY)) {
			break;
		}
	}

	PMAPPARTSINFO pParts = &g_pMapPartsInfo[g_pMapInfo->pwMap[dwX + dwY * g_pMapInfo->nCX]];
	/* １歩前にキャラが見つからなかった？ */
	if (i == nCount) {
		if (pParts->byHitType == PARTSHIT_COUNTER) {
			dwX += anPosAddTblX[pChar->byDirection];
			dwY += anPosAddTblY[pChar->byDirection];
		}
		for (i = 0; i < nCount; i ++) {
			pChar2 = (PCHARINFO)g_aCharInfo[i];
			if ((dwX == pChar2->dwX) && (dwY == pChar2->dwY)) {
				break;
			}
		}
	}

	StartTalk (i == nCount ? NULL : pChar2);
}

static void StartTalk(PCHARINFO pChar2)
{
	PWNDINFO pWndTmp = NULL;
	PCHARINFO pChar;
	DWORD dwCRC;

	if (!pChar2 || (pChar2->byNpcType == NPCTYPE_PUT)) {
		pWndTmp = MakeWindowMSG ("その方向には誰もいません。@2", FALSE);
		goto Exit;
	}

	pChar = g_aCharInfo[g_nMyCharID];

	/* 宝箱の敵（正体前）？ ただの宝箱のふりなので話しても何も起きない（調べると正体を現す） */
	if (pChar2->byNpcType == NPCTYPE_MIMIC) {
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;
	}

	if (pChar2->pszNpcSpeech) {
		dwCRC = g_crc.GetCRC ((PBYTE)pChar2->pszNpcSpeech, strlen (pChar2->pszNpcSpeech) + 1);
		if (pChar2->dwSpeechCRC != dwCRC) {
			/* あやしいのでそっと終了。 */
			PostMessage (g_hWndMain, WM_CLOSE, 0, 0);
			goto Exit;
		}
	}

	/* 得点板？ */
	if ((pChar2->byNpcType == NPCTYPE_SCORE) ||
				(pChar2->byNpcType == NPCTYPE_CHGPUSH)) {
		SendCmdADDSCORE (pChar2->dwTblID);
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;

	/* 話すとランダム？ */
	} else if (pChar2->byNpcType == NPCTYPE_TALKRAND) {
		SendCmdTALKRAND (pChar2->dwTblID);
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;

	/* 止まるかランダム？ */
	} else if (pChar2->byNpcType == NPCTYPE_STOPRAND) {
		SendCmdSTOPRAND (pChar2->dwTblID);
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;

	} else if (!pChar2->pszNpcSpeech || (pChar2->pszNpcSpeech && !strlen (pChar2->pszNpcSpeech))) {
		pWndTmp = MakeWindowMSG ("返事がないようです。@2", FALSE);

	/* 変身？ */
	} else if ((strlen (pChar2->pszNpcSpeech) == 1) && (pChar2->pszNpcSpeech[0] == '@') &&
			(pChar2->byNpcType >= NPCTYPE_NOMOVE)) {
		PWNDINFO pWndParent = NULL, pWndTmp = NULL, pWndTmp2 = NULL;

		/* 透明キャラに変わろうとしている？ */
		if (pChar2->wGrpID == 0) {
			/* あやしいのでそっと終了。 */
			PostMessage (g_hWndMain, WM_CLOSE, 0, 0);
			return;
		}
		/* Sキーから呼ばれた時はコマンドウィンドウが無い */
		int nNoCommand = GetWindowID (g_dwMsgIDCommand);
		if (nNoCommand >= 0) {
			pWndParent = (PWNDINFO)g_WndInfo[nNoCommand];
		}

		/* 確認ウィンドウ作成 */
		pWndTmp = MakeWindowCONF (16 * 20, 16 * 10, IDCONFIRMTYPE_GRPCHANGE);
		pWndTmp->nData1 = 1;
		pWndTmp->nData2 = (int)pChar2->wGrpID;
		pWndTmp->pParent = pWndParent;
		if (pWndParent) {
			pWndParent->pChild = pWndTmp;
		}
		g_WndInfo.Add (pWndTmp);
		g_dwActiveMsgID = pWndTmp->dwID;

		pWndTmp2 = MakeWindowMSG ("着せ替えますか？@2", FALSE);
		pWndTmp2->pParent = pWndTmp;
		pWndTmp->pChild = pWndTmp2;
		g_WndInfo.Add (pWndTmp2);
		return;

	/* 店？ */
	} else if (pChar2->pszNpcSpeech[0] == '@' && pChar2->pszNpcSpeech[1] == '5') {
		/* コマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_bDraw = TRUE;
		}

		char szTmp[3];
		szTmp[0] = pChar2->pszNpcSpeech[2];
		szTmp[1] = pChar2->pszNpcSpeech[3];
		szTmp[2] = 0;
		pWndTmp = MakeWindowGOLD ();
		g_WndInfo.Add (pWndTmp);
		pWndTmp = MakeWindowSHOP (atoi (szTmp), SHOPMSG_OPEN);
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];

	/* 預かり所？ */
	} else if (pChar2->pszNpcSpeech[0] == '@' && pChar2->pszNpcSpeech[1] == '6') {
		/* コマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_bDraw = TRUE;
		}
		pWndTmp = MakeWindowLEAVE (0);
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];

	/* 店(売るだけ)？ */
	} else if (pChar2->pszNpcSpeech[0] == '@' && pChar2->pszNpcSpeech[1] == '7') {
		/* コマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_bDraw = TRUE;
		}

		char szTmp[3];
		szTmp[0] = pChar2->pszNpcSpeech[2];
		szTmp[1] = pChar2->pszNpcSpeech[3];
		szTmp[2] = 0;
		pWndTmp = MakeWindowGOLD ();
		g_WndInfo.Add (pWndTmp);
		pWndTmp = MakeWindowSHOPSELL (atoi (szTmp));
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];

		g_WndInfo.Add (pWndTmp);
		g_dwActiveMsgID = pWndTmp->dwID;

		PSHOPINFO pShop = &g_pMapInfo->pShopInfo[atoi (szTmp)];
		if (pShop->awItem[0] > 0) {
			PWNDINFO pWndItemInfo = MakeWindowITEMINFO (16 * 19, 16 * (pShop->byCountItem + 5));
			pWndTmp->pWndTmp = pWndItemInfo;
			pWndItemInfo->nData1 = pShop->awItem[0];
			g_WndInfo.Add (pWndItemInfo);
		}
		pWndTmp = NULL;

	/* 作り手(レシピ)？ @cNN の NN が作り手の番号 */
	} else if (pChar2->pszNpcSpeech[0] == '@' && pChar2->pszNpcSpeech[1] == 'c') {
		/* コマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_bDraw = TRUE;
		}
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];

		int nMaker = -1;
		LPCSTR pszSp = pChar2->pszNpcSpeech;
		if ((strlen (pszSp) >= 4) && (pszSp[2] >= '0') && (pszSp[2] <= '9') && (pszSp[3] >= '0') && (pszSp[3] <= '9')) {
			nMaker = (pszSp[2] - '0') * 10 + (pszSp[3] - '0');
		}
		int anList[MAX_RECIPE];
		if ((nMaker < 0) || (nMaker >= MAX_MAKER) || (nMaker >= g_nMakerCount) ||
			(g_aMakerInfo[nMaker].byState != RECIPESTATE_ON)) {
			/* 作り手が登録されていない */
			pWndTmp = MakeWindowMSG ("返事がないようです。@2", FALSE);

		} else if (g_aMakerInfo[nMaker].byKind == MAKERKIND_APPRAISE) {
			/* 鑑定屋：手持ちの未鑑定の物を選ぶ */
			if (AppraiseCountUnknown () == 0) {
				pWndTmp = MakeWindowMSG ((LPSTR)(g_aMakerInfo[nMaker].szMsgNone[0] ? g_aMakerInfo[nMaker].szMsgNone : "鑑定してほしい物がないようです。@2"), TRUE);
			} else {
				g_WndInfo.Add (MakeWindowGOLD ());
				PWNDINFO pWndList = MakeWindowAPPRAISE (nMaker);
				g_WndInfo.Add (pWndList);
				MakerSetMsg (pWndList, g_aMakerInfo[nMaker].szMsgTalk[0] ? g_aMakerInfo[nMaker].szMsgTalk : "どれを鑑定しましょうか？@2");
				g_dwActiveMsgID = pWndList->dwID;
				g_bDraw = TRUE;
				pWndTmp = NULL;
			}

		} else if (MakerGetRecipeList (nMaker, anList, MAX_RECIPE) == 0) {
			/* 作れる物が無い */
			pWndTmp = MakeWindowMSG ("今は作れる物がないようです。@2", TRUE);

		} else {
			/* 一覧・台詞・横の詳細を出し、預かり所の中身を取りに行く */
			/* 所持金はお店と同じく右上の別の窓に出す（一覧を閉じた時に一緒に消す） */
			g_WndInfo.Add (MakeWindowGOLD ());
			PWNDINFO pWndList = MakeWindowMAKER (nMaker);
			g_WndInfo.Add (pWndList);
			MakerSetTalkMsg (pWndList);
			MakeWindowITEMINFOList (pWndList);
			g_dwActiveMsgID = pWndList->dwID;
			g_bDraw = TRUE;
			SendCmdLEAVEITEMGET ((DWORD)-1);
			pWndTmp = NULL;
		}

	/* ギルドの依頼の受付(@g)・依頼の見える人(@q)・思い出の本の語り部(@r)・ダンジョン受付(@d)・お試し個室の入口(@x)・サッカー受付(@s)？ 返事（一覧・お知らせ）はサーバーから届く */
	} else if (pChar2->pszNpcSpeech[0] == '@' &&
		((pChar2->pszNpcSpeech[1] == 'g') || (pChar2->pszNpcSpeech[1] == 'q') || (pChar2->pszNpcSpeech[1] == 'r') || (pChar2->pszNpcSpeech[1] == 'd') || (pChar2->pszNpcSpeech[1] == 'x') || (pChar2->pszNpcSpeech[1] == 's'))) {
		if ((pChar2->pszNpcSpeech[1] == 'g') || (pChar2->pszNpcSpeech[1] == 'r')) {
			/* 一覧を開くのは、返事が届いてから */
			g_dwQuestWaitTime = timeGetTime ();
			if (g_dwQuestWaitTime == 0) {
				g_dwQuestWaitTime = 1;
			}
		}
		SendCmdTALKRAND (pChar2->dwTblID);
		/* ギルドの人・語り部・ダンジョン受付・お試し個室の入口はこちらを向く。依頼の見える物(@q)は宝箱や光もあるので向きを変えない
		   （宝箱の絵は向きによって別の絵（化け箱）になっている） */
		if ((pChar2->pszNpcSpeech[1] == 'g') || (pChar2->pszNpcSpeech[1] == 'r') || (pChar2->pszNpcSpeech[1] == 'd') || (pChar2->pszNpcSpeech[1] == 'x') || (pChar2->pszNpcSpeech[1] == 's')) {
			pChar2->byDirection = abyDirectionTbl[pChar->byDirection];
		}
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;

	/* 会話データ(@tNNN)？ 話す内容は、話した人のフラグを見てサーバーが選び、その人にだけ CMD_TALKMSG で届く
	   （台詞そのものはクライアントへ送られていない。依頼の @g と同じ流れ） */
	} else if (pChar2->pszNpcSpeech[0] == '@' && pChar2->pszNpcSpeech[1] == 't' &&
			(pChar2->pszNpcSpeech[2] >= '0') && (pChar2->pszNpcSpeech[2] <= '9')) {
		SendCmdTALKRAND (pChar2->dwTblID);
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;

	/* 落ち物パズルの台（@p）？ コインを使って座るのはサーバーが決める（座ると CMD_PUZZLESTATE が届く） */
	} else if (pChar2->pszNpcSpeech[0] == '@' && ((pChar2->pszNpcSpeech[1] == 'p') || (pChar2->pszNpcSpeech[1] == 'i') || (pChar2->pszNpcSpeech[1] == 'j'))) {
		SendCmdTALKRAND (pChar2->dwTblID);
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;

	/* 迷路対戦の台（@k）？ 座るのはサーバーが決める（座ると CMD_MAZESTATE が届く） */
	} else if ((pChar2->byNpcType != NPCTYPE_QUESTNPC) && pChar2->pszNpcSpeech[0] == '@' && pChar2->pszNpcSpeech[1] == 'k') {
		SendCmdTALKRAND (pChar2->dwTblID);
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;

	/* 落ち物パズルの掲示板（@h）・ピンボールの掲示板（@l）？ ハイスコアと連勝記録はサーバーが本人にだけ会話の窓で送る */
	} else if (pChar2->pszNpcSpeech[0] == '@' && ((pChar2->pszNpcSpeech[1] == 'h') || (pChar2->pszNpcSpeech[1] == 'l'))) {
		SendCmdTALKRAND (pChar2->dwTblID);
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;

	/* 傭兵所？ 雇う・お別れするのはサーバーが決めて、お知らせが来る */
	} else if (pChar2->pszNpcSpeech[0] == '@' && pChar2->pszNpcSpeech[1] == 'm') {

		SendCmdTALKRAND (pChar2->dwTblID);
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		return;

	/* 取引所（商人ギルドの出張所）の受付？ 台詞が "@b"。一覧や結果はサーバーから届く */
	} else if (pChar2->pszNpcSpeech[0] == '@' && pChar2->pszNpcSpeech[1] == 'b') {
		/* コマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];
		/* 所持金の窓とメニューを出す（窓は MarketOpen が登録する） */
		MarketOpen ();
		pWndTmp = NULL;

	/* 冒険者登録所？ */
	} else if (pChar2->pszNpcSpeech[0] == '@' && pChar2->pszNpcSpeech[1] == 'a') {
		/* コマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_bDraw = TRUE;
		}
		pWndTmp = MakeWindowJOB (0);
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];

	} else {
		/* 復活地点を記録する神父さんなら、次のレベルまでのお告げを足す */
		LPSTR pszNextExp = MakeNpcSpeechNextExp (pChar2->pszNpcSpeech);
		if (pszNextExp) {
			pWndTmp = MakeWindowMSG (pszNextExp, TRUE);
			SAFE_DELETE_ARRAY (pszNextExp);
		} else {
			pWndTmp = MakeWindowMSG (pChar2->pszNpcSpeech, TRUE);
		}
		pChar2->byDirection = abyDirectionTbl[pChar->byDirection];

		if ((pChar2->byNpcType == NPCTYPE_SEARCH) ||
			(pChar2->byNpcType == NPCTYPE_SEARCH2)) {
			SendCMDTARGETCHG (pChar2->dwTblID);
		}
	}

Exit:
	if (pWndTmp) {
		g_WndInfo.Add (pWndTmp);
		g_dwActiveMsgID = pWndTmp->dwID;
	}
}

/* ========================================================================= */
/* 関数名：GetFrontTalkChar													 */
/* 内容：話しかけられる目の前のキャラを探す									 */
/*		 CmdProcHanasu と同じく、目の前に誰もいなくてカウンターなら			 */
/*		 その向こうも見る。置物(NPCTYPE_PUT)は話しかけられないので除く		 */
/*		 戻り値：キャラ番号（見つからない時は -1）							 */
/* ========================================================================= */
int GetFrontTalkChar(void)
{
	PCHARINFO pChar, pChar2;
	DWORD dwX, dwY;
	int i, nCount, nPass;

	if ((g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ())) {
		return -1;
	}
	if ((g_pMapInfo == NULL) || (g_pMapInfo->pwMap == NULL)) {
		return -1;
	}
	pChar = g_aCharInfo[g_nMyCharID];
	dwX = pChar->dwX + anPosAddTblX[pChar->byDirection];
	dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];
	nCount = g_aCharInfo.GetSize ();

	for (nPass = 0; nPass < 2; nPass ++) {
		/* マップの外は見ない */
		if ((dwX >= (DWORD)g_pMapInfo->nCX) || (dwY >= (DWORD)g_pMapInfo->nCY)) {
			return -1;
		}
		for (i = 0; i < nCount; i ++) {
			pChar2 = (PCHARINFO)g_aCharInfo[i];
			if (i == g_nMyCharID) {
				continue;
			}
			if ((dwX == pChar2->dwX) && (dwY == pChar2->dwY)) {
				break;
			}
		}
		if (i < nCount) {
			if (pChar2->byNpcType == NPCTYPE_PUT) {
				return -1;
			}
			return i;
		}
		/* 目の前がカウンターならその向こうを見る */
		if (nPass == 0) {
			PMAPPARTSINFO pParts = &g_pMapPartsInfo[g_pMapInfo->pwMap[dwX + dwY * g_pMapInfo->nCX]];
			if (pParts->byHitType != PARTSHIT_COUNTER) {
				return -1;
			}
			dwX += anPosAddTblX[pChar->byDirection];
			dwY += anPosAddTblY[pChar->byDirection];
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：GetFrontScoreChar												 */
/* 内容：目の前のマスにいる得点板（雪合戦場の HP パネルなど）を探す			 */
/*		 Z キーで名前を付ける（2006 年に Z が「ついていく」になってから	 */
/*		 付けられなくなっていたのを戻す）									 */
/*		 戻り値：キャラ番号（いない時は -1）								 */
/* ========================================================================= */
int GetFrontScoreChar(void)
{
	PCHARINFO pChar, pChar2;
	DWORD dwX, dwY;
	int i, nCount;

	if ((g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ())) {
		return -1;
	}
	pChar = g_aCharInfo[g_nMyCharID];
	dwX = pChar->dwX + anPosAddTblX[pChar->byDirection];
	dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];

	nCount = g_aCharInfo.GetSize ();
	for (i = 0; i < nCount; i ++) {
		pChar2 = g_aCharInfo[i];
		if ((pChar2->byNpcType == NPCTYPE_SCORE) &&
			CheckCharX (pChar2, pChar2->dwX, dwX) && (pChar2->dwY == dwY)) {
			return i;
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：GetSKeyTalkChar													 */
/* 内容：Sキーで話しかける相手を探す										 */
/*		 掲示板（お知らせ掲示板・立て札）は動かない NPC の足元に「調べる」	 */
/*		 メッセージが置いてあり、話すと「立て札は話せない」などになる。		 */
/*		 目の前のマスにイベント（扉・掲示板など）がある時は、誰が立っていても	 */
/*		 話さずに調べる（掲示板が読める・扉の所に人がいても扉を開けられる）		 */
/*		 投げた雪玉など、話す相手ではない NPC も除く							 */
/*		 戻り値：キャラ番号（話さない時は -1）								 */
/* ========================================================================= */
int GetSKeyTalkChar(void)
{
	PCHARINFO pChar, pChar2;
	DWORD dwX, dwY;
	int nChar;

	nChar = GetFrontTalkChar ();
	if (nChar < 0) {
		return -1;
	}
	pChar = g_aCharInfo[g_nMyCharID];
	pChar2 = g_aCharInfo[nChar];
	/* 投げた雪玉・魔法の発動役・爆弾ゲームの爆弾などは話し相手にしない */
	switch (pChar2->byNpcType) {
	case NPCTYPE_ATACK:				/* 重なったキャラに攻撃（投げた雪玉など） */
	case NPCTYPE_USEMAGIC:			/* 重なったキャラに魔法発動 */
	case NPCTYPE_USEMAGICPARENT:	/* 魔法発動し続ける */
	case NPCTYPE_BOMB:				/* 爆弾 */
	case NPCTYPE_BOMBBLOCK:			/* 爆弾ゲームの壁 */
	case NPCTYPE_BOMBITEM:			/* 爆弾ゲームのアイテム */
	case NPCTYPE_MIMIC:				/* 宝箱の敵（正体前）。話さずに調べる（調べると正体を現す） */
		return -1;
	}
	if (g_pMapInfo->pbyFlg == NULL) {
		return nChar;
	}
	dwX = pChar->dwX + anPosAddTblX[pChar->byDirection];
	dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];
	/* 相手が目の前のマス（カウンター越しではない）にいる？ */
	if ((pChar2->dwX != dwX) || (pChar2->dwY != dwY)) {
		return nChar;
	}
	/* そのマスにイベント（扉・掲示板など）があれば、誰が立っていても調べるを優先する。
	   扉の所に他のプレイヤーが立っていると、扉を開けたいのに話しかけてしまっていた */
	if (g_pMapInfo->pbyFlg[dwX + g_pMapInfo->nCX * dwY] & MAPFLG_EVENT) {
		return -1;
	}
	return nChar;
}

/* ========================================================================= */
/* 関数名：IsSKeyCounterTalk												 */
/* 内容：Sキーでカウンター越しに話しかける相手がいるか						 */
/*		 目の前がカウンターで、その向こうに話せる相手がいる時 TRUE			 */
/*		 足元にイベントがあっても、この時は話すを優先する					 */
/*		 （戦場ゲーム・すごろくの間は話さない）								 */
/* ========================================================================= */
BOOL IsSKeyCounterTalk(void)
{
	PCHARINFO pChar, pChar2;
	DWORD dwX, dwY;
	int nChar;

	if ((g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ())) {
		return FALSE;
	}
	pChar = g_aCharInfo[g_nMyCharID];
	if ((pChar->abySubStatus[0] == SUBGAMEID_WAR) ||
		(pChar->abySubStatus[0] == SUBGAMEID_SUGOROKU)) {
		return FALSE;
	}
	nChar = GetSKeyTalkChar ();
	if (nChar < 0) {
		return FALSE;
	}
	pChar2 = g_aCharInfo[nChar];
	dwX = pChar->dwX + anPosAddTblX[pChar->byDirection];
	dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];
	/* 相手が目の前のマスにいる時はカウンター越しではない */
	if ((pChar2->dwX == dwX) && (pChar2->dwY == dwY)) {
		return FALSE;
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：PuzzleSeatNpcHere												 */
/* 内容：落ち物パズルの台の「座る場所」のマスに立っているか					 */
/*		 台NPC（台詞 @p…）は見えないので、台NPCの前に立たなくても、台詞の			 */
/*		 9・10 番目（sdx,sdy。省略は台NPCの 1 つ下）で決まる座る場所のマスに立って	 */
/*		 S キーを押せば座れる（向きは問わない）。座る場所の外では見つけない			 */
/*		 ピンボールの台は、台の設定（座る場所）をサーバーが盤の状態と一緒に送ってくる		 */
/*		 ので、そちらで調べる（PinballSeatNpcHere。台の設定は台詞ではなくサブゲーム情報）	 */
/*		 戻り値：見つけた台NPCのキャラ番号（無ければ -1）						 */
/* ========================================================================= */
static int PuzzleSeatNpcHere(PCHARINFO pChar)
{
	int i, nCount = g_aCharInfo.GetSize (), nSdx, nSdy;

	for (i = 0; i < nCount; i ++) {
		PCHARINFO pNpc = (PCHARINFO)g_aCharInfo[i];
		if ((pNpc == pChar) || (pNpc->byNpcType == NPCTYPE_INIT) || !pNpc->pszNpcSpeech ||
			(pNpc->pszNpcSpeech[0] != '@') || (pNpc->pszNpcSpeech[1] != 'p')) {
			continue;
		}
		PuzzleSeatOffset (pNpc->pszNpcSpeech, &nSdx, &nSdy);
		if (((int)pNpc->dwX + nSdx == (int)pChar->dwX) && ((int)pNpc->dwY + nSdy == (int)pChar->dwY)) {
			return i;
		}
	}
	return PinballSeatNpcHere (pChar);
}

/* ========================================================================= */
/* 関数名：JanSeatNpcHere													 */
/* 内容：SBOじゃんの台（台詞 @j…）の「座る場所」のマスに立っているか				 */
/*		 座る場所は台NPCのマスから common/Janjan.h の JanjanSeatOffset の 4 か所		 */
/*		 （台NPCは見えない。台NPCの前に立たなくても、座る場所のマスで S キーを押せば座れる）	 */
/*		 戻り値：見つけた台NPCの配列番号（無ければ -1）							 */
/* ========================================================================= */
static int JanSeatNpcHere(PCHARINFO pChar)
{
	int i, nSeat, nCount = g_aCharInfo.GetSize (), nSdx, nSdy;

	for (i = 0; i < nCount; i ++) {
		PCHARINFO pNpc = (PCHARINFO)g_aCharInfo[i];
		if ((pNpc == pChar) || (pNpc->byNpcType == NPCTYPE_INIT) || !pNpc->pszNpcSpeech ||
			(pNpc->pszNpcSpeech[0] != '@') || (pNpc->pszNpcSpeech[1] != 'j')) {
			continue;
		}
		for (nSeat = 0; nSeat < JANJAN_SEATS; nSeat ++) {
			JanjanSeatOffset (nSeat, &nSdx, &nSdy);
			if (((int)pNpc->dwX + nSdx == (int)pChar->dwX) && ((int)pNpc->dwY + nSdy == (int)pChar->dwY)) {
				return i;
			}
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：MazeSeatNpcHere													 */
/* 内容：迷路対戦の台の「座る場所」のマスに立っているか						 */
/*		 クライアントは台の設定（サブゲーム情報）を持たないので、サーバーから届いている	 */
/*		 盤の状態（CMD_MAZESTATE）の席の位置（sSeatX/Y。席1・席2）で調べる			 */
/*		 どちらかの席のマスに立って S キーを押せば座れる（向きは問わない。どちらの席かはサーバーが決める。	 */
/*		 座れるかどうかを決めるのもサーバー）											 */
/*		 戻り値：座る場所なら TRUE（*pdwTblID に台NPCのテーブルID）						 */
/* ========================================================================= */
static BOOL MazeSeatNpcHere(PCHARINFO pChar, DWORD *pdwTblID)
{
	int i, j;
	CMDPARA_MAZESTATE St;

	for (i = 0; i < MAZE_VIEW_MAX; i ++) {
		if (!GetMazeState (i, &St)) {
			continue;
		}
		for (j = 0; j < 2; j ++) {
			if (((int)pChar->dwX == (int)St.sSeatX[j]) && ((int)pChar->dwY == (int)St.sSeatY[j])) {
				*pdwTblID = St.dwNpc;
				return TRUE;
			}
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：CmdProcSKey														 */
/* 内容：Sキーの処理（調べる・話す・扉）									 */
/*		 足元にイベントがある時は今まで通り調べる。							 */
/*		 目の前に話しかけられるキャラがいれば「話す」。						 */
/*		 それ以外は「調べる」（目の前の扉はサーバーが開けてくれる）			 */
/*		 戻り値：決定音を鳴らす時 TRUE										 */
/* ========================================================================= */
BOOL CmdProcSKey(void)
{
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	/* 迷路対戦の台の座る場所に立っている時は、座る（無料の台。チケットの台は案内が出るだけで、チケットを使うのはサーバーが決める。台NPCは目の前でなくてよい。座ると CMD_MAZESTATE が届く） */
	if (g_aCharInfo.GetSize () > 0) {
		DWORD dwMazeNpc;
		if (MazeSeatNpcHere (pChar, &dwMazeNpc)) {
			SendCmdTALKRAND (dwMazeNpc);
			return TRUE;
		}
	}

	/* 落ち物パズルの台の座る場所に立っている時は、座る（コインを使うのはサーバーが決める。台NPCは目の前でなくてよい） */
	if (g_aCharInfo.GetSize () > 0) {
		int nPuzzle = PuzzleSeatNpcHere (pChar);
		if (nPuzzle >= 0) {
			SendCmdTALKRAND (((PCHARINFO)g_aCharInfo[nPuzzle])->dwTblID);
			return TRUE;
		}
		/* SBOじゃんの台の座る場所に立っている時も座る（座ると CMD_JANSTATE が届く） */
		nPuzzle = JanSeatNpcHere (pChar);
		if (nPuzzle >= 0) {
			SendCmdTALKRAND (((PCHARINFO)g_aCharInfo[nPuzzle])->dwTblID);
			return TRUE;
		}
	}

	/* 足元にイベントがある時は調べる。
	   ただしカウンター越しに話せる相手がいる時は話す（爆弾亭のカウンター前の椅子のように、
	   乗っている間だけ机にグラスが出るイベントがあると、話しかけられなかった） */
	if (g_pMapInfo->pbyFlg[pChar->dwX + g_pMapInfo->nCX * pChar->dwY] & MAPFLG_EVENT) {
		if (IsSKeyCounterTalk ()) {
			CmdProcHanasu (NULL);
			return TRUE;
		}
		return CmdProcSiraberu (NULL);
	}

	/* 戦場ゲーム・すごろくの間は「話す」コマンドが無いので今まで通り調べるだけ */
	if ((pChar->abySubStatus[0] != SUBGAMEID_WAR) &&
		(pChar->abySubStatus[0] != SUBGAMEID_SUGOROKU)) {
		/* 目の前に誰かいれば話す（掲示板などは調べる） */
		if (GetSKeyTalkChar () >= 0) {
			CmdProcHanasu (NULL);
			return TRUE;
		}
	}

	/* 調べる（目の前の扉もここで開く） */
	return CmdProcSiraberu (NULL);
}

/* ========================================================================= */
/* 関数名：SiraberuQuestNpc													 */
/* 内容：足元に依頼の見える物(@q)があれば話しかけたことにする				 */
/*		 （見える宝箱は上に乗れるので、乗って調べても開けられるように）		 */
/*		 戻り値：見つけて知らせた時 TRUE									 */
/* ========================================================================= */
static BOOL SiraberuQuestNpc(PCHARINFO pChar)
{
	int i, nCount = g_aCharInfo.GetSize ();

	for (i = 0; i < nCount; i ++) {
		PCHARINFO pTmp = (PCHARINFO)g_aCharInfo[i];
		if ((pTmp == pChar) || (pTmp->byNpcType != NPCTYPE_QUESTNPC)) {
			continue;
		}
		if ((pTmp->dwX != pChar->dwX) || (pTmp->dwY != pChar->dwY)) {
			continue;
		}
		if ((pTmp->pszNpcSpeech == NULL) || (pTmp->pszNpcSpeech[0] != '@') || (pTmp->pszNpcSpeech[1] != 'q')) {
			continue;
		}
		SendCmdTALKRAND (pTmp->dwTblID);
		return TRUE;
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：IsFrontMimic														 */
/* 内容：目の前のマスに宝箱の敵（正体前）がいるか							 */
/*		 いる時は調べるでサーバーへ問い合わせる（サーバーが正体を現させる）	 */
/* ========================================================================= */
static BOOL IsFrontMimic(PCHARINFO pChar)
{
	int i, nCount = g_aCharInfo.GetSize ();
	DWORD dwX = pChar->dwX + anPosAddTblX[pChar->byDirection];
	DWORD dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];

	for (i = 0; i < nCount; i ++) {
		PCHARINFO pTmp = (PCHARINFO)g_aCharInfo[i];
		if ((pTmp != pChar) && (pTmp->byNpcType == NPCTYPE_MIMIC) &&
			CheckCharX (pTmp, pTmp->dwX, dwX) && (pTmp->dwY == dwY)) {
			return TRUE;
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：IsSnowPickupPos													 */
/* 内容：その場所で雪をつかめるか											 */
/*		 足跡(雪)のマスに加えて、雪原に生えた木の上など「隠れる」マスでも、	 */
/*		 2 マス以内に足跡(雪)のマスがあれば雪の上とみなす。					 */
/*		 パーツの当たり判定は 1 つしか持てず、隠れるマスは足跡(雪)にできない	 */
/*		 ため（以前は木の下に入ると雪がつかめなかった）						 */
/* 日付：2026/11/18															 */
/* ========================================================================= */
static BOOL IsSnowPickupPos(DWORD dwX, DWORD dwY)
{
	int x, y, nCX, nCY;
	BYTE byHitType;

	nCX = g_pMapInfo->nCX;
	nCY = g_pMapInfo->nCY;
	if ((int)dwX < 0 || (int)dwX >= nCX || (int)dwY < 0 || (int)dwY >= nCY) {
		return FALSE;
	}
	byHitType = g_pMapPartsInfo[g_pMapInfo->pwMap[dwX + dwY * nCX]].byHitType;
	if (byHitType == PARTSHIT_FOOTMARK_SNOW) {
		return TRUE;
	}
	/* 上を歩ける「隠れる」マスだけ、周りを見る */
	if ((byHitType != PARTSHIT_HIDE1) && (byHitType != PARTSHIT_HIDE3) &&
		(byHitType != PARTSHIT_HIDE5) && (byHitType != PARTSHIT_HIDE7)) {
		return FALSE;
	}
	for (y = (int)dwY - 2; y <= (int)dwY + 2; y ++) {
		for (x = (int)dwX - 2; x <= (int)dwX + 2; x ++) {
			if (abs (x - (int)dwX) + abs (y - (int)dwY) > 2) {
				continue;
			}
			if (x < 0 || x >= nCX || y < 0 || y >= nCY) {
				continue;
			}
			if (g_pMapPartsInfo[g_pMapInfo->pwMap[x + y * nCX]].byHitType == PARTSHIT_FOOTMARK_SNOW) {
				return TRUE;
			}
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：CmdProcSiraberu													 */
/* 内容：コマンド処理(調べる)												 */
/* 日付：2003/07/12															 */
/* ========================================================================= */
BOOL CmdProcSiraberu(PWNDINFO pWnd)
{
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	DWORD dwX, dwY;
	BYTE byFlg = 0;
	BOOL bResult;

	bResult = TRUE;
	if (g_aCharInfo[g_nMyCharID]->dwTargetTblID3 != -1) {
		PWNDINFO pWndTmp;
		pWndTmp = MakeWindowMSG ("今は調べることができません。@2", FALSE);
		g_WndInfo.Add (pWndTmp);
		g_dwActiveMsgID = pWndTmp->dwID;
		goto Exit;
	}

	if (pWnd) {
		pWnd->byAnime = 1;
		pWnd->dwTimeDrawStart = 0;
	}

	dwX = pChar->dwX;
	dwY = pChar->dwY;

	/* 地面に何かある？ */
	if (g_pMapInfo->pbyFlg[pChar->dwX + g_pMapInfo->nCX * pChar->dwY] & MAPFLG_ITEM) {

	}

	/* 足元に依頼の宝箱などがあれば、マップの仕掛けより先にそちらを調べる（返事はサーバーから届く） */
	if (SiraberuQuestNpc (pChar)) {
		/* 話した時と同じくコマンドウィンドウを閉じる */
		int nNo = GetWindowID (g_dwMsgIDCommand);
		if (nNo >= 0) {
			EraseWindow ((PWNDINFO)g_WndInfo[nNo]);
			g_dwMsgIDCommand = 0;
			g_bDraw = TRUE;
		}
		goto Exit;
	}

	dwX = pChar->dwX;
	dwY = pChar->dwY;
	if (g_pMapInfo->pbyFlg[dwX + g_pMapInfo->nCX * dwY] & MAPFLG_EVENT) {
		byFlg = 1;
		/* サーバーにイベント問い合わせ */
		if (SendCmdEVENTCHECK (1) == FALSE) {
			byFlg = 2;
		}

	} else {
		dwX = pChar->dwX + anPosAddTblX[pChar->byDirection];
		dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];
		if (pChar->dwX >= 0 && pChar->dwX < (DWORD)g_pMapInfo->nCX &&
			pChar->dwY >= 0 && pChar->dwY < (DWORD)g_pMapInfo->nCY) {
			if ((g_pMapInfo->pbyFlg[dwX + g_pMapInfo->nCX * dwY] & MAPFLG_EVENT) || IsFrontMimic (pChar) || MapSwapIsExamine ((int)dwX, (int)dwY)) {
				byFlg = 1;
				/* サーバーにイベント問い合わせ */
				if (SendCmdEVENTCHECK (2) == FALSE) {
					byFlg = 2;
				}
			}
		}
	}

	if (byFlg == 0) {
		/* 雪の上？（雪原の木の下など、隠れるマスでも周りが雪ならつかめる） */
		if (IsSnowPickupPos (pChar->dwX, pChar->dwY)) {
			DWORD dwTime = timeGetTime ();
			if (abs (g_dwTimeLastThrow - dwTime) > 2000) {
				g_dwTimeLastThrow = dwTime;
				if (g_bSnowCharge) {
					SendCMDTHROWSNOW ();
					g_bSnowCharge = FALSE;
				} else {
					g_bSnowCharge = TRUE;
					g_dwTimeLastThrow = 0;
				}
			}
			bResult = FALSE;

		} else {
			PWNDINFO pWndTmp;

			/* SBOじゃんの卓が近くにある（観戦・席に立っている）時は、何も見つからない代わりに役の一覧（遊び方）を開く */
			if (JanHelpCanOpen ()) {
				JanHelpToggle ();
				goto Exit;
			}
			pWndTmp = MakeWindowMSG ("何も見つかりませんでした。@2", FALSE);
			g_WndInfo.Add (pWndTmp);
			g_dwActiveMsgID = pWndTmp->dwID;
		}
	}

Exit:
	return bResult;
}

/* ========================================================================= */
/* 関数名：ChatMsgProc														 */
/* 内容：発言メッセージ処理													 */
/* 日付：2004/05/08															 */
/* ========================================================================= */
void ChatMsgProc(LPCTSTR pszMsg)
{
	LPSTR pszMsgTmp = NULL;
	BOOL bProc = FALSE;
	BYTE byType = SPEECHCMD_AROUND;
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	if (strlen (pszMsg) == 0) {
		goto ChatMsgProc_END;
	}

	/* 管理人権限？ */
	if (pChar->byAdminLV == ADMINLV_ADMINISTRATOR) {
		BOOL bShift = (GetKeyState (VK_SHIFT) & 0x8000) ? TRUE : FALSE;
		BOOL bCtrl = (GetKeyState (VK_CONTROL) & 0x8000) ? TRUE : FALSE;
#ifdef __EMSCRIPTEN__
		/* ブラウザ版：チャット欄などから渡された Shift/Ctrl を使う */
		if (g_nWebSpeechKeyMod >= 0) {
			bShift = (g_nWebSpeechKeyMod == 1) ? TRUE : FALSE;
			bCtrl = (g_nWebSpeechKeyMod == 2) ? TRUE : FALSE;
		}
#endif
		/* 一斉放送？ */
		if (bShift) {
			byType = SPEECHCMD_ALL;

		/* 管理者用内線？ */
		} else if (bCtrl) {
			byType = SPEECHCMD_GM;
		}
	}

	/* 1 文字目が 1 バイト文字？ */
	if (SboTextCharLen (pszMsg) <= 1) {
		/* 一文字目のコマンドチェック */
		switch ((BYTE)pszMsg[0]) {
		case '#':		/* 吹き出しコマンド */
			{
				char szBuf3[5];
				BYTE byID = 0;

				if (strlen (pszMsg) > 3) {
					break;
				}

				wsprintf (szBuf3, "%s", &pszMsg[1]);
				byID = atoi (szBuf3);
				/* ちゃんとした値になってる？ */
				if (byID && (byID <= MAX_COMEFC)) {
					/* 吹き出しコマンド送信 */
					SendCmdCOMEFC (byID);
					bProc = TRUE;
					break;
				}
			}
			break;

		case '$':		/* エフェクト指定コマンド */
			{
				BYTE byID = 0;
				char szBuf[6], chType = 0;
				int i, nLen = strlen (pszMsg);
				if (nLen > 5) {
					break;
				}

				strcpy (szBuf, pszMsg);
				for (i = 1; i < nLen; i ++) {
					if (szBuf[i] == '-') {
						szBuf[i] = 0;
						/* 自分に使う？ */
						if (szBuf[i + 1] == '1') {
							chType = 1;
						/* 前のキャラに使う？ */
						} else if (szBuf[i + 1] == '2') {
							chType = 2;
						}
						break;
					}
				}
				byID = (BYTE)atoi (&szBuf[1]);
				/* ちゃんとした値になってる？ */
				if ((byID == 0) || (byID > g_EfcInfo.GetCount ())) {
					break;
				}

				/* エフェクトコマンド送信 */
				g_byUseEfcID = byID;
				if (chType) {
					SendCmdEFCREQ (chType - 1, g_byUseEfcID);
				}
				bProc = TRUE;
			}
			break;

		case '!':		/* マップ内放送 */
			/* マップ内放送が許可されてる？ */
			if ((g_pMapInfo->byFlg & MAPFLG_SPEECH) ||
				g_aCharInfo[g_nMyCharID]->byGhost == CHARGHOST_DEFSPECTATOR) {
				byType = SPEECHCMD_MAP;
				pszMsg ++;
			}
			break;

		case '%':		/* パーティ発言（画面内の人＋画面外の仲間に届く） */
			if (g_aPartyInfo.GetSize () > 0) {
				byType = SPEECHCMD_PARTY;
				pszMsg ++;
			} else {
				AddSysMsg ("パーティに入っていません。", RGB (255, 255, 255));
				bProc = TRUE;
			}
			break;

		case '<':		/* 画面内放送 */
			/* マップ内放送が許可されてる？ */
			if (g_pMapInfo->byFlg & MAPFLG_SPEECH) {
				byType = SPEECHCMD_SCREENCHAR;
				pszMsg ++;
			}
			break;

		case '/':		/* メッセージコマンド */
			{
				int i,
					nPara = 0,
					nLen = strlen (pszMsg);

				/* パラメータの位置 */
				for (i = 0; i < nLen; i ++) {
					if ((BYTE)pszMsg[i] == ' ') {
						nPara = i + 1;
						if (nPara >= nLen) {
							nPara = 0;
						}
						break;
					}
				}

				int nTmp = nLen;
				if (nPara) {
					nTmp = nPara - 2;
				}

				/* コマンド名の検索 */
				BYTE byCmdID = 0;
				LPSTR pszTmp = new char[nTmp + 1];
				ZeroMemory (pszTmp, nTmp + 1);
				strncpy (pszTmp, &pszMsg[1], nTmp);
				/* サイコロ */
				if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_DICE]) == 0) {
					byCmdID = MSGCMD_DICE;
					int nParaTmp = 1;

					if (nPara) {
						nParaTmp = atoi (&pszMsg[nPara]);
						nParaTmp = min (6, nParaTmp);
						nParaTmp = max (1, nParaTmp);
					}

					if (nParaTmp == 1) {
						SendCmdMSGCMD_0 (byCmdID);
					} else {
						SendCmdMSGCMD_1 (byCmdID, nParaTmp);
					}
					bProc = TRUE;
				/* ケノ */
				} else if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_KENO]) == 0) {
					byCmdID = MSGCMD_KENO;
					SendCmdMSGCMD_0 (byCmdID);
					bProc = TRUE;
				/* コイン */
				} else if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_COIN]) == 0) {
					byCmdID = MSGCMD_COIN;
					SendCmdMSGCMD_0 (byCmdID);
					bProc = TRUE;
				/* 戦場ゲーム */
				} else if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_WDICE]) == 0) {
					byCmdID = MSGCMD_WDICE;
					SendCmdMSGCMD_0 (byCmdID);
					bProc = TRUE;
				/* サイコロ(1～6を2個) */
				} else if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_2D6]) == 0) {
					byCmdID = MSGCMD_2D6;
					SendCmdMSGCMD_0 (byCmdID);
					bProc = TRUE;
				/* サイコロ(1～6を3個) */
				} else if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_3D6]) == 0) {
					byCmdID = MSGCMD_3D6;
					SendCmdMSGCMD_0 (byCmdID);
					bProc = TRUE;
				/* サイコロ(1～10) */
				} else if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_1D10]) == 0) {
					byCmdID = MSGCMD_1D10;
					SendCmdMSGCMD_0 (byCmdID);
					bProc = TRUE;
				/* サイコロ(1～20) */
				} else if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_1D20]) == 0) {
					byCmdID = MSGCMD_1D20;
					SendCmdMSGCMD_0 (byCmdID);
					bProc = TRUE;
				/* 最も人が集まっている場所（返事はサーバーから自分にだけ届く） */
				} else if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_WHERE]) == 0) {
					SendCmdMSGCMD_0 (MSGCMD_WHERE);
					bProc = TRUE;
				/* 現在時刻 */
				} else if (strcmp (pszTmp, aMsgCmdTbl[MSGCMD_CLOCK]) == 0) {
					SYSTEMTIME sysTime;

					GetLocalTime (&sysTime);
					pszMsgTmp = new char[40];
					wsprintf (pszMsgTmp, "%02d:%02d:%02d", sysTime.wHour, sysTime.wMinute, sysTime.wSecond);
				}

				SAFE_DELETE_ARRAY (pszTmp);
			}
			break;
		}
	}

	switch (g_bySpeechMode) {
	case 1:
		/* マップ内放送が許可されてる？ */
		if (g_pMapInfo->byFlg & MAPFLG_SPEECH) {
			byType = SPEECHCMD_SCREENCHAR;
		}
		break;
	case 2:
		/* マップ内放送が許可されてる？ */
		if ((g_pMapInfo->byFlg & MAPFLG_SPEECH) ||
			g_aCharInfo[g_nMyCharID]->byGhost == CHARGHOST_DEFSPECTATOR) {
			byType = SPEECHCMD_MAP;
		}
		break;
	case 3:
		/* パーティ発言（パーティに入っている時だけ。ほかの記号で種類を選んだ時はそちら） */
		if ((byType == SPEECHCMD_AROUND) && (g_aPartyInfo.GetSize () > 0)) {
			byType = SPEECHCMD_PARTY;
		}
		break;
	}

	/* 記号だけで中身が無い発言は送らない */
	if (pszMsg[0] == 0) {
		bProc = TRUE;
	}

	/* 処理された？ */
	if (bProc) {
		goto ChatMsgProc_END;
	}

	/*************************************
		ここからは通常メッセージの処理
	*************************************/

	if (pszMsgTmp == NULL) {
		pszMsgTmp = new char[strlen (pszMsg) + 1];
		strcpy (pszMsgTmp, pszMsg);
	}

	/* 酔っ払い変換をする？ */
	if (pChar->byDrunkLV > CHARSTATEDRUNK_NONE) {
		char szHenkan1[] = {"たちつてとだぢづでどxさしすせそざじずぜぞ"};
		char szHenkan2[] = {"らりるれろらりるれろxはひふへほはひふへほ"};
		int i, nChar, nChar1, nChar2;
		LPCSTR psz1, psz2;

		for (i = 0; pszMsgTmp[i]; i += nChar) {
			nChar = SboTextCharLen (&pszMsgTmp[i]);
			/* 1 バイト文字は変換しない */
			if (nChar <= 1) {
				continue;
			}

			/* 変換用テーブルを 1 文字ずつ見る（2 つの表は同じ並び） */
			for (psz1 = szHenkan1, psz2 = szHenkan2; *psz1 && *psz2; psz1 += nChar1, psz2 += nChar2) {
				nChar1 = SboTextCharLen (psz1);
				nChar2 = SboTextCharLen (psz2);
				if (*psz1 == 'x') {
					/* 陶酔？ */
					if (pChar->byDrunkLV == CHARSTATEDRUNK_DRANKARD) {
						/* これ以上は変換しない */
						break;
					}
					continue;
				}
				/* 変換文字？（置き換えで長さが変わらない時だけ） */
				if ((nChar1 == nChar) && (nChar2 == nChar) &&
					(memcmp (&pszMsgTmp[i], psz1, nChar) == 0)) {
					CopyMemory (&pszMsgTmp[i], psz2, nChar);
					break;
				}
			}
		}
	}

	/* 使用文字チェック */
	{
		int i, nChar;

		for (i = 0; pszMsgTmp[i]; i += nChar) {
			nChar = SboTextCharLen (&pszMsgTmp[i]);
			/* 制御文字と、UTF-8 として正しくないバイトは「?」にする */
			if ((nChar == 1) && (((BYTE)pszMsgTmp[i] < ' ') || ((BYTE)pszMsgTmp[i] >= 0x80))) {
				pszMsgTmp[i] = '?';
			}
		}
	}

	/* 流れるメッセージ？（パーティ発言は普通の発言として吹き出しにも出すので名前を付けない） */
	if ((byType != SPEECHCMD_AROUND) && (byType != SPEECHCMD_PARTY)) {
		LPSTR pszTmp;
		pszTmp = new char[strlen (pChar->szName) + strlen (pszMsgTmp) + 1 + 1];
		wsprintf (pszTmp, "%s:%s", pChar->szName, pszMsgTmp);

		/* 名前を追加した文字列に置き換える */
		SAFE_DELETE_ARRAY (pszMsgTmp);
		pszMsgTmp = pszTmp;
	}

	SendCmdSPEECH (pszMsgTmp, byType);

ChatMsgProc_END:
	SAFE_DELETE_ARRAY (pszMsgTmp);
}

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <string>
std::string W32TextToUtf8Str(const char *psz, int nLen);		/* ゲーム内の文字列を UTF-8 にする（platform/w32_sjis.cpp） */

/* ========================================================================= */
/* 関数名：SboWebGetPadState												 */
/* 内容：スマホの仮想パッドで今押して効くボタンを返す（ブラウザ版）			 */
/*		 シェル HTML が効かないボタンを隠すのに使う。KeyProc・KeyProcMove・	 */
/*		 KeyProcDead・KeyProcMSG が実際にキーを使う条件に合わせている		 */
/*		 戻り値：1=調べる(S) 2=表示(Tab) 4=戦闘(Ctrl) 8=Sが話すになる 16=戦闘モード中 32=Zで得点板に名前 の組み合わせ */
/* ========================================================================= */
#define PADSTATE_SIRABERU	(0x01)
#define PADSTATE_VIEW		(0x02)
#define PADSTATE_BATTLE		(0x04)
#define PADSTATE_HANASU		(0x08)	/* 目の前に話せる相手がいる（「調べる」ボタンを「話す」と表示） */
#define PADSTATE_BATTLEMODE	(0x10)	/* 戦闘モード中（「決定」を「攻撃」、「キャンセル」を「構え」と表示） */
#define PADSTATE_SCORE		(0x20)	/* 目の前に得点板がある（「キャンセル」を「名前」と表示。Z で名前を付ける） */
#define PADSTATE_MAP		(0x40)	/* 探索マップが使える場所（テーマで作ったダンジョンの範囲の中。「地図」ボタンを出す） */
#define PADSTATE_PINBALL	(0x100)	/* PADSTATE_PUZZLE と一緒に付く：ピンボールの席（十字キーの左右＝フリッパー・下＝打ち出し。決定ボタンは → を送って右フリッパー（sbocli.html の padTarget。キーボードの X は左フリッパー）、キャンセル(Z)は隠す） */
#define PADSTATE_JAN		(0x200)	/* SBOじゃんの席に座っている（「決定(X)」と「キャンセル(席を立つ)」と十字キーだけ出す。キャンセルは ESC を送る） */
#define PADSTATE_MAZE		(0x400)	/* 迷路対戦の席に座っている（「調べる(S)」を「やめる」、「決定(X)」を「かべ」（壁モードでは「おく」）、「キャンセル(Z)」を壁モードの時だけ「向き」と表示） */
#define PADSTATE_MAZEWALL	(0x800)	/* 迷路対戦で壁を置く場所を選んでいる（PADSTATE_MAZE と一緒に付く） */
#define PADSTATE_PINBALLSEL	(0x1000)	/* PADSTATE_PUZZLE・PADSTATE_PINBALL と一緒に付く：ピンボールの盤の選択モード（十字キーの左右で盤を選ぶ。決定ボタンは → ではなく X のまま送って「開始」、キャンセルは ESC を送って「席を立つ」） */
#define PADSTATE_PUZZLE		(0x80)	/* 落ち物パズルの席に座っている（「調べる(S)」は隠し、「決定(X)」を「右回し」、「キャンセル(Z)」を「左回し」と表示。表示・戦闘・地図は隠す） */

static int SboWebGetPadStateBase(void)
{
	PCHARINFO pChar;
	int nRet, nBattle;

	/* マップにいない（ログイン・キャラ選択など）時はどれも効かない */
	if ((g_byGameState < GAMESTATE_MOVE) || (g_byGameState == GAMESTATE_CONNECTLOST)) {
		return 0;
	}
	if ((g_pMapInfo == NULL) || (g_pMapInfo->pwMap == NULL)) {
		return 0;
	}
	if ((g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ())) {
		return 0;
	}
	/* 発言の入力欄を出している間はどれも効かない */
	if (g_bSpeech) {
		return 0;
	}
	/* 落ち物パズルの席に座っている間は、右回し(X)・左回し(Z)だけ */
	if (IsPuzzleSeated ()) {
		return IsPinballSeated () ? (PADSTATE_PUZZLE | PADSTATE_PINBALL | (IsPinballSelecting () ? PADSTATE_PINBALLSEL : 0)) : PADSTATE_PUZZLE;
	}
	/* SBOじゃんの席に座っている間は、決定(X)・席を立つ・十字キーだけ */
	if (IsJanSeated ()) {
		return PADSTATE_JAN | PADSTATE_SIRABERU;		/* 調べる(S) を「遊び方」（役の一覧）にする */
	}
	/* 迷路対戦の席に座っている間は、矢印・かべ(X)・向き(Z)・やめる(S は ESC として送る) */
	if (IsMazeSeated ()) {
		int nMode, nX, nY, nO;
		GetMazeCursor (&nMode, &nX, &nY, &nO);
		return PADSTATE_MAZE | PADSTATE_SIRABERU | ((nMode == MAZEMODE_WALL) ? PADSTATE_MAZEWALL : 0);
	}

	/* ウィンドウ（コマンド・道具・お店など）を開いている間は、そのウィンドウにキーが渡る。
	   S はメッセージ（NPC のセリフなど）を読み進める時だけ使える */
	pChar = g_aCharInfo[g_nMyCharID];
	/* 戦闘モード中（戦闘コマンドを開いている間も、ボタンの名前と隠すボタンは変えない） */
	nBattle = 0;
	if ((g_pMapInfo->byFlg & MAPFLG_BATTLE) && g_bBattleMode && (pChar->abySubStatus[0] == 0) &&
		(pChar->byCharState != CHARSTATE_DEAD)) {
		nBattle = PADSTATE_BATTLEMODE;
	}
	if (g_dwActiveMsgID) {
		int nID = GetWindowID (g_dwActiveMsgID);
		if ((nID >= 0) && (nID < g_WndInfo.GetSize ()) && (g_WndInfo[nID]->nType == WNDTYPE_MSG)) {
			return PADSTATE_SIRABERU | nBattle;
		}
		return nBattle;
	}

	/* 死んでいる間は表示の切り替えだけ */
	if (pChar->byCharState == CHARSTATE_DEAD) {
		return PADSTATE_VIEW;
	}

	nRet = PADSTATE_VIEW;
	/* 爆弾ゲームでは、試合をしていないゲームマスターの設定にだけ使う */
	if (pChar->abySubStatus[0] == SUBGAMEID_BOMB) {
		PSUBSTATUS_BOMB pSubStatus = (PSUBSTATUS_BOMB)pChar->abySubStatus;
		if (pSubStatus->byFlgGameMaster && !pSubStatus->byFlgEntry) {
			nRet |= PADSTATE_SIRABERU;
		}
	} else {
		nRet |= PADSTATE_SIRABERU;
		/* Sキーで話す相手がいるか（CmdProcSKey と同じ条件） */
		if (((g_pMapInfo->pbyFlg == NULL) ||
			((g_pMapInfo->pbyFlg[pChar->dwX + g_pMapInfo->nCX * pChar->dwY] & MAPFLG_EVENT) == 0)) &&
			(pChar->abySubStatus[0] != SUBGAMEID_WAR) &&
			(pChar->abySubStatus[0] != SUBGAMEID_SUGOROKU) &&
			(GetSKeyTalkChar () >= 0)) {
			nRet |= PADSTATE_HANASU;
		/* 足元にイベントがあっても、カウンター越しに話せる相手がいれば話す */
		} else if (IsSKeyCounterTalk ()) {
			nRet |= PADSTATE_HANASU;
		}
		/* Z キーで得点板（雪合戦場の HP パネル）に名前を付けられるか（KeyProcMove と同じ条件） */
		if ((pChar->abySubStatus[0] == 0) && (pChar->byTurnLV == 0) && (pChar->dwTimeTurnLV == 0) &&
			(pChar->dwTimeTurnMagicLV == 0) && (GetFrontScoreChar () >= 0)) {
			nRet |= PADSTATE_SCORE;
		}
	}
	/* 戦闘モードは戦闘できるマップでだけ切り替えられる */
	if (g_pMapInfo->byFlg & MAPFLG_BATTLE) {
		nRet |= PADSTATE_BATTLE;
	}
	return nRet | nBattle;
}

/* 本体は SboWebGetPadStateBase。探索マップが使える場所で、歩ける状態（「表示」が効く時）なら「地図」ボタンも出す */
extern "C" EMSCRIPTEN_KEEPALIVE int SboWebGetPadState(void)
{
	int nRet = SboWebGetPadStateBase ();

	if ((nRet & PADSTATE_VIEW) && AutoMapIsAvailable ()) {
		nRet |= PADSTATE_MAP;
	}
	return nRet;
}

/* ========================================================================= */
/* 関数名：	SboWebChatKinds													 */
/* 内容：	今選べる発言の種類（ブラウザ版）								 */
/*			シェル HTML がチャット欄の送り先切り替え（周り/PT/マップ）に使う	 */
/*			戻り値：1=パーティに入っている 2=マップ内放送ができるマップ	 */
/*			の組み合わせ（マップにいない時は 0）							 */
/* ========================================================================= */
extern "C" EMSCRIPTEN_KEEPALIVE int SboWebChatKinds(void)
{
	int nRet = 0;

	if ((g_byGameState < GAMESTATE_MOVE) || (g_byGameState == GAMESTATE_CONNECTLOST)) {
		return 0;
	}
	if (IsSpeechModeEnable (3)) {
		nRet |= 1;
	}
	if (IsSpeechModeEnable (2)) {
		nRet |= 2;
	}
	return nRet;
}

/* ========================================================================= */
/* 関数名：	SboWebGetSpeechMode												 */
/* 内容：	今の発言の種類(g_bySpeechMode)を返す（ブラウザ版）				 */
/*			ゲーム内の発言欄(↑↓)とチャット欄の送り先を同じ値にそろえる	 */
/*			0:普通 1:画面内放送 2:マップ内放送 3:パーティ					 */
/* ========================================================================= */
extern "C" EMSCRIPTEN_KEEPALIVE int SboWebGetSpeechMode(void)
{
	return (int)g_bySpeechMode;
}

/* ========================================================================= */
/* 関数名：	SboWebSetSpeechMode												 */
/* 内容：	発言の種類を切り替える（ブラウザ版。チャット欄の送り先ボタンから）*/
/*			今選べない種類は無視する。戻り値：切り替え後の種類				 */
/* ========================================================================= */
extern "C" EMSCRIPTEN_KEEPALIVE int SboWebSetSpeechMode(int nMode)
{
	if ((nMode < 0) || (nMode >= SPEECHMODE_MAX) || (nMode == (int)g_bySpeechMode)) {
		return (int)g_bySpeechMode;
	}
	if (!IsSpeechModeEnable ((BYTE)nMode)) {
		return (int)g_bySpeechMode;
	}
	g_bySpeechMode = (BYTE)nMode;
	for (int i = 0; i < g_WndInfo.GetSize (); i ++) {
		/* 発言ウィンドウの見出しを描き直す */
		if (g_WndInfo[i]->nType == WNDTYPE_SPEECH) {
			g_WndInfo[i]->dwTimeDrawStart = 0;
		}
	}
	return (int)g_bySpeechMode;
}

/* ========================================================================= */
/* 関数名：	SboWebGetMagicKeyState											 */
/* 内容：	スマホの特技ショートカットのボタン用の状態をJSON(UTF-8)で返す	 */
/*			（ブラウザ版。シェル HTML が0.1秒ごとに読む）					 */
/*			{"fire":1,"reg":0,"b":1,"slots":[{"n":"強打","k":0,"t":0,"d":0},{"e":1},…]}	 */
/*			fire=帯の表示設定が「表示」で、戦闘モード中（装備品・道具の枠が	 */
/*			     あれば戦闘外でも）（押すと発動）							 */
/*			reg =特技の一覧か道具の一覧を開いている（押すとカーソルの特技・道具を登録）*/
/*			b=戦闘モード中 n=名前の頭2文字 k=0攻撃/1回復/2補助/3装備品/4道具	 */
/*			t=0特技/1装備品/2道具 d=暗くする e=空き枠							 */
/*			戻した文字列は次の呼び出しまで有効（解放は不要）				 */
/* ========================================================================= */
extern "C" EMSCRIPTEN_KEEPALIVE const char *SboWebGetMagicKeyState(void)
{
	static std::string strRet;
	PCHARINFO pChar;
	int i, nFire = 0, nReg = 0;

	strRet = "{\"fire\":0,\"reg\":0,\"b\":0,\"slots\":[]}";
	if ((g_byGameState < GAMESTATE_MOVE) || (g_byGameState == GAMESTATE_CONNECTLOST)) {
		return strRet.c_str ();
	}
	if ((g_pMapInfo == NULL) || (g_nMyCharID < 0) || (g_nMyCharID >= g_aCharInfo.GetSize ()) || g_bSpeech) {
		return strRet.c_str ();
	}
	pChar = g_aCharInfo[g_nMyCharID];
	/* ミニゲームに参加中（落ち物パズルの席を含む）は登録の列もショートカットのボタンも出さない */
	if ((pChar->abySubStatus[0] != 0) || IsPuzzleSeated () || IsJanSeated () || IsMazeSeated ()) {
		return strRet.c_str ();
	}
	if (IsMagicListOpen ()) {
		nReg = 1;
	} else if (!g_dwActiveMsgID && IsMagicBandShown (pChar)) {
		nFire = 1;
	}
	if (!nFire && !nReg) {
		return strRet.c_str ();
	}

	strRet = nFire ? "{\"fire\":1,\"reg\":0" : "{\"fire\":0,\"reg\":1";
	strRet += IsBattleModeNow () ? ",\"b\":1,\"slots\":[" : ",\"b\":0,\"slots\":[";
	for (i = 0; i < MAX_MAGICKEY; i ++) {
		char szName[16];
		int nKind;
		BOOL bDark;
		std::string strName;
		size_t j;

		if (i > 0) {
			strRet += ",";
		}
		if (!GetMagicKeySlotLabel (pChar, i, szName, sizeof (szName), &nKind, &bDark)) {
			strRet += "{\"e\":1}";
			continue;
		}
		strRet += "{\"n\":\"";
		/* JSON に入れられる文字だけ通す（引用符・バックスラッシュ・制御文字は落とす） */
		strName = W32TextToUtf8Str (szName, -1);
		for (j = 0; j < strName.size (); j ++) {
			unsigned char c = (unsigned char)strName[j];
			if ((c >= 0x20) && (c != '"') && (c != '\\')) {
				strRet += (char)c;
			}
		}
		strRet += "\",\"k\":";
		strRet += (char)('0' + nKind);
		strRet += ",\"t\":";
		strRet += (char)('0' + ((nKind >= 3) ? (nKind - 2) : 0));		/* 0=特技 1=装備品 2=道具 */
		strRet += ",\"d\":";
		strRet += bDark ? "1" : "0";
		strRet += "}";
	}
	strRet += "]}";
	return strRet.c_str ();
}
#endif

/* ========================================================================= */
/* 関数名：	IsMercMagic														 */
/* 内容：	雇った傭兵にも使える特技か(プレイヤー側の回復・蘇生)			 */
/*			サーバーの IsMercMagic と同じ判定。相手を選ぶ一覧に傭兵を出す	 */
/* 日付：	2026/11/13														 */
/* ========================================================================= */
static BOOL IsMercMagic(PMAGICINFO pInfo)
{
	if ((pInfo->byType != MAGICTYPE_HPUP) && (pInfo->byType != MAGICTYPE_RESURRECTION)) {
		return FALSE;
	}
	return (pInfo->byTarget != MAGICTARGET_NPC);
}

/* ========================================================================= */
/* 特技ショートカット（1〜5 キーに特技を登録して、戦闘モード中にキー1つで使う） */
/* ========================================================================= */

/* ========================================================================= */
/* 関数名：	GetMagicKeyNo													 */
/* 内容：	特技が登録されている枠の番号を返す(0〜MAX_MAGICKEY-1。無ければ -1) */
/* ========================================================================= */
int GetMagicKeyNo(BYTE byMagicID)
{
	int i;

	if (byMagicID == 0) {
		return -1;
	}
	for (i = 0; i < MAX_MAGICKEY; i ++) {
		if (g_abyMagicKey[i] == byMagicID) {
			return i;
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：	IsMagicLearned													 */
/* 内容：	今の職業で、その特技を覚えているか								 */
/*			（転職すると覚えている特技が入れ替わるので、登録だけ残る枠がある）	 */
/* ========================================================================= */
BOOL IsMagicLearned(PCHARINFO pChar, BYTE byMagicID)
{
	int i;

	if (byMagicID == 0) {
		return FALSE;
	}
	for (i = 0; i < MAX_USEMAGIC; i ++) {
		if (pChar->abyMagic[i] == byMagicID) {
			return TRUE;
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：	GetMagicKeyKind													 */
/* 内容：	帯の色分け用の種類を返す(0=HPを減らす攻撃 1=回復 2=それ以外の補助)	 */
/* ========================================================================= */
int GetMagicKeyKind(PMAGICINFO pInfo)
{
	switch (pInfo->byType) {
	case MAGICTYPE_HPDOWN:
	case MAGICTYPE_HPDOWNAT:
	case MAGICTYPE_HPDOWNHPCOST:
	case MAGICTYPE_HPDOWNRATE:
		return 0;
	case MAGICTYPE_HPUP:
	case MAGICTYPE_RESURRECTION:
		return 1;
	}
	return 2;
}

/* ========================================================================= */
/* 関数名：	GetMagicShortName												 */
/* 内容：	特技名から「（１体・前１マス）」のような後ろの説明を除いた名前を取る */
/* ========================================================================= */
static void GetMagicShortName(PMAGICINFO pInfo, LPSTR pszDst, int nSize)
{
	int nLen = 0;

	while (pInfo->szName[nLen]) {
		if (((BYTE)pInfo->szName[nLen] == 0xEF) && ((BYTE)pInfo->szName[nLen + 1] == 0xBC) && ((BYTE)pInfo->szName[nLen + 2] == 0x88)) {
			break;		/* 全角の「（」(UTF-8) */
		}
		if (pInfo->szName[nLen] == '(') {
			break;
		}
		nLen += SboTextCharLen (&pInfo->szName[nLen]);
	}
	nLen = min (nLen, nSize - 1);
	nLen = SboTextFitBytes (pInfo->szName, nLen);
	CopyMemory (pszDst, pInfo->szName, nLen);
	pszDst[nLen] = 0;
}

/* ========================================================================= */
/* 関数名：	RegisterMagicKey												 */
/* 内容：	特技を nNo 番目の枠に登録する（登録のメッセージも出す）			 */
/*			別の特技が入っている枠なら置き換え、同じ特技が入っている枠なら外す。*/
/*			同じ特技が別の枠にあればそちらは外す（重複させない）			 */
/* ========================================================================= */
void RegisterMagicKey(int nNo, BYTE byMagicID)
{
	char szMsg[128], szName[64];
	int i;
	PMAGICINFO pInfo;

	if ((nNo < 0) || (nNo >= MAX_MAGICKEY) || (byMagicID == 0) || (byMagicID >= g_aMagicInfo.GetSize ())) {
		return;
	}
	pInfo = g_aMagicInfo[byMagicID];
	GetMagicShortName (pInfo, szName, sizeof (szName));

	if (g_abyMagicKey[nNo] == byMagicID) {
		g_abyMagicKey[nNo] = 0;
		SendCmdMAGICKEY ((BYTE)nNo, 0, 0);
		_snprintf (szMsg, sizeof (szMsg) - 1, "%d から %s を外しました。", nNo + 1, szName);
	} else {
		for (i = 0; i < MAX_MAGICKEY; i ++) {
			if (g_abyMagicKey[i] == byMagicID) {
				g_abyMagicKey[i] = 0;
			}
		}
		g_abyMagicKey[nNo] = byMagicID;
		g_awKeyItem[nNo] = 0;		/* 装備品・道具が入っていた枠は置き換え */
		SendCmdMAGICKEY ((BYTE)nNo, byMagicID, 0);
		_snprintf (szMsg, sizeof (szMsg) - 1, "%d に %s を登録しました。", nNo + 1, szName);
	}
	szMsg[sizeof (szMsg) - 1] = 0;
	AddSysMsg (szMsg, RGB (255, 255, 255));
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：	IsMagicKeyMode													 */
/* 内容：	1〜5 キーで特技を使える状態か(C キーで特技一覧を開ける条件と同じ)	 */
/* ========================================================================= */
BOOL IsMagicKeyMode(PCHARINFO pChar)
{
	if ((g_pMapInfo == NULL) || ((g_pMapInfo->byFlg & MAPFLG_BATTLE) == 0) || (g_bBattleMode == FALSE)) {
		return FALSE;
	}
	return ((pChar->abySubStatus[0] == 0) && (pChar->dwTimeTurnMagicLV == 0));
}

/* ========================================================================= */
/* 関数名：	IsMagicKeyUsable												 */
/* 内容：	特技が今使えるか(覚えている・戦闘で使える・Mana/HPが足りる)		 */
/*			帯を暗くするかの判定にも使う									 */
/* ========================================================================= */
BOOL IsMagicKeyUsable(PCHARINFO pChar, BYTE byMagicID)
{
	PMAGICINFO pInfo;

	if (pChar->dwTailTblID != (DWORD)-1) {
		return FALSE;
	}
	if ((byMagicID == 0) || (byMagicID >= g_aMagicInfo.GetSize ()) || !IsMagicLearned (pChar, byMagicID)) {
		return FALSE;
	}
	pInfo = g_aMagicInfo[byMagicID];
	if (pInfo->byTypeInfoID == MAGICUSETYPE_WALK) {
		return FALSE;
	}
	if (pInfo->byType == MAGICTYPE_HPDOWNHPCOST) {
		return (pChar->wHP > pInfo->wMana);
	}
	return (pChar->wMana >= pInfo->wMana);
}

/* ========================================================================= */
/* 関数名：	IsMagicBandShown												 */
/* 内容：	戦闘モード中の特技ショートカットの帯を出す状態か				 */
/*			PC の帯の描画(DrawMagicKeyBand)とスマホのボタン(SboWebGetMagicKeyState)の*/
/*			両方がこの関数で決める（出る・出ないが食い違わないように）		 */
/* ========================================================================= */
BOOL IsMagicBandShown(PCHARINFO pChar)
{
	if (!g_bMagicBar || (g_pMapInfo == NULL)) {
		return FALSE;
	}
	if ((pChar->abySubStatus[0] != 0) || (pChar->byCharState == CHARSTATE_DEAD) || IsPuzzleSeated () || IsJanSeated () || IsMazeSeated ()) {
		return FALSE;
	}
	/* 戦闘モード中は出す。戦闘モードでない時は、装備品・道具の枠が1つでもある時だけ出す（特技だけなら今まで通り出さない） */
	if (IsBattleModeNow ()) {
		return TRUE;
	}
	return HasItemKey ();
}

/* ========================================================================= */
/* 関数名：	GetMagicKeySlotLabel											 */
/* 内容：	nNo 番目の枠を帯・ボタンに出す内容を返す						 */
/*			pszName に特技名の頭2文字、*pnKind に色分け(0=攻撃 1=回復 2=補助)、 */
/*			*pbDark に暗くするか(詠唱中・覚えていない・Mana/HP不足)。		 */
/*			枠が空なら FALSE													 */
/* ========================================================================= */
BOOL GetMagicKeySlotLabel(PCHARINFO pChar, int nNo, LPSTR pszName, int nSize, int *pnKind, BOOL *pbDark)
{
	BYTE byMagicID;
	PMAGICINFO pInfo;
	int nLen;

	pszName[0] = 0;
	*pnKind = 2;
	*pbDark = FALSE;
	if ((nNo < 0) || (nNo >= MAX_MAGICKEY)) {
		return FALSE;
	}
	/* 装備品・道具の枠（名前の頭2文字。色は 3=装備品 4=道具。持ち物に無い・装備できない品は暗く） */
	if (g_awKeyItem[nNo] != 0) {
		WORD wItemID = g_awKeyItem[nNo];
		PITEMINFO pItem;
		int nEqu;

		if (!ItemIDValid (wItemID)) {
			return FALSE;
		}
		pItem = g_aItemInfo[wItemID];
		nEqu = GetItemEquSlot (pItem);
		nLen = SboTextFitWidth (ItemNameOf (wItemID), 4);		/* 全角2文字 */
		nLen = min (nLen, nSize - 1);
		CopyMemory (pszName, ItemNameOf (wItemID), nLen);
		pszName[nLen] = 0;
		*pnKind = (nEqu >= 0) ? 3 : 4;
		*pbDark = (FindItemInHand (pChar, wItemID) < 0);
		if (((pItem->byType == ITEMTYPE_USEMAGIC) || ItemUseMovesUser (pItem)) &&
			(pChar->dwTailTblID != (DWORD)-1)) {
			*pbDark = TRUE;
		}
		if ((nEqu >= 0) && !CanEquipItem (pChar, pItem)) {
			*pbDark = TRUE;
		}
		return TRUE;
	}
	byMagicID = g_abyMagicKey[nNo];
	if ((byMagicID == 0) || (byMagicID >= g_aMagicInfo.GetSize ())) {
		return FALSE;
	}
	pInfo = g_aMagicInfo[byMagicID];
	nLen = SboTextFitWidth (pInfo->szName, 4);		/* 全角2文字 */
	nLen = min (nLen, nSize - 1);
	CopyMemory (pszName, pInfo->szName, nLen);
	pszName[nLen] = 0;
	*pnKind = GetMagicKeyKind (pInfo);
	/* 特技の枠は戦闘モード中でなければ使えないので暗くする（装備品・道具の枠がある時だけ戦闘外でも帯が出る） */
	*pbDark = (pChar->dwTimeTurnMagicLV != 0) || !IsMagicKeyUsable (pChar, byMagicID) || !IsBattleModeNow ();
	return TRUE;
}

/* ========================================================================= */
/* 関数名：	IsMagicListOpen													 */
/* 内容：	特技の一覧（戦闘の特技一覧・「強さ」の特技一覧。カーソルを合わせて	 */
/*			1〜5 キーで登録できる画面）を今開いているか						 */
/* ========================================================================= */
static BOOL IsMagicListOpen(void)
{
	int nNo;

	if (!g_dwActiveMsgID) {
		return FALSE;
	}
	nNo = GetWindowID (g_dwActiveMsgID);
	if ((nNo < 0) || (nNo >= g_WndInfo.GetSize ())) {
		return FALSE;
	}
	/* 道具の一覧は、入れ替えを選んでいる間は登録できない */
	if ((g_WndInfo[nNo]->nType == WNDTYPE_COMMANDITEM) || (g_WndInfo[nNo]->nType == WNDTYPE_COMMANDITEMBATTLE)) {
		return (g_WndInfo[nNo]->dwData == 0);
	}
	/* 「強さ」の特技の一覧も、入れ替えを選んでいる間は登録できない */
	if (g_WndInfo[nNo]->nType == WNDTYPE_STATUSMAGIC) {
		return (g_WndInfo[nNo]->dwData == 0);
	}
	return (g_WndInfo[nNo]->nType == WNDTYPE_COMMANDMAGICBATTLE);
}

/* ========================================================================= */
/* 関数名：	UseMagicKey														 */
/* 内容：	nNo 番目の枠の特技を、特技一覧から選んだ時と同じ流れで使う		 */
/*			相手を選ぶ特技は、敵向きなら自動ゲージで狙っている敵(無ければ	 */
/*			目の前の敵)、味方向きなら自分に使う								 */
/*			使えない時は何もせずシステムメッセージを出す					 */
/* ========================================================================= */
void UseMagicKey(PCHARINFO pChar, int nNo)
{
	BYTE byMagicID;
	PMAGICINFO pInfo;
	char szMsg[128];
	DWORD dwTarget = 0;
	BOOL bSelect = FALSE;

	if ((nNo < 0) || (nNo >= MAX_MAGICKEY)) {
		return;
	}
	byMagicID = g_abyMagicKey[nNo];
	if ((byMagicID == 0) || (byMagicID >= g_aMagicInfo.GetSize ())) {
		_snprintf (szMsg, sizeof (szMsg) - 1, "%d には特技が登録されていません。", nNo + 1);
		szMsg[sizeof (szMsg) - 1] = 0;
		AddSysMsg (szMsg, RGB (255, 255, 255));
		return;
	}
	if (RejectTailingMagic (pChar)) {
		return;
	}
	pInfo = g_aMagicInfo[byMagicID];

	if (!IsMagicLearned (pChar, byMagicID)) {
		_snprintf (szMsg, sizeof (szMsg) - 1, "%s は今は覚えていません。", pInfo->szName);
		szMsg[sizeof (szMsg) - 1] = 0;
		AddSysMsg (szMsg, RGB (255, 255, 255));
		return;
	}
	if (pInfo->byTypeInfoID == MAGICUSETYPE_WALK) {
		_snprintf (szMsg, sizeof (szMsg) - 1, "%s は戦闘中は使えません。", pInfo->szName);
		szMsg[sizeof (szMsg) - 1] = 0;
		AddSysMsg (szMsg, RGB (255, 255, 255));
		return;
	}
	if (pInfo->byType == MAGICTYPE_HPDOWNHPCOST) {
		if (pChar->wHP <= pInfo->wMana) {
			AddSysMsg ("HPが足りません。", RGB (255, 255, 255));
			return;
		}
	} else if (pChar->wMana < pInfo->wMana) {
		AddSysMsg ("Manaが足りません。", RGB (255, 255, 255));
		return;
	}
	/* 行き先を選ぶ特技は、選ぶ画面が要るのでメニューから使う */
	if (IsTownWarpMagic (byMagicID) && (GetTownWarpSelectCount () >= 2)) {
		AddSysMsg ("行き先を選ぶ特技は、特技の一覧から使ってください。", RGB (255, 255, 255));
		return;
	}

	/* 相手を選ぶ特技 */
	if ((pInfo->byTargetType == MAGICTARGETTYPE_SELECT) || (pInfo->byTargetType == MAGICTARGETTYPE_SELECT2)) {
		BOOL bEnemy = (pInfo->byTarget == MAGICTARGET_NPC);

		/* 敵も味方も選べる特技は、HPを減らす・状態を悪くする特技なら敵向き */
		if (pInfo->byTarget == MAGICTARGET_ALL) {
			switch (pInfo->byType) {
			case MAGICTYPE_HPDOWN:
			case MAGICTYPE_HPDOWNAT:
			case MAGICTYPE_HPDOWNHPCOST:
			case MAGICTYPE_HPDOWNRATE:
			case MAGICTYPE_POISON:
			case MAGICTYPE_SLEEP:
				bEnemy = TRUE;
				break;
			}
		}
		if (bEnemy) {
			int nChar = -1;

			/* 自動ゲージで今狙っている敵 */
			if (g_bAutoGage && pChar->dwTimeTurnLV && (pChar->dwAtackTblID != 0) && (pChar->dwAtackTblID != (DWORD)-1)) {
				nChar = GetCharNo2 (pChar->dwAtackTblID);
				if ((nChar >= 0) && (g_aCharInfo[nChar]->byCharState == CHARSTATE_DEAD)) {
					nChar = -1;
				}
			}
			/* 無ければ目の前の敵 */
			if (nChar < 0) {
				nChar = FindFrontAttackTarget (pChar);
			}
			if (nChar < 0) {
				AddSysMsg ("相手がいません。", RGB (255, 255, 255));
				return;
			}
			dwTarget = g_aCharInfo[nChar]->dwTblID;
			bSelect = TRUE;

		} else if (pInfo->byTargetType == MAGICTARGETTYPE_SELECT2) {
			/* 自分以外を選ぶ味方向きの特技は、誰に使うか決められない */
			AddSysMsg ("相手を選ぶ特技は、特技の一覧から使ってください。", RGB (255, 255, 255));
			return;
		}
		/* 味方向きは自分（相手を決めなければ自分に使う） */
		if (bSelect) {
			SAFE_DELETE (g_pTargetSelectInfo);
			g_pTargetSelectInfo = new TARGETSELECTINFO;
			ZeroMemory (g_pTargetSelectInfo, sizeof (TARGETSELECTINFO));
			g_pTargetSelectInfo->dwTblID = dwTarget;
		}
		if (!GetBowWeapon (pChar)) {
			CancelTurnGage (pChar);
		}
	}

	/* 詠唱開始（特技一覧から選んだ時と同じ） */
	g_byTownWarpSel = 0;
	g_byComSelectMagic = byMagicID;
	ResetMagicCast (pChar, TRUE);
	SendCmdEFECTCHG (pInfo->byUserEfectID, TRUE);
	DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 装備品・道具のショートカット（特技と同じ 1〜5 の枠に、アイテムの種類ID	 */
/* （waItem の中身）で覚える。持ち物の番号で覚えないのは、並べ替えや削除で	 */
/* 番号が詰まるため）														 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数名：	IsBattleModeNow													 */
/* 内容：	戦闘マップで戦闘モード中か										 */
/* ========================================================================= */
static BOOL IsBattleModeNow(void)
{
	if ((g_pMapInfo == NULL) || ((g_pMapInfo->byFlg & MAPFLG_BATTLE) == 0) || (g_bBattleMode == FALSE)) {
		return FALSE;
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：	GetItemEquSlot													 */
/* 内容：	装備品が入る場所(waEqu の番号)を返す。装備品でなければ -1		 */
/* ========================================================================= */
static int GetItemEquSlot(PITEMINFO pItem)
{
	switch (pItem->byType) {
	case ITEMTYPE_WEAPON:	return 0;
	case ITEMTYPE_ARMOR:	return 1;
	case ITEMTYPE_SHILD:	return 2;
	case ITEMTYPE_HELMET:	return 3;
	case ITEMTYPE_EQU_HAND:	return 4;
	case ITEMTYPE_EQU_LEG:	return 5;
	case ITEMTYPE_EQU_ACC1:	return 6;
	case ITEMTYPE_EQU_ACC2:	return 7;
	case ITEMTYPE_EQU_ACC3:	return 8;
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：	CanEquipItem													 */
/* 内容：	今の性別・職業でその装備品を付けられるか（サーバーの CheckCharEqu と同じ判定） */
/* ========================================================================= */
static BOOL CanEquipItem(PCHARINFO pChar, PITEMINFO pItem)
{
	WORD wEqu = 0xFFFF;

	if (CheckItemSexDistinction (pItem, pChar) == FALSE) {
		return FALSE;
	}
	switch (pItem->byType) {
	case ITEMTYPE_WEAPON:	wEqu = ((PITEMINFO_WEAPON)pItem->pData)->wEqu;		break;
	case ITEMTYPE_ARMOR:	wEqu = ((PITEMINFO_ARMOR)pItem->pData)->wEqu;		break;
	case ITEMTYPE_SHILD:	wEqu = ((PITEMINFO_SHILD)pItem->pData)->wEqu;		break;
	case ITEMTYPE_HELMET:	wEqu = ((PITEMINFO_HELMET)pItem->pData)->wEqu;		break;
	case ITEMTYPE_EQU_HAND:	wEqu = ((PITEMINFO_EQU_HAND)pItem->pData)->wEqu;	break;
	case ITEMTYPE_EQU_LEG:	wEqu = ((PITEMINFO_EQU_LEG)pItem->pData)->wEqu;		break;
	case ITEMTYPE_EQU_ACC1:	wEqu = ((PITEMINFO_EQU_ACC1)pItem->pData)->wEqu;	break;
	case ITEMTYPE_EQU_ACC2:	wEqu = ((PITEMINFO_EQU_ACC2)pItem->pData)->wEqu;	break;
	case ITEMTYPE_EQU_ACC3:	wEqu = ((PITEMINFO_EQU_ACC3)pItem->pData)->wEqu;	break;
	}
	if ((wEqu != 0xFFFF) && (CheckEquUserInfo (wEqu, pChar->byJOB) == FALSE)) {
		return FALSE;
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：	FindItemInHand													 */
/* 内容：	手持ちからアイテムの種類IDを探して、持ち物の番号を返す(無ければ -1) */
/* ========================================================================= */
static int FindItemInHand(PCHARINFO pChar, WORD wItemID)
{
	int i;

	if (wItemID == 0) {
		return -1;
	}
	for (i = 0; i < MAX_MYITEM; i ++) {
		if (pChar->waItem[i] == wItemID) {
			return i;
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：	GetItemKeyNo													 */
/* 内容：	装備品・道具が登録されている枠の番号を返す(無ければ -1)			 */
/* ========================================================================= */
int GetItemKeyNo(WORD wItemID)
{
	int i;

	if (wItemID == 0) {
		return -1;
	}
	for (i = 0; i < MAX_MAGICKEY; i ++) {
		if (g_awKeyItem[i] == wItemID) {
			return i;
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：	HasItemKey														 */
/* 内容：	装備品・道具の枠が1つでもあるか									 */
/* ========================================================================= */
BOOL HasItemKey(void)
{
	int i;

	for (i = 0; i < MAX_MAGICKEY; i ++) {
		if (g_awKeyItem[i] != 0) {
			return TRUE;
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：	RegisterItemKey													 */
/* 内容：	装備品・道具を nNo 番目の枠に登録する（登録のメッセージも出す）	 */
/*			別のものが入っている枠なら置き換え、同じものが入っている枠なら外す。*/
/*			同じ種類が別の枠にあればそちらは外す（重複させない）			 */
/* ========================================================================= */
void RegisterItemKey(int nNo, WORD wItemID)
{
	char szMsg[128];
	int i;
	PITEMINFO pItem;

	if ((nNo < 0) || (nNo >= MAX_MAGICKEY) || (wItemID == 0) || !ItemIDValid (wItemID)) {
		return;
	}
	pItem = g_aItemInfo[wItemID];
	if (pItem->byType == ITEMTYPE_NONE) {
		AddSysMsg ("この品はショートカットに登録できません。", RGB (255, 255, 255));
		return;
	}

	if (g_awKeyItem[nNo] == wItemID) {
		g_awKeyItem[nNo] = 0;
		SendCmdMAGICKEY ((BYTE)nNo, 0, 0);
		_snprintf (szMsg, sizeof (szMsg) - 1, "%d から %s を外しました。", nNo + 1, ItemNameOf (wItemID));
	} else {
		for (i = 0; i < MAX_MAGICKEY; i ++) {
			if (g_awKeyItem[i] == wItemID) {
				g_awKeyItem[i] = 0;
			}
		}
		g_abyMagicKey[nNo] = 0;		/* 特技が入っていた枠は置き換え */
		g_awKeyItem[nNo] = wItemID;
		SendCmdMAGICKEY ((BYTE)nNo, 0, wItemID);
		_snprintf (szMsg, sizeof (szMsg) - 1, "%d に %s を登録しました。", nNo + 1, ItemNameOf (wItemID));
	}
	szMsg[sizeof (szMsg) - 1] = 0;
	AddSysMsg (szMsg, RGB (255, 255, 255));
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：	RegisterItemKeyAtCursor											 */
/* 内容：	道具の一覧のカーソルの品を nSlot 番目の枠に登録する（入れ替え中は何もしない） */
/* ========================================================================= */
void RegisterItemKeyAtCursor(PWNDINFO pWnd, int nSlot)
{
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	int nNo = (int)pWnd->byData1 + pWnd->nData1;

	/* 入れ替えを選んでいる間・ミニゲームに参加中（爆弾ゲームの試合前など）は登録しない */
	if (pWnd->dwData || (pChar->abySubStatus[0] != 0)) {
		return;
	}
	if ((nNo < 0) || (nNo >= MAX_MYITEM) || (pChar->waItem[nNo] == 0)) {
		return;
	}
	RegisterItemKey (nSlot, pChar->waItem[nNo]);
	pWnd->dwTimeDrawStart = 0;
}

/* ========================================================================= */
/* 関数名：	IsItemKeyMode													 */
/* 内容：	戦闘モードでなくても、1〜5 キーで装備品・道具を使える状態か		 */
/* ========================================================================= */
BOOL IsItemKeyMode(PCHARINFO pChar)
{
	return (pChar->abySubStatus[0] == 0);
}

/* ========================================================================= */
/* 関数名：	PruneItemKeys													 */
/* 内容：	手持ちから種類が無くなった装備品・道具の枠を外す（同じ種類がまだ	 */
/*			残っていれば残す）。自分の持ち物が届くたびに呼ぶ				 */
/* ========================================================================= */
void PruneItemKeys(PCHARINFO pChar)
{
	int i;

	for (i = 0; i < MAX_MAGICKEY; i ++) {
		if ((g_awKeyItem[i] != 0) && (FindItemInHand (pChar, g_awKeyItem[i]) < 0)) {
			char szMsg[128];
			LPCSTR pszName = ItemIDValid (g_awKeyItem[i]) ? ItemNameOf (g_awKeyItem[i]) : "";

			_snprintf (szMsg, sizeof (szMsg) - 1, "%s が無くなったので %d から外しました。", pszName, i + 1);
			szMsg[sizeof (szMsg) - 1] = 0;
			AddSysMsg (szMsg, RGB (255, 255, 255));
			g_awKeyItem[i] = 0;
			SendCmdMAGICKEY ((BYTE)i, 0, 0);
			g_bDraw = TRUE;
		}
	}
}

/* ========================================================================= */
/* 関数名：	UseItemKey														 */
/* 内容：	nNo 番目の枠を使う												 */
/*			装備品＝その装備に持ち替える（すでに装備中なら何もせず知らせるだけ。	 */
/*			外しはしない）。弓の溜め中は取り消してから替える				 */
/*			道具＝使う。ふだんは自分に使う（回復の道具を目の前の人に		 */
/*			取られないように）。蘇生・HP減少・特技発動・メッセージ表示の道具は */
/*			目の前に相手がいればその相手、いなければ自分に使う				 */
/*			（選ぶ窓は出さない）											 */
/* ========================================================================= */
void UseItemKey(PCHARINFO pChar, int nNo)
{
	WORD wItemID;
	PITEMINFO pItem;
	char szMsg[128];
	int nHand, nEqu;

	if ((nNo < 0) || (nNo >= MAX_MAGICKEY)) {
		return;
	}
	wItemID = g_awKeyItem[nNo];
	if ((wItemID == 0) || !ItemIDValid (wItemID)) {
		return;
	}
	pItem = g_aItemInfo[wItemID];
	nHand = FindItemInHand (pChar, wItemID);
	if (nHand < 0) {
		PruneItemKeys (pChar);
		return;
	}
	nEqu = GetItemEquSlot (pItem);

	/* 装備品：持ち替え */
	if (nEqu >= 0) {
		WORD wNow = pChar->waEqu[nEqu];

		if ((wNow < MAX_MYITEM) && (pChar->waItem[wNow] == wItemID)) {
			_snprintf (szMsg, sizeof (szMsg) - 1, "%s はすでに装備しています。", ItemNameOf (wItemID));
			szMsg[sizeof (szMsg) - 1] = 0;
			AddSysMsg (szMsg, RGB (255, 255, 255));
			return;
		}
		if (!CanEquipItem (pChar, pItem)) {
			_snprintf (szMsg, sizeof (szMsg) - 1, "%s は今は装備できません。", ItemNameOf (wItemID));
			szMsg[sizeof (szMsg) - 1] = 0;
			AddSysMsg (szMsg, RGB (255, 255, 255));
			return;
		}
		/* 弓の溜め中は、替える前（弓を持っている間）に取り消す */
		if ((nEqu == 0) && GetBowWeapon (pChar)) {
			CancelTurnGage (pChar);
		}
		pChar->waEqu[nEqu] = (WORD)nHand;
		RenewATDF (g_nMyCharID);
		SendCmdCHGEQU (g_nMyCharID, (BYTE)nEqu);
		_snprintf (szMsg, sizeof (szMsg) - 1, "%s に持ち替えました。", ItemNameOf (wItemID));
		szMsg[sizeof (szMsg) - 1] = 0;
		AddSysMsg (szMsg, RGB (255, 255, 255));
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		g_bDraw = TRUE;
		return;
	}

	/* 道具：使う（ふだんは自分。相手に使うための道具だけ目の前の相手） */
	{
		DWORD dwTarget = pChar->dwTblID;
		DWORD dwX = pChar->dwX + anPosAddTblX[pChar->byDirection],
			  dwY = pChar->dwY + anPosAddTblY[pChar->byDirection];
		BOOL bFront;
		int i;

		/* 回復などは自分に使う。蘇生・HP減少・特技発動・メッセージ表示は */
		/* 目の前の相手を優先する */
		switch (pItem->byType) {
		case ITEMTYPE_RESURRECTION:		/* 蘇生 */
		case ITEMTYPE_HPDOWN:			/* HP減少 */
		case ITEMTYPE_USEMAGIC:			/* 特技発動 */
		case ITEMTYPE_MSG:				/* メッセージ表示 */
			bFront = TRUE;
			break;
		default:
			bFront = FALSE;
			break;
		}

		for (i = 0; bFront && (i < g_aCharInfo.GetSize ()); i ++) {
			PCHARINFO pCharTmp = g_aCharInfo[i];

			if (pCharTmp == pChar) {
				continue;
			}
			if (CheckCharX (pCharTmp, pCharTmp->dwX, dwX) && (dwY == pCharTmp->dwY)) {
				if ((pCharTmp->byNpcType == 0) ||
					(pCharTmp->byNpcType == NPCTYPE_BATTLE1) ||
					(pCharTmp->byNpcType == NPCTYPE_BATTLE2) ||
					(pCharTmp->byNpcType == NPCTYPE_MERCENARY)) {
					dwTarget = pCharTmp->dwTblID;
					break;
				}
			}
		}
		if (RejectTailingItem (pChar, pItem)) {
			return;
		}
		SendCmdUSEITEM ((BYTE)nHand, dwTarget);
		/* 戦闘マップでは、道具コマンド(戦闘)と同じくターンゲージを取り消す */
		if ((g_pMapInfo != NULL) && (g_pMapInfo->byFlg & MAPFLG_BATTLE)) {
			CancelTurnGage (pChar);
		}
	}
}

/* ========================================================================= */
/* 関数名：KeyProcMARKET_Wait												 */
/* 内容：取引所：サーバーの返事を待つ（台詞を「少々お待ちください」にして		 */
/*       キーを受け付けなくする。返事は RecvDataProcMARKET* が受ける）		 */
/* ========================================================================= */
static void KeyProcMARKET_Wait(PWNDINFO pWndOwner, int nWait)
{
	g_nMarketWait = nWait;
	g_dwMarketWaitTime = timeGetTime ();
	MarketSetMsg (pWndOwner, "＊｢少々お待ちください。@2");
	g_dwActiveMsgID = pWndOwner->dwID;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：KeyProcMARKET_Cancel												 */
/* 内容：取引所：取り消し（Zキー・「いいえ」）。ひとつ前の画面へ戻る			 */
/*       pWnd は戻る時に消えるので、呼んだ後は触らないこと					 */
/* ========================================================================= */
static void KeyProcMARKET_Cancel(PWNDINFO pWnd)
{
	PWNDINFO pWndList;

	switch (pWnd->nType2) {
	case MARKETWND_MENU:
		MarketClose ("＊｢ありがとうございました。@1　 またどうぞ。@2");
		break;

	case MARKETWND_LIST:
	case MARKETWND_ITEM:
		MarketShowMenu (NULL);
		break;

	case MARKETWND_PRICE:
		MarketShowItem (g_nMarketSelNo);
		break;

	case MARKETWND_CONF:
		switch (pWnd->byData1) {
		case MARKETCONF_BUY:
		case MARKETCONF_TAKEBACK:
			/* 一覧へ戻る（一覧は残してある） */
			pWndList = MarketFindWindow (MARKETWND_LIST);
			if (pWndList == NULL) {
				MarketShowMenu (NULL);
				break;
			}
			{
				BOOL bBuy = (pWnd->byData1 == MARKETCONF_BUY);
				EraseWindow (pWnd);
				MarketSetMsg (pWndList, bBuy ? "＊｢どれをお買い求めですか？@2" : "＊｢どれを引き取りますか？@2");
			}
			pWndList->dwTimeDrawStart = 0;
			g_dwActiveMsgID = pWndList->dwID;
			break;

		case MARKETCONF_PUT:
			MarketShowPrice (g_dwMarketSelPrice);
			break;

		default:
			MarketShowMenu (NULL);
			break;
		}
		break;
	}
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：KeyProcMARKET													 */
/* 内容：キー入力処理(取引所の受付)											 */
/*       メニュー → 買う／出品する／自分の出品／売上を受け取る				 */
/*       決定=x・取消=z・↑↓・値段は ←→ で桁を選んで ↑↓ で数字を変える		 */
/*       サーバーへ頼んだ後は、返事（RecvDataProcMARKET*）が来るまで待つ		 */
/* ========================================================================= */
void KeyProcMARKET(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];
	PWNDINFO pWndList;
	char szTmp[512];

	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	/* サーバーの返事待ち（一定時間たったらあきらめて、メニューへ戻る） */
	if (g_nMarketWait != MARKETWAIT_NONE) {
		if (timeGetTime () > g_dwMarketWaitTime + MARKET_WAITMAX) {
			g_nMarketWait = MARKETWAIT_NONE;
			MarketShowMenu ("＊｢うまく伝わらなかったようです。@1　 もう一度お願いします。@2");
		}
		return;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		KeyProcMARKET_Cancel (pWnd);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;

		switch (pWnd->nType2) {
		/* 受付のメニュー */
		case MARKETWND_MENU:
			switch (pWnd->nData1) {
			case 0:		/* 買う */
				SendCmdMARKET (CMD_MARKETLIST, MARKETLIST_BUY, 0, 0, 0, 0);
				KeyProcMARKET_Wait (pWnd, MARKETWAIT_BUYLIST);
				break;

			case 1:		/* 出品する */
				MarketShowItem (0);
				break;

			case 2:		/* 自分の出品 */
				SendCmdMARKET (CMD_MARKETLIST, MARKETLIST_MINE, 0, 0, 0, 0);
				KeyProcMARKET_Wait (pWnd, MARKETWAIT_MINELIST);
				break;

			case 3:		/* 売上を受け取る（売上の額は一覧に付いてくる） */
				SendCmdMARKET (CMD_MARKETLIST, MARKETLIST_MINE, 0, 0, 0, 0);
				KeyProcMARKET_Wait (pWnd, MARKETWAIT_SALE);
				break;

			default:	/* やめる */
				MarketClose ("＊｢ありがとうございました。@1　 またどうぞ。@2");
				break;
			}
			break;

		/* 買う・自分の出品の一覧：選ぶと確認 */
		case MARKETWND_LIST:
			{
				int nIndex = (int)pWnd->byData1 + pWnd->nData1;
				if (nIndex >= (int)g_MarketList.byCount) {
					break;
				}
				const MARKETENTRY *pEntry = &g_MarketList.aEntry[nIndex];
				g_dwMarketSelID = pEntry->dwID;
				g_wMarketSelItem = pEntry->wItemID;
				g_dwMarketSelPrice = pEntry->dwPrice;

				if (pWnd->dwData == MARKETLIST_BUY) {
					if (pChar->dwGold < pEntry->dwPrice) {
						MarketSetMsg (pWnd, "＊｢所持金が足りないようですね。@2");
						g_dwActiveMsgID = pWnd->dwID;
						break;
					}
					if (GetItemCount (g_nMyCharID) >= MAX_MYITEM) {
						MarketSetMsg (pWnd, "＊｢持ち物がいっぱいです。@1　 整理してからお越しください。@2");
						g_dwActiveMsgID = pWnd->dwID;
						break;
					}
					wsprintf (szTmp, "＊｢%sを%dゴールドで@1　 買いますか？@2", MarketItemName (pEntry->wItemID), (int)pEntry->dwPrice);
					MarketShowConf (MARKETCONF_BUY, szTmp);
				} else {
					if (GetItemCount (g_nMyCharID) >= MAX_MYITEM) {
						MarketSetMsg (pWnd, "＊｢持ち物がいっぱいです。@1　 整理してからお越しください。@2");
						g_dwActiveMsgID = pWnd->dwID;
						break;
					}
					wsprintf (szTmp, "＊｢%sを引き取りますか？@2", MarketItemName (pEntry->wItemID));
					MarketShowConf (MARKETCONF_TAKEBACK, szTmp);
				}
			}
			break;

		/* 出品する品を選んだ → 値段へ（装備中・取引できない品は選べない） */
		case MARKETWND_ITEM:
			{
				int i, nNo = (int)pWnd->byData1 + pWnd->nData1;
				if (nNo >= GetItemCount (g_nMyCharID)) {
					break;
				}
				for (i = 0; i < 10; i ++) {
					if (pChar->waEqu[i] == nNo) {
						break;
					}
				}
				if (i < 10) {
					MarketSetMsg (pWnd, "＊｢装備中の品はお預かりできません。@2");
					g_dwActiveMsgID = pWnd->dwID;
					break;
				}
				if (g_aItemInfo[pChar->waItem[nNo]]->byFlg & ITEMFLG_TRADE) {
					MarketSetMsg (pWnd, "＊｢その品は取り引きできません。@2");
					g_dwActiveMsgID = pWnd->dwID;
					break;
				}
				g_nMarketSelNo = nNo;
				g_wMarketSelItem = pChar->waItem[nNo];
				g_dwMarketSelPrice = 0;
				MarketShowPrice (0);
			}
			break;

		/* 値段を決めた → 手数料と手取りを見せて確認 */
		case MARKETWND_PRICE:
			{
				DWORD dwPrice = (DWORD)pWnd->nData1;
				DWORD dwMin = MarketPriceMin (g_wMarketSelItem);
				if (dwPrice < dwMin) {
					MarketSetMsg (pWnd, "＊｢その値段では出せません。@2");
					g_dwActiveMsgID = pWnd->dwID;
					break;
				}
				g_dwMarketSelPrice = dwPrice;
				DWORD dwFee = MarketFee (dwPrice);
				wsprintf (szTmp, "＊｢手数料%dゴールド、@1　 手取り%dゴールドです。@1　 出品しますか？@2", (int)dwFee, (int)(dwPrice - dwFee));
				MarketShowConf (MARKETCONF_PUT, szTmp);
			}
			break;

		/* はい／いいえ */
		case MARKETWND_CONF:
			if (pWnd->nData1 != 0) {
				KeyProcMARKET_Cancel (pWnd);
				break;
			}
			switch (pWnd->byData1) {
			case MARKETCONF_BUY:
			case MARKETCONF_TAKEBACK:
				pWndList = MarketFindWindow (MARKETWND_LIST);
				if (pWndList == NULL) {
					MarketShowMenu (NULL);
					break;
				}
				{
					BOOL bBuy = (pWnd->byData1 == MARKETCONF_BUY);
					EraseWindow (pWnd);
					if (bBuy) {
						SendCmdMARKET (CMD_MARKETBUY, 0, 0, g_wMarketSelItem, g_dwMarketSelID, g_dwMarketSelPrice);
						KeyProcMARKET_Wait (pWndList, MARKETWAIT_BUY);
					} else {
						SendCmdMARKET (CMD_MARKETTAKEBACK, 0, 0, 0, g_dwMarketSelID, 0);
						KeyProcMARKET_Wait (pWndList, MARKETWAIT_TAKEBACK);
					}
				}
				break;

			case MARKETCONF_PUT:
				SendCmdMARKET (CMD_MARKETPUT, 0, (BYTE)g_nMarketSelNo, 0, 0, g_dwMarketSelPrice);
				KeyProcMARKET_Wait (pWnd, MARKETWAIT_PUT);
				break;

			default:	/* 売上を受け取る */
				SendCmdMARKET (CMD_MARKETGOLDGET, 0, 0, 0, 0, 0);
				KeyProcMARKET_Wait (pWnd, MARKETWAIT_GOLDGET);
				break;
			}
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		switch (pWnd->nType2) {
		case MARKETWND_LIST:
			/* 10行ずつ見せ、上下に余白を残してスクロールする（預かり所と同じ） */
			if (ListScrollKey (pWnd, byCode, (int)g_MarketList.byCount)) {
				bMove = TRUE;
				pWnd->byAnime = 1;
			}
			break;

		case MARKETWND_ITEM:
			if (ListScrollKey (pWnd, byCode, GetItemCount (g_nMyCharID))) {
				bMove = TRUE;
				pWnd->byAnime = 1;
			}
			break;

		case MARKETWND_PRICE:
			/* 値段：↑↓で桁の数字を変え（0〜9でひと回り）、←→で桁を選ぶ。下限未満にはならない */
			if ((byCode == VK_UP) || (byCode == VK_DOWN)) {
				int i, nUnit = 1;
				for (i = 0; i < 5 - (int)pWnd->byData1; i ++) {
					nUnit *= 10;
				}
				int nDigit = (pWnd->nData1 / nUnit) % 10;
				int nDigitNew = (byCode == VK_UP) ? (nDigit + 1) % 10 : (nDigit + 9) % 10;
				int nValue = pWnd->nData1 + (nDigitNew - nDigit) * nUnit;
				nValue = max (nValue, (int)MarketPriceMin (g_wMarketSelItem));
				nValue = min (nValue, MARKET_PRICEMAX);
				pWnd->nData1 = nValue;
				bMove = TRUE;
				pWnd->byAnime = 0;

			} else if ((byCode == VK_LEFT) && (pWnd->byData1 > 0)) {
				pWnd->byData1 --;
				bMove = TRUE;
				pWnd->byAnime = 1;

			} else if ((byCode == VK_RIGHT) && (pWnd->byData1 < 5)) {
				pWnd->byData1 ++;
				bMove = TRUE;
				pWnd->byAnime = 1;
			}
			break;

		default:	/* メニュー・はい／いいえ */
			if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
				pWnd->nData1 --;
				bMove = TRUE;
				pWnd->byAnime = 1;
			} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
				pWnd->nData1 ++;
				bMove = TRUE;
				pWnd->byAnime = 1;
			}
			break;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;

			/* 一覧の横の品の詳細を出し直す（一覧・品選びの時だけ付いている） */
			UpdateWindowITEMINFOList (pWnd);
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
}

/* ========================================================================= */
/* 関数名：KeyProcRECYCLE_Wait												 */
/* 内容：リサイクルボックス：サーバーの返事を待つ（台詞を「少々お待ちください」にして */
/*       キーを受け付けなくする。返事は RecvDataProcRECYCLE* が受ける）		 */
/* ========================================================================= */
static void KeyProcRECYCLE_Wait(PWNDINFO pWndOwner, int nWait)
{
	g_nRecycleWait = nWait;
	g_dwRecycleWaitTime = timeGetTime ();
	MarketSetMsg (pWndOwner, "少々お待ちください。@2");
	g_dwActiveMsgID = pWndOwner->dwID;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：KeyProcRECYCLE_Cancel											 */
/* 内容：リサイクルボックス：取り消し（Zキー）。ひとつ前の画面へ戻る			 */
/*       pWnd は戻る時に消えるので、呼んだ後は触らないこと					 */
/* ========================================================================= */
static void KeyProcRECYCLE_Cancel(PWNDINFO pWnd)
{
	switch (pWnd->nType2) {
	case RECYCLEWND_MENU:
		RecycleClose ("またどうぞ。@2");
		break;

	case RECYCLEWND_LIST:
	case RECYCLEWND_ITEM:
		RecycleShowMenu (NULL);
		break;

	case RECYCLEWND_COUNT:
		RecycleShowItem (g_nRecycleSelNo);
		break;
	}
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：KeyProcRECYCLE													 */
/* 内容：キー入力処理(リサイクルボックス)									 */
/*       メニュー → 入れる／もらう／やめる									 */
/*       決定=x・取消=z・↑↓・個数は ↑↓ で変える（←で1個・→で最大）		 */
/*       サーバーへ頼んだ後は、返事（RecvDataProcRECYCLE*）が来るまで待つ		 */
/* ========================================================================= */
void KeyProcRECYCLE(PWNDINFO pWnd, BYTE byEvent, BYTE byCode)
{
	DWORD dwTime = 250;
	PCHARINFO pChar = g_aCharInfo[g_nMyCharID];

	if (pWnd->byRepeate > 1) {
		dwTime = 125;
	}

	/* サーバーの返事待ち（一定時間たったらあきらめて、メニューへ戻る） */
	if (g_nRecycleWait != RECYCLEWAIT_NONE) {
		if (timeGetTime () > g_dwRecycleWaitTime + RECYCLE_WAITMAX) {
			g_nRecycleWait = RECYCLEWAIT_NONE;
			RecycleShowMenu ("うまく伝わらなかったようです。@1　 もう一度お願いします。@2");
		}
		return;
	}

	if ((byEvent == KEY_UP) && (byCode == 'B')) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_PUSH51_C]);
		KeyProcRECYCLE_Cancel (pWnd);

	} else if ((byEvent == KEY_UP) && (byCode == 'A') && (g_bEnableMove)) {
		DXAudio.PlaySecoundary (&aSoundTbl[SOUND_OK]);
		pWnd->dwTimeDrawStart = 0;
		pWnd->byAnime = 1;
		g_bDraw = TRUE;

		switch (pWnd->nType2) {
		/* メニュー */
		case RECYCLEWND_MENU:
			switch (pWnd->nData1) {
			case 0:		/* 入れる */
				RecycleShowItem (0);
				break;

			case 1:		/* もらう（中身を取り直してから一覧を出す） */
				SendCmdRECYCLE (CMD_RECYCLELIST, 0, 0);
				KeyProcRECYCLE_Wait (pWnd, RECYCLEWAIT_TAKELIST);
				break;

			default:	/* やめる */
				RecycleClose ("またどうぞ。@2");
				break;
			}
			break;

		/* 「もらう」の一覧：選ぶと 1 個もらう */
		case RECYCLEWND_LIST:
			{
				int nIndex = (int)pWnd->byData1 + pWnd->nData1;
				if (nIndex >= (int)g_RecycleList.byKind) {
					break;
				}
				const RECYCLEENTRY *pEntry = &g_RecycleList.aEntry[nIndex];
				if (g_nRecycleLeft <= 0) {
					char szTmp[160];
					wsprintf (szTmp, "もらえるのは1日%d個までです。@1　 また明日（0時から）どうぞ。@2", RECYCLE_DAYLIMIT);
					MarketSetMsg (pWnd, szTmp);
					g_dwActiveMsgID = pWnd->dwID;
					break;
				}
				if (GetItemCount (g_nMyCharID) >= MAX_MYITEM) {
					MarketSetMsg (pWnd, "持ち物がいっぱいです。@1　 整理してからもらってください。@2");
					g_dwActiveMsgID = pWnd->dwID;
					break;
				}
				SendCmdRECYCLE (CMD_RECYCLETAKE, pEntry->wItemID, 0);
				KeyProcRECYCLE_Wait (pWnd, RECYCLEWAIT_TAKE);
			}
			break;

		/* 入れる品を選んだ → 個数へ（装備中・取り引きできない品は選べない） */
		case RECYCLEWND_ITEM:
			{
				int nNo = (int)pWnd->byData1 + pWnd->nData1;
				if (nNo >= g_nRecycleHandCount) {
					break;
				}
				if (g_aRecycleHand[nNo].byOk == 0) {
					if (g_aItemInfo[g_aRecycleHand[nNo].wItemID]->byFlg & ITEMFLG_TRADE) {
						MarketSetMsg (pWnd, "その品は取り引きできないので、@1　 入れられません。@2");
					} else {
						MarketSetMsg (pWnd, "装備中の品は入れられません。@2");
					}
					g_dwActiveMsgID = pWnd->dwID;
					break;
				}
				g_nRecycleSelNo = nNo;
				g_wRecycleSelItem = g_aRecycleHand[nNo].wItemID;
				RecycleShowCount (1);
			}
			break;

		/* 個数を決めた → 入れる */
		case RECYCLEWND_COUNT:
			SendCmdRECYCLE (CMD_RECYCLEPUT, g_wRecycleSelItem, (BYTE)pWnd->nData1);
			KeyProcRECYCLE_Wait (pWnd, RECYCLEWAIT_PUT);
			break;
		}

	} else if ((byEvent == KEY_DOWN) && (timeGetTime () > pWnd->dwTimeKey + dwTime)) {
		BOOL bMove = FALSE;

		switch (pWnd->nType2) {
		case RECYCLEWND_LIST:
			/* 行数を超える分はスクロール（余白を残す。取引所・預かり所と同じ） */
			if (ListScrollKey (pWnd, byCode, (int)g_RecycleList.byKind)) {
				bMove = TRUE;
				pWnd->byAnime = 1;
			}
			break;

		case RECYCLEWND_ITEM:
			if (ListScrollKey (pWnd, byCode, g_nRecycleHandCount)) {
				bMove = TRUE;
				pWnd->byAnime = 1;
			}
			break;

		case RECYCLEWND_COUNT:
			/* 個数：↑で増やし、↓で減らす（1〜最大）。←で 1 個、→で最大 */
			if ((byCode == VK_UP) && (pWnd->nData1 < pWnd->nData2)) {
				pWnd->nData1 ++;
				bMove = TRUE;
			} else if ((byCode == VK_DOWN) && (pWnd->nData1 > 1)) {
				pWnd->nData1 --;
				bMove = TRUE;
			} else if ((byCode == VK_LEFT) && (pWnd->nData1 != 1)) {
				pWnd->nData1 = 1;
				bMove = TRUE;
			} else if ((byCode == VK_RIGHT) && (pWnd->nData1 != pWnd->nData2)) {
				pWnd->nData1 = pWnd->nData2;
				bMove = TRUE;
			}
			pWnd->byAnime = 1;
			break;

		default:	/* メニュー */
			if ((byCode == VK_UP) && (pWnd->nData1 > 0)) {
				pWnd->nData1 --;
				bMove = TRUE;
				pWnd->byAnime = 1;
			} else if ((byCode == VK_DOWN) && (pWnd->nData1 < pWnd->nData2 - 1)) {
				pWnd->nData1 ++;
				bMove = TRUE;
				pWnd->byAnime = 1;
			}
			break;
		}

		if (bMove) {
			pWnd->dwTime = timeGetTime ();
			pWnd->byRepeate ++;
			pWnd->dwTimeKey = timeGetTime ();
			pWnd->dwTimeDrawStart = 0;
			g_bDraw = TRUE;

			/* 一覧の横の品の詳細を出し直す（一覧・品選びの時だけ付いている） */
			UpdateWindowITEMINFOList (pWnd);
		}

	} else if (byEvent == KEY_UP) {
		pWnd->dwTimeKey = timeGetTime () - 250;
		pWnd->byRepeate = 0;
		g_bDraw = TRUE;
	}
	(void)pChar;
}

/* Copyright(C)URARA-works 2003-2005 */
