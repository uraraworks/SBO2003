/* Copyright(C)URARA-works 2026 */
/* ========================================================================= */
/* 概要：		盤の配置の編集ダイアログ処理実装ファイル					 */
/* ファイル名：	AdminDlgEtcSubGameEditPinballBoard.cpp						 */
/* 作成日：		2026/12/01													 */
/* ========================================================================= */
/*
 * サブゲーム情報(ピンボール)の「盤の配置を編集…」から開く小窓。リソースは IDD_ETC_SUBGAME_EDIT_PINBALL_BOARD。
 * 盤（設計座標 160×448 ドット）を 1 倍で描き、バンパー（最大 16・既定 9）・ターゲット（最大 12・既定 6）・狙い的（2）・ランプの入口（2）・ランプの出口（2）を
 * マウスとキーボードで動かす。右の列に、物理の値（重力・反発 5 種・バンパーが返す速さ・フリッパーの強さ・打ち出しの強さ・球の速さの上限。
 * PinballShape の nGravity〜nVMax）の入力欄を並べる（範囲は PinballShape::Clamp と同じ PB_SH_*。範囲外・数でない値は丸めて警告を出す）。
 * バンパー・ターゲットは台ごとに個数を変えられる（PinballShape::nBumpers・nTargets）。「バンパーを足す」「ターゲットを足す」は、すき間の狭くならない
 * 余裕のある場所（PinballGapFindFree）へ 1 つ足し、「選択中の部品を消す」は選んでいるバンパー・ターゲットを消して後ろを詰める。個数は 0〜上限の範囲に収まる
 * （上限のとき足すボタンは使えず、消せない部品（狙い的・ランプ）を選んでいる間は消すボタンが使えない）。
 *
 *   ・盤は自前のウィンドウクラス（SboPinballBoardView）の子ウィンドウに描く。1 枚の DIB（CImg32）に描いてから転送する。
 *     縦は盤より窓が小さいので、右の縦スクロールバー・ホイールでスクロールする（開いた時は下の窓＝フリッパー側）。
 *   ・クリックで部品を選ぶ（重なる時は小さい物・あとから描く物を優先）。ドラッグで移動（刻みは既定 2 ドット、Ctrl で 1 ドット）。
 *     横線（ターゲット・狙い的・ランプの入口）は全体が動く。選んでいる横線の端をつかむと長さが変わる。
 *   ・カーソルキーで 1 ドット、Shift で 8 ドット。横線は Ctrl+←→ で右端だけ動かす（長さを変える）。
 *   ・範囲は common/Pinball.h の PB_SH_*（PinballShape::Clamp と同じ）に収める。
 *   ・「この部品を使う」のチェックで、選んだ部品の使う／使わないを切り替える（PinballShape::dwOff。ランプは入口・出口が同じ指定）。
 *     使わない部品は盤の上で灰色の点線に薄く描き、一覧には「（使わない）」と出し、すき間の警告の対象から外れる（ゲームでは判定せず描かない）。
 *   ・すき間が狭い部品は common/PinballGap.h で調べて赤く描く（警告だけ。保存はできる）。
 *   ・物理の入力欄は、打っている最中は触らない。「範囲に丸める」か「OK」で読み取り、範囲外・数でない値は丸めて欄へ戻し、警告を出す。
 *     OK の時に丸めた値があれば、閉じずに警告を出して止まる（直した値を見てからもう一度 OK で確定）。
 *   ・「OK」で g_pSubGameInfo->pInfo の配置の欄（バンパー・ターゲット・狙い的・ランプ）・使わない部品（dwPartsOff）・物理の欄（wGravity〜wVMax）に書き戻す。
 *     物理の値の持ち主は pInfo の 1 か所。親ダイアログにも「フリッパーの強さ・反発」の欄があり、「盤の配置を編集…」を押した時に親が欄を pInfo へ取り込んでからこの窓を開き、
 *     この窓の OK のあとで親の欄を入れ直す（ReloadPhysDlgEtcSubGameEditPinball）。親の OK では、この 2 つの欄を pInfo へ取り込む（そのほかの物理・配置は触らない）。
 *     サーバーへ送るのは親ダイアログの OK。「キャンセル」は何も変えずに閉じる。
 *
 * 試し打ち（「試し打ち」ボタン。ON の間、編集中の形をこの窓の中でその場で遊べる）：
 *   ・common/Pinball.h の PinballGame を、ダイアログ上の値（部品の配置・個数・使う／使わない dwOff・物理）で手元で進める（サーバー・通信は使わない。物理は変えない）。
 *     球数の上限は無く、穴に落ちたら次の球が打ち出し位置に来る（得点・何球目・落ちた回数は盤の下の表示に出る）。台の設定（得点・ボールセーブ）は開いているサブゲーム情報の値。
 *   ・時間は SetTimer（互換層の WM_TIMER）の約 16ms ごとに、経過した実時間ぶん PinballGame::Update で固定ステップ（1/120 秒）を進める。遅れても 1 回で進めるのは PBB_TRIAL_MAX_MS（250ms）まで。
 *   ・操作は盤の窓（WS_TABSTOP）が受ける：X・← ＝左フリッパー、→ ＝右フリッパー、↓ を押して離す ＝打ち出し（押していた時間が強さ）。「打ち出し」ボタンは固定の強さ。
 *   ・ON の間は部品の選択・ドラッグ・足す・消す・座標欄・使う／使わない・既定に戻すは使えない（編集内容は s_Shape に残り、OFF に戻すと盤は編集中の形に戻る）。
 *     物理の欄は「範囲に丸める」を押すと、次の球から反映される。「リセット」は得点・球数・落ちた回数を 0 に戻して最初から始め直す（その時の欄の値で作り直す）。
 *
 * 盤 JSON の書き出し・読み込み（「JSON書き出し」「JSON読み込み」ボタン。形式は docs/pinball-board-json.md・実装は common/PinballBoardJson.h）：
 *   ・どちらも小窓（IDD_ETC_SUBGAME_PINBALL_BOARD_JSON。複数行の編集欄つき）を開く。互換層（W32）にはクリップボードの API が無いので、
 *     書き出しは編集欄に JSON を出し、利用者が枠の中を全選択（Ctrl+A）してコピー（Ctrl+C）する。読み込みは編集欄に貼り付けて「読み込む」。
 *   ・読み込みは、範囲外・個数超過・形式違い・型違いは理由つきで断って何も変えない。すき間・重なりは警告にとどめて読む（編集画面の赤い部品で直せるため。PBJ_GAP_WARN）。
 *     読めたら、編集中の形（配置・個数・使う／使わない・物理）を丸ごと置き換える（OK を押すまでサブゲーム情報には書かない）。
 *   ・名前・作者・説明はこの画面に欄が無いので、開いている間だけ覚えて（s_Meta）、書き出す時にそのまま書く（サブゲーム情報には保存しない）。
 *
 * プレイヤー用（盤工房。ShowDlgPinballPlayerEditor。台詞が @w の NPC に話しかけると開く。docs/pinball.md の「盤工房」）：
 *   ・同じ編集画面を、別のダイアログ（IDD_PINBALL_PLAYER_BOARD。部品・物理・試し打ち・JSON のボタンは同じ ID で、下に名前・作者・ひとことの欄が付く）で開く。
 *     管理者用（ShowDlgEtcSubGameEditPinballBoard）の画面・動きは変えない（s_bPlayer の時だけ分かれる）。
 *   ・サブゲーム情報（g_pSubGameInfo）には一切触れない（読まない・書かない）。サーバーへは何も送らない。台の設定（コイン・球数・得点・座る場所・盤の選択）も出さない。
 *     始まりは、この端末に残した作りかけ（ini の [PinballBoard] Draft。盤 JSON を 1 行にしたもの）か、無ければ既定の盤。
 *   ・編集内容は自動で残す：変えるたびに「変わった」印（s_bDirty）を立て、PBB_SAVE_MS ごとのタイマーと、閉じる時に、印があれば書く。
 *     ブラウザ版は ini が IndexedDB に保存される（W32 互換層。ほかの設定と同じ SboCli.ini）。この端末のブラウザだけに残り、アカウントとは結びつかない。
 *   ・提案の送り方は無い（次の段階）。盤の持ち出しは「JSON書き出し」。「JSON読み込み」で読んだ盤からの続きができる。
 *
 * ブラウザ版（W32 互換層）での注意：
 *   ・SetCapture は使わない（互換層ではゲーム画面のマウスがこの窓へ回ってしまう）。ドラッグは WM_MOUSEMOVE の MK_LBUTTON で続きを見る。
 *   ・小窓の中のキー入力は、WS_TABSTOP の付いた自前ウィンドウにだけ WM_KEYDOWN で届く（web/w32_popup_js.inc）。
 *     Shift・Ctrl の状態はマウスの wParam（MK_SHIFT・MK_CONTROL）と、WM_KEYDOWN/UP の VK_SHIFT・VK_CONTROL で自分で覚える。
 */
#include "stdafx.h"
#include "../../resource.h"
#include "../Glbldata.h"
#include "../../../common/PinballInfo.h"
#include "../../../common/PinballGap.h"
#include "../../../common/PinballBoardJson.h"
#include "AdminDlgEtcSubGameEditPinball.h"
#include "AdminDlgEtcSubGameEditPinballBoard.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

/* ========================================================================= */
/* 定数・構造体の定義														 */
/* ========================================================================= */
#ifndef DLGC_WANTARROWS
#define DLGC_WANTARROWS		0x0001
#endif
#ifndef DLGC_WANTCHARS
#define DLGC_WANTCHARS		0x0080
#endif

#define PBB_WNDNAME			"SboPinballBoardView"				/* 盤のウィンドウクラス名 */
#define PBB_MARGIN			(8)									/* 盤の左右の余白(ドット)。盤の端まで動かしやすいように */
#define PBB_VIEW_W			(PB_W + PBB_MARGIN * 2)				/* 盤の窓の幅 */
#define PBB_LINE_STEP		(16)								/* スクロールバーの矢印 1 回・ホイール 1 目盛りの 1/3 */
#define PBB_MIN_LEN			(4)									/* ドラッグで縮められる横線の最短(ドット) */
#define PBB_DRAG_STEP		(2)									/* ドラッグの刻み(ドット)。Ctrl で 1 */
#define PBB_KEY_STEP		(1)									/* カーソルキーの刻み。Shift で 8 */
#define PBB_KEY_STEP_BIG	(8)
#define PBB_PHYS_NUM		(10)								/* 物理の入力欄の数 */
#define PBB_TRIAL_TIMER		(1)									/* 試し打ちのタイマー ID */
#define PBB_TRIAL_TICK_MS	(16)								/* 試し打ちのタイマーの間隔(ミリ秒。約 60 回/秒。固定ステップは 1/120 秒なので 1 回に 2 ステップほど進む) */
#define PBB_TRIAL_MAX_MS	(250)								/* 1 回のタイマーで進める実時間の上限(遅れすぎは捨てる。固定ステップで 30 ステップまで) */
#define PBB_TRIAL_FLASH_MS	(200)								/* 当たった部品を光らせる時間 */
#define PBB_TRIAL_LAUNCH_MS	(700)								/* 「打ち出し」ボタンの強さ(↓を押していた時間に直した値) */
#define PBB_SAVE_TIMER		(2)									/* プレイヤー用：作りかけを自動で残すタイマーの ID */
#define PBB_SAVE_MS			(1500)								/* プレイヤー用：作りかけを残す間隔(ミリ秒。変わった時だけ書く) */
#define PBB_INI_SECTION		"PinballBoard"						/* プレイヤー用：作りかけを残す ini の節 */
#define PBB_INI_KEY			"Draft"								/* 同じくキー（値は盤 JSON を 1 行にしたもの） */
#define PBB_DRAFT_BUF		(PBJ_MAX_BYTES + 8)					/* 作りかけを読む入れ物（盤 JSON の上限 16 KiB まで） */

enum {
	PBB_KIND_BUMPER = 0,		/* バンパー（丸） */
	PBB_KIND_TARGET,			/* ターゲット（横線） */
	PBB_KIND_AIM,				/* 狙い的（横線） */
	PBB_KIND_RAMPIN,			/* ランプの入口（横線） */
	PBB_KIND_RAMPOUT,			/* ランプの出口（印） */
};
#define PBB_PARTS_MAX		(PB_SHAPE_BUMPERS_MAX + PB_SHAPE_TARGETS_MAX + PB_SHAPE_AIMS + PB_SHAPE_RAMPS * 2)	/* 部品の数の上限（バンパー 16・ターゲット 12 のとき 34）。今の部品の数は s_nParts */

enum {
	PBB_DRAG_NONE = 0,
	PBB_DRAG_WHOLE,				/* 全体を動かす */
	PBB_DRAG_END1,				/* 横線の左端 */
	PBB_DRAG_END2,				/* 横線の右端 */
};

typedef struct _PBB_PHYS {
	const char	*pszName;			/* 欄の名前 */
	int			nMin;				/* 範囲(最小) */
	int			nMax;				/* 範囲(最大) */
} PBB_PHYS;

typedef struct _PBB_PART {
	int		nKind;				/* PBB_KIND_* */
	int		nNo;				/* 種類の中の番号（バンパーは PinballShape::aBumperX の配列の番号＝枠。盤が高い時は並びの番号と同じ） */
} PBB_PART;

/* ========================================================================= */
/* グローバル変数定義														 */
/* ========================================================================= */
/* 物理の入力欄（PinballShape の nGravity・nEWall・nEArch・nETarget・nEBumper・nEFlipper・nBumperKick・nFlipPower・nLaunchPct・nVMax の順。範囲は Clamp と同じ） */
static const PBB_PHYS s_aPhys[PBB_PHYS_NUM] = {
	{ "重力",					PB_SH_GRAVITY_MIN,	PB_SH_GRAVITY_MAX },
	{ "壁の反発",				0,					PB_SH_E_MAX },
	{ "アーチの反発",			0,					PB_SH_E_MAX },
	{ "ターゲットの反発",		0,					PB_SH_E_MAX },
	{ "バンパーの反発",			0,					PB_SH_E_MAX },
	{ "フリッパーの反発",		0,					PB_SH_E_MAX },
	{ "バンパーが返す速さ",		0,					PB_SH_KICK_MAX },
	{ "フリッパーの強さ%",	PB_SH_FLIPPOW_MIN,	PB_SH_FLIPPOW_MAX },
	{ "打ち出しの強さ%",		PB_SH_LAUNCH_MIN,	PB_SH_LAUNCH_MAX },
	{ "球の速さの上限",			PB_SH_VMAX_MIN,		PB_SH_VMAX_MAX },
};
static HWND s_hWndDlg = NULL;									/* ダイアログのウィンドウハンドル */
static HWND s_hWndParent = NULL;								/* 親ウィンドウ */
static HWND s_hWndBoard = NULL;									/* 盤のウィンドウ */
static BOOL s_bRegistered = FALSE;								/* 盤のウィンドウクラスを登録した */
static BOOL s_bLoading = FALSE;									/* 入力欄に入れている最中(変更通知を無視) */
static PBB_PART s_aPart[PBB_PARTS_MAX];							/* 部品の一覧（バンパー → ターゲット → 狙い的 → ランプの入口 → ランプの出口の順。個数に合わせて BuildParts が作る） */
static int s_nParts = 0;										/* 部品の数 */
static PinballShape s_Shape;									/* 編集中の盤の形 */
static PinballGapResult s_Gap;									/* すき間の検査の結果 */
static int s_nSel = -1;											/* 選んでいる部品(無ければ -1) */
static int s_nScroll = 0;										/* 盤の縦のスクロール位置(ドット) */
static int s_nViewH = 0;										/* 盤の窓の高さ */
static int s_nDrag = PBB_DRAG_NONE;								/* ドラッグ中の動き */
static BOOL s_bDash = FALSE;									/* 点を打つ時に 1 つおき（2 点ずつ）に飛ばして点線にする（使わない部品用） */
static int s_nDashCnt = 0;										/* 点線の何点目か */
static int s_nDragBx = 0, s_nDragBy = 0;						/* ドラッグを始めた盤の座標 */
static int s_nOrgX1 = 0, s_nOrgX2 = 0, s_nOrgY = 0;				/* ドラッグを始めた時の部品の座標 */
static BOOL s_bShift = FALSE, s_bCtrl = FALSE;					/* Shift・Ctrl を押している(キーの通知から覚える) */
static LPBYTE s_pBits = NULL;									/* 描いている DIB のビット(下から上の 32bit) */
static int s_nBitsW = 0, s_nBitsH = 0;							/* 描いている DIB の大きさ */
static BOOL s_bTrial = FALSE;									/* 試し打ち中 */
static PinballGame s_Game;										/* 試し打ちのゲーム（編集中の形で手元だけで進める） */
static DWORD s_dwTrialLast = 0;									/* 前のタイマーの時刻 */
static DWORD s_adwFlashEnd[32];									/* 当たった印（nFlash のビット）ごとの、光らせ終わる時刻(0=光っていない) */
static DWORD s_dwDrawNow = 0;									/* 描画の時刻（光らせの判定用） */
static int s_nTrialBall = 0;									/* 何球目（打ち出した回数） */
static int s_nTrialDrops = 0;									/* 穴に落ちた回数（ボールセーブで戻った分は数えない） */
static BOOL s_bTrialRebuild = FALSE;							/* 物理の値を変えた：次の球（打ち出し位置に戻った時）から反映する */
static BOOL s_bKeyLeft = FALSE, s_bKeyX = FALSE, s_bKeyRight = FALSE, s_bKeyDown = FALSE;	/* 押しているキー(← X → ↓) */
static char s_szTrialLast[160] = "";								/* 前に表示した試し打ちの文字（同じなら書き換えない） */
static BOOL s_bCharge = FALSE;									/* ↓を打ち出し位置で押し始めた（溜めている） */
static DWORD s_dwCharge = 0;									/* ↓を押し始めた時刻 */
static const int s_anTrialLock[] = {							/* 試し打ち中は使えない編集の部品 */
	IDC_PBB_LIST, IDC_PBB_X1, IDC_PBB_X2, IDC_PBB_Y, IDC_PBB_APPLY, IDC_PBB_USE,
	IDC_PBB_ADDBUMPER, IDC_PBB_ADDTARGET, IDC_PBB_REMOVE, IDC_PBB_DEFAULT,
	IDC_PBB_JSONOUT, IDC_PBB_JSONIN,
};
static HWND s_hWndJson = NULL;									/* 盤 JSON の小窓 */
static int s_nJsonMode = 0;										/* 小窓の使い方（0=書き出し 1=読み込み） */
static PinballBoardMeta s_Meta;									/* 盤の名前・作者・説明（管理者用はこの画面に欄が無いので開いている間だけ覚える。プレイヤー用は画面の欄と作りかけに入る） */
static BOOL s_bPlayer = FALSE;									/* プレイヤー用（盤工房）で開いている（サブゲーム情報には触れない） */
static BOOL s_bDirty = FALSE;									/* プレイヤー用：作りかけに残していない変更がある */
static std::string s_strOpenMsg;								/* プレイヤー用：開いた時に出す案内（続きからか、既定の盤からか） */
static std::string s_strMetaErr;								/* プレイヤー用：名前・作者・ひとことが使えない時の理由（空なら問題なし） */
static PinballGame s_GameChk;									/* プレイヤー用：球がレーンを出られるかの検査に使うゲーム（盤が大きいので static） */
static const char s_szHelp[] =
	"クリックで選び、ドラッグで動かす\n"
	"刻みは 2 ドット（Ctrl で 1 ドット）\n"
	"カーソルキーで 1 ドット（Shift で 8）\n"
	"横線は選ぶと両端をつかめる（Ctrl+←→ で右端）\n"
	"赤い部品は、すき間が狭いです\n"
	"点線の灰色は「使わない」部品です\n"
	"バンパー最大 16・ターゲット最大 12 まで足せます";
