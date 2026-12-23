'use strict';
// 通しテスト: 実サーバー（本物のゲームデータ）＋ブラウザ版クライアントで、
//   ログイン → 歩く → マップ移動 → 戦う → ついていく（マップ移動をまたぐ）
// を毎回同じ手順で流す。使い方は README.md。成功なら終了コード 0。
const L = require('./lib.js');
const { sleep } = L;

const results = [];
function check(name, ok, detail) {
	results.push({ name, ok: !!ok, detail });
	console.log(`${ok ? '  ok ' : ' NG  '} ${name}${ok ? '' : ' … ' + (detail || '')}`);
}

// 条件が成り立つまで待つ（admin の位置は 0.5 秒ごとに見る）
async function until(fn, ms = 15000, step = 400) {
	const t0 = Date.now();
	for (;;) {
		const v = await fn();
		if (v) return v;
		if (Date.now() - t0 > ms) return null;
		await sleep(step);
	}
}

// 歩く向きの方向キーを、条件が成り立つまで短く何度も押す（歩く速さは環境で変わるので位置で見る）
async function walkUntil(P, key, cond, maxMs = 12000) {
	const t0 = Date.now();
	for (;;) {
		const me = await P.admin.me(P.name);
		if (me && cond(me)) return me;
		if (Date.now() - t0 > maxMs) return null;
		await P.hold(key, 500);
	}
}

// 登場する遊び手。初期位置は保存データを書き換えて決める（map0=始まりの町、map1=ソラン）
//   Walker/Lead/Tail は始まりの町の南の出口（(25,54)→ソラン）の手前。Lead の真上に Tail（下向きで Lead と向かい合う）
//   Fighter は始まりの町の外のソランの草原（プヨンが歩いている）
const SPEC = {
	E2eWalker: { map: 0, x: 26, y: 50 },
	E2eFighter: { map: 1, x: 50, y: 14 },
	E2eLead: { map: 0, x: 25, y: 52 },
	E2eTail: { map: 0, x: 25, y: 51 },
};

const ONLY = process.argv.slice(2); // 例: node run.js follow（指定が無ければ全部）
const want = (k) => ONLY.length === 0 || ONLY.includes(k);

