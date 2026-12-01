/* サッカーの指示書の登録ページ（web/account/soccer-sheet.html・soccer-sheet.js）の画面テスト
 *   実行: node tests/server/test_soccer_sheet_ui.js    （「全部 OK」と出れば成功。playwright と Chromium が要る）
 *   本物の API（server/node/sbosvr_soccer_sheet.js）を、ログインと C 側の検証の代わりの部品をつけて動かし、
 *   ページを実際のブラウザで開いて、一覧・新規作成（基本の作戦からコピー）・検証エラーの表示・ルールの追加と並べ替え・
 *   JSON 編集・削除（確認つき）・公開された他人の指示書のコピー・「AIで日本語から作る」の準備中・
 *   ゲーム内ポップアップ（?popup=1）の閉じる通知を確かめる。
 *   画面の写真は SHOT_DIR（既定 /mnt/project-files/_work/sbo2003-soccer-sheet-ui/）に PC 幅・スマホ幅で置く（deviceScaleFactor 1）。
 *   ここの C 側は、条件・行動の名前と必須の持ち場だけを見る代わりの部品（本物の検証は tests/server/test_main.cpp の "sheet check"）。
 */
var assert = require('assert');
var fs = require('fs');
var os = require('os');
var path = require('path');
var http = require('http');

var strDir = fs.mkdtempSync(path.join(os.tmpdir(), 'sbosheetui-'));
fs.mkdirSync(path.join(strDir, 'SBODATA'));
global.FS = { cwd: function () { return strDir; } };
global.Module = {};
var strShotDir = process.env.SHOT_DIR || '/mnt/project-files/_work/sbo2003-soccer-sheet-ui';
try { fs.mkdirSync(strShotDir, { recursive: true }); } catch (e) { /* 無ければ写真は撮らない */ }

/* ---- ログインの代わり ---- */
var TOK_A = 'a'.repeat(64), TOK_B = 'b'.repeat(64);
var TOKENS = {};
TOKENS[TOK_A] = { account: 'acc-a', name: 'char-a' };
TOKENS[TOK_B] = { account: 'acc-b', name: 'char-b' };
Module['sboAccount'] = {
	tokenInfo: function (t) { return TOKENS[t] || null; },
	reply: function (res, status, obj) {
		res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8' });
		res.end(JSON.stringify(obj));
	},
	Limiter: function () { this.check = function () { return 0; }; this.fail = function () {}; }
};

/* ---- C 側の代わり ---- */
var COND = ['ballOwn', 'ballEnemy', 'ballWall', 'ballCenter', 'pusherOwn', 'pusherEnemy', 'pusherNone', 'nearest', 'remainLe', 'remainGe',
	'diffGe', 'diffLe', 'stalemate', 'ballAt', 'enemyAt', 'mateAt', 'pushFailed'];
var ACT = ['wait', 'pushAround', 'tap', 'receive', 'switchPush', 'waitReturn', 'hold', 'cutBack', 'sidePush', 'stand', 'pushDir', 'follow', 'waitAt'];
var ACT_NEED_PARAM = ['stand', 'pushDir', 'follow', 'waitAt'];
var aMem = [];
global.stringToNewUTF8 = function (s) { aMem.push(s); return aMem.length - 1; };
global.UTF8ToString = function (p) { return aMem[p]; };
global._free = function () {};
function ret(o) { return global.stringToNewUTF8(JSON.stringify(o)); }
global._SboWebSoccerSheetCheck = function (pName, pDesc, pTactic) {
	var name = aMem[pName], desc = aMem[pDesc], t;
	if (!name) { return ret({ ok: false, error: '名前は空にできません' }); }
	if (Buffer.byteLength(name) > 31) { return ret({ ok: false, error: '名前は 31 バイト以内にしてください' }); }
	try { t = JSON.parse(aMem[pTactic]); } catch (e) { return ret({ ok: false, error: 'JSON として読めません' }); }
	if (!Array.isArray(t.roles) || !t.roles.length || !Array.isArray(t.rules)) {
		return ret({ ok: false, error: 'tactic.roles と tactic.rules を指定してください' });
	}
	if (t.rules.length > 32) { return ret({ ok: false, error: 'tactic.rules は 32 個までです' }); }
	for (var i = 0; i < t.rules.length; i++) {
		var r = t.rules[i];
		for (var j = 0; j < (r.when || []).length; j++) {
			if (COND.indexOf(r.when[j].type) < 0) {
				return ret({ ok: false, error: 'tactic.rules[' + i + '].when[' + j + '] の「' + r.when[j].type + '」は知らない条件です（使えるのは ' + COND.join('・') + '）' });
			}
		}
		for (var k = 0; k < (r.do || []).length; k++) {
			var a = r.do[k], act = typeof a === 'string' ? a : a.act;
			if (ACT.indexOf(act) < 0) {
				return ret({ ok: false, error: 'tactic.rules[' + i + '].do[' + k + '] の「' + act + '」は知らない行動です（使えるのは ' + ACT.join('・') + '）' });
			}
			if (ACT_NEED_PARAM.indexOf(act) >= 0 && !(a && a.param)) {
				return ret({ ok: false, error: 'tactic.rules[' + i + '].do[' + k + '] の「' + act + '」には持ち場の名前（param）が必要です' });
			}
		}
	}
	return ret({ ok: true, tactic: { id: 0, name: name, desc: desc, roles: t.roles, params: t.params || {}, rules: t.rules } });
};
global._SboWebSoccerSheetsLoad = function (pJson) { return ret({ ok: true, count: JSON.parse(aMem[pJson]).length }); };
var log = console.log;
console.log = function () {};
require('../../server/node/sbosvr_soccer_sheet.js');
var sh = Module['sboSoccerSheet'];

