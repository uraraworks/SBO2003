/* ========================================================================= */
/* soccer-sheet.js															 */
/* サッカーの指示書の登録ページ（soccer-sheet.html）の動き					 */
/* ========================================================================= */
/*
 * 画面：
 *   ・「自分の指示書」…一覧（名前・説明・公開/非公開・更新日。件数/上限）・新しく作る・編集・削除（確認つき）
 *   ・「みんなの公開指示書」…ほかの人の公開された一覧と「コピーして自分の指示書にする」
 *   ・編集…名前・説明・公開・作戦表の中身。作戦表は「かんたん」（ルールを 1 行ずつのフォームで足す・並べ替える・消す）と
 *     「JSON で直接編集」（上級者）を切り替えられる。新しく作る時は、基本の作戦（既定の 2 種＋サンプル）からコピーして始める
 *   ・「AI で日本語から作る」…ボタンの場所だけ（押すと「準備中」）
 * 保存時は API（/api/soccer/sheets/*）の検証結果（400 の message）をそのまま出す。
 * 本人確認は localStorage の sbo_device_token（ゲームにログインした時にサーバーが渡す端末トークン）。
 * ゲームの中のポップアップ（?popup=1。iframe）では、閉じるボタン・Esc で親（sbocli.html）に閉じてもらう。
 */
