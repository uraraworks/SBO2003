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
 *
 * 試し場のモード（URL が /soccer-lab か ?lab=1。body.lab）：ログイン不要。サーバーの /api/soccer/lab/*（保存なし。接続元ごとの回数・同時数と全体の同時上限あり）を使う。
 *   ・自分の作戦は編集欄（#lab-script）にスクリプトを書く（基本の作戦の元のスクリプトを読み込める・貼り付け可）。「書式チェック」は lab/check（エラーは行・桁つき）
 *   ・相手は右の欄（基本の作戦／スクリプトを貼る）。「試合を始める」は lab/run（include events・frames で記録つき）→ 結果サマリ（text と主要数字）と再生・行動ログ
 *   ・混み合い（503 busy）は retryAfterSec の目安を出して自動でやり直す（「今すぐ」「やめる」あり）。429 は理由と待ち時間を案内する（自動ではやり直さない）
 *   ・書きかけは localStorage（sbo_soccer_lab_draft）に自動で控え、開き直すと戻す（使えなくても動く）
 *   ・登録ページ（soccer-sheet）の「試し場で開く」からは sessionStorage/localStorage の sbo_soccer_lab_prefill（{script, name}）で渡してくる
 *   ・書き方リファレンスと「AIに頼む用の文章」は soccer-sheet-ref.js の部品を流用する
 *   ・画面の並び：①作戦を用意する（かんたんスタート〔編集欄が空の時だけ〕・編集欄・書き間違いチェック）→ ②試合で試す（対戦相手・試合を始める・くわしい設定）→
 *     ③結果を見る（点数→再生→主な数字→折りたたみ）→ ④次にやること（直してもう一度／AIに改善を頼む／登録ページに保存する）。
 *     アカウント版と共有する部品（#replay・#replay-more・#seed・#kind-1）は、試し場のモードの起動時に置き場所を移す（labMoveParts）
 *   ・書き間違いのエラーには［この行へ移動］（編集欄のその行を選ぶ）。編集欄が空のまま「試合を始める」を押すと、エラーにせず「先にお手本の作戦を読み込みますか？」と促し、読み込みの入口を強調する
 *   ・④の［登録ページに保存する］は、スクリプトを sessionStorage/localStorage の sbo_soccer_sheet_prefill（{script, name, at}。localStorage は 2 分だけ）で登録ページの貼り付け欄へ渡す
 *
 * 再生の位置：結果を読み込むと、入場・あいさつ・整列は飛ばして、最初に合図待ち（state 11）かプレイ（3）になる 0.5 秒前（startPos）から再生する。
 *   シークバー・経過時間は記録全体のまま。「入場から見る」ボタン・シークバーを左端へ・出来事の「試合を始めます」の行で、入場から見られる
 *
 * 選手の吹き出し：笛・「...」・喜び・悲しみは、ゲームの吹き出しの絵（soccer-sim-balloons.png。記録の events[].balloon の番号か、種類ごとの既定の番号）を選手の頭の上に描く。画像・番号が無い時は白い箱に文字。
 *
 * 再生の絵：マップ007のサッカー場は soccer-sim-court.png（実際のマップパーツで描いた絵）・選手は soccer-sim-chars.png（赤=キャラ画像 69・青=68。向き×歩き）。ボール（キャラ画像 22）・得点板（24。得点のコマ）は soccer-sim-objs.png。ゴールの網は手前の層 soccer-sim-court-front.png で、選手・ボールの上に重ねる（背景＜得点板・ボール・選手＜手前）。
 *   tools/soccer/make-soccer-court.py が作る。画像が読めない時・別のコートの時は、従来の色塗りの絵に戻る。表示するのはコートと外周の壁（床の外 1 マス）まで
 */
