/* ========================================================================= */
/* ファイル名：	SboSvrPinball.cpp											 */
/* 概要：		ピンボールの台（台NPC・席・ゲームの進行）の処理(実装ファイル)	 */
/* 作成日：		2026/11/26													 */
/* ========================================================================= */
/*
 * 仕様は docs/pinball.md。物理・進行は common/Pinball.h（サーバーとクライアントで同じコード）。
 * 作りは落ち物パズル（SboSvrPuzzle.cpp）をなぞっている（台NPC・席・コイン・待機中の台・近くの人への送信）。
 * 台は、台詞が "@i<サブゲーム情報の番号>" の NPC。台の設定は、その番号のサブゲーム情報（SUBGAME_PINBALLINFO。管理者ウィンドウ・データ API）にある:
 *   コイン（アイテム番号・枚数。どちらか 0 なら無料）・球数・ボールセーブの秒数・得点（バンパー・ターゲット・全部倒したボーナス）・
 *   コンボの時間・盤の位置（dx, dy）・帯の側・座る場所（sdx, sdy）。範囲外の値は範囲に丸めて使う（PinballInfoClamp）。
 *   番号が無い・情報が無い・種別がピンボールでない時は、台ではない（何もしない）。台NPCは見えない（byGhost を CHARGHOST_NAMEONLY にして送る）。
 * 設定は、ゲームを始める時に取り込む（遊んでいる間に変えても、そのゲームは変わらない。待機中の台は変えたらすぐ盤の位置などに反映）。
 * クライアントの先読み・帯の表示・座る場所の判定に要る設定は、CMDPARA_PINBALLSTATE の末尾で一緒に送る。
 * 盤の形（バンパー・ターゲットの配置と物理）と絵のセット番号は、既定と違う台だけ、状態のパケットの直後に CMDPARA_PINBALLSHAPE を付けて送る（座った時・見ている人にも同じ。docs/pinball.md）。
 * 盤の選択（座った台の選べる盤が 2 件以上の時。docs/pinball.md の「盤の選択」）：
 *   「はい・いいえ」の問いではなく選択モードにする。席に座った状態（bSelect。ゲームは進めない）で、左右キーで盤を切り替えるたびに
 *   台の設定（形・絵）をその盤のものに差し替えて、既存の状態の配信（CMDPARA_PINBALLSTATE＋CMDPARA_PINBALLSHAPE）で見た目に反映する。
 *   本人には byIdle=PINBALLIDLE_SELECT と末尾の CMDPARA_PINBALLSELECT（名前・何番目か）を付け、X（PINBALLKEY_SELECT_START）で
 *   席を空けて PinballSit をやり直す（ここからは今までの座る処理。乱入の問い・コイン・開始）。立つ・ESC・離れる・放置で選択モードを抜ける。
 * ゲームの正はサーバー。周期処理（PinballProc）で g_dwTime の経過時間から固定ステップ（1/120 秒）を回す。
 * キーは押した時と離した時だけ届く（PINBALLKEY_*）。届いた時、まず経過時間ぶんゲームを進めてから反映する（入力の時刻が合う）。
 * 状態は PINBALLSTATE_FULL を、約 PINBALL_SEND_MS ごとと、得点・球・状態が変わった時に、盤を見ている全員
 * （座っている人・台の近くにいる人）へ送る。本人のクライアントは common/Pinball.h で先読みし、
 * 届いた状態（ステップ数 dwStep・ボール・フリッパー）から巻き直して少しずつ寄せる。観戦者は補間して描く。
 * 対戦（ペアの 2 台。落ち物パズルの対戦をなぞる）：
 *   サブゲーム情報のペア番号（byPair）が同じ・同じマップの台 2 台が 1 組。ひとりが遊んでいる所へ、ペアの台に座ろうとすると
 *   「乱入して対戦しますか？」と聞く（CMD_TALKANSWER。答えは PinballAnswer）。ペアの台に座る時（乱入するのでなければ）は
 *   「乱入されてもよいですか？」と聞く（NG なら乱入できず、その人もひとりで遊ぶ）。
 *   乱入が成り立つと両方の盤が最初に戻り、3・2・1 のカウントダウン（操作できない）のあと同時に始まる。同じ乱数の種（dwSeed）で
 *   打ち出しの乱数が両者同じになる。時間制（nVsSec 秒。既定 90）で、球は落ちても次が出る・ボールセーブは最初の球だけ。
 *   時間切れで得点が高い方の勝ち（同点は引き分け＝連勝は続き、両者とも席に残る）。途中で席を立つ・切断・離れたら残った側の勝ち。
 *   勝った側は席に残ってひとり用に戻り（次の乱入を受け付ける）、負けた側は席を立つ。連勝は台（席）ごと。
 *   両方の盤は、対戦相手と近くの人の全員に届く（相手の盤は後追い補間で描く）。
 *   ゲームの結果（得点・勝敗・連勝）は FinishResult の 1 か所に集めてある（記録＝ランキングはそこで足す）。
 * リプレイ（ひとり用のゲームで、リプレイ自身の上位 10 件に入った時だけ。docs/pinball.md の「リプレイ」）：
 *   遊んでいる間、入力（何ステップ目に何のキーか）を台の Rec に記録し、ゲームオーバーでハイスコアに載ったら FinishResult から保存する
 *   （SboSvrPinballReplay.cpp）。席が空いている台（待機中）の近くに人がいる間だけ、見えない仮想のゲーム（PinballReplayPlay）で
 *   記録した盤の入力を流し、遊んでいる台と同じ CMD_PINBALLSTATE で配信する（byIdle に PINBALLIDLE_REPLAY を付け、末尾に CMDPARA_PINBALLREPLAY）。
 *   座ってコインを使うと台の表が作り直されるので再生は止まる。終わったら最後の盤面を残し、次に誰かが座って立つまで始めない。
 * ランキング（落ち物パズルの記録と同じ作り。型は common/FallingPuzzle.h の PuzzleRecordList）：
 *   ハイスコア＝ひとり練習のゲームオーバー時の得点（対戦の得点は含めない）、連勝記録＝対戦の連勝数（2 連勝以上。勝つたびにその連勝数で足す）。
 *   g_PinballScoreRec・g_PinballStreakRec に持つ（上位 10 件・1 キャラ 1 件・同点は先着）。保存は SaveLoad/SboSvrSaveLoadPinballRecord.cpp
 *   （SBODATA/SboDataPinballRecord.dat）。台詞が "@l" のNPC（マップのメッセージなら "@l" だけの文）で見られる（PinballRecordTalk）。
 */
#include "include.h"
#include "Glbldata.h"
#include "SboSvrRecvCmd.h"
#include "SboSvrQuest.h"
#include "SboSvrPinball.h"
#include "../../common/Pinball.h"
#include "../../common/PinballReplay.h"
#include "SboSvrPinballReplay.h"
#include "../../common/PinballInfo.h"
#include "../../common/FallingPuzzle.h"
#include "SboSvrPuzzle.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <vector>
#include <map>

#define PINBALL_NOCHAR			((DWORD)-1)
#define PINBALL_NEAR			(3)			/* 座る場所のマスからこれ以上離れたら席を立たせる（マス） */
#define PINBALL_WATCH_MS		(250)		/* 台の近くにいる人（観戦）を見直す間隔(ms) */
#define PINBALL_SEND_MS			(100)		/* 状態を送る間隔(ms) */
#define PINBALL_SE_GAP_MS		(60)		/* 同じ種類の効果音をこれ以内に重ねて送らない(ms) */
#define PINBALL_KEY_BUCKET		(8)			/* キー入力に伴う即時の送信のバケツ（連打で観戦者へ送りすぎない） */
#define PINBALL_KEY_FILL_MS		(25)
#define PINBALL_OVER_SHOW_MS	(3000)		/* ゲームオーバーの字を出している時間(ms) */
#define PINBALL_ASK_TIMEOUT_MS	(30000)		/* 「乱入しますか？」の問いが有効な時間(ms) */
/* 盤面を送る距離（落ち物パズルと同じ。盤の中心から。盤は 5×7 マス） */
#define PINBALL_VIEW_MARGIN		(12)
#define PINBALL_VIEW_ENTER		(PINBALL_VIEW_MARGIN + 3)
#define PINBALL_VIEW_LEAVE		(PINBALL_VIEW_MARGIN + 6)
#define PINBALL_TILES_W			(PB_W / PBP_TILE_DOT)		/* 盤の横のマス数（切り捨て） */
#define PINBALL_TILES_H			(PB_VIEW_H / PBP_TILE_DOT)

/* 台の設定（台NPCの台詞が指すサブゲーム情報から読む。範囲に丸めた値） */
typedef struct _PINBALLPARAM {
	int		nInfo;							/* サブゲーム情報の番号（台詞の @i の後の数） */
	WORD	wCoinItem;						/* コインのアイテム番号（0=無料） */
	int		nCoinCount;						/* 必要な枚数（0=無料） */
	int		nDx;							/* 盤の左上：台のマスの左上から（マス） */
	int		nDy;
	int		nSide;							/* 帯の側（PUZZLESIDE_*） */
	int		nSdx;							/* 座る場所：台のマスから（マス） */
	int		nSdy;
	PinballConfig	Cfg;					/* ゲームの設定（球数・ボールセーブ・コンボ・得点） */
	PinballShape	Shape;					/* 盤の形（バンパー・ターゲットの配置と物理。範囲に丸めた値。次に始まるゲームから効く） */
	int		nArt;							/* 絵のセット番号（0〜PBI_ART_MAX。クライアントの描画だけが使う） */
	int		nPair;							/* ペア番号（0=ペアなし。同じマップ・同じ番号の台 2 台が対戦できる） */
	int		nVsSec;							/* 対戦の時間（秒） */
	int		nBoard;							/* 今遊んでいる盤のサブゲーム情報の番号（盤を選んだ時。-1=盤を選ばない＝この台自身の設定。待機中の台は常に -1） */
	int		nBoards;						/* 選べる盤の件数（有効な盤だけ詰めた数。0=メニューなし） */
	struct {
		int		nInfo;						/* その盤の設定が入っているサブゲーム情報の番号 */
		char	szName[PINBALLINFO_BOARDNAME];	/* メニューに出す名前（空なら「盤N」） */
	}		aBoard[PINBALLINFO_BOARDS];
} PINBALLPARAM;

/* 盤面を送ってある人 */
typedef struct _PINBALLWATCH {
	DWORD		dwChar;						/* キャラのテーブルID */
	DWORD		dwPID;						/* プレイヤーID */
	BYTE		byFlag;						/* 最後に送った待機中の案内（PINBALLIDLE_SEAT・FREE の bit） */
} PINBALLWATCH;

/* 台（座っている人がいる間と、待機中の台の近くに人がいる間・ゲームオーバーの字を出している間、表に載せる） */
typedef struct _PINBALLTABLE {
	DWORD		dwNpc;						/* 台NPCのテーブルID */
	DWORD		dwMapID;					/* 台NPCのいるマップ */
	PINBALLPARAM Param;
	DWORD		dwChar;						/* 座っているキャラのテーブルID（いなければ PINBALL_NOCHAR） */
	DWORD		dwPID;						/* そのキャラのプレイヤーID */
	DWORD		dwAck;						/* 最後に受けたキーの連番 */
	DWORD		dwLastKey;					/* キー用のバケツを最後に計算した時刻 */
	int			nKeyTokens;
	PinballGame	Game;						/* ゲーム */
	DWORD		dwLastTick;					/* ゲームを最後に進めた時刻 */
	DWORD		dwLastSend;					/* 状態を最後に送った時刻 */
	BOOL		bCharging;					/* ↓を押している（打ち出しを溜めている） */
	DWORD		dwChargeStart;				/* 溜め始めた時刻 */
	DWORD		dwLastWatch;				/* 最後に観戦の人を見直した時刻 */
	BOOL		bIdle;						/* 待機中（席に誰もいない） */
	BOOL		bOverShow;					/* 「GAME OVER」を出している間（待機中の台） */
	DWORD		dwOverTime;					/* ゲームオーバーになった時刻 */
	DWORD		dwOverScore;				/* ゲームオーバーの得点（字と一緒に出す） */
	std::vector<PINBALLWATCH>	aWatch;		/* 盤面を送ってある人 */
	DWORD		adwSeLast[PINBALLSE_MAX] = {};	/* 効果音の種類ごとに最後に送った時刻（PINBALL_SE_GAP_MS 以内には重ねない） */
	/* 対戦 */
	BOOL		bVs;						/* 対戦中（カウントダウン中を含む） */
	BOOL		bAllowVs;					/* 乱入を受け付けるか（座る前に選ぶ。FALSE ならペアの台に座った人は乱入できず、ひとりで遊ぶ） */
	DWORD		dwOppNpc;					/* 対戦相手の台NPCのテーブルID（bVs の時） */
	BOOL		bCount;						/* カウントダウン中（操作できない・ゲームを進めない） */
	DWORD		dwStartTime;				/* 対戦が始まる時刻（カウントダウンの終わり） */
	DWORD		dwEndTime;					/* 対戦が終わる時刻（時間切れ） */
	int			nCountSent;					/* 最後に知らせたカウントダウンの数 */
	int			nWinStreak;					/* この席の連勝数（勝つと +1。席を立つ・切断・負け・ひとり用の結果で 0） */
	/* 盤の選択モード（座って盤を選んでいる間。ゲームは進めない。席に座っている扱い） */
	BOOL		bSelect;					/* 盤の選択モード中 */
	int			nSelIdx;					/* 今選んでいる盤（Param.aBoard の添字） */
	DWORD		dwSelTime;					/* 最後に操作した時刻（放置で席を立たせる） */
	BOOL		bSelCoin;					/* 道具のコインから座ったか（始める時にコインを取り上げる。PinballSit に渡す） */
	/* リプレイ */
	PinballReplayRec	Rec;				/* 遊んでいる間の入力の記録（ゲームを始め直す時に Clear） */
	PinballReplayPlay	Rep;				/* 待機中の台で流している仮想のゲーム（Rep.bOn の間だけ有効。席に座ると台の表ごと作り直されて止まる） */
	BOOL		bRepWant = FALSE;			/* 見ている人がいれば次のリプレイを始めたい（新しく表に載った時・席を立った後） */
} PINBALLTABLE;

/* ゲームの結果（記録を足す時は FinishResult にだけ足せばよい） */
enum {
	PBRESULT_SOLO = 0,						/* ひとり用のゲームオーバー */
	PBRESULT_WIN,							/* 対戦に勝った（時間切れ・相手が席を立った・切断） */
	PBRESULT_LOSE,							/* 対戦に負けた（時間切れ・自分が席を立った・切断） */
	PBRESULT_DRAW,							/* 引き分け（同点の時間切れ） */
};
typedef struct _PINBALLRESULT {
	int			nKind;						/* PBRESULT_* */
	char		szName[32];					/* 席の人の名前 */
	DWORD		dwScore;					/* 得点 */
	DWORD		dwOppScore;					/* 相手の得点（対戦のみ） */
	int			nStreak;					/* 結果が出た後の連勝数（負け・ひとり用は 0） */
	DWORD		dwNpc;						/* 台NPCのテーブルID */
	int			nInfo;						/* 台のサブゲーム情報の番号 */
	const PINBALLTABLE	*pTable;			/* 結果が出た台（リプレイの保存で入力の記録とゲームの設定を読む。FinishResult の間だけ有効） */
} PINBALLRESULT;

/* 「乱入しますか？」などの問い（座ろうとした人ごとに 1 つ。答えは PinballAnswer。時間がたったら捨てる。盤の選択は問いではなく選択モード＝PINBALLTABLE::bSelect。リプレイの流し方の選択も問いではなく選択モード＝s_mapRepSel） */
typedef struct _PINBALLASK {
	DWORD	dwNpc;							/* 座ろうとした台NPCのテーブルID */
	DWORD	dwTime;							/* 問いを出した時刻 */
	BOOL	bCoinUsed;						/* 道具のコインから座ろうとしたか */
	BOOL	bAllowAsk;						/* TRUE=「乱入されてもよいか」の問い、FALSE=「乱入するか」の問い */
	int		nBoard;							/* 乱入・乱入されてもよいかの問いの時：選んだ盤（選べる盤の並びの添字。-1=盤を選んでいない） */
} PINBALLASK;
static std::map<DWORD, PINBALLASK> s_mapAsk;

