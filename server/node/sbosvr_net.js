/* ========================================================================= */
/* sbosvr_net.js																 */
/* Node.js 版サーバーの通信・HTTP（Emscripten の --pre-js で組み込む）			 */
/* ========================================================================= */
/*
 * Windows 版の SboSvr は TCP（既定 2004 番）だけを受けていた。Node.js 版では
 *   - TCP           … Windows 版クライアント（SboCli.exe）用。ゲームの INI のポート
 *   - HTTP          … ブラウザ版クライアントのファイル（out/web/dist）を配る
 *   - WebSocket     … ブラウザ版クライアントのゲーム通信（HTTP と同じポートの /ws）
 * を 1 つのプロセスで受ける。WebSocket の中身は TCP と同じバイト列
 * （8 バイトのヘッダ + 本体）なので、C 側（CUraraSockTCP_svr.cpp）は区別しない。
 *
 * C 側とのやり取り
 *   C → JS : Module.sboNet.listen / send / close / closeAll
 *   JS → C : _SboSockOnAccept(接続番号, IP) → スロット番号（満員なら -1）
 *            _SboSockOnData(スロット番号, ポインタ, 長さ)
 *            _SboSockOnClose(スロット番号)
 * HTTP のポートと配るフォルダは C の main が Module.sboNet.config() で渡す。
 */
