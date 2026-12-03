/* ========================================================================= */
/* sbosvr_pinball_lab.js													 */
/* ピンボール盤工房（/pinball-lab）の「提案」の入れ物（Emscripten の --pre-js で組み込む）	 */
/* ========================================================================= */
/*
 * プレイヤーがブラウザで作ったピンボールの盤（盤 JSON）を「提案」として受け取り、管理者が採用／見送りする。
 * 認証・保存・回数制限・管理画面の流儀はドット絵工房（sbosvr_kobo.js）に合わせてある。仕様は docs/pinball-lab.md。
 *
 * ・盤 JSON の検査は、段階 A の wasm（pinball_lab.wasm。C 側の PinballBoardJson.h と同じ検査）を Node から読み込んで行う。
 *   提案の厳密な検査＝PBJ_NAME_REQUIRED（範囲外・個数・型・すき間・名前なしを誤りとして断る）。通ったものだけ保存する。
 *   wasm は配信フォルダ（sbosvr_net.js の wwwDir）の pinball_lab.wasm と pinball-lab-core.js を使う
 *   （確認用の stub-server は Module['sboPinballLabWasm']・Module['sboPinballLabCore'] で場所を渡す）。
 * ・採用は、データ API の内部処理（sbosvr_data.js の ext.applyOne）で、サブゲーム情報に byType 6 の新しいレコードを
 *   detail.boardJson から作る（変更履歴・元に戻すに乗る）。台の「選べる盤」へ足す（tableId）のは任意。
 *
 * 保存先
 *   SBODATA/SboWebPinballLab.json   … 提案の一覧（盤の中身は入れない）
 *   SBODATA/pinball-lab/<id>.json   … 提案の盤 JSON（検査済みの正規の形）。取り下げたら消す
 * どちらも「別名で書いてから rename」。
 */