/* リプレイの流し方の選択モード（台NPCに S キーで話しかけた人ごとに 1 つ。座らない・ゲームもコインも動かさない。盤の選択モードと同じ見た目・操作で、
   左右＝選択肢を回す・X＝決定・ESC・台の近くを離れる・放置（PINBALL_ASK_TIMEOUT_MS）＝何も変えずに抜ける。選択肢の並びは common/PinballInfo.h の PinballRepSel*） */
typedef struct _PINBALLREPSEL {
	DWORD	dwNpc;							/* 台NPCのテーブルID */
	DWORD	dwMapID;						/* 台のマップ */
	DWORD	dwPID;							/* 選んでいる人の接続の印（切断・再接続で別人にならないように） */
	int		nIdx;							/* 今の選択肢（PinballRepSelKind が種類） */
	DWORD	dwTime;							/* 最後に操作した時刻 */
} PINBALLREPSEL;
static std::map<DWORD, PINBALLREPSEL> s_mapRepSel;
static_assert (PBI_REPSEL_ORDER == PBREPLAY_MODE_ORDER && PBI_REPSEL_RANDOM == PBREPLAY_MODE_RANDOM && PBI_REPSEL_RANK == PBREPLAY_MODE_RANK && PBI_REPSEL_STOP == PBREPLAY_MODE_STOP, "PBI_REPSEL_*");

static std::vector<PINBALLTABLE> s_aTable;

/* ========================================================================= */
/* 内部関数																	 */
/* ========================================================================= */

/* 台NPC（台詞 "@i<番号>"）の設定をサブゲーム情報から読む。台でない（番号が無い・情報が無い・種別が違う）なら FALSE */
static BOOL BoardInfoOK(int nNo);
static BOOL LoadParam(PCHARINFO pNpc, PINBALLPARAM *pParam)
{
	SUBGAME_PINBALLINFO Info;
	PSUBGAMEINFO pSub;
	int nNo, i;

	if ((pNpc == NULL) || (pNpc->byNpcType == NPCTYPE_INIT) || (pNpc->pszNpcSpeech == NULL)) {
		return FALSE;
	}
	nNo = PinballSpeechInfoNo (pNpc->pszNpcSpeech);
	if ((nNo < 0) || (nNo >= g_aSubaGameInfo.GetSize ())) {
		return FALSE;
	}
	pSub = g_aSubaGameInfo[nNo];
	if ((pSub == NULL) || (pSub->byType != SUBGAMEID_PINBALL) || (pSub->pInfo == NULL)) {
		return FALSE;
	}
	if (pParam) {
		memcpy (&Info, pSub->pInfo, sizeof (Info));
		PinballInfoClamp (&Info);
		memset (pParam, 0, sizeof (*pParam));
		pParam->nInfo		= nNo;
		pParam->wCoinItem	= Info.wCoinItem;
		pParam->nCoinCount	= Info.byCoinCount;
		pParam->nDx			= Info.cDx;
		pParam->nDy			= Info.cDy;
		pParam->nSide		= (Info.byBandSide == 1) ? PUZZLESIDE_LEFT : PUZZLESIDE_RIGHT;
		pParam->nSdx		= Info.cSeatDx;
		pParam->nSdy		= Info.cSeatDy;
		PinballInfoToConfig (&Info, &pParam->Cfg);
		PinballInfoToShape (&Info, &pParam->Shape);
		pParam->nArt		= Info.byArt;
		pParam->nPair		= Info.byPair;
		pParam->nVsSec		= Info.wVsSec;
		pParam->nBoard		= -1;
		/* 選べる盤：サブゲーム情報が無い・ピンボールでない欄は飛ばして詰める */
		for (i = 0; i < Info.byBoardCount; i ++) {
			if (BoardInfoOK ((int)Info.awBoardInfo[i])) {
				pParam->aBoard[pParam->nBoards].nInfo = (int)Info.awBoardInfo[i];
				strncpy (pParam->aBoard[pParam->nBoards].szName, Info.aszBoardName[i], PINBALLINFO_BOARDNAME - 1);
				pParam->nBoards ++;
			}
		}
	}
	return TRUE;
}

/* 盤の設定のサブゲーム情報（byType 6）として使える番号か */
static BOOL BoardInfoOK(int nNo)
{
	PSUBGAMEINFO pSub;

	if ((nNo < 0) || (nNo >= g_aSubaGameInfo.GetSize ())) {
		return FALSE;
	}
	pSub = g_aSubaGameInfo[nNo];
	return (pSub != NULL) && (pSub->byType == SUBGAMEID_PINBALL) && (pSub->pInfo != NULL);
}

/* 盤 nNo の形・物理と絵のセット番号を読む（範囲に丸めた値）。使えない番号なら FALSE */
static BOOL LoadBoard(int nNo, PinballShape *pShape, int *pnArt)
{
	SUBGAME_PINBALLINFO Info;

	if (!BoardInfoOK (nNo)) {
		return FALSE;
	}
	memcpy (&Info, g_aSubaGameInfo[nNo]->pInfo, sizeof (Info));
	PinballInfoClamp (&Info);
	PinballInfoToShape (&Info, pShape);
	*pnArt = Info.byArt;
	return TRUE;
}

/* 設定が同じか（待機中の台の、設定の変更の検出） */
static BOOL ParamSame(const PINBALLPARAM &a, const PINBALLPARAM &b)
{
	return (a.nInfo == b.nInfo) && (a.wCoinItem == b.wCoinItem) && (a.nCoinCount == b.nCoinCount) &&
		(a.nDx == b.nDx) && (a.nDy == b.nDy) && (a.nSide == b.nSide) && (a.nSdx == b.nSdx) && (a.nSdy == b.nSdy) &&
		(a.Cfg.nBalls == b.Cfg.nBalls) && (a.Cfg.nSaveMs == b.Cfg.nSaveMs) && (a.Cfg.nComboMs == b.Cfg.nComboMs) &&
		(a.Cfg.nScoreBumper == b.Cfg.nScoreBumper) && (a.Cfg.nScoreTarget == b.Cfg.nScoreTarget) && (a.Cfg.nScoreBonus == b.Cfg.nScoreBonus) &&
		(memcmp (&a.Shape, &b.Shape, sizeof (a.Shape)) == 0) && (a.nArt == b.nArt) &&
		(a.nPair == b.nPair) && (a.nVsSec == b.nVsSec);
}

/* 対戦の項目を初期にする（台を作る時） */
static void VsClear(PINBALLTABLE &Table)
{
	Table.bVs = FALSE;
	Table.bAllowVs = TRUE;
	Table.dwOppNpc = PINBALL_NOCHAR;
	Table.bCount = FALSE;
	Table.dwStartTime = 0;
	Table.dwEndTime = 0;
	Table.nCountSent = 0;
	Table.nWinStreak = 0;
	Table.bSelect = FALSE;		/* 盤の選択モードも、台を作る時・席が空く時に初期にする */
	Table.nSelIdx = 0;
	Table.dwSelTime = 0;
	Table.bSelCoin = FALSE;
}

/* ゲームの結果（得点・勝敗・連勝）。ゲームが終わる時に必ずここを通る。記録（ランキング）はここで足す：
   ひとり用のゲームオーバーの得点→ハイスコア、対戦の勝ちの連勝数（2 以上）→連勝記録（同じ名前は良い方だけ残るので、勝つたびに足してよい） */
static void ReplaySave(const PINBALLRESULT &R);

static void FinishResult(const PINBALLRESULT &R)
{
	if (R.nKind == PBRESULT_SOLO) {
		PinballRecordScore (R.szName, R.dwScore);
		ReplaySave (R);			/* リプレイは、ランキングとは別に、リプレイ自身の上位 10 件に入るかで保存する */
	} else if (R.nKind == PBRESULT_WIN) {
		PinballRecordStreak (R.szName, (DWORD)R.nStreak);
	}
}

/* 結果を作って FinishResult へ渡す */
static void ReportResult(const PINBALLTABLE &Table, PCHARINFO pChar, int nKind, DWORD dwOppScore, int nStreak)
{
	PINBALLRESULT R;

	memset (&R, 0, sizeof (R));
	R.nKind = nKind;
	if (pChar) {
		strncpy (R.szName, pChar->szName, sizeof (R.szName) - 1);
	}
	R.dwScore = Table.Game.dwScore;
	R.dwOppScore = dwOppScore;
	R.nStreak = nStreak;
	R.dwNpc = Table.dwNpc;
	R.nInfo = Table.Param.nInfo;
	R.pTable = &Table;
	FinishResult (R);
}

/* ひとり用のゲームのリプレイを保存する（リプレイの上位 10 件に入る時）。盤の種類（盤番号・絵・設定・形）と物理の版も記録する。
   入力が多すぎる・再生して得点が合わない記録は保存しない（PinballReplayAdd が確かめる） */
static void ReplaySave(const PINBALLRESULT &R)
{
	const PINBALLTABLE *pT = R.pTable;
	PinballReplayData D;

	if ((pT == NULL) || pT->Rec.bOverflow || pT->Rec.aKey.empty () || pT->Game.bVs || (pT->Game.nPhase != PB_PHASE_OVER)) {
		return;
	}
	D.nPhysVer = PB_PHYSICS_VER;
	D.nGame = PBR_GAME_PINBALL;
	strncpy (D.szName, R.szName, sizeof (D.szName) - 1);
	D.szName[sizeof (D.szName) - 1] = 0;
	PinballReplayDateString (D.szDate, sizeof (D.szDate));
	D.dwScore = R.dwScore;
	D.dwSeed = pT->Game.nSeed;
	D.nBoard = PinballBoardKey (pT->Param.nBoard, R.nInfo);		/* 選んで確定した盤の番号（盤を選んでいなければ台自身） */
	D.nArt = pT->Param.nArt;
	D.Cfg = pT->Game.Cfg;
	D.Shape = pT->Game.Tbl.Shape;
	D.aKey = pT->Rec.aKey;
	PinballReplayAdd (D);
}

static PCHARINFO SeatChar(const PINBALLTABLE &Table)
{
	PCHARINFO pChar;

	if ((Table.dwChar == PINBALL_NOCHAR) || (Table.dwChar >= (DWORD)g_aCharInfo.GetSize ())) {
		return NULL;
	}
	pChar = g_aCharInfo[Table.dwChar];
	if ((pChar == NULL) || (pChar->pID != Table.dwPID)) {
		return NULL;
	}
	return pChar;
}

static int FindTable(DWORD dwNpc, DWORD dwMapID)
{
	int i;

	for (i = 0; i < (int)s_aTable.size (); i ++) {
		if ((s_aTable[i].dwNpc == dwNpc) && (s_aTable[i].dwMapID == dwMapID)) {
			return i;
		}
	}
	return -1;
}

static BOOL FindSeat(PCHARINFO pChar, int *pnTable)
{
	int i;

	for (i = 0; i < (int)s_aTable.size (); i ++) {
		if ((s_aTable[i].dwChar == pChar->dwTblID) && (s_aTable[i].dwPID == pChar->pID)) {
			*pnTable = i;
			return TRUE;
		}
	}
	return FALSE;
}

static PCHARINFO WatchChar(const PINBALLWATCH &w)
{
	PCHARINFO pChar;

	if (w.dwChar >= (DWORD)g_aCharInfo.GetSize ()) {
		return NULL;
	}
	pChar = g_aCharInfo[w.dwChar];
	if ((pChar == NULL) || (pChar->pID != w.dwPID) || (pChar->byGameState < GAMESTATE_MOVE)) {
		return NULL;
	}
	return pChar;
}

static PCHARINFO NpcOf(const PINBALLTABLE &Table)
{
	return (Table.dwNpc < (DWORD)g_aCharInfo.GetSize ()) ? g_aCharInfo[Table.dwNpc] : NULL;
}

/* カウントダウンの残り（3・2・1。始まる時刻を過ぎたら 0） */
static int CountRemain(const PINBALLTABLE &Table)
{
	int nMs = (int)(Table.dwStartTime - g_dwTime);

	if (nMs <= 0) {
		return 0;
	}
	return (nMs + 999) / 1000;
}

static DWORD FindPartnerNpc(PCHARINFO pNpc, const PINBALLPARAM &Param);
static int PartnerPlayingBoard(PCHARINFO pNpc, const PINBALLPARAM &Param);
static void SelectEnter(PCHARINFO pChar, PCHARINFO pNpc, const PINBALLPARAM &Param, BOOL bCoinUsed);
static void BoardRestoreOwn(PINBALLTABLE &Table);
static BOOL ResolveBoardInfo(PCHARINFO pChar, PCHARINFO pNpc, PINBALLPARAM *pParam, BOOL bCoinUsed, int *pnBoard);

/* 得点の帯を出す側。ペアの台は、隣の台の盤に重ならないよう、左の台は左・右の台は右に出す（台の設定の帯の側より優先）。ペアが無ければ台の設定どおり */
static int BandSide(const PINBALLTABLE &Table, PCHARINFO pNpc)
{
	if (pNpc != NULL && Table.Param.nPair > 0) {
		DWORD dwPartner = FindPartnerNpc (pNpc, Table.Param);
		PCHARINFO pPartner = (dwPartner != PINBALL_NOCHAR) ? g_aCharInfo[dwPartner] : NULL;
		if (pPartner != NULL) {
			if (pPartner->dwX > pNpc->dwX) {
				return PUZZLESIDE_LEFT;
			}
			if (pPartner->dwX < pNpc->dwX) {
				return PUZZLESIDE_RIGHT;
			}
		}
	}
	return Table.Param.nSide;
}