static const char s_szPlayerHelp[] =
	"クリックで選び、ドラッグで動かす（刻み 2・Ctrl で 1）\n"
	"カーソルキーで 1 ドット（Shift で 8）\n"
	"横線は選ぶと両端をつかめる（Ctrl+←→ で右端）\n"
	"赤い部品＝すき間が狭い／灰色の点線＝使わない\n"
	"バンパー最大 16・ターゲット最大 12 まで足せます\n"
	"編集中の盤は自動で保存（この端末）";
static const char s_szTrialHelp[] =
	"試し打ち中（部品は動かせません）\n"
	"X・← ＝ 左フリッパー\n"
	"→ ＝ 右フリッパー\n"
	"↓ を押して離す ＝ 打ち出し（長く押すほど強い）\n"
	"盤をクリックしてからキーを押してください\n"
	"物理の欄は「範囲に丸める」で次の球から反映\n"
	"点線の灰色は、使わない部品・倒れたターゲット";

/* ========================================================================= */
/* 関数プロトタイプ宣言														 */
/* ========================================================================= */
void ShowDlgEtcSubGameEditPinballBoard(HWND hWndParent);						/* ダイアログ表示(盤の配置の編集) */
void CloseDlgEtcSubGameEditPinballBoard(void);									/* ダイアログ終了(盤の配置の編集) */
BOOL ShowDlgPinballPlayerEditor(HWND hWndParent);								/* ダイアログ表示(プレイヤー用の盤工房。開けない端末（スマホ）なら FALSE) */
void ClosePinballPlayerEditor(void);											/* ダイアログ終了(プレイヤー用の盤工房。作りかけは残す) */
static BOOL OpenBoardDlg(HWND hWndParent, int nDlgID);							/* 盤の編集ダイアログを開く(管理者用・プレイヤー用の共通) */
static void CloseBoardDlg(void);												/* 盤の編集ダイアログを閉じる(共通) */
static const char *HelpText(void);												/* 編集中に出す使い方 */
static void DraftIniName(char *pszName);										/* 作りかけを残す ini のファイル名 */
static void DraftLoad(void);													/* 作りかけを読む(無い・読めない時は既定の盤) */
static BOOL DraftSave(void);													/* 作りかけを残す */
static void DraftFlush(void);													/* 変更があれば作りかけを残す */
static void JsonOneLine(const std::string &strIn, std::string *pstrOut);		/* 盤 JSON の改行・字下げを取って 1 行にする */
static void MetaFixText(std::string *pstr, int nMaxBytes);						/* 名前などを残せる形にする(制御文字を除き、UTF-8 の境目で切る) */
static void MetaLoadEdits(void);												/* 名前・作者・ひとことを入力欄へ */
static void MetaReadEdits(void);												/* 入力欄の名前・作者・ひとことを覚える */
static void PhysReadSilent(PinballShape *pShape);								/* 入力欄の物理の値を、欄は触らずに pShape へ(範囲に丸める。数でない欄は今の値のまま) */
static BOOL LaunchOut(const PinballShape &S);									/* 最大の強さで打ち出した球が、レーンを出られるか */
static LRESULT CALLBACK DlgProc(HWND, UINT, WPARAM, LPARAM);					/* ダイアログ処理 */
static LRESULT CALLBACK BoardProc(HWND, UINT, WPARAM, LPARAM);					/* 盤のウィンドウの処理 */
static BOOL OnInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam);				/* メッセージハンドラ(WM_INITDIALOG) */
static void OnCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify);		/* メッセージハンドラ(WM_COMMAND) */
static void OnVScroll(HWND hWnd, HWND hWndCtl, UINT code, int pos);				/* メッセージハンドラ(WM_VSCROLL) */
static void OnBoardPaint(HWND hWnd);											/* 盤の描画 */
static void OnBoardMouse(UINT msg, WPARAM wParam, LPARAM lParam);				/* 盤のマウス */
static void OnBoardKey(UINT msg, WPARAM wParam);								/* 盤のキー */
static void DrawBoard(void);													/* DIB に盤を描く */
static void DrawPart(int nPart, BOOL bSel);										/* 部品を描く */
static void PutPix(int x, int y, COLORREF cl);									/* 点を打つ */
static void BlendPix(int x, int y, COLORREF cl, int nAlpha);					/* 点を混ぜる(nAlpha は 0〜255) */
static void DrawLine(int x1, int y1, int x2, int y2, COLORREF cl);				/* 線 */
static void DrawRect(int x1, int y1, int x2, int y2, COLORREF cl);				/* 枠 */
static void FillRectBlend(int x1, int y1, int x2, int y2, COLORREF cl, int nAlpha);	/* 塗りつぶし(混ぜる) */
static void DrawCircle(int cx, int cy, int r, COLORREF cl, int nTop);			/* 円（nTop なら中心より上の半分だけ） */
static void FillCircle(int cx, int cy, int r, COLORREF cl, int nAlpha);			/* 円の塗りつぶし(混ぜる) */
static int *PartX1(int nPart);													/* 部品の x（横線は左端）へのポインタ */
static int *PartX2(int nPart);													/* 横線の右端（横線でなければ NULL） */
static int *PartY(int nPart);													/* 部品の y */
static void PartRangeX(int nPart, int *pnMin, int *pnMax);						/* x の範囲 */
static void PartName(int nPart, char *pszOut);									/* 部品の名前 */
static COLORREF PartColor(int nPart);											/* 部品の色 */
static int PartOffBit(int nPart);												/* 部品の「使わない」ビット（PinballShape::dwOff の何ビット目か） */
static BOOL PartIsOff(int nPart);												/* 使わない部品か */
static void RefreshList(void);													/* 部品の一覧を作り直す（使わない部品に印を付ける） */
static void BuildParts(void);													/* 個数に合わせて部品の表を作り直す */
static int FindPart(int nKind, int nNo);										/* 種類と番号から部品の表の位置(無ければ -1) */
static void UpdateButtons(void);												/* 足す・消すボタンの有効・無効 */
static void AddPartBumper(void);												/* バンパーを足す */
static void AddPartTarget(void);												/* ターゲットを足す */
static void RemovePart(void);													/* 選んでいるバンパー・ターゲットを消す */
static int HitPart(int bx, int by);												/* 盤の座標にある部品(無ければ -1) */
static int HitHandle(int nPart, int bx, int by);								/* 選んでいる横線の端をつかんだか(1=左端 2=右端 0=なし) */
static void MoveWhole(int nPart, int nOrgX1, int nOrgX2, int nOrgY, int dx, int dy);	/* 全体を動かす(範囲に収める) */
static void MoveEnd(int nPart, int nEnd, int nOrgX1, int nOrgX2, int dx);		/* 横線の端を動かす */
static int Quantize(int nDelta, int nStep);										/* 刻みに丸める */
static void SelectPart(int nPart, BOOL bScroll);								/* 部品を選ぶ */
static void Renew(BOOL bEdits);													/* 変更の後始末(すき間・表示・再描画) */
static void RenewTexts(void);													/* 画面下の名前・座標・警告 */
static void LoadEdits(void);													/* 選んだ部品の座標を入力欄へ */
static void ApplyEdits(void);													/* 入力欄の座標を選んだ部品へ */
static BOOL GetNum(int nID, int *pnNum);										/* 入力欄の数(数でなければ FALSE) */
static void SetNum(int nID, int nNum);											/* 入力欄に数を設定 */
static void SetScroll(int nPos);												/* スクロール位置を決める */
static void ScrollTo(int nTop, int nBottom);									/* 盤の nTop〜nBottom が見えるようにする */
static void SetDefaultShape(void);												/* 配置・使う／使わない・物理を既定に戻す */
static int *PhysOf(PinballShape *pShape, int nNo);								/* 物理の値(nGravity〜nVMax の nNo 番目)へのポインタ */
static void LoadPhys(void);														/* 物理の値を入力欄へ */
static BOOL ApplyPhys(void);													/* 入力欄の物理の値を読んで範囲に丸める(丸めた値があれば TRUE。警告も出す) */
static void WriteBack(PSUBGAME_PINBALLINFOSAVE pInfo);							/* 配置を書き戻す */
static void TrialToggle(void);													/* 試し打ちの ON/OFF */
static void TrialStart(void);													/* 試し打ちを始める（編集の部品を止める） */
static void TrialStop(void);													/* 試し打ちを終える（盤を編集中の形に戻す） */
static void TrialRestart(void);													/* 試し打ちのゲームを最初から作り直す（リセット） */
static void TrialTick(void);													/* タイマー：実時間ぶん進める */
static void TrialKey(UINT msg, WPARAM wParam);									/* 試し打ちのキー */
static void TrialLaunch(int nHoldMs);											/* 打ち出す（打ち出せたら球数を数える） */
static void TrialReleaseKeys(void);												/* 押しているキーを全部離した扱いにする */
static void TrialStatus(void);													/* 得点・球数・落ちた回数の表示 */
static void TrialDrawOverlay(void);												/* 動くフリッパーとボールを描く */
static int PartFlashBit(int nPart);												/* 部品の当たった印のビット(無ければ -1) */
static BOOL PartFlashing(int nPart);											/* 試し打ち：今当たって光っているか */
static BOOL PartFallen(int nPart);												/* 試し打ち：倒れたターゲット・狙い的か */
static void ShowJsonDlg(int nMode);												/* 盤 JSON の小窓を開く(0=書き出し 1=読み込み) */
static void CloseJsonDlg(void);													/* 盤 JSON の小窓を閉じる */
static LRESULT CALLBACK JsonDlgProc(HWND, UINT, WPARAM, LPARAM);				/* 盤 JSON の小窓の処理 */
static BOOL OnJsonInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam);			/* 盤 JSON の小窓(WM_INITDIALOG) */
static void OnJsonCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify);	/* 盤 JSON の小窓(WM_COMMAND) */
static void JsonLoad(void);														/* 小窓の JSON を検査して、編集中の形にする */

/* ========================================================================= */
/* 関数名：ShowDlgEtcSubGameEditPinballBoard								 */
/* 内容：ダイアログ表示(盤の配置の編集)										 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
void ShowDlgEtcSubGameEditPinballBoard(HWND hWndParent)
{
	PSUBGAME_PINBALLINFOSAVE pInfo;

	if (s_hWndDlg) {
		SetForegroundWindow (s_hWndDlg);
		return;
	}
	if (g_pSubGameInfo == NULL || g_pSubGameInfo->pInfo == NULL || g_pSubGameInfo->byType != SUBGAMEID_PINBALL) {
		return;
	}

	/* 今のサブゲーム情報から盤の形を作る（範囲に丸めた値）。部品の一覧は、その個数に合わせて作る */
	pInfo = (PSUBGAME_PINBALLINFOSAVE)g_pSubGameInfo->pInfo;
	PinballInfoToShape (pInfo, &s_Shape);
	s_bPlayer = FALSE;
	s_Meta = PinballBoardMeta ();
	OpenBoardDlg (hWndParent, IDD_ETC_SUBGAME_EDIT_PINBALL_BOARD);
}

/* ========================================================================= */
/* 関数名：ShowDlgPinballPlayerEditor										 */
/* 内容：ダイアログ表示(プレイヤー用の盤工房)								 */
/*       サブゲーム情報には触れない。この端末の作りかけ（無ければ既定の盤）から始める	 */
/*       戻り値：開けない端末（ブラウザ版のスマホ表示。小窓を出さない作りなので、画面が隠れず操作もできない）は FALSE	 */
/*               呼ぶ側が「パソコンで開いてください」と案内する					 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
BOOL ShowDlgPinballPlayerEditor(HWND hWndParent)
{
#ifdef __EMSCRIPTEN__
	/* スマホ表示（body.sbo-pad。web/shell/sbocli.html）では小窓が出ない（#sbo-popups を隠す） */
	if (EM_ASM_INT({ return document.body.classList.contains('sbo-pad') ? 1 : 0; })) {
		return FALSE;
	}