Module['sboPinballLab'] = (function () {
	var fs = require('fs');
	var path = require('path');
	var crypto = require('crypto');

	var MAX_BODY = 64 * 1024;		/* 受け取る JSON の大きさ（盤 JSON は 16KiB まで） */
	var MAX_PROPOSALS = 5000;		/* 残す提案の数 */
	var MAX_NOTE_BYTES = 200;		/* ひとこと（盤 JSON の description と同じ 200 バイト） */
	var MAX_REPLY = 1000;
	var MAX_NAME_BYTES = 31;		/* 盤の名前（盤 JSON の name・台の盤名の欄と同じ 31 バイト） */
	var AGREE_VERSION = 1;			/* 同意した文面の版 */
	var DAY = 24 * 60 * 60 * 1000;
	var BOARDS_MAX = 8;				/* 台の選べる盤の上限（byBoardCount） */

	/* 制限（Module['sboPinballLabLimits'] で変えられる。確認用の stub-server --fast が使う） */
	var LIM = {
		newInterval: 60 * 1000,		/* 提案は 1 アカウント 1 分に 1 件 */
		perDay: 5,					/* 1 日（取り下げた分も数える）の提案数 */
		pendingMax: 5				/* 「提案中」のまま置ける数 */
	};

	var store = null;
	var strStorePath = '';
	var strBoardDir = '';
	var checkerPromise = null;

	function acc() {
		return Module['sboAccount'];
	}

	function log(msg) {
		console.log('[pinball-lab] ' + msg);
	}

	/* ------------------------------------------------------------------ */
	/* 保存																	 */
	/* ------------------------------------------------------------------ */
	function load() {
		if (store) {
			return store;
		}
		var o = Module['sboPinballLabLimits'];
		if (o && typeof o === 'object') {
			Object.keys(o).forEach(function (k) {
				if (k in LIM) {
					LIM[k] = o[k];
				}
			});
		}
		var strDir = path.resolve(FS.cwd(), 'SBODATA');
		strStorePath = path.join(strDir, 'SboWebPinballLab.json');
		strBoardDir = path.join(strDir, 'pinball-lab');
		try {
			store = JSON.parse(fs.readFileSync(strStorePath, 'utf8'));
		} catch (e) {
			store = null;
		}
		if (!store || typeof store !== 'object') {
			store = {};
		}
		store.version = 1;
		store.proposals = Array.isArray(store.proposals) ? store.proposals : [];
		try {
			fs.mkdirSync(strBoardDir, { recursive: true });
		} catch (e) {
			console.error('[pinball-lab] 盤のフォルダを作れません: ' + e.message);
		}
		return store;
	}

	function save() {
		var tmp = strStorePath + '.tmp';
		try {
			fs.writeFileSync(tmp, JSON.stringify(store, null, '\t'));
			fs.renameSync(tmp, strStorePath);
		} catch (e) {
			console.error('[pinball-lab] 保存できません: ' + e.message);
		}
	}

	function newId() {
		return crypto.randomBytes(6).toString('hex');
	}

	function boardFile(id) {
		return path.join(strBoardDir, id + '.json');
	}

	function putBoard(id, strJson) {
		var f = boardFile(id);
		fs.writeFileSync(f + '.tmp', strJson);
		fs.renameSync(f + '.tmp', f);
	}

	function getBoard(id) {
		if (!/^[0-9a-f]{12}$/.test(id)) {
			return '';
		}
		try {
			return fs.readFileSync(boardFile(id), 'utf8');
		} catch (e) {
			return '';
		}
	}

	function delBoard(id) {
		if (!/^[0-9a-f]{12}$/.test(id)) {
			return;
		}
		try {
			fs.unlinkSync(boardFile(id));
		} catch (e) { /* 無ければそのまま */ }
	}

	function findIn(a, id) {
		for (var i = 0; i < a.length; i++) {
			if (a[i].id === id) {
				return a[i];
			}
		}
		return null;
	}

	/* ------------------------------------------------------------------ */
	/* 盤 JSON の検査（wasm）													 */
	/* ------------------------------------------------------------------ */
	/* wasm の橋渡し（pinball-lab-core.js）を 1 回だけ読み込む。読めなければ null（次の呼び出しでもう一度試す） */
	function getChecker() {
		if (!checkerPromise) {
			checkerPromise = new Promise(function (resolve) {
				var www = Module['sboNet'] && Module['sboNet'].wwwDir ? Module['sboNet'].wwwDir() : '';
				var strWasm = Module['sboPinballLabWasm'] || path.join(www, 'pinball_lab.wasm');
				var strCore = Module['sboPinballLabCore'] || path.join(www, 'pinball-lab-core.js');
				var Core = require(path.resolve(strCore));
				Core.load(fs.readFileSync(strWasm)).then(resolve, function (e) {
					console.error('[pinball-lab] wasm を読み込めません: ' + (e && e.message || e));
					resolve(null);
				});
			}).catch(function (e) {
				console.error('[pinball-lab] 検査の準備に失敗: ' + (e && e.message || e));
				return null;
			}).then(function (api) {
				if (!api) {
					checkerPromise = null;
				}
				return api;
			});
		}
		return checkerPromise;
	}

	/* 盤の同一性：名前・作者・ひとことを除いた、正規の盤 JSON の SHA-256 */
	function hashOf(obj) {
		var o = JSON.parse(JSON.stringify(obj));
		delete o.name;
		delete o.author;
		delete o.description;
		return crypto.createHash('sha256').update(JSON.stringify(o)).digest('hex');
	}

	/* 使う部品（バンパー・ターゲット・狙い的・ランプ・ロールオーバー・スリングショット。「使わない」を除く）の数。盤 JSON は 0 個でも読めるが、提案は 1 つ以上（盤工房の画面と同じ決まり） */
	var EMPTY_BOARD_MSG = '部品を 1 つ以上置いてください';
	function partCount(strJson) {
		var o;
		try {
			o = JSON.parse(strJson);
		} catch (e) {
			return 0;
		}
		var n = 0;
		['bumpers', 'targets', 'aims', 'ramps', 'rollovers', 'slings'].forEach(function (k) {
			if (Array.isArray(o[k])) {
				n += o[k].filter(function (p) { return p && !p.off; }).length;
			}
		});
		return n;
	}
	/* 提案の厳密な検査（PBJ_NAME_REQUIRED。範囲外・すき間などは誤り）。通れば正規の形とハッシュ、だめなら日本語の理由 */
	function inspect(api, strJson) {
		var C = api.C;
		var r = api.check(strJson, C.JSON_NAME_REQUIRED);
		if (!r.ok) {
			return { ok: false, text: r.text };
		}
		var l = api.load(strJson, C.JSON_NAME_REQUIRED);
		if (!l.ok) {
			return { ok: false, text: l.text };
		}
		var t = api.toJson();
		if (!t.ok) {
			return { ok: false, text: t.text };
		}
		if (partCount(t.text) === 0) {		/* 正規の形（aims・ramps も必ず 2 個入る。rollovers・slings は 1 つ以上ある盤だけ入る）で数える */
			return { ok: false, text: EMPTY_BOARD_MSG };
		}
		return { ok: true, canonical: t.text, hash: hashOf(JSON.parse(t.text)) };
	}

	/* 管理者に見せる検査（厳密な検査の今の結果と、丸めて読んだ時の警告） */
	function recheck(api, strJson) {
		var C = api.C;
		var s = inspect(api, strJson);		/* 部品ゼロの盤は通らない（inspect と同じ決まり） */
		var w = api.check(strJson, C.JSON_CLAMP | C.JSON_GAP_WARN);
		return { strictOk: s.ok, strictText: s.ok ? '' : s.text, warnings: w.ok ? w.warnings : [], readable: w.ok, readText: w.ok ? '' : w.text };
	}

	/* ------------------------------------------------------------------ */
	/* HTTP の下請け															 */
	/* ------------------------------------------------------------------ */
	function reply(res, status, obj) {
		acc().reply(res, status, obj);
	}

	function readJson(req, nMaxBody, cb) {
		var aBuf = [], nSize = 0, bOver = false;
		req.on('data', function (buf) {
			nSize += buf.length;
			if (nSize > nMaxBody) {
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

	/* 本文をそろえる（kobo と同じ。制御文字は除き、前後の空白は詰める）。1 行にする時は改行を空白に。長すぎる（文字数）なら null */
	function cleanLine(v, nMax) {
		var s = String(v == null ? '' : v).replace(/\r\n?|\n/g, ' ')
			.replace(/[\u0000-\u0008\u000B-\u001F\u007F​-‏‪-‮⁦-⁩]/g, '')
			.replace(/\t/g, ' ')
			.trim();
		return Array.from(s).length > nMax ? null : s;
	}

	function cleanText(v, nMax) {
		var s = String(v == null ? '' : v).replace(/\r\n?/g, '\n')
			.replace(/[\u0000-\u0008\u000B-\u001F\u007F​-‏‪-‮⁦-⁩]/g, '')
			.replace(/\t/g, '    ')
			.replace(/\n{4,}/g, '\n\n\n')
			.trim();
		return Array.from(s).length > nMax ? null : s;
	}

	function bytes(s) {
		return Buffer.byteLength(s, 'utf8');
	}

	/* ------------------------------------------------------------------ */
	/* 見せ方																	 */
	/* ------------------------------------------------------------------ */
	function nameOf(account, strStored, cache) {
		if (!(account in cache)) {
			var info = acc().accInfo(account);
			cache[account] = info && info.name ? info.name : '';
		}
		return cache[account] || strStored || '';
	}

	/* 提案者本人に見せる（匿名でも自分の名前は見える）。盤の JSON は開き直して続きから編集するために付ける */
	function myView(p, cache, bWithBoard) {
		var o = {
			id: p.id, title: p.title, note: p.note || '', anonymous: !!p.anonymous,
			authorName: nameOf(p.account, p.name, cache),
			status: p.status, reply: p.reply || '', replyAt: p.replyAt || 0,
			at: p.at, decidedAt: p.decidedAt || 0
		};
		if (p.status === 'adopted') {
			o.adoptedName = p.adoptedName || p.title;
		}
		if (bWithBoard) {
			o.board = getBoard(p.id);
		}
		return o;
	}

	/* 管理者に見せる（提案者のアカウント・今のキャラ名・ip。匿名でも分かる）。同じ盤の別の提案（dupOf）も */
	function adminView(p, cache) {
		var o = myView(p, cache, false);
		o.account = p.account;
		o.charName = nameOf(p.account, p.name, cache);
		o.postedName = p.name;
		o.ip = p.ip || '';
		o.hash = p.hash || '';
		o.subGameId = p.subGameId == null ? -1 : p.subGameId;
		o.tableId = p.tableId == null ? -1 : p.tableId;
		o.historyId = p.historyId || 0;
		o.dupOf = (store.proposals || []).filter(function (q) {
			return q !== p && q.hash && q.hash === p.hash && q.status !== 'withdrawn';
		}).map(function (q) { return q.id; });
		return o;
	}

	/*
	 * みんなに見せる形（採用された盤の名前と作者だけ。匿名は作者を出さない）。
	 * 将来、公開する時のための形で、いまはどの API にも繋いでいない（採用された盤を誰にも見せない）。
	 */
	function publicView(p, cache) {
		if (p.status !== 'adopted') {
			return null;
		}
		return {
			id: p.id, name: p.adoptedName || p.title, anonymous: !!p.anonymous,
			author: p.anonymous ? '' : nameOf(p.account, p.name, cache),
			subGameId: p.subGameId == null ? -1 : p.subGameId, adoptedAt: p.decidedAt || 0
		};
	}

	/* ------------------------------------------------------------------ */
	/* 数え・制限（kobo の limitError と同じ考え方）								 */
	/* ------------------------------------------------------------------ */
	/* 制限に掛かるなら {error, ...} を返す。大丈夫なら null。取り下げた提案も 1 日は残る（pruneWithdrawn）ので、保存した提案だけ数えればよい */
	function limitError(strAcc) {
		var now = Date.now(), nDay = 0, nLast = 0;
		store.proposals.forEach(function (p) {
			if (p.account === strAcc) {
				if (now - p.at < DAY) {
					nDay++;
				}
				nLast = Math.max(nLast, p.at);
			}
		});
		if (nDay >= LIM.perDay) {
			return { error: 'too_many', max: LIM.perDay };
		}
		var nWait = nLast + LIM.newInterval - now;
		if (LIM.newInterval && nWait > 0) {
			return { error: 'wait', waitSeconds: Math.ceil(nWait / 1000) };
		}
		return null;
	}

	/* 取り下げた提案は 1 日たったら消す（それまでは 1 日の回数のために印だけ残す） */
	function pruneWithdrawn() {
		var now = Date.now();
		store.proposals = store.proposals.filter(function (p) {
			return p.status !== 'withdrawn' || now - (p.withdrawnAt || p.at) < DAY;
		});
	}

	/* ------------------------------------------------------------------ */
	/* 共通の確認																 */
	/* ------------------------------------------------------------------ */
	function player(body, res, bNeedChar) {
		var info = acc().tokenInfo(str(body.token, 128));
		if (!info) {
			reply(res, 401, { error: 'invalid_token' });
			return null;
		}
		if (bNeedChar && !info.name) {
			reply(res, 200, { error: 'no_char' });
			return null;
		}
		return info;
	}

	function checkAdmin(body, res) {
		if (!acc().isAdminSession(body.session)) {
			reply(res, 401, { error: 'session' });
			return false;
		}
		return true;
	}

	/* 検査の準備ができたら fn(api) を呼ぶ。wasm が使えなければ 503 を返す */
	function withChecker(res, fn) {
		getChecker().then(function (api) {
			if (!api) {
				reply(res, 503, { error: 'checker' });
				return;
			}
			try {
				fn(api);
			} catch (e) {
				console.error('[pinball-lab] 失敗: ' + (e && e.stack || e));
				reply(res, 500, { error: 'internal' });
			}
		});
	}

	/* ------------------------------------------------------------------ */
	/* プレイヤーの API														 */
	/* ------------------------------------------------------------------ */
	function apiMe(body, req, res) {
		var info = player(body, res, false);
		if (!info) {
			return;
		}
		reply(res, 200, { account: info.account, name: info.name || '', canPost: !!info.name, admin: false });
	}

	/* 提案する。盤は検査（厳密）を通ったものだけ保存。名前・ひとこと・作者は送られた値で盤 JSON に入れ直す（作者は空） */
	function apiPropose(body, req, res) {
		var info = player(body, res, true);
		if (!info) {
			return;
		}
		load();
		if (body.agree !== true) {
			reply(res, 200, { error: 'agree' });
			return;
		}
		var obj = body.board;
		if (typeof obj === 'string') {
			if (obj.length > 32 * 1024) {
				reply(res, 200, { error: 'long', what: 'board' });
				return;
			}
			try {
				obj = JSON.parse(obj);
			} catch (e) {
				reply(res, 200, { error: 'bad_board', message: '盤の JSON として読めません。' });
				return;
			}
		}
		if (!obj || typeof obj !== 'object' || Array.isArray(obj)) {
			reply(res, 200, { error: 'bad_board', message: '盤の JSON が必要です。' });
			return;
		}
		var strName = cleanLine(body.name != null ? body.name : obj.name, 100);
		var strNote = cleanLine(body.note, 200);
		if (strName === null || bytes(strName) > MAX_NAME_BYTES) {
			reply(res, 200, { error: 'long', what: 'name', maxBytes: MAX_NAME_BYTES });
			return;
		}
		if (strNote === null || bytes(strNote) > MAX_NOTE_BYTES) {
			reply(res, 200, { error: 'long', what: 'note', maxBytes: MAX_NOTE_BYTES });
			return;
		}
		obj.name = strName;
		obj.author = '';		/* 作者はクライアントに名乗らせない（表示はアカウントのキャラ名か匿名） */
		obj.description = strNote;
		pruneWithdrawn();
		var e = limitError(info.account);
		if (!e && store.proposals.length >= MAX_PROPOSALS) {
			e = { error: 'too_many' };
		}
		if (!e) {
			var nPending = store.proposals.filter(function (p) { return p.account === info.account && p.status === 'pending'; }).length;
			if (nPending >= LIM.pendingMax) {
				e = { error: 'pending_max', max: LIM.pendingMax };
			}
		}
		if (e) {
			reply(res, 200, e);
			return;
		}
		withChecker(res, function (api) {
			var r = inspect(api, JSON.stringify(obj));
			if (!r.ok) {
				reply(res, 200, { error: 'bad_board', message: r.text });
				return;
			}
			/* 同じ盤（名前・作者・ひとこと以外が同じ）。自分の提案中・採用済みの盤と同じなら断る（別の人の提案中は受けて管理者に知らせる） */
			var dup = null;
			store.proposals.forEach(function (p) {
				if (p.hash !== r.hash || p.status === 'withdrawn') {
					return;
				}
				if (p.status === 'adopted' || (p.status === 'pending' && p.account === info.account)) {
					dup = dup || p;
				}
			});
			if (dup) {
				reply(res, 200, { error: 'duplicate', mine: dup.account === info.account, status: dup.status });
				return;
			}
			var p = {
				id: newId(), account: info.account, name: info.name, anonymous: !!body.anonymous,
				title: strName, note: strNote, hash: r.hash,
				status: 'pending', reply: '', replyAt: 0, agree: AGREE_VERSION,
				at: Date.now(), decidedAt: 0, ip: acc().clientIp(req)
			};
			try {
				putBoard(p.id, r.canonical);
			} catch (err) {
				console.error('[pinball-lab] 盤を保存できません: ' + err.message);
				reply(res, 500, { error: 'internal' });
				return;
			}
			store.proposals.push(p);
			save();
			log('提案: ' + p.id + ' ' + info.account + ' 「' + strName + '」');
			reply(res, 200, { ok: true, proposal: myView(p, {}, false) });
		});
	}

	/* 自分の提案の一覧（状態・管理者の返事。盤の JSON つき＝開き直して続きから）。新しい順 */
	function apiMy(body, req, res) {
		var info = player(body, res, false);
		if (!info) {
			return;
		}
		load();
		var cache = {};
		var a = store.proposals.filter(function (p) { return p.account === info.account && p.status !== 'withdrawn'; }).reverse().slice(0, 50);
		reply(res, 200, { proposals: a.map(function (p) { return myView(p, cache, true); }), limits: { perDay: LIM.perDay, pendingMax: LIM.pendingMax } });
	}

	/* 取り下げ（自分の・提案中だけ）。盤と中身は消し、1 日の回数のための印だけ残す */
	function apiWithdraw(body, req, res) {
		var info = player(body, res, false);
		if (!info) {
			return;
		}
		load();
		var p = findIn(store.proposals, str(body.id, 32));
		if (!p || p.account !== info.account || p.status === 'withdrawn') {
			reply(res, 404, { error: 'not_found' });
			return;
		}
		if (p.status !== 'pending') {
			reply(res, 200, { error: 'not_allowed', status: p.status });
			return;
		}
		delBoard(p.id);
		p.title = '';
		p.note = '';
		p.reply = '';
		p.hash = '';
		p.status = 'withdrawn';
		p.withdrawnAt = Date.now();
		save();
		log('提案を取り下げた: ' + p.id + ' ' + info.account);
		reply(res, 200, { ok: true });
	}

	/* ------------------------------------------------------------------ */
	/* 管理者の API（ログインは /api/admin/login と同じ。Cookie でもよい）				 */
	/* ------------------------------------------------------------------ */
	function apiAdminList(body, req, res) {
		if (!checkAdmin(body, res)) {
			return;
		}
		load();
		var cache = {};
		var a = store.proposals.filter(function (p) {
			return p.status !== 'withdrawn' && (!body.status || p.status === body.status);
		}).reverse();
		reply(res, 200, {
			proposals: a.map(function (p) { return adminView(p, cache); }),
			counts: { pending: store.proposals.filter(function (p) { return p.status === 'pending'; }).length }
		});
	}

	/* 1 件の詳細：盤 JSON と今の検査の結果つき（/pinball-lab?proposal=<id> の試し打ちもこれで盤を読む） */
	function apiAdminGet(body, req, res) {
		if (!checkAdmin(body, res)) {
			return;
		}
		load();
		var p = findIn(store.proposals, str(body.id, 32));
		if (!p || p.status === 'withdrawn') {
			reply(res, 404, { error: 'not_found' });
			return;
		}
		var strBoard = getBoard(p.id);
		var o = adminView(p, {});
		o.board = strBoard;
		withChecker(res, function (api) {
			o.check = strBoard ? recheck(api, strBoard) : { strictOk: false, strictText: '盤のファイルがありません', warnings: [], readable: false };
			reply(res, 200, { ok: true, proposal: o });
		});
	}

	/* 採用：サブゲーム情報（byType 6）に盤を足す。tableId があれば、その台（byType 6）の選べる盤にも足す */
	function adopt(p, body, res, api) {
		var data = Module['sboData'] && Module['sboData'].ext;
		if (!data || !data.applyOne) {
			reply(res, 503, { error: 'data_unavailable' });
			return;
		}
		var strName = cleanLine(body.name != null ? body.name : (p.adoptedName || p.title), 100);
		if (strName === null || !strName || bytes(strName) > MAX_NAME_BYTES) {
			reply(res, 200, { error: 'long', what: 'name', maxBytes: MAX_NAME_BYTES });
			return;
		}
		var strOld = getBoard(p.id);
		var obj;
		try {
			obj = JSON.parse(strOld);
		} catch (e) {
			reply(res, 200, { error: 'bad_board', message: '盤のファイルを読めません。' });
			return;
		}
		obj.name = strName;
		var r = inspect(api, JSON.stringify(obj));
		if (!r.ok) {
			reply(res, 200, { error: 'bad_board', message: r.text });
			return;
		}
		var nTable = body.tableId == null || body.tableId === '' ? -1 : Number(body.tableId);
		if (nTable !== -1 && (!isFinite(nTable) || Math.floor(nTable) !== nTable || nTable < 0)) {
			reply(res, 200, { error: 'bad_table' });
			return;
		}
		var strNote = '盤工房の提案 ' + p.id + '「' + strName + '」を採用';
		var out;
		try {
			out = data.applyOne('subGame', 0, { byType: 6, detail: { boardJson: r.canonical } }, true, '盤工房の採用', strNote);
		} catch (e) {
			reply(res, 200, { error: 'adopt_failed', message: e && e.message ? e.message : String(e) });
			return;
		}
		p.status = 'adopted';
		p.adoptedName = strName;
		p.subGameId = out.id;
		p.historyId = out.historyId;
		p.decidedAt = Date.now();
		var strReply = body.reply != null ? cleanText(body.reply, MAX_REPLY) : null;
		if (strReply !== null) {
			p.reply = strReply;
			p.replyAt = strReply ? Date.now() : 0;
		}
		var tableError = '';
		if (nTable !== -1) {
			try {
				addToTable(data, nTable, out.id, strName, p);
			} catch (e) {
				tableError = e && e.message ? e.message : String(e);
			}
		}
		save();
		log('採用: ' + p.id + ' → subGame ' + out.id + (nTable !== -1 ? ' 台 ' + nTable + (tableError ? '（台へは足せず: ' + tableError + '）' : '') : ''));
		reply(res, 200, { ok: true, proposal: adminView(p, {}), subGameId: out.id, historyId: out.historyId, tableError: tableError || undefined });
	}

	/* 台（byType 6 の subGame）の「選べる盤」に足す。0 件の台は、台自身の盤を 1 番目（もとの盤）に残してから足す */
	function addToTable(data, nTable, nNew, strName, p) {
		var rec = data.getRecord('subGame', nTable);
		if (!rec || rec.byType !== 6) {
			throw new Error('台の番号 ' + nTable + ' はピンボール（byType 6）のサブゲームではありません');
		}
		var d = rec.detail || {};
		var n = Number(d.byBoardCount) || 0;
		var aInfo = (Array.isArray(d.awBoardInfo) ? d.awBoardInfo.slice(0, BOARDS_MAX) : []);
		while (aInfo.length < BOARDS_MAX) {
			aInfo.push(0);
		}
		var changes = {};
		if (n === 0) {
			aInfo[0] = nTable;
			changes.szBoardName1 = 'もとの盤';
			n = 1;
		}
		if (n >= BOARDS_MAX) {
			throw new Error('この台の選べる盤は ' + BOARDS_MAX + ' 件までです');
		}
		aInfo[n] = nNew;
		changes['szBoardName' + (n + 1)] = strName;
		changes.byBoardCount = n + 1;
		changes.awBoardInfo = aInfo;
		var out = data.applyOne('subGame', nTable, { detail: changes }, false, '盤工房の採用',
			'盤工房の提案 ' + p.id + ' の盤（サブゲーム ' + nNew + '）を台 ' + nTable + ' の選べる盤に追加');
		p.tableId = nTable;
		p.tableHistoryId = out.historyId;
	}

	/* 採用・見送り・返事の書き直し・見送りの取り消し */
	function apiAdminDecide(body, req, res) {
		if (!checkAdmin(body, res)) {
			return;
		}
		load();
		var p = findIn(store.proposals, str(body.id, 32));
		if (!p || p.status === 'withdrawn') {
			reply(res, 404, { error: 'not_found' });
			return;
		}
		var strAction = str(body.action, 16);
		if (strAction === 'adopt') {
			if (p.status !== 'pending' && p.status !== 'declined') {
				reply(res, 200, { error: 'not_allowed', status: p.status });
				return;
			}
			withChecker(res, function (api) { adopt(p, body, res, api); });
			return;
		}
		if (strAction === 'decline') {
			if (p.status !== 'pending') {
				reply(res, 200, { error: 'not_allowed', status: p.status });
				return;
			}
			var strWhy = cleanText(body.reply, MAX_REPLY);
			if (strWhy === null) {
				reply(res, 200, { error: 'long', what: 'reply', maxLength: MAX_REPLY });
				return;
			}
			if (!strWhy) {
				reply(res, 200, { error: 'empty' });		/* 見送りには理由・返事を書く */
				return;
			}
			p.status = 'declined';
			p.reply = strWhy;
			p.replyAt = Date.now();
			p.decidedAt = p.replyAt;
		} else if (strAction === 'reply') {
			var strText = cleanText(body.reply, MAX_REPLY);
			if (strText === null) {
				reply(res, 200, { error: 'long', what: 'reply', maxLength: MAX_REPLY });
				return;
			}
			p.reply = strText;
			p.replyAt = strText ? Date.now() : 0;
		} else if (strAction === 'reopen') {
			if (p.status !== 'declined') {
				reply(res, 200, { error: 'not_allowed', status: p.status });
				return;
			}
			p.status = 'pending';
			p.decidedAt = 0;
		} else {
			reply(res, 200, { error: 'not_allowed' });
			return;
		}
		save();
		log('管理者が提案を更新: ' + p.id + ' ' + strAction + ' → ' + p.status);
		reply(res, 200, { ok: true, proposal: adminView(p, {}) });
	}

	var API = {
		'/api/pinball-lab/me': apiMe,
		'/api/pinball-lab/propose': apiPropose,
		'/api/pinball-lab/my': apiMy,
		'/api/pinball-lab/withdraw': apiWithdraw,
		'/api/admin/pinball-lab/list': apiAdminList,
		'/api/admin/pinball-lab/get': apiAdminGet,
		'/api/admin/pinball-lab/decide': apiAdminDecide
	};

	/* sbosvr_net.js の HTTP から呼ばれる。ここの API だけ受け持つ（ほかは次へ） */
	function handleHttp(req, res, url) {
		var fn = API[url];
		if (!fn || !acc()) {
			return false;
		}
		if (req.method !== 'POST') {
			reply(res, 405, { error: 'method' });
			return true;
		}
		var bAdmin = url.indexOf('/api/admin/') === 0;
		readJson(req, MAX_BODY, function (body) {
			if (!body) {
				reply(res, 400, { error: 'json' });
				return;
			}
			if (bAdmin) {
				acc().withAdminCookie(body, req);		/* 管理ページのログインは Cookie */
			}
			try {
				fn(body, req, res);
			} catch (e) {
				console.error('[pinball-lab] ' + url + ' で失敗: ' + (e && e.stack || e));
				reply(res, 500, { error: 'internal' });
			}
		});
		return true;
	}

	return {
		handleHttp: handleHttp,
		publicView: function (p, cache) { return publicView(p, cache || {}); },
		AGREE_VERSION: AGREE_VERSION
	};
})();