/* 台の状態のパケットを作る。byKind: FULL=状態 OVER=終わり（本人向け） NONE=消す。byMine は送る相手ごとに書き換える */
static void BuildState(PINBALLTABLE &Table, BYTE byKind, std::vector<BYTE> &aBuf, BOOL bFlash)
{
	BOOL bRep = Table.bIdle && Table.Rep.bOn && (byKind == PINBALLSTATE_FULL);		/* リプレイ再生中の台（遊んでいる台と同じに送る） */
	const PinballGame &g = bRep ? Table.Rep.Game : Table.Game;
	const PinballConfig &Cf = bRep ? Table.Rep.Game.Cfg : Table.Param.Cfg;		/* 再生は記録した盤の設定 */
	const PinballShape &Shp = bRep ? Table.Rep.Game.Tbl.Shape : Table.Param.Shape;
	const int nArtNo = bRep ? Table.Rep.nArt : Table.Param.nArt;
	CMDPARA_PINBALLSTATE Head;
	PCHARINFO pNpc = NpcOf (Table);
	BOOL bIdle = Table.bIdle && !bRep && (byKind != PINBALLSTATE_OVER);
	int nX, nY;

	ZeroMemory (&Head, sizeof (Head));
	Head.byCmd		= CMD_PINBALLSTATE;
	Head.byKind		= byKind;
	Head.bySide		= (BYTE)BandSide (Table, pNpc);
	Head.byIdle		= (BYTE)(bIdle ? PINBALLIDLE_ON : bRep ? (PINBALLIDLE_ON | PINBALLIDLE_REPLAY) : 0);
	Head.byIdle		= (BYTE)(Head.byIdle | ((Table.bSelect && (byKind == PINBALLSTATE_FULL)) ? PINBALLIDLE_SELECT : 0));		/* 盤の選択モード（本人以外へは SendStateTo が待機中の台として送り直す） */
	Head.byOver		= (BYTE)(bRep ? (Table.Rep.bDone ? 1 : 0) : (bIdle && Table.bOverShow) ? 1 : 0);
	Head.byPhase	= (BYTE)g.nPhase;
	Head.byBalls	= (BYTE)g.nBallsLeft;
	Head.byTargets	= (BYTE)(g.nTargetMask & 0xFF);		/* 8 ビット目以降（足したターゲット）は盤の形の末尾 dwTargetsEx で送る */
	Head.wFlash	= (WORD)(bFlash ? (g.nFlash & 0xFFFF) : 0);
	Head.byCombo	= (BYTE)((g.nCombo > 255) ? 255 : g.nCombo);
	Head.byAngL		= (BYTE)g.nAngL;
	Head.byAngR		= (BYTE)g.nAngR;
	Head.byHeld		= (BYTE)((g.bHoldL ? 1 : 0) | (g.bHoldR ? 2 : 0) | ((bRep ? Table.Rep.bCharging : Table.bCharging) ? 4 : 0));
	if (bFlash) {
		Head.byHeld |= (BYTE)(((g.nFlash >> 16) & ((1u << (PB_FLASH_BITS - 16)) - 1)) << PB_FLASH_HELD_SHIFT);		/* 当たった印の 17 ビット目以降（wFlash に入りきらない分。狙い的 1 つ目から。ランプの印まで） */
	}
	Head.byCharge	= (BYTE)(bRep ? Table.Rep.ChargePercent () : Table.bCharging ? PinballGame::ChargePercent ((int)(g_dwTime - Table.dwChargeStart)) : 0);
	if (g.bRampOk) {
		Head.byCharge |= PB_CHARGE_RAMPOK;		/* ランプの入口に入れる球（先読みが同じ判定をするため） */
	}
	Head.bySave		= (BYTE)((g.nSaveSteps + PB_STEP_HZ - 1) / PB_STEP_HZ);
	Head.nBallX		= g.nX;
	Head.nBallY		= g.nY;
	Head.sVx		= (short)g.nVx;
	Head.sVy		= (short)g.nVy;
	if (g.nRamp > 0) {
		/* ランプの中：球は止まっているので、残りステップ数を sVx に入れ、byHeld に印を付ける（古いクライアントは読まない） */
		Head.byHeld |= (BYTE)(PB_HELD_RAMP | (g.nRampNo ? PB_HELD_RAMP_R : 0));
		Head.sVx = (short)g.nRamp;
		Head.sVy = 0;
	}
	Head.dwScore	= g.dwScore;
	Head.dwNpc		= Table.dwNpc;
	Head.dwStep		= g.dwStep;
	Head.dwAck		= Table.dwAck;
	/* 台の設定（クライアントの先読み・帯・座る場所の判定用。待機中も同じ） */
	Head.byBallsMax		= (BYTE)Cf.nBalls;
	Head.bySaveSecMax	= (BYTE)(Cf.nSaveMs / 1000);
	Head.cSeatDx		= (signed char)Table.Param.nSdx;
	Head.cSeatDy		= (signed char)Table.Param.nSdy;
	Head.wComboMs		= (WORD)Cf.nComboMs;
	Head.wScoreBumper	= (WORD)Cf.nScoreBumper;
	Head.wScoreTarget	= (WORD)Cf.nScoreTarget;
	Head.wScoreBonus	= (WORD)Cf.nScoreBonus;
	/* 対戦（待機中・終わりの本人向けは対戦なし。連勝は席の人の分） */
	if (!bIdle) {
		Head.byStreak	= (BYTE)((Table.nWinStreak > 255) ? 255 : Table.nWinStreak);
		Head.byBallNo	= (BYTE)((g.nBallNo > 255) ? 255 : g.nBallNo);
		Head.byLaunchNo	= (BYTE)(g.nLaunchNo & 0xFF);
		Head.dwSeed		= g.nSeed;
		if (Table.bVs) {
			int nOpp = FindTable (Table.dwOppNpc, Table.dwMapID);
			int nMs = Table.bCount ? (int)(Table.dwEndTime - Table.dwStartTime) : PinballVsRemainMs (g_dwTime, Table.dwEndTime);

			Head.byVs = (BYTE)(Table.bCount ? 2 : 1);
			Head.byCount = (BYTE)(Table.bCount ? CountRemain (Table) : 0);
			Head.wVsRemain = (WORD)(((nMs + 99) / 100 > 65535) ? 65535 : (nMs + 99) / 100);
			Head.dwOppScore = (nOpp >= 0) ? s_aTable[nOpp].Game.dwScore : 0;
		}
	}
	if (bIdle) {
		/* 待機中は盤の枠だけ（ボール・帯なし）。ゲームオーバーの字の間だけ最後の得点を持つ */
		Head.byPhase = PB_PHASE_OVER;
		Head.byBalls = 0;
		Head.byTargets = 0;
		Head.wFlash = 0;
		Head.byCombo = 0;
		Head.byHeld = 0;
		Head.byCharge = 0;
		Head.bySave = 0;
		Head.dwScore = Table.bOverShow ? Table.dwOverScore : 0;
	}
	if (pNpc) {
		PinballFieldPos ((int)pNpc->dwX, (int)pNpc->dwY, Table.Param.nDx, Table.Param.nDy, &nX, &nY);
		Head.sFieldX = (short)nX;
		Head.sFieldY = (short)nY;
	}
	aBuf.resize (sizeof (Head));
	memcpy (&aBuf[0], &Head, sizeof (Head));
	/* 盤の形（配置・物理）と絵のセット。既定のままで絵が 0 番なら付けない（今までと同じ大きさ。付いていなければ、クライアントは既定の形で先読みする）。
	   消す通知（NONE）には付けない。パケットに付けるのは、台の今の設定（Table.Param。遊んでいる間は変わらない） */
	if ((byKind != PINBALLSTATE_NONE) && (!PinballShapeIsDefault (Shp) || (nArtNo != 0))) {
		CMDPARA_PINBALLSHAPE Sh;
		const PinballShape &S = Shp;

		ZeroMemory (&Sh, sizeof (Sh));
		Sh.byVersion	= PINBALLSHAPE_VERSION;
		Sh.byArt		= (BYTE)nArtNo;
		PinballShapeToWire (S, &Sh);
		/* 足したバンパー・ターゲットの当たった印・倒れた印（wFlash・byHeld・byTargets に入りきらない分。待機中は 0）。足した部品が無ければ 0 のまま */
		if (!bIdle) {
			Sh.dwFlashEx = bFlash ? (g.nFlash >> PB_FLASH_BITS) : 0;
			Sh.dwTargetsEx = g.nTargetMask >> 8;
			/* ロールオーバー・スリングショット・スキルショットの今の状態（物理の版 9。部品が無い盤は 0 のまま） */
			Sh.byFlash2 = (BYTE)(bFlash ? (g.nFlash2 & 0xFF) : 0);
			Sh.byRollMask = (BYTE)(g.nRollMask & 0xFF);
			Sh.byRollLevel = (BYTE)g.nRollLevel;
			Sh.bySkill = (BYTE)((((g.nSkillLane >= 0) ? (g.nSkillLane + 1) : 0) & 7) | (g.bSkillOk ? 8 : 0) | (g.bSkillGot ? 16 : 0));
		}
		aBuf.resize (sizeof (Head) + sizeof (Sh));
		memcpy (&aBuf[sizeof (Head)], &Sh, sizeof (Sh));
	}
	/* 盤の選択モード：一番末尾に選んでいる盤の情報（名前・何番目か・遊んでいる盤の目印）を付ける。本人以外へは SendStateTo が外して送る */
	if (Table.bSelect && (byKind == PINBALLSTATE_FULL) && (Table.nSelIdx >= 0) && (Table.nSelIdx < Table.Param.nBoards)) {
		CMDPARA_PINBALLSELECT Se;
		char szLabel[PINBALLINFO_BOARDNAME + 8];

		ZeroMemory (&Se, sizeof (Se));
		Se.byVersion = PINBALLSELECT_VERSION;
		Se.byIndex = (BYTE)Table.nSelIdx;
		Se.byCount = (BYTE)Table.Param.nBoards;
		Se.byFlag = (BYTE)((pNpc && (PartnerPlayingBoard (pNpc, Table.Param) == Table.Param.aBoard[Table.nSelIdx].nInfo)) ? PINBALLSELECT_MARK : 0);
		PinballBoardLabel (Table.Param.aBoard[Table.nSelIdx].szName, Table.nSelIdx, szLabel, sizeof (szLabel));
		strncpy (Se.szName, szLabel, PINBALLSELECT_NAME - 1);
		PinballBoardNameFix (Se.szName);		/* 長くて切れた時、UTF-8 の文字の途中で切らない */
		aBuf.resize (aBuf.size () + sizeof (Se));
		memcpy (&aBuf[aBuf.size () - sizeof (Se)], &Se, sizeof (Se));
	}
	/* リプレイ再生中：一番末尾に再生の情報（順位・名前・日時）を付ける。古いクライアントは形の位置が変わらないので影響を受けない */
	if (bRep) {
		CMDPARA_PINBALLREPLAY Rp;
		std::string strName = RecordShortName (Table.Rep.szName);
		size_t nLen = strName.size ();

		ZeroMemory (&Rp, sizeof (Rp));
		Rp.byVersion = PINBALLREPLAY_VERSION;
		Rp.byRank = (BYTE)Table.Rep.nRank;
		if (nLen > PINBALLREPLAY_NAME - 1) {
			nLen = PINBALLREPLAY_NAME - 1;
			while ((nLen > 0) && (((BYTE)strName[nLen] & 0xC0) == 0x80)) {
				nLen --;		/* UTF-8 の文字の途中で切らない */
			}
		}
		memcpy (Rp.szName, strName.c_str (), nLen);
		strncpy (Rp.szDate, Table.Rep.szDate, PINBALLREPLAY_DATE - 1);
		aBuf.resize (aBuf.size () + sizeof (Rp));
		memcpy (&aBuf[aBuf.size () - sizeof (Rp)], &Rp, sizeof (Rp));
	}
}

/* リプレイの流し方の選択モードの情報（その台で、その人が選んでいる間だけ TRUE。選択肢の添字が範囲外なら丸める） */
static PINBALLREPSEL *RepSelOf(PCHARINFO pChar)
{
	std::map<DWORD, PINBALLREPSEL>::iterator it = s_mapRepSel.find (pChar->dwTblID);

	return ((it != s_mapRepSel.end ()) && (it->second.dwPID == pChar->pID)) ? &it->second : NULL;
}

static BOOL RepSelFill(const PINBALLTABLE &Table, PCHARINFO pChar, CMDPARA_PINBALLREPSEL *pOut)
{
	PINBALLREPSEL *pSel = RepSelOf (pChar);
	int anIdx[PBR_KEEP_MAX], anRank[PBR_KEEP_MAX];
	int nPlayable, nKind, nPos, nNowRank = 1, nNowKind;

	if ((pSel == NULL) || !Table.bIdle || (pSel->dwNpc != Table.dwNpc) || (pSel->dwMapID != Table.dwMapID)) {
		return FALSE;
	}
	nPlayable = PinballReplayPlaylist (anIdx, anRank, PBR_KEEP_MAX);
	if (!PinballRepSelMode (nPlayable)) {
		return FALSE;
	}
	if ((pSel->nIdx < 0) || (pSel->nIdx >= PinballRepSelCount (nPlayable))) {
		pSel->nIdx = 0;		/* 流せる件数が変わった（一覧が入れ替わった）：順番に戻す */
	}
	nKind = PinballRepSelKind (pSel->nIdx, nPlayable);
	nPos = PinballRepSelPos (pSel->nIdx, nPlayable);
	nNowKind = PinballReplayGetMode (Table.dwNpc, Table.dwMapID, &nNowRank);
	ZeroMemory (pOut, sizeof (*pOut));
	pOut->byVersion = PINBALLREPSEL_VERSION;
	pOut->byIndex = (BYTE)pSel->nIdx;
	pOut->byCount = (BYTE)PinballRepSelCount (nPlayable);
	pOut->byKind = (BYTE)nKind;
	if (nPos >= 0) {
		const PinballReplayData &D = g_aPinballReplay[anIdx[nPos]];
		std::string strName = RecordShortName (D.szName);
		size_t nLen = strName.size ();

		pOut->byRank = (BYTE)anRank[nPos];
		pOut->dwScore = D.dwScore;
		if (nLen > PINBALLREPLAY_NAME - 1) {
			nLen = PINBALLREPLAY_NAME - 1;
			while ((nLen > 0) && (((BYTE)strName[nLen] & 0xC0) == 0x80)) {
				nLen --;		/* UTF-8 の文字の途中で切らない */
			}
		}
		memcpy (pOut->szName, strName.c_str (), nLen);
		strncpy (pOut->szDate, D.szDate, PINBALLREPLAY_DATE - 1);
	}
	pOut->byNow = (BYTE)(((nNowKind == nKind) && ((nKind != PBI_REPSEL_RANK) || (nNowRank == (int)pOut->byRank))) ? 1 : 0);
	return TRUE;
}

/* 待機中の台の、その人だけへの案内（座る場所に立っている→PINBALLIDLE_SEAT。必要な枚数が 0 なら FREE も） */
static BYTE SeatFlag(const PINBALLTABLE &Table, PCHARINFO pChar)
{
	PCHARINFO pNpc = NpcOf (Table);

	if (!Table.bIdle || (pNpc == NULL) || (pChar->byNpcType != NPCTYPE_INIT) || (pChar->byGameState < GAMESTATE_MOVE) ||
		(pChar->byCharState == CHARSTATE_DEAD) || (pChar->wHP == 0) || (pChar->abySubStatus[0] != 0) ||
		PuzzleIsSeated (pChar) || PinballIsSeated (pChar) || MazeIsSeated (pChar) || JanIsSeated (pChar) ||
		(pChar->dwMapID != Table.dwMapID) || !IsSameSpace (pNpc, pChar) ||
		((int)pChar->dwX != (int)pNpc->dwX + Table.Param.nSdx) || ((int)pChar->dwY != (int)pNpc->dwY + Table.Param.nSdy)) {
		return 0;
	}
	return (BYTE)(PINBALLIDLE_SEAT | (((Table.Param.wCoinItem == 0) || (Table.Param.nCoinCount <= 0)) ? PINBALLIDLE_FREE : 0));
}

static BYTE SendStateTo(const PINBALLTABLE &Table, PCHARINFO pChar, std::vector<BYTE> &aBuf)
{
	PCMDPARA_PINBALLSTATE pHead = (PCMDPARA_PINBALLSTATE)&aBuf[0];
	BYTE byFlag = 0;

	pHead->byMine = (SeatChar (Table) == pChar) ? 1 : 0;
	/* リプレイの流し方の選択モード（座らずに選んでいる本人にだけ）：待機中の台のまま、選択の情報（CMDPARA_PINBALLREPSEL）を、リプレイの情報（あれば末尾）の手前に付けて REPSEL の印を立てる */
	if (!pHead->byMine && (pHead->byKind == PINBALLSTATE_FULL) && (pHead->byIdle & PINBALLIDLE_ON)) {
		CMDPARA_PINBALLREPSEL Rs;

		if (RepSelFill (Table, pChar, &Rs)) {
			std::vector<BYTE> aOut = aBuf;
			size_t nPos = aOut.size () - ((pHead->byIdle & PINBALLIDLE_REPLAY) ? sizeof (CMDPARA_PINBALLREPLAY) : 0);
			PCMDPARA_PINBALLSTATE pOut;

			byFlag = SeatFlag (Table, pChar);
			aOut.insert (aOut.begin () + nPos, (const BYTE *)&Rs, (const BYTE *)&Rs + sizeof (Rs));
			pOut = (PCMDPARA_PINBALLSTATE)&aOut[0];
			pOut->byMine = 0;
			pOut->byIdle = (BYTE)((pHead->byIdle & (PINBALLIDLE_ON | PINBALLIDLE_REPLAY)) | byFlag | PINBALLIDLE_REPSEL);
			SendCmdPINBALLSTATE (pChar->pID, &aOut[0], (DWORD)aOut.size ());
			return byFlag;
		}
	}
	/* 盤の選択モード：本人には選択の印と末尾の情報をそのまま、ほかの人には末尾を外した待機中の台（選んでいる盤の形・絵は付いている）として送る */
	if (Table.bSelect && (pHead->byKind == PINBALLSTATE_FULL) && (aBuf.size () >= sizeof (CMDPARA_PINBALLSTATE) + sizeof (CMDPARA_PINBALLSELECT))) {
		if (pHead->byMine) {
			pHead->byIdle = PINBALLIDLE_SELECT;
			SendCmdPINBALLSTATE (pChar->pID, &aBuf[0], (DWORD)aBuf.size ());
		} else {
			pHead->byIdle = PINBALLIDLE_ON;
			SendCmdPINBALLSTATE (pChar->pID, &aBuf[0], (DWORD)(aBuf.size () - sizeof (CMDPARA_PINBALLSELECT)));
		}
		return 0;
	}
	if ((pHead->byKind == PINBALLSTATE_FULL) && (pHead->byIdle & PINBALLIDLE_ON)) {
		byFlag = SeatFlag (Table, pChar);
	}
	pHead->byIdle = (BYTE)((pHead->byIdle & (PINBALLIDLE_ON | PINBALLIDLE_REPLAY)) | byFlag);
	SendCmdPINBALLSTATE (pChar->pID, &aBuf[0], (DWORD)aBuf.size ());
	return byFlag;
}