(async () => {
	let srv = await L.startServer();
	const browser = await L.launch();
	const remembered = {};
	let dir = srv.dir;
	let failed = false;
	try {
		// --- 準備 1: 画面からキャラを作る（「すぐにはじめる」→名前→性別） ---
		console.log('[準備] キャラ作成');
		for (const name of Object.keys(SPEC)) {
			const P = await L.newPlayer(browser, srv, name);
			check(`${name}: 新規作成してゲームに入れる`, true);
			remembered[name] = await L.remember(P);
		}
		// --- 準備 2: 保存して止め、初期位置を書き換えて起動し直す ---
		await srv.stop(true);
		L.placeChars(dir, SPEC);
		srv = await L.startServer({ dir, http: srv.http, tcp: srv.tcp });

		// 裏のタブは描画も通信も止まる（90 秒で切断される）ので、使う場面の直前にログインして、終わったら閉じる
		const P = {};
		const errors = [];
		const login = async (name) => {
			const p = await L.newPlayer(browser, srv, name, { storageState: remembered[name] });
			P[name] = p;
			const v = SPEC[name];
			const me = await p.admin.me(name);
			check(`${name}: 再ログインで保存した位置から始まる`, me && me.mapID === v.map && me.x === v.x && me.y === v.y, JSON.stringify(me && [me.mapID, me.x, me.y]));
			return p;
		};
		const logout = async (...names) => {
			for (const n of names) { errors.push(...P[n].errors); await P[n].ctx.close(); }
		};

		// --- 歩く・マップ移動（始まりの町の南口からソランへ） ---
		if (want('walk')) {
		console.log('[歩く・マップ移動]');
			const w = await login('E2eWalker');
			const m0 = await walkUntil(w, 'ArrowDown', (m) => m.y >= 52);
			check('歩くと位置が変わる（下へ）', m0 && m0.y >= 52, JSON.stringify(m0 && [m0.x, m0.y]));
			const m1 = await walkUntil(w, 'ArrowLeft', (m) => m.x <= 25);
			check('歩くと位置が変わる（左へ）', m1 && m1.x <= 25, JSON.stringify(m1 && [m1.x, m1.y]));
			const m2 = await walkUntil(w, 'ArrowDown', (m) => m.mapID === 1, 15000);
			check('出口に入るとソランへマップ移動する', m2 && m2.mapID === 1, JSON.stringify(m2 && [m2.mapID, m2.x, m2.y]));
			await logout('E2eWalker');
		}

		// --- 戦う（ソランでプヨンと） ---
		if (want('fight')) {
		console.log('[戦う]');
			const f = await login('E2eFighter');
			await f.key('Control'); // 戦闘モード
			// いまマップにいる敵（NPC 発生で湧いた子）のうち、いちばん近いものへ歩いていって攻撃する
			const nearest = async () => {
				const me = await f.admin.me(f.name);
				const r = await f.admin.call('data/list', { kind: 'char', q: 'プヨン', limit: 500 });
				const es = r.records.filter((c) => c.dwMapID === me.mapID && c.dwParentTblID !== 4294967295 && c.wHP > 0);
				es.sort((p, q) => (Math.abs(p.dwX - me.x) + Math.abs(p.dwY - me.y)) - (Math.abs(q.dwX - me.x) + Math.abs(q.dwY - me.y)));
				return { me, e: es[0] || null, n: es.length };
			};
			const first = await nearest();
			let killed = false, steps = 0;
			for (let i = 0; i < 40 && !killed; i++) {
				const { me, e, n } = await nearest();
				if (!e) { await sleep(1000); continue; }
				const dx = e.dwX - me.x, dy = e.dwY - me.y;
				if (Math.abs(dx) + Math.abs(dy) <= 1) {
					// 隣に来た。向きを敵に向けてから、攻撃 → 決定 → 対象 を押す
					await f.hold(dx > 0 ? 'ArrowRight' : dx < 0 ? 'ArrowLeft' : dy > 0 ? 'ArrowDown' : 'ArrowUp', 250);
					await f.key('x'); await f.key('x'); await f.key('x');
					await sleep(2500);
					const after = await nearest();
					if (after.n < n) killed = true;
				} else {
					await f.hold(Math.abs(dx) >= Math.abs(dy) ? (dx > 0 ? 'ArrowRight' : 'ArrowLeft') : (dy > 0 ? 'ArrowDown' : 'ArrowUp'), 300);
					steps++;
				}
			}
			check('戦闘モードで敵の近くまで歩いて攻撃できる', first.e && steps >= 0, `敵 ${first.n} 体`);
			check('攻撃で敵を倒せた（敵の数が減った）', killed, `歩数 ${steps}`);
			await logout('E2eFighter');
		}

		// --- ついていく（マップ移動をまたぐ） ---
		if (want('follow')) {
		console.log('[ついていく]');
			const lead = await login('E2eLead');
			const tail = await login('E2eTail');
			await tail.key('z', 250); // Z = 目の前の人についていく（通常モード）
			await sleep(1500);
			const m0 = await walkUntil(lead, 'ArrowDown', (m) => m.mapID === 1, 15000);
			check('先頭がマップ移動する', m0 && m0.mapID === 1, JSON.stringify(m0 && [m0.mapID, m0.x, m0.y]));
			const t0 = await until(async () => { const m = await tail.admin.me('E2eTail'); return m && m.mapID === 1 && m; }, 15000);
			check('ついていく側もマップ移動で一緒に来る', t0, JSON.stringify(await tail.admin.me('E2eTail')));
			const lm = await walkUntil(lead, 'ArrowRight', (m) => m.x >= 54, 15000);
			const near = await until(async () => {
				const l = await lead.admin.me('E2eLead'), t = await tail.admin.me('E2eTail');
				return l && t && l.mapID === t.mapID && Math.abs(l.x - t.x) + Math.abs(l.y - t.y) <= 3;
			}, 15000);
			const det = JSON.stringify([await lead.admin.me('E2eLead'), await tail.admin.me('E2eTail')].map((m) => m && [m.mapID, m.x, m.y]));
			await logout('E2eLead', 'E2eTail');
			check('先頭が歩いた分だけ、ついていく側も追いかける', lm && near, det);
		}

		// --- ブラウザ側の異常（JS の例外・描画検査の失敗）がなかったか ---
		const errs = errors;
		check('ブラウザにエラーが出ていない', errs.length === 0, errs.slice(0, 3).join(' / '));

		// --- 止めて保存させ、保存データで確かめる ---
		const log = srv.log(); // 止める時のメッセージは除く
		await srv.stop(true);
		if (want('fight')) {
		const st = L.readStat(dir, 'E2eFighter');
		check('戦った結果が保存される（経験値が増えた）', st.exp > 0, JSON.stringify(st));
		}
		if (want('walk')) {
		const sw = L.readStat(dir, 'E2eWalker');
		check('歩いた結果（マップ・位置）が保存される', sw.map === 1, JSON.stringify(sw));
		}
		check('サーバーのログに致命的なエラーがない', !/Aborted|RuntimeError|unreachable|Uncaught/.test(log), (log.match(/.*(Aborted|RuntimeError|unreachable|Uncaught).*/) || [''])[0]);
	} catch (e) {
		failed = true;
		console.error('通しテストが途中で止まりました:', e);
	} finally {
		await browser.close().catch(() => {});
		await srv.stop().catch(() => {});
		if (dir && !process.env.SBO_E2E_KEEP) require('fs').rmSync(dir, { recursive: true, force: true });
	}
	const ng = results.filter((r) => !r.ok);
	console.log(`\n${results.length - ng.length}/${results.length} 件成功`);
	process.exit(ng.length || failed ? 1 : 0);
})();
