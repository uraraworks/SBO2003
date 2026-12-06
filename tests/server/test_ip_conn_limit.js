/* Run with: node tests/server/test_ip_conn_limit.js */
const assert = require('node:assert/strict');
const { EventEmitter } = require('node:events');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const web = new EventEmitter();
const tcp = new EventEmitter();
web.listen = tcp.listen = () => {};
let onTcp;
const nativeNet = require('node:net');
let nextSlot = 0;
const context = vm.createContext({
	Module: {},
	require(name) {
		if (name === 'http') return { createServer: () => web };
		if (name === 'net') return {
			...nativeNet,
			createServer(handler) {
				onTcp = handler;
				return tcp;
			}
		};
		return require(name);
	},
	process: { env: {}, on() {} },
	Buffer,
	URLSearchParams,
	setInterval,
	console: { log() {} },
	_SboSockOnAccept: () => nextSlot++,
	_SboSockOnClose() {}
});
for (const name of ['account', 'net']) {
	const file = path.join(__dirname, '../../server/node/sbosvr_' + name + '.js');
	vm.runInContext(fs.readFileSync(file, 'utf8'), context, { filename: file });
}

const { sboAccount, sboNet } = context.Module;
function upgradeRequest(addr) {
	return {
		url: '/ws',
		headers: {
			upgrade: 'websocket',
			'sec-websocket-key': 'test-key',
			'x-forwarded-for': '192.0.2.2, ' + addr
		}
	};
}

assert.equal(sboAccount.clientIp(upgradeRequest('192.0.2.1:53502')), '192.0.2.1');
assert.equal(sboAccount.clientIp(upgradeRequest('[2001:db8::1234]:53502')), '2001:db8::1234');
assert.equal(sboAccount.clientIp(upgradeRequest('2001:db8::1234')), '2001:db8::1234');

function makeSocket(remoteAddress) {
	const sock = new EventEmitter();
	sock.remoteAddress = remoteAddress;
	sock.setNoDelay = sock.write = () => {};
	sock.destroyed = false;
	sock.destroy = () => {
		sock.destroyed = true;
		sock.emit('close');
	};
	return sock;
}

sboNet.config(1);
sboNet.listen(1);
function connectWs(addr) {
	const sock = makeSocket('127.0.0.1');
	web.emit('upgrade', upgradeRequest(addr), sock);
	return sock;
}
function checkLimit(connect, ninth, replacement) {
	assert.equal(sboNet.count(), 0);
	const sockets = Array.from({ length: 8 }, (_, i) => connect(i));
	assert.equal(sboNet.count(), 8);
	assert.equal(ninth().destroyed, true);
	assert.equal(sboNet.count(), 8);
	sockets[0].destroy();
	const reopened = replacement();
	assert.equal(reopened.destroyed, false);
	assert.equal(sboNet.count(), 8);
	for (const sock of [...sockets.slice(1), reopened]) sock.destroy();
	assert.equal(sboNet.count(), 0);
}

const ipv4 = i => connectWs('192.0.2.1:' + (53502 + i));
checkLimit(ipv4, () => ipv4(8), () => ipv4(9));
console.log('PASS: XFF IPv4 ports, ninth rejected, replacement accepted');

// Pass unnormalized input through to accept() to check its own normalization.
sboAccount.clientIp = req => req.headers['x-forwarded-for'].split(',').pop().trim();
checkLimit(ipv4, () => {
	const sock = makeSocket('::ffff:192.0.2.1');
	onTcp(sock);
	return sock;
}, () => connectWs('[::FFFF:192.0.2.1]:53511'));
const ipv6 = i => connectWs('[2001:db8::1234]:' + (53502 + i));
checkLimit(ipv6, () => ipv6(8), () => connectWs('2001:db8::1234'));
console.log('PASS: accept normalization for IPv4, mapped TCP/WS and IPv6; close releases slot');

for (const addr of ['127.0.0.2', '::1']) {
	const loopback = Array.from({ length: 9 }, () => {
		const sock = makeSocket(addr);
		onTcp(sock);
		return sock;
	});
	assert.equal(sboNet.count(), 9);
	for (const sock of loopback) sock.destroy();
	assert.equal(sboNet.count(), 0);
}
console.log('PASS: TCP 127.* and ::1 loopbacks remain exempt');