/* 台の状態を、盤面を送ってある全員に送る。pSkip には送らない。当たった印（nFlash）は送ったら 0 に戻す */
static void SendTable(int nTable, BYTE byKind, PCHARINFO pSkip = NULL)
{
	PINBALLTABLE &Table = s_aTable[nTable];
	std::vector<BYTE> aBuf;
	int i;

	BuildState (Table, byKind, aBuf, TRUE);
	for (i = 0; i < (int)Table.aWatch.size (); i ++) {
		PCHARINFO pChar = WatchChar (Table.aWatch[i]);
		if ((pChar == NULL) || (pChar == pSkip)) {
			continue;
		}
		Table.aWatch[i].byFlag = SendStateTo (Table, pChar, aBuf);
	}
	Table.Game.nFlash = 0;
	Table.Rep.Game.nFlash = 0;
	Table.Game.nFlash2 = 0;
	Table.Rep.Game.nFlash2 = 0;
	Table.dwLastSend = g_dwTime;
}

static BOOL WatchEligible(const PINBALLPARAM &Param, DWORD dwMapID, PCHARINFO pNpc, PCHARINFO pChar, int nMargin)
{
	int nFx, nFy, nCx, nCy;

	if ((pChar->byNpcType != NPCTYPE_INIT) || (pChar->byGameState < GAMESTATE_MOVE) || (pChar->dwMapID != dwMapID) ||
		!IsSameSpace (pNpc, pChar) || !IsCharSeenBy (pNpc, pChar)) {
		return FALSE;
	}
	/* 座る場所のマスに立っている人は、盤から遠くても届ける（案内を出すため） */
	if (((int)pChar->dwX == (int)pNpc->dwX + Param.nSdx) && ((int)pChar->dwY == (int)pNpc->dwY + Param.nSdy)) {
		return TRUE;
	}
	PinballFieldPos ((int)pNpc->dwX, (int)pNpc->dwY, Param.nDx, Param.nDy, &nFx, &nFy);
	nCx = (nFx + PB_W / 2) / PBP_TILE_DOT;
	nCy = (nFy + PB_VIEW_H / 2) / PBP_TILE_DOT;
	return (abs ((int)pChar->dwX - nCx) <= nMargin + PINBALL_TILES_W / 2) &&
		(abs ((int)pChar->dwY - nCy) <= nMargin + PINBALL_TILES_H / 2);
}

static int FindWatch(const std::vector<PINBALLWATCH> &aWatch, const PINBALLWATCH &w)
{
	int i;

	for (i = 0; i < (int)aWatch.size (); i ++) {
		if ((aWatch[i].dwChar == w.dwChar) && (aWatch[i].dwPID == w.dwPID)) {
			return i;
		}
	}
	return -1;
}

/* 盤面が見える人を見直す。新しく見える人には状態を 1 回送り、見えなくなった人には NONE を送って消してもらう */
static void WatchRefresh(int nTable)
{
	PINBALLTABLE &Table = s_aTable[nTable];
	PCHARINFO pNpc = NpcOf (Table);
	std::vector<PINBALLWATCH> aNew;
	std::vector<BYTE> aFull, aNone;
	PCHARINFO pSeat, pOpp = NULL;
	PMAPINFO pMap;
	int i;

	Table.dwLastWatch = g_dwTime;
	if (pNpc == NULL) {
		return;
	}
	/* 座っている人と、対戦相手の席の人は距離に関係なく入れる（相手の盤も見えるように） */
	pSeat = SeatChar (Table);
	if (Table.bVs) {
		int nOpp = FindTable (Table.dwOppNpc, Table.dwMapID);
		if (nOpp >= 0) {
			pOpp = SeatChar (s_aTable[nOpp]);
		}
	}
	if (pSeat) {
		PINBALLWATCH w;
		w.dwChar = pSeat->dwTblID;
		w.dwPID = pSeat->pID;
		w.byFlag = 0;
		aNew.push_back (w);
	}
	if (pOpp && (pOpp != pSeat)) {
		PINBALLWATCH w;
		w.dwChar = pOpp->dwTblID;
		w.dwPID = pOpp->pID;
		w.byFlag = 0;
		aNew.push_back (w);
	}
	pMap = (Table.dwMapID < (DWORD)g_aMapInfo.GetSize ()) ? g_aMapInfo[Table.dwMapID] : NULL;
	if (pMap && pMap->paTblNoPC) {
		for (i = 0; i < (int)pMap->dwCountTblNoPC; i ++) {
			PCHARINFO pChar;
			PINBALLWATCH w;

			if (pMap->paTblNoPC[i] == (DWORD)-1) {
				break;
			}
			pChar = g_aCharInfo[pMap->paTblNoPC[i]];
			if ((pChar == pSeat) || (pChar == pOpp)) {
				continue;
			}
			w.dwChar = pChar->dwTblID;
			w.dwPID = pChar->pID;
			w.byFlag = 0;
			/* すでに送ってある人は遠い距離（LEAVE）まで、新しい人は近い距離（ENTER）から（境目で送る・消すを繰り返さない） */
			if (!WatchEligible (Table.Param, Table.dwMapID, pNpc, pChar, (FindWatch (Table.aWatch, w) >= 0) ? PINBALL_VIEW_LEAVE : PINBALL_VIEW_ENTER)) {
				continue;
			}
			aNew.push_back (w);
		}
	}
	/* 見えなくなった人へ NONE */
	for (i = 0; i < (int)Table.aWatch.size (); i ++) {
		PCHARINFO pChar;
		if (FindWatch (aNew, Table.aWatch[i]) >= 0) {
			continue;
		}
		pChar = WatchChar (Table.aWatch[i]);
		if (pChar) {
			if (aNone.empty ()) {
				BuildState (Table, PINBALLSTATE_NONE, aNone, FALSE);
			}
			SendStateTo (Table, pChar, aNone);
		}
	}
	/* 新しく見える人へ状態。すでに見ている人は、座る場所に立った・離れた（待機中の案内が変わった）時だけ送り直す */
	for (i = 0; i < (int)aNew.size (); i ++) {
		PCHARINFO pChar;
		int nOld = FindWatch (Table.aWatch, aNew[i]);

		pChar = WatchChar (aNew[i]);
		if (nOld >= 0) {
			aNew[i].byFlag = Table.aWatch[nOld].byFlag;
		}
		if (pChar == NULL) {
			continue;
		}
		if ((nOld >= 0) && (!Table.bIdle || (SeatFlag (Table, pChar) == aNew[i].byFlag))) {
			continue;
		}
		if (aFull.empty ()) {
			BuildState (Table, PINBALLSTATE_FULL, aFull, FALSE);
		}
		aNew[i].byFlag = SendStateTo (Table, pChar, aFull);
	}
	Table.aWatch = aNew;
}

/* 席が空になった台を待機中にする（表からは消さない。近くの人への盤は待機状態で送り続ける）。bOver なら「GAME OVER」の字を出す */
static void ToIdle(int nTable, BOOL bOver)
{
	PINBALLTABLE &Table = s_aTable[nTable];

	Table.dwOverScore = Table.Game.dwScore;
	Table.dwChar = PINBALL_NOCHAR;
	Table.dwPID = 0;
	Table.bIdle = TRUE;
	Table.bOverShow = bOver;
	Table.dwOverTime = g_dwTime;
	Table.bCharging = FALSE;
	VsClear (Table);		/* 席を立つ・負け・ひとり用の結果で連勝は 0 に戻る */
	Table.Rec.Clear ();
	Table.Rep.Stop ();
	Table.bRepWant = TRUE;		/* 席を立った後は、見ている人がいればリプレイを始める（字を出している間は待つ） */
	BoardRestoreOwn (Table);		/* 待機中の台は、選んだ盤ではなく台自身の形・絵に戻す */
	Table.Game.Start (&Table.Param.Cfg, &Table.Param.Shape);
}

/* 対戦を終える（席に残る側。ひとり用に戻って続ける。次の乱入を受け付ける）。ゲームは最初からやり直す */
static void EndVs(int nTable, PCHARINFO pSkip)
{
	PINBALLTABLE &Table = s_aTable[nTable];

	Table.bVs = FALSE;
	Table.bAllowVs = TRUE;
	Table.dwOppNpc = PINBALL_NOCHAR;
	Table.bCount = FALSE;
	Table.nCountSent = 0;
	Table.bCharging = FALSE;
	Table.Rec.Clear ();		/* 対戦の入力はリプレイにしない（ここから先のひとり用の記録だけ） */
	Table.Game.Start (&Table.Param.Cfg, &Table.Param.Shape);
	Table.dwLastTick = g_dwTime;
	SendTable (nTable, PINBALLSTATE_FULL, pSkip);
}

/* 対戦の勝ち・引き分けの知らせ（連勝は 2 以上で付く）。席の人（取れる人）だけに送る */
static void TellVsResult(PCHARINFO pWin, int nStreak, DWORD dwScoreHi, DWORD dwScoreLo, PCHARINFO pTell1, PCHARINFO pTell2)
{
	char szMsg[160];

	if (pWin == NULL) {
		sprintf (szMsg, "%u点対%u点で引き分け！", (unsigned)dwScoreHi, (unsigned)dwScoreLo);
	} else if (nStreak >= PB_STREAK_MIN) {
		sprintf (szMsg, "%u点対%u点で%sの勝ち！ %sの%d連勝！", (unsigned)dwScoreHi, (unsigned)dwScoreLo, pWin->szName, pWin->szName, nStreak);
	} else {
		sprintf (szMsg, "%u点対%u点で%sの勝ち！", (unsigned)dwScoreHi, (unsigned)dwScoreLo, pWin->szName);
	}
	if (pTell1) {
		SendCmdSYSMSG (pTell1->pID, szMsg);
	}
	if (pTell2 && (pTell2 != pTell1)) {
		SendCmdSYSMSG (pTell2->pID, szMsg);
	}
}

/* 対戦の決着（nA・nB は対戦中の 2 台の表の添字。nJudge は A から見た PB_VS_*）。勝った側（と引き分けの両者）は席に残って
   ひとり用に戻る。負けた側の席は、呼んだ側が立たせる（時間切れ→Leave。席を立つ・切断→その人の Leave の続き）。
   bNotifyA・bNotifyB: その席の人へ知らせを送るか（切断した人へは送らない） */
static void VsResolve(int nA, int nB, int nJudge, BOOL bNotifyA, BOOL bNotifyB)
{
	PINBALLTABLE &A = s_aTable[nA];
	PINBALLTABLE &B = s_aTable[nB];
	PCHARINFO pA = SeatChar (A), pB = SeatChar (B);
	DWORD dwSa = A.Game.dwScore, dwSb = B.Game.dwScore;

	A.bVs = B.bVs = FALSE;		/* 離席の処理で、もう一度「残った側の勝ち」にならないように */
	if (nJudge == PB_VS_DRAW) {
		/* 引き分け：連勝は途切れない。両者とも席に残る */
		ReportResult (A, pA, PBRESULT_DRAW, dwSb, A.nWinStreak);
		ReportResult (B, pB, PBRESULT_DRAW, dwSa, B.nWinStreak);
		TellVsResult (NULL, 0, dwSa, dwSb, bNotifyA ? pA : NULL, bNotifyB ? pB : NULL);
		EndVs (nA, bNotifyA ? NULL : pA);
		EndVs (nB, bNotifyB ? NULL : pB);
	} else {
		BOOL bAWin = (nJudge == PB_VS_WIN_A);
		PINBALLTABLE &W = bAWin ? A : B;
		PINBALLTABLE &L = bAWin ? B : A;
		PCHARINFO pW = bAWin ? pA : pB, pL = bAWin ? pB : pA;
		BOOL bNotifyW = bAWin ? bNotifyA : bNotifyB, bNotifyL = bAWin ? bNotifyB : bNotifyA;

		W.nWinStreak = PinballStreakNext (W.nWinStreak, 1);
		ReportResult (W, pW, PBRESULT_WIN, bAWin ? dwSb : dwSa, W.nWinStreak);
		ReportResult (L, pL, PBRESULT_LOSE, bAWin ? dwSa : dwSb, 0);
		TellVsResult (pW, W.nWinStreak, bAWin ? dwSa : dwSb, bAWin ? dwSb : dwSa, bNotifyW ? pW : NULL, bNotifyL ? pL : NULL);
		EndVs (bAWin ? nA : nB, bNotifyW ? NULL : pW);
		/* 負けた側は、対戦ではなくなったので連勝を 0 にする（席を立つのは呼んだ側） */
		L.nWinStreak = 0;
	}
}

/* 席を立たせる。bOver=ゲームオーバー（得点を知らせ、本人に OVER を送る）。bNotifySelf でなければ本人へは何も送らない（切断）。
   対戦中に席を立つ・切断・離れた時は、残った側の勝ち（連勝 +1。残った側は席に残る）。
   bSolo=FALSE は、対戦の負け（時間切れ）で立たせる時（ひとり用のゲームオーバーの知らせ・結果を出さない。結果は VsResolve が済ませてある）。
   結果（得点・勝敗・連勝）は FinishResult（ReportResult）へ集まる */
static void Leave(int nTable, BOOL bOver, BOOL bNotifySelf, BOOL bSolo = TRUE)
{
	PINBALLTABLE &Table = s_aTable[nTable];
	PCHARINFO pSelf = SeatChar (Table);
	char szMsg[128];

	if (Table.bVs) {
		int nOpp = FindTable (Table.dwOppNpc, Table.dwMapID);

		if ((nOpp >= 0) && (SeatChar (s_aTable[nOpp]) != NULL)) {
			VsResolve (nOpp, nTable, PB_VS_WIN_A, TRUE, bNotifySelf);
		} else {
			Table.bVs = FALSE;
		}
		bSolo = FALSE;
	}
	if (bOver && pSelf && bSolo) {
		sprintf (szMsg, "ゲームオーバー！ 得点 %u", Table.Game.dwScore);
		SendCmdSYSMSG (pSelf->pID, szMsg);
	}
	if (bOver && bSolo) {
		ReportResult (Table, pSelf, PBRESULT_SOLO, 0, 0);
	}
	/* 本人へ：ゲームオーバーは OVER（字を 3 秒ほど見せる）。ほかの人（と、席を立っただけの本人）へは待機中の台の状態 */
	if (bOver && pSelf && bNotifySelf) {
		std::vector<BYTE> aOver;
		BuildState (Table, PINBALLSTATE_OVER, aOver, FALSE);
		SendStateTo (Table, pSelf, aOver);
	}
	ToIdle (nTable, bOver);
	SendTable (nTable, PINBALLSTATE_FULL, (bOver || !bNotifySelf) ? pSelf : NULL);
	/* 本人へ待機中の盤を送らなかった時は、送ってある案内の値を今の値にそろえておく（見直しで OVER の表示を消さない） */
	if (pSelf && (bOver || !bNotifySelf)) {
		PINBALLWATCH w;
		int nW;

		w.dwChar = pSelf->dwTblID;
		w.dwPID = pSelf->pID;
		w.byFlag = 0;
		nW = FindWatch (Table.aWatch, w);
		if (nW >= 0) {
			Table.aWatch[nW].byFlag = SeatFlag (Table, pSelf);
		}
	}
}

