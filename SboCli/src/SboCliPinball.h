/* ========================================================================= */
/* ファイル名：	SboCliPinball.h												 */
/* 内容：		ピンボール（台に座って遊ぶ）のクライアント側（受信・先読み・補間・キー）	 */
/* ========================================================================= */
#pragma once

#include "common/Pinball.h"

#define PINBALL_VIEW_MAX	(8)			/* 同時に覚える台の数 */
#define PINBALL_FLASH_MS	(180)		/* バンパー・ターゲットが光る長さ(ms) */

/* 描くための情報（GetPinballView が返す） */
typedef struct _PINBALLDRAW {
	CMDPARA_PINBALLSTATE	St;							/* 最後に届いた状態（byMine・byIdle・byOver・得点・残り球・コンボ・ターゲットなど） */
	const PinballTable *pTbl;						/* この台の盤（状態に付いてきた盤の形から作ったもの。台の表の中を指す。NULL なら既定の盤） */
	int			nArt;								/* 絵のセット番号（0〜9。GetPinballArt に渡す） */
	int			nBallX, nBallY;						/* 描くボールの中心（1/256 ドット） */
	BOOL		bBallShow;							/* ボールを描くか（待機中・穴に落ちて返事待ち・終了では描かない） */
	int			nAngL, nAngR;						/* 描くフリッパーの段階 */
	unsigned int nTargetMask;						/* 倒れたターゲット（本人は先読みの分も含む） */
	int			nCharge;							/* 溜めている打ち出しの強さ（0〜100 ％。溜めていなければ 0） */
	DWORD		dwFlashAge[PB_FLASH_BITS];			/* 当たってからの経過(ms)（PINBALL_FLASH_MS を超えたら光らない。バンパー・ターゲット・狙い的・ランプの入口の順） */
	int			nInRamp;							/* 球がランプの中にいる（0=いない・1=左のランプ・2=右のランプ。球は描かず、入口を光らせ続ける） */
	BOOL		bOver;								/* 「GAME OVER」を出す */
	int			nSpring;							/* 打ち出しのバネの沈み（ドット。0〜PBART_SPRING_DEPTH。頭と、休み位置にいる球をこれだけ下へずらして描く） */
	BOOL		bBallReady;							/* 球が打ち出しレーンで待っている（沈みの分だけ球も下へ描く） */
	BOOL		bReplay;							/* リプレイ再生中の台（遊んでいる台と同じに描き、右下に再生中の表示を出す） */
	BYTE		bySeatHint;							/* リプレイ再生中の台で、本人が座る場所に立っている時の案内（PINBALLIDLE_SEAT・FREE の bit） */
	int			nReplayRank;						/* リプレイの順位 */
	char		szReplayName[PINBALLREPLAY_NAME];	/* 記録したプレイヤー名 */
	char		szReplayDate[PINBALLREPLAY_DATE];	/* 記録した日時 */
	BOOL		bSelect;							/* 盤の選択モード（本人が座って盤を選んでいる間。帯は出さず、画面の下に「台を選んでください」と盤の名前・◀▶・Xで開始を出す） */
	int			nSelIndex, nSelCount;				/* 選んでいる盤の番号（0 から）と選べる盤の件数 */
	BOOL		bSelMark;							/* 選んでいる盤は、ペアの台の先に遊んでいる人が遊んでいる盤 */
	char		szSelName[PINBALLSELECT_NAME];		/* 選んでいる盤の名前（UTF-8）。リプレイの選択（bSelRep）で順位指定の項目の時は、記録したプレイヤー名 */
	BOOL		bSelRep;							/* bSelect と一緒に付く：リプレイの流し方の選択（座っていない人が台の近くで選んでいる間。盤は台の今の様子のまま、画面の下に項目を出す） */
	int			nSelKind;							/* bSelRep の時：選んでいる項目の流し方（PBREPLAY_MODE_* と同じ値。0=順番・1=ランダム・2=順位指定・3=停止） */
	int			nSelRank;							/* bSelRep で順位指定の時：リプレイの順位 */
	char		szSelDate[PINBALLSELECT_NAME];		/* bSelRep で順位指定の時：記録した日時（年を除く） */
	int			nCamY;								/* 窓（高さ PB_VIEW_H）の上端が、盤の上端から何ドット下か（0〜PB_YOFS。待機中・打ち出し前は下端 PB_YOFS）。クライアントだけで決める */
} PINBALLDRAW, *PPINBALLDRAW;

/* 盤の差し替え絵（SboGrpData/grp/pinball_bg.png・pinball_parts.png と、番号付きの pinball_bg<番号>.png・pinball_parts<番号>.png。docs/pinball-art.md）。
   nArt は絵のセット番号（PINBALLDRAW::nArt。0〜9）。その番号の 2 枚が読めて大きさが合っていればそれを、使えなければ 0 番を、
   それも使えなければ FALSE（図形で描く）。番号ごとに、初めて呼んだ時に読み込む */
