/* 管理者の頭脳エディタ（server/node/sbosvr_soccer_sheet.js の /api/admin/soccer-brain/*）を動かす時の、C 側・データ側の代わりの部品
 *   test_soccer_brain.js（API の単体テスト）と test_soccer_brain_ui.js（画面テスト）が使う。global の Module・FS が先に用意されていること。
 *   本物の検査・試合・保存は tests/server/test_main.cpp の "SOCCER BRAIN" の節と、ローカルで本物の server を動かした確認が受け持つ。
 *   管理者のセッションは 'admin-ok'。 */
Module['sboAccount'] = {
	tokenInfo: function (t) { return t === 'tok-a' ? { account: 'acc-a', name: 'a' } : null; },
	reply: function (res, status, obj) { res.status = status; res.body = obj; res.done(); },
	isAdminSession: function (t) { return t === 'admin-ok'; },
	withAdminCookie: function () {},
	Limiter: function () { this.check = function () { return 0; }; this.fail = function () {}; }
};

/* ---- C 側の代わり ---- */
var aMem = [];
global.stringToNewUTF8 = function (s) { aMem.push(s); return aMem.length - 1; };
global.UTF8ToString = function (p) { return aMem[p]; };
global._free = function () {};
function ret(o) { return global.stringToNewUTF8(JSON.stringify(o)); }
global._SboWebSoccerSheetCheck = function () { return ret({ ok: true, tactic: {} }); };
global._SboWebSoccerSheetsLoad = function () { return ret({ ok: true, count: 0 }); };
global._SboWebSoccerScriptCompile = function () { return ret({ ok: false, error: 'x' }); };
global._SboWebSoccerScriptExport = function () { return ret({ ok: false, error: 'x' }); };
global._SboWebSoccerBaseScript = function () { return ret({ ok: false, error: 'x' }); };
global._SboWebSoccerSimBases = function () { return ret([{ id: 1, name: '押し継ぎ型', desc: 'あ' }, { id: 2, name: '守り重視型', desc: 'い' }]); };

/* 頭脳の検査の代わり：「retrun」を含めば 3 行目の書き間違い・decide が無ければ「decide」のエラー・16384 バイト超は長さのエラー */
var aCheckCalls = [];
global._SboWebSoccerBrainCheck = function (pScript) {
	var s = aMem[pScript];
	aCheckCalls.push(s);
	var n = Buffer.byteLength(s), o = { limit: 16384, bytes: n };
	if (!s) { return ret(Object.assign(o, { ok: false, error: 'brainScript が空です', line: 0, reason: 'が空です' })); }
	if (n > 16384) { return ret(Object.assign(o, { ok: false, error: 'brainScript は 16384 バイト以内にしてください', line: 0, reason: '長すぎます' })); }
	if (s.indexOf('retrun') >= 0) { return ret(Object.assign(o, { ok: false, error: 'brainScript の書き間違い：brain:3: syntax error', line: 3, reason: 'syntax error' })); }
	if (s.indexOf('decide') < 0) { return ret(Object.assign(o, { ok: false, error: 'brainScript の書き間違い：decide 関数がありません', line: 0, reason: 'decide 関数がありません' })); }
	return ret(Object.assign(o, { ok: true }));
};
var brainStatus = { calls: 10, errors: 2, badCmds: 0, disabled: 0, matches: 1, since: 1700000000, lastErrorAt: 1700000100, lastError: 'boom', lastTactic: 'あたま', failMax: 20 };
global._SboWebSoccerBrainStatus = function () { return ret(brainStatus); };

/* 今効いている作戦の表：設定が無い間は既定の 2 種。保存されたら（store の detail.tactics があれば）それ */
var store = { records: [], history: { entries: [], seq: 0 } };
function defaults() {
	return [
		{ id: 1, name: '押し継ぎ型', desc: 'あ', roles: ['a', 'b', 'c'], params: { aX: 1 }, rules: [{ name: 'r', when: [], do: ['wait'] }] },
		{ id: 2, name: '守り重視型', desc: 'い', roles: ['a', 'b', 'c'], params: {}, rules: [] }
	];
}
global._SboWebSoccerTacticsFull = function () {
	var rec = store.records.filter(function (r) { return r.byType === 9; })[0];
	var t = rec && rec.detail && rec.detail.tactics && rec.detail.tactics.length ? rec.detail.tactics : defaults();
	return ret(JSON.parse(JSON.stringify(t)));
};

