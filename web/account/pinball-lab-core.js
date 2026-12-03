/* ========================================================================= */
/* ピンボール盤工房の wasm の橋渡し（pinball-lab-core.js）						 */
/*   web/pinball-lab/pinball_lab.cpp（物理・盤 JSON の検査）を JS から呼ぶだけの薄い層。	 */
/*   物理・検査は JS に書き直さない（ゲームと同じ C++ の計算を使う）。			 */
/*   ブラウザ（pinball-lab.js が使う）と Node（tools/pinball-lab/compare.js の比較）の両方で使える。	 */
/*   使い方・API は docs/pinball-lab.md										 */
/* ========================================================================= */
(function (root, factory) {
	if (typeof module === 'object' && module.exports) {
		module.exports = factory();
	} else {
		root.PinballLabCore = factory();
	}
})(typeof self !== 'undefined' ? self : this, function () {
	'use strict';

	/* pbl_const の添字（pinball_lab.cpp の pbl_const と同じ並び） */
	var CONST_NAMES = ['W', 'H', 'FP', 'BALL_R', 'BUMPER_R', 'FLIP_R', 'TARGET_R', 'BX_MIN', 'BX_MAX', 'TX_MIN',
		'TX_MAX', 'Y_MIN', 'Y_MAX', 'BUMPERS_MAX', 'TARGETS_MAX', 'RAMPV_MAX', 'SHAPE_BUMPERS', 'SHAPE_TARGETS',
		'STEP_HZ', 'CHARGE_MS', 'FLASH_BITS', 'FLIP_STEPS', 'VIEW_H', 'NAME_MAX', 'DESC_MAX', 'JSON_MAX_BYTES',
		'JSON_CLAMP', 'JSON_GAP_WARN', 'JSON_NAME_REQUIRED', 'BALLS', 'PHYSICS_VER', 'FLIP_LEN'];
	/* 物理 10 項目（JSON の physics のキーの並び。範囲は pbl_const の 32〜51 に「最小・最大」） */
	var PHYS_KEYS = ['gravity', 'eWall', 'eArch', 'eTarget', 'eBumper', 'eFlipper', 'bumperKick', 'flipPower', 'launchPct', 'vMax'];
	/* pbl_state の並び（pinball_lab.cpp の PBL_S_*） */
	var STATE_NAMES = ['phase', 'ballX', 'ballY', 'vx', 'vy', 'angL', 'angR', 'holdL', 'holdR',
		'targetMask', 'flash', 'score', 'ballsLeft', 'ballNo', 'ballsTotal', 'drains', 'saves',
		'combo', 'ramp', 'rampNo', 'step', 'events', 'chargePct', 'launches',
		'tipLx', 'tipLy', 'tipRx', 'tipRy', 'saveSteps',
		'comboPct', 'ballHits', 'bonus', 'bonusNo',		/* 版 8：コンボの倍率（100＝×1.0）・この球のヒット数・直近の球ごとのボーナス点・ボーナスが入った通し番号 */
		'flash2', 'rollMask', 'rollLevel', 'skillLane', 'skillOk', 'rollMul'];		/* 版 9：ロールオーバー・スリングの当たった印（読むと 0。bit0〜2=レーン・bit3〜4=スリング）・点灯したレーン・倍率の段・光るレーン（-1=無し）・スキルショットが狙えるか・倍率（1〜3） */
	/* pbl_const の 52〜（版 9 で足した定数） */
	var CONST2_NAMES = ['ROLLS_MAX', 'SLINGS_MAX', 'SY_MAX', 'SLING_R', 'ROLL_SCORE', 'ROLL_MULT_MAX', 'SKILL_BONUS', 'SLING_KICK', 'SLING_SCORE',
		'OFF_ROLL0', 'OFF_SLING0', 'FLASH2_SLING0'];
	/* ゲームの状態（PB_PHASE_*）と出来事のビット（PB_EV_*） */
	var PHASE = { READY: 0, PLAY: 1, WAIT: 2, OVER: 3 };
	var EV = { BUMPER: 0x001, TARGET: 0x002, BONUS: 0x004, DRAIN: 0x008, SAVE: 0x010, NEXT: 0x020, OVER: 0x040,
		LAUNCH: 0x080, FLIPHIT: 0x100, WALL: 0x200, STALL: 0x400, RAMP: 0x800, BALLBONUS: 0x1000, ROLL: 0x2000, SKILL: 0x4000, SLING: 0x8000 };
	/* pbl_step の入力のビット */
	var KEY = { LEFT: 1, RIGHT: 2, DOWN: 4 };

	function wasmImports() {
		var zero = function () { return 0; };
		return {
			env: { emscripten_notify_memory_growth: function () {} },
			wasi_snapshot_preview1: { fd_close: zero, fd_write: zero, fd_seek: zero }
		};
	}

	/* wasm を読み込んで API を返す。bytes は ArrayBuffer / Uint8Array（fetch の結果なら await res.arrayBuffer()） */
	function load(bytes) {
		return WebAssembly.instantiate(bytes, wasmImports()).then(function (r) {
			return make(r.instance.exports);
		});
	}

	function make(x) {
		var enc = new TextEncoder();
		var dec = new TextDecoder('utf-8');
		if (x._initialize) x._initialize();

		function mem() { return x.memory.buffer; }
		function readOut() {
			var n = x.pbl_msg_len();
			return dec.decode(new Uint8Array(mem(), x.pbl_out_buf(), n));
		}
		/* JSON 文字列を入力欄へ書く。入りきらない時は null */
		function putIn(str) {
			var b = enc.encode(str);
			if (b.length > x.pbl_in_max()) return null;
			new Uint8Array(mem(), x.pbl_in_buf(), b.length).set(b);
			return b.length;
		}
		function tooBig(str) {
			return { ok: false, text: '盤の JSON が大きすぎます（' + enc.encode(str).length + ' バイト。' + x.pbl_const(25) + ' バイトまで）', warnings: [] };
		}
		function parseCall(fn, json, flags) {
			var n = putIn(json);
			if (n === null) return tooBig(json);
			var ok = fn(n, flags | 0) === 1;
			var text = readOut();
			return { ok: ok, text: text, warnings: (ok && text) ? text.split('\n') : [] };
		}

		var C = {};
		CONST_NAMES.forEach(function (name, i) { C[name] = x.pbl_const(i); });
		CONST2_NAMES.forEach(function (name, i) { C[name] = x.pbl_const(52 + i); });
		C.physics = PHYS_KEYS.map(function (key, i) {
			return { key: key, min: x.pbl_const(32 + 2 * i), max: x.pbl_const(33 + 2 * i) };
		});

		return {
			C: C,
			PHASE: PHASE,
			EV: EV,
			KEY: KEY,
			/* 既定の盤にする */
			setDefault: function () { x.pbl_default(); },
			/* JSON を今の盤にする。flags は C.JSON_*（編集中は CLAMP|GAP_WARN）。{ok, text（失敗は理由）, warnings[]}。失敗しても今の盤は変わらない */
			load: function (json, flags) { return parseCall(x.pbl_load, json, flags); },
			/* JSON の検査だけ（今の盤は変えない）。戻りは load と同じ */
			check: function (json, flags) { return parseCall(x.pbl_check, json, flags); },
			/* 今の盤を JSON にする（範囲に丸めた形）。{ok, text} */
			toJson: function () {
				var ok = x.pbl_to_json() === 1;
				return { ok: ok, text: readOut() };
			},
			/* すき間の検査。狭い部品は 1。配列の番号は JSON の並びと同じ */
			gap: function () {
				var bad = x.pbl_gap();
				var a = new Uint8Array(mem(), x.pbl_out_buf(), 34);
				return {
					bad: bad,
					bumper: Array.prototype.slice.call(a, 0, 16),
					target: Array.prototype.slice.call(a, 16, 28),
					aim: Array.prototype.slice.call(a, 28, 30),
					rampOut: Array.prototype.slice.call(a, 30, 32),
					sling: Array.prototype.slice.call(a, 32, 34)
				};
			},
			/* 当たった印・倒れた印のビット（kind 0=バンパー 1=ターゲット 2=狙い的 3=ランプ入口。4=ロールオーバー・5=スリングは state().flash2 のビット） */
			flashBit: function (kind, i) { return x.pbl_flash_bit(kind, i); },
			maskBit: function (kind, i) { return x.pbl_mask_bit(kind, i); },
			/* 試し打ち：今の盤で始める */
			start: function () { x.pbl_start(); },
			/* 1 ステップ（1/120 秒）。input は KEY のビット。出来事のビットを返す */
			step: function (input) { return x.pbl_step(input | 0); },
			/* 状態（STATE_NAMES のキーのオブジェクト。位置は 1/256 ドット。flash・events は読むと 0 に戻る） */
			state: function () {
				var a = new Int32Array(mem(), x.pbl_state(), x.pbl_state_len());
				var o = {};
				for (var i = 0; i < STATE_NAMES.length; i++) o[STATE_NAMES[i]] = a[i];
				return o;
			},
			/* 固定の形（壁・アーチ・フリッパーの軸・レーン。位置は 1/256 ドット） */
			geom: function () {
				var p = x.pbl_geom();
				var a = new Int32Array(mem(), p, x.pbl_geom_len());
				var n = a[0], k = 1, g = { walls: [] };
				for (var i = 0; i < n; i++, k += 4) g.walls.push([a[k], a[k + 1], a[k + 2], a[k + 3]]);
				g.archCx = a[k]; g.archCy = a[k + 1]; g.archR = a[k + 2];
				g.pivotLx = a[k + 3]; g.pivotRx = a[k + 4]; g.pivotY = a[k + 5];
				g.laneL = a[k + 6]; g.startX = a[k + 7]; g.startY = a[k + 8]; g.drainY = a[k + 9]; g.launchMax = a[k + 10];
				return g;
			},
			physicsVer: function () { return x.pbl_physics_ver(); }
		};
	}

	return { load: load, make: make, CONST_NAMES: CONST_NAMES, PHYS_KEYS: PHYS_KEYS, STATE_NAMES: STATE_NAMES, PHASE: PHASE, EV: EV, KEY: KEY };
});
