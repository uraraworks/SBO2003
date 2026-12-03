/* サッカーの指示書の登録ページ（web/account/soccer-sheet.html・soccer-sheet.js）の画面テスト
 *   実行: node tests/server/test_soccer_sheet_ui.js    （「全部 OK」と出れば成功。playwright と Chromium が要る）
 *   本物の API（server/node/sbosvr_soccer_sheet.js）を、ログインと C 側の検証の代わりの部品をつけて動かし、
 *   ページを実際のブラウザで開いて、一覧・新規作成（基本の作戦からコピー）・検証エラーの表示・ルールの追加と並べ替え・
 *   JSON 編集・削除（確認つき）・公開された他人の指示書のコピー・「スクリプトで書く」（貼り付け・保存・行つきエラー・
 *   「作戦表から書き出す」・かんたん／JSON／スクリプトの行き来・保存した文章が編集で戻る）・
 *   ゲーム内ポップアップ（?popup=1）の閉じる通知・「別タブで開く」（ポップアップの時だけ出る・window.open の呼び出し・
 *   編集中／スマホ幅の確認・PC では閉じる）・URL 直（/soccer-sheet）をトークンあり／なし／無効で開いた時の様子を確かめる。
 *   一覧の整理（スクリプトの貼り付け保存と書式エラー・公開切替・コピー・元のスクリプトのコピー・「試し場で開く」の受け渡し・「くわしい編集」の折りたたみ・ポップアップ・スマホ幅）の写真は
 *   LAB_SHOT_DIR（既定 /mnt/project-files/_work/sbo2003-soccer-lab-ui/。20〜25 番）。
 *   画面の写真は SHOT_DIR（既定 /mnt/project-files/_work/sbo2003-soccer-sheet-ui/）に、スクリプトの画面の写真は
 *   SCRIPT_SHOT_DIR（既定 /mnt/project-files/_work/sbo2003-soccer-script/）に PC 幅・スマホ幅で置く（deviceScaleFactor 1）。
 *   ここの C 側は、条件・行動の名前と必須の持ち場だけを見る代わりの部品（本物の検証は tests/server/test_main.cpp の "sheet check"）。
 *   スクリプトの変換・書き出しの C 側も代わりの部品：基本の「押し継ぎ型」のスクリプト（本物の書き出しの結果をそのまま写したもの）は
 *   基本の作戦表に、「ボールが近い」の行は行番号つきのエラーに、それ以外は「役割」の行だけを読む。
 *   本物の変換（書式・エラーの行・往復）は tests/server/test_main.cpp の "script" の行が確かめる。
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
var strLabShotDir = process.env.LAB_SHOT_DIR || '/mnt/project-files/_work/sbo2003-soccer-lab-ui';
var strScriptShotDir = process.env.SCRIPT_SHOT_DIR || '/mnt/project-files/_work/sbo2003-soccer-script';
try { fs.mkdirSync(strShotDir, { recursive: true }); } catch (e) { /* 無ければ写真は撮らない */ }
try { fs.mkdirSync(strLabShotDir, { recursive: true }); } catch (e) { /* 無ければ写真は撮らない */ }
try { fs.mkdirSync(strScriptShotDir, { recursive: true }); } catch (e) { /* 無ければ写真は撮らない */ }

/* ---- ログインの代わり ---- */
var TOK_A = 'a'.repeat(64), TOK_B = 'b'.repeat(64), TOK_C = 'e'.repeat(64);
var TOKENS = {};
TOKENS[TOK_A] = { account: 'acc-a', name: 'char-a' };
TOKENS[TOK_B] = { account: 'acc-b', name: 'char-b' };
TOKENS[TOK_C] = { account: 'acc-c', name: 'char-c' };		/* 一覧の整理（貼り付け保存・公開切替・コピー・試し場へ）の確認用 */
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
	'diffGe', 'diffLe', 'stalemate', 'ballAt', 'enemyAt', 'mateAt', 'pushFailed', 'ballNear', 'myPushFailed'];
var ACT = ['wait', 'pushAround', 'tap', 'receive', 'switchPush', 'waitReturn', 'hold', 'cutBack', 'sidePush', 'stand', 'pushDir', 'follow', 'waitAt', 'approachPush'];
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

