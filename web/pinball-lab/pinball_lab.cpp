/* ========================================================================= */
/* ファイル名：	pinball_lab.cpp												 */
/* 概要：		ピンボール盤工房（/pinball-lab）用の小さな wasm モジュール		 */
/*				common/Pinball.h（物理）・PinballBoardJson.h（盤 JSON の読み書き・検査）・	 */
/*				PinballGap.h（すき間検査）を、SDL や互換層に依存しない形で JS に見せる。	 */
/*				ページの JS は薄い橋渡しだけ（物理・検査は全部ここ＝ゲームと同じ計算）。	 */
/*				API・使い方は docs/pinball-lab.md。ビルドは tools/pinball-lab/build.sh	 */
/* ========================================================================= */
/*
 * 呼び出しの約束：
 *   ・文字列は wasm のメモリの入力欄（pbl_in_buf）へ UTF-8 で書いて、長さを渡す。結果の文字列は出力欄（pbl_out_buf）に
 *     UTF-8 で入り、長さは pbl_msg_len で分かる（終端の 0 も付く）。
 *   ・状態・形・定数は int32 の配列（pbl_state・pbl_geom）か関数（pbl_const）。配列はポインタを返すので、JS 側は毎回
 *     new Int32Array(memory.buffer, ptr, n) で読む（メモリが増えると buffer が変わるため）。
 *   ・物理は整数の固定小数点だけ（PB_FP=256 で 1 ドット）。JS は描く時に 256 で割るだけ。
 */

#include "../../common/PinballBoardJson.h"
#include <string>
#include <vector>

#define PBL_IN_MAX		(65536)		/* 入力欄の大きさ（バイト）。盤 JSON の上限は PBJ_MAX_BYTES だが、大きすぎる入力も C++ と同じ文言で断るため余裕を持たせる */
#define PBL_OUT_MAX		(65536)		/* 出力欄の大きさ */

static char				s_aIn[PBL_IN_MAX];
static char				s_aOut[PBL_OUT_MAX];
static int				s_nMsgLen = 0;

static PinballShape		s_Shape;				/* 今の盤の形 */
static PinballBoardMeta	s_Meta;					/* 名前・作者・ひとこと */
static PinballGame		s_Game;					/* 試し打ちのゲーム */
static bool				s_bInit = false;

/* 試し打ちの入力・集計 */
static int				s_nPrevDown = 0;		/* 前のステップで ↓（打ち出し）を押していたか */
static int				s_nChargeSteps = 0;		/* ↓を押している間のステップ数 */
static unsigned int		s_dwFlashAcc = 0;		/* 当たった印（読んだら 0 に戻す） */
static unsigned int		s_dwFlash2Acc = 0;		/* ロールオーバー・スリングショットの当たった印（PB_FLASH2_*。読んだら 0 に戻す。版 9） */
static int				s_nEvAcc = 0;			/* 起きた出来事の OR（読んだら 0 に戻す） */
static int				s_nDrains = 0;			/* 穴に落ちた回数（ボールセーブで戻った分も数える） */
static int				s_nSaves = 0;			/* ボールセーブで同じ球に戻った回数 */
static int				s_nLaunches = 0;		/* 打ち出した回数 */
static int				s_nBonusNo = 0;			/* 球ごとのボーナスが入った回数（通し番号。画面が「新しく入った」を見分ける。版 8） */

/* 状態の配列（pbl_state）。添字の意味は docs/pinball-lab.md。 */
enum {
	PBL_S_PHASE = 0, PBL_S_BALL_X, PBL_S_BALL_Y, PBL_S_VX, PBL_S_VY, PBL_S_ANG_L, PBL_S_ANG_R, PBL_S_HOLD_L, PBL_S_HOLD_R,
	PBL_S_TARGET_MASK, PBL_S_FLASH, PBL_S_SCORE, PBL_S_BALLS_LEFT, PBL_S_BALL_NO, PBL_S_BALLS_TOTAL, PBL_S_DRAINS, PBL_S_SAVES,
	PBL_S_COMBO, PBL_S_RAMP, PBL_S_RAMP_NO, PBL_S_STEP, PBL_S_EVENTS, PBL_S_CHARGE_PCT, PBL_S_LAUNCHES,
	PBL_S_TIP_LX, PBL_S_TIP_LY, PBL_S_TIP_RX, PBL_S_TIP_RY, PBL_S_SAVE_STEPS,
	PBL_S_COMBO_PCT, PBL_S_BALL_HITS, PBL_S_BONUS, PBL_S_BONUS_NO,		/* 版 8：コンボの倍率（100＝×1.0）・この球のヒット数・直近の球ごとのボーナス点・ボーナスが入った通し番号 */
	PBL_S_FLASH2, PBL_S_ROLL_MASK, PBL_S_ROLL_LEVEL, PBL_S_SKILL_LANE, PBL_S_SKILL_OK, PBL_S_ROLL_MUL,		/* 版 9：ロールオーバー・スリングの当たった印（読むと 0）・点灯したレーンのビット・倍率の段（0〜2）・光るレーン（-1=無し。打ち出す前は次の球の分）・スキルショットがまだ狙えるか・倍率（1〜3） */
	PBL_S_COUNT
};
static int				s_aState[PBL_S_COUNT];

