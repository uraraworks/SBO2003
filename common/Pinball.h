/* ========================================================================= */
/* ファイル名：	Pinball.h													 */
/* 概要：		ピンボール（縦長の台1つ）の物理・ゲーム進行ロジック				 */
/*				サーバー・クライアント共通。STL（string.h）だけに依存し、通信・時計を知らない。 */
/*				整数の固定小数点だけで計算する（浮動小数点は使わない）ので、		 */
/*				同じ入力からは必ず同じ結果になる（サーバーが正、クライアントは先読み用）。	 */
/*				単体テスト: tests/server/pinball_test.cpp						 */
/* 日付：		2026/11/26													 */
/* ========================================================================= */
/*
 * 単位：位置・長さは 1/256 ドット（PB_FP）。速度は「1 ステップあたりの 1/256 ドット」。
 *       時間は固定ステップ 1/120 秒（PB_STEP_HZ）。Update に経過ミリ秒を渡すと、その分だけステップを回す。
 * 台の形（設計は 160×224 の座標。PB_W・PB_H を変えると配置が比例して伸び縮みする）：
 *   左右の壁・上部のアーチ（円の内側）・左右の下の斜め壁（フリッパー溝）・左右フリッパー（回る線分）・
 *   中央下の穴（落ちると球が減る）・右端の打ち出しレーン（プランジャー）・バンパー 3 個・ターゲット 3 個。
 * 衝突：ボール（円）対 壁（線分）・アーチ（内側の円）・バンパー（円）・ターゲット（線分）・フリッパー（回る線分＋太さ）。
 *       1 ステップの移動が小さくなるようにステップをさらに分けて（サブステップ）調べるので、すり抜けない。
 * 台ごとの違い：バンパー・ターゲットの配置・個数（バンパー最大 PB_BUMPERS_MAX・ターゲット最大 PB_TARGETS_MAX）と物理（重力・反発・フリッパーの強さ・打ち出しの倍率）は PinballShape（既定は上の定数）。
 *       PinballTable(&形) で台を作り、PinballGame::Start(&設定, &形) で渡す。サーバー・クライアント・テストが同じ形で作る。
 * 通信するもの：ボール位置・速度・フリッパーの角度（段階）・ターゲットの倒れた印・得点・残り球・状態。
 */

#pragma once

#include <string.h>
#include <stdlib.h>

/* ========================================================================= */
/* 調整しやすい定数															 */
/* ========================================================================= */
#define PB_W				(160)		/* 盤の幅(ドット)。落ち物の 10×14 ブロック(16 ドット)と同じ場所取り */
#define PB_VIEW_H			(224)		/* 見える窓の高さ(ドット)。マップ上の場所取り（160×224）はこれ。盤が縦に長くても変わらない */
#ifndef PB_H
#define PB_H				(448)		/* 盤全体の高さ(ドット)。PB_VIEW_H 以上なら何でもよい（既定は 2 画面分）。物理は盤全体で動き、窓がボールを追って上下に動く */
#endif
#define PB_YOFS				(PB_H - PB_VIEW_H)	/* 窓 1 つ分の下の部分（フリッパー・穴・レーン）を盤の下端に置くための下げ幅(ドット) */
#define PB_UPPER			(PB_YOFS >= 120)	/* 盤が十分に高い時だけ、上側・中ほどのバンパー・ターゲットを足す */
#define PB_DESIGN_W			(160)		/* 配置を決めた時の幅（PB_W がこれと違うと配置を比例させる） */
#define PB_FP				(256)		/* 1 ドット＝256 */
#define PB_STEP_HZ			(120)		/* 固定ステップ（1 秒あたり） */
#define PB_MAX_CATCHUP		(60)		/* 1 回の Update で回すステップの上限（これを超える遅れは捨てる） */
#define PB_BALLS			(3)			/* 球数の既定（台ごとの設定は SUBGAME_PINBALLINFO。PinballConfig） */
#define PB_BALL_R			(5 * PB_FP)	/* ボールの半径（4 から 5 へ。見た目の小ささを直した） */
#define PB_GRAVITY			(5)			/* 重力（1 ステップあたり、下向き） */
#define PB_VMAX				(900)		/* ボールの速さの上限（1 ステップあたり。約 420 ドット/秒） */
#define PB_VMAX_LANE		(1700)		/* 打ち出しレーンの中だけの上限（盤が高いと、上のアーチまで届く強い打ち出しが要る） */
#define PB_REST_V			(14)		/* これより小さい面に垂直な速さは跳ね返さずに止める（がたつき防止） */
#define PB_E_WALL			(150)		/* 壁の反発（/256） */
#define PB_E_ARCH			(90)		/* アーチの反発（/256。ここは小さくして、沿って回りやすくする） */
#define PB_E_TARGET			(150)
#define PB_E_FLIPPER		(110)
#define PB_BUMPER_R			(9 * PB_FP)	/* バンパーの半径 */
#define PB_BUMPER_KICK		(640)		/* バンパーが返す速さの下限 */
#define PB_TARGET_R			(2 * PB_FP)	/* ターゲット（線分）の太さの半分 */
#define PB_FLIP_LEN			(28)		/* フリッパーの長さ(ドット) */
#define PB_FLIP_R			(3 * PB_FP)	/* フリッパーの太さの半分 */
#define PB_FLIP_STEPS		(12)		/* フリッパーの角度の段階数（休み位置 0 から上がり切り PB_FLIP_STEPS まで。通信・描画・盤工房はこの段階で角度を扱う）。版 8 から、動く速さは下の PB_FLIP_UP・PB_FLIP_DOWN で決める（段階の数え方は変えていない） */
#define PB_FLIP_DEG			(5)			/* 1 段階の角度(度)。sin の表が 5 度刻みなので 5 の倍数 */
#define PB_FLIP_UP			(2)			/* 上げる時、1 ステップに進む段階数（版 8。2＝10 度/ステップ。休み位置から上がり切るまで PB_FLIP_STEPS/PB_FLIP_UP＝6 ステップ＝約 50 ms。版 7 までは 1 で、12 ステップ＝約 0.1 秒かかって「反応が重い」と感じられた） */
#define PB_FLIP_DOWN		(1)			/* 下ろす時、1 ステップに進む段階数（版 8。1＝5 度/ステップで 12 ステップ＝約 0.1 秒。上げるより少しゆっくり下ろして、球が当たった時の暴れ（面が球を叩く）を抑える） */
#define PB_FLIP_REST_DEG	(30)		/* 休み位置の角度（水平から下向き。上がり切ると逆に同じだけ上向き） */
#define PB_LAUNCH_MIN		(350)		/* 打ち出しの強さ（1 ステップあたりの速さ）の最小。最大は盤の高さから決まる（PinballTable::nLaunchMax） */
#define PB_LAUNCH_REACH		(17)		/* 打ち出しの最大の強さ＝レーンの床からアーチまで届くのに要る強さの PB_LAUNCH_REACH/10 倍（二乗の比。1.7 倍） */
#define PB_CHARGE_MS		(1000)		/* ↓を押してこの時間で最大の強さ（それ以上は上限） */
#define PB_SAVE_MS			(8000)		/* 既定：球を打ち出してからこの間は、穴に落ちても同じ球（ボールセーブ。1 球につき 1 回） */
#define PB_COMBO_MS			(2000)		/* 既定：この間に続けてヒットするとコンボ */
#define PB_COMBO_DEN		(4)			/* コンボの倍率：コンボが 1 つ増えるごとに素点の 1/PB_COMBO_DEN を足す（＝ +0.25。版 8） */
#define PB_COMBO_UP_MAX		(4)			/* 足す回数の上限（コンボ 5 以上で ×(1+4/4)＝×2.0。ターゲット全部のボーナスなど固定の得点には掛けない） */
#define PB_BALL_BONUS_PER	(10)		/* 球ごとのボーナス：その球の間に部品へ当てた回数 1 回あたりの点（版 8。ボールセーブで助かった落下には出ない） */
#define PB_BALL_BONUS_MAX	(500)		/* 球ごとのボーナスの上限 */
#define PB_SCORE_BUMPER		(100)		/* 既定：バンパーの得点 */
#define PB_SCORE_TARGET		(300)		/* 既定：ターゲットの得点 */
#define PB_SCORE_BONUS		(1000)		/* 既定：ターゲットを全部倒した時のボーナス */
#define PB_BALLS_MAX		(9)			/* 球数の上限（帯に並べて描ける数） */
#define PB_PHYSICS_VER		(9)			/* 物理の版（リプレイの互換用。版 9：ロールオーバー・スキルショット・スリングショットを足し、倍率が AddHit の得点に掛かるようになった。部品の無い盤の動き・得点は版 8 と同じだが、リプレイは版を見て再生しない）。ボールの動き・得点・出来事の出方が変わる変更（Step・Launch・衝突・定数の既定値など）をしたら必ず 1 上げる。録画した時の版と違うリプレイは再生しない（PinballReplay.h） */
#define PB_CFG_MS_MAX		(60000)		/* ボールセーブ・コンボの時間の上限(ミリ秒) */
#define PB_CFG_SCORE_MAX	(60000)		/* 得点の設定の上限 */
#define PB_STALL_MS			(5000)		/* 球がほとんど動かないままこの時間たつと、軽く弾いて救う（フリッパーを押している間の、盤の下側の球は数えない。版 7） */
#define PB_STALL_VX			(160)		/* 止まった球を救う弾きの横の速さ（盤の真ん中へ向かう向き。上向きは -320 固定。版 7 で dwStep の偶奇をやめた） */
#define PB_FLIP_FRIC		(1)			/* フリッパーの面の摩擦：当たるたびに、面に沿った相対速度をこの値/256（約 2.3 ％）だけ減らす。版 7。Reflect は面に沿った速度を一切減らさないので、これが無いと球が氷のように滑る */
#define PB_FLIP_FRIC_MAXS	(64)		/* 摩擦は、面そのものの速さがこれ未満（休んでいる・上げて止まっているフリッパー）の時だけ。振っている最中の打ち返し（ランプ・狙い的を狙う打ち方）の物理は変えない */
#define PB_TRAP_MS			(8000)		/* 球の動いた範囲の縦か横のどちらかが PB_TRAP_BOX 未満のまま、フリッパーで打ち返されもせずこの時間たつと「はまり」とみて、決まった向きに弾いて抜けさせる */
#define PB_TRAP_BOX			(40 * PB_FP)	/* はまりとみる範囲（球が通った外接四角の縦か横がこれ未満。横に長く往復していても、高さがこれ未満なら止まり扱い。縦も同じ） */
#define PB_TRAP_VX			(240)		/* はまりを抜けさせる弾きの横の速さ（盤の真ん中へ向かう向き。1 ステップあたり） */
#define PB_TRAP_VY			(520)		/* 同じく上向きの速さ */
#define PB_TARGETS			(PB_UPPER ? 6 : 3)	/* 0〜2 が下側、3〜5 が上側（倒すとボーナスの的。倒れると通り抜けられる） */
#define PB_AIMS				(PB_UPPER ? 2 : 0)	/* 狙い的（フリッパーから狙って、バンパーを通らずに当てる中段の的）。0 が左・1 が右。当てると倒れて通り抜けられ、フリッパーで打ち返すたびに起き上がる（ボーナスには数えない）。盤が低い時は無し */
#define PB_TARGET_ALL		((1u << PB_TARGETS) - 1)	/* nTargetMask のうち、ボーナスに数えるターゲットのビット（狙い的はこの上のビット） */
#define PB_AIM_SCORE_MUL	(2)			/* 狙い的の得点＝ターゲットの得点の何倍（狙って当てたぶん高め。既定 300×2＝600） */
#define PB_RAMPS			(PB_UPPER ? 2 : 0)	/* ランプ（壁ぎわの入口に入った球を、決まった時間のあと盤の中ほどの出口から決まった速さで出す仕掛け）。0 が左・1 が右。盤が低い時は無し */
#define PB_RAMP_STEPS		(40)		/* ランプの中にいるステップ数（40 ステップ＝約 0.33 秒。127 以下。通信は 7 ビットで送る） */
#define PB_RAMP_IN_R		(PB_BALL_R)	/* 入口に入る範囲：球の中心が入口の横線から縦にこの距離（球の半径）以内で、横は線の両端の間 */
#define PB_RAMP_SCORE_NUM	(5)			/* ランプの得点＝ターゲットの得点の 5/3 倍（既定 300×5/3＝500） */
#define PB_RAMP_SCORE_DEN	(3)
/* ロールオーバー・スキルショット・スリングショット（版 9。足せる部品で、既定の盤には無い＝0 本・0 個） */
#define PB_ROLLS_MAX		(3)			/* ロールオーバーのレーンの最大本数 */
#define PB_SLINGS_MAX		(2)			/* スリングショットの最大数（左右） */
#define PB_ROLL_SCORE		(50)		/* ロールオーバーのレーンが点灯した時の得点（固定。コンボ・倍率は掛けない） */
#define PB_ROLL_MULT_MAX	(3)			/* ロールオーバーで上がる倍率の上限（×1→×2→×3。全部のレーンが点灯するたびに 1 段上がり、その球の間だけ有効） */
#define PB_SKILL_BONUS		(1000)		/* スキルショットのボーナス（固定。打ち出した後、最初に「光るレーン」を通り抜け、それまでに他の部品に当たっていない時。1 球 1 回） */
#define PB_SLING_KICK		(640)		/* スリングショットが返す速さの下限（バンパーの PB_BUMPER_KICK と同じ。面の法線方向に弾く） */
#define PB_SLING_SCORE		(10)		/* スリングショットの得点（素点。コンボ・倍率が掛かる） */
#define PB_SLING_R			(3 * PB_FP)	/* スリングショット（線分）の太さの半分 */
#define PB_BUMPERS			(PB_UPPER ? 9 : 4)	/* 0〜2 が下側、3〜5 が上側（アーチの下）、6・7 が中ほど。最後の 1 つ（8。盤が低い時は 3）はフリッパーの上の真ん中（真ん中へ真っすぐ落ちるのを横へ散らす） */
/* 部品の個数を台ごとに変えられる（PinballShape::nBumpers・nTargets。保存・通信・リプレイは docs/pinball.md の「部品の個数」）。
   上の PB_BUMPERS・PB_TARGETS は「既定の個数」（変えない台はこの個数で、今までと完全に同じ動き）。ここから足した分は、番号・印のビットを既定の分の後ろに並べる（既定の個数の台の通信・描画の並びは変わらない） */
