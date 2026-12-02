/* ========================================================================= */
/* admin-pinball.js															 */
/* 管理ページ（/admin）の「盤工房」											 */
/* ========================================================================= */
/*
 * プレイヤーがピンボール盤工房（/pinball-lab）から出した「提案」の盤を、管理者が見て採用／見送りする（仕様は docs/pinball-lab.md）。
 *   ・提案の一覧（状態で絞り込み・提案者のアカウントが分かる＝匿名でも）／1 件の詳細（名前・作者・ひとこと・盤 JSON・検査の結果）
 *   ・試し打ち：その盤を /pinball-lab?proposal=<id> で開く（管理ページのログイン Cookie で盤 JSON を読み込む）
 *   ・採用：サブゲーム情報に byType 6 の新しいレコードを盤 JSON から作る（変更履歴・元に戻すに乗る）。名前を直せる。
 *     「この台（サブゲーム番号）の選べる盤に追加」も選べる
 *   ・見送り：理由・返事を書く（提案者に見える）
 *   ・API は /api/admin/pinball-lab/*（server/node/sbosvr_pinball_lab.js）。session は admin.html の api() が付ける。
 * 名前・ひとこと・返事の表示はすべて textContent（HTML として解釈しない）。
 * ES module。admin.html が openPinball() で動的に import し、open(api, onBadge, target) を呼ぶ。
 */
const STATES = { pending: '提案中', adopted: '採用', declined: '見送り', '': 'すべて' };
const ERRORS = {
	session: 'ログインの期限が切れました。', not_found: '見つかりません（取り下げられたかもしれません）。',
	empty: '見送りには理由・返事を書いてください。', long: '長すぎます。', not_allowed: 'その状態ではできません。',
	data_unavailable: 'サーバーのデータ API が使えません。', bad_table: '台の番号が正しくありません。',
	checker: '盤の検査の準備ができていません（pinball_lab.wasm が読めません）。', adopt_failed: '採用できませんでした。'
};
const NAME_MAX_BYTES = 31;

let api = null;			/* function (url, body) → Promise */
let onBadge = null;		/* function (件数) */
let root = null;		/* 描画先 */
let view = { name: 'list', status: 'pending' };
let renderSeq = 0;		/* 古い読み込みの結果を捨てる印 */

/* ---------- 小道具 ---------- */
function h(tag, attrs, ...kids) {
	const e = document.createElement(tag);
	if (attrs) {
		for (const k of Object.keys(attrs)) {
			const v = attrs[k];
			if (v == null || v === false) continue;
			if (k === 'class') e.className = v;
			else if (k === 'text') e.textContent = v;
			else if (k === 'on') { for (const ev of Object.keys(v)) e.addEventListener(ev, v[ev]); }
			else if (k === 'style') e.style.cssText = v;
			else if (k in e && k !== 'list') e[k] = v;
			else e.setAttribute(k, v === true ? '' : v);
		}
	}
	for (const c of kids) {
		if (c == null || c === false) continue;
		e.appendChild(typeof c === 'string' ? document.createTextNode(c) : c);
	}
	return e;
}
function clear(e) { while (e.firstChild) e.removeChild(e.firstChild); }
function dateText(ms) {
	return ms ? new Date(ms).toLocaleString('ja-JP', { year: 'numeric', month: 'numeric', day: 'numeric', hour: '2-digit', minute: '2-digit' }) : '';
}
function errText(r) {
	if (!r) return 'つながりませんでした。';
	const base = ERRORS[r.error] || r.message || r.error || ('HTTP ' + r.httpStatus);
	return base + (r.message && ERRORS[r.error] ? '（' + r.message + '）' : '') + (r.error ? '（' + r.error + '）' : '');
}
function tag(text, cls) { return h('span', { class: 'tag ' + (cls || ''), text }); }
function msgBox() { return h('div', { class: 'msg' }); }
function setMsg(e, text, ok) { e.textContent = text || ''; e.classList.toggle('ok', !!ok); }
function bytes(s) { return new TextEncoder().encode(s).length; }
function statusTag(s) {
	return tag(STATES[s] || s, s === 'pending' ? 'pending' : s === 'adopted' ? 'done' : s === 'declined' ? 'rejected' : '');
}
function who(p) {
	/* 管理者には、匿名でも本当のキャラ名とアカウントを見せる */
	return h('span', { class: 'kb-who' },
		h('b', { text: p.charName || '（名前なし）' }),
		p.anonymous ? tag('匿名で出した', 'private') : null,
		h('span', { class: 'sub-text', text: ' ' + p.account }));
}
function setBadge(n) { if (onBadge) onBadge(n || 0); }

/* ---------- 入口 ---------- */
export function open(apiFn, badgeFn, target) {
	api = apiFn;
	onBadge = badgeFn || (() => {});
	root = target || document.getElementById('pinball-root');
	if (view.name === 'detail' && root.firstChild) return;		/* 書きかけの返事は消さない */
	show(view.name === 'detail' ? { name: 'list', status: 'pending' } : view);
}

