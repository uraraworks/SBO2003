/* ========================================================================= */
/* admin-scenario.js														 */
/* 管理ページ（/admin）の「シナリオ確認」									 */
/* ========================================================================= */
/*
 * ミニシナリオ（印・数値・会話番号・NPC・マップの仕掛け）がつながっているかを、全データから読んで一覧にする。読むだけ。
 *   1. 「印の関係表」… 印／数値ごとに、どこが立てる・消す・見る（条件にする）かを並べる。
 *      見る所＝会話データの行の条件・NPC の見える/見えない・依頼の条件・思い出の本・マップのレイヤー/差し替え。
 *   2. 「注意」… 立てるだけで誰も見ない印、見るだけで誰も立てない印、無いセットを指す NPC、使われていない会話セットなど。
 *   3. 「会話の道すじ」… 印の帯（フラグのグループ）に関わる会話セットの行を、順位・条件・話した後の動きで並べる。
 * データは /api/admin/data/list（読むだけ）。分析は analyze() の純粋関数にしてあり、画面から切り離して試せる。
 */
(function (root) {
	'use strict';

	var NOBIT = 65535, NONUM = 255;

	var api = null;
	var bBound = false;
	var model = null;			/* analyze の結果 */
	var data = null;			/* 読み込んだデータ */

	function $(id) {
		return document.getElementById(id);
	}
	function el(tag, cls, text) {
		var e = document.createElement(tag);
		if (cls) e.className = cls;
		if (text != null) e.textContent = text;
		return e;
	}
	function setMsg(e, text, bOk) {
		e.textContent = text || '';
		e.classList.toggle('ok', !!bOk);
	}
	function pad3(n) {
		return ('00' + n).slice(-3);
	}
	function arr(v) {
		return Array.isArray(v) ? v : [];
	}
	function clip(s, n) {
		s = String(s == null ? '' : s).replace(/@[0-9a-zA-Z]/g, ' ').replace(/\s+/g, ' ').trim();
		return s.length > n ? s.slice(0, n) + '…' : s;
	}

	/* ---------------------------------------------------------------- */
	/* 分析（画面を使わない）												 */
	/* ---------------------------------------------------------------- */
	/*
	 * d = {flag:[], flagGroup:[], talk:[], char:[], map:[], quest:[], story:[]}（それぞれ /api/admin/data/list の records）
	 * 返す: {refs:{key→{kind,no,set[],off[],need[],not[]}}, warns:[], talkUse:{talkId→[NPC説明]}, npcByTalk}
	 * key は 'f' + 印番号 / 'n' + 数値番号
	 */
	function analyze(d) {
		var refs = {};
		var warns = [];
		var mapName = {};
		arr(d.map).forEach(function (m) { mapName[m.id] = m.szName || ''; });

		function ref(kind, no) {
			var k = (kind === 1 ? 'n' : 'f') + no;
			if (!refs[k]) refs[k] = { key: k, kind: kind, no: no, set: [], off: [], need: [], not: [] };
			return refs[k];
		}
		function addF(list, no, role, text) {
			if (no == null || no === NOBIT || no < 0) return;
			ref(0, no)[role].push(text);
			void list;
		}
		function addN(no, role, text) {
			if (no == null || no === NONUM || no < 0) return;
			ref(1, no)[role].push(text);
		}

		/* 会話データ */
		var talkIds = {};
		arr(d.talk).forEach(function (t) {
			if (t.byState === 0) return;
			talkIds[t.wID] = t;
			arr(t.lines).forEach(function (L, i) {
				var who = '会話' + pad3(t.wID) + ' 行' + (i + 1) + '「' + clip(L.szSpeech, 14) + '」';
				arr(L.awNeed).forEach(function (n) { addF(null, n, 'need', who); });
				arr(L.awNot).forEach(function (n) { addF(null, n, 'not', who); });
				arr(L.abyCondNo).forEach(function (n) { addN(n, 'need', who); });
				arr(L.awSetOn).forEach(function (n) { addF(null, n, 'set', who); });
				arr(L.awSetOff).forEach(function (n) { addF(null, n, 'off', who); });
				arr(L.abyActNo).forEach(function (n) { addN(n, 'set', who); });
			});
		});

		/* NPC（台詞の @t・見える条件） */
		var talkUse = {};
		arr(d.char).forEach(function (c) {
			if (c.isPlayer) return;
			var mp = c.dwMapID != null ? mapName[c.dwMapID] : '';
			var npc = (mp ? mp + '：' : '') + (c.szName || '（名前なし）') + (c.npcId ? '#' + c.npcId : '');
			var m = /@t(\d{1,3})/.exec(String(c.szNpcSpeech || ''));
			if (m) {
				var tid = Number(m[1]);
				(talkUse[tid] = talkUse[tid] || []).push(npc);
				if (!talkIds[tid]) {
					warns.push('NPC「' + npc + '」は会話' + pad3(tid) + 'を指していますが、そのセットがありません。');
				}
			}
			addF(null, c.wShowFlag, 'need', 'NPC「' + npc + '」が見える条件');
			addF(null, c.wHideFlag, 'not', 'NPC「' + npc + '」が見えなくなる条件');
		});
		Object.keys(talkIds).forEach(function (k) {
			if (!talkUse[k]) {
				warns.push('会話' + pad3(k) + '「' + (talkIds[k].szName || '') + '」はどの NPC も使っていません（寸劇やほかの呼び出しだけなら問題なし）。');
			}
		});

		/* 依頼 */
		arr(d.quest).forEach(function (q) {
			if (q.byState === 0) return;
			var who = '依頼「' + (q.szName || q.wID) + '」';
			addF(null, q.wNeedFlag, 'need', who + 'を受ける条件');
			addF(null, q.wNotFlag, 'not', who + 'を受けられない条件');
			arr(q.awDoneSetFlag).forEach(function (n) { addF(null, n, 'set', who + 'の完了'); });
			addN(q.byDoneNumNo, 'set', who + 'の完了');
		});

		/* 思い出の本 */
		arr(d.story).forEach(function (s) {
			if (s.byState === 0) return;
			var who = '思い出の本「' + (s.szName || s.wID) + '」';
			addF(null, s.wClearFlag, 'need', who + 'の表示条件（クリアの印）');
			arr(s.abyNum).forEach(function (n) { addN(n, 'off', who + 'のやり直しで0に戻す'); });
			addN(s.byCountNum, 'set', who + 'のやり直し回数');
			var from = arr(s.awFlagFrom), to = arr(s.awFlagTo);
			from.forEach(function (a, i) {
				if (a === NOBIT || to[i] == null || to[i] === NOBIT) return;
				for (var n = a; n <= to[i] && n < 1024; n++) addF(null, n, 'off', who + 'のやり直しで消す');
			});
			arr(s.goals).forEach(function (g, i) {
				var gw = who + 'の目的' + (i + 1) + '「' + clip(g.szGoal, 12) + '」';
				arr(g.awNeed).forEach(function (n) { addF(null, n, 'need', gw); });
				arr(g.awNot).forEach(function (n) { addF(null, n, 'not', gw); });
				arr(g.abyCondNo).forEach(function (n) { addN(n, 'need', gw); });
			});
		});

		/* マップ（レイヤー・差し替え） */
		arr(d.map).forEach(function (m) {
			var mw = 'マップ' + pad3(m.id) + (m.szName ? m.szName : '');
			arr(m.layers).forEach(function (l, i) {
				var w = mw + ' レイヤー' + (i + 1) + '(' + l.x + ',' + l.y + ')';
				if (l.cmp === 0) addF(null, l.no, 'need', w + 'が変わる条件（印ON）');
				else if (l.cmp === 1) addF(null, l.no, 'not', w + 'が変わる条件（印OFF）');
				else addN(l.no, 'need', w + 'が変わる条件');
			});
			arr(m.swaps).forEach(function (s) {
				var w = mw + ' マス(' + s.x + ',' + s.y + ')';
				if (s.kind === 0) addF(null, s.wFlag, 'need', w + 'の差し替え条件');
				else if (s.wNeedFlag != null) addF(null, s.wNeedFlag, 'need', w + 'の宝箱を開ける条件');
			});
		});

		/* 注意（印ごと） */
		Object.keys(refs).forEach(function (k) {
			var r = refs[k];
			var label = (r.kind ? '数値' : '印') + r.no;
			var reads = r.need.length + r.not.length;
			var writes = r.set.length;
			if (writes && !reads) warns.push(label + 'は立てる所（' + r.set[0] + (writes > 1 ? ' ほか' : '') + '）だけで、誰も見ていません。');
			if (reads && !writes) warns.push(label + 'を見る所（' + (r.need[0] || r.not[0]) + (reads > 1 ? ' ほか' : '') + '）はありますが、立てる所がありません（印を最初から立つ前提で使う、管理者が立てる、なら問題なし）。');
		});

		return { refs: refs, warns: warns, talkUse: talkUse, talkIds: talkIds, mapName: mapName };
	}

	/* 印の番号が、フラグのグループの帯に入るか */
	function inGroup(g, kind, no) {
		if ((g.byKind || 0) !== kind) return false;
		return arr(g.bands).some(function (b) { return no >= b.wFrom && no <= b.wTo; });
	}

	/* 会話セットが、与えた印・数値のどれかに触れているか */
	function talkTouches(t, pred) {
		return arr(t.lines).some(function (L) {
			return arr(L.awNeed).concat(arr(L.awNot), arr(L.awSetOn), arr(L.awSetOff)).some(function (n) { return n !== NOBIT && pred(0, n); }) ||
				arr(L.abyCondNo).concat(arr(L.abyActNo)).some(function (n) { return n !== NONUM && pred(1, n); });
		});
	}

	/* ---------------------------------------------------------------- */
	/* 画面															 */
	/* ---------------------------------------------------------------- */
	function listAll(kind, extra) {
		var out = [];
		function next(offset) {
			var body = { kind: kind, offset: offset, limit: 500 };
			Object.keys(extra || {}).forEach(function (k) { body[k] = extra[k]; });
			return api('/api/admin/data/list', body).then(function (r) {
				if (!r.records) throw new Error(r.message || r.error || ('HTTP ' + r.httpStatus));
				out = out.concat(r.records);
				return r.more ? next(offset + 500) : out;
			});
		}
		return next(0);
	}

	function load() {
		var msg = $('sc-msg');
		setMsg(msg, '読み込み中です…');
		$('sc-reload').disabled = true;
		var jobs = {
			flag: listAll('flag'), flagGroup: listAll('flagGroup'), talk: listAll('talk'), quest: listAll('quest'),
			story: listAll('story'), map: listAll('map', { fields: ['szName', 'layers', 'swaps'] }),
			char: listAll('char', { match: { isPlayer: false }, fields: ['szName', 'szNpcSpeech', 'wShowFlag', 'wHideFlag', 'dwMapID', 'npcId', 'isPlayer'] })
		};
		var keys = Object.keys(jobs);
		return Promise.all(keys.map(function (k) { return jobs[k]; })).then(function (res) {
			data = {};
			keys.forEach(function (k, i) { data[k] = res[i]; });
			model = analyze(data);
			fillGroups();
			render();
			setMsg(msg, '読み込みました（会話' + data.talk.length + '件・NPC' + data.char.length + '体・マップ' + data.map.length + '件）。', true);
		}).catch(function (e) {
			setMsg(msg, '読み込めませんでした：' + (e && e.message ? e.message : e));
		}).then(function () {
			$('sc-reload').disabled = false;
		});
	}

	function fillGroups() {
		var sel = $('sc-group');
		var keep = sel.value;
		sel.textContent = '';
		var o = el('option', null, '（すべて）');
		o.value = '';
		sel.appendChild(o);
		arr(data.flagGroup).forEach(function (g) {
			if (g.byState === 0) return;
			var op = el('option', null, (g.byKind ? '数値：' : '印：') + g.szName);
			op.value = String(g.id);
			sel.appendChild(op);
		});
		sel.value = keep;
	}

	function selectedPred() {
		var v = $('sc-group').value;
		if (v === '') return function () { return true; };
		var g = data.flagGroup[Number(v)];
		return function (kind, no) { return inGroup(g, kind, no); };
	}

	function flagName(r) {
		var kind = r.kind;
		var rec = arr(data.flag).filter(function (f) { return (f.byKind || 0) === kind && f.wNo === r.no && f.byState !== 0; })[0];
		return rec ? rec.szName : '';
	}

	function cell(parent, items, cls) {
		var td = el('td', cls);
		if (!items.length) {
			td.textContent = '―';
			td.className = (cls || '') + ' sc-none';
		} else {
			items.slice(0, 6).forEach(function (t) { td.appendChild(el('div', null, t)); });
			if (items.length > 6) td.appendChild(el('div', 'sc-none', 'ほか' + (items.length - 6) + '件'));
		}
		parent.appendChild(td);
	}

	function render() {
		if (!model) return;
		var pred = selectedPred();
		var kw = $('sc-filter').value.trim();

		/* 注意 */
		var wbox = $('sc-warns');
		wbox.textContent = '';
		var warns = model.warns.filter(function (w) {
			if ($('sc-group').value === '') return true;
			var m = /^(印|数値)(\d+)/.exec(w);
			return !m || pred(m[1] === '数値' ? 1 : 0, Number(m[2]));
		});
		$('sc-warn-title').textContent = '注意（' + warns.length + '件）';
		warns.forEach(function (w) { wbox.appendChild(el('li', null, w)); });
		if (!warns.length) wbox.appendChild(el('li', 'sc-none', '気になる所は見つかりませんでした。'));

		/* 印の関係表 */
		var tb = $('sc-flags');
		tb.textContent = '';
		var keys = Object.keys(model.refs).map(function (k) { return model.refs[k]; }).filter(function (r) {
			return pred(r.kind, r.no);
		});
		if (kw) {
			keys = keys.filter(function (r) {
				return [flagName(r), String(r.no)].concat(r.set, r.off, r.need, r.not).join(' ').indexOf(kw) >= 0;
			});
		}
		keys.sort(function (a, b) { return a.kind - b.kind || a.no - b.no; });
		keys.forEach(function (r) {
			var tr = el('tr');
			var bad = (r.set.length && !(r.need.length + r.not.length)) || ((r.need.length + r.not.length) && !r.set.length);
			if (bad) tr.className = 'sc-bad';
			tr.appendChild(el('td', 'sc-no', (r.kind ? '数値' : '印') + r.no));
			tr.appendChild(el('td', null, flagName(r)));
			cell(tr, r.set);
			cell(tr, r.off);
			cell(tr, r.need.map(function (t) { return t; }));
			cell(tr, r.not);
			tb.appendChild(tr);
		});
		if (!keys.length) {
			var tr0 = el('tr');
			var td0 = el('td', 'sc-none', '該当する印・数値はありません。');
			td0.colSpan = 6;
			tr0.appendChild(td0);
			tb.appendChild(tr0);
		}

		/* 会話の道すじ */
		var box = $('sc-talks');
		box.textContent = '';
		var talks = arr(data.talk).filter(function (t) { return t.byState !== 0 && talkTouches(t, pred) && (!kw || JSON.stringify(t).indexOf(kw) >= 0); });
		talks.sort(function (a, b) { return a.wID - b.wID; });
		talks.forEach(function (t) {
			var det = el('details');
			var use = model.talkUse[t.wID] || [];
			det.appendChild(el('summary', null, '会話' + pad3(t.wID) + ' ' + (t.szName || '') + '　使う NPC：' + (use.length ? use.join('、') : '（なし）')));
			var tbl = el('table', 'sc-tbl');
			var hd = el('tr');
			['順位', '条件', '台詞', '話した後', ''].forEach(function (h) { hd.appendChild(el('th', null, h)); });
			tbl.appendChild(hd);
			arr(t.lines).slice().map(function (L, i) { return { L: L, i: i }; }).sort(function (a, b) {
				return (a.L.byRank || 0) - (b.L.byRank || 0) || a.i - b.i;
			}).forEach(function (o) {
				var L = o.L, tr = el('tr');
				tr.appendChild(el('td', 'sc-no', '行' + (o.i + 1) + '：' + (L.byRank || 0)));
				tr.appendChild(el('td', null, condText(L)));
				tr.appendChild(el('td', null, clip(L.szSpeech, 60)));
				tr.appendChild(el('td', null, actText(L)));
				var tdE = el('td');
				var bE = el('button', null, '編集');
				bE.type = 'button';
				bE.addEventListener('click', function () { openEdit(t, o.i, tbl, tr); });
				tdE.appendChild(bE);
				tr.appendChild(tdE);
				tbl.appendChild(tr);
			});
			det.appendChild(tbl);
			box.appendChild(det);
		});
		if (!talks.length) box.appendChild(el('div', 'sc-none', '該当する会話セットはありません。'));
	}

	/* 印番号のカンマ区切り ⇔ 配列 */
	function nums(a) {
		return fl(a).join(',');
	}
	function parseNums(s) {
		var out = [];
		String(s).split(/[,、\s]+/).forEach(function (x) {
			if (x === '') return;
			var n = Number(x);
			if (!isFinite(n) || Math.floor(n) !== n || n < 0 || n >= NOBIT) throw new Error('印の番号が正しくありません：' + x);
			out.push(n);
		});
		return out;
	}
	function lineText(L) {
		return ['順位 ' + (L.byRank || 0), '条件 ' + condText(L), '台詞 ' + (L.szSpeech || ''), '話した後 ' + actText(L)].join('\n');
	}

	/* 行の編集フォーム（元の行を複製して、フォームにある項目だけ上書きする） */
	function openEdit(t, idx, tbl, trAfter) {
		var old = tbl.querySelector('tr.sc-edit');
		if (old) old.remove();
		var L0 = t.lines[idx];
		var tr = el('tr', 'sc-edit'), td = el('td');
		td.colSpan = 5;
		var f = {};
		function field(key, label, tag, val) {
			var lb = el('label', 'sc-fld', label + ' ');
			var i = el(tag);
			if (tag === 'input') i.type = 'text';
			i.value = val;
			lb.appendChild(i);
			td.appendChild(lb);
			f[key] = i;
		}
		field('rank', '順位', 'input', String(L0.byRank || 0));
		field('speech', '台詞', 'textarea', L0.szSpeech || '');
		field('need', '条件・印あり（番号をカンマ区切り）', 'input', nums(L0.awNeed));
		field('not', '条件・印なし', 'input', nums(L0.awNot));
		field('on', '話した後・印を立てる', 'input', nums(L0.awSetOn));
		field('off', '話した後・印を消す', 'input', nums(L0.awSetOff));
		var m = el('div', 'msg'), pre = el('pre', 'sc-diff');
		var bView = el('button', null, '下見'), bOk = el('button', null, '確認して保存'), bNo = el('button', null, '閉じる');
		[bView, bOk, bNo].forEach(function (b) { b.type = 'button'; });
		bOk.style.display = 'none';
		var newLines = null;
		function field2() {
			var L = JSON.parse(JSON.stringify(L0));
			var rank = Number(f.rank.value);
			if (!isFinite(rank) || Math.floor(rank) !== rank || rank < 0 || rank > 255) throw new Error('順位は 0〜255 の整数にしてください');
			L.byRank = rank;
			L.szSpeech = f.speech.value;
			L.awNeed = parseNums(f.need.value);
			L.awNot = parseNums(f.not.value);
			L.awSetOn = parseNums(f.on.value);
			L.awSetOff = parseNums(f.off.value);
			return L;
		}
		bView.addEventListener('click', function () {
			bOk.style.display = 'none';
			try {
				var L = field2();
				newLines = t.lines.map(function (x, i) { return i === idx ? L : x; });
				var a = lineText(L0), b = lineText(L);
				pre.textContent = a === b && JSON.stringify(L0) === JSON.stringify(L) ? '変更はありません。' : '【変更前】\n' + a + '\n\n【変更後】\n' + b;
				bOk.style.display = pre.textContent === '変更はありません。' ? 'none' : '';
				setMsg(m, '内容を確かめて、よければ「確認して保存」を押してください。', true);
			} catch (e) {
				pre.textContent = '';
				setMsg(m, e.message);
			}
		});
		bOk.addEventListener('click', function () {
			bOk.disabled = true;
			api('/api/admin/talk/save', { id: t.id, lines: newLines, note: 'シナリオ確認：会話' + pad3(t.wID) + ' 行' + (idx + 1) }).then(function () {
				setMsg($('sc-msg'), '会話' + pad3(t.wID) + ' の行' + (idx + 1) + 'を保存しました。', true);
				return load();
			}).catch(function (e) {
				setMsg(m, '保存できませんでした：' + (e && e.message ? e.message : e));
				bOk.disabled = false;
			});
		});
		bNo.addEventListener('click', function () { tr.remove(); });
		var bar = el('div');
		[bView, bOk, bNo].forEach(function (b) { bar.appendChild(b); });
		td.appendChild(bar);
		td.appendChild(m);
		td.appendChild(pre);
		tr.appendChild(td);
		trAfter.parentNode.insertBefore(tr, trAfter.nextSibling);
	}

	function fl(a) {
		return arr(a).filter(function (n) { return n !== NOBIT; });
	}
	function condText(L) {
		var p = [];
		fl(L.awNeed).forEach(function (n) { p.push('印' + n + 'あり'); });
		fl(L.awNot).forEach(function (n) { p.push('印' + n + 'なし'); });
		arr(L.abyCondNo).forEach(function (n, i) {
			if (n === NONUM) return;
			var c = arr(L.abyCondCmp)[i] || 0;
			p.push('数値' + n + (c === 0 ? '≥' : c === 1 ? '=' : '≤') + (arr(L.abyCondVal)[i] || 0));
		});
		if (L.byLvMin) p.push('Lv' + L.byLvMin + '以上');
		if (L.byLvMax) p.push('Lv' + L.byLvMax + '以下');
		return p.length ? p.join(' かつ ') : '（いつでも）';
	}
	function actText(L) {
		var p = [];
		fl(L.awSetOn).forEach(function (n) { p.push('印' + n + 'を立てる'); });
		fl(L.awSetOff).forEach(function (n) { p.push('印' + n + 'を消す'); });
		arr(L.abyActNo).forEach(function (n, i) {
			if (n === NONUM) return;
			p.push('数値' + n + (arr(L.abyActOp)[i] === 1 ? '+' : '=') + (arr(L.abyActVal)[i] || 0));
		});
		if (L.wScene) p.push('寸劇' + L.wScene);
		if (L.wGiveItem) p.push('アイテム' + L.wGiveItem + 'を渡す');
		if (L.wTakeItem) p.push('アイテム' + L.wTakeItem + 'を取る');
		if (L.byAsk) p.push('はい/いいえで聞く');
		return p.length ? p.join('、') : '―';
	}

	function copyMarkdown() {
		if (!model) return;
		var pred = selectedPred();
		var out = ['# シナリオ確認（' + ($('sc-group').selectedOptions[0].textContent) + '）', '', '## 印の関係表', '',
			'| 番号 | 名前 | 立てる | 消す | 見る(あり) | 見る(なし) |', '|---|---|---|---|---|---|'];
		Object.keys(model.refs).map(function (k) { return model.refs[k]; }).filter(function (r) { return pred(r.kind, r.no); })
			.sort(function (a, b) { return a.kind - b.kind || a.no - b.no; }).forEach(function (r) {
				var j = function (a) { return a.length ? a.join('<br>') : '―'; };
				out.push('| ' + (r.kind ? '数値' : '印') + r.no + ' | ' + flagName(r) + ' | ' + j(r.set) + ' | ' + j(r.off) + ' | ' + j(r.need) + ' | ' + j(r.not) + ' |');
			});
		var text = out.join('\n');
		if (navigator.clipboard) {
			navigator.clipboard.writeText(text).then(function () { setMsg($('sc-msg'), '表を Markdown でコピーしました。', true); },
				function () { setMsg($('sc-msg'), 'コピーできませんでした。'); });
		}
	}

	function open(fn) {
		api = fn;
		if (!bBound) {
			bBound = true;
			$('sc-reload').addEventListener('click', load);
			$('sc-group').addEventListener('change', render);
			$('sc-filter').addEventListener('input', render);
			$('sc-copy').addEventListener('click', copyMarkdown);
		}
		if (!model) load();
	}

	root.SboScenario = { open: open, analyze: analyze };
})(typeof window !== 'undefined' ? window : globalThis);
