#!/usr/bin/env node
/*
 * ピンボール盤工房の「提案」の API の確認（server/node/sbosvr_pinball_lab.js を tools/kobo/stub-server.js 越しに fetch で一通り試す）。
 *
 *   node tools/pinball-lab/test-api.js [wasm のパス]     （既定 out/pinball-lab/pinball_lab.wasm。先に tools/pinball-lab/build.sh）
 *
 * stub-server を子プロセスで何度か、一時フォルダで起動する（制限あり／--fast で間隔なし＋上限を変えたもの）。Node 18 以上。
 * 提案→一覧→取り下げ→管理者の採用／見送り→提案者に返事が見える、検査に通らない盤・同意なし・回数超過・他人の提案への操作の拒否。
 * 採用はサブゲーム情報（C 側）に書くので、stub では偽の入れ物（GET /__stub/subgames）に足される。本物の書き込みは確かめていない。
 * 全部通れば終了コード 0。
 */
'use strict';
var fs = require('fs');
var os = require('os');
var path = require('path');
var cp = require('child_process');

var ROOT = path.resolve(__dirname, '..', '..');
var STUB = path.join(ROOT, 'tools', 'kobo', 'stub-server.js');
var WASM = path.resolve(process.argv[2] || path.join(ROOT, 'out', 'pinball-lab', 'pinball_lab.wasm'));
var Core = require(path.join(ROOT, 'web', 'account', 'pinball-lab-core.js'));
var nOk = 0, nNg = 0;
var stubs = [];

function ok(cond, msg) {
	if (cond) {
		nOk++;
	} else {
		nNg++;
		console.log('  NG: ' + msg);
	}
}
function eq(a, b, msg) {
	ok(JSON.stringify(a) === JSON.stringify(b), msg + '（' + JSON.stringify(a) + ' != ' + JSON.stringify(b) + '）');
}
function section(s) {
	console.log('- ' + s);
}

function startStub(extra) {
	return new Promise(function (resolve, reject) {
		var dir = fs.mkdtempSync(path.join(os.tmpdir(), 'pbl-test-'));
		var a = [STUB, '--port', '0', '--data', dir, '--wasm', WASM].concat(extra || []);
		var child = cp.spawn(process.execPath, a, { stdio: ['ignore', 'pipe', 'inherit'] });
		stubs.push(child);
		var buf = '';
		child.stdout.on('data', function (d) {
			buf += d;
			var m = /listening (http:\/\/127\.0\.0\.1:\d+)/.exec(buf);
			if (m) {
				resolve({ base: m[1], dir: dir, child: child });
			}
		});
		child.on('exit', function (c) { reject(new Error('stub-server が終わった: ' + c)); });
	});
}

function client(base) {
	var c = {
		post: function (u, body) {
			return fetch(base + u, {
				method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body || {})
			}).then(function (r) {
				return r.json().then(function (j) { j._status = r.status; return j; });
			});
		},
		get: function (u) {
			return fetch(base + u).then(function (r) { return r.json(); });
		}
	};
	c.p = function (tok, u, body) { return c.post('/api/pinball-lab/' + u, Object.assign({ token: tok }, body || {})); };
	c.admin = function (u, body) { return c.post('/api/admin/pinball-lab/' + u, Object.assign({ session: 'admin' }, body || {})); };
	return c;
}

var BASE = null;		/* 既定の盤 JSON（オブジェクト） */
/* 同じ名前でも中身が違う盤を作る（k ごとに別の盤＝別のハッシュ） */
function board(k) {
	var b = JSON.parse(JSON.stringify(BASE));
	b.physics.vMax = 900 - 10 * (k || 0);
	b.name = '盤' + (k || 0);
	return b;
}
function boardFiles(dir) {
	try {
		return fs.readdirSync(path.join(dir, 'SBODATA', 'pinball-lab')).filter(function (f) { return /\.json$/.test(f); });
	} catch (e) {
		return [];
	}
}

