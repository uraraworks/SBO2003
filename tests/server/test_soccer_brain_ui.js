/* 管理者の頭脳（Lua）エディタ（web/account/soccer-brain.html・soccer-brain.js）の画面テスト
 *   実行: node tests/server/test_soccer_brain_ui.js    （「全部 OK」と出れば成功。playwright と Chromium が要る）
 *   本物の API（server/node/sbosvr_soccer_sheet.js の /api/admin/soccer-brain/*）を、C 側・データ側の代わりの部品（soccer_brain_mock.js）をつけて動かし、
 *   ページを実際のブラウザで開いて確かめる：ログインしていない時の案内（管理ページへのリンク・編集欄を出さない）・一覧と稼働状況（失敗があれば赤）・
 *   サンプルの読み込み・構文チェック（行番号つきのエラー・行番号の欄に印・「この行へ移動」）・保存の前の検査で断る・保存（履歴 ID・履歴の表）・
 *   試験（左＝編集中の Lua・右＝相手・得点・押した回数・膠着・命令数・失敗した判断・log の出力・まとめて試す・書き間違いの行表示）・
 *   履歴の「元に戻す」（確認 → 反映）・履歴の版を編集欄へ読み込む・頭脳を外す・新しい作戦を足す・書きかけの控えと復元・スマホ幅。
 *   元に戻す・しおりは、本番ではデータ API（/api/admin/ai/*）が受け持つので、ここでは同じ形の返事を返す代わりの部品を置く。
 *   本物の検査・試合・保存の確かめは tests/server/test_main.cpp の "SOCCER BRAIN" の節と、ローカルで本物の server を動かした確認（docs/soccer-brain.md）。
 *   画面の写真は SHOT_DIR（既定 /mnt/project-files/_work/sbo2003-soccer-brain/）に PC 幅・スマホ幅で置く。
 */
var assert = require('assert');
var fs = require('fs');
var os = require('os');
var path = require('path');
var http = require('http');

var strDir = fs.mkdtempSync(path.join(os.tmpdir(), 'sbobrainui-'));
fs.mkdirSync(path.join(strDir, 'SBODATA'));
global.FS = { cwd: function () { return strDir; } };
global.Module = {};
var strShotDir = process.env.SHOT_DIR || '/mnt/project-files/_work/sbo2003-soccer-brain';
try { fs.mkdirSync(strShotDir, { recursive: true }); } catch (e) { /* 無ければ写真は撮らない */ }

var M = require('./soccer_brain_mock.js');
/* 管理ページのログインは Cookie（sbo_admin=ok）。mock の withAdminCookie は何もしないので、ここで Cookie から session を入れる */
Module['sboAccount'].withAdminCookie = function (body, req) {
	if (/(^|;\s*)sbo_admin=ok(;|$)/.test(String(req.headers.cookie || ''))) { body.session = 'admin-ok'; }
};
Module['sboAccount'].reply = function (res, status, obj) {
	res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8' });
	res.end(JSON.stringify(obj));
};
var log = console.log;
console.log = function () {};
require('../../server/node/sbosvr_soccer_sheet.js');
var sh = Module['sboSoccerSheet'];

/* ---- 元に戻す・しおりの代わり（本番は sbosvr_data.js の /api/admin/ai/*。同じ形：previewId なしは下見 → previewId つきで反映） ---- */
var nPreview = 0, nBookmarks = 0;
function aiUndo(body) {
	var e = M.store.history.entries.filter(function (x) { return x.historyId === body.historyId; })[0];
	if (!e) { return { status: 404, body: { error: 'not_found' } }; }
	if (e.undoneBy) { return { status: 400, body: { error: 'already', message: 'もう元に戻してあります' } }; }
	if (!body.previewId) { return { status: 200, body: { preview: true, previewId: 'pv' + (++nPreview), message: '履歴 ' + e.historyId + ' を元に戻します（1 件）' } }; }
	var rec = M.store.records[e.items[0].id];
	rec.detail.tactics = e.items[0].before.detail.tactics;
	var u = { historyId: ++M.store.history.seq, at: Date.now(), op: 'undo', kind: 'subGame', by: '管理ページ', note: '', undoOf: e.historyId, items: [{ id: e.items[0].id, before: e.items[0].after, after: JSON.parse(JSON.stringify(rec)) }] };
	M.store.history.entries.push(u);
	e.undoneBy = u.historyId;
	return { status: 200, body: { ok: true, historyId: u.historyId } };
}