/* 台の盤を見ている人（座っている人・対戦相手・近くの人）に効果音を知らせる。pSkip には送らない。
   同じ種類の音は PINBALL_SE_GAP_MS 以内に重ねない（連打でうるさくならないように）。
   リプレイ再生の仮想の台と盤工房は、この関数を通らないので無音のまま。
   球の動きに伴う音（バンパー・ターゲット・ランプ・落ちた・打ち出し）は本人にも送る（本人の絵は先読みだが、音の元になる出来事はサーバーの結果だけ）。
   フリッパーを上げた音だけ、本人には送らない（本人のクライアントは押した時にすぐ鳴らす） */
static void SendSe(int nTable, BYTE bySe, PCHARINFO pSkip, WORD wValue = 0)
{
	PINBALLTABLE &Table = s_aTable[nTable];
	int i;

	if ((bySe == 0) || (bySe >= PINBALLSE_MAX)) {
		return;
	}
	if ((Table.adwSeLast[bySe] != 0) && ((DWORD)(g_dwTime - Table.adwSeLast[bySe]) < PINBALL_SE_GAP_MS)) {
		return;
	}
	Table.adwSeLast[bySe] = g_dwTime ? g_dwTime : 1;
	for (i = 0; i < (int)Table.aWatch.size (); i ++) {
		PCHARINFO pChar = WatchChar (Table.aWatch[i]);
		if ((pChar == NULL) || (pChar == pSkip)) {
			continue;
		}
		SendCmdPINBALLSE (pChar->pID, bySe, Table.dwNpc, wValue);
	}
}

/* ゲームを進めた結果の出来事から効果音を送る（HandleEvents の先頭。台が片付く前に送る）。
   当たった印（nFlash）は、出来事が起きたら HandleEvents がすぐ SendTable で送って 0 に戻すので、狙い的かどうかは印で見分けられる */
static void SendEventSe(int nTable, int nEv)
{
	const PinballGame &g = s_aTable[nTable].Game;
	unsigned int nAimBits = 0;
	int a;

	if (nEv & PB_EV_BUMPER) {
		SendSe (nTable, PINBALLSE_BUMPER, NULL);
	}
	if (nEv & PB_EV_TARGET) {
		for (a = 0; a < PB_AIMS; a ++) {
			nAimBits |= 1u << PbFlashSlot (PB_TARGETS + a);
		}
		SendSe (nTable, (g.nFlash & nAimBits) ? PINBALLSE_AIM : PINBALLSE_TARGET, NULL);
	}
	if (nEv & PB_EV_RAMP) {
		SendSe (nTable, PINBALLSE_RAMP_IN, NULL);
	}
	if (nEv & PB_EV_DRAIN) {
		SendSe (nTable, PINBALLSE_DRAIN, NULL);
	}
	if (nEv & PB_EV_LAUNCH) {
		SendSe (nTable, PINBALLSE_LAUNCH, NULL);
	}
	if (nEv & PB_EV_SLING) {
		SendSe (nTable, PINBALLSE_SLING, NULL);		/* スリングショットに当たった（版 9。音はクライアントが既存の SE を使い回す） */
	}
	if (nEv & PB_EV_SKILL) {
		/* スキルショット（版 9）：画面の「SKILL SHOT +n」の合図（BALL BONUS と同じ流儀。観戦者・対戦相手にも送る） */
		SendSe (nTable, PINBALLSE_SKILL, NULL, (WORD)PB_SKILL_BONUS);
	}
	if (nEv & PB_EV_BALLBONUS) {
		/* 球ごとのボーナス（版 8）：画面の「BALL BONUS n」の合図。観戦者・対戦相手にも送る（クライアントが絵の遅れ PINBALL_INTERP_MS に合わせて出す）。ボーナスの点は最大 PB_BALL_BONUS_MAX で WORD に収まる */
		SendSe (nTable, PINBALLSE_BALLBONUS, NULL, (WORD)g.nLastBonus);
	}
}

/* ゲームを進めた結果の出来事を処理する。台が片付いたら（ゲームオーバー）FALSE */
static BOOL HandleEvents(int nTable, int nEv)
{
	PINBALLTABLE &Table = s_aTable[nTable];
	PCHARINFO pChar = SeatChar (Table);
	char szMsg[96];

	if (pChar == NULL) {
		return TRUE;
	}
	SendEventSe (nTable, nEv);
	if (nEv & PB_EV_SAVE) {
		SendCmdSYSMSG (pChar->pID, "ボールセーブ！ もう一度打ち出せます。");
	} else if ((nEv & PB_EV_DRAIN) && !(nEv & PB_EV_OVER) && !Table.bVs) {
		sprintf (szMsg, "球が落ちました。残り%d球", Table.Game.nBallsLeft);
		SendCmdSYSMSG (pChar->pID, szMsg);
	}
	if (nEv & PB_EV_BONUS) {
		sprintf (szMsg, "ターゲットを全部倒した！ ボーナス %d", Table.Game.Cfg.nScoreBonus);
		SendCmdSYSMSG (pChar->pID, szMsg);
	}
	if (nEv & PB_EV_OVER) {
		Leave (nTable, TRUE, TRUE);
		return FALSE;
	}
	/* 得点・球・状態が変わった時はすぐ送る */
	if (nEv & (PB_EV_BUMPER | PB_EV_TARGET | PB_EV_RAMP | PB_EV_BONUS | PB_EV_DRAIN | PB_EV_LAUNCH | PB_EV_NEXT | PB_EV_SAVE | PB_EV_STALL | PB_EV_ROLL | PB_EV_SKILL | PB_EV_SLING)) {
		SendTable (nTable, PINBALLSTATE_FULL);
	}
	return TRUE;
}

/* ゲームを今の時刻まで進める。台が片付いたら FALSE */
static BOOL Advance(int nTable)
{
	PINBALLTABLE &Table = s_aTable[nTable];
	DWORD dwDt = (DWORD)(g_dwTime - Table.dwLastTick);
	int nEv;
	int nRampBefore = Table.Game.nRamp;

	Table.dwLastTick = g_dwTime;
	if (dwDt == 0) {
		return TRUE;
	}
	nEv = Table.Game.Update (dwDt);
	if ((nRampBefore > 0) && (Table.Game.nRamp == 0) && (Table.Game.nPhase == PB_PHASE_PLAY) && (SeatChar (Table) != NULL)) {
		SendSe (nTable, PINBALLSE_RAMP_OUT, NULL);		/* ランプから出た（出口から出る時は Update が出来事を返さないので、残りが 0 になったことで見る） */
	}
	return nEv ? HandleEvents (nTable, nEv) : TRUE;
}

static int CountCoin(PCHARINFO pChar, WORD wItem)
{
	int i, nRet = 0;

	for (i = 0; i < MAX_MYITEM; i ++) {
		if (pChar->waItem[i] == wItem) {
			nRet ++;
		}
	}
	return nRet;
}

/* ========================================================================= */
/* 外から呼ぶ関数															 */
/* ========================================================================= */

BOOL PinballIsTableNpc(PCHARINFO pNpc)
{
	return LoadParam (pNpc, NULL);
}

BOOL PinballIsMarkedNpc(PCHARINFO pNpc)
{
	return pNpc && (pNpc->byNpcType != NPCTYPE_INIT) && pNpc->pszNpcSpeech &&
		(pNpc->pszNpcSpeech[0] == '@') && (pNpc->pszNpcSpeech[1] == 'i');
}

static BOOL OnSeatCell(PCHARINFO pChar, PCHARINFO pNpc)
{
	PINBALLPARAM Param;

	if (!LoadParam (pNpc, &Param) || (pChar->dwMapID != pNpc->dwMapID) || !IsSameSpace (pNpc, pChar)) {
		return FALSE;
	}
	return ((int)pChar->dwX == (int)pNpc->dwX + Param.nSdx) && ((int)pChar->dwY == (int)pNpc->dwY + Param.nSdy);
}

BOOL PinballIsSeated(PCHARINFO pChar)
{
	int nTable;

	return FindSeat (pChar, &nTable);
}

PinballGame *PinballGetGame(PCHARINFO pChar)
{
	int nTable;

	return FindSeat (pChar, &nTable) ? &s_aTable[nTable].Game : NULL;
}

int PinballSeatCount(void)
{
	int i, nRet = 0;

	for (i = 0; i < (int)s_aTable.size (); i ++) {
		if (!s_aTable[i].bIdle) {
			nRet ++;
		}
	}
	return nRet;
}

int PinballIdleCount(void)
{
	return (int)s_aTable.size () - PinballSeatCount ();
}

/* ペアの台（先に遊んでいる人がいて、乱入を受けられる状態）が遊んでいる盤の見分け（PinballBoardKey）。いなければ -1 */
static int PartnerPlayingBoard(PCHARINFO pNpc, const PINBALLPARAM &Param)
{
	DWORD dwPartnerNpc = FindPartnerNpc (pNpc, Param);
	int nPartner;

	if (dwPartnerNpc == PINBALL_NOCHAR) {
		return -1;
	}
	nPartner = FindTable (dwPartnerNpc, pNpc->dwMapID);
	if ((nPartner < 0) || s_aTable[nPartner].bVs || s_aTable[nPartner].bIdle || s_aTable[nPartner].bSelect || (SeatChar (s_aTable[nPartner]) == NULL)) {
		return -1;		/* 盤を選んでいる最中の人は、まだ遊んでいない（乱入できない・「遊んでいる盤」にもならない） */
	}
	return PinballBoardKey (s_aTable[nPartner].Param.nBoard, s_aTable[nPartner].Param.nInfo);
}

/* 選択モード中の台に、今選んでいる盤（nSelIdx）の形・絵を当てる。ゲームは最初からにして（盤の形が変わるので）、見た目に反映できるようにする */
static void SelectApply(PINBALLTABLE &Table)
{
	PinballShape BoardShape;
	int nBoardArt;
	PINBALLPARAM &P = Table.Param;

	if ((Table.nSelIdx >= 0) && (Table.nSelIdx < P.nBoards) && LoadBoard (P.aBoard[Table.nSelIdx].nInfo, &BoardShape, &nBoardArt)) {
		P.nBoard = P.aBoard[Table.nSelIdx].nInfo;
		P.Shape = BoardShape;
		P.nArt = nBoardArt;
	}
	Table.Game.Start (&P.Cfg, &P.Shape);
	Table.dwLastTick = g_dwTime;
}

/* 盤の選択モードにする（選べる盤が 2 件以上で未選択の時。ResolveBoardInfo から）。席に座った状態で、まだゲームもコインも始まらない。
   最初は 1 番目の盤。見ている人へは盤の形・絵を既存の状態の配信で送る（本人には選択の情報も付く） */
static void SelectEnter(PCHARINFO pChar, PCHARINFO pNpc, const PINBALLPARAM &Param, BOOL bCoinUsed)
{
	PINBALLTABLE Table;
	int nTable = FindTable (pNpc->dwTblID, pNpc->dwMapID);

	Table.dwNpc = pNpc->dwTblID;
	Table.dwMapID = pNpc->dwMapID;
	Table.Param = Param;
	Table.dwChar = pChar->dwTblID;
	Table.dwPID = pChar->pID;
	Table.dwAck = 0;
	Table.dwLastKey = 0;
	Table.nKeyTokens = 0;
	Table.Game.Start (&Param.Cfg, &Param.Shape);
	Table.dwLastTick = g_dwTime;
	Table.dwLastSend = g_dwTime;
	Table.bCharging = FALSE;
	Table.dwChargeStart = 0;
	Table.dwLastWatch = 0;
	Table.bIdle = FALSE;
	Table.bOverShow = FALSE;
	Table.dwOverTime = 0;
	Table.dwOverScore = 0;
	VsClear (Table);
	Table.bSelect = TRUE;
	Table.nSelIdx = 0;
	Table.dwSelTime = g_dwTime;
	Table.bSelCoin = bCoinUsed;
	SelectApply (Table);
	if (nTable >= 0) {
		Table.aWatch = s_aTable[nTable].aWatch;		/* 待機中の台に座る：今見ている人の表を引き継ぐ */
		s_aTable[nTable] = Table;
	} else {
		s_aTable.push_back (Table);
		nTable = (int)s_aTable.size () - 1;
	}
	SendTable (nTable, PINBALLSTATE_FULL);
	WatchRefresh (nTable);
}

/* 選べる盤の確定（座る時に PinballSit が 1 か所だけ呼ぶ。盤の選択はここに集めてある）。
   *pnBoard は選んだ盤（選べる盤の並びの添字。-1=まだ選んでいない）。
   ・選べる盤が 2 件以上で未選択：盤の選択モードにして FALSE（呼んだ側は座る処理をやめる。左右で盤を切り替え、X で SelectStart が PinballSit をやり直す）
   ・1 件なら自動でその盤。0 件なら何もしない（今まで通り、台自身の設定）
   ・選んだ盤が決まったら、台の設定 *pParam の盤の見分け（nBoard＝盤のサブゲーム情報の番号）・形（Shape）・絵（nArt）をその盤のものにして TRUE。
     この 1 ゲームがどの盤の設定で始まったかは、始まった台の Table.Param（nBoard・Shape・nArt）を見ればよい */
static BOOL ResolveBoardInfo(PCHARINFO pChar, PCHARINFO pNpc, PINBALLPARAM *pParam, BOOL bCoinUsed, int *pnBoard)
{
	PinballShape BoardShape;
	int nBoardArt;

	if ((*pnBoard < 0) || (*pnBoard >= pParam->nBoards)) {
		*pnBoard = -1;
		if (PinballSelectMode (pParam->nBoards)) {
			SelectEnter (pChar, pNpc, *pParam, bCoinUsed);
			return FALSE;
		}
		if (pParam->nBoards == 1) {
			*pnBoard = 0;
		}
	}
	if (*pnBoard >= 0) {
		if (LoadBoard (pParam->aBoard[*pnBoard].nInfo, &BoardShape, &nBoardArt)) {
			pParam->nBoard = pParam->aBoard[*pnBoard].nInfo;
			pParam->Shape = BoardShape;
			pParam->nArt = nBoardArt;
		} else {
			*pnBoard = -1;		/* 盤の情報が消えていた：この台自身の設定で始める */
		}
	}
	return TRUE;
}

/* 席が空いた台を、台自身の設定（形・絵）に戻す（遊んでいる間だけ選んだ盤の設定が入っている） */
static void BoardRestoreOwn(PINBALLTABLE &Table)
{
	PINBALLPARAM Np;

	if (LoadParam (NpcOf (Table), &Np)) {
		Table.Param = Np;
	} else {
		Table.Param.nBoard = -1;
	}
}

static void IdleScan(void);

/* ---- リプレイの流し方の選択モード（台ごと。座る場所以外で台NPCに話しかけると入る。座る・コインの処理とは無関係） ----
   盤の選択モードと同じ操作（←→で回す・X で決める・ESC でやめる）。選択肢は「順番／ランダム／流せるリプレイ 1 件ずつ（1位・2位…）／停止」。
   切り替えるたびに、その人だけへ状態を送り直す（画面の下に今の選択を出す）。台の盤面は決定するまで変えない（プレビュー再生はしない） */
static void RepSelSend(PCHARINFO pChar, int nTable)
{
	std::vector<BYTE> aBuf;

	BuildState (s_aTable[nTable], PINBALLSTATE_FULL, aBuf, FALSE);
	SendStateTo (s_aTable[nTable], pChar, aBuf);
}

/* 選択モードを抜ける（何も変えない）。本人へ、選択の情報の無い状態を送り直して表示を消す */
static void RepSelEnd(PCHARINFO pChar)
{
	PINBALLREPSEL *pSel = RepSelOf (pChar);
	int nTable = -1;

	if (pSel != NULL) {
		nTable = FindTable (pSel->dwNpc, pSel->dwMapID);
	}
	s_mapRepSel.erase (pChar->dwTblID);
	if (nTable >= 0) {
		RepSelSend (pChar, nTable);
	}
}

