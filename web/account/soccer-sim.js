/* ========================================================================= */
/* soccer-sim.js																 */
/* サッカーの試せるページ（soccer-sim.html）の動き								 */
/* ========================================================================= */
/*
 * 画面：
 *   ・左右の作戦を選ぶ（基本の作戦・自分の指示書・みんなの公開指示書・貼り付けたスクリプト）。「試合を始める」で API（/api/soccer/sim/run）を呼ぶ。
 *     選べる作戦の一覧は /api/soccer/sim/options。書き間違いのスクリプトは、行・桁・理由・ヒントと、その行の文を出す
 *   ・返ってきた記録（docs/soccer.md「試せるページ（シミュレーション）」）を再生する：Canvas に床・壁・ゴール・得点板・選手 6 人・ボール。
 *     再生／一時停止・1x/2x/4x/8x・シークバー・得点と経過時間・出来事の一覧（押すとそこへ飛ぶ）・試合のあとの数字（移動距離・ボール保持・押した回数・膠着・行動の使用回数）
 *   ・行動ログ：「誰が・いつ・何をしたか」を、再生に合わせて流す（最新へ自動スクロール・行を押すとその時刻へ）。出どころは
 *     ①記録の events（ゴール・笛・発言など。rule＝採用した作戦のルール、act＝選手の行動の切り替わりはサーバーが足した記録。古い記録には無い）と
 *     ②frames（位置・向き・ボール）から作る移動・キック・パス。だれ・種類で絞れる
 *   ・記録は 250ms ごと。表示は隣り合う記録の間を直線でつなぐ（ワープ（ボールを戻した時など）は飛ばす）
 * 本人確認は localStorage の sbo_device_token（soccer-sheet と同じ）。URL 直（/soccer-sim）でも、ログインしたことがある端末ならそのまま使える。
 *   トークンが無い・無効（401）の時は、ゲームに入ってログインしてから開く案内（「ゲームを開く」）を出す（ドット絵工房と同じ）。
 * ポップアップ（?popup=1）の時だけ「別タブで開く」も出す（同じページを popup 無しで別タブに開く。スクリプトを書きかけ・スマホの時は確認を出す）。
 * 指示書の編集画面からは、sessionStorage の sbo_soccer_sim_prefill（{side, kind:'mine'|'script', id|script,name}）で作戦を渡してくる。
 * ゲームの中のポップアップ（?popup=1。iframe）では、閉じるボタン・Esc で親（sbocli.html）に閉じてもらう。
 */