#endif
	if (s_hWndDlg) {
		SetForegroundWindow (s_hWndDlg);
		return TRUE;
	}
	s_bPlayer = TRUE;
	DraftLoad ();					/* s_Shape・s_Meta・s_strOpenMsg を決める */
	if (!OpenBoardDlg (hWndParent, IDD_PINBALL_PLAYER_BOARD)) {
		s_bPlayer = FALSE;
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：OpenBoardDlg														 */
/* 内容：盤の編集ダイアログを開く（s_Shape・s_Meta・s_bPlayer は呼ぶ側が決めておく）	 */
/*       管理者用は管理者ウィンドウを閉じるまで触れなくする。プレイヤー用はゲーム画面を止めない	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static BOOL OpenBoardDlg(HWND hWndParent, int nDlgID)
{
	BuildParts ();

	s_hWndParent	= hWndParent;
	s_nSel			= -1;
	s_nDrag			= PBB_DRAG_NONE;
	s_bShift		= FALSE;
	s_bCtrl			= FALSE;
	s_bTrial		= FALSE;
	s_bDirty		= FALSE;
	s_hWndDlg = CreateDialog (NULL, (LPCTSTR)nDlgID, hWndParent, (DLGPROC)DlgProc);
	if (s_hWndDlg == NULL) {
		return FALSE;
	}

	/* 親のウィンドウに重ねて出す */
	if (hWndParent) {
		RECT rc;
		GetWindowRect (hWndParent, &rc);
		SetWindowPos (s_hWndDlg, NULL, rc.left + 24, rc.top + 24, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
	}
	/* 管理者用：閉じるまで管理者ウィンドウは触れない（親のダイアログの OK で編集内容が消えないように）。
	   プレイヤー用：親はゲーム画面なので止めない（試し打ちの間も、ゲームの側は動き続ける） */
	if (hWndParent && !s_bPlayer) {
		EnableWindow (hWndParent, FALSE);
	}
	ShowWindow (s_hWndDlg, SW_SHOW);
	return TRUE;
}

/* ========================================================================= */
/* 関数名：CloseDlgEtcSubGameEditPinballBoard								 */
/* 内容：ダイアログ終了(管理者用の盤の配置の編集。編集内容は捨てる)			 */
/*       プレイヤー用の盤工房が開いている時は閉じない（管理者の親ダイアログから呼ばれても影響しない）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
void CloseDlgEtcSubGameEditPinballBoard(void)
{
	if (s_bPlayer) {
		return;
	}
	CloseBoardDlg ();
}

/* ========================================================================= */
/* 関数名：ClosePinballPlayerEditor											 */
/* 内容：ダイアログ終了(プレイヤー用の盤工房。作りかけは残してから閉じる)	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
void ClosePinballPlayerEditor(void)
{
	if (!s_bPlayer) {
		return;
	}
	DraftFlush ();
	CloseBoardDlg ();
}

/* ========================================================================= */
/* 関数名：CloseBoardDlg													 */
/* 内容：盤の編集ダイアログを閉じる（管理者用・プレイヤー用の共通）			 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void CloseBoardDlg(void)
{
	if (s_hWndDlg == NULL) {
		return;
	}
	CloseJsonDlg ();
	if (s_bTrial) {
		KillTimer (s_hWndDlg, PBB_TRIAL_TIMER);
		s_bTrial = FALSE;
	}
	if (s_bPlayer) {
		KillTimer (s_hWndDlg, PBB_SAVE_TIMER);
	}
	if (s_hWndParent && !s_bPlayer) {
		EnableWindow (s_hWndParent, TRUE);
	}
	DestroyWindow (s_hWndDlg);
	s_hWndDlg = NULL;
	s_hWndParent = NULL;
	s_hWndBoard = NULL;
	s_nDrag = PBB_DRAG_NONE;
	s_bPlayer = FALSE;
}

/* ========================================================================= */
/* 関数名：DlgProc															 */
/* 内容：ダイアログ処理														 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static LRESULT CALLBACK DlgProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	HANDLE_MSG (hWnd, WM_INITDIALOG, OnInitDialog);
	HANDLE_MSG (hWnd, WM_COMMAND, OnCommand);
	HANDLE_MSG (hWnd, WM_VSCROLL, OnVScroll);

	case WM_TIMER:			/* 試し打ち */
		if (wParam == PBB_TRIAL_TIMER) {
			TrialTick ();
		} else if (wParam == PBB_SAVE_TIMER) {
			DraftFlush ();			/* プレイヤー用：変わっていれば作りかけを残す */
		}
		break;

	case WM_MOUSEWHEEL:		/* 盤以外の上でも回せるように（盤の上は盤のウィンドウが受ける） */
		SetScroll (s_nScroll - (int)(short)HIWORD (wParam) * (PBB_LINE_STEP * 3) / 120);
		break;

	default:
		return 0;
	}
	return 1;
}

/* ========================================================================= */
/* 関数名：OnInitDialog														 */
/* 内容：メッセージハンドラ(WM_INITDIALOG)									 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static BOOL OnInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam)
{
	int nMax;
	HWND hWndView, hWndScr;
	RECT rc;
	POINT pt;

	s_hWndDlg = hWnd;				/* CreateDialog の戻り値より先にここへ来るので、先に覚える */

	/* 盤のウィンドウクラスを登録（1 回だけ） */
	if (!s_bRegistered) {
		WNDCLASS wc;

		ZeroMemory (&wc, sizeof (wc));
		wc.lpfnWndProc		= (WNDPROC)BoardProc;
		wc.hInstance		= g_hInstance;
		wc.hCursor			= LoadCursor ((HINSTANCE)NULL, IDC_ARROW);
		wc.hbrBackground	= (HBRUSH)GetStockObject (BLACK_BRUSH);
		wc.lpszClassName	= PBB_WNDNAME;
		RegisterClass (&wc);
		s_bRegistered = TRUE;
	}

	/* 盤の窓：リソースの枠（IDC_PBB_VIEW）の位置・高さに、幅 PBB_VIEW_W で作る */
	hWndView = GetDlgItem (hWnd, IDC_PBB_VIEW);
	GetWindowRect (hWndView, &rc);
	pt.x = rc.left;
	pt.y = rc.top;
	ScreenToClient (hWnd, &pt);
	s_nViewH = rc.bottom - rc.top;
	ShowWindow (hWndView, SW_HIDE);
	s_hWndBoard = CreateWindow (PBB_WNDNAME, "", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
			pt.x, pt.y, PBB_VIEW_W, s_nViewH, hWnd, (HMENU)IDC_PBB_BOARD, g_hInstance, NULL);

	/* 縦スクロールバー（開いた時は下の窓＝フリッパー側） */
	nMax = max (0, PB_H - s_nViewH);
	hWndScr = GetDlgItem (hWnd, IDC_PBB_SCROLL);
	SetScrollRange (hWndScr, SB_CTL, 0, nMax, FALSE);
	s_nScroll = nMax;
	SetScrollPos (hWndScr, SB_CTL, s_nScroll, TRUE);

	/* 物理の入力欄（名前に範囲を付ける） */
	{
		int i;
		char szTmp[96];

		for (i = 0; i < PBB_PHYS_NUM; i ++) {
			wsprintf (szTmp, "%s %d〜%d", s_aPhys[i].pszName, s_aPhys[i].nMin, s_aPhys[i].nMax);
			SetDlgItemText (hWnd, IDC_PBB_PHLBL0 + i, szTmp);
		}
		LoadPhys ();
	}

	/* 部品の一覧 */
	RefreshList ();

	SetDlgItemText (hWnd, IDC_PBB_HELP, HelpText ());
	EnableWindow (GetDlgItem (hWnd, IDC_PBB_TRIRESET), FALSE);		/* 試し打ちの間だけ使える */
	EnableWindow (GetDlgItem (hWnd, IDC_PBB_TRILAUNCH), FALSE);

	if (s_bPlayer) {
		/* プレイヤー用：名前・作者・ひとことを欄へ。案内を出し、作りかけを残すタイマーを始める */
		MetaLoadEdits ();
		SetDlgItemText (hWnd, IDC_PBB_PHWARN, s_strOpenMsg.c_str ());
		SetTimer (hWnd, PBB_SAVE_TIMER, PBB_SAVE_MS, NULL);
	}
	Renew (TRUE);
	s_bDirty = FALSE;				/* 開いただけでは「変わった」ことにしない（Renew が印を立てるので戻す） */
	return FALSE;
}

/* ========================================================================= */
/* 関数名：OnCommand														 */
/* 内容：メッセージハンドラ(WM_COMMAND)										 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void OnCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify)
{
	/* 試し打ち中は、部品を編集する操作を受けない（ボタンも使えなくしてあるが、キー操作などで届いても無視する） */
	if (s_bTrial) {
		int i;

		for (i = 0; i < (int)(sizeof (s_anTrialLock) / sizeof (s_anTrialLock[0])); i ++) {
			if (nID == s_anTrialLock[i]) {
				return;
			}
		}
	}
	switch (nID) {
	case IDC_PBB_TRIAL:
		if (nCodeNotify == BN_CLICKED) {
			TrialToggle ();
		}
		break;

	case IDC_PBB_TRIRESET:
		if (nCodeNotify == BN_CLICKED && s_bTrial) {
			TrialRestart ();
			if (s_hWndBoard) {
				SetFocus (s_hWndBoard);
			}
		}
		break;

	case IDC_PBB_TRILAUNCH:
		if (nCodeNotify == BN_CLICKED && s_bTrial) {
			TrialLaunch (PBB_TRIAL_LAUNCH_MS);
			if (s_hWndBoard) {
				SetFocus (s_hWndBoard);
			}
		}
		break;

	case IDOK:
		{
			/* 物理の欄に範囲外・数でない値があれば、丸めて警告を出して止まる（直した値を見てからもう一度 OK） */
			if (ApplyPhys ()) {
				break;
			}
			if (s_bPlayer) {
				/* プレイヤー用：作りかけを残して閉じる（サブゲーム情報・サーバーには何もしない） */
				ClosePinballPlayerEditor ();
				break;
			}
			/* 親のサブゲーム情報が今も同じピンボールなら、配置・物理を書き戻す */
			if (g_pSubGameInfo && g_pSubGameInfo->pInfo && g_pSubGameInfo->byType == SUBGAMEID_PINBALL) {
				WriteBack ((PSUBGAME_PINBALLINFOSAVE)g_pSubGameInfo->pInfo);
				ReloadPhysDlgEtcSubGameEditPinball ();		/* 親の入力欄（フリッパーの強さ・反発）を書き戻した値に */
			}
			CloseBoardDlg ();
		}
		break;

	case IDCANCEL:
		if (s_bPlayer) {
			ClosePinballPlayerEditor ();		/* 閉じるボタン：自動保存しているので、残してから閉じる */
		} else {
			CloseBoardDlg ();
		}
		break;

	case IDC_PBB_META_NAME:
	case IDC_PBB_META_AUTHOR:
	case IDC_PBB_META_DESC:
		if (s_bPlayer && nCodeNotify == EN_CHANGE && !s_bLoading) {
			MetaReadEdits ();
			if (!s_bTrial) {
				RenewTexts ();
			}
		}
		break;

	case IDC_PBB_PHVAL0:
	case IDC_PBB_PHVAL1:
	case IDC_PBB_PHVAL2:
	case IDC_PBB_PHVAL3:
	case IDC_PBB_PHVAL4:
	case IDC_PBB_PHVAL5:
	case IDC_PBB_PHVAL6:
	case IDC_PBB_PHVAL7:
	case IDC_PBB_PHVAL8:
	case IDC_PBB_PHVAL9:
		if (s_bPlayer && nCodeNotify == EN_CHANGE && !s_bLoading) {
			s_bDirty = TRUE;		/* 打ちかけの物理の値も作りかけに残す（残す時に範囲に丸めて読む） */
		}
		break;

	case IDC_PBB_LIST:
		if (nCodeNotify == LBN_SELCHANGE) {
			int nSel = (int)SendDlgItemMessage (hWnd, IDC_PBB_LIST, LB_GETCURSEL, 0, 0);
			if (nSel >= 0 && nSel < s_nParts && nSel != s_nSel) {
				SelectPart (nSel, TRUE);
			}
		}
		break;

	case IDC_PBB_X1:
	case IDC_PBB_X2:
	case IDC_PBB_Y:
		if (nCodeNotify == EN_CHANGE && !s_bLoading) {
			ApplyEdits ();
		}
		break;

	case IDC_PBB_APPLY:		/* 入力欄の値を反映し、範囲に収めた値を入力欄へ戻す */
		ApplyEdits ();
		Renew (TRUE);
		break;

	case IDC_PBB_USE:		/* この部品を使う（チェックを外すと使わない） */
		if (nCodeNotify == BN_CLICKED && s_nSel >= 0 && PartOffBit (s_nSel) >= 0) {
			unsigned int dwBit = 1u << PartOffBit (s_nSel);

			if (IsDlgButtonChecked (hWnd, IDC_PBB_USE) == BST_CHECKED) {
				s_Shape.dwOff &= ~dwBit;
			} else {
				s_Shape.dwOff |= dwBit;
			}
			RefreshList ();
			Renew (FALSE);
		}
		break;

	case IDC_PBB_ADDBUMPER:
		if (nCodeNotify == BN_CLICKED) {
			AddPartBumper ();
		}
		break;

	case IDC_PBB_ADDTARGET:
		if (nCodeNotify == BN_CLICKED) {
			AddPartTarget ();
		}
		break;

	case IDC_PBB_REMOVE:
		if (nCodeNotify == BN_CLICKED) {
			RemovePart ();
		}
		break;

	case IDC_PBB_PHAPPLY:	/* 物理の入力欄を範囲に丸める */
		if (nCodeNotify == BN_CLICKED) {
			if (!ApplyPhys ()) {
				SetDlgItemText (hWnd, IDC_PBB_PHWARN, "物理の値は、すべて範囲の中です。");
			}
			if (s_bTrial) {
				s_bTrialRebuild = TRUE;		/* 次の球（打ち出し位置に戻った時）から反映 */
			}
		}
		break;

	case IDC_PBB_JSONOUT:	/* 盤 JSON の書き出し（小窓の編集欄に出す） */
		if (nCodeNotify == BN_CLICKED) {
			ApplyPhys ();		/* 物理の入力欄に打ちかけの値があれば、範囲に丸めて取り込んでから書き出す */
			ShowJsonDlg (0);
		}
		break;

	case IDC_PBB_JSONIN:	/* 盤 JSON の読み込み（小窓の編集欄に貼り付ける） */
		if (nCodeNotify == BN_CLICKED) {
			ShowJsonDlg (1);
		}
		break;

	case IDC_PBB_DEFAULT:
		if (MessageBox (hWnd, "盤の配置（バンパー・ターゲット・狙い的・ランプ。個数も）と、部品の使う／使わない、物理の値を既定に戻します。\nよろしいですか？",
				"盤の配置の編集", MB_YESNO) == IDYES) {
			SetDefaultShape ();
			LoadPhys ();
			SetDlgItemText (hWnd, IDC_PBB_PHWARN, "");
			BuildParts ();
			s_nSel = -1;
			RefreshList ();
			Renew (TRUE);
		}
		break;
	}
}

/* ========================================================================= */
/* 関数名：OnVScroll														 */
/* 内容：メッセージハンドラ(WM_VSCROLL)										 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void OnVScroll(HWND hWnd, HWND hWndCtl, UINT code, int pos)
{
	switch (code) {
	case SB_LINEUP:
		SetScroll (s_nScroll - PBB_LINE_STEP);
		break;
	case SB_LINEDOWN:
		SetScroll (s_nScroll + PBB_LINE_STEP);
		break;
	case SB_PAGEUP:
		SetScroll (s_nScroll - (s_nViewH - PBB_LINE_STEP));
		break;
	case SB_PAGEDOWN:
		SetScroll (s_nScroll + (s_nViewH - PBB_LINE_STEP));
		break;
	case SB_THUMBPOSITION:
	case SB_THUMBTRACK:
		SetScroll (pos);
		break;
	}
}

/* ========================================================================= */
/* 関数名：BoardProc														 */
/* 内容：盤のウィンドウの処理												 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static LRESULT CALLBACK BoardProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	case WM_PAINT:
		OnBoardPaint (hWnd);
		return 0;

	case WM_ERASEBKGND:
		return 1;

	case WM_GETDLGCODE:		/* カーソルキーをダイアログに取られない */
		return DLGC_WANTARROWS | DLGC_WANTCHARS;

	case WM_LBUTTONDOWN:
	case WM_MOUSEMOVE:
	case WM_LBUTTONUP:
		OnBoardMouse (msg, wParam, lParam);
		return 0;

	case WM_MOUSEWHEEL:
		SetScroll (s_nScroll - (int)(short)HIWORD (wParam) * (PBB_LINE_STEP * 3) / 120);
		return 0;

	case WM_KEYDOWN:
	case WM_KEYUP:
		OnBoardKey (msg, wParam);
		return 0;

	case WM_KILLFOCUS:
		if (s_bTrial) {
			TrialReleaseKeys ();		/* キーを離したまま窓を出ても、フリッパーが上がりっぱなしにならない */
		}
		s_bShift = FALSE;
		s_bCtrl = FALSE;
		s_nDrag = PBB_DRAG_NONE;
		return 0;
	}
	return DefWindowProc (hWnd, msg, wParam, lParam);
}

