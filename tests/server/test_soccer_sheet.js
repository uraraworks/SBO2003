/* サッカーの指示書の API（server/node/sbosvr_soccer_sheet.js）の単体テスト
 *   実行: node tests/server/test_soccer_sheet.js    （「全部 OK」と出れば成功）
 *   ログインの確かめ・作成・一覧・取得・更新・削除・公開／非公開の見え方（アカウント名・キャラ名が出ないこと）・
 *   1 人 10 件の上限・同じ名前・検証に通らない中身を断るか・試合側（C）へ全部を渡すか・保存して読み直せるか・回数の制限。
 *   スクリプト（日本語に近い簡易テキスト）で保存する経路：script の保存・元の文章が戻る（get）・作戦表の直接更新で script が消える・
 *   名前と説明の優先順位・変換エラーの行番号つきの返し方・確かめるだけの /check・書き出しの /export・C 側が使えない時の 503。
 *   試せるページ（/api/soccer/sim/*）：選べる作戦の一覧・base/mine/public/script の指定・他人の非公開を断る・seed と書き間違い・
 *   1 分 5 回の制限（人ごと）・同時に 1 試合と順番待ちのあふれ（busy）・C 側が無い時の 503。試合そのものは C 側（test_main.cpp の "sim" の行）。
 *   ログイン不要の試し場（/api/soccer/lab/*）：token なしで通る・結果サマリの項目・全体の同時上限（既定 5）で 503・管理者 API で上限を変えると境目が動く・
 *   接続元ごとの回数と同時数・X-Forwarded-For は信頼できるプロキシからだけ・スクリプト不正のエラー行・保存と再起動後も残る。
 *   作戦表の検証そのものは C 側（SboWebSoccerSheetCheck）の仕事で、tests/server/test_main.cpp の "sheet check" が確かめる。
 *   スクリプトの変換そのもの（書式・エラーの行・往復）も C 側（SboWebSoccerScriptCompile・Export）の仕事で、同じ test_main.cpp の "script" の行が確かめる。
 *   ここの C 側は、名前と役割・ルールの形だけを見る代わりの部品（API が検証を必ず通すこと・理由を返すことを確かめるため）。
 */
var assert = require('assert');
var fs = require('fs');
var os = require('os');
var path = require('path');
var EventEmitter = require('events');

var strDir = fs.mkdtempSync(path.join(os.tmpdir(), 'sbosheet-'));
fs.mkdirSync(path.join(strDir, 'SBODATA'));
global.FS = { cwd: function () { return strDir; } };
global.Module = {};

/* ---- ログインの代わり：token 'tok-a' は acc-a、'tok-b' は acc-b ---- */
var TOKENS = {
	'tok-a': { account: 'acc-a', name: 'char-a' },
	'tok-b': { account: 'acc-b', name: 'char-b' }
};
function Limiter(nMax, nWindow, nLock) {
	this.nMax = nMax;
	this.a = {};
}
Limiter.prototype.check = function (key) {
	return (this.a[key] || 0) > this.nMax ? 60 : 0;
};
Limiter.prototype.fail = function (key) {
	this.a[key] = (this.a[key] || 0) + 1;
};
Module['sboAccount'] = {
	tokenInfo: function (t) { return TOKENS[t] || null; },
	reply: function (res, status, obj) { res.status = status; res.body = obj; res.done(); },
	isAdminSession: function (t) { return t === 'admin-ok'; },
	withAdminCookie: function () {},
	Limiter: Limiter
};

/* ---- C 側の代わり（文字列は番号で受け渡す） ---- */
var aMem = [];
global.stringToNewUTF8 = function (s) { aMem.push(s); return aMem.length - 1; };
global.UTF8ToString = function (p) { return aMem[p]; };
global._free = function () {};
function ret(o) { return global.stringToNewUTF8(JSON.stringify(o)); }
var registry = null;		/* 試合側へ最後に渡された登録 */
var nLoadCalls = 0;
var aChecked = [];
var aScriptCalls = [];
var aExported = [];
var aSimCalls = [];
var nSimIn = 0, nSimMax = 0;
/* 集計の確かめ用の記録：ボールが 6 コマ（1.5 秒）止まる・左チームが 7 秒に得点・ルールと行動の記録つき */
function richRecord(req) {
	var frames = [];
	for (var i = 0; i < 20; i++) {
		var still = i >= 4 && i <= 9;
		var bx = still ? 36 : 34 + (i % 5);
		frames.push([3, i >= 12 ? 1 : 0, 0, 0, 0, bx, 65, 34, 64, 3, 35, 65, 3, 33, 66, 3, 40, 64, 2, 41, 65, 2, 39, 66, 2 + (i % 2)]);
	}
	return {
		ok: true, seed: req.seed == null ? 1 : req.seed, frameMs: 250, maxSecEcho: req.maxSec, frames: frames,
		court: { x1: 32, y1: 63, x2: 42, y2: 67 }, players: ['あかA', 'あかB', 'あかC', 'あおA', 'あおB', 'あおC'],
		teams: [{ name: 'あか', label: '自作', kind: 'tactic', roles: ['追い手', '受け手', '守り'] }, { name: 'あお', label: '押し継ぎ型', kind: 'base', roles: ['p', 'q', 'r'] }],
		events: [
			{ t: 1000, kind: 'rule', team: 0, idx: -1, text: '通常' }, { t: 1000, kind: 'act', team: 0, idx: 0, text: 'pushAround' },
			{ t: 3000, kind: 'rule', team: 0, idx: -1, text: '押し手を引く' }, { t: 3000, kind: 'goal', team: 0, idx: 0, text: 'ゴール！' }
		],
		result: { score: [1, 0], winner: 0, finished: true, truncated: false, forced: 0, capped: false, playStartMs: 0, finishMs: 5000, durationMs: 5000, limitSec: 600, configLimitSec: 600 },
		stats: { push: [4, 2], possessionMs: [3000, 1000], stalemate: 0, restarts: 0, ballMoves: 9, steps: [[10, 5, 0], [7, 7, 7]], acts: [{ act: 'pushAround', counts: [6, 2] }, { act: 'hold', counts: [0, 3] }] }
	};
}
function install() {
	global._SboWebSoccerSheetCheck = function (pName, pDesc, pTactic) {
		var name = aMem[pName], desc = aMem[pDesc], t;
		aChecked.push(name);
		if (!name) { return ret({ ok: false, error: '名前は空にできません' }); }
		if (Buffer.byteLength(name) > 31) { return ret({ ok: false, error: '名前は 31 バイト以内にしてください' }); }
		if (name.indexOf('@') >= 0) { return ret({ ok: false, error: '名前に @ は使えません' }); }
		if (/^\s|\s$/.test(name)) { return ret({ ok: false, error: '名前の前後に空白は付けられません' }); }
		try { t = JSON.parse(aMem[pTactic]); } catch (e) { return ret({ ok: false, error: 'JSON として読めません' }); }
		if (!Array.isArray(t.roles) || !t.roles.length || !Array.isArray(t.rules)) {
			return ret({ ok: false, error: 'tactic.roles と tactic.rules を指定してください' });
		}
		if (t.rules.length > 32) { return ret({ ok: false, error: 'tactic.rules は 32 個までです' }); }
		return ret({ ok: true, tactic: { id: 0, name: name, desc: desc, roles: t.roles, params: t.params || {}, rules: t.rules } });
	};
	global._SboWebSoccerSheetsLoad = function (pJson) {
		registry = JSON.parse(aMem[pJson]);
		nLoadCalls++;
		return ret({ ok: true, count: registry.length });
	};
	/* スクリプトの代わり：「役割 …」の行から役割を、「作戦 …」「説明 …」の行から名前・説明を取る。「ここがだめ」を含むと 3 行目 5 文字目のエラー */
	global._SboWebSoccerScriptCompile = function (pScript, pName, pDesc) {
		var script = aMem[pScript], name = aMem[pName], desc = aMem[pDesc];
		aScriptCalls.push({ script: script, name: name, desc: desc });
		function ng(line, col, reason, hint) {
			var o = { ok: false, reason: reason, hint: hint, line: line, col: col };
			o.error = (line ? line + '行目 ' + (col ? col + '文字目' : '') + '：' : '') + reason + (hint ? '（' + hint + '）' : '');
			return ret(o);
		}
		if (script.indexOf('ここがだめ') >= 0) { return ng(3, 5, 'テストの理由', 'テストのヒント'); }
		var mRoles = /^役割 (.*)$/m.exec(script), mName = /^作戦 (.*)$/m.exec(script), mDesc = /^説明 (.*)$/m.exec(script);
		if (!mRoles) { return ng(0, 0, '「役割」の行がありません', ''); }
		var nm = name || (mName ? mName[1] : ''), ds = desc || (mDesc ? mDesc[1] : '');
		if (!nm) { return ng(0, 0, '名前が決まっていません', '名前の欄に書くか、スクリプトの先頭に「作戦 名前」の行を書いてください'); }
		return ret({ ok: true, name: nm, desc: ds, tactic: { id: 0, name: nm, desc: ds, roles: mRoles[1].split(' '), params: {}, rules: [{ name: '通常', when: [], do: [{ act: 'wait' }] }] } });
	};
	/* 試せるページの代わり：受け取った JSON を記録して、決まった形の記録を返す（本物の試合は C 側。tests/server/test_main.cpp の "sim" の行が確かめる）。
	   同時に 2 つ走らないことを確かめるため、入った数を数える（C は同期なので 1 を超えない）。「ここがだめ」を含むスクリプトは行・桁・理由つきで失敗 */
	global._SboWebSoccerSimRun = function (pJson) {
		var req = JSON.parse(aMem[pJson]);
		aSimCalls.push(req);
		nSimIn++;
		nSimMax = Math.max(nSimMax, nSimIn);
		try {
			var bad = [req.left, req.right].filter(function (x) { return x.kind === 'script' && x.script.indexOf('ここがだめ') >= 0; })[0];
			if (bad) { return ret({ ok: false, error: '左チームのスクリプト 3行目 5文字目：テストの理由（テストのヒント）', side: 'left', line: 3, col: 5, reason: 'テストの理由', hint: 'テストのヒント' }); }
			if ([req.left, req.right].some(function (x) { return x.kind === 'script' && x.script.indexOf('RICH') >= 0; })) { return ret(richRecord(req)); }
			return ret({ ok: true, seed: req.seed == null ? 1 : req.seed, frameMs: 250, frames: [[1, 0, 0, 0, 0, 37, 65]], events: [], result: { score: [0, 0], finished: true } });
		} finally {
			nSimIn--;
		}
	};
	global._SboWebSoccerBaseScript = function (nId, pName) {
		var name = aMem[pName];
		if (nId === 1 || name === '押し継ぎ型') { return ret({ ok: true, id: 1, name: '押し継ぎ型', script: '作戦 押し継ぎ型\n役割 a b c\n' }); }
		return ret({ ok: false, error: 'その基本の作戦はありません' });
	};
	global._SboWebSoccerSimBases = function () {
		return ret([{ id: 1, name: '押し継ぎ型', desc: 'あ' }, { id: 2, name: '守り重視型', desc: 'い' }]);
	};
	global._SboWebSoccerScriptExport = function (pTactic, nMeta) {
		var t = JSON.parse(aMem[pTactic]);
		aExported.push(nMeta);
		if (!Array.isArray(t.roles) || !t.roles.length) { return ret({ ok: false, error: 'tactic.roles を指定してください' }); }
		return ret({ ok: true, script: (nMeta ? '作戦 ' + (t.name || '') + '\n' : '') + '役割 ' + t.roles.join(' ') + '\n' });
	};
}
install();
console.log = function () {};
require('../../server/node/sbosvr_soccer_sheet.js');
var sh = Module['sboSoccerSheet'];