/* 決定：選んでいる流し方にして（待機中の台ならすぐ流し始めて）選択モードを抜ける */
static void RepSelDecide(PCHARINFO pChar, PINBALLREPSEL Sel)
{
	int anIdx[PBR_KEEP_MAX], anRank[PBR_KEEP_MAX];
	int nPlayable = PinballReplayPlaylist (anIdx, anRank, PBR_KEEP_MAX), nKind, nPos, nRank = 0, nTable;
	char szMsg[96];

	s_mapRepSel.erase (pChar->dwTblID);
	if (!PinballRepSelMode (nPlayable) || (Sel.nIdx < 0) || (Sel.nIdx >= PinballRepSelCount (nPlayable))) {
		SendCmdSYSMSG (pChar->pID, "リプレイの流し方は変えませんでした。");
		return;
	}
	nKind = PinballRepSelKind (Sel.nIdx, nPlayable);
	nPos = PinballRepSelPos (Sel.nIdx, nPlayable);
	if (nKind == PBI_REPSEL_RANK) {
		nRank = anRank[nPos];
		sprintf (szMsg, "リプレイを%d位の繰り返しにしました。", nRank);
	} else if (nKind == PBI_REPSEL_RANDOM) {
		strcpy (szMsg, "リプレイをランダムにしました。");
	} else if (nKind == PBI_REPSEL_STOP) {
		strcpy (szMsg, "リプレイを止めました。");
	} else {
		strcpy (szMsg, "リプレイを上位から順番にしました。");
	}
	PinballReplayStartAt (Sel.dwNpc, Sel.dwMapID, nKind, nRank);		/* 台ごとに覚え、待機中ならすぐ流し始める */
	SendCmdSYSMSG (pChar->pID, szMsg);
	nTable = FindTable (Sel.dwNpc, Sel.dwMapID);
	if (nTable >= 0) {
		RepSelSend (pChar, nTable);		/* 選択の表示を消す（流し始めた時の送信より後に、選択の情報の無い状態を本人へ確実に届ける） */
	}
}

/* 選択モードのキー（座っていない人から。PinballKey が席の無い人のキーをここへ回す）：左右（PREV・NEXT）で回す・X（START）で決定・ESC（LEAVE）でやめる */
static void RepSelKey(PCHARINFO pChar, BYTE byKey)
{
	PINBALLREPSEL *pSel = RepSelOf (pChar);
	int nTable, nDir = 0, nPlayable;

	if (pSel == NULL) {
		return;
	}
	if (byKey == PINBALLKEY_LEAVE) {
		RepSelEnd (pChar);
		return;
	}
	nTable = FindTable (pSel->dwNpc, pSel->dwMapID);
	if ((nTable < 0) || !s_aTable[nTable].bIdle) {
		RepSelEnd (pChar);
		return;
	}
	if (byKey == PINBALLKEY_SELECT_START) {
		RepSelDecide (pChar, *pSel);
		return;
	}
	if (byKey == PINBALLKEY_SELECT_PREV) {
		nDir = -1;
	} else if (byKey == PINBALLKEY_SELECT_NEXT) {
		nDir = 1;
	} else {
		return;
	}
	nPlayable = PinballReplayPlaylist (NULL, NULL, PBR_KEEP_MAX);
	pSel->dwTime = g_dwTime;
	pSel->nIdx = PinballSelectStep (pSel->nIdx, PinballRepSelCount (nPlayable), nDir);
	RepSelSend (pChar, nTable);
}

/* 毎回の見直し：台の近くを離れた・台が使われ始めた・放置・切断なら、何も変えずに抜ける */
static void RepSelProc(void)
{
	std::map<DWORD, PINBALLREPSEL>::iterator it;
	std::vector<DWORD> aEnd;
	size_t i;

	for (it = s_mapRepSel.begin (); it != s_mapRepSel.end (); ++ it) {
		PCHARINFO pChar = (it->first < (DWORD)g_aCharInfo.GetSize ()) ? g_aCharInfo[it->first] : NULL;
		PCHARINFO pNpc = (it->second.dwNpc < (DWORD)g_aCharInfo.GetSize ()) ? g_aCharInfo[it->second.dwNpc] : NULL;
		int nTable = FindTable (it->second.dwNpc, it->second.dwMapID);

		if ((pChar == NULL) || (pChar->pID != it->second.dwPID) || !PinballIsTableNpc (pNpc) || (nTable < 0) || !s_aTable[nTable].bIdle ||
			(pChar->dwMapID != it->second.dwMapID) || (pChar->byGameState < GAMESTATE_MOVE) || (pChar->byCharState == CHARSTATE_DEAD) || (pChar->wHP == 0) ||
			PinballIsSeated (pChar) || PuzzleIsSeated (pChar) || MazeIsSeated (pChar) || JanIsSeated (pChar) ||
			(abs ((int)pChar->dwX - (int)pNpc->dwX) > 2) || (abs ((int)pChar->dwY - (int)pNpc->dwY) > 2) ||
			PinballSelectTimedOut (g_dwTime, it->second.dwTime, PINBALL_ASK_TIMEOUT_MS)) {
			aEnd.push_back (it->first);
		}
	}
	for (i = 0; i < aEnd.size (); i ++) {
		PCHARINFO pChar = (aEnd[i] < (DWORD)g_aCharInfo.GetSize ()) ? g_aCharInfo[aEnd[i]] : NULL;
		std::map<DWORD, PINBALLREPSEL>::iterator itEnd = s_mapRepSel.find (aEnd[i]);

		if (itEnd == s_mapRepSel.end ()) {
			continue;
		}
		if ((pChar != NULL) && (pChar->pID == itEnd->second.dwPID)) {
			if (PinballSelectTimedOut (g_dwTime, itEnd->second.dwTime, PINBALL_ASK_TIMEOUT_MS)) {
				SendCmdSYSMSG (pChar->pID, "リプレイの流し方は変えませんでした。");
			}
			RepSelEnd (pChar);
		} else {
			s_mapRepSel.erase (itEnd);
		}
	}
}

BOOL PinballReplayTalk(PCHARINFO pChar, PCHARINFO pNpc)
{
	PINBALLREPSEL Sel;
	int anIdx[PBR_KEEP_MAX], anRank[PBR_KEEP_MAX];
	int nPlayable, nTable, nKind, nRank = 1, nPos = -1, k;
	PINBALLPARAM Param;

	if (!PinballIsTableNpc (pNpc) || (pChar->byNpcType != NPCTYPE_INIT)) {
		return FALSE;
	}
	/* 座る場所のマス：無料の台は今まで通り座る（PinballSit）。有料の台は S キーでは始まらず「コインを使って」と案内するだけなので、そこでもリプレイの選択モードに入る（遊び終わった席のマスで話しかけてもリプレイを見られる） */
	if (OnSeatCell (pChar, pNpc) && (!LoadParam (pNpc, &Param) || !((Param.wCoinItem != 0) && (Param.nCoinCount > 0)))) {
		return FALSE;
	}
	/* 台の近く（2 マス以内・同じ空間）の、どこにも座っていない人だけ。それ以外は何も起きない（今まで通り） */
	if (PinballIsSeated (pChar) || PuzzleIsSeated (pChar) || MazeIsSeated (pChar) || JanIsSeated (pChar) ||
		(pChar->dwMapID != pNpc->dwMapID) || !IsSameSpace (pNpc, pChar) ||
		(abs ((int)pChar->dwX - (int)pNpc->dwX) > 2) || (abs ((int)pChar->dwY - (int)pNpc->dwY) > 2)) {
		return TRUE;
	}
	nPlayable = PinballReplayPlaylist (anIdx, anRank, PBR_KEEP_MAX);
	if (!PinballRepSelMode (nPlayable)) {
		SendCmdSYSMSG (pChar->pID, "リプレイはまだありません。");
		return TRUE;
	}
	/* 席に誰かがいる（遊んでいる・盤を選んでいる）台では、選択モードに入らない */
	nTable = FindTable (pNpc->dwTblID, pNpc->dwMapID);
	if (nTable < 0) {
		IdleScan ();		/* 台がまだ表に載っていなければ載せる（近くに人がいるので載る） */
		nTable = FindTable (pNpc->dwTblID, pNpc->dwMapID);
	}
	if ((nTable < 0) || !s_aTable[nTable].bIdle) {
		SendCmdSYSMSG (pChar->pID, "この台は今使われているので、リプレイは選べません。");
		return TRUE;
	}
	/* 最初の選択肢は、この台の今の流し方 */
	nKind = PinballReplayGetMode (pNpc->dwTblID, pNpc->dwMapID, &nRank);
	for (k = 0; k < nPlayable; k ++) {
		if (anRank[k] == nRank) {
			nPos = k;
		}
	}
	Sel.dwNpc = pNpc->dwTblID;
	Sel.dwMapID = pNpc->dwMapID;
	Sel.dwPID = pChar->pID;
	Sel.nIdx = PinballRepSelStart (nKind, nPos, nPlayable);
	Sel.dwTime = g_dwTime;
	s_mapRepSel[pChar->dwTblID] = Sel;
	RepSelSend (pChar, nTable);
	return TRUE;
}

/* 「乱入しますか？」「乱入されてもよいですか？」などへの答え（CMD_TALKANSWER から。問いを出していなければ FALSE） */
BOOL PinballAnswer(PCHARINFO pChar, DWORD dwNpcTblID, BOOL bYes)
{
	std::map<DWORD, PINBALLASK>::iterator it;
	PINBALLASK Ask;
	PCHARINFO pNpc;

	if ((pChar == NULL) || (pChar->pID == 0)) {
		return FALSE;
	}
	it = s_mapAsk.find (pChar->dwTblID);
	if ((it == s_mapAsk.end ()) || (it->second.dwNpc != dwNpcTblID)) {
		return FALSE;
	}
	Ask = it->second;
	s_mapAsk.erase (it);
	if (((DWORD)(g_dwTime - Ask.dwTime) > (DWORD)PINBALL_ASK_TIMEOUT_MS) || (dwNpcTblID >= (DWORD)g_aCharInfo.GetSize ())) {
		return TRUE;
	}
	pNpc = g_aCharInfo[dwNpcTblID];
	/* 座る条件は PinballSit が改めて確かめる（その間に台が使われた・立つ場所を離れた時は座らない）。
	   乱入の問い：はい=乱入、いいえ=ひとりで。乱入されてもよいかの問い：はい=乱入OK、いいえ=乱入NG */
	PinballSit (pChar, pNpc, Ask.bCoinUsed, Ask.bAllowAsk ? (bYes ? 3 : 4) : (bYes ? 1 : 2), Ask.nBoard);
	return TRUE;
}

/* ペアの台（同じマップ・同じ空間で、ペア番号が同じ別の台NPC）のテーブルIDを探す（無ければ PINBALL_NOCHAR） */
static DWORD FindPartnerNpc(PCHARINFO pNpc, const PINBALLPARAM &Param)
{
	PMAPINFO pMap;
	int i;

	if ((Param.nPair <= 0) || (pNpc->dwMapID >= (DWORD)g_aMapInfo.GetSize ())) {
		return PINBALL_NOCHAR;
	}
	pMap = g_aMapInfo[pNpc->dwMapID];
	if (pMap == NULL || pMap->paTblNoNPC == NULL) {
		return PINBALL_NOCHAR;
	}
	for (i = 0; i < (int)pMap->dwCountTblNoNPC; i ++) {
		PCHARINFO pTmp;
		PINBALLPARAM Tmp;

		if (pMap->paTblNoNPC[i] == (DWORD)-1) {
			break;
		}
		pTmp = g_aCharInfo[pMap->paTblNoNPC[i]];
		if ((pTmp == pNpc) || !IsSameSpace (pTmp, pNpc) || !LoadParam (pTmp, &Tmp)) {
			continue;
		}
		if (Tmp.nPair == Param.nPair) {
			return pTmp->dwTblID;
		}
	}
	return PINBALL_NOCHAR;
}

BOOL PinballUseItem(PCHARINFO pChar, WORD wItem)
{
	PMAPINFO pMap;
	int i;

	if ((wItem == 0) || (pChar->byNpcType != NPCTYPE_INIT) || (pChar->dwMapID >= (DWORD)g_aMapInfo.GetSize ())) {
		return FALSE;
	}
	pMap = g_aMapInfo[pChar->dwMapID];
	if (pMap == NULL || pMap->paTblNoNPC == NULL) {
		return FALSE;
	}
	for (i = 0; i < (int)pMap->dwCountTblNoNPC; i ++) {
		PCHARINFO pNpc;
		PINBALLPARAM Param;

		if (pMap->paTblNoNPC[i] == (DWORD)-1) {
			break;
		}
		pNpc = g_aCharInfo[pMap->paTblNoNPC[i]];
		if (!OnSeatCell (pChar, pNpc) || !LoadParam (pNpc, &Param)) {
			continue;
		}
		if ((Param.wCoinItem != wItem) || (Param.nCoinCount <= 0)) {
			continue;
		}
		PinballSit (pChar, pNpc, TRUE);
		return TRUE;
	}
	return FALSE;
}