(function () {
	'use strict';

	var COLORS = ['#e5534b', '#4c8dff'];
	var TEAM_WORD = ['あか', 'あお'];
	var ACT_LABEL = {
		wait: '待つ', pushAround: '回り込んで押す', tap: 'ちょん押し', receive: '受け位置へ先回り', switchPush: '押し替える',
		waitReturn: '戻り球を待つ', hold: '持ち場に残る', cutBack: '折り返しを切る', sidePush: '横へ逃がす', stand: '立つ',
		pushDir: '向きを決めて押す', follow: 'ボールに付いていく', waitAt: '先読み待ち'
	};
	var STATE_LABEL = ['待機', '入場', 'あいさつ', 'プレイ', 'ゴール', '整列', '再開待ち', '終了', '退場', 'ボール戻し', '笛', '合図待ち', '終了後のボール戻し'];
	var SYSTEM_KINDS = { goal: 1, finish: 1, restart: 1, forced: 1, msg: 1 };
	var BUBBLE_MARK = { whistle: '♪', dots: '…', cheer: '！', sad: '；；' };
	var BUBBLE_MS = 2200;
	var KIND_LABEL = { base: '基本の作戦', mine: '自分の指示書', public: 'みんなの公開指示書', script: 'スクリプトを貼る' };
	var KINDS = ['base', 'mine', 'public', 'script'];
	var SPEEDS = [1, 2, 4, 8];
	/* 行動ログの種類（kind）→ 絞り込みの束 */
	var LOG_CAT = { move: 'move', kick: 'ball', pass: 'ball', goal: 'game', whistle: 'game', dots: 'game', cheer: 'game', sad: 'game', finish: 'game', restart: 'game', forced: 'game', msg: 'game', rule: 'tactic', act: 'tactic', speech: 'talk' };
	var LOG_EMOTE = { whistle: '笛を吹いた', dots: '合図を待っている（…）', cheer: '喜んだ', sad: '悲しんだ' };
	var LOG_DOM_MAX = 300;			/* 行動ログに DOM として置く行の数（古い方から消す。戻る・シークでは作り直す） */
	var LOG_DERIVE_MAX = 6000;		/* frames から作る移動・キックの行の上限 */
	var DIR_DX = [0, 0, -1, 1], DIR_DY = [-1, 1, 0, 0];		/* 向き 0=上 1=下 2=左 3=右 */

	function $(id) {
		return document.getElementById(id);
	}
	function lsGet(k) {
		try { return window.localStorage.getItem(k); } catch (e) { return null; }
	}
	function ssGet(k) {
		try { return window.sessionStorage.getItem(k); } catch (e) { return null; }
	}
	function ssDel(k) {
		try { window.sessionStorage.removeItem(k); } catch (e) { /* なし */ }
	}
	function h(tag, attrs, kids) {
		var el = document.createElement(tag);
		Object.keys(attrs || {}).forEach(function (k) {
			var v = attrs[k];
			if (k === 'text') {
				el.textContent = v;
			} else if (k === 'class') {
				el.className = v;
			} else if (k.slice(0, 2) === 'on') {
				el.addEventListener(k.slice(2), v);
			} else if (v === true) {
				el.setAttribute(k, '');
			} else if (v !== false && v != null) {
				el.setAttribute(k, v);
			}
		});
		(kids || []).forEach(function (c) {
			if (c != null) {
				el.appendChild(typeof c === 'string' ? document.createTextNode(c) : c);
			}
		});
		return el;
	}
	function mmss(ms) {
		var s = Math.max(0, Math.floor(ms / 1000));
		return Math.floor(s / 60) + ':' + (s % 60 < 10 ? '0' : '') + (s % 60);
	}

	var bPopup = /[?&]popup=1(&|$)/.test(location.search);
	var bFromEdit = /[?&]from=edit(&|$)/.test(location.search);

	/* ---- 状態 ---- */
	var S = {
		opts: null,				/* /api/soccer/sim/options の結果 */
		side: [{ kind: 'base', item: '' }, { kind: 'base', item: '' }],		/* 左右の選び方（item は選んだ作戦の id） */
		rec: null,				/* 試合の記録 */
		t: 0,					/* 再生位置（記録の時刻。ミリ秒） */
		playing: false,
		speed: 1,
		busy: false,
		lastReq: null,			/* 直近に送った左右（エラーの行を出すため、スクリプトの文章を覚える） */
		cs: 0
	};

	function token() {
		var t = lsGet('sbo_device_token');
		return /^[0-9a-f]{64}$/.test(t || '') ? t : '';
	}
	function api(path, body) {
		var b = body || {};
		b.token = token();
		return fetch('/api/soccer/sim/' + path, {
			method: 'POST',
			headers: { 'Content-Type': 'application/json' },
			body: JSON.stringify(b)
		}).then(function (res) {
			return res.json().catch(function () { return {}; }).then(function (data) {
				return { status: res.status, data: data || {} };
			});
		}, function () {
			return { status: 0, data: {} };
		});
	}
	function errText(r) {
		var d = r.data || {};
		if (r.status === 0) {
			return 'サーバーにつながりませんでした。';
		}
		if (r.status === 401) {
			return 'ログインの記憶が無効です。ゲームにログインし直してから、もう一度開いてください。';
		}
		if (d.message) {
			return d.message;
		}
		if (r.status === 429) {
			return '短い間に試しすぎです。しばらくしてからやり直してください。';
		}
		if (r.status === 503) {
			return 'サーバーの準備中か、混み合っています。少し待ってからやり直してください。';
		}
		return '試合を始められませんでした（' + (d.error || r.status) + '）';
	}

	/* ---- 閉じる（ゲームの中のポップアップなら親に頼む） ---- */
	function closePage() {
		if (bPopup && window.parent && window.parent !== window) {
			window.parent.postMessage({ sboSoccerSheet: 'close' }, location.origin);
		} else if (window.history.length > 1) {
			window.history.back();
		} else {
			window.close();
		}
	}

	/* ====================================================================== */
	/* 作戦の選び方															 */
	/* ====================================================================== */
	function itemsOf(kind) {
		var o = S.opts || {};
		return (kind === 'base' ? o.bases : kind === 'mine' ? o.mine : kind === 'public' ? o.public : null) || [];
	}
	function fillKind(i) {
		var sel = $('kind-' + i);
		sel.textContent = '';
		KINDS.forEach(function (k) {
			sel.appendChild(h('option', { value: k, text: KIND_LABEL[k] }));
		});
		sel.value = S.side[i].kind;
	}
	function fillItems(i) {
		var kind = S.side[i].kind, sel = $('item-' + i), list = itemsOf(kind);
		var bScript = kind === 'script';
		$('scriptbox-' + i).hidden = !bScript;
		sel.hidden = bScript;
		$('item-label-' + i).hidden = bScript;
		$('desc-' + i).hidden = bScript;
		sel.textContent = '';
		if (!bScript) {
			if (!list.length) {
				sel.appendChild(h('option', { value: '', text: kind === 'mine' ? '（自分の指示書はまだありません）' : kind === 'public' ? '（公開された指示書はまだありません）' : '（読み込み中）' }));
				sel.disabled = true;
			} else {
				sel.disabled = false;
				list.forEach(function (it) {
					sel.appendChild(h('option', { value: String(it.id), text: it.name }));
				});
				var keep = S.side[i].item;
				if (!list.some(function (it) { return String(it.id) === String(keep); })) {
					keep = String(list[0].id);
				}
				sel.value = keep;
				S.side[i].item = keep;
			}
		}
		showDesc(i);
	}
	function showDesc(i) {
		var kind = S.side[i].kind, list = itemsOf(kind), id = S.side[i].item, d = '';
		list.forEach(function (it) {
			if (String(it.id) === String(id)) {
				d = it.desc || '';
			}
		});
		$('desc-' + i).textContent = d;
	}
	function wireSide(i) {
		fillKind(i);
		$('kind-' + i).addEventListener('change', function () {
			S.side[i].kind = $('kind-' + i).value;
			S.side[i].item = '';
			fillItems(i);
		});
		$('item-' + i).addEventListener('change', function () {
			S.side[i].item = $('item-' + i).value;
			showDesc(i);
		});
		fillItems(i);
	}
	/* 片側を書き込む（コピー・入れ替え・編集画面からの受け取り用） */
	function setSide(i, o) {
		S.side[i].kind = o.kind;
		S.side[i].item = o.item == null ? '' : String(o.item);
		$('kind-' + i).value = o.kind;
		$('script-' + i).value = o.script || '';
		$('sname-' + i).value = o.name || '';
		fillItems(i);
	}
	function getSide(i) {
		return { kind: S.side[i].kind, item: S.side[i].item, script: $('script-' + i).value, name: $('sname-' + i).value };
	}
	/* API へ渡す形。選べない時は文（理由） */
	function sideRequest(i) {
		var s = getSide(i), word = i === 0 ? '左' : '右';
		if (s.kind === 'script') {
			if (!s.script.replace(/\s/g, '')) {
				return { error: word + 'チームのスクリプトが空です。' };
			}
			var o = { kind: 'script', script: s.script };
			if (s.name.trim()) {
				o.name = s.name.trim();
			}
			return { req: o };
		}
		if (s.item === '') {
			return { error: word + 'チームの作戦を選んでください。' };
		}
		return { req: { kind: s.kind, id: Number(s.item) } };
	}

	/* ---- 別タブで開く（ゲームの中のポップアップの時だけ出すボタン） ---- */
	/* スマホ・タブレットか（ゲーム側が body.sbo-pad を付ける。同じ生成元なので親を見られる。見られなければ画面の様子で決める） */
	function isPadLike() {
		try {
			if (window.parent && window.parent !== window && window.parent.document.body.classList.contains('sbo-pad')) {
				return true;
			}
		} catch (e) { /* 親を見られなければ画面の様子で決める */ }
		var coarse = false;
		try { coarse = !!(window.matchMedia && window.matchMedia('(pointer: coarse)').matches); } catch (e2) { /* なし */ }
		return coarse || window.innerWidth <= 600;
	}
	function openNewTab() {
		var notes = [];
		/* 書きかけのスクリプトは、別タブには引き継がれない */
		var hasScript = [0, 1].some(function (i) { return S.side[i].kind === 'script' && $('script-' + i).value.trim() !== ''; });
		if (hasScript) {
			notes.push('書きかけのスクリプトは、別タブには引き継がれません（今の画面にだけ残ります）。');
		}
		var pad = isPadLike();
		if (pad) {
			notes.push('別タブで開くと、ゲームが切断されることがあります。');
		}
		if (notes.length && !window.confirm(notes.join('\n') + '\nこのまま別タブで開きますか？')) {
			return;
		}
		var w = null;
		try { w = window.open(location.pathname, '_blank'); } catch (e) { w = null; }
		if (!w) {
			setMsg('ng', '別タブを開けませんでした。ブラウザのポップアップのブロックを確かめてください。');
			return;
		}
		if (!pad) {
			closePage();		/* パソコンでは、別タブへ移ったのでポップアップは閉じる */
		}
	}

	/* ログインできていない時の案内（ドット絵工房と同じ。ゲームのポップアップの中ではリンクは出さない） */
	function loginGuideNode() {
		return bPopup ? null : h('div', { class: 'row' }, [h('a', { class: 'b main', href: '/', text: 'ゲームを開く' })]);
	}

	/* ====================================================================== */
	/* 試合を始める															 */
	/* ====================================================================== */
	function setMsg(kind, text, node) {
		var el = $('msg');
		el.textContent = '';
		if (!text && !node) {
			return;
		}
		var m = h('div', { class: 'msg ' + kind }, [text ? h('div', { text: text }) : null, node || null]);
		el.appendChild(m);
	}
	/* スクリプトの書き間違い：何行目・何文字目・理由・ヒント・その行の文（問題の文字に印） */
	function scriptErrorEl(d, text) {
		var kids = [];
		var where = d.line ? d.line + '行目' + (d.col ? ' ' + d.col + '文字目' : '') : 'スクリプト全体';
		kids.push(h('div', { class: 'where', text: (d.side === 'left' ? '左チーム：' : d.side === 'right' ? '右チーム：' : '') + where }));
		kids.push(h('div', { class: 'why', text: d.reason || '' }));
		if (d.hint) {
			kids.push(h('div', { class: 'tip', text: '直し方：' + d.hint }));
		}
		if (d.line && text != null) {
			var lines = String(text).split('\n');
			var line = (lines[d.line - 1] || '').replace(/\r$/, '');
			var chars = Array.from(line), col = d.col > 0 ? d.col - 1 : -1;
			var src = h('pre', { class: 'src' }, [h('span', { class: 'ln', text: String(d.line) })]);
			if (col >= 0 && col < chars.length) {
				src.appendChild(document.createTextNode(chars.slice(0, col).join('')));
				src.appendChild(h('mark', { text: chars[col] }));
				src.appendChild(document.createTextNode(chars.slice(col + 1).join('')));
			} else {
				src.appendChild(document.createTextNode(line));
			}
			kids.push(src);
		}
		return h('div', { class: 'scripterr', id: 'script-err', role: 'alert' }, kids);
	}
	function start() {
		if (S.busy) {
			return;
		}
		var l = sideRequest(0), r = sideRequest(1);
		if (l.error || r.error) {
			setMsg('ng', l.error || r.error);
			return;
		}
		var body = { left: l.req, right: r.req };
		var sv = $('seed').value.trim();
		if (sv !== '') {
			var n = Number(sv);
			if (!isFinite(n) || n < 0 || n > 4294967295 || Math.floor(n) !== n) {
				setMsg('ng', '乱数の種は 0〜4294967295 の整数で入れてください（空欄ならおまかせ）。');
				return;
			}
			body.seed = n;
		}
		S.busy = true;
		S.playing = false;
		S.rec = null;
		$('replay').classList.remove('on');			/* 前の試合の再生は片づける（エラーの時に古い試合が残って紛らわしくならないよう） */
		$('start').disabled = true;
		$('start').textContent = '試合を進めています…';
		setMsg('info', 'サーバーで試合を最後まで進めています。少し待ってください。');
		S.lastReq = { left: l.req, right: r.req };
		api('run', body).then(function (res) {
			S.busy = false;
			$('start').disabled = false;
			$('start').textContent = '試合を始める';
			var d = res.data;
			if (res.status === 200 && d.ok && Array.isArray(d.frames) && d.frames.length) {
				setMsg('', '');
				loadRecord(d);
				return;
			}
			if (res.status === 400 && (d.line || d.reason)) {
				var sideReq = S.lastReq[d.side === 'right' ? 'right' : 'left'];
				setMsg('ng', '試合を始められませんでした：' + (d.message || ''), scriptErrorEl(d, sideReq && sideReq.kind === 'script' ? sideReq.script : null));
				var a = $('script-err');
				if (a && a.scrollIntoView) {
					a.scrollIntoView({ block: 'nearest' });
				}
				return;
			}
			setMsg('ng', errText(res));
		});
	}

	/* ====================================================================== */
	/* 再生																	 */
	/* ====================================================================== */
	var cv = $('court'), cx = cv.getContext('2d');

	function loadRecord(rec) {
		S.rec = rec;
		S.t = 0;
		S.speed = 1;
		rec.frameMs = rec.frameMs || 250;
		$('replay').classList.add('on');
		$('name-0').textContent = rec.teams[0].name;
		$('name-1').textContent = rec.teams[1].name;
		$('seek').max = String(rec.frames.length - 1);
		buildLegend();
		buildEvents();
		buildActLog();
		buildStats();
		buildSpeeds();
		sizeCanvas();
		play(true);
		if ($('replay').scrollIntoView) {
			$('replay').scrollIntoView({ block: 'start' });
		}
	}
	function duration() {
		return S.rec ? (S.rec.frames.length - 1) * S.rec.frameMs : 0;
	}
	function buildLegend() {
		var el = $('legend');
		el.textContent = '';
		S.rec.teams.forEach(function (t, k) {
			var roles = t.roles.map(function (ro, i) { return String.fromCharCode(65 + i) + '=' + ro; }).join('・');
			el.appendChild(h('span', {}, [h('span', { class: 'dot', style: 'background:' + COLORS[k] }), t.name + '（' + t.label + '：' + roles + '）']));
		});
	}
	function buildSpeeds() {
		var el = $('speeds');
		el.textContent = '';
		SPEEDS.forEach(function (v) {
			el.appendChild(h('button', { type: 'button', class: 'b small' + (S.speed === v ? ' on' : ''), id: 'speed-' + v, text: v + 'x', 'aria-pressed': S.speed === v ? 'true' : 'false', onclick: function () { setSpeed(v); } }));
		});
	}
	function setSpeed(v) {
		S.speed = v;
		SPEEDS.forEach(function (k) {
			var b = $('speed-' + k);
			b.className = 'b small' + (k === v ? ' on' : '');
			b.setAttribute('aria-pressed', k === v ? 'true' : 'false');
		});
	}
	function play(bOn) {
		if (!S.rec) {
			return;
		}
		if (bOn && S.t >= duration()) {
			S.t = 0;
		}
		S.playing = !!bOn;
		if (bOn) {
			S.last = 0;
			window.requestAnimationFrame(tick);
		}
		refresh();
	}
	function tick(now) {
		if (!S.playing) {
			return;
		}
		if (S.last) {
			S.t += Math.min(200, now - S.last) * S.speed;
		}
		S.last = now;
		if (S.t >= duration()) {
			S.t = duration();
			S.playing = false;
		}
		refresh();
		if (S.playing) {
			window.requestAnimationFrame(tick);
		}
	}
	function seekTo(ms) {
		S.t = Math.max(0, Math.min(duration(), ms));
		S.last = 0;
		refresh();
	}

	/* ---- 見せる中身 ---- */
	function frameInfo() {
		var rec = S.rec, fm = rec.frameMs, n = rec.frames.length;
		var i = Math.min(n - 1, Math.floor(S.t / fm)), f = (S.t - i * fm) / fm;
		return { a: rec.frames[i], b: rec.frames[Math.min(n - 1, i + 1)], f: i >= n - 1 ? 0 : f, i: i };
	}
	function lerpPos(a, b, f, k) {
		var ax = a[k], ay = a[k + 1], bx = b[k], by = b[k + 1];
		if (Math.abs(bx - ax) + Math.abs(by - ay) > 2) {
			return { x: ax, y: ay };		/* ワープは飛ばす */
		}
		return { x: ax + (bx - ax) * f, y: ay + (by - ay) * f };
	}
	function refresh() {
		if (!S.rec) {
			return;
		}
		var fi = frameInfo(), a = fi.a;
		$('score-0').textContent = String(a[1]);
		$('score-1').textContent = String(a[2]);
		$('state').textContent = STATE_LABEL[a[0]] || ('状態' + a[0]);
		var rec = S.rec, ps = rec.result && rec.result.playStartMs;
		var tx = '経過 ' + mmss(S.t) + ' / ' + mmss(duration());
		if (ps != null && S.t >= ps) {
			tx += '（試合 ' + mmss(S.t - ps) + '）';
		}
		$('time').textContent = tx;
		$('seek').value = String(Math.floor(S.t / rec.frameMs));
		$('play').textContent = S.playing ? '一時停止' : (S.t >= duration() ? 'もう一度' : '再生');
		$('play').setAttribute('aria-pressed', S.playing ? 'true' : 'false');
		/* 出来事：今までの最後の出来事を見出しに、一覧は今の分に印 */
		var sys = S.sysEvents, cur = -1, k;
		for (k = 0; k < sys.length; k++) {
			if (sys[k].t <= S.t) {
				cur = k;
			}
		}
		$('banner').textContent = cur >= 0 ? sys[cur].text : '';
		var lis = $('events').children;
		for (k = 0; k < lis.length; k++) {
			lis[k].className = (lis[k].className.replace(/\bcur\b/g, '').trim() + (k === cur ? ' cur' : '')).trim();
		}
		syncActLog(cur);
		draw(fi);
	}

	function sizeCanvas() {
		var m = S.rec && S.rec.court.map;
		if (!m) {
			return;
		}
		var rows = m.rows.length, cols = m.rows[0].length;
		var w = cv.parentElement.clientWidth || 630, dpr = window.devicePixelRatio || 1;
		var cs = Math.max(6, Math.floor(w * dpr / cols));
		S.cs = cs;
		cv.width = cs * cols;
		cv.height = cs * rows;
		cv.style.width = (cs * cols / dpr) + 'px';
		cv.style.height = (cs * rows / dpr) + 'px';
		if (S.rec) {
			refresh();
		}
	}

	function draw(fi) {
		var rec = S.rec, c = rec.court, m = c.map, cs = S.cs, rows = m.rows.length, cols = m.rows[0].length;
		var x, y, k, a = fi.a, b = fi.b, f = fi.f;
		if (!cs) {
			return;
		}
		cx.clearRect(0, 0, cv.width, cv.height);
		/* 床・壁・ゴール */
		for (y = 0; y < rows; y++) {
			for (x = 0; x < cols; x++) {
				var ch = m.rows[y].charAt(x), gx = m.x0 + x, gy = m.y0 + y;
				var inCourt = gx >= c.x1 && gx <= c.x2 && gy >= c.y1 && gy <= c.y2;
				var px = x * cs, py = y * cs;
				if (ch === '#') {
					cx.fillStyle = '#2e2a33';
					cx.fillRect(px, py, cs, cs);
					cx.fillStyle = '#3d3844';
					cx.fillRect(px, py, cs, Math.max(1, cs * 0.12));
				} else if (ch === 'g') {
					cx.fillStyle = '#d8d8d8';
					cx.fillRect(px, py, cs, cs);
					cx.strokeStyle = '#8a8a8a';
					cx.lineWidth = 1;
					cx.beginPath();
					for (k = 1; k < 4; k++) {
						cx.moveTo(px + k * cs / 4, py);
						cx.lineTo(px + k * cs / 4, py + cs);
						cx.moveTo(px, py + k * cs / 4);
						cx.lineTo(px + cs, py + k * cs / 4);
					}
					cx.stroke();
				} else if (inCourt) {
					cx.fillStyle = (gx + gy) % 2 ? '#3f8f4a' : '#3b8646';
					cx.fillRect(px, py, cs, cs);
				} else {
					cx.fillStyle = (gx + gy) % 2 ? '#8b8068' : '#867b63';
					cx.fillRect(px, py, cs, cs);
				}
			}
		}
		/* コートの線（外枠・センターライン・センターマーク） */
		cx.strokeStyle = 'rgba(255,255,255,0.8)';
		cx.lineWidth = Math.max(1, cs * 0.06);
		cx.strokeRect((c.x1 - m.x0) * cs + 0.5, (c.y1 - m.y0) * cs + 0.5, (c.x2 - c.x1 + 1) * cs - 1, (c.y2 - c.y1 + 1) * cs - 1);
		var midX = ((c.x1 + c.x2) / 2 - m.x0 + 0.5) * cs;
		cx.beginPath();
		cx.moveTo(midX, (c.y1 - m.y0) * cs);
		cx.lineTo(midX, (c.y2 - m.y0 + 1) * cs);
		cx.stroke();
		/* 得点板（ゴールの外の壁ぎわ。左の板が左チーム、右の板が右チーム） */
		c.boards.forEach(function (bd, i) {
			var px = (bd.x - m.x0) * cs, py = (bd.y - m.y0) * cs;
			cx.fillStyle = '#111';
			cx.fillRect(px, py, cs, cs);
			cx.strokeStyle = COLORS[i];
			cx.lineWidth = Math.max(1, cs * 0.08);
			cx.strokeRect(px + 1, py + 1, cs - 2, cs - 2);
			cx.fillStyle = COLORS[i];
			cx.font = 'bold ' + Math.round(cs * 0.75) + 'px sans-serif';
			cx.textAlign = 'center';
			cx.textBaseline = 'middle';
			cx.fillText(String(a[3 + i]), px + cs / 2, py + cs / 2 + 1);
		});
		/* ボール */
		var ball = lerpPos(a, b, f, 5);
		var bxp = (ball.x - m.x0 + 0.5) * cs, byp = (ball.y - m.y0 + 0.5) * cs;
		cx.beginPath();
		cx.fillStyle = '#fff';
		cx.strokeStyle = '#222';
		cx.lineWidth = Math.max(1, cs * 0.07);
		cx.arc(bxp, byp, cs * 0.26, 0, Math.PI * 2);
		cx.fill();
		cx.stroke();
		/* 選手（下の人を手前に） */
		var order = [];
		for (k = 0; k < 6; k++) {
			var p = lerpPos(a, b, f, 7 + k * 3);
			order.push({ k: k, x: p.x, y: p.y, dir: a[9 + k * 3] });
		}
		order.sort(function (u, v) { return u.y - v.y; });
		var fontPx = Math.max(10 * (window.devicePixelRatio || 1), Math.round(cs * 0.42));
		order.forEach(function (o) {
			var team = o.k < 3 ? 0 : 1, idx = o.k % 3;
			var pxc = (o.x - m.x0 + 0.5) * cs, pyc = (o.y - m.y0 + 0.5) * cs, r = cs * 0.38;
			cx.beginPath();
			cx.fillStyle = COLORS[team];
			cx.strokeStyle = '#fff';
			cx.lineWidth = Math.max(1, cs * 0.07);
			cx.arc(pxc, pyc, r, 0, Math.PI * 2);
			cx.fill();
			cx.stroke();
			/* 向き（0=上 1=下 2=左 3=右）の印 */
			var dx = o.dir === 2 ? -1 : o.dir === 3 ? 1 : 0, dy = o.dir === 0 ? -1 : o.dir === 1 ? 1 : 0;
			cx.beginPath();
			cx.fillStyle = '#fff';
			cx.arc(pxc + dx * r * 0.62, pyc + dy * r * 0.62, Math.max(1.5, r * 0.22), 0, Math.PI * 2);
			cx.fill();
			/* 名前（A・B・C は役割の順） */
			cx.font = 'bold ' + fontPx + 'px sans-serif';
			cx.textAlign = 'center';
			cx.textBaseline = 'middle';
			cx.fillStyle = '#fff';
			cx.fillText(String.fromCharCode(65 + idx), pxc, pyc + 1);
			var nm = rec.players[o.k];
			cx.font = Math.round(fontPx * 0.8) + 'px sans-serif';
			cx.lineWidth = 3;
			cx.strokeStyle = 'rgba(0,0,0,0.75)';
			cx.strokeText(nm, pxc, pyc + r + fontPx * 0.7);
			cx.fillStyle = '#fff';
			cx.fillText(nm, pxc, pyc + r + fontPx * 0.7);
			o.px = pxc;
			o.py = pyc;
		});
		/* 吹き出し（発言・笛・「...」・歓声。直近の分だけ） */
		var shown = {};
		for (k = S.allEvents.length - 1; k >= 0; k--) {
			var ev = S.allEvents[k];
			if (ev.t > S.t || S.t - ev.t > BUBBLE_MS) {
				continue;
			}
			if (ev.team < 0 || ev.idx < 0) {
				continue;
			}
			var pk = ev.team * 3 + ev.idx;
			if (shown[pk]) {
				continue;
			}
			var mark = ev.kind === 'speech' || ev.kind === 'emote' ? ev.text : BUBBLE_MARK[ev.kind];
			if (!mark) {
				continue;
			}
			shown[pk] = 1;
			order.forEach(function (o) {
				if (o.k === pk) {
					bubble(o.px, o.py - cs * 0.5, mark, fontPx);
				}
			});
		}
	}
	function bubble(x, y, text, fontPx) {
		var t = Array.from(text).slice(0, 12).join('');
		cx.font = Math.round(fontPx * 0.85) + 'px sans-serif';
		var w = cx.measureText(t).width + 10, hh = fontPx + 4;
		var bx = Math.max(2, Math.min(cv.width - w - 2, x - w / 2)), by = Math.max(2, y - hh - 4);
		cx.fillStyle = 'rgba(255,255,255,0.95)';
		cx.strokeStyle = '#222';
		cx.lineWidth = 1;
		cx.beginPath();
		cx.rect(bx, by, w, hh);
		cx.fill();
		cx.stroke();
		cx.beginPath();
		cx.moveTo(x - 3, by + hh);
		cx.lineTo(x + 3, by + hh);
		cx.lineTo(x, by + hh + 5);
		cx.closePath();
		cx.fill();
		cx.fillStyle = '#111';
		cx.textAlign = 'center';
		cx.textBaseline = 'middle';
		cx.fillText(t, bx + w / 2, by + hh / 2 + 1);
	}

	/* ---- 出来事の一覧 ---- */
	function buildEvents() {
		var ul = $('events');
		ul.textContent = '';
		S.allEvents = (S.rec.events || []).map(function (e) { return { t: e.t, kind: e.kind, team: e.team, idx: e.idx, text: e.text || '' }; });
		S.sysEvents = S.allEvents.filter(function (e) { return SYSTEM_KINDS[e.kind]; });
		if (!S.sysEvents.length) {
			ul.appendChild(h('li', { class: 'empty', text: '出来事はありません' }));
			return;
		}
		S.sysEvents.forEach(function (e) {
			ul.appendChild(h('li', { class: 'ev-' + e.kind, onclick: function () { play(false); seekTo(e.t); } }, [
				h('span', { class: 'at', text: mmss(e.t) }), h('span', { class: 'tx', text: e.text })
			]));
		});
	}

	/* ---- 行動ログ（誰が・いつ・何をしたか） ---- */
	function playerName(t, i) {
		var ps = S.rec.players || [];
		return ps[t * 3 + i] || (S.rec.teams[t].name + String.fromCharCode(65 + i));
	}
	function roleOf(t, i) {
		var r = S.rec.teams[t].roles || [];
		return r.length ? r[Math.min(i, r.length - 1)] : '';
	}
	/* frames から、移動・キック・パスを作る（プレイ中の記録だけ）。frame: [state, s0, s1, b0, b1, ballX, ballY, (x, y, dir) × 6] */
	function deriveFromFrames() {
		var rec = S.rec, fm = rec.frameMs, fr = rec.frames, out = [], n = fr.length, i, p, k;
		var seg = [null, null, null, null, null, null];		/* 選手ごとの、いま歩いている区間 {t, x0, y0, x1, y1} */
		var lastKick = null;									/* 直前にボールを押した {t, team, idx} */
		function flush(q, upto) {
			var g = seg[q];
			seg[q] = null;
			if (g && (g.x0 !== g.x1 || g.y0 !== g.y1) && out.length < LOG_DERIVE_MAX) {
				var tm = Math.floor(q / 3), ix = q % 3;
				out.push({ t: g.t, kind: 'move', team: tm, idx: ix, text: playerName(tm, ix) + ' が (' + g.x0 + ',' + g.y0 + ') から (' + g.x1 + ',' + g.y1 + ') へ歩いた' });
			}
		}
		for (i = 0; i + 1 < n; i++) {
			var a = fr[i], b = fr[i + 1];
			if (a[0] !== 3 || b[0] !== 3) {
				for (p = 0; p < 6; p++) {
					flush(p);
				}
				lastKick = null;
				continue;
			}
			/* 移動 */
			for (p = 0; p < 6; p++) {
				k = 7 + p * 3;
				var dd = Math.abs(b[k] - a[k]) + Math.abs(b[k + 1] - a[k + 1]);
				if (dd > 0 && dd <= 2) {
					if (!seg[p]) {
						seg[p] = { t: i * fm, x0: a[k], y0: a[k + 1], x1: b[k], y1: b[k + 1] };
					}
					seg[p].x1 = b[k];
					seg[p].y1 = b[k + 1];
				} else {
					flush(p);
				}
			}
			/* ボールが動いた = 誰かが押した（ワープは数えない） */
			var bd = Math.abs(b[5] - a[5]) + Math.abs(b[6] - a[6]);
			if (bd > 0 && bd <= 3 && out.length < LOG_DERIVE_MAX) {
				var who = -1, best = 9;
				for (p = 0; p < 6; p++) {
					k = 7 + p * 3;
					var d0 = Math.abs(a[k] - a[5]) + Math.abs(a[k + 1] - a[6]);
					var face = a[k] + DIR_DX[a[k + 2]] === a[5] && a[k + 1] + DIR_DY[a[k + 2]] === a[6];
					var sc = d0 === 1 ? (face ? 0 : 2) : (b[k] === a[5] && b[k + 1] === a[6] ? 1 : 9);		/* 手前で向き合っていた＞押したあと前へ進んだ＞隣にいた */
					if (sc < best) {
						best = sc;
						who = p;
					}
				}
				var t0 = i * fm + Math.floor(fm / 2);
				var pos = '(' + a[5] + ',' + a[6] + ') → (' + b[5] + ',' + b[6] + ')';
				if (who < 0 || best > 2) {
					out.push({ t: t0, kind: 'kick', team: -1, idx: -1, text: 'ボールが動いた ' + pos });
					lastKick = null;
				} else {
					var tm2 = Math.floor(who / 3), ix2 = who % 3;
					if (lastKick && lastKick.team === tm2 && lastKick.idx !== ix2 && t0 - lastKick.t <= 3000) {
						out.push({ t: t0, kind: 'pass', team: tm2, idx: ix2, text: playerName(tm2, lastKick.idx) + ' から ' + playerName(tm2, ix2) + ' へパス ' + pos });
					} else {
						out.push({ t: t0, kind: 'kick', team: tm2, idx: ix2, text: playerName(tm2, ix2) + ' がボールを押した ' + pos });
					}
					lastKick = { t: t0, team: tm2, idx: ix2 };
				}
			}
		}
		for (p = 0; p < 6; p++) {
			flush(p);
		}
		return out;
	}
	/* 記録の events（サーバーの記録）を行動ログの行にする */
	function eventsToLog() {
		var rec = S.rec, out = [];
		(rec.events || []).forEach(function (e) {
			var who = (e.team >= 0 && e.idx >= 0) ? playerName(e.team, e.idx) : (e.team >= 0 ? rec.teams[e.team].name : '');
			var tx;
			if (e.kind === 'act') {
				tx = who + '（' + roleOf(e.team, e.idx) + '）の行動：' + (ACT_LABEL[e.text] || e.text);
			} else if (e.kind === 'rule') {
				tx = rec.teams[e.team] ? rec.teams[e.team].name + ' の作戦：ルール「' + (e.text || '（名前なし）') + '」を採用' : 'ルール「' + e.text + '」';
			} else if (LOG_EMOTE[e.kind]) {
				tx = (who || '') + (who ? ' が' : '') + LOG_EMOTE[e.kind] + (e.text ? '（' + e.text + '）' : '');
			} else if (e.kind === 'speech') {
				tx = who + '「' + (e.text || '') + '」';
			} else {
				tx = e.text || e.kind;
			}
			out.push({ t: e.t, kind: e.kind, team: e.team, idx: e.idx, text: tx });
		});
		return out;
	}
	function logPass(e) {
		var who = $('log-who').value;
		if (who !== 'all' && e.team !== -1 && String(e.team) !== who) {
			return false;
		}
		if (who !== 'all' && e.team === -1 && e.kind !== 'goal' && e.kind !== 'msg' && e.kind !== 'finish' && e.kind !== 'kick') {
			return false;
		}
		var cat = LOG_CAT[e.kind] || 'game';
		return $('log-c-' + cat).checked;
	}
	function logRow(e, k) {
		var cls = 'k-' + e.kind + (e.team === 0 ? ' t0' : (e.team === 1 ? ' t1' : ''));
		return h('li', { class: cls, 'data-k': String(k), onclick: function () { play(false); seekTo(e.t); } }, [
			h('span', { class: 'at', text: mmss(e.t) }), h('span', { class: 'tx', text: e.text })
		]);
	}
	function buildActLog() {
		var all = eventsToLog().concat(deriveFromFrames());
		all.forEach(function (e, k) { e.o = k; });
		all.sort(function (p, q) { return p.t - q.t || p.o - q.o; });
		S.logAll = all;
		S.logHasAct = (S.rec.events || []).some(function (e) { return e.kind === 'act' || e.kind === 'rule'; });
		$('log-who').options[1].textContent = S.rec.teams[0].name;
		$('log-who').options[2].textContent = S.rec.teams[1].name;
		$('actlog-note').textContent = '再生した所までが流れます。行を押すとその時刻へ飛びます。移動・キック・パスは位置の記録（250ms ごと）から割り出しているので、細かいずれがあります。' +
			(S.logHasAct ? '' : '（この記録には作戦の判断（ルール・行動）は入っていません。）');
		rebuildLog();
	}
	/* 絞り込みが変わった・シークで戻った時は、置き直す */
	function rebuildLog() {
		if (!S.rec) {
			return;
		}
		S.logList = S.logAll.filter(logPass);
		S.logShown = 0;
		S.logTop = 0;
		$('actlog').textContent = '';
		syncActLog();
	}
	function syncActLog() {
		if (!S.rec || !S.logList) {
			return;
		}
		var ul = $('actlog'), list = S.logList, lo = 0, hi = list.length, k;
		while (lo < hi) {			/* t が今以下の行の数（二分探索） */
			var mid = (lo + hi) >> 1;
			if (list[mid].t <= S.t) {
				lo = mid + 1;
			} else {
				hi = mid;
			}
		}
		var n = lo;
		if (n < S.logShown || n - S.logShown > LOG_DOM_MAX) {
			ul.textContent = '';			/* 戻った・大きく飛んだ：今の位置の直前から置き直す */
			S.logTop = Math.max(0, n - LOG_DOM_MAX);
			S.logShown = S.logTop;
		}
		var changed = false;
		for (k = S.logShown; k < n; k++) {
			ul.appendChild(logRow(list[k], k));
			changed = true;
		}
		S.logShown = n;
		while (ul.children.length > LOG_DOM_MAX) {
			ul.removeChild(ul.firstChild);
			S.logTop++;
			changed = true;
		}
		if (!n && !ul.querySelector('.empty')) {
			ul.appendChild(h('li', { class: 'empty', text: '再生すると、ここに「誰が・いつ・何をしたか」が流れます' }));
		} else if (n) {
			var em = ul.querySelector('.empty');
			if (em) {
				ul.removeChild(em);
			}
		}
		if (changed) {
			var last = ul.querySelector('.last');
			if (last) {
				last.classList.remove('last');
			}
			if (ul.lastElementChild && n) {
				ul.lastElementChild.classList.add('last');
			}
			if ($('log-auto').checked) {
				ul.scrollTop = ul.scrollHeight;
			}
		}
	}

	/* ---- 試合のあとの数字 ---- */
	function sum(a) {
		return a.reduce(function (p, q) { return p + q; }, 0);
	}
	function buildStats() {
		var rec = S.rec, st = rec.stats || {}, rs = rec.result || {}, el = $('stats');
		el.textContent = '';
		var poss = st.possessionMs || [0, 0], possAll = poss[0] + poss[1];
		var steps = st.steps || [[], []];
		function row(label, v0, v1, cls) {
			return h('tr', { class: cls || '' }, [h('td', { text: label }), h('td', { text: String(v0) }), h('td', { text: String(v1) })]);
		}
		var rows = [];
		var sc = rs.score || [0, 0];
		rows.push(row('得点', sc[0], sc[1]));
		rows.push(row('移動距離（歩数の合計）', sum(steps[0]), sum(steps[1])));
		for (var i = 0; i < 3; i++) {
			var r0 = (rec.teams[0].roles[i] || ''), r1 = (rec.teams[1].roles[i] || '');
			rows.push(row(String.fromCharCode(65 + i) + '：' + r0 + ' / ' + r1, steps[0][i] == null ? '-' : steps[0][i], steps[1][i] == null ? '-' : steps[1][i], 'sub'));
		}
		rows.push(row('ボールを持っていた時間', (poss[0] / 1000).toFixed(1) + '秒（' + (possAll ? Math.round(poss[0] * 100 / possAll) : 0) + '%）', (poss[1] / 1000).toFixed(1) + '秒（' + (possAll ? Math.round(poss[1] * 100 / possAll) : 0) + '%）'));
		rows.push(row('ボールを押した回数', (st.push || [0, 0])[0], (st.push || [0, 0])[1]));
		var table = h('table', { class: 'stats', id: 'stats-table' }, [
			h('thead', {}, [h('tr', {}, [h('th', { text: '' }), h('th', { class: 't0', text: rec.teams[0].name }), h('th', { class: 't1', text: rec.teams[1].name })])]),
			h('tbody', {}, rows)
		]);
		el.appendChild(table);
		var dur = rs.durationMs != null ? mmss(rs.durationMs) : '';
		var notes = [
			'試合時間 ' + dur + '。膠着 ' + (st.stalemate || 0) + ' 回（両チーム共通）・仕切り直し ' + (st.restarts || 0) + ' 回・ボールが動いた回数 ' + (st.ballMoves || 0) + ' 回。',
			'ゴールのあとのボールの戻し方：選手が押した ' + ((st.ballReturn || [])[0] || 0) + ' 回・時間切れでワープ ' + ((st.ballReturn || [])[1] || 0) + ' 回・サーバーが 1 マス転がした ' + ((st.ballReturn || [])[2] || 0) + ' 回。'
		];
		if (rs.capped) {
			notes.push('試合時間が長いので、' + rs.limitSec + ' 秒（サーバーの上限 simMaxSec）で打ち切りました。');
		}
		if (rs.truncated) {
			notes.push('記録が長すぎたため、途中までです。');
		}
		if (rs.forced) {
			notes.push('試合は途中で強制終了しました。');
		}
		notes.forEach(function (t) { el.appendChild(h('p', { class: 'note', text: t })); });
		/* 行動の使用回数 */
		var acts = st.acts || [];
		if (acts.length) {
			el.appendChild(h('h3', { text: '行動の使用回数（判断のたびに数えた回数）' }));
			var ar = acts.map(function (a) { return row(ACT_LABEL[a.act] || a.act, a.counts[0], a.counts[1]); });
			el.appendChild(h('table', { class: 'stats', id: 'acts-table' }, [
				h('thead', {}, [h('tr', {}, [h('th', { text: '' }), h('th', { class: 't0', text: rec.teams[0].name }), h('th', { class: 't1', text: rec.teams[1].name })])]),
				h('tbody', {}, ar)
			]));
		}
	}

	/* ====================================================================== */
	/* 起動																	 */
	/* ====================================================================== */
	if (bPopup) {
		document.body.classList.add('popup');
	}
	var sheetUrl = 'soccer-sheet.html' + (bPopup ? '?popup=1' : '');
	if (bFromEdit) {
		sheetUrl += (bPopup ? '&' : '?') + 'resume=1';		/* 編集の途中から来た時は、編集の続きへ戻る */
		$('back').textContent = '編集にもどる';
	}
	$('back').setAttribute('href', sheetUrl);
	$('close').addEventListener('click', closePage);
	$('newtab').addEventListener('click', openNewTab);
	document.addEventListener('keydown', function (ev) {
		if (ev.key === 'Escape') {
			closePage();
		}
	});
	$('start').addEventListener('click', start);
	$('copy-left').addEventListener('click', function () {
		setSide(1, getSide(0));
	});
	$('swap').addEventListener('click', function () {
		var l = getSide(0), r = getSide(1);
		setSide(0, r);
		setSide(1, l);
	});
	$('play').addEventListener('click', function () {
		play(!S.playing);
	});
	$('seek').addEventListener('input', function () {
		if (!S.rec) {
			return;
		}
		seekTo(Number($('seek').value) * S.rec.frameMs);
	});
	window.addEventListener('resize', function () {
		if (S.rec) {
			sizeCanvas();
		}
	});
	['log-who', 'log-c-move', 'log-c-ball', 'log-c-game', 'log-c-tactic', 'log-c-talk'].forEach(function (id) {
		$(id).addEventListener('change', rebuildLog);
	});
	wireSide(0);
	wireSide(1);
	S.sysEvents = [];
	S.allEvents = [];

	/* 指示書の画面から渡された作戦（sessionStorage）を、左（または指定の側）に入れる */
	function applyPrefill() {
		var raw = ssGet('sbo_soccer_sim_prefill');
		if (!raw) {
			return;
		}
		ssDel('sbo_soccer_sim_prefill');
		var p;
		try { p = JSON.parse(raw); } catch (e) { return; }
		if (!p || typeof p !== 'object') {
			return;
		}
		var i = p.side === 'right' ? 1 : 0;
		if (p.kind === 'script' && typeof p.script === 'string') {
			setSide(i, { kind: 'script', script: p.script, name: typeof p.name === 'string' ? p.name : '' });
		} else if (p.kind === 'mine' && p.id != null) {
			setSide(i, { kind: 'mine', item: p.id });
		}
	}

	function loadOptions() {
		if (!token()) {
			setMsg('ng', 'この端末にログインの記憶がありません。\nゲームに ID・パスワードでログインしてから、もう一度開いてください。', loginGuideNode());
			$('start').disabled = true;
			return Promise.resolve();
		}
		return api('options').then(function (r) {
			if (r.status === 200 && Array.isArray(r.data.bases)) {
				S.opts = r.data;
				/* 右の初期値は基本の作戦の 2 つ目（あれば）。左は 1 つ目 */
				fillItems(0);
				fillItems(1);
				if (itemsOf('base').length > 1 && S.side[1].kind === 'base') {
					S.side[1].item = String(itemsOf('base')[1].id);
					$('item-1').value = S.side[1].item;
					showDesc(1);
				}
				applyPrefill();
				return;
			}
			setMsg('ng', errText(r), r.status === 401 ? loginGuideNode() : null);
			$('start').disabled = true;
		});
	}
	/* テスト・確認用の入口 */
	window.sboSoccerSimUi = { state: S, seekTo: seekTo, play: play, loadRecord: loadRecord };

	loadOptions();
})();
