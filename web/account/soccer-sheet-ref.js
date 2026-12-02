/* ========================================================================= */
/* soccer-sheet-ref.js														 */
/* 指示書の登録ページ（soccer-sheet.html）の「スクリプトの書き方リファレンス」パネル		 */
/* ========================================================================= */
/*
 * 「スクリプトで書く」の編集画面（soccer-sheet.js の renderScript）に出す、折りたためる早見表。
 *   ・書式（行の種類・書き方の決まり）・条件・行動・持ち場の項目・向きの語・用語・例・制限。中身は docs/soccer-script.md と
 *     docs/soccer-default-scripts.md の表・文をそのまま写したもの（soccer-sheet-ref-data.js。tools/soccer/make-sheet-ref.py が作る。手で直さない）
 *   ・検索の欄で絞り込み（書き方・意味・範囲のどれかに含まれる語）。絞っている間は、当てはまる区分を開く
 *   ・項目を押すと、その例を入力欄のカーソル位置（選んだ範囲があればそれと置き換え）に入れる。
 *     {役割}・{持ち場} は、いま入力欄に書いてある「役割」「持ち場」の最初の名前に置き換える（まだ無ければ「役割名」「持ち場名」）。
 *     行ごとの例（block）は行の頭に、語（word）は前後に空白を足して入れる
 *   ・開いているか閉じているかは、この端末のブラウザに覚える（localStorage。使えなくても動く）
 * 試し場（soccer-sim.html の /soccer-lab モード）でも使う。window.sboSoccerAiPanel({checkLabel, copyClass}) の checkLabel は、案内文の中のボタン名（既定は登録ページの「変換して確かめる」）、copyClass はコピーのボタンのクラス（既定は黄色の 'b main'。試し場は黄色を「試合を始める」だけにするので 'b' を渡す）
 * 使い方：window.sboSoccerRefPanel(textarea) が <details> の要素を返す。入れた時は textarea に input を飛ばす（文字数の表示などが更新される）
 */