void PinballSit(PCHARINFO pChar, PCHARINFO pNpc, BOOL bCoinUsed, int nChoice, int nBoard)
{
	PINBALLPARAM Param;
	int i, nTable, nPartner = -1;
	DWORD dwPartnerNpc;
	char szMsg[128];

	if (!LoadParam (pNpc, &Param) || (pChar->byNpcType != NPCTYPE_INIT) || PinballIsSeated (pChar) || PuzzleIsSeated (pChar) || MazeIsSeated (pChar) || JanIsSeated (pChar)) {
		return;
	}
	/* 座れるのは、台の座る場所のマスの上だけ */
	if (!OnSeatCell (pChar, pNpc)) {
		return;
	}
	/* 倒れている・ほかのミニゲーム中は座れない */
	if ((pChar->byCharState == CHARSTATE_DEAD) || (pChar->wHP == 0) || (pChar->abySubStatus[0] != 0)) {
		return;
	}

	/* この台は席が 1 つ。使われていれば座れない（待機中の台は座れる） */
	nTable = FindTable (pNpc->dwTblID, pNpc->dwMapID);
	if ((nTable >= 0) && !s_aTable[nTable].bIdle) {
		SendCmdSYSMSG (pChar->pID, "この台は今、使われています。");
		return;
	}
	/* 有料の台（必要枚数 1 以上）は S キーでは始まらない。道具のコインを使って始める */
	if (!bCoinUsed && (Param.wCoinItem != 0) && (Param.nCoinCount > 0)) {
		SendCmdSYSMSG (pChar->pID, "コインを使って始めます。コマンドの道具からコインを使ってください。");
		return;
	}
	/* 選べる盤の確定（メニューを出した時は、答えが来てからやり直す） */
	if (!ResolveBoardInfo (pChar, pNpc, &Param, bCoinUsed, &nBoard)) {
		return;
	}
	/* ペアの台でひとりが遊んでいれば、対戦になる */
	dwPartnerNpc = FindPartnerNpc (pNpc, Param);
	if (dwPartnerNpc != PINBALL_NOCHAR) {
		nPartner = FindTable (dwPartnerNpc, pNpc->dwMapID);
		if ((nPartner >= 0) && (s_aTable[nPartner].bVs || s_aTable[nPartner].bIdle || s_aTable[nPartner].bSelect || (SeatChar (s_aTable[nPartner]) == NULL))) {
			nPartner = -1;
		}
	}
	/* 先に遊んでいる人と違う盤を選んだ時は、乱入の問いは出さず、それぞれの台でひとり用に遊ぶ */
	if ((nPartner >= 0) && !PinballBoardMatch (Param.nBoard, Param.nInfo, s_aTable[nPartner].Param.nBoard, s_aTable[nPartner].Param.nInfo)) {
		nPartner = -1;
	}
	/* ペアの台があるのに乱入できない（ひとりで遊んでいる人が乱入NGを選んでいる）時は、対戦にならない */
	if ((nPartner >= 0) && !s_aTable[nPartner].bAllowVs) {
		nPartner = -1;
		if (nChoice == 0) {
			SendCmdSYSMSG (pChar->pID, "相手は乱入を受け付けていません。");
		}
	}
	/* ひとりが遊んでいる台のペアへ座る時は、乱入するか、ひとりで遊ぶかを聞く（コインは答えを受けてから取り上げる） */
	if ((nPartner >= 0) && (nChoice == 0)) {
		PINBALLASK Ask;
		char szAsk[160];
		PCHARINFO pOther = SeatChar (s_aTable[nPartner]);

		memset (&Ask, 0, sizeof (Ask));
		Ask.dwNpc = pNpc->dwTblID;
		Ask.dwTime = g_dwTime;
		Ask.bCoinUsed = bCoinUsed;
		Ask.bAllowAsk = FALSE;
		Ask.nBoard = nBoard;
		s_mapAsk[pChar->dwTblID] = Ask;
		sprintf (szAsk, "%sさんが遊んでいます。乱入して対戦しますか？（「いいえ」でひとりで遊びます）@y", pOther ? pOther->szName : "だれか");
		SendCmdTALKMSG (pChar->pID, pNpc->dwTblID, szAsk);
		return;
	}
	/* ペアの台（相手と組める台）には、始める前に、乱入されてもよいかを聞く（対戦に乱入するのでなければ） */
	if ((nPartner < 0) && (nChoice == 0) && (Param.nPair > 0) && (FindPartnerNpc (pNpc, Param) != PINBALL_NOCHAR)) {
		PINBALLASK Ask;

		memset (&Ask, 0, sizeof (Ask));
		Ask.dwNpc = pNpc->dwTblID;
		Ask.dwTime = g_dwTime;
		Ask.bCoinUsed = bCoinUsed;
		Ask.bAllowAsk = TRUE;
		Ask.nBoard = nBoard;
		s_mapAsk[pChar->dwTblID] = Ask;
		SendCmdTALKMSG (pChar->pID, pNpc->dwTblID, "遊んでいる途中で乱入されてもよいですか？（「いいえ」だと乱入されずにひとりで遊べます）@y");
		return;
	}
	s_mapAsk.erase (pChar->dwTblID);
	if (nChoice == 2) {
		nPartner = -1;		/* ひとりで遊ぶ */
	}

	/* コイン（無料の台は何も使わない）。足りなければ座らせない */
	if ((Param.wCoinItem != 0) && (Param.nCoinCount > 0)) {
		if (CountCoin (pChar, Param.wCoinItem) < Param.nCoinCount) {
			SendCmdSYSMSG (pChar->pID, "コインがありません。");
			return;
		}
		for (i = 0; i < Param.nCoinCount; i ++) {
			QuestTakeItemOne (pChar, Param.wCoinItem);
		}
		/* 取り上げた分を本人の画面の持ち物に反映する */
		SendCmdCHARITEM (pChar->pID, pChar->dwTblID);
		sprintf (szMsg, "コインを%d枚使いました。", Param.nCoinCount);
		SendCmdSYSMSG (pChar->pID, szMsg);
	}

	{
		PINBALLTABLE Table;
		Table.dwNpc = pNpc->dwTblID;
		Table.dwMapID = pNpc->dwMapID;
		Table.Param = Param;
		Table.dwChar = pChar->dwTblID;
		Table.dwPID = pChar->pID;
		Table.dwAck = 0;
		Table.dwLastKey = 0;
		Table.nKeyTokens = 0;
		Table.Game.Start (&Param.Cfg, &Param.Shape);
		Table.dwLastTick = g_dwTime;
		Table.dwLastSend = g_dwTime;
		Table.bCharging = FALSE;
		Table.dwChargeStart = 0;
		Table.dwLastWatch = 0;
		Table.bIdle = FALSE;
		Table.bOverShow = FALSE;
		Table.dwOverTime = 0;
		Table.dwOverScore = 0;
		VsClear (Table);
		Table.bAllowVs = (nChoice != 2) && (nChoice != 4);	/* 乱入NG・乱入を断ってひとりで遊ぶ人は乱入を受けない */
		if (nTable >= 0) {
			/* 待機中の台に座る：今見ている人の表を引き継ぐ */
			Table.aWatch = s_aTable[nTable].aWatch;
			s_aTable[nTable] = Table;
		} else {
			s_aTable.push_back (Table);
			nTable = (int)s_aTable.size () - 1;
		}
	}
	if (nPartner < 0) {
		sprintf (szMsg, "ピンボール開始！ %d球。↓を押して離すと打ち出し、Xで左・→で右のフリッパー。", Param.Cfg.nBalls);
		SendCmdSYSMSG (pChar->pID, szMsg);
	} else {
		/* 対戦開始：両方の盤を最初に戻し、同じ乱数の種でカウントダウンのあと同時にスタート（球は落ちても次が出る時間制） */
		PINBALLTABLE &Table = s_aTable[nTable];
		PINBALLTABLE &Partner = s_aTable[nPartner];
		unsigned int dwSeed = (unsigned int)(g_dwTime * 2654435761u) ^ (pChar->dwTblID * 40503u + 1);
		DWORD dwStart = g_dwTime + PB_VS_COUNT_SEC * 1000;
		DWORD dwEnd = dwStart + (DWORD)Partner.Param.nVsSec * 1000;		/* 時間は、先に遊んでいた側の台の設定 */
		PCHARINFO pOther = SeatChar (Partner);

		Table.Game.StartVs (&Table.Param.Cfg, dwSeed, &Table.Param.Shape);
		Partner.Game.StartVs (&Partner.Param.Cfg, dwSeed, &Partner.Param.Shape);
		Table.bVs = Partner.bVs = TRUE;
		Table.dwOppNpc = Partner.dwNpc;
		Partner.dwOppNpc = Table.dwNpc;
		Table.bAllowVs = Partner.bAllowVs = FALSE;		/* 対戦中は乱入を受けない（終わると勝った側は TRUE に戻る） */
		Table.bCount = Partner.bCount = TRUE;
		Table.dwStartTime = Partner.dwStartTime = dwStart;
		Table.dwEndTime = Partner.dwEndTime = dwEnd;
		Table.nCountSent = Partner.nCountSent = PB_VS_COUNT_SEC;
		Table.dwLastTick = Partner.dwLastTick = dwStart;
		Partner.bCharging = FALSE;
		Partner.dwLastKey = 0;
		Partner.nKeyTokens = 0;
		if (pOther) {
			sprintf (szMsg, "対戦開始！ 相手は%sです。%d秒間、球は何個でも出ます。", pOther->szName, Partner.Param.nVsSec);
			SendCmdSYSMSG (pChar->pID, szMsg);
			sprintf (szMsg, "対戦開始！ 相手は%sです。%d秒間、球は何個でも出ます。", pChar->szName, Partner.Param.nVsSec);
			SendCmdSYSMSG (pOther->pID, szMsg);
		}
		/* 相手の盤（最初に戻った）を今の見ている人へ。新しく見える人（今座った人）へは見直しで届く */
		SendTable (nPartner, PINBALLSTATE_FULL);
		WatchRefresh (nPartner);
	}
	/* 見ている人全員へ始まった状態。新しく見える人へは見直しで届く */
	SendTable (nTable, PINBALLSTATE_FULL);
	WatchRefresh (nTable);
}

/* 盤の選択モードで X（開始）：選んでいる盤で、席を空けて PinballSit をやり直す（ここからは今までの座る処理。乱入の問い・コイン・開始）。
   始まらなかった時（乱入の問い・コイン不足など）は、席を空けた台（台自身の形・絵）を見ている人へ送り直す */
static void SelectStart(int nTable)
{
	PCHARINFO pChar = SeatChar (s_aTable[nTable]);
	PCHARINFO pNpc = NpcOf (s_aTable[nTable]);
	int nIdx = s_aTable[nTable].nSelIdx;
	BOOL bCoin = s_aTable[nTable].bSelCoin;

	if ((pChar == NULL) || (pNpc == NULL)) {
		Leave (nTable, FALSE, TRUE);
		return;
	}
	ToIdle (nTable, FALSE);		/* 席を空ける（選んだ盤の形・絵は台自身に戻る。PinballSit が選んだ盤で始め直す） */
	PinballSit (pChar, pNpc, bCoin, 0, nIdx);
	if (!PinballIsSeated (pChar)) {
		SendTable (nTable, PINBALLSTATE_FULL);
		WatchRefresh (nTable);
	}
}

/* 盤の選択モードのキー：左右（PREV・NEXT。古いクライアントの LEFT_DOWN・RIGHT_DOWN も）で盤を切り替えて見た目に反映、
   X（SELECT_START。古いクライアントの LAUNCH_UP も）で開始。ESC は PinballKey が先に席を立たせる */
static void SelectKey(int nTable, BYTE byKey)
{
	PINBALLTABLE &Table = s_aTable[nTable];
	int nDir = 0;

	switch (byKey) {
	case PINBALLKEY_SELECT_PREV:
	case PINBALLKEY_LEFT_DOWN:		nDir = -1;	break;
	case PINBALLKEY_SELECT_NEXT:
	case PINBALLKEY_RIGHT_DOWN:		nDir = 1;	break;
	case PINBALLKEY_SELECT_START:
	case PINBALLKEY_LAUNCH_UP:
		SelectStart (nTable);
		return;
	default:
		return;
	}
	Table.dwSelTime = g_dwTime;
	Table.nSelIdx = PinballSelectStep (Table.nSelIdx, Table.Param.nBoards, nDir);
	SelectApply (Table);
	SendTable (nTable, PINBALLSTATE_FULL);
}

void PinballKey(PCHARINFO pChar, BYTE byKey, DWORD dwSerial)
{
	int nTable, nEv = 0;
	BOOL bSend = FALSE;
	DWORD dwAdd;

	if (!FindSeat (pChar, &nTable)) {
		RepSelKey (pChar, byKey);		/* 座っていない人のキーは、リプレイの流し方の選択モードのものだけ */
		return;
	}
	if (dwSerial != 0) {
		s_aTable[nTable].dwAck = dwSerial;
	}
	if (byKey == PINBALLKEY_LEAVE) {
		Leave (nTable, FALSE, TRUE);
		return;
	}
	/* 盤の選択モード：フリッパーなどではなく、盤の切り替えと開始のキーだけ */
	if (s_aTable[nTable].bSelect) {
		SelectKey (nTable, byKey);
		return;
	}
	/* カウントダウン中は操作できない（席を立つ以外は受けない） */
	if (s_aTable[nTable].bCount) {
		return;
	}
	/* 入力の時刻に合わせて、まず今までの経過を進める（ゲームオーバーで片付いたら終わり） */
	if (!Advance (nTable)) {
		return;
	}
	PINBALLTABLE &Table = s_aTable[nTable];
	PinballGame &g = Table.Game;
	switch (byKey) {
	case PINBALLKEY_LEFT_DOWN:	g.SetFlipper (0, 1);	Table.Rec.Add (g.dwStep, PBR_KEY_LEFT_DOWN, 0);		bSend = TRUE;	SendSe (nTable, PINBALLSE_FLIPPER, pChar);	break;
	case PINBALLKEY_LEFT_UP:	g.SetFlipper (0, 0);	Table.Rec.Add (g.dwStep, PBR_KEY_LEFT_UP, 0);		bSend = TRUE;	break;
	case PINBALLKEY_RIGHT_DOWN:	g.SetFlipper (1, 1);	Table.Rec.Add (g.dwStep, PBR_KEY_RIGHT_DOWN, 0);	bSend = TRUE;	SendSe (nTable, PINBALLSE_FLIPPER, pChar);	break;
	case PINBALLKEY_RIGHT_UP:	g.SetFlipper (1, 0);	Table.Rec.Add (g.dwStep, PBR_KEY_RIGHT_UP, 0);		bSend = TRUE;	break;
	case PINBALLKEY_LAUNCH_DOWN:
		if ((g.nPhase == PB_PHASE_READY) && !Table.bCharging) {
			Table.bCharging = TRUE;
			Table.dwChargeStart = g_dwTime;
			Table.Rec.Add (g.dwStep, PBR_KEY_LAUNCH_DOWN, 0);
			bSend = TRUE;
		}
		break;
	case PINBALLKEY_LAUNCH_UP:
		if (Table.bCharging) {
			Table.bCharging = FALSE;
			Table.Rec.Add (g.dwStep, PBR_KEY_LAUNCH_UP, (int)(g_dwTime - Table.dwChargeStart));
			if (g.Launch ((int)(g_dwTime - Table.dwChargeStart))) {
				nEv |= PB_EV_LAUNCH;
			}
			bSend = TRUE;
		}
		break;
	default:
		return;
	}
	/* 観戦者へ送りすぎないよう、入力に伴う即時の送信はバケツ方式で制限する（状態は周期処理でも送る） */
	if (Table.dwLastKey == 0) {
		Table.nKeyTokens = PINBALL_KEY_BUCKET;
		Table.dwLastKey = g_dwTime;
	}
	dwAdd = (DWORD)(g_dwTime - Table.dwLastKey) / PINBALL_KEY_FILL_MS;
	if ((int)dwAdd >= PINBALL_KEY_BUCKET - Table.nKeyTokens) {
		Table.nKeyTokens = PINBALL_KEY_BUCKET;
		Table.dwLastKey = g_dwTime;
	} else {
		Table.nKeyTokens += (int)dwAdd;
		Table.dwLastKey += dwAdd * PINBALL_KEY_FILL_MS;
	}
	if (bSend && (Table.nKeyTokens > 0)) {
		Table.nKeyTokens --;
		SendTable (nTable, PINBALLSTATE_FULL);
	}
	if (nEv & PB_EV_LAUNCH) {
		SendSe (nTable, PINBALLSE_LAUNCH, NULL);
	}
}

/* 待機中の台を新しく表に載せる：人のいるマップの台NPC（席が空）のうち、近くに人がいるものだけ */
static void IdleScan(void)
{
	int nMap, i, j;

	for (nMap = 0; nMap < (int)g_aMapInfo.GetSize (); nMap ++) {
		PMAPINFO pMap = g_aMapInfo[nMap];

		if ((pMap == NULL) || (pMap->paTblNoPC == NULL) || (pMap->paTblNoNPC == NULL) || (pMap->dwCountTblNoPC == 0) ||
			(pMap->paTblNoPC[0] == (DWORD)-1)) {
			continue;
		}
		for (i = 0; i < (int)pMap->dwCountTblNoNPC; i ++) {
			PCHARINFO pNpc;
			PINBALLPARAM Param;
			BOOL bNear = FALSE;

			if (pMap->paTblNoNPC[i] == (DWORD)-1) {
				break;
			}
			if (pMap->paTblNoNPC[i] >= (DWORD)g_aCharInfo.GetSize ()) {
				continue;
			}
			pNpc = g_aCharInfo[pMap->paTblNoNPC[i]];
			if ((FindTable (pNpc->dwTblID, (DWORD)nMap) >= 0) || !LoadParam (pNpc, &Param)) {
				continue;
			}
			for (j = 0; j < (int)pMap->dwCountTblNoPC; j ++) {
				PCHARINFO pChar;

				if (pMap->paTblNoPC[j] == (DWORD)-1) {
					break;
				}
				if (pMap->paTblNoPC[j] >= (DWORD)g_aCharInfo.GetSize ()) {
					continue;
				}
				pChar = g_aCharInfo[pMap->paTblNoPC[j]];
				if (WatchEligible (Param, (DWORD)nMap, pNpc, pChar, PINBALL_VIEW_ENTER)) {
					bNear = TRUE;
					break;
				}
			}
			if (bNear) {
				PINBALLTABLE Table;

				Table.dwNpc = pNpc->dwTblID;
				Table.dwMapID = (DWORD)nMap;
				Table.Param = Param;
				Table.dwChar = PINBALL_NOCHAR;
				Table.dwPID = 0;
				Table.dwAck = 0;
				Table.dwLastKey = 0;
				Table.nKeyTokens = 0;
				Table.Game.Start (&Param.Cfg, &Param.Shape);
				Table.dwLastTick = g_dwTime;
				Table.dwLastSend = g_dwTime;
				Table.bCharging = FALSE;
				Table.dwChargeStart = 0;
				Table.dwLastWatch = 0;
				Table.bIdle = TRUE;
				Table.bOverShow = FALSE;
				Table.dwOverTime = 0;
				Table.dwOverScore = 0;
				VsClear (Table);
				Table.bRepWant = TRUE;		/* 近くに人がいる間は、リプレイを流す */
				s_aTable.push_back (Table);
				WatchRefresh ((int)s_aTable.size () - 1);
			}
		}
	}
}

