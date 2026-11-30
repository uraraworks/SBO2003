/* サッカーの指示書の API（server/node/sbosvr_soccer_sheet.js）の単体テスト
 *   実行: node tests/server/test_soccer_sheet.js    （「全部 OK」と出れば成功）
 *   ログインの確かめ・作成・一覧・取得・更新・削除・公開／非公開の見え方（アカウント名・キャラ名が出ないこと）・
 *   1 人 10 件の上限・同じ名前・検証に通らない中身を断るか・試合側（C）へ全部を渡すか・保存して読み直せるか・回数の制限。
 *   作戦表の検証そのものは C 側（SboWebSoccerSheetCheck）の仕事で、tests/server/test_main.cpp の "sheet check" が確かめる。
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

function call(url, body, method) {
	return new Promise(function (resolve) {
		var req = new EventEmitter();
		req.method = method || 'POST';
		req.headers = {};
		var res = { done: function () { resolve(res); } };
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
	for (var u of ['mine', 'get', 'create', 'update', 'delete', 'public/list', 'public/get']) {
		eq((await call(U + u, { token: 'bad', id: 'x' })).status, 401, u + ' はログイン必須');
		eq((await call(U + u, { id: 'x' })).status, 401, u + ' はトークン無しも 401');
	}
	eq((await call(U + 'create', { token: 'bad', name: 'x', tactic: tactic() })).body.error, 'invalid_token');
	eq(aChecked.length, 0, 'ログインできない時は検証まで進まない');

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
