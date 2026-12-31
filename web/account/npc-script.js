/* ========================================================================= */
/* npc-script.js															 */
/* 管理者の NPC（村人）の動きの Lua エディタ（/npc-script。npc-script.html）の画面の動き	 */
/* ========================================================================= */
/*
 * ランダム移動の村人の動きのスクリプト（npcScript。docs/npc-brain.md）を、管理者が一覧・編集・保存し、村人に割り当てる・解除する。
 * サーバーは server/node/sbosvr_data.js の /api/admin/npcscript/*（管理ページのログイン＝Cookie が要る）。
 * 保存・割り当ては履歴 1 件で、/admin の「AI連携」の履歴から元に戻せる（データ API と同じ記録）。
 * 画面の作りは頭脳エディタ（soccer-brain.js）と同じ。
 */
(function () {
	'use strict';

	var SAMPLE_FILES = {
		'random-walk': 'npc-brain-random-walk.lua',
		'look-around': 'npc-brain-look-around.lua',
		'patrol': 'npc-brain-patrol.lua',
		'plaza': 'npc-brain-plaza.lua',
		'pick-default': 'npc-brain-pick-target-default.lua',
		'pick-lowest-hp': 'npc-brain-pick-target-lowest-hp.lua'
	};
	var STARTER = '-- 新しいスクリプト（1 秒休むだけ）\nfunction decide(obs)\n  return wait(1000)\nend\n';
	var PAGE = 100;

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

	var S = {
		list: null,			/* list の結果 */
		cur: undefined,		/* 編集中のスクリプト番号（null＝新しく足す途中・undefined＝まだ選んでいない） */
		loaded: '',			/* 読み込んだ時のスクリプト（保存の expect。「保存済みの版」） */
		loadedName: '',
		loadedState: 1,
		errLine: 0,
		busy: false,
		scriptMax: 16384,
		vil: [],			/* 村人の一覧（今の絞り込みで読んだ分） */
		vilTotal: 0,
		picked: {}			/* 選んだ村人 id → {id, npcId} */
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
		if (r.status === 503) { return 'サーバーの準備中か、混み合っています。少し待ってからやり直してください。'; }
		return d.message || ('失敗しました（' + (d.error || r.status) + '）');
	}
	function setMsg(kind, text, node) {
		var el = $('msg');
		el.textContent = '';
		if (!text && !node) { return; }
		el.appendChild(h('div', { class: 'msg ' + kind }, [text ? h('div', { text: text }) : null, node || null]));
		el.scrollIntoView({ block: 'nearest' });
	}
	function setBusy(b) {
		S.busy = b;
		['check', 'save', 'reload', 'assign', 'unassign', 'new-open', 'sample-insert', 'f-go', 'to-lab'].forEach(function (id) { $(id).disabled = b; });
	}

	/* ---- 編集欄（行番号・エラー行。タブは空白 2 つ） ---- */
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
		$('bytes').textContent = b + ' / ' + S.scriptMax + ' バイト' + (b > S.scriptMax ? '（長すぎます）' : '');
		$('bytes').style.color = b > S.scriptMax ? 'var(--ng)' : '';
	}
	function setScript(text) {
		$('script').value = text;
		S.errLine = 0;
		$('check-out').textContent = '';
		renderGutter();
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
	function showCheckError(d, text) {
		S.errLine = d.line | 0;
		var out = $('check-out');
		out.textContent = '';
		out.appendChild(errBox(d, text));
		renderGutter();
	}
	/* 保存できない文字（タブ）を空白 2 つにする。入力・貼り付け・見本の読み込みのたびに通す */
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
			S.errLine = 0;
			renderGutter();
		}
	}

	/* ---- 一覧 ---- */
	function fillScriptSelects() {
		var scripts = S.list.scripts;
		var fs = $('f-script'), fv = fs.value;
		fs.textContent = '';
		[['', 'すべて'], ['0', 'スクリプトなし'], ['-1', 'スクリプトあり（どれでも）']].forEach(function (o) { fs.appendChild(h('option', { value: o[0], text: o[1] })); });
		scripts.forEach(function (s) { fs.appendChild(h('option', { value: String(s.id), text: s.id + '：' + s.name })); });
		if (fv) { fs.value = fv; }
		var at = $('assign-to'), av = at.value;
		at.textContent = '';
		scripts.filter(function (s) { return s.byState === 1; }).forEach(function (s) { at.appendChild(h('option', { value: String(s.id), text: s.id + '：' + s.name })); });
		if (av) { at.value = av; }
		$('assign').disabled = !at.options.length || S.busy;
	}
	function renderList() {
		var d = S.list, out = $('list-out');
		out.textContent = '';
		if (!d.scripts.length) {
			out.appendChild(h('div', { class: 'sub', text: 'まだスクリプトがありません。「新しいスクリプトを足す」から作れます。' }));
		} else {
			var tb = h('tbody');
			d.scripts.forEach(function (s) {
				var on = s.byState === 1;
				tb.appendChild(h('tr', { class: s.id === S.cur ? 'cur' : '' }, [
					h('td', { class: 'num', text: String(s.id) }),
					h('td', { text: s.name }),
					h('td', {}, [h('span', { class: 'chip ' + (on ? 'ok' : 'off'), text: on ? '使う' : '使わない' })]),
					h('td', { class: 'num', text: s.users + ' 体' }),
					h('td', { class: 'num', text: s.bytes + ' バイト' }),
					h('td', {}, [
						h('button', { type: 'button', class: 'b small', text: '編集', onclick: function () { openScript(s.id); } }), ' ',
						h('button', { type: 'button', class: 'b small', text: on ? '使わない' : '使う', onclick: function () { toggleState(s); } })
					])
				]));
			});
			out.appendChild(h('div', { class: 'tablewrap' }, [h('table', { class: 't', id: 'list-table' }, [
				h('thead', {}, [h('tr', {}, [h('th', { class: 'num', text: '番号' }), h('th', { text: '名前' }), h('th', { text: '状態' }), h('th', { class: 'num', text: '使っている NPC' }), h('th', { class: 'num', text: '大きさ' }), h('th', { text: '' })])]),
				tb
			])]));
		}
		$('list-info').textContent = d.scripts.length + ' / ' + d.maxCount + ' 本・ランダム移動の村人は ' + d.villagers + ' 体・動かない NPC は ' + (d.still || 0) + ' 体・止まるかランダムは ' + (d.stoprand || 0) + ' 体・戦闘1の敵は ' + (d.battle1 || 0) + ' 体・追尾の敵は ' + (d.search || 0) + ' 体・検索してついていく2の敵は ' + (d.search2 || 0) + ' 体・戦闘2の敵は ' + (d.enemies || 0) + ' 体';
		fillScriptSelects();
	}
	function loadList() {
		return api('/api/admin/npcscript/list').then(function (r) {
			if (r.status !== 200) {
				$('list-out').textContent = '';
				setMsg('ng', errText(r));
				return false;
			}
			S.list = r.data;
			S.scriptMax = r.data.scriptMax || S.scriptMax;
			renderList();
			return true;
		});
	}
	function toggleState(s) {
		var on = s.byState === 1, word = on ? '使わない' : '使う';
		if (on && s.users && !window.confirm('「' + s.name + '」を使っている ' + s.users + ' 体の NPC は、今までの動きに戻ります。使わなくしますか？')) { return; }
		setBusy(true);
		api('/api/admin/npcscript/save', { id: s.id, byState: on ? 0 : 1, note: word + 'にした' }).then(function (r) {
			setBusy(false);
			if (r.status !== 200) {
				setMsg('ng', null, errBox({ line: r.data.line, reason: r.data.reason || errText(r) }, ''));
				return;
			}
			setMsg('ok', '「' + s.name + '」を' + word + '状態にしました（履歴 ' + r.data.historyId + '）。');
			loadList().then(function () { if (S.cur === s.id) { openScript(s.id, true); } });
		});
	}

	/* ---- 編集 ---- */
	function dirty() {
		if (S.cur === undefined) { return false; }
		return $('script').value !== S.loaded || $('name').value !== S.loadedName || Number($('state').value) !== S.loadedState;
	}
	function showEditor(title) {
		$('edit-card').hidden = false;
		$('edit-title').textContent = title;
		$('check-out').textContent = '';
		$('status-box').textContent = '';
		if (S.list) { renderList(); }
	}
	function openScript(id, force) {
		if (!force && dirty() && !window.confirm('保存していない書き換えがあります。捨てて開きますか？')) { return; }
		setBusy(true);
		api('/api/admin/npcscript/get', { id: id }).then(function (r) {
			setBusy(false);
			if (r.status !== 200) { setMsg('ng', errText(r)); return; }
			var d = r.data;
			S.cur = d.id;
			S.loaded = d.script;
			S.loadedName = d.name;
			S.loadedState = d.byState;
			$('name').value = d.name;
			$('state').value = String(d.byState);
			$('note').value = '';
			setScript(d.script);
			showEditor('② 編集：' + d.id + '番「' + d.name + '」');
			loadStatus();
			$('edit-card').scrollIntoView({ block: 'start' });
		});
	}
	function openNew() {
		if (dirty() && !window.confirm('保存していない書き換えがあります。捨てて新しく足しますか？')) { return; }
		S.cur = null;
		S.loaded = '';
		S.loadedName = '';
		S.loadedState = 1;
		$('name').value = '';
		$('state').value = '1';
		$('note').value = '';
		setScript(STARTER);
		showEditor('② 新しいスクリプトを書く（まだ保存していません）');
		$('name').focus();
	}
	function check() {
		noTabs();
		var text = $('script').value;
		setBusy(true);
		return api('/api/admin/npcscript/check', { script: text }).then(function (r) {
			setBusy(false);
			if (r.status !== 200) { setMsg('ng', errText(r)); return null; }
			var d = r.data;
			if (d.ok) {
				S.errLine = 0;
				$('check-out').textContent = '';
				$('check-out').appendChild(h('div', { class: 'msg ok', text: '構文は大丈夫です（decide 関数があります。' + d.bytes + ' バイト）。' }));
				renderGutter();
			} else {
				showCheckError(d, text);
			}
			return d;
		});
	}
	function save() {
		noTabs();
		var text = $('script').value, name = $('name').value.trim();
		if (!name) { setMsg('ng', '名前を入れてください。'); $('name').focus(); return; }
		var body = { name: name, script: text, byState: Number($('state').value), note: $('note').value };
		if (S.cur != null) { body.id = S.cur; body.expect = S.loaded; }
		setMsg('', '');
		setBusy(true);
		api('/api/admin/npcscript/save', body).then(function (r) {
			setBusy(false);
			if (r.status !== 200) {
				var d = r.data || {};
				if (d.error === 'invalid' && (d.line || d.reason)) {
					showCheckError({ line: d.line, reason: d.reason, error: d.message }, text);
					setMsg('ng', '保存できませんでした（スクリプトの書き間違い）。');
				} else {
					setMsg('ng', errText(r));
				}
				return;
			}
			var id = r.data.id;
			setMsg('ok', (r.data.added ? '新しいスクリプトを足しました' : '保存しました') + '（' + id + '番・履歴 ' + r.data.historyId + '）。次の判断から効きます。');
			$('check-out').textContent = '';
			S.errLine = 0;
			loadList().then(function () { openScript(id, true); });
		});
	}
	function insertSample() {
		var key = $('sample').value;
		if (!key) { setMsg('warn', '見本を選んでください。'); return; }
		if ($('script').value !== STARTER && $('script').value.trim() && !window.confirm('今の内容を見本で置き換えます。よいですか？')) { return; }
		setBusy(true);
		fetch(SAMPLE_FILES[key]).then(function (res) { return res.ok ? res.text() : Promise.reject(new Error(String(res.status))); }).then(function (t) {
			setBusy(false);
			setScript(t.replace(/\t/g, '  '));
			setMsg('ok', '見本を入れました。保存するまでサーバーには反映されません。');
		}, function () {
			setBusy(false);
			setMsg('ng', '見本を読み込めませんでした。');
		});
	}

	/* ---- 動きの記録（[npc-brain] の失敗と log() の控え） ---- */
	function loadStatus() {
		var box = $('status-box');
		box.textContent = '';
		if (S.cur == null) { return; }
		api('/api/admin/npcscript/status').then(function (r) {
			if (r.status !== 200) { return; }
			var st = (r.data.scripts || []).filter(function (x) { return x.id === S.cur; })[0];
			box.textContent = '';
			if (!st) {
				box.appendChild(h('div', { class: 'sub', text: '動きの記録：まだ使われていません（NPC に割り当てると記録が出ます）。' }));
				return;
			}
			var kids = [
				h('div', { class: 'chips' }, [
					h('span', { class: 'chip', text: '判断 ' + st.calls + ' 回' }),
					h('span', { class: 'chip ' + (st.errors ? 'ng' : 'ok'), text: '失敗 ' + st.errors + ' 回' }),
					h('span', { class: 'chip ' + (st.disabled ? 'ng' : 'ok'), text: st.disabled ? '止まっています' : '動いています' })
				])
			];
			if (st.lastError) { kids.push(h('div', { class: 'msg ng', text: '最後のエラー：' + st.lastError })); }
			if (st.log && st.log.length) { kids.push(h('pre', { class: 'log', text: st.log.join('\n') })); }
			box.appendChild(h('div', {}, [h('h3', { text: '動きの記録（サーバーのログの [npc-brain] と log() の出力）', style: 'font-size:13px;margin:10px 0 2px' })].concat(kids)));
		});
	}

	/* ---- 村人の割り当て ---- */
	function filterBody(offset) {
		var b = { offset: offset, limit: PAGE };
		b.npcType = Number($('f-type').value);
		if ($('f-map').value !== '') { b.mapId = Number($('f-map').value); }
		if ($('f-q').value.trim()) { b.q = $('f-q').value.trim(); }
		if ($('f-script').value !== '') { b.scriptId = Number($('f-script').value); }
		return b;
	}
	function scriptLabel(id) {
		if (!id) { return h('span', { class: 'sub', text: 'なし（今までの動き）' }); }
		var s = (S.list && S.list.scripts || []).filter(function (x) { return x.id === id; })[0];
		return h('span', {}, [id + '：' + (s ? s.name : '?'), (s && s.byState !== 1) ? h('span', { class: 'sub', text: '（使わない）' }) : null]);
	}
	function renderVillagers() {
		var tb = $('v-body');
		tb.textContent = '';
		S.vil.forEach(function (v) {
			var cb = h('input', { type: 'checkbox', 'aria-label': v.name + ' を選ぶ' });
			cb.checked = !!S.picked[v.id];
			cb.addEventListener('change', function () {
				if (cb.checked) { S.picked[v.id] = { id: v.id, npcId: v.npcId }; } else { delete S.picked[v.id]; }
				renderPicked();
			});
			tb.appendChild(h('tr', {}, [
				h('td', {}, [cb]), h('td', {}, [v.name || h('span', { class: 'sub', text: '（名前なし）' }), v.speech ? h('div', { class: 'sub', text: '「' + v.speech + '」' }) : null]), h('td', { text: v.mapId + (v.mapName ? '：' + v.mapName : '') }),
				h('td', { text: '(' + v.x + ',' + v.y + ')' }), h('td', {}, [scriptLabel(v.scriptId)])
			]));
		});
		$('v-table').hidden = !S.vil.length;
		$('v-more').hidden = S.vil.length >= S.vilTotal;
		$('v-info').textContent = S.vilTotal + ' 体が見つかりました' + (S.vil.length < S.vilTotal ? '（' + S.vil.length + ' 体を表示中）' : '') + '。';
		renderPicked();
	}
	function renderPicked() {
		var n = Object.keys(S.picked).length;
		$('sel-count').textContent = n + ' 体を選んでいます';
		var allOn = S.vil.length > 0 && S.vil.every(function (v) { return S.picked[v.id]; });
		$('v-all').checked = allOn;
	}
	function loadVillagers(append) {
		var offset = append ? S.vil.length : 0;
		setBusy(true);
		return api('/api/admin/npcscript/villagers', filterBody(offset)).then(function (r) {
			setBusy(false);
			if (r.status !== 200) { setMsg('ng', errText(r)); return; }
			var d = r.data, fm = $('f-map'), keep = fm.value;
			if (!fm.options.length || !append) {
				fm.textContent = '';
				fm.appendChild(h('option', { value: '', text: 'すべてのマップ' }));
				d.maps.forEach(function (m) { fm.appendChild(h('option', { value: String(m.id), text: m.id + '：' + (m.name || '（名前なし）') + '（' + m.count + '）' })); });
				fm.value = keep;
			}
			S.vilTotal = d.total;
			S.vil = append ? S.vil.concat(d.villagers) : d.villagers;
			if (!append) { S.picked = {}; }
			renderVillagers();
		});
	}
	function assign(sid) {
		var picked = Object.keys(S.picked).map(function (k) { return S.picked[k]; });
		if (!picked.length) { setMsg('warn', 'NPC を選んでください。'); return; }
		if (sid > 0 && !$('assign-to').value) { setMsg('warn', '設定するスクリプトを選んでください。'); return; }
		var name = sid ? ($('assign-to').selectedOptions[0] || {}).textContent : '';
		if (!window.confirm(sid ? picked.length + ' 体に「' + name + '」を設定します。よいですか？' : picked.length + ' 体のスクリプトを解除して、今までの動きに戻します。よいですか？')) { return; }
		setBusy(true);
		api('/api/admin/npcscript/assign', { scriptId: sid, npcs: picked, note: '' }).then(function (r) {
			setBusy(false);
			if (r.status !== 200) { setMsg('ng', errText(r)); return; }
			setMsg('ok', r.data.changed ? r.data.changed + ' 体を' + (sid ? '設定' : '解除') + 'しました（履歴 ' + r.data.historyId + '）。' : '変わった NPC はいません（もうその状態でした）。');
			var keep = S.vil.length;
			S.picked = {};
			Promise.all([loadList(), loadVillagers(false)]).then(function () { void keep; loadStatus(); });
		});
	}

	function init() {
		$('script').addEventListener('input', function () { noTabs(); S.errLine = 0; renderGutter(); });
		$('script').addEventListener('scroll', function () { $('gutter').scrollTop = $('script').scrollTop; });
		/* 行番号欄の高さは入力欄に合わせる（行数が多くても枠が伸びないように） */
		var syncGutterH = function () { $('gutter').style.height = $('script').offsetHeight + 'px'; };
		syncGutterH();
		if (window.ResizeObserver) { new ResizeObserver(syncGutterH).observe($('script')); }
		$('script').addEventListener('keydown', onKeyDown);
		$('new-open').addEventListener('click', openNew);
		$('check').addEventListener('click', check);
		/* 編集中のテキスト（保存していなくてもよい）を、試験場へ渡して開く（試験場が読んで捨てる） */
		$('to-lab').addEventListener('click', function () {
			try { localStorage.setItem('sbo-npc-script-lab-import', $('script').value); } catch (e) { /* 渡せなくても試験場は開く */ }
			window.open('/npc-script-lab', '_blank');
		});
		$('save').addEventListener('click', save);
		$('sample-insert').addEventListener('click', insertSample);
		$('reload').addEventListener('click', function () {
			if (S.cur == null) { openNew(); return; }
			if (dirty() && !window.confirm('書き換えを捨てて、保存済みの版に戻します。よいですか？')) { return; }
			openScript(S.cur, true);
		});
		$('f-type').addEventListener('change', function () { $('f-map').value = ''; loadVillagers(false); });
		$('f-go').addEventListener('click', function () { loadVillagers(false); });
		$('f-q').addEventListener('keydown', function (e) { if (e.key === 'Enter') { loadVillagers(false); } });
		$('v-more').addEventListener('click', function () { loadVillagers(true); });
		$('v-all').addEventListener('change', function () {
			var on = $('v-all').checked;
			S.vil.forEach(function (v) { if (on) { S.picked[v.id] = { id: v.id, npcId: v.npcId }; } else { delete S.picked[v.id]; } });
			renderVillagers();
		});
		$('assign').addEventListener('click', function () { assign(Number($('assign-to').value)); });
		$('unassign').addEventListener('click', function () { assign(0); });
		renderGutter();
		window.addEventListener('beforeunload', function (e) { if (dirty()) { e.preventDefault(); e.returnValue = ''; } });
		loadList().then(function (ok) {
			if (ok) { loadVillagers(false); }
			else { $('assign-card').hidden = true; $('list-card').hidden = true; }
		});
	}
	init();
})();