(function () {
	'use strict';

	var OPEN_KEY = 'sbo_soccer_ref_open';
	var REF = window.SBO_SOCCER_REF;
	/* 依頼文の中の試し場のアドレス（{{LAB_ORIGIN}}）を、いま開いているサーバーのアドレスにする（本番・ステージングで同じ文章を使えるように） */
	function promptText() {
		var origin = '';
		try { origin = window.location.origin; } catch (e) { origin = ''; }
		return String(REF.aiPrompt || '').split('{{LAB_ORIGIN}}').join(origin || 'https://（サーバーのアドレス）');
	}

	function lsGet(k) {
		try { return window.localStorage.getItem(k); } catch (e) { return null; }
	}
	function lsSet(k, v) {
		try { window.localStorage.setItem(k, v); } catch (e) { /* なし */ }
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
	function plain(s) {
		return String(s || '').replace(/\*\*|`/g, '');
	}
	/* 入力欄の文章から、最初の役割名・持ち場名を拾う（「名前」の引用 "…" は外す） */
	function firstName(text, word) {
		var m = new RegExp('^[ \\t　]*' + word + '[ \\t　]+("[^"]*"|「[^」]*」|[^ \\t　]+)', 'm').exec(text);
		return m ? m[1].replace(/^["「]|["」]$/g, '') : '';
	}
	function resolve(text, src) {
		return text.replace(/\{役割\}/g, firstName(src, '役割') || '役割名').replace(/\{持ち場\}/g, firstName(src, '持ち場') || '持ち場名');
	}
	/* textarea のカーソル位置へ入れる。block は行の頭から 1 行以上、word は前後に空白を足す */
	function insertInto(ta, text, mode) {
		var v = ta.value, s = ta.selectionStart, e = ta.selectionEnd;
		if (typeof s !== 'number') {
			s = e = v.length;
		}
		var before = v.slice(0, s), after = v.slice(e), ins = resolve(text, v);
		if (mode === 'block') {
			if (before && before.slice(-1) !== '\n') {
				ins = '\n' + ins;
			}
			ins += '\n';
		} else {
			if (before && !/\s$/.test(before)) {
				ins = ' ' + ins;
			}
			if (after && !/^\s/.test(after)) {
				ins += ' ';
			}
		}
		ta.focus();
		ta.setRangeText(ins, s, e, 'end');
		ta.dispatchEvent(new Event('input', { bubbles: true }));
		return ins;
	}

	/* 区分ごとの項目（key=太字で出す書き方、mean=意味、tag=小さい注記、insert・mode=入れる例） */
	function sections() {
		var secs = [];
		secs.push({ id: 'format', title: '書式（行の種類・書き方の決まり）', items: REF.lines.map(function (r) {
			return { key: r.form, mean: r.mean, insert: r.insert, mode: r.mode, hay: r.key };
		}).concat(REF.rules.map(function (r) {
			return { key: r.key, mean: r.mean, insert: r.insert, mode: r.mode, plainKey: true };
		})) });
		secs.push({ id: 'cond', title: '条件（「もし」の行に書く。「かつ」でつなぐ）', items: REF.conds.map(function (r) {
			return { key: r.form, mean: r.mean, insert: r.insert, mode: 'word' };
		}) });
		secs.push({ id: 'act', title: '行動（「役割名 は 行動」の行に書く）', items: REF.acts.map(function (r) {
			return { key: r.form, mean: r.mean, tag: r.required ? '持ち場の名前が必須' : '', insert: r.insert, mode: 'block' };
		}) });
		secs.push({ id: 'param', title: '持ち場の項目（「持ち場 名前 項目 数」）', items: REF.params.map(function (r) {
			return { key: r.form, mean: r.mean, tag: '範囲 ' + plain(r.range), insert: r.insert, mode: 'word' };
		}).concat(REF.dirs.map(function (r) {
			return { key: r.form, mean: '向きの語（' + r.num + '）：' + r.mean, insert: r.insert, mode: 'word' };
		})) });
		secs.push({ id: 'term', title: '用語', items: REF.terms.map(function (r) {
			return { key: r.key, mean: r.mean, plainKey: true };
		}) });
		secs.push({ id: 'example', title: '例（ルールのまとまり。役割名・持ち場名は自分のものに直す）', items: REF.examples.map(function (r) {
			return { key: 'ルール ' + r.name, mean: r.insert.split('\n').slice(1).join(' ／ ').replace(/\s+/g, ' ').trim(), insert: r.insert, mode: 'block', plainKey: true };
		}) });
		secs.push({ id: 'limit', title: '制限', items: REF.limits.map(function (t) {
			return { key: t, mean: '', plainKey: true };
		}) });
		return secs;
	}

	window.sboSoccerRefPanel = function (ta) {
		if (!REF) {
			return h('div');
		}
		var secs = sections();
		var status = h('div', { class: 'refstatus', role: 'status', 'aria-live': 'polite' });
		var count = h('span', { class: 'refcount' });
		var q = h('input', { type: 'search', id: 'ref-q', placeholder: '検索（例：壁際、残り、立つ、GX）', autocomplete: 'off', 'aria-label': 'リファレンスを検索' });
		var body = h('div', { class: 'refbody' });
		var secEls = [];

		secs.forEach(function (sec) {
			var ul = h('ul', { class: 'reflist' });
			sec.lis = sec.items.map(function (it) {
				var kids = [h('span', { class: 'refkey' + (it.plainKey ? ' plain' : ''), text: plain(it.key) })];
				if (it.mean) {
					kids.push(h('span', { class: 'refmean', text: plain(it.mean) }));
				}
				if (it.tag) {
					kids.push(h('span', { class: 'reftag', text: it.tag }));
				}
				var li;
				if (it.insert) {
					li = h('li', {}, [h('button', { type: 'button', class: 'refitem', title: '入力欄のカーソル位置に入れます', onclick: function () {
						var ins = insertInto(ta, it.insert, it.mode || 'word');
						status.textContent = '入れました：' + ins.replace(/\s+/g, ' ').trim();
					} }, kids)]);
				} else {
					li = h('li', {}, [h('div', { class: 'refitem static' }, kids)]);
				}
				li.setAttribute('data-hay', plain([it.key, it.mean, it.tag, it.hay].join(' ')).toLowerCase());
				ul.appendChild(li);
				return li;
			});
			var title = h('summary', { text: sec.title });
			sec.titleEl = title;
			sec.el = h('details', { class: 'refsec', 'data-sec': sec.id, open: sec.id === 'cond' || sec.id === 'format' }, [title, ul]);
			sec.el.setAttribute('data-open0', sec.el.hasAttribute('open') ? '1' : '');
			body.appendChild(sec.el);
			secEls.push(sec);
		});

		function filter() {
			var words = q.value.toLowerCase().split(/[\s　]+/).filter(Boolean), total = 0;
			secs.forEach(function (sec) {
				var n = 0;
				sec.lis.forEach(function (li) {
					var hay = li.getAttribute('data-hay'), ok = words.every(function (w) { return hay.indexOf(w) >= 0; });
					li.hidden = !ok;
					if (ok) {
						n++;
					}
				});
				total += n;
				sec.el.hidden = n === 0;
				sec.titleEl.textContent = sec.title + '（' + n + (words.length ? '/' + sec.lis.length : '') + '）';
				if (words.length) {
					sec.el.open = n > 0;			/* 絞っている間は、当てはまる区分を開く */
				} else if (sec.wasFiltering) {
					sec.el.open = sec.el.getAttribute('data-open0') === '1';
				}
				sec.wasFiltering = words.length > 0;
			});
			count.textContent = words.length ? total + ' 件' : '';
			if (words.length && !total) {
				status.textContent = '当てはまる項目がありません';
			} else if (status.textContent === '当てはまる項目がありません') {
				status.textContent = '';
			}
		}
		q.addEventListener('input', filter);

		var panel = h('details', { class: 'refpanel', id: 'ref-panel' }, [
			h('summary', { text: '書き方リファレンス（押すと例を入力欄に入れます）' }),
			h('div', { class: 'refbar' }, [q, count]),
			body,
			status
		]);
		if (lsGet(OPEN_KEY) === '1') {
			panel.open = true;
		}
		panel.addEventListener('toggle', function () {
			lsSet(OPEN_KEY, panel.open ? '1' : '0');
		});
		filter();
		return panel;
	};

	/* 「AIに頼む用の文章をコピー」：REF.aiPrompt（make-sheet-ref.py が docs から作った依頼文）を、
	 * navigator.clipboard でコピーする。使えない・失敗した時は、依頼文の欄を開いて全部選ぶ（スマホは長押しでコピーできる）。
	 * 依頼文の欄は、見て・書き換えられる（「作りたい動き」はここに書いてからコピーしてもよい）。コピーするのは欄の今の中身。 */
	window.sboSoccerAiPanel = function (opt) {
		var sCheck = (opt && opt.checkLabel) || '変換して確かめる';
		var status = h('p', { class: 'hint', id: 'ai-status', role: 'status' });
		var ta = h('textarea', { class: 'json', id: 'ai-prompt', spellcheck: 'false', autocapitalize: 'off', autocorrect: 'off', 'aria-label': 'AIに頼む用の文章' });
		ta.value = promptText();
		var box = h('details', { class: 'refpanel', id: 'ai-details' }, [
			h('summary', { text: '依頼文を見る・書き換える' }),
			h('p', { class: 'hint', text: 'いちばん下の「【作りたい動き】」の「ここに書いてください」を、作りたい動きに書き換えてからコピーすると、そのままAIに渡せます。' }),
			ta,
			h('button', { type: 'button', class: 'b small', id: 'ai-reset', text: '元の依頼文に戻す', onclick: function () {
				ta.value = promptText();
			} })
		]);
		function fallback() {
			box.open = true;
			ta.focus();
			ta.select();
			try { ta.setSelectionRange(0, ta.value.length); } catch (e) { /* なし */ }
			status.textContent = 'コピーできませんでした。下の欄の文章を全部選んであります。コピーしてAIに貼り付けてください（スマホは長押し）。';
		}
		function copy() {
			var text = ta.value;
			status.textContent = '';
			if (navigator.clipboard && navigator.clipboard.writeText) {
				navigator.clipboard.writeText(text).then(function () {
					status.textContent = 'コピーしました（' + text.length + ' 文字）。AIに貼り付けて、「【作りたい動き】」を書き足して送ってください。返ってきたスクリプトを下の欄へ貼り付け、「' + sCheck + '」を押します。';
				}, fallback);
			} else {
				fallback();
			}
		}
		return h('div', { class: 'sec', id: 'ai-box' }, [
			h('p', { class: 'hint', text: 'AIでスクリプトを作る手順：①「AIに頼む用の文章をコピー」→ ②ChatGPT・Claude などに貼り付け、「【作りたい動き】」に作りたい動きを書いて送る → ③返ってきたスクリプトを下の欄に貼り付ける → ④「' + sCheck + '」で間違いを確かめる。（サーバーではAIは使いません。あなたのAIに頼みます）' }),
			h('div', { class: 'row', style: 'margin:6px 0' }, [h('button', { type: 'button', class: (opt && opt.copyClass) || 'b main', id: 'ai-copy', text: 'AIに頼む用の文章をコピー', onclick: copy })]),
			status,
			box
		]);
	};
})();
