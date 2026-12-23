'use strict';
// 通しテスト（実サーバー＋ブラウザ版クライアント）の共通処理
//   ・サーバーを一時フォルダのデータ（本物のゲームデータのコピー）で起動する
//   ・Playwright で「すぐにはじめる」→キャラ作成→ゲームへ、までを自動で行う
//   ・位置・マップはブラウザの画面ではなく、管理者 API（/api/admin/online）で読む
const { spawn, execFileSync } = require('child_process');
const fs = require('fs');
const os = require('os');
const path = require('path');
const net = require('net');
const { chromium } = require('playwright');

const ROOT = path.resolve(__dirname, '../..');
const ADMIN_PASS = 'e2e-pass';

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function freePort() {
	return new Promise((resolve) => {
		const s = net.createServer();
		s.listen(0, '127.0.0.1', () => { const p = s.address().port; s.close(() => resolve(p)); });
	});
}

// 本物のデータ（SBO2003-private の Release/SBODATA）を探す
function findData() {
	try {
		return execFileSync(path.join(ROOT, 'tools/server/find-data.sh'), { encoding: 'utf8' }).trim();
	} catch (e) {
		return null;
	}
}

// サーバーを起動する。戻り値: { http, tcp, dir, stop(), log() }
async function startServer(opt = {}) {
	const jsPath = path.join(ROOT, 'out/server/SboSvr.js');
	if (!fs.existsSync(jsPath)) throw new Error(`${jsPath} がありません。先に tools/server/build.sh でビルドしてください`);
	let dir = opt.dir;
	const http = opt.http || await freePort();
	const tcp = opt.tcp || await freePort();
	if (!dir) {
		const src = opt.data || findData();
		if (!src) throw new Error('本物のデータが見つかりません（SBO2003-private を隣にクローンするか SBO2003_PRIVATE_DIR を設定）');
		dir = fs.mkdtempSync(path.join(process.env.TMPDIR || os.tmpdir(), 'sbo-e2e-'));
		fs.cpSync(src, path.join(dir, 'SBODATA'), { recursive: true });
		let ini = fs.readFileSync(path.join(ROOT, 'Release/sbosvr.ini'), 'utf8');
		ini = ini.replace(/^Password=\r?$/m, `Password=${ADMIN_PASS}`).replace(/^PortNo=.*$/m, `PortNo=${tcp}`);
		fs.writeFileSync(path.join(dir, 'SboSvr.ini'), ini);
	}
	let logText = '';
	const proc = spawn('node', [jsPath, '--headless', '--data', dir, '--http-port', String(http)], { stdio: ['ignore', 'pipe', 'pipe'] });
	proc.stdout.on('data', (d) => { logText += d; });
	proc.stderr.on('data', (d) => { logText += d; });
	const srv = {
		http, tcp, dir, url: `http://127.0.0.1:${http}/`,
		log: () => logText,
		async stop(keep) {
			// SIGINT で保存して終わるので、終わるのを待つ
			if (proc.exitCode === null) {
				const done = new Promise((r) => proc.once('exit', r));
				proc.kill('SIGINT');
				await Promise.race([done, sleep(10000)]);
				if (proc.exitCode === null) proc.kill('SIGKILL');
			}
			if (!keep && !process.env.SBO_E2E_KEEP) fs.rmSync(dir, { recursive: true, force: true });
		},
	};
	for (let i = 0; i < 120; i++) {
		try {
			const r = await fetch(`${srv.url}health`);
			if (r.ok) return srv;
		} catch (e) { /* まだ */ }
		if (proc.exitCode !== null) throw new Error('サーバーが終了しました:\n' + logText);
		await sleep(500);
	}
	throw new Error('サーバーが起動しませんでした:\n' + logText);
}

