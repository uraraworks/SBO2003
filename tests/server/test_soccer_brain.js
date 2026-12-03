/* 管理者の頭脳（Lua）エディタの API（server/node/sbosvr_soccer_sheet.js の /api/admin/soccer-brain/*）の単体テスト
 *   実行: node tests/server/test_soccer_brain.js    （「全部 OK」と出れば成功）
 *   管理者だけが使える（ログイン無し・プレイヤーのトークンは 401）・一覧（今効いている作戦の表・保存済みの頭脳）・構文チェックだけ（保存しない・C 側の検査をそのまま返す）・
 *   保存（データ API と同じ入口 applyOne を通る＝履歴 ID・「頭脳：」の note・保存前に検査して断る・作戦の表を丸ごと渡す・expect が違えば 409・
 *   同じ内容は何もしない・外す・新しい作戦を足す・サッカーの設定が無ければ createSubGame を付けた時だけ足す）・
 *   履歴（頭脳エディタの保存と元に戻しだけを新しい順に。版の中身は historyId を指定した時だけ）・
 *   試験（kind=brain・base・tactic を C へ渡す・プレイヤーの kind は通さない・seed・maxSec・結果サマリに brain と brainErrors が付く・順番待ちのあふれ）。
 *   C 側・データ側は代わりの部品（本物の検査・試合・保存は tests/server/test_main.cpp の "SOCCER BRAIN" の節と、ローカルで本物の server を動かした確認が受け持つ）。
 */
var assert = require('assert');
var fs = require('fs');
var os = require('os');
var path = require('path');
var EventEmitter = require('events');

var strDir = fs.mkdtempSync(path.join(os.tmpdir(), 'sbobrain-'));
fs.mkdirSync(path.join(strDir, 'SBODATA'));
global.FS = { cwd: function () { return strDir; } };
global.Module = {};

var M = require('./soccer_brain_mock.js');
var store = M.store, aApplied = M.aApplied, aSimCalls = M.aSimCalls, aCheckCalls = M.aCheckCalls;

global.console.log = function () {};
require('../../server/node/sbosvr_soccer_sheet.js');
var sh = Module['sboSoccerSheet'];

var nOk = 0;
function eq(a, b, msg) { assert.deepStrictEqual(a, b, msg); nOk++; }

function call(url, body, method) {
	return new Promise(function (resolve) {
		var req = new EventEmitter();
		req.method = method || 'POST';
		req.headers = {};
		req.url = url;
		req.socket = { remoteAddress: '203.0.113.1' };
		var res = { headers: {}, setHeader: function () {}, writeHead: function (st) { res.status = st; }, end: function () { res.done(); }, done: function () { resolve(res); } };
		if (!sh.handleHttp(req, res, url)) { resolve(null); return; }
		process.nextTick(function () {
			req.emit('data', Buffer.from(typeof body === 'string' ? body : JSON.stringify(body || {})));
			req.emit('end');
		});
	});
}

var B = '/api/admin/soccer-brain/';
var ADMIN = { session: 'admin-ok' };
function adm(url, body) { return call(B + url, Object.assign({}, ADMIN, body || {})); }
var GOOD = 'function decide(o) return { WAIT, WAIT, WAIT } end';