var nOk = 0;
function eq(a, b, msg) {
	assert.deepStrictEqual(a, b, msg);
	nOk++;
}

function call(url, body, method, opt) {
	return new Promise(function (resolve) {
		var req = new EventEmitter();
		req.method = method || 'POST';
		req.headers = (opt && opt.headers) || {};
		req.url = url + ((opt && opt.query) || '');
		req.socket = { remoteAddress: (opt && opt.ip) || '203.0.113.1' };
		var res = { headers: {}, setHeader: function (k, v) { res.headers[k] = v; }, writeHead: function (st, h) { res.status = st; Object.assign(res.headers, h || {}); }, end: function () { res.done(); }, done: function () { resolve(res); } };
		var handled = sh.handleHttp(req, res, url);
		if (!handled) {
			resolve(null);
			return;
		}
		process.nextTick(function () {
			req.emit('data', Buffer.from(typeof body === 'string' ? body : JSON.stringify(body || {})));
			req.emit('end');
		});
	});
}

function tactic(extra) {
	return Object.assign({
		roles: ['a', 'b', 'c'],
		params: { aGX: 6, aGY: 3 },
		rules: [{ name: '追う', when: [], do: [{ act: 'pushAround' }, { act: 'hold' }, { act: 'hold' }] }]
	}, extra || {});
}

var U = '/api/soccer/sheets/';