// 管理者 API（Cookie でログイン）
function adminApi(srv) {
	let cookie = null;
	async function call(p, body) {
		if (!cookie) {
			const l = await fetch(`${srv.url}api/admin/login`, {
				method: 'POST', headers: { 'content-type': 'application/json' },
				body: JSON.stringify({ account: 'administrator', password: ADMIN_PASS }),
			});
			const c = l.headers.get('set-cookie');
			if (!c) throw new Error('管理者ログインに失敗しました');
			cookie = c.split(';')[0];
		}
		const r = await fetch(`${srv.url}api/admin/${p}`, {
			method: 'POST', headers: { 'content-type': 'application/json', cookie }, body: JSON.stringify(body || {}),
		});
		return r.json();
	}
	return {
		call,
		async online() { return (await call('online')).players; },
		async me(name) { return (await this.online()).find((p) => p.name === name) || null; },
	};
}

async function launch() {
	return chromium.launch({ channel: process.env.PW_CHANNEL || undefined });
}

// ブラウザで 1 人ぶんの遊び手を作る。戻り値: ゲーム画面まで進んだ player
async function newPlayer(browser, srv, name, opt = {}) {
	const ctx = await browser.newContext({ viewport: { width: 1000, height: 800 }, storageState: opt.storageState });
	const page = await ctx.newPage();
	const errors = [];
	page.on('pageerror', (e) => errors.push(String(e)));
	page.on('console', (m) => { if (/\[verify\]/.test(m.text())) errors.push(m.text()); });
	await page.goto(srv.url);
	await page.waitForFunction(() => window.Module && Module._SboWebLoginState, null, { timeout: 60000 });
	const P = {
		name, page, ctx, errors,
		state: () => page.evaluate(() => Module._SboWebGetGameState()),
		async key(k, ms = 150) { await page.bringToFront(); await page.keyboard.down(k); await sleep(ms); await page.keyboard.up(k); await sleep(250); },
		// 押しっぱなしで歩く
		async hold(k, ms) { await page.bringToFront(); await page.keyboard.down(k); await sleep(ms); await page.keyboard.up(k); await sleep(300); },
		async type(s) { await page.keyboard.type(s, { delay: 60 }); await sleep(300); },
	};
	await page.mouse.click(500, 400);
	if (opt.storageState) {
		// 端末トークンが残っているので、Enter でタイトルを進めると自動でログインしてキャラ選択に着く
		const adm0 = adminApi(srv);
		for (let i = 0; i < 12; i++) {
			await P.key('Enter'); await sleep(2000);
			if (i >= 3) {
				await P.key('x'); await sleep(1500);
				if (await adm0.me(name)) { P.admin = adm0; await sleep(3500); return P; }
			}
		}
		throw new Error(`${name} がログインできませんでした`);
	}
	// ロゴ・タイトルは Enter で飛ばし、ログイン画面（入力待ち）になったら「すぐにはじめる」
	const t0 = Date.now();
	for (;;) {
		if (Date.now() - t0 > 60000) { await page.screenshot({ path: '/tmp/e2e/s/fail.png' }); throw new Error('ログイン画面になりません ls=' + await page.evaluate(() => [Module._SboWebGetGameState(), Module._SboWebLoginState()])); }
		if (await page.locator('#sbo-code-saved').isVisible()) break;
		const ls = await page.evaluate(() => Module._SboWebLoginState());
		if (ls === 1 && await page.locator('#sbo-quick-newstart').isVisible()) {
			await page.click('#sbo-quick-newstart', { force: true });
			await sleep(2500);
			continue;
		} else {
			await P.key('Enter');
		}
		await sleep(1500);
	}
	await page.evaluate(() => { const c = document.getElementById('sbo-code-saved'); if (c && !c.checked) c.click(); });
	await page.click('#sbo-code-close', { force: true });
	await sleep(3000);
	await page.mouse.click(500, 400);
	// キャラ選択：冒険の書をつくる→名前→性別→（作成待ち）→冒険をする
	await P.key('ArrowDown'); await P.key('x'); await sleep(800);
	await P.type(name); await P.key('Enter'); await sleep(1000);
	await P.key(opt.female ? 'ArrowDown' : 'x');
	if (opt.female) await P.key('x');
	await sleep(2500);
	await P.key('ArrowUp'); await P.key('x');
	// 管理者 API に載るまで待つ
	const adm = adminApi(srv);
	for (let i = 0; i < 40; i++) {
		const me = await adm.me(name);
		if (me) { P.admin = adm; await sleep(3500); return P; } // サーバーに載っても、画面の読み込み・暗転が終わるまで操作は効かない
		await sleep(500);
	}
	throw new Error(`${name} がゲームに入れませんでした`);
}

