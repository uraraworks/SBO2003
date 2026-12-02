/* ========================================================================= */
/* ピンボール盤工房（/pinball-lab）の画面の動き（pinball-lab.js）					 */
/*   ・盤のモデル = 盤 JSON（docs/pinball-board-json.md）そのもの。編集のたびに JSON にして wasm へ渡し、	 */
/*     範囲に丸める・すき間を調べる・提案できる形か調べるのは wasm（C++）に任せる（JS では判定しない）	 */
/*   ・試し打ちは wasm の pbl_step を 120Hz 相当で呼ぶだけ（物理を JS で書き直さない）				 */
/*   ・作りかけは localStorage に自動で残す（失敗しても動く）									 */
/*   構成・API は docs/pinball-lab.md												 */
/* ========================================================================= */
(function () {
	'use strict';

	var Core = window.PinballLabCore;
	var STORE_KEY = 'pinball_lab_draft:v1';
	var api = null, C = null, FP = 256;
	var model = null;					/* 盤 JSON のオブジェクト（編集中の盤） */
	var geom = null;					/* 固定の形（壁・アーチ・フリッパーの軸） */
	var loadRes = { ok: true, text: '', warnings: [] };		/* 直近の wasm への反映の結果 */
	var strictRes = { ok: true, text: '' };					/* 提案できる形か（厳密な検査）の結果 */
	var metaErr = '';					/* 名前などだけが使えない時の理由 */
	var extraMsgs = [];					/* JSON を読み込んだ時に丸めた所（次の編集まで出す） */
	var gap = { bad: 0, bumper: [], target: [], aim: [], rampOut: [] };
	var sel = null;						/* { kind: 'bumper'|'target'|'aim'|'ramp', i } */
	var undoStack = [], undoKey = '', undoT = 0;
	var trial = false;
	var lastState = null;
	var dirty = true;
	var litUntil = {};					/* 当たった印のビット → 光らせる期限（ミリ秒） */
	var keys = { left: false, right: false, down: false };
	var padFlags = { left: false, right: false, down: false };
	var prevDown = false, lastTs = 0, acc = 0;
	var drag = null;
	var saveTimer = 0;
	var bgImg = new Image(), bgOn = true;
	var $ = function (id) { return document.getElementById(id); };
	var enc = new TextEncoder();

	var PHYS_LABEL = {
		gravity: '重力', eWall: '壁の反発', eArch: 'アーチの反発', eTarget: 'ターゲットの反発', eBumper: 'バンパーの反発',
		eFlipper: 'フリッパーの反発', bumperKick: 'バンパーの弾き（速さの下限）', flipPower: 'フリッパーの強さ（％）',
		launchPct: '打ち出しの強さ（％）', vMax: '球の速さの上限'
	};
	var BUMPER_ROLE = ['下側の左', '下側の右', '下側の真ん中', '上側の左', '上側の右', '上側の真ん中', '中ほどの左', '中ほどの右', 'フリッパーの上'];
	var KIND_NAME = { bumper: 'バンパー', target: 'ターゲット', aim: '狙い的', ramp: 'ランプ' };

	/* ------------------------------------------------------------------ */
	/* 小道具																*/
	/* ------------------------------------------------------------------ */
	function utf8len(s) { return enc.encode(s).length; }
	function clamp(n, lo, hi) { return n < lo ? lo : n > hi ? hi : n; }
	function snap2(n) { return Math.round(n / 2) * 2; }
	function segDist(px, py, x1, y1, x2, y2) {
		var dx = x2 - x1, dy = y2 - y1, l2 = dx * dx + dy * dy;
		var t = l2 ? clamp(((px - x1) * dx + (py - y1) * dy) / l2, 0, 1) : 0;
		var qx = x1 + t * dx, qy = y1 + t * dy;
		return Math.sqrt((px - qx) * (px - qx) + (py - qy) * (py - qy));
	}
	function clone(o) { return JSON.parse(JSON.stringify(o)); }
	function listOf(kind) { return kind === 'bumper' ? model.bumpers : kind === 'target' ? model.targets : kind === 'aim' ? model.aims : model.ramps; }
	function partOf(s) { return s ? listOf(s.kind)[s.i] : null; }
	function canOff(kind, i) {		/* 「使わない」を付けられる部品（docs/pinball-board-json.md 2.3） */
		return kind === 'bumper' ? i < C.SHAPE_BUMPERS : kind === 'target' ? i < C.SHAPE_TARGETS : true;
	}

	/* ------------------------------------------------------------------ */
	/* 盤を wasm へ反映する（範囲に丸める・すき間・提案できる形かは wasm の答え）	*/
	/* ------------------------------------------------------------------ */
	function sync(keepExtra) {
		var json = JSON.stringify(model);
		var flags = C.JSON_CLAMP | C.JSON_GAP_WARN;
		var r = api.load(json, flags);
		metaErr = '';
		if (!r.ok) {		/* 名前などが使えない時（制御文字・長すぎ）は、それだけ外して盤を反映する */
			var m2 = clone(model);
			m2.name = ''; m2.author = ''; m2.description = '';
			var r2 = api.load(JSON.stringify(m2), flags);
			if (r2.ok) { metaErr = r.text; r = r2; }
		}
		loadRes = r;
		if (r.ok) gap = api.gap();
		strictRes = api.check(json, C.JSON_NAME_REQUIRED);
		if (!keepExtra) extraMsgs = [];
		renderMessages();
		dirty = true;
		scheduleSave();
	}
	function renderMessages() {
		var ul = $('msgs'), items = [];
		if (!loadRes.ok) items.push(['err', '盤を反映できません: ' + loadRes.text]);
		if (metaErr) items.push(['err', metaErr]);
		loadRes.warnings.forEach(function (w) { items.push(['warn', w]); });
		extraMsgs.forEach(function (w) { items.push(['warn', w]); });
		if (strictRes.ok) {
			items.push(['ok', 'この盤は、提案に出せる形です（厳密な検査を通りました）。']);
		} else {
			items.push(['info', '提案に出すには直す所があります: ' + strictRes.text]);
		}
		ul.textContent = '';
		items.forEach(function (it) {
			var li = document.createElement('li');
			li.className = it[0];
			li.textContent = it[1];
			ul.appendChild(li);
		});
	}

	/* ------------------------------------------------------------------ */
	/* 元に戻す・自動保存														*/
	/* ------------------------------------------------------------------ */
	function pushUndo(str, key) {
		var now = Date.now();
		if (key && key === undoKey && now - undoT < 1000) { undoT = now; return; }
		undoStack.push(str);
		if (undoStack.length > 60) undoStack.shift();
		undoKey = key || '';
		undoT = now;
		updateButtons();
	}
	/* モデルを変える操作。変わったら元に戻せるようにして、反映する */
	function edit(fn, key) {
		if (trial) { say('試し打ちを止めると編集できます'); return false; }
		var before = JSON.stringify(model), selBefore = JSON.stringify(sel);
		fn();
		if (JSON.stringify(model) === before) return false;
		pushUndo(before, key);
		sync();
		afterEdit(selBefore);
		return true;
	}
	/* 編集のあとの画面の更新。入力欄を打っている最中に作り直さないよう、選択が変わった時だけ部品の欄を作り直す */
	function afterEdit(selBefore) {
		if (JSON.stringify(sel) !== selBefore) renderSel(); else updateSelValues();
		updatePhysValues();
		updateMeta();
		updateButtons();
		dirty = true;
	}
	function undo() {
		if (trial || !undoStack.length) return;
		model = JSON.parse(undoStack.pop());
		undoKey = '';
		fixSel();
		sync();
		refreshUi();
	}
	function scheduleSave() {
		if (saveTimer) clearTimeout(saveTimer);
		saveTimer = setTimeout(function () {
			saveTimer = 0;
			try {
				localStorage.setItem(STORE_KEY, JSON.stringify({ v: 1, at: Date.now(), board: model }));
			} catch (e) { /* 保存できなくても動く */ }
		}, 300);
	}
	function restore() {
		var raw = null;
		try { raw = localStorage.getItem(STORE_KEY); } catch (e) { raw = null; }
		if (!raw) return '';
		try {
			var d = JSON.parse(raw);
			var r = api.load(JSON.stringify(d.board), C.JSON_CLAMP | C.JSON_GAP_WARN);
			if (!r.ok) return '前回の作りかけを読めなかったので、標準の盤から始めます（' + r.text + '）';
			model = JSON.parse(api.toJson().text);
			var t = new Date(d.at);
			return '前回の続きから開きました（' + (t.getMonth() + 1) + '/' + t.getDate() + ' ' + t.getHours() + ':' + ('0' + t.getMinutes()).slice(-2) + ' に保存）';
		} catch (e) {
			return '';
		}
	}

	/* ------------------------------------------------------------------ */
	/* 部品を足す・消す・使う											*/
	/* ------------------------------------------------------------------ */
	/* 空いている場所を、wasm のすき間検査で探す（今より悪くならない最初の場所。盤の中ほどから外へ） */
	function findFree(kind) {
		var cands = [], x, y, base = gap.bad, found = null, i;
		var cx = 80, cy = 230;
		if (kind === 'bumper') {
			for (x = C.BX_MIN; x <= C.BX_MAX; x += 4) for (y = C.Y_MIN; y <= C.Y_MAX; y += 4) cands.push([x, y]);
		} else {
			for (x = C.TX_MIN; x + 16 <= C.TX_MAX; x += 4) for (y = C.Y_MIN; y <= C.Y_MAX; y += 4) cands.push([x, y]);
		}
		cands.sort(function (a, b) {
			var da = (a[0] - cx) * (a[0] - cx) + (a[1] - cy) * (a[1] - cy), db = (b[0] - cx) * (b[0] - cx) + (b[1] - cy) * (b[1] - cy);
			return da - db;
		});
		for (i = 0; i < cands.length && !found; i++) {
			var m = clone(model), c = cands[i];
			if (kind === 'bumper') m.bumpers.push({ x: c[0], y: c[1] }); else m.targets.push({ x1: c[0], x2: c[0] + 16, y: c[1] });
			if (api.load(JSON.stringify(m), C.JSON_CLAMP | C.JSON_GAP_WARN).ok && api.gap().bad <= base) found = c;
		}
		sync(true);		/* 試しに読んだ盤を、今の盤に戻す */
		return found;
	}
	function addPart(kind) {
		if (trial) { say('試し打ちを止めると編集できます'); return; }
		var list = listOf(kind), max = kind === 'bumper' ? C.BUMPERS_MAX : C.TARGETS_MAX;
		if (list.length >= max) { say(KIND_NAME[kind] + 'は ' + max + ' 個までです'); return; }
		var c = findFree(kind);
		if (!c) { c = [80, 230]; say('空いている場所が見つからないので、真ん中に足しました。動かして直してください'); }
		edit(function () {
			if (kind === 'bumper') model.bumpers.push({ x: c[0], y: c[1] }); else model.targets.push({ x1: c[0], x2: c[0] + 16, y: c[1] });
			sel = { kind: kind, i: list.length - 1 };
		});
	}
	function delSel() {
		if (trial) { say('試し打ちを止めると編集できます'); return; }
		if (!sel) { say('消す部品を選んでください'); return; }
		if (sel.kind !== 'bumper' && sel.kind !== 'target') {
			say('狙い的・ランプは消せません。「この部品を使う」をはずすと、使わない部品になります');
			return;
		}
		edit(function () {
			listOf(sel.kind).splice(sel.i, 1);		/* 後ろの部品が前へ詰まる（使わない指定も一緒に動く） */
			sel = null;
		});
	}
	function fixSel() {
		if (sel && !partOf(sel)) sel = null;
	}

	/* ------------------------------------------------------------------ */
	/* 盤の表示																*/
	/* ------------------------------------------------------------------ */
	var cv, ctx;
	function lit(bit, now) { return litUntil[bit] && litUntil[bit] > now; }
	function draw() {
		var now = performance.now();
		var dpr = window.devicePixelRatio || 1;
		var pw = Math.max(1, Math.round(cv.clientWidth * dpr)), ph = Math.max(1, Math.round(cv.clientHeight * dpr));
		if (cv.width !== pw || cv.height !== ph) { cv.width = pw; cv.height = ph; }
		var s = pw / 160, i, st = lastState || {};
		ctx.setTransform(s, 0, 0, s, 0, 0);
		ctx.fillStyle = '#161c28';
		ctx.fillRect(0, 0, 160, 448);
		if (bgOn && bgImg.complete && bgImg.naturalWidth) {
			ctx.globalAlpha = 0.3;
			ctx.imageSmoothingEnabled = false;
			ctx.drawImage(bgImg, 0, 0, 160, 448);
			ctx.globalAlpha = 1;
		}
		ctx.lineCap = 'round'; ctx.lineJoin = 'round'; ctx.setLineDash([]);
		/* 固定の形 */
		if (geom) {
			ctx.strokeStyle = '#9aa0a6'; ctx.lineWidth = 2;
			ctx.beginPath();
			geom.walls.forEach(function (w) { ctx.moveTo(w[0] / FP, w[1] / FP); ctx.lineTo(w[2] / FP, w[3] / FP); });
			ctx.stroke();
			ctx.beginPath();
			ctx.arc(geom.archCx / FP, geom.archCy / FP, geom.archR / FP, Math.PI, 2 * Math.PI);
			ctx.stroke();
			ctx.strokeStyle = 'rgba(255,255,255,0.12)'; ctx.lineWidth = 1; ctx.setLineDash([3, 3]);
			ctx.beginPath(); ctx.moveTo(geom.pivotLx / FP - 8, geom.drainY / FP); ctx.lineTo(geom.pivotRx / FP + 8, geom.drainY / FP); ctx.stroke();
			ctx.setLineDash([]);
			/* フリッパー */
			ctx.strokeStyle = '#e8e8e8'; ctx.lineWidth = 2 * C.FLIP_R / FP;
			ctx.beginPath();
			ctx.moveTo(geom.pivotLx / FP, geom.pivotY / FP); ctx.lineTo((st.tipLx || geom.pivotLx + 25 * FP) / FP, (st.tipLy || geom.pivotY + 14 * FP) / FP);
			ctx.moveTo(geom.pivotRx / FP, geom.pivotY / FP); ctx.lineTo((st.tipRx || geom.pivotRx - 25 * FP) / FP, (st.tipRy || geom.pivotY + 14 * FP) / FP);
			ctx.stroke();
		}
		/* 部品 */
		var mask = st.targetMask || 0;
		for (i = 0; i < model.targets.length; i++) {
			partLine(model.targets[i], '#f0b84a', 'target', i, trial && ((mask >>> api.maskBit(1, i)) & 1), lit(api.flashBit(1, i), now));
		}
		for (i = 0; i < model.aims.length; i++) {
			partLine(model.aims[i], '#4cc3ff', 'aim', i, trial && ((mask >>> api.maskBit(2, i)) & 1), lit(api.flashBit(2, i), now));
		}
		for (i = 0; i < model.ramps.length; i++) rampDraw(model.ramps[i], i, lit(api.flashBit(3, i), now));
		for (i = 0; i < model.bumpers.length; i++) {
			var b = model.bumpers[i], isSel = !trial && sel && sel.kind === 'bumper' && sel.i === i, bad = gap.bumper[i];
			var r = C.BUMPER_R / FP;
			ctx.save();
			if (b.off) { ctx.globalAlpha = 0.7; ctx.setLineDash([2, 2]); }
			ctx.lineWidth = 2;
			ctx.strokeStyle = bad ? '#ff3030' : '#ff9a5c';
			ctx.fillStyle = b.off ? 'rgba(0,0,0,0)' : lit(api.flashBit(0, i), now) ? '#ffe0cc' : bad ? 'rgba(255,48,48,0.5)' : 'rgba(255,154,92,0.35)';
			ctx.beginPath(); ctx.arc(b.x, b.y, r, 0, 2 * Math.PI); ctx.fill(); ctx.stroke();
			ctx.restore();
			if (isSel) { ctx.strokeStyle = '#fff'; ctx.lineWidth = 1; ctx.beginPath(); ctx.arc(b.x, b.y, r + 2.5, 0, 2 * Math.PI); ctx.stroke(); }
		}
		/* ボール */
		if (trial && lastState) {
			var inRamp = st.ramp > 0;
			ctx.fillStyle = inRamp ? 'rgba(255,255,255,0.3)' : '#fff';
			ctx.beginPath(); ctx.arc(st.ballX / FP, st.ballY / FP, C.BALL_R / FP, 0, 2 * Math.PI); ctx.fill();
			if (st.phase === Core.PHASE.OVER) {
				ctx.fillStyle = 'rgba(0,0,0,0.6)'; ctx.fillRect(10, 190, 140, 56);
				ctx.fillStyle = '#fff'; ctx.font = 'bold 13px sans-serif'; ctx.textAlign = 'center';
				ctx.fillText('おしまい  ' + (st.score >>> 0) + ' 点', 80, 214);
				ctx.font = '10px sans-serif'; ctx.fillText('↓（打ち出し）でもう一度', 80, 234);
			}
		}
		dirty = false;
	}
	function partLine(p, color, kind, i, down, isLit) {
		var isSel = !trial && sel && sel.kind === kind && sel.i === i;
		var bad = kind === 'target' ? gap.target[i] : gap.aim[i];
		ctx.save();
		ctx.lineCap = 'round';
		ctx.lineWidth = 2 * C.TARGET_R / FP;
		if (p.off) { ctx.globalAlpha = 0.7; ctx.setLineDash([2, 2]); ctx.lineWidth = 1.5; }
		else if (down) ctx.globalAlpha = 0.25;
		ctx.strokeStyle = bad ? '#ff3030' : isLit ? '#fff' : color;
		ctx.beginPath(); ctx.moveTo(p.x1, p.y); ctx.lineTo(p.x2, p.y); ctx.stroke();
		ctx.restore();
		if (isSel) handles(p.x1, p.x2, p.y);
	}
	function handles(x1, x2, y) {
		ctx.fillStyle = '#fff';
		ctx.fillRect(Math.min(x1, x2) - 2.5, y - 2.5, 5, 5);
		ctx.fillRect(Math.max(x1, x2) - 2.5, y - 2.5, 5, 5);
	}
	function rampDraw(p, i, isLit) {
		var isSel = !trial && sel && sel.kind === 'ramp' && sel.i === i, bad = gap.rampOut[i];
		var col = '#6fdc8c';
		ctx.save();
		if (p.off) { ctx.globalAlpha = 0.7; ctx.setLineDash([2, 2]); }
		ctx.lineCap = 'round';
		ctx.lineWidth = p.off ? 1.5 : 4;
		ctx.strokeStyle = isLit ? '#fff' : col;
		ctx.beginPath(); ctx.moveTo(p.x1, p.y); ctx.lineTo(p.x2, p.y); ctx.stroke();
		/* 入口から出口へのつながりと、出口の速さの向き */
		ctx.lineWidth = 1; ctx.setLineDash([2, 3]); ctx.strokeStyle = 'rgba(111,220,140,0.55)';
		ctx.beginPath(); ctx.moveTo((p.x1 + p.x2) / 2, p.y); ctx.lineTo(p.out.x, p.out.y); ctx.stroke();
		ctx.setLineDash(p.off ? [2, 2] : []);
		ctx.strokeStyle = bad ? '#ff3030' : col; ctx.lineWidth = 2;
		ctx.beginPath(); ctx.arc(p.out.x, p.out.y, 4.5, 0, 2 * Math.PI); ctx.stroke();
		var ax = p.out.x + p.v.x / FP * 12, ay = p.out.y + p.v.y / FP * 12;
		ctx.beginPath(); ctx.moveTo(p.out.x, p.out.y); ctx.lineTo(ax, ay); ctx.stroke();
		ctx.restore();
		if (isSel) { handles(p.x1, p.x2, p.y); ctx.strokeStyle = '#fff'; ctx.lineWidth = 1; ctx.beginPath(); ctx.arc(p.out.x, p.out.y, 7, 0, 2 * Math.PI); ctx.stroke(); }
	}

	/* ------------------------------------------------------------------ */
	/* 盤の上のポインタ（マウス・タッチ・ペン。1 本指でドラッグ）					*/
	/* ------------------------------------------------------------------ */
	function toDesign(e) {
		var r = cv.getBoundingClientRect();
		return { x: (e.clientX - r.left) / r.width * 160, y: (e.clientY - r.top) / r.height * 448 };
	}
	function hitTest(x, y, touch) {
		var tol = touch ? 9 : 5, i, p, d;
		if (sel && sel.kind === 'ramp') {		/* 選んでいるランプの出口 */
			p = model.ramps[sel.i];
			if (p && Math.hypot(x - p.out.x, y - p.out.y) <= (touch ? 11 : 7)) return { kind: 'ramp', i: sel.i, mode: 'out' };
		}
		for (i = model.bumpers.length - 1; i >= 0; i--) {
			p = model.bumpers[i];
			if (Math.hypot(x - p.x, y - p.y) <= C.BUMPER_R / FP + (touch ? 3 : 1)) return { kind: 'bumper', i: i, mode: 'move' };
		}
		var lines = [['ramp', model.ramps], ['aim', model.aims], ['target', model.targets]], k;
		for (k = 0; k < lines.length; k++) {
			for (i = lines[k][1].length - 1; i >= 0; i--) {
				p = lines[k][1][i];
				if (lines[k][0] === 'ramp' && Math.hypot(x - p.out.x, y - p.out.y) <= 5) return { kind: 'ramp', i: i, mode: 'out' };
				d = segDist(x, y, p.x1, p.y, p.x2, p.y);
				if (d <= tol) {
					var mode = 'move';
					if (Math.abs(p.x2 - p.x1) > 14) {
						if (Math.hypot(x - p.x1, y - p.y) <= tol - 1) mode = 'end1';
						else if (Math.hypot(x - p.x2, y - p.y) <= tol - 1) mode = 'end2';
					}
					return { kind: lines[k][0], i: i, mode: mode };
				}
			}
		}
		return null;
	}
	function onDown(e) {
		if (trial) return;
		e.preventDefault();
		var pos = toDesign(e), h = hitTest(pos.x, pos.y, e.pointerType === 'touch');
		if (!h) { sel = null; refreshUi(); dirty = true; return; }
		sel = { kind: h.kind, i: h.i };
		drag = { mode: h.mode, sx: pos.x, sy: pos.y, start: clone(partOf(sel)), snap: JSON.stringify(model), moved: false, id: e.pointerId };
		try { cv.setPointerCapture(e.pointerId); } catch (err) { /* なくても動く */ }
		refreshUi();
		dirty = true;
	}
	function onMove(e) {
		if (!drag || e.pointerId !== drag.id) return;
		e.preventDefault();
		var pos = toDesign(e), dx = pos.x - drag.sx, dy = pos.y - drag.sy, p = partOf(sel), s = drag.start;
		if (!p) return;
		if (drag.mode === 'move') {
			if (sel.kind === 'bumper') {
				p.x = clamp(snap2(s.x + dx), C.BX_MIN, C.BX_MAX);
				p.y = clamp(snap2(s.y + dy), C.Y_MIN, C.Y_MAX);
			} else {
				var lo = Math.min(s.x1, s.x2), hi = Math.max(s.x1, s.x2);
				var ndx = clamp(snap2(lo + dx) - lo, C.TX_MIN - lo, C.TX_MAX - hi);
				p.x1 = s.x1 + ndx; p.x2 = s.x2 + ndx;
				p.y = clamp(snap2(s.y + dy), C.Y_MIN, C.Y_MAX);
			}
		} else if (drag.mode === 'end1') {
			p.x1 = clamp(snap2(s.x1 + dx), C.TX_MIN, C.TX_MAX);
		} else if (drag.mode === 'end2') {
			p.x2 = clamp(snap2(s.x2 + dx), C.TX_MIN, C.TX_MAX);
		} else if (drag.mode === 'out') {
			p.out.x = clamp(snap2(s.out.x + dx), C.BX_MIN, C.BX_MAX);
			p.out.y = clamp(snap2(s.out.y + dy), C.Y_MIN, C.Y_MAX);
		}
		if (drag.moved || JSON.stringify(p) !== JSON.stringify(s)) {
			if (!drag.moved) { drag.moved = true; pushUndo(drag.snap); }
			sync();
			updateSelValues();
		}
	}
	function onUp(e) {
		if (drag && e.pointerId === drag.id) {
			try { cv.releasePointerCapture(e.pointerId); } catch (err) { /* なくても動く */ }
			drag = null;
		}
	}

	/* ------------------------------------------------------------------ */
	/* 右側の入力欄（選んだ部品・物理・名前など）								*/
	/* ------------------------------------------------------------------ */
	function say(msg) {
		$('say').textContent = msg;
	}
	function jsay(msg) {		/* JSON の操作の結果（JSON の欄の下と、盤の下の両方に出す） */
		$('json-msg').textContent = msg;
		say(msg);
	}
	function numberField(label, rangeMin, rangeMax, getv, setv, key) {
		var wrap = document.createElement('div');
		var lab = document.createElement('label');
		lab.className = 'f';
		lab.textContent = label + ' ';
		var rng = document.createElement('span');
		rng.className = 'rng';
		rng.textContent = rangeMin + '〜' + rangeMax;
		lab.appendChild(rng);
		var inp = document.createElement('input');
		inp.type = 'number'; inp.inputMode = 'numeric'; inp.min = rangeMin; inp.max = rangeMax; inp.step = 1;
		inp.value = getv();
		inp.dataset.key = key;
		inp.disabled = trial;
		inp.addEventListener('input', function () {
			var n = parseInt(inp.value, 10);
			if (isNaN(n)) return;
			edit(function () { setv(clamp(n, rangeMin, rangeMax)); }, 'f:' + key);
		});
		inp.addEventListener('change', function () { inp.value = getv(); });
		inp.addEventListener('blur', function () { inp.value = getv(); });
		wrap.appendChild(lab); wrap.appendChild(inp);
		wrap._get = getv; wrap._input = inp;
		return wrap;
	}
	var selInputs = [];
	function renderSel() {
		var box = $('sel');
		box.textContent = '';
		selInputs = [];
		var p = partOf(sel);
		if (!p) {
			var n = document.createElement('p');
			n.className = 'note';
			n.textContent = '盤の部品を選ぶとここで数字を直せます。';
			box.appendChild(n);
			return;
		}
		var t = document.createElement('p');
		t.className = 'sel-title';
		t.textContent = KIND_NAME[sel.kind] + ' ' + (sel.i + 1) +
			(sel.kind === 'bumper' && sel.i < BUMPER_ROLE.length ? '（' + BUMPER_ROLE[sel.i] + '）' :
				sel.kind === 'bumper' ? '（足した分）' : sel.kind === 'target' ? (sel.i < 3 ? '（下側）' : sel.i < 6 ? '（上側）' : '（足した分）') :
					'（' + (sel.i === 0 ? '左' : '右') + '）');
		box.appendChild(t);
		var grid = document.createElement('div');
		grid.className = 'grid3';
		var kind = sel.kind, idx = sel.i;
		function fld(label, mn, mx, path) {
			var f = numberField(label, mn, mx, function () {
				var q = partOf({ kind: kind, i: idx }); if (!q) return 0;
				for (var k = 0; k < path.length; k++) q = q[path[k]];
				return q;
			}, function (v) {
				var q = partOf({ kind: kind, i: idx }); if (!q) return;
				for (var k = 0; k < path.length - 1; k++) q = q[path[k]];
				q[path[path.length - 1]] = v;
			}, kind + idx + path.join('.'));
			selInputs.push(f);
			grid.appendChild(f);
		}
		if (kind === 'bumper') {
			fld('x', C.BX_MIN, C.BX_MAX, ['x']); fld('y', C.Y_MIN, C.Y_MAX, ['y']);
		} else {
			fld('x1', C.TX_MIN, C.TX_MAX, ['x1']); fld('x2', C.TX_MIN, C.TX_MAX, ['x2']); fld('y', C.Y_MIN, C.Y_MAX, ['y']);
			if (kind === 'ramp') {
				fld('出口 x', C.BX_MIN, C.BX_MAX, ['out', 'x']); fld('出口 y', C.Y_MIN, C.Y_MAX, ['out', 'y']);
				fld('出る速さ x', -C.RAMPV_MAX, C.RAMPV_MAX, ['v', 'x']); fld('出る速さ y', -C.RAMPV_MAX, C.RAMPV_MAX, ['v', 'y']);
			}
		}
		box.appendChild(grid);
		var lab = document.createElement('label');
		lab.className = 'check';
		var chk = document.createElement('input');
		chk.type = 'checkbox';
		chk.checked = !p.off;
		chk.disabled = trial || !canOff(kind, idx);
		chk.addEventListener('change', function () {
			edit(function () {
				var q = partOf({ kind: kind, i: idx });
				if (chk.checked) delete q.off; else q.off = true;
			});
		});
		var sp = document.createElement('span');
		sp.textContent = 'この部品を使う';
		lab.appendChild(chk); lab.appendChild(sp);
		box.appendChild(lab);
		if (!canOff(kind, idx)) {
			var nt = document.createElement('p');
			nt.className = 'note';
			nt.textContent = '足した部品は「使わない」にできません（使わないなら消します）。';
			box.appendChild(nt);
		}
		if (kind === 'ramp') {
			var nr = document.createElement('p');
			nr.className = 'note';
			nr.textContent = '出口は盤の○印、出る速さは○から伸びる線の向きです（1 ステップあたりの 1/256 ドット。縦のマイナスが上向き）。';
			box.appendChild(nr);
		}
	}
	function updateSelValues() {		/* ドラッグ中などは、入力欄の値だけ更新する */
		selInputs.forEach(function (f) {
			if (document.activeElement !== f._input) f._input.value = f._get();
		});
	}
	function renderPhys() {
		var box = $('phys');
		box.textContent = '';
		C.physics.forEach(function (ph) {
			var f = numberField(PHYS_LABEL[ph.key], ph.min, ph.max, function () { return model.physics[ph.key]; },
				function (v) { model.physics[ph.key] = v; }, 'phys.' + ph.key);
			f._input.classList.add('edit-ctl');
			box.appendChild(f);
		});
	}
	function updatePhysValues() {
		Array.prototype.forEach.call($('phys').querySelectorAll('input'), function (inp, i) {
			if (document.activeElement !== inp) inp.value = model.physics[C.physics[i].key];
			inp.disabled = trial;
		});
	}
	function bindText(id, cntId, key, max) {
		var inp = $(id);
		inp.addEventListener('input', function () {
			var v = inp.value;
			if (utf8len(v) > max) {		/* 長すぎる分は削る（バイト数の上限） */
				var a = Array.from(v);
				while (a.length && utf8len(a.join('')) > max) a.pop();
				v = a.join('');
				inp.value = v;
			}
			$(cntId).textContent = utf8len(v);
			edit(function () { model[key] = v; }, 't:' + key);
		});
	}
	function updateMeta() {
		[['in-name', 'cnt-name', 'name'], ['in-author', 'cnt-author', 'author'], ['in-desc', 'cnt-desc', 'description']].forEach(function (a) {
			var el = $(a[0]);
			if (document.activeElement !== el) el.value = model[a[2]] || '';
			$(a[1]).textContent = utf8len(el.value);
			el.disabled = trial;
		});
	}
	function updateButtons() {
		$('btn-undo').disabled = trial || !undoStack.length;
		$('btn-add-bumper').disabled = trial || model.bumpers.length >= C.BUMPERS_MAX;
		$('btn-add-target').disabled = trial || model.targets.length >= C.TARGETS_MAX;
		$('btn-del').disabled = trial || !(sel && (sel.kind === 'bumper' || sel.kind === 'target'));
		$('btn-reset').disabled = trial;
		$('btn-import').disabled = trial;
		$('btn-add-bumper').textContent = 'バンパーを足す（' + model.bumpers.length + '/' + C.BUMPERS_MAX + '）';
		$('btn-add-target').textContent = 'ターゲットを足す（' + model.targets.length + '/' + C.TARGETS_MAX + '）';
	}
	function refreshUi() {
		renderSel();
		updatePhysValues();
		updateMeta();
		updateButtons();
		dirty = true;
	}

	/* ------------------------------------------------------------------ */
	/* JSON の書き出し・読み込み												*/
	/* ------------------------------------------------------------------ */
	function copyText(text, ta) {
		if (navigator.clipboard && navigator.clipboard.writeText) {
			return navigator.clipboard.writeText(text).then(function () { return true; }, function () { return legacyCopy(ta); });
		}
		return Promise.resolve(legacyCopy(ta));
	}
	function legacyCopy(ta) {
		try { ta.focus(); ta.select(); return document.execCommand('copy'); } catch (e) { return false; }
	}
	function doExport() {
		var t = api.toJson(), ta = $('json');
		if (!t.ok) { jsay('書き出せません: ' + t.text); return; }
		ta.value = t.text;
		copyText(t.text, ta).then(function (ok) {
			jsay(ok ? '書き出して、クリップボードにコピーしました。' : '書き出しました。上の欄を選んで、コピーしてください。');
			if (!ok) { ta.focus(); ta.select(); }
		});
	}
	function doImport() {
		if (trial) { jsay('試し打ちを止めると読み込めます'); return; }
		var text = $('json').value;
		var r = api.load(text, C.JSON_CLAMP | C.JSON_GAP_WARN);
		if (!r.ok) {
			jsay('読み込めません: ' + r.text);
			extraMsgs = ['読み込めませんでした（今の盤はそのままです）: ' + r.text];
			sync(true);
			return;
		}
		var before = JSON.stringify(model);
		var t = api.toJson();
		pushUndo(before);
		model = JSON.parse(t.text);
		sel = null;
		extraMsgs = r.warnings.filter(function (w) { return w.indexOf('配置のすき間') !== 0; }).map(function (w) { return '読み込み時に丸めた所: ' + w; });
		sync(true);
		refreshUi();
		jsay('読み込みました。' + (extraMsgs.length ? '範囲に丸めた所があります（検査の結果を見てください）。' : ''));
	}
	function doReset() {
		if (trial) return;
		if (!window.confirm('配置・物理・名前をすべて標準の盤に戻します。よろしいですか？（「元に戻す」で取り消せます）')) return;
		edit(function () {
			api.setDefault();
			model = JSON.parse(api.toJson().text);
			sel = null;
		});
	}

	/* ------------------------------------------------------------------ */
	/* 試し打ち																*/
	/* ------------------------------------------------------------------ */
	function setTrial(on) {
		trial = on;
		drag = null;
		if (on) sync(true);
		api.start();
		lastState = api.state();
		litUntil = {};
		lastTs = 0; acc = 0; prevDown = false;
		keys.left = keys.right = keys.down = false;
		padFlags.left = padFlags.right = padFlags.down = false;
		var b = $('btn-trial');
		b.textContent = on ? '試し打ちを止める' : '試し打ち';
		b.classList.toggle('on', on);
		$('statbar').hidden = !on;
		$('pad').hidden = !on;
		/* キーの案内は試し打ちの外でも常に表示する */
		$('gauge').hidden = !on;
		$('edit-help').hidden = on;
		cv.classList.toggle('edit', !on);
		refreshUi();
		updateStats(true);
	}
	var lastStat = '';
	function updateStats(force) {
		var st = lastState;
		if (!st) return;
		var key = [st.score >>> 0, st.ballNo, st.ballsTotal, st.drains, st.combo, st.phase].join(',');
		if (key === lastStat && !force) return;
		lastStat = key;
		$('st-score').textContent = st.score >>> 0;
		$('st-ball').textContent = st.ballNo;
		$('st-balls').textContent = st.ballsTotal;
		$('st-drains').textContent = st.drains;
		$('st-combo').textContent = st.combo > 1 ? st.combo + ' コンボ' : '';
	}
	function inputMask() {
		return ((keys.left || padFlags.left) ? Core.KEY.LEFT : 0) | ((keys.right || padFlags.right) ? Core.KEY.RIGHT : 0) |
			((keys.down || padFlags.down) ? Core.KEY.DOWN : 0);
	}
	function frame(ts) {
		requestAnimationFrame(frame);
		if (trial) {
			var dt = lastTs ? Math.min(100, ts - lastTs) : 0;
			lastTs = ts;
			var mask = inputMask(), down = (mask & Core.KEY.DOWN) !== 0;
			if (lastState && lastState.phase === Core.PHASE.OVER && prevDown && !down) {		/* 終了後は、打ち出しを離すともう一度 */
				api.start();
				litUntil = {};
				acc = 0;
			}
			prevDown = down;
			acc += dt * C.STEP_HZ / 1000;
			var n = Math.floor(acc);
			acc -= n;
			if (n > 30) n = 30;
			for (var i = 0; i < n; i++) api.step(mask);
			lastState = api.state();
			var fl = lastState.flash >>> 0;
			for (var b = 0; b < 32 && fl; b++) {
				if ((fl >>> b) & 1) litUntil[b] = ts + 200;
			}
			updateStats(false);
			$('gauge-bar').style.width = (lastState.phase === Core.PHASE.READY ? lastState.chargePct : 0) + '%';
			dirty = true;
		}
		if (dirty) draw();
	}

	/* ------------------------------------------------------------------ */
	/* キー・画面ボタン														*/
	/* ------------------------------------------------------------------ */
	function typing(e) {
		var t = e.target;
		return t && ((t.tagName === 'INPUT' && t.type !== 'checkbox') || t.tagName === 'TEXTAREA' || t.tagName === 'SELECT');
	}
	var moveKeyT = 0;
	function onKey(e, isDown) {
		if (typing(e) || e.ctrlKey || e.metaKey || e.altKey) return;
		var k = e.key;
		if (trial) {
			/* 日本語入力が ON でも効くよう、文字ではなく物理キー（e.code）で見る */
			var c = e.code;
			if (c === 'KeyX' || c === 'KeyZ' || c === 'KeyA' || c === 'ArrowLeft' || c === 'ShiftLeft') keys.left = isDown;
			else if (c === 'Period' || c === 'Slash' || c === 'KeyL' || c === 'ArrowRight' || c === 'ShiftRight' || c === 'KeyC') keys.right = isDown;
			else if (c === 'ArrowDown' || c === 'Space') keys.down = isDown;
			else return;
			e.preventDefault();
			return;
		}
		if (!isDown) return;
		if (k === 'Delete' || k === 'Backspace') { if (sel) { e.preventDefault(); delSel(); } return; }
		var dx = k === 'ArrowLeft' ? -1 : k === 'ArrowRight' ? 1 : 0, dy = k === 'ArrowUp' ? -1 : k === 'ArrowDown' ? 1 : 0;
		if (!(dx || dy) || !sel) return;
		e.preventDefault();
		var s = sel;
		edit(function () {
			var p = partOf(s);
			if (!p) return;
			if (s.kind === 'bumper') {
				p.x = clamp(p.x + dx, C.BX_MIN, C.BX_MAX); p.y = clamp(p.y + dy, C.Y_MIN, C.Y_MAX);
			} else {
				var lo = Math.min(p.x1, p.x2), hi = Math.max(p.x1, p.x2);
				var ndx = clamp(dx, C.TX_MIN - lo, C.TX_MAX - hi);
				p.x1 += ndx; p.x2 += ndx; p.y = clamp(p.y + dy, C.Y_MIN, C.Y_MAX);
			}
		}, 'arrow');
		updateSelValues();
	}
	function bindPad(id, flag) {
		var el = $(id);
		function set(v, e) {
			if (e) e.preventDefault();
			padFlags[flag] = v;
			el.classList.toggle('hold', v);
		}
		el.addEventListener('pointerdown', function (e) { try { el.setPointerCapture(e.pointerId); } catch (err) { /* なくても動く */ } set(true, e); });
		el.addEventListener('pointerup', function (e) { set(false, e); });
		el.addEventListener('pointercancel', function (e) { set(false, e); });
		el.addEventListener('lostpointercapture', function () { set(false); });
		el.addEventListener('contextmenu', function (e) { e.preventDefault(); });
	}

	/* ------------------------------------------------------------------ */
	/* 起動																	*/
	/* ------------------------------------------------------------------ */
	function assetUrl(name) {
		var v = window.SBO_ASSET_VER && window.SBO_ASSET_VER[name];
		return name + (v ? '?v=' + v : '');
	}
	function start() {
		cv = $('board');
		ctx = cv.getContext('2d');
		fetch(assetUrl('pinball_lab.wasm')).then(function (res) {
			if (!res.ok) throw new Error('wasm を読み込めません（' + res.status + '）');
			return res.arrayBuffer();
		}).then(function (bytes) {
			return Core.load(bytes);
		}).then(function (a) {
			api = a; C = a.C; FP = C.FP;
			api.setDefault();
			model = JSON.parse(api.toJson().text);
			var note = restore();
			$('loading').hidden = true;
			$('app').hidden = false;
			renderPhys();
			sync();
			geom = api.geom();
			api.start();
			lastState = api.state();
			refreshUi();
			if (note) say(note);
			bgImg.onload = function () { dirty = true; };
			bgImg.src = assetUrl('admin-grp/pinball_bg.png');
			bindEvents();
			requestAnimationFrame(frame);
		}).catch(function (e) {
			$('loading').textContent = '読み込めませんでした: ' + (e && e.message ? e.message : e);
		});
	}
	function bindEvents() {
		cv.classList.add('edit');
		cv.addEventListener('pointerdown', onDown);
		cv.addEventListener('pointermove', onMove);
		cv.addEventListener('pointerup', onUp);
		cv.addEventListener('pointercancel', onUp);
		cv.addEventListener('contextmenu', function (e) { e.preventDefault(); });
		window.addEventListener('keydown', function (e) { onKey(e, true); });
		window.addEventListener('keyup', function (e) { onKey(e, false); });
		window.addEventListener('blur', function () { keys.left = keys.right = keys.down = false; });
		window.addEventListener('resize', function () { dirty = true; });
		$('btn-trial').addEventListener('click', function () { setTrial(!trial); });
		$('btn-add-bumper').addEventListener('click', function () { addPart('bumper'); });
		$('btn-add-target').addEventListener('click', function () { addPart('target'); });
		$('btn-del').addEventListener('click', delSel);
		$('btn-undo').addEventListener('click', undo);
		$('btn-reset').addEventListener('click', doReset);
		$('btn-export').addEventListener('click', doExport);
		$('btn-import').addEventListener('click', doImport);
		$('chk-bg').addEventListener('change', function () { bgOn = $('chk-bg').checked; dirty = true; });
		bindText('in-name', 'cnt-name', 'name', C.NAME_MAX);
		bindText('in-author', 'cnt-author', 'author', C.NAME_MAX);
		bindText('in-desc', 'cnt-desc', 'description', C.DESC_MAX);
		bindPad('pad-left', 'left');
		bindPad('pad-right', 'right');
		bindPad('pad-down', 'down');
		/* 画面の確認・テスト用の入口（ページの外からは使わない） */
		window.__pbl = { get model() { return model; }, get state() { return lastState; }, get sel() { return sel; }, api: api };
	}

	start();
})();
