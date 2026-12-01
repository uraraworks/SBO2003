/* サッカーの試せるページ（web/account/soccer-sim.html・soccer-sim.js）の画面テスト
 *   実行: node tests/server/test_soccer_sim_ui.js    （「全部 OK」と出れば成功。playwright と Chromium が要る）
 *   本物の API（server/node/sbosvr_soccer_sheet.js の /api/soccer/sim/*）を、ログインと C 側の代わりの部品をつけて動かし、
 *   ページを実際のブラウザで開いて、開始 → 再生 → 一時停止 → 倍速の切り替え → シークバー → 出来事から飛ぶ、
 *   スクリプトの書き間違いの行つき表示、右を左と同じにして試す、1 分 5 回の制限の表示、
 *   指示書の画面との行き来（一覧の「試す」・編集画面の「この指示書で試す」・「編集にもどる」で編集の続き・ポップアップの閉じる）を確かめる。
 *   試合の記録は tests/server/fixtures/soccer-sim-record.json（本物の試合（C 側の SoccerSimRun）の記録。作り直し方は tests/server/README.md）を
 *   C 側の代わりの部品が返す。本物の試合を進める部分は tests/server/test_main.cpp の "sim" の行が確かめる。
 *   画面の写真は SHOT_DIR（既定 /mnt/project-files/_work/sbo2003-soccer-sim/）に PC 幅・スマホ幅で置く（deviceScaleFactor 1）。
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
try { fs.mkdirSync(strShotDir, { recursive: true }); } catch (e) { /* 無ければ写真は撮らない */ }
var REC = JSON.parse(fs.readFileSync(path.join(__dirname, 'fixtures', 'soccer-sim-record.json'), 'utf8'));

/* ---- ログインの代わり ---- */
var TOK_A = 'a'.repeat(64), TOK_B = 'b'.repeat(64), TOK_C = 'c'.repeat(64);
var TOKENS = {};
TOKENS[TOK_A] = { account: 'acc-a', name: 'char-a' };
TOKENS[TOK_B] = { account: 'acc-b', name: 'char-b' };
TOKENS[TOK_C] = { account: 'acc-c', name: 'char-c' };		/* 1 分 5 回の数えは人ごとなので、指示書の画面との行き来は別の人（C）で */
Module['sboAccount'] = {
	tokenInfo: function (t) { return TOKENS[t] || null; },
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
	if (url === '/soccer-sim') { url = '/soccer-sim.html'; }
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
	var nShot = 0;
	async function shot(page, name) {
		nShot++;
		await page.screenshot({ path: path.join(strShotDir, name + '.png'), fullPage: false });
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
		/* Canvas に絵が出ている（床・選手の色） */
		var px = await page.evaluate(function () {
			var c = document.getElementById('court'), d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data, n = 0, red = 0, blue = 0, i;
			for (i = 0; i < d.length; i += 4) {
				if (d[i + 3] > 0) { n++; }
				if (d[i] > 200 && d[i + 1] < 110 && d[i + 2] < 110) { red++; }
				if (d[i + 2] > 230 && d[i] < 100) { blue++; }
			}
			return { w: c.width, h: c.height, n: n, red: red, blue: blue };
		});
		eq(px.n, px.w * px.h, 'Canvas の全体が塗られている');
		eq(px.red > 50 && px.blue > 50, true, 'あか・あおの選手の色が出ている');
		/* 再生が進む */
		await sleep(700);
		var s1 = await ui(page);
		eq(s1.playing && s1.t > 300, true, '再生中は時間が進む（t=' + s1.t + '）');
		await shot(page, '02-pc-playing');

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
		await fr.locator('.card:has-text("ためし") >> text=試す').click();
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
		await fr.locator('.card:has-text("ためし") >> text=編集').click();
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
	} finally {
		await browser.close();
		server.close();
	}
	console.log = log;
	console.log('全部 OK（' + nOk + ' 件の確認・写真 ' + nShot + ' 枚 → ' + strShotDir + '）');
	fs.rmSync(strDir, { recursive: true, force: true });
});