/* ---- 小さなサーバー：ページ（web/account/）と API ---- */
var strWeb = path.join(__dirname, '..', '..', 'web', 'account');
var MIME = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8' };
var server = http.createServer(function (req, res) {
	var url = decodeURIComponent(String(req.url).split('?')[0]);
	if (url === '/api/admin/ai/undo' || url === '/api/admin/ai/bookmark') {
		var a = [];
		req.on('data', function (c) { a.push(c); });
		req.on('end', function () {
			var body = JSON.parse(Buffer.concat(a).toString() || '{}'), r;
			if (!/sbo_admin=ok/.test(String(req.headers.cookie || ''))) { r = { status: 401, body: { error: 'session' } }; }
			else if (url === '/api/admin/ai/undo') { r = aiUndo(body); }
			else { nBookmarks++; r = { status: 200, body: { ok: true, bookmarkId: nBookmarks, name: body.name } }; }
			res.writeHead(r.status, { 'Content-Type': 'application/json' });
			res.end(JSON.stringify(r.body));
		});
		return;
	}
	if (sh.handleHttp(req, res, url)) { return; }
	if (url === '/soccer-brain') { url = '/soccer-brain.html'; }
	var file = url === '/soccer-brain-neighbor.lua' ? path.join(__dirname, '..', '..', 'docs', 'soccer-brain-neighbor.lua') : path.join(strWeb, path.basename(url));
	fs.readFile(file, function (err, data) {
		if (err) { res.writeHead(404); res.end(); return; }
		res.writeHead(200, { 'Content-Type': MIME[path.extname(file)] || 'application/octet-stream' });
		res.end(data);
	});
});

var nOk = 0;
function eq(a, b, msg) { assert.deepStrictEqual(a, b, msg); nOk++; }
function ok(c, msg) { assert.ok(c, msg); nOk++; }