/* ---- 小さなサーバー：ページ（web/account/）と API ---- */
var strWeb = path.join(__dirname, '..', '..', 'web', 'account');
var MIME = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8' };
var server = http.createServer(function (req, res) {
	var url = decodeURIComponent(String(req.url).split('?')[0]);
	if (sh.handleHttp(req, res, url)) {
		return;
	}
	if (url === '/soccer-sheet') { url = '/soccer-sheet.html'; }
	if (url === '/parent.html') {
		/* ゲーム画面（sbocli.html）の代わり：ポップアップと同じ作りで iframe を重ねる */
		res.writeHead(200, { 'Content-Type': MIME['.html'] });
		res.end('<!doctype html><meta charset="utf-8"><body style="margin:0;background:#222"><p id="st">open</p>' +
			'<iframe id="fr" src="/soccer-sheet.html?popup=1" style="width:100%;height:600px;border:0"></iframe>' +
			'<script>window.addEventListener("message",function(e){if(e.origin===location.origin&&e.data&&e.data.sboSoccerSheet==="close"){document.getElementById("st").textContent="closed";}});</script>');
		return;
	}
	var file = path.join(strWeb, path.basename(url));
	fs.readFile(file, function (err, data) {
		if (err) { res.writeHead(404); res.end(); return; }
		res.writeHead(200, { 'Content-Type': MIME[path.extname(file)] || 'application/octet-stream' });
		res.end(data);
	});
});

var nOk = 0;
function eq(a, b, msg) {
	assert.deepStrictEqual(a, b, msg);
	nOk++;
}

function post(port, url, body) {
	return new Promise(function (resolve, reject) {
		var req = http.request({ port: port, path: url, method: 'POST', headers: { 'Content-Type': 'application/json' } }, function (res) {
			var s = '';
			res.on('data', function (c) { s += c; });
			res.on('end', function () { resolve({ status: res.statusCode, body: JSON.parse(s || '{}') }); });
		});
		req.on('error', reject);
		req.end(JSON.stringify(body));
	});
}

