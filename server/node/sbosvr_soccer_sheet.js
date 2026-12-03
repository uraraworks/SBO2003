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
			if (job.onStart) {
				job.onStart();
			}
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
		if (aSimQueue.filter(function (j) { return !j.lab; }).length > SIM_WAIT_MAX) {		/* 試し場の分（lab）は別に数える */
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

	/* ------------------------------------------------------------------ */
	/* 試し場（ログイン不要。外の人の AI が「確かめる → 試合 → 結果を読む → 直す」を繰り返す口）				 */
	/*   /api/soccer/lab/*。保存しない・アカウントの持ち物に触れない（使える作戦は基本の作戦とその場で渡すスクリプトだけ）。	 */
	/*   試合を進める部分（順番待ち・C 側の呼び出し）は、ログインして使う試せるページと同じものを使う。						 */
	/* ------------------------------------------------------------------ */
	/* 制限値の既定・範囲（変えるのはここ。実際の値は管理ページの「試し場」から再起動なしで変えられ、SBODATA/SboWebSoccerLab.json に残る） */
	var LAB_DEFAULT = { maxInflight: 5, ipPerMin: 6, ipInflight: 1, maxSec: 600 };
	var LAB_RANGE = { maxInflight: [1, 50], ipPerMin: [1, 120], ipInflight: [1, 10], maxSec: [10, 1800] };
	var LAB_LABEL = { maxInflight: '全体の同時上限（実行中＋順番待ち）', ipPerMin: '接続元ごとの 1 分の回数', ipInflight: '接続元ごとの同時数', maxSec: '1 試合の最大時間（秒）' };
	var LAB_CHECK_PER_MIN = 30;			/* 接続元ごとの「書式チェック」は 1 分に 30 回まで（試合より軽いので別に数える） */
	var LAB_MAX_BODY = 96 * 1024;		/* 受け取る JSON の大きさ（スクリプト 24KB が 2 つ入る） */
	var LAB_MAX_OUT = 2 * 1024 * 1024;	/* events・frames を付けて返す時の返事の大きさの上限 */
	var LAB_WINDOW_MS = 60 * 1000;
	var LAB_RECENT_MS = 10 * 60 * 1000;	/* 「直近の拒否数」を数える長さ */

	var labCfg = null;					/* いまの制限値 */
	var labIpHit = {};					/* 接続元 → 直近 1 分の試合の受付時刻 */
	var labIpCheck = {};				/* 接続元 → 直近 1 分のチェックの時刻 */
	var labIpBusy = {};					/* 接続元 → 実行中（順番待ち含む）の数 */
	var labInflight = 0;				/* 全体の実行中＋順番待ち */
	var labRunning = 0;					/* うち実行中（0 か 1） */
	var labAvgMs = 1000;				/* 1 試合の実行時間の移動平均（待ち時間の目安に使う） */
	var labReject = [];					/* {at, kind} 直近の拒否（kind: busy・ip_busy・rate） */
	var labTotal = { runs: 0, checks: 0, busy: 0, ip_busy: 0, rate: 0 };
	var labStarted = Date.now();

	function labPath() {
		return path.resolve(FS.cwd(), 'SBODATA', 'SboWebSoccerLab.json');
	}

	/* 範囲に収まる整数なら返す。だめなら null */
	function labInt(key, v) {
		if (typeof v !== 'number' || !isFinite(v) || Math.floor(v) !== v) {
			return null;
		}
		return (v >= LAB_RANGE[key][0] && v <= LAB_RANGE[key][1]) ? v : null;
	}

	function labLoad() {
		if (labCfg) {
			return labCfg;
		}
		var saved = null;
		try {
			saved = JSON.parse(fs.readFileSync(labPath(), 'utf8'));
		} catch (e) {
			saved = null;
		}
		labCfg = {};
		Object.keys(LAB_DEFAULT).forEach(function (k) {
			var v = saved && saved.limits ? labInt(k, saved.limits[k]) : null;
			labCfg[k] = v == null ? LAB_DEFAULT[k] : v;
		});
		return labCfg;
	}

	function labSave() {
		var tmp = labPath() + '.tmp';
		try {
			fs.writeFileSync(tmp, JSON.stringify({ version: 1, limits: labCfg }, null, '\t'));
			fs.renameSync(tmp, labPath());
			return true;
		} catch (e) {
			console.error('[soccer-sheet] 試し場の制限値を保存できません: ' + e.message);
			return false;
		}
	}

	function labNoteReject(kind) {
		var n = Date.now();
		labReject.push({ at: n, kind: kind });
		labTotal[kind]++;
		while (labReject.length && n - labReject[0].at > LAB_RECENT_MS) {
			labReject.shift();
		}
	}

	function labStatus() {
		var n = Date.now(), by = { busy: 0, ip_busy: 0, rate: 0 };
		labReject.forEach(function (x) { if (n - x.at <= LAB_RECENT_MS) { by[x.kind]++; } });
		return {
			inflight: labInflight, running: labRunning, waiting: Math.max(0, labInflight - labRunning),
			recentRejects: { windowSec: LAB_RECENT_MS / 1000, busy: by.busy, ipBusy: by.ip_busy, rate: by.rate, total: by.busy + by.ip_busy + by.rate },
			total: labTotal, avgRunMs: Math.round(labAvgMs), sinceSec: Math.round((n - labStarted) / 1000)
		};
	}

	/* 接続元の取り方：直接つないできた相手が信頼できるプロキシ（同じマシン＝IIS・Caddy を同居させた時の 127.0.0.1／::1、
	 * Docker の中の Caddy などのプライベートアドレス、または環境変数 SBO2003_TRUSTED_PROXIES のアドレス（カンマ区切り））の時だけ、
	 * X-Forwarded-For を読む。利用者が先頭に書き足せるので、右から見て「信頼するプロキシでない最初のアドレス」を接続元とする。
	 * 信頼できない相手が直接つないできた時は、ヘッダーを無視して実際の接続元を使う（なりすましで回数の制限を逃れられない） */
	function labTrusted(ip) {
		if (!ip) {
			return false;
		}
		if (ip === '::1' || /^127\./.test(ip) || /^10\./.test(ip) || /^192\.168\./.test(ip) || /^172\.(1[6-9]|2\d|3[01])\./.test(ip) ||
			/^f[cd][0-9a-f]{2}:/i.test(ip) || /^fe80:/i.test(ip)) {
			return process.env.SBO2003_TRUSTED_PROXIES !== 'none';
		}
		return String(process.env.SBO2003_TRUSTED_PROXIES || '').split(',').map(function (s) { return s.trim(); }).indexOf(ip) >= 0;
	}

	function labClientIp(req) {
		var strRemote = String((req.socket && req.socket.remoteAddress) || '').replace(/^::ffff:/, '');
		var xff = req.headers && req.headers['x-forwarded-for'];
		if (!xff || !labTrusted(strRemote)) {
			return strRemote || 'unknown';
		}
		var a = String(xff).split(',').map(function (s) { return s.trim().replace(/^::ffff:/, ''); }).filter(Boolean);
		for (var i = a.length - 1; i >= 0; i--) {
			if (!labTrusted(a[i])) {
				return a[i].slice(0, 64);
			}
		}
		return (a[0] || strRemote || 'unknown').slice(0, 64);
	}

	/* 1 分の窓の回数。通れば 0、超えたら待つ秒数 */
	function labRate(map, key, nMax, nNow) {
		var a = (map[key] || []).filter(function (t) { return nNow - t < LAB_WINDOW_MS; });
		var nWait = 0;
		if (a.length >= nMax) {
			nWait = Math.max(1, Math.ceil((a[0] + LAB_WINDOW_MS - nNow) / 1000));
		} else {
			a.push(nNow);
		}
		if (a.length) {
			map[key] = a;
		} else {
			delete map[key];
		}
		if (Object.keys(map).length > 2000) {
			Object.keys(map).forEach(function (k) {
				if (!map[k].some(function (t) { return nNow - t < LAB_WINDOW_MS; })) {
					delete map[k];
				}
			});
		}
		return nWait;
	}

	function labWaitHint() {
		return Math.max(1, Math.ceil(labAvgMs * Math.max(1, labInflight) / 1000) + 1);
	}

	function labReply(res, status, obj, nRetry) {
		if (res.setHeader) {
			res.setHeader('Access-Control-Allow-Origin', '*');
			if (nRetry) {
				res.setHeader('Retry-After', String(nRetry));
			}
		}
		reply(res, status, obj);
	}

	function labFail(res, status, code, message, extra) {
		var o = { error: code };
		if (message) {
			o.message = message;
		}
		if (extra) {
			Object.keys(extra).forEach(function (k) { o[k] = extra[k]; });
		}
		labReply(res, status, o, extra && extra.retryAfterSec);
	}

	function labBases() {
		var a = callC(_SboWebSoccerSimBases, []);
		return Array.isArray(a) ? a : [];
	}

	function labInfoBody() {
		var c = labLoad();
		return {
			ok: true,
			about: 'ログイン不要の試し場。保存はしません。完成したスクリプトは、人が自分の登録ページ（/soccer-sheet）のスクリプト欄に貼って保存します。',
			endpoints: {
				'POST /api/soccer/lab/check': '{script} → 書式チェック（通れば ok と名前・役割・ルール数。だめなら 400 で line・col・reason・hint）',
				'POST /api/soccer/lab/run': '{script, opponent?, mySide?, seed?, maxSec?, include?} → 試合の結果サマリ（summary と text）',
				'GET /api/soccer/lab/info': 'この説明・制限・基本の作戦の一覧・いまの混み具合',
				'GET /api/soccer/lab/base-script?id=1': '基本の作戦の元のスクリプト（id か name）'
			},
			limits: { maxInflight: c.maxInflight, ipPerMin: c.ipPerMin, ipInflight: c.ipInflight, maxSec: c.maxSec, checkPerMin: LAB_CHECK_PER_MIN },
			bases: cSimReady() ? labBases() : [],
			load: { inflight: labInflight, waiting: Math.max(0, labInflight - labRunning) }
		};
	}

	/* 右側の指定。kind は base・script だけ（mine・public は持ち主の物なので試し場では使えない） */
	function labSide(v, strWord) {
		if (typeof v === 'string') {
			v = { kind: 'script', script: v };
		}
		if (v && typeof v === 'object' && (v.kind === 'mine' || v.kind === 'public')) {
			return { error: strWord + 'の kind は base・script のどちらかにしてください（試し場ではアカウントの指示書は使えません）' };
		}
		var r = simSide(v, '', strWord === '自チーム' ? 'left' : 'right');
		if (r.error) {
			return { error: r.error.message, status: r.error.status };
		}
		return r;
	}

	/* ---- 結果サマリ（試合の記録 r から、AI が読む数字と短い日本語の要約を作る） ---- */
	function labRound(x, n) {
		var m = Math.pow(10, n || 1);
		return Math.round(x * m) / m;
	}

	function labSummarize(r, mySide) {
		var res = r.result || {}, st = r.stats || {}, frames = r.frames || [], events = r.events || [];
		var teams = r.teams || [], players = r.players || [];
		var frameMs = r.frameMs || 250, playStart = res.playStartMs | 0;
		var score = res.score || [0, 0];
		var iMy = mySide === 'right' ? 1 : 0, iOp = 1 - iMy;
		var poss = st.possessionMs || [0, 0], possSum = (poss[0] + poss[1]) || 0;
		var court = r.court || {};
		var sec = function (ms) { return labRound(ms / 1000, 1); };

		/* ゴール（時刻は試合開始＝プレイが始まった時からの秒） */
		var goals = events.filter(function (e) { return e.kind === 'goal'; }).map(function (e) {
			var who = e.idx >= 0 ? (players[e.team * 3 + e.idx] || '') : '', bGuess = false;
			if (!who && frames.length && (e.team === 0 || e.team === 1)) {
				/* 記録に得点者が無い時は、ゴールの少し前（0.5 秒前）にボールにいちばん近かった同じチームの選手を推定する */
				var f0 = frames[Math.max(0, Math.min(frames.length - 1, Math.floor(e.t / frameMs) - 2))], best = 1e9;
				for (var k = 0; k < 3; k++) {
					var dx = f0[7 + (e.team * 3 + k) * 3] - f0[5], dy = f0[8 + (e.team * 3 + k) * 3] - f0[6], d = dx * dx + dy * dy;
					if (d < best) { best = d; who = players[e.team * 3 + k] || ''; bGuess = true; }
				}
			}
			return { tSec: sec(Math.max(0, e.t - playStart)), team: e.team, side: e.team === 0 ? 'left' : 'right', scorer: who, scorerGuess: bGuess, text: e.text || '' };
		});

		/* 判断の回数（rule・act の記録があれば） */
		var ruleCnt = [{}, {}], actEv = [{}, {}], nRuleEv = 0, nActEv = 0;
		events.forEach(function (e) {
			if ((e.team !== 0 && e.team !== 1)) { return; }
			if (e.kind === 'rule') { nRuleEv++; ruleCnt[e.team][e.text || '(当てはまるルールなし)'] = (ruleCnt[e.team][e.text || '(当てはまるルールなし)'] | 0) + 1; }
			if (e.kind === 'act') { nActEv++; actEv[e.team][e.text] = (actEv[e.team][e.text] | 0) + 1; }
		});

		/* frames から：停滞・ボールのいた場所・選手ごとの待ち */
		var PLAY = 3, nPlay = 0, stalled = 0, stallMax = 0, stallAt = 0, stallStart = 0;
		var lastBX = null, lastBY = null, side0Left = null;
		var zone = [[0, 0, 0], [0, 0, 0]];		/* チームごとの [自陣の 1/3, 中央, 相手陣の 1/3] の時間（コマ数） */
		var idle = [0, 0, 0, 0, 0, 0], prev = null, moveCnt = [0, 0, 0, 0, 0, 0];
		var x1 = court.x1, x2 = court.x2, bFrames = frames.length > 0 && x1 != null && x2 > x1;
		for (var i = 0; i < frames.length; i++) {
			var f = frames[i];
			if (f[0] !== PLAY) {
				stalled = 0;
				lastBX = null;
				prev = null;
				continue;
			}
			nPlay++;
			if (side0Left === null && bFrames) {
				var m0 = (f[7] + f[10] + f[13]) / 3, m1 = (f[16] + f[19] + f[22]) / 3;
				side0Left = m0 <= m1;
			}
			if (lastBX === f[5] && lastBY === f[6]) {
				stalled++;
				if (stalled === 1) { stallStart = i - 1; }
				if (stalled > stallMax) { stallMax = stalled; stallAt = stallStart; }
			} else {
				stalled = 0;
			}
			lastBX = f[5];
			lastBY = f[6];
			if (bFrames && side0Left !== null) {
				var fx = (f[5] - x1) / (x2 - x1);
				fx = Math.max(0, Math.min(0.999, fx));
				var z = Math.floor(fx * 3);					/* 0=左の 1/3・1=中央・2=右の 1/3 */
				zone[0][side0Left ? z : 2 - z]++;
				zone[1][side0Left ? 2 - z : z]++;
			}
			if (prev) {
				for (var p = 0; p < 6; p++) {
					if (f[7 + p * 3] === prev[7 + p * 3] && f[8 + p * 3] === prev[8 + p * 3]) { idle[p]++; } else { moveCnt[p]++; }
				}
			}
			prev = f;
		}
		var stallSec = labRound(stallMax * frameMs / 1000, 2);
		var stallFrom = sec(Math.max(0, stallAt * frameMs - playStart));
		var pct = function (a, b) { return b ? labRound(a * 100 / b, 1) : 0; };

		var steps = st.steps || [[], []];
		var roleOf = function (t, i) { return (teams[t] && teams[t].roles && teams[t].roles[i]) || ''; };
		var teamView = [0, 1].map(function (t) {
			var stepSum = (steps[t] || []).reduce(function (a, b) { return a + b; }, 0);
			return {
				side: t === 0 ? 'left' : 'right',
				who: t === iMy ? 'self' : 'opponent',
				name: (teams[t] && teams[t].name) || '',
				label: (teams[t] && teams[t].label) || '',
				score: score[t],
				possessionPct: pct(poss[t], possSum),
				possessionSec: sec(poss[t]),
				push: (st.push || [])[t] | 0,
				steps: stepSum,
				ballZonePct: nPlay && bFrames && side0Left !== null ? { ownThird: pct(zone[t][0], nPlay), middle: pct(zone[t][1], nPlay), oppThird: pct(zone[t][2], nPlay) } : null,
				ruleSwitches: ruleCnt[t],
				actSwitches: actEv[t],
				acts: (st.acts || []).map(function (a) { return { act: a.act, count: a.counts[t] }; }).filter(function (a) { return a.count > 0; })
			};
		});
		var playerView = players.map(function (name, k) {
			var t = k >= 3 ? 1 : 0, i = k % 3;
			var total = idle[k] + moveCnt[k];
			return { name: name, side: t === 0 ? 'left' : 'right', who: t === iMy ? 'self' : 'opponent', role: roleOf(t, i), steps: (steps[t] || [])[i] | 0, idlePct: total ? pct(idle[k], total) : null };
		});

		var sum = {
			score: { left: score[0], right: score[1], self: score[iMy], opponent: score[iOp] },
			winner: res.winner === -1 ? 'draw' : (res.winner === iMy ? 'self' : 'opponent'),
			mySide: iMy === 0 ? 'left' : 'right',
			seed: r.seed,
			durationSec: sec(res.durationMs | 0),
			limitSec: res.limitSec, configLimitSec: res.configLimitSec,
			finished: !!res.finished, capped: !!res.capped, truncated: !!res.truncated, forced: res.forced | 0,
			teams: teamView,
			goals: goals,
			stall: { longestSec: stallSec, fromSec: stallMax ? stallFrom : null, restarts: st.restarts | 0, stalemate: st.stalemate | 0, ballMoves: st.ballMoves | 0 },
			decisions: { ruleSwitchEvents: nRuleEv, actSwitchEvents: nActEv, hasRecord: nRuleEv + nActEv > 0 },
			players: playerView,
			note: 'possessionPct は「ボールを最後に押したチーム」だった時間の割合。シュートそのものは数えていないので、押した回数（push）と ballZonePct.oppThird（ボールが相手陣の 1/3 にあった時間の割合）で見る。'
		};
		return sum;
	}

	function labText(s) {
		var me = s.teams[s.mySide === 'left' ? 0 : 1], op = s.teams[s.mySide === 'left' ? 1 : 0];
		var L = [];
		var res = s.winner === 'self' ? '自チームの勝ち' : (s.winner === 'opponent' ? '自チームの負け' : '引き分け');
		L.push('結果：自チーム（' + me.label + '）' + s.score.self + ' - ' + s.score.opponent + ' 相手（' + op.label + '）で' + res + '。試合時間 ' + s.durationSec + ' 秒' +
			(s.capped ? '（上限 ' + s.limitSec + ' 秒で打ち切り）' : '') + (s.forced ? '（強制終了あり）' : '') + (s.truncated ? '（記録の上限で切り捨て）' : '') + '。');
		L.push('ボールを押していた割合：自 ' + me.possessionPct + '%・相手 ' + op.possessionPct + '%。押した回数：自 ' + me.push + '・相手 ' + op.push + '。歩数：自 ' + me.steps + '・相手 ' + op.steps + '。');
		if (me.ballZonePct) {
			L.push('ボールが相手陣の 1/3 にあった割合：自 ' + me.ballZonePct.oppThird + '%（自陣の 1/3 には ' + me.ballZonePct.ownThird + '%）。');
		}
		if (s.goals.length) {
			L.push('ゴール：' + s.goals.map(function (g) { return g.tSec + '秒 ' + (g.team === (s.mySide === 'left' ? 0 : 1) ? '自' : '相手') + (g.scorer ? '（' + g.scorer + (g.scorerGuess ? '・推定' : '') + '）' : ''); }).join('、') + '。');
		} else {
			L.push('ゴールはありませんでした。');
		}
		L.push('ボールが動かなかった最長：' + s.stall.longestSec + ' 秒' + (s.stall.fromSec != null ? '（試合開始から ' + s.stall.fromSec + ' 秒あたり）' : '') + '。仕切り直し ' + s.stall.restarts + ' 回。');
		if (s.decisions.hasRecord) {
			var rules = Object.keys(me.ruleSwitches).map(function (k) { return k + ' ' + me.ruleSwitches[k] + '回'; });
			L.push('自チームのルールの切り替わり：' + (rules.length ? rules.join('、') : 'なし') + '。');
		} else {
			L.push('作戦の判断の記録（rule・act）はありませんでした。');
		}
		var idle = s.players.filter(function (p) { return p.who === 'self' && p.idlePct != null; }).map(function (p) { return p.role + ' 歩数 ' + p.steps + '（止まっていた ' + p.idlePct + '%）'; });
		if (idle.length) {
			L.push('自チームの選手：' + idle.join('、') + '。');
		}
		return L.join('\n');
	}

	/* ---- /check ---- */
	function labCheck(body, req, res) {
		if (!cScriptReady()) {
			labFail(res, 503, 'not_ready');
			return;
		}
		if (typeof body.script !== 'string' || !body.script || body.script.indexOf('\u0000') >= 0) {
			labFail(res, 400, 'invalid', 'script（スクリプトの文字列）を指定してください');
			return;
		}
		var nWait = labRate(labIpCheck, labClientIp(req), LAB_CHECK_PER_MIN, Date.now());
		if (nWait > 0) {
			labNoteReject('rate');
			labFail(res, 429, 'too_many_requests', 'チェックは 1 分に ' + LAB_CHECK_PER_MIN + ' 回までです。' + nWait + ' 秒ほど待ってください', { retryAfterSec: nWait });
			return;
		}
		labTotal.checks++;
		var r = compileScript(typeof body.name === 'string' && body.name ? body.name.slice(0, 64) : '試し', '', body.script);
		if (!r || !r.ok) {
			labReply(res, 400, { error: 'invalid', message: (r && r.error) || '', line: (r && r.line) | 0, col: (r && r.col) | 0, reason: (r && (r.reason || r.error)) || '', hint: (r && r.hint) || '' });
			return;
		}
		var t = r.tactic || {};
		labReply(res, 200, { ok: true, name: r.name, desc: r.desc, roles: t.roles || [], ruleCount: (t.rules || []).length });
	}

	/* ---- /run ---- */
	function labRun(body, req, res) {
		if (!cSimReady()) {
			labFail(res, 503, 'not_ready');
			return;
		}
		var strMy = body.mySide == null ? 'left' : body.mySide;
		if (strMy !== 'left' && strMy !== 'right') {
			labFail(res, 400, 'invalid', 'mySide は left か right で指定してください');
			return;
		}
		var my = body.script != null ? { kind: 'script', script: body.script, name: body.name } : (body[strMy] != null ? body[strMy] : null);
		var op = body.opponent != null ? body.opponent : (body.opponentScript != null ? { kind: 'script', script: body.opponentScript } : body[strMy === 'left' ? 'right' : 'left']);
		if (my == null) {
			labFail(res, 400, 'invalid', 'script（自チームのスクリプト）を指定してください');
			return;
		}
		if (op == null) {
			var b0 = labBases()[0];
			if (!b0) {
				labFail(res, 503, 'not_ready');
				return;
			}
			op = { kind: 'base', id: b0.id };
		}
		var sm = labSide(my, '自チーム');
		var so = sm.error ? null : labSide(op, '相手');
		var err = sm.error ? sm : (so && so.error ? so : null);
		if (err) {
			labFail(res, 400, 'invalid', err.error);
			return;
		}
		var c = labLoad();
		var req2 = strMy === 'left' ? { left: sm.side, right: so.side } : { left: so.side, right: sm.side };
		if (body.seed != null) {
			if (typeof body.seed !== 'number' || !(body.seed >= 0) || body.seed > 4294967295 || Math.floor(body.seed) !== body.seed) {
				labFail(res, 400, 'invalid', 'seed は 0〜4294967295 の整数で指定してください');
				return;
			}
			req2.seed = body.seed;
		}
		var nMax = c.maxSec;
		if (body.maxSec != null) {
			if (typeof body.maxSec !== 'number' || !isFinite(body.maxSec) || Math.floor(body.maxSec) !== body.maxSec || body.maxSec < 10) {
				labFail(res, 400, 'invalid', 'maxSec は 10 以上の整数（秒）で指定してください（上限 ' + c.maxSec + ' 秒を超えた分は ' + c.maxSec + ' 秒に丸めます）');
				return;
			}
			nMax = Math.min(nMax, body.maxSec);
		}
		req2.maxSec = nMax;
		var inc = Array.isArray(body.include) ? body.include : [];
		var bEvents = inc.indexOf('events') >= 0, bFrames = inc.indexOf('frames') >= 0;
		var nStep = 1;
		if (body.frameStep != null) {
			if (typeof body.frameStep !== 'number' || Math.floor(body.frameStep) !== body.frameStep || body.frameStep < 1 || body.frameStep > 40) {
				labFail(res, 400, 'invalid', 'frameStep は 1〜40 の整数で指定してください');
				return;
			}
			nStep = body.frameStep;
		}
		/* 受付の順：全体の同時上限 → 接続元の同時数 → 接続元の回数（拒否は回数に数えない。待ち時間の目安つき） */
		var strIp = labClientIp(req), nNow = Date.now();
		if (labInflight >= c.maxInflight) {
			labNoteReject('busy');
			var nW = labWaitHint();
			labFail(res, 503, 'busy', 'いま試し場が混み合っています（同時 ' + c.maxInflight + ' 件まで）。' + nW + ' 秒ほど待って同じ内容でやり直してください', { retryAfterSec: nW });
			return;
		}
		if ((labIpBusy[strIp] | 0) >= c.ipInflight) {
			labNoteReject('ip_busy');
			var nW2 = labWaitHint();
			labFail(res, 429, 'too_many_requests', '同じ接続元から同時に試せるのは ' + c.ipInflight + ' 件までです。前の試合が終わってから（' + nW2 + ' 秒ほど後に）やり直してください', { retryAfterSec: nW2 });
			return;
		}
		var nWait = labRate(labIpHit, strIp, c.ipPerMin, nNow);
		if (nWait > 0) {
			labNoteReject('rate');
			labFail(res, 429, 'too_many_requests', '試せるのは 1 分に ' + c.ipPerMin + ' 回までです。' + nWait + ' 秒ほど待ってください', { retryAfterSec: nWait });
			return;
		}
		labInflight++;
		labIpBusy[strIp] = (labIpBusy[strIp] | 0) + 1;
		labTotal.runs++;
		var tStart = 0;
		var job = {
			req: req2,
			lab: true,
			onStart: function () { labRunning++; tStart = Date.now(); },
			done: function (r, strErr) {
				if (tStart) {
					labRunning--;
					labAvgMs = labAvgMs * 0.7 + (Date.now() - tStart) * 0.3;
				}
				labInflight--;
				if (!(--labIpBusy[strIp] > 0)) {
					delete labIpBusy[strIp];
				}
				if (strErr) {
					console.error('[soccer-sheet] 試し場で失敗: ' + strErr);
					labFail(res, 500, 'internal');
					return;
				}
				if (!r || !r.ok) {
					labReply(res, 400, { error: 'invalid', message: (r && r.error) || '試合を始められませんでした', line: (r && r.line) | 0, col: (r && r.col) | 0, reason: (r && r.reason) || (r && r.error) || '', hint: (r && r.hint) || '', side: (r && r.side) || '' });
					return;
				}
				var out;
				try {
					var summary = labSummarize(r, strMy);
					out = { ok: true, summary: summary, text: labText(summary) };
					if (bEvents) { out.events = r.events || []; }
					if (bFrames) {
						out.frameMs = (r.frameMs || 250) * nStep;
						out.court = r.court;
						out.players = r.players;
						out.teams = r.teams;			/* 試し場の画面が再生・数字の表を作るのに使う（チーム名・役割・集計・結果） */
						out.stats = r.stats;
						out.result = r.result;
						out.seed = r.seed;
						out.frames = nStep > 1 ? (r.frames || []).filter(function (f, i) { return i % nStep === 0; }) : (r.frames || []);
					}
					if ((bEvents || bFrames) && JSON.stringify(out).length > LAB_MAX_OUT) {
						delete out.frames;
						delete out.events;
						out.omitted = '返事が大きすぎる（' + (LAB_MAX_OUT >> 20) + 'MB 超）ため events・frames は付けていません。maxSec を短くするか、frameStep を大きくしてください';
					}
				} catch (e) {
					console.error('[soccer-sheet] 試し場の集計で失敗: ' + (e && e.stack || e));
					labFail(res, 500, 'internal');
					return;
				}
				labReply(res, 200, out);
			}
		};
		aSimQueue.push(job);
		simPump();
	}

	/* ---- 入口（GET の /info・/base-script、POST の /check・/run。CORS を許す＝ブラウザで動く AI の道具も使える） ---- */
	function labHttp(req, res, url) {
		var name = url.slice('/api/soccer/lab/'.length);
		if (['info', 'base-script', 'check', 'run'].indexOf(name) < 0) {
			return false;
		}
		startSync();
		if (req.method === 'OPTIONS') {
			res.writeHead(204, { 'Access-Control-Allow-Origin': '*', 'Access-Control-Allow-Methods': 'GET, POST, OPTIONS', 'Access-Control-Allow-Headers': 'Content-Type', 'Access-Control-Max-Age': '600' });
			res.end();
			return true;
		}
		if (name === 'info' || name === 'base-script') {
			if (req.method !== 'GET' && req.method !== 'POST') {
				labFail(res, 405, 'method');
				return true;
			}
			if (name === 'info') {
				labReply(res, 200, labInfoBody());
				return true;
			}
			if (!cSimReady() || typeof _SboWebSoccerBaseScript !== 'function') {
				labFail(res, 503, 'not_ready');
				return true;
			}
			var q = new URLSearchParams(String(req.url || '').split('?').slice(1).join('?'));
			var nId = parseInt(q.get('id'), 10), strName = q.get('name') || '';
			var aFree = [], p = stringToNewUTF8(strName.slice(0, 64));
			aFree.push(p);
			var r;
			try {
				r = JSON.parse(UTF8ToString(_SboWebSoccerBaseScript(isNaN(nId) ? 0 : nId, p)));
			} finally {
				aFree.forEach(function (x) { _free(x); });
			}
			labReply(res, r.ok ? 200 : 404, r.ok ? r : { error: 'not_found', message: r.error });
			return true;
		}
		if (req.method !== 'POST') {
			labFail(res, 405, 'method', 'POST で JSON を送ってください');
			return true;
		}
		var aBuf = [], nSize = 0, bOver = false;
		req.on('data', function (buf) {
			nSize += buf.length;
			if (nSize > LAB_MAX_BODY) { bOver = true; return; }
			aBuf.push(buf);
		});
		req.on('end', function () {
			var body = null;
			try {
				body = bOver ? null : JSON.parse(Buffer.concat(aBuf).toString('utf8') || '{}');
			} catch (e) {
				body = null;
			}
			if (!body || typeof body !== 'object' || Array.isArray(body)) {
				labFail(res, 400, 'json', bOver ? '大きすぎます（' + (LAB_MAX_BODY >> 10) + 'KB まで）' : 'JSON として読めません');
				return;
			}
			try {
				(name === 'check' ? labCheck : labRun)(body, req, res);
			} catch (e) {
				console.error('[soccer-sheet] 試し場 ' + name + ' で失敗: ' + (e && e.stack || e));
				labFail(res, 500, 'internal');
			}
		});
		return true;
	}

	/* ---- 管理ページ（/admin の「試し場」）：制限値の取得・変更（管理者のログインが要る） ---- */
	function labAdminView() {
		var c = labLoad();
		return { ok: true, limits: c, defaults: LAB_DEFAULT, ranges: LAB_RANGE, labels: LAB_LABEL, status: labStatus(), checkPerMin: LAB_CHECK_PER_MIN };
	}

	function apiAdminLabGet(body, req, res) {
		if (!acc().isAdminSession(body.session)) {
			fail(res, 401, 'session');
			return;
		}
		reply(res, 200, labAdminView());
	}

	/* 渡した項目だけ変える。1 つでも範囲を外れたら、何も変えずに 400（reset=true で既定に戻す） */
	function apiAdminLabSet(body, req, res) {
		if (!acc().isAdminSession(body.session)) {
			fail(res, 401, 'session');
			return;
		}
		var c = labLoad(), nu = {}, bad = [];
		if (body.reset === true) {
			Object.keys(LAB_DEFAULT).forEach(function (k) { nu[k] = LAB_DEFAULT[k]; });
		} else {
			var lim = body.limits && typeof body.limits === 'object' ? body.limits : {};
			Object.keys(lim).forEach(function (k) {
				if (!LAB_RANGE[k]) {
					bad.push(k + ' は知らない項目です');
				} else if (labInt(k, lim[k]) == null) {
					bad.push(LAB_LABEL[k] + ' は ' + LAB_RANGE[k][0] + '〜' + LAB_RANGE[k][1] + ' の整数にしてください');
				} else {
					nu[k] = lim[k];
				}
			});
			if (!Object.keys(lim).length) {
				bad.push('limits に変える項目を入れてください');
			}
		}
		if (bad.length) {
			fail(res, 400, 'invalid', bad.join('／'));
			return;
		}
		var old = JSON.stringify(c);
		Object.keys(nu).forEach(function (k) { c[k] = nu[k]; });
		if (!labSave()) {
			labCfg = JSON.parse(old);
			fail(res, 500, 'save');
			return;
		}
		log('試し場の制限値を変えました: ' + old + ' → ' + JSON.stringify(c));
		reply(res, 200, labAdminView());
	}

	/* ------------------------------------------------------------------ */
	/* 管理者の頭脳エディタ（/soccer-brain。段階 2。docs/soccer-brain.md）										 */
	/*   作戦の brainScript（Lua）を、管理者が安全に「編集 → 検査 → 試合で試験 → 保存 → 元に戻す」するための API。			 */
	/*   /api/admin/soccer-brain/*（管理ページのログイン＝Cookie が要る。プレイヤーには開かない）。						 */
	/*   保存はデータ API と同じ入口（sbosvr_data.js の ext.applyOne＝検査 → 反映 → 変更履歴 1 件）なので、					 */
	/*   履歴 ID がつき、/admin の「AI連携」の履歴・しおり・元に戻すにそのまま載る（再起動なしで次の判断から効く）。		 */
	/* ------------------------------------------------------------------ */
	var BRAIN_NOTE = '頭脳：';					/* 保存の履歴の note の頭（頭脳エディタの履歴一覧がこれで見分ける） */
	var BRAIN_LABEL = '管理者（頭脳エディタ）';	/* 履歴の「誰が」 */
	var BRAIN_SCRIPT_MAX = 16384;				/* C 側 SOCCERBRAIN_SCRIPT_MAX と同じ（画面の表示用。検査そのものは C 側） */
	var BRAIN_RUN_QUEUE_MAX = 4;				/* 管理者の試験の順番待ちの上限（走っている 1 つのほかに） */
	var BRAIN_RUN_SEC_DEFAULT = 180, BRAIN_RUN_SEC_MAX = 600;

	function brainReady() {
		var D = Module['sboData'];
		return !!(D && D.ext) && cSimReady() && typeof _SboWebSoccerBrainCheck === 'function' && typeof _SboWebSoccerBrainStatus === 'function' &&
			typeof _SboWebSoccerTacticsFull === 'function';
	}

	/* 管理者だけ通す。通れば data.js の ext を返す（だめなら返事を出して null） */
	function brainAdmin(body, res) {
		if (!acc().isAdminSession(body.session)) {
			fail(res, 401, 'session', '管理ページ（/admin）にログインし直してください');
			return null;
		}
		if (!brainReady()) {
			fail(res, 503, 'not_ready');
			return null;
		}
		return Module['sboData'].ext;
	}

	/* data.js の ApiError（status・code・message）を返事にする。ほかの失敗は上へ投げる（handleHttp が 500 にする） */
	function brainGuard(res, fn) {
		try {
			fn();
		} catch (e) {
			if (e && e.status && e.code && e.message != null && Module['sboData'].ext.ApiError && e instanceof Module['sboData'].ext.ApiError) {
				fail(res, e.status, e.code, e.message, e.extra);
				return;
			}
			throw e;
		}
	}

	/* サブゲーム情報のサッカー（byType 9）のうち番号が一番小さい 1 件（ゲームが使うのと同じ）。無ければ null */
	function brainSoccerRecord(ext) {
		var n = ext.count('subGame');
		for (var i = 0; i < n; i++) {
			var r = ext.getRecord('subGame', i);
			if (r && r.byType === 9) {
				return r;
			}
		}
		return null;
	}

	function brainTactics() {
		var a = callC(_SboWebSoccerTacticsFull, []);
		return Array.isArray(a) ? a : [];
	}

	function brainStatus() {
		return callC(_SboWebSoccerBrainStatus, []);
	}

	/* 一覧（今効いている作戦の表。設定が無ければ既定の 2 種）。brainScript つき */
	function apiBrainGet(body, req, res) {
		var ext = brainAdmin(body, res);
		if (!ext) {
			return;
		}
		brainGuard(res, function () {
			var rec = brainSoccerRecord(ext);
			var tactics = brainTactics().map(function (t) {
				return { id: t.id, name: t.name || '', desc: t.desc || '', roles: t.roles || [], ruleCount: (t.rules || []).length, brainScript: t.brainScript || '' };
			});
			var teams = (rec && rec.detail && Array.isArray(rec.detail.teams)) ? rec.detail.teams.map(function (t) { return { name: t.name, tacticId: t.tacticId }; }) : [];
			var bases = callC(_SboWebSoccerSimBases, []);
			reply(res, 200, { ok: true, subGameId: rec ? rec.id : -1, tactics: tactics, teams: teams, bases: Array.isArray(bases) ? bases : [], scriptMax: BRAIN_SCRIPT_MAX, status: brainStatus() });
		});
	}

	/* 稼働状況（本番の試合での頭脳の判断数・失敗数など） */
	function apiBrainStatus(body, req, res) {
		var ext = brainAdmin(body, res);
		if (!ext) {
			return;
		}
		reply(res, 200, { ok: true, status: brainStatus() });
	}

	/* 構文チェックだけ（保存しない。保存と同じ検査＝長さ・制御文字・構文・最上位の実行・decide の有無）。{ok:true,bytes,limit} か {ok:false,error,line,reason,bytes,limit} */
	function apiBrainCheck(body, req, res) {
		var ext = brainAdmin(body, res);
		if (!ext) {
			return;
		}
		if (typeof body.script !== 'string' || body.script.indexOf('\u0000') >= 0) {
			fail(res, 400, 'invalid', 'script（Lua のスクリプトの文字列）を指定してください');
			return;
		}
		var r = callC(_SboWebSoccerBrainCheck, [body.script]);
		reply(res, 200, r);		/* 書き間違いも 200（ok:false で返す。画面は行を示す） */
	}

	/* 保存：作戦 tacticId の brainScript を書き換える（空文字なら外す＝ルール表に戻る）。newTactic:{name, fallback?} なら新しい作戦を足してそこへ書く。
	   expect（画面が読んだ時のスクリプト）が今と違えば 409（別の人が先に更新している）。履歴 ID を返す */
	function apiBrainSave(body, req, res) {
		var ext = brainAdmin(body, res);
		if (!ext) {
			return;
		}
		if (typeof body.brainScript !== 'string' || body.brainScript.indexOf('\u0000') >= 0) {
			fail(res, 400, 'invalid', 'brainScript（Lua のスクリプトの文字列。空なら外す）を指定してください');
			return;
		}
		var strNote = str(body.note, 200).replace(/[\r\n]+/g, ' ');
		brainGuard(res, function () {
			if (body.brainScript !== '') {
				var c = callC(_SboWebSoccerBrainCheck, [body.brainScript]);
				if (!c.ok) {
					fail(res, 400, 'invalid', c.error, { line: c.line | 0, reason: c.reason || c.error });
					return;
				}
			}
			var tactics = brainTactics(), t = null, bNew = false;
			if (body.newTactic && typeof body.newTactic === 'object') {
				var nm = str(body.newTactic.name, 31).trim();
				if (!nm) {
					fail(res, 400, 'invalid', '新しい作戦の名前を入れてください');
					return;
				}
				if (body.brainScript === '') {
					fail(res, 400, 'invalid', '新しい作戦には Lua のスクリプトが要ります');
					return;
				}
				var fbId = typeof body.newTactic.fallback === 'number' ? body.newTactic.fallback : 1;
				var fb = tactics.filter(function (x) { return x.id === fbId; })[0];
				if (!fb) {
					fail(res, 400, 'invalid', '退避に使う基本の作戦 ' + fbId + ' がありません');
					return;
				}
				var nId = 10;
				tactics.forEach(function (x) { if (x.id >= nId) { nId = x.id + 1; } });
				t = JSON.parse(JSON.stringify(fb));
				t.id = nId;
				t.name = nm;
				t.desc = str(body.newTactic.desc, 120);
				tactics.push(t);
				bNew = true;
			} else {
				t = tactics.filter(function (x) { return x.id === body.tacticId; })[0];
				if (!t) {
					fail(res, 404, 'not_found', '作戦 ' + body.tacticId + ' はありません');
					return;
				}
				if (typeof body.expect === 'string' && (t.brainScript || '') !== body.expect) {
					fail(res, 409, 'conflict', 'この作戦の頭脳は、あなたが読み込んだ後で別の人が更新しています。読み込み直してから、もう一度保存してください（履歴は /admin の「AI連携」で見られます）');
					return;
				}
				if ((t.brainScript || '') === body.brainScript) {
					reply(res, 200, { ok: true, unchanged: true, tacticId: t.id });
					return;
				}
			}
			if (tactics.length > 8) {
				fail(res, 400, 'too_many', '作戦は 8 個までです。使わない作戦を減らしてから足してください');
				return;
			}
			if (body.brainScript === '') {
				delete t.brainScript;
			} else {
				t.brainScript = body.brainScript;
			}
			var rec = brainSoccerRecord(ext), r;
			var strWhat = BRAIN_NOTE + '作戦 ' + t.id + '「' + t.name + '」' + (bNew ? 'を足した' : (body.brainScript === '' ? 'の頭脳を外した' : 'の頭脳を更新')) + '（' + Buffer.byteLength(body.brainScript) + ' バイト）' + (strNote ? '／' + strNote : '');
			if (rec) {
				r = ext.applyOne('subGame', rec.id, { detail: { tactics: tactics } }, false, BRAIN_LABEL, strWhat);
			} else if (body.createSubGame === true) {
				r = ext.applyOne('subGame', 0, { byType: 9, detail: { tactics: tactics } }, true, BRAIN_LABEL, strWhat + '（サッカーの設定を新しく足した）');
			} else {
				fail(res, 409, 'no_soccer', 'サブゲーム情報にサッカー（byType 9）の設定がありません。新しく足してから保存します（createSubGame を付けて保存し直してください）');
				return;
			}
			log('頭脳エディタ：' + strWhat + '（履歴 ' + r.historyId + '）');
			reply(res, 200, { ok: true, tacticId: t.id, historyId: r.historyId, created: bNew });
		});
	}

	/* 履歴：頭脳エディタの保存（note が「頭脳：」で始まる）と、その元に戻し。新しい順 */
	function brainChanges(e) {
		var out = [];
		(e.items || []).forEach(function (d) {
			var bf = {}, af = {};
			((d.before && d.before.detail && d.before.detail.tactics) || []).forEach(function (t) { bf[t.id] = t; });
			((d.after && d.after.detail && d.after.detail.tactics) || []).forEach(function (t) { af[t.id] = t; });
			Object.keys(Object.assign({}, bf, af)).forEach(function (k) {
				var b = bf[k], a = af[k], sb = b && b.brainScript || '', sa = a && a.brainScript || '';
				if (sb !== sa) {
					out.push({ tacticId: Number(k), name: (a || b).name || '', beforeBytes: sb ? Buffer.byteLength(sb) : 0, afterBytes: sa ? Buffer.byteLength(sa) : 0, before: sb, after: sa });
				}
			});
		});
		return out;
	}
	function apiBrainHistory(body, req, res) {
		var ext = brainAdmin(body, res);
		if (!ext) {
			return;
		}
		var h = ext.history(), mine = {}, a = [];
		h.entries.forEach(function (e) {
			if (e.kind === 'subGame' && ((typeof e.note === 'string' && e.note.indexOf(BRAIN_NOTE) === 0) || (e.undoOf && mine[e.undoOf]))) {
				mine[e.historyId] = true;
				a.push(e);
			}
		});
		var nLimit = Math.min(100, Math.max(1, Math.floor(Number(body.limit) || 30)));
		var bWith = body.historyId != null;
		var list = a.slice().reverse().filter(function (e) { return !bWith || e.historyId === Number(body.historyId); }).slice(0, nLimit).map(function (e) {
			var ch = brainChanges(e);
			return {
				historyId: e.historyId, at: new Date(e.at).toISOString(), op: e.op, by: e.by, note: e.note || '', undoOf: e.undoOf || undefined, undoneBy: e.undoneBy || undefined,
				changes: ch.map(function (c) {
					var o = { tacticId: c.tacticId, name: c.name, beforeBytes: c.beforeBytes, afterBytes: c.afterBytes };
					if (bWith) { o.before = c.before; o.after = c.after; }
					return o;
				})
			};
		});
		reply(res, 200, { ok: true, entries: list });
	}

	/* 片側の指定を C へ渡す形にする。管理者の試験用：base（基本の作戦＝今効いている作戦の表の番号。頭脳つきの保存済みの作戦もこれ）・
	   brain（Lua を直接渡す。script・name?・fallback?）・tactic（作戦表そのもの。brainScript を含んでよい）。だめなら {error} */
	function brainSide(v, strWord) {
		if (!v || typeof v !== 'object' || Array.isArray(v)) {
			return { error: strWord + 'の作戦が指定されていません' };
		}
		var kind = String(v.kind || '');
		if (kind === 'base') {
			if (typeof v.id !== 'number' || !isFinite(v.id)) {
				return { error: strWord + 'の基本の作戦は id で指定してください' };
			}
			return { side: { kind: 'base', id: v.id } };
		}
		if (kind === 'brain') {
			if (typeof v.script !== 'string' || v.script.indexOf('\u0000') >= 0) {
				return { error: strWord + 'の script（Lua のスクリプトの文字列）を指定してください' };
			}
			var o = { kind: 'brain', script: v.script, name: typeof v.name === 'string' ? v.name.slice(0, 31) : '' };
			if (v.fallback != null) {
				if (typeof v.fallback !== 'number') {
					return { error: strWord + 'の fallback は基本の作戦の番号（数）で指定してください' };
				}
				o.fallback = v.fallback;
			}
			return { side: o };
		}
		if (kind === 'tactic') {
			if (!v.tactic || typeof v.tactic !== 'object' || Array.isArray(v.tactic)) {
				return { error: strWord + 'の tactic（作戦表）はオブジェクトで指定してください' };
			}
			return { side: { kind: 'tactic', tactic: v.tactic, name: typeof v.name === 'string' ? v.name.slice(0, 31) : '' } };
		}
		return { error: strWord + 'の kind は base・brain・tactic のどれかで指定してください' };
	}

	/* 試験：左（自分＝編集中の頭脳）と右（相手）で試合を最後まで進めて、結果・頭脳の記録を返す。保存しない。
	   {left, right, seed?, maxSec?（既定 180・上限 600）, include?:['events']} → {ok, summary, text, brain[], brainErrors[], …} */
	function apiBrainRun(body, req, res) {
		var ext = brainAdmin(body, res);
		if (!ext) {
			return;
		}
		var sl = brainSide(body.left, '左（自分）');
		var sr = sl.error ? null : brainSide(body.right, '右（相手）');
		var err = sl.error || (sr && sr.error);
		if (err) {
			fail(res, 400, 'invalid', err);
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
		var nSec = BRAIN_RUN_SEC_DEFAULT;
		if (body.maxSec != null) {
			if (typeof body.maxSec !== 'number' || !isFinite(body.maxSec) || Math.floor(body.maxSec) !== body.maxSec || body.maxSec < 10) {
				fail(res, 400, 'invalid', 'maxSec は 10 以上の整数（秒）で指定してください（上限 ' + BRAIN_RUN_SEC_MAX + '）');
				return;
			}
			nSec = Math.min(BRAIN_RUN_SEC_MAX, body.maxSec);
		}
		req2.maxSec = nSec;
		var bEvents = Array.isArray(body.include) && body.include.indexOf('events') >= 0;
		if (aSimQueue.length > BRAIN_RUN_QUEUE_MAX) {
			fail(res, 503, 'busy', 'いま試合を試している人が多いので、少し待ってからもう一度どうぞ');
			return;
		}
		aSimQueue.push({
			req: req2,
			lab: true,			/* プレイヤーの試せるページの順番待ちの数には数えない */
			done: function (r, strErr) {
				if (strErr) {
					console.error('[soccer-sheet] 頭脳エディタの試験で失敗: ' + strErr);
					fail(res, 500, 'internal');
					return;
				}
				if (!r || !r.ok) {
					fail(res, 400, 'invalid', (r && r.error) || '試合を始められませんでした',
						{ line: (r && r.line) | 0, col: (r && r.col) | 0, reason: (r && (r.reason || r.error)) || '', hint: (r && r.hint) || '', side: (r && r.side) || '' });
					return;
				}
				var out;
				try {
					var summary = labSummarize(r, 'left');
					var ev = r.events || [];
					out = {
						ok: true, summary: summary, text: labText(summary),
						brain: r.brain || [],			/* 頭脳を使ったチームだけ入る [左, 右]（使わない側は null）。calls・errors・badCmds・insnMax・insnAvg・memMax・disabled・lastError・log */
						brainErrors: ev.filter(function (e) { return e.kind === 'brain-error'; }).map(function (e) { return { tSec: labRound(e.t / 1000, 1), team: e.team, side: e.team === 0 ? 'left' : 'right', text: e.text || '' }; }),
						maxSec: nSec
					};
					if (bEvents) { out.events = ev; }
				} catch (e) {
					console.error('[soccer-sheet] 頭脳エディタの集計で失敗: ' + (e && e.stack || e));
					fail(res, 500, 'internal');
					return;
				}
				reply(res, 200, out);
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
		'/api/soccer/sim/run': apiSimRun,
		'/api/admin/soccer-lab/get': apiAdminLabGet,
		'/api/admin/soccer-lab/set': apiAdminLabSet,
		'/api/admin/soccer-brain/get': apiBrainGet,
		'/api/admin/soccer-brain/status': apiBrainStatus,
		'/api/admin/soccer-brain/check': apiBrainCheck,
		'/api/admin/soccer-brain/save': apiBrainSave,
		'/api/admin/soccer-brain/history': apiBrainHistory,
		'/api/admin/soccer-brain/run': apiBrainRun
	};

	/* sbosvr_net.js の HTTP から呼ばれる。ここの API だけ受け持つ */
	function handleHttp(req, res, url) {
		if (acc() && url.indexOf('/api/soccer/lab/') === 0 && labHttp(req, res, url)) {
			return true;
		}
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
			if (url.indexOf('/api/admin/') === 0) {
				acc().withAdminCookie(body, req);		/* 管理ページのログインは Cookie */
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