extern BOOL GetPinballArt(int nArt, CImg32 **ppBg, CImg32 **ppParts);
extern BOOL PinballArtHasSpring(int nArt);							/* 部品シートにバネの絵（頭・コイル）がある（古い部品シートなら FALSE。バネだけ図形で描く） */

/* 部品の絵の位置（pinball_parts.png。16 ドット格子。左上 x,y と大きさ w,h）。当たり判定の中心が、各セルの (中心 x,中心 y) に重なる */
#define PBART_PARTS_W		(128)
#define PBART_PARTS_H		(96)
#define PBART_BALL_X		(0)		/* ボール 16×16。中心 (8,8) */
#define PBART_BALL_Y		(0)
#define PBART_BALL_S		(16)
#define PBART_TARGET_Y		(0)		/* ターゲット 32×16 を 3 つ：立っている(16,0)・倒れた(48,0)・当たって光る(80,0)。中心 (16,8) */
#define PBART_TARGET_UP_X	(16)
#define PBART_TARGET_DOWN_X	(48)
#define PBART_TARGET_HIT_X	(80)
#define PBART_TARGET_W		(32)
#define PBART_TARGET_H		(16)
#define PBART_BUMPER_Y		(16)	/* バンパー 32×32 を 2 つ：ふつう(0,16)・光る(32,16)。中心 (16,16) */
#define PBART_BUMPER_X		(0)
#define PBART_BUMPER_HIT_X	(32)
#define PBART_BUMPER_S		(32)
#define PBART_FLIP_Y		(48)	/* 左フリッパー 48×48 を 2 つ：下がり(0,48)・上がり(48,48)。軸 (12,24)。右は左右反転して使う */
#define PBART_FLIP_REST_X	(0)
#define PBART_FLIP_UP_X		(48)
#define PBART_FLIP_S		(48)
#define PBART_FLIP_PX		(12)
#define PBART_FLIP_PY		(24)
/* 打ち出しのバネ（↓で溜める間、頭と球が沈み、コイルが縮む。見た目だけ）。レーンの床の下に、バネの穴（暗い箱）を重ねて描く */
#define PBART_SPRING_X		(96)	/* バネの頭（球を乗せる受け皿）16×8 を (96,16)。上辺が球の底に当たる。中心の横 8 */
#define PBART_SPRING_HEAD_Y	(16)
#define PBART_SPRING_HEAD_W	(16)
#define PBART_SPRING_HEAD_H	(8)
#define PBART_SPRING_COIL_Y	(32)	/* バネのコイル 16×16 を (96,32)。縦に伸び縮みして頭の下から穴の底までを埋める（縮むと行を間引く） */
#define PBART_SPRING_COIL_W	(16)
#define PBART_SPRING_COIL_H	(16)
#define PBART_SPRING_DEPTH	(12)	/* 溜め切った時に沈むドット数 */
#define PBART_SPRING_WELL_H	(20)	/* レーンの床（PB_LANE_FLOOR）から下へ、バネの穴の深さ（ドット）。盤の下端（窓の下端）より下へはみ出して描く */
#define PBART_SPRING_BACK_MS	(100)	/* 離してバネが元に戻るまで(ms) */

extern void RecvDataProcPINBALLSTATE(PBYTE pData, DWORD dwDataSize);	/* 受信データ処理(ピンボールの状態) */
extern int PinballSeatNpcHere(PCHARINFO pChar);					/* 今立っているマスが台の座る場所（台NPCのマス＋サーバーが送ってきた座る場所）の台NPCのキャラ番号（無ければ -1。S キーで座る） */
extern BOOL IsPinballSelecting(void);							/* 盤の選択モード・リプレイの流し方の選択中か（座って左右で盤を選ぶ間と、台の近くで左右で流し方を選ぶ間。スマホの仮想パッドが決定を → ではなく X のまま送るための印） */
extern BOOL IsPinballReplaySelecting(void);					/* リプレイの流し方を選んでいるか（座っていない。IsPinballSelecting・IsPinballSeated も TRUE になる。スマホの仮想パッドの決定ボタンの表示を「決定」にする印） */
extern BOOL IsPinballSeated(void);								/* ピンボールの席に座って遊んでいるか（ゲームオーバー直後の少しの間も TRUE） */
extern void PinballKeyPoll(const BYTE *abyKeyState);			/* 座っている間のキー処理（KeyProc から毎回。押した時・離した時だけ送る） */
extern BOOL GetPinballView(int nIdx, PPINBALLDRAW pOut);		/* 重ね描きの状態（nIdx は 0〜PINBALL_VIEW_MAX-1。見えている台だけ TRUE） */
