/* Run with: node tests/server/test_asset_versions.js */
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const { EventEmitter } = require('node:events');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const html = '<head><script src="app.js"></script></head>';
const assets = new Map();
const messages = [];
let now = 0;
let onHttp;
const web = new EventEmitter();
web.listen = () => {};
const mockFs = {
	readdirSync: () => [...assets.keys()],
	statSync(file) {
		const { revision, data } = assets.get(path.basename(file));
		return { isDirectory: () => false, mtimeMs: revision, ctimeMs: revision, ino: 1, size: data.length };
	},
	readFileSync(file) {
		const { error, data } = assets.get(path.basename(file));
		if (error) throw error;
		return data;
	},
	stat(file, callback) { callback(null, { isFile: () => true }); },
	readFile(file, callback) { callback(null, Buffer.from(html)); }
};

const context = vm.createContext({
	Module: {},
	require(name) {
		if (name === 'fs') return mockFs;
		if (name === 'net') return { createServer: () => web };
		if (name === 'http') return { createServer(handler) { onHttp = handler; return web; } };
		return require(name);
	},
	Buffer,
	URLSearchParams,
	Date: { now: () => now },
	process: { env: {}, on() {} },
	setInterval: () => ({ unref() {} }),
	console: { log: (message) => messages.push(message) }
});
const file = path.join(__dirname, '../../server/node/sbosvr_net.js');
vm.runInContext(fs.readFileSync(file, 'utf8'), context, { filename: file });
context.Module.sboNet.config(1, __dirname);
context.Module.sboNet.listen(1);

function fetchHtml() {
	let response;
	onHttp({ url: '/', method: 'GET', headers: {} }, {
		writeHead(status) { assert.equal(status, 200); },
		end(data) { response = String(data); }
	});
	return JSON.parse(response.match(/window\.SBO_ASSET_VER = (.*);/)[1]);
}

function hash(data) {
	return crypto.createHash('sha1').update(data).digest('hex').slice(0, 16);
}

function readError(code) {
	return Object.assign(new Error(code), { code });
}

assets.set('app.js', { revision: 1, data: 'old' });
assert.deepEqual(fetchHtml(), { 'app.js': hash('old') });
for (const [index, code] of ['ENOENT', 'ENOTDIR', 'EISDIR', 'EBUSY', 'EPERM', 'EACCES', 'EIO', 'EMFILE', 'ENFILE'].entries()) {
	now += 2000;
	const revision = index + 2;
	assets.set('app.js', { revision, data: 'new', error: readError(code) });
	assets.set('unreadable.js', { revision, data: 'new', error: readError(code) });
	assets.set('other.js', { revision, data: code });
	assert.deepEqual(fetchHtml(), { 'app.js': hash('old'), 'other.js': hash(code) });
	assert.match(messages.at(-2), new RegExp('^\\[net\\].*app\\.js.*' + code));
	assert.match(messages.at(-1), new RegExp('^\\[net\\].*unreadable\\.js.*' + code));
}

now += 2000;
assets.set('app.js', { revision: 12, data: 'new' });
assets.delete('unreadable.js');
assert.equal(fetchHtml()['app.js'], hash('new'));

now += 2000;
const unexpected = new TypeError('unexpected');
assets.set('app.js', { revision: 13, data: 'new', error: unexpected });
assert.throws(fetchHtml, (error) => error === unexpected);
console.log('PASS: asset read failures preserve the prior version, skip uncached assets, and allow recovery');
console.log('PASS: unexpected asset read exceptions propagate');