/* 形の配列（pbl_geom）：[壁の本数 n][壁 n 本ぶんの x1 y1 x2 y2][アーチ cx cy r][軸 左x 右x y][レーン左端][待ち位置 x y][穴の y][打ち出しの最大の強さ] */
static int				s_aGeom[1 + 4 * PB_SEG_MAX + 12];
static int				s_nGeomLen = 0;

static void Init(void)
{
	if (s_bInit) return;
	s_bInit = true;
	s_Shape.SetDefault ();
	s_Game.Start (NULL, &s_Shape);
}

/* 文字列を出力欄へ（長ければ切る） */
static int PutOut(const std::string &str)
{
	size_t n = str.size ();
	if (n > PBL_OUT_MAX - 1) n = PBL_OUT_MAX - 1;
	memcpy (s_aOut, str.data (), n);
	s_aOut[n] = 0;
	s_nMsgLen = (int)n;
	return s_nMsgLen;
}

/* 入力欄から読む。成功なら 1。失敗は理由、成功は警告を出力欄へ（警告は改行区切り） */
static int Parse(int nLen, int nFlags, PinballShape *pS, PinballBoardMeta *pM)
{
	std::string strErr, strOut;
	std::vector<std::string> aWarn;
	bool bOk;
	size_t i;

	if (nLen < 0) nLen = 0;
	if (nLen > PBL_IN_MAX) nLen = PBL_IN_MAX;
	bOk = PinballBoardFromJson (s_aIn, (size_t)nLen, (unsigned int)nFlags, pS, pM, &strErr, &aWarn);
	if (!bOk) {
		PutOut (strErr);
		return 0;
	}
	for (i = 0; i < aWarn.size (); i ++) {
		if (i > 0) strOut += "\n";
		strOut += aWarn[i];
	}
	PutOut (strOut);
	return 1;
}

/* 打ち出しの強さ（0〜100 ％）：↓を押している時間から */
static int ChargePct(void)
{
	return PinballGame::ChargePercent (s_nChargeSteps * 1000 / PB_STEP_HZ);
}

/* 物理 10 項目の範囲（最小・最大の順。JSON の physics のキーの並びと同じ） */
static const int s_aPhysRange[20] = {
	PB_SH_GRAVITY_MIN, PB_SH_GRAVITY_MAX, 0, PB_SH_E_MAX, 0, PB_SH_E_MAX, 0, PB_SH_E_MAX, 0, PB_SH_E_MAX,
	0, PB_SH_E_MAX, 0, PB_SH_KICK_MAX, PB_SH_FLIPPOW_MIN, PB_SH_FLIPPOW_MAX, PB_SH_LAUNCH_MIN, PB_SH_LAUNCH_MAX, PB_SH_VMAX_MIN, PB_SH_VMAX_MAX
};

