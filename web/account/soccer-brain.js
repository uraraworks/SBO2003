/* ========================================================================= */
/* soccer-brain.js															 */
/* 管理者の頭脳エディタ（/soccer-brain。soccer-brain.html）の画面の動き				 */
/* ========================================================================= */
/*
 * サッカーNPCの「チームの頭脳」スクリプト（Lua。docs/soccer-brain.md 段階 2）を、管理者が編集・試験・更新・元に戻す。
 * サーバーは server/node/sbosvr_soccer_sheet.js の /api/admin/soccer-brain/*（管理ページのログイン＝Cookie が要る）。
 * 元に戻す・しおりは、データ API と同じ変更履歴（/api/admin/ai/undo・bookmark）をそのまま使う。
 * 書きかけの Lua は、作戦ごとに localStorage へ控える（使えなくても動く）。
 */
(function () {
	'use strict';

	var LS_KEY = 'sbo_soccer_brain_draft_';
	var SAMPLES = {
		wait: '-- 全員待つだけ（いちばん小さな例）\nfunction decide(obs)\n  return { WAIT, WAIT, WAIT }\nend\n',
		right: '-- 全員が右へ歩く（動作の確認用）\nfunction decide(obs)\n  log("now=" .. obs.now)\n  return { step(DIR.RIGHT), step(DIR.RIGHT), step(DIR.RIGHT) }\nend\n'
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
	function lsGet(k) { try { return window.localStorage.getItem(k); } catch (e) { return null; } }
	function lsSet(k, v) { try { window.localStorage.setItem(k, v); } catch (e) { /* 使えなくても動く */ } }
	function lsDel(k) { try { window.localStorage.removeItem(k); } catch (e) { /* 使えなくても動く */ } }
	function byteLen(s) { return new TextEncoder().encode(s).length; }

	var S = {
		data: null,			/* get の結果 */
		cur: undefined,		/* 選んでいる作戦の id（null＝新しい作戦を足す途中・undefined＝まだ選んでいない） */
		loaded: '',			/* 読み込んだ時のスクリプト（保存の expect。画面の「保存済みの版」） */
		errLine: 0,
		busy: false,
		scriptMax: 16384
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
	}

	/* ---- 編集欄（行番号・エラー行） ---- */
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
	/* 書き間違いの表示（行・理由・その行の文） */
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

	/* ---- 作戦の選択 ---- */
	function curTactic() {
		var t = null;
		((S.data && S.data.tactics) || []).forEach(function (x) { if (x.id === S.cur) { t = x; } });
		return t;
	}
	function fillTactics(keep) {
		var sel = $('tactic');
		sel.textContent = '';
		S.data.tactics.forEach(function (t) {
			sel.appendChild(h('option', { value: String(t.id), text: t.id + '：' + t.name + (t.brainScript ? '（頭脳あり）' : '（ルール表）') }));
		});
		if (keep != null && S.data.tactics.some(function (t) { return t.id === keep; })) {
			sel.value = String(keep);
		}
		['fallback', 'new-fallback'].forEach(function (id) {
			var f = $(id), old = f.value;
			f.textContent = '';
			S.data.bases.forEach(function (b) { f.appendChild(h('option', { value: String(b.id), text: b.id + '：' + b.name })); });
			if (old) { f.value = old; }
		});
		var foe = $('foe'), oldFoe = foe.value;
		foe.textContent = '';
		S.data.bases.forEach(function (b) {
			var t = S.data.tactics.filter(function (x) { return x.id === b.id; })[0];
			foe.appendChild(h('option', { value: 'base:' + b.id, text: b.id + '：' + b.name + (t && t.brainScript ? '（保存済みの頭脳）' : '（ルール表）') }));
		});
		foe.appendChild(h('option', { value: 'lua', text: '別の Lua を貼って試す…' }));
		if (oldFoe) { foe.value = oldFoe; }
		if (!foe.value) { foe.selectedIndex = 0; }
		$('foe-script-box').hidden = foe.value !== 'lua';
	}
	function draftKey() { return LS_KEY + (S.cur == null ? 'new' : S.cur); }
	function selectTactic(id) {
		S.cur = id;
		var t = curTactic();
		S.loaded = t ? t.brainScript : '';
		var draft = lsGet(draftKey());
		setScript(S.loaded);
		if (draft != null && draft !== S.loaded) {
			setScript(draft);
			setMsg('warn', '前に書きかけだった内容を戻しました（保存はまだです）。保存済みの版に戻すには、サンプルの「この作戦の保存済みの版に戻す」を選んでください。');
		}
		$('tactic-info').textContent = t ? ('役割 ' + t.roles.join('・') + '／ルール ' + t.ruleCount + ' 個（頭脳が失敗した時の退避）' + (t.brainScript ? '' : '／いまは頭脳なし（ルール表だけで動く）')) : '';
	}

	/* ---- 稼働状況 ---- */
	function renderStatus(st) {
		var box = $('status-body'), card = $('status-card');
		box.textContent = '';
		box.className = '';
		if (!st) { box.textContent = '読み込めませんでした。'; return; }
		var since = new Date(st.since * 1000).toLocaleString('ja-JP');
		var bad = st.errors > 0 || st.badCmds > 0 || st.disabled > 0;
		var chips = h('div', { class: 'chips' }, [
			h('span', { class: 'chip', text: '頭脳を使った試合 ' + st.matches }),
			h('span', { class: 'chip', text: '判断 ' + st.calls + ' 回' }),
			h('span', { class: 'chip ' + (st.errors > 0 ? 'ng' : 'ok'), text: '失敗（ルール表へ退避）' + st.errors + ' 回' }),
			h('span', { class: 'chip ' + (st.badCmds > 0 ? 'ng' : 'ok'), text: '不正な命令 ' + st.badCmds }),
			h('span', { class: 'chip ' + (st.disabled > 0 ? 'ng' : 'ok'), text: '使わなくなった ' + st.disabled + ' 回（続けて ' + st.failMax + ' 回失敗）' })
		]);
		box.appendChild(chips);
		box.appendChild(h('div', { class: 'sub', text: since + ' 以降の通算（サーバーを再起動すると 0 に戻る。試せるページ・この画面の試験は数えない）。' }));
		if (st.errors > 0) {
			box.appendChild(h('div', { class: 'msg ng', text: '最後の失敗：' + new Date(st.lastErrorAt * 1000).toLocaleString('ja-JP') + '／作戦「' + st.lastTactic + '」／' + st.lastError }));
		} else if (!st.calls) {
			box.appendChild(h('div', { class: 'sub', text: '本番で頭脳が動いた試合はまだありません。' }));
		}
		card.style.borderColor = bad ? 'var(--ng)' : '';
	}
	function loadStatus() {
		return api('/api/admin/soccer-brain/status').then(function (r) {
			if (r.status === 200) { renderStatus(r.data.status); }
		});
	}

	/* ---- 構文チェック ---- */
	function check(cb) {
		var text = $('script').value;
		return api('/api/admin/soccer-brain/check', { script: text }).then(function (r) {
			if (r.status !== 200) { setMsg('ng', errText(r)); return; }
			var d = r.data;
			if (d.ok) {
				S.errLine = 0;
				$('check-out').textContent = '';
				renderGutter();
				setMsg('ok', '構文チェック：問題ありません（' + d.bytes + ' バイト。保存と同じ検査を通りました）。');
			} else {
				setMsg('', '');
				showCheckError(d, text);
			}
			if (cb) { cb(d); }
		});
	}

	/* ---- 保存 ---- */
	function save(bRemove) {
		if (S.busy) { return; }
		var t = curTactic(), text = bRemove ? '' : $('script').value, body;
		if (S.cur == null) {
			var nm = $('new-name').value.trim();
			if (!nm) { setMsg('ng', '新しい作戦の名前を入れてください。'); return; }
			body = { brainScript: text, newTactic: { name: nm, fallback: Number($('new-fallback').value) || 1 } };
		} else {
			body = { tacticId: S.cur, brainScript: text, expect: S.loaded };
		}
		if (!bRemove && !text.replace(/\s/g, '')) { setMsg('ng', 'スクリプトが空です。外したい時は「頭脳を外す」を使ってください。'); return; }
		if (bRemove && !(t && t.brainScript)) { setMsg('ng', 'この作戦には、もともと頭脳がありません。'); return; }
		if (bRemove && !window.confirm('作戦「' + t.name + '」の頭脳を外して、ルール表だけで動くようにします。よろしいですか？（履歴から元に戻せます）')) { return; }
		var note = $('note').value.trim();
		if (note) { body.note = note; }
		var go = function (extra) {
			var b = Object.assign({}, body, extra || {});
			S.busy = true;
			api('/api/admin/soccer-brain/save', b).then(function (r) {
				S.busy = false;
				var d = r.data;
				if (r.status === 409 && d.error === 'no_soccer') {
					if (window.confirm(d.message + '\n\nサッカーの設定を新しく足して、この作戦を入れますか？')) { go({ createSubGame: true }); }
					return;
				}
				if (r.status === 400 && (d.line || d.reason)) {
					setMsg('ng', '保存できませんでした（検査で断られました）。');
					showCheckError(d, text);
					return;
				}
				if (r.status !== 200) { setMsg('ng', errText(r)); return; }
				if (d.unchanged) { setMsg('warn', '保存済みの内容と同じなので、何も変えませんでした。'); return; }
				lsDel(draftKey());
				setMsg('ok', (bRemove ? '頭脳を外しました' : (d.created ? '新しい作戦を足して保存しました' : '保存しました')) + '（履歴 ' + d.historyId + '）。次の判断から効きます（再起動は要りません）。');
				$('note').value = '';
				reload(d.tacticId, true);
			});
		};
		if (!bRemove) {
			api('/api/admin/soccer-brain/check', { script: text }).then(function (r) {
				if (r.status === 200 && !r.data.ok) { setMsg('ng', '保存できませんでした（検査で断られました）。'); showCheckError(r.data, text); return; }
				go();
			});
		} else {
			go();
		}
	}

	/* ---- 試験 ---- */
	function sideFoe() {
		var v = $('foe').value;
		if (v === 'lua') {
			return { kind: 'brain', script: $('foe-script').value, name: '相手の頭脳', fallback: 1 };
		}
		return { kind: 'base', id: Number(v.slice(5)) };
	}
	function runOne(seed, maxSec, left, right) {
		return api('/api/admin/soccer-brain/run', { left: left, right: right, seed: seed, maxSec: maxSec });
	}
	function brainRows(b, label) {
		if (!b) { return null; }
		return [label, b.calls, b.errors, b.badCmds, b.insnMax + ' / ' + b.insnAvg, Math.round(b.memMax / 1024) + 'KB', b.disabled ? 'はい' : 'いいえ'];
	}
	function renderRun(list, text) {
		var out = $('run-out');
		out.textContent = '';
		list.forEach(function (it) {
			var d = it.data, box = h('div', { style: 'margin-top:10px;border-top:1px solid var(--border);padding-top:8px' });
			out.appendChild(box);
			box.appendChild(h('div', { class: 'sub', text: '乱数の種 ' + it.seed }));
			if (it.status !== 200 || !d.ok) {
				if (d.line || d.reason) {
					box.appendChild(h('div', { class: 'msg ng', text: (d.side === 'right' ? '右（相手）' : '左（編集中）') + 'の Lua が使えません：' + (d.message || '') }));
					if (d.side !== 'right') {
						S.errLine = d.line | 0;
						box.appendChild(errBox(d, text));
						renderGutter();
					}
				} else {
					box.appendChild(h('div', { class: 'msg ng', text: errText(it) }));
				}
				return;
			}
			var s = d.summary, me = s.teams[0], foe = s.teams[1], b = d.brain[0];
			var win = s.winner === 'self' ? '左の勝ち' : (s.winner === 'opponent' ? '右の勝ち' : '引き分け');
			box.appendChild(h('div', { class: 'scoreline' }, [h('span', { class: 'l', text: String(s.score.left) }), ' - ', h('span', { class: 'r', text: String(s.score.right) }), h('span', { class: 'sub', text: '　' + win + '（' + s.durationSec + ' 秒' + (s.capped ? '・上限で打ち切り' : '') + '）' })]));
			var chips = h('div', { class: 'chips' });
			var chip = function (ok, t) { chips.appendChild(h('span', { class: 'chip ' + (ok ? 'ok' : 'ng'), text: t })); };
			if (b) {
				chip(b.errors === 0, '失敗した判断 ' + b.errors);
				chip(b.badCmds === 0, '不正な命令 ' + b.badCmds);
				chip(b.insnMax <= 30000, '命令数の最大 ' + b.insnMax + '（上限 60000）');
				chip(!b.disabled, b.disabled ? '続けて失敗して使わなくなった' : '最後まで頭脳が動いた');
			} else {
				chip(false, '左に頭脳がありません（Lua を入れてください）');
			}
			var minPush = foe.push ? me.push >= foe.push * 0.6 : true;
			chip(minPush, '押した回数 左 ' + me.push + '／右 ' + foe.push);
			chip(s.stall.longestSec <= 20, 'ボールが動かなかった最長 ' + s.stall.longestSec + ' 秒');
			chip(s.stall.restarts === 0, '仕切り直し ' + s.stall.restarts + ' 回');
			chip(s.stall.stalemate === 0, '膠着 ' + s.stall.stalemate + ' 回');
			box.appendChild(chips);
			box.appendChild(h('div', { class: 'sub', text: '得点：' + (s.goals.length ? s.goals.map(function (g) { return g.tSec + '秒 ' + (g.team === 0 ? '左' : '右'); }).join('、') : 'なし') + '／ボールを押していた割合 左 ' + me.possessionPct + '%・右 ' + foe.possessionPct + '%／歩数 左 ' + me.steps + '・右 ' + foe.steps }));
			var rows = [brainRows(d.brain[0], '左'), brainRows(d.brain[1], '右')].filter(Boolean);
			if (rows.length) {
				var tbl = h('table', { class: 't' }, [h('thead', {}, [h('tr', {}, ['', '判断', '失敗', '不正な命令', '命令数（最大 / 平均）', 'メモリ', '使わなくなった'].map(function (x) { return h('th', { text: x }); }))])]);
				var tb = h('tbody');
				rows.forEach(function (r) { tb.appendChild(h('tr', {}, r.map(function (x) { return h('td', { text: String(x) }); }))); });
				tbl.appendChild(tb);
				box.appendChild(tbl);
			}
			if (d.brainErrors.length) {
				box.appendChild(h('div', { class: 'msg ng' }, [h('div', { text: '失敗した判断（ルール表へ退避した。最初の理由だけ。同じ理由は続けて記録しません）' })].concat(d.brainErrors.map(function (e) {
					return h('div', { text: (e.side === 'left' ? '左' : '右') + '・' + e.tSec + ' 秒：' + e.text });
				}))));
				var m = /brain:(\d+):/.exec(d.brainErrors[0].text);
				if (m && d.brainErrors[0].side === 'left') {
					box.lastChild.appendChild(h('button', { type: 'button', class: 'b small', text: '行 ' + m[1] + ' へ移動', onclick: function () { S.errLine = Number(m[1]); gotoLine(S.errLine); } }));
				}
			}
			d.brain.forEach(function (bb, i) {
				if (bb && bb.log && bb.log.length) {
					box.appendChild(h('div', { class: 'sub', text: (i === 0 ? '左' : '右') + 'の log() の出力（新しい 16 件まで）' }));
					box.appendChild(h('pre', { class: 'log', text: bb.log.join('\n') }));
				}
			});
		});
	}
	function run() {
		if (S.busy) { return; }
		var text = $('script').value;
		if (!text.replace(/\s/g, '')) { setMsg('ng', '左の Lua が空です。サンプルを読み込むか、Lua を書いてください。'); return; }
		var seed0 = $('seed').value.trim() === '' ? 1 : Number($('seed').value), n = Math.max(1, Math.min(5, Number($('seeds').value) || 1));
		var maxSec = Math.max(10, Math.min(600, Number($('maxsec').value) || 180));
		if (!isFinite(seed0) || seed0 < 0 || seed0 > 4294967295 || Math.floor(seed0) !== seed0) { setMsg('ng', '乱数の種は 0〜4294967295 の整数で入れてください。'); return; }
		var left = { kind: 'brain', script: text, name: '編集中', fallback: Number($('fallback').value) || 1 }, right = sideFoe();
		S.busy = true;
		S.errLine = 0;
		$('run').disabled = true;
		$('run').textContent = '試合を進めています…';
		setMsg('', '');
		var list = [];
		var next = function (i) {
			if (i >= n) {
				S.busy = false;
				$('run').disabled = false;
				$('run').textContent = '試合を始める';
				renderRun(list, text);
				return;
			}
			runOne(seed0 + i, maxSec, left, right).then(function (r) {
				list.push({ seed: seed0 + i, status: r.status, data: r.data });
				if (r.status === 401 || r.status === 400 || r.status === 503) { next(n); return; }
				next(i + 1);
			});
		};
		next(0);
	}

	/* ---- 履歴 ---- */
	function renderHistory(entries) {
		var box = $('hist-out');
		box.textContent = '';
		box.className = '';
		if (!entries.length) { box.className = 'sub'; box.textContent = 'まだ頭脳エディタでの保存はありません。'; return; }
		var tbl = h('table', { class: 't' }, [h('thead', {}, [h('tr', {}, ['履歴 ID', '日時', '内容', ''].map(function (x) { return h('th', { text: x }); }))])]);
		var tb = h('tbody');
		entries.forEach(function (e) {
			var what = e.op === 'undo' ? '元に戻した（履歴 ' + e.undoOf + ' を）' : e.note.replace(/^頭脳：/, '');
			var acts = h('td');
			if (e.op !== 'undo') {
				if (e.undoneBy) {
					acts.appendChild(h('span', { class: 'sub', text: '戻し済み（履歴 ' + e.undoneBy + '）' }));
				} else {
					acts.appendChild(h('button', { type: 'button', class: 'b small', text: '元に戻す', onclick: function () { undo(e.historyId); } }));
				}
				e.changes.forEach(function (c) {
					acts.appendChild(document.createTextNode(' '));
					acts.appendChild(h('button', { type: 'button', class: 'b small', text: '作戦 ' + c.tacticId + ' の保存後の版を編集欄へ', onclick: function () { loadVersion(e.historyId, c.tacticId); } }));
				});
			}
			tb.appendChild(h('tr', {}, [h('td', { text: String(e.historyId) }), h('td', { text: new Date(e.at).toLocaleString('ja-JP') }), h('td', { text: what }), acts]));
		});
		tbl.appendChild(tb);
		box.appendChild(tbl);
	}
	function loadHistory() {
		return api('/api/admin/soccer-brain/history', { limit: 30 }).then(function (r) {
			if (r.status === 200) { renderHistory(r.data.entries || []); }
			else { $('hist-out').textContent = errText(r); }
		});
	}
	function loadVersion(hid, tid) {
		api('/api/admin/soccer-brain/history', { historyId: hid }).then(function (r) {
			var e = r.status === 200 && r.data.entries && r.data.entries[0];
			var c = e && e.changes.filter(function (x) { return x.tacticId === tid; })[0];
			if (!c) { setMsg('ng', 'その版を読み込めませんでした。'); return; }
			if (S.cur !== tid) { $('tactic').value = String(tid); selectTactic(tid); }
			setScript(c.after || '');
			setMsg('ok', '履歴 ' + hid + ' で保存した版を編集欄に読み込みました（まだ保存していません）。');
		});
	}
	function undo(hid) {
		api('/api/admin/ai/undo', { historyId: hid }).then(function (r) {
			var d = r.data;
			if (r.status !== 200) { setMsg('ng', errText(r)); return; }
			if (!d.preview) { setMsg('ok', '元に戻しました（履歴 ' + d.historyId + '）。'); reload(undefined, true); return; }
			if (!window.confirm((d.message || '履歴 ' + hid + ' を元に戻します。') + '\n\nよろしいですか？')) { return; }
			api('/api/admin/ai/undo', { historyId: hid, previewId: d.previewId }).then(function (r2) {
				if (r2.status !== 200) { setMsg('ng', errText(r2)); return; }
				setMsg('ok', '元に戻しました（履歴 ' + r2.data.historyId + '）。次の判断から効きます。');
				reload(undefined, true);
			});
		});
	}
	function bookmark() {
		var name = window.prompt('しおりの名前（お試しの区切り。/admin の「AI連携」から「ここまで戻す」でまとめて戻せます）', '頭脳の更新前');
		if (!name) { return; }
		api('/api/admin/ai/bookmark', { name: name }).then(function (r) {
			setMsg(r.status === 200 ? 'ok' : 'ng', r.status === 200 ? 'しおりを付けました。' : errText(r));
		});
	}

	/* ---- 読み込み ---- */
	/* サーバーの内容を読み直す。bFresh（保存・元に戻した直後）なら、作戦ごとの書きかけの控えは捨てる（サーバーの版を見せる） */
	function reload(keepId, bFresh) {
		return api('/api/admin/soccer-brain/get').then(function (r) {
			if (r.status !== 200) {
				setMsg('ng', errText(r), r.status === 401 ? h('a', { href: '/admin', text: '管理ページを開く', style: 'color:var(--accent)' }) : null);
				$('edit-card').hidden = $('run-card').hidden = $('hist-card').hidden = $('status-card').hidden = r.status === 401;
				return;
			}
			S.data = r.data;
			if (bFresh) {
				r.data.tactics.forEach(function (t) { lsDel(LS_KEY + t.id); });
			}
			S.scriptMax = r.data.scriptMax || 16384;
			var keep = keepId != null ? keepId : S.cur;
			fillTactics(keep);
			if (S.cur === null && keepId == null) {		/* 新しい作戦を書いている途中は、編集欄をそのまま残す */
				renderStatus(r.data.status);
				loadHistory();
				return;
			}
			var pick = keep != null && r.data.tactics.some(function (t) { return t.id === keep; }) ? keep : (r.data.tactics.filter(function (t) { return t.brainScript; })[0] || r.data.tactics[0] || {}).id;
			if (pick != null) { $('tactic').value = String(pick); }
			$('new-box').hidden = true;
			selectTactic(pick == null ? null : pick);
			if (r.data.subGameId < 0) {
				setMsg('warn', 'サブゲーム情報にサッカーの設定がまだありません（コードの既定で動いています。基本の作戦 1・2 は既定の Lua です）。保存すると、設定を新しく足すか確かめます。保存した時の作戦の表が全部設定に入り、以降は保存側が正になります（コードの既定の Lua を直しても、保存済みの作戦には効きません）。');
			}
			renderStatus(r.data.status);
			loadHistory();
		});
	}

	function init() {
		$('script').addEventListener('input', function () {
			S.errLine = 0;
			renderGutter();
			lsSet(draftKey(), $('script').value);
		});
		$('script').addEventListener('scroll', function () { $('gutter').scrollTop = $('script').scrollTop; });
		$('script').addEventListener('keydown', function (ev) {
			if (ev.key === 'Tab' && !ev.shiftKey && !ev.ctrlKey && !ev.metaKey) {		/* Tab で字下げ（フォーカスは移さない） */
				ev.preventDefault();
				var ta = $('script'), a = ta.selectionStart, b = ta.selectionEnd;
				ta.value = ta.value.slice(0, a) + '  ' + ta.value.slice(b);
				ta.setSelectionRange(a + 2, a + 2);
				ta.dispatchEvent(new Event('input'));
			}
		});
		$('tactic').addEventListener('change', function () {
			$('new-box').hidden = true;
			selectTactic(Number($('tactic').value));
		});
		$('new-open').addEventListener('click', function () {
			$('new-box').hidden = false;
			$('new-name').focus();
			selectTactic(null);
			$('tactic-info').textContent = '新しい作戦（保存すると足されます。役割・整列の持ち場・退避のルール表は、選んだ基本の作戦の写しです）';
			setScript(SAMPLES.wait);
		});
		$('new-cancel').addEventListener('click', function () {
			$('new-box').hidden = true;
			var first = S.data.tactics[0];
			if (first) { $('tactic').value = String(first.id); selectTactic(first.id); }
		});
		$('sample').addEventListener('change', function () {
			var v = $('sample').value;
			$('sample').value = '';
			if (!v) { return; }
			if ($('script').value.trim() && $('script').value !== S.loaded && !window.confirm('編集中の内容は消えます。サンプルを読み込みますか？')) { return; }
			if (v === 'saved') { setScript(S.loaded); return; }
			if (SAMPLES[v]) { setScript(SAMPLES[v]); return; }
			fetch('soccer-brain-neighbor.lua').then(function (res) { return res.ok ? res.text() : Promise.reject(new Error(String(res.status))); }).then(function (t) {
				setScript(t);
			}, function () { setMsg('ng', 'サンプルを読み込めませんでした。'); });
		});
		$('foe').addEventListener('change', function () { $('foe-script-box').hidden = $('foe').value !== 'lua'; });
		$('check').addEventListener('click', function () { check(); });
		$('save').addEventListener('click', function () { save(false); });
		$('remove').addEventListener('click', function () { save(true); });
		$('run').addEventListener('click', run);
		$('bookmark').addEventListener('click', bookmark);
		renderGutter();
		reload();
	}
	init();
})();