/* ---- スクリプトの変換・書き出しの代わり ---- */
var BASES = (function () {
	var win = {};
	new Function('window', fs.readFileSync(path.join(__dirname, '..', '..', 'web', 'account', 'soccer-sheet-base.js'), 'utf8'))(win);
	return win.SBO_SHEET_BASES;
})();
/* 基本の「押し継ぎ型」を、本物の書き出し（作戦表→スクリプト。名前・説明の行なし）にしたもの */
var CANNED_SCRIPT = [
	'役割 chaser relay keeper', '',
	'持ち場 back 距離 3 行 66', '持ち場 chaser 距離 4 行 65', '持ち場 keeper 距離 1 行 65 先 -3 横ずれ 0 上限 5 余裕 1', '持ち場 relay 距離 6 行 64', '',
	'ルール 膠着で押し手を引く', '  もし 膠着 引く側 なら', '    chaser は 待つ', '    relay は 持ち場に残る', '    keeper は 持ち場に残る', '',
	'ルール 膠着で横へ逃がす', '  もし 膠着 逃がす側 なら', '    chaser は 横へ逃がす', '    relay は 持ち場に残る', '    keeper は 持ち場に残る', '',
	'ルール 敵が押している自陣', '  もし 押したのは敵 かつ ボールが自陣 なら', '    chaser は 回り込んで押す', '    relay は 戻り球を待つ back', '    keeper は ボールに付いていく keeper', '',
	'ルール 敵陣の壁際で押し継ぎ', '  もし ボールが敵陣 かつ ボールが壁際 1マス以内 かつ 押したのは味方 なら', '    chaser は 回り込んで押す', '    relay は 先回り', '    keeper は ボールに付いていく keeper', '',
	'ルール 受け手が近い', '  もし ボールに一番近いのは relay かつ ボールが敵陣 なら', '    chaser は ちょん押し', '    relay は 回り込んで押す', '    keeper は ボールに付いていく keeper', '',
	'ルール 通常', '  いつでも', '    chaser は 回り込んで押す', '    relay は 先回り', '    keeper は ボールに付いていく keeper', ''
].join('\n');
global._SboWebSoccerScriptCompile = function (pScript, pName, pDesc) {
	var script = aMem[pScript], name = aMem[pName], desc = aMem[pDesc];
	function ng(line, col, reason, hint) {
		var o = { ok: false, line: line, col: col, reason: reason, hint: hint };
		o.error = (line ? line + '行目' + (col ? ' ' + col + '文字目' : '') + '：' : '') + reason + (hint ? '（' + hint + '）' : '');
		return ret(o);
	}
	var lines = script.split('\n');
	for (var i = 0; i < lines.length; i++) {
		var c = lines[i].indexOf('ボールが近い');
		if (c >= 0) {
			return ng(i + 1, c + 1, '「ボールが近い」は使えない条件です', '近い書き方：ボールが自陣 / ボールが敵陣 / ボールが壁際 / ボールが壁際 ○マス以内。全部の条件は、文書「サッカーの指示書スクリプト」の命令一覧を見てください');
		}
	}
	var nm = name || ((/^作戦 (.*)$/m.exec(script) || [])[1] || '');
	if (!nm) { return ng(0, 0, '名前が決まっていません', '名前の欄に書くか、スクリプトの先頭に「作戦 名前」の行を書いてください'); }
	var tactic;
	if (script === CANNED_SCRIPT) {
		tactic = JSON.parse(JSON.stringify(BASES[0].tactic));
	} else {
		var m = /^役割 (.*)$/m.exec(script);
		if (!m) { return ng(0, 0, '「役割」の行がありません', '例：役割 追い手 受け手 守り。選手 1・2・3 の順に書きます'); }
		tactic = { roles: m[1].split(/\s+/), params: {}, rules: [{ name: '通常', when: [], do: [{ act: 'wait' }] }] };
	}
	tactic.id = 0; tactic.name = nm; tactic.desc = desc;
	return ret({ ok: true, tactic: tactic, name: nm, desc: desc });
};
global._SboWebSoccerScriptExport = function (pTactic, nMeta) {
	var t = JSON.parse(aMem[pTactic]);
	if (!Array.isArray(t.roles) || !t.roles.length) { return ret({ ok: false, error: 'tactic.roles を指定してください' }); }
	if (JSON.stringify(t.roles) === JSON.stringify(BASES[0].tactic.roles) && t.rules.length === 6 && t.rules[0].name === '膠着で押し手を引く') {
		return ret({ ok: true, script: CANNED_SCRIPT });
	}
	var out = '役割 ' + t.roles.join(' ') + '\n';
	t.rules.forEach(function (rule) {
		out += '\nルール ' + (rule.name || '') + '\n  いつでも\n' + t.roles.map(function (ro) { return '    ' + ro + ' は 待つ\n'; }).join('');
	});
	return ret({ ok: true, script: out });
};
/* 試し場（/soccer-lab）が開ける程度の代わりの部品（受け渡しの確認用。試合そのものは tests/server/test_soccer_sim_ui.js） */
global._SboWebSoccerSimRun = function () { return ret({ ok: false, error: 'このテストでは試合を進めません' }); };
global._SboWebSoccerSimBases = function () { return ret([{ id: 1, name: '押し継ぎ型', desc: 'あ' }, { id: 2, name: '守り重視型', desc: 'い' }]); };
global._SboWebSoccerBaseScript = function () { return ret({ ok: true, id: 1, name: '押し継ぎ型', script: '作戦 押し継ぎ型\n役割 a b c\n' }); };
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
	if (url === '/soccer-lab' || url === '/soccer-sim') { url = '/soccer-sim.html'; }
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
	/* 一覧の「くわしい編集」（折りたたみ）は、描かれるたびに開いておく（ふつうの操作は中のボタンを使うので）。閉じた初期状態は keepClosed: true で確かめる */
	var OPEN_DETAILS = function () {
		new MutationObserver(function () {
			document.querySelectorAll('details.more').forEach(function (d) { if (!d.dataset.opened) { d.dataset.opened = '1'; d.open = true; } });
		}).observe(document, { childList: true, subtree: true });
	};
	var origNewContext = browser.newContext.bind(browser);
	browser.newContext = async function (o) {
		var keep = o && o.keepClosed;
		if (o) { o = Object.assign({}, o); delete o.keepClosed; }
		var c = await origNewContext(o);
		if (!keep) { await c.addInitScript(OPEN_DETAILS); }
		return c;
	};
	var nShot = 0;
	async function shot(page, name, dir) {
		nShot++;
		await page.screenshot({ path: path.join(dir || strShotDir, name + '.png'), fullPage: false });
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

		/* 一覧：最初は空・0/10・「AIで日本語から作る」は「スクリプトで書く」に置き換わった */
		eq(await page.locator('.tabs button.on').innerText(), '自分の指示書（0/10）');
		eq(await page.locator('#ai').count(), 0, '「AIで日本語から作る」のボタンは無い');
		eq(await page.locator('#script-new').innerText(), 'スクリプトで書く', '「スクリプトで書く」のボタン');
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
		await page.click('.card >> .edit-btn');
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
		await page.click('.card >> .edit-btn');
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

		/* ================= 別タブで開く・URL 直開き ================= */
		var OPEN_STUB = function () { window.__opens = []; window.open = function (u, t) { window.__opens.push([u, t]); return {}; }; };
		var TOKEN_B = function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } };
		var ctxN = await browser.newContext({ viewport: { width: 1100, height: 700 }, deviceScaleFactor: 1 });
		await ctxN.addInitScript(OPEN_STUB);
		await ctxN.addInitScript(TOKEN_B, TOK_B);
		var pN = await ctxN.newPage();
		var errN = [];
		pN.on('pageerror', function (e) { errN.push(String(e)); });
		await pN.goto(base + '/parent.html');
		var frN = pN.frameLocator('#fr');
		await frN.locator('#new').waitFor();
		eq(await frN.locator('#newtab').isVisible(), true, 'ポップアップでは「別タブで開く」が出る');
		await shot(pN, '20-pc-popup-newtab');
		await frN.locator('#newtab').click();
		await pN.waitForFunction(function () { return document.getElementById('st').textContent === 'closed'; });
		eq(await pN.evaluate(function () { return document.getElementById('fr').contentWindow.__opens; }), [['/soccer-sheet.html', '_blank']], '別タブ（popup 無し）で同じページを開く');
		/* 編集中は確認が出る：やめる → 開かない、開く → 開く */
		await pN.goto(base + '/parent.html');
		await frN.locator('#new').click();
		await frN.locator('#name').waitFor();
		await frN.locator('#newtab').click();
		await frN.locator('#modal.on').waitFor();
		eq((await frN.locator('#modal-text').innerText()).indexOf('引き継がれません') >= 0, true, '編集中は引き継がれない旨の確認');
		await shot(pN, '21-pc-popup-newtab-confirm');
		await frN.locator('#modal-btns >> text=やめる').click();
		eq(await pN.evaluate(function () { return document.getElementById('fr').contentWindow.__opens; }), [], 'やめると開かない');
		eq(await pN.locator('#st').innerText(), 'open', 'やめるとポップアップはそのまま');
		await frN.locator('#newtab').click();
		await frN.locator('#modal-btns >> text=別タブで開く').click();
		await pN.waitForFunction(function () { return document.getElementById('st').textContent === 'closed'; });
		eq(await pN.evaluate(function () { return document.getElementById('fr').contentWindow.__opens.length; }), 1, '確認で開くと別タブを開く');
		eq(errN, [], 'ページのエラーなし（別タブで開く）');
		await ctxN.close();
		/* 単独のタブ（URL 直）では出ない。トークンありならそのまま使える */
		var ctxU = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		await ctxU.addInitScript(TOKEN_B, TOK_B);
		var pU = await ctxU.newPage();
		var errU = [];
		pU.on('pageerror', function (e) { errU.push(String(e)); });
		await pU.goto(base + '/soccer-sheet');
		await pU.locator('#new').waitFor();
		eq(await pU.locator('#newtab').isVisible(), false, '単独のタブでは「別タブで開く」は出ない');
		eq(await pU.locator('#login-guide').count(), 0, 'トークンありの URL 直開きはそのまま使える');
		eq(await pU.locator('.card').count() >= 1, true, 'URL 直でも自分の一覧が出る');
		await shot(pU, '22-pc-direct-token');
		eq(errU, [], 'ページのエラーなし（URL 直）');
		await ctxU.close();
		/* トークンなし・無効：案内（ゲームを開く）。ポップアップの中ではリンクを出さない */
		var ctxV = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		var pV = await ctxV.newPage();
		await pV.goto(base + '/soccer-sheet');
		await pV.locator('#login-guide').waitFor();
		eq(await pV.locator('#login-guide a.b').getAttribute('href'), '/', 'トークンなしは「ゲームを開く」の案内');
		eq((await pV.locator('#login-guide').innerText()).indexOf('ゲームに ID・パスワードでログイン') >= 0, true);
		await shot(pV, '23-pc-direct-notoken');
		await pV.goto(base + '/soccer-sheet?popup=1');
		await pV.locator('#login-guide').waitFor();
		eq(await pV.locator('#login-guide a.b').count(), 0, 'ポップアップの中ではゲームを開くリンクは出さない');
		await ctxV.close();
		var ctxW = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		await ctxW.addInitScript(TOKEN_B, 'c'.repeat(64));
		var pW = await ctxW.newPage();
		await pW.goto(base + '/soccer-sheet');
		await pW.locator('#login-guide').waitFor();
		eq((await pW.locator('#login-guide').innerText()).indexOf('ログインの記憶が無効です') >= 0, true, '無効（401）でも案内');
		eq(await pW.locator('#login-guide a.b').getAttribute('href'), '/');
		eq(await pW.locator('.tabs').count(), 0, '無効のトークンでは一覧の枠を出さない');
		await ctxW.close();
		/* スマホ幅：URL 直（トークンあり・なし）とポップアップの「別タブで開く」（切断の注意） */
		var ctxX = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		await ctxX.addInitScript(OPEN_STUB);
		await ctxX.addInitScript(TOKEN_B, TOK_B);
		var pX = await ctxX.newPage();
		await pX.goto(base + '/soccer-sheet');
		await pX.locator('#new').waitFor();
		eq(await pX.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（URL 直）');
		eq(await pX.locator('#newtab').isVisible(), false, 'スマホの単独タブでも出ない');
		await shot(pX, '24-mobile-direct-token');
		await pX.goto(base + '/soccer-sheet?popup=1');
		await pX.locator('#newtab').waitFor();
		eq(await pX.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（ボタンつき）');
		await shot(pX, '25-mobile-popup-newtab');
		await pX.locator('#newtab').click();
		await pX.locator('#modal.on').waitFor();
		eq((await pX.locator('#modal-text').innerText()).indexOf('ゲームが切断されることがあります') >= 0, true, 'スマホでは切断の注意');
		await shot(pX, '26-mobile-popup-newtab-confirm');
		await pX.locator('#modal-btns >> text=やめる').click();
		eq(await pX.evaluate(function () { return window.__opens; }), [], 'スマホでやめると開かない');
		await pX.locator('#newtab').click();
		await pX.locator('#modal-btns >> text=別タブで開く').click();
		eq(await pX.evaluate(function () { return window.__opens; }), [['/soccer-sheet', '_blank']], 'スマホで確認すると別タブを開く（ポップアップは閉じない）');
		await ctxX.close();
		var ctxY = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		var pY = await ctxY.newPage();
		await pY.goto(base + '/soccer-sheet');
		await pY.locator('#login-guide').waitFor();
		eq(await pY.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（案内）');
		await shot(pY, '27-mobile-direct-notoken');
		await ctxY.close();

		/* ================= スクリプトで書く（PC 幅・スマホ幅）。別のアカウント（B）で ================= */
		async function sshot(pg, name, strSel) {
			if (strSel) {
				await pg.evaluate(function (sel) { var el = document.querySelector(sel); if (el) { el.scrollIntoView({ block: 'center' }); } }, strSel);
			}
			nShot++;
			await pg.screenshot({ path: path.join(strScriptShotDir, name + '.png'), fullPage: false });
		}
		var ctxS = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		await ctxS.addInitScript(function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } }, TOK_B);
		var ps = await ctxS.newPage();
		var errorsS = [];
		ps.on('pageerror', function (e) { errorsS.push(String(e)); });
		await ps.goto(base + '/soccer-sheet.html');
		await ps.waitForSelector('#script-new');
		await sshot(ps, '01-pc-list');
		/* 「スクリプトで書く」：基本の作戦をスクリプトに書き出した文章から始まる。作戦表の編集方法が 3 つ並ぶ */
		await ps.click('#script-new');
		await ps.waitForSelector('#script');
		eq(await ps.inputValue('#script'), BASES[0].script, '基本の作戦のコメントつきスクリプトが入る（サーバーの書き出しは使わない）');
		eq(BASES.every(function (b) { return typeof b.script === 'string' && b.script.indexOf('#') >= 0; }), true, '基本の作戦は全部コメントつきスクリプトを持つ');
		eq(await ps.inputValue('#name'), '押し継ぎ型');
		eq(await ps.locator('.modes button').allInnerTexts(), ['かんたん（フォーム）', 'JSONで直接編集（上級者）', 'スクリプトで書く'], '3 つの編集方法');
		eq(await ps.locator('#mode-script').getAttribute('class'), 'on');
		eq(await ps.locator('#mode-simple, #mode-json, #script-check, #script-export').count(), 4, '切り替え・変換・書き出しのボタン');
		eq((await ps.locator('.count').last().innerText()).indexOf('スクリプト ') === 0, true, '大きさの表示');
		/* 「AIに頼む用の文章をコピー」：依頼文が docs 由来の中身でクリップボードに入る。失敗したら選べる欄を出す */
		eq(await ps.locator('#ai-copy').innerText(), 'AIに頼む用の文章をコピー', 'コピーのボタン');
		var REFDATA = fs.readFileSync(path.join(__dirname, '..', '..', 'web', 'account', 'soccer-sheet-ref-data.js'), 'utf8');
		var AIP_RAW = (new Function('var window = {}; ' + REFDATA + '; return window.SBO_SOCCER_REF.aiPrompt;'))();
		/* 依頼文の {{LAB_ORIGIN}} は、開いているサーバーのアドレスに置き換わる */
		var AIP = AIP_RAW.split('{{LAB_ORIGIN}}').join(await ps.evaluate(function () { return location.origin; }));
		eq(AIP_RAW.indexOf('{{LAB_ORIGIN}}') >= 0 && AIP.indexOf('{{') < 0 && AIP.indexOf(base) >= 0, true, '依頼文に試し場の URL が入る');
		eq(Buffer.byteLength(AIP) < 24000, true, '依頼文は大きすぎない: ' + Buffer.byteLength(AIP));
		eq(await ps.inputValue('#ai-prompt'), AIP, '依頼文の欄は元の依頼文');
		await ctxS.grantPermissions(['clipboard-read', 'clipboard-write'], { origin: base });
		await ps.click('#ai-copy');
		await ps.waitForFunction(function () { return document.getElementById('ai-status').textContent.indexOf('コピーしました') === 0; });
		var clip = await ps.evaluate(function () { return navigator.clipboard.readText(); });
		eq(clip, AIP, 'クリップボードに依頼文が入る');
		['SBO2003', '【書式】', '【条件】', '【行動】', '【持ち場の項目】', '【向きの語】', '【用語】', '【制限】', '【例 1：押し継ぎ型】', '【出力のルール】',
			'コードブロック', '8192 バイト', '24576 バイト', '【作りたい動き】\nここに書いてください',
			'【試し場】', '/api/soccer/lab/run', '/api/soccer/lab/check', 'base-script', 'retryAfterSec', '【元のスクリプト】', 'ルール 通常', '回り込んで押す', 'ボールに付いていく', 'ゴール方向', '膠着 引く側', 'GX', '余裕'].forEach(function (w) {
			eq(clip.indexOf(w) >= 0, true, '依頼文に「' + w + '」がある');
		});
		eq(clip.trim().slice(-'ここに書いてください'.length), 'ここに書いてください', '最後は「作りたい動き」の欄');
		/* 欄を書き換えると、書き換えた文章がコピーされる */
		await ps.click('#ai-details > summary');
		await ps.fill('#ai-prompt', AIP.replace('ここに書いてください', '3人とも押し続ける'));
		await ps.click('#ai-copy');
		await ps.waitForFunction(function () { return navigator.clipboard.readText().then(function (t) { return t.indexOf('3人とも押し続ける') >= 0; }); });
		/* コピーに失敗したら、欄を開いて全部選ぶ */
		await ps.evaluate(function () { navigator.clipboard.writeText = function () { return Promise.reject(new Error('no')); }; });
		await ps.click('#ai-details > summary');
		await ps.click('#ai-copy');
		await ps.waitForFunction(function () { return document.getElementById('ai-status').textContent.indexOf('コピーできませんでした') === 0; });
		eq(await ps.evaluate(function () { var t = document.getElementById('ai-prompt'); return document.getElementById('ai-details').open && t.selectionStart === 0 && t.selectionEnd === t.value.length; }), true, '失敗時は欄が開いて全部選ばれる');
		await sshot(ps, '02a-pc-script-ai', '#ai-box');
		await ps.click('#ai-reset');
		eq(await ps.inputValue('#ai-prompt'), AIP, '元に戻せる');
		await ps.click('#ai-details > summary');
		await sshot(ps, '02-pc-script-new', '#script');
		/* 書き方リファレンス：折りたたみ・検索・押すと入力欄のカーソル位置へ例が入る。中身は docs の表と一致 */
		var DOC = fs.readFileSync(path.join(__dirname, '..', '..', 'docs', 'soccer-script.md'), 'utf8');
		function docRows(strMarker) {
			var ls = DOC.split('\n'), i = ls.findIndex(function (l) { return l.indexOf(strMarker) >= 0; }), rows = [];
			while (ls[i].charAt(0) !== '|') { i++; }
			for (i += 2; i < ls.length && ls[i].charAt(0) === '|'; i++) {
				rows.push(ls[i].replace(/^\||\|\s*$/g, '').split('|').map(function (c) { return c.trim().replace(/`|\*\*/g, ''); }));
			}
			return rows;
		}
		var REFSEC = '#ref-panel .refsec[data-sec=';
		eq(await ps.locator('#ref-panel').count(), 1, 'リファレンスのパネルがある');
		eq(await ps.evaluate(function () { return document.getElementById('ref-panel').open; }), false, '初めは折りたたまれている');
		await ps.click('#ref-panel > summary');
		eq(await ps.evaluate(function () { return document.getElementById('ref-panel').open; }), true, '押すと開く');
		async function refKeys(sec) {
			return ps.evaluate(function (sel) {
				return Array.prototype.map.call(document.querySelectorAll(sel + ' .refkey'), function (e) { return e.textContent; });
			}, REFSEC + sec + ']');
		}
		eq(await refKeys('cond'), docRows('### 条件（').map(function (r) { return r[0]; }), '条件の一覧が docs の表と同じ（' + docRows('### 条件（').length + ' 通り）');
		eq(await refKeys('act'), docRows('### 行動（').map(function (r) { return r[0].replace(/ \*$/, '').replace(/ \/ /g, ' / '); }), '行動の一覧が docs の表と同じ');
		var refParams = await refKeys('param');
		eq(refParams, docRows('### 持ち場の項目').map(function (r) { return r[0]; }).concat(docRows('**向きの語**').map(function (r) { return r[0]; })), '持ち場の項目・向きの語が docs の表と同じ');
		eq(await ps.locator(REFSEC + 'act] .reftag').allInnerTexts().then(function (a) { return a.length; }), 4, '持ち場の名前が必須の行動に印（4 つ）');
		var refMeans = await ps.evaluate(function (sel) { return Array.prototype.map.call(document.querySelectorAll(sel + ' .refmean'), function (e) { return e.textContent; }); }, REFSEC + 'cond]');
		eq(refMeans, docRows('### 条件（').map(function (r) { return r[1]; }), '条件の意味も docs の文のまま');
		eq(require('child_process').spawnSync('python3', [path.join(__dirname, '..', '..', 'tools', 'soccer', 'make-sheet-ref.py'), '--check']).status, 0, 'リファレンスの元データは docs から作り直したものと同じ');
		/* 検索 */
		await ps.fill('#ref-q', '壁際');
		var hit = await ps.evaluate(function () { return Array.prototype.filter.call(document.querySelectorAll('#ref-panel li'), function (li) { return !li.hidden; }).length; });
		eq(hit > 0 && hit < 20, true, '検索で絞られる（' + hit + ' 件）');
		eq((await ps.locator('.refcount').innerText()).indexOf('件') > 0, true, '件数が出る');
		eq(await ps.locator(REFSEC + 'term]').isHidden(), true, '当てはまらない区分は隠れる');
		await ps.fill('#ref-q', 'ほげほげ');
		eq(await ps.locator('.refstatus').innerText(), '当てはまる項目がありません', '無い時の案内');
		await ps.fill('#ref-q', '立つ');
		eq(await ps.locator(REFSEC + 'act] li:not([hidden])').count() >= 1, true, '行動の検索');
		await ps.fill('#ref-q', '');
		/* 押すと、入力欄のカーソル位置へ入る（役割名・持ち場名は入力欄のものに置き換わる） */
		var src = '役割 追い手 守り\n持ち場 追い手 距離 4 行 65\n\nルール 通常\n  もし ';
		await ps.fill('#script', src);
		await ps.evaluate(function () { var t = document.getElementById('script'); t.focus(); t.setSelectionRange(t.value.length, t.value.length); });
		await ps.locator(REFSEC + 'cond] button', { hasText: 'ボールが壁際 ○マス以内' }).click();
		eq(await ps.inputValue('#script'), src + 'ボールが壁際 2マス以内\n'.replace(/\n$/, ''), '条件が（空白を足さず）カーソル位置に入る');
		await ps.locator(REFSEC + 'cond] button', { hasText: /^ボールに一番近いのは 役割名/ }).click();
		eq((await ps.inputValue('#script')).endsWith('もし ボールが壁際 2マス以内 ボールに一番近いのは 追い手'), true, '空白を 1 つ足し、役割名は入力欄の最初の役割に');
		await ps.click(REFSEC + 'act] > summary');
		await ps.locator(REFSEC + 'act] button', { hasText: /^立つ 持ち場の名前/ }).click();
		var v1 = await ps.inputValue('#script');
		eq(v1.endsWith('追い手\n    追い手 は 立つ 追い手\n'), true, '行動は新しい行に（役割名・持ち場名は入力欄から）: ' + JSON.stringify(v1.slice(-30)));
		eq((await ps.locator('.count').last().innerText()).indexOf('スクリプト ' + Buffer.byteLength(v1)) === 0, true, '入れると文字数の表示も更新される');
		/* 途中に入れる：選んだ範囲は置き換わる */
		await ps.fill('#script', '役割 a b\n\nXXX\nルール 通常\n');
		await ps.evaluate(function () { var t = document.getElementById('script'); t.focus(); t.setSelectionRange(t.value.indexOf('XXX'), t.value.indexOf('XXX') + 3); });
		await ps.locator(REFSEC + 'format] button', { hasText: /^持ち場 名前 項目/ }).click();
		eq(await ps.inputValue('#script'), '役割 a b\n\n持ち場 追い手 距離 4 行 65\n\nルール 通常\n', '行の例は選んだ範囲と置き換わる');
		await ps.click(REFSEC + 'param] > summary');
		await ps.locator(REFSEC + 'param] button', { hasText: /^GX/ }).click();
		eq((await ps.inputValue('#script')).indexOf('GX 3') > 0, true, '持ち場の項目の例');
		/* 閉じる・開くは覚えている（描き直しても保つ） */
		await ps.fill('#script', BASES[0].script);
		await sshot(ps, '02b-pc-script-ref', '#ref-panel');
		await ps.click('#ref-panel > summary');
		await ps.waitForFunction(function () { return localStorage.getItem('sbo_soccer_ref_open') === '0'; });
		eq(await ps.evaluate(function () { return localStorage.getItem('sbo_soccer_ref_open'); }), '0', '閉じたことを覚える');
		await ps.click('#ref-panel > summary');
		/* 書き間違い（知らない条件）→ 保存で行番号つきのエラー。欄の中身は残る */
		var bad = BASES[0].script.replace('もし 押したのは敵 かつ ボールが自陣 なら', 'もし ボールが近い なら');
		var badLine = bad.split('\n').findIndex(function (l) { return l.indexOf('ボールが近い') >= 0; }) + 1;
		await ps.fill('#name', 'スクリプト型');
		await ps.fill('#script', bad);
		await ps.click('#save');
		await ps.waitForSelector('#script-err');
		var errText1 = (await ps.locator('#script-err').innerText()).replace(/\s+/g, ' ');
		eq(errText1.indexOf(badLine + '行目 6文字目') === 0, true, '何行目・何文字目: ' + errText1);
		eq(errText1.indexOf('「ボールが近い」は使えない条件です') >= 0 && errText1.indexOf('直し方：近い書き方：') >= 0, true, '理由とヒント: ' + errText1);
		eq(await ps.locator('#script-err mark').innerText(), 'ボ', '問題の文字に印');
		eq((await ps.locator('#script-err pre.src').innerText()).replace(/\s+/g, ' ').indexOf(badLine + ' もし ボールが近い なら') === 0, true, 'その行の文を出す');
		eq((await ps.locator('.msg.ng').innerText()).indexOf('保存できませんでした：' + badLine + '行目 6文字目：') === 0, true, '上のメッセージにも同じ文');
		eq(await ps.inputValue('#script'), bad, 'エラーでも打った文字は残る');
		await sshot(ps, '03-pc-script-error', '#script-err');
		await ps.click('#script-goto');
		eq(await ps.evaluate(function () { var t = document.getElementById('script'); return t.value.slice(t.selectionStart, t.selectionEnd).replace(/  #.*$/, ''); }), '  もし ボールが近い なら', '「この行を選ぶ」で欄のその行が選ばれる');
		/* 書き間違い（役割の行が無い）：行は出ない（全体）。上のメッセージだけ */
		await ps.fill('#script', 'ルール 通常\n');
		await ps.click('#script-check');
		await ps.waitForFunction(function () { var m = document.querySelector('.msg.ng'); return m && m.textContent.indexOf('変換できませんでした：') === 0; });
		eq((await ps.locator('.msg.ng').innerText()).indexOf('変換できませんでした：「役割」の行がありません') === 0, true, '全体の問題は上に出る');
		eq(await ps.locator('#script-err').count(), 0, '行の無いエラーは行表示を出さない');
		/* 直して「変換して確かめる」→ 通る → 保存 */
		await ps.fill('#script', CANNED_SCRIPT);
		await ps.click('#script-check');
		await ps.waitForSelector('.msg.ok');
		eq((await ps.locator('.msg.ok').innerText()).indexOf('変換できました。（役割 3 人・ルール 6 個）') === 0, true, '変換して確かめる');
		await sshot(ps, '04-pc-script-checked', '#script');
		await ps.click('#save');
		await ps.waitForSelector('.card');
		eq((await ps.locator('.msg.ok').innerText()), '「スクリプト型」を保存しました。');
		var mineS = (await post(port, '/api/soccer/sheets/mine', { token: TOK_B })).body.sheets;
		var shS = mineS.filter(function (x) { return x.name === 'スクリプト型'; })[0];
		var gotS = (await post(port, '/api/soccer/sheets/get', { token: TOK_B, id: shS.id })).body.sheet;
		eq(gotS.script, CANNED_SCRIPT, '元の文章がそのまま保存される');
		eq(gotS.tactic.rules.length, 6, '作戦表は変換結果');
		eq(gotS.tactic.name, 'スクリプト型');
		/* 編集：スクリプトが戻る */
		await ps.click('.card:has-text("スクリプト型") >> .edit-btn');
		await ps.waitForSelector('#script');
		eq(await ps.inputValue('#script'), CANNED_SCRIPT, '編集するとスクリプトが戻る');
		eq(await ps.locator('#mode-script').getAttribute('class'), 'on', 'スクリプトの欄で開く');
		await sshot(ps, '05-pc-script-edit', '#script');
		/* かんたん・JSON・スクリプトの行き来：変換して作戦表になる。変わっていなければ元の文章のまま */
		await ps.click('#mode-simple');
		await ps.waitForSelector('.rule');
		eq(await ps.locator('.rule').count(), 6, 'スクリプトからフォームへ（変換した作戦表）');
		await ps.click('#mode-script');
		await ps.waitForSelector('#script');
		eq(await ps.inputValue('#script'), CANNED_SCRIPT, '作戦表が変わっていなければ元の文章のまま');
		await ps.click('#mode-json');
		await ps.waitForSelector('#json');
		eq(JSON.parse(await ps.inputValue('#json')).rules.length, 6, 'スクリプトから JSON へ');
		await ps.click('#mode-simple');
		await ps.waitForSelector('#add-rule');
		await ps.click('#add-rule');
		await ps.click('#mode-script');
		await ps.waitForSelector('#script');
		eq((await ps.inputValue('#script')).indexOf('ルール 新しいルール') >= 0, true, 'フォームで直すと、スクリプトは作戦表から書き出し直す');
		/* 「作戦表から書き出す」：打った文章があれば確認 */
		await ps.fill('#script', CANNED_SCRIPT + '# 打った文章\n');
		await ps.click('#script-export');
		await ps.waitForSelector('#modal.on');
		eq((await ps.locator('#modal-text').innerText()).indexOf('いまのスクリプトを、作戦表') === 0, true, '打った文章があれば確認する');
		await ps.click('#modal-btns >> text=やめる');
		eq((await ps.inputValue('#script')).indexOf('# 打った文章') >= 0, true, 'やめると残る');
		await ps.click('#script-export');
		await ps.click('#modal-btns >> text=置き換える');
		await ps.waitForFunction(function () { return document.getElementById('script').value.indexOf('# 打った文章') < 0; });
		eq((await ps.inputValue('#script')).indexOf('ルール 新しいルール') >= 0, true, '作戦表（フォームの中身）から書き出した');
		/* スクリプトで直して保存 → 更新（スクリプトも作戦表も変わる）。フォームで保存し直すとスクリプトは消える */
		await ps.fill('#script', '役割 u v\n');
		await ps.click('#save');
		await ps.waitForSelector('.card');
		gotS = (await post(port, '/api/soccer/sheets/get', { token: TOK_B, id: shS.id })).body.sheet;
		eq([gotS.script, gotS.tactic.roles], ['役割 u v\n', ['u', 'v']], 'スクリプトで更新');
		await ps.click('.card:has-text("スクリプト型") >> .edit-btn');
		await ps.waitForSelector('#script');
		await ps.click('#mode-simple');
		await ps.waitForSelector('#add-rule');
		await ps.click('#save');
		await ps.waitForSelector('.msg.ok');
		gotS = (await post(port, '/api/soccer/sheets/get', { token: TOK_B, id: shS.id })).body.sheet;
		eq(['script' in gotS, gotS.tactic.roles], [false, ['u', 'v']], 'フォームで保存し直すと、古いスクリプトは消える');
		/* フォームで作った指示書は、スクリプトの欄に切り替えると書き出される（かんたんで開く） */
		await ps.click('.card:has-text("スクリプト型") >> .edit-btn');
		await ps.waitForSelector('#mode-simple');
		eq(await ps.locator('#mode-simple').getAttribute('class'), 'on', 'スクリプトの無い指示書は、かんたんで開く');
		await ps.click('#mode-script');
		await ps.waitForSelector('#script');
		eq((await ps.inputValue('#script')).indexOf('役割 u v') === 0, true, 'フォームの中身が書き出される');
		eq(errorsS, [], 'ページのエラーなし（スクリプト）');
		await ctxS.close();

		/* スマホ幅 */
		var ctxM = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		await ctxM.addInitScript(function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } }, TOK_B);
		var pS = await ctxM.newPage();
		await pS.goto(base + '/soccer-sheet.html?popup=1');
		await pS.waitForSelector('#script-new');
		await sshot(pS, '06-mobile-list');
		await pS.click('#script-new');
		await pS.waitForSelector('#script');
		eq(await pS.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（スクリプト）');
		await pS.evaluate(function () { document.querySelector('.modes').scrollIntoView(); });
		await sshot(pS, '07-mobile-script-edit');
		await pS.fill('#name', 'スマホのスクリプト');
		await pS.fill('#script', bad);
		await pS.click('#save');
		await pS.waitForSelector('#script-err');
		eq(await pS.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（エラー）');
		await sshot(pS, '08-mobile-script-error-top');
		await pS.evaluate(function () { document.getElementById('script-err').scrollIntoView({ block: 'center' }); });
		await sshot(pS, '09-mobile-script-error');
		await ctxM.close();

		/* ================= 一覧の整理：貼り付け保存・公開切替・コピー・試し場へ ================= */
		var CTOKEN = function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } };
		var ctxK = await browser.newContext({ viewport: { width: 1100, height: 900 }, deviceScaleFactor: 1, keepClosed: true, permissions: ['clipboard-read', 'clipboard-write'] });
		await ctxK.addInitScript(CTOKEN, TOK_C);
		var pk = await ctxK.newPage();
		var errK = [];
		pk.on('pageerror', function (e) { errK.push(String(e)); });
		await pk.goto(base + '/soccer-sheet.html');
		await pk.waitForSelector('#paste-box');
		eq(await pk.evaluate(function () { return document.getElementById('detail-box').open; }), false, '「くわしい編集」は初めは閉じている');
		eq([await pk.locator('#new').isVisible(), await pk.locator('#script-new').isVisible()], [false, false], 'フォーム・スクリプトの編集の入口は折りたたみの中');
		eq([await pk.locator('#lab-open').isVisible(), await pk.locator('#paste-box').isVisible()], [true, true], '試し場へのリンクと貼り付け保存は見えている');
		await shot(pk, '20-pc-list-new', strLabShotDir);
		/* 貼り付け：書式エラー（行つき）は保存せず、直したら通って保存できる */
		await pk.fill('#paste-name', 'ぬりえ');
		await pk.fill('#paste-script', '役割 p q r\nルール 通常\n  もし ボールが近い なら\n');
		await pk.click('#paste-check');
		await pk.waitForSelector('#paste-err');
		eq(await pk.locator('#paste-check').innerText(), '書き間違いチェック', '登録ページも「書き間違いチェック」');
		var pe = await pk.locator('#paste-box').innerText();
		eq(['3行目', '「ボールが近い」は使えない条件です', '直し方：近い書き方：'].every(function (w) { return pe.indexOf(w) >= 0; }), true, '書式エラーの行表示: ' + pe.replace(/\s+/g, ' ').slice(0, 120));
		eq((await pk.locator('#paste-err pre.src').innerText()).replace(/\s+/g, ' ').indexOf('3 もし ボールが近い なら') === 0, true, 'その行の文');
		await pk.click('#paste-save');
		await pk.waitForSelector('#paste-err');
		eq((await pk.locator('#paste-msg').innerText()).indexOf('3行目') < 0 && (await pk.locator('#paste-err').innerText()).indexOf('3行目') >= 0, true, 'エラーの行・理由は下の箱に 1 回だけ（上の帯は短い 1 行）');
		eq((await post(port, '/api/soccer/sheets/mine', { token: TOK_C })).body.sheets.length, 0, '書式エラーのままでは保存されない');
		eq(await pk.inputValue('#paste-script'), '役割 p q r\nルール 通常\n  もし ボールが近い なら\n', 'エラーでも貼った中身は残る');
		await shot(pk, '21-pc-paste-error', strLabShotDir);
		await pk.fill('#paste-script', '役割 p q r\n');
		await pk.click('#paste-check');
		await pk.waitForSelector('#paste-msg.ok');
		eq((await pk.locator('#paste-msg').innerText()).indexOf('書き間違いはありません') === 0, true, '通ると案内');
		await pk.check('#paste-public');
		await pk.click('#paste-save');
		await pk.waitForSelector('.msg.ok:has-text("「ぬりえ」を保存しました")');
		var mineK = (await post(port, '/api/soccer/sheets/mine', { token: TOK_C })).body.sheets;
		eq([mineK.length, mineK[0].name, mineK[0].public], [1, 'ぬりえ', true], '貼り付けで保存（公開）');
		var idK = mineK[0].id;
		eq((await post(port, '/api/soccer/sheets/get', { token: TOK_C, id: idK })).body.sheet.script, '役割 p q r\n', 'スクリプトの元の文章が残る');
		eq(await pk.inputValue('#paste-script'), '', '保存したら貼り付け欄は空になる');
		/* 公開切替 */
		var CARD = '.card[data-id="' + idK + '"]';
		eq(await pk.locator(CARD + ' .dup-btn').innerText(), '複製する', 'ボタン名：複製する');
		eq(await pk.locator(CARD + ' .copyscript-btn').innerText(), 'スクリプトをコピー', 'ボタン名：スクリプトをコピー');
		eq((await pk.locator(CARD + ' .usage').innerText()).indexOf('受付の近くで「あか指示書ぬりえ」') >= 0, true, 'カードに受付での使い方の例');
		eq((await pk.locator('#words').innerText()).indexOf('指示書＝ここに保存した作戦') >= 0, true, '作戦・スクリプト・指示書の関係の 1 行');
		eq((await pk.locator(CARD + ' .badge').innerText()), '公開');
		await pk.click(CARD + ' .public-btn');
		await pk.waitForSelector(CARD + ' .badge:has-text("非公開")');
		eq((await post(port, '/api/soccer/sheets/get', { token: TOK_C, id: idK })).body.sheet.public, false, '非公開にできる');
		eq(await pk.locator(CARD + ' .public-btn').innerText(), '公開する');
		await pk.click(CARD + ' .public-btn');
		await pk.waitForSelector(CARD + ' .badge.pub');
		eq((await post(port, '/api/soccer/sheets/get', { token: TOK_C, id: idK })).body.sheet.public, true, '公開にできる');
		/* コピー（複製）：名前に番号・非公開・スクリプトも写る */
		await pk.click(CARD + ' .dup-btn');
		await pk.waitForSelector('.msg.ok:has-text("「ぬりえ2」として複製しました")');
		mineK = (await post(port, '/api/soccer/sheets/mine', { token: TOK_C })).body.sheets;
		var dup = mineK.filter(function (x) { return x.name === 'ぬりえ2'; })[0];
		eq([mineK.length, dup.public], [2, false], 'コピーは非公開');
		eq((await post(port, '/api/soccer/sheets/get', { token: TOK_C, id: dup.id })).body.sheet.script, '役割 p q r\n', 'コピーにスクリプトの文章も写る');
		/* 元のスクリプトをコピー（クリップボード）。フォームで作ったものは書き出して渡す */
		await pk.click(CARD + ' .copyscript-btn');
		await pk.waitForSelector('.msg.ok:has-text("のスクリプトをコピーしました")');
		eq(await pk.evaluate(function () { return navigator.clipboard.readText(); }), '役割 p q r\n', 'クリップボードに元のスクリプトが入る');
		var rF = await post(port, '/api/soccer/sheets/create', { token: TOK_C, name: 'フォーム型', tactic: tB });
		eq(rF.status, 200);
		await pk.reload();
		await pk.waitForSelector('.card[data-id="' + rF.body.sheet.id + '"]');
		await pk.click('.card[data-id="' + rF.body.sheet.id + '"] .copyscript-btn');
		await pk.waitForSelector('.msg.ok:has-text("のスクリプトをコピーしました")');
		eq((await pk.evaluate(function () { return navigator.clipboard.readText(); })).indexOf('役割 a b c') === 0, true, 'フォーム・JSON の指示書はスクリプトに書き出してコピー');
		/* クリップボードに入れられない時は、選んだ状態の欄を出す */
		await pk.evaluate(function () { navigator.clipboard.writeText = function () { return Promise.reject(new Error('no')); }; });
		await pk.click(CARD + ' .copyscript-btn');
		await pk.waitForSelector('#fallback-text');
		eq(await pk.inputValue('#fallback-text'), '役割 p q r\n', 'コピーできなければ欄に出す');
		eq(await pk.evaluate(function () { var t = document.getElementById('fallback-text'); return t.value.slice(t.selectionStart, t.selectionEnd); }), '役割 p q r\n', '全部選んである');
		await shot(pk, '22-pc-list-cards', strLabShotDir);
		/* 試し場で開く：スクリプトがブラウザ内で渡り、試し場の編集欄に入る（ログイン記憶があっても無くても同じ） */
		await pk.click(CARD + ' .lab-btn');
		await pk.waitForURL('**/soccer-lab');
		await pk.waitForFunction(function () { return document.getElementById('lab-script') && document.getElementById('lab-script').value === '役割 p q r\n'; });
		eq((await pk.locator('#lab-draft-note').innerText()).indexOf('登録ページの指示書「ぬりえ」') >= 0, true, '試し場に渡った: ' + await pk.locator('#lab-draft-note').innerText());
		eq(await pk.evaluate(function () { return [sessionStorage.getItem('sbo_soccer_lab_prefill'), localStorage.getItem('sbo_soccer_lab_prefill')]; }), [null, null], '受け取ったら渡しの控えは消える');
		await shot(pk, '23-pc-lab-from-sheet', strLabShotDir);
		await pk.click('#back');
		await pk.waitForSelector('#lab-open');
		eq(await pk.evaluate(function () { return document.getElementById('paste-fold').open; }), false, '指示書が 1 件以上ある時、貼り付け欄は閉じている');
		eq(await pk.evaluate(function () {
			var y = function (sel) { return document.querySelector(sel).getBoundingClientRect().top + window.scrollY; };
			return y('.card') < y('#paste-fold') && y('#paste-fold') < y('#detail-box');
		}), true, '並び：一覧 → 貼り付け欄 → 上級者向け');
		eq(await pk.locator('button.main:visible:not(.tabs button)').allInnerTexts(), ['＋ 新しい作戦を試し場で作る'], '黄色は［＋ 新しい作戦を試し場で作る］だけ（タブ以外）');
		eq(await pk.locator('.lab-btn').first().innerText(), '試し場で直す', 'カードのボタンは普通の見た目の［試し場で直す］');
		eq(new URL(pk.url()).pathname, '/soccer-sheet.html', '試し場から登録ページへ戻れる');
		await pk.click('#lab-open');
		await pk.waitForURL('**/soccer-lab');
		await pk.waitForSelector('#lab-base option', { state: 'attached' });
		eq(await pk.evaluate(function () { return document.getElementById('lab-script').value; }), '役割 p q r\n', '試し場を開き直しても、書きかけ（受け取った分）が控えから戻る');
		/* 削除（確認つき）は一覧に残してある */
		await pk.goBack();
		await pk.goto(base + '/soccer-sheet.html');
		await pk.click('.card[data-id="' + dup.id + '"] .danger');
		await pk.click('#modal-btns >> text=削除する');
		await pk.waitForFunction(function (id) { return !document.querySelector('.card[data-id="' + id + '"]'); }, dup.id);
		eq(errK, [], 'ページのエラーなし（一覧の整理）');
		await ctxK.close();
		/* 試し場の④［登録ページに保存する］から来た：貼り付け欄にスクリプトと名前が入り、名前の欄にフォーカス。受け取ったら控えは消える */
		var ctxPF = await browser.newContext({ viewport: { width: 1100, height: 900 }, deviceScaleFactor: 1 });
		await ctxPF.addInitScript(CTOKEN, TOK_C);
		var pkL = await ctxPF.newPage();
		await pkL.goto(base + '/soccer-sheet.html');
		await pkL.evaluate(function () { sessionStorage.setItem('sbo_soccer_sheet_prefill', JSON.stringify({ script: '役割 m n o\n', name: 'もらい', at: Date.now() })); });
		await pkL.reload();
		await pkL.waitForSelector('#paste-from-lab');
		eq([await pkL.inputValue('#paste-script'), await pkL.inputValue('#paste-name')], ['役割 m n o\n', 'もらい'], '試し場から来たスクリプトと名前が貼り付け欄に入る');
		await pkL.waitForFunction(function () { return document.activeElement && document.activeElement.id === 'paste-name'; });
		eq(await pkL.evaluate(function () { return [sessionStorage.getItem('sbo_soccer_sheet_prefill'), localStorage.getItem('sbo_soccer_sheet_prefill')]; }), [null, null], '受け取ったら控えは消える');
		await shot(pkL, '26-pc-from-lab', strLabShotDir);
		await pkL.evaluate(function () { localStorage.setItem('sbo_soccer_sheet_prefill', JSON.stringify({ script: '古い', name: 'x', at: Date.now() - 300000 })); });
		await pkL.reload();
		await pkL.waitForSelector('#paste-box');
		eq([await pkL.locator('#paste-from-lab').count(), await pkL.inputValue('#paste-script')], [0, ''], '2 分より古い渡しは使わない');
		await ctxPF.close();
		/* ログインの記憶が無い：試し場へのリンクを出す（受け取りはしない） */
		var ctxNT = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		var pNT = await ctxNT.newPage();
		await pNT.goto(base + '/soccer-sheet.html');
		await pNT.waitForSelector('#login-guide');
		eq([await pNT.locator('#lab-guest-link').getAttribute('href'), (await pNT.locator('#lab-guest').innerText()).indexOf('ログインしなくても') === 0], ['soccer-lab', true], 'ログインの記憶が無くても試し場へ行ける');
		await shot(pNT, '27-mobile-notoken', strLabShotDir);
		await ctxNT.close();
		/* ゲーム内ポップアップ：試し場へも同じ枠のまま切り替わり、戻れる。スマホ幅で崩れない */
		var ctxQ = await browser.newContext({ viewport: { width: 900, height: 760 }, deviceScaleFactor: 1 });
		await ctxQ.addInitScript(CTOKEN, TOK_C);
		var pq = await ctxQ.newPage();
		await pq.goto(base + '/parent.html');
		var frq = pq.frameLocator('#fr');
		await frq.locator('#lab-open').waitFor();
		await frq.locator('.card[data-id="' + idK + '"] .lab-btn').click();
		await frq.locator('#lab-script').waitFor();
		eq(await pq.evaluate(function () { return document.getElementById('fr').contentWindow.location.search; }), '?popup=1', 'ポップアップのまま試し場へ');
		await pq.waitForFunction(function () { return document.getElementById('fr').contentDocument.getElementById('lab-script').value === '役割 p q r\n'; });
		eq(await frq.locator('#back').getAttribute('href'), 'soccer-sheet.html?popup=1', '戻るリンクもポップアップのまま');
		eq(await frq.locator('#close').isVisible(), true);
		await frq.locator('#back').click();
		await frq.locator('#lab-open').waitFor();
		await ctxQ.close();
		var ctxR = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		await ctxR.addInitScript(CTOKEN, TOK_C);
		var pr = await ctxR.newPage();
		await pr.goto(base + '/soccer-sheet.html');
		await pr.waitForSelector('#lab-open');
		await pr.click('#paste-jump');
		await pr.waitForSelector('#paste-box');
		await pr.fill('#paste-script', '役割 p q r\nルール 通常\n  もし ボールが近い なら\n');
		await pr.click('#paste-check');
		await pr.waitForSelector('#paste-err');
		eq(await pr.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（貼り付け・エラー）');
		await shot(pr, '24-mobile-list-paste-error', strLabShotDir);
		await pr.evaluate(function () { document.querySelector('.card').scrollIntoView(); });
		eq(await pr.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（カード）');
		await shot(pr, '25-mobile-list-cards', strLabShotDir);
		await ctxR.close();
	} finally {
		await browser.close();
		server.close();
	}
	console.log = log;
	console.log('全部 OK（' + nOk + ' 件の確認・写真 ' + nShot + ' 枚 → ' + strShotDir + '・' + strScriptShotDir + '）');
	fs.rmSync(strDir, { recursive: true, force: true });
});
