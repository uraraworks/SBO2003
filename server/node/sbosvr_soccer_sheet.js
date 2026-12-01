/* ========================================================================= */
/* sbosvr_soccer_sheet.js													 */
/* サッカーのプレイヤーの指示書の保存と API（Emscripten の --pre-js で組み込む）		 */
/* ========================================================================= */
/*
 * 指示書 ＝ 作戦表（サブゲーム情報 byType 9 の detail.tactics の 1 件と同じ形式）＋メタ（持ち主のアカウント・名前・説明・公開の旗・作成と更新の日時）。
 * 基本の作戦（サブゲーム情報の tactics）とは別に、プレイヤーごとに MAX_PER_PLAYER 件まで持てる。
 * 試合では、受付に「<チーム名>指示書<指示書の名前>」と話すと、そのチームの作戦に切り替わる（docs/soccer.md の「プレイヤーの指示書」）。
 *
 * ・ログインが要る（端末トークンで本人確認。sbosvr_account.js。ご意見箱と同じ）
 * ・作戦表は登録・更新のたびに C 側（SboWebSoccerSheetCheck＝サブゲーム情報と同じ作戦表の検証）で必ず確かめ、
 *   だめなら理由つきで断る。通ったものは C 側が正規化した形（id=0・名前と説明はメタのもの）で保存する
 * ・1 件の大きさの上限は C 側の検証（SOCCERCFG_SHEET_JSON_MAX。サブゲーム情報の作戦 1 つ分の持ち分）
 * ・公開の旗が立っている指示書は、ほかのプレイヤーが一覧で見て、取って（写して）使える。
 *   公開の一覧にも取得にも、持ち主のアカウント名・キャラ名は出さない（見えるのは指示書の名前と説明だけ）
 * ・試合が参照するのは C 側の写し。登録・更新・削除のたびと、起動した後に、全部を SboWebSoccerSheetsLoad で渡す（再起動は要らない）
 * ・指示書は「作戦表の JSON を直接」か「スクリプト（日本語に近い簡易テキスト。docs/soccer-script.md）」で受け取る。
 *   スクリプトは C 側（SboWebSoccerScriptCompile）で作戦表に変換して、そのあと既存の作戦表の検証も必ず通す。
 *   スクリプトで保存した時は、元の文章を sheet.script に残し（直す時に戻る）、sheet.tactic は変換結果。
 *   作戦表の JSON で更新すると script は消える（作戦表と食い違わせない）。作戦表 → スクリプトの書き出しは export。
 *
 * 保存先は SBODATA/SboWebSoccerSheets.json。
 *
 * HTTP（すべて POST・JSON。sbosvr_net.js が /api/soccer/sheets/ をここへ回す。token は端末トークン）
 *   /api/soccer/sheets/mine         {token}                                       → {sheets:[{id,name,desc,public,createdAt,updatedAt}], max}
 *   /api/soccer/sheets/get          {token, id}                                   → {sheet:{…, tactic, script?}}（自分の指示書だけ。script はスクリプトで保存した時の元の文章）
 *   /api/soccer/sheets/create       {token, name, desc?, public?, tactic | script} → {ok, sheet}（script なら name・desc は省ける＝スクリプトの「作戦」「説明」の行を使う）
 *   /api/soccer/sheets/update       {token, id, name?, desc?, public?, tactic? | script?} → {ok, sheet}（書いた項目だけ変える）
 *   /api/soccer/sheets/check        {token, script, name?, desc?}                 → {ok, tactic, name, desc}（変換して確かめるだけ。保存しない）
 *   /api/soccer/sheets/export       {token, id? | tactic?, meta?}                 → {ok, script}（作戦表 → スクリプト。meta=false なら「作戦」「説明」「番号」の行を書かない）
 *   /api/soccer/sheets/delete       {token, id}                                   → {ok}
 *   /api/soccer/sheets/public/list  {token}                                       → {sheets:[{id,name,desc,updatedAt}]}（ほかの人の公開されたもの）
 *   /api/soccer/sheets/public/get   {token, id}                                   → {sheet:{id,name,desc,updatedAt,tactic}}
 *   /api/soccer/sim/options         {token}                                       → {bases:[{id,name,desc}], mine:[…], public:[…], rate:{count,sec}}（試せるページで選べる作戦。mine・public は {id,name,desc,updatedAt}）
 *   /api/soccer/sim/run             {token, left:{kind,…}, right:{kind,…}, seed?} → 試合の記録（docs/soccer.md「試せるページ」）。kind は base（id か name）・mine（自分の指示書 id）・public（公開された指示書 id）・script（script と name?＝保存前のスクリプトをそのまま試す）。
 *                                    left/right の代わりに leftScript / rightScript（文字列）でも書ける。1 アカウント 1 分に 5 回まで・同時に 1 試合（順番待ち 3 つまで。あふれたら busy）
 *   失敗は {error:<コード>, message:<理由>}：invalid_token(401) / not_found(404) / invalid(400。作戦表・スクリプトや名前の検証に通らない。message に理由。
 *     スクリプトの書き間違いは message が「3行目 5文字目：理由（ヒント）」で、line・col（0＝特定できない）・reason・hint も付く) /
 *     too_many_sheets(409。上限) / duplicate_name(409。同じ名前の自分の指示書がある) / too_many_requests(429。retryAfterSec が付く) / busy(503。試合の順番待ちがいっぱい) / not_ready(503) / method(405) / json(400)
 */