(function () {
	'use strict';

	var COLORS = ['#e5534b', '#4c8dff'];
	var TEAM_WORD = ['あか', 'あお'];
	var ACT_LABEL = {
		wait: '待つ', pushAround: '回り込んで押す', tap: 'ちょん押し', receive: '受け位置へ先回り', switchPush: '押し替える',
		waitReturn: '戻り球を待つ', hold: '持ち場に残る', cutBack: '折り返しを切る', sidePush: '横へ逃がす', stand: '立つ',
		pushDir: '向きを決めて押す', follow: 'ボールに付いていく', waitAt: '先読み待ち', approachPush: '隣へ寄って押す'
	};
	var STATE_LABEL = ['待機', '入場', 'あいさつ', 'プレイ', 'ゴール', '整列', '再開待ち', '終了', '退場', 'ボール戻し', '笛', '合図待ち', '終了後のボール戻し'];
	var SYSTEM_KINDS = { goal: 1, finish: 1, restart: 1, forced: 1, msg: 1 };
	var BUBBLE_MARK = { whistle: '♪', dots: '…', cheer: '！', sad: '；；' };
	var BUBBLE_MS = 2200;
	/* ゲームの吹き出しの絵（soccer-sim-balloons.png・soccer-sim-balloons.js。tools/soccer/make-soccer-balloons.py が efc01.png と吹き出し情報から作る）。
	   記録の events[].balloon（吹き出し番号）が無い古い記録は、種類ごとの既定の番号（設定 texts の既定値）で絵を選ぶ */
	var BALLOON_DEFAULT = { whistle: 19, dots: 75, cheer: 25, sad: 26 };
	var KIND_LABEL = { base: '基本の作戦', mine: '自分の指示書', public: 'みんなの公開指示書', script: 'スクリプトを貼る' };
	var LAB_KIND_LABEL = { base: 'お手本の作戦', script: '相手もスクリプトを貼る' };		/* 試し場の相手の欄の呼び方 */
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
	function ssSet(k, v) {
		try { window.sessionStorage.setItem(k, v); return true; } catch (e) { return false; }
	}
	function lsSet(k, v) {
		try { window.localStorage.setItem(k, v); return true; } catch (e) { return false; }
	}
	function lsDel(k) {
		try { window.localStorage.removeItem(k); } catch (e) { /* なし */ }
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
	var bLab = /\/soccer-lab\/?$/.test(location.pathname) || /[?&]lab=1(&|$)/.test(location.search);
	var LAB_DRAFT_KEY = 'sbo_soccer_lab_draft', LAB_PREV_KEY = 'sbo_soccer_lab_draft_prev', LAB_PREFILL_KEY = 'sbo_soccer_lab_prefill', SHEET_PREFILL_KEY = 'sbo_soccer_sheet_prefill';
	var LAB_SCRIPT_MAX = 24 * 1024;
	var LAB_BUSY_TRIES = 8;			/* 混み合いで自動やり直しする回数の上限 */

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
	function kindsOf() {
		return bLab ? ['base', 'script'] : KINDS;		/* 試し場では、アカウントの指示書（自分・公開）は使えない */
	}
	function fillKind(i) {
		var sel = $('kind-' + i);
		sel.textContent = '';
		kindsOf().forEach(function (k) {
			sel.appendChild(h('option', { value: k, text: (bLab && LAB_KIND_LABEL[k]) || KIND_LABEL[k] }));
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
		if (bLab && i === 0) {
			return { kind: 'script', item: '', script: $('lab-script').value, name: '' };
		}
		return { kind: S.side[i].kind, item: S.side[i].item, script: $('script-' + i).value, name: $('sname-' + i).value };
	}
	var LAB_EMPTY_TEXT = '自分の作戦が空です。① の「お手本から始める」で読み込むか、スクリプトを貼ってください。';
	/* API へ渡す形。選べない時は文（理由） */
	function sideRequest(i) {
		var s = getSide(i), word = i === 0 ? '左' : '右';
		if (bLab) {
			word = i === 0 ? '自分' : '相手';
		}
		if (s.kind === 'script') {
			if (!s.script.replace(/\s/g, '')) {
				return { error: bLab && i === 0 ? LAB_EMPTY_TEXT : word + (bLab ? 'の作戦' : 'チーム') + 'のスクリプトが空です。' };
			}
			var o = { kind: 'script', script: s.script };
			if (s.name.trim()) {
				o.name = s.name.trim();
			}
			return { req: o };
		}
		if (s.item === '') {
			return { error: word + (bLab ? 'の作戦' : 'チーム') + 'を選んでください。' };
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
		var hasScript = !bLab && [0, 1].some(function (i) { return S.side[i].kind === 'script' && $('script-' + i).value.trim() !== ''; });		/* 試し場は書きかけを端末に控えるので、別タブにも引き継がれる */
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
	function scriptErrorEl(d, text, prefix, id, gotoLab) {
		var kids = [];
		var where = d.line ? d.line + '行目' + (d.col ? ' ' + d.col + '文字目' : '') : 'スクリプト全体';
		kids.push(h('div', { class: 'where', text: (prefix != null ? prefix : (d.side === 'left' ? '左チーム：' : d.side === 'right' ? '右チーム：' : '')) + where }));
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
			if (gotoLab) {
				/* 試し場の編集欄のその行を選ぶ（登録ページの［この行を選ぶ］と同じ） */
				kids.push(h('button', { type: 'button', class: 'b small gotoline', text: 'この行へ移動', onclick: function () { labGotoLine(d.line); } }));
			}
		}
		return h('div', { class: 'scripterr', id: id || 'script-err', role: 'alert' }, kids);
	}
	function start() {
		if (S.busy) {
			return;
		}
		if (bLab) {
			startLab(0);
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

	/* 再生を始める位置：入場・あいさつ・整列は見せず、最初に「合図待ち（11）」か「プレイ（3）」になる少し前（0.5 秒前）から。見つからなければ頭から。
	   シークバー・経過時間は記録全体のまま（左端へ戻すと入場から見られる） */
	function startPos(rec) {
		var fr = rec.frames, fm = rec.frameMs || 250, i;
		for (i = 0; i < fr.length; i++) {
			if (fr[i][0] === 11 || fr[i][0] === 3) {
				return Math.max(0, i * fm - 500);
			}
		}
		return 0;
	}
	function loadRecord(rec) {
		S.rec = rec;
		S.startMs = startPos(rec);
		S.t = S.startMs;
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
			S.t = S.startMs || 0;		/* 「もう一度」は試合の始まりから（入場から見るには左端へ） */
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

	/* 見せる範囲：コートの床と、その外 1 マス（外周の壁）まで */
	function viewOf() {
		var c = S.rec.court;
		return { x0: c.x1 - 1, y0: c.y1 - 1, cols: c.x2 - c.x1 + 3, rows: c.y2 - c.y1 + 3 };
	}
	/* マップ007のサッカー場の絵（soccer-sim-court.png）が使えるか（別のコートの記録・読み込み失敗の時は従来の色塗り） */
	function courtImgOk() {
		var c = S.rec.court;
		return !!(S.courtImg && S.courtImg.complete && S.courtImg.naturalWidth > 0 && c.x1 === 32 && c.y1 === 63 && c.x2 === 42 && c.y2 === 67);
	}
	function sizeCanvas() {
		if (!S.rec || !S.rec.court) {
			return;
		}
		var v = viewOf(), rows = v.rows, cols = v.cols;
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
		var rec = S.rec, c = rec.court, m = c.map, cs = S.cs, v = viewOf(), rows = v.rows, cols = v.cols;
		var x, y, k, a = fi.a, b = fi.b, f = fi.f;
		if (!cs) {
			return;
		}
		cx.clearRect(0, 0, cv.width, cv.height);
		if (courtImgOk()) {
			/* 実際のマップパーツで描いたサッカー場（ゴール・壁・入口はマップのまま） */
			cx.imageSmoothingEnabled = false;
			cx.drawImage(S.courtImg, 0, 0, cols * cs, rows * cs);
		} else {
			/* 床・壁・ゴール（絵が使えない時の色塗り） */
			for (y = 0; y < rows; y++) {
				for (x = 0; x < cols; x++) {
					var gx = v.x0 + x, gy = v.y0 + y;
					var mr = m && m.rows[gy - m.y0], ch = mr ? mr.charAt(gx - m.x0) : '#';
					var inCourt = gx >= c.x1 && gx <= c.x2 && gy >= c.y1 && gy <= c.y2;
					var px = x * cs, py = y * cs;
					if (ch === '#' || ch === '') {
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
			/* コートの線（外枠・センターライン） */
			cx.strokeStyle = 'rgba(255,255,255,0.8)';
			cx.lineWidth = Math.max(1, cs * 0.06);
			cx.strokeRect((c.x1 - v.x0) * cs + 0.5, (c.y1 - v.y0) * cs + 0.5, (c.x2 - c.x1 + 1) * cs - 1, (c.y2 - c.y1 + 1) * cs - 1);
			var midX = ((c.x1 + c.x2) / 2 - v.x0 + 0.5) * cs;
			cx.beginPath();
			cx.moveTo(midX, (c.y1 - v.y0) * cs);
			cx.lineTo(midX, (c.y2 - v.y0 + 1) * cs);
			cx.stroke();
		}
		/* 得点板（ゴールの外の壁ぎわ。左の板が左チーム、右の板が右チーム） */
		var bObjs = S.objsImg && S.objsImg.complete && S.objsImg.naturalWidth > 0;
		c.boards.forEach(function (bd, i) {
			var px = (bd.x - v.x0) * cs, py = (bd.y - v.y0) * cs;
			if (bObjs) {
				/* 本物の得点板（キャラ画像 24。表示の番号＝得点のコマ） */
				cx.imageSmoothingEnabled = false;
				cx.drawImage(S.objsImg, Math.max(0, Math.min(7, a[3 + i] | 0)) * 32, 32, 32, 32, px, py, cs, cs);
				return;
			}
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
		/* ボール（本物のボール＝キャラ画像 22。動いた分だけコマを回す） */
		var ball = lerpPos(a, b, f, 5);
		var bxp = (ball.x - v.x0 + 0.5) * cs, byp = (ball.y - v.y0 + 0.5) * cs;
		if (bObjs) {
			var bf = ((Math.floor((ball.x + ball.y) * 4) % 8) + 8) % 8;
			cx.imageSmoothingEnabled = false;
			cx.drawImage(S.objsImg, bf * 32, 0, 32, 32, bxp - cs / 2, byp - cs / 2, cs, cs);
		} else {
			cx.beginPath();
			cx.fillStyle = '#fff';
			cx.strokeStyle = '#222';
			cx.lineWidth = Math.max(1, cs * 0.07);
			cx.arc(bxp, byp, cs * 0.26, 0, Math.PI * 2);
			cx.fill();
			cx.stroke();
		}
		/* 選手（下の人を手前に） */
		var order = [];
		for (k = 0; k < 6; k++) {
			var p = lerpPos(a, b, f, 7 + k * 3);
			var pb = b[7 + k * 3] !== a[7 + k * 3] || b[8 + k * 3] !== a[8 + k * 3];
			order.push({ k: k, x: p.x, y: p.y, dir: a[9 + k * 3], moving: pb && f > 0 && Math.abs(b[7 + k * 3] - a[7 + k * 3]) + Math.abs(b[8 + k * 3] - a[8 + k * 3]) <= 2 });
		}
		order.sort(function (u, v) { return u.y - v.y; });
		var fontPx = Math.max(10 * (window.devicePixelRatio || 1), Math.round(cs * 0.42));
		order.forEach(function (o) {
			var team = o.k < 3 ? 0 : 1, idx = o.k % 3;
			var pxc = (o.x - v.x0 + 0.5) * cs, pyc = (o.y - v.y0 + 0.5) * cs, r = cs * 0.38;
			var bSprite = S.charsImg && S.charsImg.complete && S.charsImg.naturalWidth > 0;
			if (bSprite) {
				/* キャラ画像（赤=69・青=68）。向き 0=上 1=下 2=左 3=右。歩いている間は 2 コマを交互に */
				var fr = o.moving ? Math.floor(S.t / 160) % 2 : 0, dd = o.dir >= 0 && o.dir <= 3 ? o.dir : 1;
				cx.imageSmoothingEnabled = false;
				cx.drawImage(S.charsImg, (dd * 2 + fr) * 32, team * 32, 32, 32, pxc - cs / 2, pyc - cs / 2, cs, cs);
			} else {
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
			}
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
		/* 手前の層（ゴールの網。ボール・選手の上に重ねる＝ゴールに入ったボールは網の奥に見える） */
		if (courtImgOk() && S.frontImg && S.frontImg.complete && S.frontImg.naturalWidth > 0) {
			cx.imageSmoothingEnabled = false;
			cx.drawImage(S.frontImg, 0, 0, cols * cs, rows * cs);
		}
		/* 吹き出し（発言・笛・「...」・歓声。直近の分だけ） */
		var shown = {};
		for (k = S.allEvents.length - 1; k >= 0; k--) {
			var ev = S.allEvents[k];
			if (ev.t > S.t) {
				continue;
			}
			if (ev.team < 0 || ev.idx < 0) {
				continue;
			}
			var pk = ev.team * 3 + ev.idx;
			if (shown[pk]) {
				continue;
			}
			/* ゲームの吹き出しの絵（笛・「...」・喜び・悲しみ・そのほかの吹き出し）。コマごとの待ちの合計の間だけ出す */
			var bal = balloonFrame(ev, S.t - ev.t);
			if (bal === 'over') {
				continue;
			}
			if (bal) {
				shown[pk] = 1;
				order.forEach(function (o) {
					if (o.k === pk) {
						drawBalloon(bal, o.px, o.py, cs);
					}
				});
				continue;
			}
			if (S.t - ev.t > BUBBLE_MS) {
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
	/* 吹き出しの絵：その出来事（ev）の経過 elapsed ミリ秒の時の絵の番号。絵が使えない・知らない番号なら null（白い箱へ戻る）、出す時間が過ぎたら 'over'。
	   ゲームと同じく、1 コマずつ「待ち×100 ミリ秒」見せて次のコマへ進み、最後のコマが終わると消える（SboCliMain.cpp の TimerProcCharComEfc） */
	function balloonFrame(ev, elapsed) {
		var tbl = window.SBO_SOCCER_BALLOONS, no = ev.balloon || BALLOON_DEFAULT[ev.kind] || 0, fr, acc = 0, i;
		if (!tbl || !no || !tbl.frames[no] || !S.balloonImg || !S.balloonImg.complete || !S.balloonImg.naturalWidth) {
			return null;
		}
		fr = tbl.frames[no];
		for (i = 0; i < fr.length; i++) {
			acc += fr[i][0] * 100;
			if (elapsed < acc) {
				return { grp: fr[i][1], cell: tbl.cell, cols: tbl.cols };
			}
		}
		return 'over';
	}
	/* ゲームと同じ位置：選手のマスの左端・マスの上端から 1.25 マス（40/32）上に、マスと同じ大きさで描く（px・py は選手のマスの中心） */
	function drawBalloon(b, px, py, cs) {
		cx.imageSmoothingEnabled = false;
		cx.drawImage(S.balloonImg, (b.grp % b.cols) * b.cell, Math.floor(b.grp / b.cols) * b.cell, b.cell, b.cell, px - cs / 2, py - cs / 2 - cs * 1.25, cs, cs);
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
		S.allEvents = (S.rec.events || []).map(function (e) { return { t: e.t, kind: e.kind, team: e.team, idx: e.idx, text: e.text || '', balloon: e.balloon | 0 }; });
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
	/* 試し場（ログイン不要。/api/soccer/lab/*）								 */
	/* ====================================================================== */
	function labApi(path, body) {
		var opt = body ? { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) } : { method: 'GET' };
		return fetch('/api/soccer/lab/' + path, opt).then(function (res) {
			return res.json().catch(function () { return {}; }).then(function (data) {
				return { status: res.status, data: data || {} };
			});
		}, function () {
			return { status: 0, data: {} };
		});
	}
	function labErrText(r, what) {
		var d = r.data || {};
		if (r.status === 0) {
			return 'サーバーにつながりませんでした。';
		}
		if (d.message) {
			return d.message;
		}
		if (r.status === 503) {
			return '試し場の準備中です。少し待ってからやり直してください。';
		}
		return (what || '失敗しました') + '（' + (d.error || r.status) + '）';
	}
	function labBytes(t) {
		try { return new TextEncoder().encode(t).length; } catch (e) { return t.length * 3; }
	}
	function labCount() {
		var n = labBytes($('lab-script').value), el = $('lab-count');
		el.textContent = 'スクリプト ' + n + '/' + LAB_SCRIPT_MAX + ' バイト';
		el.className = 'count' + (n > LAB_SCRIPT_MAX ? ' over' : '');
	}

	/* ---- 書きかけの控え（localStorage。使えなくても動く） ---- */
	var labSaveTimer = null;
	function labDraftWrite() {
		clearTimeout(labSaveTimer);
		var o = { script: $('lab-script').value, kind: S.side[1].kind, item: S.side[1].item, oscript: $('script-1').value, side: $('lab-side').value, seed: $('seed').value, at: Date.now() };
		lsSet(LAB_DRAFT_KEY, JSON.stringify(o));
	}
	function labDraftSoon() {
		clearTimeout(labSaveTimer);
		labSaveTimer = setTimeout(labDraftWrite, 400);
	}
	function labDraftRead() {
		var raw = lsGet(LAB_DRAFT_KEY), o = null;
		if (raw) {
			try { o = JSON.parse(raw); } catch (e) { o = null; }
		}
		return o && typeof o === 'object' ? o : null;
	}
	function labNote(text) {
		$('lab-draft-note').textContent = text || '';
	}
	/* いまの編集欄を「前の書きかけ」に置いてから、新しい中身を入れる（読み込み・登録ページからの受け取りで、書きかけが消えないように） */
	function labSetScript(text, note) {
		var cur = $('lab-script').value;
		if (cur.trim() !== '' && cur !== text) {
			lsSet(LAB_PREV_KEY, cur);
			$('lab-restore').hidden = false;
		}
		$('lab-script').value = text;
		labCount();
		labLayout();
		labDraftWrite();
		$('lab-check-msg').textContent = '';
		labNote(note);
	}
	function labRestoreSetup() {
		$('lab-restore').hidden = !lsGet(LAB_PREV_KEY);
	}

	/* ---- 書式チェック ---- */
	function labCheck() {
		var text = $('lab-script').value, box = $('lab-check-msg');
		box.textContent = '';
		if (!text.replace(/\s/g, '')) {
			box.appendChild(h('div', { class: 'msg ng', text: LAB_EMPTY_TEXT }));
			return;
		}
		$('lab-check').disabled = true;
		labApi('check', { script: text }).then(function (r) {
			$('lab-check').disabled = false;
			var d = r.data;
			if (r.status === 200 && d.ok) {
				box.appendChild(h('div', { class: 'msg ok', id: 'lab-check-ok', text: '書き間違いはありません（作戦「' + d.name + '」・役割 ' + (d.roles || []).join('・') + '（' + (d.roles || []).length + ' 人）・ルール ' + d.ruleCount + ' 個）。② の「試合を始める」で試せます。' }));
			} else if (r.status === 400 && (d.line || d.reason)) {
				box.appendChild(h('div', { class: 'msg ng' }, [h('div', { text: '書き間違いがあります。' }), scriptErrorEl(d, text, '', 'lab-check-err', true)]));
			} else {
				box.appendChild(h('div', { class: 'msg ng', text: labErrText(r, '書き間違いチェックができませんでした') }));
			}
		});
	}

	/* ---- 編集欄の状態に合わせた見せ方（かんたんスタートは空の時だけ。お手本の読み込み欄は、空ならカードの中・書いてあれば編集欄の上） ---- */
	function labLayout() {
		var empty = !$('lab-script').value.trim();
		if (empty !== S.labEmpty) {
			S.labEmpty = empty;
			(empty ? $('lab-quick-base') : $('lab-base-slot')).appendChild($('lab-base-row'));
		}
		$('lab-quick').hidden = !empty;
		$('lab-empty-note').hidden = !empty;
		if (!empty) {
			S.labHl = false;
		}
		$('lab-load').classList.toggle('hl', !!S.labHl);
		$('lab-quick').querySelector('.qcard').classList.toggle('hl', !!S.labHl);
	}
	/* 編集欄が空のまま「試合を始める」：お手本の読み込みを促す（読み込みの入口を強調する） */
	function labPromptLoad() {
		S.labHl = true;
		labLayout();
		setMsg('info', '自分の作戦がまだ空です。先にお手本の作戦を読み込みますか？（自分で書いたスクリプトを貼ってもかまいません）', h('div', { class: 'busyrow' }, [
			h('button', { type: 'button', class: 'b small', id: 'lab-empty-load', text: 'お手本の作戦を読み込む', onclick: function () { setMsg('', ''); labLoadBase(); } })
		]));
		$('lab-quick').scrollIntoView({ block: 'nearest' });
	}
	/* エラーの［この行へ移動］：編集欄のその行を選ぶ */
	function labGotoLine(line) {
		var ta = $('lab-script'), lines = ta.value.split('\n'), start = 0, i;
		for (i = 0; i < line - 1 && i < lines.length; i++) {
			start += lines[i].length + 1;
		}
		var end = start + (lines[line - 1] || '').replace(/\r$/, '').length;
		ta.scrollIntoView({ block: 'center' });
		ta.focus({ preventScroll: true });
		ta.setSelectionRange(start, end);
		var lh = parseFloat(window.getComputedStyle(ta).lineHeight) || 20;
		ta.scrollTop = Math.max(0, (line - 3) * lh);
	}
	/* アカウント版と共有する部品を、試し場の並びの置き場所へ移す（id はそのまま） */
	function labMoveParts() {
		$('lab-replay-slot').appendChild($('replay'));
		$('lab-more-slot').appendChild($('replay-more'));
		var seedLabel = $('seed').parentNode;
		seedLabel.firstChild.nodeValue = '試合の番号 ';
		$('lab-adv-seed').appendChild(seedLabel);
		$('kind-label-1').textContent = '相手の作戦の種類';
		$('lab-adv-opp').appendChild($('kind-label-1'));
		$('lab-adv-opp').appendChild($('kind-1'));
		$('item-label-1').textContent = '対戦相手（お手本の作戦）';
	}
	/* PC 幅（1200px 以上）は 2 カラム：右に 結果（③）・次にやること（④）・書き方リファレンス・AI を置く。狭くなったら元の位置（縦並び）へ戻す（印の comment を元の位置に残しておく） */
	function labColumns() {
		var right = $('lab-right'), wide = !!(window.matchMedia && window.matchMedia('(min-width: 1200px)').matches);
		if (!S.colMarks) {
			S.colMarks = ['lab-result', 'lab-next', 'lab-ref', 'lab-ai-fold'].map(function (id) {
				var el = $(id), mk = document.createComment(id);
				el.parentNode.insertBefore(mk, el);
				return { el: el, mk: mk };
			});
		}
		var inRight = S.colMarks[0].el.parentNode === right;
		if (wide === inRight) {
			return;
		}
		S.colMarks.forEach(function (o) {
			if (wide) {
				right.appendChild(o.el);
			} else {
				o.mk.parentNode.insertBefore(o.el, o.mk.nextSibling);
			}
		});
		if (S.rec) {
			sizeCanvas();
		}
	}
	/* 依頼文の【元のスクリプト】に、いまの編集欄のスクリプトを入れる */
	function labInsertScript() {
		var ta = $('ai-prompt'), t = $('lab-script').value.replace(/\s+$/, '');
		if (!ta || !t) {
			return false;
		}
		ta.value = ta.value.replace(/(【元のスクリプト】[^\n]*\n)(なし|[\s\S]*?)(\n\n【作りたい動き】)/, function (m0, a, b0, c0) { return a + t + c0; });
		return true;
	}
	function labNextSay(text) {
		$('lab-next-status').textContent = text;
	}
	/* ④ AIに改善を頼む：依頼文（スクリプト入り）に、あれば試合の結果の要約を付けてコピーする */
	function labAskAi() {
		var ta = $('ai-prompt');
		if (!$('lab-script').value.trim()) {
			labNextSay('自分の作戦が空です。先に①でスクリプトを用意してください。');
			return;
		}
		if (!ta) {
			labNextSay('AIの依頼文を読み込めませんでした。');
			return;
		}
		labInsertScript();
		var base = ta.value.replace(/\n\n【試した結果】[\s\S]*$/, '');
		ta.value = base + (S.labLast && S.labLast.text ? '\n\n【試した結果】\n' + S.labLast.text : '');
		var text = ta.value;
		var fail = function () {
			$('lab-ai-fold').open = true;
			$('ai-details').open = true;
			ta.focus();
			ta.select();
			labNextSay('コピーできませんでした。「AIに書いてもらう」の欄の文章を全部選んであります。コピーしてAIに貼り付けてください（スマホは長押し）。');
		};
		if (navigator.clipboard && navigator.clipboard.writeText) {
			navigator.clipboard.writeText(text).then(function () {
				labNextSay('コピーしました（' + text.length + ' 文字。スクリプト' + (S.labLast ? 'と結果の要約' : '') + '入り）。ChatGPT・Claude などに貼り付けて、「【作りたい動き】」に直したい点を書いて送ってください。');
			}, fail);
		} else {
			fail();
		}
	}
	/* ④ 登録ページに保存する：スクリプトを持って登録ページの貼り付け欄へ（sbo_soccer_sheet_prefill。localStorage は別タブ用に 2 分だけ） */
	function labSaveToSheet() {
		var t = $('lab-script').value;
		if (!t.trim()) {
			labNextSay('自分の作戦が空です。先に①でスクリプトを用意してください。');
			return;
		}
		var m = /^[ \t　]*作戦[ \t　]+(\S+)/m.exec(t);
		var raw = JSON.stringify({ script: t, name: m ? m[1] : '', at: Date.now() });
		ssSet(SHEET_PREFILL_KEY, raw);
		lsSet(SHEET_PREFILL_KEY, raw);
		labDraftWrite();
		location.href = $('back').getAttribute('href');
	}

	/* ---- 元のスクリプトを読み込む ---- */
	function labLoadBase() {
		var id = $('lab-base').value;
		if (id === '') {
			return;
		}
		$('lab-load').disabled = true;
		labApi('base-script?id=' + encodeURIComponent(id)).then(function (r) {
			$('lab-load').disabled = false;
			if (r.status === 200 && typeof r.data.script === 'string') {
				labSetScript(r.data.script, 'お手本の作戦「' + (r.data.name || '') + '」を読み込みました。これを書き換えて試せます。');
			} else {
				$('lab-check-msg').textContent = '';
				$('lab-check-msg').appendChild(h('div', { class: 'msg ng', text: labErrText(r, '読み込めませんでした') }));
			}
		});
	}

	/* ---- 試合 ---- */
	function labCancelWait() {
		if (S.waitTimer) {
			clearInterval(S.waitTimer);
			S.waitTimer = null;
		}
	}
	function labBusy(sec, tries) {
		sec = Math.max(1, Math.min(120, sec | 0 || 5));
		if (tries > LAB_BUSY_TRIES) {
			setMsg('ng', '混み合いが続いています。しばらく待ってから、もう一度「試合を始める」を押してください。');
			return;
		}
		var left = sec, txt = h('div', { id: 'lab-busy-text' });
		var upd = function () {
			txt.textContent = 'いま試し場が混み合っています（' + tries + ' 回目）。あと約 ' + left + ' 秒で自動でやり直します。';
		};
		setMsg('info', '', h('div', { id: 'lab-busy' }, [txt, h('div', { class: 'busyrow' }, [
			h('button', { type: 'button', class: 'b small main', id: 'lab-retry-now', text: '今すぐやり直す', onclick: function () { labCancelWait(); startLab(tries); } }),
			h('button', { type: 'button', class: 'b small', id: 'lab-retry-stop', text: 'やめる', onclick: function () { labCancelWait(); setMsg('', ''); } })
		])]));
		upd();
		S.waitTimer = setInterval(function () {
			left--;
			if (left <= 0) {
				labCancelWait();
				startLab(tries);
			} else {
				upd();
			}
		}, 1000);
	}
	/* 429：自動ではやり直さない。理由と待ち時間を出し、その間は開始ボタンを止める */
	function labLimited(d) {
		var sec = Math.max(0, Math.min(300, d.retryAfterSec | 0));
		setMsg('ng', (d.message || '試せる回数の上限に達しました。') + '\n（この制限は同じ回線（接続元）ごとです。書式チェックはそのまま使えます。）');
		if (sec > 0) {
			var btn = $('start'), left = sec;
			btn.disabled = true;
			btn.textContent = '試合を始める（あと ' + left + ' 秒）';
			clearInterval(S.limTimer);
			S.limTimer = setInterval(function () {
				left--;
				if (left <= 0) {
					clearInterval(S.limTimer);
					S.limTimer = null;
					btn.disabled = false;
					btn.textContent = '試合を始める';
				} else {
					btn.textContent = '試合を始める（あと ' + left + ' 秒）';
				}
			}, 1000);
		}
	}
	function startLab(tries) {
		labCancelWait();
		if (S.busy || S.limTimer) {
			return;
		}
		if (!$('lab-script').value.replace(/\s/g, '')) {
			labPromptLoad();		/* 空のまま：エラーにせず、お手本の読み込みを促す */
			return;
		}
		var l = sideRequest(0), r = sideRequest(1);
		if (l.error || r.error) {
			setMsg('ng', l.error || r.error);
			return;
		}
		var mySide = $('lab-side').value === 'right' ? 'right' : 'left';
		var body = { script: l.req.script, opponent: r.req, mySide: mySide, include: ['events', 'frames'] };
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
		$('start').disabled = true;
		$('start').textContent = '試合を進めています…';
		if (!tries) {
			S.rec = null;
			$('replay').classList.remove('on');
			$('lab-result').hidden = true;
		}
		setMsg('info', 'サーバーで試合を最後まで進めています。少し待ってください。');
		S.lastReq = mySide === 'left' ? { left: l.req, right: r.req } : { left: r.req, right: l.req };
		S.lastMy = mySide;
		labApi('run', body).then(function (res) {
			S.busy = false;
			var d = res.data;
			if (!S.limTimer) {
				$('start').disabled = false;
				$('start').textContent = '試合を始める';
			}
			if (res.status === 200 && d.ok && d.summary) {
				setMsg('', '');
				renderLabSummary(d);
				if (Array.isArray(d.frames) && d.frames.length && d.teams) {
					loadRecord(d);
				} else {
					setMsg('info', d.omitted || '再生の記録は付いてきませんでした（結果サマリだけです）。');
				}
				$('lab-result').scrollIntoView({ block: 'start' });
				return;
			}
			if (res.status === 503 && d.error === 'busy') {
				labBusy(d.retryAfterSec, (tries || 0) + 1);
				return;
			}
			if (res.status === 429) {
				labLimited(d);
				return;
			}
			if (res.status === 400 && (d.line || d.reason)) {
				var side = d.side === 'right' ? 'right' : 'left', req = S.lastReq[side];
				var mine = side === S.lastMy;
				/* 1 行目は短く（行・理由・直し方は下の箱に 1 回だけ出す） */
				setMsg('ng', '試合を始められませんでした。' + (mine ? '自分' : '相手') + 'の作戦に書き間違いがあります。', scriptErrorEl(d, req && req.kind === 'script' ? req.script : null, (mine ? '自分の作戦：' : '相手の作戦：'), null, mine));
				var a = $('script-err');
				if (a && a.scrollIntoView) {
					a.scrollIntoView({ block: 'nearest' });
				}
				return;
			}
			setMsg('ng', labErrText(res, '試合を始められませんでした'));
		});
	}

	/* ---- 結果サマリ（text と主要な数字） ---- */
	function labOpenMore() {
		$('lab-more').open = true;
		$('lab-json').parentNode.open = true;
	}
	function labCopy(text, okText) {
		var st = $('lab-copy-status');
		st.textContent = '';
		if (navigator.clipboard && navigator.clipboard.writeText) {
			navigator.clipboard.writeText(text).then(function () {
				st.textContent = okText;
			}, function () {
				st.textContent = 'コピーできませんでした。下の「数字のぜんぶ」を開いて、選んでコピーしてください。';
				labOpenMore();
			});
		} else {
			st.textContent = 'コピーできませんでした。下の「数字のぜんぶ」を開いて、選んでコピーしてください。';
			labOpenMore();
		}
	}
	function renderLabSummary(d) {
		var sm = d.summary, tb = $('lab-nums');
		$('lab-result').hidden = false;
		$('lab-text').textContent = d.text || '';
		$('lab-json').textContent = JSON.stringify(sm, null, 2);
		S.labLast = d;
		var me = sm.teams[sm.mySide === 'left' ? 0 : 1], op = sm.teams[sm.mySide === 'left' ? 1 : 0];
		function row(label, a, b) {
			return h('tr', {}, [h('td', { text: label }), h('td', { text: String(a) }), h('td', { text: String(b) })]);
		}
		var rows = [
			row('得点', me.score, op.score),
			row('ボールを押していた割合', me.possessionPct + '%', op.possessionPct + '%'),
			row('ボールを押した回数', me.push, op.push),
			row('歩数（移動量）', me.steps, op.steps)
		];
		if (me.ballZonePct && op.ballZonePct) {
			rows.push(row('ボールが相手陣の 1/3 にあった割合', me.ballZonePct.oppThird + '%', op.ballZonePct.oppThird + '%'));
		}
		var win = sm.winner === 'self' ? '勝ち' : (sm.winner === 'opponent' ? '負け' : '引き分け');
		var hd = $('lab-headline');
		hd.className = sm.winner === 'self' ? 'win' : (sm.winner === 'opponent' ? 'lose' : '');
		hd.textContent = '';
		hd.appendChild(h('b', { text: win }));
		hd.appendChild(document.createTextNode('　自分（' + me.label + '）' + me.score + ' - ' + op.score + ' 相手（' + op.label + '）・試合 ' + sm.durationSec + ' 秒'));
		tb.textContent = '';
		tb.appendChild(h('thead', {}, [h('tr', {}, [h('th', { text: '主な数字' }), h('th', { text: '自分（' + me.label + '）' }), h('th', { text: '相手（' + op.label + '）' })])]));
		tb.appendChild(h('tbody', {}, rows));
	}

	/* ---- 登録ページから渡された作戦（sessionStorage。別タブに開いた時のために localStorage にも 2 分だけ置いてある） ---- */
	function labApplyPrefill() {
		var raw = ssGet(LAB_PREFILL_KEY), o = null;
		if (!raw) {
			raw = lsGet(LAB_PREFILL_KEY);
		}
		ssDel(LAB_PREFILL_KEY);
		lsDel(LAB_PREFILL_KEY);
		if (!raw) {
			return false;
		}
		try { o = JSON.parse(raw); } catch (e) { return false; }
		if (!o || typeof o.script !== 'string' || !o.script || (o.at && Date.now() - o.at > 120000)) {
			return false;
		}
		labSetScript(o.script, '登録ページの指示書' + (o.name ? '「' + o.name + '」' : '') + 'のスクリプトを持ってきました（保存はされません。直したものは登録ページに貼り直してください）。');
		return true;
	}
	function labRestoreDraft() {
		var o = labDraftRead();
		if (!o) {
			return;
		}
		if (typeof o.script === 'string' && o.script) {
			$('lab-script').value = o.script;
			labCount();
			labLayout();
			labNote('前回の書きかけを戻しました（この端末のブラウザに控えてあります）。');
		}
		if (o.side === 'right' || o.side === 'left') {
			$('lab-side').value = o.side;
		}
		if (typeof o.seed === 'string') {
			$('seed').value = o.seed;
		}
		if (o.kind === 'script') {
			setSide(1, { kind: 'script', script: typeof o.oscript === 'string' ? o.oscript : '' });
		} else if (o.kind === 'base' && itemsOf('base').some(function (it) { return String(it.id) === String(o.item); })) {
			setSide(1, { kind: 'base', item: o.item });
		}
	}
	/* 試せる回数：1 行のめやす（#lab-info）と、くわしい説明（折りたたみの #lab-info-more） */
	function labInfoText(d) {
		var lim = d.limits || {}, ld = d.load || {};
		return {
			line: '試せるのは同じ回線から 1 分に ' + lim.ipPerMin + ' 回まで（同時 ' + lim.ipInflight + ' 件）。1 試合は最長 ' + lim.maxSec + ' 秒です。',
			more: '書き間違いチェックは 1 分に ' + lim.checkPerMin + ' 回まで。みんなで同時に走らせられるのは ' + lim.maxInflight + ' 件までで、いまは ' + (ld.inflight | 0) + ' 件（順番待ち ' + (ld.waiting | 0) + ' 件）です。'
		};
	}
	function labBoot() {
		var sel = $('lab-base');
		labCount();
		labLayout();
		labRestoreSetup();
		return labApi('info').then(function (r) {
			if (r.status === 200 && Array.isArray(r.data.bases)) {
				S.opts = { bases: r.data.bases };
				var info = labInfoText(r.data);
					$('lab-info').textContent = info.line;
					$('lab-info-more').textContent = info.more;
				sel.textContent = '';
				r.data.bases.forEach(function (b) {
					sel.appendChild(h('option', { value: String(b.id), text: b.name }));
				});
				fillItems(0);
				fillItems(1);
				if (itemsOf('base').length > 1) {
					S.side[1].item = String(itemsOf('base')[1].id);
					$('item-1').value = S.side[1].item;
					showDesc(1);
				}
			} else {
				setMsg('ng', labErrText(r, '試し場の情報を読めませんでした') + '\n（スクリプトの編集・書式チェックは、準備ができてから使えます）');
			}
			labRestoreDraft();
			labApplyPrefill();
		});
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
	if (bLab) {
		document.body.classList.add('lab');
		document.title = 'サッカー作戦の試し場｜スクラップブックオンライン';
		$('title').textContent = '⚽ 作戦の試し場';
		$('back').textContent = '保存した作戦（登録ページ）';
		$('back').setAttribute('href', 'soccer-sheet.html' + (bPopup ? '?popup=1' : ''));
		$('side1-title').textContent = '対戦相手';
		$('lab-sheet-link').setAttribute('href', $('back').getAttribute('href'));
		labMoveParts();
		labColumns();
		window.addEventListener('resize', labColumns);
	}
	$('close').addEventListener('click', closePage);
	$('newtab').addEventListener('click', openNewTab);
	document.addEventListener('keydown', function (ev) {
		if (ev.key === 'Escape' && (bPopup || !bLab)) {		/* 試し場の単独のタブでは、書いている途中で Esc を押しても戻らない */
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
	$('from-entry').addEventListener('click', function () {
		if (S.rec) {
			seekTo(0);
			play(true);
		}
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

	/* 再生の絵（サッカー場・選手の駒）。読めなければ従来の色塗りの絵 */
	S.courtImg = new Image();
	S.courtImg.onload = function () { if (S.rec) { refresh(); } };
	S.courtImg.src = 'soccer-sim-court.png';
	S.frontImg = new Image();
	S.frontImg.onload = function () { if (S.rec) { refresh(); } };
	S.frontImg.src = 'soccer-sim-court-front.png';
	S.objsImg = new Image();
	S.objsImg.onload = function () { if (S.rec) { refresh(); } };
	S.objsImg.src = 'soccer-sim-objs.png';
	S.charsImg = new Image();
	S.charsImg.onload = function () { if (S.rec) { refresh(); } };
	S.charsImg.src = 'soccer-sim-chars.png';
	S.balloonImg = new Image();
	S.balloonImg.onload = function () { if (S.rec) { refresh(); } };
	S.balloonImg.src = 'soccer-sim-balloons.png';

	if (bLab) {
		/* 試し場：リファレンスと依頼文の部品、書きかけの控え */
		var labTa = $('lab-script');
		if (window.sboSoccerRefPanel) {
			var refPanel = window.sboSoccerRefPanel(labTa);
			var refSum = refPanel.querySelector('summary');
			if (refSum) {
				refSum.textContent = '困ったとき：書き方リファレンス（押すと例を入力欄に入れます）';
			}
			$('lab-ref').appendChild(refPanel);
		}
		if (window.sboSoccerAiPanel && window.SBO_SOCCER_REF && window.SBO_SOCCER_REF.aiPrompt) {
			var ai = window.sboSoccerAiPanel({ checkLabel: '書き間違いチェック', copyClass: 'b' });
			$('lab-ai').appendChild(ai);
			/* いまの編集欄のスクリプトを、依頼文の【元のスクリプト】に入れるボタン */
			ai.appendChild(h('div', { class: 'row', style: 'margin:6px 0' }, [h('button', { type: 'button', class: 'b small', id: 'ai-insert', text: 'いまの編集欄のスクリプトを依頼文に入れる', onclick: function () {
				if (labInsertScript()) {
					$('ai-details').open = true;
				}
			} })]));
		}
		labTa.addEventListener('input', function () {
			labCount();
			labLayout();
			labDraftSoon();
		});
		$('lab-quick-ai').addEventListener('click', function () {
			if (!$('ai-copy')) {
				labNote('AIの依頼文を読み込めませんでした。');
				return;
			}
			$('lab-ai-fold').open = true;
			$('ai-copy').click();
			$('lab-ai-fold').scrollIntoView({ block: 'nearest' });
		});
		$('lab-quick-write').addEventListener('click', function () {
			labTa.scrollIntoView({ block: 'center' });
			labTa.focus({ preventScroll: true });
		});
		$('lab-again').addEventListener('click', function () {
			$('lab-mine').scrollIntoView({ block: 'start' });
			labTa.focus({ preventScroll: true });
		});
		$('lab-ai-ask').addEventListener('click', labAskAi);
		$('lab-save').addEventListener('click', labSaveToSheet);
		['script-1', 'seed'].forEach(function (id) { $(id).addEventListener('input', labDraftSoon); });
		['kind-1', 'item-1', 'lab-side'].forEach(function (id) { $(id).addEventListener('change', labDraftSoon); });
		$('lab-check').addEventListener('click', labCheck);
		$('lab-load').addEventListener('click', labLoadBase);
		$('lab-clear').addEventListener('click', function () {
			labSetScript('', '空にしました。');
		});
		$('lab-restore').addEventListener('click', function () {
			var prev = lsGet(LAB_PREV_KEY);
			if (prev) {
				var cur = labTa.value;
				labSetScript(prev, '前の書きかけに戻しました。');
				lsDel(LAB_PREV_KEY);
				if (cur.trim() !== '') {
					lsSet(LAB_PREV_KEY, cur);
				}
				labRestoreSetup();
			}
		});
		$('lab-copy-text').addEventListener('click', function () {
			labCopy(S.labLast ? S.labLast.text : '', '要約をコピーしました。');
		});
		$('lab-copy-json').addEventListener('click', function () {
			labCopy(S.labLast ? JSON.stringify(S.labLast.summary, null, 2) : '', '数字（JSON）をコピーしました。');
		});
		labBoot();
	} else {
		loadOptions();
	}
})();