Module['sboNet'] = (function () {
	var net = require('net');
	var http = require('http');
	var fs = require('fs');
	var path = require('path');
	var crypto = require('crypto');
	var zlib = require('zlib');

	var aConn = {};			/* 接続番号 → { sock, ws, slot, closing } */
	var nNextConn = 1;
	var aServer = [];
	var nHttpPort = 0;
	var strWwwDir = '';
	/* WebSocket の 1 メッセージの上限（ゲーム側のパケット上限 4MB＋ヘッダに余裕を持たせた値） */
	var WS_MAX_MESSAGE = 4 * 1024 * 1024 + 1024;

	/* 接続の上限（改造クライアント・BOT 対策）。環境変数で変えられる。0 以下は「制限しない」 */
	function envNum(name, def) {
		var v = parseInt(process.env[name], 10);
		return isNaN(v) ? def : v;
	}
	var LIM_IP_CONN = envNum('SBO2003_MAX_CONN_PER_IP', 8);				/* 同じ IP からの同時接続数 */
	var LIM_FIRST_SEC = envNum('SBO2003_FIRST_DATA_SEC', 60);			/* つないでから最初のデータまで */
	var LIM_IDLE_SEC = envNum('SBO2003_IDLE_SEC', 180);					/* 最後に受け取ってから（裏タブの間引きを考えて長め） */
	var LIM_RECV_PKTS = envNum('SBO2003_MAX_RECV_PKTS', 200);			/* 1 秒あたりの受信パケット数 */
	var LIM_RECV_BYTES = envNum('SBO2003_MAX_RECV_BYTES', 256 * 1024);	/* 1 秒あたりの受信バイト数 */
	var LIM_RECV_SECS = 3;												/* 上の上限を何秒続けて超えたら切るか */
	var LIM_SEND_QUEUE = envNum('SBO2003_MAX_SEND_QUEUE', 8 * 1024 * 1024);	/* 送信待ちのバイト数 */
	var aIpCount = Object.create(null);		/* IP → 同時接続数 */

	var MIME = {
		'.html': 'text/html; charset=utf-8',
		'.js': 'text/javascript; charset=utf-8',
		'.wasm': 'application/wasm',
		'.data': 'application/octet-stream',
		'.css': 'text/css; charset=utf-8',
		'.png': 'image/png',
		'.webp': 'image/webp',
		'.ico': 'image/x-icon',
		'.json': 'application/json',
		'.m4a': 'audio/mp4',		/* 音声 BGM（bgm/audio/） */
		'.ogg': 'audio/ogg'			/* 環境音（ambient/） */
	};
	/* Range リクエストに答えるファイル（Safari の audio 要素は Range が無いと鳴らせない） */
	var RANGE_EXT = { '.m4a': 1 };

	function log(msg) {
		console.log('[net] ' + msg);
	}

	/* IPv6 アドレス文字列を 16 バイトにする（::ffff:a.b.c.d や末尾 IPv4 表記も扱う）。読めなければ null */
	function ipv6Bytes(addr) {
		addr = String(addr).replace(/%.*$/, '').toLowerCase();
		if (!net.isIPv6(addr)) {
			return null;
		}
		var m = /^(.*:)(\d+\.\d+\.\d+\.\d+)$/.exec(addr);
		if (m) {
			var q = m[2].split('.').map(Number);
			addr = m[1] + ((q[0] << 8) | q[1]).toString(16) + ':' + ((q[2] << 8) | q[3]).toString(16);
		}
		var halves = addr.split('::');
		var head = halves[0] ? halves[0].split(':') : [];
		var tail = halves.length > 1 && halves[1] ? halves[1].split(':') : [];
		var groups = head;
		if (halves.length > 1) {
			var nZero = 8 - head.length - tail.length;
			groups = head.slice();
			for (var i = 0; i < nZero; i++) {
				groups.push('0');
			}
			groups = groups.concat(tail);
		}
		if (groups.length !== 8) {
			return null;
		}
		var b = Buffer.alloc(16);
		for (var j = 0; j < 8; j++) {
			b.writeUInt16BE(parseInt(groups[j], 16) & 0xffff, j * 2);
		}
		return b;
	}

	/* IP 文字列 → in_addr.s_addr と同じ並び（リトルエンディアンの DWORD）。
	   ・IPv4（::ffff: 付きも）はそのまま
	   ・それ以外の IPv6 は、上位 64 ビット（/64＝同じ家庭・端末の回線単位）をハッシュして
	     240.0.0.0/4（クラスE。実在しない範囲）に入れる。C++ 側の IP ごとの制限が /64 単位で効く
	   ・読めなければ 0 */
	function addrToDword(addr) {
		addr = String(addr || '');
		if (addr === '::1') {
			addr = '127.0.0.1';
		}
		var b = ipv6Bytes(addr);
		if (b) {
			var bMapped = true;
			for (var i = 0; i < 10; i++) {
				if (b[i] !== 0) {
					bMapped = false;
				}
			}
			if (bMapped && b[10] === 255 && b[11] === 255) {
				addr = b[12] + '.' + b[13] + '.' + b[14] + '.' + b[15];
			} else {
				var h = crypto.createHash('sha256').update(b.slice(0, 8)).digest();
				return (((h[0] & 15) | 240) | (h[1] << 8) | (h[2] << 16) | (h[3] << 24)) >>> 0;
			}
		}
		addr = addr.replace(/^::ffff:/i, '');
		var a = addr.split('.');
		if (a.length !== 4) {
			return 0;
		}
		return ((a[0] & 255) | ((a[1] & 255) << 8) | ((a[2] & 255) << 16) | ((a[3] & 255) << 24)) >>> 0;
	}

	/* 接続スロット番号の接続の IP 文字列（::ffff: は外す）。見つからなければ空。管理者 API だけで使う */
	function ipOfSlot(slot) {
		for (var id in aConn) {
			if (aConn[id].slot === slot) {
				return String(aConn[id].addr || '').replace(/^::ffff:(?=\d+\.)/i, '');
			}
		}
		return '';
	}

	/* 接続の利用環境 {os, browser, device}（統計用。sbosvr_stats.js が User-Agent を分類する。
	   生の User-Agent は残さない）。ua が null なら Windows 版ソフト（TCP） */
	function statsEnv(ua, bTouch) {
		var st = Module['sboStats'];
		if (!st) {
			return null;
		}
		return ua === null ? st.nativeEnv() : st.classifyEnv(ua, bTouch);
	}

	/* 接続スロット番号（プレイヤー ID - 100000）の接続の利用環境。見つからなければ null */
	function envOfSlot(slot) {
		for (var id in aConn) {
			if (aConn[id].slot === slot) {
				return aConn[id].env || null;
			}
		}
		return null;
	}

	/* 新しい接続を C 側に知らせる。満員なら閉じる */
	function accept(conn) {
		/* 同じ IP からの同時接続数に上限を設ける（自分のマシン宛ての接続は手前のプロキシ経由なので数えない） */
		var ip = conn.addr.trim()
			.replace(/^\[([^\]]+)\](?::\d+)?$/, '$1')
			.replace(/^::ffff:(?=\d+\.)/i, '')
			.replace(/^(\d+\.\d+\.\d+\.\d+):\d+$/, '$1');
		if (!/^(127\.|::1$)/.test(ip)) {
			if (LIM_IP_CONN > 0 && (aIpCount[ip] || 0) >= LIM_IP_CONN) {
				log('同じ IP からの接続が多いため切断: ' + ip);
				conn.kill();
				return false;
			}
			aIpCount[ip] = (aIpCount[ip] || 0) + 1;
			conn.ipCountKey = ip;
		}
		conn.tConnect = conn.tLast = Date.now();
		conn.nPkts = conn.nBytes = conn.nOver = 0;
		var id = nNextConn++;
		aConn[id] = conn;
		conn.id = id;
		var slot = _SboSockOnAccept(id, addrToDword(conn.addr));
		if (slot < 0) {
			log('満員のため切断: ' + conn.addr);
			delete aConn[id];
			conn.kill();
			return false;
		}
		conn.slot = slot;
		log('接続: ' + conn.addr + ' (' + conn.kind + ', ID:' + (100000 + slot) + ')');
		return true;
	}

	/* 接続ごとの受信量を数える（上限は watchdog が見る） */
	function countRecv(conn, nBytes, nPkts) {
		conn.nBytes += nBytes;
		conn.nPkts += nPkts;
		conn.tLast = Date.now();
		conn.gotData = true;
	}

	/* 1 秒ごとに全接続を見て、上限を超えた接続を切る */
	function watchdog() {
		var now = Date.now();
		for (var id in aConn) {
			var c = aConn[id];
			var why = '';
			if (c.closing || !c.tConnect) {
				continue;
			}
			if ((LIM_RECV_PKTS > 0 && c.nPkts > LIM_RECV_PKTS) || (LIM_RECV_BYTES > 0 && c.nBytes > LIM_RECV_BYTES)) {
				if (++c.nOver >= LIM_RECV_SECS) {
					why = '受信が多すぎる';
				}
			} else {
				c.nOver = 0;
			}
			c.nPkts = c.nBytes = 0;
			if (!why && LIM_FIRST_SEC > 0 && !c.gotData && now - c.tConnect > LIM_FIRST_SEC * 1000) {
				why = '最初のデータが来ない';
			}
			if (!why && LIM_IDLE_SEC > 0 && now - c.tLast > LIM_IDLE_SEC * 1000) {
				why = '長い間何も届かない';
			}
			if (!why && LIM_SEND_QUEUE > 0 && c.sock && c.sock.writableLength > LIM_SEND_QUEUE) {
				why = '送信待ちが溜まっている';
			}
			if (why) {
				log('切断（' + why + '）: ' + c.addr + ' (ID:' + (100000 + c.slot) + ')');
				c.kill();
			}
		}
	}
	setInterval(watchdog, 1000).unref();

	/* The C++ receive handler consumes the bytes synchronously. Keep one
	   bounded scratch buffer and use temporary storage for larger or nested calls. */
	var RECV_SCRATCH_SIZE = 64 * 1024;
	var pRecvScratch = 0;
	var bRecvScratchInUse = false;

	function onData(conn, buf) {
		if (conn.slot < 0 || conn.closing || buf.length === 0) {
			return;
		}
		var bScratch = buf.length <= RECV_SCRATCH_SIZE && !bRecvScratchInUse;
		var p = bScratch ? (pRecvScratch || (pRecvScratch = _malloc(RECV_SCRATCH_SIZE))) : _malloc(buf.length);
		if (bScratch) {
			bRecvScratchInUse = true;
		}
		try {
			HEAPU8.set(buf, p);
			_SboSockOnData(conn.slot, p, buf.length);
		} finally {
			if (bScratch) {
				bRecvScratchInUse = false;
			} else {
				_free(p);
			}
		}
	}

	/* 相手から切られた */
	function onClose(conn) {
		var ip = conn.ipCountKey;
		if (ip !== undefined) {
			delete conn.ipCountKey;
			if (--aIpCount[ip] <= 0) {
				delete aIpCount[ip];
			}
		}
		if (aConn[conn.id] !== conn) {
			return;
		}
		delete aConn[conn.id];
		if (!conn.closing && conn.slot >= 0) {
			log('切断: ' + conn.addr + ' (ID:' + (100000 + conn.slot) + ')');
			_SboSockOnClose(conn.slot);
		}
	}

	/* ------------------------------------------------------------------ */
	/* TCP（Windows 版クライアント）											 */
	/* ------------------------------------------------------------------ */
	function onTcp(sock) {
		sock.setNoDelay(true);
		var conn = {
			kind: 'TCP', sock: sock, addr: String(sock.remoteAddress || '').replace(/^::ffff:/, ''), slot: -1, closing: false,
			env: statsEnv(null, false),		/* Windows 版ソフト */
			send: function (u8) { sock.write(u8); },
			end: function () { sock.end(); },
			kill: function () { sock.destroy(); }
		};
		sock.on('data', function (buf) { countRecv(conn, buf.length, 1); onData(conn, buf); });
		sock.on('error', function () {});
		sock.on('close', function () { onClose(conn); });
		accept(conn);
	}

	/* ------------------------------------------------------------------ */
	/* WebSocket（ブラウザ版クライアント）										 */
	/* ------------------------------------------------------------------ */
	function wsFrame(opcode, payload) {
		var len = payload.length, head;
		if (len < 126) {
			head = Buffer.from([0x80 | opcode, len]);
		} else if (len < 65536) {
			head = Buffer.from([0x80 | opcode, 126, len >> 8, len & 255]);
		} else {
			head = Buffer.alloc(10);
			head[0] = 0x80 | opcode;
			head[1] = 127;
			head.writeUInt32BE(Math.floor(len / 4294967296), 2);
			head.writeUInt32BE(len >>> 0, 6);
		}
		return Buffer.concat([head, Buffer.from(payload)]);
	}

	function onUpgrade(req, sock, head) {
		var key = req.headers['sec-websocket-key'];
		if (!key || String(req.headers['upgrade'] || '').toLowerCase() !== 'websocket') {
			sock.destroy();
			return;
		}
		var accept_ = crypto.createHash('sha1').update(key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
		var lines = [
			'HTTP/1.1 101 Switching Protocols',
			'Upgrade: websocket',
			'Connection: Upgrade',
			'Sec-WebSocket-Accept: ' + accept_
		];
		/* ブラウザがサブプロトコル（Emscripten は "binary"）を出してきたら同じものを返す */
		var proto = req.headers['sec-websocket-protocol'];
		if (proto) {
			lines.push('Sec-WebSocket-Protocol: ' + String(proto).split(',')[0].trim());
		}
		sock.write(lines.join('\r\n') + '\r\n\r\n');
		sock.setNoDelay(true);

		/* 接続元 IP は HTTP の API と同じ取り方にする（手前のプロキシが最後に足したもの。先頭は利用者が書き換えられる） */
		var acc = Module['sboAccount'];
		var addr = acc && acc.clientIp ? acc.clientIp(req) : String(sock.remoteAddress || '').replace(/^::ffff:/, '');

		/* 古い版のブラウザ版は入れない。デプロイ前から開いたままのタブでログインし直すと、
		   古いクライアントが新しいサーバーのデータを読むことになり、マップ情報などの
		   構造の大きさが違うと地図が別の場所にずれて見える（そこに無い扉が見えるなど）。
		   ページが接続先に付けてくる版（?cv=sbocli.wasm のハッシュ）が今のファイルと違えば、
		   読み込み直しの合図（テキスト "SBO_RELOAD"）を送って閉じる。版を付けてこない古いページも同じ */
		var strCliVer = assetVersions()['sbocli.wasm'];
		if (strCliVer) {
			var strReqVer = new URLSearchParams(String(req.url || '').split('?').slice(1).join('?')).get('cv') || '';
			if (strReqVer !== strCliVer) {
				log('古い版のブラウザ版なので読み込み直してもらう: ' + addr + ' (' + (strReqVer || '版なし') + ')');
				try {
					sock.write(wsFrame(1, Buffer.from('SBO_RELOAD')));
					sock.write(wsFrame(8, Buffer.from([0x0F, 0xA0])));	/* 4000 */
				} catch (e) {}
				sock.on('error', function () {});
				sock.end();
				return;
			}
		}

		var conn = {
			kind: 'WebSocket', sock: sock, addr: addr, slot: -1, closing: false,
			env: statsEnv(req.headers['user-agent'], new URLSearchParams(String(req.url || '').split('?').slice(1).join('?')).get('tp') === '1'),
			send: function (u8, frame) { sock.write(frame || wsFrame(2, u8)); },
			end: function () {
				try { sock.write(wsFrame(8, Buffer.from([0x03, 0xE8]))); } catch (e) {}
				sock.end();
			},
			kill: function () { sock.destroy(); }
		};
		var rest = head && head.length ? Buffer.from(head) : Buffer.alloc(0);
		var aFrag = [], nFragSize = 0;
		sock.on('data', function (buf) {
			countRecv(conn, buf.length, 0);
			rest = rest.length ? Buffer.concat([rest, buf]) : buf;
			while (rest.length >= 2) {
				var fin = rest[0] & 0x80, op = rest[0] & 0x0F;
				var masked = rest[1] & 0x80, len = rest[1] & 0x7F, pos = 2;
				if (len === 126) {
					if (rest.length < 4) { return; }
					len = rest.readUInt16BE(2);
					pos = 4;
				} else if (len === 127) {
					if (rest.length < 10) { return; }
					len = rest.readUInt32BE(2) * 4294967296 + rest.readUInt32BE(6);
					pos = 10;
				}
				/* 大きすぎるフレームは、届くまでメモリを使い続けるので切断する */
				if (len > WS_MAX_MESSAGE || nFragSize + len > WS_MAX_MESSAGE) {
					conn.kill();
					return;
				}
				/* 制御フレーム（ping・close など）は 125 バイトまで、細切れにもできない */
				if (op >= 8 && (len > 125 || !fin)) {
					conn.kill();
					return;
				}
				var mask = null;
				if (masked) {
					if (rest.length < pos + 4) { return; }
					mask = rest.slice(pos, pos + 4);
					pos += 4;
				}
				if (rest.length < pos + len) {
					return;
				}
				conn.nPkts++;
				var payload = Buffer.from(rest.slice(pos, pos + len));
				rest = rest.slice(pos + len);
				if (mask) {
					for (var i = 0; i < payload.length; i++) {
						payload[i] ^= mask[i & 3];
					}
				}
				if (op === 8) {			/* 閉じる */
					conn.end();
					return;
				} else if (op === 9) {	/* ping → pong */
					sock.write(wsFrame(10, payload));
				} else if (op === 0 || op === 1 || op === 2) {
					/* 細切れの数にも上限を付ける（0 バイトの断片を溜め込ませない） */
					if (aFrag.length >= 4096) {
						conn.kill();
						return;
					}
					aFrag.push(payload);
					nFragSize += payload.length;
					if (fin) {
						onData(conn, aFrag.length === 1 ? aFrag[0] : Buffer.concat(aFrag));
						aFrag = [];
						nFragSize = 0;
					}
				}
			}
		});
		sock.on('error', function () {});
		sock.on('close', function () { onClose(conn); });
		accept(conn);
	}

	/* ------------------------------------------------------------------ */
	/* HTTP（ブラウザ版クライアントのファイルを配る）							 */
	/* ------------------------------------------------------------------ */
	/*
	 * キャッシュの考え方
	 *   ページ（.html）は毎回確かめる（no-cache + ETag）。その代わりページの中に
	 *   各ファイルの版（中身のハッシュ）を書き込み、ページからは「名前?v=版」で読ませる。
	 *   版の付いた URL は中身が変わらないので、ブラウザに 1 年覚えさせる（immutable）。
	 *   リロードしても .wasm / .data / サウンドフォントは問い合わせすら起きない。
	 *   ビルドし直して中身が変わったら版も変わるので、新しい URL として読み直される。
	 */
	var aHashCache = {};		/* フルパス → { mtime, ctime, ino, size, hash } */
	var ASSET_VERSIONS_TTL_MS = 2000;
	var assetVersionCache = null;
	var assetVersionCacheTime = 0;
	var VER_EXT = { '.js': 1, '.wasm': 1, '.data': 1, '.sf3': 1, '.css': 1, '.png': 1, '.webp': 1, '.ico': 1, '.m4a': 1, '.ogg': 1 };

	/*
	 * 圧縮して配る
	 *   本番（IIS）はサーバーの返事をそのまま流すので、ここで圧縮する（.wasm・.data 約 14MB → 約 7MB）。
	 *   brotli（br）が使えるブラウザには br、ほかは gzip。同じ中身は 1 回だけ圧縮して覚えておく。
	 *   br の最高圧縮は .data で数十秒かかるので、大きいファイルは裏で作り、できるまでは gzip で返す。
	 *   起動直後に配るファイルの br を前もって作っておく（warmCompress）。
	 *   ステージングの Caddy は、すでに圧縮済みの返事を圧縮し直さない。
	 *   .png・.webp・.m4a・.sf3 は中身がもう圧縮されているので対象外（.m4a は Range にも答えるため）。
	 */
	var ZIP_EXT = { '.html': 1, '.js': 1, '.wasm': 1, '.data': 1, '.css': 1, '.json': 1, '.ico': 1 };
	var ZIP_MIN = 1024;					/* これより小さいファイルは圧縮しない */
	var ZIP_WAIT_BR = 512 * 1024;		/* これ以下なら br ができるのを待って返す */
	var aZipCache = {};					/* フルパス → { hash, br, gz, wait: { br, gz } } */

	/* ブラウザが受け取れる圧縮の種類（'br'・'gzip'・null） */
	function pickEncoding(req) {
		var ok = {};
		String(req.headers['accept-encoding'] || '').split(',').forEach(function (s) {
			var a = s.trim().toLowerCase().split(';');
			var q = /^\s*q=([\d.]+)/.exec(a[1] || '');
			if (a[0] && !(q && parseFloat(q[1]) === 0)) {
				ok[a[0].trim()] = true;
			}
		});
		return ok.br ? 'br' : (ok.gzip ? 'gzip' : null);
	}

	/* 圧縮したものを作る（同じ物を同時に頼まれたら 1 回で済ませる）。cb(Buffer か null) */
	function zipMake(file, hash, data, kind, cb) {
		var c = aZipCache[file];
		if (!c || c.hash !== hash) {
			c = aZipCache[file] = { hash: hash, br: null, gz: null, wait: { br: null, gz: null } };
		}
		if (c[kind]) {
			cb(c[kind]);
			return;
		}
		if (c.wait[kind]) {
			c.wait[kind].push(cb);
			return;
		}
		c.wait[kind] = [cb];
		function done(err, out) {
			var a = c.wait[kind];
			c.wait[kind] = null;
			if (err) {
				log('圧縮に失敗しました: ' + file + ' ' + err.message);
			} else {
				c[kind] = out;
			}
			a.forEach(function (f) {
				f(err ? null : out);
			});
		}
		if (kind === 'br') {
			var params = {};
			params[zlib.constants.BROTLI_PARAM_QUALITY] = zlib.constants.BROTLI_MAX_QUALITY;
			params[zlib.constants.BROTLI_PARAM_SIZE_HINT] = data.length;
			zlib.brotliCompress(data, { params: params }, done);
		} else {
			zlib.gzip(data, { level: 9 }, done);
		}
	}

	/* 送る中身を決める。cb(中身, 'br'・'gzip'・null)。br がまだ無い大きいファイルは gzip で返し、br は裏で作る */
	function zipBody(file, hash, data, enc, cb) {
		if (!enc || data.length < ZIP_MIN || !ZIP_EXT[path.extname(file).toLowerCase()]) {
			cb(data, null);
			return;
		}
		var c = aZipCache[file];
		if (enc === 'br' && c && c.hash === hash && c.br) {
			cb(c.br, 'br');
			return;
		}
		if (enc === 'br' && data.length <= ZIP_WAIT_BR) {
			zipMake(file, hash, data, 'br', function (out) {
				cb(out || data, out ? 'br' : null);
			});
			return;
		}
		if (enc === 'br') {
			zipMake(file, hash, data, 'br', function () {});
		}
		zipMake(file, hash, data, 'gz', function (out) {
			cb(out || data, out ? 'gzip' : null);
		});
	}

	/* 起動直後に、配るファイルの br を 1 つずつ前もって作っておく（最初のお客さんを待たせない） */
	function warmCompress() {
		var ver = assetVersions();
		var aName = Object.keys(ver).filter(function (name) {
			return ZIP_EXT[path.extname(name).toLowerCase()];
		});
		var t0 = Date.now();
		(function next() {
			var name = aName.shift();
			if (!name) {
				log('配るファイルの圧縮を作り終えました（' + Math.round((Date.now() - t0) / 1000) + ' 秒）');
				return;
			}
			var file = path.join(strWwwDir, name);
			fs.readFile(file, function (err, data) {
				if (err || data.length < ZIP_MIN) {
					next();
					return;
				}
				zipMake(file, ver[name], data, 'br', function () {
					next();
				});
			});
		})();
	}

	/* ファイルの中身のハッシュ（更新日時と大きさが同じ間は覚えておく） */
	function cachedFileHash(file, st) {
		var c = aHashCache[file];
		if (c && c.mtime === st.mtimeMs && c.ctime === st.ctimeMs && c.ino === st.ino && c.size === st.size) {
			return c.hash;
		}
	}

	function fileHash(file, st, data) {
		var hash = cachedFileHash(file, st);
		if (hash) {
			return hash;
		}
		hash = crypto.createHash('sha1').update(data || fs.readFileSync(file)).digest('hex').slice(0, 16);
		aHashCache[file] = { mtime: st.mtimeMs, ctime: st.ctimeMs, ino: st.ino, size: st.size, hash: hash };
		return hash;
	}

	/* 配るフォルダの直下と 2 段下まで（bgm/・bgm/audio/ など）のファイルの版の一覧 { "sbocli.wasm": "…", "bgm/GeneralUserGS.sf3": "…", "bgm/audio/x.m4a": "…" } */
	function assetVersions() {
		var now = Date.now();
		if (assetVersionCache && now >= assetVersionCacheTime && now - assetVersionCacheTime < ASSET_VERSIONS_TTL_MS) {
			return assetVersionCache;
		}
		// Recheck files themselves: in-place edits need not update directory mtime.
		var ver = {};
		function scan(dir, prefix, depth) {
			var names;
			try {
				names = fs.readdirSync(dir);
			} catch (e) {
				return;
			}
			names.forEach(function (name) {
				var full = path.join(dir, name);
				var st;
				try {
					st = fs.statSync(full);
				} catch (e) {
					return;
				}
				if (st.isDirectory()) {
					if (depth > 0) {
						scan(full, prefix + name + '/', depth - 1);
					}
				} else if (VER_EXT[path.extname(name).toLowerCase()]) {
					var key = prefix + name;
					try {
						ver[key] = fileHash(full, st);
					} catch (e) {
						switch (e.code) {
						case 'ENOENT':
						case 'ENOTDIR':
						case 'EISDIR':
						case 'EBUSY':
						case 'EPERM':
						case 'EACCES':
						case 'EIO':
						case 'EMFILE':
						case 'ENFILE':
							log('配信ファイルの版を更新できません: ' + key + ' (' + e.code + ')');
							// Keep the last published hash until the next scan can read the file.
							if (assetVersionCache && Object.prototype.hasOwnProperty.call(assetVersionCache, key)) {
								ver[key] = assetVersionCache[key];
							}
							break;
						default:
							throw e;
						}
					}
				}
			});
		}
		scan(strWwwDir, '', 2);
		assetVersionCache = ver;
		assetVersionCacheTime = Date.now();
		return ver;
	}

	/* ページに版の一覧を書き込み、<script src="…"> にも版を付ける */
	function rewriteHtml(html, ver) {
		html = html.replace(/(<script[^>]*\ssrc=")([^":?#]+\.js)(")/g, function (all, a, name, b) {
			return ver[name] ? a + name + '?v=' + ver[name] + b : all;
		});
		/* ブラウザ版の接続先の既定を「このサーバーの /ws」にする（?ws= があればそちらが優先） */
		return html.replace('</head>',
			'<script>window.SBO_DEFAULT_WS = location.origin.replace(/^http/, "ws") + "/ws";\n' +
			'window.SBO_ASSET_VER = ' + JSON.stringify(ver) + ';</script>\n</head>');
	}

	function onHttp(req, res) {
		var aUrl = String(req.url || '/').split('?');
		var url = decodeURIComponent(aUrl[0]);
		var query = new URLSearchParams(aUrl.slice(1).join('?'));
		/* サーバー状況（/health・/api/status。sbosvr_status.js）。/health はデプロイの確認にも使う */
		if (Module['sboStatus'] && Module['sboStatus'].handleHttp(req, res, url)) {
			return;
		}
		if (url === '/status') {
			url = '/status.html';
		}
		/* 紹介ページ（はじめての人向け。画像は /about/*.png） */
		if (url === '/about') {
			url = '/about.html';
		}
		/* クレジットのページ（素材の一覧。中身は /credits.json） */
		if (url === '/credits') {
			url = '/credits.html';
		}
		/* 管理ページ（スマホでも使える）・キャラ名の変更ページ（web/account/） */
		if (url === '/admin') {
			url = '/admin.html';
		}
		/* ドット絵エディタ（管理者用。手元のフォルダの画像を編集する。一時保存の控えだけサーバーに置く＝sbosvr_dotdraft.js） */
		if (url === '/dot') {
			url = '/dot.html';
		}
		if (url === '/rename') {
			url = '/rename.html';
		}
		/* ご意見箱のページと API（sbosvr_feedback.js） */
		if (url === '/feedback') {
			url = '/feedback.html';
		}
		/* サッカーの指示書の登録ページ（ゲーム内のポップアップでも開く。API は下の sboSoccerSheet） */
		if (url === '/soccer-sheet') {
			url = '/soccer-sheet.html';
		}
		/* サッカーの試せるページ（指示書の作戦で試合を進めて見られる。同じくポップアップでも開く） */
		if (url === '/soccer-sim') {
			url = '/soccer-sim.html';
		}
		/* サッカーの作戦の試し場（ログイン不要。soccer-sim.html を試し場のモードで開く。モードは soccer-sim.js が URL の /soccer-lab で見分ける） */
		if (url === '/soccer-lab') {
			url = '/soccer-sim.html';
		}
		/* サッカーの頭脳（Lua）の編集・試験・更新の管理者ページ（ページ自体は静的。API は /api/admin/soccer-brain/* で、管理ページのログイン Cookie が要る） */
		if (url === '/soccer-brain') {
			url = '/soccer-brain.html';
		}
		/* NPC（村人）の動きの Lua スクリプトの編集・割り当ての管理者ページ（ページ自体は静的。API は /api/admin/npcscript/* で、管理ページのログイン Cookie が要る） */
		if (url === '/npc-script') {
			url = '/npc-script.html';
		}
		/* NPC の Lua スクリプトの試験場（管理者専用。保存していないスクリプトを本番と同じ NpcBrain で盤面に対して試す。API は /api/admin/npcscript/lab/run） */
		if (url === '/npc-script-lab') {
			url = '/npc-script-lab.html';
		}
		if (Module['sboFeedback'] && Module['sboFeedback'].handleHttp(req, res, url)) {
			return;
		}
		/* サッカーのプレイヤーの指示書の API（sbosvr_soccer_sheet.js） */
		if (Module['sboSoccerSheet'] && Module['sboSoccerSheet'].handleHttp(req, res, url)) {
			return;
		}
		/* ドット絵工房のページと API・画像（sbosvr_kobo.js） */
		if (url === '/kobo') {
			url = '/kobo.html';
		}
		if (url === '/kobo-draw') {
			url = '/kobo-draw.html';
		}
		if (Module['sboKobo'] && Module['sboKobo'].handleHttp(req, res, url)) {
			return;
		}
		/* ピンボール盤工房のページ（盤を作って試し打ちする。物理は pinball_lab.wasm）と、提案の API（sbosvr_pinball_lab.js） */
		if (url === '/pinball-lab') {
			url = '/pinball-lab.html';
		}
		if (Module['sboPinballLab'] && Module['sboPinballLab'].handleHttp(req, res, url)) {
			return;
		}
		/* 更新履歴のページと API（sbosvr_changes.js） */
		if (url === '/changes') {
			url = '/changes.html';
		}
		if (Module['sboChanges'] && Module['sboChanges'].handleHttp(req, res, url)) {
			return;
		}
		/* ドット絵エディタの控え（一時保存）の API（sbosvr_dotdraft.js） */
		if (Module['sboDotDraft'] && Module['sboDotDraft'].handleHttp(req, res, url)) {
			return;
		}
		/* 利用環境の統計の API（sbosvr_stats.js） */
		if (Module['sboStats'] && Module['sboStats'].handleHttp(req, res, url)) {
			return;
		}
		/* AI 支援用のデータ API と MCP の入口（sbosvr_data.js）。/api/ の受け持ちより先に見る */
		if (Module['sboData'] && Module['sboData'].handleHttp(req, res, url)) {
			return;
		}
		/* アカウント関係の API（sbosvr_account.js） */
		if (Module['sboAccount'] && Module['sboAccount'].handleHttp(req, res, url)) {
			return;
		}
		if (url === '/') {
			url = '/sbocli.html';
		}
		var file = path.normalize(path.join(strWwwDir, url));
		/* 配信フォルダの外に出ていないか（前方一致だと www-old のような兄弟フォルダに出られるので、相対パスで確かめる） */
		var strRel = strWwwDir ? path.relative(path.resolve(strWwwDir), path.resolve(file)) : '..';
		if (!strWwwDir || strRel === '..' || strRel.indexOf('..' + path.sep) === 0 || path.isAbsolute(strRel)) {
			res.writeHead(403);
			res.end();
			return;
		}
		fs.stat(file, function (errStat, st) {
			if (errStat || !st.isFile()) {
				res.writeHead(404, { 'Content-Type': 'text/plain; charset=utf-8' });
				res.end('見つかりません: ' + url + (fs.existsSync(strWwwDir) ? '' : '\n（先に tools/web/build.sh でブラウザ版をビルドしてください）'));
				return;
			}
			var ext = path.extname(file).toLowerCase();
			var headers = { 'Content-Type': MIME[ext] || 'application/octet-stream' };
			var ifNoneMatch = String(req.headers['if-none-match'] || '').split(/\s*,\s*/).map(function (s) {
				return s.replace(/^W\//, '');
			});
			var enc = ZIP_EXT[ext] ? pickEncoding(req) : null;
			if (ZIP_EXT[ext]) {
				/* 圧縮するかどうかがブラウザで変わるので、間の中継（IIS・Caddy）にも知らせる */
				headers['Vary'] = 'Accept-Encoding';
			}

			if (ext === '.html') {
				fs.readFile(file, function (err, data) {
					if (err) {
						res.writeHead(500);
						res.end();
						return;
					}
					data = Buffer.from(rewriteHtml(String(data), assetVersions()));
					send(data, crypto.createHash('sha1').update(data).digest('hex').slice(0, 16), 'no-cache');
				});
				return;
			}

			/* 中身のハッシュは覚えておくので、304 を返すだけならファイルを読まずに済む */
			var cached = cachedFileHash(file, st);
			if (cached) {
				var cc = cacheControl(cached);
				if (reply304(cached, cc)) {
					return;
				}
				var zip = aZipCache[file];
				if (enc === 'br' && st.size >= ZIP_MIN && !RANGE_EXT[ext] &&
					zip && zip.hash === cached && zip.br) {
					replyBody(zip.br, 'br', cached, cc);
					return;
				}
			}
			fs.readFile(file, function (err, data) {
				if (err) {
					res.writeHead(500);
					res.end();
					return;
				}
				var hash = fileHash(file, st, data);
				send(data, hash, cacheControl(hash));
			});

			/* ?v= が今の中身の版と同じなら長く覚えさせる。違う・無い時は毎回確かめさせる */
			function cacheControl(hash) {
				return query.get('v') === hash ? 'public, max-age=31536000, immutable' : 'no-cache';
			}
			/* ETag。圧縮した時は中身のバイト列が違うので後ろに -br・-gz を付ける */
			function etagOf(hash, used) {
				return '"' + hash + (used === 'br' ? '-br' : used === 'gzip' ? '-gz' : '') + '"';
			}
			/* 中身が変わっていなければ 304 を返す（-br・-gz の付いた ETag でもよい） */
			function reply304(hash, cc) {
				var ok = [null, 'br', 'gzip'].some(function (used) {
					return ifNoneMatch.indexOf(etagOf(hash, used)) >= 0;
				});
				if (!ok) {
					return false;
				}
				var h = { 'ETag': etagOf(hash, enc), 'Cache-Control': cc };
				if (headers['Vary']) {
					h['Vary'] = headers['Vary'];
				}
				res.writeHead(304, h);
				res.end();
				return true;
			}
			function send(data, hash, cc) {
				if (reply304(hash, cc)) {
					return;
				}
				var etag = etagOf(hash, null);
				headers['Cache-Control'] = cc;
				headers['ETag'] = etag;
				/* 音声は Range（一部だけ）の要求に 206 で答える。範囲がおかしければ 416 */
				var range = RANGE_EXT[ext] ? /^bytes=(\d*)-(\d*)$/.exec(String(req.headers['range'] || '').trim()) : null;
				var ifRange = String(req.headers['if-range'] || '');
				if (RANGE_EXT[ext]) {
					headers['Accept-Ranges'] = 'bytes';
				}
				if (range && (!ifRange || ifRange === etag) && (range[1] !== '' || range[2] !== '')) {
					var start, end;
					if (range[1] === '') {			/* bytes=-N（終わりから N バイト） */
						start = Math.max(0, data.length - parseInt(range[2], 10));
						end = data.length - 1;
					} else {
						start = parseInt(range[1], 10);
						end = range[2] === '' ? data.length - 1 : Math.min(parseInt(range[2], 10), data.length - 1);
					}
					if (start >= data.length || start > end) {
						headers['Content-Range'] = 'bytes */' + data.length;
						res.writeHead(416, headers);
						res.end();
						return;
					}
					headers['Content-Range'] = 'bytes ' + start + '-' + end + '/' + data.length;
					headers['Content-Length'] = end - start + 1;
					res.writeHead(206, headers);
					res.end(req.method === 'HEAD' ? undefined : data.slice(start, end + 1));
					return;
				}
				zipBody(file, hash, data, enc, function (body, used) {
					replyBody(body, used, hash, cc);
				});
			}
			function replyBody(body, used, hash, cc) {
				headers['Cache-Control'] = cc;
				headers['ETag'] = etagOf(hash, used);
				if (used) {
					/* 圧縮した時は Content-Length を付けない。ブラウザ版の .data の読み込み表示（Emscripten）は
					   Content-Length を全体の大きさとして展開後のバイト数と比べるので、付けると 100% を超えてしまう。
					   付けなければ .data の本当の大きさを使ってくれる */
					headers['Content-Encoding'] = used;
				} else {
					headers['Content-Length'] = body.length;
				}
				res.writeHead(200, headers);
				res.end(req.method === 'HEAD' ? undefined : body);
			}
		});
	}

	return {
		/* HTTP のポートと配るフォルダ（0 なら HTTP・WebSocket は使わない） */
		config: function (port, www) {
			nHttpPort = port;
			strWwwDir = www ? path.resolve(www) : '';
			assetVersionCache = null;
		},
		/* 配るフォルダ（sbosvr_mapdesign.js がパーツ図鑑の最初の下書きを、sbosvr_changes.js が更新履歴の最初の中身を読む） */
		wwwDir: function () {
			return strWwwDir;
		},
		/* 接続スロット番号の接続の利用環境（sbosvr_stats.js・sbosvr_account.js が使う） */
		envOfSlot: envOfSlot,
		/* 接続スロット番号の接続の IP 文字列（sbosvr_account.js の管理ページ用。IPv6 も分かる） */
		ipOfSlot: ipOfSlot,
		listen: function (port) {
			var tcp = net.createServer(onTcp);
			tcp.on('error', function (e) {
				console.error('[net] TCP ポート ' + port + ' で待ち受けできません: ' + e.message);
				process.exit(1);
			});
			tcp.listen(port, function () {
				log('TCP ポート ' + port + ' で待ち受けを開始しました（Windows 版クライアント用）');
			});
			aServer.push(tcp);
			if (nHttpPort) {
				var web = http.createServer(onHttp);
				web.on('upgrade', onUpgrade);
				web.on('error', function (e) {
					console.error('[net] HTTP ポート ' + nHttpPort + ' で待ち受けできません: ' + e.message);
					process.exit(1);
				});
				web.listen(nHttpPort, function () {
					log('HTTP ポート ' + nHttpPort + ' で待ち受けを開始しました');
					setTimeout(warmCompress, 2000);
					if (Module['sboStatus']) {
						Module['sboStatus'].start();
					}
					log('  ブラウザ版: http://localhost:' + nHttpPort + '/  （WebSocket は ws://localhost:' + nHttpPort + '/ws）');
				});
				aServer.push(web);
			}
			return true;
		},
		send: function (id, u8) {
			var conn = aConn[id];
			if (conn && !conn.closing) {
				conn.send(u8);
			}
		},
		sendMulti: function (ids, u8) {
			var frame;
			for (var i = 0; i < ids.length; i ++) {
				var conn = aConn[ids[i]];
				if (conn && !conn.closing) {
					if (conn.kind === 'WebSocket' && !frame) {
						frame = wsFrame(2, u8);
					}
					conn.send(u8, frame);
				}
			}
		},
		/* こちらから閉じる（C 側はもうスロットを空けている） */
		close: function (id) {
			var conn = aConn[id];
			if (conn) {
				conn.closing = true;
				delete aConn[id];
				conn.end();
				setTimeout(function () { conn.kill(); }, 3000).unref();
			}
		},
		/* いまつながっている数（接続前チェック中も含む）。誰もいない時にメインループを長めに休ませるのに使う */
		count: function () {
			return Object.keys(aConn).length;
		},
		closeAll: function () {
			Object.keys(aConn).forEach(function (id) {
				aConn[id].closing = true;
				aConn[id].kill();
			});
			aConn = {};
			aServer.forEach(function (s) { s.close(); });
			aServer = [];
		}
	};
})();

/* Ctrl+C などで止める時は、Windows 版で「終了」を選んだ時と同じくデータを保存してから終わる */
(function () {
	var nCount = 0;
	function onSignal(sig) {
		nCount++;
		if (nCount > 1) {
			console.log('[SboSvr] 保存を待たずに終了します');
			process.exit(1);
		}
		console.log('[SboSvr] ' + sig + ' を受けたので、データを保存して終了します（もう一度押すとすぐ終了）');
		_SboSvrRequestClose();
	}
	process.on('SIGINT', function () { onSignal('SIGINT'); });
	process.on('SIGTERM', function () { onSignal('SIGTERM'); });

	/*
	 * 停止ファイル（環境変数 SBO2003_STOP_FILE）が置かれたら、シグナルと同じく保存して終わる。
	 * Windows ではタスクスケジューラから起こしたプロセスに Ctrl+C を送れず、強制終了だと保存されないため
	 * （本番 VPS の deploy/production/stop.ps1 が使う）。ファイルは消さない（起動スクリプトが
	 * 「止めてほしくて止まった」のか「落ちた」のかを見分けるのに使う）。
	 */
	var strStopFile = process.env['SBO2003_STOP_FILE'];
	/*
	 * お知らせファイル（環境変数 SBO2003_NOTICE_FILE）が置かれたら、中身（UTF-8、1 行 1 メッセージ）を
	 * ゲームの全員にシステムメッセージで流して、ファイルを消す。デプロイ前に「まもなく再起動します」と
	 * 知らせるのに使う（本番 VPS の deploy/production/remote-deploy.ps1 が置く）。
	 * 停止ファイルと同じ時に置かれても、お知らせを先に流してから止まる。
	 */
	var strNoticeFile = process.env['SBO2003_NOTICE_FILE'];
	if (strStopFile || strNoticeFile) {
		var fs = require('fs');
		var timer = setInterval(function () {
			if (strNoticeFile && fs.existsSync(strNoticeFile)) {
				sendNotice(fs, strNoticeFile);
			}
			if (strStopFile && fs.existsSync(strStopFile)) {
				clearInterval(timer);
				onSignal('停止ファイル');
			}
		}, 1000);
		timer.unref();
	}

	function sendNotice(fs, strFile) {
		var strText;
		try {
			strText = fs.readFileSync(strFile, 'utf8');
			fs.unlinkSync(strFile);
		} catch (e) {
			console.log('[SboSvr] お知らせファイルを読めませんでした: ' + e.message);
			return;
		}
		/* Windows PowerShell 5.1 は BOM を付けることがあるので取り除く */
		var astrLines = [];
		strText.replace(/^\uFEFF/, '').split(/\r?\n/).forEach(function (strLine) {
			strLine = strLine.trim();
			if (!strLine) {
				return;
			}
			astrLines.push(strLine);
			var p = stringToNewUTF8(strLine);
			_SboWebAdminNotice(p);
			_free(p);
			console.log('[SboSvr] お知らせを流しました: ' + strLine);
		});
		rememberRestartNotice(astrLines);
	}

	/*
	 * 再起動の予告を覚える（予告の後にログインした人にも見せるため）
	 *   お知らせに「中止」があれば忘れる（更新の中止。production-publish の cancel-notice）。
	 *   それ以外で「再起動」があれば、その文を覚える（デプロイ開始時の予告・差し替え直前の「まもなく」）。
	 *   ゲームの中: C 側の SboWebSetLoginNotice（server/web_account_svr.cpp）がログインした人に流す。
	 *   覚えておくのは 15 分まで（C 側の LOGIN_NOTICE_KEEP_MS）。
	 */
	function rememberRestartNotice(astrLines) {
		var strAll = astrLines.join('\n');
		var bCancel = /中止/.test(strAll);
		if (!bCancel && !/再起動/.test(strAll)) {
			return;
		}
		var p = stringToNewUTF8(bCancel ? '' : strAll);
		_SboWebSetLoginNotice(p);
		_free(p);
		console.log('[SboSvr] 再起動の予告を' + (bCancel ? '忘れました' : '覚えました（後からログインした人にも見せます）'));
	}
})();

Module['onExit'] = function (code) {
	if (Module['sboStats']) {
		Module['sboStats'].flush();
	}
	console.log('[SboSvr] 終了しました（終了コード ' + code + '）');
};