#define PB_BUMPERS_MAX		(PB_UPPER ? 16 : 11)	/* バンパーの個数の上限（盤が低い時は、配列の 0〜2・8〜15 の 11 個まで） */
#define PB_TARGETS_MAX		(12)		/* ターゲットの個数の上限 */
#define PB_FLASH_BITS_ALL	(PB_FLASH_BITS + (PB_BUMPERS_MAX - PB_BUMPERS) + (PB_TARGETS_MAX - PB_TARGETS))	/* 足せる部品も含めた、当たった印の全ビット数（盤が高い時は 32） */
#define PB_TRIG				(1024)		/* sin/cos の表の 1.0 */
#define PB_NORM				(1024)		/* 法線ベクトルの 1.0 */

/* ゲームの状態 */
enum {
	PB_PHASE_READY = 0,		/* 球が打ち出しレーンで待っている */
	PB_PHASE_PLAY,			/* 球が動いている */
	PB_PHASE_WAIT,			/* （先読み用）穴に落ちた。サーバーの返事を待つ */
	PB_PHASE_OVER,			/* 終了 */
};
/* Update / Step が返す出来事のビット */
#define PB_EV_BUMPER		(0x001)		/* バンパーに当たった */
#define PB_EV_TARGET		(0x002)		/* ターゲットを倒した */
#define PB_EV_BONUS			(0x004)		/* ターゲットを全部倒した（ターゲット復活） */
#define PB_EV_DRAIN			(0x008)		/* 穴に落ちた（球が減った。ボールセーブなら同じ球に戻った） */
#define PB_EV_SAVE			(0x010)		/* ボールセーブで同じ球に戻った */
#define PB_EV_NEXT			(0x020)		/* 次の球が打ち出しレーンに来た */
#define PB_EV_OVER			(0x040)		/* 3 球目が落ちて終了 */
#define PB_EV_LAUNCH		(0x080)		/* 打ち出した */
#define PB_EV_FLIPHIT		(0x100)		/* フリッパーで打ち返した */
#define PB_EV_WALL			(0x200)		/* 壁・アーチに当たった */
#define PB_EV_STALL			(0x400)		/* 動かない球を救った */
#define PB_EV_RAMP			(0x800)		/* ランプの入口に入った（出口から出る時は返さない） */
#define PB_EV_ROLL			(0x2000)	/* ロールオーバーのレーンが新しく点灯した（版 9） */
#define PB_EV_SKILL			(0x4000)	/* スキルショットが決まった（版 9。点は PB_SKILL_BONUS） */
#define PB_EV_SLING			(0x8000)	/* スリングショットに当たった（版 9） */
#define PB_EV_BALLBONUS		(0x1000)	/* 球ごとのボーナスが入った（穴に落ちて 1 球が終わった時。ボールセーブで助かった時・ヒット 0 回の時は返さない。点は PinballGame::nLastBonus。版 8） */
/* 当たった印（nFlash）のビット。0〜PB_BUMPERS-1 がバンパー、PB_BUMPERS〜 がターゲット（PB_TARGETS 個）、その次が狙い的（PB_AIMS 個）、その次がランプの入口（PB_RAMPS 個）。
   通信では下位 16 ビットが wFlash、それより上のビットは byHeld の bit3〜（PB_FLASH_HELD_SHIFT）で送る（17 ビット目〜19 ビット目の 3 ビットまで。bit6・7 は下のランプの印） */
#define PB_FLASH_BITS		(PB_BUMPERS + PB_TARGETS + PB_AIMS + PB_RAMPS)	/* 当たった印のビット数 */
#define PB_FLASH_RAMP0		(PB_BUMPERS + PB_TARGETS + PB_AIMS)	/* ランプ 0（左）の入口の印のビット。ランプ k は PB_FLASH_RAMP0 + k */
/* ロールオーバー・スリングショットの印は、32 ビットの nFlash に入りきらないので、別の欄 nFlash2 に入れる（AddHit の nFlashBit が PB_FLASHX 以上ならこちら。ビットは nFlashBit - PB_FLASHX）。
   通信は CMDPARA_PINBALLSHAPE の末尾の byFlash2（足した部品が無ければ 0）。bit0〜2＝ロールオーバー 0〜2（通り抜けた）、bit3〜4＝スリングショット 0〜1（当たった） */
#define PB_FLASHX			(32)
#define PB_FLASH2_ROLL0		(0)
#define PB_FLASH2_SLING0	(3)
#define PB_FLASH_SLING0		(PB_FLASHX + PB_FLASH2_SLING0)
#define PB_FLASH_HELD_SHIFT	(3)			/* 当たった印の 16 ビット目以降は、byHeld のこのビットから順に入れる（byHeld の bit0〜2 は既存の用途。古いクライアントは bit3 以上を読まない） */
/* ランプの中にいる間の通信（CMDPARA_PINBALLSTATE）：byHeld の bit6 が「ランプの中」・bit7 が右のランプ、残りステップ数を sVx に入れて送る（球は止まっているので速度は 0 扱い）。
   状態の構造体は大きさを変えられない（直後の盤の形の位置が変わって古いクライアントが読み違える）ので、使っていないビットと速度の欄を使う。古いクライアントは bit6・7 を読まない */
#define PB_HELD_RAMP		(0x40)		/* byHeld：ランプの中（sVx が残りステップ数） */
#define PB_CHARGE_RAMPOK	(0x80)		/* byCharge の bit7：ランプの入口に入れる球（bRampOk）。溜めている強さは 0〜100 なので bit0〜6 に収まる */
#define PB_HELD_RAMP_R		(0x80)		/* byHeld：ランプの中で、右のランプ（ランプ 1） */
/* 足した部品の印・番号の割り当て（既定の個数までは今までと同じ並び）。
   当たった印（nFlash）：バンパー b は b < PB_BUMPERS なら b、それ以上（足した分）は PB_FLASH_BITS から順に。ターゲット t は t < PB_TARGETS なら PB_BUMPERS + t、足した分は足したバンパーの枠の後ろ。
   倒れた印（nTargetMask・PBSEG::nTarget の番号＝「枠」）：ターゲット t は t < PB_TARGETS なら t、狙い的 a は PB_TARGETS + a、足したターゲットは t + PB_AIMS（狙い的の後ろ）。
   通信（CMDPARA_PINBALLSTATE）には、wFlash・byHeld に入る PB_FLASH_BITS ビットと byTargets の下位 8 ビットまでを今まで通りの場所に入れ、それより上は CMDPARA_PINBALLSHAPE の末尾に付ける（古いクライアントは読まない） */
static inline int PbFlashBumper(int b) { return (b < PB_BUMPERS) ? b : PB_FLASH_BITS + (b - PB_BUMPERS); }
static inline int PbFlashTarget(int t) { return (t < PB_TARGETS) ? PB_BUMPERS + t : PB_FLASH_BITS + (PB_BUMPERS_MAX - PB_BUMPERS) + (t - PB_TARGETS); }
static inline int PbTargetSlot(int t) { return (t < PB_TARGETS) ? t : t + PB_AIMS; }
static inline int PbSlotIsAim(int nSlot) { return (nSlot >= PB_TARGETS && nSlot < PB_TARGETS + PB_AIMS) ? 1 : 0; }
static inline int PbFlashSlot(int nSlot) { return (nSlot < PB_TARGETS + PB_AIMS) ? PB_BUMPERS + nSlot : PbFlashTarget (nSlot - PB_AIMS); }

/* ========================================================================= */
/* 整数の計算																 */
/* ========================================================================= */

/* 整数の平方根（切り捨て） */
static inline unsigned int PbIsqrt(unsigned long long n)
{
	unsigned long long x = 0, bit = 1ULL << 62;

	while (bit > n) {
		bit >>= 2;
	}
	while (bit != 0) {
		if (n >= x + bit) {
			n -= x + bit;
			x = (x >> 1) + bit;
		} else {
			x >>= 1;
		}
		bit >>= 2;
	}
	return (unsigned int)x;
}

/* sin の表（0〜90 度を 5 度刻み。PB_TRIG が 1.0） */
static const short g_asPbSin90[19] = {
	0, 89, 178, 265, 350, 433, 512, 587, 658, 724, 784, 839, 887, 928, 962, 989, 1008, 1020, 1024
};

/* 度（5 の倍数。負も可）の sin。y が下向きの座標でそのまま使える */
static inline int PbSin(int nDeg)
{
	int nSign = 1;

	nDeg %= 360;
	if (nDeg < 0) {
		nDeg += 360;
	}
	if (nDeg >= 180) {
		nSign = -1;
		nDeg -= 180;
	}
	if (nDeg > 90) {
		nDeg = 180 - nDeg;
	}
	return nSign * g_asPbSin90[nDeg / 5];
}
static inline int PbCos(int nDeg)
{
	return PbSin (nDeg + 90);
}

/* 設計座標 → 実際の固定小数点。横は 160 を PB_W に比例させる。縦は盤の上端からのドット数そのまま（盤が高いぶんは PB_YOFS で下側に足す） */
static inline int PbX(int nDesign) { return (int)((long long)nDesign * PB_W * PB_FP / PB_DESIGN_W); }
static inline int PbY(int nDesign) { return nDesign * PB_FP; }

/* フリッパーの向き（段階 a=0 が休み位置）。戻り値は水平から下向きの角度(度)。a が増えると上がる */
static inline int PbFlipDeg(int nAng)
{
	return PB_FLIP_REST_DEG - PB_FLIP_DEG * nAng;
}

static inline int PbClampIPlain(int n, int nMin, int nMax)
{
	return (n < nMin) ? nMin : (n > nMax) ? nMax : n;
}
/* コンボの倍率（版 8）：コンボ数 nCombo（1 から）が 1 つ増えるごとに +1/PB_COMBO_DEN、PB_COMBO_UP_MAX 回で頭打ち（1→×1.0・2→×1.25・3→×1.5・4→×1.75・5 以上→×2.0）。
   サーバー・クライアント（先読み）・盤工房（wasm）が同じ結果になるよう、整数だけで計算する（端数は素点に対して切り捨て） */
static inline int PbComboUp(int nCombo)
{
	int k = nCombo - 1;

	return (k < 0) ? 0 : (k > PB_COMBO_UP_MAX) ? PB_COMBO_UP_MAX : k;
}
static inline int PbComboScore(int nScore, int nCombo)
{
	return nScore + nScore * PbComboUp (nCombo) / PB_COMBO_DEN;
}
/* ロールオーバーの倍率（版 9）：段 nLevel（0〜PB_ROLL_MULT_MAX-1。0＝×1）。当てた時の素点にコンボの倍率を掛けた後の点へ、整数で掛ける */
static inline int PbRollLevelMul(int nLevel)
{
	return 1 + PbClampIPlain (nLevel, 0, PB_ROLL_MULT_MAX - 1);
}
static inline int PbHitScore(int nScore, int nCombo, int nLevel)
{
	return PbComboScore (nScore, nCombo) * PbRollLevelMul (nLevel);
}
/* 倍率の表示用（100＝×1.0。×1.25 は 125） */
static inline int PbComboMulPct(int nCombo)
{
	return 100 + 100 * PbComboUp (nCombo) / PB_COMBO_DEN;
}
/* 球ごとのボーナス（ヒット数から。上限あり） */
static inline int PbBallBonus(int nHits)
{
	int n = (nHits < 0) ? 0 : nHits * PB_BALL_BONUS_PER;

	return (n > PB_BALL_BONUS_MAX) ? PB_BALL_BONUS_MAX : n;
}

/* ========================================================================= */
/* 台の形																	 */
/* ========================================================================= */
typedef struct _PBSEG {
	int		x1, y1, x2, y2;		/* 線分の両端（固定小数点） */
	int		nE;					/* 反発（/256） */
	int		nTarget;			/* -1=ただの壁、0 以上=ターゲットの番号 */
} PBSEG;
typedef struct _PBCIRCLE {
	int		x, y;
} PBCIRCLE;

/* 台の形の寸法（設計座標）。フリッパーの軸は左 (PB_PIVOT_LX, PB_PIVOT_Y)・右 (PB_PIVOT_RX, PB_PIVOT_Y) */
#define PB_WALL_L			(6)			/* 左の壁 */
#define PB_WALL_R			(156)		/* 右の壁（打ち出しレーンの外側） */
#define PB_LANE_L			(141)		/* 打ち出しレーンの仕切り（遊ぶ場所の右の壁） */
#define PB_ARCH_CY			(80)		/* アーチ（半円）の中心の高さ（盤の最上部）。ここより上がアーチ */
#define PB_DIAG_TOP			(172 + PB_YOFS)	/* 下の斜め壁の上の端の高さ（ここから下が盤の下側の 1 画面分） */
#define PB_PIVOT_LX			(38)
#define PB_PIVOT_RX			(109)
#define PB_PIVOT_Y			(200 + PB_YOFS)
#define PB_LANE_FLOOR		(204 + PB_YOFS)	/* 打ち出しレーンの床 */
#define PB_LANE_SEPA_TOP	(84)		/* 仕切りの上の端（盤の上の方まで続く） */
#define PB_SEG_MAX			(24)		/* 壁 8 ＋ ターゲット最大 12 ＋ 狙い的 2 ＝ 22 */