(function () {
	'use strict';

	/* ---- 条件・行動の部品（docs/soccer.md の「条件の部品名」「行動の部品名」と同じ。表に無い名前はサーバーが断る） ---- */
	/* value: 0=使わない 1=省ける 2=必須。role: nearest だけ。param: 0=使わない 1=省ける 2=必須 */
	var CONDS = [
		{ id: 'ballOwn', label: 'ボールが自陣側にある' },
		{ id: 'ballEnemy', label: 'ボールが敵陣側にある' },
		{ id: 'ballWall', label: 'ボールが壁際にある', value: 1, vlabel: '端から何マス以内（省くと端のマス）' },
		{ id: 'ballCenter', label: 'ボールが中央にある', value: 1, vlabel: '中央の列から何マス以内（省くと中央の列だけ）' },
		{ id: 'pusherOwn', label: 'ボールを押したのは味方' },
		{ id: 'pusherEnemy', label: 'ボールを押したのは敵' },
		{ id: 'pusherNone', label: 'ボールを押している者はいない' },
		{ id: 'nearest', label: '役割の選手が味方でボールに一番近い', role: 1 },
		{ id: 'remainLe', label: '残り時間が○秒以下', value: 2, vlabel: '秒' },
		{ id: 'remainGe', label: '残り時間が○秒以上', value: 2, vlabel: '秒' },
		{ id: 'diffGe', label: '点差（自分−相手）が○以上', value: 2, vlabel: '点差' },
		{ id: 'diffLe', label: '点差（自分−相手）が○以下', value: 2, vlabel: '点差' },
		{ id: 'stalemate', label: '膠着している（ボールが動かない）', value: 1, vlabel: '0=どちらも 1=自分が引く側 2=自分が逃がす側' },
		{ id: 'ballAt', label: 'ボールが持ち場のマスにある', param: 2, value: 1, vlabel: '許容距離（省くとそのマスだけ）' },
		{ id: 'enemyAt', label: '敵の選手が持ち場のマスにいる', param: 2, value: 1, vlabel: '許容距離' },
		{ id: 'mateAt', label: '味方の選手が持ち場のマスにいる', param: 2, value: 1, vlabel: '許容距離' },
		{ id: 'pushFailed', label: '直前の押しが失敗した', value: 1, vlabel: '何秒動かないと失敗か（省くと3）' }
	];
	var ACTS = [
		{ id: 'wait', label: '待つ' },
		{ id: 'pushAround', label: '回り込んで押す' },
		{ id: 'tap', label: 'ちょん押し' },
		{ id: 'receive', label: '受け位置へ先回り' },
		{ id: 'switchPush', label: '押し替える', param: 1 },
		{ id: 'waitReturn', label: '戻り球を待つ', param: 1 },
		{ id: 'hold', label: '持ち場に残る', param: 1 },
		{ id: 'cutBack', label: '折り返しを切る' },
		{ id: 'sidePush', label: '横へ逃がす' },
		{ id: 'stand', label: '立つ（持ち場で向きを合わせる）', param: 2 },
		{ id: 'pushDir', label: '向きを決めて押す', param: 2 },
		{ id: 'follow', label: 'ボールに付いていく', param: 2 },
		{ id: 'waitAt', label: '先読み待ち（隣に来たら押す）', param: 2 }
	];
	var MAX_RULES = 32;
	var MAX_WHEN = 8;
	var MAX_ROLES = 3;
	var MAX_NAME_BYTES = 31;
	var MAX_DESC_BYTES = 200;
	var DEFAULT_MAX = 10;

	function findDef(list, id) {
		for (var i = 0; i < list.length; i++) {
			if (list[i].id === id) {
				return list[i];
			}
		}
		return null;
	}

	/* ---- 小さな部品 ---- */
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
	function bytes(s) {
		try {
			return new TextEncoder().encode(String(s)).length;
		} catch (e) {
			return String(s).length * 3;
		}
	}
	function pad2(n) {
		return (n < 10 ? '0' : '') + n;
	}
	function dateText(ms) {
		var d = new Date(ms);
		if (isNaN(d.getTime())) {
			return '';
		}
		return d.getFullYear() + '/' + pad2(d.getMonth() + 1) + '/' + pad2(d.getDate()) + ' ' + pad2(d.getHours()) + ':' + pad2(d.getMinutes());
	}
	function clone(o) {
		return JSON.parse(JSON.stringify(o));
	}
	function lsGet(k) {
		try { return window.localStorage.getItem(k); } catch (e) { return null; }
	}

	/* ---- 状態 ---- */
	var elApp = document.getElementById('app');
	var bPopup = /[?&]popup=1(&|$)/.test(location.search);
	var S = {
		view: 'mine',			/* mine | public | edit */
		mine: null,				/* {sheets, max} */
		pub: null,				/* [{id,name,desc,updatedAt}] */
		msg: null,				/* {kind:'ok'|'ng'|'info', text} 画面の上に出す */
		ed: null,				/* 編集中 {id|null, name, desc, public, tactic, mode:'simple'|'json', json, from} */
		busy: false
	};

	function token() {
		var t = lsGet('sbo_device_token');
		return /^[0-9a-f]{64}$/.test(t || '') ? t : '';
	}

	/* API。{status, data} を返す（通信できなければ status 0） */
	function api(path, body) {
		var b = body || {};
		b.token = token();
		return fetch('/api/soccer/sheets/' + path, {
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
	/* 失敗の文。400 の理由（message）はそのまま出す */
	function errText(r, what) {
		var d = r.data || {};
		if (r.status === 0) {
			return 'サーバーにつながりませんでした。';
		}
		if (r.status === 401) {
			return 'ログインの記憶が無効です。ゲームにログインし直してから、もう一度開いてください。';
		}
		if (d.message) {
			return (what ? what + '：' : '') + d.message;
		}
		if (r.status === 429) {
			return '短い間に操作しすぎです。しばらくしてからやり直してください。';
		}
		if (r.status === 503) {
			return 'サーバーの準備中です。少し待ってからやり直してください。';
		}
		return (what || '失敗しました') + '（' + (d.error || r.status) + '）';
	}

	function setMsg(kind, text) {
		S.msg = text ? { kind: kind, text: text } : null;
	}
	function msgEl() {
		return S.msg ? h('div', { class: 'msg ' + S.msg.kind, role: 'status', text: S.msg.text }) : null;
	}

	/* ---- 確認のダイアログ ---- */
	function ask(text, buttons) {
		var m = document.getElementById('modal');
		document.getElementById('modal-text').textContent = text;
		var box = document.getElementById('modal-btns');
		box.textContent = '';
		buttons.forEach(function (b) {
			box.appendChild(h('button', {
				type: 'button', class: 'b ' + (b.cls || ''), text: b.label, onclick: function () {
					m.classList.remove('on');
					if (b.fn) {
						b.fn();
					}
				}
			}));
		});
		m.classList.add('on');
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
	/* 読み込み																 */
	/* ====================================================================== */
	function loadMine() {
		return api('mine').then(function (r) {
			if (r.status === 200 && Array.isArray(r.data.sheets)) {
				S.mine = { sheets: r.data.sheets, max: r.data.max || DEFAULT_MAX };
				return true;
			}
			setMsg('ng', errText(r, '一覧を読めませんでした'));
			return false;
		});
	}
	function loadPublic() {
		return api('public/list').then(function (r) {
			if (r.status === 200 && Array.isArray(r.data.sheets)) {
				S.pub = r.data.sheets;
				return true;
			}
			setMsg('ng', errText(r, '一覧を読めませんでした'));
			return false;
		});
	}

	/* ====================================================================== */
	/* 描画：共通															 */
	/* ====================================================================== */
	function render() {
		var keep = window.scrollY;
		elApp.textContent = '';
		if (!token()) {
			elApp.appendChild(h('div', { class: 'msg ng', text: 'この端末にログインの記憶がありません。\nゲームに ID・パスワードでログインしてから、もう一度開いてください。' }));
			return;
		}
		if (S.view === 'edit') {
			renderEdit();
		} else {
			renderTabs();
			if (S.view === 'mine') {
				renderMine();
			} else {
				renderPublic();
			}
		}
		window.scrollTo(0, keep);
	}
	function renderTabs() {
		var nMine = S.mine ? S.mine.sheets.length : 0;
		var nMax = S.mine ? S.mine.max : DEFAULT_MAX;
		elApp.appendChild(h('div', { class: 'tabs' }, [
			h('button', { type: 'button', class: S.view === 'mine' ? 'on' : '', text: '自分の指示書（' + nMine + '/' + nMax + '）', onclick: function () { go('mine'); } }),
			h('button', { type: 'button', class: S.view === 'public' ? 'on' : '', text: 'みんなの公開指示書', onclick: function () { go('public'); } })
		]));
		var m = msgEl();
		if (m) {
			elApp.appendChild(m);
		}
	}
	function go(view) {
		S.view = view;
		setMsg();
		render();
		if (view === 'public') {
			loadPublic().then(render);
		} else {
			loadMine().then(render);
		}
	}

	/* ====================================================================== */
	/* 描画：自分の指示書の一覧												 */
	/* ====================================================================== */
	function renderMine() {
		if (!S.mine) {
			elApp.appendChild(h('p', { class: 'empty', text: '読み込んでいます...' }));
			return;
		}
		var list = S.mine.sheets, nMax = S.mine.max;
		elApp.appendChild(h('p', { class: 'lead', text: '作った指示書は、試合中に受付の近くで「（チーム名）指示書（名前）」と話すと、そのチームの作戦になります。' }));
		elApp.appendChild(h('div', { class: 'row', style: 'margin:0 0 12px' }, [
			h('button', { type: 'button', class: 'b main', id: 'new', text: '新しく作る', disabled: list.length >= nMax, onclick: startNew }),
			h('button', { type: 'button', class: 'b', id: 'ai', text: 'AIで日本語から作る', onclick: function () {
				setMsg('info', 'AIで日本語から作る機能は準備中です。今は「新しく作る」で作ってください。');
				render();
			} })
		]));
		if (list.length >= nMax) {
			elApp.appendChild(h('p', { class: 'hint', text: '指示書は ' + nMax + ' 件までです。新しく作るには、いらないものを削除してください。' }));
		}
		if (!list.length) {
			elApp.appendChild(h('p', { class: 'empty', text: 'まだ指示書がありません。「新しく作る」から、基本の作戦をコピーして始められます。' }));
		}
		list.forEach(function (s) {
			elApp.appendChild(h('div', { class: 'card' }, [
				h('h3', {}, [s.name, h('span', { class: 'badge' + (s.public ? ' pub' : ''), text: s.public ? '公開' : '非公開' })]),
				s.desc ? h('p', { class: 'desc', text: s.desc }) : null,
				h('p', { class: 'meta', text: '更新 ' + dateText(s.updatedAt) }),
				h('div', { class: 'row' }, [
					h('button', { type: 'button', class: 'b', text: '編集', onclick: function () { startEdit(s.id); } }),
					h('button', { type: 'button', class: 'b danger', text: '削除', onclick: function () { confirmDelete(s); } })
				])
			]));
		});
	}

	function confirmDelete(s) {
		ask('指示書「' + s.name + '」を削除します。元に戻せません。よろしいですか？', [
			{ label: 'やめる' },
			{
				label: '削除する', cls: 'danger', fn: function () {
					api('delete', { id: s.id }).then(function (r) {
						if (r.status === 200 && r.data.ok) {
							setMsg('ok', '「' + s.name + '」を削除しました。');
						} else {
							setMsg('ng', errText(r, '削除できませんでした'));
						}
						return loadMine();
					}).then(render);
				}
			}
		]);
	}

	/* ====================================================================== */
	/* 描画：公開された他人の指示書											 */
	/* ====================================================================== */
	function renderPublic() {
		elApp.appendChild(h('p', { class: 'lead', text: 'ほかの人が公開した指示書です（持ち主の名前は出ません）。「コピーして自分の指示書にする」と、自分の指示書として保存され、あとで直せます。' }));
		if (!S.pub) {
			elApp.appendChild(h('p', { class: 'empty', text: '読み込んでいます...' }));
			return;
		}
		if (!S.pub.length) {
			elApp.appendChild(h('p', { class: 'empty', text: 'いま公開されている指示書はありません。' }));
		}
		S.pub.forEach(function (s) {
			elApp.appendChild(h('div', { class: 'card' }, [
				h('h3', { text: s.name }),
				s.desc ? h('p', { class: 'desc', text: s.desc }) : null,
				h('p', { class: 'meta', text: '更新 ' + dateText(s.updatedAt) }),
				h('div', { class: 'row' }, [
					h('button', { type: 'button', class: 'b main', text: 'コピーして自分の指示書にする', onclick: function () { copyPublic(s); } })
				])
			]));
		});
	}

	/* 名前が重なったら「名前2」「名前3」...（31 バイトに収める） */
	function nameWithNumber(base, n) {
		var suffix = String(n), name = base;
		while (bytes(name + suffix) > MAX_NAME_BYTES && name.length) {
			name = name.slice(0, -1);
		}
		return name + suffix;
	}
	function copyPublic(s) {
		if (S.busy) {
			return;
		}
		S.busy = true;
		api('public/get', { id: s.id }).then(function (r) {
			if (r.status !== 200 || !r.data.sheet || !r.data.sheet.tactic) {
				throw new Error(errText(r, 'コピーできませんでした'));
			}
			var sh = r.data.sheet;
			return tryCreateCopy(sh.name, sh.desc || '', sh.tactic, 1);
		}).then(function (name) {
			setMsg('ok', '「' + name + '」としてコピーしました。「自分の指示書」から直せます（コピーは非公開です）。');
			S.busy = false;
			S.view = 'mine';
			render();
			return loadMine();
		}).then(render, function (e) {
			S.busy = false;
			setMsg('ng', e && e.message ? e.message : 'コピーできませんでした。');
			render();
		});
	}
	/* 同じ名前が自分にあれば、番号を付けて作り直す（最大 20 回） */
	function tryCreateCopy(base, desc, tactic, n) {
		var name = n === 1 ? base : nameWithNumber(base, n);
		return api('create', { name: name, desc: desc, public: false, tactic: stripMeta(tactic) }).then(function (r) {
			if (r.status === 200 && r.data.ok) {
				return name;
			}
			if (r.status === 409 && r.data.error === 'duplicate_name' && n < 20) {
				return tryCreateCopy(base, desc, tactic, n + 1);
			}
			if (r.data.error === 'too_many_sheets') {
				throw new Error('指示書がいっぱいです。いらないものを削除してから、もう一度コピーしてください。');
			}
			throw new Error(errText(r, 'コピーできませんでした'));
		});
	}

	/* ====================================================================== */
	/* 編集の開始															 */
	/* ====================================================================== */
	function stripMeta(t) {
		var o = clone(t);
		delete o.id;
		delete o.name;
		delete o.desc;
		return o;
	}
	function startNew() {
		setMsg();
		S.ed = { id: null, name: '', desc: '', public: false, tactic: null, mode: 'simple', json: '', from: -1 };
		pickBase(0);
		S.view = 'edit';
		render();
	}
	/* 基本の作戦 i をコピーして始める（名前が空なら作戦の名前を入れる） */
	function pickBase(i) {
		var bases = window.SBO_SHEET_BASES || [];
		var b = bases[i];
		if (!b) {
			return;
		}
		S.ed.from = i;
		S.ed.tactic = clone(b.tactic);
		if (!S.ed.name || S.ed.nameFromBase) {
			S.ed.name = b.name;
			S.ed.nameFromBase = true;
		}
		if (!S.ed.desc || S.ed.descFromBase) {
			S.ed.desc = b.desc;
			S.ed.descFromBase = true;
		}
		S.ed.json = JSON.stringify(S.ed.tactic, null, 2);
	}
	function startEdit(id) {
		api('get', { id: id }).then(function (r) {
			if (r.status === 200 && r.data.sheet && r.data.sheet.tactic) {
				var sh = r.data.sheet;
				S.ed = { id: sh.id, name: sh.name, desc: sh.desc || '', public: !!sh.public, tactic: stripMeta(sh.tactic), mode: 'simple', json: '', from: -1 };
				S.ed.json = JSON.stringify(S.ed.tactic, null, 2);
				S.view = 'edit';
				setMsg();
			} else {
				setMsg('ng', errText(r, '読み込めませんでした'));
			}
			render();
		});
	}

	/* ====================================================================== */
	/* 描画：編集															 */
	/* ====================================================================== */
	function countEl(value, max, label) {
		var n = bytes(value);
		return h('div', { class: 'count' + (n > max ? ' over' : ''), text: label + ' ' + n + '/' + max + ' バイト' });
	}

	function renderEdit() {
		var ed = S.ed, bNew = ed.id == null;
		var bases = window.SBO_SHEET_BASES || [];
		var m = msgEl();
		elApp.appendChild(h('div', { class: 'row', style: 'margin:0 0 8px' }, [
			h('button', { type: 'button', class: 'b', id: 'back', text: '← 一覧にもどる', onclick: backToList })
		]));
		elApp.appendChild(h('h2', { style: 'margin:0 0 4px;font-size:18px', text: bNew ? '新しい指示書' : '指示書を直す' }));
		if (m) {
			elApp.appendChild(m);
		}

		if (bNew) {
			var sel = h('select', { id: 'base', onchange: function () {
				if (ed.mode === 'json') {
					syncFromJson(true, true);
				}
				var bChanged = ed.dirty;
				var go = function () {
					pickBase(Number(sel.value));
					render();
				};
				if (bChanged) {
					ask('作戦表の中身が、選んだ基本の作戦で置き換わります。よろしいですか？', [{ label: 'やめる', fn: render }, { label: '置き換える', cls: 'main', fn: go }]);
				} else {
					go();
				}
			} }, bases.map(function (b, i) {
				return h('option', { value: String(i), text: '[' + b.group + '] ' + b.name, selected: i === ed.from });
			}));
			elApp.appendChild(h('label', { class: 'f', for: 'base', text: 'はじめの作戦（コピーして始めます）' }));
			elApp.appendChild(sel);
		}

		elApp.appendChild(h('label', { class: 'f', for: 'name' }, ['名前 ', h('small', { text: '（受付で「チーム名指示書名前」と話すので、話して言える名前に。31バイト＝日本語でほぼ10文字まで）' })]));
		var inName = h('input', { type: 'text', id: 'name', value: ed.name, autocomplete: 'off', oninput: function () {
			ed.name = inName.value;
			ed.nameFromBase = false;
			ed.dirty = true;
			cntName.textContent = '名前 ' + bytes(ed.name) + '/' + MAX_NAME_BYTES + ' バイト';
			cntName.className = 'count' + (bytes(ed.name) > MAX_NAME_BYTES ? ' over' : '');
		} });
		elApp.appendChild(inName);
		var cntName = countEl(ed.name, MAX_NAME_BYTES, '名前');
		elApp.appendChild(cntName);

		elApp.appendChild(h('label', { class: 'f', for: 'desc' }, ['説明 ', h('small', { text: '（任意）' })]));
		var inDesc = h('textarea', { id: 'desc', rows: '2', oninput: function () {
			ed.desc = inDesc.value;
			ed.descFromBase = false;
			ed.dirty = true;
			cntDesc.textContent = '説明 ' + bytes(ed.desc) + '/' + MAX_DESC_BYTES + ' バイト';
			cntDesc.className = 'count' + (bytes(ed.desc) > MAX_DESC_BYTES ? ' over' : '');
		} });
		inDesc.value = ed.desc;
		elApp.appendChild(inDesc);
		var cntDesc = countEl(ed.desc, MAX_DESC_BYTES, '説明');
		elApp.appendChild(cntDesc);

		var chk = h('input', { type: 'checkbox', id: 'public', onchange: function () { ed.public = chk.checked; ed.dirty = true; } });
		chk.checked = !!ed.public;
		elApp.appendChild(h('label', { class: 'check', for: 'public' }, [chk, h('span', { text: '公開する（ほかの人が一覧で見て、コピーして使えます。名前は出ません）' })]));

		/* 作戦表：かんたん / JSON */
		elApp.appendChild(h('div', { class: 'sec' }, [h('h2', { text: '作戦表の中身' })]));
		elApp.appendChild(h('div', { class: 'modes' }, [
			h('button', { type: 'button', id: 'mode-simple', class: ed.mode === 'simple' ? 'on' : '', text: 'かんたん（フォーム）', onclick: function () { switchMode('simple'); } }),
			h('button', { type: 'button', id: 'mode-json', class: ed.mode === 'json' ? 'on' : '', text: 'JSONで直接編集（上級者）', onclick: function () { switchMode('json'); } })
		]));
		if (ed.mode === 'json') {
			renderJson();
		} else {
			renderSimple();
		}

		elApp.appendChild(h('div', { class: 'savebar' }, [
			h('button', { type: 'button', class: 'b main', id: 'save', text: '保存する', onclick: save }),
			h('button', { type: 'button', class: 'b', text: 'やめる', onclick: backToList })
		]));
	}

	function backToList() {
		var go = function () {
			S.ed = null;
			S.view = 'mine';
			setMsg();
			render();
			loadMine().then(render);
		};
		if (S.ed && S.ed.dirty) {
			ask('保存していない変更があります。やめてよろしいですか？', [{ label: '編集にもどる' }, { label: 'やめる', cls: 'danger', fn: go }]);
		} else {
			go();
		}
	}

	/* ---- かんたん／JSON の切り替え ---- */
	function switchMode(mode) {
		var ed = S.ed;
		if (ed.mode === mode) {
			return;
		}
		if (mode === 'json') {
			ed.json = JSON.stringify(ed.tactic, null, 2);
			ed.mode = 'json';
			setMsg();
		} else if (!syncFromJson(false)) {
			render();
			return;
		}
		render();
	}
	/* JSON の欄を読んで ed.tactic に入れる。読めなければメッセージを出して false */
	function syncFromJson(bQuiet, bKeepMode) {
		var ed = S.ed, t;
		try {
			t = JSON.parse(ed.json);
		} catch (e) {
			if (!bQuiet) {
				setMsg('ng', 'JSON として読めません：' + e.message);
			}
			return false;
		}
		if (!t || typeof t !== 'object' || Array.isArray(t)) {
			if (!bQuiet) {
				setMsg('ng', '作戦表は { "roles": [...], "params": {...}, "rules": [...] } の形で書いてください。');
			}
			return false;
		}
		if (t.tactic && typeof t.tactic === 'object' && !t.rules) {
			t = t.tactic;
		}
		ed.tactic = normalizeTactic(t);
		if (!bKeepMode) {
			ed.mode = 'simple';
		}
		setMsg();
		return true;
	}
	/* フォームで扱える形に整える（do の文字列は {act} に） */
	function normalizeTactic(t) {
		var o = stripMeta(t);
		o.roles = Array.isArray(o.roles) ? o.roles : [];
		o.params = o.params && typeof o.params === 'object' && !Array.isArray(o.params) ? o.params : {};
		o.rules = Array.isArray(o.rules) ? o.rules : [];
		o.rules.forEach(function (r) {
			r.name = typeof r.name === 'string' ? r.name : '';
			r.when = Array.isArray(r.when) ? r.when : [];
			r.do = Array.isArray(r.do) ? r.do : [];
			r.do = r.do.map(function (a) {
				return typeof a === 'string' ? { act: a } : a;
			});
		});
		return o;
	}

	/* ---- JSON の欄 ---- */
	function renderJson() {
		var ed = S.ed;
		elApp.appendChild(h('p', { class: 'hint', text: 'roles（役割。選手1・2・3の順）・params（持ち場の数）・rules（ルール。上から順に見て、最初に当てはまったものを採ります）を書きます。書き方は docs/soccer.md の「作戦の表の書き方」と同じです。' }));
		var ta = h('textarea', { class: 'json', id: 'json', spellcheck: 'false', autocapitalize: 'off', autocorrect: 'off', oninput: function () { ed.json = ta.value; ed.dirty = true; } });
		ta.value = ed.json;
		elApp.appendChild(ta);
	}

	/* ---- かんたん（フォーム） ---- */
	function paramNames(t) {
		var seen = {}, list = [];
		Object.keys(t.params || {}).forEach(function (k) {
			var n = k.replace(/(GX|GY|X|Y|Face|Dir|Ahead|Off|Max|Slack)$/, '');
			if (n && !seen[n]) {
				seen[n] = true;
				list.push(n);
			}
		});
		return list;
	}

	function renderSimple() {
		var ed = S.ed, t = ed.tactic;
		var dl = h('datalist', { id: 'param-names' }, paramNames(t).map(function (n) { return h('option', { value: n }); }));
		elApp.appendChild(dl);

		/* 役割 */
		elApp.appendChild(h('p', { class: 'hint', text: '選手は役割の並びの順（1人目・2人目・3人目）に、ルールの「行動」が割り当てられます。役割を変えたい時は「JSONで直接編集」へ。' }));
		elApp.appendChild(h('div', { class: 'chips' }, t.roles.map(function (r, i) {
			return h('span', { text: (i + 1) + '人目：' + r });
		})));

		/* 持ち場 */
		var pbox = h('div', { class: 'sec' }, [h('h2', { text: '持ち場・数値（params）' }),
			h('p', { class: 'hint', text: '行動の「持ち場の名前」で使います（例：名前 chaserX と chaserY が「chaser」の持ち場）。' })]);
		Object.keys(t.params).forEach(function (k) {
			var inK = h('input', { type: 'text', value: k, autocomplete: 'off', 'aria-label': '名前' });
			var inV = h('input', { type: 'number', value: String(t.params[k]), 'aria-label': '値' });
			var cur = k;
			inK.addEventListener('change', function () {
				var nk = inK.value.trim();
				if (!nk || (nk !== cur && Object.prototype.hasOwnProperty.call(t.params, nk))) {
					inK.value = cur;
					return;
				}
				var o = {};
				Object.keys(t.params).forEach(function (kk) {
					o[kk === cur ? nk : kk] = t.params[kk];
				});
				t.params = o;
				cur = nk;
				ed.dirty = true;
				refreshDatalist();
			});
			inV.addEventListener('input', function () {
				t.params[cur] = inV.value === '' ? 0 : Number(inV.value);
				ed.dirty = true;
			});
			pbox.appendChild(h('div', { class: 'paramrow' }, [inK, inV,
				h('button', { type: 'button', class: 'b small danger', text: '削除', onclick: function () {
					delete t.params[cur];
					ed.dirty = true;
					render();
				} })]));
		});
		pbox.appendChild(h('button', { type: 'button', class: 'b small', text: '＋ 数値を足す', onclick: function () {
			var n = 'spot', i = 1;
			while (Object.prototype.hasOwnProperty.call(t.params, n + 'X')) {
				i++;
				n = 'spot' + i;
			}
			t.params[n + 'X'] = 4;
			t.params[n + 'Y'] = 65;
			ed.dirty = true;
			render();
		} }));
		elApp.appendChild(pbox);

		/* ルール */
		var rbox = h('div', { class: 'sec' }, [h('h2', { text: 'ルール（' + t.rules.length + '/' + MAX_RULES + '）' }),
			h('p', { class: 'hint', text: '上から順に「条件」を見て、すべて当てはまった最初のルールの「行動」を採ります。条件が空のルールは常に当てはまるので、最後に置きます。' })]);
		t.rules.forEach(function (r, i) {
			rbox.appendChild(ruleEl(t, r, i));
		});
		rbox.appendChild(h('button', { type: 'button', class: 'b', id: 'add-rule', text: '＋ ルールを足す', disabled: t.rules.length >= MAX_RULES, onclick: function () {
			t.rules.push({ name: '新しいルール', when: [], do: t.roles.map(function () { return { act: 'wait' }; }) });
			ed.dirty = true;
			render();
		} }));
		elApp.appendChild(rbox);
	}
	function refreshDatalist() {
		var dl = document.getElementById('param-names');
		if (!dl) {
			return;
		}
		dl.textContent = '';
		paramNames(S.ed.tactic).forEach(function (n) {
			dl.appendChild(h('option', { value: n }));
		});
	}

	function moveRule(t, i, d) {
		var j = i + d;
		if (j < 0 || j >= t.rules.length) {
			return;
		}
		var x = t.rules[i];
		t.rules[i] = t.rules[j];
		t.rules[j] = x;
		S.ed.dirty = true;
		render();
	}

	function ruleEl(t, r, i) {
		var ed = S.ed;
		var inName = h('input', { type: 'text', value: r.name, placeholder: 'ルールの名前', 'aria-label': 'ルールの名前', autocomplete: 'off', oninput: function () { r.name = inName.value; ed.dirty = true; } });
		var box = h('div', { class: 'rule' }, [
			h('div', { class: 'rule-head' }, [
				h('span', { class: 'no', text: (i + 1) + '.' }), inName,
				h('button', { type: 'button', class: 'b small', text: '↑', title: '上へ', disabled: i === 0, onclick: function () { moveRule(t, i, -1); } }),
				h('button', { type: 'button', class: 'b small', text: '↓', title: '下へ', disabled: i === t.rules.length - 1, onclick: function () { moveRule(t, i, 1); } }),
				h('button', { type: 'button', class: 'b small danger', text: '削除', onclick: function () {
					t.rules.splice(i, 1);
					ed.dirty = true;
					render();
				} })
			])
		]);
		/* 条件 */
		box.appendChild(h('div', { class: 'hint', text: r.when.length ? '条件（すべて当てはまる時）' : '条件なし（いつでも当てはまる）' }));
		r.when.forEach(function (c, ci) {
			box.appendChild(whenEl(t, r, c, ci));
		});
		box.appendChild(h('button', { type: 'button', class: 'b small', text: '＋ 条件を足す', disabled: r.when.length >= MAX_WHEN, onclick: function () {
			r.when.push({ type: 'ballOwn' });
			ed.dirty = true;
			render();
		} }));
		/* 行動 */
		box.appendChild(h('div', { class: 'hint', style: 'margin-top:8px', text: '行動（役割ごと）' }));
		for (var k = 0; k < Math.max(t.roles.length, r.do.length); k++) {
			box.appendChild(doEl(t, r, k));
		}
		return box;
	}

	function whenEl(t, r, c, ci) {
		var ed = S.ed;
		var def = findDef(CONDS, c.type);
		var typeSel = h('select', { 'aria-label': '条件' }, CONDS.map(function (d) {
			return h('option', { value: d.id, text: d.label, selected: d.id === c.type });
		}));
		if (!def) {
			typeSel.insertBefore(h('option', { value: c.type, text: '（不明）' + c.type, selected: true }), typeSel.firstChild);
		}
		typeSel.addEventListener('change', function () {
			c.type = typeSel.value;
			var d = findDef(CONDS, c.type) || {};
			if (!d.role) { delete c.role; } else if (!c.role) { c.role = t.roles[0] || ''; }
			if (!d.param) { delete c.param; }
			if (!d.value && d.value !== 0) { delete c.value; }
			if (d.value === 2 && typeof c.value !== 'number') { c.value = 60; }
			ed.dirty = true;
			render();
		});
		var line = h('div', { class: 'line' }, [h('span', { class: 'tag', text: '条件' + (ci + 1) }), typeSel]);
		if (def && def.role) {
			var roleSel = h('select', { 'aria-label': '役割' }, t.roles.map(function (ro) {
				return h('option', { value: ro, text: ro, selected: ro === c.role });
			}));
			if (c.role && t.roles.indexOf(c.role) < 0) {
				roleSel.insertBefore(h('option', { value: c.role, text: c.role, selected: true }), roleSel.firstChild);
			}
			if (!c.role) {
				c.role = t.roles[0] || '';
			}
			roleSel.addEventListener('change', function () { c.role = roleSel.value; ed.dirty = true; });
			line.appendChild(roleSel);
		}
		if (def && def.param) {
			var inP = h('input', { type: 'text', value: c.param || '', list: 'param-names', placeholder: '持ち場の名前', 'aria-label': '持ち場の名前', autocomplete: 'off', oninput: function () { c.param = inP.value; ed.dirty = true; } });
			line.appendChild(inP);
		}
		if (def && def.value) {
			var inV = h('input', { type: 'number', class: 'num', value: c.value == null ? '' : String(c.value), placeholder: def.value === 1 ? '省略' : '数', title: def.vlabel, 'aria-label': def.vlabel, oninput: function () {
				if (inV.value === '') { delete c.value; } else { c.value = Number(inV.value); }
				ed.dirty = true;
			} });
			line.appendChild(inV);
			line.appendChild(h('span', { class: 'hint', text: def.vlabel }));
		}
		var chk = h('input', { type: 'checkbox', onchange: function () {
			if (chk.checked) { c.not = true; } else { delete c.not; }
			ed.dirty = true;
		} });
		chk.checked = !!c.not;
		line.appendChild(h('label', { class: 'not' }, [chk, ' ではない時']));
		line.appendChild(h('button', { type: 'button', class: 'b small danger', text: '削除', onclick: function () {
			r.when.splice(ci, 1);
			ed.dirty = true;
			render();
		} }));
		return line;
	}

	function doEl(t, r, k) {
		var ed = S.ed;
		var role = t.roles[k] || '（役割なし）';
		var a = r.do[k];
		if (!a) {
			a = r.do[k] = { act: 'wait' };
		}
		var def = findDef(ACTS, a.act);
		var sel = h('select', { 'aria-label': role + 'の行動' }, ACTS.map(function (d) {
			return h('option', { value: d.id, text: d.label, selected: d.id === a.act });
		}));
		if (!def) {
			sel.insertBefore(h('option', { value: a.act, text: '（不明）' + a.act, selected: true }), sel.firstChild);
		}
		sel.addEventListener('change', function () {
			a.act = sel.value;
			var d = findDef(ACTS, a.act) || {};
			if (!d.param) {
				delete a.param;			/* 持ち場が要る行動は、名前を入れてもらう（空のまま保存すると、サーバーが理由を返す） */
			}
			ed.dirty = true;
			render();
		});
		var line = h('div', { class: 'line' }, [h('span', { class: 'tag', text: (k + 1) + '人目 ' + role }), sel]);
		if (def && def.param) {
			var inP = h('input', { type: 'text', value: a.param || '', list: 'param-names', placeholder: def.param === 2 ? '持ち場の名前（必須）' : '持ち場の名前（省略可）', 'aria-label': '持ち場の名前', autocomplete: 'off', oninput: function () {
				if (inP.value === '') { delete a.param; } else { a.param = inP.value; }
				ed.dirty = true;
			} });
			line.appendChild(inP);
		}
		return line;
	}

	/* ====================================================================== */
	/* 保存																	 */
	/* ====================================================================== */
	function save() {
		var ed = S.ed;
		if (S.busy) {
			return;
		}
		/* JSON で編集中は、保存に失敗してもそのまま JSON の欄に居る（打った文字は変えない） */
		if (ed.mode === 'json' && !syncFromJson(false, true)) {
			render();
			return;
		}
		if (ed.mode === 'simple' && !ed.tactic) {
			return;
		}
		var tactic = clone(ed.tactic);
		var body = { name: ed.name, desc: ed.desc, public: !!ed.public, tactic: tactic };
		if (ed.id != null) {
			body.id = ed.id;
		}
		S.busy = true;
		api(ed.id == null ? 'create' : 'update', body).then(function (r) {
			S.busy = false;
			if (r.status === 200 && r.data.ok) {
				var sh = r.data.sheet || {};
				S.ed = null;
				S.view = 'mine';
				setMsg('ok', '「' + (sh.name || body.name) + '」を保存しました。');
				render();
				return loadMine().then(render);
			}
			/* 検証の結果（理由つき 400 など）はそのまま出す。編集の中身は残す */
			setMsg('ng', errText(r, '保存できませんでした'));
			render();
			window.scrollTo(0, 0);
		});
	}

	/* ====================================================================== */
	/* 起動																	 */
	/* ====================================================================== */
	if (bPopup) {
		document.body.classList.add('popup');
	}
	document.getElementById('close').addEventListener('click', closePage);
	document.addEventListener('keydown', function (ev) {
		if (ev.key === 'Escape' && !document.getElementById('modal').classList.contains('on')) {
			closePage();
		}
	});
	/* テスト・確認用の入口 */
	window.sboSoccerSheetUi = { state: S };

	render();
	if (token()) {
		loadMine().then(render);
	}
})();
