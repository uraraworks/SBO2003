/* サッカーの試せるページ（web/account/soccer-sim.html・soccer-sim.js）の画面テスト
 *   実行: node tests/server/test_soccer_sim_ui.js    （「全部 OK」と出れば成功。playwright と Chromium が要る）
 *   本物の API（server/node/sbosvr_soccer_sheet.js の /api/soccer/sim/*）を、ログインと C 側の代わりの部品をつけて動かし、
 *   ページを実際のブラウザで開いて、開始 → 再生 → 一時停止 → 倍速の切り替え → シークバー → 出来事から飛ぶ、
 *   スクリプトの書き間違いの行つき表示、右を左と同じにして試す、1 分 5 回の制限の表示、
 *   指示書の画面との行き来（一覧の「試す」・編集画面の「この指示書で試す」・「編集にもどる」で編集の続き・ポップアップの閉じる）を確かめる。
 *   試合の記録は tests/server/fixtures/soccer-sim-record.json（本物の試合（C 側の SoccerSimRun）の記録。作り直し方は tests/server/README.md）を
 *   C 側の代わりの部品が返す。本物の試合を進める部分は tests/server/test_main.cpp の "sim" の行が確かめる。
 *   画面の写真は SHOT_DIR（既定 /mnt/project-files/_work/sbo2003-soccer-sim/）に PC 幅・スマホ幅で置く（deviceScaleFactor 1）。
 *   試し場（/soccer-lab。ログイン不要のモード）：ログインの記憶なしで開く・基本の作戦の元のスクリプトを読み込む・編集→書式チェック（エラー行）→試合→再生と結果サマリ・
 *   書き間違いの行表示・混み合い（503 busy）で目安を出して自動でやり直す／今すぐやり直す・429 の案内と開始ボタンの一時停止・書きかけの控えと復元・
 *   localStorage が使えなくても動く・登録ページからの受け渡し（sessionStorage）と「前の書きかけに戻す」・リファレンスと依頼文・スマホ幅で崩れない。
 *   混み合い・429 は画面側の処理を見るため、通信を差し替えて返す（本物の制限は tests/server/test_soccer_sheet.js が確かめる）。
 *   試し場の写真は LAB_SHOT_DIR（既定 /mnt/project-files/_work/sbo2003-soccer-lab-ui/）。
 */
var assert = require('assert');
var fs = require('fs');
var os = require('os');
var path = require('path');
var http = require('http');

var strDir = fs.mkdtempSync(path.join(os.tmpdir(), 'sbosimui-'));
fs.mkdirSync(path.join(strDir, 'SBODATA'));
global.FS = { cwd: function () { return strDir; } };
global.Module = {};
var strShotDir = process.env.SHOT_DIR || '/mnt/project-files/_work/sbo2003-soccer-sim';
var strLabShotDir = process.env.LAB_SHOT_DIR || '/mnt/project-files/_work/sbo2003-soccer-lab-ui';
try { fs.mkdirSync(strShotDir, { recursive: true }); } catch (e) { /* 無ければ写真は撮らない */ }
try { fs.mkdirSync(strLabShotDir, { recursive: true }); } catch (e) { /* 無ければ写真は撮らない */ }
var REC = JSON.parse(fs.readFileSync(path.join(__dirname, 'fixtures', 'soccer-sim-record.json'), 'utf8'));

/* ---- ログインの代わり ---- */
var TOK_A = 'a'.repeat(64), TOK_B = 'b'.repeat(64), TOK_C = 'c'.repeat(64);
var TOKENS = {};
TOKENS[TOK_A] = { account: 'acc-a', name: 'char-a' };
TOKENS[TOK_B] = { account: 'acc-b', name: 'char-b' };
TOKENS[TOK_C] = { account: 'acc-c', name: 'char-c' };		/* 1 分 5 回の数えは人ごとなので、指示書の画面との行き来は別の人（C）で */
Module['sboAccount'] = {
	tokenInfo: function (t) { return TOKENS[t] || null; },
	isAdminSession: function (t) { return t === 'admin-ok'; },
	withAdminCookie: function () {},
	reply: function (res, status, obj) {
		res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8' });
		res.end(JSON.stringify(obj));
	},
	Limiter: function () { this.check = function () { return 0; }; this.fail = function () {}; }
};