Module['sboSoccerSheet'] = (function () {
	var fs = require('fs');
	var path = require('path');
	var crypto = require('crypto');

	var MAX_PER_PLAYER = 10;			/* 1 人が持てる指示書の数 */
	var MAX_BODY = 64 * 1024;			/* 受け取る JSON の大きさ（作戦表 1 件は正規化で 8KB 以内。余裕を見て） */
	var WRITE_PER_HOUR = 60;			/* 同じアカウントの登録・更新・削除は 1 時間に 60 回まで */
	var CHECK_PER_HOUR = 600;			/* 同じアカウントのスクリプトの確かめ・書き出しは 1 時間に 600 回まで */
	var HOUR = 60 * 60 * 1000;
	var SIM_PER_WINDOW = 5;				/* 試せるページの試合は、同じアカウントは 1 分に 5 回まで */
	var SIM_WINDOW_MS = 60 * 1000;
	var SIM_WAIT_MAX = 3;				/* 順番待ちの数（走っている 1 つのほかに。これを超えたら busy） */
	var SYNC_MS = 2000;					/* 試合側へ渡せていない時に、やり直す間隔 */

	var store = null;
	var strStorePath = '';
	var bDirty = true;					/* 試合側（C）へ渡していない変更がある（起動した直後も渡す） */
	var limitWrite = null;
	var limitCheck = null;
	var timer = null;
	var mapSimHit = {};					/* アカウント → 直近 1 分の試合の開始時刻の並び（試せるページの回数の制限。端末トークン単位ではなくアカウント単位） */
	var aSimQueue = [];					/* 試せるページの順番待ち（走っているものも先頭に残す）。同時に走るのは先頭の 1 つだけ */
	var bSimRunning = false;

	function acc() {
		return Module['sboAccount'];
	}

	function log(msg) {
		console.log('[soccer-sheet] ' + msg);
	}

	/* ------------------------------------------------------------------ */
	/* 保存																	 */
	/* ------------------------------------------------------------------ */
	function load() {
		if (store) {
			return store;
		}
		strStorePath = path.resolve(FS.cwd(), 'SBODATA', 'SboWebSoccerSheets.json');
		try {
			store = JSON.parse(fs.readFileSync(strStorePath, 'utf8'));
		} catch (e) {
			store = null;
		}
		if (!store || typeof store !== 'object') {
			store = {};
		}
		store.version = 1;
		store.sheets = Array.isArray(store.sheets) ? store.sheets : [];
		return store;
	}

	/* 書きかけで落ちても壊れないよう、別名で書いてから置き換える。書けなかったら false */
	function save() {
		var tmp = strStorePath + '.tmp';
		try {
			fs.writeFileSync(tmp, JSON.stringify(store, null, '\t'));
			fs.renameSync(tmp, strStorePath);
			return true;
		} catch (e) {
			console.error('[soccer-sheet] 保存できません: ' + e.message);
			return false;
		}
	}

	function findIndex(id) {
		load();
		for (var i = 0; i < store.sheets.length; i++) {
			if (store.sheets[i].id === id) {
				return i;
			}
		}
		return -1;
	}

	function mineOf(strAcc) {
		load();
		return store.sheets.filter(function (s) { return s.owner === strAcc; });
	}

	/* ------------------------------------------------------------------ */
	/* C 側の呼び出し（検証と、試合へ渡す写し）										 */
	/* ------------------------------------------------------------------ */
	function callC(fn, args) {
		var aFree = [];
		var aArg = args.map(function (a) {
			var p = stringToNewUTF8(String(a == null ? '' : a));
			aFree.push(p);
			return p;
		});
		try {
			return JSON.parse(UTF8ToString(fn.apply(null, aArg)));
		} finally {
			aFree.forEach(function (p) { _free(p); });
		}
	}

	function cReady() {
		return typeof _SboWebSoccerSheetCheck === 'function' && typeof _SboWebSoccerSheetsLoad === 'function' &&
			typeof stringToNewUTF8 === 'function';
	}

	/* 作戦表を検証して、正規化した作戦表を返す。{ok:true, tactic} か {ok:false, error} */
	function checkTactic(strName, strDesc, tactic) {
		return callC(_SboWebSoccerSheetCheck, [strName, strDesc, JSON.stringify(tactic)]);
	}

	function cScriptReady() {
		return typeof _SboWebSoccerScriptCompile === 'function' && typeof _SboWebSoccerScriptExport === 'function' &&
			typeof stringToNewUTF8 === 'function';
	}

	/* スクリプトを作戦表に変換して検証する。{ok:true, tactic, name, desc} か {ok:false, error, line, col, reason, hint}。
	 * strName・strDesc が空ならスクリプトの「作戦」「説明」の行を使う */
	function compileScript(strName, strDesc, strScript) {
		return callC(_SboWebSoccerScriptCompile, [strScript, strName, strDesc]);
	}

	/* 作戦表（オブジェクト）をスクリプトに書き出す。{ok:true, script} か {ok:false, error} */
	function exportScript(tactic, bMeta) {
		var aFree = [], p = stringToNewUTF8(JSON.stringify(tactic));
		aFree.push(p);
		try {
			return JSON.parse(UTF8ToString(_SboWebSoccerScriptExport(p, bMeta ? 1 : 0)));
		} finally {
			aFree.forEach(function (q) { _free(q); });
		}
	}

	/* 登録の全部を試合側へ渡す。渡せたら true */
	function pushToGame() {
		if (!cReady()) {
			bDirty = true;
			return false;
		}
		load();
		var a = store.sheets.map(function (s) {
			return { id: s.id, owner: s.owner, name: s.name, public: !!s.public, tactic: s.tactic };
		});
		try {
			var r = callC(_SboWebSoccerSheetsLoad, [JSON.stringify(a)]);
			bDirty = !(r && r.ok);
			if (r && r.ok && r.count !== a.length) {
				log('試合側へ渡した ' + a.length + ' 件のうち、読めたのは ' + r.count + ' 件でした（検証の決まりが変わった指示書は使われません）');
			}
		} catch (e) {
			console.error('[soccer-sheet] 試合側へ渡せません: ' + (e && e.message || e));
			bDirty = true;
		}
		return !bDirty;
	}

	/* 起動した後、C 側が使えるようになったら 1 回渡す。渡せていない時はやり直す */
	function startSync() {
		if (timer) {
			return;
		}
		timer = setInterval(function () {
			/* データのフォルダへ移る前に読み込んで、空の登録を覚えてしまわないよう、SBODATA が見えてから */
			if (bDirty && cReady() && fs.existsSync(path.resolve(FS.cwd(), 'SBODATA'))) {
				pushToGame();
			}
		}, SYNC_MS);
		if (timer.unref) {
			timer.unref();
		}
	}

	/* ------------------------------------------------------------------ */
	/* HTTP の下請け															 */
	/* ------------------------------------------------------------------ */
	function reply(res, status, obj) {
		acc().reply(res, status, obj);
	}

	function fail(res, status, code, message, extra) {
		var o = { error: code };
		if (message) {
			o.message = message;
		}
		if (extra) {
			Object.keys(extra).forEach(function (k) { o[k] = extra[k]; });
		}
		reply(res, status, o);
	}

	/* スクリプトの変換・検証に通らなかった時の 400（message は「3行目 5文字目：理由（ヒント）」。行・桁・理由・ヒントも別に付ける） */
	function failScript(res, r) {
		fail(res, 400, 'invalid', r.error, { line: r.line | 0, col: r.col | 0, reason: r.reason || r.error, hint: r.hint || '' });
	}

	function readJson(req, cb) {
		var aBuf = [], nSize = 0, bOver = false;
		req.on('data', function (buf) {
			nSize += buf.length;
			if (nSize > MAX_BODY) {
				bOver = true;
				return;
			}
			aBuf.push(buf);
		});
		req.on('end', function () {
			if (bOver) {
				cb(null);
				return;
			}
			try {
				var obj = JSON.parse(Buffer.concat(aBuf).toString('utf8') || '{}');
				cb(obj && typeof obj === 'object' ? obj : null);
			} catch (e) {
				cb(null);
			}
		});
	}

	function str(v, nMax) {
		return String(v == null ? '' : v).slice(0, nMax || 64);
	}

	/* ------------------------------------------------------------------ */
	/* 見せ方（アカウント名・キャラ名は出さない）									 */
	/* ------------------------------------------------------------------ */
	function metaView(s) {
		return {
			id: s.id, name: s.name, desc: s.desc || '', public: !!s.public,
			createdAt: s.createdAt, updatedAt: s.updatedAt
		};
	}

	function fullView(s) {
		var o = metaView(s);
		o.tactic = s.tactic;
		if (typeof s.script === 'string') {
			o.script = s.script;
		}
		return o;
	}

	function publicView(s, bFull) {
		var o = { id: s.id, name: s.name, desc: s.desc || '', updatedAt: s.updatedAt };
		if (bFull) {
			o.tactic = s.tactic;
		}
		return o;
	}

	/* ------------------------------------------------------------------ */
	/* 作戦表の受け取り口（作戦表の JSON か、スクリプト）								 */
	/* ------------------------------------------------------------------ */
	/* 受け取った作戦表を検証して、保存する形にする。{ok:true, tactic, name, desc} か {ok:false, error} */
	function applyTacticSource(strName, strDesc, tactic) {
		if (!tactic || typeof tactic !== 'object' || Array.isArray(tactic)) {
			return { ok: false, error: 'tactic（作戦表）はオブジェクトで指定してください' };
		}
		var r = checkTactic(strName, strDesc, tactic);
		if (r && r.ok) {
			r.name = strName;
			r.desc = strDesc;
		}
		return r;
	}

	/* 受け取ったスクリプトを作戦表に変換して検証する。{ok:true, tactic, name, desc} か {ok:false, error, line, col, reason, hint} */
	function applyScriptSource(strName, strDesc, strScript) {
		if (typeof strScript !== 'string') {
			return { ok: false, error: 'script（スクリプト）は文字列で指定してください' };
		}
		if (strScript.indexOf('\u0000') >= 0) {
			return { ok: false, error: 'スクリプトに使えない文字（NUL）があります' };
		}
		return compileScript(strName, strDesc, strScript);
	}

	/* スクリプトと作戦表を一緒には受け取らない（どちらが元か分からなくなる） */
	function bothSources(body) {
		return body.script != null && body.tactic != null;
	}

	/* ------------------------------------------------------------------ */
	/* API																	 */
	/* ------------------------------------------------------------------ */
	function login(body, res) {
		var info = acc().tokenInfo(body.token);
		if (!info || !info.account) {
			fail(res, 401, 'invalid_token');
			return null;
		}
		return info;
	}

	function apiMine(body, req, res) {
		var info = login(body, res);
		if (!info) {
			return;
		}
		var a = mineOf(info.account).sort(function (x, y) { return y.updatedAt - x.updatedAt; });
		reply(res, 200, { sheets: a.map(metaView), max: MAX_PER_PLAYER });
	}

	function apiGet(body, req, res) {
		var info = login(body, res);
		if (!info) {
			return;
		}
		var i = findIndex(str(body.id, 32));
		if (i < 0 || store.sheets[i].owner !== info.account) {
			fail(res, 404, 'not_found');
			return;
		}
		reply(res, 200, { sheet: fullView(store.sheets[i]) });
	}

	/* 登録・更新・削除の前の共通（回数の制限） */
	function checkWriteLimit(info, res) {
		limitWrite = limitWrite || new (acc().Limiter)(WRITE_PER_HOUR, HOUR, HOUR);
		if (limitWrite.check(info.account) > 0) {
			fail(res, 429, 'too_many_requests');
			return false;
		}
		return true;
	}

	/* 保存して、試合側へ渡す */
	function commit(res) {
		if (!save()) {
			store = null;		/* 次に読み直す（メモリだけ変わった状態を残さない） */
			fail(res, 500, 'internal');
			return false;
		}
		bDirty = true;
		pushToGame();
		return true;
	}

	function apiCreate(body, req, res) {
		var info = login(body, res);
		if (!info || !checkWriteLimit(info, res)) {
			return;
		}
		if (!cReady()) {
			fail(res, 503, 'not_ready');
			return;
		}
		var a = mineOf(info.account);
		if (a.length >= MAX_PER_PLAYER) {
			fail(res, 409, 'too_many_sheets', '指示書は 1 人 ' + MAX_PER_PLAYER + ' 件までです。要らないものを消してください');
			return;
		}
		var bScript = body.script != null;
		if (bScript && !cScriptReady()) {
			fail(res, 503, 'not_ready');
			return;
		}
		if (bothSources(body)) {
			fail(res, 400, 'invalid', 'script（スクリプト）と tactic（作戦表）は、どちらか一方だけで指定してください');
			return;
		}
		if ((typeof body.name !== 'string' && !(bScript && body.name == null)) || (body.desc != null && typeof body.desc !== 'string')) {
			fail(res, 400, 'invalid', 'name と desc は文字列で指定してください');
			return;
		}
		var strDesc = body.desc || '';
		var r = bScript ? applyScriptSource(body.name || '', strDesc, body.script) : applyTacticSource(body.name, strDesc, body.tactic);
		if (!r.ok) {
			failScript(res, r);
			return;
		}
		if (a.some(function (s) { return s.name === r.name; })) {
			fail(res, 409, 'duplicate_name', '同じ名前の指示書があります。別の名前にしてください');
			return;
		}
		var now = Date.now();
		var s = {
			id: crypto.randomBytes(8).toString('hex'),
			owner: info.account,
			name: r.name,
			desc: r.desc,
			public: body.public === true,
			createdAt: now,
			updatedAt: now,
			tactic: r.tactic
		};
		if (bScript) {
			s.script = body.script;
		}
		store.sheets.push(s);
		if (!commit(res)) {
			return;
		}
		limitWrite.fail(info.account);
		log('作成: ' + s.id + '（' + (s.public ? '公開' : '非公開') + '）');
		reply(res, 200, { ok: true, sheet: fullView(s) });
	}

	function apiUpdate(body, req, res) {
		var info = login(body, res);
		if (!info || !checkWriteLimit(info, res)) {
			return;
		}
		if (!cReady()) {
			fail(res, 503, 'not_ready');
			return;
		}
		var i = findIndex(str(body.id, 32));
		if (i < 0 || store.sheets[i].owner !== info.account) {
			fail(res, 404, 'not_found');
			return;
		}
		var s = store.sheets[i];
		if ((body.name != null && typeof body.name !== 'string') || (body.desc != null && typeof body.desc !== 'string')) {
			fail(res, 400, 'invalid', 'name と desc は文字列で指定してください');
			return;
		}
		if (bothSources(body)) {
			fail(res, 400, 'invalid', 'script（スクリプト）と tactic（作戦表）は、どちらか一方だけで指定してください');
			return;
		}
		var strName = body.name != null ? body.name : s.name;
		var strDesc = body.desc != null ? body.desc : (s.desc || '');
		var bScript = body.script != null;
		if (bScript && !cScriptReady()) {
			fail(res, 503, 'not_ready');
			return;
		}
		var r = bScript ? applyScriptSource(strName, strDesc, body.script) : applyTacticSource(strName, strDesc, body.tactic != null ? body.tactic : s.tactic);
		if (!r.ok) {
			failScript(res, r);
			return;
		}
		if (mineOf(info.account).some(function (o) { return o !== s && o.name === r.name; })) {
			fail(res, 409, 'duplicate_name', '同じ名前の指示書があります。別の名前にしてください');
			return;
		}
		var before = JSON.stringify(s);
		s.name = r.name;
		s.desc = r.desc;
		if (body.public != null) {
			s.public = body.public === true;
		}
		s.tactic = r.tactic;
		if (bScript) {
			s.script = body.script;			/* スクリプトで直した：元の文章を残す */
		} else if (body.tactic != null) {
			delete s.script;				/* 作戦表を直接直した：古いスクリプトは作戦表と食い違うので捨てる */
		}
		s.updatedAt = Date.now();
		if (!commit(res)) {
			return;
		}
		limitWrite.fail(info.account);
		log('更新: ' + s.id + (before === JSON.stringify(s) ? '（変更なし）' : ''));
		reply(res, 200, { ok: true, sheet: fullView(s) });
	}

	function apiDelete(body, req, res) {
		var info = login(body, res);
		if (!info || !checkWriteLimit(info, res)) {
			return;
		}
		var i = findIndex(str(body.id, 32));
		if (i < 0 || store.sheets[i].owner !== info.account) {
			fail(res, 404, 'not_found');
			return;
		}
		var id = store.sheets[i].id;
		store.sheets.splice(i, 1);
		if (!commit(res)) {
			return;
		}
		limitWrite.fail(info.account);
		log('削除: ' + id);
		reply(res, 200, { ok: true });
	}

	/* スクリプトの確かめ・書き出しの共通（ログインと回数の制限。保存はしない） */
	function checkReady(body, res) {
		var info = login(body, res);
		if (!info) {
			return null;
		}
		limitCheck = limitCheck || new (acc().Limiter)(CHECK_PER_HOUR, HOUR, HOUR);
		if (limitCheck.check(info.account) > 0) {
			fail(res, 429, 'too_many_requests');
			return null;
		}
		if (!cReady() || !cScriptReady()) {
			fail(res, 503, 'not_ready');
			return null;
		}
		limitCheck.fail(info.account);
		return info;
	}

	/* スクリプトを作戦表に変換して確かめるだけ（保存しない）。名前・説明が空ならスクリプトの「作戦」「説明」の行 */
	function apiCheck(body, req, res) {
		if (!checkReady(body, res)) {
			return;
		}
		if ((body.name != null && typeof body.name !== 'string') || (body.desc != null && typeof body.desc !== 'string')) {
			fail(res, 400, 'invalid', 'name と desc は文字列で指定してください');
			return;
		}
		var r = applyScriptSource(body.name || '', body.desc || '', body.script);
		if (!r.ok) {
			failScript(res, r);
			return;
		}
		reply(res, 200, { ok: true, tactic: r.tactic, name: r.name, desc: r.desc });
	}

	/* 作戦表 → スクリプト。id（自分の指示書）か tactic（作戦表のオブジェクト）。meta=false なら名前・説明・番号の行を書かない */
	function apiExport(body, req, res) {
		var info = checkReady(body, res);
		if (!info) {
			return;
		}
		var tactic = body.tactic;
		if (tactic == null) {
			var i = findIndex(str(body.id, 32));
			if (i < 0 || store.sheets[i].owner !== info.account) {
				fail(res, 404, 'not_found');
				return;
			}
			tactic = store.sheets[i].tactic;
		}
		if (!tactic || typeof tactic !== 'object' || Array.isArray(tactic)) {
			fail(res, 400, 'invalid', 'tactic（作戦表）はオブジェクトで指定してください');
			return;
		}
		var r = exportScript(tactic, body.meta !== false);
		if (!r.ok) {
			fail(res, 400, 'invalid', r.error);
			return;
		}
		reply(res, 200, { ok: true, script: r.script });
	}

	function apiPublicList(body, req, res) {
		var info = login(body, res);
		if (!info) {
			return;
		}
		load();
		var a = store.sheets.filter(function (s) {
			return s.public && s.owner !== info.account;
		}).sort(function (x, y) { return y.updatedAt - x.updatedAt; });
		reply(res, 200, { sheets: a.map(function (s) { return publicView(s, false); }) });
	}

	function apiPublicGet(body, req, res) {
		var info = login(body, res);
		if (!info) {
			return;
		}
		var i = findIndex(str(body.id, 32));
		var s = i >= 0 ? store.sheets[i] : null;
		if (!s || !s.public || s.owner === info.account) {
			fail(res, 404, 'not_found');
			return;
		}
		reply(res, 200, { sheet: publicView(s, true) });
	}

	/* ------------------------------------------------------------------ */
	/* 試せるページ（シミュレーション）											 */
	/*   C 側（SboWebSoccerSimRun）が、本番とは別の作り物のコートで試合を最後まで進めて、記録を返す。						 */
	/*   Node と C は同じスレッドで 1 呼び出しは途切れないので、本番の試合の最中でも本番のゲームの 1 周期と混ざらない。			 */
	/*   長く止めないよう、同時に走るのは 1 試合だけ（順番待ちは setImmediate でつなぎ、ほかの通信も間に挟まる）。				 */
	/* ------------------------------------------------------------------ */
	function cSimReady() {
		return typeof _SboWebSoccerSimRun === 'function' && typeof _SboWebSoccerSimBases === 'function' &&
			typeof stringToNewUTF8 === 'function' && cScriptReady();
	}

	/* 1 分に 5 回まで。数えるのは受け付けた時（書き間違いで返った試合も 1 回）。超えたら待つ秒数を返す（0=通る） */
	function simRateCheck(strAcc, nNow) {
		var a = (mapSimHit[strAcc] || []).filter(function (t) { return nNow - t < SIM_WINDOW_MS; });
		var nWait = 0;
		if (a.length >= SIM_PER_WINDOW) {
			nWait = Math.max(1, Math.ceil((a[0] + SIM_WINDOW_MS - nNow) / 1000));
		} else {
			a.push(nNow);
		}
		if (a.length) {
			mapSimHit[strAcc] = a;
		} else {
			delete mapSimHit[strAcc];
		}
		return nWait;
	}

	/* 片側の指定を C へ渡す形（{kind:'base'|'tactic'|'script', …}）にする。だめなら {error:{status,code,message}} */
	function simSide(v, strAcc, strSide) {
		var strWord = strSide === 'left' ? '左' : '右';
		if (typeof v === 'string') {
			v = { kind: 'script', script: v };
		}
		if (!v || typeof v !== 'object' || Array.isArray(v)) {
			return { error: { status: 400, code: 'invalid', message: strWord + 'チームの作戦が指定されていません' } };
		}
		var kind = String(v.kind || '');
		if (kind === 'base') {
			var o = { kind: 'base' };
			if (typeof v.id === 'number' && isFinite(v.id)) {
				o.id = v.id;
			} else if (typeof v.name === 'string' && v.name) {
				o.name = v.name.slice(0, 64);
			} else {
				return { error: { status: 400, code: 'invalid', message: strWord + 'チームの基本の作戦は id か name で指定してください' } };
			}
			return { side: o };
		}
		if (kind === 'mine' || kind === 'public') {
			load();
			var i = findIndex(str(v.id, 32));
			var s = i >= 0 ? store.sheets[i] : null;
			var bOk = s && (kind === 'mine' ? s.owner === strAcc : (s.public && s.owner !== strAcc));
			if (!bOk) {
				return { error: { status: 404, code: 'not_found', message: strWord + 'チームの指示書が見つかりません' } };
			}
			return { side: { kind: 'tactic', tactic: s.tactic, name: s.name } };
		}
		if (kind === 'script') {
			if (typeof v.script !== 'string') {
				return { error: { status: 400, code: 'invalid', message: strWord + 'チームの script（スクリプト）は文字列で指定してください' } };
			}
			if (v.script.indexOf('\u0000') >= 0) {
				return { error: { status: 400, code: 'invalid', message: strWord + 'チームのスクリプトに使えない文字（NUL）があります' } };
			}
			return { side: { kind: 'script', script: v.script, name: typeof v.name === 'string' ? v.name.slice(0, 64) : '' } };
		}
		return { error: { status: 400, code: 'invalid', message: strWord + 'チームの kind は base・mine・public・script のどれかで指定してください' } };
	}

	/* 順番待ちを 1 つずつ進める（1 試合ごとに setImmediate を挟む） */
	function simPump() {
		if (bSimRunning || !aSimQueue.length) {
			return;
		}
		bSimRunning = true;
		var job = aSimQueue[0];
		setImmediate(function () {
			var r = null, strErr = '';
			try {
				r = callC(_SboWebSoccerSimRun, [JSON.stringify(job.req)]);
			} catch (e) {
				strErr = (e && e.stack) || String(e);
			}
			aSimQueue.shift();
			bSimRunning = false;
			job.done(r, strErr);
			simPump();
		});
	}

	function apiSimOptions(body, req, res) {
		var info = login(body, res);
		if (!info) {
			return;
		}
		if (!cSimReady()) {
			fail(res, 503, 'not_ready');
			return;
		}
		load();
		var bases = callC(_SboWebSoccerSimBases, []);
		var view = function (s) { return { id: s.id, name: s.name, desc: s.desc || '', updatedAt: s.updatedAt }; };
		var byNew = function (x, y) { return y.updatedAt - x.updatedAt; };
		reply(res, 200, {
			bases: Array.isArray(bases) ? bases : [],
			mine: mineOf(info.account).sort(byNew).map(view),
			public: store.sheets.filter(function (s) { return s.public && s.owner !== info.account; }).sort(byNew).map(view),
			rate: { count: SIM_PER_WINDOW, sec: SIM_WINDOW_MS / 1000 }
		});
	}

	function apiSimRun(body, req, res) {
		var info = login(body, res);
		if (!info) {
			return;
		}
		if (!cSimReady()) {
			fail(res, 503, 'not_ready');
			return;
		}
		var left = body.left != null ? body.left : (body.leftScript != null ? { kind: 'script', script: body.leftScript } : null);
		var right = body.right != null ? body.right : (body.rightScript != null ? { kind: 'script', script: body.rightScript } : null);
		var sl = simSide(left, info.account, 'left');
		var sr = sl.error ? null : simSide(right, info.account, 'right');
		var err = sl.error || (sr && sr.error);
		if (err) {
			fail(res, err.status, err.code, err.message);
			return;
		}
		var req2 = { left: sl.side, right: sr.side };
		if (body.seed != null) {
			if (typeof body.seed !== 'number' || !(body.seed >= 0) || body.seed > 4294967295 || Math.floor(body.seed) !== body.seed) {
				fail(res, 400, 'invalid', 'seed は 0〜4294967295 の整数で指定してください');
				return;
			}
			req2.seed = body.seed;
		}
		if (aSimQueue.length > SIM_WAIT_MAX) {
			fail(res, 503, 'busy', 'いま試合を試している人が多いので、少し待ってからもう一度どうぞ');
			return;
		}
		var nWait = simRateCheck(info.account, Date.now());
		if (nWait > 0) {
			fail(res, 429, 'too_many_requests', '試せるのは 1 分に ' + SIM_PER_WINDOW + ' 回までです。' + nWait + ' 秒ほど待ってください', { retryAfterSec: nWait });
			return;
		}
		aSimQueue.push({
			req: req2,
			done: function (r, strErr) {
				if (strErr) {
					console.error('[soccer-sheet] 試せるページで失敗: ' + strErr);
					fail(res, 500, 'internal');
					return;
				}
				if (!r || !r.ok) {
					/* 作戦表・スクリプトの書き間違いなど（行・桁・理由・ヒントが付く） */
					fail(res, 400, 'invalid', (r && r.error) || '試合を始められませんでした',
						{ line: (r && r.line) | 0, col: (r && r.col) | 0, reason: (r && r.reason) || (r && r.error) || '', hint: (r && r.hint) || '', side: (r && r.side) || '' });
					return;
				}
				reply(res, 200, r);
			}
		});
		simPump();
	}

	var API = {
		'/api/soccer/sheets/mine': apiMine,
		'/api/soccer/sheets/get': apiGet,
		'/api/soccer/sheets/create': apiCreate,
		'/api/soccer/sheets/update': apiUpdate,
		'/api/soccer/sheets/delete': apiDelete,
		'/api/soccer/sheets/check': apiCheck,
		'/api/soccer/sheets/export': apiExport,
		'/api/soccer/sheets/public/list': apiPublicList,
		'/api/soccer/sheets/public/get': apiPublicGet,
		'/api/soccer/sim/options': apiSimOptions,
		'/api/soccer/sim/run': apiSimRun
	};

	/* sbosvr_net.js の HTTP から呼ばれる。ここの API だけ受け持つ */
	function handleHttp(req, res, url) {
		var fn = API[url];
		if (!fn || !acc()) {
			return false;
		}
		startSync();
		if (req.method !== 'POST') {
			fail(res, 405, 'method');
			return true;
		}
		readJson(req, function (body) {
			if (!body) {
				fail(res, 400, 'json');
				return;
			}
			try {
				fn(body, req, res);
			} catch (e) {
				console.error('[soccer-sheet] ' + url + ' で失敗: ' + (e && e.stack || e));
				fail(res, 500, 'internal');
			}
		});
		return true;
	}

	/* 起動した後の最初の受け渡しは、API が呼ばれるのを待たずに始める */
	startSync();

	return {
		handleHttp: handleHttp,
		pushToGame: pushToGame
	};
})();