server.listen(0, '127.0.0.1', async function () {
	var port = server.address().port, base = 'http://127.0.0.1:' + port;
	var pw = require('playwright');
	var browser = await pw.chromium.launch({ executablePath: '/opt/pw-browsers/chromium-1243/chrome-linux64/chrome', args: ['--no-sandbox'] });
	var nShot = 0;
	async function shot(page, name) {
		nShot++;
		await page.screenshot({ path: path.join(strShotDir, name + '.png'), fullPage: false });
	}
	try {
		/* 他の人（B）の公開・非公開の指示書を先に作っておく */
		var tB = { roles: ['a', 'b', 'c'], params: { aX: 4, aY: 65 }, rules: [{ name: '通常', when: [], do: [{ act: 'pushAround' }, { act: 'wait' }, { act: 'wait' }] }] };
		var rb1 = await post(port, '/api/soccer/sheets/create', { token: TOK_B, name: 'みんなの型', desc: '公開の説明', public: true, tactic: tB });
		var rb2 = await post(port, '/api/soccer/sheets/create', { token: TOK_B, name: 'ひみつ', public: false, tactic: tB });
		eq(rb1.status, 200); eq(rb2.status, 200);

		/* ================= PC 幅 ================= */
		var ctx = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		await ctx.addInitScript(function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } }, TOK_A);
		var page = await ctx.newPage();
		var errors = [];
		page.on('pageerror', function (e) { errors.push(String(e)); });
		await page.goto(base + '/soccer-sheet.html');
		await page.waitForSelector('#new');

		/* 一覧：最初は空・0/10・AI ボタンは準備中 */
		eq(await page.locator('.tabs button.on').innerText(), '自分の指示書（0/10）');
		await page.click('#ai');
		eq((await page.locator('.msg.info').innerText()).indexOf('準備中') >= 0, true, 'AI ボタンは準備中');
		await shot(page, '01-pc-list-empty');

		/* 新規作成：基本の作戦からコピーして始める */
		await page.click('#new');
		await page.waitForSelector('#name');
		eq(await page.inputValue('#name'), '押し継ぎ型', '最初は基本の作戦の名前が入る');
		eq(await page.locator('.rule').count(), 6, '押し継ぎ型のルールは 6 個');
		var baseOptions = await page.locator('#base option').allInnerTexts();
		eq(baseOptions, ['[基本] 押し継ぎ型', '[基本] 守り重視型', '[サンプル] 押し継ぎ型・先読み', '[サンプル] ニダディフェンス']);
		await page.selectOption('#base', '1');
		eq(await page.inputValue('#name'), '守り重視型', '基本を選び直すと名前も変わる（まだ自分で変えていない時）');
		await page.fill('#name', 'ほし');
		await page.fill('#desc', 'テストの指示書');
		await page.check('#public');
		await shot(page, '02-pc-edit-new');
		await page.click('#save');
		await page.waitForSelector('.card');
		eq(await page.locator('.msg.ok').innerText(), '「ほし」を保存しました。');
		eq(await page.locator('.tabs button.on').innerText(), '自分の指示書（1/10）');
		eq(await page.locator('.card h3').first().innerText().then(function (s) { return s.replace(/\s+/g, ' '); }), 'ほし公開');
		await shot(page, '03-pc-list-one');

		/* 編集：ルールを足して「立つ」にして持ち場を空のまま保存 → API の理由がそのまま出る */
		await page.click('.card >> text=編集');
		await page.waitForSelector('#add-rule');
		var nRules = await page.locator('.rule').count();
		await page.click('#add-rule');
		eq(await page.locator('.rule').count(), nRules + 1);
		var newRule = page.locator('.rule').last();
		await newRule.locator('input[aria-label="ルールの名前"]').fill('立つテスト');
		await newRule.locator('select[aria-label$="の行動"]').first().selectOption('stand');
		await page.click('#save');
		await page.waitForSelector('.msg.ng');
		var ng = await page.locator('.msg.ng').innerText();
		eq(ng.indexOf('保存できませんでした：') === 0 && ng.indexOf('「stand」には持ち場の名前（param）が必要です') >= 0, true, 'API の検証結果をそのまま出す: ' + ng);
		eq(await page.locator('.rule').count(), nRules + 1, 'エラーでも編集の中身は残る');
		await shot(page, '04-pc-edit-error');

		/* 持ち場を入れて直す。条件を足す・ルールを上へ・もう 1 つ足して削除 */
		await newRule.locator('input[aria-label="持ち場の名前"]').first().fill('keeper');
		await newRule.locator('text=＋ 条件を足す').click();
		var cond = newRule.locator('.line').first();
		await cond.locator('select[aria-label="条件"]').selectOption('remainLe');
		await newRule.locator('input.num').first().fill('30');
		await page.click('.rule:last-of-type .rule-head button[title="上へ"]');
		eq(await page.locator('.rule').nth(nRules - 1).locator('input[aria-label="ルールの名前"]').inputValue(), '立つテスト', '↑で 1 つ上へ');
		await page.click('#add-rule');
		await page.locator('.rule').last().locator('button:has-text("削除")').first().click();
		eq(await page.locator('.rule').count(), nRules + 1, '足したルールを削除');
		await page.click('#save');
		await page.waitForSelector('.msg.ok');
		var mine = (await post(port, '/api/soccer/sheets/mine', { token: TOK_A })).body.sheets;
		var got = (await post(port, '/api/soccer/sheets/get', { token: TOK_A, id: mine[0].id })).body.sheet;
		eq(got.tactic.rules[nRules - 1].name, '立つテスト');
		eq(got.tactic.rules[nRules - 1].when, [{ type: 'remainLe', value: 30 }]);
		eq(got.tactic.rules[nRules - 1].do[0], { act: 'stand', param: 'keeper' });
		eq(got.public, true, '公開の旗は残る');

		/* JSON 編集：知らない行動を書くと理由が出る → 直して切り替えるとフォームに反映 */
		await page.click('.card >> text=編集');
		await page.waitForSelector('#mode-json');
		await page.click('#mode-json');
		var json = await page.inputValue('#json');
		var t = JSON.parse(json);
		t.rules[0].do[0] = { act: 'fly' };
		await page.fill('#json', JSON.stringify(t, null, 2));
		await shot(page, '05-pc-edit-json');
		await page.click('#save');
		await page.waitForSelector('.msg.ng');
		ng = await page.locator('.msg.ng').innerText();
		eq(ng.indexOf('「fly」は知らない行動です') >= 0, true, 'JSON でも検証の理由が出る: ' + ng);
		await page.fill('#json', '{こわれ');
		await page.click('#mode-simple');
		eq((await page.locator('.msg.ng').innerText()).indexOf('JSON として読めません') === 0, true, '壊れた JSON は切り替えられない');
		await page.fill('#json', JSON.stringify(t, null, 2).replace('fly', 'wait'));
		await page.click('#mode-simple');
		await page.waitForSelector('.rule');
		eq(await page.locator('.rule').first().locator('select[aria-label$="の行動"]').first().inputValue(), 'wait', 'JSON の直しがフォームに反映');
		await page.click('#save');
		await page.waitForSelector('.msg.ok');

		/* 同じ名前の作成は理由が出る */
		await page.click('#new');
		await page.fill('#name', 'ほし');
		await page.click('#save');
		await page.waitForSelector('.msg.ng');
		eq((await page.locator('.msg.ng').innerText()).length > 10, true, '同じ名前は理由つきで断られる: ' + await page.locator('.msg.ng').innerText());
		await page.fill('#name', 'ふたつめ');
		await page.click('#save');
		await page.waitForSelector('.msg.ok');
		eq(await page.locator('.card').count(), 2);

		/* 公開された他人の指示書：非公開は出ない・コピー・同じ名前は番号つき */
		await page.click('.tabs button >> text=みんなの公開指示書');
		await page.waitForSelector('.card');
		eq(await page.locator('.card').count(), 1, '他人の非公開は出ない');
		eq(await page.locator('.card h3').innerText(), 'みんなの型');
		await shot(page, '06-pc-public');
		await page.click('button:has-text("コピーして自分の指示書にする")');
		await page.waitForSelector('.msg.ok');
		eq((await page.locator('.msg.ok').innerText()).indexOf('「みんなの型」としてコピーしました') === 0, true);
		await page.click('.tabs button >> text=みんなの公開指示書');
		await page.waitForSelector('button:has-text("コピーして自分の指示書にする")');
		await page.click('button:has-text("コピーして自分の指示書にする")');
		await page.waitForSelector('.msg.ok');
		eq((await page.locator('.msg.ok').innerText()).indexOf('「みんなの型2」としてコピーしました') === 0, true, '同じ名前なら番号をつける');
		mine = (await post(port, '/api/soccer/sheets/mine', { token: TOK_A })).body.sheets;
		eq(mine.map(function (s) { return s.name + ':' + s.public; }).sort(), ['ふたつめ:false', 'ほし:true', 'みんなの型2:false', 'みんなの型:false'].sort(), 'コピーは非公開');
		await shot(page, '07-pc-list-copied');

		/* 削除：確認でやめる → 残る。確認して削除 → 消える */
		await page.click('.card:has-text("ふたつめ") >> text=削除');
		await page.waitForSelector('#modal.on');
		eq((await page.locator('#modal-text').innerText()).indexOf('指示書「ふたつめ」を削除します') === 0, true);
		await shot(page, '08-pc-delete-confirm');
		await page.click('#modal-btns >> text=やめる');
		eq(await page.locator('.card').count(), 4, 'やめると残る');
		await page.click('.card:has-text("ふたつめ") >> text=削除');
		await page.click('#modal-btns >> text=削除する');
		await page.waitForFunction(function () { return document.querySelectorAll('.card').length === 3; });
		eq(await page.locator('.card').count(), 3);
		eq((await post(port, '/api/soccer/sheets/mine', { token: TOK_A })).body.sheets.length, 3);

		/* 上限：10 件作ると「新しく作る」が押せない */
		for (var i = 0; i < 7; i++) {
			var rc = await post(port, '/api/soccer/sheets/create', { token: TOK_A, name: 'x' + i, tactic: tB });
			eq(rc.status, 200);
		}
		await page.click('.tabs button >> text=みんなの公開指示書');
		await page.click('.tabs button >> text=自分の指示書');
		await page.waitForFunction(function () { return document.querySelector('.tabs button.on').textContent.indexOf('10/10') >= 0; });
		eq(await page.locator('#new').isDisabled(), true, '10 件で新規作成は押せない');
		eq(await page.locator('.tabs button.on').innerText(), '自分の指示書（10/10）');
		await shot(page, '09-pc-list-full');
		eq(errors, [], 'ページのエラーなし');
		await ctx.close();

		/* ================= ログインの記憶が無い ================= */
		var ctx2 = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		var p2 = await ctx2.newPage();
		await p2.goto(base + '/soccer-sheet.html');
		await p2.waitForSelector('.msg.ng');
		eq((await p2.locator('.msg.ng').innerText()).indexOf('ログインの記憶がありません') >= 0, true);
		await ctx2.close();
		var ctx3 = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		await ctx3.addInitScript(function () { try { localStorage.setItem('sbo_device_token', 'c'.repeat(64)); } catch (e) { /* なし */ } });
		var p3 = await ctx3.newPage();
		await p3.goto(base + '/soccer-sheet.html');
		await p3.waitForSelector('.msg.ng');
		eq((await p3.locator('.msg.ng').innerText()).indexOf('ログインの記憶が無効です') >= 0, true, '無効なトークンは 401 の文');
		await ctx3.close();

		/* ================= ゲーム内ポップアップ（iframe）：閉じる通知 ================= */
		var ctx4 = await browser.newContext({ viewport: { width: 1100, height: 700 }, deviceScaleFactor: 1 });
		await ctx4.addInitScript(function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } }, TOK_B);
		var p4 = await ctx4.newPage();
		await p4.goto(base + '/parent.html');
		var fr = p4.frameLocator('#fr');
		await fr.locator('#new').waitFor();
		eq(await fr.locator('#close').isVisible(), true, 'ポップアップでは閉じるボタンが出る');
		await fr.locator('#close').click();
		await p4.waitForFunction(function () { return document.getElementById('st').textContent === 'closed'; });
		await p4.goto(base + '/parent.html');
		await fr.locator('#new').waitFor();
		await fr.locator('#new').focus();
		await p4.keyboard.press('Escape');
		await p4.waitForFunction(function () { return document.getElementById('st').textContent === 'closed'; });
		await ctx4.close();
		var ctx5 = await browser.newContext({ viewport: { width: 1100, height: 700 }, deviceScaleFactor: 1 });
		var p5 = await ctx5.newPage();
		await ctx5.addInitScript(function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } }, TOK_B);
		await p5.goto(base + '/soccer-sheet.html');
		await p5.locator('#new').waitFor();
		eq(await p5.locator('#close').isVisible(), false, '単独のタブでは閉じるボタンは出ない');
		await ctx5.close();

		/* ================= スマホ幅 ================= */
		var ctx6 = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		await ctx6.addInitScript(function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } }, TOK_B);
		var pm = await ctx6.newPage();
		await pm.goto(base + '/soccer-sheet.html?popup=1');
		await pm.waitForSelector('.card');
		await shot(pm, '10-mobile-list');
		eq(await pm.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（一覧）');
		await pm.tap('#new').catch(function () { return pm.click('#new'); });
		await pm.waitForSelector('#name');
		await shot(pm, '11-mobile-edit-top');
		await pm.evaluate(function () { document.querySelector('.rule').scrollIntoView(); });
		await shot(pm, '12-mobile-edit-rules');
		eq(await pm.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（編集）');
		await pm.click('#mode-json');
		await shot(pm, '13-mobile-edit-json');
		await ctx6.close();
	} finally {
		await browser.close();
		server.close();
	}
	console.log = log;
	console.log('全部 OK（' + nOk + ' 件の確認・写真 ' + nShot + ' 枚 → ' + strShotDir + '）');
	fs.rmSync(strDir, { recursive: true, force: true });
});