async function main() {
	var api = await Core.load(fs.readFileSync(WASM));
	api.setDefault();
	BASE = JSON.parse(api.toJson().text);
	var A = 'tokA', B = 'tokB', C = 'tokC', C0 = api.C;
	var s = await startStub([]);
	var c = client(s.base);
	var id1, id2, r, sg;

	section('ログイン・キャラ');
	eq((await c.p(A, 'me')).canPost, true, 'アリスは提案できる');
	eq((await c.p(C, 'me')).canPost, false, 'キャラ無しは提案できない');
	eq((await c.p('nope', 'me'))._status, 401, '無効なトークンは 401');

	section('提案の拒否（検査・同意・認証）');
	eq((await c.p('nope', 'propose', { board: board(0), agree: true }))._status, 401, 'トークン無効は 401');
	eq((await c.p(C, 'propose', { board: board(0), agree: true })).error, 'no_char', 'キャラ無しは no_char');
	eq((await c.p(A, 'propose', { board: board(0), agree: false })).error, 'agree', '同意なしは agree');
	eq((await c.p(A, 'propose', { board: board(0) })).error, 'agree', '同意の指定なしも agree');
	r = await c.p(A, 'propose', { board: 'これは JSON ではない', agree: true });
	eq(r.error, 'bad_board', 'JSON でない文字列は bad_board');
	r = await c.p(A, 'propose', { board: [], agree: true });
	eq(r.error, 'bad_board', '配列は bad_board');
	var bad = board(0);
	bad.bumpers[0].x = 9999;
	r = await c.p(A, 'propose', { board: bad, agree: true });
	eq(r.error, 'bad_board', '範囲外の盤は bad_board');
	ok(/バンパー|x|範囲/.test(r.message || ''), '理由が日本語で返る: ' + r.message);
	bad = board(0);
	bad.physics.gravity = -5;
	eq((await c.p(A, 'propose', { board: bad, agree: true })).error, 'bad_board', '物理の範囲外は bad_board');
	bad = board(0);
	bad.bumpers[1] = { x: bad.bumpers[0].x, y: bad.bumpers[0].y };
	r = await c.p(A, 'propose', { board: bad, agree: true });
	eq(r.error, 'bad_board', '重なる部品（すき間）は厳密な検査で断る');
	ok(/すき間|重な|狭/.test(r.message || ''), 'すき間の理由: ' + r.message);
	r = await c.p(A, 'propose', { board: board(0), name: '', agree: true });
	eq(r.error, 'bad_board', '名前が空は bad_board（名前必須）');
	ok(/name|名前/.test(r.message || ''), '名前の理由: ' + r.message);
	/* 部品が 1 つも無い盤（バンパー 0・ターゲット 0・狙い的とランプは 2 個とも使わない）は、wasm は読めるが提案は断る */
	var empty = board(0);
	empty.bumpers = []; empty.targets = [];
	empty.aims.forEach(function (p) { p.off = true; });
	empty.ramps.forEach(function (p) { p.off = true; });
	delete empty.rollovers; delete empty.slings; empty.version = 1;		/* 版 9：サンプルの盤はロールオーバー・スリングつき。部品ゼロにするにはそれも外す（0 個のキーは書かない） */
	ok(api.check(JSON.stringify(empty), C0.JSON_CLAMP | C0.JSON_GAP_WARN).ok, '空の盤は wasm が読める（丸め読み）');
	ok(api.check(JSON.stringify(empty), C0.JSON_NAME_REQUIRED).ok, '空の盤は wasm の厳密な検査も通る（部品ゼロを許す）');
	r = await c.p(A, 'propose', { board: empty, agree: true });
	eq(r.error, 'bad_board', '部品ゼロの盤は提案できない');
	ok(/1 つ以上/.test(r.message || ''), '部品ゼロの理由: ' + r.message);
	var one = JSON.parse(JSON.stringify(empty));
	one.bumpers = [{ x: 80, y: 200 }];
	ok(api.check(JSON.stringify(one), C0.JSON_NAME_REQUIRED).ok, 'バンパー 1 個だけの盤は厳密な検査を通る');
	/* 版 9：ロールオーバー・スリングショットだけの盤は「部品ゼロ」ではない。範囲外・個数超過・すき間は厳密な検査で断る */
	var onlyNew = JSON.parse(JSON.stringify(empty));
	onlyNew.version = 2;
	onlyNew.rollovers = [{ x1: 40, x2: 56, y: 40 }];
	onlyNew.slings = [{ x1: 23, y1: 158, x2: 46, y2: 178 }];
	ok(api.check(JSON.stringify(onlyNew), C0.JSON_NAME_REQUIRED).ok, 'レーン・スリングだけの盤は厳密な検査を通る');
	bad = JSON.parse(JSON.stringify(onlyNew));
	bad.slings[0].x1 = 999;
	r = await c.p(A, 'propose', { board: bad, agree: true });
	eq(r.error, 'bad_board', 'スリングの範囲外は bad_board');
	ok(/slings|スリング|x1/.test(r.message || ''), 'スリングの理由: ' + r.message);
	bad = JSON.parse(JSON.stringify(onlyNew));
	bad.rollovers = [1, 2, 3, 4].map(function (k) { return { x1: 10 * k, x2: 10 * k + 8, y: 40 }; });
	eq((await c.p(A, 'propose', { board: bad, agree: true })).error, 'bad_board', 'レーン 4 本は bad_board');
	eq((await c.p(A, 'propose', { board: board(0), name: 'あ'.repeat(11), agree: true })).error, 'long', '名前が 31 バイトを超えると long');
	eq((await c.p(A, 'propose', { board: board(0), note: 'あ'.repeat(70), agree: true })).error, 'long', 'ひとこと 200 バイト超は long');
	eq((await c.p(A, 'propose', { board: Object.assign(board(0), { format: 'x' }), agree: true })).error, 'bad_board', '形式違いは bad_board');
	eq(boardFiles(s.dir).length, 0, '断った盤は保存されない');
	eq((await c.p(A, 'my')).proposals.length, 0, '提案は 0 件のまま');

	section('提案する');
	r = await c.p(A, 'propose', { board: board(1), name: '<b>はじめての盤</b>', note: 'ひとこと<script>', anonymous: false, agree: true });
	ok(r.ok && r.proposal.status === 'pending', '提案できる: ' + JSON.stringify(r));
	id1 = r.proposal.id;
	ok(!('account' in r.proposal) && !('ip' in r.proposal) && !('hash' in r.proposal), '本人向けの返事にアカウント・ip・ハッシュを入れない');
	eq(r.proposal.title, '<b>はじめての盤</b>', '名前は送った文字のまま保存（表示側がエスケープする）');
	eq(boardFiles(s.dir).length, 1, '盤は別ファイルで 1 つ保存');
	var saved = JSON.parse(fs.readFileSync(path.join(s.dir, 'SBODATA', 'pinball-lab', id1 + '.json'), 'utf8'));
	eq([saved.name, saved.author, saved.description], ['<b>はじめての盤</b>', '', 'ひとこと<script>'], '保存した盤の名前・作者（空）・ひとこと');
	ok(fs.existsSync(path.join(s.dir, 'SBODATA', 'SboWebPinballLab.json')), '一覧のファイルができる');
	r = await c.p(A, 'propose', { board: board(2), agree: true });
	eq(r.error, 'wait', '続けての提案は間隔で断る');
	ok(r.waitSeconds > 0, 'waitSeconds が付く');

	section('自分の提案の一覧・他人の提案への操作');
	r = await c.p(A, 'my');
	eq(r.proposals.length, 1, '自分の提案が見える');
	eq([r.proposals[0].status, r.proposals[0].reply], ['pending', ''], '状態は提案中');
	eq(JSON.parse(r.proposals[0].board).name, '<b>はじめての盤</b>', '盤の JSON も付く（開き直して続きから）');
	eq((await c.p(B, 'my')).proposals.length, 0, 'ボブにはアリスの提案が見えない');
	eq((await c.p(B, 'withdraw', { id: id1 })).error, 'not_found', '他人の提案は取り下げられない');
	eq((await c.p(B, 'withdraw', { id: id1 }))._status, 404, '404');
	eq((await c.post('/api/admin/pinball-lab/list', { session: 'x' }))._status, 401, '管理者でないと一覧は見られない');
	eq((await c.post('/api/admin/pinball-lab/get', { id: id1 }))._status, 401, '管理者でないと詳細は見られない');
	eq((await c.post('/api/admin/pinball-lab/decide', { id: id1, action: 'adopt', session: B }))._status, 401, '管理者でないと採用できない');
	eq((await c.p(A, 'withdraw', { id: 'zzzz' })).error, 'not_found', '知らない id は not_found');

	section('同じ盤の重複・提案中の上限');
	var f = await startStub(['--fast', '--pbl-limits', '{"perDay":50,"pendingMax":3}']);
	var cf = client(f.base);
	r = await cf.p(A, 'propose', { board: board(1), name: '一つ目', agree: true });
	var fid1 = r.proposal.id;
	r = await cf.p(A, 'propose', { board: Object.assign(board(1), { name: '名前だけ違う' }), agree: true });
	eq([r.error, r.mine], ['duplicate', true], '自分の提案中と同じ盤は duplicate');
	r = await cf.p(B, 'propose', { board: Object.assign(board(1), { name: 'ボブの同じ盤' }), anonymous: true, agree: true });
	ok(r.ok, '別の人の提案中と同じ盤は受ける（管理者に知らせる）: ' + JSON.stringify(r));
	var fidB = r.proposal.id;
	r = await cf.admin('get', { id: fidB });
	eq(r.proposal.dupOf, [fid1], '管理者には同じ盤の提案が分かる');
	eq(r.proposal.account, 'accb', '管理者には提案者のアカウントが分かる');
	eq([r.proposal.anonymous, r.proposal.charName], [true, 'ボブ'], '匿名でも管理者には名前が分かる');
	eq(r.proposal.check.strictOk, true, '管理者の詳細に今の検査の結果（通る）');
	ok(JSON.parse(r.proposal.board).format === 'sbo-pinball-board', '詳細に盤 JSON が付く');
	r = await cf.admin('list');
	eq(r.proposals.length, 2, '管理者の一覧は全員分');
	eq(r.counts.pending, 2, '提案中の数');
	r = await cf.admin('list', { status: 'adopted' });
	eq(r.proposals.length, 0, '状態で絞り込める（採用 0 件）');
	r = await cf.p(A, 'propose', { board: board(5), agree: true });
	ok(r.ok, '2 件目');
	r = await cf.p(A, 'propose', { board: board(6), agree: true });
	ok(r.ok, '3 件目');
	r = await cf.p(A, 'propose', { board: board(7), agree: true });
	eq([r.error, r.max], ['pending_max', 3], '提案中が上限なら pending_max');
	r = await cf.p(A, 'my');
	var pend = r.proposals.filter(function (p) { return p.status === 'pending'; });
	eq(pend.length, 3, '提案中 3 件');
	r = await cf.p(A, 'withdraw', { id: pend[0].id });
	ok(r.ok, '取り下げ（提案中）');
	eq((await cf.p(A, 'my')).proposals.length, 2, '取り下げた提案は一覧から消える');
	eq(boardFiles(f.dir).length, 3, '取り下げた盤のファイルは消える（A 2 件＋B 1 件）');
	eq((await cf.p(A, 'withdraw', { id: pend[0].id })).error, 'not_found', '取り下げ済みは not_found');
	r = await cf.p(A, 'propose', { board: board(1), name: '取り下げた盤をもう一度', agree: true });
	ok(r.error !== 'duplicate', '取り下げた盤は同じ盤でもまた出せる（ハッシュも消す）: ' + JSON.stringify(r));
	f.child.kill();

	section('1 日の上限（取り下げた分も数える）');
	var f2 = await startStub(['--fast', '--pbl-limits', '{"perDay":4,"pendingMax":50}']);
	var cf2 = client(f2.base);
	var okCount = 0;
	for (var k = 20; k < 25; k++) {
		r = await cf2.p(A, 'propose', { board: board(k), agree: true });
		if (r.ok) {
			okCount++;
			if (okCount === 2) {
				await cf2.p(A, 'withdraw', { id: r.proposal.id });
			}
		} else {
			eq([k, r.error], [24, 'too_many'], '1 日の上限で too_many');
		}
	}
	eq(okCount, 4, '1 日 4 件まで通る');
	f2.child.kill();

	section('管理者：見送り・返事・採用');
	r = await c.admin('decide', { id: id1, action: 'decline', reply: '' });
	eq(r.error, 'empty', '見送りには理由が要る');
	r = await c.admin('decide', { id: id1, action: 'nothing' });
	eq(r.error, 'not_allowed', '知らない操作は断る');
	r = await c.admin('decide', { id: id1, action: 'decline', reply: 'バンパーが多すぎるので、見送ります。<script>' });
	ok(r.ok && r.proposal.status === 'declined', '見送り');
	r = await c.p(A, 'my');
	eq([r.proposals[0].status, r.proposals[0].reply.slice(0, 5)], ['declined', 'バンパーが'], '提案者に見送りの返事が見える');
	ok(r.proposals[0].replyAt > 0 && r.proposals[0].decidedAt > 0, '返事の日時');
	eq((await c.p(A, 'withdraw', { id: id1 })).error, 'not_allowed', '見送りの提案は取り下げの対象ではない');
	r = await c.admin('decide', { id: id1, action: 'reply', reply: 'やっぱりもう一度出してね' });
	ok(r.ok && r.proposal.reply.indexOf('もう一度') > 0, '返事の書き直し');
	r = await c.admin('decide', { id: id1, action: 'reopen' });
	eq(r.proposal.status, 'pending', '見送りを提案中に戻せる');
	eq((await c.admin('decide', { id: id1, action: 'reopen' })).error, 'not_allowed', '提案中は戻せない');
	r = await c.admin('decide', { id: id1, action: 'adopt', name: 'あ'.repeat(11) });
	eq(r.error, 'long', '採用の名前直しも 31 バイトまで');
	r = await c.admin('decide', { id: id1, action: 'adopt', name: 'はじめての盤', reply: '採用しました。ありがとう！', tableId: 0 });
	ok(r.ok && r.proposal.status === 'adopted', '採用: ' + JSON.stringify(r));
	eq(r.subGameId, 3, 'サブゲーム情報の新しい番号（偽の入れ物の 4 件目）');
	ok(!r.tableError, '台への追加も通る: ' + r.tableError);
	sg = await c.get('/__stub/subgames');
	eq(sg.records.length, 4, 'サブゲーム情報が 1 件増えた');
	eq(sg.records[3].byType, 6, '足したのは byType 6');
	eq(JSON.parse(sg.records[3].detail.boardJson).format, 'sbo-pinball-board', 'detail.boardJson に盤 JSON');
	eq(JSON.parse(sg.records[3].detail.boardJson).name, 'はじめての盤', '名前は管理者が直した名前');
	eq([JSON.parse(sg.records[3].detail.boardJson).rollovers.length, JSON.parse(sg.records[3].detail.boardJson).slings.length], [3, 2], '版 9：採用した盤の boardJson にレーン 3・スリング 2（byType 6 のサブゲームへ入る）');
	eq([sg.records[0].detail.byBoardCount, sg.records[0].detail.awBoardInfo.slice(0, 3), sg.records[0].detail.szBoardName2],
		[2, [0, 3, 0], 'はじめての盤'], '0 件だった台は、台自身（もとの盤）の次に足される');
	eq(sg.history.length, 2, '履歴は盤の追加と台の変更の 2 件（どちらも元に戻せる）');
	r = await c.p(A, 'my');
	eq([r.proposals[0].status, r.proposals[0].adoptedName, r.proposals[0].reply], ['adopted', 'はじめての盤', '採用しました。ありがとう！'], '提案者に採用と返事が見える');
	eq((await c.p(A, 'withdraw', { id: id1 })).error, 'not_allowed', '採用済みは取り下げられない');
	eq((await c.admin('decide', { id: id1, action: 'adopt' })).error, 'not_allowed', '二重の採用はできない');
	eq((await c.admin('decide', { id: id1, action: 'decline', reply: 'x' })).error, 'not_allowed', '採用済みは見送れない');
	r = await c.admin('get', { id: id1 });
	eq([r.proposal.subGameId, r.proposal.tableId], [3, 0], '管理者の詳細に採用先の番号');
	r = await c.p(B, 'propose', { board: board(1), name: '同じ盤を採用後に', agree: true });
	eq([r.error, r.mine], ['duplicate', false], '採用された盤と同じ盤は、別の人でも断る');

	section('台に足せない時（採用は成立する）・台を選ばない時');
	var s2 = await startStub(['--fast']);
	var c2 = client(s2.base);
	r = await c2.p(A, 'propose', { board: board(3), name: '二つ目', agree: true });
	id2 = r.proposal.id;
	r = await c2.admin('decide', { id: id2, action: 'adopt', tableId: 2 });
	ok(r.ok && r.tableError, 'ピンボールでない台には足せず tableError');
	eq(r.proposal.status, 'adopted', '採用は成立している');
	r = await c2.p(B, 'propose', { board: board(4), name: '三つ目', agree: true });
	r = await c2.admin('decide', { id: r.proposal.id, action: 'adopt', tableId: 1 });
	ok(r.ok && !r.tableError, '選べる盤が 1 件の台にも足せる: ' + r.tableError);
	sg = await c2.get('/__stub/subgames');
	eq([sg.records[1].detail.byBoardCount, sg.records[1].detail.awBoardInfo.slice(0, 3)], [2, [1, 4, 0]], '台 1 の選べる盤に番号 4 が入った');
	r = await c2.p(B, 'propose', { board: board(8), name: '四つ目', agree: true });
	r = await c2.admin('decide', { id: r.proposal.id, action: 'adopt' });
	ok(r.ok && r.subGameId === 5 && r.proposal.tableId === -1, '台を選ばなければ、サブゲーム情報に足すだけ');
	s2.child.kill();

	s.child.kill();
	console.log(nNg === 0 ? '全部通りました（' + nOk + ' 件）' : nNg + ' 件 NG（' + nOk + ' 件 OK）');
	process.exit(nNg === 0 ? 0 : 1);
}

main().catch(function (e) {
	console.error(e);
	process.exit(2);
}).finally(function () {
	stubs.forEach(function (ch) { try { ch.kill(); } catch (e) { /* 終わっていればそのまま */ } });
});