// ---------------------------------------------------------------------------
// キャラ情報（SboDataCharInfo.dat）の読み書き。サーバーを止めた後に使う。
//   形式: [列数 u32][キャラ数 u32] の後に (列名\0, 開始位置 u32) が列数ぶん、各列はキャラ数ぶんが並ぶ
// ---------------------------------------------------------------------------
function openChars(dir) {
	const file = path.join(dir, 'SBODATA', 'SboDataCharInfo.dat');
	const buf = fs.readFileSync(file);
	const ncol = buf.readUInt32LE(0), n = buf.readUInt32LE(4);
	const cols = {}; const order = [];
	let p = 8;
	for (let i = 0; i < ncol; i++) {
		const e = buf.indexOf(0, p);
		const nm = buf.toString('latin1', p, e);
		cols[nm] = buf.readUInt32LE(e + 1); order.push(nm); p = e + 5;
	}
	// 名前（szNameLen は 1 バイト×キャラ数、szName は NUL 終わりの文字列を並べたもの）
	const names = [];
	let q = cols.szName;
	for (let i = 0; i < n; i++) { const len = buf[cols.szNameLen + i]; names.push(buf.toString('utf8', q, q + len - 1)); q += len; }
	const get = (nm, i, size) => {
		const o = cols[nm] + i * size;
		return size === 1 ? buf[o] : size === 2 ? buf.readUInt16LE(o) : buf.readUInt32LE(o);
	};
	const set = (nm, i, size, v) => {
		const o = cols[nm] + i * size;
		if (size === 1) buf[o] = v; else if (size === 2) buf.writeUInt16LE(v, o); else buf.writeUInt32LE(v, o);
	};
	return {
		n, names, buf,
		index(name) { const i = names.lastIndexOf(name); if (i < 0) throw new Error(`キャラ ${name} が保存されていません`); return i; },
		stat(name) {
			const i = this.index(name);
			return {
				map: get('dwMapID', i, 4), x: get('dwX', i, 4), y: get('dwY', i, 4), level: get('byLevel', i, 1),
				hp: get('wHP', i, 2), maxHP: get('wMaxHP', i, 2), exp: get('dwExp', i, 4), gold: get('dwGold', i, 4),
			};
		},
		move(name, map, x, y) {
			const i = this.index(name);
			set('dwMapID', i, 4, map); set('dwX', i, 4, x); set('dwY', i, 4, y);
		},
		save() { fs.writeFileSync(file, buf); },
	};
}

// 保存済みデータからキャラの様子を読む（サーバーを止めた後）
function readStat(dir, name) { return openChars(dir).stat(name); }

// キャラの置き場所を書き換える（サーバーを止めた後）
function placeChars(dir, spec) {
	const c = openChars(dir);
	for (const [name, v] of Object.entries(spec)) c.move(name, v.map, v.x, v.y);
	c.save();
}

// 遊び手の記憶（端末トークン）を取り出す。サーバーを再起動した後の再ログインに使う
async function remember(P) {
	const st = await P.ctx.storageState();
	await P.ctx.close();
	return st;
}

module.exports = { remember, openChars, readStat, placeChars, ROOT, sleep, startServer, adminApi, launch, newPlayer, findData };