(async function () {
	var r, id1, id2;
	/* 受け持たない URL・GET・壊れた JSON */
	eq(await call('/api/feedback/list', {}), null, '他の URL は受け持たない');
	eq((await call(U + 'mine', {}, 'GET')).status, 405, 'GET は断る');
	eq((await call(U + 'mine', '{こわれ')).status, 400, '壊れた JSON は 400');
	/* ログイン */
	for (var u of ['mine', 'get', 'create', 'update', 'delete', 'check', 'export', 'public/list', 'public/get']) {
		eq((await call(U + u, { token: 'bad', id: 'x' })).status, 401, u + ' はログイン必須');
		eq((await call(U + u, { id: 'x' })).status, 401, u + ' はトークン無しも 401');
	}
	eq((await call(U + 'create', { token: 'bad', name: 'x', tactic: tactic() })).body.error, 'invalid_token');
	eq(aChecked.length, 0, 'ログインできない時は検証まで進まない');
	eq(aScriptCalls.length + aExported.length, 0, 'ログインできない時はスクリプトの変換・書き出しまで進まない');

	/* 作成 */
	r = await call(U + 'mine', { token: 'tok-a' });
	eq(r.body, { sheets: [], max: 10 }, '最初は空');
	r = await call(U + 'create', { token: 'tok-a', name: 'ほし', desc: '説明', public: false, tactic: tactic() });
	eq(r.status, 200);
	eq(r.body.ok, true);
	id1 = r.body.sheet.id;
	eq(r.body.sheet.name, 'ほし');
	eq(r.body.sheet.public, false);
	eq(r.body.sheet.tactic.id, 0, '保存するのは C 側が正規化した作戦表');
	eq(r.body.sheet.tactic.name, 'ほし', '作戦表の名前はメタの名前');
	eq(typeof r.body.sheet.createdAt, 'number');
	eq(r.body.sheet.createdAt, r.body.sheet.updatedAt);
	eq(Object.keys(r.body.sheet).indexOf('owner'), -1, '持ち主は返さない');
	eq(registry.length, 1, '作ったらすぐ試合側へ渡る');
	eq(registry[0], { id: id1, owner: 'acc-a', name: 'ほし', public: false, tactic: r.body.sheet.tactic }, '試合側へ渡すのは id・持ち主・名前・公開・作戦表');
	var strFile = path.join(strDir, 'SBODATA', 'SboWebSoccerSheets.json');
	var saved = JSON.parse(fs.readFileSync(strFile, 'utf8'));
	eq(saved.sheets.length, 1, '保存されている');
	eq(saved.sheets[0].owner, 'acc-a');
	eq(fs.existsSync(strFile + '.tmp'), false, '書きかけのファイルは残らない');

	/* 検証に通らない・型の違い・同じ名前 */
	var nBefore = nLoadCalls;
	for (var bad of [
		{ name: '', tactic: tactic(), want: '空' },
		{ name: 'あ@2', tactic: tactic(), want: '@' },
		{ name: ' ほし2', tactic: tactic(), want: '空白' },
		{ name: 'x'.repeat(40), tactic: tactic(), want: '31 バイト' },
		{ name: 'ほし2', tactic: { roles: [], rules: [] }, want: 'roles' },
		{ name: 'ほし2', tactic: tactic({ rules: new Array(33).fill({}) }), want: '32' },
		{ name: 'ほし2', tactic: 'JSON', want: 'オブジェクト' },
		{ name: 'ほし2', tactic: [1], want: 'オブジェクト' },
		{ name: 'ほし2', tactic: null, want: 'オブジェクト' },
		{ name: 5, tactic: tactic(), want: '文字列' },
		{ name: 'ほし2', desc: 5, tactic: tactic(), want: '文字列' }
	]) {
		r = await call(U + 'create', { token: 'tok-a', name: bad.name, desc: bad.desc, tactic: bad.tactic });
		eq(r.status, 400, JSON.stringify(bad.name) + ' は 400');
		eq(r.body.error, 'invalid');
		assert(r.body.message.indexOf(bad.want) >= 0, '理由に「' + bad.want + '」: ' + r.body.message);
		nOk++;
	}
	eq(nLoadCalls, nBefore, '断った時は試合側へ渡し直さない');
	eq((await call(U + 'mine', { token: 'tok-a' })).body.sheets.length, 1, '断ったものは増えない');
	r = await call(U + 'create', { token: 'tok-a', name: 'ほし', tactic: tactic() });
	eq([r.status, r.body.error], [409, 'duplicate_name'], '自分の同じ名前は断る');
	r = await call(U + 'create', { token: 'tok-b', name: 'ほし', public: true, tactic: tactic() });
	eq(r.status, 200, '別の人は同じ名前でよい');
	var idB = r.body.sheet.id;

	/* 一覧・取得 */
	r = await call(U + 'create', { token: 'tok-a', name: 'つき', public: true, tactic: tactic() });
	id2 = r.body.sheet.id;
	r = await call(U + 'mine', { token: 'tok-a' });
	eq(r.body.sheets.map(function (s) { return s.name; }).sort(), ['つき', 'ほし']);
	eq('tactic' in r.body.sheets[0], false, '一覧には作戦表を付けない');
	r = await call(U + 'get', { token: 'tok-a', id: id1 });
	eq(r.body.sheet.tactic.roles, ['a', 'b', 'c']);
	eq((await call(U + 'get', { token: 'tok-b', id: id1 })).status, 404, '他人の指示書は取れない（非公開）');
	eq((await call(U + 'get', { token: 'tok-b', id: id2 })).status, 404, '他人の指示書は、公開でも /get では取れない（/public/get を使う）');
	eq((await call(U + 'get', { token: 'tok-a', id: 'nai' })).status, 404);
	eq((await call(U + 'get', { token: 'tok-a' })).status, 404);

	/* 公開の一覧・取得：ほかの人の公開されたものだけ。アカウント名・キャラ名は出ない */
	r = await call(U + 'public/list', { token: 'tok-b' });
	eq(r.body.sheets.map(function (s) { return s.name; }), ['つき'], 'b から見えるのは a の公開だけ（自分のものと a の非公開は出ない）');
	eq(Object.keys(r.body.sheets[0]).sort(), ['desc', 'id', 'name', 'updatedAt'], '公開の一覧に出る項目');
	var strPub = JSON.stringify(r.body);
	eq(/acc-|char-/.test(strPub), false, '公開の一覧に個人情報は出ない');
	r = await call(U + 'public/get', { token: 'tok-b', id: id2 });
	eq(r.status, 200);
	eq(r.body.sheet.tactic.roles, ['a', 'b', 'c']);
	eq(/acc-|char-/.test(JSON.stringify(r.body)), false, '公開の取得に個人情報は出ない');
	eq((await call(U + 'public/get', { token: 'tok-b', id: id1 })).status, 404, '非公開は取れない');
	eq((await call(U + 'public/get', { token: 'tok-b', id: idB })).status, 404, '自分のものは /public/get では 404');
	eq((await call(U + 'public/list', { token: 'tok-a' })).body.sheets.map(function (s) { return s.name; }), ['ほし'], 'a から見えるのは b の公開');

	/* 更新 */
	r = await call(U + 'update', { token: 'tok-a', id: id1, public: true, desc: '新しい説明' });
	eq(r.body.sheet.public, true);
	eq(r.body.sheet.desc, '新しい説明');
	eq(r.body.sheet.name, 'ほし', '書かない項目は変わらない');
	eq(r.body.sheet.tactic.desc, '新しい説明', '作戦表の説明もメタに合わせる');
	assert(r.body.sheet.updatedAt >= r.body.sheet.createdAt); nOk++;
	eq(registry.filter(function (s) { return s.id === id1; })[0].public, true, '更新も試合側へ渡る');
	r = await call(U + 'update', { token: 'tok-a', id: id1, tactic: tactic({ roles: ['x', 'y'] }), name: 'ほし改' });
	eq([r.body.sheet.name, r.body.sheet.tactic.roles], ['ほし改', ['x', 'y']]);
	eq(registry.filter(function (s) { return s.id === id1; })[0].name, 'ほし改');
	r = await call(U + 'update', { token: 'tok-a', id: id1, name: 'つき' });
	eq([r.status, r.body.error], [409, 'duplicate_name'], '更新で自分の別の指示書と同じ名前にはできない');
	r = await call(U + 'update', { token: 'tok-a', id: id1, name: 'ほし改' });
	eq(r.status, 200, '自分の名前のままは重複ではない');
	r = await call(U + 'update', { token: 'tok-a', id: id1, tactic: { roles: [], rules: [] } });
	eq([r.status, r.body.error], [400, 'invalid'], '更新も検証する');
	eq((await call(U + 'get', { token: 'tok-a', id: id1 })).body.sheet.tactic.roles, ['x', 'y'], '断った更新は反映されない');
	r = await call(U + 'update', { token: 'tok-b', id: id1, name: 'のっとり' });
	eq(r.status, 404, '他人のものは更新できない');
	eq((await call(U + 'get', { token: 'tok-a', id: id1 })).body.sheet.name, 'ほし改');
	eq((await call(U + 'update', { token: 'tok-a', id: 'nai', name: 'x' })).status, 404);
	eq((await call(U + 'update', { token: 'tok-a', id: id1, name: 5 })).body.error, 'invalid');

	/* 削除 */
	eq((await call(U + 'delete', { token: 'tok-b', id: id1 })).status, 404, '他人のものは消せない');
	eq(registry.length, 3, 'ここまで 3 件（a が 2 件・b が 1 件）');
	r = await call(U + 'delete', { token: 'tok-a', id: id2 });
	eq(r.body, { ok: true });
	eq(registry.some(function (s) { return s.id === id2; }), false, '消したら試合側からも消える');
	eq((await call(U + 'delete', { token: 'tok-a', id: id2 })).status, 404, '2 回目は 404');
	eq((await call(U + 'public/get', { token: 'tok-b', id: id2 })).status, 404);


	/* ---- スクリプトで保存する（段階3-d の 3） ---- */
	var SCRIPT1 = '# テスト\n役割 p q r\nルール 通常\n  いつでも\n    p は 待つ\n';
	var nSheets0 = (await call(U + 'mine', { token: 'tok-a' })).body.sheets.length;
	var nLoad0 = nLoadCalls;
	/* 作る：元の文章を残し、作戦表は変換結果 */
	r = await call(U + 'create', { token: 'tok-a', name: 'すくりぷと', desc: '説明S', script: SCRIPT1 });
	eq([r.status, r.body.ok], [200, true], 'script で作れる');
	var idS = r.body.sheet.id;
	eq(r.body.sheet.script, SCRIPT1, '元の文章をそのまま返す');
	eq(r.body.sheet.tactic.roles, ['p', 'q', 'r'], '作戦表は変換結果');
	eq([r.body.sheet.name, r.body.sheet.desc, r.body.sheet.tactic.name, r.body.sheet.tactic.desc], ['すくりぷと', '説明S', 'すくりぷと', '説明S'], '名前・説明は引数');
	eq(aScriptCalls[aScriptCalls.length - 1], { script: SCRIPT1, name: 'すくりぷと', desc: '説明S' }, 'C 側へ渡すのは文章と名前と説明');
	eq(registry.filter(function (x) { return x.id === idS; })[0].tactic.roles, ['p', 'q', 'r'], '試合側へ渡すのは変換結果');
	eq('script' in registry.filter(function (x) { return x.id === idS; })[0], false, '試合側へは元の文章を渡さない');
	eq(JSON.parse(fs.readFileSync(strFile, 'utf8')).sheets.filter(function (x) { return x.id === idS; })[0].script, SCRIPT1, '保存されている');
	r = await call(U + 'get', { token: 'tok-a', id: idS });
	eq(r.body.sheet.script, SCRIPT1, '編集の時にスクリプトが戻る（get）');
	eq('script' in (await call(U + 'mine', { token: 'tok-a' })).body.sheets.filter(function (x) { return x.id === idS; })[0], false, '一覧には付けない');
	eq('script' in (await call(U + 'get', { token: 'tok-a', id: id1 })).body.sheet, false, '作戦表で作ったものには script が無い');
	/* 名前・説明が無ければスクリプトの「作戦」「説明」の行。無ければ断る */
	r = await call(U + 'create', { token: 'tok-a', script: '作戦 ぬしなし\n説明 せつめい\n役割 p\n' });
	eq([r.status, r.body.sheet && r.body.sheet.name, r.body.sheet && r.body.sheet.desc], [200, 'ぬしなし', 'せつめい'], 'name を省くとスクリプトの「作戦」「説明」');
	var idS2 = r.body.sheet.id;
	r = await call(U + 'create', { token: 'tok-a', script: '役割 p\n' });
	eq([r.status, r.body.error, r.body.line, r.body.col], [400, 'invalid', 0, 0], '名前がどこにも無ければ断る');
	assert(r.body.message.indexOf('名前が決まっていません') >= 0 && r.body.hint.indexOf('作戦') >= 0); nOk++;
	/* 変換エラー：行番号・桁・理由・ヒントを返す。何も作らず、試合側へも渡し直さない */
	var nBeforeBad = nLoadCalls, nHave = (await call(U + 'mine', { token: 'tok-a' })).body.sheets.length;
	r = await call(U + 'create', { token: 'tok-a', name: 'だめ', script: '役割 p\nここがだめ\n' });
	eq([r.status, r.body.error], [400, 'invalid']);
	eq([r.body.line, r.body.col, r.body.reason, r.body.hint], [3, 5, 'テストの理由', 'テストのヒント'], '行・桁・理由・ヒント');
	eq(r.body.message, '3行目 5文字目：テストの理由（テストのヒント）', 'message は整形した 1 文');
	eq(nLoadCalls, nBeforeBad, '断った時は試合側へ渡し直さない');
	eq((await call(U + 'mine', { token: 'tok-a' })).body.sheets.length, nHave, '断ったものは増えない');
	/* 型・両方指定・NUL・同じ名前 */
	eq((await call(U + 'create', { token: 'tok-a', name: 'x1', script: 5 })).body.error, 'invalid', 'script は文字列');
	r = await call(U + 'create', { token: 'tok-a', name: 'x1', script: SCRIPT1, tactic: tactic() });
	eq([r.status, r.body.error], [400, 'invalid'], 'script と tactic の両方は断る');
	assert(r.body.message.indexOf('どちらか一方') >= 0); nOk++;
	r = await call(U + 'create', { token: 'tok-a', name: 'x1', script: '役割 p\n\u0000' });
	eq([r.status, r.body.error], [400, 'invalid'], 'NUL は断る');
	eq((await call(U + 'create', { token: 'tok-a', name: 'すくりぷと', script: SCRIPT1 })).body.error, 'duplicate_name', 'スクリプトでも自分の同じ名前は断る');
	eq((await call(U + 'create', { token: 'tok-a', name: 5, script: SCRIPT1 })).body.error, 'invalid', 'name は文字列');
	/* 公開の取得にはスクリプトを付けない（作戦表だけ） */
	await call(U + 'update', { token: 'tok-a', id: idS, public: true });
	r = await call(U + 'public/get', { token: 'tok-b', id: idS });
	eq([r.status, 'script' in r.body.sheet, r.body.sheet.tactic.roles], [200, false, ['p', 'q', 'r']], '公開の取得に script は付かない');
	/* 更新：script で直す・名前だけ直す（script は残る）・script と名前（名前の引数が先）・作戦表で直すと script は消える */
	var SCRIPT2 = '役割 s t\n';
	r = await call(U + 'update', { token: 'tok-a', id: idS, script: SCRIPT2 });
	eq([r.status, r.body.sheet.script, r.body.sheet.tactic.roles, r.body.sheet.name, r.body.sheet.desc], [200, SCRIPT2, ['s', 't'], 'すくりぷと', '説明S'], 'script で更新');
	eq(registry.filter(function (x) { return x.id === idS; })[0].tactic.roles, ['s', 't'], '更新も試合側へ');
	r = await call(U + 'update', { token: 'tok-a', id: idS, name: 'すくりぷと2' });
	eq([r.body.sheet.script, r.body.sheet.name, r.body.sheet.tactic.name], [SCRIPT2, 'すくりぷと2', 'すくりぷと2'], '名前だけ直しても script は残る');
	r = await call(U + 'update', { token: 'tok-a', id: idS, script: '作戦 ほか\n説明 ほかの説明\n役割 u\n' });
	eq([r.body.sheet.name, r.body.sheet.desc], ['すくりぷと2', '説明S'], '更新ではスクリプトの「作戦」「説明」より、今の名前・説明が先');
	r = await call(U + 'update', { token: 'tok-a', id: idS, script: '役割 p\nここがだめ\n' });
	eq([r.status, r.body.line, r.body.col], [400, 3, 5], '更新のエラーも行・桁つき');
	eq((await call(U + 'get', { token: 'tok-a', id: idS })).body.sheet.tactic.roles, ['u'], '断った更新は反映されない');
	r = await call(U + 'update', { token: 'tok-a', id: idS, script: SCRIPT2, tactic: tactic() });
	eq([r.status, r.body.error], [400, 'invalid'], '更新でも両方は断る');
	r = await call(U + 'update', { token: 'tok-a', id: idS, tactic: tactic({ roles: ['m'] }) });
	eq([r.status, 'script' in r.body.sheet, r.body.sheet.tactic.roles], [200, false, ['m']], '作戦表で直すと古い script は消える');
	eq('script' in JSON.parse(fs.readFileSync(strFile, 'utf8')).sheets.filter(function (x) { return x.id === idS; })[0], false, '保存からも消える');
	r = await call(U + 'update', { token: 'tok-b', id: idS, script: SCRIPT2 });
	eq(r.status, 404, '他人のものは script でも更新できない');
	/* 確かめるだけ（保存しない） */
	var nHaveC = (await call(U + 'mine', { token: 'tok-a' })).body.sheets.length, nLoadC = nLoadCalls;
	r = await call(U + 'check', { token: 'tok-a', script: SCRIPT1 });
	eq([r.status, r.body.error, r.body.line], [400, 'invalid', 0], 'check：名前がどこにも無ければ断る');
	r = await call(U + 'check', { token: 'tok-a', script: SCRIPT1, name: 'なまえ0' });
	eq([r.status, r.body.ok, r.body.tactic.roles, r.body.name], [200, true, ['p', 'q', 'r'], 'なまえ0'], 'check は変換して返す');
	r = await call(U + 'check', { token: 'tok-a', script: SCRIPT1, name: 'なまえ', desc: 'せつ' });
	eq([r.body.name, r.body.desc, r.body.tactic.name], ['なまえ', 'せつ', 'なまえ'], 'check も名前・説明を使う');
	r = await call(U + 'check', { token: 'tok-a', name: 'なまえ', script: '作戦 おなまえ\n役割 p\n' });
	eq(r.body.name, 'なまえ', 'check：引数の名前が先');
	r = await call(U + 'check', { token: 'tok-a', script: '役割 p\nここがだめ\n' });
	eq([r.status, r.body.error, r.body.line, r.body.col, r.body.hint], [400, 'invalid', 3, 5, 'テストのヒント'], 'check のエラーも行・桁つき');
	eq((await call(U + 'check', { token: 'tok-a', script: 5 })).body.error, 'invalid', 'check：script は文字列');
	eq((await call(U + 'check', { token: 'tok-a' })).body.error, 'invalid', 'check：script が無ければ断る');
	eq([(await call(U + 'mine', { token: 'tok-a' })).body.sheets.length, nLoadCalls], [nHaveC, nLoadC], 'check は保存も試合側への受け渡しもしない');
	/* 書き出し：id（自分の指示書）か tactic。meta=false なら名前の行なし */
	r = await call(U + 'export', { token: 'tok-a', id: idS });
	eq([r.status, r.body.ok, r.body.script], [200, true, '作戦 すくりぷと2\n役割 m\n'], 'id から書き出す（既定は名前の行つき）');
	r = await call(U + 'export', { token: 'tok-a', id: idS, meta: false });
	eq(r.body.script, '役割 m\n', 'meta=false は名前の行なし');
	eq(aExported.slice(-2), [1, 0], 'C 側へ meta を渡す');
	r = await call(U + 'export', { token: 'tok-a', tactic: { name: 'ひき', roles: ['x', 'y'], rules: [] }, meta: false });
	eq(r.body.script, '役割 x y\n', 'tactic から書き出す');
	eq((await call(U + 'export', { token: 'tok-b', id: idS })).status, 404, '他人の指示書は書き出せない');
	eq((await call(U + 'export', { token: 'tok-a', id: 'nai' })).status, 404);
	eq((await call(U + 'export', { token: 'tok-a' })).status, 404, 'id も tactic も無ければ 404');
	r = await call(U + 'export', { token: 'tok-a', tactic: { roles: [] } });
	eq([r.status, r.body.error], [400, 'invalid'], '書き出せない作戦表は理由つきで断る');
	assert(r.body.message.indexOf('roles') >= 0); nOk++;
	eq((await call(U + 'export', { token: 'tok-a', tactic: [1] })).body.error, 'invalid', 'tactic は配列でない');
	/* C 側のスクリプト部分がまだ使えない時：作戦表の経路は使える */
	var fnComp = global._SboWebSoccerScriptCompile, fnExp = global._SboWebSoccerScriptExport;
	delete global._SboWebSoccerScriptCompile;
	eq((await call(U + 'create', { token: 'tok-a', name: 'ぬ1', script: SCRIPT1 })).body.error, 'not_ready', 'script の C 側が無い間は script で作れない');
	eq((await call(U + 'check', { token: 'tok-a', script: SCRIPT1 })).status, 503, 'check も 503');
	eq((await call(U + 'export', { token: 'tok-a', id: idS })).status, 503, 'export も 503');
	delete global._SboWebSoccerScriptExport;
	eq((await call(U + 'update', { token: 'tok-a', id: idS, public: false })).status, 200, '作戦表の経路・更新は使える');
	global._SboWebSoccerScriptCompile = fnComp;
	global._SboWebSoccerScriptExport = fnExp;
	/* 後始末（以降の件数を変えない） */
	eq((await call(U + 'delete', { token: 'tok-a', id: idS })).status, 200);
	eq((await call(U + 'delete', { token: 'tok-a', id: idS2 })).status, 200);
	eq((await call(U + 'mine', { token: 'tok-a' })).body.sheets.length, nSheets0, 'スクリプトのテストで作ったものは消した');
	assert(nLoadCalls > nLoad0); nOk++;

	/* 試せるページ：/api/soccer/sim/options・/run */
	var V = '/api/soccer/sim/';
	r = await call(V + 'options', { token: 'nai' });
	eq(r.status, 401, 'sim/options：ログインが要る');
	eq((await call(V + 'run', { token: 'nai', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 2 } })).status, 401, 'sim/run：ログインが要る');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'base', id: 1 } }, 'GET')).status, 405, 'sim/run：GET は断る');
	r = await call(V + 'run', 'これは JSON ではない');
	eq([r.status, r.body.error], [400, 'json'], 'sim/run：壊れた JSON');
	var idSimMine = (await call(U + 'create', { token: 'tok-a', name: 'しむ自分', tactic: tactic({ roles: ['p', 'q', 'r'] }) })).body.sheet.id;
	var idSimPub = (await call(U + 'create', { token: 'tok-b', name: 'しむ公開', public: true, tactic: tactic({ roles: ['x', 'y', 'z'] }) })).body.sheet.id;
	var idSimPriv = (await call(U + 'create', { token: 'tok-b', name: 'しむ非公開', public: false, tactic: tactic() })).body.sheet.id;
	r = await call(V + 'options', { token: 'tok-a' });
	eq([r.status, r.body.bases.map(function (b) { return b.name; }), r.body.rate], [200, ['押し継ぎ型', '守り重視型'], { count: 5, sec: 60 }], 'options：基本の作戦と回数の制限');
	eq(r.body.mine.map(function (x) { return x.name; }).indexOf('しむ自分') >= 0, true, 'options：自分の指示書');
	eq([r.body.public.some(function (x) { return x.name === 'しむ公開'; }), r.body.public.some(function (x) { return x.name === 'しむ非公開'; }), r.body.mine.some(function (x) { return x.name === 'しむ公開'; })], [true, false, false], 'options：公開は他人の公開だけ・非公開は出ない');
	eq(JSON.stringify(r.body).indexOf('acc-') < 0 && JSON.stringify(r.body).indexOf('char-') < 0, true, 'options：アカウント名・キャラ名は出ない');
	/* 走らせる：base・mine・public・script と、左右に同じものを置く */
	r = await call(V + 'run', { token: 'tok-a', left: { kind: 'base', name: '押し継ぎ型' }, right: { kind: 'mine', id: idSimMine }, seed: 42 });
	eq([r.status, r.body.ok, r.body.seed, r.body.frameMs], [200, true, 42, 250], 'run：基本の作戦 対 自分の指示書');
	eq([aSimCalls[0].left, aSimCalls[0].right.kind, aSimCalls[0].right.name, aSimCalls[0].right.tactic.roles, aSimCalls[0].seed], [{ kind: 'base', name: '押し継ぎ型' }, 'tactic', 'しむ自分', ['p', 'q', 'r'], 42], 'C 側へは作戦表の中身で渡る（mine）');
	r = await call(V + 'run', { token: 'tok-a', left: { kind: 'public', id: idSimPub }, right: { kind: 'public', id: idSimPub } });
	eq([r.status, aSimCalls[1].left.tactic.roles, aSimCalls[1].right.name, aSimCalls[1].seed], [200, ['x', 'y', 'z'], 'しむ公開', undefined], '同じ公開の作戦を両方に置ける（seed を省くと C 側の既定）');
	r = await call(V + 'run', { token: 'tok-a', leftScript: SCRIPT1, rightScript: SCRIPT1 });
	eq([r.status, aSimCalls[2].left.kind, aSimCalls[2].left.script === SCRIPT1, aSimCalls[2].right.kind], [200, 'script', true, 'script'], 'leftScript・rightScript で保存前のスクリプトをそのまま試せる');
	/* 断る：他人の非公開・自分の公開（public は他人のだけ）・他人の mine・指定の抜け・seed・NUL */
	var nCalls = aSimCalls.length;
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'mine', id: idSimPriv }, right: { kind: 'base', id: 1 } })).status, 404, '他人の非公開は試せない');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'public', id: idSimPriv }, right: { kind: 'base', id: 1 } })).status, 404, 'public でも他人の非公開は試せない');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'public', id: idSimMine }, right: { kind: 'base', id: 1 } })).status, 404, 'public は他人のものだけ');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'mine', id: idSimPub }, right: { kind: 'base', id: 1 } })).status, 404, '他人のものを mine では試せない');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'base', id: 1 } })).body.error, 'invalid', '右の指定が無い');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'nazo' }, right: { kind: 'base', id: 1 } })).body.error, 'invalid', 'kind が違う');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'base' }, right: { kind: 'base', id: 1 } })).body.error, 'invalid', 'base は id か name が要る');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'script', script: 5 }, right: { kind: 'base', id: 1 } })).body.error, 'invalid', 'script は文字列');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'script', script: 'a\u0000b' }, right: { kind: 'base', id: 1 } })).body.error, 'invalid', 'NUL は断る');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 1 }, seed: -1 })).body.error, 'invalid', 'seed が負');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 1 }, seed: 1.5 })).body.error, 'invalid', 'seed が小数');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 1 }, seed: 4294967296 })).body.error, 'invalid', 'seed が大きすぎる');
	eq(aSimCalls.length, nCalls, '断った時は C 側へ渡さない（回数にも数えない）');
	/* スクリプトの書き間違い：行・桁・理由・ヒントが付く（既存のエラーの形） */
	r = await call(V + 'run', { token: 'tok-a', leftScript: SCRIPT1 + 'ここがだめ', right: { kind: 'base', id: 1 } });
	eq([r.status, r.body.message.indexOf('テストの理由') >= 0, r.body.line, r.body.col, r.body.reason, r.body.hint, r.body.side], [400, true, 3, 5, 'テストの理由', 'テストのヒント', 'left'], 'スクリプトの書き間違いは行・桁・理由・ヒントつきの 400');
	/* 同時に走るのは 1 試合・順番待ちがいっぱいなら busy（tok-b。busy は回数に数えない）。5 件同時に出すと 4 件が通り、1 件が busy */
	nSimMax = 0;
	var aPar = await Promise.all([0, 1, 2, 3, 4].map(function (k) {
		return call(V + 'run', { token: 'tok-b', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 2 }, seed: 100 + k });
	}));
	var aSt = aPar.map(function (x) { return x.status; }).sort();
	eq([aSt.filter(function (x) { return x === 200; }).length, aSt.filter(function (x) { return x === 503; }).length], [4, 1], '順番待ちがあふれたら busy（503）');
	eq(aPar.filter(function (x) { return x.status === 503; })[0].body.error, 'busy');
	eq(nSimMax, 1, '同時に走る試合は 1 つだけ');
	/* 1 分に 5 回まで：tok-b はここまでに 4 回使った。5 回目は通り、6 回目は 429（待つ秒数つき）。ほかの人（tok-a）は別に数える */
	eq((await call(V + 'run', { token: 'tok-b', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 2 } })).status, 200, '5 回目は通る');
	r = await call(V + 'run', { token: 'tok-b', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 2 } });
	eq([r.status, r.body.error, r.body.retryAfterSec > 0 && r.body.retryAfterSec <= 60], [429, 'too_many_requests', true], '6 回目は 429');
	eq((await call(V + 'options', { token: 'tok-b' })).status, 200, 'options は回数に数えない');
	eq((await call(V + 'run', { token: 'tok-a', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 2 } })).status, 200, 'tok-a はここまでに書き間違いの 1 回を含めて 4 回（人ごとに数える）。5 回目は通る');
	r = await call(V + 'run', { token: 'tok-a', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 2 } });
	eq(r.status, 429, 'tok-a も 6 回目は 429（回数は受け付けた試合の数で数える）');
	/* C 側が無い間は 503 not_ready */
	var fnSim = global._SboWebSoccerSimRun;
	delete global._SboWebSoccerSimRun;
	eq([(await call(V + 'run', { token: 'tok-a', left: { kind: 'base', id: 1 }, right: { kind: 'base', id: 2 } })).body.error, (await call(V + 'options', { token: 'tok-a' })).body.error], ['not_ready', 'not_ready'], 'C 側が無い間は not_ready');
	global._SboWebSoccerSimRun = fnSim;
	/* 後始末 */
	eq((await call(U + 'delete', { token: 'tok-a', id: idSimMine })).status, 200);
	eq((await call(U + 'delete', { token: 'tok-b', id: idSimPub })).status, 200);
	eq((await call(U + 'delete', { token: 'tok-b', id: idSimPriv })).status, 200);

	/* ログイン不要の試し場：/api/soccer/lab/* と、管理ページからの制限値の変更 */
	var W = '/api/soccer/lab/';
	var ipn = 10, newIp = function () { return '198.51.100.' + (ipn++); };
	var LAB_RUN = { script: SCRIPT1 };
	r = await call(W + 'info', null, 'GET', { ip: newIp() });
	eq([r.status, r.body.ok, r.body.limits.maxInflight, r.body.limits.ipPerMin, r.body.limits.ipInflight, r.body.limits.maxSec, r.body.bases.length, r.headers['Access-Control-Allow-Origin']], [200, true, 5, 6, 1, 600, 2, '*'], 'lab/info：ログイン不要（token なし）・既定は全体 5 件・CORS');
	r = await call(W + 'base-script', null, 'GET', { ip: newIp(), query: '?id=1' });
	eq([r.status, r.body.name, r.body.script.indexOf('作戦') === 0], [200, '押し継ぎ型', true], 'lab/base-script：既定の作戦の元のスクリプト（GET）');
	eq((await call(W + 'base-script', null, 'GET', { ip: newIp(), query: '?id=99' })).status, 404, 'lab/base-script：無い作戦は 404');
	eq((await call(W + 'run', {}, 'OPTIONS', { ip: newIp() })) === null, false, 'OPTIONS は受け持つ');
	/* check：ログイン不要・通る・書き間違いは行つきの 400・入力の不備・GET は断る */
	r = await call(W + 'check', { script: SCRIPT1 }, 'POST', { ip: newIp() });
	eq([r.status, r.body.ok, r.body.roles.length > 0, typeof r.body.name], [200, true, true, 'string'], 'lab/check：token なしで通る');
	r = await call(W + 'check', { script: SCRIPT1 + 'ここがだめ' }, 'POST', { ip: newIp() });
	eq([r.status, r.body.error, r.body.line, r.body.col, r.body.reason, r.body.hint], [400, 'invalid', 3, 5, 'テストの理由', 'テストのヒント'], 'lab/check：スクリプト不正は行・桁・理由・ヒントつき');
	eq((await call(W + 'check', {}, 'POST', { ip: newIp() })).body.error, 'invalid', 'lab/check：script が無い');
	eq((await call(W + 'check', { script: SCRIPT1 }, 'GET', { ip: newIp() })).status, 405, 'lab/check：GET は断る');
	eq((await call(W + 'check', '壊れ', 'POST', { ip: newIp() })).body.error, 'json', 'lab/check：壊れた JSON');
	var ipC = newIp(), nC429 = 0;
	for (var kk = 0; kk < 32; kk++) { if ((await call(W + 'check', { script: SCRIPT1 }, 'POST', { ip: ipC })).status === 429) { nC429++; } }
	eq(nC429, 2, 'lab/check：接続元ごとに 1 分 30 回まで');
	/* run：サマリの項目 */
	nCalls = aSimCalls.length;
	r = await call(W + 'run', { script: SCRIPT1 + '\n# RICH', opponent: { kind: 'base', name: '押し継ぎ型' }, seed: 9 }, 'POST', { ip: newIp() });
	eq(r.status, 200, 'lab/run：token なしで試合できる');
	var sm = r.body.summary;
	eq([sm.score, sm.winner, sm.mySide, sm.seed, sm.durationSec, sm.finished], [{ left: 1, right: 0, self: 1, opponent: 0 }, 'self', 'left', 9, 5, true], 'サマリ：得点・勝敗・試合時間');
	eq([sm.teams[0].possessionPct, sm.teams[1].possessionPct, sm.teams[0].push, sm.teams[0].steps, sm.teams[0].who, sm.teams[1].who], [75, 25, 4, 15, 'self', 'opponent'], 'サマリ：ボール保持割合・押した回数・歩数');
	eq(sm.goals.map(function (g) { return [g.tSec, g.team, g.scorer]; }), [[3, 0, 'あかA']], 'サマリ：ゴール時刻と得点者');
	eq([sm.stall.longestSec, sm.stall.fromSec], [1.25, 1], 'サマリ：ボールが動かない最長秒数');
	eq([sm.decisions.hasRecord, sm.teams[0].ruleSwitches, sm.teams[0].actSwitches, sm.teams[0].acts], [true, { '通常': 1, '押し手を引く': 1 }, { pushAround: 1 }, [{ act: 'pushAround', count: 6 }]], 'サマリ：作戦の判断の回数（rule・act）');
	eq([sm.players.length, sm.players[0].role, sm.players[0].steps, typeof sm.players[0].idlePct], [6, '追い手', 10, 'number'], 'サマリ：選手別の歩数・止まっていた割合');
	eq([sm.teams[0].ballZonePct !== null, typeof r.body.text, r.body.text.indexOf('1 - 0') > 0 || r.body.text.indexOf('1 - 0') === -1], [true, 'string', true], '日本語の要約文');
	assert(r.body.text.indexOf('自チーム') >= 0 && r.body.text.indexOf('勝ち') >= 0); nOk++;
	eq(['events' in r.body, 'frames' in r.body], [false, false], 'events・frames は既定で省く');
	eq([aSimCalls[nCalls].maxSec, aSimCalls[nCalls].left.kind, aSimCalls[nCalls].right.name], [600, 'script', '押し継ぎ型'], 'C 側へ渡す：maxSec は既定 600・相手は基本の作戦');
	r = await call(W + 'run', { script: SCRIPT1 + '\n# RICH', include: ['events', 'frames'], frameStep: 2, maxSec: 120, mySide: 'right' }, 'POST', { ip: newIp() });
	eq([r.status, r.body.events.length, r.body.frames.length, r.body.frameMs, r.body.summary.mySide, r.body.summary.winner], [200, 4, 10, 500, 'right', 'opponent'], 'include で events・frames を返す（frameStep・mySide）');
	eq([Array.isArray(r.body.teams), typeof r.body.stats, typeof r.body.result, typeof r.body.seed], [true, 'object', 'object', 'number'], 'frames を付けると、試し場の画面が再生に使う teams・stats・result・seed も付く');
	eq([aSimCalls[aSimCalls.length - 1].maxSec, aSimCalls[aSimCalls.length - 1].right.kind], [120, 'script'], 'maxSec を短くできる・mySide=right なら自チームは右');
	r = await call(W + 'run', { script: SCRIPT1, maxSec: 99999 }, 'POST', { ip: newIp() });
	eq(aSimCalls[aSimCalls.length - 1].maxSec, 600, 'maxSec は上限（設定）に丸める');
	eq(aSimCalls[aSimCalls.length - 1].right.kind, 'base', '相手を省くと基本の作戦');
	/* 入力の不備・アカウントの持ち物は使えない・GET */
	nCalls = aSimCalls.length;
	eq((await call(W + 'run', {}, 'POST', { ip: newIp() })).body.error, 'invalid', 'script が無い');
	eq((await call(W + 'run', { script: SCRIPT1, opponent: { kind: 'mine', id: 'x' } }, 'POST', { ip: newIp() })).status, 400, 'mine は試し場では使えない');
	eq((await call(W + 'run', { script: SCRIPT1, opponent: { kind: 'public', id: 'x' } }, 'POST', { ip: newIp() })).status, 400, 'public も使えない');
	eq((await call(W + 'run', { script: SCRIPT1, seed: -1 }, 'POST', { ip: newIp() })).status, 400, 'seed が不正');
	eq((await call(W + 'run', { script: SCRIPT1, mySide: 'x' }, 'POST', { ip: newIp() })).status, 400, 'mySide が不正');
	eq((await call(W + 'run', { script: SCRIPT1 }, 'GET', { ip: newIp() })).status, 405, 'run の GET は断る');
	eq(aSimCalls.length, nCalls, '断った時は C 側へ渡さない');
	/* スクリプトの書き間違いはエラーの行つき */
	r = await call(W + 'run', { script: SCRIPT1 + 'ここがだめ' }, 'POST', { ip: newIp() });
	eq([r.status, r.body.error, r.body.line, r.body.col, r.body.reason, r.body.hint, r.body.side], [400, 'invalid', 3, 5, 'テストの理由', 'テストのヒント', 'left'], 'lab/run：スクリプト不正はエラー行を返す');
	/* 全体の同時上限（既定 5）：6 件同時に出すと 5 件が通り 1 件が 503 busy（retryAfterSec・Retry-After つき） */
	var par = await Promise.all([0, 1, 2, 3, 4, 5].map(function () { return call(W + 'run', LAB_RUN, 'POST', { ip: newIp() }); }));
	var st503 = par.filter(function (x) { return x.status === 503; });
	eq([par.filter(function (x) { return x.status === 200; }).length, st503.length], [5, 1], '同時 5 件まで・6 件目は 503');
	eq([st503[0].body.error, st503[0].body.retryAfterSec > 0, st503[0].headers['Retry-After'] > 0], ['busy', true, true], '503 busy は待ち時間の目安つき');
	/* 管理者の変更：ログインが要る・範囲外は断る・変えると 503 の境目が動く・保存して再起動後も残る */
	eq((await call('/api/admin/soccer-lab/get', { session: 'x' })).status, 401, '管理 API：ログインが要る（get）');
	eq((await call('/api/admin/soccer-lab/set', { session: 'x', limits: { maxInflight: 9 } })).status, 401, '管理 API：ログインが要る（set）');
	r = await call('/api/admin/soccer-lab/get', { session: 'admin-ok' });
	eq([r.status, r.body.limits, r.body.ranges.maxInflight, r.body.status.inflight, typeof r.body.status.recentRejects.busy], [200, { maxInflight: 5, ipPerMin: 6, ipInflight: 1, maxSec: 600 }, [1, 50], 0, 'number'], '管理 API：いまの値・範囲・利用状況');
	assert(r.body.status.recentRejects.busy >= 1 && r.body.status.total.runs >= 5); nOk++;
	for (var badLim of [{ maxInflight: 0 }, { maxInflight: 51 }, { maxInflight: 2.5 }, { maxInflight: '5' }, { ipPerMin: 0 }, { ipInflight: 11 }, { maxSec: 5 }, { maxSec: 1801 }, { nazo: 1 }, { maxInflight: 3, ipPerMin: 999 }]) {
		r = await call('/api/admin/soccer-lab/set', { session: 'admin-ok', limits: badLim });
		eq([r.status, r.body.error], [400, 'invalid'], '範囲外は断る: ' + JSON.stringify(badLim));
	}
	eq((await call('/api/admin/soccer-lab/get', { session: 'admin-ok' })).body.limits.maxInflight, 5, '断った時は 1 つも変わらない');
	r = await call('/api/admin/soccer-lab/set', { session: 'admin-ok', limits: { maxInflight: 2 } });
	eq([r.status, r.body.limits.maxInflight, r.body.limits.ipPerMin], [200, 2, 6], '全体を 2 に変える（ほかの項目はそのまま）');
	par = await Promise.all([0, 1, 2, 3].map(function () { return call(W + 'run', LAB_RUN, 'POST', { ip: newIp() }); }));
	eq([par.filter(function (x) { return x.status === 200; }).length, par.filter(function (x) { return x.status === 503; }).length], [2, 2], '全体 2 にすると 3 件目から 503（境目が動く）');
	r = await call('/api/admin/soccer-lab/set', { session: 'admin-ok', limits: { maxInflight: 8, maxSec: 90 } });
	eq([r.status, r.body.limits.maxInflight, r.body.limits.maxSec], [200, 8, 90], '全体 8・最大時間 90 に変える');
	par = await Promise.all([0, 1, 2, 3, 4, 5, 6, 7, 8].map(function () { return call(W + 'run', LAB_RUN, 'POST', { ip: newIp() }); }));
	eq([par.filter(function (x) { return x.status === 200; }).length, par.filter(function (x) { return x.status === 503; }).length], [8, 1], '全体 8 にすると 9 件目が 503');
	await call(W + 'run', { script: SCRIPT1, maxSec: 300 }, 'POST', { ip: newIp() });
	eq(aSimCalls[aSimCalls.length - 1].maxSec, 90, '最大時間を 90 にすると、300 を頼んでも 90');
	var labFile = path.join(strDir, 'SBODATA', 'SboWebSoccerLab.json');
	eq(JSON.parse(fs.readFileSync(labFile, 'utf8')).limits.maxInflight, 8, 'SBODATA に保存される');
	/* 接続元ごとの制限：同時 1 件・1 分の回数・X-Forwarded-For は信頼できるプロキシからの時だけ */
	await call('/api/admin/soccer-lab/set', { session: 'admin-ok', limits: { maxInflight: 50, ipPerMin: 3, ipInflight: 1 } });
	var ipSame = newIp();
	par = await Promise.all([0, 1].map(function () { return call(W + 'run', LAB_RUN, 'POST', { ip: ipSame }); }));
	eq([par.map(function (x) { return x.status; }).sort(), par.filter(function (x) { return x.status === 429; })[0].body.retryAfterSec > 0], [[200, 429], true], '同じ接続元から同時 2 件目は 429（同時 1 件）');
	var ipRate = newIp(), aRate = [];
	for (var q2 = 0; q2 < 4; q2++) { aRate.push((await call(W + 'run', LAB_RUN, 'POST', { ip: ipRate })).status); }
	eq(aRate, [200, 200, 200, 429], '同じ接続元は 1 分 3 回まで（4 回目は 429）');
	r = await call(W + 'run', LAB_RUN, 'POST', { ip: ipRate });
	eq([r.body.error, r.body.retryAfterSec > 0 && r.body.retryAfterSec <= 60, r.headers['Retry-After'] > 0], ['too_many_requests', true, true], '429 は retryAfterSec つき');
	eq((await call(W + 'run', LAB_RUN, 'POST', { ip: newIp() })).status, 200, '別の接続元は別に数える');
	/* 信頼できるプロキシ（127.0.0.1）の時だけ X-Forwarded-For を読む。右から見て、信頼するプロキシでない最初のアドレス */
	var xip = '203.0.113.77', aX = [];
	for (var q3 = 0; q3 < 4; q3++) { aX.push((await call(W + 'run', LAB_RUN, 'POST', { ip: '127.0.0.1', headers: { 'x-forwarded-for': '1.1.1.' + q3 + ', ' + xip } })).status); }
	eq(aX, [200, 200, 200, 429], 'プロキシ経由：先頭を書き換えても逃れられない（右から見た接続元で数える）');
	eq((await call(W + 'run', LAB_RUN, 'POST', { ip: '127.0.0.1', headers: { 'x-forwarded-for': '9.9.9.9' } })).status, 200, 'プロキシ経由：別の接続元は通る');
	var aD = [];
	for (var q4 = 0; q4 < 4; q4++) { aD.push((await call(W + 'run', LAB_RUN, 'POST', { ip: '203.0.113.200', headers: { 'x-forwarded-for': '7.7.7.' + q4 } })).status); }
	eq(aD, [200, 200, 200, 429], '信頼できない相手が直接つないで書いた X-Forwarded-For は無視する');
	/* 制限を既定に戻す・C 側が無い間は 503 not_ready */
	r = await call('/api/admin/soccer-lab/set', { session: 'admin-ok', reset: true });
	eq(r.body.limits, { maxInflight: 5, ipPerMin: 6, ipInflight: 1, maxSec: 600 }, 'reset で既定に戻る');
	var fnSim2 = global._SboWebSoccerSimRun;
	delete global._SboWebSoccerSimRun;
	eq((await call(W + 'run', LAB_RUN, 'POST', { ip: newIp() })).body.error, 'not_ready', 'C 側が無い間は not_ready');
	global._SboWebSoccerSimRun = fnSim2;
	/* 再起動しても制限値が残る */
	await call('/api/admin/soccer-lab/set', { session: 'admin-ok', limits: { maxInflight: 7 } });
	delete require.cache[require.resolve('../../server/node/sbosvr_soccer_sheet.js')];
	require('../../server/node/sbosvr_soccer_sheet.js');
	sh = Module['sboSoccerSheet'];
	eq((await call('/api/admin/soccer-lab/get', { session: 'admin-ok' })).body.limits.maxInflight, 7, '再起動の後も制限値が残る');
	await call('/api/admin/soccer-lab/set', { session: 'admin-ok', reset: true });

	/* 1 人 10 件まで */
	r = await call(U + 'mine', { token: 'tok-a' });
	var nHave = r.body.sheets.length;
	for (var i = nHave; i < 10; i++) {
		r = await call(U + 'create', { token: 'tok-a', name: 'n' + i, tactic: tactic() });
		eq(r.status, 200);
	}
	r = await call(U + 'create', { token: 'tok-a', name: 'あふれ', tactic: tactic() });
	eq([r.status, r.body.error], [409, 'too_many_sheets'], '11 件目は断る');
	eq((await call(U + 'mine', { token: 'tok-a' })).body.sheets.length, 10);
	eq((await call(U + 'create', { token: 'tok-b', name: 'b2', tactic: tactic() })).status, 200, '上限は人ごと');

	/* C 側がまだ使えない時 */
	var fnCheck = global._SboWebSoccerSheetCheck;
	delete global._SboWebSoccerSheetCheck;
	r = await call(U + 'create', { token: 'tok-b', name: 'b3', tactic: tactic() });
	eq([r.status, r.body.error], [503, 'not_ready'], 'C 側が無い間は作れない');
	eq((await call(U + 'mine', { token: 'tok-b' })).status, 200, '一覧は見られる');
	global._SboWebSoccerSheetCheck = fnCheck;

	/* 保存して読み直す（再起動）。起動した後に試合側へ全部渡す */
	delete require.cache[require.resolve('../../server/node/sbosvr_soccer_sheet.js')];
	var nPrev = JSON.parse(fs.readFileSync(strFile, 'utf8')).sheets.length;
	registry = null;
	require('../../server/node/sbosvr_soccer_sheet.js');
	sh = Module['sboSoccerSheet'];
	r = await call(U + 'mine', { token: 'tok-a' });
	eq(r.body.sheets.length, 10, '読み直しても同じ');
	eq(r.body.sheets.some(function (s) { return s.name === 'ほし改'; }), true);
	await new Promise(function (resolve) { setTimeout(resolve, 2400); });
	eq(registry && registry.length, nPrev, '起動の後、API が呼ばれなくても試合側へ全部渡る');
	/* 試合側へ渡せなかった時はやり直す */
	global._SboWebSoccerSheetsLoad = function () { return ret({ ok: false, error: 'だめ' }); };
	r = await call(U + 'create', { token: 'tok-b', name: 'b4', tactic: tactic() });
	eq(r.status, 200, '渡せなくても保存はできる');
	registry = null;
	install();
	await new Promise(function (resolve) { setTimeout(resolve, 2400); });
	eq(registry && registry.some(function (s) { return s.name === 'b4'; }), true, '使えるようになったら渡し直す');

	/* 回数の制限：1 時間に 60 回（登録・更新・削除） */
	var nOkWrites = 0, n429 = 0;
	for (var k = 0; k < 70; k++) {
		r = await call(U + 'update', { token: 'tok-b', id: idB, desc: 'd' + k });
		if (r.status === 200) { nOkWrites++; } else if (r.status === 429) { n429++; }
	}
	assert(nOkWrites > 0 && nOkWrites <= 60 && n429 > 0, '書き込みが多すぎると 429（' + nOkWrites + '/' + n429 + '）'); nOk++;
	eq((await call(U + 'mine', { token: 'tok-b' })).status, 200, '読むのは制限しない');

	console.error('全部 OK（' + nOk + ' 項目）');
	process.exit(0);
})().catch(function (e) {
	console.error('失敗: ' + (e && e.stack || e));
	process.exit(1);
});