extern "C" {

/* ------------------------------------------------------------------------- */
/* 入出力欄・定数															 */
/* ------------------------------------------------------------------------- */
char *pbl_in_buf(void) { return s_aIn; }
int pbl_in_max(void) { return PBL_IN_MAX; }
const char *pbl_out_buf(void) { return s_aOut; }
int pbl_msg_len(void) { return s_nMsgLen; }
/* 物理の版（PB_PHYSICS_VER。ゲームと同じ計算かの目印） */
int pbl_physics_ver(void) { return PB_PHYSICS_VER; }

/* 定数（添字は docs/pinball-lab.md。物理 10 項目の範囲は 32〜51 に「最小・最大」の順） */
int pbl_const(int i)
{
	/* 52〜：版 9 で足した定数（ロールオーバー・スリングショット）。0〜31 の並びを変えないため、物理の範囲（32〜51）の後ろに並べる */
	static const int s_aConst2[12] = {
		PB_ROLLS_MAX, PB_SLINGS_MAX, PB_SH_SY_MAX, PB_SLING_R, PB_ROLL_SCORE, PB_ROLL_MULT_MAX, PB_SKILL_BONUS, PB_SLING_KICK, PB_SLING_SCORE,
		PB_OFF_ROLL0, PB_OFF_SLING0, PB_FLASH2_SLING0
	};
	static const int s_aConst[32] = {
		PB_W, PB_H, PB_FP, PB_BALL_R, PB_BUMPER_R, PB_FLIP_R, PB_TARGET_R, PB_SH_BX_MIN, PB_SH_BX_MAX, PB_SH_TX_MIN,
		PB_SH_TX_MAX, PB_SH_Y_MIN, PB_SH_Y_MAX, PB_BUMPERS_MAX, PB_TARGETS_MAX, PB_SH_RAMPV_MAX, PB_SHAPE_BUMPERS, PB_SHAPE_TARGETS,
		PB_STEP_HZ, PB_CHARGE_MS, PB_FLASH_BITS, PB_FLIP_STEPS, PB_VIEW_H, PBJ_NAME_MAX, PBJ_DESC_MAX, PBJ_MAX_BYTES,
		PBJ_CLAMP, PBJ_GAP_WARN, PBJ_NAME_REQUIRED, PB_BALLS, PB_PHYSICS_VER, PB_FLIP_LEN
	};
	if (i >= 32 && i < 52) return s_aPhysRange[i - 32];
	if (i >= 52 && i < 64) return s_aConst2[i - 52];
	return (i >= 0 && i < 32) ? s_aConst[i] : 0;
}

/* ------------------------------------------------------------------------- */
/* 盤（形・JSON）															 */
/* ------------------------------------------------------------------------- */
/* 既定の盤にする（名前などは空） */
void pbl_default(void)
{
	Init ();
	s_Shape.SetLabSample ();
	s_Meta = PinballBoardMeta ();
}

/* 入力欄の JSON を今の盤にする。nFlags は PBJ_*（編集中は PBJ_CLAMP|PBJ_GAP_WARN）。成功＝1（出力欄に警告）・失敗＝0（出力欄に理由。盤は変わらない） */
int pbl_load(int nLen, int nFlags)
{
	PinballShape S;
	PinballBoardMeta M;

	Init ();
	if (!Parse (nLen, nFlags, &S, &M)) return 0;
	s_Shape = S;
	s_Meta = M;
	return 1;
}

/* 入力欄の JSON の検査だけ（今の盤は変えない）。戻り値・出力欄は pbl_load と同じ。提案前の厳密な検査（nFlags=PBJ_NAME_REQUIRED）に使う */
int pbl_check(int nLen, int nFlags)
{
	PinballShape S;
	PinballBoardMeta M;

	Init ();
	return Parse (nLen, nFlags, &S, &M);
}

/* 今の盤を JSON にして出力欄へ（範囲に丸めた形）。成功＝1・失敗＝0（名前が使えない時など。出力欄に理由） */
int pbl_to_json(void)
{
	std::string strOut, strErr;

	Init ();
	if (!PinballBoardToJson (s_Shape, s_Meta, &strOut, &strErr)) {
		PutOut (strErr);
		return 0;
	}
	PutOut (strOut);
	return 1;
}

/* すき間の検査（今の盤）。出力欄に 34 バイト：バンパー 16・ターゲット 12・狙い的 2・ランプの出口 2・スリングショット 2（1=狭い・赤く描く。配列の番号は JSON の並びと同じ。ロールオーバーは検査しない）。
   戻り値は狭い部品の数。出力欄の長さ（pbl_msg_len）は 34（版 9 まで 32） */
int pbl_gap(void)
{
	PinballGapResult R;
	PinballShape S;
	int i, k = 0;

	Init ();
	S = s_Shape;
	S.Clamp ();
	PinballGapCheck (S, &R);
	for (i = 0; i < PB_SHAPE_BUMPERS_MAX; i ++) s_aOut[k ++] = (char)(R.abBumper[PbBumperSlot (i)] ? 1 : 0);
	for (i = 0; i < PB_SHAPE_TARGETS_MAX; i ++) s_aOut[k ++] = (char)(R.abTarget[i] ? 1 : 0);
	for (i = 0; i < PB_SHAPE_AIMS; i ++) s_aOut[k ++] = (char)(R.abAim[i] ? 1 : 0);
	for (i = 0; i < PB_SHAPE_RAMPS; i ++) s_aOut[k ++] = (char)(R.abRampOut[i] ? 1 : 0);
	for (i = 0; i < PB_SHAPE_SLINGS; i ++) s_aOut[k ++] = (char)(R.abSling[i] ? 1 : 0);
	s_aOut[k] = 0;
	s_nMsgLen = k;
	return R.nBad;
}

/* 当たった印（nFlash）のビット番号（nKind 0=バンパー 1=ターゲット 2=狙い的 3=ランプの入口）。バンパー・ターゲットの i は JSON の並びの番号。
   nKind 4=ロールオーバー・5=スリングショットは、別の欄（PBL_S_FLASH2）のビット番号（PB_FLASH2_*） */
int pbl_flash_bit(int nKind, int i)
{
	switch (nKind) {
	case 4:	return PB_FLASH2_ROLL0 + i;
	case 5:	return PB_FLASH2_SLING0 + i;
	case 0:	return PbFlashBumper (PbBumperSlot (i));
	case 1:	return PbFlashTarget (i);
	case 2:	return PB_BUMPERS + PB_TARGETS + i;
	default:return PB_FLASH_RAMP0 + i;
	}
}
/* 倒れた印（nTargetMask）のビット番号（nKind 1=ターゲット 2=狙い的） */
int pbl_mask_bit(int nKind, int i)
{
	return (nKind == 2) ? PB_TARGETS + i : PbTargetSlot (i);
}

/* ------------------------------------------------------------------------- */
/* 試し打ち																	 */
/* ------------------------------------------------------------------------- */
/* 今の盤で始める（球数 3・ボールセーブなど台の設定は既定）。打ち出しレーンで球が待つ */
void pbl_start(void)
{
	PinballShape S;

	Init ();
	S = s_Shape;
	S.Clamp ();
	S.NormalizeUnused ();
	s_Game.Start (NULL, &S);
	s_nPrevDown = 0; s_nChargeSteps = 0; s_dwFlashAcc = 0; s_dwFlash2Acc = 0; s_nEvAcc = 0;
	s_nDrains = 0; s_nSaves = 0; s_nLaunches = 0; s_nBonusNo = 0;
}

/* 1 ステップ（1/120 秒）進める。入力のビット：1=左フリッパー 2=右フリッパー 4=↓（打ち出し。押している間溜めて、離すと打ち出す）。
   起きた出来事（PB_EV_*）のビットを返す */
int pbl_step(int nInput)
{
	int nEv, bDown = (nInput & 4) ? 1 : 0;

	Init ();
	s_Game.SetFlipper (0, nInput & 1);
	s_Game.SetFlipper (1, nInput & 2);
	if (s_Game.nPhase == PB_PHASE_READY) {
		if (bDown) {
			s_nChargeSteps ++;
		} else if (s_nPrevDown) {		/* 離した：溜めた時間（ステップ数から）で打ち出す */
			if (s_Game.Launch (s_nChargeSteps * 1000 / PB_STEP_HZ)) s_nLaunches ++;
			s_nChargeSteps = 0;
		}
	} else {
		s_nChargeSteps = 0;
	}
	s_nPrevDown = bDown;
	nEv = s_Game.Step ();
	s_dwFlashAcc |= s_Game.nFlash;
	s_Game.nFlash = 0;
	s_dwFlash2Acc |= s_Game.nFlash2;
	s_Game.nFlash2 = 0;
	s_nEvAcc |= nEv;
	if (nEv & PB_EV_DRAIN) s_nDrains ++;
	if (nEv & PB_EV_SAVE) s_nSaves ++;
	if (nEv & PB_EV_BALLBONUS) s_nBonusNo ++;
	return nEv;
}

/* 状態の配列（PBL_S_COUNT 個の int32）。当たった印（PBL_S_FLASH）と出来事（PBL_S_EVENTS）は、読むと 0 に戻る */
const int *pbl_state(void)
{
	const PinballGame &g = s_Game;
	int nLx, nLy, nRx, nRy;

	Init ();
	PinballFlipperTip (g.Tbl, 0, g.nAngL, &nLx, &nLy);
	PinballFlipperTip (g.Tbl, 1, g.nAngR, &nRx, &nRy);
	s_aState[PBL_S_PHASE] = g.nPhase;
	s_aState[PBL_S_BALL_X] = g.nX;
	s_aState[PBL_S_BALL_Y] = g.nY;
	s_aState[PBL_S_VX] = g.nVx;
	s_aState[PBL_S_VY] = g.nVy;
	s_aState[PBL_S_ANG_L] = g.nAngL;
	s_aState[PBL_S_ANG_R] = g.nAngR;
	s_aState[PBL_S_HOLD_L] = g.bHoldL;
	s_aState[PBL_S_HOLD_R] = g.bHoldR;
	s_aState[PBL_S_TARGET_MASK] = (int)g.nTargetMask;
	s_aState[PBL_S_FLASH] = (int)s_dwFlashAcc;
	s_aState[PBL_S_SCORE] = (int)g.dwScore;
	s_aState[PBL_S_BALLS_LEFT] = g.nBallsLeft;
	s_aState[PBL_S_BALLS_TOTAL] = g.Cfg.nBalls;
	s_aState[PBL_S_BALL_NO] = (g.nPhase == PB_PHASE_OVER) ? g.Cfg.nBalls : g.Cfg.nBalls - g.nBallsLeft + 1;
	s_aState[PBL_S_DRAINS] = s_nDrains;
	s_aState[PBL_S_SAVES] = s_nSaves;
	s_aState[PBL_S_COMBO] = g.nCombo;
	s_aState[PBL_S_RAMP] = g.nRamp;
	s_aState[PBL_S_RAMP_NO] = g.nRampNo;
	s_aState[PBL_S_STEP] = (int)g.dwStep;
	s_aState[PBL_S_EVENTS] = s_nEvAcc;
	s_aState[PBL_S_CHARGE_PCT] = ChargePct ();
	s_aState[PBL_S_LAUNCHES] = s_nLaunches;
	s_aState[PBL_S_TIP_LX] = nLx; s_aState[PBL_S_TIP_LY] = nLy;
	s_aState[PBL_S_TIP_RX] = nRx; s_aState[PBL_S_TIP_RY] = nRy;
	s_aState[PBL_S_SAVE_STEPS] = g.nSaveSteps;
	s_aState[PBL_S_COMBO_PCT] = PbComboMulPct (g.nCombo);
	s_aState[PBL_S_BALL_HITS] = g.nBallHits;
	s_aState[PBL_S_BONUS] = g.nLastBonus;
	s_aState[PBL_S_BONUS_NO] = s_nBonusNo;
	s_aState[PBL_S_FLASH2] = (int)s_dwFlash2Acc;
	s_aState[PBL_S_ROLL_MASK] = (int)g.nRollMask;
	s_aState[PBL_S_ROLL_LEVEL] = g.nRollLevel;
	s_aState[PBL_S_SKILL_LANE] = (g.nPhase == PB_PHASE_PLAY) ? (g.bSkillOk ? g.nSkillLane : -1) : (g.nPhase == PB_PHASE_READY) ? g.SkillLaneNext () : -1;
	s_aState[PBL_S_SKILL_OK] = (g.nPhase == PB_PHASE_PLAY) ? g.bSkillOk : (g.nPhase == PB_PHASE_READY && g.SkillLaneNext () >= 0 && !g.bSkillGot) ? 1 : 0;
	s_aState[PBL_S_ROLL_MUL] = PbRollLevelMul (g.nRollLevel);
	s_dwFlashAcc = 0;
	s_dwFlash2Acc = 0;
	s_nEvAcc = 0;
	return s_aState;
}
int pbl_state_len(void) { return PBL_S_COUNT; }

/* 固定の形（壁・アーチ・軸・レーンなど）の配列（固定小数点）。試し打ちの絵を描く用。並びは s_aGeom の上のコメントのとおり。長さは pbl_geom_len */
const int *pbl_geom(void)
{
	PinballShape S = s_Shape;
	int i, k = 1, n = 0;

	Init ();
	S.Clamp ();
	const PinballTable T (&S);
	for (i = 0; i < T.nSeg; i ++) {
		if (T.aSeg[i].nTarget >= 0) continue;		/* ターゲット・狙い的は盤の JSON から描く */
		s_aGeom[k ++] = T.aSeg[i].x1; s_aGeom[k ++] = T.aSeg[i].y1; s_aGeom[k ++] = T.aSeg[i].x2; s_aGeom[k ++] = T.aSeg[i].y2;
		n ++;
	}
	s_aGeom[0] = n;
	s_aGeom[k ++] = T.nArchCx; s_aGeom[k ++] = T.nArchCy; s_aGeom[k ++] = T.nArchR;
	s_aGeom[k ++] = T.nPivotLx; s_aGeom[k ++] = T.nPivotRx; s_aGeom[k ++] = T.nPivotY;
	s_aGeom[k ++] = T.nLaneL;
	s_aGeom[k ++] = T.nStartX; s_aGeom[k ++] = T.nStartY;
	s_aGeom[k ++] = T.nDrainY;
	s_aGeom[k ++] = T.nLaunchMax;
	s_nGeomLen = k;
	return s_aGeom;
}
int pbl_geom_len(void) { return s_nGeomLen; }

} /* extern "C" */