/* 対戦の時間切れ。両方のゲームを今の時刻まで進めてから、得点で勝敗を決める。勝った側は席に残り、負けた側は席を立つ */
static void VsTimeUp(int nTable)
{
	int nOpp = FindTable (s_aTable[nTable].dwOppNpc, s_aTable[nTable].dwMapID);
	int nJudge;

	if ((nOpp < 0) || (SeatChar (s_aTable[nOpp]) == NULL) || !s_aTable[nOpp].bVs) {
		EndVs (nTable, NULL);		/* 相手がいない（ありえない）：ひとり用に戻す */
		return;
	}
	Advance (nTable);
	Advance (nOpp);
	nJudge = PinballVsJudge (s_aTable[nTable].Game.dwScore, s_aTable[nOpp].Game.dwScore);
	VsResolve (nTable, nOpp, nJudge, TRUE, TRUE);
	if (nJudge == PB_VS_WIN_A) {
		Leave (nOpp, TRUE, TRUE, FALSE);
	} else if (nJudge == PB_VS_WIN_B) {
		Leave (nTable, TRUE, TRUE, FALSE);
	}
}

/* 待機中の台のリプレイ：始めたい時は次のを選んで始め、流している間は経過時間ぶん進めて見ている人へ送る。終わったら最後の盤面を残して止まる */
static void ReplayProc(int nTable)
{
	PINBALLTABLE &Table = s_aTable[nTable];

	if (!Table.bIdle) {
		return;
	}
	if (!Table.Rep.bOn) {
		const PinballReplayData *pD;
		int nRank = 0;

		if (!Table.bRepWant || Table.bOverShow) {
			return;
		}
		Table.bRepWant = FALSE;
		pD = PinballReplayPick (Table.dwNpc, Table.dwMapID, &nRank);
		if (pD == NULL) {
			return;
		}
		Table.Rep.Start (*pD, nRank);
		Table.dwLastTick = g_dwTime;
		SendTable (nTable, PINBALLSTATE_FULL);
		return;
	}
	if (Table.Rep.bDone) {
		return;
	}
	{
		DWORD dwDt = (DWORD)(g_dwTime - Table.dwLastTick);
		int nEv;

		Table.dwLastTick = g_dwTime;
		nEv = Table.Rep.Update (dwDt);
		if ((nEv & (PB_EV_BUMPER | PB_EV_TARGET | PB_EV_RAMP | PB_EV_BONUS | PB_EV_DRAIN | PB_EV_LAUNCH | PB_EV_NEXT | PB_EV_SAVE | PB_EV_STALL | PB_EV_ROLL | PB_EV_SKILL | PB_EV_SLING | PB_EV_OVER)) ||
			((DWORD)(g_dwTime - Table.dwLastSend) >= PINBALL_SEND_MS)) {
			SendTable (nTable, PINBALLSTATE_FULL);
		}
	}
}

void PinballProc(void)
{
	static DWORD s_dwLastScan = 0;
	int i;

	RepSelProc ();		/* リプレイの流し方の選択モード：離れた・放置などは何も変えずに抜ける */
	/* 台が消えると添字がずれるので、後ろから 1 つずつ */
	for (i = (int)s_aTable.size () - 1; i >= 0; i --) {
		if (i >= (int)s_aTable.size ()) {
			continue;
		}
		PINBALLTABLE &Table = s_aTable[i];
		PCHARINFO pNpc = NpcOf (Table);
		BOOL bNpcOK = PinballIsTableNpc (pNpc) && (pNpc->dwMapID == Table.dwMapID);
		PCHARINFO pChar = SeatChar (Table);

		/* 待機中の台：台が無くなれば見ている人へ NONE を送って表から消す。近くの人の見直し。誰もいなくなれば表から消す */
		if (Table.bIdle) {
			if (!bNpcOK) {
				std::vector<BYTE> aNone;
				int k;

				BuildState (Table, PINBALLSTATE_NONE, aNone, FALSE);
				for (k = 0; k < (int)Table.aWatch.size (); k ++) {
					PCHARINFO pW = WatchChar (Table.aWatch[k]);
					if (pW) {
						SendStateTo (Table, pW, aNone);
					}
				}
				s_aTable.erase (s_aTable.begin () + i);
				continue;
			}
			/* 台の設定が変わっていたら取り込んで、見ている人へ送り直す（盤の位置・座る場所・帯の側など） */
			{
				PINBALLPARAM Np;

				if (LoadParam (pNpc, &Np) && !ParamSame (Np, Table.Param)) {
					Table.Param = Np;
					Table.Game.Start (&Np.Cfg, &Np.Shape);
					SendTable (i, PINBALLSTATE_FULL);
				}
			}
			/* GAME OVER の字を消す（見ている全員へ byOver=0 の盤を送る） */
			if (Table.bOverShow && ((DWORD)(g_dwTime - Table.dwOverTime) >= (DWORD)PINBALL_OVER_SHOW_MS)) {
				Table.bOverShow = FALSE;
				SendTable (i, PINBALLSTATE_FULL);
			}
			if ((DWORD)(g_dwTime - Table.dwLastWatch) >= PINBALL_WATCH_MS) {
				WatchRefresh (i);
			}
			if (Table.aWatch.empty ()) {
				s_aTable.erase (s_aTable.begin () + i);
			} else {
				ReplayProc (i);		/* 近くに人がいる間だけリプレイを進める（誰もいなければ表ごと消えて止まる） */
			}
			continue;
		}

		/* 切断・マップ移動・席から離れた・倒れた・台が無くなった時は片付ける */
		if ((pChar == NULL) || !bNpcOK || (pChar->byGameState < GAMESTATE_MOVE) ||
			(pChar->dwMapID != Table.dwMapID) ||
			(abs ((int)pChar->dwX - ((int)pNpc->dwX + Table.Param.nSdx)) > PINBALL_NEAR) ||
			(abs ((int)pChar->dwY - ((int)pNpc->dwY + Table.Param.nSdy)) > PINBALL_NEAR) ||
			(pChar->byCharState == CHARSTATE_DEAD) || (pChar->wHP == 0)) {
			Leave (i, FALSE, TRUE);
			continue;
		}
		if ((DWORD)(g_dwTime - Table.dwLastWatch) >= PINBALL_WATCH_MS) {
			WatchRefresh (i);
		}
		/* 盤の選択モード：ゲームは進めない。放置なら席を立たせる（問いと同じ PINBALL_ASK_TIMEOUT_MS）。選んでいる盤の目印（先に遊んでいる人の盤）が変わるので、約 0.1 秒ごとに送る */
		if (Table.bSelect) {
			if (PinballSelectTimedOut (g_dwTime, Table.dwSelTime, PINBALL_ASK_TIMEOUT_MS)) {
				SendCmdSYSMSG (pChar->pID, "盤を選ばなかったので、席を立ちました。");
				Leave (i, FALSE, TRUE);
			} else if ((DWORD)(g_dwTime - Table.dwLastSend) >= PINBALL_SEND_MS) {
				SendTable (i, PINBALLSTATE_FULL);
			}
			continue;
		}
		/* 対戦開始前のカウントダウン（数が変わった時と、始まる時に知らせる。それまでゲームを進めない） */
		if (Table.bCount) {
			if (PinballVsTimeUp (g_dwTime, Table.dwStartTime)) {
				Table.bCount = FALSE;
				Table.nCountSent = 0;
				Table.dwLastTick = g_dwTime;
				SendTable (i, PINBALLSTATE_FULL);
			} else {
				int nRemain = CountRemain (Table);

				if ((nRemain != Table.nCountSent) || ((DWORD)(g_dwTime - Table.dwLastSend) >= PINBALL_SEND_MS)) {
					Table.nCountSent = nRemain;
					SendTable (i, PINBALLSTATE_FULL);
				}
				continue;
			}
		}
		/* ゲームを進める。片付いたらこの台は終わり */
		{
			int nSize = (int)s_aTable.size ();
			if (!Advance (i) || (nSize != (int)s_aTable.size ())) {
				continue;
			}
		}
		/* 対戦の時間切れ：得点が高い方の勝ち（同点は引き分け） */
		if (s_aTable[i].bVs && PinballVsTimeUp (g_dwTime, s_aTable[i].dwEndTime)) {
			VsTimeUp (i);
			continue;
		}
		/* 約 0.1 秒ごとに状態を送る */
		if ((DWORD)(g_dwTime - s_aTable[i].dwLastSend) >= PINBALL_SEND_MS) {
			SendTable (i, PINBALLSTATE_FULL);
		}
	}
	/* 待機中の台を新しく見つける（PINBALL_WATCH_MS ごと） */
	if ((DWORD)(g_dwTime - s_dwLastScan) >= PINBALL_WATCH_MS) {
		s_dwLastScan = g_dwTime;
		IdleScan ();
	}
}

/* 指定の台（待機中のもの）で、指定の順番のリプレイを始める（S キーのメニューなどから。席に誰かいる・台が表に無い・リプレイが無い時は FALSE） */
BOOL PinballReplayStartAt(DWORD dwNpc, DWORD dwMapID, int nMode, int nRank)
{
	int nTable = FindTable (dwNpc, dwMapID), nPickRank = 0;
	const PinballReplayData *pD;

	PinballReplaySetMode (dwNpc, dwMapID, nMode, nRank);		/* 順番は台ごとに覚える（台が表に無い・遊ばれている時も覚え、次に待機中になった時から効く） */
	if ((nTable < 0) || !s_aTable[nTable].bIdle) {
		return FALSE;
	}
	if (nMode == PBREPLAY_MODE_STOP) {
		s_aTable[nTable].Rep.Stop ();		/* 流している途中でも止めて、待機中の台に戻す */
		s_aTable[nTable].bRepWant = FALSE;
		SendTable (nTable, PINBALLSTATE_FULL);
		return FALSE;
	}
	pD = PinballReplayPick (dwNpc, dwMapID, &nPickRank);
	if (pD == NULL) {
		return FALSE;
	}
	s_aTable[nTable].Rep.Start (*pD, nPickRank);
	s_aTable[nTable].bRepWant = FALSE;
	s_aTable[nTable].dwLastTick = g_dwTime;
	SendTable (nTable, PINBALLSTATE_FULL);
	return TRUE;
}

/* 台のリプレイの様子（テスト用）。再生中か最後の盤面を残している間は順位（1〜）、そうでなければ 0。pbDone に終わったか、pdwStep に仮想のゲームのステップ数 */
int PinballReplayTableState(DWORD dwNpc, DWORD dwMapID, BOOL *pbDone, DWORD *pdwStep)
{
	int nTable = FindTable (dwNpc, dwMapID);

	if ((nTable < 0) || !s_aTable[nTable].bIdle || !s_aTable[nTable].Rep.bOn) {
		return 0;
	}
	if (pbDone) *pbDone = s_aTable[nTable].Rep.bDone ? TRUE : FALSE;
	if (pdwStep) *pdwStep = s_aTable[nTable].Rep.Game.dwStep;
	return s_aTable[nTable].Rep.nRank;
}

void PinballOnLeave(PCHARINFO pChar)
{
	int nTable;

	if (FindSeat (pChar, &nTable)) {
		Leave (nTable, FALSE, FALSE);
	}
}

/* ========================================================================= */
/* ランキング（ハイスコア・連勝記録）										 */
/* ========================================================================= */

#define PINBALL_RECORD_PAGE		(5)			/* メッセージ窓 1 画面の行数（この行数ごとに入力待ちを入れる） */

PuzzleRecordList g_PinballScoreRec;
PuzzleRecordList g_PinballStreakRec;

void PinballRecordClear(void)
{
	g_PinballScoreRec.Clear ();
	g_PinballStreakRec.Clear ();
	PinballReplayClear ();		/* リプレイも空にする（読み込みで入れ直す） */
}

int PinballRecordScore(LPCSTR pszName, DWORD dwScore)
{
	return g_PinballScoreRec.Add (pszName, dwScore, PuzzleDateJst ());
}

int PinballRecordStreak(LPCSTR pszName, DWORD dwStreak)
{
	if (dwStreak < PUZZLE_STREAK_MIN) {
		return 0;
	}
	return g_PinballStreakRec.Add (pszName, dwStreak, PuzzleDateJst ());
}

BOOL PinballIsRecordNpc(PCHARINFO pNpc)
{
	return pNpc && (pNpc->byNpcType != NPCTYPE_INIT) && pNpc->pszNpcSpeech &&
		(pNpc->pszNpcSpeech[0] == '@') && (pNpc->pszNpcSpeech[1] == 'l');
}

BOOL PinballIsRecordText(LPCSTR pszMsg)
{
	return pszMsg && (pszMsg[0] == '@') && (pszMsg[1] == 'l');
}

/* 掲示板に出す文（ハイスコア上位 10 件→連勝記録上位 10 件。@1=改行・@0=入力待ち・最後は @2）。作りは PuzzleRecordMessage と同じ */
void PinballRecordMessage(char *pszOut, int nSize)
{
	std::vector<std::string> aLine;
	std::string str;
	int i, nLimit = (nSize < MAX_TALKMSG ? nSize : MAX_TALKMSG) - 8;
	char sz[160];

	aLine.push_back ("【ピンボール ハイスコア】");
	if (g_PinballScoreRec.nCount == 0) {
		aLine.push_back ("まだ記録がありません。");
	}
	for (i = 0; i < g_PinballScoreRec.nCount; i ++) {
		sprintf (sz, "%d位 %s %u点", i + 1, RecordShortName (g_PinballScoreRec.aRec[i].szName).c_str (), g_PinballScoreRec.aRec[i].dwValue);
		aLine.push_back (sz);
	}
	aLine.push_back ("【ピンボール 連勝記録】");
	if (g_PinballStreakRec.nCount == 0) {
		aLine.push_back ("まだ記録がありません。");
	}
	for (i = 0; i < g_PinballStreakRec.nCount; i ++) {
		sprintf (sz, "%d位 %s %u連勝", i + 1, RecordShortName (g_PinballStreakRec.aRec[i].szName).c_str (), g_PinballStreakRec.aRec[i].dwValue);
		aLine.push_back (sz);
	}
	for (i = 0; i < (int)aLine.size (); i ++) {
		std::string strAdd = aLine[i];

		if (i + 1 < (int)aLine.size ()) {
			strAdd += (((i + 1) % PINBALL_RECORD_PAGE) == 0) ? "@0" : "@1";
		}
		if ((int)(str.size () + strAdd.size ()) > nLimit) {
			break;
		}
		str += strAdd;
	}
	if ((str.size () >= 2) && (str[str.size () - 2] == '@') && ((str[str.size () - 1] == '1') || (str[str.size () - 1] == '0'))) {
		str.resize (str.size () - 2);		/* 入りきらずに切った時の、末尾の改行・入力待ちは付けない */
	}
	str += "@2";
	SboTextCopy (pszOut, nSize, str.c_str ());
}

void PinballRecordTalk(PCHARINFO pChar, PCHARINFO pNpc)
{
	char szMsg[MAX_TALKMSG];

	if (!PinballIsRecordNpc (pNpc) || (pChar->byNpcType != NPCTYPE_INIT)) {
		return;
	}
	PinballRecordMessage (szMsg, sizeof (szMsg));
	SendCmdTALKMSG (pChar->pID, pNpc->dwTblID, szMsg);
}