server.listen(0, '127.0.0.1', async function () {
	var port = server.address().port, base = 'http://127.0.0.1:' + port;
	var pw = require('playwright');
	var browser = await pw.chromium.launch({ executablePath: '/opt/pw-browsers/chromium-1243/chrome-linux64/chrome', args: ['--no-sandbox'] });
	async function shot(page, name) { await page.screenshot({ path: path.join(strShotDir, name + '.png'), fullPage: true }); }
	async function newPage(opt, bAdmin) {
		var ctx = await browser.newContext(Object.assign({ viewport: { width: 1100, height: 900 }, deviceScaleFactor: 1 }, opt || {}));
		if (bAdmin !== false) { await ctx.addCookies([{ name: 'sbo_admin', value: 'ok', url: base }]); }
		var page = await ctx.newPage();
		page.errors = [];
		page.on('pageerror', function (e) { page.errors.push(String(e)); });
		page.dialogs = [];
		page.on('dialog', function (d) { page.dialogs.push(d.message()); d.accept(d.type() === 'prompt' ? d.defaultValue() : undefined); });
		return page;
	}
	var GOOD = 'function decide(obs)\n  return { WAIT, WAIT, WAIT }\nend\n';
	var BAD = 'function decide(obs)\n  retrun {\nend\n';
	try {
		/* ================= ログインしていない ================= */
		var p0 = await newPage({}, false);
		await p0.goto(base + '/soccer-brain');
		await p0.waitForSelector('#msg .msg.ng');
		ok((await p0.locator('#msg').innerText()).indexOf('ログインしていません') >= 0, 'ログインの案内');
		eq(await p0.locator('#msg a').getAttribute('href'), '/admin', '管理ページへのリンク');
		eq(await p0.locator('#edit-card').isVisible(), false, '編集欄は出さない');
		eq(await p0.locator('#run-card').isVisible(), false);
		await shot(p0, '00-no-login');
		eq(p0.errors, []);

		/* ================= 管理者：PC 幅 ================= */
		M.reset();
		var page = await newPage();
		await page.goto(base + '/soccer-brain');
		await page.waitForSelector('#tactic option', { state: 'attached' });
		eq(await page.locator('#tactic option').allInnerTexts(), ['1：押し継ぎ型（ルール表）', '2：守り重視型（ルール表）'], '今効いている作戦の表');
		ok((await page.locator('#status-body').innerText()).indexOf('失敗（ルール表へ退避）2 回') >= 0, '稼働状況：失敗の数');
		ok((await page.locator('#status-body').innerText()).indexOf('boom') >= 0, '稼働状況：最後の失敗の理由');
		ok((await page.locator('#status-body .msg.ng').count()) === 1, '失敗があれば赤く出す');
		ok((await page.locator('#msg').innerText()).indexOf('サッカーの設定がまだありません') >= 0, '設定が無い時の案内');
		eq(await page.inputValue('#script'), '', '頭脳なしの作戦は空の編集欄');
		eq(await page.locator('#gutter div').count(), 1, '行番号');

		/* サンプルの読み込み（隣押し型は docs の元ファイルを配る） */
		await page.selectOption('#sample', 'wait');
		ok((await page.inputValue('#script')).indexOf('function decide') >= 0, 'サンプル（待つだけ）');
		await page.selectOption('#sample', 'neighbor');
		await page.waitForFunction(function () { return document.getElementById('script').value.indexOf('隣押し型') >= 0; });
		eq(await page.inputValue('#script'), fs.readFileSync(path.join(__dirname, '..', '..', 'docs', 'soccer-brain-neighbor.lua'), 'utf8'), '隣押し型は docs の元ファイルと同じ');
		ok(await page.locator('#gutter div').count() > 100, '行番号が行数だけ並ぶ');
		ok(/\d+ \/ 16384 バイト/.test(await page.locator('#bytes').innerText()), 'バイト数の表示');
		await page.selectOption('#sample', 'right');

		/* 構文チェック：書き間違い（行番号つき） */
		await page.fill('#script', BAD);
		await page.click('#check');
		await page.waitForSelector('#check-out .scripterr');
		ok((await page.locator('#check-out .where').innerText()).indexOf('3行目') >= 0, 'エラーの行');
		ok((await page.locator('#check-out .scripterr').innerText()).indexOf('syntax error') >= 0, 'エラーの理由');
		eq(await page.locator('#gutter div.err').innerText(), '3', '行番号の欄に印');
		eq((await page.locator('#check-out pre.src').innerText()).replace(/\s+/g, ''), '3end', 'その行の文');
		await shot(page, '01-syntax-error');
		await page.click('#check-out button');
		eq(await page.evaluate(function () { var t = document.getElementById('script'); return t.value.slice(t.selectionStart, t.selectionEnd); }), 'end', '「この行へ移動」でその行を選ぶ');
		/* 保存は検査で断られ、何も保存されない */
		await page.click('#save');
		await page.waitForFunction(function () { return /検査で断られました/.test(document.getElementById('msg').textContent); });
		eq(M.aApplied.length, 0, '書き間違いは保存しない');
		/* 直して構文チェック */
		await page.fill('#script', GOOD);
		await page.click('#check');
		await page.waitForFunction(function () { return /問題ありません/.test(document.getElementById('msg').textContent); });
		eq(await page.locator('#check-out .scripterr').count(), 0, '直したらエラーは消える');
		eq(await page.locator('#gutter div.err').count(), 0);

		/* 保存（設定が無いので、足すか確かめる → 足して保存） */
		await page.fill('#note', '最初の版');
		await page.click('#save');
		await page.waitForFunction(function () { return /保存しました/.test(document.getElementById('msg').textContent); });
		ok(page.dialogs.some(function (d) { return d.indexOf('サッカーの設定を新しく足して') >= 0; }), 'サッカーの設定が無い時は確認する');
		ok((await page.locator('#msg').innerText()).indexOf('履歴 1') >= 0, '履歴 ID を表示');
		eq(M.aApplied.length, 1);
		eq(M.aApplied[0].changes.detail.tactics[0].brainScript, GOOD, '保存した中身');
		await page.waitForFunction(function () { return document.querySelectorAll('#hist-out tbody tr').length === 1; });
		ok((await page.locator('#hist-out').innerText()).indexOf('最初の版') >= 0, '履歴の表にひとこと');
		eq(await page.locator('#tactic option:checked').innerText(), '1：押し継ぎ型（頭脳あり）');

		/* 2 回目の保存と、版の読み込み */
		var V2 = 'function decide(obs)\n  log("v2")\n  return { WAIT, WAIT, WAIT }\nend\n';
		await page.fill('#script', V2);
		await page.fill('#note', '2 版');
		await page.click('#save');
		await page.waitForFunction(function () { return document.querySelectorAll('#hist-out tbody tr').length === 2; });
		eq(M.aApplied[1].id, 0, '2 回目は同じ設定を更新');
		await shot(page, '02-saved');

		/* ================= 試験 ================= */
		eq(await page.locator('#foe option').allInnerTexts(), ['1：押し継ぎ型（保存済みの頭脳）', '2：守り重視型（ルール表）', '別の Lua を貼って試す…']);
		await page.selectOption('#foe', 'base:2');
		await page.fill('#seed', '7');
		await page.fill('#maxsec', '60');
		await page.click('#run');
		await page.waitForSelector('#run-out .scoreline');
		var q = M.aSimCalls[M.aSimCalls.length - 1];
		eq([q.left.kind, q.left.script, q.left.fallback, q.right, q.seed, q.maxSec], ['brain', V2, 1, { kind: 'base', id: 2 }, 7, 60], '編集中の Lua（保存前でも）を左に・相手を右に渡す');
		eq((await page.locator('#run-out .scoreline').innerText()).replace(/\s+/g, ' '), '2 - 1 左の勝ち（5 秒）');
		var txt = await page.locator('#run-out').innerText();
		ok(txt.indexOf('押した回数 左 8／右 5') >= 0, '押した回数');
		ok(txt.indexOf('ボールが動かなかった最長') >= 0 && txt.indexOf('膠着 0 回') >= 0 && txt.indexOf('仕切り直し 0 回') >= 0, '膠着・仕切り直し');
		ok(txt.indexOf('命令数の最大 500') >= 0 && txt.indexOf('失敗した判断 0') >= 0 && txt.indexOf('不正な命令 0') >= 0, '使った命令数・失敗した判断');
		ok((await page.locator('#run-out table.t').innerText()).indexOf('500 / 200') >= 0, '頭脳の記録の表');
		eq(await page.locator('#run-out pre.log').innerText(), 'hi', 'log の出力');
		await shot(page, '03-run-result');

		/* 頭脳が失敗した試合：失敗した判断の行 */
		await page.fill('#script', 'function decide(obs) BOOM() end');
		await page.fill('#seeds', '3');
		await page.click('#run');
		await page.waitForFunction(function () { return document.querySelectorAll('#run-out .scoreline').length === 3; });
		eq(M.aSimCalls.slice(-3).map(function (r) { return r.seed; }), [7, 8, 9], '種を 1 ずつ増やしてまとめて試す');
		ok((await page.locator('#run-out .msg.ng').first().innerText()).indexOf('brain:2: boom') >= 0, '失敗した判断の理由');
		ok((await page.locator('#run-out .chip.ng').allInnerTexts()).some(function (t) { return t.indexOf('失敗した判断 3') >= 0; }), '失敗した判断の数');
		await shot(page, '04-run-errors');
		await page.fill('#seeds', '1');

		/* 書き間違いのまま試合を始めると、行つきで断られる */
		await page.fill('#script', 'BADLEFT\nx\ny');
		await page.click('#run');
		await page.waitForSelector('#run-out .scripterr');
		ok((await page.locator('#run-out .where').innerText()).indexOf('3行目') >= 0, '試験でも書き間違いは行つき');
		eq(await page.locator('#gutter div.err').count(), 1, '編集欄の行番号にも印');
		await page.fill('#script', V2);

		/* 相手に別の Lua */
		await page.selectOption('#foe', 'lua');
		await page.fill('#foe-script', GOOD);
		await page.click('#run');
		await page.waitForSelector('#run-out .scoreline');
		q = M.aSimCalls[M.aSimCalls.length - 1];
		eq([q.right.kind, q.right.script, q.right.fallback], ['brain', GOOD, 1], '相手にも Lua を渡せる');
		await page.selectOption('#foe', 'base:2');

		/* ================= 元に戻す ================= */
		page.dialogs.length = 0;
		var nBefore = M.store.history.entries.length;
		await page.locator('#hist-out tbody tr').first().locator('button', { hasText: '元に戻す' }).click();
		await page.waitForFunction(function () { return /元に戻しました/.test(document.getElementById('msg').textContent); });
		ok(page.dialogs[0].indexOf('履歴 2') >= 0, '確認の文');
		eq(M.store.history.entries.length, nBefore + 1, '元に戻しも履歴に残る');
		await page.waitForFunction(function (v) { return document.getElementById('script').value === v; }, GOOD);
		eq(await page.inputValue('#script'), GOOD, '元に戻すと編集欄も保存済みの版（1 版）に戻る');
		ok((await page.locator('#hist-out').innerText()).indexOf('戻し済み') >= 0, '戻し済みの表示');
		ok((await page.locator('#hist-out').innerText()).indexOf('元に戻した（履歴 2 を）') >= 0);
		await shot(page, '05-undone');

		/* 履歴の版を編集欄へ */
		await page.locator('#hist-out tbody tr').filter({ hasText: '2 版' }).locator('button', { hasText: '保存後の版を編集欄へ' }).click();
		await page.waitForFunction(function (v) { return document.getElementById('script').value === v; }, V2);
		ok((await page.locator('#msg').innerText()).indexOf('履歴 2') >= 0, '版を読み込んだ案内');

		/* しおり */
		await page.click('#bookmark');
		await page.waitForFunction(function () { return /しおりを付けました/.test(document.getElementById('msg').textContent); });
		eq(nBookmarks, 1);

		/* 書きかけの控えと復元 */
		await page.fill('#script', 'function decide(obs) return { WAIT, WAIT, WAIT } end -- 書きかけ');
		await page.reload();
		await page.waitForFunction(function () { return /書きかけ/.test(document.getElementById('script').value); });
		ok((await page.locator('#msg').innerText()).indexOf('書きかけだった内容を戻しました') >= 0, '書きかけの復元の案内');
		await page.selectOption('#sample', 'saved');
		eq(await page.inputValue('#script'), GOOD, '保存済みの版に戻せる');

		/* 頭脳を外す */
		page.dialogs.length = 0;
		await page.click('#remove');
		await page.waitForFunction(function () { return /頭脳を外しました/.test(document.getElementById('msg').textContent); });
		eq(M.aApplied[M.aApplied.length - 1].changes.detail.tactics[0].brainScript, undefined, 'ルール表だけに戻る');
		eq(await page.locator('#tactic option:checked').innerText(), '1：押し継ぎ型（ルール表）');

		/* 新しい作戦を足す */
		await page.click('#new-open');
		ok(await page.locator('#new-box').isVisible());
		await page.click('#save');
		await page.waitForFunction(function () { return /名前を入れてください/.test(document.getElementById('msg').textContent); });
		await page.fill('#new-name', '頭脳A');
		await page.selectOption('#new-fallback', '2');
		await page.click('#save');
		await page.waitForFunction(function () { return /新しい作戦を足して保存しました/.test(document.getElementById('msg').textContent); });
		var tn = M.aApplied[M.aApplied.length - 1].changes.detail.tactics.filter(function (t) { return t.id === 10; })[0];
		eq([tn.name, tn.roles], ['頭脳A', ['a', 'b', 'c']]);
		eq(await page.locator('#tactic option:checked').innerText(), '10：頭脳A（頭脳あり）');
		await shot(page, '06-new-tactic');
		eq(page.errors, [], '画面のエラーなし');

		/* ================= スマホ幅 ================= */
		var pm = await newPage({ viewport: { width: 390, height: 800 }, isMobile: true, hasTouch: true });
		await pm.goto(base + '/soccer-brain');
		await pm.waitForSelector('#tactic option', { state: 'attached' });
		await pm.selectOption('#tactic', '10');
		await pm.click('#run');
		await pm.waitForSelector('#run-out .scoreline');
		eq(await pm.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth + 1; }), true, 'スマホ幅で横にはみ出さない');
		await shot(pm, '07-mobile');
		eq(pm.errors, []);
	} catch (e) {
		log(e && e.stack || e);
		process.exitCode = 1;
	}
	await browser.close();
	server.close();
	if (!process.exitCode) { log('全部 OK（' + nOk + ' 項目）'); }
});