/* ========================================================================= */
/* 台ごとに変えられる盤の形（バンパー・ターゲットの配置と物理）。サブゲーム情報（SUBGAME_PINBALLINFO）から作る	 */
/*   既定値は、これまで定数で決めていた値と同じ（何も設定しなければ今のまま）。範囲外は Clamp が丸める。	 */
/*   壁・斜め壁・アーチ・フリッパーの軸・穴・レーンの形は変えない（定数のまま）。							 */
/*   サーバー・クライアント（先読み）・テストは同じ値から PinballTable を作る（物理が食い違わないように）。	 */
/* ========================================================================= */
#define PB_SHAPE_BUMPERS	(9)			/* 既定の配置を持つバンパーの数（版 6 までの形・通信・保存の配列の長さ。盤が低い時は、0〜2 と最後の 8 だけを使う）。足せる分は PB_SHAPE_BUMPERS_MAX */
#define PB_SHAPE_TARGETS	(6)			/* 既定の配置を持つターゲットの数（盤が低い時は 0〜2 だけ）。足せる分は PB_SHAPE_TARGETS_MAX */
#define PB_SHAPE_BUMPERS_MAX	(16)	/* バンパーの配置の配列の長さ（0〜8 は今までの 9 個。9〜15 は足した分） */
#define PB_SHAPE_TARGETS_MAX	(12)	/* ターゲットの配置の配列の長さ（0〜5 は今までの 6 個。6〜11 は足した分） */
#define PB_SHAPE_AIMS		(2)			/* 配置を持つ狙い的の数（0=左・1=右。盤が低い時は無し） */
#define PB_SHAPE_RAMPS		(2)			/* 配置を持つランプの数（0=左・1=右。盤が低い時は無し） */
#define PB_SHAPE_ROLLS		(PB_ROLLS_MAX)	/* ロールオーバーの配置の配列の長さ（版 9。使う本数は PinballShape::nRolls。既定は 0 本） */
#define PB_SHAPE_SLINGS		(PB_SLINGS_MAX)	/* スリングショットの配置の配列の長さ（版 9。使う数は PinballShape::nSlings。既定は 0 個） */
/* 物理の範囲（最小, 最大）。既定は右の括弧 */
#define PB_SH_GRAVITY_MIN	(1)			/* 重力（1 ステップあたり、下向き）。既定 PB_GRAVITY */
#define PB_SH_GRAVITY_MAX	(20)
#define PB_SH_E_MAX			(300)		/* 反発（/256）の上限。下限は 0。壁・アーチ・ターゲット・バンパー・フリッパーで共通 */
#define PB_SH_KICK_MAX		(1500)		/* バンパーが返す速さの下限の上限。下限は 0 */
#define PB_SH_FLIPPOW_MIN	(25)		/* フリッパーの強さ（％。100=今まで）。フリッパーが球へ伝える面の速さの倍率 */
#define PB_SH_FLIPPOW_MAX	(200)
#define PB_SH_LAUNCH_MIN	(50)		/* 打ち出しの強さの倍率（％。100=今まで）。最大の強さ（nLaunchMax）に掛ける */
#define PB_SH_LAUNCH_MAX	(150)
#define PB_SH_VMAX_MIN		(300)		/* 球の速さの上限（打ち出しレーンの中以外）。既定 PB_VMAX */
#define PB_SH_VMAX_MAX		(1500)
/* 使わない部品（PinballShape::dwOff のビット）。立っているビットの部品は盤に無いものとして扱う（判定しない・絵も描かない）。
   bit 0〜8＝バンパー 0〜8（盤が低い時の最後のバンパーも 8）、bit 9〜14＝ターゲット 0〜5、bit 15〜16＝狙い的 0〜1、bit 17〜18＝ランプ 0〜1。0 なら全部使う（今までと同じ） */
#define PB_OFF_BUMPER0		(0)
#define PB_OFF_TARGET0		(9)
#define PB_OFF_AIM0			(15)
#define PB_OFF_RAMP0		(17)
#define PB_OFF_ROLL0		(19)		/* 版 9：bit 19〜21＝ロールオーバー 0〜2、bit 22〜23＝スリングショット 0〜1（足した部品のビット。その番号の部品が盤にある時だけ有効） */
#define PB_OFF_SLING0		(22)
#define PB_OFF_BITS			(24)		/* 使うビットの数（これより上は丸めて落とす） */
#define PB_SH_RAMPV_MAX		(900)		/* ランプの出口の速さ（横・縦それぞれ -900〜+900。1 ステップあたり。縦の負が上向き） */
/* 配置の範囲（設計座標）。バンパーは円が左の壁・レーンの仕切りをはみ出さない x、ターゲットは線の太さが仕切りをはみ出さない x。
   y は、アーチの上の方〜フリッパーの手前（既定の一番下のバンパー・ターゲットまで）。打ち出しレーンやフリッパーの上に重ならない */
#define PB_SH_BX_MIN		(PB_WALL_L + 9)
#define PB_SH_BX_MAX		(PB_LANE_L - 9)
#define PB_SH_TX_MIN		(PB_WALL_L + 2)
#define PB_SH_TX_MAX		(PB_LANE_L - 2)
#define PB_SH_Y_MIN			(20)
#define PB_SH_Y_MAX			(PB_PIVOT_Y - 36)
#define PB_SH_SY_MAX		(PB_PIVOT_Y - 8)	/* スリングショットの y の上限（フリッパーの上の斜め壁の近くまで置ける） */

static inline int PbClampI(int n, int nMin, int nMax)
{
	return (n < nMin) ? nMin : (n > nMax) ? nMax : n;
}

/* バンパーの「並び」i（0〜個数-1。PinballTable の番号）が使う配列の番号（枠）。盤が高い時は i のまま。盤が低い時は、並びの 3 番目（最後の既定のバンパー）が配列の 8 番、足した分は 9 番〜 */
static inline int PbBumperSlot(int i)
{
	return PB_UPPER ? i : ((i < 3) ? i : (i == 3) ? 8 : i + 5);
}
/* 配列の番号（枠）が並びの何番目か（盤が低い時に使わない枠は -1） */
static inline int PbBumperRank(int nSlot)
{
	return PB_UPPER ? nSlot : ((nSlot < 3) ? nSlot : (nSlot == 8) ? 3 : (nSlot >= 9) ? nSlot - 5 : -1);
}
/* バンパー（並び i）が dwOff の何ビット目か（足した分＝枠が 9 以上には、使わない指定のビットが無いので -1）。盤が低い時の最後の既定のバンパー（3）は、形の 8 番目＝bit 8 */
static inline int PbOffBumperBit(int i)
{
	int nSlot = PbBumperSlot (i);

	return (nSlot < PB_SHAPE_BUMPERS) ? PB_OFF_BUMPER0 + nSlot : -1;
}
/* ターゲット t が dwOff の何ビット目か（足した分 t >= PB_SHAPE_TARGETS は -1） */
static inline int PbOffTargetBit(int t)
{
	return (t < PB_SHAPE_TARGETS) ? PB_OFF_TARGET0 + t : -1;
}
/* この盤に存在する部品のビット（バンパー・ターゲットの個数を渡す。盤が低い時の存在しない部品のビットは、dwOff に立っていても無視する）。引数を省くと既定の個数 */
static inline unsigned int PbOffValidMask(int nBumpers = PB_BUMPERS, int nTargets = PB_TARGETS, int nRolls = 0, int nSlings = 0)
{
	unsigned int m = 0;
	int i;

	for (i = 0; i < nBumpers; i ++) { int b = PbOffBumperBit (i); if (b >= 0) m |= 1u << b; }
	for (i = 0; i < nTargets; i ++) { int b = PbOffTargetBit (i); if (b >= 0) m |= 1u << b; }
	for (i = 0; i < PB_AIMS; i ++) m |= 1u << (PB_OFF_AIM0 + i);
	for (i = 0; i < PB_RAMPS; i ++) m |= 1u << (PB_OFF_RAMP0 + i);
	for (i = 0; i < nRolls && i < PB_SHAPE_ROLLS; i ++) m |= 1u << (PB_OFF_ROLL0 + i);
	for (i = 0; i < nSlings && i < PB_SHAPE_SLINGS; i ++) m |= 1u << (PB_OFF_SLING0 + i);
	return m;
}
/* 既定の配置（枠ごと。足した分の枠 9〜15・6〜11 の既定は、範囲内ならどこでもよい。個数を増やした時の置き場所は呼ぶ側が決める） */
static inline void PbDefaultBumper(int nSlot, int *pnX, int *pnY)
{
	static const int s_anBx[PB_SHAPE_BUMPERS_MAX] = { 58, 100, 79, 58, 100, 79, 34, 124, 74, 40, 118, 58, 100, 79, 34, 124 };
	static const int s_anBy[PB_SHAPE_BUMPERS_MAX] = { 62 + PB_YOFS, 62 + PB_YOFS, 92 + PB_YOFS, 62, 62, 92, (150 + 130 + PB_YOFS) / 2, (150 + 130 + PB_YOFS) / 2, 164 + PB_YOFS,
													120, 120, 140, 140, 100, 150, 150 };

	*pnX = s_anBx[nSlot];
	*pnY = s_anBy[nSlot];
}
static inline void PbDefaultTarget(int t, int *pnX1, int *pnX2, int *pnY)
{
	*pnX1 = 28 + 38 * (t % 3);
	*pnX2 = 44 + 38 * (t % 3);
	*pnY = (t < 3) ? (130 + PB_YOFS) : (t < 6) ? 150 : 110 + 20 * ((t - 6) / 3);
}

/* ロールオーバー（アーチの下の通り抜けの線）・スリングショット（フリッパーの上の斜め壁）の既定の置き場所（枠ごと。既定の盤には無い＝個数 0。盤工房のサンプルの盤が使う） */
static inline void PbDefaultRoll(int i, int *pnX1, int *pnX2, int *pnY)
{
	static const int s_anRx1[PB_SHAPE_ROLLS] = { 40, 73, 106 };

	*pnX1 = s_anRx1[i];
	*pnX2 = s_anRx1[i] + 16;
	*pnY = 40;
}
static inline void PbDefaultSling(int i, int *pnX1, int *pnY1, int *pnX2, int *pnY2)
{
	/* 左右の斜め壁（x=6〜38／141〜109）とほぼ平行に、壁・フリッパーから 18 ドット以上上へ離す（球が詰まらない広さ。すき間の検査 PinballGap.h に通る）。右は盤の遊ぶ場所の真ん中（73.5）での鏡 */
	*pnX1 = (i == 0) ? 23 : 124;
	*pnY1 = 158 + PB_YOFS;
	*pnX2 = (i == 0) ? 46 : 101;
	*pnY2 = 178 + PB_YOFS;
}

struct PinballShape {
	unsigned int	dwOff;			/* 使わない部品のビット（PB_OFF_*。0＝全部使う。「シンプルな台」は (1<<8)|(3<<15)|(3<<17)） */
	int		nGravity;				/* 重力（1〜20。既定 5） */
	int		nEWall;					/* 壁の反発（0〜300 /256。既定 150） */
	int		nEArch;					/* アーチの反発（既定 90） */
	int		nETarget;				/* ターゲットの反発（既定 150） */
	int		nEBumper;				/* バンパーの反発（既定 256） */
	int		nEFlipper;				/* フリッパーの反発（既定 110） */
	int		nBumperKick;			/* バンパーが返す速さの下限（0〜1500。既定 640） */
	int		nFlipPower;				/* フリッパーの強さ（25〜200 ％。既定 100） */
	int		nLaunchPct;				/* 打ち出しの強さの倍率（50〜150 ％。既定 100） */
	int		nVMax;					/* 球の速さの上限（300〜1500。既定 900） */
	int		nBumpers;				/* バンパーの個数（0〜PB_BUMPERS_MAX。既定 PB_BUMPERS＝9。配列の先頭の「並び」の個数ぶんだけ使う。使わない枠は Clamp が既定の値にそろえる）（版 8） */
	int		nTargets;				/* ターゲットの個数（0〜PB_TARGETS_MAX。既定 PB_TARGETS＝6。配列の先頭から個数ぶんだけ使う）（版 8） */
	int		aBumperX[PB_SHAPE_BUMPERS_MAX], aBumperY[PB_SHAPE_BUMPERS_MAX];		/* バンパーの中心（設計座標。y は盤の上端からのドット）。配列の番号は「枠」（PbBumperSlot）。盤が高い時は並びの番号と同じ。0〜8 は今までの 9 個・9〜15 は足した分 */
	int		aTargetX1[PB_SHAPE_TARGETS_MAX], aTargetX2[PB_SHAPE_TARGETS_MAX], aTargetY[PB_SHAPE_TARGETS_MAX];	/* ターゲット（横線）の両端の x と y。0〜5 は今までの 6 個・6〜11 は足した分 */
	int		aAimX1[PB_SHAPE_AIMS], aAimX2[PB_SHAPE_AIMS], aAimY[PB_SHAPE_AIMS];	/* 狙い的（横線）の両端の x と y（版 5） */
	int		aRampX1[PB_SHAPE_RAMPS], aRampX2[PB_SHAPE_RAMPS], aRampY[PB_SHAPE_RAMPS];	/* ランプの入口（横線）の両端の x と y（版 6） */
	int		aRampOx[PB_SHAPE_RAMPS], aRampOy[PB_SHAPE_RAMPS];			/* ランプの出口（球が出る点。設計座標）（版 6） */
	int		aRampVx[PB_SHAPE_RAMPS], aRampVy[PB_SHAPE_RAMPS];			/* 出口から出る球の速度（1 ステップあたりの 1/256 ドット。縦の負が上向き）（版 6） */
	int		nRolls;					/* ロールオーバーの本数（0〜PB_ROLLS_MAX。既定 0＝無し。配列の先頭から本数ぶんだけ使う）（版 9） */
	int		nSlings;				/* スリングショットの数（0〜PB_SLINGS_MAX。既定 0＝無し）（版 9） */
	int		aRollX1[PB_SHAPE_ROLLS], aRollX2[PB_SHAPE_ROLLS], aRollY[PB_SHAPE_ROLLS];	/* ロールオーバー（横線。球が通り抜けたかだけ見る）の両端の x と y（版 9） */
	int		aSlingX1[PB_SHAPE_SLINGS], aSlingY1[PB_SHAPE_SLINGS], aSlingX2[PB_SHAPE_SLINGS], aSlingY2[PB_SHAPE_SLINGS];	/* スリングショット（線分）の両端（版 9） */