/* ---- C 側の代わり ---- */
var aMem = [];
global.stringToNewUTF8 = function (s) { aMem.push(s); return aMem.length - 1; };
global.UTF8ToString = function (p) { return aMem[p]; };
global._free = function () {};
function ret(o) { return global.stringToNewUTF8(JSON.stringify(o)); }
var aSimCalls = [];
global._SboWebSoccerSheetCheck = function (pName, pDesc, pTactic) {
	var name = aMem[pName], desc = aMem[pDesc], t = JSON.parse(aMem[pTactic]);
	if (!name) { return ret({ ok: false, error: '名前は空にできません' }); }
	return ret({ ok: true, tactic: { id: 0, name: name, desc: desc, roles: t.roles, params: t.params || {}, rules: t.rules } });
};
global._SboWebSoccerSheetsLoad = function (pJson) { return ret({ ok: true, count: JSON.parse(aMem[pJson]).length }); };
global._SboWebSoccerScriptCompile = function (pScript, pName, pDesc) {
	var script = aMem[pScript], name = aMem[pName];
	var m = /^役割 (.*)$/m.exec(script);
	if (script.indexOf('ここがだめ') >= 0) { return ret({ ok: false, error: '3行目 5文字目：テストの理由（テストのヒント）', line: 3, col: 5, reason: 'テストの理由', hint: 'テストのヒント' }); }
	if (!m) { return ret({ ok: false, error: '「役割」の行がありません', line: 0, col: 0, reason: '「役割」の行がありません', hint: '' }); }
	return ret({ ok: true, name: name, desc: '', tactic: { id: 0, name: name, desc: '', roles: m[1].split(/\s+/), params: {}, rules: [{ name: '通常', when: [], do: [{ act: 'wait' }] }] } });
};
global._SboWebSoccerScriptExport = function (pTactic) {
	var t = JSON.parse(aMem[pTactic]);
	return ret({ ok: true, script: '役割 ' + t.roles.join(' ') + '\n\nルール 通常\n  いつでも\n' + t.roles.map(function (r) { return '    ' + r + ' は 待つ\n'; }).join('') });
};
/* 試合の代わり：本物の記録を返す（seed と左右の名前だけ差し替える）。「ここがだめ」を含むスクリプトは 3行目 5文字目のエラー */
global._SboWebSoccerSimRun = function (pJson) {
	var req = JSON.parse(aMem[pJson]);
	aSimCalls.push(req);
	var bad = ['left', 'right'].filter(function (k) { return req[k].kind === 'script' && req[k].script.indexOf('ここがだめ') >= 0; })[0];
	if (bad) {
		return ret({ ok: false, error: '左チームのスクリプト 3行目 5文字目：テストの理由（テストのヒント）', side: bad, line: 3, col: 5, reason: 'テストの理由', hint: 'テストのヒント' });
	}
	var o = JSON.parse(JSON.stringify(REC));
	o.seed = req.seed == null ? 1 : req.seed;
	return ret(o);
};
global._SboWebSoccerBaseScript = function (nId, pName) {
	var name = aMem[pName];
	if (nId === 1 || name === '押し継ぎ型') { return ret({ ok: true, id: 1, name: '押し継ぎ型', script: '作戦 押し継ぎ型\n役割 a b c\n\nルール 通常\n  いつでも\n    a は 待つ\n' }); }
	return ret({ ok: false, error: 'その基本の作戦はありません' });
};
global._SboWebSoccerSimBases = function () {
	return ret([{ id: 1, name: '押し継ぎ型', desc: '追い手が押し、受け手が先回りします' }, { id: 2, name: '守り重視型', desc: 'ゴール前を固めます' }]);
};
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
	if (url === '/soccer-sim' || url === '/soccer-lab') { url = '/soccer-sim.html'; }
	if (url === '/parent.html') {
		/* ゲーム画面（sbocli.html）の代わり：ポップアップと同じ作りで iframe を重ねる */
		res.writeHead(200, { 'Content-Type': MIME['.html'] });
		res.end('<!doctype html><meta charset="utf-8"><body style="margin:0;background:#222"><p id="st">open</p>' +
			'<iframe id="fr" src="/soccer-sheet.html?popup=1" style="width:100%;height:700px;border:0"></iframe>' +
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
function sleep(ms) {
	return new Promise(function (resolve) { setTimeout(resolve, ms); });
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
	function ui(page) {
		return page.evaluate(function () { var S = window.sboSoccerSimUi.state; return { t: S.t, playing: S.playing, speed: S.speed }; });
	}
	try {
		/* 他の人（B）の公開指示書と、自分（A）の指示書を作っておく */
		var tac = { roles: ['a', 'b', 'c'], params: { aX: 4, aY: 65 }, rules: [{ name: '通常', when: [], do: [{ act: 'pushAround' }, { act: 'wait' }, { act: 'wait' }] }] };
		eq((await post(port, '/api/soccer/sheets/create', { token: TOK_B, name: 'みんなの型', desc: '公開の説明', public: true, tactic: tac })).status, 200);
		var rA = await post(port, '/api/soccer/sheets/create', { token: TOK_A, name: 'ためし', desc: '自分の説明', public: false, tactic: tac });
		eq(rA.status, 200);
		var idA = rA.body.sheet.id;
		var rC = await post(port, '/api/soccer/sheets/create', { token: TOK_C, name: 'ためし', desc: '自分の説明', public: false, tactic: tac });
		eq(rC.status, 200);
		var idC = rC.body.sheet.id;

		/* ================= PC 幅 ================= */
		var ctx = await browser.newContext({ viewport: { width: 1100, height: 900 }, deviceScaleFactor: 1 });
		await ctx.addInitScript(function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } }, TOK_A);
		var page = await ctx.newPage();
		var errors = [];
		page.on('pageerror', function (e) { errors.push(String(e)); });
		await page.goto(base + '/soccer-sim.html');
		await page.waitForSelector('#item-0 option', { state: 'attached' });
		eq(await page.locator('#kind-0 option').allInnerTexts(), ['基本の作戦', '自分の指示書', 'みんなの公開指示書', 'スクリプトを貼る'], '作戦の選び方');
		eq(await page.locator('#item-0 option').allInnerTexts(), ['押し継ぎ型', '守り重視型'], '基本の作戦の一覧');
		eq(await page.inputValue('#item-1'), '2', '右の初めは基本の 2 つ目');
		eq(await page.locator('#desc-0').innerText(), '追い手が押し、受け手が先回りします', '作戦の説明');
		await page.selectOption('#kind-0', 'mine');
		eq(await page.locator('#item-0 option').allInnerTexts(), ['ためし'], '自分の指示書');
		await page.selectOption('#kind-1', 'public');
		eq(await page.locator('#item-1 option').allInnerTexts(), ['みんなの型'], '公開の指示書（他人のもの）');
		await page.selectOption('#kind-0', 'base');
		await page.selectOption('#kind-1', 'base');
		await page.selectOption('#item-1', '2');
		await shot(page, '01-pc-form');

		/* 開始 → 自動で再生が始まる */
		await page.fill('#seed', '7');
		await page.click('#start');
		await page.waitForSelector('#replay.on');
		eq([aSimCalls[0].left, aSimCalls[0].right, aSimCalls[0].seed], [{ kind: 'base', id: 1 }, { kind: 'base', id: 2 }, 7], 'API へ渡した左右と seed');
		eq(await page.locator('#play').innerText(), '一時停止', '開始すると自動で再生');
		eq(await page.locator('#name-0').innerText(), 'あか');
		eq(await page.locator('#seek').getAttribute('max'), String(REC.frames.length - 1), 'シークバーの長さは記録のコマ数');
		/* 再生は試合の始まり直前から（入場・あいさつは飛ばす）。シークバーは記録全体のまま */
		var iFirst = REC.frames.findIndex(function (fr) { return fr[0] === 11 || fr[0] === 3; });
		var tStart = Math.max(0, iFirst * REC.frameMs - 500);
		eq(tStart > 0, true, '（準備）記録は入場から始まっている');
		var st0 = await ui(page);
		eq(st0.t >= tStart && st0.t < tStart + 1500, true, '初めの再生位置は試合の始まり直前（t=' + st0.t + '・始まり ' + tStart + '）');
		eq(await page.locator('#seek').getAttribute('min'), '0', 'シークバーは先頭から（入場も見られる）');
		eq((await page.locator('.hint').filter({ hasText: '入場から見る' }).count()) > 0, true, '入場から見る手段の案内');
		/* Canvas に絵が出ている（床・選手の色） */
		var px = await page.evaluate(function () {
			var c = document.getElementById('court'), d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data, n = 0, red = 0, blue = 0, i;
			for (i = 0; i < d.length; i += 4) {
				if (d[i + 3] > 0) { n++; }
				if (d[i + 1] > 120 && d[i] < 100 && d[i + 2] < 100) { red++; }		/* コートの緑の床 */
				if (d[i] > 230 && d[i + 1] > 230 && d[i + 2] > 230) { blue++; }		/* ラインの白 */
			}
			return { w: c.width, h: c.height, n: n, red: red, blue: blue };
		});
		eq(px.n, px.w * px.h, 'Canvas の全体が塗られている');
		eq(px.red > 5000 && px.blue > 200, true, '実際のサッカー場の絵（緑の床・白いライン）が出ている');
		/* 再生が進む */
		await sleep(700);
		var s1 = await ui(page);
		eq(s1.playing && s1.t > 300, true, '再生中は時間が進む（t=' + s1.t + '）');
		await shot(page, '02-pc-playing');

		/* 「入場から見る」：頭へ戻って再生。もう一度（終わったあと）は試合の始まり直前から */
		await page.click('#from-entry');
		var stE = await ui(page);
		eq(stE.t < 1000 && stE.playing, true, '「入場から見る」で頭から再生');
		await page.click('#play');
		await page.evaluate(function () { var r = document.getElementById('seek'); r.value = r.max; r.dispatchEvent(new Event('input', { bubbles: true })); });
		await page.click('#play');
		var stR = await ui(page);
		eq(stR.t >= tStart && stR.t < tStart + 1000, true, '「もう一度」は試合の始まり直前から（t=' + stR.t + '）');
		await page.evaluate(function (t) { window.sboSoccerSimUi.seekTo(t); }, tStart + 800);
		/* 一時停止：時間が止まる */
		await page.click('#play');
		eq(await page.locator('#play').innerText(), '再生');
		var s2 = await ui(page);
		await sleep(400);
		var s3 = await ui(page);
		eq([s2.playing, s3.t === s2.t], [false, true], '一時停止で時間が止まる');
		/* 倍速：4x にして再生すると、1x より速く進む */
		await page.click('#speed-4');
		eq(await page.locator('#speed-4').getAttribute('aria-pressed'), 'true');
		eq(await page.locator('#speed-1').getAttribute('aria-pressed'), 'false');
		eq((await ui(page)).speed, 4);
		await page.click('#play');
		var t0 = (await ui(page)).t;
		await sleep(600);
		var t1 = (await ui(page)).t;
		eq(t1 - t0 > 1200, true, '4x は 600ms で 1.2 秒以上進む（' + (t1 - t0) + 'ms）');
		await page.click('#speed-8');
		eq((await ui(page)).speed, 8);
		await page.click('#speed-1');
		await page.click('#play');		/* 止める */
		/* シークバー：100 コマ目（25 秒）へ。得点・状態・時間表示が記録のその時のものになる */
		await page.evaluate(function () {
			var r = document.getElementById('seek');
			r.value = '100';
			r.dispatchEvent(new Event('input', { bubbles: true }));
		});
		var f100 = REC.frames[100];
		var nTotal = (REC.frames.length - 1) * 250 / 1000;
		eq(await page.locator('#time').innerText(), '経過 0:25 / ' + Math.floor(nTotal / 60) + ':' + ('0' + Math.floor(nTotal % 60)).slice(-2) + '（試合 0:11）', '時間表示');
		eq([await page.locator('#score-0').innerText(), await page.locator('#score-1').innerText()], [String(f100[1]), String(f100[2])], '得点は記録のその時のもの');
		eq((await ui(page)).t, 25000);
		/* 最後へ：終わると「もう一度」になり、最終の得点が出る */
		await page.evaluate(function () {
			var r = document.getElementById('seek');
			r.value = r.max;
			r.dispatchEvent(new Event('input', { bubbles: true }));
		});
		var fl = REC.frames[REC.frames.length - 1];
		eq([await page.locator('#score-0').innerText(), await page.locator('#score-1').innerText()], [String(REC.result.score[0]), String(REC.result.score[1])], '最後は最終の得点');
		eq(await page.locator('#play').innerText(), 'もう一度');
		eq(fl[1] === REC.result.score[0], true);
		/* 出来事：一覧を押すとそこへ飛ぶ（ゴールの行） */
		var nGoal = REC.events.filter(function (e) { return e.kind === 'goal'; }).length;
		eq(await page.locator('#events li.ev-goal').count(), nGoal, 'ゴールの出来事が一覧にある');
		await page.locator('#events li.ev-goal').nth(1).click();
		var goal2 = REC.events.filter(function (e) { return e.kind === 'goal'; })[1];
		var sg = await ui(page);
		eq([sg.t, sg.playing], [goal2.t, false], '出来事を押すとその時刻へ（止まったまま）');
		eq((await page.locator('#banner').innerText()).length > 0, true, '見出しに出来事が出る');
		eq(await page.locator('#events li.cur').count(), 1, '今の出来事に印');
		await shot(page, '03-pc-goal-seek');
		/* 行動ログ：再生に合わせて流れる・最新へ自動スクロール・行を押すとその時刻へ・絞り込み */
		var LOGLI = '#actlog li:not(.empty)';
		await page.evaluate(function () { window.sboSoccerSimUi.seekTo(0); });
		eq(await page.locator(LOGLI).count(), 0, '行動ログは頭では空（まだ何も起きていない）');
		eq((await page.locator('#actlog li.empty').innerText()).indexOf('流れます') >= 0, true, '空の案内');
		await page.evaluate(function () { window.sboSoccerSimUi.seekTo(30000); });
		var nAt30 = await page.locator(LOGLI).count();
		eq(nAt30 > 5, true, '30 秒まで進めると行がある（' + nAt30 + '）');
		var lastT = await page.evaluate(function () { var l = document.querySelectorAll('#actlog li:not(.empty)'); return l[l.length - 1].querySelector('.at').textContent; });
		eq(/^\d+:\d\d$/.test(lastT), true, '行に時刻がある（' + lastT + '）');
		var kinds = await page.evaluate(function () { var o = {}; document.querySelectorAll('#actlog li').forEach(function (l) { l.className.split(/\s+/).forEach(function (c) { if (c.indexOf('k-') === 0) { o[c] = (o[c] || 0) + 1; } }); }); return o; });
		eq(!!(kinds['k-move'] && kinds['k-kick']), true, '移動・キックが出る: ' + JSON.stringify(kinds));
		/* 再生すると、行が足されて最新へ自動スクロール */
		await page.evaluate(function () { window.sboSoccerSimUi.seekTo(14000); });
		var nBefore = await page.locator(LOGLI).count();
		await page.click('#speed-8');
		await page.click('#play');
		await sleep(900);
		await page.click('#play');
		await page.click('#speed-1');
		var sc = await page.evaluate(function () { var u = document.getElementById('actlog'); return { gap: u.scrollHeight - u.clientHeight - u.scrollTop, over: u.scrollHeight > u.clientHeight, n: u.querySelectorAll('li:not(.empty)').length, last: u.lastElementChild.className }; });
		eq(sc.n > nBefore, true, '再生に合わせて行が増える（' + nBefore + ' → ' + sc.n + '）');
		eq(sc.over && sc.gap <= 2, true, '最新の行までスクロールしている（あと ' + sc.gap + 'px）');
		eq(/\blast\b/.test(sc.last), true, '最新の行に印');
		/* 自動スクロールを切ると、スクロール位置は触らない */
		await page.evaluate(function () { window.sboSoccerSimUi.seekTo(30000); });
		await page.uncheck('#log-auto');
		await page.evaluate(function () { document.getElementById('actlog').scrollTop = 0; window.sboSoccerSimUi.seekTo(32000); });
		eq(await page.evaluate(function () { return document.getElementById('actlog').scrollTop; }), 0, '自動スクロールを切ると動かさない');
		await page.check('#log-auto');
		/* 行を押すとその時刻へ（止まる） */
		var rowT = await page.evaluate(function () {
			var l = document.querySelectorAll('#actlog li:not(.empty)'), u = window.sboSoccerSimUi.state.logList, k = Number(l[3].getAttribute('data-k'));
			l[3].click();
			return u[k].t;
		});
		var sr = await ui(page);
		eq([sr.t, sr.playing], [rowT, false], '行を押すとその時刻へ（止まったまま）');
		/* ゴールの行は目立つ・数が出来事と同じ */
		await page.evaluate(function (t) { window.sboSoccerSimUi.seekTo(t); }, REC.result.finishMs || 1e9);
		eq(await page.locator('#actlog li.k-goal').count(), nGoal, 'ゴールが行動ログに出る');
		/* 絞り込み：チーム・種類 */
		await page.selectOption('#log-who', '1');
		eq(await page.locator('#actlog li.t0').count(), 0, 'あおだけにすると、あかの行は出ない');
		eq(await page.locator('#actlog li.t1').count() > 0, true, 'あおの行は出る');
		await page.selectOption('#log-who', 'all');
		await page.uncheck('#log-c-move');
		eq(await page.locator('#actlog li.k-move').count(), 0, '移動を外すと移動の行が消える');
		await page.check('#log-c-move');
		eq(await page.locator('#actlog li.k-move').count() > 0, true, '戻すと出る');
		eq((await page.locator('#actlog-note').innerText()).indexOf('作戦の判断') >= 0, true, '古い記録には作戦の判断が無いと案内');
		await page.evaluate(function () { window.sboSoccerSimUi.seekTo(32000); });
		await page.evaluate(function () { document.getElementById('actlog').scrollIntoView(); });
		await shot(page, '03b-pc-actlog');
		/* サーバーが足した記録（rule・act）も流れる */
		await page.evaluate(function (rec) {
			rec.events = rec.events.concat([
				{ t: 15000, kind: 'rule', team: 0, idx: -1, text: '通常' },
				{ t: 15000, kind: 'act', team: 0, idx: 0, text: 'pushAround' },
				{ t: 15000, kind: 'act', team: 0, idx: 1, text: 'receive' },
				{ t: 21000, kind: 'act', team: 1, idx: 2, text: 'follow' }
			]);
			window.sboSoccerSimUi.loadRecord(rec);
			window.sboSoccerSimUi.play(false);
			window.sboSoccerSimUi.seekTo(25000);
		}, JSON.parse(JSON.stringify(REC)));
		var actTx = await page.locator('#actlog li.k-act .tx').allInnerTexts();
		eq(actTx.length, 3, '行動の切り替わりが行になる: ' + actTx.join(' / '));
		eq(actTx[0].indexOf('あかA') === 0 && actTx[0].indexOf('回り込んで押す') > 0, true, '誰が何をしたか（日本語の行動名）');
		eq((await page.locator('#actlog li.k-rule .tx').innerText()).indexOf('ルール「通常」') >= 0, true, '採用したルール');
		eq((await page.locator('#actlog-note').innerText()).indexOf('入っていません') >= 0, false, '作戦の判断が入っていれば案内は出ない');
		await page.uncheck('#log-c-tactic');
		eq(await page.locator('#actlog li.k-act').count(), 0, '作戦の判断を外すと消える');
		await page.check('#log-c-tactic');
		await page.evaluate(function (rec) { window.sboSoccerSimUi.loadRecord(rec); window.sboSoccerSimUi.play(false); window.sboSoccerSimUi.seekTo(30000); }, JSON.parse(JSON.stringify(REC)));
		await page.evaluate(function () { window.scrollTo(0, 0); });
		/* 試合のあとの数字 */
		var stat = await page.locator('#stats-table').innerText();
		eq(['移動距離', 'ボールを持っていた時間', 'ボールを押した回数', '得点'].every(function (w) { return stat.indexOf(w) >= 0; }), true, '数字の表: ' + stat.replace(/\s+/g, ' '));
		eq(await page.locator('#acts-table tbody tr').count(), REC.stats.acts.length, '行動の使用回数の行');
		eq((await page.locator('#stats').innerText()).indexOf('膠着 0 回') >= 0, true, '膠着の回数');
		await page.evaluate(function () { document.getElementById('stats').scrollIntoView(); });
		await shot(page, '04-pc-stats');

		/* スクリプトの書き間違い：行・桁・理由・ヒント・その行の文 */
		await page.evaluate(function () { window.scrollTo(0, 0); });
		await page.selectOption('#kind-0', 'script');
		await page.fill('#script-0', '# テスト\n役割 a b c\nルール ここがだめ\n');
		await page.click('#start');
		await page.waitForSelector('#script-err');
		var er = await page.locator('#msg').innerText();
		eq(['左チーム：3行目 5文字目', 'テストの理由', '直し方：テストのヒント', 'ルール ここがだめ'].every(function (w) { return er.indexOf(w) >= 0; }), true, '書き間違いの表示: ' + er.replace(/\s+/g, ' '));
		eq(await page.locator('#script-err mark').innerText(), 'こ', '問題の文字（5 文字目）に印');
		eq(aSimCalls[1].left.kind, 'script', 'スクリプトはそのまま API へ渡る');
		await shot(page, '05-pc-script-error');

		/* 同じ作戦を両方に（右を左と同じにして試す）。スクリプト → 通る */
		await page.fill('#script-0', '役割 a b c\n\nルール 通常\n  いつでも\n    a は 待つ\n');
		await page.click('#copy-left');
		eq(await page.inputValue('#kind-1'), 'script', '右も左と同じ選び方になる');
		eq(await page.inputValue('#script-1'), await page.inputValue('#script-0'), 'スクリプトの文章もコピーされる');
		await page.click('#start');
		await page.waitForSelector('#replay.on');
		await page.waitForFunction(function () { return document.getElementById('start').disabled === false; });
		eq(aSimCalls[2].left, aSimCalls[2].right, '左右に同じ作戦が渡る');
		/* 1 分に 5 回まで：ここまでに受け付けたのは 3 回（書き間違いも 1 回）。あと 2 回は通り、次は断られる */
		for (var k = 0; k < 2; k++) {
			await page.click('#start');
			await page.waitForFunction(function () { return document.getElementById('start').disabled === false; });
		}
		eq(aSimCalls.length, 5, '5 回目まで通る');
		await page.click('#start');
		await page.waitForSelector('#msg .msg.ng');
		var lim = await page.locator('#msg').innerText();
		eq(lim.indexOf('1 分に 5 回まで') >= 0, true, '6 回目は制限のメッセージ: ' + lim);
		eq(aSimCalls.length, 5, '断られた時は試合を進めない');
		eq(errors, [], 'ページのエラーなし（PC）');
		await ctx.close();

		/* ================= スマホ幅（ポップアップ） ================= */
		var ctxM = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		await ctxM.addInitScript(function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } }, TOK_B);
		var pm = await ctxM.newPage();
		var errM = [];
		pm.on('pageerror', function (e) { errM.push(String(e)); });
		await pm.goto(base + '/soccer-sim.html?popup=1');
		await pm.waitForSelector('#item-0 option', { state: 'attached' });
		eq(await pm.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（フォーム）');
		eq(await pm.locator('#close').isVisible(), true, 'ポップアップなら閉じるボタン');
		await shot(pm, '06-mobile-form');
		await pm.fill('#seed', '3');
		await pm.click('#start');
		await pm.waitForSelector('#replay.on');
		await sleep(300);
		await pm.click('#play');
		await pm.evaluate(function () {
			var r = document.getElementById('seek');
			r.value = '70';
			r.dispatchEvent(new Event('input', { bubbles: true }));
			window.scrollTo(0, 0);
			document.getElementById('replay').scrollIntoView();
		});
		eq(await pm.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（再生）');
		var cw = await pm.evaluate(function () { return document.getElementById('court').getBoundingClientRect().width; });
		eq(cw > 300 && cw <= 390, true, 'コートは画面の幅に収まる（' + cw + 'px）');
		await shot(pm, '07-mobile-replay');
		await pm.evaluate(function () { document.getElementById('stats').scrollIntoView(); });
		await shot(pm, '08-mobile-stats');
		eq(errM, [], 'ページのエラーなし（スマホ）');
		await ctxM.close();

		/* ================= 指示書の画面との行き来（ゲーム内ポップアップ） ================= */
		var ctxP = await browser.newContext({ viewport: { width: 900, height: 800 }, deviceScaleFactor: 1 });
		await ctxP.addInitScript(function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } }, TOK_C);
		var pp = await ctxP.newPage();
		var errP = [];
		pp.on('pageerror', function (e) { errP.push(String(e)); });
		await pp.goto(base + '/parent.html');
		var fr = pp.frameLocator('#fr');
		await fr.locator('#sim-open').waitFor();
		/* 一覧の「試す」→ 試せるページに自分の指示書が左に入る */
		await fr.locator('.card:has-text("ためし") >> .try-btn').click();
		await fr.locator('#item-0 option').first().waitFor({ state: 'attached' });
		await pp.waitForFunction(function () {
			var f = document.getElementById('fr').contentDocument;
			return f && f.getElementById('kind-0') && f.getElementById('kind-0').value === 'mine' && f.getElementById('item-0').value !== '';
		});
		eq(await fr.locator('#kind-0').inputValue(), 'mine', '一覧の「試す」で左に自分の指示書が入る');
		eq(await fr.locator('#item-0').inputValue(), idC);
		eq(await fr.locator('#back').innerText(), '指示書の登録へ');
		eq(await pp.evaluate(function () { return document.getElementById('fr').contentWindow.location.search; }), '?popup=1', 'ポップアップのまま切り替わる');
		await shot(pp, '09-popup-sim-from-list');
		/* 「指示書の登録へ」で戻る */
		await fr.locator('#back').click();
		await fr.locator('#sim-open').waitFor();
		/* 編集画面：名前を変えて（保存せずに）「この指示書で試す」→ スクリプトで入る → 「編集にもどる」で変えた名前のまま */
		await fr.locator('.card:has-text("ためし") >> .edit-btn').click();
		await fr.locator('#try').waitFor();
		await fr.locator('#name').fill('ためし改');
		await fr.locator('#mode-json').click();
		await fr.locator('#json').waitFor();
		await shot(pp, '10-popup-edit-try-button');
		await fr.locator('#try').click();
		await pp.waitForFunction(function () {
			var f = document.getElementById('fr').contentDocument;
			return f && f.getElementById('kind-0') && f.getElementById('kind-0').value === 'script' && f.getElementById('script-0').value.indexOf('役割 a b c') === 0;
		});
		eq(await fr.locator('#sname-0').inputValue(), 'ためし改', '保存前の中身がスクリプトで渡る（名前も）');
		eq(await fr.locator('#back').innerText(), '編集にもどる');
		/* 試す（そのまま 1 回走らせる） */
		await fr.locator('#start').click();
		await fr.locator('#replay.on').waitFor();
		eq(aSimCalls[aSimCalls.length - 1].left.kind, 'script', '保存前のスクリプトを試せる');
		await shot(pp, '11-popup-sim-from-edit');
		await fr.locator('#back').click();
		await fr.locator('#try').waitFor();
		eq(await fr.locator('#name').inputValue(), 'ためし改', '編集にもどると、変えた名前の続きから');
		eq(await fr.locator('#mode-json').getAttribute('class'), 'on', '編集方法も元のまま');
		/* 控えは一度使ったら消える（もう一度 resume=1 で開いても一覧） */
		/* 試せるページの「閉じる」：親（ゲーム画面）に閉じてもらう */
		await fr.locator('#sim-open, #try').first().waitFor();
		await pp.evaluate(function () { document.getElementById('fr').src = '/soccer-sim.html?popup=1'; });
		await fr.locator('#close').waitFor();
		await fr.locator('#close').click();
		await pp.waitForFunction(function () { return document.getElementById('st').textContent === 'closed'; });
		eq(await pp.locator('#st').innerText(), 'closed', '閉じるでゲーム画面に閉じてもらう');
		/* 一覧の「試合で試す」（指示書を入れずに開く） */
		await pp.evaluate(function () { document.getElementById('fr').src = '/soccer-sheet.html?popup=1'; });
		await fr.locator('#sim-open').click();
		await fr.locator('#start').waitFor();
		eq(await fr.locator('#kind-0').inputValue(), 'base', '「試合で試す」は何も入れずに開く');
		eq(errP, [], 'ページのエラーなし（行き来）');
		await ctxP.close();

		/* ================= 別タブで開く・URL 直開き ================= */
		var OPEN_STUB = function () { window.__opens = []; window.open = function (u, t) { window.__opens.push([u, t]); return {}; }; };
		var SET_TOKEN = function (t) { try { localStorage.setItem('sbo_device_token', t); } catch (e) { /* なし */ } };
		var ctxN = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		await ctxN.addInitScript(OPEN_STUB);
		await ctxN.addInitScript(SET_TOKEN, TOK_B);
		var pN = await ctxN.newPage();
		var errN = [];
		pN.on('pageerror', function (e) { errN.push(String(e)); });
		await pN.goto(base + '/parent.html');
		await pN.evaluate(function () { document.getElementById('fr').src = '/soccer-sim.html?popup=1'; });
		var frN = pN.frameLocator('#fr');
		await frN.locator('#start').waitFor();
		await frN.locator('#item-0 option').first().waitFor({ state: 'attached' });
		eq(await frN.locator('#newtab').isVisible(), true, 'ポップアップでは「別タブで開く」が出る');
		await shot(pN, '12-pc-popup-newtab');
		await frN.locator('#newtab').click();
		await pN.waitForFunction(function () { return document.getElementById('st').textContent === 'closed'; });
		eq(await pN.evaluate(function () { return document.getElementById('fr').contentWindow.__opens; }), [['/soccer-sim.html', '_blank']], '別タブ（popup 無し）で同じページを開く');
		/* スクリプトを書きかけの時は確認（やめる → 開かない、開く → 開く） */
		await pN.goto(base + '/parent.html');
		await pN.evaluate(function () { document.getElementById('fr').src = '/soccer-sim.html?popup=1'; });
		await frN.locator('#kind-0').waitFor();
		await frN.locator('#kind-0').selectOption('script');
		await frN.locator('#script-0').fill('役割 a b c');
		var aDlg = [];
		pN.on('dialog', function (d) { aDlg.push(d.message()); d.dismiss(); });
		await frN.locator('#newtab').click();
		await pN.waitForFunction(function () { return true; });
		eq(aDlg.length, 1, '書きかけは確認が出る');
		eq(aDlg[0].indexOf('引き継がれません') >= 0, true);
		eq(await pN.evaluate(function () { return document.getElementById('fr').contentWindow.__opens; }), [], 'やめると開かない');
		eq(await pN.locator('#st').innerText(), 'open', 'やめるとポップアップはそのまま');
		pN.removeAllListeners('dialog');
		pN.on('dialog', function (d) { d.accept(); });
		await frN.locator('#newtab').click();
		await pN.waitForFunction(function () { return document.getElementById('st').textContent === 'closed'; });
		eq(await pN.evaluate(function () { return document.getElementById('fr').contentWindow.__opens.length; }), 1, '確認で開くと別タブを開く');
		eq(errN, [], 'ページのエラーなし（別タブで開く）');
		await ctxN.close();
		/* 単独のタブ（URL 直）では出ない。トークンありならそのまま使える */
		var ctxU = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		await ctxU.addInitScript(SET_TOKEN, TOK_B);
		var pU = await ctxU.newPage();
		var errU = [];
		pU.on('pageerror', function (e) { errU.push(String(e)); });
		await pU.goto(base + '/soccer-sim');
		await pU.locator('#item-0 option').first().waitFor({ state: 'attached' });
		eq(await pU.locator('#newtab').isVisible(), false, '単独のタブでは「別タブで開く」は出ない');
		eq(await pU.locator('#start').isDisabled(), false, 'トークンありの URL 直開きはそのまま使える');
		eq(await pU.locator('#msg .msg.ng').count(), 0);
		await shot(pU, '13-pc-direct-token');
		eq(errU, [], 'ページのエラーなし（URL 直）');
		await ctxU.close();
		/* トークンなし・無効：案内（ゲームを開く）。ポップアップの中ではリンクを出さない */
		var ctxV = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		var pV = await ctxV.newPage();
		await pV.goto(base + '/soccer-sim');
		await pV.locator('#msg .msg.ng').waitFor();
		eq(await pV.locator('#msg a.b').getAttribute('href'), '/', 'トークンなしは「ゲームを開く」の案内');
		eq(await pV.locator('#start').isDisabled(), true, '試合は始められない');
		await shot(pV, '14-pc-direct-notoken');
		await pV.goto(base + '/soccer-sim?popup=1');
		await pV.locator('#msg .msg.ng').waitFor();
		eq(await pV.locator('#msg a.b').count(), 0, 'ポップアップの中ではゲームを開くリンクは出さない');
		await ctxV.close();
		var ctxW = await browser.newContext({ viewport: { width: 1100, height: 800 }, deviceScaleFactor: 1 });
		await ctxW.addInitScript(SET_TOKEN, 'd'.repeat(64));
		var pW = await ctxW.newPage();
		await pW.goto(base + '/soccer-sim');
		await pW.locator('#msg .msg.ng').waitFor();
		eq((await pW.locator('#msg').innerText()).indexOf('ログインの記憶が無効です') >= 0, true, '無効（401）でも案内');
		eq(await pW.locator('#msg a.b').getAttribute('href'), '/');
		eq(await pW.locator('#start').isDisabled(), true);
		await ctxW.close();
		/* スマホ幅 */
		var ctxX = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		await ctxX.addInitScript(OPEN_STUB);
		await ctxX.addInitScript(SET_TOKEN, TOK_B);
		var pX = await ctxX.newPage();
		await pX.goto(base + '/soccer-sim');
		await pX.locator('#item-0 option').first().waitFor({ state: 'attached' });
		eq(await pX.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（URL 直）');
		eq(await pX.locator('#newtab').isVisible(), false, 'スマホの単独タブでも出ない');
		await shot(pX, '15-mobile-direct-token');
		await pX.goto(base + '/soccer-sim?popup=1');
		await pX.locator('#newtab').waitFor();
		eq(await pX.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（ボタンつき）');
		await shot(pX, '16-mobile-popup-newtab');
		var aDlgX = [];
		pX.on('dialog', function (d) { aDlgX.push(d.message()); d.dismiss(); });
		await pX.locator('#newtab').click();
		eq(aDlgX.length === 1 && aDlgX[0].indexOf('ゲームが切断されることがあります') >= 0, true, 'スマホでは切断の注意');
		eq(await pX.evaluate(function () { return window.__opens; }), [], 'スマホでやめると開かない');
		pX.removeAllListeners('dialog');
		pX.on('dialog', function (d) { d.accept(); });
		await pX.locator('#newtab').click();
		eq(await pX.evaluate(function () { return window.__opens; }), [['/soccer-sim', '_blank']], 'スマホで確認すると別タブを開く（ポップアップは閉じない）');
		await ctxX.close();
		var ctxY = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		var pY = await ctxY.newPage();
		await pY.goto(base + '/soccer-sim');
		await pY.locator('#msg .msg.ng').waitFor();
		eq(await pY.evaluate(function () { return document.documentElement.scrollWidth <= window.innerWidth; }), true, 'スマホ幅で横にはみ出さない（案内）');
		await shot(pY, '17-mobile-direct-notoken');
		await ctxY.close();

		/* ================= 試し場（/soccer-lab。ログイン不要） ================= */
		eq((await post(port, '/api/admin/soccer-lab/set', { session: 'admin-ok', limits: { ipPerMin: 120, ipInflight: 3 } })).status, 200, '（準備）回数の制限を上げる');
		var nSimBefore = aSimCalls.length;
		var LAB = base + '/soccer-lab';
		var ctxL = await browser.newContext({ viewport: { width: 1100, height: 900 }, deviceScaleFactor: 1, permissions: ['clipboard-read', 'clipboard-write'] });		/* ログインの記憶なし */
		var pl = await ctxL.newPage();
		var errL = [];
		pl.on('pageerror', function (e) { errL.push(String(e)); });
		await pl.goto(LAB);
		await pl.waitForSelector('#lab-base option', { state: 'attached' });
		eq(await pl.evaluate(function () { return document.body.classList.contains('lab'); }), true, '/soccer-lab は試し場のモード');
		eq(await pl.title(), 'サッカー作戦の試し場｜スクラップブックオンライン');
		eq(await pl.locator('#msg .msg').count(), 0, 'ログインの記憶が無くても案内は出ない');
		eq(await pl.locator('#start').isDisabled(), false, '試合を始められる');
		eq(await pl.locator('#side-0').isVisible(), false, 'アカウント版の左の欄は出ない');
		eq(await pl.locator('#kind-1 option').allTextContents(), ['お手本の作戦', '相手もスクリプトを貼る'], '相手はお手本の作戦かスクリプト（自分・公開の指示書は無い）');
		eq(await pl.locator('#lab-base option').allInnerTexts(), ['押し継ぎ型', '守り重視型']);
		eq((await pl.locator('#lab-info').innerText()).indexOf('1 分に 120 回まで') >= 0, true, '制限と混み具合の案内: ' + await pl.locator('#lab-info').innerText());
		eq(await pl.locator('#lab-sheet-link').getAttribute('href'), 'soccer-sheet.html', '登録ページへのリンク');
		eq(await pl.locator('#lab-next').isVisible(), true, '「できたら登録ページに貼って保存」の案内');
		eq(await pl.locator('#newtab').isVisible(), false);
		/* 構成：①〜④の見出し・黄色は「試合を始める」だけ・かんたんスタート（空の時だけ）・折りたたみ */
		eq(await pl.locator('#lab-mine > h2').innerText(), '① 作戦を用意する');
		eq(await pl.locator('#lab-play').innerText(), '② 試合で試す');
		eq(await pl.locator('#lab-next > h2').innerText(), '④ 次にやること');
		eq(await pl.locator('#lab-steps li').allInnerTexts(), ['① 作戦を用意', '② 試合で試す', '③ 結果を見る', '④ 保存／AIに頼む'], '進み具合');
		eq(await pl.locator('#lab-quick').isVisible(), true, '編集欄が空ならかんたんスタートが出る');
		eq(await pl.locator('#lab-quick #lab-load').isVisible(), true, 'お手本の読み込みはカードの中');
		eq(await pl.evaluate(function () { return ['lab-adv', 'lab-ai-fold', 'ref-panel', 'lab-four', 'lab-info-box'].map(function (id) { return document.getElementById(id).open; }); }), [false, false, false, false, false], 'くわしい設定・AI・リファレンス・回数のめやすは閉じている');
		eq(await pl.locator('#seed').isVisible(), false, '試合の番号はくわしい設定の中');
		eq(await pl.locator('#lab-side').isVisible(), false, 'チームの色はくわしい設定の中');
		eq(await pl.locator('#ai-copy').evaluate(function (el) { return el.className; }), 'b', 'AIの依頼文のコピーは黄色にしない');
		eq(await pl.locator('button.main:visible').allInnerTexts(), ['試合を始める'], '黄色のボタンは「試合を始める」だけ（結果が出る前）');
		eq((await pl.locator('#lab-check').innerText()), '書き間違いチェック');
		eq(await pl.locator('#lab-draft-note').innerText(), '', '案内');
		await shot(pl, '01-pc-lab-top', strLabShotDir);
		/* 空のまま「試合を始める」：エラーにせず、お手本の読み込みを促して入口を強調する */
		await pl.click('#start');
		eq((await pl.locator('#msg').innerText()).indexOf('先にお手本の作戦を読み込みますか？') >= 0, true, '空のまま始めると読み込みを促す');
		eq(await pl.locator('#msg .msg.ng').count(), 0, 'エラーの赤にはしない');
		eq(await pl.locator('#lab-load').evaluate(function (el) { return el.classList.contains('hl'); }), true, '読み込みボタンを強調');
		eq(aSimCalls.length, nSimBefore, '空では API を呼ばない（促し）');
		await pl.click('#lab-empty-load');
		await pl.waitForFunction(function () { return document.getElementById('lab-script').value.indexOf('作戦 押し継ぎ型') === 0; });
		eq([await pl.locator('#lab-quick').isVisible(), await pl.locator('#lab-load').isVisible(), await pl.locator('#lab-base-slot #lab-load').count()], [false, true, 1], '書いてあればかんたんスタートは消え、読み込み欄は編集欄の上へ');
		eq(await pl.locator('#lab-load').evaluate(function (el) { return el.classList.contains('hl'); }), false, '強調は消える');
		await pl.fill('#lab-script', '');
		eq(await pl.locator('#lab-quick #lab-load').count(), 1, '空に戻すとまたカードの中');

		/* 元のスクリプトを読み込む → 編集 → 書式チェック */
		await pl.click('#lab-load');
		await pl.waitForFunction(function () { return document.getElementById('lab-script').value.indexOf('作戦 押し継ぎ型') === 0; });
		eq((await pl.locator('#lab-draft-note').innerText()).indexOf('お手本の作戦「押し継ぎ型」') >= 0, true, '読み込んだ案内');
		eq((await pl.locator('#lab-count').innerText()).indexOf('スクリプト ') === 0, true, '大きさの表示');
		await pl.fill('#lab-script', '作戦 ためし場\n役割 a b c\n\nルール 通常\n  いつでも\n    a は 回り込んで押す\n');
		await pl.click('#lab-check');
		await pl.waitForSelector('#lab-check-ok');
		eq(await pl.locator('#lab-check-ok').innerText(), '書き間違いはありません（作戦「試し」・役割 a・b・c（3 人）・ルール 1 個）。② の「試合を始める」で試せます。');
		await pl.fill('#lab-script', '作戦 ためし場\n役割 a b c\nルール ここがだめ\n');
		await pl.click('#lab-check');
		await pl.waitForSelector('#lab-check-err');
		var ce = await pl.locator('#lab-check-msg').innerText();
		eq(['3行目 5文字目', 'テストの理由', '直し方：テストのヒント', 'ルール ここがだめ'].every(function (w) { return ce.indexOf(w) >= 0; }), true, '書式チェックのエラー行: ' + ce.replace(/\s+/g, ' '));
		eq(await pl.locator('#lab-check-err mark').innerText(), 'こ', '問題の文字に印');
		/* ［この行へ移動］：編集欄のその行（3 行目）を選ぶ */
		await pl.click('#lab-check-err .gotoline');
		eq(await pl.evaluate(function () { var t = document.getElementById('lab-script'); return [document.activeElement === t, t.value.slice(t.selectionStart, t.selectionEnd)]; }), [true, 'ルール ここがだめ'], '［この行へ移動］で編集欄のその行を選ぶ');
		await shot(pl, '02-pc-lab-check-error', strLabShotDir);
		await pl.fill('#lab-script', '');
		await pl.click('#start');
		eq((await pl.locator('#msg').innerText()).indexOf('自分の作戦がまだ空です') >= 0, true, '空のまま始めようとすると案内');
		eq(aSimCalls.length, nSimBefore, '空では API を呼ばない');

		/* 試合：右（相手）は基本の 2 つ目。結果サマリ・再生・行動ログ */
		var MYSCRIPT = '作戦 ためし場\n役割 a b c\n\nルール 通常\n  いつでも\n    a は 回り込んで押す\n';
		await pl.fill('#lab-script', MYSCRIPT);
		await pl.click('#lab-adv > summary');
		eq((await pl.locator('#lab-adv').innerText()).indexOf('試合の番号') >= 0, true, '試合の番号の欄');
		await pl.fill('#seed', '5');
		await pl.click('#lab-adv > summary');
		await pl.click('#start');
		await pl.waitForSelector('#replay.on');
		eq(await pl.locator('#lab-result').isVisible(), true, '結果サマリが出る');
		var lastCall = aSimCalls[aSimCalls.length - 1];
		eq([lastCall.left.kind, lastCall.left.script, lastCall.right, lastCall.seed], ['script', MYSCRIPT, { kind: 'base', id: 2 }, 5], '自分のスクリプトは左・相手は基本の 2 番目で API へ');
		eq(await pl.locator('#lab-more').evaluate(function (el) { return el.open; }), false, '要約・出来事・行動ログ・数字は折りたたみ');
		await pl.click('#lab-more > summary');
		var lt = await pl.locator('#lab-text').innerText();
		eq(lt.indexOf('結果：自チーム') === 0, true, '日本語の要約（text）: ' + lt.slice(0, 40));
		var nums = await pl.locator('#lab-nums').innerText();
		eq(['得点', 'ボールを押していた割合', 'ボールを押した回数', '歩数'].every(function (w) { return nums.indexOf(w) >= 0; }), true, '主要な数字の表: ' + nums.replace(/\s+/g, ' '));
		eq((await pl.locator('#lab-json').textContent()).indexOf('"possessionPct"') >= 0, true, '数字のぜんぶ（JSON）');
		eq(await pl.evaluate(function () {
			var y = function (id) { return document.getElementById(id).getBoundingClientRect().top + window.scrollY; };
			return y('lab-headline') < y('replay') && y('replay') < y('lab-nums') && y('lab-nums') < y('lab-more');
		}), true, '結果の並び：点数 → 再生 → 主な数字 → 折りたたみ');
		var hlT = await pl.locator('#lab-headline').innerText(); eq(/^(勝ち|負け|引き分け)　自分（.+）\d+ - \d+ 相手（.+）・試合 [\d.]+ 秒$/.test(hlT), true, '点数の見出し: ' + hlT);
		eq(await pl.locator('#play').innerText(), '一時停止', '開始すると自動で再生');
		eq(await pl.locator('#name-0').innerText(), 'あか');
		var pxl = await pl.evaluate(function () {
			var c = document.getElementById('court'), d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data, n = 0, i;
			for (i = 0; i < d.length; i += 4) { if (d[i + 3] > 0) { n++; } }
			return n === c.width * c.height;
		});
		eq(pxl, true, '再生の絵が描かれている');
		await sleep(600);
		eq((await ui(pl)).t > 300, true, '再生が進む');
		await pl.evaluate(function () { window.sboSoccerSimUi.seekTo(30000); });
		eq(await pl.locator('#actlog li:not(.empty)').count() > 5, true, '行動ログが出る');
		eq(await pl.locator('#stats-table').count(), 1, '試合のあとの数字の表');
		await pl.evaluate(function () { window.scrollTo(0, 0); document.getElementById('lab-result').scrollIntoView(); });
		await shot(pl, '03-pc-lab-summary', strLabShotDir);
		await pl.evaluate(function () { document.getElementById('replay').scrollIntoView(); });
		await shot(pl, '04-pc-lab-replay', strLabShotDir);
		/* 再生の絵の重ね順と部品：背景 ＜ 得点板・ボール・選手 ＜ 手前（ゴールの網）。得点板はキャラ画像でゴールの前後に番号が変わり、ボールは動く */
		await pl.evaluate(function () {
			window.__draws = [];
			var orig = CanvasRenderingContext2D.prototype.drawImage;
			CanvasRenderingContext2D.prototype.drawImage = function (img) {
				var a = Array.prototype.slice.call(arguments);
				if (img && img.src && this.canvas && this.canvas.id === 'court') { window.__draws.push([img.src.split('/').pop(), a[1], a[2]]); }
				return orig.apply(this, arguments);
			};
			window.__drawAt = function (t) { window.__draws = []; window.sboSoccerUi = window.sboSoccerSimUi; window.sboSoccerSimUi.seekTo(t); return window.__draws; };
		});
		var recL = await pl.evaluate(function () { var r = window.sboSoccerSimUi.state.rec; return { frames: r.frames, fm: r.frameMs }; });
		var iGoal = recL.frames.findIndex(function (fr) { return fr[3] !== recL.frames[0][3] || fr[4] !== recL.frames[0][4]; });
		var tBefore = (iGoal - 2) * recL.fm, tAfter = (iGoal + 1) * recL.fm;
		await pl.evaluate(function () { window.sboSoccerSimUi.play(false); });
		var dBefore = await pl.evaluate(function (t) { return window.__drawAt(t); }, tBefore);
		var dAfter = await pl.evaluate(function (t) { return window.__drawAt(t); }, tAfter);
		var names = dAfter.map(function (d) { return d[0]; }).filter(function (n) { return n !== 'soccer-sim-balloons.png'; });		/* 吹き出しの絵は網より上（ゲームと同じく選手・網の上に描く） */
		eq([names[0], names[names.length - 1]], ['soccer-sim-court.png', 'soccer-sim-court-front.png'], '重ね順：背景が最初・ゴールの網（手前）が最後（選手・ボールの上）');
		eq(names.indexOf('soccer-sim-objs.png') > 0 && names.lastIndexOf('soccer-sim-chars.png') < names.length - 1, true, '得点板・ボール・選手は背景と手前の間');
		function boards(d) { return d.filter(function (x) { return x[0] === 'soccer-sim-objs.png' && x[2] === 32; }).map(function (x) { return x[1] / 32; }); }
		var fB = recL.frames[Math.floor(tBefore / recL.fm)], fA = recL.frames[Math.floor(tAfter / recL.fm)];
		eq(boards(dBefore), [fB[3], fB[4]], 'ゴール前の得点板はキャラ画像の番号のコマ');
		eq(boards(dAfter), [fA[3], fA[4]], 'ゴールのあとは得点板の番号が変わる');
		eq(boards(dBefore).join() !== boards(dAfter).join(), true, 'ゴールの前後で得点板が変わる');
		eq(dAfter.filter(function (x) { return x[0] === 'soccer-sim-objs.png' && x[2] === 0; }).length, 1, 'ボールもキャラ画像');
		/* ボールが動く：ボールの位置が変わる 2 つの時刻で、ボールの絵を描く位置が変わる */
		var iMove = recL.frames.findIndex(function (fr, i) { return i > 0 && (fr[5] !== recL.frames[i - 1][5] || fr[6] !== recL.frames[i - 1][6]); });
		var bpos = await pl.evaluate(function (a) {
			var out = [];
			var orig = CanvasRenderingContext2D.prototype.drawImage;
			CanvasRenderingContext2D.prototype.drawImage = function (img) {
				if (img && img.src && /objs/.test(img.src) && arguments[2] === 0 && this.canvas.id === 'court') { out.push([arguments[5], arguments[6]]); }
				return orig.apply(this, arguments);
			};
			window.sboSoccerSimUi.seekTo(a[0]);
			window.sboSoccerSimUi.seekTo(a[1]);
			CanvasRenderingContext2D.prototype.drawImage = orig;
			return out;
		}, [(iMove - 1) * recL.fm, (iMove + 1) * recL.fm]);
		eq(bpos.length, 2, 'ボールの絵を 2 回描いた');
		eq(bpos[0].join() !== bpos[1].join(), true, 'ボールが動くと絵の位置も動く: ' + JSON.stringify(bpos));
		/* 吹き出し：笛・喜び・悲しみは、ゲームの吹き出しの絵（soccer-sim-balloons.png）を選手の頭の上に描く（番号 19＝絵 47・25＝絵 24・26＝絵 25。絵は 32×32 ドット・8 コマ幅）。出す時間は「待ち×100ms」の合計 */
		var balloonAt = function (t) {
			return pl.evaluate(function (tt) {
				var out = [], orig = CanvasRenderingContext2D.prototype.drawImage;
				CanvasRenderingContext2D.prototype.drawImage = function (img) {
					if (img && img.src && /balloons/.test(img.src) && this.canvas.id === 'court') { out.push(Array.prototype.slice.call(arguments, 1)); }
					return orig.apply(this, arguments);
				};
				window.sboSoccerSimUi.seekTo(tt);
				CanvasRenderingContext2D.prototype.drawImage = orig;
				return { out: out, cs: window.sboSoccerSimUi.state.cs };
			}, t);
		};
		var evL = await pl.evaluate(function () { return window.sboSoccerSimUi.state.allEvents; });
		var evW = evL.filter(function (e) { return e.kind === 'whistle'; })[0], evC = evL.filter(function (e) { return e.kind === 'cheer'; })[0], evS = evL.filter(function (e) { return e.kind === 'sad'; })[0], evD = evL.filter(function (e) { return e.kind === 'dots'; })[0];
		var bW = await balloonAt(evW.t + 200);
		eq(bW.out.length >= 1 && bW.out[0].slice(0, 4).join() === [7 * 32, 5 * 32, 32, 32].join() && bW.out[0][6] === bW.cs, true, '笛は絵 47（番号 19）を選手の大きさで描く: ' + JSON.stringify(bW.out));
		eq((await balloonAt(evW.t + 1400)).out.length >= 1, true, '笛の吹き出しは 1.5 秒（待ち 15×100ms）出る');
		eq((await balloonAt(evW.t + 1600)).out.some(function (a) { return a[0] === 7 * 32 && a[1] === 5 * 32; }), false, '1.5 秒を過ぎると笛の吹き出しは消える');
		var bC = await balloonAt(evC.t + 200);
		eq(bC.out.some(function (a) { return a[0] === 0 && a[1] === 3 * 32; }) && bC.out.some(function (a) { return a[0] === 32 && a[1] === 3 * 32; }), true, '喜び（25＝絵 24）と悲しみ（26＝絵 25）の吹き出し: ' + JSON.stringify(bC.out));
		eq((await balloonAt(evD.t + 1500)).out.some(function (a) { return a[0] === 6 * 32 && a[1] === 0; }), true, '「...」（75）は 3 コマ（絵 5・6・7）が 1 秒ずつ変わる（1.5 秒目は 2 コマ目＝絵 6）');
		/* 位置：選手のマスの上端から 1.25 マス上 */
		var posW = await pl.evaluate(function (t) {
			var u = window.sboSoccerSimUi, S = u.state, out = [], orig = CanvasRenderingContext2D.prototype.drawImage;
			CanvasRenderingContext2D.prototype.drawImage = function (img) {
				var a = Array.prototype.slice.call(arguments, 1);
				if (img && img.src && /chars/.test(img.src) && this.canvas.id === 'court') { out.push(['c', a[4], a[5]]); }
				if (img && img.src && /balloons/.test(img.src) && this.canvas.id === 'court') { out.push(['b', a[4], a[5]]); }
				return orig.apply(this, arguments);
			};
			u.seekTo(t);
			CanvasRenderingContext2D.prototype.drawImage = orig;
			return { out: out, cs: S.cs };
		}, evW.t + 200);
		var wb = posW.out.filter(function (x) { return x[0] === 'b'; })[0];
		eq(posW.out.some(function (x) { return x[0] === 'c' && Math.abs(x[1] - wb[1]) < 1 && Math.abs((x[2] - wb[2]) - 1.25 * posW.cs) < 1; }), true, '吹き出しは選手の真上（駒の上端から 1.25 マス上）: ' + JSON.stringify(posW));
		/* 絵・番号が使えない時は、今までの白い箱に文字へ戻る */
		var fb = await pl.evaluate(function (t) {
			var u = window.sboSoccerSimUi, saved = window.SBO_SOCCER_BALLOONS, rects = 0, orig = CanvasRenderingContext2D.prototype.rect, nb = 0, od = CanvasRenderingContext2D.prototype.drawImage;
			window.SBO_SOCCER_BALLOONS = { cell: 32, cols: 8, frames: {} };
			CanvasRenderingContext2D.prototype.rect = function () { rects++; return orig.apply(this, arguments); };
			CanvasRenderingContext2D.prototype.drawImage = function (img) { if (img && img.src && /balloons/.test(img.src)) { nb++; } return od.apply(this, arguments); };
			u.seekTo(t);
			CanvasRenderingContext2D.prototype.rect = orig;
			CanvasRenderingContext2D.prototype.drawImage = od;
			window.SBO_SOCCER_BALLOONS = saved;
			return { rects: rects, nb: nb };
		}, evW.t + 200);
		eq([fb.rects >= 1, fb.nb], [true, 0], '吹き出しの表が無い番号は、白い箱の吹き出しに戻る');
		await pl.evaluate(function (t) { window.sboSoccerSimUi.seekTo(t); document.getElementById('replay').scrollIntoView(); }, tBefore);
		await shot(pl, '12-pc-lab-before-goal', strLabShotDir);
		await pl.evaluate(function (t) { window.sboSoccerSimUi.seekTo(t); }, tAfter);
		await shot(pl, '13-pc-lab-after-goal', strLabShotDir);
		/* 左右を入れ替える（自分の側＝右）→ 右に自分のスクリプトが渡る */
		await pl.click('#lab-adv > summary');
		await pl.selectOption('#lab-side', 'right');
		await pl.click('#start');
		await pl.waitForFunction(function () { return document.getElementById('start').disabled === false; });
		lastCall = aSimCalls[aSimCalls.length - 1];
		eq([lastCall.right.kind, lastCall.right.script, lastCall.left], ['script', MYSCRIPT, { kind: 'base', id: 2 }], '自分の側を右にすると、右に自分のスクリプト');
		await pl.selectOption('#lab-side', 'left');
		/* 相手をスクリプトにする */
		await pl.selectOption('#kind-1', 'script');
		await pl.fill('#script-1', '役割 x y z\n');
		await pl.click('#start');
		await pl.waitForFunction(function () { return document.getElementById('start').disabled === false; });
		lastCall = aSimCalls[aSimCalls.length - 1];
		eq([lastCall.right.kind, lastCall.right.script], ['script', '役割 x y z\n'], '相手にスクリプトを貼れる');
		await pl.selectOption('#kind-1', 'base');

		/* 書き間違いのスクリプトで試合：行表示（自分の作戦） */
		await pl.fill('#lab-script', '作戦 ためし場\n役割 a b c\nルール ここがだめ\n');
		await pl.click('#start');
		await pl.waitForSelector('#script-err');
		var le = await pl.locator('#msg').innerText();
		eq(['自分の作戦：3行目 5文字目', 'テストの理由', '直し方：テストのヒント', 'ルール ここがだめ'].every(function (w) { return le.indexOf(w) >= 0; }), true, '試合の書き間違い表示: ' + le.replace(/\s+/g, ' '));
		eq(await pl.locator('#replay.on').count(), 0, '失敗すると前の再生は片づく');
		await pl.fill('#lab-script', MYSCRIPT);

		/* 混み合い（503 busy）：目安を出して自動でやり直す */
		var nRoute = 0;
		await pl.route('**/api/soccer/lab/run', function (route) {
			nRoute++;
			if (nRoute === 1) {
				route.fulfill({ status: 503, contentType: 'application/json', body: JSON.stringify({ error: 'busy', message: 'いま試し場が混み合っています', retryAfterSec: 2 }) });
			} else {
				route.continue();
			}
		});
		var nCalls0 = aSimCalls.length;
		await pl.click('#start');
		await pl.waitForSelector('#lab-busy');
		var bt = await pl.locator('#lab-busy-text').innerText();
		eq(bt.indexOf('混み合っています') >= 0 && /あと約 [12] 秒/.test(bt), true, '待ち時間の目安: ' + bt);
		eq(await pl.locator('#lab-retry-now').isVisible(), true, '「今すぐやり直す」');
		await shot(pl, '05-pc-lab-busy', strLabShotDir);
		await pl.waitForSelector('#replay.on', { timeout: 15000 });
		eq([nRoute, aSimCalls.length - nCalls0], [2, 1], '自動でやり直して 2 回目で試合が走った');
		eq(await pl.locator('#lab-busy').count(), 0, '成功したら混み合いの表示は消える');
		/* 今すぐやり直す・やめる */
		nRoute = 0;
		await pl.unroute('**/api/soccer/lab/run');
		await pl.route('**/api/soccer/lab/run', function (route) {
			nRoute++;
			if (nRoute === 1) {
				route.fulfill({ status: 503, contentType: 'application/json', body: JSON.stringify({ error: 'busy', retryAfterSec: 60 }) });
			} else {
				route.continue();
			}
		});
		await pl.click('#start');
		await pl.waitForSelector('#lab-busy');
		eq(/あと約 (59|60) 秒/.test(await pl.locator('#lab-busy-text').innerText()), true, '60 秒の目安');
		await pl.click('#lab-retry-now');
		await pl.waitForFunction(function () { return window.sboSoccerSimUi.state.rec && !document.getElementById('lab-busy'); });
		eq(nRoute, 2, '「今すぐやり直す」で 2 回目を送る');
		nRoute = 0;
		await pl.unroute('**/api/soccer/lab/run');
		await pl.route('**/api/soccer/lab/run', function (route) {
			route.fulfill({ status: 503, contentType: 'application/json', body: JSON.stringify({ error: 'busy', retryAfterSec: 60 }) });
		});
		await pl.click('#start');
		await pl.waitForSelector('#lab-busy');
		await pl.click('#lab-retry-stop');
		eq(await pl.locator('#lab-busy').count(), 0, '「やめる」で自動やり直しを止める');
		eq(await pl.locator('#start').isDisabled(), false);
		/* 429：理由と待ち時間。自動ではやり直さず、その間は開始ボタンを止める */
		await pl.unroute('**/api/soccer/lab/run');
		var n429 = 0;
		await pl.route('**/api/soccer/lab/run', function (route) {
			n429++;
			route.fulfill({ status: 429, contentType: 'application/json', body: JSON.stringify({ error: 'too_many_requests', message: '試せるのは 1 分に 6 回までです。2 秒ほど待ってください', retryAfterSec: 2 }) });
		});
		await pl.click('#start');
		await pl.waitForSelector('#msg .msg.ng');
		var m429 = await pl.locator('#msg').innerText();
		eq(m429.indexOf('1 分に 6 回までです') >= 0 && m429.indexOf('接続元') >= 0, true, '429 の案内: ' + m429.replace(/\s+/g, ' '));
		eq(await pl.locator('#start').isDisabled(), true, '待ち時間の間は開始ボタンを止める');
		eq(/あと [12] 秒/.test(await pl.locator('#start').innerText()), true, '残り秒数: ' + await pl.locator('#start').innerText());
		await shot(pl, '06-pc-lab-429', strLabShotDir);
		await pl.waitForFunction(function () { return !document.getElementById('start').disabled; }, null, { timeout: 8000 });
		eq([n429, await pl.locator('#start').innerText()], [1, '試合を始める'], '自動ではやり直さない・待てばまた押せる');
		await pl.unroute('**/api/soccer/lab/run');

		/* 書きかけの控えと復元（localStorage） */
		await pl.fill('#lab-script', '役割 控え1 控え2 控え3\n');
		await pl.selectOption('#kind-1', 'script');
		await pl.fill('#script-1', '役割 相手1 相手2 相手3\n');
		await pl.selectOption('#lab-side', 'right');
		await pl.fill('#seed', '77');
		await sleep(700);
		var stored = await pl.evaluate(function () { return JSON.parse(localStorage.getItem('sbo_soccer_lab_draft')); });
		eq([stored.script, stored.kind, stored.oscript, stored.side, stored.seed], ['役割 控え1 控え2 控え3\n', 'script', '役割 相手1 相手2 相手3\n', 'right', '77'], '書きかけを自動で控える');
		await pl.reload();
		await pl.waitForSelector('#lab-base option', { state: 'attached' });
		await pl.waitForFunction(function () { return document.getElementById('lab-draft-note').textContent.indexOf('前回の書きかけ') >= 0; });
		eq([await pl.inputValue('#lab-script'), await pl.inputValue('#kind-1'), await pl.inputValue('#script-1'), await pl.inputValue('#lab-side'), await pl.inputValue('#seed')], ['役割 控え1 控え2 控え3\n', 'script', '役割 相手1 相手2 相手3\n', 'right', '77'], '開き直すと書きかけが戻る');

		/* 登録ページから渡された作戦（sessionStorage）。前の書きかけは「戻す」で取り戻せる */
		await pl.evaluate(function () { sessionStorage.setItem('sbo_soccer_lab_prefill', JSON.stringify({ script: '役割 渡1 渡2 渡3\n', name: 'ほし', at: Date.now() })); });
		await pl.reload();
		await pl.waitForFunction(function () { return document.getElementById('lab-script').value.indexOf('役割 渡1') === 0; });
		eq((await pl.locator('#lab-draft-note').innerText()).indexOf('登録ページの指示書「ほし」') >= 0, true, '受け取った案内');
		eq(await pl.evaluate(function () { return [sessionStorage.getItem('sbo_soccer_lab_prefill'), localStorage.getItem('sbo_soccer_lab_prefill')]; }), [null, null], '受け取ったら渡しの控えは消える');
		eq(await pl.locator('#lab-restore').isVisible(), true, '前の書きかけに戻すボタン');
		await pl.click('#lab-restore');
		eq(await pl.inputValue('#lab-script'), '役割 控え1 控え2 控え3\n', '前の書きかけに戻せる');
		/* 別タブ（localStorage 経由）。2 分より古い渡しは使わない */
		await pl.evaluate(function () { localStorage.setItem('sbo_soccer_lab_prefill', JSON.stringify({ script: '古い渡し', at: Date.now() - 300000 })); });
		await pl.reload();
		await pl.waitForSelector('#lab-base option', { state: 'attached' });
		eq((await pl.inputValue('#lab-script')).indexOf('古い渡し'), -1, '古い渡しは使わない');
		await pl.evaluate(function () { localStorage.setItem('sbo_soccer_lab_prefill', JSON.stringify({ script: '役割 別タブ1 b c\n', at: Date.now() })); });
		await pl.reload();
		await pl.waitForFunction(function () { return document.getElementById('lab-script').value.indexOf('役割 別タブ1') === 0; });
		eq(await pl.evaluate(function () { return localStorage.getItem('sbo_soccer_lab_prefill'); }), null, 'localStorage 経由でも受け取れる');

		/* リファレンス・依頼文 */
		await pl.fill('#lab-script', '');
		await pl.click('#ref-panel > summary');
		await pl.locator('#ref-panel [data-sec=format] button', { hasText: /^役割 / }).first().click();
		eq((await pl.inputValue('#lab-script')).indexOf('役割') >= 0, true, 'リファレンスの項目を押すと編集欄に入る');
		await pl.click('#lab-ai-fold > summary');
		eq(await pl.locator('#ai-copy').innerText(), 'AIに頼む用の文章をコピー', '依頼文のコピー');
		await pl.click('#ai-insert');
		eq((await pl.inputValue('#ai-prompt')).indexOf('【元のスクリプト】（改善したい時はここに貼る。新しく作る時は「なし」のままで。「なし」でなければ、これを出発点に【作りたい動き】のとおり直してください）\n役割') >= 0, true, '編集欄のスクリプトを依頼文の【元のスクリプト】に入れられる');
		eq((await pl.locator('#ai-box').innerText()).indexOf('「書き間違いチェック」') >= 0, true, '案内文のボタン名は試し場のもの');
		/* ④ 次にやること：AIに改善を頼む（スクリプト＋結果の要約をまとめてコピー）・登録ページに保存する（登録ページへ渡す）・直してもう一度 */
		await pl.fill('#lab-script', MYSCRIPT);
		await pl.click('#lab-ai-ask');
		await pl.waitForFunction(function () { return document.getElementById('lab-next-status').textContent.indexOf('コピーしました') >= 0; });
		eq((await pl.inputValue('#ai-prompt')).indexOf('【試した結果】') < 0, true, '試合の前でも頼める（結果の要約は付かない）');
		await pl.click('#start');
		await pl.waitForSelector('#replay.on');
		await pl.click('#lab-ai-ask');
		await pl.waitForFunction(function () { return document.getElementById('lab-next-status').textContent.indexOf('コピーしました') >= 0; });
		var asked = await pl.evaluate(function () { return navigator.clipboard.readText(); });
		eq(asked.indexOf('作戦 ためし場\n役割 a b c') > 0 && asked.indexOf('【試した結果】\n結果：自チーム') > 0, true, 'AIに改善を頼む：スクリプトと結果の要約が入る');
		await pl.click('#lab-ai-ask');
		eq((await pl.inputValue('#ai-prompt')).split('【試した結果】').length, 2, '何度押しても結果は 1 回だけ');
		await pl.evaluate(function () { window.scrollTo(0, document.body.scrollHeight); });
		await pl.click('#lab-again');
		eq(await pl.evaluate(function () { var r = document.getElementById('lab-mine').getBoundingClientRect(); return [document.activeElement.id, r.top < 120 && r.top > -10]; }), ['lab-script', true], '作戦を直してもう一度：編集欄へ戻ってフォーカス');
		await pl.fill('#lab-script', '');
		await pl.click('#lab-save');
		eq((await pl.locator('#lab-next-status').innerText()).indexOf('空です') >= 0, true, '空のままでは保存へ進まない');
		await pl.fill('#lab-script', MYSCRIPT);
		await pl.click('#lab-save');
		await pl.waitForURL('**/soccer-sheet.html');
		var pf = await pl.evaluate(function () { return [JSON.parse(sessionStorage.getItem('sbo_soccer_sheet_prefill')), JSON.parse(localStorage.getItem('sbo_soccer_sheet_prefill'))]; });
		eq([pf[0].script, pf[0].name, pf[1].script], [MYSCRIPT, 'ためし場', MYSCRIPT], '登録ページへスクリプトと名前を渡す（sessionStorage と localStorage）');
		await pl.goBack();
		await pl.waitForSelector('#lab-base option', { state: 'attached' });
		await pl.evaluate(function () { document.getElementById('ref-panel').scrollIntoView(); });
		await shot(pl, '07-pc-lab-reference', strLabShotDir);
		eq(errL, [], 'ページのエラーなし（試し場 PC）');
		await ctxL.close();

		/* localStorage が使えない（読み書きで例外）でも動く */
		var ctxS = await browser.newContext({ viewport: { width: 1100, height: 900 }, deviceScaleFactor: 1 });
		await ctxS.addInitScript(function () {
			Object.defineProperty(window, 'localStorage', { get: function () { throw new Error('blocked'); } });
		});
		var pS = await ctxS.newPage();
		var errS = [];
		pS.on('pageerror', function (e) { errS.push(String(e)); });
		await pS.goto(LAB);
		await pS.waitForSelector('#lab-base option', { state: 'attached' });
		await pS.fill('#lab-script', MYSCRIPT);
		await pS.click('#lab-check');
		await pS.waitForSelector('#lab-check-ok');
		await sleep(600);
		await pS.click('#start');
		await pS.waitForSelector('#replay.on');
		eq(errS, [], 'localStorage が使えなくてもエラーなく動く（書式チェック・試合・控えの失敗）');
		await ctxS.close();

		/* スマホ幅 */
		var ctxLM = await browser.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 1, isMobile: true, hasTouch: true });
		var plm = await ctxLM.newPage();
		var errLM = [];
		plm.on('pageerror', function (e) { errLM.push(String(e)); });
		await plm.goto(LAB);
		await plm.waitForSelector('#lab-base option', { state: 'attached' });
		var NOOVER = function () { return document.documentElement.scrollWidth <= window.innerWidth; };
		eq(await plm.evaluate(NOOVER), true, 'スマホ幅で横にはみ出さない（試し場の入口）');
		await shot(plm, '08-mobile-lab-top', strLabShotDir);
		await plm.click('#lab-load');
		await plm.waitForFunction(function () { return document.getElementById('lab-script').value !== ''; });
		await plm.click('#lab-check');
		await plm.waitForSelector('#lab-check-ok');
		await plm.fill('#lab-script', '作戦 ためし場\n役割 a b c\nルール ここがだめ\n');
		await plm.click('#lab-check');
		await plm.waitForSelector('#lab-check-err');
		eq(await plm.evaluate(NOOVER), true, 'スマホ幅で横にはみ出さない（エラー行）');
		await plm.evaluate(function () { document.getElementById('lab-check-msg').scrollIntoView(); });
		await shot(plm, '09-mobile-lab-check-error', strLabShotDir);
		await plm.fill('#lab-script', MYSCRIPT);
		await plm.click('#start');
		await plm.waitForSelector('#replay.on');
		await plm.click('#play');
		await plm.evaluate(function () { var r = document.getElementById('seek'); r.value = '70'; r.dispatchEvent(new Event('input', { bubbles: true })); document.getElementById('lab-result').scrollIntoView(); });
		eq(await plm.evaluate(NOOVER), true, 'スマホ幅で横にはみ出さない（結果サマリ）');
		await shot(plm, '10-mobile-lab-summary', strLabShotDir);
		await plm.evaluate(function () { document.getElementById('replay').scrollIntoView(); });
		var cwl = await plm.evaluate(function () { return document.getElementById('court').getBoundingClientRect().width; });
		eq(cwl > 300 && cwl <= 390, true, 'コートは画面の幅に収まる（' + cwl + 'px）');
		eq(await plm.evaluate(NOOVER), true, 'スマホ幅で横にはみ出さない（再生）');
		await shot(plm, '11-mobile-lab-replay', strLabShotDir);
		await plm.evaluate(function () { document.getElementById('ref-panel').scrollIntoView(); });
		await plm.click('#ref-panel > summary');
		eq(await plm.evaluate(NOOVER), true, 'スマホ幅で横にはみ出さない（リファレンス）');
		eq(errLM, [], 'ページのエラーなし（試し場 スマホ）');
		await ctxLM.close();

		/* PC の広い幅（1200px 以上）：左に編集欄と［試合を始める］（貼りつく）、右に結果・次にやること・リファレンス・AI。狭くなると縦並びに戻る */
		var ctxW = await browser.newContext({ viewport: { width: 1440, height: 900 }, deviceScaleFactor: 1, permissions: ['clipboard-read', 'clipboard-write'] });
		var pw2 = await ctxW.newPage();
		var errW = [];
		pw2.on('pageerror', function (e) { errW.push(String(e)); });
		await pw2.goto(LAB);
		await pw2.waitForSelector('#lab-base option', { state: 'attached' });
		var colX = function (id) { return pw2.evaluate(function (i) { var r = document.getElementById(i).getBoundingClientRect(); return [Math.round(r.left), Math.round(r.right), Math.round(r.top), Math.round(r.bottom)]; }, id); };
		var cs = await colX('lab-script'), cr = await colX('ref-panel');
		eq(cs[1] <= cr[0], true, '広い幅：編集欄は左・リファレンスは右: ' + JSON.stringify([cs, cr]));
		eq(await pw2.evaluate(function () { return ['lab-result', 'lab-next', 'lab-ref', 'lab-ai-fold'].map(function (i) { return document.getElementById(i).parentNode.id; }); }), ['lab-right', 'lab-right', 'lab-right', 'lab-right'], '結果・④・リファレンス・AI は右の列');
		var st = await colX('start');
		eq(st[3] <= 900 && st[2] >= 0, true, '［試合を始める］は最初の画面に見える: ' + JSON.stringify(st));
		await pw2.click('#lab-load');
		await pw2.waitForFunction(function () { return document.getElementById('lab-script').value !== ''; });
		await pw2.evaluate(function () { window.scrollTo(0, 0); });
		await pw2.click('#start');
		await pw2.waitForSelector('#replay.on');
		var cres = await colX('lab-result'), cscr = await colX('lab-script');
		eq(cscr[1] <= cres[0], true, '結果は右の列（編集欄と同時に見える）');
		await pw2.evaluate(function () { window.scrollTo(0, 400); });
		var st2 = await colX('start');
		eq(st2[3] <= 900 && st2[3] > 600, true, 'スクロールしても［試合を始める］は画面の下に貼りつく: ' + JSON.stringify(st2));
		await shot(pw2, '14-pc-wide-two-columns', strLabShotDir);
		await pw2.setViewportSize({ width: 1000, height: 900 });
		await pw2.waitForFunction(function () { return document.getElementById('lab-result').parentNode.id !== 'lab-right'; });
		eq(await pw2.evaluate(function () {
			var y = function (id) { return document.getElementById(id).getBoundingClientRect().top + window.scrollY; };
			return y('lab-mine') < y('lab-play') && y('lab-play') < y('lab-result') && y('lab-result') < y('lab-next') && document.getElementById('ref-panel').closest('#lab-mine') !== null;
		}), true, '狭くなると ①→②→③→④ の縦並びに戻る（リファレンスは①の中）');
		eq(errW, [], 'ページのエラーなし（試し場 PC 広い幅）');
		await ctxW.close();
	} finally {
		await browser.close();
		server.close();
	}
	console.log = log;
	console.log('全部 OK（' + nOk + ' 件の確認・写真 ' + nShot + ' 枚 → ' + strShotDir + '）');
	fs.rmSync(strDir, { recursive: true, force: true });
});
