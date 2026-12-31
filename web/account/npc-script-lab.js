/* ========================================================================= */
/* npc-script-lab.js														 */
/* 管理者の NPC の Lua の試験場（/npc-script-lab。npc-script-lab.html）の画面の動き	 */
/* ========================================================================= */
/*
 * 保存していない Lua スクリプトを、本番と同じ NpcBrain（サーバーの wasm）で、試験用の盤面に対して動かして確かめる（docs/npc-brain.md の「試験場」）。
 * サーバーは server/node/sbosvr_data.js の /api/admin/npcscript/lab/run（試験）と list・get（保存済みスクリプトを選ぶ）。管理ページのログイン＝Cookie が要る。
 * 盤面・フック・スクリプトを決めて、村人の decide は盤面の上を歩かせた軌跡と命令の列、敵のフックは 1 回呼んだ返り値の解釈と既定との違いを表示する。
 * 画面の作りは村人の動きのエディタ（npc-script.js）・頭脳エディタ（soccer-brain.js）と同じ。
 */
(function () {
	'use strict';

	var SAMPLE_FILES = {
		'random-walk': 'npc-brain-random-walk.lua',
		'look-around': 'npc-brain-look-around.lua',
		'plaza': 'npc-brain-plaza.lua',
		'pick-default': 'npc-brain-pick-target-default.lua',
		'pick-lowest-hp': 'npc-brain-pick-target-lowest-hp.lua',
		'giveup-default': 'npc-brain-giveup-default.lua',
		'giveup-low-hp': 'npc-brain-giveup-low-hp.lua',
		'move-default': 'npc-brain-move-default.lua',
		'move-diagonal': 'npc-brain-move-diagonal.lua',
		'magic-default': 'npc-brain-magic-default.lua',
		'magic-heal-first': 'npc-brain-magic-heal-first.lua',
		'battle1-default': 'npc-brain-battle1-default.lua',
		'battle1-flee-low-hp': 'npc-brain-battle1-flee-low-hp.lua',
		'still-look-around': 'npc-brain-still-look-around.lua',
		'stoprand-interval': 'npc-brain-stoprand-interval.lua',
		'search-low-hp': 'npc-brain-search-target-low-hp.lua',
		'search2-default': 'npc-brain-search2-default.lua', 'search2-near-only': 'npc-brain-search2-near-only.lua',
		'merc-default': 'npc-brain-merc-default.lua', 'merc-guard-owner': 'npc-brain-merc-guard-owner.lua', 'merc-walk': 'npc-brain-merc-walk.lua'
	};
	/* 見本を選んだ時に、試すフックも合わせる */
	var SAMPLE_HOOK = {
		'random-walk': 'decide', 'look-around': 'decide', 'plaza': 'decide',
		'pick-default': 'pick_target', 'pick-lowest-hp': 'pick_target',
		'giveup-default': 'should_giveup', 'giveup-low-hp': 'should_giveup',
		'move-default': 'pick_move', 'move-diagonal': 'pick_move',
		'magic-default': 'pick_magic', 'magic-heal-first': 'pick_magic',
		'battle1-default': 'battle_decide', 'battle1-flee-low-hp': 'battle_decide',
		'still-look-around': 'decide', 'stoprand-interval': 'decide', 'search-low-hp': 'pick_target', 'search2-default': 'pick_target', 'search2-near-only': 'pick_target',
		'merc-default': 'merc_pick_enemy', 'merc-guard-owner': 'merc_pick_enemy', 'merc-walk': 'merc_follow'
	};
	/* 見本を選んだ時に合わせる NPC の種類（byNpcType。無い見本は今の種類のまま。種類がフックに合わない時は既定） */
	var SAMPLE_TYPE = { 'still-look-around': 1, 'stoprand-interval': 8, 'search-low-hp': 12, 'search2-default': 23, 'search2-near-only': 23, 'merc-default': 100, 'merc-guard-owner': 100, 'merc-walk': 100 };
	/* フックごとに試せる NPC の種類（先頭が既定。本番の byNpcType） */
	var NTYPES = {
		decide: [[2, 'ランダム移動の村人（2）'], [1, '動かない（1）'], [14, '通り抜け可の動かない（14）'], [8, '止まるかランダム（8）']],
		pick_target: [[13, '戦闘2の敵（13）'], [12, '追尾の敵（12）'], [23, '検索してついていく2の敵（23）']],
		should_giveup: [[13, '戦闘2の敵（13）'], [12, '追尾の敵（12）'], [23, '検索してついていく2の敵（23）']],
		pick_move: [[13, '戦闘2の敵（13）'], [12, '追尾の敵（12）']],
		pick_magic: [[13, '戦闘2の敵（13）']],
		battle_decide: [[11, '戦闘1の敵（11）']],
		merc_pick_enemy: [[100, '傭兵（100。雇われた NPC）']],
		merc_giveup: [[100, '傭兵（100。雇われた NPC）']],
		merc_use_item: [[100, '傭兵（100。雇われた NPC）']],
		merc_follow: [[100, '傭兵（100。雇われた NPC）']],
		merc_approach: [[100, '傭兵（100。雇われた NPC）']],
		merc_rejoin: [[100, '傭兵（100。雇われた NPC）']]
	};
	var DIRS = ['上', '下', '左', '右'];
	var DX = [0, 0, -1, 1], DY = [-1, 1, 0, 0];
	var SCRIPT_MAX = 16384, BOARD_MAX = 40, STEPS_MAX = 200;
	var STORE = 'sbo-npc-script-lab';
	var INSN_LIMIT = 60000, MEM_LIMIT = 2 * 1024 * 1024;

	/* 観測の項目の説明（フォームの見出し。知らない項目はキー名だけ） */
	var OBS_LABEL = {
		x: 'x（自分の位置）', y: 'y', dir: 'dir（向き 0上 1下 2左 3右）', startX: 'startX（開始位置）', startY: 'startY',
		searchCx: 'searchCx（索敵の範囲）', searchCy: 'searchCy', hp: 'hp', hpMax: 'hpMax', mapW: 'mapW', mapH: 'mapH', now: 'now（仮想時計 ms）',
		reason: 'reason（既定が諦める理由）', lostMs: 'lostMs（見失っている ms）', stuckMs: 'stuckMs（詰まっている ms）', distX: 'distX（相手との差）', distY: 'distY',
		homeDistX: 'homeDistX（開始位置からの差）', homeDistY: 'homeDistY', areaX: 'areaX', areaY: 'areaY', targetId: 'targetId', hpPct: 'hpPct（自分の HP %）', targetHpPct: 'targetHpPct（相手の HP %）',
		dx: 'dx（相手との差）', dy: 'dy', mainDir: 'mainDir（遠い軸の向き。なし=-1）', subDir: 'subDir（もう一方。なし=-1）', detour: 'detour（回り込み中）',
		range: 'range（届く特技だけの番）', manaPct: 'manaPct（自分のマナ %）', distance: 'distance（相手との距離）', allyHpMinPct: 'allyHpMinPct（仲間の最低 HP %。いない=-1）', defaultSlot: 'defaultSlot（既定の枠。-1=殴る）',
		targetAdjacent: 'targetAdjacent（相手がとなり）', defaultAction: 'defaultAction（既定の判断）', defaultDir: 'defaultDir（既定が face の向き）',
		ownerX: 'ownerX（雇い主の位置）', ownerY: 'ownerY', ownerHpPct: 'ownerHpPct（雇い主の HP %）', defaultId: 'defaultId（既定の敵。-1=選ばない）',
		enemyId: 'enemyId（戦っている敵）', enemyX: 'enemyX', enemyY: 'enemyY', distEnemy: 'distEnemy（敵との距離）', distOwner: 'distOwner（雇い主との距離）',
		enemyDistOwner: 'enemyDistOwner（敵と雇い主の距離）', front: 'front（敵が目の前）', enemyHpPct: 'enemyHpPct（敵の HP %）', fightMs: 'fightMs（戦い始めてから ms）',
		ownerNear: 'ownerNear（雇い主が生きてとなり）', ownerDist: 'ownerDist（雇い主との距離）', itemCount: 'itemCount（持たせた道具の数）', defaultTarget: 'defaultTarget（既定の相手）'
	};
	var OBS_SELECT = {
		reason: ['none', 'lost', 'leash', 'stuck'],
		defaultAction: ['end', 'continue', 'face'],
		defaultTarget: ['self', 'owner', 'none']
	};

	function $(id) { return document.getElementById(id); }
	function h(tag, attrs, kids) {
		var el = document.createElement(tag);
		Object.keys(attrs || {}).forEach(function (k) {
			var v = attrs[k];
			if (k === 'text') { el.textContent = v; }
			else if (k.slice(0, 2) === 'on') { el.addEventListener(k.slice(2), v); }
			else if (v === true) { el.setAttribute(k, ''); }
			else if (v !== false && v != null) { el.setAttribute(k, v); }
		});
		(kids || []).forEach(function (c) {
			if (c != null) { el.appendChild(typeof c === 'string' ? document.createTextNode(c) : c); }
		});
		return el;
	}
	function byteLen(s) { return new TextEncoder().encode(s).length; }
	function clampInt(v, lo, hi, def) {
		var n = Math.floor(Number(v));
		if (!isFinite(n)) { return def; }
		return Math.max(lo, Math.min(hi, n));
	}

	var S = {
		w: 15, h: 11, walls: null,
		self: { x: 3, y: 5 }, start: { x: 3, y: 5 }, pc: null,
		sdir: 1, pdir: 0, areaX: 0, areaY: 0,
		tool: 'wall',
		errLine: 0,
		busy: false,
		decideN: 0,				/* いま見せている歩数（「1 歩進める」で 1 ずつ増える） */
		result: null,			/* 直近の試験結果（盤面に重ねる軌跡の元） */
		sel: -1,				/* 命令の表で選んだ行 */
		obs: null, obsKey: '', obsDirty: false,
		scripts: []
	};

	/* ---- 通信（管理ページのログインは Cookie。無効なら 401） ---- */
	function api(path, body) {
		return fetch(path, { method: 'POST', headers: { 'Content-Type': 'application/json' }, credentials: 'same-origin', body: JSON.stringify(body || {}) })
			.then(function (res) {
				return res.json().catch(function () { return {}; }).then(function (data) { return { status: res.status, data: data || {} }; });
			}, function () { return { status: 0, data: {} }; });
	}
	function errText(r) {
		var d = r.data || {};
		if (r.status === 0) { return 'サーバーにつながりませんでした。'; }
		if (r.status === 401) { return '管理ページ（/admin）にログインしていません。ログインしてから、このページを開き直してください。'; }
		if (r.status === 503) { return d.message || 'サーバーの準備中か、混み合っています。少し待ってからやり直してください。'; }
		return d.message || ('失敗しました（' + (d.error || r.status) + '）');
	}
	function setMsg(kind, text) {
		var el = $('msg');
		el.textContent = '';
		if (!text) { return; }
		el.appendChild(h('div', { class: 'msg ' + kind, text: text }));
	}
	function setBusy(b) {
		S.busy = b;
		['d-one', 'd-run', 'd-reset', 'e-run', 'e-regen', 'c-run'].forEach(function (id) { $(id).disabled = b; });
	}

	/* ---- 保存（このブラウザだけ。盤面・スクリプト・フック・seed） ---- */
	function save() {
		try {
			localStorage.setItem(STORE, JSON.stringify({
				w: S.w, h: S.h, walls: wallList(), self: S.self, start: S.start, pc: S.pc, sdir: S.sdir, pdir: S.pdir, areaX: S.areaX, areaY: S.areaY,
				script: $('script').value, hook: $('hook').value, ntype: $('ntype').value, seed: $('seed').value
			}));
		} catch (e) { /* 保存できなくても動く */ }
	}
	function load() {
		var d;
		try { d = JSON.parse(localStorage.getItem(STORE) || 'null'); } catch (e) { d = null; }
		if (!d || typeof d !== 'object') { return false; }
		try {
			S.w = clampInt(d.w, 1, BOARD_MAX, 15);
			S.h = clampInt(d.h, 1, BOARD_MAX, 11);
			S.walls = new Uint8Array(S.w * S.h);
			(d.walls || []).forEach(function (p) {
				if (p && p[0] >= 0 && p[0] < S.w && p[1] >= 0 && p[1] < S.h) { S.walls[p[0] + p[1] * S.w] = 1; }
			});
			['self', 'start'].forEach(function (k) {
				var p = d[k];
				if (p && p.x >= 0 && p.x < S.w && p.y >= 0 && p.y < S.h) { S[k] = { x: p.x | 0, y: p.y | 0 }; }
			});
			S.pc = (d.pc && d.pc.x >= 0 && d.pc.x < S.w && d.pc.y >= 0 && d.pc.y < S.h) ? { x: d.pc.x | 0, y: d.pc.y | 0 } : null;
			S.sdir = clampInt(d.sdir, 0, 3, 1);
			S.pdir = clampInt(d.pdir, 0, 3, 0);
			S.areaX = clampInt(d.areaX, 0, 255, 0);
			S.areaY = clampInt(d.areaY, 0, 255, 0);
			if (typeof d.script === 'string') { $('script').value = d.script; }
			if (typeof d.hook === 'string' && /^(decide|pick_target|should_giveup|pick_move|pick_magic|battle_decide|merc_pick_enemy|merc_giveup|merc_use_item|merc_follow|merc_approach|merc_rejoin)$/.test(d.hook)) { $('hook').value = d.hook; }
			fillTypes(Number(d.ntype));
			if (d.seed != null) { $('seed').value = clampInt(d.seed, 0, 4294967295, 1); }
			return true;
		} catch (e) { return false; }
	}

	/* ---- 盤面 ---- */
	function initialBoard(w, h) {
		S.w = w; S.h = h;
		S.walls = new Uint8Array(w * h);
		S.self = { x: Math.min(3, w - 1), y: Math.floor(h / 2) };
		S.start = { x: S.self.x, y: S.self.y };
		S.pc = null;
	}
	function wallList() {
		var a = [];
		for (var y = 0; y < S.h; y++) { for (var x = 0; x < S.w; x++) { if (S.walls[x + y * S.w]) { a.push([x, y]); } } }
		return a;
	}
	function boardBody() {
		return {
			w: S.w, h: S.h, walls: wallList(),
			self: { x: S.self.x, y: S.self.y, dir: S.sdir },
			start: { x: S.start.x, y: S.start.y },
			areaX: S.areaX, areaY: S.areaY,
			pc: S.pc ? { x: S.pc.x, y: S.pc.y, dir: S.pdir } : null
		};
	}
	function readBoardInputs() {
		S.sdir = clampInt($('sdir').value, 0, 3, 1);
		S.pdir = clampInt($('pdir').value, 0, 3, 0);
		S.areaX = clampInt($('areaX').value, 0, 255, 0);
		S.areaY = clampInt($('areaY').value, 0, 255, 0);
	}
	function writeBoardInputs() {
		$('bw').value = S.w; $('bh').value = S.h;
		$('sdir').value = S.sdir; $('pdir').value = S.pdir;
		$('areaX').value = S.areaX; $('areaY').value = S.areaY;
	}
	function boardInfo() {
		var n = 0;
		for (var i = 0; i < S.walls.length; i++) { n += S.walls[i]; }
		var t = S.w + '×' + S.h + ' マス・壁 ' + n + '・自分 (' + S.self.x + ',' + S.self.y + ')・開始位置 (' + S.start.x + ',' + S.start.y + ')・相手 ' + (S.pc ? '(' + S.pc.x + ',' + S.pc.y + ')' : 'なし');
		$('board-info').textContent = t;
	}

	var cell = 28;
	function layout() {
		var wrap = document.querySelector('.boardwrap');
		var avail = Math.max(160, (wrap ? wrap.clientWidth : 600) - 12);
		cell = Math.max(10, Math.min(36, Math.floor(avail / S.w)));
		var cv = $('board');
		var dpr = window.devicePixelRatio || 1;
		cv.width = S.w * cell * dpr;
		cv.height = S.h * cell * dpr;
		cv.style.width = (S.w * cell) + 'px';
		cv.style.height = (S.h * cell) + 'px';
		cv.getContext('2d').setTransform(dpr, 0, 0, dpr, 0, 0);
	}
	function arrow(ctx, cx, cy, dir, r, color) {
		ctx.fillStyle = color;
		ctx.beginPath();
		var dx = DX[dir], dy = DY[dir], px = -dy, py = dx;
		ctx.moveTo(cx + dx * r, cy + dy * r);
		ctx.lineTo(cx - dx * r * 0.2 + px * r * 0.7, cy - dy * r * 0.2 + py * r * 0.7);
		ctx.lineTo(cx - dx * r * 0.2 - px * r * 0.7, cy - dy * r * 0.2 - py * r * 0.7);
		ctx.closePath();
		ctx.fill();
	}
	function lerp(a, b, t) { return a + (b - a) * t; }
	function trailColor(t, alpha) {
		return 'hsla(' + Math.round(lerp(38, 42, t)) + ',' + Math.round(lerp(55, 100, t)) + '%,' + Math.round(lerp(26, 68, t)) + '%,' + alpha + ')';
	}
	function draw() {
		var cv = $('board'), ctx = cv.getContext('2d'), x, y, c = cell;
		ctx.clearRect(0, 0, S.w * c, S.h * c);
		ctx.fillStyle = '#14171d';
		ctx.fillRect(0, 0, S.w * c, S.h * c);
		/* 行動範囲 */
		if (S.areaX > 0 && S.areaX < 255) {
			var ax = Math.max(0, S.start.x - S.areaX), ay = Math.max(0, S.start.y - (S.areaY >= 255 ? S.h : S.areaY));
			var bx = Math.min(S.w - 1, S.start.x + S.areaX), by = Math.min(S.h - 1, S.start.y + (S.areaY >= 255 ? S.h : S.areaY));
			ctx.fillStyle = 'rgba(143,224,122,.10)';
			ctx.fillRect(ax * c, ay * c, (bx - ax + 1) * c, (by - ay + 1) * c);
			ctx.strokeStyle = 'rgba(143,224,122,.7)';
			ctx.setLineDash([4, 3]);
			ctx.strokeRect(ax * c + 0.5, ay * c + 0.5, (bx - ax + 1) * c - 1, (by - ay + 1) * c - 1);
			ctx.setLineDash([]);
		}
		/* 格子 */
		ctx.strokeStyle = '#232830';
		ctx.lineWidth = 1;
		ctx.beginPath();
		for (x = 0; x <= S.w; x++) { ctx.moveTo(x * c + 0.5, 0); ctx.lineTo(x * c + 0.5, S.h * c); }
		for (y = 0; y <= S.h; y++) { ctx.moveTo(0, y * c + 0.5); ctx.lineTo(S.w * c, y * c + 0.5); }
		ctx.stroke();
		/* 壁 */
		ctx.fillStyle = '#555b66';
		for (y = 0; y < S.h; y++) { for (x = 0; x < S.w; x++) { if (S.walls[x + y * S.w]) { ctx.fillRect(x * c + 1, y * c + 1, c - 1, c - 1); } } }
		/* 開始位置 */
		ctx.strokeStyle = '#8fe07a';
		ctx.lineWidth = 2;
		ctx.strokeRect(S.start.x * c + 2, S.start.y * c + 2, c - 4, c - 4);
		ctx.lineWidth = 1;
		drawTrail(ctx, c);
		/* 相手・自分（置いた位置） */
		if (S.pc) {
			ctx.fillStyle = '#4c8dff';
			ctx.beginPath(); ctx.arc((S.pc.x + 0.5) * c, (S.pc.y + 0.5) * c, c * 0.36, 0, Math.PI * 2); ctx.fill();
			arrow(ctx, (S.pc.x + 0.5) * c, (S.pc.y + 0.5) * c, S.pdir, c * 0.3, '#0b1b3a');
		}
		ctx.fillStyle = '#f0b84a';
		ctx.beginPath(); ctx.arc((S.self.x + 0.5) * c, (S.self.y + 0.5) * c, c * 0.36, 0, Math.PI * 2); ctx.fill();
		arrow(ctx, (S.self.x + 0.5) * c, (S.self.y + 0.5) * c, S.sdir, c * 0.3, '#3a2a06');
	}
	function dot(ctx, x, y, r, color) {
		ctx.fillStyle = color;
		ctx.beginPath(); ctx.arc((x + 0.5) * cell, (y + 0.5) * cell, r, 0, Math.PI * 2); ctx.fill();
	}
	function drawTrail(ctx, c) {
		var r = S.result;
		if (!r || !r.ok || !r.trail) { return; }
		var tr = r.trail, n = tr.length, i;
		if (r.hook === 'decide') {
			ctx.lineWidth = Math.max(2, c * 0.14);
			for (i = 1; i < n; i++) {
				var t = n > 1 ? i / (n - 1) : 1;
				ctx.strokeStyle = trailColor(t, 0.85);
				ctx.beginPath();
				ctx.moveTo((tr[i - 1][0] + 0.5) * c, (tr[i - 1][1] + 0.5) * c);
				ctx.lineTo((tr[i][0] + 0.5) * c, (tr[i][1] + 0.5) * c);
				ctx.stroke();
			}
			ctx.lineWidth = 1;
			for (i = 0; i < n; i++) { dot(ctx, tr[i][0], tr[i][1], c * 0.16, trailColor(n > 1 ? i / (n - 1) : 1, 0.95)); }
			var last = tr[n - 1];
			ctx.strokeStyle = '#ffffff';
			ctx.lineWidth = 2;
			ctx.beginPath(); ctx.arc((last[0] + 0.5) * c, (last[1] + 0.5) * c, c * 0.42, 0, Math.PI * 2); ctx.stroke();
			ctx.lineWidth = 1;
			var e = r.steps && S.sel >= 0 ? r.steps[S.sel] : null;
			if (e) {
				ctx.strokeStyle = '#ff5fa2';
				ctx.lineWidth = 2;
				ctx.strokeRect(e.x * c + 1, e.y * c + 1, c - 2, c - 2);
				ctx.lineWidth = 1;
			}
		} else if (r.hook === 'pick_move' && r.chain) {
			ctx.lineWidth = Math.max(2, c * 0.12);
			[[0, 1, 'hsla(40,100%,60%,.9)'], [2, 3, 'hsla(215,100%,68%,.9)']].forEach(function (k) {
				ctx.strokeStyle = k[2];
				ctx.beginPath();
				for (var j = 0; j < n; j++) {
					var px = (tr[j][k[0]] + 0.5) * c, py = (tr[j][k[1]] + 0.5) * c;
					if (j === 0) { ctx.moveTo(px, py); } else { ctx.lineTo(px, py); }
				}
				ctx.stroke();
				for (var j2 = 0; j2 < n; j2++) { dot(ctx, tr[j2][k[0]], tr[j2][k[1]], c * 0.14, k[2]); }
			});
			ctx.lineWidth = 1;
			var le = tr[n - 1];
			ctx.strokeStyle = '#ffffff';
			ctx.lineWidth = 2;
			ctx.beginPath(); ctx.arc((le[0] + 0.5) * c, (le[1] + 0.5) * c, c * 0.42, 0, Math.PI * 2); ctx.stroke();
			ctx.beginPath(); ctx.arc((le[2] + 0.5) * c, (le[3] + 0.5) * c, c * 0.42, 0, Math.PI * 2); ctx.stroke();
			ctx.lineWidth = 1;
		}
	}
	function cellAt(ev) {
		var cv = $('board'), rc = cv.getBoundingClientRect();
		var x = Math.floor((ev.clientX - rc.left) / (rc.width / S.w)), y = Math.floor((ev.clientY - rc.top) / (rc.height / S.h));
		if (x < 0 || y < 0 || x >= S.w || y >= S.h) { return null; }
		return { x: x, y: y };
	}
	function clearOverlay() {
		if (S.result) { S.result = null; S.sel = -1; S.decideN = 0; }
	}
	var paintVal = 1, painting = false;
	function applyTool(p, first) {
		var i = p.x + p.y * S.w;
		if (S.tool === 'wall') {
			if ((p.x === S.self.x && p.y === S.self.y) || (S.pc && p.x === S.pc.x && p.y === S.pc.y)) { return; }
			if (first) { paintVal = S.walls[i] ? 0 : 1; }
			if (S.walls[i] !== paintVal) { S.walls[i] = paintVal; changed(); }
		} else if (S.tool === 'self') {
			if (S.pc && p.x === S.pc.x && p.y === S.pc.y) { setMsg('warn', '相手と同じマスには置けません。'); return; }
			S.walls[i] = 0;
			if (S.self.x === S.start.x && S.self.y === S.start.y) { S.start = { x: p.x, y: p.y }; }
			S.self = { x: p.x, y: p.y };
			changed();
		} else if (S.tool === 'start') {
			S.walls[i] = 0;
			S.start = { x: p.x, y: p.y };
			changed();
		} else if (S.tool === 'pc') {
			if (p.x === S.self.x && p.y === S.self.y) { setMsg('warn', '自分と同じマスには置けません。'); return; }
			S.walls[i] = 0;
			S.pc = { x: p.x, y: p.y };
			changed();
		} else if (S.tool === 'nopc') {
			if (S.pc) { S.pc = null; changed(); }
		}
	}
	function changed() {
		clearOverlay();
		boardInfo();
		draw();
		save();
	}

	/* ---- スクリプト欄（行番号・エラー行。タブは空白 2 つ） ---- */
	function renderGutter() {
		var ta = $('script'), n = ta.value.split('\n').length, g = $('gutter');
		g.textContent = '';
		for (var i = 1; i <= n; i++) {
			var d = h('div', { text: String(i) });
			if (i === S.errLine) { d.className = 'err'; }
			g.appendChild(d);
		}
		g.scrollTop = ta.scrollTop;
		var b = byteLen(ta.value);
		$('bytes').textContent = b + ' / ' + SCRIPT_MAX + ' バイト' + (b > SCRIPT_MAX ? '（長すぎます）' : '');
		$('bytes').style.color = b > SCRIPT_MAX ? 'var(--ng)' : '';
	}
	function setScript(text) {
		$('script').value = text;
		S.errLine = 0;
		$('script-err').textContent = '';
		renderGutter();
		save();
	}
	function gotoLine(line) {
		var ta = $('script'), lines = ta.value.split('\n'), pos = 0;
		for (var i = 0; i < line - 1 && i < lines.length; i++) { pos += lines[i].length + 1; }
		ta.focus();
		ta.setSelectionRange(pos, pos + (lines[line - 1] || '').length);
		ta.scrollTop = Math.max(0, (line - 3) * 18);
		renderGutter();
	}
	function errBox(d, text) {
		var line = d.line | 0, kids = [h('div', { class: 'where', text: line ? line + '行目' : 'スクリプト全体' }), h('div', { text: d.reason || d.error || d.message || '' })];
		if (line) {
			var lines = String(text).split('\n');
			kids.push(h('pre', { class: 'src' }, [h('span', { class: 'ln', text: String(line) }), (lines[line - 1] || '').replace(/\r$/, '')]));
			kids.push(h('button', { type: 'button', class: 'b small', text: 'この行へ移動', onclick: function () { gotoLine(line); } }));
		}
		return h('div', { class: 'scripterr', role: 'alert' }, kids);
	}
	function noTabs() {
		var ta = $('script');
		if (ta.value.indexOf('\t') < 0) { return; }
		var p = ta.selectionStart;
		var before = ta.value.slice(0, p).split('\t').length - 1;
		ta.value = ta.value.replace(/\t/g, '  ');
		ta.setSelectionRange(p + before, p + before);
	}
	function onKeyDown(e) {
		if (e.key === 'Tab' && !e.ctrlKey && !e.altKey && !e.metaKey) {
			e.preventDefault();
			var ta = e.target, a = ta.selectionStart, b = ta.selectionEnd;
			ta.value = ta.value.slice(0, a) + '  ' + ta.value.slice(b);
			ta.setSelectionRange(a + 2, a + 2);
			renderGutter();
			save();
		}
	}

	/* ---- スクリプトの選び（保存済み・見本） ---- */
	function loadScriptList(selectId) {
		return api('/api/admin/npcscript/list').then(function (r) {
			var sel = $('src');
			sel.textContent = '';
			sel.appendChild(h('option', { value: '', text: '（いまのテキストのまま）' }));
			if (r.status === 200 && r.data && r.data.scripts) {
				S.scripts = r.data.scripts;
				r.data.scripts.forEach(function (s) {
					sel.appendChild(h('option', { value: String(s.id), text: s.id + '番：' + (s.name || '（名前なし）') + (s.byState ? '' : '（使わない）') }));
				});
				if (selectId) { sel.value = String(selectId); }
			} else {
				if (r.status === 401) { setMsg('ng', errText(r)); }
				sel.firstChild.textContent = '（一覧を読めませんでした）';
			}
		});
	}
	function pickSaved() {
		var id = $('src').value;
		if (!id) { return; }
		api('/api/admin/npcscript/get', { id: Number(id) }).then(function (r) {
			if (r.status !== 200) { setMsg('ng', errText(r)); return; }
			setScript(r.data.script || '');
			setMsg('ok', id + '番「' + (r.data.name || '') + '」を読み込みました（保存済みの版。ここで書き換えても保存はされません）。');
			clearOverlay(); draw();
		});
	}
	function pickSample() {
		var key = $('sample').value;
		if (!key || !SAMPLE_FILES[key]) { return; }
		fetch(SAMPLE_FILES[key]).then(function (res) { return res.ok ? res.text() : Promise.reject(new Error(String(res.status))); }).then(function (t) {
			setScript(t.replace(/\t/g, '  '));
			$('src').value = '';
			if (SAMPLE_HOOK[key]) { $('hook').value = SAMPLE_HOOK[key]; fillTypes(SAMPLE_TYPE[key] || 0); onHookChange(); }
			setMsg('ok', '見本を読み込みました。フックは「' + $('hook').value + '」にしました。');
			$('sample').value = '';
		}, function () { setMsg('ng', '見本を読み込めませんでした。'); });
	}

	/* ---- フックの切り替え ---- */
	function fillTypes(want) {
		var hook = $('hook').value, list = NTYPES[hook] || NTYPES.decide, sel = $('ntype'), ok = false;
		sel.textContent = '';
		list.forEach(function (t) {
			sel.appendChild(h('option', { value: String(t[0]), text: t[1] }));
			if (t[0] === want) { ok = true; }
		});
		sel.value = String(ok ? want : list[0][0]);
	}
	function onHookChange() {
		var hook = $('hook').value, dec = hook === 'decide';
		fillTypes(Number($('ntype').value));
		$('p-decide').hidden = !dec;
		$('p-enemy').hidden = dec;
		$('p-chain').hidden = hook !== 'pick_move';
		S.obs = null; S.obsKey = ''; S.obsDirty = false;
		clearOverlay();
		draw();
		save();
		if (!dec) { regenObs(); }
	}

	/* ---- 敵のフックの観測（盤面から作った初期値。項目ごと・JSON で手直し） ---- */
	function obsKeyNow() { return $('hook').value + '|' + JSON.stringify(boardBody()) + '|' + $('seed').value; }
	function fetchObs() {
		return api('/api/admin/npcscript/lab/run', { hook: $('hook').value, mode: 'obs', board: boardBody(), seed: seedValue() }).then(function (r) {
			if (r.status !== 200 || !r.data || !r.data.obs) {
				setMsg('ng', errText(r));
				return false;
			}
			S.obs = r.data.obs;
			S.obsKey = obsKeyNow();
			S.obsDirty = false;
			renderObsForm();
			return true;
		});
	}
	function regenObs() {
		S.obsDirty = false;
		return fetchObs().then(function (ok) { if (ok) { $('e-state').textContent = '盤面から作りました'; } });
	}
	function seedValue() { return clampInt($('seed').value, 0, 4294967295, 1); }
	function syncObsJson() {
		$('obsjson').value = JSON.stringify(S.obs, null, 1);
		$('obsjson-err').textContent = '';
	}
	function renderObsForm() {
		var box = $('obsform');
		box.textContent = '';
		if (!S.obs) { return; }
		Object.keys(S.obs).forEach(function (k) {
			var v = S.obs[k], input;
			if (v !== null && typeof v === 'object') { return; }		/* 配列・表は JSON で */
			if (k === 'now') { return; }
			if (OBS_SELECT[k]) {
				input = h('select', { id: 'obs-' + k }, OBS_SELECT[k].map(function (o) { return h('option', { value: o, text: o }); }));
				input.value = v;
				input.addEventListener('change', function () { S.obs[k] = input.value; obsEdited(); });
			} else if (typeof v === 'boolean') {
				input = h('input', { type: 'checkbox', id: 'obs-' + k });
				input.checked = v;
				input.addEventListener('change', function () { S.obs[k] = input.checked; obsEdited(); });
			} else {
				input = h('input', { type: 'number', id: 'obs-' + k });
				input.value = v;
				input.addEventListener('change', function () { S.obs[k] = Number(input.value); obsEdited(); });
			}
			var lab = h('label', { class: 'f', for: 'obs-' + k, text: OBS_LABEL[k] || k });
			box.appendChild(h('div', {}, [lab, input]));
		});
		syncObsJson();
	}
	function obsEdited() {
		S.obsDirty = true;
		$('e-state').textContent = '観測を手直ししています';
		syncObsJson();
	}
	function onObsJson() {
		var t = $('obsjson').value, o;
		try { o = JSON.parse(t); } catch (e) { $('obsjson-err').textContent = 'JSON として読めません: ' + e.message; $('obsjson-err').style.color = 'var(--ng)'; return; }
		if (!o || typeof o !== 'object' || Array.isArray(o)) { $('obsjson-err').textContent = 'JSON のオブジェクトで書いてください。'; return; }
		S.obs = o;
		S.obsDirty = true;
		$('obsjson-err').textContent = '';
		$('obsjson-err').style.color = '';
		$('e-state').textContent = '観測を手直ししています';
		renderObsForm();
		$('obsjson').value = t;
	}

	/* ---- 試験の実行 ---- */
	function runBody(extra) {
		var b = { hook: $('hook').value, npcType: Number($('ntype').value), script: $('script').value, seed: seedValue(), board: boardBody() };
		Object.keys(extra || {}).forEach(function (k) { b[k] = extra[k]; });
		return b;
	}
	function run(body, after) {
		if (S.busy) { return; }
		readBoardInputs();
		if (byteLen($('script').value) > SCRIPT_MAX) { setMsg('ng', 'スクリプトが長すぎます（' + SCRIPT_MAX + ' バイトまで）。'); return; }
		setBusy(true);
		setMsg('', '');
		api('/api/admin/npcscript/lab/run', body).then(function (r) {
			setBusy(false);
			S.errLine = 0;
			$('script-err').textContent = '';
			if (r.status !== 200) {
				var d = r.data || {};
				if (d.line) {
					S.errLine = d.line | 0;
					$('script-err').appendChild(errBox(d, $('script').value));
					setMsg('ng', 'スクリプトを読み込めませんでした。');
				} else {
					setMsg('ng', errText(r));
				}
				renderGutter();
				S.result = null;
				draw();
				return;
			}
			renderGutter();
			S.result = r.data;
			S.sel = -1;
			draw();
			after(r.data);
			$('result-card').hidden = false;
		});
	}

	function runDecide(n) {
		S.decideN = n;
		run(runBody({ steps: n }), function (d) { renderDecide(d, n); });
	}
	function runEnemy() {
		var go = function () {
			run(runBody({ obs: S.obs }), function (d) { renderEnemy(d); });
		};
		if (!S.obs || (!S.obsDirty && S.obsKey !== obsKeyNow())) {
			fetchObs().then(function (ok) { if (ok) { go(); } });
		} else {
			go();
		}
	}
	function runChain() {
		var n = clampInt($('c-n').value, 1, 50, 20), dir = clampInt($('c-dir').value, -1, 3, -1);
		run(runBody({ chain: { n: n, pcDir: dir } }), function (d) { renderChain(d); });
	}

	/* ---- 結果の表示 ---- */
	function chip(text, cls) { return h('span', { class: 'chip' + (cls ? ' ' + cls : ''), text: text }); }
	function fmtSec(ms) { return (ms / 1000).toFixed(2) + ' 秒'; }
	function statChips(st, extraKids) {
		var kids = [];
		if (st) {
			kids.push(chip('最大の命令数 約' + st.insnMax + ' / 上限 ' + st.insnLimit, st.insnMax >= st.insnLimit * 0.8 ? 'ng' : 'ok'));
			kids.push(chip('メモリ 最大 ' + Math.round(st.memMax / 1024) + 'KB / 上限 ' + Math.round(st.memLimit / 1024) + 'KB', st.memMax >= st.memLimit * 0.8 ? 'ng' : 'ok'));
			if (st.disabled) { kids.push(chip('スクリプトが止まりました（失敗続き）', 'ng')); }
		}
		return h('div', { class: 'chips' }, kids.concat(extraKids || []));
	}
	function logBox(st) {
		if (!st || !st.log || !st.log.length) { return h('div', { class: 'sub', text: 'log() の出力はありません。' }); }
		return h('div', {}, [h('div', { class: 'sub', text: 'log() の出力（新しい ' + st.log.length + ' 件）' }), h('pre', { class: 'log', text: st.log.join('\n') })]);
	}
	function lastErrBox(st) {
		if (!st || !st.lastError) { return null; }
		return h('div', { class: 'msg ng' }, [h('div', { text: '最後のエラー（本番ならこの回は今までの動きへ退避します）' }), h('div', { text: st.lastError })]);
	}

	function renderDecide(d, n) {
		var box = $('result'), sm = d.summary, st = d.stats;
		box.textContent = '';
		var chips = [
			chip('判断 ' + sm.calls + ' 回（歩数 ' + n + '）'),
			chip('歩いた ' + sm.moves + ' 歩'),
			chip('壁などで止まった ' + sm.blocked + ' 回', sm.blocked ? 'off' : ''),
			chip('向かい合い待ち ' + sm.talks + ' 回', sm.talks ? 'off' : ''),
			chip('退避 ' + sm.fallbacks + ' 回' + (sm.fallbacks ? '（エラー）' : '（なし）'), sm.fallbacks ? 'ng' : 'ok'),
			chip('1 回の命令数 平均 約' + sm.insnAvg.toFixed(0) + '・最大 約' + sm.insnMax),
			chip('仮想時間 ' + fmtSec(sm.endT)),
			chip('終わりの位置 (' + sm.endX + ',' + sm.endY + ')・向き ' + DIRS[sm.endDir])
		];
		if (d.npcType !== 2) { chips.push(chip('効果を変えた ' + (sm.effects || 0) + ' 回・終わりの効果 ' + sm.endEffect + '（byEfect=' + (sm.endEffect | 0x80) + '）', sm.effects ? 'ok' : 'off')); }
		box.appendChild(statChips(st, chips));
		box.appendChild(h('div', { class: 'sub', text: '命令数は 1000 命令きざみの目安です（0 は 1000 命令未満）。軌跡は盤面に重ねてあります（薄い＝最初、濃い・明るい＝あと。白い輪＝終わりの位置。表の行を押すとそのマスを桃色で囲みます）。' }));
		if (d.stop) { box.appendChild(h('div', { class: 'msg warn', text: d.stop })); }
		if (d.truncated) { box.appendChild(h('div', { class: 'msg warn', text: '命令の記録が多いので、途中から表に出していません。' })); }
		var le = lastErrBox(st);
		if (le) { box.appendChild(le); }
		var tb = h('tbody');
		d.steps.forEach(function (e, i) {
			var tr = h('tr', { 'data-i': String(i) }, [
				h('td', { class: 'num', text: e.n ? String(e.n) : '' }),
				h('td', { class: 'num', text: (e.t / 1000).toFixed(2) }),
				h('td', { class: 'cmd-' + e.cmd, text: cmdText(e) }),
				h('td', { text: '(' + e.fx + ',' + e.fy + ') → (' + e.x + ',' + e.y + ') ' + DIRS[e.d] }),
				h('td', { class: 'num', text: e.n ? String(e.insn) : '' }),
				h('td', { text: e.note || '' })
			]);
			tr.style.cursor = 'pointer';
			tr.addEventListener('click', function () {
				S.sel = (S.sel === i) ? -1 : i;
				Array.prototype.forEach.call(tb.children, function (x, j) { x.className = (j === S.sel) ? 'sel' : ''; });
				draw();
			});
			tb.appendChild(tr);
		});
		box.appendChild(h('div', { class: 'cmdwrap tablewrap' }, [h('table', { class: 't' }, [
			h('thead', {}, [h('tr', {}, [h('th', { class: 'num', text: '#' }), h('th', { class: 'num', text: '時刻(秒)' }), h('th', { text: '命令' }), h('th', { text: '位置の動き' }), h('th', { class: 'num', text: '命令数' }), h('th', { text: 'メモ' })])]),
			tb
		])]));
		box.appendChild(logBox(st));
	}
	function cmdText(e) {
		if (e.cmd === 'step') { return 'step(' + DIRS[e.dir] + ')'; }
		if (e.cmd === 'face') { return 'face(' + DIRS[e.dir] + ')'; }
		if (e.cmd === 'wait') { return 'wait(' + e.ms + ')'; }
		if (e.cmd === 'effect') { return 'effect(' + e.eff + ')'; }
		if (e.cmd === 'talk') { return '（向かい合い）'; }
		if (e.cmd === 'home') { return '（開始位置へ戻す）'; }
		return '（退避）';
	}

	function renderEnemy(d) {
		var box = $('result'), r = d.result, st = d.stats;
		box.textContent = '';
		var same = r.same === null ? null : r.same;
		var chips = [
			chip(r.fallback ? '退避になりました' : '退避なし', r.fallback ? 'ng' : 'ok'),
			same === null ? chip('既定との比較なし') : chip(same ? 'C++ の既定と同じ' : 'C++ の既定と違う', same ? 'ok' : ''),
			chip('命令数 約' + st.insn + '（1000 きざみ）'),
			chip('メモリ ' + Math.round(st.mem / 1024) + 'KB')
		];
		box.appendChild(statChips(st, chips));
		var dl = h('dl', { class: 'kv' });
		function kv(k, v, cls) { dl.appendChild(h('dt', { text: k })); dl.appendChild(h('dd', { text: v, class: cls || '' })); }
		kv('フック', d.hook);
		kv('スクリプトの返り値', r.answer);
		kv('C++ の既定', r.default);
		kv('比べた結果', same === null ? '（退避のため比べません）' : (same ? '同じ' : '違う'), same === null ? '' : (same ? 'same' : 'diff'));
		kv('サーバーが採用する値', r.adopted);
		if (r.fallback) { kv('退避の理由', r.error, 'diff'); }
		if (r.note) { kv('補足', r.note); }
		box.appendChild(dl);
		box.appendChild(logBox(st));
	}

	function renderChain(d) {
		var box = $('result'), sm = d.summary, st = d.stats;
		box.textContent = '';
		box.appendChild(statChips(st, [
			chip('判断 ' + sm.calls + ' 回'),
			chip('進んだ ' + sm.moves + '・歩かなかった ' + sm.waits),
			chip('退避 ' + sm.fallbacks + ' 回', sm.fallbacks ? 'ng' : 'ok'),
			chip('命令数 平均 約' + sm.insnAvg.toFixed(0) + '・最大 約' + sm.insnMax),
			chip('終わりの位置 (' + sm.endX + ',' + sm.endY + ')')
		]));
		box.appendChild(h('div', { class: 'sub', text: '盤面の橙の線が敵、青の線が相手の動きです（白い輪＝終わりの位置）。' }));
		if (d.stop) { box.appendChild(h('div', { class: 'msg ok', text: d.stop })); }
		var tb = h('tbody');
		d.chain.forEach(function (e) {
			tb.appendChild(h('tr', {}, [
				h('td', { class: 'num', text: String(e.i) }),
				h('td', { text: '(' + e.sx + ',' + e.sy + ')' }),
				h('td', { text: '(' + e.px + ',' + e.py + ')' }),
				h('td', { text: e.answer + (e.fallback ? '／' + (e.error || '') : '') }),
				h('td', { text: e.default }),
				h('td', { text: e.same ? '同じ' : '違う', class: e.same ? 'same' : 'diff' }),
				h('td', { text: e.adopted }),
				h('td', { text: e.moved ? '進んだ' : '歩かない' })
			]));
		});
		box.appendChild(h('div', { class: 'cmdwrap tablewrap' }, [h('table', { class: 't' }, [
			h('thead', {}, [h('tr', {}, ['#', '敵の位置', '相手の位置', 'スクリプトの答え', 'C++ の既定', '比べ', '採用', '結果'].map(function (t) { return h('th', { text: t }); }))]),
			tb
		])]));
		var le = lastErrBox(st);
		if (le) { box.appendChild(le); }
		box.appendChild(logBox(st));
	}

	/* ---- 起動 ---- */
	function init() {
		var restored = load();
		if (!restored) { initialBoard(15, 11); S.pc = { x: 11, y: 5 }; S.pdir = 2; }
		if (!S.walls) { initialBoard(15, 11); }
		if (!$('script').value) {
			$('script').value = '-- 試験場：保存せずに試せます。見本を選ぶか、ここに書いてください\nfunction decide(obs)\n  return wait(1000)\nend\n';
		}
		writeBoardInputs();
		layout();
		boardInfo();
		draw();
		renderGutter();
		onHookChange();

		/* 盤面 */
		var cv = $('board');
		cv.addEventListener('pointerdown', function (ev) {
			var p = cellAt(ev);
			if (!p) { return; }
			ev.preventDefault();
			cv.setPointerCapture(ev.pointerId);
			painting = true;
			applyTool(p, true);
		});
		cv.addEventListener('pointermove', function (ev) {
			if (!painting || S.tool !== 'wall') { return; }
			var p = cellAt(ev);
			if (p) { applyTool(p, false); }
		});
		function stop() { painting = false; }
		cv.addEventListener('pointerup', stop);
		cv.addEventListener('pointercancel', stop);
		Array.prototype.forEach.call(document.querySelectorAll('input[name=tool]'), function (r) {
			r.addEventListener('change', function () {
				S.tool = r.value;
				Array.prototype.forEach.call(document.querySelectorAll('#tools label'), function (l) { l.className = l.firstChild.checked ? 'on' : ''; });
			});
		});
		['sdir', 'pdir', 'areaX', 'areaY'].forEach(function (id) {
			$(id).addEventListener('change', function () { readBoardInputs(); changed(); });
		});
		$('b-resize').addEventListener('click', function () {
			var w = clampInt($('bw').value, 1, BOARD_MAX, S.w), hh = clampInt($('bh').value, 1, BOARD_MAX, S.h);
			var old = S.walls, ow = S.w, oh = S.h, nw = new Uint8Array(w * hh);
			for (var y = 0; y < Math.min(oh, hh); y++) { for (var x = 0; x < Math.min(ow, w); x++) { nw[x + y * w] = old[x + y * ow]; } }
			S.w = w; S.h = hh; S.walls = nw;
			function fit(p) { return { x: Math.min(p.x, w - 1), y: Math.min(p.y, hh - 1) }; }
			S.self = fit(S.self); S.start = fit(S.start);
			if (S.pc) { S.pc = fit(S.pc); if (S.pc.x === S.self.x && S.pc.y === S.self.y) { S.pc = null; } }
			S.walls[S.self.x + S.self.y * w] = 0; S.walls[S.start.x + S.start.y * w] = 0;
			if (S.pc) { S.walls[S.pc.x + S.pc.y * w] = 0; }
			writeBoardInputs();
			layout();
			changed();
		});
		$('b-clear').addEventListener('click', function () { S.walls.fill(0); changed(); });
		$('b-reset').addEventListener('click', function () {
			initialBoard(S.w, S.h);
			if (S.w > 8) { S.pc = { x: Math.min(S.w - 1, S.self.x + 8), y: S.self.y }; S.pdir = 2; }
			S.sdir = 1; S.areaX = 0; S.areaY = 0;
			writeBoardInputs();
			changed();
		});
		window.addEventListener('resize', function () { layout(); draw(); });

		/* スクリプト */
		var ta = $('script');
		ta.addEventListener('input', function () { noTabs(); S.errLine = 0; $('script-err').textContent = ''; renderGutter(); save(); });
		ta.addEventListener('scroll', function () { $('gutter').scrollTop = ta.scrollTop; });
		/* 行番号欄の高さは入力欄に合わせる（行数が多くても枠が伸びないように） */
		var syncGutterH = function () { $('gutter').style.height = ta.offsetHeight + 'px'; };
		syncGutterH();
		if (window.ResizeObserver) { new ResizeObserver(syncGutterH).observe(ta); }
		ta.addEventListener('keydown', onKeyDown);
		$('src').addEventListener('change', pickSaved);
		$('sample').addEventListener('change', pickSample);
		$('hook').addEventListener('change', onHookChange);
		$('ntype').addEventListener('change', save);
		$('seed').addEventListener('change', function () { save(); S.obsKey = ''; });

		/* 実行 */
		$('d-one').addEventListener('click', function () { runDecide(Math.min(STEPS_MAX, (S.decideN || 0) + 1)); });
		$('d-run').addEventListener('click', function () { runDecide(clampInt($('d-n').value, 1, STEPS_MAX, 30)); });
		$('d-reset').addEventListener('click', function () { S.decideN = 0; S.result = null; S.sel = -1; $('result-card').hidden = true; draw(); });
		$('e-run').addEventListener('click', runEnemy);
		$('e-regen').addEventListener('click', regenObs);
		$('c-run').addEventListener('click', runChain);
		$('obsjson').addEventListener('change', onObsJson);

		/* /npc-script の「試験場で動かす」から渡されたテキスト（保存していない編集中のもの）を取り込む */
		try {
			var imp = localStorage.getItem('sbo-npc-script-lab-import');
			if (imp != null) {
				localStorage.removeItem('sbo-npc-script-lab-import');
				setScript(imp.replace(/\t/g, '  '));
				var m = /function\s+(decide|pick_target|should_giveup|pick_move|pick_magic|battle_decide|merc_pick_enemy|merc_giveup|merc_use_item|merc_follow|merc_approach|merc_rejoin)\s*\(/.exec(imp);
				if (m) { $('hook').value = m[1]; onHookChange(); }
				setMsg('ok', '村人の動きのエディタで編集中のテキストを取り込みました（保存はされていません）。');
			}
		} catch (e) { /* 取り込めなくても動く */ }
		var qs = new URLSearchParams(location.search), want = qs.get('script');
		loadScriptList(want).then(function () {
			if (want && $('src').value === want) { pickSaved(); }
		});
	}
	init();
})();