function show(v) {
	view = v;
	const seq = ++renderSeq;
	clear(root);
	const body = h('div', { class: 'kb-body' });
	root.appendChild(body);
	const job = v.name === 'detail' ? renderDetail(body, seq, v.id) : renderList(body, seq, v.status);
	job.catch((e) => {
		if (seq !== renderSeq) return;
		body.appendChild(h('div', { class: 'msg', text: '表示できませんでした：' + (e && e.message || e) }));
	});
}

function flash(text) {
	const m = h('div', { class: 'msg ok kb-flash', text });
	root.insertBefore(m, root.firstChild);
	setTimeout(() => m.remove(), 8000);
}

/* ---------- 提案の一覧 ---------- */
async function renderList(body, seq, status) {
	body.appendChild(h('p', { class: 'sub-text', text: 'プレイヤーがピンボール盤工房（/pinball-lab）から出した盤の提案です（見えるのは管理者だけ）。試し打ちで遊んで確かめて、採用か見送りを決めます。採用すると、サブゲーム情報（ピンボール）に盤が新しい番号で作られます（変更履歴・「元に戻す」に残ります）。' }));
	const r = await api('/api/admin/pinball-lab/list', status ? { status } : {});
	if (seq !== renderSeq) return;
	if (!r.proposals) { body.appendChild(h('div', { class: 'msg', text: errText(r) })); return; }
	if (r.counts) setBadge(r.counts.pending);
	const tabs = h('div', { class: 'kb-nav' });
	for (const k of Object.keys(STATES)) {
		tabs.appendChild(h('button', { type: 'button', class: k === status ? '' : 'sub', on: { click: () => show({ name: 'list', status: k }) } }, STATES[k]));
	}
	tabs.appendChild(h('button', { type: 'button', class: 'sub', on: { click: () => show(view) } }, '最新にする'));
	body.appendChild(tabs);
	if (r.counts) body.appendChild(h('div', { class: 'kb-counts' }, h('span', null, '提案中 ', h('b', { text: String(r.counts.pending) }), ' 件')));
	if (!r.proposals.length) body.appendChild(h('div', { class: 'sub-text', text: 'ありません。' }));
	for (const p of r.proposals) {
		const card = h('div', { class: 'card kb-task', on: { click: () => show({ name: 'detail', id: p.id }) } });
		card.appendChild(h('div', { class: 'head' }, h('b', { text: p.title || '（名前なし）' }), statusTag(p.status),
			p.dupOf && p.dupOf.length ? tag('同じ盤の提案あり', 'old') : null));
		card.appendChild(h('div', null, who(p), h('span', { class: 'sub-text', text: ' ' + dateText(p.at) })));
		if (p.note) card.appendChild(h('div', { class: 'sub-text', text: 'ひとこと: ' + p.note }));
		if (p.status === 'adopted') card.appendChild(h('div', { class: 'sub-text', text: 'サブゲーム ' + p.subGameId + ' 番に採用' + (p.tableId >= 0 ? '（台 ' + p.tableId + ' の選べる盤に追加）' : '') }));
		body.appendChild(card);
	}
}