/* ========================================================================= */
/* 関数名：OnBoardMouse														 */
/* 内容：盤のマウス（クリックで選ぶ・ドラッグで動かす）						 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void OnBoardMouse(UINT msg, WPARAM wParam, LPARAM lParam)
{
	int x, y, bx, by, nHit, nHandle, nStep, dx, dy;
	int *pX1, *pX2, *pY;

	if (s_bTrial) {			/* 試し打ち中は部品を動かさない（クリックでキーの受け先にするだけ） */
		if (msg == WM_LBUTTONDOWN && s_hWndBoard) {
			SetFocus (s_hWndBoard);
		}
		return;
	}
	x = (int)(short)LOWORD (lParam);
	y = (int)(short)HIWORD (lParam);
	bx = x - PBB_MARGIN;
	by = y + s_nScroll;
	/* Shift・Ctrl は、マウスの通知が持っている値で覚え直す */
	s_bShift = (wParam & MK_SHIFT) ? TRUE : FALSE;
	s_bCtrl = (wParam & MK_CONTROL) ? TRUE : FALSE;

	switch (msg) {
	case WM_LBUTTONDOWN:
		if (s_hWndBoard) {
			SetFocus (s_hWndBoard);			/* このあとのカーソルキーを受ける */
		}
		s_nDrag = PBB_DRAG_NONE;
		/* 選んでいる横線の端をつかんだ？ → 長さを変える */
		nHandle = (s_nSel >= 0) ? HitHandle (s_nSel, bx, by) : 0;
		if (nHandle) {
			nHit = s_nSel;
		} else {
			nHit = HitPart (bx, by);
		}
		if (nHit < 0) {
			SelectPart (-1, FALSE);
			return;
		}
		if (nHit != s_nSel) {
			SelectPart (nHit, FALSE);
		}
		pX1 = PartX1 (nHit);
		pX2 = PartX2 (nHit);
		pY = PartY (nHit);
		s_nOrgX1 = *pX1;
		s_nOrgX2 = pX2 ? *pX2 : *pX1;
		s_nOrgY = *pY;
		s_nDragBx = bx;
		s_nDragBy = by;
		s_nDrag = nHandle ? ((nHandle == 1) ? PBB_DRAG_END1 : PBB_DRAG_END2) : PBB_DRAG_WHOLE;
		break;

	case WM_MOUSEMOVE:
		if (s_nDrag == PBB_DRAG_NONE || s_nSel < 0) {
			return;
		}
		if (!(wParam & MK_LBUTTON)) {		/* 窓の外で離した */
			s_nDrag = PBB_DRAG_NONE;
			return;
		}
		nStep = s_bCtrl ? 1 : PBB_DRAG_STEP;
		dx = Quantize (bx - s_nDragBx, nStep);
		dy = Quantize (by - s_nDragBy, nStep);
		if (s_nDrag == PBB_DRAG_WHOLE) {
			MoveWhole (s_nSel, s_nOrgX1, s_nOrgX2, s_nOrgY, dx, dy);
		} else {
			MoveEnd (s_nSel, (s_nDrag == PBB_DRAG_END1) ? 1 : 2, s_nOrgX1, s_nOrgX2, dx);
		}
		Renew (TRUE);
		break;

	case WM_LBUTTONUP:
		s_nDrag = PBB_DRAG_NONE;
		break;
	}
}

/* ========================================================================= */
/* 関数名：OnBoardKey														 */
/* 内容：盤のキー（カーソルキーで動かす）									 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void OnBoardKey(UINT msg, WPARAM wParam)
{
	int nStep, dx, dy;
	int *pX1, *pX2, *pY;
	BOOL bShift, bCtrl;

	if (s_bTrial) {
		TrialKey (msg, wParam);
		return;
	}
	/* Shift・Ctrl の押し離し（互換層ではゲームのキー状態が更新されないので自分で覚える） */
	if (wParam == VK_SHIFT) {
		s_bShift = (msg == WM_KEYDOWN) ? TRUE : FALSE;
		return;
	}
	if (wParam == VK_CONTROL) {
		s_bCtrl = (msg == WM_KEYDOWN) ? TRUE : FALSE;
		return;
	}
	if (msg != WM_KEYDOWN || s_nSel < 0) {
		return;
	}
	if (wParam != VK_LEFT && wParam != VK_RIGHT && wParam != VK_UP && wParam != VK_DOWN) {
		return;
	}
	bShift = (s_bShift || (GetKeyState (VK_SHIFT) & 0x8000)) ? TRUE : FALSE;
	bCtrl = (s_bCtrl || (GetKeyState (VK_CONTROL) & 0x8000)) ? TRUE : FALSE;
	nStep = bShift ? PBB_KEY_STEP_BIG : PBB_KEY_STEP;
	dx = 0;
	dy = 0;
	switch (wParam) {
	case VK_LEFT:	dx = -nStep;	break;
	case VK_RIGHT:	dx = nStep;		break;
	case VK_UP:		dy = -nStep;	break;
	case VK_DOWN:	dy = nStep;		break;
	}

	pX1 = PartX1 (s_nSel);
	pX2 = PartX2 (s_nSel);
	pY = PartY (s_nSel);
	if (bCtrl && pX2) {
		/* Ctrl+←→：横線の右端だけ動かして長さを変える */
		if (dx) {
			MoveEnd (s_nSel, 2, *pX1, *pX2, dx);
		}
	} else {
		MoveWhole (s_nSel, *pX1, pX2 ? *pX2 : *pX1, *pY, dx, dy);
	}
	Renew (TRUE);
}

/* ========================================================================= */
/* 関数名：OnBoardPaint														 */
/* 内容：盤の描画（1 枚の DIB に描いてから転送）							 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void OnBoardPaint(HWND hWnd)
{
	HDC hDC, hDCDib;
	PAINTSTRUCT ps;
	RECT rc;
	CImg32 Dib;

	hDC = BeginPaint (hWnd, &ps);
	GetClientRect (hWnd, &rc);
	if (rc.right > 0 && rc.bottom > 0 && Dib.Create (rc.right, rc.bottom)) {
		hDCDib = Dib.Lock ();
		s_pBits = Dib.GetBits ();
		s_nBitsW = rc.right;
		s_nBitsH = rc.bottom;
		DrawBoard ();
		BitBlt (hDC, 0, 0, rc.right, rc.bottom, hDCDib, 0, 0, SRCCOPY);
		Dib.Unlock ();
		s_pBits = NULL;
	}
	EndPaint (hWnd, &ps);
}

/* ========================================================================= */
/* 関数名：DrawBoard														 */
/* 内容：DIB に盤を描く（壁・アーチ・フリッパーは薄く、部品は色分け）		 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void DrawBoard(void)
{
	int i, y, nOfsX, nOfsY;
	const PinballTable &T = PinballGetTable ();
	COLORREF clWall = RGB (92, 104, 140), clFlip = RGB (130, 142, 176);

	nOfsX = PBB_MARGIN;
	nOfsY = -s_nScroll;
	s_dwDrawNow = timeGetTime ();

	/* 背景（盤の外は暗く） */
	FillRectBlend (0, 0, s_nBitsW - 1, s_nBitsH - 1, RGB (10, 12, 20), 255);
	FillRectBlend (nOfsX, nOfsY, nOfsX + PB_W - 1, nOfsY + PB_H - 1, RGB (20, 26, 42), 255);
	/* 32 ドットごとの薄い横線（位置の目安） */
	for (y = 0; y < PB_H; y += 32) {
		DrawLine (nOfsX, nOfsY + y, nOfsX + PB_W - 1, nOfsY + y, RGB (30, 38, 60));
	}

	/* 壁（ターゲット・狙い的でない線分） */
	for (i = 0; i < T.nSeg; i ++) {
		const PBSEG &W = T.aSeg[i];
		if (W.nTarget >= 0) {
			continue;
		}
		DrawLine (nOfsX + W.x1 / PB_FP, nOfsY + W.y1 / PB_FP, nOfsX + W.x2 / PB_FP, nOfsY + W.y2 / PB_FP, clWall);
	}
	/* アーチ（中心より上の半円） */
	DrawCircle (nOfsX + T.nArchCx / PB_FP, nOfsY + T.nArchCy / PB_FP, T.nArchR / PB_FP, clWall, TRUE);
	/* フリッパー（休み位置と上がり切った位置）と軸 */
	for (i = 0; i < 2; i ++) {
		int nPx = (i == 0) ? T.nPivotLx : T.nPivotRx, tx, ty;

		PinballFlipperTip (T, i, 0, &tx, &ty);
		DrawLine (nOfsX + nPx / PB_FP, nOfsY + T.nPivotY / PB_FP, nOfsX + tx / PB_FP, nOfsY + ty / PB_FP, clFlip);
		PinballFlipperTip (T, i, PB_FLIP_STEPS, &tx, &ty);
		DrawLine (nOfsX + nPx / PB_FP, nOfsY + T.nPivotY / PB_FP, nOfsX + tx / PB_FP, nOfsY + ty / PB_FP, RGB (60, 68, 92));
		FillCircle (nOfsX + nPx / PB_FP, nOfsY + T.nPivotY / PB_FP, 3, clFlip, 255);
	}

	/* 部品（大きい物を先に描き、選んだ物は最後にもう一度上へ） */
	for (i = 0; i < s_nParts; i ++) {
		if (s_aPart[i].nKind == PBB_KIND_BUMPER) DrawPart (i, FALSE);
	}
	for (i = 0; i < s_nParts; i ++) {
		if (s_aPart[i].nKind != PBB_KIND_BUMPER) DrawPart (i, FALSE);
	}
	if (s_nSel >= 0 && !s_bTrial) {
		DrawPart (s_nSel, TRUE);
	}
	if (s_bTrial) {
		TrialDrawOverlay ();
	}
}

/* ========================================================================= */
/* 関数名：DrawPart															 */
/* 内容：部品を描く															 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void DrawPart(int nPart, BOOL bSel)
{
	int nKind = s_aPart[nPart].nKind, nNo = s_aPart[nPart].nNo;
	int x1 = *PartX1 (nPart), y = *PartY (nPart), x2 = PartX2 (nPart) ? *PartX2 (nPart) : x1;
	int nBad = 0;
	BOOL bOff = PartIsOff (nPart);
	BOOL bFlash = FALSE;
	COLORREF cl;

	if (s_bTrial) {			/* 試し打ち：倒れたターゲットは「使わない」と同じ薄い点線。選択・すき間の赤は出さない */
		bSel = FALSE;
		if (PartFallen (nPart)) {
			bOff = TRUE;
		}
	}
	switch (nKind) {
	case PBB_KIND_BUMPER:	nBad = s_Gap.abBumper[nNo];		break;
	case PBB_KIND_TARGET:	nBad = s_Gap.abTarget[nNo];		break;
	case PBB_KIND_AIM:		nBad = s_Gap.abAim[nNo];		break;
	case PBB_KIND_RAMPOUT:	nBad = s_Gap.abRampOut[nNo];	break;
	}
	cl = bSel ? RGB (255, 236, 60) : nBad ? RGB (255, 56, 56) : PartColor (nPart);
	if (bOff) {
		/* 使わない部品：灰色の点線で薄く（選んでいる時だけ少し黄色み）。すき間の警告は出さない（検査の対象外） */
		cl = bSel ? RGB (170, 160, 80) : RGB (96, 102, 122);
		nBad = 0;
		s_bDash = TRUE;
		s_nDashCnt = 0;
	} else if (s_bTrial) {
		nBad = 0;
		bFlash = PartFlashing (nPart);
		cl = bFlash ? RGB (255, 255, 170) : PartColor (nPart);
	}

	/* 画面の座標へ */
	x1 += PBB_MARGIN;
	x2 += PBB_MARGIN;
	y -= s_nScroll;

	switch (nKind) {
	case PBB_KIND_BUMPER:
		if (bSel && nBad) {
			DrawCircle (x1, y, PB_BUMPER_R / PB_FP + 2, RGB (255, 56, 56), FALSE);
		}
		if (!bOff) {
			FillCircle (x1, y, PB_BUMPER_R / PB_FP, cl, bFlash ? 200 : bSel ? 110 : 60);
		}
		DrawCircle (x1, y, PB_BUMPER_R / PB_FP, cl, FALSE);
		DrawLine (x1 - 2, y, x1 + 2, y, cl);
		DrawLine (x1, y - 2, x1, y + 2, cl);
		break;

	case PBB_KIND_TARGET:
	case PBB_KIND_AIM:
		if (bSel && nBad) {
			DrawRect (x1 - 4, y - 4, x2 + 4, y + 4, RGB (255, 56, 56));
		}
		if (bOff) {
			DrawLine (x1, y, x2, y, cl);
		} else {
			FillRectBlend (x1, y - 1, x2, y + 1, cl, 255);
		}
		if (bSel) {			/* 端をつかむ目印 */
			DrawRect (x1 - 3, y - 3, x1 + 3, y + 3, cl);
			DrawRect (x2 - 3, y - 3, x2 + 3, y + 3, cl);
		}
		break;

	case PBB_KIND_RAMPIN:
		{
			/* 入口から出口へ薄い線（どこへ出るかの目安） */
			int ox = *PartX1 (s_nParts - PB_SHAPE_RAMPS + nNo) + PBB_MARGIN, oy = *PartY (s_nParts - PB_SHAPE_RAMPS + nNo) - s_nScroll;
			if (!bOff) {
				DrawLine ((x1 + x2) / 2, y, ox, oy, bSel ? RGB (150, 140, 40) : RGB (80, 40, 90));
			}
		}
		if (bOff) {
			DrawLine (x1, y, x2, y, cl);
		} else {
			FillRectBlend (x1, y - 1, x2, y + 1, cl, 255);
		}
		DrawLine (x1, y - 4, x1, y + 4, cl);
		DrawLine (x2, y - 4, x2, y + 4, cl);
		if (bSel) {
			DrawRect (x1 - 3, y - 3, x1 + 3, y + 3, cl);
			DrawRect (x2 - 3, y - 3, x2 + 3, y + 3, cl);
		}
		break;

	case PBB_KIND_RAMPOUT:
		{
			/* 出る向き（速さの向き。1 ステップあたりの 1/256 ドット） */
			int vx = s_Shape.aRampVx[nNo], vy = s_Shape.aRampVy[nNo];
			if (!bOff) {
				DrawLine (x1, y, x1 + vx * 12 / PB_FP, y + vy * 12 / PB_FP, bSel ? cl : RGB (120, 70, 130));
			}
		}
		if (bSel && nBad) {
			DrawCircle (x1, y, 8, RGB (255, 56, 56), FALSE);
		}
		DrawCircle (x1, y, 4, cl, FALSE);
		DrawLine (x1 - 4, y, x1 + 4, y, cl);
		DrawLine (x1, y - 4, x1, y + 4, cl);
		break;
	}
	s_bDash = FALSE;
}

/* ========================================================================= */
/* 関数名：PutPix ほか（DIB への描画の部品）								 */
/* 内容：点・線・枠・塗りつぶし・円											 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void PutPix(int x, int y, COLORREF cl)
{
	PDWORD pdw;

	if (s_pBits == NULL || x < 0 || y < 0 || x >= s_nBitsW || y >= s_nBitsH) {
		return;
	}
	if (s_bDash && ((s_nDashCnt ++ / 2) & 1)) {
		return;			/* 点線：2 点描いて 2 点飛ばす */
	}
	pdw = (PDWORD)(s_pBits + ((s_nBitsH - 1 - y) * s_nBitsW + x) * 4);
	*pdw = ((cl & 0x0000FF) << 16) | (cl & 0x00FF00) | ((cl & 0xFF0000) >> 16);
}

static void BlendPix(int x, int y, COLORREF cl, int nAlpha)
{
	PBYTE p;

	if (s_pBits == NULL || x < 0 || y < 0 || x >= s_nBitsW || y >= s_nBitsH) {
		return;
	}
	p = s_pBits + ((s_nBitsH - 1 - y) * s_nBitsW + x) * 4;		/* B, G, R, X */
	p[0] = (BYTE)((p[0] * (255 - nAlpha) + GetBValue (cl) * nAlpha) / 255);
	p[1] = (BYTE)((p[1] * (255 - nAlpha) + GetGValue (cl) * nAlpha) / 255);
	p[2] = (BYTE)((p[2] * (255 - nAlpha) + GetRValue (cl) * nAlpha) / 255);
}

static void DrawLine(int x1, int y1, int x2, int y2, COLORREF cl)
{
	int dx = (x2 > x1) ? (x2 - x1) : (x1 - x2), dy = (y2 > y1) ? (y2 - y1) : (y1 - y2);
	int sx = (x1 < x2) ? 1 : -1, sy = (y1 < y2) ? 1 : -1;
	int err = dx - dy, e2, nLoop = 0;

	for (;;) {
		PutPix (x1, y1, cl);
		if ((x1 == x2 && y1 == y2) || ++ nLoop > 4000) {
			break;
		}
		e2 = err * 2;
		if (e2 > -dy) { err -= dy; x1 += sx; }
		if (e2 < dx)  { err += dx; y1 += sy; }
	}
}

static void DrawRect(int x1, int y1, int x2, int y2, COLORREF cl)
{
	DrawLine (x1, y1, x2, y1, cl);
	DrawLine (x1, y2, x2, y2, cl);
	DrawLine (x1, y1, x1, y2, cl);
	DrawLine (x2, y1, x2, y2, cl);
}