(async function () {
	var r;
	/* 管理者だけ */
	for (var u of ['get', 'status', 'check', 'save', 'history', 'run']) {
		eq((await call(B + u, { script: GOOD })).status, 401, u + ' はログイン無しは 401');
		eq((await call(B + u, { session: 'tok-a', script: GOOD })).status, 401, u + ' はプレイヤーのトークンでは 401');
		eq((await call(B + u, { token: 'tok-a', script: GOOD })).status, 401, u + ' はアカウントのトークンでも 401');
	}
	eq((await call(B + 'get', {}, 'GET')).status, 405, 'GET は断る');
	eq(aCheckCalls.length + aSimCalls.length + aApplied.length, 0, '管理者でなければ C 側・保存まで進まない');

	/* 一覧（サッカーの設定が無い間は既定の 2 種） */
	r = await adm('get');
	eq(r.status, 200);
	eq(r.body.subGameId, -1, '設定が無い');
	eq(r.body.tactics.map(function (t) { return [t.id, t.name, t.brainScript]; }), [[1, '押し継ぎ型', ''], [2, '守り重視型', '']]);
	eq(r.body.bases.length, 2);
	eq(r.body.scriptMax, 16384);
	eq(r.body.status.errors, 2, '稼働状況が付く');
	eq((await adm('status')).body.status.lastTactic, 'あたま');

	/* 構文チェックだけ（保存しない） */
	r = await adm('check', { script: GOOD });
	eq(r.body.ok, true);
	r = await adm('check', { script: 'function decide(o)\n  retrun {\nend' });
	eq(r.status, 200, '書き間違いも 200');
	eq([r.body.ok, r.body.line, r.body.reason], [false, 3, 'syntax error'], '行番号つき');
	eq((await adm('check', { script: 5 })).status, 400, '文字列でなければ 400');
	eq((await adm('check', { script: 'a\u0000b' })).status, 400, 'NUL は 400');
	eq(aApplied.length, 0, 'チェックは保存しない');

	/* 保存：サッカーの設定が無い時は createSubGame が要る */
	r = await adm('save', { tacticId: 1, brainScript: GOOD });
	eq([r.status, r.body.error], [409, 'no_soccer']);
	eq(aApplied.length, 0, '設定が無いまま勝手に足さない');
	r = await adm('save', { tacticId: 1, brainScript: 'function decide(o)\n  retrun {\nend' });
	eq([r.status, r.body.error, r.body.line], [400, 'invalid', 3], '保存前に検査して断る（行つき）');
	eq(aApplied.length, 0);
	r = await adm('save', { tacticId: 1, brainScript: GOOD, createSubGame: true, note: '最初' });
	eq(r.status, 200);
	eq(r.body.historyId, 1, '履歴 ID を返す');
	eq(aApplied[0].add, true);
	eq(aApplied[0].changes.byType, 9);
	eq(aApplied[0].changes.detail.tactics.length, 2, '既定の 2 種を残して丸ごと渡す');
	eq(aApplied[0].changes.detail.tactics[0].brainScript, GOOD);
	eq(aApplied[0].changes.detail.tactics[1].brainScript, undefined, '他の作戦は変えない');
	eq(aApplied[0].label, '管理者（頭脳エディタ）');
	assert.ok(/^頭脳：作戦 1「押し継ぎ型」の頭脳を更新（\d+ バイト）／最初/.test(aApplied[0].note), aApplied[0].note);

	/* 一覧に反映・2 回目の保存は subGame 番号を使って update */
	r = await adm('get');
	eq(r.body.subGameId, 0);
	eq(r.body.tactics[0].brainScript, GOOD);
	var V2 = 'function decide(o) log("v2") return { WAIT, WAIT, WAIT } end';
	r = await adm('save', { tacticId: 1, brainScript: V2, expect: GOOD });
	eq([r.status, r.body.historyId], [200, 2]);
	eq([aApplied[1].add, aApplied[1].id], [false, 0]);
	r = await adm('save', { tacticId: 1, brainScript: 'function decide(o) return { WAIT } end', expect: GOOD });
	eq([r.status, r.body.error], [409, 'conflict'], '読み込んだ後で別の人が更新していたら 409');
	eq(aApplied.length, 2);
	r = await adm('save', { tacticId: 1, brainScript: V2, expect: V2 });
	eq([r.status, r.body.unchanged], [200, true], '同じ内容は何もしない');
	eq(aApplied.length, 2);
	eq((await adm('save', { tacticId: 99, brainScript: GOOD })).status, 404);
	eq((await adm('save', { tacticId: 1 })).status, 400, 'brainScript が無ければ 400');

	/* 外す・新しい作戦を足す */
	r = await adm('save', { tacticId: 1, brainScript: '', expect: V2 });
	eq(r.status, 200);
	eq(aApplied[2].changes.detail.tactics[0].brainScript, undefined, '外すと項目ごと消える（ルール表だけに戻る）');
	assert.ok(/頭脳を外した/.test(aApplied[2].note));
	r = await adm('save', { brainScript: GOOD, newTactic: { name: '頭脳A', fallback: 2 } });
	eq([r.status, r.body.created, r.body.tacticId], [200, true, 10]);
	var tNew = aApplied[3].changes.detail.tactics[2];
	eq([tNew.id, tNew.name, tNew.brainScript], [10, '頭脳A', GOOD]);
	eq(tNew.roles, ['a', 'b', 'c'], '役割・退避のルールは基本の作戦 2 の写し');
	eq((await adm('save', { brainScript: GOOD, newTactic: { name: '', fallback: 1 } })).status, 400, '名前が無い');
	eq((await adm('save', { brainScript: '', newTactic: { name: 'x' } })).status, 400, 'スクリプトの無い新しい作戦は断る');
	eq((await adm('save', { brainScript: GOOD, newTactic: { name: 'x', fallback: 77 } })).status, 400, '退避の作戦が無い');
	for (var k = 0; k < 6; k++) {
		r = await adm('save', { brainScript: GOOD, newTactic: { name: 'n' + k } });
		if (k < 5) { eq(r.status, 200, '8 個まで足せる'); }
	}
	eq(r.status, 400, '9 個目は断る');
	eq(r.body.error, 'too_many');

	/* 履歴：頭脳の保存だけ（新しい順）・版の中身は historyId を指定した時だけ */
	store.history.entries.push({ historyId: 900, at: 1, op: 'update', kind: 'item', by: 'x', note: '別の変更', items: [] });
	var e1 = store.history.entries[0];
	store.history.entries.push({ historyId: 901, at: 2, op: 'undo', kind: 'subGame', by: 'x', note: '', undoOf: 2, items: [{ id: 0, before: e1.items[0].after, after: e1.items[0].before }] });
	r = await adm('history');
	eq(r.status, 200);
	var ids = r.body.entries.map(function (e) { return e.historyId; });
	assert.ok(ids.indexOf(900) < 0, '別の種類の履歴は出さない');
	assert.ok(ids.indexOf(901) >= 0, '頭脳の保存の元に戻しは出す');
	assert.ok(ids[0] > ids[ids.length - 1] || ids.length === 1, '新しい順');
	var h1 = r.body.entries.filter(function (e) { return e.historyId === 1; })[0];
	eq(h1.changes, [{ tacticId: 1, name: '押し継ぎ型', beforeBytes: 0, afterBytes: Buffer.byteLength(GOOD) }], '版の中身は一覧には載せない');
	r = await adm('history', { historyId: 2 });
	eq(r.body.entries.length, 1);
	eq([r.body.entries[0].changes[0].before, r.body.entries[0].changes[0].after], [GOOD, V2], 'historyId を指定すると前後の中身が付く');

	/* 試験 */
	var RIGHT = { kind: 'base', id: 2 };
	r = await adm('run', { left: { kind: 'brain', script: GOOD, name: '編集中', fallback: 1 }, right: RIGHT, seed: 7, maxSec: 60 });
	eq(r.status, 200);
	var q = aSimCalls[aSimCalls.length - 1];
	eq(q.left, { kind: 'brain', script: GOOD, name: '編集中', fallback: 1 }, '頭脳はそのまま C へ');
	eq(q.right, { kind: 'base', id: 2 });
	eq([q.seed, q.maxSec], [7, 60]);
	eq(r.body.summary.score, { left: 2, right: 1, self: 2, opponent: 1 });
	eq(r.body.brain[0].calls, 100, '頭脳の記録が付く');
	eq(r.body.brain[0].log, ['hi']);
	eq(r.body.brainErrors, []);
	assert.ok(r.body.text.indexOf('2 - 1') >= 0);
	r = await adm('run', { left: { kind: 'brain', script: 'BOOM' + GOOD }, right: RIGHT });
	eq(r.body.brainErrors, [{ tSec: 5, team: 0, side: 'left', text: 'brain:2: boom' }], 'brain-error の行を返す');
	eq(aSimCalls[aSimCalls.length - 1].maxSec, 180, 'maxSec の既定は 180');
	r = await adm('run', { left: { kind: 'brain', script: GOOD }, right: RIGHT, maxSec: 99999 });
	eq(aSimCalls[aSimCalls.length - 1].maxSec, 600, '上限 600 に丸める');
	r = await adm('run', { left: { kind: 'brain', script: 'BADLEFT' }, right: RIGHT });
	eq([r.status, r.body.error, r.body.line, r.body.side], [400, 'invalid', 3, 'left'], '書き間違いは行つきで 400');
	r = await adm('run', { left: { kind: 'tactic', tactic: { roles: ['a'], rules: [], brainScript: GOOD }, name: 't' }, right: { kind: 'brain', script: GOOD, fallback: 2 } });
	eq(r.status, 200, 'tactic も渡せる');
	eq(aSimCalls[aSimCalls.length - 1].left.tactic.brainScript, GOOD);
	/* プレイヤー向けの kind（mine・public・script）は通さない・不正な指定 */
	for (var bad of [{ kind: 'mine', id: 'x' }, { kind: 'script', script: 'x' }, { kind: 'public', id: 'x' }, { kind: 'base' }, { kind: 'brain' }, { kind: 'brain', script: GOOD, fallback: 'x' }, { kind: 'tactic' }, 5, null]) {
		var n0 = aSimCalls.length;
		r = await adm('run', { left: bad, right: RIGHT });
		eq(r.status, 400, JSON.stringify(bad) + ' は 400');
		eq(aSimCalls.length, n0, 'C へは渡さない');
	}
	eq((await adm('run', { left: { kind: 'brain', script: GOOD }, right: RIGHT, seed: -1 })).status, 400);
	eq((await adm('run', { left: { kind: 'brain', script: GOOD }, right: RIGHT, seed: 1.5 })).status, 400);
	eq((await adm('run', { left: { kind: 'brain', script: GOOD }, right: RIGHT, maxSec: 5 })).status, 400);

	console.error = function () {};
	console.warn = function () {};
	process.stdout.write('全部 OK（' + nOk + ' 項目）\n');
	process.exit(0);
})().catch(function (e) {
	process.stdout.write('失敗: ' + (e && e.stack || e) + '\n');
	process.exit(1);
});