/* ---------- 1 件の詳細 ---------- */
async function renderDetail(body, seq, id) {
	const r = await api('/api/admin/pinball-lab/get', { id });
	if (seq !== renderSeq) return;
	if (!r.ok) { body.appendChild(h('div', { class: 'msg', text: errText(r) })); body.appendChild(h('button', { type: 'button', class: 'sub', on: { click: () => show({ name: 'list', status: 'pending' }) } }, '一覧へ')); return; }
	const p = r.proposal;
	const msg = msgBox();
	const back = () => show({ name: 'list', status: p.status });

	body.appendChild(h('div', { class: 'kb-nav' },
		h('button', { type: 'button', class: 'sub', on: { click: back } }, '← 一覧へ'),
		h('button', { type: 'button', on: { click: () => window.open('/pinball-lab?proposal=' + encodeURIComponent(p.id), '_blank') } }, '試し打ち（新しい窓で開く）')));

	const card = h('div', { class: 'card' });
	card.appendChild(h('div', { class: 'head' }, h('b', { text: p.title || '（名前なし）' }), statusTag(p.status)));
	card.appendChild(h('div', null, '提案者: ', who(p)));
	card.appendChild(h('div', { class: 'sub-text', text: '作者の表示: ' + (p.anonymous ? '匿名（みんなには「匿名さん」）' : 'キャラ名（' + (p.charName || '') + '）') + '　／　出した日時: ' + dateText(p.at) + (p.ip ? '　／　ip ' + p.ip : '') }));
	card.appendChild(h('div', { class: 'message', text: 'ひとこと: ' + (p.note || '（なし）') }));
	if (p.dupOf && p.dupOf.length) {
		const row = h('div', { class: 'sub-text' }, '同じ盤（名前などを除いた中身が同じ）の別の提案: ');
		for (const d of p.dupOf) row.appendChild(h('button', { type: 'button', class: 'sub', on: { click: () => show({ name: 'detail', id: d }) } }, d));
		card.appendChild(row);
	}
	if (p.status === 'adopted') {
		card.appendChild(h('div', { class: 'sub-text', text: '採用: サブゲーム ' + p.subGameId + ' 番（盤の名前「' + (p.adoptedName || p.title) + '」）' + (p.tableId >= 0 ? '　台 ' + p.tableId + ' の選べる盤に追加済み' : '　台への追加はしていません') + '　／　変更履歴 ' + p.historyId + '（管理ページの「AI連携」の変更履歴から元に戻せます）' }));
	}
	body.appendChild(card);

	/* 検査の結果 */
	const chk = p.check || {};
	const ck = h('div', { class: 'card' }, h('h3', { text: '検査の結果' }));
	ck.appendChild(h('div', { class: chk.strictOk ? 'msg ok' : 'msg', text: chk.strictOk ? '厳密な検査（提案に出せる形か）: 通っています。' : '厳密な検査: 通りません — ' + (chk.strictText || '') }));
	if (!chk.readable) ck.appendChild(h('div', { class: 'msg', text: '盤として読めません: ' + (chk.readText || '') }));
	for (const w of chk.warnings || []) ck.appendChild(h('div', { class: 'sub-text', text: '警告: ' + w }));
	body.appendChild(ck);

	/* 盤 JSON */
	const bd = h('div', { class: 'card' }, h('h3', { text: '盤 JSON' }));
	bd.appendChild(h('textarea', { rows: 10, readOnly: true, spellcheck: false, style: 'width:100%;box-sizing:border-box;font-family:monospace;font-size:12px', value: p.board || '' }));
	body.appendChild(bd);

	/* 返事・採用・見送り */
	const act = h('div', { class: 'card' }, h('h3', { text: '返事・採用・見送り' }));
	const ta = h('textarea', { rows: 3, placeholder: '提案者に見える返事（見送りには必須）', value: p.reply || '', style: 'width:100%;box-sizing:border-box' });
	act.appendChild(ta);
	const send = (data, okText) => api('/api/admin/pinball-lab/decide', Object.assign({ id: p.id }, data)).then((d) => {
		if (d.ok) {
			show({ name: 'detail', id: p.id });
			flash(okText + (d.tableError ? '（ただし台へは足せませんでした: ' + d.tableError + '）' : ''));
		} else setMsg(msg, errText(d));
		return d;
	});
	if (p.status === 'pending' || p.status === 'declined') {
		const nameIn = h('input', { type: 'text', value: p.adoptedName || p.title || '', style: 'width:14em;max-width:100%' });
		const cnt = h('span', { class: 'sub-text' });
		const upd = () => { cnt.textContent = ' ' + bytes(nameIn.value) + '/' + NAME_MAX_BYTES + ' バイト'; };
		nameIn.addEventListener('input', upd);
		upd();
		const tableIn = h('input', { type: 'number', min: 0, step: 1, placeholder: '（空なら追加しない）', style: 'width:11em' });
		act.appendChild(h('div', { class: 'kb-bar' }, h('label', null, '採用する盤の名前（直せます）: ', nameIn, cnt)));
		act.appendChild(h('div', { class: 'kb-bar' }, h('label', null, 'この台（サブゲーム番号）の選べる盤にも追加: ', tableIn),
			h('span', { class: 'sub-text', text: ' 選べる盤が 0 件の台は、台自身の盤を「もとの盤」として残してから足します。8 件まで。' })));
		act.appendChild(h('div', { class: 'sub-text', text: '盤のサブゲーム情報には名前の欄が無いので、名前は台の「選べる盤の名前」に使われます。台に足さない時の名前はこの画面の記録だけに残ります。' }));
		act.appendChild(h('div', { class: 'kb-bar' },
			h('button', { type: 'button', on: { click: () => {
				if (!confirm('「' + nameIn.value + '」を採用して、サブゲーム情報に盤を作ります。よろしいですか？（変更履歴から元に戻せます）')) return;
				send({ action: 'adopt', name: nameIn.value, reply: ta.value, tableId: tableIn.value === '' ? null : Number(tableIn.value) }, '採用しました');
			} } }, '採用する'),
			p.status === 'pending' ? h('button', { type: 'button', class: 'sub', on: { click: () => {
				if (!ta.value.trim()) { setMsg(msg, ERRORS.empty); return; }
				if (confirm('見送ります。返事は提案者に見えます。よろしいですか？')) send({ action: 'decline', reply: ta.value }, '見送りました');
			} } }, '見送る') : null,
			p.status === 'declined' ? h('button', { type: 'button', class: 'sub', on: { click: () => send({ action: 'reopen' }, '提案中に戻しました') } }, '提案中に戻す') : null));
	}
	act.appendChild(h('div', { class: 'kb-bar' },
		h('button', { type: 'button', class: 'sub', on: { click: () => send({ action: 'reply', reply: ta.value }, '返事を保存しました') } }, '返事だけ保存'),
		p.replyAt ? h('span', { class: 'sub-text', text: dateText(p.replyAt) + ' に返事済み' }) : null));
	act.appendChild(msg);
	body.appendChild(act);
}