static void FillRectBlend(int x1, int y1, int x2, int y2, COLORREF cl, int nAlpha)
{
	int x, y;

	if (y1 < 0) y1 = 0;
	if (x1 < 0) x1 = 0;
	if (x2 >= s_nBitsW) x2 = s_nBitsW - 1;
	if (y2 >= s_nBitsH) y2 = s_nBitsH - 1;
	for (y = y1; y <= y2; y ++) {
		for (x = x1; x <= x2; x ++) {
			if (nAlpha >= 255) {
				PutPix (x, y, cl);
			} else {
				BlendPix (x, y, cl, nAlpha);
			}
		}
	}
}

static void DrawCircle(int cx, int cy, int r, COLORREF cl, int nTop)
{
	int x = r, y = 0, err = 1 - r;

	while (x >= y) {
		PutPix (cx + x, cy - y, cl);	PutPix (cx - x, cy - y, cl);
		PutPix (cx + y, cy - x, cl);	PutPix (cx - y, cy - x, cl);
		if (!nTop) {
			PutPix (cx + x, cy + y, cl);	PutPix (cx - x, cy + y, cl);
			PutPix (cx + y, cy + x, cl);	PutPix (cx - y, cy + x, cl);
		}
		y ++;
		if (err < 0) {
			err += 2 * y + 1;
		} else {
			x --;
			err += 2 * (y - x) + 1;
		}
	}
}

static void FillCircle(int cx, int cy, int r, COLORREF cl, int nAlpha)
{
	int x, y;

	for (y = -r; y <= r; y ++) {
		for (x = -r; x <= r; x ++) {
			if (x * x + y * y > r * r) {
				continue;
			}
			if (nAlpha >= 255) {
				PutPix (cx + x, cy + y, cl);
			} else {
				BlendPix (cx + x, cy + y, cl, nAlpha);
			}
		}
	}
}

/* ========================================================================= */
/* 関数名：PartX1 ほか（部品の座標・範囲・名前・色）						 */
/* 内容：部品の番号から、盤の形（s_Shape）の値を引く						 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static int *PartX1(int nPart)
{
	int nNo = s_aPart[nPart].nNo;

	switch (s_aPart[nPart].nKind) {
	case PBB_KIND_BUMPER:	return &s_Shape.aBumperX[nNo];
	case PBB_KIND_TARGET:	return &s_Shape.aTargetX1[nNo];
	case PBB_KIND_AIM:		return &s_Shape.aAimX1[nNo];
	case PBB_KIND_RAMPIN:	return &s_Shape.aRampX1[nNo];
	}
	return &s_Shape.aRampOx[nNo];
}

static int *PartX2(int nPart)
{
	int nNo = s_aPart[nPart].nNo;

	switch (s_aPart[nPart].nKind) {
	case PBB_KIND_TARGET:	return &s_Shape.aTargetX2[nNo];
	case PBB_KIND_AIM:		return &s_Shape.aAimX2[nNo];
	case PBB_KIND_RAMPIN:	return &s_Shape.aRampX2[nNo];
	}
	return NULL;
}

static int *PartY(int nPart)
{
	int nNo = s_aPart[nPart].nNo;

	switch (s_aPart[nPart].nKind) {
	case PBB_KIND_BUMPER:	return &s_Shape.aBumperY[nNo];
	case PBB_KIND_TARGET:	return &s_Shape.aTargetY[nNo];
	case PBB_KIND_AIM:		return &s_Shape.aAimY[nNo];
	case PBB_KIND_RAMPIN:	return &s_Shape.aRampY[nNo];
	}
	return &s_Shape.aRampOy[nNo];
}

/* x の範囲（バンパー・出口は円・点が壁をはみ出さない範囲、横線は線の太さが壁をはみ出さない範囲）。y は PB_SH_Y_MIN〜PB_SH_Y_MAX 共通 */
static void PartRangeX(int nPart, int *pnMin, int *pnMax)
{
	if (PartX2 (nPart)) {
		*pnMin = PB_SH_TX_MIN;
		*pnMax = PB_SH_TX_MAX;
	} else {
		*pnMin = PB_SH_BX_MIN;
		*pnMax = PB_SH_BX_MAX;
	}
}

static void PartName(int nPart, char *pszOut)
{
	int nNo = s_aPart[nPart].nNo;
	LPCSTR pszSide = (nNo == 0) ? "左" : "右";

	switch (s_aPart[nPart].nKind) {
	case PBB_KIND_BUMPER:	wsprintf (pszOut, "バンパー %d", PbBumperRank (nNo) + 1);	break;		/* 並びの番号（盤が高い時は枠と同じ） */
	case PBB_KIND_TARGET:	wsprintf (pszOut, "ターゲット %d", nNo + 1);		break;
	case PBB_KIND_AIM:		wsprintf (pszOut, "狙い的 %s", pszSide);			break;
	case PBB_KIND_RAMPIN:	wsprintf (pszOut, "ランプ%sの入口", pszSide);		break;
	default:				wsprintf (pszOut, "ランプ%sの出口", pszSide);		break;
	}
}

static COLORREF PartColor(int nPart)
{
	switch (s_aPart[nPart].nKind) {
	case PBB_KIND_BUMPER:	return RGB (255, 150, 40);		/* オレンジ */
	case PBB_KIND_TARGET:	return RGB (90, 220, 110);		/* 緑 */
	case PBB_KIND_AIM:		return RGB (70, 200, 240);		/* 水色 */
	case PBB_KIND_RAMPIN:	return RGB (230, 100, 230);		/* ピンク */
	}
	return RGB (255, 170, 250);							/* 薄いピンク（出口） */
}

/* 部品の「使わない」ビット（common/Pinball.h の PB_OFF_*。ランプの入口・出口は同じビット。指定できない部品は -1） */
static int PartOffBit(int nPart)
{
	int nNo = s_aPart[nPart].nNo;

	switch (s_aPart[nPart].nKind) {
	case PBB_KIND_BUMPER:	return (nNo < PB_SHAPE_BUMPERS) ? PB_OFF_BUMPER0 + nNo : -1;		/* 足した分（枠 9 以降）は「使わない」の指定が無い（要らなければ消す） */
	case PBB_KIND_TARGET:	return (nNo < PB_SHAPE_TARGETS) ? PB_OFF_TARGET0 + nNo : -1;
	case PBB_KIND_AIM:		return PB_OFF_AIM0 + nNo;
	}
	return PB_OFF_RAMP0 + nNo;
}

static BOOL PartIsOff(int nPart)
{
	int nBit = PartOffBit (nPart);

	return (nBit >= 0 && ((s_Shape.dwOff >> nBit) & 1u)) ? TRUE : FALSE;
}

/* 部品の一覧を作り直す（使わない部品の名前の後ろに「（使わない）」を付ける。選んでいる行と先頭の位置は保つ） */
static void RefreshList(void)
{
	char szTmp[96];
	int i, nTop;

	if (s_hWndDlg == NULL) {
		return;
	}
	nTop = (int)SendDlgItemMessage (s_hWndDlg, IDC_PBB_LIST, LB_GETTOPINDEX, 0, 0);
	SendDlgItemMessage (s_hWndDlg, IDC_PBB_LIST, LB_RESETCONTENT, 0, 0);
	for (i = 0; i < s_nParts; i ++) {
		PartName (i, szTmp);
		if (PartIsOff (i)) {
			strcat (szTmp, "（使わない）");
		}
		SendDlgItemMessage (s_hWndDlg, IDC_PBB_LIST, LB_ADDSTRING, 0, (LPARAM)szTmp);
	}
	if (nTop > 0) {
		SendDlgItemMessage (s_hWndDlg, IDC_PBB_LIST, LB_SETTOPINDEX, (WPARAM)nTop, 0);
	}
	SendDlgItemMessage (s_hWndDlg, IDC_PBB_LIST, LB_SETCURSEL, (WPARAM)s_nSel, 0);	/* -1 で選択なし */
}

/* ========================================================================= */
/* 関数名：BuildParts														 */
/* 内容：個数（s_Shape.nBumpers・nTargets）に合わせて部品の表を作り直す。選んでいる部品は呼ぶ側が決め直す	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void BuildParts(void)
{
	int i, n = 0;

	for (i = 0; i < s_Shape.nBumpers; i ++)	{ s_aPart[n].nKind = PBB_KIND_BUMPER;	s_aPart[n].nNo = PbBumperSlot (i); n ++; }	/* 並びの順（配列の番号は枠） */
	for (i = 0; i < s_Shape.nTargets; i ++)	{ s_aPart[n].nKind = PBB_KIND_TARGET;	s_aPart[n].nNo = i; n ++; }
	for (i = 0; i < PB_SHAPE_AIMS; i ++)	{ s_aPart[n].nKind = PBB_KIND_AIM;		s_aPart[n].nNo = i; n ++; }
	for (i = 0; i < PB_SHAPE_RAMPS; i ++)	{ s_aPart[n].nKind = PBB_KIND_RAMPIN;	s_aPart[n].nNo = i; n ++; }
	for (i = 0; i < PB_SHAPE_RAMPS; i ++)	{ s_aPart[n].nKind = PBB_KIND_RAMPOUT;	s_aPart[n].nNo = i; n ++; }
	s_nParts = n;
}

/* 種類と番号から部品の表の位置（無ければ -1） */
static int FindPart(int nKind, int nNo)
{
	int i;

	for (i = 0; i < s_nParts; i ++) {
		if (s_aPart[i].nKind == nKind && s_aPart[i].nNo == nNo) {
			return i;
		}
	}
	return -1;
}

/* ========================================================================= */
/* 関数名：UpdateButtons													 */
/* 内容：足す・消すボタンの有効・無効（個数が上限なら足せない。バンパー・ターゲット以外を選んでいたら消せない）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void UpdateButtons(void)
{
	BOOL bRemove;

	if (s_hWndDlg == NULL) {
		return;
	}
	if (s_bTrial) {			/* 試し打ち中は編集のボタンを使えなくする */
		return;
	}
	bRemove = (s_nSel >= 0 && (s_aPart[s_nSel].nKind == PBB_KIND_BUMPER || s_aPart[s_nSel].nKind == PBB_KIND_TARGET)) ? TRUE : FALSE;
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_ADDBUMPER), (s_Shape.nBumpers < PB_BUMPERS_MAX) ? TRUE : FALSE);
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_ADDTARGET), (s_Shape.nTargets < PB_TARGETS_MAX) ? TRUE : FALSE);
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_REMOVE), bRemove);
}

/* ========================================================================= */
/* 関数名：AddPartBumper・AddPartTarget										 */
/* 内容：バンパー・ターゲットを 1 つ足す。すき間の狭くならない余裕のある場所を探し（PinballGapFindFree）、無ければ今見ている窓の真ん中に置く（赤い警告が出る）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void AddPartBumper(void)
{
	int nX, nY, nSlot;

	if (s_Shape.nBumpers >= PB_BUMPERS_MAX) {
		return;
	}
	if (!PinballGapFindFree (s_Shape, 0, &nX, &nY)) {
		nX = PB_W / 2;
		nY = s_nScroll + s_nViewH / 2;
	}
	nSlot = s_Shape.AddBumper (nX, nY);
	if (nSlot < 0) {
		return;
	}
	BuildParts ();
	s_nSel = FindPart (PBB_KIND_BUMPER, nSlot);
	RefreshList ();
	SelectPart (s_nSel, TRUE);
}

static void AddPartTarget(void)
{
	int nX, nY, nNo;

	if (s_Shape.nTargets >= PB_TARGETS_MAX) {
		return;
	}
	if (!PinballGapFindFree (s_Shape, 1, &nX, &nY)) {
		nX = (PB_W - PBGAP_TARGET_LEN) / 2;
		nY = s_nScroll + s_nViewH / 2;
	}
	nNo = s_Shape.AddTarget (nX, nX + PBGAP_TARGET_LEN, nY);
	if (nNo < 0) {
		return;
	}
	BuildParts ();
	s_nSel = FindPart (PBB_KIND_TARGET, nNo);
	RefreshList ();
	SelectPart (s_nSel, TRUE);
}

/* ========================================================================= */
/* 関数名：RemovePart														 */
/* 内容：選んでいるバンパー・ターゲットを消す（後ろの番号は前へ詰まり、「使わない」の指定も一緒に詰まる。選択は外れる）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void RemovePart(void)
{
	int nKind, nNo, bOk = 0;

	if (s_nSel < 0) {
		return;
	}
	nKind = s_aPart[s_nSel].nKind;
	nNo = s_aPart[s_nSel].nNo;
	if (nKind == PBB_KIND_BUMPER) {
		bOk = s_Shape.RemoveBumper (nNo);
	} else if (nKind == PBB_KIND_TARGET) {
		bOk = s_Shape.RemoveTarget (nNo);
	}
	if (!bOk) {
		return;
	}
	s_nDrag = PBB_DRAG_NONE;
	BuildParts ();
	s_nSel = -1;
	RefreshList ();
	Renew (TRUE);
}

/* ========================================================================= */
/* 関数名：HitPart															 */
/* 内容：盤の座標にある部品。重なる時は小さい物（出口＜横線＜バンパー、横線は短い順）、同じならあとの番号（上に描いた物） */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static int HitPart(int bx, int by)
{
	int i, nBest = -1, nBestScore = 0x7FFFFFFF;

	for (i = 0; i < s_nParts; i ++) {
		int x1 = *PartX1 (i), y = *PartY (i), nScore;
		int *pX2 = PartX2 (i);

		switch (s_aPart[i].nKind) {
		case PBB_KIND_BUMPER:
			{
				int dx = bx - x1, dy = by - y, r = PB_BUMPER_R / PB_FP + 1;
				if (dx * dx + dy * dy > r * r) continue;
				nScore = 2000;
			}
			break;
		case PBB_KIND_RAMPOUT:
			if (bx < x1 - 5 || bx > x1 + 5 || by < y - 5 || by > y + 5) continue;
			nScore = 0;
			break;
		default:
			if (bx < x1 - 3 || bx > *pX2 + 3 || by < y - 3 || by > y + 3) continue;
			nScore = 1000 + (*pX2 - x1);
			break;
		}
		if (nScore <= nBestScore) {			/* 同じ点数なら、あとの番号を優先 */
			nBestScore = nScore;
			nBest = i;
		}
	}
	return nBest;
}

/* ========================================================================= */
/* 関数名：HitHandle														 */
/* 内容：選んでいる横線の端をつかんだか（1=左端 2=右端 0=なし）				 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static int HitHandle(int nPart, int bx, int by)
{
	int *pX2 = PartX2 (nPart);
	int x1, x2, y, d1, d2;

	if (pX2 == NULL) {
		return 0;
	}
	x1 = *PartX1 (nPart);
	x2 = *pX2;
	y = *PartY (nPart);
	if (by < y - 5 || by > y + 5) {
		return 0;
	}
	d1 = (bx > x1) ? (bx - x1) : (x1 - bx);
	d2 = (bx > x2) ? (bx - x2) : (x2 - bx);
	if (d1 > 4 && d2 > 4) {
		return 0;
	}
	return (d1 <= d2) ? 1 : 2;
}

/* ========================================================================= */
/* 関数名：MoveWhole														 */
/* 内容：全体を動かす（範囲に収める。横線は長さを変えずに収める）			 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void MoveWhole(int nPart, int nOrgX1, int nOrgX2, int nOrgY, int dx, int dy)
{
	int nMin, nMax;
	int *pX1 = PartX1 (nPart), *pX2 = PartX2 (nPart), *pY = PartY (nPart);

	PartRangeX (nPart, &nMin, &nMax);
	dx = PbClampI (dx, nMin - nOrgX1, nMax - nOrgX2);
	*pX1 = nOrgX1 + dx;
	if (pX2) {
		*pX2 = nOrgX2 + dx;
	}
	*pY = PbClampI (nOrgY + dy, PB_SH_Y_MIN, PB_SH_Y_MAX);
}

/* ========================================================================= */
/* 関数名：MoveEnd															 */
/* 内容：横線の端を動かす（nEnd 1=左端 2=右端。最短 PBB_MIN_LEN）			 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void MoveEnd(int nPart, int nEnd, int nOrgX1, int nOrgX2, int dx)
{
	int nMin, nMax, nLo, nHi;
	int *pX1 = PartX1 (nPart), *pX2 = PartX2 (nPart);

	if (pX2 == NULL) {
		return;
	}
	PartRangeX (nPart, &nMin, &nMax);
	if (nEnd == 1) {
		nLo = nMin;
		nHi = nOrgX2 - PBB_MIN_LEN;
		if (nHi < nLo) nHi = nLo;
		*pX1 = PbClampI (nOrgX1 + dx, nLo, nHi);
		*pX2 = nOrgX2;
	} else {
		nLo = nOrgX1 + PBB_MIN_LEN;
		nHi = nMax;
		if (nLo > nHi) nLo = nHi;
		*pX1 = nOrgX1;
		*pX2 = PbClampI (nOrgX2 + dx, nLo, nHi);
	}
}

/* ========================================================================= */
/* 関数名：Quantize															 */
/* 内容：動かした量を刻みに丸める（0 に近い向きへ丸めず、四捨五入）			 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static int Quantize(int nDelta, int nStep)
{
	if (nStep <= 1) {
		return nDelta;
	}
	if (nDelta >= 0) {
		return ((nDelta + nStep / 2) / nStep) * nStep;
	}
	return -(((-nDelta + nStep / 2) / nStep) * nStep);
}

/* ========================================================================= */
/* 関数名：SelectPart														 */
/* 内容：部品を選ぶ（-1 で選択を外す。bScroll なら盤の窓に見えるよう動かす）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void SelectPart(int nPart, BOOL bScroll)
{
	s_nSel = nPart;
	SendDlgItemMessage (s_hWndDlg, IDC_PBB_LIST, LB_SETCURSEL, (WPARAM)nPart, 0);	/* -1 で選択なし */
	if (bScroll && nPart >= 0) {
		int y = *PartY (nPart);
		ScrollTo (y - 24, y + 24);
	}
	Renew (TRUE);
}

