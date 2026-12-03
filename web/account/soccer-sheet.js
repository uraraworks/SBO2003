/* ========================================================================= */
/* soccer-sheet.js															 */
/* サッカーの指示書の登録ページ（soccer-sheet.html）の動き					 */
/* ========================================================================= */
/*
 * 画面：
 *   ・「自分の指示書」…一覧（名前・説明・公開/非公開・更新日。件数/上限）・新しく作る・編集・削除（確認つき）
 *   ・「みんなの公開指示書」…ほかの人の公開された一覧と「コピーして自分の指示書にする」
 *   ・編集…名前・説明・公開・作戦表の中身。作戦表は「かんたん」（ルールを 1 行ずつのフォームで足す・並べ替える・消す）と
 *     「JSON で直接編集」（上級者）と「スクリプトで書く」（日本語に近い簡易テキスト。docs/soccer-script.md）の 3 つの編集方法を行き来できる。
 *     新しく作る時は、基本の作戦（既定の 2 種＋サンプル）からコピーして始める
 *     基本の作戦は作戦表とコメントつきスクリプトの両方を持つ（web/account/soccer-sheet-base.js。tools/soccer/make-sheet-bases.py が docs の JSON と docs/soccer-default-scripts.md から作る）
 *   ・「スクリプトで書く」…「AIに頼む用の文章をコピー」（依頼文は docs から作る。サーバーでは AI を使わない）で、自分の AI に書かせたスクリプトを貼り付けて保存できる。保存・「変換して確かめる」で、書き間違いは
 *     行番号・文字・理由・ヒントを行ごとに出す。「作戦表から書き出す」で、いまのフォーム／JSON の中身をスクリプトにする。
 *     スクリプトで保存したものは元の文章を残し（直す時に戻る）、フォーム／JSON で保存し直すとスクリプトは書き出し直しになる。
 *     変換・書き出しは API（check・export・create/update の script）がサーバー（C 側）でする
 *   ・スクリプトの編集画面の下に「書き方リファレンス」（折りたたみ・検索・押すと例を入力欄のカーソル位置へ入れる。soccer-sheet-ref.js。中身は docs から tools/soccer/make-sheet-ref.py が作る soccer-sheet-ref-data.js）
 *   ・「この指示書で試す」（編集画面）・「試す」（一覧）・「試合で試すページ」…試せるページ（soccer-sim.html。docs/soccer.md「試せるページ」）へ移る。
 *     編集の途中の中身は sessionStorage に控えて渡し（保存前でも試せる）、試せるページの「編集にもどる」（?resume=1）で編集の続きに戻る
 * 一覧の画面（renderMine）は「作ったスクリプトの管理」に絞ってある：試し場（/soccer-lab。ログイン不要。soccer-sim.js の試し場モード）へのリンク・
 *   スクリプトの貼り付け保存（書式エラーは行つき）・各指示書の「試し場で開く」（スクリプトを sessionStorage/localStorage の sbo_soccer_lab_prefill で渡す）・
 *   「元のスクリプトをコピー」・公開／非公開の切り替え・コピー（複製）・削除。フォーム・JSON・スクリプトの編集画面と「この指示書で試す」（アカウント版の sim）は、
 *   折りたたみの「くわしい編集」（一覧の上のまとまりと、各指示書の中）にまとめてある（機能はそのまま）
 *   名前の呼び方は試し場と同じ：作戦＝選手の動き方の決まり／スクリプト＝作戦を文字で書いたもの／指示書＝ここに保存した作戦。「書き間違いチェック」（旧：書式を確かめる）・「スクリプトをコピー」・「複製する」。
 *   試し場の④［登録ページに保存する］からは、sessionStorage/localStorage の sbo_soccer_sheet_prefill（{script, name, at}。2 分以内）で来て、貼り付け欄に入れて名前の欄へ移る（ログインの記憶が無い時は受け取らない）
 * 保存時は API（/api/soccer/sheets/*）の検証結果（400 の message）をそのまま出す。
 * 本人確認は localStorage の sbo_device_token（ゲームにログインした時にサーバーが渡す端末トークン）。
 * ゲームの中のポップアップ（?popup=1。iframe）では、閉じるボタン・Esc で親（sbocli.html）に閉じてもらう。
 *   ポップアップの時だけ「別タブで開く」も出す（同じページを popup 無しで別タブに開く。編集中・スマホの時は確認を出す）。
 * URL 直（/soccer-sheet）でも、ゲームにログインしたことがある端末ならそのまま使える（ドット絵工房と同じく端末トークンを見る）。
 *   トークンが無い・無効（401）の時は、ゲームに入ってログインしてから開く案内（「ゲームを開く」）を出す。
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
		{ id: 'pushFailed', label: '直前の押しが失敗した', value: 1, vlabel: '何秒動かないと失敗か（省くと3）' },
		{ id: 'ballNear', label: 'ボールが自分の隣にある（選手ごと）', value: 1, vlabel: '0=どの隣でも 1=上 2=下 3=左 4=右 5=前 6=後ろ（省くとどの隣でも）' },
		{ id: 'myPushFailed', label: '自分の押しが失敗した（選手ごと）', value: 1, vlabel: '押してから何ミリ秒以内か（100〜3000。省くと800）' }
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
		{ id: 'waitAt', label: '先読み待ち（隣に来たら押す）', param: 2 },
		{ id: 'approachPush', label: '隣へ寄って押す', param: 1 }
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
		ed: null,				/* 編集中 {id|null, name, desc, public, tactic, mode:'simple'|'json'|'script', json, script, scriptKey, scriptErr, from} */
		busy: false,
		authNg: false,			/* 一覧を読んだら 401（端末トークンが無効）だった */
		paste: { name: '', script: '', public: false, err: null, msg: null },		/* 一覧の「スクリプトを貼り付けて保存」の入力 */
		fallback: null,			/* クリップボードに入れられなかった時に見せる文章 {title, text} */
		detailOpen: false		/* 「くわしい編集」のまとまりを開いているか（描き直しても保つ） */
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

	/* ログインできていない時の案内（ドット絵工房と同じ。ゲームのポップアップの中ではゲームが後ろにあるので、リンクは出さない） */
	function loginGuide(text) {
		var kids = [h('div', { class: 'msg ng', text: text })];
		if (!bPopup) {
			kids.push(h('div', { class: 'row' }, [h('a', { class: 'b main', href: '/', text: 'ゲームを開く' })]));
		}
		/* ログインしなくても使える試し場へ（行き止まりにしない） */
		kids.push(h('p', { class: 'hint', id: 'lab-guest' }, ['ログインしなくても、', h('a', { id: 'lab-guest-link', href: 'soccer-lab' + (bPopup ? '?popup=1' : ''), text: '作戦の試し場' }), 'で作って試せます（保存はされません）。']));
		return h('div', { id: 'login-guide' }, kids);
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
		if (S.ed) {
			notes.push('編集中の内容は、別タブには引き継がれません（今の画面にだけ残ります）。');
		}
		var pad = isPadLike();
		if (pad) {
			notes.push('別タブで開くと、ゲームが切断されることがあります。');
		}
		var go = function () {
			var w = null;
			try { w = window.open(location.pathname, '_blank'); } catch (e) { w = null; }
			if (!w) {
				setMsg('ng', '別タブを開けませんでした。ブラウザのポップアップのブロックを確かめてください。');
				render();
				return;
			}
			if (!pad) {
				closePage();		/* パソコンでは、別タブへ移ったのでポップアップは閉じる */
			}
		};
		if (!notes.length) {
			go();
			return;
		}
		ask(notes.join('\n') + '\nこのまま別タブで開きますか？', [
			{ label: '別タブで開く', cls: 'main', fn: go },
			{ label: 'やめる' }
		]);
	}

	/* ====================================================================== */
	/* 試せるページ（soccer-sim.html）へ											 */
	/* ====================================================================== */
	var DRAFT_KEY = 'sbo_soccer_sheet_draft';			/* 試しに行く間の編集の控え（sessionStorage。戻ってきたら編集の続きから） */
	var PREFILL_KEY = 'sbo_soccer_sim_prefill';			/* 試せるページへ渡す作戦（{side, kind:'mine'|'script', id|script,name}） */
	function ssSet(k, v) {
		try { window.sessionStorage.setItem(k, v); } catch (e) { /* 使えなくても、試せるページで選び直せる */ }
	}
	function ssGet(k) {
		try { return window.sessionStorage.getItem(k); } catch (e) { return null; }
	}
	function ssDel(k) {
		try { window.sessionStorage.removeItem(k); } catch (e) { /* なし */ }
	}
	/* 試せるページへ移る（ゲームの中のポップアップなら、同じ枠の中で切り替える）。prefill は左チームに入れる作戦（省くと何も入れない） */
	function openSim(prefill, bFromEdit) {
		if (prefill) {
			ssSet(PREFILL_KEY, JSON.stringify(prefill));
		} else {
			ssDel(PREFILL_KEY);
		}
		var q = [];
		if (bPopup) {
			q.push('popup=1');
		}
		if (bFromEdit) {
			q.push('from=edit');
		}
		location.href = 'soccer-sim.html' + (q.length ? '?' + q.join('&') : '');
	}
	/* 試し場（soccer-lab。ログイン不要）へ移る。script を渡す（省くと何も渡さない）。ブラウザ内の受け渡し：同じタブへは sessionStorage、別タブに開かれた時のために localStorage にも 2 分だけ置く */
	var LAB_PREFILL_KEY = 'sbo_soccer_lab_prefill';
	function openLab(script, name) {
		if (typeof script === 'string' && script) {
			var raw = JSON.stringify({ script: script, name: name || '', at: Date.now() });
			ssSet(LAB_PREFILL_KEY, raw);
			try { window.localStorage.setItem(LAB_PREFILL_KEY, raw); } catch (e) { /* sessionStorage だけで足りる */ }
		}
		location.href = 'soccer-lab' + (bPopup ? '?popup=1' : '');
	}
	/* 試し場の④［登録ページに保存する］から渡されたスクリプトを、貼り付け欄に入れる（2 分以内。ログインの記憶が無い時は受け取らず、試し場の控えに残す） */
	var SHEET_PREFILL_KEY = 'sbo_soccer_sheet_prefill';
	function acceptLabScript() {
		if (!token()) {
			return;
		}
		var raw = ssGet(SHEET_PREFILL_KEY), o = null;
		if (!raw) {
			raw = lsGet(SHEET_PREFILL_KEY);
		}
		ssDel(SHEET_PREFILL_KEY);
		try { window.localStorage.removeItem(SHEET_PREFILL_KEY); } catch (e) { /* なし */ }
		if (!raw) {
			return;
		}
		try { o = JSON.parse(raw); } catch (e2) { return; }
		if (!o || typeof o.script !== 'string' || !o.script || (o.at && Date.now() - o.at > 120000)) {
			return;
		}
		S.paste = { name: typeof o.name === 'string' ? o.name : '', script: o.script, public: false, err: null, msg: null };
		S.pasteFromLab = true;		/* 案内を出す（保存するまで） */
		S.pasteFocus = true;		/* 一覧を描いたら、貼り付け欄の名前へ移る（1 回だけ） */
	}
	/* 保存してある指示書のスクリプト（スクリプトで保存したものは元の文章。フォーム・JSON のものは作戦表から書き出す）を取る。{name, script} */
	function sheetScript(id) {
		return api('get', { id: id }).then(function (r) {
			if (r.status !== 200 || !r.data.sheet || !r.data.sheet.tactic) {
				throw new Error(errText(r, '読み込めませんでした'));
			}
			var sh = r.data.sheet;
			if (typeof sh.script === 'string') {
				return { name: sh.name, script: sh.script };
			}
			return api('export', { tactic: stripMeta(sh.tactic), meta: false }).then(function (r2) {
				if (r2.status === 200 && r2.data.ok && typeof r2.data.script === 'string') {
					return { name: sh.name, script: r2.data.script };
				}
				throw new Error(errText(r2, 'スクリプトに書き出せませんでした'));
			});
		});
	}
	function failMsg(e, def) {
		setMsg('ng', e && e.message ? e.message : def);
		render();
		window.scrollTo(0, 0);
	}
	function labOpenFrom(s) {
		if (S.busy) {
			return;
		}
		S.busy = true;
		sheetScript(s.id).then(function (o) {
			S.busy = false;
			openLab(o.script, o.name);
		}, function (e) {
			S.busy = false;
			failMsg(e, '試し場へ持っていけませんでした。');
		});
	}
	/* 元のスクリプトをクリップボードへ。できなければ、選んだ状態の文章を出す（スマホは長押しでコピー） */
	function copyScriptOf(s) {
		if (S.busy) {
			return;
		}
		S.busy = true;
		sheetScript(s.id).then(function (o) {
			S.busy = false;
			var showFallback = function () {
				S.fallback = { title: '「' + o.name + '」のスクリプト（コピーできなかったので、ここから全部選んでコピーしてください）', text: o.script };
				setMsg('ng', 'クリップボードに入れられませんでした。下の欄の文章をコピーしてください（スマホは長押し）。');
				render();
				var ta = document.getElementById('fallback-text');
				if (ta) {
					ta.focus();
					ta.select();
				}
			};
			if (navigator.clipboard && navigator.clipboard.writeText) {
				navigator.clipboard.writeText(o.script).then(function () {
					S.fallback = null;
					setMsg('ok', '「' + o.name + '」のスクリプトをコピーしました（' + o.script.length + ' 文字）。');
					render();
				}, showFallback);
			} else {
				showFallback();
			}
		}, function (e) {
			S.busy = false;
			failMsg(e, 'コピーできませんでした。');
		});
	}
	function togglePublic(s) {
		if (S.busy) {
			return;
		}
		S.busy = true;
		api('update', { id: s.id, public: !s.public }).then(function (r) {
			S.busy = false;
			if (r.status === 200 && r.data.ok) {
				setMsg('ok', '「' + s.name + '」を' + (s.public ? '非公開' : '公開') + 'にしました。');
			} else {
				setMsg('ng', errText(r, '公開の切り替えができませんでした'));
			}
			return loadMine();
		}).then(render);
	}
	/* 自分の指示書を複製して、名前に番号をつけた非公開の指示書にする */
	function duplicateSheet(s) {
		if (S.busy) {
			return;
		}
		S.busy = true;
		api('get', { id: s.id }).then(function (r) {
			if (r.status !== 200 || !r.data.sheet || !r.data.sheet.tactic) {
				throw new Error(errText(r, 'コピーできませんでした'));
			}
			var sh = r.data.sheet;
			return tryCreateCopy(sh.name, sh.desc || '', sh.tactic, 2, typeof sh.script === 'string' ? sh.script : null);
		}).then(function (name) {
			S.busy = false;
			setMsg('ok', '「' + name + '」として複製しました（複製は非公開です）。');
			return loadMine();
		}).then(render, function (e) {
			S.busy = false;
			failMsg(e, 'コピーできませんでした。');
		});
	}
	/* 編集中の指示書を試す：スクリプトの欄ならその文章、保存済みで変えていなければその指示書、それ以外（フォーム・JSON の途中）は作戦表をスクリプトに書き出して渡す */
	function tryInSim() {
		var ed = S.ed;
		if (!ed || S.busy) {
			return;
		}
		var go = function (prefill) {
			ssSet(DRAFT_KEY, JSON.stringify({ ed: ed }));
			openSim(prefill, true);
		};
		if (ed.mode === 'script') {
			go({ side: 'left', kind: 'script', script: ed.script || '', name: ed.name || '' });
			return;
		}
		if (ed.mode === 'json' && !syncFromJson(false, true)) {
			render();
			return;
		}
		if (ed.id != null && !ed.dirty) {
			go({ side: 'left', kind: 'mine', id: ed.id });
			return;
		}
		S.busy = true;
		api('export', { tactic: ed.tactic, meta: false }).then(function (r) {
			S.busy = false;
			if (r.status === 200 && r.data.ok && typeof r.data.script === 'string') {
				go({ side: 'left', kind: 'script', script: r.data.script, name: ed.name || '' });
			} else {
				setMsg('ng', errText(r, '試せませんでした'));
				render();
				window.scrollTo(0, 0);
			}
		});
	}
	/* 試せるページから「編集にもどる」で来た時：控えた編集の続きを開く */
	function resumeDraft() {
		var raw = ssGet(DRAFT_KEY);
		ssDel(DRAFT_KEY);
		if (!raw) {
			return false;
		}
		try {
			var d = JSON.parse(raw);
			if (d && d.ed && typeof d.ed === 'object' && d.ed.tactic) {
				S.ed = d.ed;
				S.view = 'edit';
				return true;
			}
		} catch (e) { /* 読めなければ一覧のまま */ }
		return false;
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
			if (r.status === 401) {
				S.authNg = true;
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
			elApp.appendChild(loginGuide('この端末にログインの記憶がありません。\nゲームに ID・パスワードでログインしてから、もう一度開いてください。'));
			return;
		}
		if (S.authNg) {
			elApp.appendChild(loginGuide('ログインの記憶が無効です。ゲームにログインし直してから、もう一度開いてください。'));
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
	/* 一覧の上の「スクリプトを貼り付けて保存」：AI や試し場で作ったスクリプトを貼って、書式を確かめて保存する */
	function pasteBox(bFull) {
		var pa = S.paste;
		var inName = h('input', { type: 'text', id: 'paste-name', value: pa.name, autocomplete: 'off', placeholder: '省くと、スクリプトの「作戦」の行の名前になります', oninput: function () { pa.name = inName.value; } });
		var ta = h('textarea', { id: 'paste-script', class: 'json', style: 'min-height:180px', spellcheck: 'false', autocapitalize: 'off', autocorrect: 'off', placeholder: '作戦 押し継ぎ改\n役割 追い手 受け手 守り\n\nルール 通常\n  いつでも\n    追い手 は 回り込んで押す', oninput: function () {
			pa.script = ta.value;
			cnt.textContent = 'スクリプト ' + bytes(pa.script) + '/' + SCRIPT_MAX_BYTES + ' バイト';
			cnt.className = 'count' + (bytes(pa.script) > SCRIPT_MAX_BYTES ? ' over' : '');
		} });
		ta.value = pa.script;
		var cnt = countEl(pa.script, SCRIPT_MAX_BYTES, 'スクリプト');
		var chk = h('input', { type: 'checkbox', id: 'paste-public', onchange: function () { pa.public = chk.checked; } });
		chk.checked = !!pa.public;
		return h('div', { class: 'sec', id: 'paste-box' }, [
			S.pasteFromLab ? h('p', { class: 'msg ok', id: 'paste-from-lab', text: '試し場で作ったスクリプトを持ってきました。名前を付けて「保存する」を押すと、あなたの指示書になります。' }) : null,
			h('p', { class: 'hint', text: '試し場やAIで作ったスクリプトを貼り付けます。「書き間違いチェック」で書き間違いを行番号つきで確かめられます（保存はされません）。保存すると、あなたの指示書になります。' }),
			h('label', { class: 'f', for: 'paste-name' }, ['名前 ', h('small', { text: '（受付で「チーム名指示書名前」と話すので、話して言える名前に。31バイト＝日本語でほぼ10文字まで）' })]),
			inName,
			h('label', { class: 'f', for: 'paste-script', text: 'スクリプト' }),
			ta,
			cnt,
			h('label', { class: 'check', for: 'paste-public' }, [chk, h('span', { text: '公開する（ほかの人が一覧で見て、コピーして使えます。名前は出ません）' })]),
			pa.msg ? h('div', { class: 'msg ' + pa.msg.kind, id: 'paste-msg', role: 'status', text: pa.msg.text }) : null,
			pa.err ? scriptErrorEl(pa.err, pa.script, 'paste-script', 'paste-err') : null,
			h('div', { class: 'row' }, [
				h('button', { type: 'button', class: 'b', id: 'paste-check', text: '書き間違いチェック', onclick: pasteCheck }),
				h('button', { type: 'button', class: 'b main', id: 'paste-save', text: '保存する', disabled: !bFull, onclick: pasteSave })
			])
		]);
	}
	function pasteResult(r, what) {
		var pa = S.paste, d = r.data || {};
		if (r.status === 400 && d.error === 'invalid' && typeof d.reason === 'string' && (d.line | 0) > 0) {
			pa.err = { line: d.line | 0, col: d.col | 0, reason: d.reason, hint: d.hint || '' };
			/* 同じ内容を 2 回出さない：上の帯は 1 行だけにして、行・理由・直し方は下の行つきの箱に 1 回だけ出す */
			pa.msg = { kind: 'ng', text: (what === '保存できませんでした' ? '保存できませんでした。' : '') + '下の書き間違いを直してください。' };
			return;
		}
		pa.err = null;
		pa.msg = { kind: 'ng', text: errText(r, what) };
	}
	function pasteCheck() {
		var pa = S.paste;
		if (S.busy) {
			return;
		}
		if (!pa.script.replace(/\s/g, '')) {
			pa.err = null;
			pa.msg = { kind: 'ng', text: 'スクリプトを貼り付けてください。' };
			render();
			return;
		}
		S.busy = true;
		api('check', { script: pa.script, name: pa.name || '仮' }).then(function (r) {
			S.busy = false;
			if (r.status === 200 && r.data.ok && r.data.tactic) {
				pa.err = null;
				pa.msg = { kind: 'ok', text: '書き間違いはありません（役割 ' + r.data.tactic.roles.length + ' 人・ルール ' + r.data.tactic.rules.length + ' 個）。「保存する」で保存できます。' };
			} else {
				pasteResult(r, '書き間違いチェックができませんでした');
			}
			render();
		});
	}
	function pasteSave() {
		var pa = S.paste;
		if (S.busy) {
			return;
		}
		if (!pa.script.replace(/\s/g, '')) {
			pa.err = null;
			pa.msg = { kind: 'ng', text: 'スクリプトを貼り付けてください。' };
			render();
			return;
		}
		S.busy = true;
		api('create', { name: pa.name, desc: '', public: !!pa.public, script: pa.script }).then(function (r) {
			S.busy = false;
			if (r.status === 200 && r.data.ok) {
				var sh = r.data.sheet || {};
				S.paste = { name: '', script: '', public: false, err: null, msg: null };
				S.pasteFromLab = false;
				S.pasteOpen = null;
				setMsg('ok', '「' + (sh.name || pa.name) + '」を保存しました。');
				render();
				return loadMine().then(render);
			}
			pasteResult(r, '保存できませんでした');
			render();
		});
	}

	function renderMine() {
		if (!S.mine) {
			elApp.appendChild(h('p', { class: 'empty', text: '読み込んでいます...' }));
			return;
		}
		var list = S.mine.sheets, nMax = S.mine.max, bFull = list.length >= nMax;
		elApp.appendChild(h('p', { class: 'lead', text: '作った指示書の管理です。試合中に受付の近くで「（チーム名）指示書（名前）」と話すと、そのチームの作戦になります。作戦を作って試すのは「作戦の試し場」で（ログイン不要。保存はされません）、できたスクリプトをここに貼って保存します。' }));
		elApp.appendChild(h('p', { class: 'hint', id: 'words', text: '作戦＝選手の動き方の決まり。スクリプト＝作戦を文字で書いたもの。指示書＝ここに保存した作戦。' }));
		elApp.appendChild(h('div', { class: 'row', style: 'margin:0 0 12px' }, [
			h('button', { type: 'button', class: 'b main', id: 'lab-open', text: '＋ 新しい作戦を試し場で作る', onclick: function () { openLab(null); } }),
			h('button', { type: 'button', class: 'b', id: 'paste-jump', text: 'スクリプトを貼って保存', onclick: function () {
				var f = document.getElementById('paste-fold');
				f.open = true;
				f.scrollIntoView({ block: 'start' });
				var n = document.getElementById('paste-name');
				if (n) { n.focus({ preventScroll: true }); }
			} })
		]));
		if (bFull) {
			elApp.appendChild(h('p', { class: 'hint', text: '指示書は ' + nMax + ' 件までです。新しく保存するには、いらないものを削除してください。' }));
		}
		elApp.appendChild(h('div', { class: 'sec' }, [h('h2', { text: '自分の指示書' })]));
		if (S.fallback) {
			var fb = h('textarea', { id: 'fallback-text', class: 'json', style: 'min-height:140px', spellcheck: 'false', readonly: true });
			fb.value = S.fallback.text;
			elApp.appendChild(h('div', { class: 'sec', id: 'fallback-box' }, [h('p', { class: 'hint', text: S.fallback.title }), fb]));
		}
		if (!list.length) {
			elApp.appendChild(h('p', { class: 'empty', text: 'まだ指示書がありません。下の「スクリプトを貼って保存」に貼り付けるか、［＋ 新しい作戦を試し場で作る］で作ってみましょう。' }));
		}
		list.forEach(function (s) {
			elApp.appendChild(h('div', { class: 'card', 'data-id': s.id }, [
				h('h3', {}, [s.name, h('span', { class: 'badge' + (s.public ? ' pub' : ''), text: s.public ? '公開' : '非公開' })]),
				s.desc ? h('p', { class: 'desc', text: s.desc }) : null,
				h('p', { class: 'meta', text: '更新 ' + dateText(s.updatedAt) }),
				h('p', { class: 'meta usage', text: '試合で使う：受付の近くで「あか指示書' + s.name + '」のように話します（あかの側のとき）。' }),
				h('div', { class: 'row' }, [
					h('button', { type: 'button', class: 'b lab-btn', text: '試し場で直す', title: 'この指示書のスクリプトを、ログイン不要の試し場へ持っていく（保存はされません）', onclick: function () { labOpenFrom(s); } }),
					h('button', { type: 'button', class: 'b copyscript-btn', text: 'スクリプトをコピー', onclick: function () { copyScriptOf(s); } }),
					h('button', { type: 'button', class: 'b public-btn', text: s.public ? '非公開にする' : '公開する', onclick: function () { togglePublic(s); } }),
					h('button', { type: 'button', class: 'b dup-btn', text: '複製する', title: 'この指示書を複製して、名前に番号をつけた非公開の指示書を作る', disabled: bFull, onclick: function () { duplicateSheet(s); } }),
					h('button', { type: 'button', class: 'b danger', text: '削除', onclick: function () { confirmDelete(s); } })
				]),
				h('details', { class: 'more' }, [
					h('summary', { text: 'くわしい編集' }),
					h('div', { class: 'row' }, [
						h('button', { type: 'button', class: 'b edit-btn', text: 'フォーム・JSON・スクリプトで直す', onclick: function () { startEdit(s.id); } }),
						h('button', { type: 'button', class: 'b try-btn', text: '試す', title: '試合で試すページ（自分の指示書で試すアカウント版）を、この指示書を入れて開く', onclick: function () { openSim({ side: 'left', kind: 'mine', id: s.id }, false); } })
					])
				])
			]));
		});
		/* 貼り付け欄は折りたたむ。0 件のとき・試し場から来たとき・入力や結果が残っているときは開いておく */
		var pa = S.paste;
		var bPasteOpen = S.pasteOpen != null ? S.pasteOpen : (!list.length || !!S.pasteFromLab || !!pa.err || !!pa.msg || pa.script !== '');
		var pf = h('details', { class: 'more', id: 'paste-fold' }, [h('summary', { text: 'スクリプトを貼って保存' }), pasteBox(!bFull)]);
		pf.open = bPasteOpen;
		pf.addEventListener('toggle', function () { S.pasteOpen = pf.open; });
		elApp.appendChild(pf);
		/* 上級者向け：ゼロからフォーム・JSON・スクリプトで作る、アカウント版の「試合で試す」 */
		var det = h('details', { class: 'more', id: 'detail-box' }, [
			h('summary', { text: '上級者向け：フォーム・JSON・スクリプトでゼロから作る' }),
			h('div', { class: 'row', style: 'margin:8px 0 0' }, [
				h('button', { type: 'button', class: 'b', id: 'new', text: '新しく作る', disabled: bFull, onclick: startNew }),
				h('button', { type: 'button', class: 'b', id: 'script-new', text: 'スクリプトで書く', disabled: bFull, onclick: startNewScript }),
				h('button', { type: 'button', class: 'b', id: 'sim-open', text: '試合で試す（自分の指示書で）', onclick: function () { openSim(null, false); } })
			])
		]);
		det.open = S.detailOpen;
		det.addEventListener('toggle', function () { S.detailOpen = det.open; });
		elApp.appendChild(det);
		if (S.pasteFocus) {
			S.pasteFocus = false;
			setTimeout(function () {
				var n = document.getElementById('paste-name');
				if (n) {
					n.scrollIntoView({ block: 'center' });
					n.focus({ preventScroll: true });
				}
			}, 0);
		}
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
	function tryCreateCopy(base, desc, tactic, n, script) {
		var name = n === 1 ? base : nameWithNumber(base, n);
		var body = { name: name, desc: desc, public: false };
		if (typeof script === 'string') {
			body.script = script;			/* スクリプトで保存したものは、元の文章のまま写す */
		} else {
			body.tactic = stripMeta(tactic);
		}
		return api('create', body).then(function (r) {
			if (r.status === 200 && r.data.ok) {
				return name;
			}
			if (r.status === 409 && r.data.error === 'duplicate_name' && n < 20) {
				return tryCreateCopy(base, desc, tactic, n + 1, script);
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
		S.ed = { id: null, name: '', desc: '', public: false, tactic: null, mode: 'simple', json: '', script: null, scriptKey: '', scriptErr: null, from: -1 };
		pickBase(0);
		S.view = 'edit';
		render();
	}
	/* スクリプトで書く：基本の作戦のコメントつきスクリプトから始める（貼り付けで全部置き換えられる） */
	function startNewScript() {
		setMsg();
		S.ed = { id: null, name: '', desc: '', public: false, tactic: null, mode: 'simple', json: '', script: null, scriptKey: '', scriptErr: null, from: -1 };
		pickBase(0);
		S.view = 'edit';
		enterScript(function () { render(); });		/* 基本の作戦のコメントつきスクリプトが入る（無ければ作戦表から書き出す） */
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
		/* スクリプトも、コメントつきの元の文章をそのまま入れる（作戦表を直すまでは、これが「スクリプトで書く」の初期テキスト） */
		if (typeof b.script === 'string') {
			S.ed.script = b.script;
			S.ed.scriptKey = tacticKey(S.ed.tactic);
			S.ed.scriptDirty = false;
			S.ed.scriptErr = null;
		} else {
			S.ed.script = null;
		}
	}
	function startEdit(id) {
		api('get', { id: id }).then(function (r) {
			if (r.status === 200 && r.data.sheet && r.data.sheet.tactic) {
				var sh = r.data.sheet;
				S.ed = { id: sh.id, name: sh.name, desc: sh.desc || '', public: !!sh.public, tactic: stripMeta(sh.tactic), mode: 'simple', json: '', script: null, scriptKey: '', scriptErr: null, from: -1 };
				S.ed.json = JSON.stringify(S.ed.tactic, null, 2);
				if (typeof sh.script === 'string') {
					/* スクリプトで保存したもの：直す時は元の文章に戻る */
					S.ed.mode = 'script';
					S.ed.script = sh.script;
					S.ed.scriptKey = tacticKey(S.ed.tactic);
				}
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
					if (ed.mode === 'script') {
						enterScript(function () { render(); });
					} else {
						render();
					}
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
			if (bases[ed.from] && bases[ed.from].lua) {
				/* 基本の作戦は本番では Lua の頭脳で動く。ここに読み込むのは、同じ動きのルール表（退避版） */
				elApp.appendChild(h('div', { class: 'count', id: 'base-lua-note', text: '基本の作戦は、本番では Lua の頭脳スクリプトで動いています。ここに読み込むのは、同じ動きのルール表（Lua が失敗した時の退避版）です。' }));
			}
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
			h('button', { type: 'button', id: 'mode-json', class: ed.mode === 'json' ? 'on' : '', text: 'JSONで直接編集（上級者）', onclick: function () { switchMode('json'); } }),
			h('button', { type: 'button', id: 'mode-script', class: ed.mode === 'script' ? 'on' : '', text: 'スクリプトで書く', onclick: function () { switchMode('script'); } })
		]));
		if (ed.mode === 'json') {
			renderJson();
		} else if (ed.mode === 'script') {
			renderScript();
		} else {
			renderSimple();
		}

		elApp.appendChild(h('div', { class: 'savebar' }, [
			h('button', { type: 'button', class: 'b main', id: 'save', text: '保存する', onclick: save }),
			h('button', { type: 'button', class: 'b', id: 'try', text: 'この指示書で試す', title: '保存しなくても、いまの中身で試合を試せます', onclick: tryInSim }),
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

	/* ---- かんたん／JSON／スクリプトの切り替え ---- */
	function tacticKey(t) {
		try {
			return JSON.stringify(t);
		} catch (e) {
			return '';
		}
	}
	function switchMode(mode) {
		var ed = S.ed;
		if (ed.mode === mode || S.busy) {
			return;
		}
		/* 今の編集方法の中身を、いったん作戦表（ed.tactic）にそろえる */
		if (ed.mode === 'json') {
			if (!syncFromJson(false, true)) {
				render();
				return;
			}
		}
		if (ed.mode === 'script') {
			convertScript(function (ok) {
				if (ok) {
					toMode(mode);
				} else {
					render();
					window.scrollTo(0, 0);
				}
			});
			return;
		}
		toMode(mode);
	}
	function toMode(mode) {
		var ed = S.ed;
		if (mode === 'json') {
			ed.json = JSON.stringify(ed.tactic, null, 2);
			ed.mode = 'json';
			setMsg();
			render();
		} else if (mode === 'script') {
			enterScript(function () { render(); });
		} else {
			ed.mode = 'simple';
			setMsg();
			render();
		}
	}
	/* スクリプトの欄に入る：作戦表が変わっていなければ前の文章のまま、変わっていれば作戦表から書き出す */
	function enterScript(done) {
		var ed = S.ed;
		if (ed.script != null && ed.scriptKey === tacticKey(ed.tactic)) {
			ed.mode = 'script';
			setMsg();
			done(true);
			return;
		}
		exportToScript(done);
	}
	/* 作戦表（フォーム／JSON の中身）をスクリプトに書き出して欄に入れる（名前・説明の欄は別にあるので、その行は書かない） */
	function exportToScript(done) {
		var ed = S.ed;
		S.busy = true;
		api('export', { tactic: ed.tactic, meta: false }).then(function (r) {
			S.busy = false;
			if (r.status === 200 && r.data.ok && typeof r.data.script === 'string') {
				ed.script = r.data.script;
				ed.scriptKey = tacticKey(ed.tactic);
				ed.scriptDirty = false;
				ed.scriptErr = null;
				ed.mode = 'script';
				setMsg();
				done(true);
			} else {
				setMsg('ng', errText(r, 'スクリプトに書き出せませんでした'));
				done(false);
			}
		});
	}
	/* スクリプトを作戦表に変換して確かめる（保存はしない）。通れば ed.tactic に入れて done(true)、だめなら行つきのエラーを出して done(false) */
	function convertScript(done) {
		var ed = S.ed;
		S.busy = true;
		/* 名前が空でもスクリプトの確かめはできるよう、仮の名前を渡す（保存の時は本物の名前を使う） */
		api('check', { script: ed.script || '', name: ed.name || '仮', desc: ed.desc }).then(function (r) {
			S.busy = false;
			if (r.status === 200 && r.data.ok && r.data.tactic) {
				ed.tactic = normalizeTactic(r.data.tactic);
				ed.json = JSON.stringify(ed.tactic, null, 2);
				ed.scriptKey = tacticKey(ed.tactic);
				ed.scriptDirty = false;
				ed.scriptErr = null;
				setMsg();
				done(true);
			} else {
				showScriptError(r);
				done(false);
			}
		});
	}
	/* 変換・保存の失敗を、スクリプトの欄の下の行表示にする（行・桁つきの 400 なら行ごとに。それ以外は上のメッセージ） */
	function showScriptError(r, what) {
		var d = r.data || {};
		if (r.status === 400 && d.error === 'invalid' && (typeof d.reason === 'string') && (d.line | 0) > 0) {
			S.ed.scriptErr = { line: d.line | 0, col: d.col | 0, reason: d.reason, hint: d.hint || '' };
		} else {
			S.ed.scriptErr = null;
		}
		setMsg('ng', errText(r, what || '変換できませんでした'));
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

	/* ---- スクリプトの欄 ---- */
	var SCRIPT_MAX_BYTES = 24 * 1024;
	/* 行番号 n（1 から）の行の文字列と、その行の先頭・終わりの位置（欄の中の文字の番号） */
	function scriptLine(text, n) {
		var lines = String(text).split('\n'), start = 0, i;
		for (i = 0; i < n - 1 && i < lines.length; i++) {
			start += lines[i].length + 1;
		}
		var line = lines[n - 1] == null ? '' : lines[n - 1].replace(/\r$/, '');
		return { text: line, start: start, end: start + line.length };
	}
	/* エラー 1 件の表示：何行目・何文字目・理由・ヒント・その行の文（問題の文字に印）。行をクリックすると欄でその行を選ぶ */
	function scriptErrorEl(err, text, taId, errId) {
		var kids = [];
		var where = err.line ? err.line + '行目' + (err.col ? ' ' + err.col + '文字目' : '') : 'スクリプト全体';
		kids.push(h('div', { class: 'where', text: where }));
		kids.push(h('div', { class: 'why', text: err.reason }));
		if (err.hint) {
			kids.push(h('div', { class: 'tip', text: '直し方：' + err.hint }));
		}
		if (err.line) {
			var L = scriptLine(text, err.line);
			var chars = Array.from(L.text);
			var col = err.col > 0 ? err.col - 1 : -1;
			var src = h('pre', { class: 'src' }, [h('span', { class: 'ln', text: String(err.line) })]);
			if (col >= 0 && col < chars.length) {
				src.appendChild(document.createTextNode(chars.slice(0, col).join('')));
				src.appendChild(h('mark', { text: chars[col] }));
				src.appendChild(document.createTextNode(chars.slice(col + 1).join('')));
			} else {
				src.appendChild(document.createTextNode(L.text));
				if (col >= chars.length) {
					src.appendChild(h('mark', { text: '　' }));
				}
			}
			kids.push(src);
			kids.push(h('button', { type: 'button', class: 'b small', id: 'script-goto', text: 'この行を選ぶ', onclick: function () {
				var ta = document.getElementById(taId || 'script');
				if (!ta) {
					return;
				}
				ta.focus();
				ta.setSelectionRange(L.start, L.end);
				/* 見える所へ（行の高さ × 行番号の目安） */
				var lh = parseFloat(window.getComputedStyle(ta).lineHeight) || 20;
				ta.scrollTop = Math.max(0, (err.line - 3) * lh);
			} }));
		}
		return h('div', { class: 'scripterr', id: errId || 'script-err', role: 'alert' }, kids);
	}
	function renderScript() {
		var ed = S.ed;
		elApp.appendChild(h('p', { class: 'hint', text: '日本語に近い書き方（スクリプト）で作戦を書きます。外のAIに書かせたものを貼り付けてもかまいません（下の「AIに頼む用の文章をコピー」で、AIに渡す依頼文が作れます）。貼り付けたら「変換して確かめる」で、書き間違いを行番号つきで確かめられます。保存すると作戦表に変換され、書き間違いは行番号つきで知らせます。' }));
		/* AIに頼む用の依頼文のコピー（soccer-sheet-ref.js。依頼文は docs から作った soccer-sheet-ref-data.js の aiPrompt） */
		if (window.sboSoccerAiPanel && window.SBO_SOCCER_REF && window.SBO_SOCCER_REF.aiPrompt) {
			elApp.appendChild(window.sboSoccerAiPanel());
		}
		elApp.appendChild(h('div', { class: 'row', style: 'margin:6px 0' }, [
			h('button', { type: 'button', class: 'b', id: 'script-check', text: '変換して確かめる', onclick: function () {
				if (S.busy) {
					return;
				}
				convertScript(function (ok) {
					if (ok) {
						setMsg('ok', '変換できました。（役割 ' + ed.tactic.roles.length + ' 人・ルール ' + ed.tactic.rules.length + ' 個）保存すると、この作戦表が使われます。');
					}
					render();
					window.scrollTo(0, 0);
				});
			} }),
			h('button', { type: 'button', class: 'b', id: 'script-export', text: '作戦表から書き出す', onclick: function () {
				if (S.busy) {
					return;
				}
				var go = function () {
					exportToScript(function () { render(); });
				};
				if (ed.scriptDirty) {
					ask('いまのスクリプトを、作戦表（かんたん・JSON の中身）から書き出した文章で置き換えます。よろしいですか？', [{ label: 'やめる' }, { label: '置き換える', cls: 'main', fn: go }]);
				} else {
					go();
				}
			} })
		]));
		var ta = h('textarea', { class: 'json', id: 'script', spellcheck: 'false', autocapitalize: 'off', autocorrect: 'off', placeholder: '役割 追い手 受け手 守り\n\n持ち場 追い手 距離 4 行 65\n\nルール 通常\n  いつでも\n    追い手 は 回り込んで押す', oninput: function () {
			ed.script = ta.value;
			ed.dirty = true;
			ed.scriptDirty = true;
			cnt.textContent = 'スクリプト ' + bytes(ed.script) + '/' + SCRIPT_MAX_BYTES + ' バイト';
			cnt.className = 'count' + (bytes(ed.script) > SCRIPT_MAX_BYTES ? ' over' : '');
		} });
		ta.value = ed.script || '';
		elApp.appendChild(ta);
		var cnt = countEl(ed.script || '', SCRIPT_MAX_BYTES, 'スクリプト');
		elApp.appendChild(cnt);
		if (ed.scriptErr) {
			elApp.appendChild(scriptErrorEl(ed.scriptErr, ed.script || ''));
		}
		/* 書き方リファレンス（折りたたみ・検索・押すと入力欄へ例を入れる。soccer-sheet-ref.js） */
		if (window.sboSoccerRefPanel) {
			elApp.appendChild(window.sboSoccerRefPanel(ta));
		}
	}

	/* ---- かんたん（フォーム） ---- */
	function paramNames(t) {
		var seen = {}, list = [];
		Object.keys(t.params || {}).forEach(function (k) {
			var n = k.replace(/(GX|GY|X|Y|Face|Dir|Ahead|Off|Max|Slack|Order)$/, '');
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
		var body = { name: ed.name, desc: ed.desc, public: !!ed.public };
		if (ed.mode === 'script') {
			body.script = ed.script || '';		/* 元の文章を送る（サーバーが変換・検証して、文章も残す） */
		} else {
			body.tactic = clone(ed.tactic);
		}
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
			/* 検証の結果（理由つき 400 など）はそのまま出す。編集の中身は残す（スクリプトの書き間違いは行ごとにも出す） */
			if (ed.mode === 'script') {
				showScriptError(r, '保存できませんでした');
			} else {
				setMsg('ng', errText(r, '保存できませんでした'));
			}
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
	document.getElementById('newtab').addEventListener('click', openNewTab);
	document.addEventListener('keydown', function (ev) {
		if (ev.key === 'Escape' && !document.getElementById('modal').classList.contains('on')) {
			closePage();
		}
	});
	/* テスト・確認用の入口 */
	window.sboSoccerSheetUi = { state: S };

	if (/[?&]resume=1(&|$)/.test(location.search)) {
		resumeDraft();
	} else {
		ssDel(DRAFT_KEY);
	}
	acceptLabScript();
	render();
	if (token()) {
		loadMine().then(render);
	}
})();