	void SetDefault(void)
	{
		int i;

		dwOff = 0;
		nRolls = 0;
		nSlings = 0;
		for (i = 0; i < PB_SHAPE_ROLLS; i ++) PbDefaultRoll (i, &aRollX1[i], &aRollX2[i], &aRollY[i]);
		for (i = 0; i < PB_SHAPE_SLINGS; i ++) PbDefaultSling (i, &aSlingX1[i], &aSlingY1[i], &aSlingX2[i], &aSlingY2[i]);
		nBumpers = PB_BUMPERS;
		nTargets = PB_TARGETS;
		nGravity = PB_GRAVITY;
		nEWall = PB_E_WALL;
		nEArch = PB_E_ARCH;
		nETarget = PB_E_TARGET;
		nEBumper = 256;
		nEFlipper = PB_E_FLIPPER;
		nBumperKick = PB_BUMPER_KICK;
		nFlipPower = 100;
		nLaunchPct = 100;
		nVMax = PB_VMAX;
		/* バンパー 0〜2 が下側・3〜5 が上側（アーチの下）・6・7 が中ほど・8 がフリッパーの上の真ん中 */
		for (i = 0; i < PB_SHAPE_BUMPERS_MAX; i ++) {
			PbDefaultBumper (i, &aBumperX[i], &aBumperY[i]);
		}
		/* ターゲット 0〜2 が下側・3〜5 が上側（6〜 は足した分の既定の置き場所） */
		for (i = 0; i < PB_SHAPE_TARGETS_MAX; i ++) {
			PbDefaultTarget (i, &aTargetX1[i], &aTargetX2[i], &aTargetY[i]);
		}
		/* 狙い的 0=左・1=右（ランプの出口の真上。「狙い的の置き場所」は docs/pinball.md） */
		for (i = 0; i < PB_SHAPE_AIMS; i ++) {
			aAimX1[i] = (i == 0) ? 30 : 90;
			aAimX2[i] = (i == 0) ? 70 : 127;		/* 右はレーンの仕切り（x=141）との間をボールの直径より広く空ける（挟まらない）ため、鏡の 130 より 3 狭い */
			aAimY[i] = 224;
		}
		/* ランプ 0=左・1=右（入口は壁ぎわ、出口は盤の中ほど。左右は鏡。「ランプ」は docs/pinball.md） */
		for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
			aRampX1[i] = (i == 0) ? 8 : 94;
			aRampX2[i] = (i == 0) ? 53 : 139;		/* 右は 147-左（盤の遊ぶ場所の真ん中 73.5 での鏡）。右端はレーンの仕切りの手前（PB_SH_TX_MAX）まで */
			aRampY[i] = 330;
			aRampOx[i] = (i == 0) ? 50 : 110;
			aRampOy[i] = 250;
			aRampVx[i] = (i == 0) ? 60 : -60;
			aRampVy[i] = -420;
		}
	}
	/* 範囲に丸める（外から来た値・保存データを、そのまま使っても壊れないように）。x・y の範囲は PB_SH_BX_MIN〜PB_SH_Y_MAX */
	void Clamp(void)
	{
		int i;

		nBumpers = PbClampI (nBumpers, 0, PB_BUMPERS_MAX);
		nTargets = PbClampI (nTargets, 0, PB_TARGETS_MAX);
		nRolls = PbClampI (nRolls, 0, PB_ROLLS_MAX);
		nSlings = PbClampI (nSlings, 0, PB_SLINGS_MAX);
		dwOff &= PbOffValidMask (nBumpers, nTargets, nRolls, nSlings);		/* 範囲外のビット・この盤に無い部品のビットは落とす */
		nGravity = PbClampI (nGravity, PB_SH_GRAVITY_MIN, PB_SH_GRAVITY_MAX);
		nEWall = PbClampI (nEWall, 0, PB_SH_E_MAX);
		nEArch = PbClampI (nEArch, 0, PB_SH_E_MAX);
		nETarget = PbClampI (nETarget, 0, PB_SH_E_MAX);
		nEBumper = PbClampI (nEBumper, 0, PB_SH_E_MAX);
		nEFlipper = PbClampI (nEFlipper, 0, PB_SH_E_MAX);
		nBumperKick = PbClampI (nBumperKick, 0, PB_SH_KICK_MAX);
		nFlipPower = PbClampI (nFlipPower, PB_SH_FLIPPOW_MIN, PB_SH_FLIPPOW_MAX);
		nLaunchPct = PbClampI (nLaunchPct, PB_SH_LAUNCH_MIN, PB_SH_LAUNCH_MAX);
		nVMax = PbClampI (nVMax, PB_SH_VMAX_MIN, PB_SH_VMAX_MAX);
		for (i = 0; i < PB_SHAPE_BUMPERS_MAX; i ++) {		/* 個数の外の枠も範囲に丸める（値は使わない。そろえるのは NormalizeUnused） */
			aBumperX[i] = PbClampI (aBumperX[i], PB_SH_BX_MIN, PB_SH_BX_MAX);
			aBumperY[i] = PbClampI (aBumperY[i], PB_SH_Y_MIN, PB_SH_Y_MAX);
		}
		for (i = 0; i < PB_SHAPE_TARGETS_MAX; i ++) {
			aTargetX1[i] = PbClampI (aTargetX1[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			aTargetX2[i] = PbClampI (aTargetX2[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			if (aTargetX1[i] > aTargetX2[i]) {
				int nTmp = aTargetX1[i]; aTargetX1[i] = aTargetX2[i]; aTargetX2[i] = nTmp;
			}
			aTargetY[i] = PbClampI (aTargetY[i], PB_SH_Y_MIN, PB_SH_Y_MAX);
		}
		for (i = 0; i < PB_SHAPE_AIMS; i ++) {
			aAimX1[i] = PbClampI (aAimX1[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			aAimX2[i] = PbClampI (aAimX2[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			if (aAimX1[i] > aAimX2[i]) {
				int nTmp = aAimX1[i]; aAimX1[i] = aAimX2[i]; aAimX2[i] = nTmp;
			}
			aAimY[i] = PbClampI (aAimY[i], PB_SH_Y_MIN, PB_SH_Y_MAX);
		}
		for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
			aRampX1[i] = PbClampI (aRampX1[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			aRampX2[i] = PbClampI (aRampX2[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			if (aRampX1[i] > aRampX2[i]) {
				int nTmp = aRampX1[i]; aRampX1[i] = aRampX2[i]; aRampX2[i] = nTmp;
			}
			aRampY[i] = PbClampI (aRampY[i], PB_SH_Y_MIN, PB_SH_Y_MAX);
			aRampOx[i] = PbClampI (aRampOx[i], PB_SH_BX_MIN, PB_SH_BX_MAX);
			aRampOy[i] = PbClampI (aRampOy[i], PB_SH_Y_MIN, PB_SH_Y_MAX);
			aRampVx[i] = PbClampI (aRampVx[i], -PB_SH_RAMPV_MAX, PB_SH_RAMPV_MAX);
			aRampVy[i] = PbClampI (aRampVy[i], -PB_SH_RAMPV_MAX, PB_SH_RAMPV_MAX);
		}
		for (i = 0; i < PB_SHAPE_ROLLS; i ++) {
			aRollX1[i] = PbClampI (aRollX1[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			aRollX2[i] = PbClampI (aRollX2[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			if (aRollX1[i] > aRollX2[i]) {
				int nTmp = aRollX1[i]; aRollX1[i] = aRollX2[i]; aRollX2[i] = nTmp;
			}
			aRollY[i] = PbClampI (aRollY[i], PB_SH_Y_MIN, PB_SH_Y_MAX);
		}
		for (i = 0; i < PB_SHAPE_SLINGS; i ++) {
			aSlingX1[i] = PbClampI (aSlingX1[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			aSlingX2[i] = PbClampI (aSlingX2[i], PB_SH_TX_MIN, PB_SH_TX_MAX);
			aSlingY1[i] = PbClampI (aSlingY1[i], PB_SH_Y_MIN, PB_SH_SY_MAX);
			aSlingY2[i] = PbClampI (aSlingY2[i], PB_SH_Y_MIN, PB_SH_SY_MAX);
		}
	}
	/* 個数の外の（使わない）枠を既定の値にそろえる。個数を減らした後に、形の比べ・保存が使わない枠の古い値に左右されないようにする（Remove* が呼ぶ。外から来た形には呼ばなくてよい） */
	void NormalizeUnused(void)
	{
		int i;

		for (i = 0; i < PB_SHAPE_BUMPERS_MAX; i ++) {
			if (!BumperUsed (i)) PbDefaultBumper (i, &aBumperX[i], &aBumperY[i]);
		}
		for (i = nTargets; i < PB_SHAPE_TARGETS_MAX; i ++) {
			PbDefaultTarget (i, &aTargetX1[i], &aTargetX2[i], &aTargetY[i]);
		}
		for (i = nRolls; i < PB_SHAPE_ROLLS; i ++) {
			PbDefaultRoll (i, &aRollX1[i], &aRollX2[i], &aRollY[i]);
		}
		for (i = nSlings; i < PB_SHAPE_SLINGS; i ++) {
			PbDefaultSling (i, &aSlingX1[i], &aSlingY1[i], &aSlingX2[i], &aSlingY2[i]);
		}
	}
	/* 配列の番号（枠）のバンパーを今使っているか（個数 nBumpers の並びに入っているか） */
	int BumperUsed(int nSlot) const
	{
		int r = PbBumperRank (nSlot);

		return (r >= 0 && r < nBumpers) ? 1 : 0;
	}
	/* バンパーを 1 つ足す（最後の並びへ）。足せたら配列の番号（枠）、上限なら -1。位置は範囲に丸める */
	int AddBumper(int x, int y)
	{
		int nSlot;

		if (nBumpers >= PB_BUMPERS_MAX) {
			return -1;
		}
		nSlot = PbBumperSlot (nBumpers);
		aBumperX[nSlot] = PbClampI (x, PB_SH_BX_MIN, PB_SH_BX_MAX);
		aBumperY[nSlot] = PbClampI (y, PB_SH_Y_MIN, PB_SH_Y_MAX);
		nBumpers ++;
		return nSlot;
	}
	/* 配列の番号（枠）のバンパーを消す。後ろの並びを 1 つずつ前へ詰める（使わない指定のビットも一緒に詰める）。消せたら 1 */
	int RemoveBumper(int nSlot)
	{
		int r = PbBumperRank (nSlot), k;

		if (r < 0 || r >= nBumpers) {
			return 0;
		}
		for (k = r; k < nBumpers - 1; k ++) {
			int nA = PbBumperSlot (k), nB = PbBumperSlot (k + 1), bA = PbOffBumperBit (k), bB = PbOffBumperBit (k + 1);

			aBumperX[nA] = aBumperX[nB];
			aBumperY[nA] = aBumperY[nB];
			if (bA >= 0) {
				dwOff = (dwOff & ~(1u << bA)) | ((bB >= 0) ? (((dwOff >> bB) & 1u) << bA) : 0u);
			}
		}
		{
			int bLast = PbOffBumperBit (nBumpers - 1);
			if (bLast >= 0) dwOff &= ~(1u << bLast);
		}
		nBumpers --;
		Clamp ();
		NormalizeUnused ();		/* 使わなくなった枠を既定の値に戻す */
		return 1;
	}
	/* ターゲットを 1 つ足す。足せたら番号、上限なら -1 */
	int AddTarget(int x1, int x2, int y)
	{
		int t = nTargets;

		if (nTargets >= PB_TARGETS_MAX) {
			return -1;
		}
		aTargetX1[t] = x1; aTargetX2[t] = x2; aTargetY[t] = y;
		nTargets ++;
		Clamp ();
		return t;
	}
	/* ターゲット t を消す。後ろを 1 つずつ前へ詰める（使わない指定のビットも一緒に詰める）。消せたら 1 */
	int RemoveTarget(int t)
	{
		int k;

		if (t < 0 || t >= nTargets) {
			return 0;
		}
		for (k = t; k < nTargets - 1; k ++) {
			int bA = PbOffTargetBit (k), bB = PbOffTargetBit (k + 1);

			aTargetX1[k] = aTargetX1[k + 1]; aTargetX2[k] = aTargetX2[k + 1]; aTargetY[k] = aTargetY[k + 1];
			if (bA >= 0) {
				dwOff = (dwOff & ~(1u << bA)) | ((bB >= 0) ? (((dwOff >> bB) & 1u) << bA) : 0u);
			}
		}
		{
			int bLast = PbOffTargetBit (nTargets - 1);
			if (bLast >= 0) dwOff &= ~(1u << bLast);
		}
		nTargets --;
		Clamp ();
		NormalizeUnused ();
		return 1;
	}
	/* ロールオーバー・スリングショットの「使わない」ビット（dwOff の bit 19〜23）。番号が個数の外なら -1 */
	static int OffRollBit(int i) { return (i >= 0 && i < PB_SHAPE_ROLLS) ? PB_OFF_ROLL0 + i : -1; }
	static int OffSlingBit(int i) { return (i >= 0 && i < PB_SHAPE_SLINGS) ? PB_OFF_SLING0 + i : -1; }
	/* 実験室（pbl_default）のサンプルの盤。既定の盤にロールオーバー 3 本とスリングショット 2 つを足したもの（サーバの既定の盤は変えない） */
	void SetLabSample(void)
	{
		SetDefault ();
		nRolls = PB_ROLLS_MAX;
		nSlings = PB_SLINGS_MAX;
		/* レーンの位置は実測で決めた（打ち出し 0〜最大・フリッパー 7 通りの操作・1000 球の試し打ち）。アーチの下で球が通るのは「打ち出しで右の壁沿いを上る所（x≈138）」と
		   「アーチを回って左の壁沿いに降りる所（x≈22、下がるほど壁寄り）」だけで、真ん中は 1 ％未満。そこでその通り道に 3 本置く（どれも約 5 割の球が通り、3 本そろって ×2 になる球が約 47 ％）。 */
		aRollX1[0] = 120; aRollX2[0] = 139; aRollY[0] = 40;
		aRollX1[1] = 16;  aRollX2[1] = 34;  aRollY[1] = 40;
		aRollX1[2] = 12;  aRollX2[2] = 30;  aRollY[2] = 64;
	}
	/* ロールオーバーを 1 本足す。足せたら番号、上限なら -1（版 9） */
	int AddRollover(int x1, int x2, int y)
	{
		int r = nRolls;

		if (nRolls >= PB_ROLLS_MAX) {
			return -1;
		}
		aRollX1[r] = x1; aRollX2[r] = x2; aRollY[r] = y;
		nRolls ++;
		Clamp ();
		return r;
	}
	/* ロールオーバー r を消す。後ろを 1 本ずつ前へ詰める（使わない指定のビットも一緒に詰める）。消せたら 1 */
	int RemoveRollover(int r)
	{
		int k;

		if (r < 0 || r >= nRolls) {
			return 0;
		}
		for (k = r; k < nRolls - 1; k ++) {
			int bA = OffRollBit (k), bB = OffRollBit (k + 1);

			aRollX1[k] = aRollX1[k + 1]; aRollX2[k] = aRollX2[k + 1]; aRollY[k] = aRollY[k + 1];
			dwOff = (dwOff & ~(1u << bA)) | (((dwOff >> bB) & 1u) << bA);
		}
		dwOff &= ~(1u << OffRollBit (nRolls - 1));
		nRolls --;
		Clamp ();
		NormalizeUnused ();
		return 1;
	}
	/* スリングショットを 1 つ足す。足せたら番号、上限なら -1（版 9） */
	int AddSling(int x1, int y1, int x2, int y2)
	{
		int r = nSlings;

		if (nSlings >= PB_SLINGS_MAX) {
			return -1;
		}
		aSlingX1[r] = x1; aSlingY1[r] = y1; aSlingX2[r] = x2; aSlingY2[r] = y2;
		nSlings ++;
		Clamp ();
		return r;
	}
	/* スリングショット r を消す（後ろを前へ詰める）。消せたら 1 */
	int RemoveSling(int r)
	{
		int k;

		if (r < 0 || r >= nSlings) {
			return 0;
		}
		for (k = r; k < nSlings - 1; k ++) {
			int bA = OffSlingBit (k), bB = OffSlingBit (k + 1);

			aSlingX1[k] = aSlingX1[k + 1]; aSlingY1[k] = aSlingY1[k + 1]; aSlingX2[k] = aSlingX2[k + 1]; aSlingY2[k] = aSlingY2[k + 1];
			dwOff = (dwOff & ~(1u << bA)) | (((dwOff >> bB) & 1u) << bA);
		}
		dwOff &= ~(1u << OffSlingBit (nSlings - 1));
		nSlings --;
		Clamp ();
		NormalizeUnused ();
		return 1;
	}
};

struct PinballTable {
	PBSEG		aSeg[PB_SEG_MAX];
	int			nSeg;
	PBCIRCLE	aBumper[PB_SHAPE_BUMPERS_MAX];		/* 並びの番号 0〜Shape.nBumpers-1 の中心 */
	int			nArchCx, nArchCy, nArchR;		/* アーチ（内側の円） */
	int			nPivotLx, nPivotRx, nPivotY;	/* フリッパーの軸 */
	int			nLaneL;							/* 打ち出しレーンの左端（x がこれより大きい所がレーン） */
	int			nStartX, nStartY;				/* 球が打ち出しを待つ位置 */
	int			nDrainY;						/* これより下に球の中心が行くと穴に落ちた */
	int			nLaunchMax;						/* 打ち出しの最大の強さ */
	PinballShape Shape;							/* 作った時の盤の形（配置・物理。範囲に丸めた値） */
	int			aRollX1[PB_SHAPE_ROLLS], aRollX2[PB_SHAPE_ROLLS], aRollY[PB_SHAPE_ROLLS];	/* ロールオーバー（版 9。固定小数点）。番号 0〜Shape.nRolls-1 */
	PBSEG		aSling[PB_SHAPE_SLINGS];		/* スリングショット（版 9。固定小数点。nE・nTarget は使わない） */

	/* 使わない部品か（Shape.dwOff。線分は nTarget の番号（枠）：0〜PB_TARGETS-1 がターゲット、その次が狙い的、その次が足したターゲット、-1 は壁で常に使う。足した部品には使わない指定が無い） */
	int BumperOff(int j) const { int b = PbOffBumperBit (j); return (b >= 0) ? (int)((Shape.dwOff >> b) & 1u) : 0; }
	int TargetOff(int t) const { int b = PbOffTargetBit (t); return (b >= 0) ? (int)((Shape.dwOff >> b) & 1u) : 0; }
	int SegOff(int nTarget) const
	{
		if (nTarget < 0) return 0;
		if (nTarget < PB_TARGETS) return TargetOff (nTarget);
		if (nTarget < PB_TARGETS + PB_AIMS) return (int)((Shape.dwOff >> (PB_OFF_AIM0 + (nTarget - PB_TARGETS))) & 1u);
		return TargetOff (nTarget - PB_AIMS);
	}
	int RampOff(int i) const { return (int)((Shape.dwOff >> (PB_OFF_RAMP0 + i)) & 1u); }
	int RollOff(int i) const { return (int)((Shape.dwOff >> (PB_OFF_ROLL0 + i)) & 1u); }
	int SlingOff(int i) const { return (int)((Shape.dwOff >> (PB_OFF_SLING0 + i)) & 1u); }
	/* 使うロールオーバーのビット（nRollMask の全部点灯の印）。使うレーンが無ければ 0 */
	unsigned int RollAll(void) const
	{
		unsigned int m = 0;
		int i;

		for (i = 0; i < Shape.nRolls; i ++) if (!RollOff (i)) m |= 1u << i;
		return m;
	}
	/* nTargetMask のうち、ターゲット（狙い的を除く）のビット（今ある個数ぶん。既定の個数の盤では PB_TARGET_ALL） */
	unsigned int TargetBits(void) const
	{
		unsigned int m = 0;
		int t;

		for (t = 0; t < Shape.nTargets; t ++) m |= 1u << PbTargetSlot (t);
		return m;
	}
	/* ボーナスに数えるターゲットのビット（使わないターゲットを除く。全部使う既定の盤では PB_TARGET_ALL） */
	unsigned int TargetAll(void) const
	{
		unsigned int m = 0;
		int t;

		for (t = 0; t < Shape.nTargets; t ++) if (!TargetOff (t)) m |= 1u << PbTargetSlot (t);
		return m;
	}

	void AddSeg(int x1, int y1, int x2, int y2, int nE, int nTarget)
	{
		PBSEG &s = aSeg[nSeg ++];
		s.x1 = PbX (x1); s.y1 = PbY (y1); s.x2 = PbX (x2); s.y2 = PbY (y2);
		s.nE = nE; s.nTarget = nTarget;
	}
	PinballTable(const PinballShape *pShape = NULL)
	{
		int i;

		memset ((void *)this, 0, sizeof (*this));		/* 使わない欄も 0 にそろえる（PinballGame をバイト単位で比べる検査・コピーのために） */
		if (pShape) {
			Shape = *pShape;
		} else {
			Shape.SetDefault ();
		}
		Shape.Clamp ();
		nSeg = 0;
		AddSeg (PB_WALL_L, PB_ARCH_CY, PB_WALL_L, PB_DIAG_TOP, Shape.nEWall, -1);				/* 左の壁 */
		AddSeg (PB_WALL_L, PB_DIAG_TOP, PB_PIVOT_LX, PB_PIVOT_Y, Shape.nEWall, -1);			/* 左の斜め壁 */
		AddSeg (PB_LANE_L, PB_DIAG_TOP, PB_PIVOT_RX, PB_PIVOT_Y, Shape.nEWall, -1);			/* 右の斜め壁 */
		AddSeg (PB_LANE_L, PB_LANE_SEPA_TOP, PB_LANE_L, PB_LANE_FLOOR, Shape.nEWall, -1);		/* レーンの仕切り */
		AddSeg (PB_WALL_R, PB_ARCH_CY, PB_WALL_R, PB_LANE_FLOOR, Shape.nEWall, -1);			/* 右の壁（レーンの外側） */
		AddSeg (PB_LANE_L, PB_LANE_FLOOR, PB_WALL_R, PB_LANE_FLOOR, Shape.nEWall, -1);		/* レーンの床 */
		AddSeg (PB_PIVOT_LX, PB_PIVOT_Y, PB_PIVOT_LX, PB_PIVOT_Y + 34, Shape.nEWall, -1);	/* 穴へ落ちる縦穴の壁（軸の下。軸の外側へ回り込めないようにする） */
		AddSeg (PB_PIVOT_RX, PB_PIVOT_Y, PB_PIVOT_RX, PB_PIVOT_Y + 34, Shape.nEWall, -1);
		/* ターゲット（0〜2 が下側の窓の中・3〜5 が上側。盤が 1 画面分の時は下側の 3 つだけ）とバンパー。配置は Shape（既定は盤が高い時に下端に寄せた配置） */
		for (i = 0; i < Shape.nTargets && i < PB_TARGETS; i ++) {
			AddSeg (Shape.aTargetX1[i], Shape.aTargetY[i], Shape.aTargetX2[i], Shape.aTargetY[i], Shape.nETarget, i);
		}
		for (i = 0; i < PB_AIMS; i ++) {
			AddSeg (Shape.aAimX1[i], Shape.aAimY[i], Shape.aAimX2[i], Shape.aAimY[i], Shape.nETarget, PB_TARGETS + i);		/* 狙い的（番号は PB_TARGETS の次から） */
		}
		for (i = PB_TARGETS; i < Shape.nTargets; i ++) {
			AddSeg (Shape.aTargetX1[i], Shape.aTargetY[i], Shape.aTargetX2[i], Shape.aTargetY[i], Shape.nETarget, PbTargetSlot (i));		/* 足したターゲット（狙い的の後ろ。既定の個数の盤には無いので、既定の盤の線分の並びは変わらない） */
		}
		for (i = 0; i < Shape.nBumpers; i ++) {
			int nSrc = PbBumperSlot (i);		/* 盤が高い時は i のまま（最後の既定の 1 つ＝8 番は、フリッパーの上の真ん中）。低い時は 3 番目が 8 番 */
			aBumper[i].x = PbX (Shape.aBumperX[nSrc]);
			aBumper[i].y = PbY (Shape.aBumperY[nSrc]);
		}
		for (i = 0; i < Shape.nRolls; i ++) {
			aRollX1[i] = PbX (Shape.aRollX1[i]);
			aRollX2[i] = PbX (Shape.aRollX2[i]);
			aRollY[i] = PbY (Shape.aRollY[i]);
		}
		for (i = 0; i < Shape.nSlings; i ++) {
			aSling[i].x1 = PbX (Shape.aSlingX1[i]); aSling[i].y1 = PbY (Shape.aSlingY1[i]);
			aSling[i].x2 = PbX (Shape.aSlingX2[i]); aSling[i].y2 = PbY (Shape.aSlingY2[i]);
			aSling[i].nE = Shape.nEBumper; aSling[i].nTarget = -1;
		}
		nArchCx = (PbX (PB_WALL_L) + PbX (PB_WALL_R)) / 2;
		nArchCy = PbY (PB_ARCH_CY);
		nArchR = (PbX (PB_WALL_R) - PbX (PB_WALL_L)) / 2;
		nPivotLx = PbX (PB_PIVOT_LX);
		nPivotRx = PbX (PB_PIVOT_RX);
		nPivotY = PbY (PB_PIVOT_Y);
		nLaneL = PbX (PB_LANE_L);
		nStartX = (PbX (PB_LANE_L) + PbX (PB_WALL_R)) / 2;
		nStartY = PbY (PB_LANE_FLOOR) - PB_BALL_R - 1;
		nDrainY = PbY (PB_PIVOT_Y) + 22 * PB_FP;
		{
			/* 打ち出しの最大：レーンの床から、レーンの真上のアーチの縁まで届くのに要る速さの二乗に PB_LAUNCH_REACH/10 を掛けて平方根 */
			long long nLim = (long long)nArchR - PB_BALL_R, nDx = nStartX - nArchCx;
			long long nTop = nArchCy - (long long)PbIsqrt ((unsigned long long)(nLim * nLim - nDx * nDx));	/* 球の中心が行けるアーチの一番上（レーンの真上） */
			long long nRise = nStartY - nTop;		/* 1 ステップあたり重力：v^2 = 2*g*距離 */
			nLaunchMax = (int)PbIsqrt ((unsigned long long)(2LL * Shape.nGravity * nRise * PB_LAUNCH_REACH / 10));
			nLaunchMax = (int)((long long)nLaunchMax * Shape.nLaunchPct / 100);		/* 打ち出しの強さの倍率（100 ％なら変わらない） */
			if (nLaunchMax < PB_LAUNCH_MIN + 100) nLaunchMax = PB_LAUNCH_MIN + 100;
			if (nLaunchMax > PB_VMAX_LANE) nLaunchMax = PB_VMAX_LANE;
		}
	}
};

static inline const PinballTable &PinballGetTable(void)
{
	static const PinballTable s_Table;
	return s_Table;
}

/* フリッパーの先端（固定小数点）。bRight なら右のフリッパー（左右反転） */
static inline void PinballFlipperTip(const PinballTable &T, int bRight, int nAng, int *pnX, int *pnY)
{
	int nDeg = PbFlipDeg (nAng);
	int nLen = PB_FLIP_LEN * PB_FP;
	int dx = (int)((long long)nLen * PbCos (nDeg) / PB_TRIG);
	int dy = (int)((long long)nLen * PbSin (nDeg) / PB_TRIG);

	*pnX = bRight ? (T.nPivotRx - dx) : (T.nPivotLx + dx);
	*pnY = T.nPivotY + dy;
}

/* 点 (px,py) に一番近い線分上の点（固定小数点）と、その位置の割合（/1024） */
static inline void PbClosest(int x1, int y1, int x2, int y2, int px, int py, int *pnQx, int *pnQy, int *pnT)
{
	long long dx = x2 - x1, dy = y2 - y1;
	long long len2 = dx * dx + dy * dy, t;

	if (len2 == 0) {
		t = 0;
	} else {
		t = ((long long)(px - x1) * dx + (long long)(py - y1) * dy) * 1024 / len2;
		if (t < 0) t = 0;
		if (t > 1024) t = 1024;
	}
	*pnT = (int)t;
	*pnQx = (int)(x1 + dx * t / 1024);
	*pnQy = (int)(y1 + dy * t / 1024);
}

/* ========================================================================= */
/* 対戦（ペアの 2 台。時間制）の共通の決まり。サーバーとクライアントとテストで同じものを使う */
/* ========================================================================= */
#define PB_VS_COUNT_SEC		(3)			/* 対戦開始前のカウントダウン（秒） */
#define PB_VS_SEC_DEFAULT	(90)		/* 対戦の時間（秒）の既定 */
#define PB_VS_SEC_MIN		(10)
#define PB_VS_SEC_MAX		(600)
#define PB_VS_JITTER		(40)		/* 対戦の打ち出しの横の速さの振れ幅（±。1/256 ドット/ステップ） */
#define PB_STREAK_MIN		(2)			/* 連勝を表示する・知らせる最小 */

enum {
	PB_VS_DRAW = 0,						/* 引き分け */
	PB_VS_WIN_A,						/* A の勝ち */
	PB_VS_WIN_B,						/* B の勝ち */
};

/* 対戦の打ち出しの乱数（-PB_VS_JITTER〜+PB_VS_JITTER）。種と打ち出した回数（下位 8 ビット）で決まる。
   ペアの 2 台に同じ種を渡せば、同じ番号の打ち出しで同じ値になる（乱数列の共有） */
static inline int PinballLaunchJitter(unsigned int dwSeed, int nLaunchNo)
{
	unsigned int h = dwSeed * 2654435761u ^ ((unsigned int)((nLaunchNo & 0xFF) + 1) * 40503u);

	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	return (int)(h % (2 * PB_VS_JITTER + 1)) - PB_VS_JITTER;
}

/* 時間切れの勝敗：得点が高い方の勝ち。同点は引き分け */
static inline int PinballVsJudge(unsigned int dwScoreA, unsigned int dwScoreB)
{
	return (dwScoreA > dwScoreB) ? PB_VS_WIN_A : (dwScoreA < dwScoreB) ? PB_VS_WIN_B : PB_VS_DRAW;
}

/* 対戦の終わりの時刻（ミリ秒。1 周しても合う引き算）に達したか */
static inline int PinballVsTimeUp(unsigned int dwNow, unsigned int dwEnd)
{
	return ((int)(dwNow - dwEnd) >= 0) ? 1 : 0;
}

/* 残り時間（ミリ秒。終わっていれば 0） */
static inline int PinballVsRemainMs(unsigned int dwNow, unsigned int dwEnd)
{
	int n = (int)(dwEnd - dwNow);

	return (n < 0) ? 0 : n;
}

/* 連勝の数え方：勝ち(nOutcome>0)は +1・引き分け(<0)は変わらない・負け/席を立つ/切断(0)は 0 */
static inline int PinballStreakNext(int nStreak, int nOutcome)
{
	return (nOutcome > 0) ? nStreak + 1 : (nOutcome == 0) ? 0 : nStreak;
}

/* ========================================================================= */
/* 台ごとに変えられる設定（サブゲーム情報 SUBGAME_PINBALLINFO から作る。球数・ボールセーブ・コンボ・得点。物理と配置は上の PinballShape） */
/* ========================================================================= */
struct PinballConfig {
	int		nBalls;			/* 球数（1〜PB_BALLS_MAX） */
	int		nSaveMs;		/* ボールセーブの時間(ミリ秒。0=なし) */
	int		nComboMs;		/* コンボが続く時間(ミリ秒) */
	int		nScoreBumper;	/* バンパーの得点 */
	int		nScoreTarget;	/* ターゲットの得点 */
	int		nScoreBonus;	/* ターゲット全部のボーナス */

	/* 既定値（これまでの定数） */
	void SetDefault(void)
	{
		nBalls = PB_BALLS;
		nSaveMs = PB_SAVE_MS;
		nComboMs = PB_COMBO_MS;
		nScoreBumper = PB_SCORE_BUMPER;
		nScoreTarget = PB_SCORE_TARGET;
		nScoreBonus = PB_SCORE_BONUS;
	}
	/* 範囲に丸める（外から来た値・保存データを、そのまま使っても壊れないように） */
	void Clamp(void)
	{
		nBalls = (nBalls < 1) ? 1 : (nBalls > PB_BALLS_MAX) ? PB_BALLS_MAX : nBalls;
		nSaveMs = (nSaveMs < 0) ? 0 : (nSaveMs > PB_CFG_MS_MAX) ? PB_CFG_MS_MAX : nSaveMs;
		nComboMs = (nComboMs < 0) ? 0 : (nComboMs > PB_CFG_MS_MAX) ? PB_CFG_MS_MAX : nComboMs;
		nScoreBumper = (nScoreBumper < 0) ? 0 : (nScoreBumper > PB_CFG_SCORE_MAX) ? PB_CFG_SCORE_MAX : nScoreBumper;
		nScoreTarget = (nScoreTarget < 0) ? 0 : (nScoreTarget > PB_CFG_SCORE_MAX) ? PB_CFG_SCORE_MAX : nScoreTarget;
		nScoreBonus = (nScoreBonus < 0) ? 0 : (nScoreBonus > PB_CFG_SCORE_MAX) ? PB_CFG_SCORE_MAX : nScoreBonus;
	}
};

/* ========================================================================= */
/* ゲーム																	 */
/* ========================================================================= */
/* 次に打ち出す球の「光るレーン」（使うレーンのうち、打ち出した回数の下位 8 ビット ％ 使うレーンの本数番目。使うレーンが無ければ -1。乱数は使わない＝クライアントの表示・先読みも同じ） */
static inline int PbSkillLane(const PinballTable &T, int nLaunchNo)
{
	unsigned int dwAll = T.RollAll ();
	int nUse = 0, k, nPick;

	for (k = 0; k < T.Shape.nRolls; k ++) if (dwAll & (1u << k)) nUse ++;
	if (nUse == 0) {
		return -1;
	}
	nPick = (nLaunchNo & 0xFF) % nUse;
	for (k = 0; k < T.Shape.nRolls; k ++) {
		if ((dwAll & (1u << k)) && (nPick -- == 0)) {
			return k;
		}
	}
	return -1;
}

struct PinballGame {
	int				nPhase;				/* PB_PHASE_* */
	int				nX, nY;				/* ボールの中心（固定小数点） */
	int				nVx, nVy;			/* ボールの速度（1 ステップあたり） */
	int				nAngL, nAngR;		/* フリッパーの段階（0=休み〜PB_FLIP_STEPS=上がり切り） */
	int				bHoldL, bHoldR;		/* 左右のフリッパーを上げている（キーを押している） */
	unsigned int	nTargetMask;		/* 倒れたターゲットの印（ビット i がターゲット i） */
	unsigned int	nFlash;				/* 当たった印（呼ぶ側が読んで 0 に戻す。見た目の光らせ用） */
	unsigned int	dwScore;			/* 得点 */
	int				nBallsLeft;			/* 残り球（今の球を含む） */
	int				nCombo;				/* 連続ヒット数 */
	int				nComboSteps;		/* コンボが切れるまでの残りステップ */
	int				nSaveSteps;			/* ボールセーブの残りステップ（0=なし） */
	int				bSaved;				/* この球はボールセーブを使った */
	int				nRamp;				/* ランプの中に残りのステップ数（0=ランプの中ではない。0 でない間は球の位置・速度が凍結し、重力・衝突・フリッパー・はまりの検出が止まる） */
	int				bRampOk;			/* 1=球が今、ランプの入口に入れる（フリッパーで打ち返してから、バンパー・ランプに当たっていない。バンパーに当たったあとの球は入れない＝反射で入口に入って上に取り残されない）。壁の反射は数えない */
	int				nRampNo;			/* ランプの中の時、どのランプか（0=左・1=右。出口を決める） */
	int				nStall;				/* 球がほとんど動かない状態が続いたステップ数 */
	int				nTrapSteps;			/* 球が小さな範囲から出ず、打ち返されもしない状態が続いたステップ数（0=数えていない） */
	int				nTrapMinX, nTrapMaxX, nTrapMinY, nTrapMaxY;	/* その間に球が通った範囲 */
	int				bPredict;			/* 先読み用（穴に落ちても球を減らさず、サーバーの返事を待つ） */
	unsigned int	dwStep;				/* 開始からの固定ステップ数 */
	unsigned int	nAcc;				/* Update の端数（ミリ秒×PB_STEP_HZ。1000 で 1 ステップ） */
	PinballConfig	Cfg;				/* 台の設定（球数・ボールセーブ・コンボ・得点） */
	PinballTable	Tbl;				/* 盤の形（配置・物理。始めた時に決まり、遊んでいる間は変わらない。コピーしても壊れないよう値で持つ） */
	/* 対戦（時間制）。球は落ちても次の球が出る（球数の上限なし）・ボールセーブは最初の球だけ・打ち出しに共有の乱数が入る */
	int				bVs;				/* 対戦中のゲーム */
	unsigned int	nSeed;				/* 対戦の乱数の種（ペアの 2 台で同じ。サーバーが決める） */
	int				nLaunchNo;			/* 打ち出した回数（下位 8 ビットだけ通信で送る。乱数列の何番目かを決める） */
	int				nBallNo;			/* 対戦で穴に落ちた球の数（0=最初の球。255 で頭打ち） */
	int				nBallHits;			/* この球の間に部品へ当てた回数（AddHit のたびに +1。穴に落ちて 1 球が終わる時にボーナスにして 0 に戻す。ボールセーブで戻った球は続ける。版 8） */
	int				nLastBonus;			/* 直近の球ごとのボーナス点（穴に落ちて 1 球が終わるたびに入る。ヒット 0 回なら 0。見せるのは呼ぶ側。版 8） */
	/* 版 9：ロールオーバー・スキルショット・スリングショット（部品が無い盤では、下の欄は全部 0 のまま） */
	unsigned int	nFlash2;			/* ロールオーバー・スリングショットの当たった印（PB_FLASH2_*。呼ぶ側が nFlash と一緒に読んで 0 に戻す） */
	unsigned int	nRollMask;			/* 点灯しているロールオーバーのビット（ビット i がレーン i。全部点灯したら倍率が 1 段上がって 0 に戻る） */
	int				nRollLevel;			/* ロールオーバーの倍率の段（0〜PB_ROLL_MULT_MAX-1。倍率は 1 + nRollLevel。球が落ちたら 0 に戻る。ボールセーブで戻った時は戻らない） */
	int				nSkillLane;			/* 今の球の「光るレーン」（打ち出した時に決まる。bSkillOk の間だけ意味がある） */
	int				bSkillOk;			/* 1=スキルショットがまだ狙える（打ち出してから、光るレーンを通り抜けておらず、他の部品にも当たっていない。ほかのレーンは通ってよい） */
	int				bSkillGot;			/* 1=この球はスキルショットを決めた（1 球 1 回。ボールセーブで戻った同じ球は続ける） */

	/* 始める。pCfg が NULL なら既定の設定、pShape が NULL なら既定の盤の形。サーバーとクライアントは同じ設定・同じ形で始める（先読みが合うように） */
	void Start(const PinballConfig *pCfg = NULL, const PinballShape *pShape = NULL)
	{
		memset ((void *)this, 0, sizeof (*this));
		if (pShape) {
			Tbl = PinballTable (pShape);
		} else {
			Tbl = PinballGetTable ();
		}
		if (pCfg) {
			Cfg = *pCfg;
		} else {
			Cfg.SetDefault ();
		}
		Cfg.Clamp ();
		nBallsLeft = Cfg.nBalls;
		SetReady ();
	}
	/* 対戦で始める。ペアの 2 台に同じ dwSeed を渡すと、同じ番号の打ち出しは同じ乱数（PinballLaunchJitter）になる */
	void StartVs(const PinballConfig *pCfg, unsigned int dwSeed, const PinballShape *pShape = NULL)
	{
		Start (pCfg, pShape);
		bVs = 1;
		nSeed = dwSeed ? dwSeed : 1;
	}
	/* 打ち出しレーンで球を待たせる */
	void SetReady(void)
	{
		const PinballTable &T = Tbl;
		nPhase = PB_PHASE_READY;
		nX = T.nStartX;
		nY = T.nStartY;
		nVx = nVy = 0;
		nSaveSteps = 0;
		nStall = 0;
		nTrapSteps = 0;
		nRamp = 0;
		bRampOk = 0;
	}
	void SetFlipper(int bRight, int bHold)
	{
		if (bRight) bHoldR = bHold ? 1 : 0; else bHoldL = bHold ? 1 : 0;
	}
	/* 打ち出す。nHoldMs は↓を押していた時間。打ち出せたら TRUE */
	int Launch(int nHoldMs)
	{
		int nPower;

		if (nPhase != PB_PHASE_READY) {
			return 0;
		}
		if (nHoldMs < 0) nHoldMs = 0;
		if (nHoldMs > PB_CHARGE_MS) nHoldMs = PB_CHARGE_MS;
		nPower = PB_LAUNCH_MIN + (Tbl.nLaunchMax - PB_LAUNCH_MIN) * nHoldMs / PB_CHARGE_MS;
		nVx = bVs ? PinballLaunchJitter (nSeed, nLaunchNo) : 0;
		nVy = -nPower;
		/* スキルショット：打ち出すたびに、使うレーンのうち 1 本が光る（打ち出した回数の下位 8 ビット ％ 使うレーンの本数。乱数は使わない＝クライアントの先読みも同じ） */
		if (!bSaved) {
			bSkillGot = 0;
		}
		bSkillOk = 0;
		if (!bSkillGot) {
			int nLane = SkillLaneNext ();

			if (nLane >= 0) {
				nSkillLane = nLane;
				bSkillOk = 1;
			}
		}
		nPhase = PB_PHASE_PLAY;
		nLaunchNo ++;
		/* ボールセーブ：対戦では最初の球だけ */
		nSaveSteps = (bSaved || (bVs && (nBallNo > 0))) ? 0 : (Cfg.nSaveMs * PB_STEP_HZ / 1000);
		if (!bSaved) {
			nBallHits = 0;		/* 新しい球の打ち出し（ボールセーブで戻った同じ球は、当てた回数を続ける） */
		}
		nStall = 0;
		nTrapSteps = 0;
		nRamp = 0;
		bRampOk = 0;
		return 1;
	}
	/* 打ち出しの強さ（0〜100 ％。見た目の目盛り用） */
	static int ChargePercent(int nHoldMs)
	{
		if (nHoldMs < 0) nHoldMs = 0;
		if (nHoldMs > PB_CHARGE_MS) nHoldMs = PB_CHARGE_MS;
		return nHoldMs * 100 / PB_CHARGE_MS;
	}
	/* 経過ミリ秒ぶんだけ固定ステップを進める。出来事のビットを返す */
	int Update(unsigned int dwMs)
	{
		int nEv = 0, nSteps = 0;

		if (dwMs > 5000) dwMs = 5000;
		nAcc += dwMs * PB_STEP_HZ;
		while (nAcc >= 1000) {
			nAcc -= 1000;
			if (nSteps >= PB_MAX_CATCHUP) {
				nAcc %= 1000;		/* 遅れすぎは捨てる */
				break;
			}
			nEv |= Step ();
			nSteps ++;
		}
		return nEv;
	}
	/* 1 ステップ（1/120 秒） */
	int Step(void);

	/* 球のドット座標（描画用。四捨五入） */
	int BallPxX(void) const { return (nX + PB_FP / 2) / PB_FP; }
	int BallPxY(void) const { return (nY + PB_FP / 2) / PB_FP; }

	/* 次に打ち出す球の「光るレーン」（使うレーンのうち、打ち出した回数の下位 8 ビット ％ 使うレーンの本数 番目。使うレーンが無ければ -1）。
	   打ち出す前（READY）の絵の目印にも使う。乱数は使わず、サーバー・クライアントの先読み・盤工房が同じ結果になる（nLaunchNo は通信で下位 8 ビットが届く） */
	int SkillLaneNext(void) const { return PbSkillLane (Tbl, nLaunchNo); }
	/* 内部用 */
	void Reflect(int nNx, int nNy, int nE, int nSx, int nSy);
	int  CollideSeg(const PBSEG &S, int nExtraR);
	int  CollideFlipper(const PinballTable &T, int bRight, int nPrevAng);
	int  CollideSling(int nNo);
	int  PassRollovers(int nPx, int nPy);
	int  AddHit(int nScore, int nEvent, int nFlashBit);
	int  BallEnd(void);
	void LimitSpeed(void);
};

/* 速さを上限に収める（大きさは整数の平方根） */
inline void PinballGame::LimitSpeed(void)
{
	unsigned long long v2 = (unsigned long long)((long long)nVx * nVx + (long long)nVy * nVy);

	/* 打ち出しレーンの中は上限が高い（盤が高い時、強く打ち出して上のアーチまで届かせるため） */
	long long nMax = (nX > Tbl.nLaneL) ? PB_VMAX_LANE : Tbl.Shape.nVMax;

	if (v2 > (unsigned long long)(nMax * nMax)) {
		unsigned int v = PbIsqrt (v2);
		nVx = (int)((long long)nVx * nMax / (long long)v);
		nVy = (int)((long long)nVy * nMax / (long long)v);
	}
}

/* 面（法線 nN。長さ PB_NORM）で跳ね返る。面が速さ (nSx,nSy) で動いている時は相対速度で反発する。
   面に向かっていなければ何もしない */
inline void PinballGame::Reflect(int nNx, int nNy, int nE, int nSx, int nSy)
{
	long long rvx = nVx - nSx, rvy = nVy - nSy;
	long long vn = (rvx * nNx + rvy * nNy) / PB_NORM;

	if (vn >= 0) {
		return;
	}
	if (-vn < PB_REST_V) {
		/* ごく小さい衝突は跳ね返さず、面に垂直な成分だけ消す（がたつき防止） */
		rvx -= vn * nNx / PB_NORM;
		rvy -= vn * nNy / PB_NORM;
	} else {
		long long k = vn * (256 + nE) / 256;
		rvx -= k * nNx / PB_NORM;
		rvy -= k * nNy / PB_NORM;
	}
	nVx = (int)(rvx + nSx);
	nVy = (int)(rvy + nSy);
}

inline int PinballGame::AddHit(int nScore, int nEvent, int nFlashBit)
{
	if (nComboSteps > 0) {
		nCombo ++;
	} else {
		nCombo = 1;
	}
	nComboSteps = Cfg.nComboMs * PB_STEP_HZ / 1000;
	dwScore += (unsigned int)PbHitScore (nScore, nCombo, nRollLevel);		/* 素点にコンボの倍率（版 8）→ロールオーバーの倍率（版 9）を掛ける */
	nBallHits ++;
	bSkillOk = 0;		/* 部品に当たったので、この球のスキルショットは無効 */
	if (nFlashBit >= PB_FLASHX) {
		nFlash2 |= 1u << (nFlashBit - PB_FLASHX);
	} else {
		nFlash |= 1u << nFlashBit;
	}
	return nEvent;
}

/* 穴に落ちて 1 球が終わった（ボールセーブで戻らない時）：その球のヒット数から球ごとのボーナスを得点に足し、ヒット数を 0 に戻す。出来事のビット（ボーナスが 1 点以上なら PB_EV_BALLBONUS）を返す */
inline int PinballGame::BallEnd(void)
{
	int nBonus = PbBallBonus (nBallHits);

	nBallHits = 0;
	nLastBonus = nBonus;
	nRollMask = 0;		/* ロールオーバーの点灯・倍率は、その球の間だけ（版 9） */
	nRollLevel = 0;
	dwScore += (unsigned int)nBonus;
	return (nBonus > 0) ? PB_EV_BALLBONUS : 0;
}

/* スリングショット nNo との衝突。当たったら 1。面の外へ押し戻し、バンパーと同じく反発して、弱ければ面の法線方向に PB_SLING_KICK で弾く（得点・コンボ・印・ランプ入口の解除はバンパーと同じ扱い） */
inline int PinballGame::CollideSling(int nNo)
{
	const PBSEG &S = Tbl.aSling[nNo];
	int qx, qy, t, nNx, nNy;
	long long dx, dy, d2, rr;
	unsigned int d;
	unsigned long long v2;

	PbClosest (S.x1, S.y1, S.x2, S.y2, nX, nY, &qx, &qy, &t);
	dx = nX - qx;
	dy = nY - qy;
	rr = PB_BALL_R + PB_SLING_R;
	d2 = dx * dx + dy * dy;
	if (d2 >= rr * rr) {
		return 0;
	}
	d = PbIsqrt ((unsigned long long)d2);
	if (d == 0) {
		nNx = 0; nNy = -PB_NORM;
	} else {
		nNx = (int)(dx * PB_NORM / (long long)d);
		nNy = (int)(dy * PB_NORM / (long long)d);
	}
	nX = qx + (int)((long long)nNx * rr / PB_NORM);
	nY = qy + (int)((long long)nNy * rr / PB_NORM);
	Reflect (nNx, nNy, S.nE, 0, 0);
	v2 = (unsigned long long)((long long)nVx * nVx + (long long)nVy * nVy);
	if (v2 < (unsigned long long)PB_SLING_KICK * PB_SLING_KICK) {
		nVx = nNx * PB_SLING_KICK / PB_NORM;
		nVy = nNy * PB_SLING_KICK / PB_NORM;
	}
	bRampOk = 0;
	return AddHit (PB_SLING_SCORE, PB_EV_SLING, PB_FLASH_SLING0 + nNo);
}

/* 1 回の移動（前の位置 nPx,nPy → 今の位置）がロールオーバーの線を横切ったか見る（壁ではなく「通ったか」だけ。ランプの入口と同じく位置だけで判定）。
   通ったら：光るレーンで、まだ他の部品に当たっていなければスキルショット成立（PB_SKILL_BONUS。ほかのレーンを先に通っても無効にならない）、まだ点灯していないレーンなら点灯して PB_ROLL_SCORE
   （固定の得点。コンボ・倍率は掛けない。ヒット数にも数えない）。使うレーンが全部点灯したら倍率が 1 段上がり、点灯は全部消える。出来事のビットを返す */
inline int PinballGame::PassRollovers(int nPx, int nPy)
{
	const PinballTable &T = Tbl;
	int nEv = 0, r;

	for (r = 0; r < T.Shape.nRolls; r ++) {
		long long nCx;
		int nLy = T.aRollY[r];

		if (T.RollOff (r) || ((nPy < nLy) == (nY < nLy))) {
			continue;		/* 使わないレーン・線を横切っていない */
		}
		nCx = nPx + (long long)(nX - nPx) * (nLy - nPy) / (nY - nPy);		/* 線を横切った所の x */
		if (nCx < T.aRollX1[r] || nCx > T.aRollX2[r]) {
			continue;
		}
		nFlash2 |= 1u << (PB_FLASH2_ROLL0 + r);
		if (bSkillOk) {
			if (r == nSkillLane) {		/* 光るレーンを、他の部品に当たる前に通り抜けたら成立（ほかのレーンを先に通っても無効にならない。部品に当たると AddHit が bSkillOk を 0 にする） */
				bSkillOk = 0;
				bSkillGot = 1;
				dwScore += (unsigned int)PB_SKILL_BONUS;
				nEv |= PB_EV_SKILL;
			}
		}
		if (!(nRollMask & (1u << r))) {
			nRollMask |= 1u << r;
			dwScore += (unsigned int)PB_ROLL_SCORE;
			nEv |= PB_EV_ROLL;
			if ((nRollMask & T.RollAll ()) == T.RollAll ()) {
				nRollMask = 0;
				if (nRollLevel < PB_ROLL_MULT_MAX - 1) {
					nRollLevel ++;
				}
			}
		}
	}
	return nEv;
}

/* 線分（太さ nExtraR）との衝突。当たったら 1。ボールを面の外へ押し戻して反発する */
inline int PinballGame::CollideSeg(const PBSEG &S, int nExtraR)
{
	int qx, qy, t;
	long long dx, dy, d2, rr;
	unsigned int d;
	int nNx, nNy;

	PbClosest (S.x1, S.y1, S.x2, S.y2, nX, nY, &qx, &qy, &t);
	dx = nX - qx;
	dy = nY - qy;
	rr = PB_BALL_R + nExtraR;
	d2 = dx * dx + dy * dy;
	if (d2 >= rr * rr) {
		return 0;
	}
	d = PbIsqrt ((unsigned long long)d2);
	if (d == 0) {
		/* 中心が線分の上に乗った：線分の法線のうち上向きへ */
		nNx = 0; nNy = -PB_NORM;
		d = 0;
	} else {
		nNx = (int)(dx * PB_NORM / (long long)d);
		nNy = (int)(dy * PB_NORM / (long long)d);
	}
	nX = qx + (int)((long long)nNx * rr / PB_NORM);
	nY = qy + (int)((long long)nNy * rr / PB_NORM);
	Reflect (nNx, nNy, S.nE, 0, 0);
	return 1;
}

/* フリッパーとの衝突。フリッパーが動いている分（前の段階との先端の差）を面の速度として反発する */
inline int PinballGame::CollideFlipper(const PinballTable &T, int bRight, int nPrevAng)
{
	int nAng = bRight ? nAngR : nAngL;
	int px = bRight ? T.nPivotRx : T.nPivotLx, py = T.nPivotY;
	int tx, ty, ptx, pty, qx, qy, t, sx, sy;
	long long dx, dy, d2, rr;
	unsigned int d;
	int nNx, nNy;

	PinballFlipperTip (T, bRight, nAng, &tx, &ty);
	PbClosest (px, py, tx, ty, nX, nY, &qx, &qy, &t);
	dx = nX - qx;
	dy = nY - qy;
	rr = PB_BALL_R + PB_FLIP_R;
	d2 = dx * dx + dy * dy;
	if (d2 >= rr * rr) {
		return 0;
	}
	d = PbIsqrt ((unsigned long long)d2);
	if (d == 0) {
		nNx = 0; nNy = -PB_NORM;
	} else {
		nNx = (int)(dx * PB_NORM / (long long)d);
		nNy = (int)(dy * PB_NORM / (long long)d);
	}
	/* 当たった所の面の速度＝前の段階の同じ割合の位置との差。版 8：上げる時は 1 ステップに PB_FLIP_UP 段階動くので、面の速さも版 7 の約 2 倍になる。
	   球の速さの上限 Shape.nVMax があるので、勢いよく落ちてきた球を打ち返した最高到達点はほとんど変わらない（先端近くはもともと上限に近かった）。
	   面の速さを弱める・動いた段階数で割って版 7 と同じ強さにそろえる方式も試したが、ランプの入口へ入れる打ち方の幅が狭くなったので採らなかった（docs/pinball.md の「フリッパーの反応」） */
	PinballFlipperTip (T, bRight, nPrevAng, &ptx, &pty);
	sx = (int)((long long)(tx - ptx) * t / 1024);
	sy = (int)((long long)(ty - pty) * t / 1024);
	if (T.Shape.nFlipPower != 100) {
		/* フリッパーの強さ：面の速さの倍率（100 ％なら今までと同じ） */
		sx = (int)((long long)sx * T.Shape.nFlipPower / 100);
		sy = (int)((long long)sy * T.Shape.nFlipPower / 100);
	}
	nX = qx + (int)((long long)nNx * rr / PB_NORM);
	nY = qy + (int)((long long)nNy * rr / PB_NORM);
	{
		/* 面に対する相対法線速度（負＝面に向かっている）。付け根で静止している球は重力ぶんしか無く PB_REST_V 未満なので、
		   「打ち返した」とは数えない（版 7。以前は速度が変わったかどうかで決めていたので、静止ホールド中に毎ステップ返っていた）。
		   フリッパーを振って球を押した・勢いよく落ちてきた時は、相対法線速度が大きいので返る */
		long long vn = (((long long)nVx - sx) * nNx + ((long long)nVy - sy) * nNy) / PB_NORM;
		long long rvx, rvy, vt;

		Reflect (nNx, nNy, T.Shape.nEFlipper, sx, sy);
		/* 面の摩擦：面に沿った相対速度を少し減らす（版 7）。面に垂直な成分は Reflect が決めたまま */
		if ((long long)sx * sx + (long long)sy * sy < (long long)PB_FLIP_FRIC_MAXS * PB_FLIP_FRIC_MAXS) {
			rvx = (long long)nVx - sx;
			rvy = (long long)nVy - sy;
			vt = (rvx * nNx + rvy * nNy) / PB_NORM;		/* 法線成分 */
			rvx -= vt * nNx / PB_NORM;						/* 残りが面に沿った成分 */
			rvy -= vt * nNy / PB_NORM;
			nVx -= (int)(rvx * PB_FLIP_FRIC / 256);
			nVy -= (int)(rvy * PB_FLIP_FRIC / 256);
		}
		return (-vn >= PB_REST_V);
	}
}

inline int PinballGame::Step(void)
{
	const PinballTable &T = Tbl;
	int nEv = 0, nPrevL = nAngL, nPrevR = nAngR, i, nSub, nMax;
	int nHitL = 0, nHitR = 0;
	const unsigned int nAll = T.TargetAll ();		/* ボーナスに数えるターゲットのビット */

	dwStep ++;
	/* フリッパーは 1 ステップに、上げる時は PB_FLIP_UP 段階・下ろす時は PB_FLIP_DOWN 段階ずつ動く（版 8） */
	if (bHoldL) { nAngL += PB_FLIP_UP; if (nAngL > PB_FLIP_STEPS) nAngL = PB_FLIP_STEPS; } else { nAngL -= PB_FLIP_DOWN; if (nAngL < 0) nAngL = 0; }
	if (bHoldR) { nAngR += PB_FLIP_UP; if (nAngR > PB_FLIP_STEPS) nAngR = PB_FLIP_STEPS; } else { nAngR -= PB_FLIP_DOWN; if (nAngR < 0) nAngR = 0; }
	if (nComboSteps > 0) {
		nComboSteps --;
		if (nComboSteps == 0) {
			nCombo = 0;
		}
	}
	if (nPhase != PB_PHASE_PLAY) {
		return 0;
	}
	if (nSaveSteps > 0) {
		nSaveSteps --;
	}
	/* ランプの中：球は入口の位置で止まっている（重力・衝突・バンパー・フリッパー・はまり・穴に落ちる判定を全部止める）。
	   残りが 0 になったら、出口へ置いて出口の速度を与える（出口の速度のまま次のステップから普通に動く） */
	if (nRamp > 0) {
		nRamp --;
		nStall = 0;
		nTrapSteps = 0;
		if (nRamp == 0) {
			nX = PbX (T.Shape.aRampOx[nRampNo]);
			nY = PbY (T.Shape.aRampOy[nRampNo]);
			nVx = T.Shape.aRampVx[nRampNo];
			nVy = T.Shape.aRampVy[nRampNo];
		}
		return 0;
	}
	nVy += T.Shape.nGravity;
	LimitSpeed ();
	/* サブステップ：1 回の移動が球の半径の半分以下になるように分ける（すり抜け防止） */
	nMax = (abs (nVx) > abs (nVy)) ? abs (nVx) : abs (nVy);
	nSub = nMax * 2 / PB_BALL_R + 1;
	if (nSub > 8) nSub = 8;
	for (i = 0; i < nSub; i ++) {
		int j;

		int nPx = nX, nPy = nY;

		nX += nVx / nSub;
		nY += nVy / nSub;
		if (T.Shape.nRolls > 0) {
			nEv |= PassRollovers (nPx, nPy);		/* ロールオーバー（版 9。部品の無い盤では何もしない） */
		}
		/* アーチ（円の内側。中心より上だけ） */
		if (nY < T.nArchCy) {
			long long dx = nX - T.nArchCx, dy = nY - T.nArchCy;
			long long lim = (long long)T.nArchR - PB_BALL_R;
			if (dx * dx + dy * dy > lim * lim) {
				unsigned int d = PbIsqrt ((unsigned long long)(dx * dx + dy * dy));
				int nNx = (int)(-dx * PB_NORM / (long long)d), nNy = (int)(-dy * PB_NORM / (long long)d);	/* 内向き */
				nX = T.nArchCx + (int)(dx * lim / (long long)d);
				nY = T.nArchCy + (int)(dy * lim / (long long)d);
				Reflect (nNx, nNy, T.Shape.nEArch, 0, 0);
				nEv |= PB_EV_WALL;
			}
		}
		/* 壁・ターゲット */
		for (j = 0; j < T.nSeg; j ++) {
			const PBSEG &S = T.aSeg[j];
			if (T.SegOff (S.nTarget)) {
				continue;		/* 使わないターゲット・狙い的（番号は変えず、判定だけ飛ばす） */
			}
			if (PbSlotIsAim (S.nTarget)) {
				/* 狙い的：当てると倒れて通り抜けられ（印は nTargetMask のビット PB_TARGETS〜）、フリッパーで打ち返すたびに起き上がる。
				   得点はターゲットの得点の PB_AIM_SCORE_MUL 倍。ターゲット全部のボーナスには数えない（上のターゲットだけで判定する） */
				if (nTargetMask & (1u << S.nTarget)) {
					continue;
				}
				if (CollideSeg (S, PB_TARGET_R)) {
					nTargetMask |= 1u << S.nTarget;
					nEv |= AddHit (Cfg.nScoreTarget * PB_AIM_SCORE_MUL, PB_EV_TARGET, PbFlashSlot (S.nTarget));
				}
			} else if (S.nTarget >= 0) {
				if (nTargetMask & (1u << S.nTarget)) {
					continue;		/* 倒れたターゲットは通り抜ける */
				}
				if (CollideSeg (S, PB_TARGET_R)) {
					nTargetMask |= 1u << S.nTarget;
					nEv |= AddHit (Cfg.nScoreTarget, PB_EV_TARGET, PbFlashSlot (S.nTarget));
					if ((nTargetMask & nAll) == nAll) {		/* 使わないターゲットを除いた全部（使うのが 0 個なら、ここに来ない） */
						dwScore += (unsigned int)Cfg.nScoreBonus;
						nTargetMask &= ~nAll;
						nEv |= PB_EV_BONUS;
					}
				}
			} else if (CollideSeg (S, 0)) {
				nEv |= PB_EV_WALL;
			}
		}
		/* バンパー（丸い反発。当たると決まった強さ以上で弾く） */
		for (j = 0; j < T.Shape.nBumpers; j ++) {
			long long dx, dy;
			if (T.BumperOff (j)) {
				continue;		/* 使わないバンパー（番号・印のビットは変えず、判定だけ飛ばす） */
			}
			dx = nX - T.aBumper[j].x; dy = nY - T.aBumper[j].y;
			long long rr = PB_BALL_R + PB_BUMPER_R;
			if (dx * dx + dy * dy < rr * rr) {
				unsigned int d = PbIsqrt ((unsigned long long)(dx * dx + dy * dy));
				int nNx, nNy;
				unsigned long long v2;
				if (d == 0) { nNx = 0; nNy = -PB_NORM; } else {
					nNx = (int)(dx * PB_NORM / (long long)d);
					nNy = (int)(dy * PB_NORM / (long long)d);
				}
				nX = T.aBumper[j].x + (int)((long long)nNx * rr / PB_NORM);
				nY = T.aBumper[j].y + (int)((long long)nNy * rr / PB_NORM);
				Reflect (nNx, nNy, T.Shape.nEBumper, 0, 0);
				v2 = (unsigned long long)((long long)nVx * nVx + (long long)nVy * nVy);
				if (v2 < (unsigned long long)T.Shape.nBumperKick * T.Shape.nBumperKick) {
					/* 弱い時は、外向きに決まった強さで弾く */
					nVx = nNx * T.Shape.nBumperKick / PB_NORM;
					nVy = nNy * T.Shape.nBumperKick / PB_NORM;
				}
				bRampOk = 0;
				nEv |= AddHit (Cfg.nScoreBumper, PB_EV_BUMPER, PbFlashBumper (j));
			}
		}
		/* スリングショット（版 9。バンパーと同じく、当たると決まった強さ以上で面の法線方向に弾く） */
		for (j = 0; j < T.Shape.nSlings; j ++) {
			if (T.SlingOff (j)) {
				continue;
			}
			nEv |= CollideSling (j);
		}
		/* フリッパー */
		if (CollideFlipper (T, 0, nPrevL)) nHitL = 1;
		if (CollideFlipper (T, 1, nPrevR)) nHitR = 1;
		LimitSpeed ();
	}
	/* ランプの入口：球の中心が入口の横線の PB_RAMP_IN_R 以内（横は線の両端の間）に、上向きに（nVy < 0）入ったら、ランプの中へ（得点・コンボ・印）。位置はそのまま、速度は 0 に止める。
	   下向きに通る球は入らない（壁ぎわの通路を落ちてきた球がまた入口に入って、出口から出ては落ちてくる、を何度も繰り返す無限ループになるため） */
	for (i = 0; (i < PB_RAMPS) && (nVy < 0) && bRampOk; i ++) {
		if (T.RampOff (i)) {
			continue;		/* 使わないランプ（入口に入らない） */
		}
		if ((nX >= PbX (T.Shape.aRampX1[i])) && (nX <= PbX (T.Shape.aRampX2[i])) && (abs (nY - PbY (T.Shape.aRampY[i])) <= PB_RAMP_IN_R)) {
			nRamp = PB_RAMP_STEPS;
			nRampNo = i;
			bRampOk = 0;
			nVx = nVy = 0;
			nStall = 0;
			nTrapSteps = 0;
			nEv |= AddHit (Cfg.nScoreTarget * PB_RAMP_SCORE_NUM / PB_RAMP_SCORE_DEN, PB_EV_RAMP, PB_FLASH_RAMP0 + i);
			break;
		}
	}
	if (nHitL || nHitR) {
		nEv |= PB_EV_FLIPHIT;
		bRampOk = 1;		/* 打ち返した球は、反射するまでランプの入口に入れる */
		nTargetMask &= T.TargetBits ();		/* 狙い的は、フリッパーで打ち返すたびに起き上がる（打ち直すたびにまた狙える） */
	}
	/* ほとんど動かない状態が続いたら救う（レーン以外）。
	   フリッパーを押している間に、盤の下側（PB_DIAG_TOP より下）で止まっている球は、付け根で受けて止めている正当な状態なので数えない（数え直す。版 7）。
	   押していない置き去りの球は、今までどおり救う。弾く向きは、球が盤の左半分なら右へ・右半分なら左へ（盤の真ん中へ向かう。はまりの救済と同じ） */
	{
		long long v2 = (long long)nVx * nVx + (long long)nVy * nVy;
		int bHeld = (bHoldL || bHoldR) && (nY >= PbY (PB_DIAG_TOP));
		if ((v2 < 24 * 24) && (nX < T.nLaneL) && !bHeld) {
			nStall ++;
			if (nStall >= PB_STALL_MS * PB_STEP_HZ / 1000) {
				nStall = 0;
				nVy = -320;
				nVx = (nX < PbX (PB_W) / 2) ? PB_STALL_VX : -PB_STALL_VX;
				nEv |= PB_EV_STALL;
			}
		} else {
			nStall = 0;
		}
		/* はまり：バンパーと壁の間などで、動いてはいるのに範囲（縦か横のどちらか）が狭いままの状態が続いたら、決まった向きに弾いて抜けさせる。
		   フリッパーで打ち返された・縦も横も広く動いた・フリッパーのある下側（斜め壁の上の端より下）・レーンの中なら数え直す。
		   得点が入り続けていても数えるので、はまったままの得点稼ぎにならない */
		if ((nX < T.nLaneL) && (nY < PbY (PB_DIAG_TOP)) && !(nEv & (PB_EV_FLIPHIT | PB_EV_STALL))) {
			if (nTrapSteps > 0) {
				if (nX < nTrapMinX) nTrapMinX = nX;
				if (nX > nTrapMaxX) nTrapMaxX = nX;
				if (nY < nTrapMinY) nTrapMinY = nY;
				if (nY > nTrapMaxY) nTrapMaxY = nY;
			}
			if ((nTrapSteps == 0) || ((nTrapMaxX - nTrapMinX >= PB_TRAP_BOX) && (nTrapMaxY - nTrapMinY >= PB_TRAP_BOX))) {
				nTrapMinX = nTrapMaxX = nX;
				nTrapMinY = nTrapMaxY = nY;
				nTrapSteps = 1;
			} else {
				nTrapSteps ++;
				if (nTrapSteps >= PB_TRAP_MS * PB_STEP_HZ / 1000) {
					nTrapSteps = 0;
					nVy = -PB_TRAP_VY;
					nVx = (nX < PbX (PB_W) / 2) ? PB_TRAP_VX : -PB_TRAP_VX;
					nEv |= PB_EV_STALL;
				}
			}
		} else {
			nTrapSteps = 0;
		}
		/* 打ち出しレーンの床で止まった（弱い打ち出しで戻ってきた）：また打ち出せるようにする */
		if ((nX > T.nLaneL) && (v2 < 24 * 24) && (nY >= T.nStartY - 2 * PB_FP)) {
			nStall = 0;
			nSaveSteps = 0;
			if (!bPredict) {
				SetReady ();
			}
		}
	}
	/* 穴に落ちた */
	if (nY >= T.nDrainY) {
		nEv |= PB_EV_DRAIN;
		if (bPredict) {
			nPhase = PB_PHASE_WAIT;
			nVx = nVy = 0;
			nY = T.nDrainY;
		} else if (nSaveSteps > 0) {
			bSaved = 1;
			SetReady ();
			nEv |= PB_EV_SAVE | PB_EV_NEXT;
		} else if (bVs) {
			/* 対戦：球は減らない。次の球が出る */
			nEv |= BallEnd ();
			bSaved = 0;
			nCombo = 0;
			nComboSteps = 0;
			if (nBallNo < 255) nBallNo ++;
			SetReady ();
			nEv |= PB_EV_NEXT;
		} else {
			nEv |= BallEnd ();
			nBallsLeft --;
			bSaved = 0;
			nCombo = 0;
			nComboSteps = 0;
			if (nBallsLeft <= 0) {
				nBallsLeft = 0;
				nPhase = PB_PHASE_OVER;
				nVx = nVy = 0;
				nEv |= PB_EV_OVER;
			} else {
				SetReady ();
				nEv |= PB_EV_NEXT;
			}
		}
	}
	return nEv;
}

/* ========================================================================= */
/* 台詞（"@i" で始まる）の読み方												 */
/*   @i<サブゲーム情報の番号>													 */
/*   台の設定（コイン・球数・得点・盤の位置・座る場所など）はサブゲーム情報（SUBGAME_PINBALLINFO）にある。	 */
/*   台詞は、その情報の番号（管理者ウィンドウのサブゲーム情報の番号）だけを書く。				 */
/*   番号が無い・数字以外が混じる・大きすぎる時は台ではない（-1）。情報が無い・種別が違う時の判定は呼ぶ側	 */
/* ========================================================================= */
#define PBP_SEAT_LIMIT		(60)		/* 盤の位置・座る場所の範囲（台NPCのマスから±マス） */
#define PBP_TILE_DOT		(32)		/* 地図 1 マス(ドット) */
#define PBP_INFO_MAX		(65535)		/* 台詞の番号の上限 */

static inline int PinballSpeechInfoNo(const char *pszSpeech)
{
	const char *p;
	int n = 0;

	if ((pszSpeech == NULL) || (pszSpeech[0] != '@') || (pszSpeech[1] != 'i')) {
		return -1;
	}
	p = pszSpeech + 2;
	if ((*p < '0') || (*p > '9')) {
		return -1;
	}
	while ((*p >= '0') && (*p <= '9')) {
		n = n * 10 + (*p - '0');
		if (n > PBP_INFO_MAX) {
			return -1;
		}
		p ++;
	}
	return (*p == '\0') ? n : -1;
}

/* 盤の左上の既定（席が盤の真下の中央）。盤の中心の x が席の x になるよう、横は盤の幅の半分 */
static inline int PinballDefaultDx(void)
{
	return -((PB_W / 2 - PBP_TILE_DOT / 2) / PBP_TILE_DOT);
}
static inline int PinballDefaultDy(void)
{
	return -((PB_VIEW_H + PBP_TILE_DOT - 1) / PBP_TILE_DOT - 1);
}
/* 盤の左上のマップのドット座標 */
static inline void PinballFieldPos(int nTileX, int nTileY, int nDx, int nDy, int *pnX, int *pnY)
{
	*pnX = (nTileX + nDx) * PBP_TILE_DOT;
	*pnY = (nTileY + nDy) * PBP_TILE_DOT;
}