/* ========================================================================= */
/* 関数名：Renew															 */
/* 内容：変更の後始末（すき間の検査・表示・再描画）。bEdits なら入力欄も直す	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void Renew(BOOL bEdits)
{
	s_bDirty = TRUE;		/* プレイヤー用：作りかけに残していない変更（管理者用では使わない） */
	s_Shape.Clamp ();
	PinballGapCheck (s_Shape, &s_Gap);
	if (bEdits) {
		LoadEdits ();
	}
	RenewTexts ();
	UpdateButtons ();
	if (s_hWndBoard) {
		InvalidateRect (s_hWndBoard, NULL, FALSE);
	}
}

/* ========================================================================= */
/* 関数名：RenewTexts														 */
/* 内容：画面下の名前・座標・警告											 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void RenewTexts(void)
{
	char szName[64], szTmp[192];
	int *pX2;

	if (s_nSel < 0) {
		SetDlgItemText (s_hWndDlg, IDC_PBB_STATUS, "選んでいる部品：なし（盤の部品をクリックしてください）");
	} else {
		PartName (s_nSel, szName);
		if (PartIsOff (s_nSel)) {
			strcat (szName, "（使わない）");
		}
		pX2 = PartX2 (s_nSel);
		if (pX2) {
			wsprintf (szTmp, "選んでいる部品：%s　X=%d〜%d（長さ%d）　Y=%d", szName, *PartX1 (s_nSel), *pX2, *pX2 - *PartX1 (s_nSel), *PartY (s_nSel));
		} else {
			wsprintf (szTmp, "選んでいる部品：%s　X=%d　Y=%d", szName, *PartX1 (s_nSel), *PartY (s_nSel));
		}
		SetDlgItemText (s_hWndDlg, IDC_PBB_STATUS, szTmp);
	}
	SetDlgItemText (s_hWndDlg, IDC_PBB_WARN, s_Gap.nBad ? "すき間が狭い部品があります（赤い部品。保存はできます）" : "");
	if (s_bPlayer) {
		/* プレイヤー用の注意（下の 1 か所）：名前・作者・ひとことが使えない理由と、球がレーンを出られない盤 */
		std::string strMsg = s_strMetaErr;

		if (!s_bTrial && !LaunchOut (s_Shape)) {
			if (!strMsg.empty ()) {
				strMsg += "\n";
			}
			strMsg += "警告：打ち出した球がレーンを出られません（球が出ず、遊べない盤です）。打ち出しの強さ%を上げてください。";
		}
		SetDlgItemText (s_hWndDlg, IDC_PBB_META_MSG, strMsg.c_str ());
	}
}

/* ========================================================================= */
/* 関数名：LoadEdits														 */
/* 内容：選んだ部品の名前・座標を入力欄へ									 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void LoadEdits(void)
{
	char szName[64];
	BOOL bSel = (s_nSel >= 0), bLine = FALSE;
	int nID;

	s_bLoading = TRUE;
	if (bSel) {
		PartName (s_nSel, szName);
		bLine = (PartX2 (s_nSel) != NULL);
		SetDlgItemText (s_hWndDlg, IDC_PBB_NAME, szName);
		SetDlgItemText (s_hWndDlg, IDC_PBB_LBLX1, bLine ? "X1：" : "X：");
		SetNum (IDC_PBB_X1, *PartX1 (s_nSel));
		if (bLine) {
			SetNum (IDC_PBB_X2, *PartX2 (s_nSel));
		} else {
			SetDlgItemText (s_hWndDlg, IDC_PBB_X2, "");
		}
		SetNum (IDC_PBB_Y, *PartY (s_nSel));
	} else {
		SetDlgItemText (s_hWndDlg, IDC_PBB_NAME, "（部品を選んでください）");
		SetDlgItemText (s_hWndDlg, IDC_PBB_X1, "");
		SetDlgItemText (s_hWndDlg, IDC_PBB_X2, "");
		SetDlgItemText (s_hWndDlg, IDC_PBB_Y, "");
	}
	s_bLoading = FALSE;

	/* 選んでいなければ入力欄は使えない。X2 は横線だけ */
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_X1), bSel);
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_Y), bSel);
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_APPLY), bSel);
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_USE), (bSel && PartOffBit (s_nSel) >= 0) ? TRUE : FALSE);		/* 足したバンパー・ターゲットは「使わない」にできない（消す） */
	CheckDlgButton (s_hWndDlg, IDC_PBB_USE, (bSel && PartIsOff (s_nSel)) ? BST_UNCHECKED : BST_CHECKED);
	nID = (bSel && bLine) ? SW_SHOW : SW_HIDE;
	ShowWindow (GetDlgItem (s_hWndDlg, IDC_PBB_X2), nID);
	ShowWindow (GetDlgItem (s_hWndDlg, IDC_PBB_LBLX2), nID);
}

/* ========================================================================= */
/* 関数名：ApplyEdits														 */
/* 内容：入力欄の座標を選んだ部品へ（範囲に収める。横線は X1 ≤ X2 の時だけ）	 */
/*       入力途中の値で入力欄を書き換えないよう、入力欄はそのまま			 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void ApplyEdits(void)
{
	int nX1, nX2, nY, nMin, nMax;
	int *pX2;

	if (s_nSel < 0) {
		return;
	}
	PartRangeX (s_nSel, &nMin, &nMax);
	pX2 = PartX2 (s_nSel);
	if (GetNum (IDC_PBB_X1, &nX1)) {
		nX1 = PbClampI (nX1, nMin, nMax);
		if (pX2 == NULL) {
			*PartX1 (s_nSel) = nX1;
		} else if (GetNum (IDC_PBB_X2, &nX2)) {
			nX2 = PbClampI (nX2, nMin, nMax);
			if (nX1 <= nX2) {		/* 入れ替わっている間は、そろうまで反映しない */
				*PartX1 (s_nSel) = nX1;
				*pX2 = nX2;
			}
		}
	}
	if (GetNum (IDC_PBB_Y, &nY)) {
		*PartY (s_nSel) = PbClampI (nY, PB_SH_Y_MIN, PB_SH_Y_MAX);
	}
	Renew (FALSE);
}

/* ========================================================================= */
/* 関数名：GetNum															 */
/* 内容：入力欄の数を取得（空・数字でない時は FALSE）						 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static BOOL GetNum(int nID, int *pnNum)
{
	char szTmp[32];
	char *p;

	ZeroMemory (szTmp, sizeof (szTmp));
	GetWindowText (GetDlgItem (s_hWndDlg, nID), szTmp, sizeof (szTmp));
	p = szTmp;
	if (*p == '-') {
		p ++;
	}
	if (*p < '0' || *p > '9') {
		return FALSE;
	}
	*pnNum = atoi (szTmp);
	return TRUE;
}

/* ========================================================================= */
/* 関数名：SetNum															 */
/* 内容：入力欄に数を設定													 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void SetNum(int nID, int nNum)
{
	char szTmp[32];

	wsprintf (szTmp, "%d", nNum);
	SetWindowText (GetDlgItem (s_hWndDlg, nID), szTmp);
}

/* ========================================================================= */
/* 関数名：SetScroll														 */
/* 内容：スクロール位置を決める（0〜PB_H-窓の高さに収める）					 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void SetScroll(int nPos)
{
	int nMax = PB_H - s_nViewH;

	if (nMax < 0) nMax = 0;
	nPos = PbClampI (nPos, 0, nMax);
	if (s_hWndDlg) {
		SetScrollPos (GetDlgItem (s_hWndDlg, IDC_PBB_SCROLL), SB_CTL, nPos, TRUE);
	}
	if (nPos == s_nScroll) {
		return;
	}
	s_nScroll = nPos;
	if (s_hWndBoard) {
		InvalidateRect (s_hWndBoard, NULL, FALSE);
	}
}

/* ========================================================================= */
/* 関数名：ScrollTo															 */
/* 内容：盤の nTop〜nBottom が窓に見えるようにする							 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void ScrollTo(int nTop, int nBottom)
{
	if (nTop < s_nScroll) {
		SetScroll (nTop);
	} else if (nBottom > s_nScroll + s_nViewH) {
		SetScroll (nBottom - s_nViewH);
	}
}

/* ========================================================================= */
/* 関数名：SetDefaultShape													 */
/* 内容：配置・使う／使わない・物理の値を既定に戻す							 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void SetDefaultShape(void)
{
	PinballShape D;
	int i;

	D.SetDefault ();
	s_Shape.dwOff = D.dwOff;			/* 使う／使わないも既定（全部使う）に戻す */
	for (i = 0; i < PBB_PHYS_NUM; i ++) {		/* 物理の値も既定に戻す */
		*PhysOf (&s_Shape, i) = *PhysOf (&D, i);
	}
	s_Shape.nBumpers = D.nBumpers;		/* 個数も既定（バンパー 9・ターゲット 6）に戻す */
	s_Shape.nTargets = D.nTargets;
	for (i = 0; i < PB_SHAPE_BUMPERS_MAX; i ++) {
		s_Shape.aBumperX[i] = D.aBumperX[i];
		s_Shape.aBumperY[i] = D.aBumperY[i];
	}
	for (i = 0; i < PB_SHAPE_TARGETS_MAX; i ++) {
		s_Shape.aTargetX1[i] = D.aTargetX1[i];
		s_Shape.aTargetX2[i] = D.aTargetX2[i];
		s_Shape.aTargetY[i] = D.aTargetY[i];
	}
	for (i = 0; i < PB_SHAPE_AIMS; i ++) {
		s_Shape.aAimX1[i] = D.aAimX1[i];
		s_Shape.aAimX2[i] = D.aAimX2[i];
		s_Shape.aAimY[i] = D.aAimY[i];
	}
	for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
		s_Shape.aRampX1[i] = D.aRampX1[i];
		s_Shape.aRampX2[i] = D.aRampX2[i];
		s_Shape.aRampY[i] = D.aRampY[i];
		s_Shape.aRampOx[i] = D.aRampOx[i];
		s_Shape.aRampOy[i] = D.aRampOy[i];
		s_Shape.aRampVx[i] = D.aRampVx[i];
		s_Shape.aRampVy[i] = D.aRampVy[i];
	}
}

/* ========================================================================= */
/* 関数名：WriteBack														 */
/* 内容：配置・物理を書き戻す（バンパー・ターゲット・狙い的・ランプの欄と、バンパー・ターゲットの個数、使わない部品、物理の欄） */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void WriteBack(PSUBGAME_PINBALLINFOSAVE pInfo)
{
	int i;

	s_Shape.Clamp ();
	s_Shape.NormalizeUnused ();			/* 個数の外の（使わない）枠は既定の値にそろえて保存する */
	pInfo->byBumperCount = (BYTE)s_Shape.nBumpers;
	pInfo->byTargetCount = (BYTE)s_Shape.nTargets;
	for (i = 0; i < PB_SHAPE_BUMPERS; i ++) {
		pInfo->awBumperX[i] = (WORD)s_Shape.aBumperX[i];
		pInfo->awBumperY[i] = (WORD)s_Shape.aBumperY[i];
	}
	for (i = PB_SHAPE_BUMPERS; i < PB_SHAPE_BUMPERS_MAX; i ++) {
		pInfo->awBumperXEx[i - PB_SHAPE_BUMPERS] = (WORD)s_Shape.aBumperX[i];
		pInfo->awBumperYEx[i - PB_SHAPE_BUMPERS] = (WORD)s_Shape.aBumperY[i];
	}
	for (i = 0; i < PB_SHAPE_TARGETS; i ++) {
		pInfo->awTargetX1[i] = (WORD)s_Shape.aTargetX1[i];
		pInfo->awTargetX2[i] = (WORD)s_Shape.aTargetX2[i];
		pInfo->awTargetY[i] = (WORD)s_Shape.aTargetY[i];
	}
	for (i = PB_SHAPE_TARGETS; i < PB_SHAPE_TARGETS_MAX; i ++) {
		pInfo->awTargetX1Ex[i - PB_SHAPE_TARGETS] = (WORD)s_Shape.aTargetX1[i];
		pInfo->awTargetX2Ex[i - PB_SHAPE_TARGETS] = (WORD)s_Shape.aTargetX2[i];
		pInfo->awTargetYEx[i - PB_SHAPE_TARGETS] = (WORD)s_Shape.aTargetY[i];
	}
	for (i = 0; i < PB_SHAPE_AIMS; i ++) {
		pInfo->awAimX1[i] = (WORD)s_Shape.aAimX1[i];
		pInfo->awAimX2[i] = (WORD)s_Shape.aAimX2[i];
		pInfo->awAimY[i] = (WORD)s_Shape.aAimY[i];
	}
	for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
		pInfo->awRampX1[i] = (WORD)s_Shape.aRampX1[i];
		pInfo->awRampX2[i] = (WORD)s_Shape.aRampX2[i];
		pInfo->awRampY[i] = (WORD)s_Shape.aRampY[i];
		pInfo->awRampOx[i] = (WORD)s_Shape.aRampOx[i];
		pInfo->awRampOy[i] = (WORD)s_Shape.aRampOy[i];
	}
	pInfo->dwPartsOff = s_Shape.dwOff;		/* 使わない部品（Clamp 済み＝この盤に無い部品のビットは落ちている） */
	pInfo->wGravity		= (WORD)s_Shape.nGravity;	pInfo->wEWall		= (WORD)s_Shape.nEWall;		pInfo->wEArch		= (WORD)s_Shape.nEArch;
	pInfo->wETarget		= (WORD)s_Shape.nETarget;	pInfo->wEBumper		= (WORD)s_Shape.nEBumper;	pInfo->wEFlipper	= (WORD)s_Shape.nEFlipper;
	pInfo->wBumperKick	= (WORD)s_Shape.nBumperKick;	pInfo->wFlipPower	= (WORD)s_Shape.nFlipPower;	pInfo->wLaunchPct	= (WORD)s_Shape.nLaunchPct;
	pInfo->wVMax		= (WORD)s_Shape.nVMax;		/* 物理（Clamp 済み） */
}

