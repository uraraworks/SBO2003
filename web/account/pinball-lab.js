/* ========================================================================= */
/* ピンボール盤工房（/pinball-lab）の画面の動き（pinball-lab.js）					 */
/*   ・盤のモデル = 盤 JSON（docs/pinball-board-json.md）そのもの。編集のたびに JSON にして wasm へ渡し、	 */
/*     範囲に丸める・すき間を調べる・提案できる形か調べるのは wasm（C++）に任せる（JS では判定しない）	 */
/*   ・試し打ちは wasm の pbl_step を 120Hz 相当で呼ぶだけ（物理を JS で書き直さない）				 */
/*   ・作りかけは localStorage に自動で残す（失敗しても動く）									 */
/*   ・「提案する」「自分の提案」は /api/pinball-lab/*（ゲームにログインした端末の sbo_device_token。ログインが無くても	 */
/*     編集・試し打ち・書き出しは使える）。管理者は ?proposal=<id> で提案の盤を開いて試し打ちできる（保存はしない）	 */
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
	var RAMP_STEPS = 40;				/* ランプの中にいるステップ数（common/Pinball.h の PB_RAMP_STEPS。球を運ぶ絵の進み具合に使う） */
	var gap = { bad: 0, bumper: [], target: [], aim: [], rampOut: [], sling: [] };
	var sel = null;						/* { kind: 'bumper'|'target'|'aim'|'ramp', i } */
	var tool = 'select';				/* パレットで選んでいる道具：'select'（部品を選んで動かす）か置く部品の種類 */
	var sampleModel = null;				/* サンプル（wasm の既定の盤）。「サンプルを読み込む」と物理の既定値に使う */
	var undoStack = [], undoKey = '', undoT = 0;
	var trial = false;
	var lastState = null;
	var dirty = true;
	var litUntil = {};					/* 当たった印のビット → 光らせる期限（ミリ秒） */
	var BONUS_MS = 1500;				/* 「BALL BONUS」を出す時間（クライアントと同じ約 1.5 秒） */
	var skillUntil = 0;					/* 「SKILL SHOT」を出す期限（ミリ秒） */
	var bonusNo = 0, bonusUntil = 0, bonusVal = 0;		/* 球ごとのボーナス：見た通し番号・表示の期限・点 */
	var keys = { left: false, right: false, down: false };
	var padFlags = { left: false, right: false, down: false };
	var prevDown = false, lastTs = 0, acc = 0;
	var drag = null;
	var saveTimer = 0;
	var bgImg = new Image(), bgOn = true;
	var KEY_TOKEN = 'sbo_device_token';
	var token = '', me = null;			/* ゲームにログインした端末のトークンと、その人（/api/pinball-lab/me の答え） */
	var sending = false;
	var proposalId = '';				/* ?proposal=<id>（管理者が提案の盤を試し打ちする時） */
	var noSave = false;					/* true の間は localStorage に作りかけを保存・復元しない */
	var $ = function (id) { return document.getElementById(id); };
	var enc = new TextEncoder();

	var PHYS_LABEL = {
		gravity: '重力', eWall: '壁の反発', eArch: 'アーチの反発', eTarget: 'ターゲットの反発', eBumper: 'バンパーの反発',
		eFlipper: 'フリッパーの反発', bumperKick: 'バンパーの弾き（速さの下限）', flipPower: 'フリッパーの強さ（％）',
		launchPct: '打ち出しの強さ（％）', vMax: '球の速さの上限'
	};
	var KIND_NAME = { bumper: 'バンパー', target: 'ターゲット', aim: '狙い的', ramp: 'ランプ', roll: 'レーン', sling: 'スリング' };
	var EMPTY_MSG = '部品を 1 つ以上置いてください';
	var PLACE_W = 16;					/* 置く時のターゲット・狙い的の標準の幅 */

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
	function listOf(kind) {
		return kind === 'bumper' ? model.bumpers : kind === 'target' ? model.targets : kind === 'aim' ? model.aims :
			kind === 'roll' ? model.rollovers : kind === 'sling' ? model.slings : model.ramps;
	}
	/* 盤 JSON（wasm の toJson・保存した作りかけ）はレーン・スリングが 0 個だと rollovers / slings を持たない。編集中のモデルは常に配列を持たせる */
	function norm(m) {
		if (!Array.isArray(m.rollovers)) m.rollovers = [];
		if (!Array.isArray(m.slings)) m.slings = [];
		return m;
	}
	/* wasm・サーバーへ渡す形：0 個の rollovers / slings は書かない（空の配列は断られる）。あれば版 2 */
	function outBoard(m) {
		var o = clone(m), has = false;
		['rollovers', 'slings'].forEach(function (k) {
			if (Array.isArray(o[k]) && o[k].length) has = true; else delete o[k];
		});
		o.version = has ? 2 : 1;
		return o;
	}
	function partOf(s) { return s ? listOf(s.kind)[s.i] : null; }
	/* 狙い的・ランプは個数が 2 個固定（盤 JSON の規則）。「使わない」(off) は「置いていない」として扱い、盤に出さない */
	function isFixedKind(kind) { return kind === 'aim' || kind === 'ramp'; }
	function isPlaced(kind, p) { return !!p && !(isFixedKind(kind) && p.off); }
	function placedCount(kind) {
		var l = listOf(kind);
		return isFixedKind(kind) ? l.filter(function (p) { return !p.off; }).length : l.length;
	}
	function totalParts(m) {		/* 使う部品の数（0 だと提案できない） */
		return [m.bumpers, m.targets, m.aims, m.ramps, m.rollovers, m.slings].reduce(function (n, l) {
			return n + (l || []).filter(function (p) { return !p.off; }).length;
		}, 0);
	}
	/* 空の盤：サンプルの固定の形・物理の既定値のまま、部品を 1 つも置かない（狙い的・ランプは 2 個固定なので、使わない指定で置いていない扱い） */
	function emptyModel() {
		var m = clone(sampleModel);
		m.name = ''; m.author = ''; m.description = '';
		m.bumpers = [];
		m.targets = [];
		m.rollovers = [];
		m.slings = [];
		m.aims.forEach(function (p) { p.off = true; });
		m.ramps.forEach(function (p) { p.off = true; });
		return m;
	}
	function canOff(kind, i) {		/* 「使わない」を付けられる部品（docs/pinball-board-json.md 2.3） */
		return kind === 'bumper' ? i < C.SHAPE_BUMPERS : kind === 'target' ? i < C.SHAPE_TARGETS : true;
	}

	/* ------------------------------------------------------------------ */
	/* 盤を wasm へ反映する（範囲に丸める・すき間・提案できる形かは wasm の答え）	*/
	/* ------------------------------------------------------------------ */
	function sync(keepExtra) {
		var json = JSON.stringify(outBoard(model));
		var flags = C.JSON_CLAMP | C.JSON_GAP_WARN;
		var r = api.load(json, flags);
		metaErr = '';
		if (!r.ok) {		/* 名前などが使えない時（制御文字・長すぎ）は、それだけ外して盤を反映する */
			var m2 = outBoard(model);
			m2.name = ''; m2.author = ''; m2.description = '';
			var r2 = api.load(JSON.stringify(m2), flags);
			if (r2.ok) { metaErr = r.text; r = r2; }
		}
		loadRes = r;
		if (r.ok) gap = api.gap();
		strictRes = api.check(json, C.JSON_NAME_REQUIRED);
		if (totalParts(model) === 0) {		/* wasm は 0 個を許すが、提案は 1 つ以上 */
			strictRes = { ok: false, text: strictRes.ok ? EMPTY_MSG : strictRes.text + ' ／ ' + EMPTY_MSG };
		}
		if (!keepExtra) extraMsgs = [];
		renderMessages();
		updatePropose();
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
		var nWarn = items.filter(function (it) { return it[0] === 'err' || it[0] === 'warn'; }).length;
		var hasErr = items.some(function (it) { return it[0] === 'err'; });
		var badge = $('msgs-badge');
		badge.hidden = !nWarn;
		badge.textContent = (hasErr ? 'エラーあり' : '警告あり') + '（' + nWarn + '）';
		badge.className = 'badge' + (hasErr ? ' err' : '');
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
		if (noSave) return;		/* 管理者が提案の盤を開いている間は、自分の作りかけを上書きしない */
		if (saveTimer) clearTimeout(saveTimer);
		saveTimer = setTimeout(function () {
			saveTimer = 0;
			try {
				localStorage.setItem(STORE_KEY, JSON.stringify({ v: 1, at: Date.now(), board: model }));
			} catch (e) { /* 保存できなくても動く */ }
		}, 300);
	}
	function restore() {
		if (noSave) return '';
		var raw = null;
		try { raw = localStorage.getItem(STORE_KEY); } catch (e) { raw = null; }
		if (!raw) return '';
		try {
			var d = JSON.parse(raw);
			var r = api.load(JSON.stringify(outBoard(d.board)), C.JSON_CLAMP | C.JSON_GAP_WARN);
			if (!r.ok) return '前回の作りかけを読めなかったので、空の盤から始めます（' + r.text + '）';
			model = norm(JSON.parse(api.toJson().text));
			var t = new Date(d.at);
			return '前回の続きから開きました（' + (t.getMonth() + 1) + '/' + t.getDate() + ' ' + t.getHours() + ':' + ('0' + t.getMinutes()).slice(-2) + ' に保存）';
		} catch (e) {
			return '';
		}
	}

	/* ------------------------------------------------------------------ */
	/* 部品を足す・消す・使う											*/
	/* ------------------------------------------------------------------ */
	/* パレットで選んだ部品を、盤の (x, y)（設計座標）に置く。置けたら true。範囲は丸め、個数の上限は断って say で知らせる */
	function placePart(kind, x, y) {
		if (trial) { say('試し打ちを止めると編集できます'); return false; }
		var list = listOf(kind), slot = -1, i, ranged = false;
		if (isFixedKind(kind)) {
			/* ランプは盤の左右どちらに置くかで、サンプルの左／右の形を選ぶ（その側が空いていれば） */
			var want = kind === 'ramp' && x >= 80 ? 1 : 0;
			if (list[want] && list[want].off) slot = want;
			else for (i = 0; i < list.length; i++) if (list[i].off) { slot = i; break; }
			if (slot < 0) { say(KIND_NAME[kind] + 'は 2 個までです（置いたものを消すと、また置けます）'); return false; }
		} else {
			var max = kind === 'bumper' ? C.BUMPERS_MAX : kind === 'roll' ? C.ROLLS_MAX : kind === 'sling' ? C.SLINGS_MAX : C.TARGETS_MAX;
			if (list.length >= max) { say(KIND_NAME[kind] + 'は ' + max + ' 個までです'); return false; }
		}
		var part, cx = snap2(x), cy = clamp(snap2(y), C.Y_MIN, kind === 'sling' ? C.SY_MAX : C.Y_MAX);
		if (cy !== snap2(y)) ranged = true;
		if (kind === 'bumper') {
			var bx = clamp(cx, C.BX_MIN, C.BX_MAX);
			if (bx !== cx) ranged = true;
			part = { x: bx, y: cy };
		} else if (kind === 'ramp') {
			var t = sampleModel.ramps[slot], w = t.x2 - t.x1;
			var rx = snap2(cx - w / 2), x1 = clamp(rx, C.TX_MIN, C.TX_MAX - w);
			if (x1 !== rx) ranged = true;
			/* 出口・出る速さはサンプルのまま、入口と同じだけ動かす（出口は範囲に収める） */
			var dx = x1 - t.x1, dy = cy - t.y;
			part = {
				x1: x1, x2: x1 + w, y: cy,
				out: { x: clamp(t.out.x + dx, C.BX_MIN, C.BX_MAX), y: clamp(t.out.y + dy, C.Y_MIN, C.Y_MAX) },
				v: { x: t.v.x, y: t.v.y }
			};
		} else if (kind === 'sling') {
			/* 斜めの壁。置く位置が盤の左半分なら「＼」（左のスリング）、右半分なら「／」（右のスリング）。大きさは 24×20（サンプルと同じ） */
			var sdir = x < 80 ? 1 : -1, sx = clamp(cx - sdir * 12, C.TX_MIN + (sdir > 0 ? 0 : 24), C.TX_MAX - (sdir > 0 ? 24 : 0));
			var sy = clamp(cy - 10, C.Y_MIN, C.SY_MAX - 20);
			if (sx !== cx - sdir * 12 || sy !== cy - 10) ranged = true;
			part = { x1: sx, y1: sy, x2: sx + sdir * 24, y2: sy + 20 };
		} else {
			var lx0 = snap2(cx - PLACE_W / 2), lx = clamp(lx0, C.TX_MIN, C.TX_MAX - PLACE_W);
			if (lx !== lx0) ranged = true;
			part = { x1: lx, x2: lx + PLACE_W, y: cy };
		}
		edit(function () {
			if (isFixedKind(kind)) { list[slot] = part; sel = { kind: kind, i: slot }; }
			else { list.push(part); sel = { kind: kind, i: list.length - 1 }; }
		});
		say(KIND_NAME[kind] + 'を置きました' + (ranged ? '（置ける範囲に収めました）' : '') + '。');
		return true;
	}
	function setTool(t) {
		if (trial && t !== 'select') return;
		tool = t;
		cv.classList.toggle('placing', t !== 'select');
		updateButtons();
		if (t !== 'select') say(KIND_NAME[t] + 'を置きます。盤をクリック（タッチ）してください。Esc で選択に戻ります。');
	}
	function delSel() {
		if (trial) { say('試し打ちを止めると編集できます'); return; }
		if (!sel) { say('消す部品を選んでください'); return; }
		edit(function () {
			if (isFixedKind(sel.kind)) listOf(sel.kind)[sel.i].off = true;		/* 狙い的・ランプは 2 個固定。使わない指定にして盤から外す */
			else listOf(sel.kind).splice(sel.i, 1);		/* 後ろの部品が前へ詰まる（使わない指定も一緒に動く） */
			sel = null;
		});
	}
	function fixSel() {
		if (sel && !isPlaced(sel.kind, partOf(sel))) sel = null;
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
			if (model.aims[i].off) continue;
			partLine(model.aims[i], '#4cc3ff', 'aim', i, trial && ((mask >>> api.maskBit(2, i)) & 1), lit(api.flashBit(2, i), now));
		}
		for (i = 0; i < model.ramps.length; i++) if (!model.ramps[i].off) rampDraw(model.ramps[i], i, lit(api.flashBit(3, i), now));
		for (i = 0; i < model.rollovers.length; i++) rollDraw(model.rollovers[i], i, st, now);
		for (i = 0; i < model.slings.length; i++) slingDraw(model.slings[i], i, now);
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
			var br = C.BALL_R / FP, bx = st.ballX / FP, by = st.ballY / FP;
			var rp = st.ramp > 0 && model.ramps[st.rampNo] ? model.ramps[st.rampNo] : null;
			if (rp) {
				/* ランプの中：球を入口から出口へ運ぶ（描画だけ。クライアントの PbDrawRampBall と同じく、ゆるやかに動かし、途中で持ち上げて小さく描き、元の位置に影を落とす。
				   残りステップ数は 40（PB_RAMP_STEPS）から減る） */
				var prog = Math.min(1, Math.max(0, 1 - st.ramp / RAMP_STEPS)), sm = prog * prog * (3 - 2 * prog), lift = 5 * 4 * prog * (1 - prog);
				ctx.fillStyle = 'rgba(0,0,0,0.45)';
				ctx.beginPath(); ctx.arc(bx + 1, by + 1, br, 0, 2 * Math.PI); ctx.fill();
				bx += (rp.out.x - bx) * sm; by += (rp.out.y - by) * sm - lift; br = Math.max(2, br - lift / 3);
			}
			ctx.fillStyle = '#fff';
			ctx.beginPath(); ctx.arc(bx, by, br, 0, 2 * Math.PI); ctx.fill();
			if (st.rollMul > 1) {		/* ロールオーバーを全部点けて上がった得点の倍率（この球の間だけ） */
				ctx.textAlign = 'right'; ctx.font = 'bold 14px sans-serif';
				ctx.fillStyle = '#b6e04a'; ctx.fillText('\u00d7' + st.rollMul, 152, 34);
			}
			if (now < skillUntil) {
				ctx.fillStyle = 'rgba(0,0,0,0.55)'; ctx.fillRect(20, 100, 120, 26);
				ctx.textAlign = 'center'; ctx.fillStyle = '#b6e04a'; ctx.font = 'bold 12px sans-serif'; ctx.fillText('SKILL SHOT +' + C.SKILL_BONUS, 80, 117);
			}
			if (now < bonusUntil) {
				/* 球が落ちた直後の球ごとのボーナス（クライアントの「BALL BONUS」と同じ文字を、盤の中央付近に約 1.5 秒） */
				ctx.fillStyle = 'rgba(0,0,0,0.55)'; ctx.fillRect(20, 150, 120, 36);
				ctx.textAlign = 'center';
				ctx.fillStyle = '#ffeb78'; ctx.font = 'bold 12px sans-serif'; ctx.fillText('BALL BONUS', 80, 166);
				ctx.fillStyle = '#fff'; ctx.font = 'bold 14px sans-serif'; ctx.fillText('' + bonusVal, 80, 181);
			}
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
	/* ロールオーバー：細い横線。点いていない間はうすく、点いたら明るく。スキルショットの光るレーンは点滅する */
	function rollDraw(p, i, st, now) {
		var isSel = !trial && sel && sel.kind === 'roll' && sel.i === i;
		var on = trial && ((st.rollMask >>> i) & 1), skill = trial && st.skillOk && st.skillLane === i && !on;
		var hit = lit(32 + api.flashBit(4, i), now);
		ctx.save();
		ctx.lineCap = 'round';
		ctx.lineWidth = 2;
		if (p.off) { ctx.globalAlpha = 0.7; ctx.setLineDash([2, 2]); ctx.lineWidth = 1.5; }
		else if (!on && !hit) ctx.globalAlpha = (skill && (Math.floor(now / 250) % 2)) ? 1 : 0.45;
		ctx.strokeStyle = hit ? '#fff' : '#b6e04a';
		ctx.beginPath(); ctx.moveTo(p.x1, p.y); ctx.lineTo(p.x2, p.y); ctx.stroke();
		ctx.restore();
		if (isSel) handles(p.x1, p.x2, p.y);
	}
	/* スリングショット：太い斜めの線。球が当たると光る。すき間が狭いと赤 */
	function slingDraw(p, i, now) {
		var isSel = !trial && sel && sel.kind === 'sling' && sel.i === i, bad = gap.sling[i];
		ctx.save();
		ctx.lineCap = 'round';
		ctx.lineWidth = 2 * C.SLING_R / FP;
		if (p.off) { ctx.globalAlpha = 0.7; ctx.setLineDash([2, 2]); ctx.lineWidth = 1.5; }
		ctx.strokeStyle = bad ? '#ff3030' : lit(32 + api.flashBit(5, i), now) ? '#fff' : '#ff6fae';
		ctx.beginPath(); ctx.moveTo(p.x1, p.y1); ctx.lineTo(p.x2, p.y2); ctx.stroke();
		ctx.restore();
		if (isSel) {
			ctx.fillStyle = '#fff';
			ctx.fillRect(p.x1 - 2.5, p.y1 - 2.5, 5, 5);
			ctx.fillRect(p.x2 - 2.5, p.y2 - 2.5, 5, 5);
		}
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
			if (p && !p.off && Math.hypot(x - p.out.x, y - p.out.y) <= (touch ? 11 : 7)) return { kind: 'ramp', i: sel.i, mode: 'out' };
		}
		for (i = model.bumpers.length - 1; i >= 0; i--) {
			p = model.bumpers[i];
			if (Math.hypot(x - p.x, y - p.y) <= C.BUMPER_R / FP + (touch ? 3 : 1)) return { kind: 'bumper', i: i, mode: 'move' };
		}
		for (i = model.slings.length - 1; i >= 0; i--) {
			p = model.slings[i];
			if (segDist(x, y, p.x1, p.y1, p.x2, p.y2) <= tol + 1) {
				var smode = 'move';
				if (Math.hypot(x - p.x1, y - p.y1) <= tol) smode = 'end1';
				else if (Math.hypot(x - p.x2, y - p.y2) <= tol) smode = 'end2';
				return { kind: 'sling', i: i, mode: smode };
			}
		}
		var lines = [['roll', model.rollovers], ['ramp', model.ramps], ['aim', model.aims], ['target', model.targets]], k;
		for (k = 0; k < lines.length; k++) {
			for (i = lines[k][1].length - 1; i >= 0; i--) {
				p = lines[k][1][i];
				if (isFixedKind(lines[k][0]) && p.off) continue;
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
		var pos = toDesign(e);
		if (tool !== 'select') {		/* パレットで種類を選んでいる間は、盤のクリックで置く */
			if (placePart(tool, pos.x, pos.y) && !(e.shiftKey || $('chk-multi').checked)) setTool('select');
			refreshUi();
			return;
		}
		var h = hitTest(pos.x, pos.y, e.pointerType === 'touch');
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
		if (sel.kind === 'sling') {
			if (drag.mode === 'move') {
				var slx = Math.min(s.x1, s.x2), shx = Math.max(s.x1, s.x2), sly = Math.min(s.y1, s.y2), shy = Math.max(s.y1, s.y2);
				var sdx = clamp(snap2(slx + dx) - slx, C.TX_MIN - slx, C.TX_MAX - shx), sdy = clamp(snap2(sly + dy) - sly, C.Y_MIN - sly, C.SY_MAX - shy);
				p.x1 = s.x1 + sdx; p.x2 = s.x2 + sdx; p.y1 = s.y1 + sdy; p.y2 = s.y2 + sdy;
			} else {
				var ep = drag.mode === 'end1' ? '1' : '2';
				p['x' + ep] = clamp(snap2(s['x' + ep] + dx), C.TX_MIN, C.TX_MAX);
				p['y' + ep] = clamp(snap2(s['y' + ep] + dy), C.Y_MIN, C.SY_MAX);
			}
		} else if (drag.mode === 'move') {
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
		$('det-sel').open = true;		/* 部品を選んだら数値のカードをひらく */
		var t = document.createElement('p');
		t.className = 'sel-title';
		/* 番号だけ（バンパー・ターゲットは並びの順。サンプルの「下側の左」などの呼び名は、空の盤から置いた部品には合わないので付けない） */
		t.textContent = KIND_NAME[sel.kind] + ' ' + (sel.i + 1) + (isFixedKind(sel.kind) ? '（' + (sel.i === 0 ? '左' : '右') + '）' : '');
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
		} else if (kind === 'sling') {
			fld('x1', C.TX_MIN, C.TX_MAX, ['x1']); fld('y1', C.Y_MIN, C.SY_MAX, ['y1']);
			fld('x2', C.TX_MIN, C.TX_MAX, ['x2']); fld('y2', C.Y_MIN, C.SY_MAX, ['y2']);
		} else {
			fld('x1', C.TX_MIN, C.TX_MAX, ['x1']); fld('x2', C.TX_MIN, C.TX_MAX, ['x2']); fld('y', C.Y_MIN, C.Y_MAX, ['y']);
			if (kind === 'ramp') {
				fld('出口 x', C.BX_MIN, C.BX_MAX, ['out', 'x']); fld('出口 y', C.Y_MIN, C.Y_MAX, ['out', 'y']);
				fld('出る速さ x', -C.RAMPV_MAX, C.RAMPV_MAX, ['v', 'x']); fld('出る速さ y', -C.RAMPV_MAX, C.RAMPV_MAX, ['v', 'y']);
			}
		}
		box.appendChild(grid);
		if (isFixedKind(kind)) {		/* 狙い的・ランプは置く／消すで扱う（「使わない」の欄は出さない） */
			var nf = document.createElement('p');
			nf.className = 'note';
			nf.textContent = '消すには「選んだ部品を消す」か Delete を押します（' + KIND_NAME[kind] + 'は 2 個まで）。';
			box.appendChild(nf);
			if (kind === 'ramp') {
				var nr0 = document.createElement('p');
				nr0.className = 'note';
				nr0.textContent = '出口は盤の○印、出る速さは○から伸びる線の向きです（1 ステップあたりの 1/256 ドット。縦のマイナスが上向き）。';
				box.appendChild(nr0);
			}
			return;
		}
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
		$('btn-del').disabled = trial || !sel;
		$('btn-reset').disabled = trial;
		$('btn-import').disabled = trial;
		$('btn-sample').disabled = trial;
		$('btn-clear').disabled = trial;
		Array.prototype.forEach.call($('palette').querySelectorAll('button'), function (b) {
			var t = b.dataset.tool, on = t === tool;
			if (t !== 'select') {
				var max = t === 'bumper' ? C.BUMPERS_MAX : t === 'target' ? C.TARGETS_MAX : t === 'roll' ? C.ROLLS_MAX : 2;
				b.querySelector('.cnt').textContent = placedCount(t) + '/' + max;
			}
			b.disabled = trial && t !== 'select';
			b.classList.toggle('cur', on);
			b.setAttribute('aria-pressed', on ? 'true' : 'false');
		});
	}
	/* パレットのアイコン：盤の描き方（draw の partLine・rampDraw・バンパー）と同じ色・形の小さな絵。背景は盤の色なので、ダーク/ライトどちらでも見える */
	function drawIcons() {
		Array.prototype.forEach.call($('palette').querySelectorAll('canvas.ico'), function (cvs) {
			var t = cvs.parentNode.dataset.tool, g = cvs.getContext('2d'), S = 30;
			g.clearRect(0, 0, S, S);
			g.lineCap = 'round'; g.lineJoin = 'round';
			if (t === 'bumper') {
				g.lineWidth = 2; g.strokeStyle = '#ff9a5c'; g.fillStyle = 'rgba(255,154,92,0.35)';
				g.beginPath(); g.arc(15, 15, 9, 0, 2 * Math.PI); g.fill(); g.stroke();
			} else if (t === 'target' || t === 'aim') {
				g.lineWidth = 4; g.strokeStyle = t === 'target' ? '#f0b84a' : '#4cc3ff';
				g.beginPath(); g.moveTo(6, 15); g.lineTo(24, 15); g.stroke();
			} else if (t === 'roll') {
				g.lineWidth = 2; g.strokeStyle = '#b6e04a';
				g.beginPath(); g.moveTo(5, 10); g.lineTo(25, 10); g.moveTo(5, 15); g.lineTo(25, 15); g.moveTo(5, 20); g.lineTo(25, 20); g.stroke();
			} else if (t === 'sling') {
				g.lineWidth = 6; g.strokeStyle = '#ff6fae';
				g.beginPath(); g.moveTo(8, 7); g.lineTo(22, 23); g.stroke();
			} else if (t === 'ramp') {
				g.lineWidth = 4; g.strokeStyle = '#6fdc8c';
				g.beginPath(); g.moveTo(5, 25); g.lineTo(18, 25); g.stroke();
				g.lineWidth = 1; g.setLineDash([2, 3]); g.strokeStyle = 'rgba(111,220,140,0.8)';
				g.beginPath(); g.moveTo(11, 25); g.lineTo(21, 9); g.stroke();
				g.setLineDash([]); g.lineWidth = 2; g.strokeStyle = '#6fdc8c';
				g.beginPath(); g.arc(21, 8, 4, 0, 2 * Math.PI); g.stroke();
			} else {		/* 選択：矢印 */
				g.fillStyle = '#ffffff'; g.strokeStyle = '#161c28'; g.lineWidth = 1;
				g.beginPath(); g.moveTo(9, 5); g.lineTo(9, 24); g.lineTo(14, 19); g.lineTo(18, 27); g.lineTo(21, 25.5); g.lineTo(17, 18); g.lineTo(23, 18); g.closePath();
				g.fill(); g.stroke();
			}
		});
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
		model = norm(JSON.parse(t.text));
		sel = null;
		extraMsgs = r.warnings.filter(function (w) { return w.indexOf('配置のすき間') !== 0; }).map(function (w) { return '読み込み時に丸めた所: ' + w; });
		sync(true);
		refreshUi();
		jsay('読み込みました。' + (extraMsgs.length ? '範囲に丸めた所があります（検査の結果を見てください）。' : ''));
	}
	/* 物理の 10 項目だけを標準の値に戻す（配置・名前はそのまま） */
	function doResetPhys() {
		if (trial) return;
		if (edit(function () { model.physics = clone(sampleModel.physics); })) say('物理の数値を標準の値に戻しました（「元に戻す」で取り消せます）。');
	}
	/* 作りかけがあるか（空の盤と違うか） */
	function hasWork() { return JSON.stringify(model) !== JSON.stringify(emptyModel()); }
	/* 盤ぜんぶ（配置・物理・名前）を置き換える。作りかけがある時は確認する。元に戻すで戻せる */
	function replaceBoard(next, ask, done) {
		if (trial) return;
		if (JSON.stringify(model) === JSON.stringify(next)) { say('今の盤がすでにその状態です。'); return; }
		if (hasWork() && !window.confirm(ask)) return;
		edit(function () { model = clone(next); sel = null; });
		setTool('select');
		say(done);
	}
	function doSample() {
		replaceBoard(sampleModel, '今の盤をサンプルの盤に置き換えます。よろしいですか？（「元に戻す」で取り消せます）', 'サンプルの盤を読み込みました（「元に戻す」で戻せます）。');
	}
	function doClear() {
		replaceBoard(emptyModel(), '配置・物理・名前をすべて消して、空の盤にします。よろしいですか？（「元に戻す」で取り消せます）', '盤を空にしました（「元に戻す」で戻せます）。');
	}

	/* ------------------------------------------------------------------ */
	/* 試し打ち																*/
	/* ------------------------------------------------------------------ */
	function setTrial(on) {
		trial = on;
		drag = null;
		if (on) setTool('select');
		if (on) sync(true);
		api.start();
		lastState = api.state();
		litUntil = {};
		bonusNo = lastState.bonusNo; bonusUntil = 0; skillUntil = 0;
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
		var key = [st.score >>> 0, st.ballNo, st.ballsTotal, st.drains, st.combo, st.comboPct, st.phase, st.rollMul].join(',');
		if (key === lastStat && !force) return;
		lastStat = key;
		$('st-score').textContent = st.score >>> 0;
		$('st-ball').textContent = st.ballNo;
		$('st-balls').textContent = st.ballsTotal;
		$('st-drains').textContent = st.drains;
		$('st-mul').textContent = st.rollMul > 1 ? 'レーン倍率 \u00d7' + st.rollMul : '';
		$('st-combo').textContent = st.combo > 1 ? st.combo + ' コンボ ×' + (st.comboPct / 100) : '';		/* 倍率は ×1.25・×1.5・…（コンボ 5 以上で ×2。common/Pinball.h の PbComboMulPct） */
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
				bonusNo = 0; bonusUntil = 0; skillUntil = 0;
				acc = 0;
			}
			prevDown = down;
			acc += dt * C.STEP_HZ / 1000;
			var n = Math.floor(acc);
			acc -= n;
			if (n > 30) n = 30;
			for (var i = 0; i < n; i++) api.step(mask);
			lastState = api.state();
			if (lastState.bonusNo !== bonusNo) {		/* 球ごとのボーナスが入った（通し番号が変わった） */
				if (lastState.bonusNo > bonusNo) { bonusVal = lastState.bonus; bonusUntil = ts + BONUS_MS; }
				bonusNo = lastState.bonusNo;
			}
			var fl = lastState.flash >>> 0;
			for (var b = 0; b < 32 && fl; b++) {
				if ((fl >>> b) & 1) litUntil[b] = ts + 200;
			}
			var fl2 = lastState.flash2 >>> 0;
			for (var b2 = 0; b2 < 8 && fl2; b2++) {
				if ((fl2 >>> b2) & 1) litUntil[32 + b2] = ts + 200;
			}
			if (lastState.events & Core.EV.SKILL) skillUntil = ts + BONUS_MS;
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
		if (k === 'Escape' && tool !== 'select') { setTool('select'); say('選択に戻しました。'); return; }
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
			} else if (s.kind === 'sling') {
				var kx = clamp(dx, C.TX_MIN - Math.min(p.x1, p.x2), C.TX_MAX - Math.max(p.x1, p.x2));
				var ky = clamp(dy, C.Y_MIN - Math.min(p.y1, p.y2), C.SY_MAX - Math.max(p.y1, p.y2));
				p.x1 += kx; p.x2 += kx; p.y1 += ky; p.y2 += ky;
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
	/* 提案する・自分の提案・管理者の試し打ち（サーバーは sbosvr_pinball_lab.js）		*/
	/*   表示はすべて textContent（名前・ひとこと・返事は HTML として解釈しない）		*/
	/* ------------------------------------------------------------------ */
	function lsGet(k) { try { return window.localStorage.getItem(k); } catch (e) { return null; } }
	function post(url, body) {
		return fetch(url, {
			method: 'POST', credentials: 'same-origin', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body)
		}).then(function (res) {
			return res.json().catch(function () { return {}; }).then(function (d) { d.httpStatus = res.status; return d; });
		});
	}
	function errText(d) {
		if (!d || d.httpStatus === 401) return 'ログインが確かめられませんでした。ゲームでログインし直してね。';
		switch (d.error) {
		case 'no_char': return '先にゲームでキャラを作ってね。';
		case 'agree': return '同意にチェックを入れてね。';
		case 'bad_board': return '提案に出せない盤です: ' + (d.message || '');
		case 'long': return (d.what === 'name' ? '名前' : d.what === 'note' ? 'ひとこと' : d.what === 'reply' ? '返事' : '盤') + 'が長すぎます（' + (d.maxBytes || '') + ' バイトまで）。';
		case 'wait': return '続けて出すときは、少しだけ待ってね（あと ' + (d.waitSeconds || 60) + ' 秒）。';
		case 'too_many': return '今日はたくさん出してくれたので、また明日お願いします。ありがとう！';
		case 'pending_max': return '提案中の盤が ' + (d.max || '') + ' 件あります。結果が出るか、取り下げてから出してね。';
		case 'duplicate': return d.mine ? 'この盤（名前などを除いた中身）は、もう提案中か採用済みです。' : 'この盤と同じ盤が、すでに採用されています。';
		case 'not_found': return '見つかりませんでした。';
		case 'not_allowed': return 'それはできません（提案中のものだけ取り下げられます）。';
		case 'checker': return '検査の準備ができていません。しばらくしてからもう一度試してね。';
		default: return 'うまくいきませんでした（' + (d.error || d.httpStatus) + '）。';
		}
	}
	function dateText(ms) {
		if (!ms) return '';
		var t = new Date(ms);
		return t.getFullYear() + '/' + (t.getMonth() + 1) + '/' + t.getDate() + ' ' + t.getHours() + ':' + ('0' + t.getMinutes()).slice(-2);
	}
	function el(tag, cls, text) {
		var e = document.createElement(tag);
		if (cls) e.className = cls;
		if (text != null) e.textContent = text;
		return e;
	}
	/* 提案する欄：ログインの状態と、厳密な検査の結果（通らなければ理由を出して送れない） */
	function updatePropose() {
		var form = $('pr-form');
		if (!form || !C) return;
		var login = $('pr-login'), can = !!(me && me.canPost);
		login.textContent = '';
		if (!token) {
			login.appendChild(el('p', '', '提案するには、このブラウザでゲームにログインしてね。編集・試し打ち・書き出しはログインしなくても使えます。'));
			var a = el('a', 'btn', 'ゲームを開く');
			a.href = '/';
			login.appendChild(a);
		} else if (me === null) {
			login.appendChild(el('p', '', 'ログインを確かめています...'));
		} else if (!can) {
			login.appendChild(el('p', '', 'キャラを作ってから提案してね（まずゲームでキャラを作ります）。'));
			var a2 = el('a', 'btn', 'ゲームを開く');
			a2.href = '/';
			login.appendChild(a2);
		}
		form.hidden = !can;
		$('my-panel').hidden = !can;
		if (!can) return;
		$('pr-charname').textContent = me.name || '';
		var ul = $('pr-check');
		ul.textContent = '';
		var li = el('li', strictRes.ok ? 'ok' : 'err', strictRes.ok ? '厳密な検査を通っています。提案できます。' : '提案できません。直す所: ' + strictRes.text);
		ul.appendChild(li);
		$('btn-propose').disabled = sending || !strictRes.ok;
	}
	function prSay(msg) { $('pr-msg').textContent = msg || ''; }
	function doPropose() {
		if (sending) return;
		if (!(me && me.canPost)) return;
		if (!strictRes.ok) { prSay('提案できません: ' + strictRes.text); return; }
		if (!$('pr-agree').checked) { prSay(errText({ error: 'agree' })); return; }
		sending = true;
		updatePropose();
		prSay('送っています...');
		post('/api/pinball-lab/propose', {
			token: token, board: outBoard(model), name: model.name || '', note: model.description || '',
			anonymous: $('pr-anon1').checked, agree: true
		}).then(function (d) {
			if (d.ok) {
				$('pr-agree').checked = false;
				prSay('提案しました。結果は下の「自分の提案」に出ます。ありがとう！');
				loadMy();
			} else {
				prSay(errText(d));
			}
		}).catch(function () {
			prSay('つながりませんでした。しばらくしてからもう一度試してね。');
		}).then(function () {
			sending = false;
			updatePropose();
		});
	}
	var STATUS_TEXT = { pending: '提案中', adopted: '採用', declined: '見送り' };
	function renderMy(list) {
		var box = $('my-list');
		box.textContent = '';
		if (!list.length) { box.appendChild(el('p', 'note', 'まだ提案はありません。')); return; }
		list.forEach(function (p) {
			var it = el('div', 'my-item');
			var head = el('div', 'head');
			head.appendChild(el('span', 'ttl', p.title || '（名前なし）'));
			head.appendChild(el('span', 'st ' + p.status, STATUS_TEXT[p.status] || p.status));
			head.appendChild(el('span', 'meta', dateText(p.at) + (p.anonymous ? '　匿名で出した' : '')));
			it.appendChild(head);
			if (p.note) it.appendChild(el('div', 'meta', 'ひとこと: ' + p.note));
			if (p.status === 'adopted') it.appendChild(el('div', 'meta', '採用されました' + (p.adoptedName && p.adoptedName !== p.title ? '（盤の名前は「' + p.adoptedName + '」）' : '') + '。ありがとう！'));
			if (p.reply) {
				it.appendChild(el('div', 'meta', '運営の返事（' + dateText(p.replyAt) + '）'));
				it.appendChild(el('div', 'rep', p.reply));
			}
			var bw = el('div', 'buttons');
			var bo = el('button', 'sub', '盤を開く');
			bo.type = 'button';
			bo.addEventListener('click', function () {
				if (openBoardText(p.board, '「' + (p.title || '') + '」を開きました。続きから編集できます（元の提案は変わりません）。')) {
					window.scrollTo({ top: 0, behavior: 'smooth' });
				}
			});
			bw.appendChild(bo);
			if (p.status === 'pending') {
				var bd = el('button', 'sub', '取り下げる');
				bd.type = 'button';
				bd.addEventListener('click', function () {
					if (!window.confirm('「' + (p.title || '') + '」の提案を取り下げます。よろしいですか？（1 日に出せる数には数えられます）')) return;
					bd.disabled = true;
					post('/api/pinball-lab/withdraw', { token: token, id: p.id }).then(function (d) {
						prSay(d.ok ? '取り下げました。' : errText(d));
						loadMy();
					});
				});
				bw.appendChild(bd);
			}
			it.appendChild(bw);
			box.appendChild(it);
		});
	}
	function loadMy() {
		if (!(me && me.canPost)) return;
		post('/api/pinball-lab/my', { token: token }).then(function (d) {
			if (d.proposals) renderMy(d.proposals);
			else { $('my-list').textContent = ''; $('my-list').appendChild(el('p', 'note', errText(d))); }
		}).catch(function () {
			$('my-list').textContent = '';
			$('my-list').appendChild(el('p', 'note', 'つながりませんでした。'));
		});
	}
	/* 盤 JSON の文字列を編集欄に読み込む（範囲外は丸める。今の盤は「元に戻す」で戻せる）。成功したら true */
	function openBoardText(text, note) {
		if (trial) setTrial(false);
		var r = api.load(text || '', C.JSON_CLAMP | C.JSON_GAP_WARN);
		if (!r.ok) { say('読み込めません: ' + r.text); return false; }
		var before = JSON.stringify(model);
		model = norm(JSON.parse(api.toJson().text));
		pushUndo(before);
		sel = null;
		extraMsgs = [];
		sync(true);
		refreshUi();
		if (note) say(note);
		return true;
	}
	function initLogin() {
		token = lsGet(KEY_TOKEN) || '';
		if (!token) { updatePropose(); return; }
		post('/api/pinball-lab/me', { token: token }).then(function (d) {
			if (d.httpStatus === 401 || !d.account) { token = ''; me = null; } else { me = d; }
		}).catch(function () { me = null; }).then(function () {
			updatePropose();
			loadMy();
		});
	}
	/* 管理者：?proposal=<id> の盤を、管理ページのログイン（Cookie）で読み込む。このページの作りかけは触らない */
	function initAdminProposal() {
		var m = /[?&]proposal=([0-9a-f]{12})(?:&|$)/.exec(location.search);
		if (!m) return;
		proposalId = m[1];
		noSave = true;
		var banner = $('admin-banner');
		banner.hidden = false;
		banner.textContent = '提案の盤を読み込んでいます...';
		$('pr-panel').hidden = true;
		post('/api/admin/pinball-lab/get', { id: proposalId }).then(function (d) {
			banner.textContent = '';
			if (!d.ok) {
				banner.appendChild(el('p', '', d.httpStatus === 401
					? '提案の盤を開くには、先に管理ページ（/admin）にログインしてください。このページは通常の編集ページとして使えますが、作りかけは保存しません。'
					: '提案を読み込めませんでした（' + (d.error || d.httpStatus) + '）。取り下げられたのかもしれません。'));
				return;
			}
			var p = d.proposal;
			banner.appendChild(el('h3', '', '管理者：提案の試し打ち'));
			var line = function (t) { banner.appendChild(el('p', 'note', t)); };
			line('名前: ' + p.title + '　／　提案者: ' + p.charName + '（' + p.account + '）' + (p.anonymous ? '　※匿名で出した（みんなには「匿名さん」）' : ''));
			line('ひとこと: ' + (p.note || '（なし）') + '　／　状態: ' + (STATUS_TEXT[p.status] || p.status) + '　／　' + dateText(p.at));
			line(p.check && p.check.strictOk ? '厳密な検査: 通っています。' : '厳密な検査: 通りません（' + (p.check ? p.check.strictText : '') + '）');
			if (p.dupOf && p.dupOf.length) line('同じ盤の別の提案があります（' + p.dupOf.join('、') + '）。');
			line('「試し打ち」で遊んで確かめられます。この画面の編集は保存されません（提案の盤は変わりません）。採用・見送りは管理ページの「盤工房」タブで。');
			openBoardText(p.board, '提案の盤「' + p.title + '」を開きました。');
		}).catch(function () {
			banner.textContent = '提案を読み込めませんでした（つながりません）。';
		});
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
		noSave = /[?&]proposal=/.test(location.search);		/* 管理者の試し打ち（提案の盤）。復元・保存はしない */
		fetch(assetUrl('pinball_lab.wasm')).then(function (res) {
			if (!res.ok) throw new Error('wasm を読み込めません（' + res.status + '）');
			return res.arrayBuffer();
		}).then(function (bytes) {
			return Core.load(bytes);
		}).then(function (a) {
			api = a; C = a.C; FP = C.FP;
			api.setDefault();
			sampleModel = norm(JSON.parse(api.toJson().text));
			model = emptyModel();		/* 作りかけが無ければ、部品が 1 つも無い空の盤から始める */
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
			initLogin();
			initAdminProposal();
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
		Array.prototype.forEach.call($('palette').querySelectorAll('button'), function (b) {
			b.addEventListener('click', function () { setTool(b.dataset.tool); });
		});
		$('btn-sample').addEventListener('click', doSample);
		$('btn-clear').addEventListener('click', doClear);
		$('btn-del').addEventListener('click', delSel);
		$('btn-undo').addEventListener('click', undo);
		$('btn-reset').addEventListener('click', doResetPhys);
		$('btn-propose').addEventListener('click', doPropose);
		$('btn-my-reload').addEventListener('click', loadMy);
		$('btn-export').addEventListener('click', doExport);
		$('btn-import').addEventListener('click', doImport);
		$('chk-bg').addEventListener('change', function () { bgOn = $('chk-bg').checked; dirty = true; });
		bindText('in-name', 'cnt-name', 'name', C.NAME_MAX);
		bindText('in-author', 'cnt-author', 'author', C.NAME_MAX);
		bindText('in-desc', 'cnt-desc', 'description', C.DESC_MAX);
		drawIcons();
		bindPad('pad-left', 'left');
		bindPad('pad-right', 'right');
		bindPad('pad-down', 'down');
		/* 画面の確認・テスト用の入口（ページの外からは使わない） */
		window.__pbl = { get tool() { return tool; }, get model() { return model; }, get state() { return lastState; }, get sel() { return sel; }, api: api };
	}

	start();
})();