/* データ API（sbosvr_data.js の ext）の代わり */
function ApiError(status, code, message, extra) { this.status = status; this.code = code; this.message = message; this.extra = extra; }
var aApplied = [];
Module['sboData'] = {
	ext: {
		ApiError: ApiError,
		count: function (kind) { return kind === 'subGame' ? store.records.length : 0; },
		getRecord: function (kind, id) { return JSON.parse(JSON.stringify(store.records[id])); },
		history: function () { return store.history; },
		applyOne: function (kind, id, changes, bAdd, label, note) {
			aApplied.push({ kind: kind, id: id, changes: JSON.parse(JSON.stringify(changes)), add: bAdd, label: label, note: note });
			var before = bAdd ? null : JSON.parse(JSON.stringify(store.records[id]));
			if (bAdd) {
				id = store.records.length;
				store.records.push({ id: id, byType: changes.byType, detail: {} });
			}
			var rec = store.records[id];
			Object.keys(changes.detail || {}).forEach(function (k) { rec.detail[k] = changes.detail[k]; });
			var e = { historyId: ++store.history.seq, at: 1700000000000 + store.history.seq * 1000, op: bAdd ? 'add' : 'update', kind: kind, by: label, note: note, items: [{ id: id, before: before, after: JSON.parse(JSON.stringify(rec)) }] };
			store.history.entries.push(e);
			return { id: id, added: !!bAdd, historyId: e.historyId, record: e.items[0].after };
		}
	}
};

/* 試合の代わり：受け取った JSON を記録して、決まった形の記録を返す。「BADLEFT」を含む brain は左の書き間違いとして断る */
var aSimCalls = [];
var nSimHold = 0;
global._SboWebSoccerSimRun = function (pJson) {
	var req = JSON.parse(aMem[pJson]);
	aSimCalls.push(req);
	if (req.left.kind === 'brain' && req.left.script.indexOf('BADLEFT') >= 0) {
		return ret({ ok: false, error: '左チームの頭脳スクリプトが使えません：brain:3: syntax error', side: 'left', line: 3, col: 0, reason: 'syntax error', hint: '' });
	}
	var brainErrEvents = req.left.kind === 'brain' && req.left.script.indexOf('BOOM') >= 0 ? [{ t: 5000, kind: 'brain-error', team: 0, idx: -1, text: 'brain:2: boom' }] : [];
	return ret({
		ok: true, seed: req.seed == null ? 1 : req.seed, frameMs: 250, frames: [[3, 0, 0, 0, 0, 37, 65, 34, 64, 3, 35, 65, 3, 33, 66, 3, 40, 64, 2, 41, 65, 2, 39, 66, 2]],
		court: { x1: 32, y1: 63, x2: 42, y2: 67 }, players: ['A', 'B', 'C', 'D', 'E', 'F'],
		teams: [{ name: 'あか', label: '編集中', kind: 'tactic', roles: ['a', 'b', 'c'] }, { name: 'あお', label: '守り重視型', kind: 'base', roles: ['a', 'b', 'c'] }],
		events: brainErrEvents,
		result: { score: [2, 1], winner: 0, finished: true, truncated: false, forced: 0, capped: false, playStartMs: 0, finishMs: 5000, durationMs: 5000, limitSec: req.maxSec, configLimitSec: 600 },
		stats: { push: [8, 5], possessionMs: [3000, 1000], stalemate: 0, restarts: 0, ballMoves: 9, steps: [[10, 5, 0], [7, 7, 7]], acts: [] },
		brain: req.left.kind === 'brain' ? [{ calls: 100, errors: brainErrEvents.length ? 3 : 0, badCmds: 0, insnMax: 500, insnAvg: 200, memMax: 4096, disabled: false, lastError: '', log: ['hi'] }, null] : undefined
	});
};


module.exports = {
	store: store, aApplied: aApplied, aSimCalls: aSimCalls, aCheckCalls: aCheckCalls, brainStatus: brainStatus,
	/* 状態を最初に戻す（画面テストが何度も同じ前提から始めるため） */
	reset: function () {
		store.records.length = 0;
		store.history.entries.length = 0;
		store.history.seq = 0;
		aApplied.length = 0;
		aSimCalls.length = 0;
		aCheckCalls.length = 0;
	}
};