/* ========================================================================= */
/* 関数名：PhysOf															 */
/* 内容：物理の値(nGravity〜nVMax の nNo 番目)へのポインタ					 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static int *PhysOf(PinballShape *pShape, int nNo)
{
	int *apn[PBB_PHYS_NUM];

	apn[0] = &pShape->nGravity;		apn[1] = &pShape->nEWall;		apn[2] = &pShape->nEArch;
	apn[3] = &pShape->nETarget;		apn[4] = &pShape->nEBumper;		apn[5] = &pShape->nEFlipper;
	apn[6] = &pShape->nBumperKick;	apn[7] = &pShape->nFlipPower;	apn[8] = &pShape->nLaunchPct;
	apn[9] = &pShape->nVMax;
	return apn[PbClampI (nNo, 0, PBB_PHYS_NUM - 1)];
}

/* ========================================================================= */
/* 関数名：LoadPhys															 */
/* 内容：物理の値を入力欄へ													 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void LoadPhys(void)
{
	int i;

	s_bLoading = TRUE;
	for (i = 0; i < PBB_PHYS_NUM; i ++) {
		SetNum (IDC_PBB_PHVAL0 + i, *PhysOf (&s_Shape, i));
	}
	s_bLoading = FALSE;
}

/* ========================================================================= */
/* 関数名：ApplyPhys														 */
/* 内容：入力欄の物理の値を読んで範囲に丸める（数でない欄は今の値のまま）。	 */
/*       丸めた欄・数でない欄があれば、欄を直して警告を出し TRUE を返す		 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static BOOL ApplyPhys(void)
{
	int i, nNum, nFix;
	int nBad = 0;
	char szTmp[256], szOne[96];

	szTmp[0] = '\0';
	for (i = 0; i < PBB_PHYS_NUM; i ++) {
		if (GetNum (IDC_PBB_PHVAL0 + i, &nNum)) {
			nFix = PbClampI (nNum, s_aPhys[i].nMin, s_aPhys[i].nMax);
			if (nFix == nNum) {
				*PhysOf (&s_Shape, i) = nNum;
				continue;
			}
			*PhysOf (&s_Shape, i) = nFix;
			wsprintf (szOne, "%s：%d → %d\n", s_aPhys[i].pszName, nNum, nFix);
		} else {
			wsprintf (szOne, "%s：数ではないので今の値のまま\n", s_aPhys[i].pszName);
		}
		nBad ++;
		if (strlen (szTmp) + strlen (szOne) < sizeof (szTmp)) {		/* 欄に入りきらない分は省く（個数だけ数える） */
			strcat (szTmp, szOne);
		}
	}
	if (s_bPlayer) {
		s_bDirty = TRUE;
		if (!s_bTrial) {
			RenewTexts ();		/* 物理を変えたので、球がレーンを出られるかの警告を見直す（試し打ちの表示は触らない） */
		}
	}
	if (nBad == 0) {
		SetDlgItemText (s_hWndDlg, IDC_PBB_PHWARN, "");
		return FALSE;
	}
	LoadPhys ();
	if (strlen (szTmp) + 40 < sizeof (szTmp)) {
		strcat (szTmp, s_bPlayer ? "範囲に丸めました。\n（もう一度「保存して閉じる」で確定）" : "範囲に丸めました。\n（OK でもう一度確定）");
	}
	SetDlgItemText (s_hWndDlg, IDC_PBB_PHWARN, szTmp);
	return TRUE;
}

/* Copyright(C)URARA-works 2026 */

/* ========================================================================= */
/* プレイヤー用：作りかけの保存・読み込みと、入力欄の補助					 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数名：HelpText															 */
/* 内容：編集中に出す使い方（プレイヤー用は自動保存の案内つき）				 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static const char *HelpText(void)
{
	return s_bPlayer ? s_szPlayerHelp : s_szHelp;
}

/* ========================================================================= */
/* 関数名：DraftIniName														 */
/* 内容：作りかけを残す ini のファイル名（ほかの設定と同じ SboCli.ini。ブラウザ版は IndexedDB に残る）	 */
/*       pszName は MAX_PATH + 1 バイト以上										 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void DraftIniName(char *pszName)
{
	ZeroMemory (pszName, MAX_PATH + 1);
	GetModuleFileName (NULL, pszName, MAX_PATH);
	if (strlen (pszName) >= 3) {
		pszName[strlen (pszName) - 3] = 0;
		strcat (pszName, "ini");
	}
}

/* ========================================================================= */
/* 関数名：JsonOneLine														 */
/* 内容：盤 JSON（PinballBoardToJson の出力）を 1 行にする。ini の値は 1 行しか持てないため	 */
/*       改行と、そのあとの字下げの空白を取る。文字列の中に改行は無い（制御文字は使えない）ので、中身は変わらない	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void JsonOneLine(const std::string &strIn, std::string *pstrOut)
{
	std::string strOut;
	size_t i = 0, n = strIn.size ();

	while (i < n) {
		if (strIn[i] == '\r' || strIn[i] == '\n') {
			i ++;
			while (i < n && strIn[i] == ' ') {		/* 行頭の字下げ */
				i ++;
			}
			continue;
		}
		strOut += strIn[i];
		i ++;
	}
	*pstrOut = strOut;
}

/* ========================================================================= */
/* 関数名：MetaFixText														 */
/* 内容：名前・作者・ひとことを、作りかけに残せる形にする（制御文字を除き、nMaxBytes を超える分は UTF-8 の境目で切る）	 */
/*       書き出し（JSON書き出し）は切らずに理由を出す。ここは自動保存で値を落とさず残すための処理	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void MetaFixText(std::string *pstr, int nMaxBytes)
{
	std::string strOut;
	size_t i;

	for (i = 0; i < pstr->size (); i ++) {
		unsigned char c = (unsigned char)(*pstr)[i];
		if (c < 0x20 || c == 0x7F) {
			continue;
		}
		strOut += (char)c;
	}
	if ((int)strOut.size () > nMaxBytes) {
		size_t n = (size_t)nMaxBytes;

		while (n > 0 && (((unsigned char)strOut[n]) & 0xC0) == 0x80) {		/* 切る位置が文字の途中なら、その文字ごと落とす */
			n --;
		}
		strOut.resize (n);
	}
	*pstr = strOut;
}

/* ========================================================================= */
/* 関数名：MetaLoadEdits・MetaReadEdits										 */
/* 内容：名前・作者・ひとこと（s_Meta）と入力欄の受け渡し					 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void MetaLoadEdits(void)
{
	s_bLoading = TRUE;
	SetDlgItemText (s_hWndDlg, IDC_PBB_META_NAME, s_Meta.strName.c_str ());
	SetDlgItemText (s_hWndDlg, IDC_PBB_META_AUTHOR, s_Meta.strAuthor.c_str ());
	SetDlgItemText (s_hWndDlg, IDC_PBB_META_DESC, s_Meta.strDesc.c_str ());
	s_bLoading = FALSE;
	s_strMetaErr = "";
	s_bDirty = TRUE;
}

static void MetaReadEdits(void)
{
	static const int s_anID[3] = { IDC_PBB_META_NAME, IDC_PBB_META_AUTHOR, IDC_PBB_META_DESC };
	std::string *apStr[3];
	std::string strJson, strErr;
	int i;

	apStr[0] = &s_Meta.strName;
	apStr[1] = &s_Meta.strAuthor;
	apStr[2] = &s_Meta.strDesc;
	for (i = 0; i < 3; i ++) {
		int nLen = GetWindowTextLength (GetDlgItem (s_hWndDlg, s_anID[i]));
		std::vector<char> aText;

		if (nLen < 0 || nLen > 4096) {		/* 長すぎる貼り付けは中身を見ずに切る（後で長さの注意が出る） */
			nLen = 4096;
		}
		aText.assign (nLen + 1, 0);
		GetWindowText (GetDlgItem (s_hWndDlg, s_anID[i]), &aText[0], nLen + 1);
		*apStr[i] = &aText[0];
	}
	/* 使えない時（長すぎる・制御文字）の理由。残す時は MetaFixText で切るので値は落ちないが、JSON書き出しは断る */
	s_strMetaErr = "";
	if (!PinballBoardToJson (s_Shape, s_Meta, &strJson, &strErr)) {
		s_strMetaErr = "注意：" + strErr;
	}
	s_bDirty = TRUE;
}

/* ========================================================================= */
/* 関数名：PhysReadSilent													 */
/* 内容：入力欄の物理の値を pShape へ（範囲に丸める。数でない欄は今の値のまま）	 */
/*       ApplyPhys と違って欄・警告は触らない（自動保存のタイマーから呼べる）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void PhysReadSilent(PinballShape *pShape)
{
	int i, nNum;

	for (i = 0; i < PBB_PHYS_NUM; i ++) {
		if (GetNum (IDC_PBB_PHVAL0 + i, &nNum)) {
			*PhysOf (pShape, i) = PbClampI (nNum, s_aPhys[i].nMin, s_aPhys[i].nMax);
		}
	}
}

/* ========================================================================= */
/* 関数名：LaunchOut														 */
/* 内容：最大の強さで打ち出した球が、打ち出しレーンを出られるか（頭の中で動かして確かめる）	 */
/*       レーンの上まで届かない盤（打ち出しの強さ%が低すぎる・重力が強すぎるなど）は、球が出ず遊べない	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static BOOL LaunchOut(const PinballShape &S)
{
	PinballConfig Cfg;
	PinballShape T = S;
	int i;

	T.Clamp ();
	Cfg.SetDefault ();
	s_GameChk.Start (&Cfg, &T);
	if (!s_GameChk.Launch (PB_CHARGE_MS)) {
		return TRUE;				/* 打ち出せない（想定外）時は、警告を出さない */
	}
	for (i = 0; i < 1200; i ++) {		/* 1/120 秒 × 1200 ＝ 10 秒 */
		s_GameChk.Step ();
		if (s_GameChk.nX < s_GameChk.Tbl.nLaneL - PB_BALL_R) {
			return TRUE;			/* レーンの仕切りより左（盤の中）へ出た */
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：DraftLoad														 */
/* 内容：作りかけを読む（s_Shape・s_Meta・s_strOpenMsg を決める）			 */
/*       無ければ既定の盤。読めなければ（壊れている・新しい形式）既定の盤にして理由を案内する。	 */
/*       範囲外の値は範囲に丸めて読む（PBJ_CLAMP）。サブゲーム情報・サーバーは見ない		 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void DraftLoad(void)
{
	char szIni[MAX_PATH + 1];
	std::vector<char> aBuf (PBB_DRAFT_BUF, 0);
	PinballShape S;
	PinballBoardMeta M;
	std::string strErr;
	std::vector<std::string> aWarn;

	s_Shape.SetDefault ();
	s_Shape.Clamp ();
	s_Meta = PinballBoardMeta ();
	s_strOpenMsg = "既定の盤から\n始めました。\n編集内容は自動で\n保存されます。";

	DraftIniName (szIni);
	GetPrivateProfileString (PBB_INI_SECTION, PBB_INI_KEY, "", &aBuf[0], PBB_DRAFT_BUF - 1, szIni);
	if (aBuf[0] == 0) {
		return;
	}
	if (!PinballBoardFromJson (&aBuf[0], strlen (&aBuf[0]), PBJ_CLAMP | PBJ_GAP_WARN, &S, &M, &strErr, &aWarn)) {
		s_strOpenMsg = "前の作りかけを\n読めなかったので、\n既定の盤から\n始めました。";
		return;
	}
	s_Shape = S;
	s_Meta = M;
	s_strOpenMsg = "前の続きから\n始めました。\n";
	if (!M.strName.empty ()) {
		s_strOpenMsg += "「" + M.strName + "」\n";
	}
	s_strOpenMsg += "編集内容は自動で\n保存されます。";
}

/* ========================================================================= */
/* 関数名：DraftSave														 */
/* 内容：作りかけを残す（盤 JSON を 1 行にして ini へ。1 件だけ。上書き）		 */
/*       打ちかけの物理の欄は範囲に丸めて含める。名前などは MetaFixText で残せる形に	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static BOOL DraftSave(void)
{
	char szIni[MAX_PATH + 1];
	PinballShape S = s_Shape;
	PinballBoardMeta M = s_Meta;
	std::string strJson, strLine, strErr;

	PhysReadSilent (&S);
	S.Clamp ();
	MetaFixText (&M.strName, PBJ_NAME_MAX);
	MetaFixText (&M.strAuthor, PBJ_NAME_MAX);
	MetaFixText (&M.strDesc, PBJ_DESC_MAX);
	if (!PinballBoardToJson (S, M, &strJson, &strErr)) {
		return FALSE;			/* 想定外（名前の見えない文字など）。印は残すので、次の機会にもう一度試す */
	}
	JsonOneLine (strJson, &strLine);
	DraftIniName (szIni);
	if (!WritePrivateProfileString (PBB_INI_SECTION, PBB_INI_KEY, strLine.c_str (), szIni)) {
		return FALSE;
	}
	s_bDirty = FALSE;
	return TRUE;
}

/* ========================================================================= */
/* 関数名：DraftFlush														 */
/* 内容：プレイヤー用で、残していない変更があれば作りかけを残す（タイマー・閉じる時）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void DraftFlush(void)
{
	if (s_bPlayer && s_bDirty && s_hWndDlg) {
		DraftSave ();
	}
}

/* ========================================================================= */
/* 関数名：TrialToggle														 */
/* 内容：試し打ちの ON/OFF													 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialToggle(void)
{
	if (s_bTrial) {
		TrialStop ();
	} else {
		TrialStart ();
	}
}

/* ========================================================================= */
/* 関数名：TrialStart														 */
/* 内容：試し打ちを始める（編集の部品を止め、今のダイアログ上の値でゲームを作る）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialStart(void)
{
	int i;

	if (s_bTrial || s_hWndDlg == NULL) {
		return;
	}
	s_nDrag = PBB_DRAG_NONE;
	s_bTrial = TRUE;
	s_szTrialLast[0] = '\0';			/* 編集の時の文字に戻っているので、必ず書く */
	TrialRestart ();
	for (i = 0; i < (int)(sizeof (s_anTrialLock) / sizeof (s_anTrialLock[0])); i ++) {
		EnableWindow (GetDlgItem (s_hWndDlg, s_anTrialLock[i]), FALSE);
	}
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_TRIRESET), TRUE);
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_TRILAUNCH), TRUE);
	SetDlgItemText (s_hWndDlg, IDC_PBB_TRIAL, "試し打ち終了");
	SetDlgItemText (s_hWndDlg, IDC_PBB_HELP, s_szTrialHelp);
	SetDlgItemText (s_hWndDlg, IDC_PBB_WARN, "");
	SetTimer (s_hWndDlg, PBB_TRIAL_TIMER, PBB_TRIAL_TICK_MS, NULL);
	if (s_hWndBoard) {
		SetFocus (s_hWndBoard);			/* このあとのキーを受ける */
	}
	TrialStatus ();
}

/* ========================================================================= */
/* 関数名：TrialStop														 */
/* 内容：試し打ちを終える（盤は編集中の形のまま。s_Shape は試し打ちで変わらない）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialStop(void)
{
	int i;

	if (!s_bTrial || s_hWndDlg == NULL) {
		return;
	}
	KillTimer (s_hWndDlg, PBB_TRIAL_TIMER);
	s_bTrial = FALSE;
	TrialReleaseKeys ();
	for (i = 0; i < (int)(sizeof (s_anTrialLock) / sizeof (s_anTrialLock[0])); i ++) {
		EnableWindow (GetDlgItem (s_hWndDlg, s_anTrialLock[i]), TRUE);
	}
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_TRIRESET), FALSE);
	EnableWindow (GetDlgItem (s_hWndDlg, IDC_PBB_TRILAUNCH), FALSE);
	SetDlgItemText (s_hWndDlg, IDC_PBB_TRIAL, "試し打ち");
	SetDlgItemText (s_hWndDlg, IDC_PBB_HELP, HelpText ());
	Renew (TRUE);						/* 選択・座標欄・足す／消すボタン・警告を編集の状態に戻して再描画 */
}

/* ========================================================================= */
/* 関数名：TrialRestart														 */
/* 内容：試し打ちのゲームを、今の形・物理・台の設定で作り直す（得点・球数・落ちた回数は 0）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialRestart(void)
{
	PinballConfig Cfg;

	ApplyPhys ();						/* 物理の欄を範囲に丸めて取り込む（警告は欄の横に出る） */
	s_Shape.Clamp ();
	Cfg.SetDefault ();
	if (!s_bPlayer && g_pSubGameInfo && g_pSubGameInfo->pInfo && g_pSubGameInfo->byType == SUBGAMEID_PINBALL) {
		PinballInfoToConfig ((PSUBGAME_PINBALLINFOSAVE)g_pSubGameInfo->pInfo, &Cfg);		/* 得点・ボールセーブは開いているサブゲーム情報のもの（プレイヤー用はサブゲーム情報を見ない＝既定） */
	}
	s_Game.Start (&Cfg, &s_Shape);
	TrialReleaseKeys ();
	ZeroMemory (s_adwFlashEnd, sizeof (s_adwFlashEnd));
	s_nTrialBall = 0;
	s_nTrialDrops = 0;
	s_bTrialRebuild = FALSE;
	s_dwTrialLast = timeGetTime ();
	SetScroll (PB_H - s_nViewH);		/* 打ち出し位置（下）へ */
	TrialStatus ();
	if (s_hWndBoard) {
		InvalidateRect (s_hWndBoard, NULL, FALSE);
	}
}

/* ========================================================================= */
/* 関数名：TrialTick														 */
/* 内容：タイマー：経過した実時間ぶん固定ステップを進める（遅れは PBB_TRIAL_MAX_MS まで）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialTick(void)
{
	DWORD dwNow, dwMs;
	int nEv, i;

	if (!s_bTrial) {
		return;
	}
	dwNow = timeGetTime ();
	dwMs = dwNow - s_dwTrialLast;
	s_dwTrialLast = dwNow;
	if (dwMs > PBB_TRIAL_MAX_MS) {
		dwMs = PBB_TRIAL_MAX_MS;
	}
	nEv = s_Game.Update (dwMs);

	/* 当たった印を、一定時間光らせる印に移す */
	if (s_Game.nFlash) {
		for (i = 0; i < 32; i ++) {
			if (s_Game.nFlash & (1u << i)) {
				s_adwFlashEnd[i] = dwNow + PBB_TRIAL_FLASH_MS;
			}
		}
		s_Game.nFlash = 0;
	}
	if ((nEv & PB_EV_DRAIN) && !(nEv & PB_EV_SAVE)) {
		s_nTrialDrops ++;
	}
	/* 球数の上限は無い：終わりになったら残り球を戻して次の球を出す */
	if (s_Game.nPhase == PB_PHASE_OVER) {
		s_Game.nBallsLeft = s_Game.Cfg.nBalls;
		s_Game.SetReady ();
	}
	/* 物理を変えた：打ち出し位置に戻った（次の球の）時に、新しい形で作り直す。倒れたターゲットも戻る */
	if (s_bTrialRebuild && s_Game.nPhase == PB_PHASE_READY) {
		s_Game.Tbl = PinballTable (&s_Shape);
		s_Game.nTargetMask = 0;
		s_Game.SetReady ();
		s_bTrialRebuild = FALSE;
	}
	/* 窓：飛んでいる間は球を縦の真ん中に、待っている間は下端（打ち出し位置）を映す */
	if (s_Game.nPhase == PB_PHASE_PLAY) {
		SetScroll (s_Game.BallPxY () - s_nViewH / 2);
	} else {
		SetScroll (PB_H - s_nViewH);
	}
	TrialStatus ();
	if (s_hWndBoard) {
		InvalidateRect (s_hWndBoard, NULL, FALSE);
	}
}

/* ========================================================================= */
/* 関数名：TrialLaunch														 */
/* 内容：打ち出す（打ち出せたら球数を数える）								 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialLaunch(int nHoldMs)
{
	if (s_bTrial && s_Game.Launch (nHoldMs)) {
		s_nTrialBall ++;
	}
}

/* ========================================================================= */
/* 関数名：TrialKey															 */
/* 内容：試し打ちのキー（X・←＝左  →＝右  ↓を押して離す＝打ち出し）			 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialKey(UINT msg, WPARAM wParam)
{
	BOOL bDown = (msg == WM_KEYDOWN) ? TRUE : FALSE;

	switch (wParam) {
	case VK_LEFT:	s_bKeyLeft = bDown;		break;
	case 'X':		s_bKeyX = bDown;		break;
	case VK_RIGHT:	s_bKeyRight = bDown;	break;
	case VK_DOWN:
		if (bDown) {
			if (!s_bKeyDown) {			/* 押しっぱなしの繰り返しは無視 */
				s_bKeyDown = TRUE;
				s_bCharge = (s_Game.nPhase == PB_PHASE_READY) ? TRUE : FALSE;
				s_dwCharge = timeGetTime ();
			}
		} else if (s_bKeyDown) {
			s_bKeyDown = FALSE;
			if (s_bCharge) {
				TrialLaunch ((int)(timeGetTime () - s_dwCharge));
			}
			s_bCharge = FALSE;
		}
		break;
	default:
		return;
	}
	s_Game.SetFlipper (0, (s_bKeyLeft || s_bKeyX) ? 1 : 0);
	s_Game.SetFlipper (1, s_bKeyRight ? 1 : 0);
}

/* ========================================================================= */
/* 関数名：TrialReleaseKeys													 */
/* 内容：押しているキーを全部離した扱いにする（窓を出た・リセット・終了）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialReleaseKeys(void)
{
	s_bKeyLeft = s_bKeyX = s_bKeyRight = s_bKeyDown = FALSE;
	s_bCharge = FALSE;
	s_Game.SetFlipper (0, 0);
	s_Game.SetFlipper (1, 0);
}

/* ========================================================================= */
/* 関数名：TrialStatus														 */
/* 内容：得点・何球目・落ちた回数・溜めの強さを表示（変わった時だけ書き換える）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialStatus(void)
{
	char szTmp[160];

	if (s_Game.nPhase == PB_PHASE_READY) {
		int nCharge = (s_bKeyDown && s_bCharge) ? PinballGame::ChargePercent ((int)(timeGetTime () - s_dwCharge)) : 0;

		wsprintf (szTmp, "試し打ち　得点 %d　%d 球目　落ちた %d 回　待機中（溜め %d%%）",
				(int)s_Game.dwScore, s_nTrialBall, s_nTrialDrops, nCharge);
	} else {
		wsprintf (szTmp, "試し打ち　得点 %d　%d 球目　落ちた %d 回　コンボ %d",
				(int)s_Game.dwScore, s_nTrialBall, s_nTrialDrops, s_Game.nCombo);
	}
	if (strcmp (szTmp, s_szTrialLast) != 0) {
		strcpy (s_szTrialLast, szTmp);
		SetDlgItemText (s_hWndDlg, IDC_PBB_STATUS, szTmp);
	}
}

/* ========================================================================= */
/* 関数名：TrialDrawOverlay													 */
/* 内容：動くフリッパーとボールを描く										 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void TrialDrawOverlay(void)
{
	const PinballTable &T = s_Game.Tbl;
	int i, nAng, nPx, tx, ty, ox, oy, r;
	COLORREF cl;

	ox = PBB_MARGIN;
	oy = -s_nScroll;
	for (i = 0; i < 2; i ++) {
		nAng = (i == 0) ? s_Game.nAngL : s_Game.nAngR;
		nPx = (i == 0) ? T.nPivotLx : T.nPivotRx;
		cl = (nAng > 0) ? RGB (255, 240, 140) : RGB (200, 210, 240);
		PinballFlipperTip (T, i, nAng, &tx, &ty);
		/* 太さを出すため 3 本引く */
		DrawLine (ox + nPx / PB_FP, oy + T.nPivotY / PB_FP - 1, ox + tx / PB_FP, oy + ty / PB_FP - 1, cl);
		DrawLine (ox + nPx / PB_FP, oy + T.nPivotY / PB_FP, ox + tx / PB_FP, oy + ty / PB_FP, cl);
		DrawLine (ox + nPx / PB_FP, oy + T.nPivotY / PB_FP + 1, ox + tx / PB_FP, oy + ty / PB_FP + 1, cl);
		FillCircle (ox + nPx / PB_FP, oy + T.nPivotY / PB_FP, 3, cl, 255);
	}
	/* ボール（ランプの中・終わりの間は描かない） */
	if (s_Game.nRamp == 0 && s_Game.nPhase != PB_PHASE_OVER) {
		r = PB_BALL_R / PB_FP;
		FillCircle (ox + s_Game.BallPxX (), oy + s_Game.BallPxY (), r, RGB (235, 240, 255), 255);
		DrawCircle (ox + s_Game.BallPxX (), oy + s_Game.BallPxY (), r, RGB (255, 255, 255), FALSE);
	}
}

/* ========================================================================= */
/* 関数名：PartFlashBit・PartFlashing・PartFallen							 */
/* 内容：部品に対応する当たった印のビット・光っているか・倒れているか（試し打ち）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static int PartFlashBit(int nPart)
{
	int nNo = s_aPart[nPart].nNo, n;

	switch (s_aPart[nPart].nKind) {
	case PBB_KIND_BUMPER:
		n = PbBumperRank (nNo);
		return (n >= 0) ? PbFlashBumper (n) : -1;
	case PBB_KIND_TARGET:
		return PbFlashSlot (PbTargetSlot (nNo));
	case PBB_KIND_AIM:
		return PbFlashSlot (PB_TARGETS + nNo);
	case PBB_KIND_RAMPIN:
		return PB_FLASH_RAMP0 + nNo;
	}
	return -1;
}

static BOOL PartFlashing(int nPart)
{
	int nBit = PartFlashBit (nPart);

	if (nBit < 0 || nBit >= 32 || s_adwFlashEnd[nBit] == 0) {
		return FALSE;
	}
	return ((int)(s_adwFlashEnd[nBit] - s_dwDrawNow) > 0) ? TRUE : FALSE;
}

static BOOL PartFallen(int nPart)
{
	int nSlot;

	switch (s_aPart[nPart].nKind) {
	case PBB_KIND_TARGET:	nSlot = PbTargetSlot (s_aPart[nPart].nNo);	break;
	case PBB_KIND_AIM:		nSlot = PB_TARGETS + s_aPart[nPart].nNo;	break;
	default:				return FALSE;
	}
	return (nSlot >= 0 && nSlot < 32 && ((s_Game.nTargetMask >> nSlot) & 1u)) ? TRUE : FALSE;
}

/* ========================================================================= */
/* 盤 JSON の小窓（書き出し・読み込み）										 */
/* ========================================================================= */

/* ========================================================================= */
/* 関数名：ShowJsonDlg														 */
/* 内容：盤 JSON の小窓を開く（nMode 0=書き出し 1=読み込み）。閉じるまで盤の編集の窓は触れない	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void ShowJsonDlg(int nMode)
{
	if (s_hWndJson || s_hWndDlg == NULL || s_bTrial) {
		return;
	}
	s_nJsonMode = nMode;
	s_hWndJson = CreateDialog (NULL, (LPCTSTR)IDD_ETC_SUBGAME_PINBALL_BOARD_JSON, s_hWndDlg, (DLGPROC)JsonDlgProc);
	if (s_hWndJson == NULL) {
		return;
	}
	{
		RECT rc;

		GetWindowRect (s_hWndDlg, &rc);
		SetWindowPos (s_hWndJson, NULL, rc.left + 40, rc.top + 40, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
	}
	EnableWindow (s_hWndDlg, FALSE);
	ShowWindow (s_hWndJson, SW_SHOW);
}

/* ========================================================================= */
/* 関数名：CloseJsonDlg														 */
/* 内容：盤 JSON の小窓を閉じる												 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void CloseJsonDlg(void)
{
	if (s_hWndJson == NULL) {
		return;
	}
	if (s_hWndDlg) {
		EnableWindow (s_hWndDlg, TRUE);
	}
	DestroyWindow (s_hWndJson);
	s_hWndJson = NULL;
}

/* ========================================================================= */
/* 関数名：JsonDlgProc														 */
/* 内容：盤 JSON の小窓の処理												 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static LRESULT CALLBACK JsonDlgProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	HANDLE_MSG (hWnd, WM_INITDIALOG, OnJsonInitDialog);
	HANDLE_MSG (hWnd, WM_COMMAND, OnJsonCommand);
	default:
		return 0;
	}
	return 1;
}

/* ========================================================================= */
/* 関数名：OnJsonInitDialog													 */
/* 内容：盤 JSON の小窓(WM_INITDIALOG)。書き出しなら編集欄に JSON を出す		 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static BOOL OnJsonInitDialog(HWND hWnd, HWND hWndFocus, LPARAM lParam)
{
	s_hWndJson = hWnd;				/* CreateDialog の戻り値より先にここへ来るので、先に覚える */
	SendDlgItemMessage (hWnd, IDC_PBJ_TEXT, EM_LIMITTEXT, 65536, 0);
	if (s_nJsonMode == 0) {
		std::string strJson, strErr;

		SetWindowText (hWnd, "盤の JSON（書き出し）");
		if (s_bPlayer) {
			SetDlgItemText (hWnd, IDC_PBJ_HELP, "今編集している盤を JSON にしました。枠の中をクリックして Ctrl+A（全選択）→ Ctrl+C でコピーしてください（ブラウザ版にはクリップボードへ直接書く機能が無いため）。名前・作者・ひとことは、盤工房の下の欄の値です。");
		} else {
			SetDlgItemText (hWnd, IDC_PBJ_HELP, "今編集している盤を JSON にしました。枠の中をクリックして Ctrl+A（全選択）→ Ctrl+C でコピーしてください（ブラウザ版にはクリップボードへ直接書く機能が無いため）。名前・作者・説明は読み込んだ値のままです（直す時は JSON の name・author・description を書き換えて、読み込み直してください）。");
		}
		ShowWindow (GetDlgItem (hWnd, IDC_PBJ_LOAD), SW_HIDE);
		if (PinballBoardToJson (s_Shape, s_Meta, &strJson, &strErr)) {
#ifdef _WIN32
			{	/* 実機の Windows の編集欄は改行が \r\n */
				std::string strCr;
				for (size_t i = 0; i < strJson.size (); i ++) {
					if (strJson[i] == '\n') strCr += '\r';
					strCr += strJson[i];
				}
				strJson = strCr;
			}
#endif
			SetDlgItemText (hWnd, IDC_PBJ_TEXT, strJson.c_str ());
			SetDlgItemText (hWnd, IDC_PBJ_MSG, "");
		} else {
			SetDlgItemText (hWnd, IDC_PBJ_MSG, strErr.c_str ());
		}
	} else {
		SetWindowText (hWnd, "盤の JSON（読み込み）");
		if (s_bPlayer) {
			SetDlgItemText (hWnd, IDC_PBJ_HELP, "盤の JSON を枠の中に貼り付けて（Ctrl+V）「読み込む」を押してください。範囲外・個数超過・形式の違いは理由を出して何も変えません。すき間が狭い所は読み込んだあと赤く出ます。読み込むと、今編集している盤は置き換わります（その盤からの続きになります）。");
		} else {
			SetDlgItemText (hWnd, IDC_PBJ_HELP, "盤の JSON を枠の中に貼り付けて（Ctrl+V）「読み込む」を押してください。範囲外・個数超過・形式の違いは理由を出して何も変えません。すき間が狭い所は読み込んだあと赤く出ます。読み込んだ内容は、OK を押すまでサブゲーム情報には書かれません。");
		}
		SetDlgItemText (hWnd, IDC_PBJ_MSG, "");
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：OnJsonCommand													 */
/* 内容：盤 JSON の小窓(WM_COMMAND)											 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void OnJsonCommand(HWND hWnd, int nID, HWND hWndCtl, UINT nCodeNotify)
{
	switch (nID) {
	case IDC_PBJ_LOAD:
		if (nCodeNotify == BN_CLICKED) {
			JsonLoad ();
		}
		break;

	case IDCANCEL:
	case IDOK:
		CloseJsonDlg ();
		break;
	}
}

/* ========================================================================= */
/* 関数名：JsonLoad															 */
/* 内容：小窓の JSON を検査して、編集中の形にする（誤りは理由を出して何も変えない）	 */
/* 日付：2026/12/01															 */
/* ========================================================================= */
static void JsonLoad(void)
{
	int nLen;
	std::vector<char> aText;
	PinballShape S;
	PinballBoardMeta M;
	std::string strErr, strMsg;
	std::vector<std::string> aWarn;

	nLen = GetWindowTextLength (GetDlgItem (s_hWndJson, IDC_PBJ_TEXT));
	if (nLen <= 0) {
		SetDlgItemText (s_hWndJson, IDC_PBJ_MSG, "JSON が空です。盤の JSON を貼り付けてください。");
		return;
	}
	if (nLen > PBJ_MAX_BYTES * 4) {		/* 大きすぎる貼り付けは中身を調べずに断る（全角文字は 1 文字 3 バイトまで。上限は読み手の 16 KiB） */
		SetDlgItemText (s_hWndJson, IDC_PBJ_MSG, "JSON が大きすぎます（16 KiB まで）。");
		return;
	}
	aText.assign (nLen + 1, 0);
	GetWindowText (GetDlgItem (s_hWndJson, IDC_PBJ_TEXT), &aText[0], nLen + 1);
	/* 範囲外・個数・型・形式は断る（厳密）。すき間・重なりは警告にして読む（編集画面の赤い部品で直せる） */
	if (!PinballBoardFromJson (&aText[0], strlen (&aText[0]), PBJ_GAP_WARN, &S, &M, &strErr, &aWarn)) {
		strMsg = "読み込めません（何も変えていません）：" + strErr;
		SetDlgItemText (s_hWndJson, IDC_PBJ_MSG, strMsg.c_str ());
		return;
	}
	/* 編集中の形を置き換える */
	s_Shape = S;
	s_Meta = M;
	s_nSel = -1;
	s_nDrag = PBB_DRAG_NONE;
	BuildParts ();
	LoadPhys ();
	if (s_bPlayer) {
		MetaLoadEdits ();			/* 名前・作者・ひとことの欄も読んだ値に */
	}
	CloseJsonDlg ();
	RefreshList ();
	Renew (TRUE);
	strMsg = s_bPlayer ? "盤の JSON を読み込みました（編集中の盤を置き換えました。この盤からの続きを自動で保存します）" : "盤の JSON を読み込みました（OK を押すまでサブゲーム情報には書かれません）";
	if (!M.strName.empty ()) {
		strMsg += "\n名前：" + M.strName;
	}
	if (!aWarn.empty ()) {
		strMsg += "\nすき間が狭い・重なる部品があります（赤い部品）";
	}
	SetDlgItemText (s_hWndDlg, IDC_PBB_PHWARN, strMsg.c_str ());
}
