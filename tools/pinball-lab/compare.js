#!/usr/bin/env node
/* ========================================================================= */
/* ピンボール盤工房の wasm の橋渡しの比較（tools/pinball-lab/compare.js）			 */
/*   Node で wasm（web/account/pinball-lab-core.js 経由）を読み込み、同じ条件の C++（tools/pinball-lab/ref_dump.cpp。	 */
/*   common/Pinball.h などを直接呼ぶ）の結果と比べる。tests/server/pinball_test.cpp と同じ条件：		 */
/*     ・既定の盤で Launch(800) → 400 ステップ → 左フリッパーを上げて 400 ステップ		 */
/*     ・同じ入力列からは同じ（疑似乱数でフリッパー・打ち出しを不規則に入れた 7200 ステップ。盤は既定と、配置を変えた盤）	 */
/*     ・盤 JSON の往復（書き出し→読み込み→書き出し）・断る JSON の理由・丸め・すき間の警告		 */
/*   使い方: node tools/pinball-lab/compare.js [wasm のパス]   （リポジトリのどこからでも。既定 out/pinball-lab/pinball_lab.wasm）	 */
/*   前提: tools/pinball-lab/build.sh で wasm を作ってあること。g++ があること。			 */
/*   終了コード: 全部一致なら 0。違いがあれば 1。									 */
/* ========================================================================= */
'use strict';
const fs = require('fs');
const os = require('os');
const path = require('path');
const cp = require('child_process');

const ROOT = path.resolve(__dirname, '..', '..');
const WASM = process.argv[2] || path.join(ROOT, 'out', 'pinball-lab', 'pinball_lab.wasm');
const Core = require(path.join(ROOT, 'web', 'account', 'pinball-lab-core.js'));
const TMP = fs.mkdtempSync(path.join(os.tmpdir(), 'pbl-compare-'));
let nNg = 0, nOk = 0;

function check(name, a, b) {
	if (a === b) {
		nOk++;
	} else {
		nNg++;
		console.log('NG ' + name + '\n--- wasm\n' + a + '\n--- C++\n' + b);
	}
}
function cond(name, v) {
	if (v) nOk++; else { nNg++; console.log('NG ' + name); }
}

/* C++ の基準プログラムを作る */
const REF = path.join(TMP, 'ref_dump');
const cc = cp.spawnSync('g++', ['-std=c++14', '-O1', '-I', ROOT, path.join(ROOT, 'tools/pinball-lab/ref_dump.cpp'), '-o', REF], { encoding: 'utf8' });
if (cc.status !== 0) {
	console.error('ref_dump のビルドに失敗しました\n' + cc.stderr);
	process.exit(2);
}
function ref(args) {
	const r = cp.spawnSync(REF, args, { encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
	if (r.status !== 0) throw new Error('ref_dump が失敗: ' + args.join(' ') + '\n' + r.stderr);
	return r.stdout;
}
let nFile = 0;
function tmpFile(content) {
	const p = path.join(TMP, 'f' + (nFile++));
	fs.writeFileSync(p, content);
	return p;
}

/* wasm 側：ref_dump json と同じ形の文字列にする */
function wasmJson(api, json, flags) {
	const r = api.load(json, flags);
	if (!r.ok) return 'ERR\n' + r.text + '\n';
	let s = 'OK\n' + r.text + '\n';
	const t = api.toJson();
	s += t.ok ? '---\n' + t.text + '\n' : 'TOJSON-ERR\n' + t.text + '\n';
	return s;
}
function wasmCheck(api, json, flags) {
	const r = api.check(json, flags);
	return r.ok ? 'OK\n' + r.text + '\n' : 'ERR\n' + r.text + '\n';
}
function wasmGap(api, json) {
	const r = api.load(json, 3);
	if (!r.ok) return 'ERR\n' + r.text + '\n';
	const g = api.gap();
	return g.bad + ':' + g.bumper.join('') + g.target.join('') + g.aim.join('') + g.rampOut.join('') + g.sling.join('') + '\n';
}

/* wasm 側：試し打ち。ref_dump sim と同じ形の文字列 */
function wasmSim(api, boardJson, inputs) {
	api.setDefault();
	if (boardJson) {
		const r = api.load(boardJson, 3);
		if (!r.ok) return 'ERR\n' + r.text + '\n';
	}
	api.start();
	const lines = [];
	for (let i = 0; i < inputs.length; i++) {
		api.step(inputs[i]);
		if (i % 10 === 9 || i === inputs.length - 1) {
			const s = api.state();
			lines.push([s.step, 'phase=' + s.phase, 'x=' + s.ballX, 'y=' + s.ballY, 'vx=' + s.vx, 'vy=' + s.vy,
				'angL=' + s.angL, 'angR=' + s.angR, 'mask=' + (s.targetMask >>> 0), 'flash=' + (s.flash >>> 0), 'ev=' + s.events,
				'score=' + (s.score >>> 0), 'left=' + s.ballsLeft, 'combo=' + s.combo, 'ramp=' + s.ramp,
				'drains=' + s.drains, 'saves=' + s.saves, 'comboPct=' + s.comboPct, 'hits=' + s.ballHits, 'bonus=' + s.bonus, 'bonusNo=' + s.bonusNo,
				'flash2=' + (s.flash2 >>> 0), 'roll=' + (s.rollMask >>> 0), 'lvl=' + s.rollLevel, 'skill=' + s.skillLane, 'skillOk=' + s.skillOk].join(' '));
		}
	}
	return lines.join('\n') + '\n';
}

/* 入力列：tests/server/pinball_test.cpp の「ボールのコピーから続けても同じ」と同じ打ち方
   （打ち出し 800ms ＝ ↓を 96 ステップ押して離す。400 ステップ待って、左を上げたまま 400 ステップ） */
function scenarioBasic() {
	const a = [];
	for (let i = 0; i < 96; i++) a.push(4);
	for (let i = 0; i < 400; i++) a.push(0);
	for (let i = 0; i < 400; i++) a.push(1);
	return a;
}
/* 「決定的」の検査と同じく疑似乱数（LCG）で、フリッパー・打ち出しを不規則に入れた 120×60 ステップ */
function scenarioRandom(seed, steps) {
	let r = seed >>> 0;
	const rnd = () => { r = (Math.imul(r, 1664525) + 1013904223) >>> 0; return r >>> 8; };
	const a = [];
	let l = 0, rt = 0, down = 0, hold = 0;
	for (let i = 0; i < steps; i++) {
		if (rnd() % 60 === 0) l = (i / 60 | 0) & 1;
		if (rnd() % 60 === 1) rt = (i / 90 | 0) & 1;
		if (!down && rnd() % 40 === 0) { down = 1; hold = 48 + rnd() % 72; }
		let v = (l ? 1 : 0) | (rt ? 2 : 0);
		if (down) { v |= 4; if (--hold <= 0) down = 0; }
		a.push(v);
	}
	return a;
}

(async () => {
	const api = await Core.load(fs.readFileSync(WASM));
	console.log('wasm: ' + WASM + '（物理の版 ' + api.physicsVer() + '）');

	/* ===== 試し打ち ===== */
	const customBoard = '{"format":"sbo-pinball-board","version":1,"name":"試し","physics":{"gravity":7,"eBumper":200,"flipPower":150,"launchPct":120},' +
		'"bumpers":[{"x":40,"y":120},{"x":100,"y":120},{"x":70,"y":200,"off":false},{"x":30,"y":300},{"x":110,"y":300},{"x":70,"y":330}],' +
		'"targets":[{"x1":20,"x2":40,"y":360},{"x1":100,"x2":120,"y":360}]}';
	/* 版 9：ロールオーバー 3・スリング 2 つき（一部 off） */
	const partsBoard = '{"format":"sbo-pinball-board","version":2,"name":"部品","rollovers":[{"x1":40,"x2":56,"y":40},{"x1":62,"x2":78,"y":40},{"x1":84,"x2":100,"y":40,"off":true}],' +
		'"slings":[{"x1":23,"y1":158,"x2":46,"y2":178},{"x1":124,"y1":158,"x2":101,"y2":178,"off":true}]}';
	const sims = [
		['既定の盤・基本の打ち出し', null, scenarioBasic()],
		['既定の盤・不規則 777', null, scenarioRandom(777, 7200)],
		['既定の盤・不規則 12345', null, scenarioRandom(12345, 7200)],
		['配置と物理を変えた盤・不規則 777', customBoard, scenarioRandom(777, 7200)],
		['配置と物理を変えた盤・基本', customBoard, scenarioBasic()],
		['ロールオーバー・スリングつきの盤・不規則 99', partsBoard, scenarioRandom(99, 7200)],
		['ロールオーバー・スリングつきの盤・不規則 4242', partsBoard, scenarioRandom(4242, 7200)]
	];
	for (const [name, board, inputs] of sims) {
		const inFile = tmpFile(inputs.join(' '));
		const bFile = board ? tmpFile(board) : '-';
		const w = wasmSim(api, board, inputs);
		const c = ref(['sim', bFile, inFile]);
		check('試し打ち: ' + name, w, c);
		if (w.split('\n').length < 5) cond('試し打ちの出力が短すぎる: ' + name, false);
	}
	/* 部品つきの盤で、ロールオーバー・スリングが働いている（比較が空振りでないこと） */
	{
		const out = wasmSim(api, partsBoard, scenarioRandom(99, 7200)) + wasmSim(api, partsBoard, scenarioRandom(4242, 7200));
		cond('ロールオーバーが点く（roll>0）', /roll=[1-9]/.test(out));
		cond('スリング・ロールの当たった印が出る（flash2>0）', /flash2=[1-9]/.test(out));
	}
	/* 基本の打ち出しで、ボールが動いて当たりが出ている（比較が空振りでないこと） */
	{
		const out = wasmSim(api, null, scenarioRandom(777, 7200));
		const scores = out.trim().split('\n').map(l => +/score=(\d+)/.exec(l)[1]);
		cond('既定の盤の不規則プレイで得点が入る（' + scores[scores.length - 1] + '）', scores[scores.length - 1] > 0);
		cond('球が落ちる・次の球が出る', /drains=[1-9]/.test(out));
		cond('コンボの倍率が上がる（comboPct>100）・球ごとのボーナスが入る（bonusNo>=1）', /comboPct=1[2-9]\d|comboPct=200/.test(out) && /bonusNo=[1-9]/.test(out) && /bonus=[1-9]/.test(out));
	}

	/* ===== 盤 JSON の往復 ===== */
	api.setDefault();
	const minimal = '{"format":"sbo-pinball-board","version":1,"name":"標準の盤"}';
	const base = (() => { api.load(minimal, 0); const t = api.toJson(); return t.text; })();
	check('既定の盤の往復（C++ と同じ書き出し）', wasmJson(api, minimal, 0), ref(['json', '0', tmpFile(minimal)]));
	{
		/* 書き出し→読み込み→書き出しで同じ文字列 */
		const r = api.load(base, 4);
		cond('書き出した JSON を厳密に読める', r.ok);
		cond('往復で文字列が変わらない', api.toJson().text === base);
		check('書き出し JSON の読み込み（C++ と同じ）', wasmJson(api, base, 4), ref(['json', '4', tmpFile(base)]));
	}
	check('カスタム盤の読み込み・書き出し（丸め・すき間の警告つき）', wasmJson(api, customBoard, 3), ref(['json', '3', tmpFile(customBoard)]));

	/* ===== 断る JSON（pinball_test.cpp の「断る JSON」と同じ置換） ===== */
	const Rep = (s, from, to) => { const n = s.indexOf(from); if (n < 0) throw new Error('置換元が無い: ' + from); return s.slice(0, n) + to + s.slice(n + from.length); };
	const cases = [];
	const add = (name, json, flags) => cases.push({ name, json, flags: flags || 0 });
	add('gravity 範囲外', Rep(base, '"gravity": 5', '"gravity": 99'));
	add('flipPower 範囲外', Rep(base, '"flipPower": 100', '"flipPower": 10'));
	add('vMax 範囲外', Rep(base, '"vMax": 900', '"vMax": 2000'));
	add('bumpers[0].x 範囲外', Rep(base, '{ "x": 58, "y": 286 }', '{ "x": 200, "y": 286 }'));
	add('targets[0].x1 範囲外', Rep(base, '"x1": 28, "x2": 44, "y": 354', '"x1": 3, "x2": 44, "y": 354'));
	add('ramps[0].v.y 範囲外', Rep(base, '"x": 60, "y": -420', '"x": 60, "y": -1000'));
	add('ramps[0].out.x 範囲外', Rep(base, '"out": { "x": 50', '"out": { "x": 5'));
	add('gravity 範囲外（丸める）', Rep(base, '"gravity": 5', '"gravity": 99'), 1);
	add('x が文字列（丸めても断る）', Rep(base, '"x": 58,', '"x": "58",'), 1);
	add('aims が 1 個', '{"format":"sbo-pinball-board","version":1,"aims":[{"x1":30,"x2":70,"y":224}]}');
	add('ramps が空', '{"format":"sbo-pinball-board","version":1,"ramps":[]}');
	add('aims[0].y が無い', Rep(base, '{ "x1": 30, "x2": 70, "y": 224 }', '{ "x1": 30, "x2": 70 }'));
	add('ramps[0].v が数', Rep(base, '"v": { "x": 60, "y": -420 }', '"v": 5'));
	{
		let many = '{"format":"sbo-pinball-board","version":1,"bumpers":[';
		for (let i = 0; i < 17; i++) many += (i ? ',' : '') + '{"x":60,"y":100}';
		add('バンパー 17 個', many + ']}');
		many = '{"format":"sbo-pinball-board","version":1,"targets":[';
		for (let i = 0; i < 13; i++) many += (i ? ',' : '') + '{"x1":30,"x2":46,"y":100}';
		add('ターゲット 13 個', many + ']}');
		let off = '{"format":"sbo-pinball-board","version":1,"bumpers":[';
		for (let i = 0; i < 10; i++) off += (i ? ',' : '') + '{"x":' + (20 + (i % 5) * 25) + ',"y":' + (40 + ((i / 5) | 0) * 60) + (i === 9 ? ',"off":true' : '') + '}';
		off += ']}';
		add('バンパー 10 個目に off（厳密）', off);
		add('バンパー 10 個目に off（丸める・すき間は警告）', off, 3);
	}
	add('rollovers が 4 本', '{"format":"sbo-pinball-board","version":2,"rollovers":[{"x1":20,"x2":30,"y":40},{"x1":40,"x2":50,"y":40},{"x1":60,"x2":70,"y":40},{"x1":80,"x2":90,"y":40}]}');
	add('slings が 3 つ', '{"format":"sbo-pinball-board","version":2,"slings":[{"x1":23,"y1":158,"x2":46,"y2":178},{"x1":23,"y1":218,"x2":46,"y2":238},{"x1":124,"y1":158,"x2":101,"y2":178}]}');
	add('rollovers[0].y が無い', '{"format":"sbo-pinball-board","version":2,"rollovers":[{"x1":20,"x2":30}]}');
	add('slings[0].x1 範囲外', '{"format":"sbo-pinball-board","version":2,"slings":[{"x1":300,"y1":158,"x2":46,"y2":178}]}');
	add('slings[0].x1 範囲外（丸める）', '{"format":"sbo-pinball-board","version":2,"slings":[{"x1":300,"y1":158,"x2":46,"y2":178}]}', 3);
	add('rollovers が空', '{"format":"sbo-pinball-board","version":2,"rollovers":[]}');
	add('ロールオーバー・スリングの往復', partsBoard, 4);
	add('format 違い', Rep(base, '"sbo-pinball-board"', '"other"'));
	add('version 3', Rep(base, '"version": 1', '"version": 3'));
	add('version 0', Rep(base, '"version": 1', '"version": 0'));
	add('version が文字列', Rep(base, '"version": 1', '"version": "1"'));
	add('shape 違い', Rep(base, '"shape": "standard"', '"shape": "wide"'));
	add('配列', '[1,2,3]');
	add('空', '');
	add('余分な文字', base + 'xyz');
	add('カンマ 2 つ', Rep(base, '"gravity": 5,', '"gravity": 5,,'));
	add('キー重複', Rep(base, '"gravity": 5,', '"gravity": 5, "gravity": 6,'));
	add('指数表記', Rep(base, '"gravity": 5', '"gravity": 5e0'));
	add('小数', Rep(base, '"x": 58,', '"x": 58.5,'));
	add('整数値の小数（通る）', Rep(base, '"x": 58,', '"x": 58.0,'));
	add('真偽値', Rep(base, '"x": 58,', '"x": true,'));
	add('不明なキー（通る）', Rep(base, '"version": 1,', '"version": 1, "physicsVer": 8, "future": {"a": [1, 2]},'));
	add('name が数', Rep(base, '"name": "標準の盤"', '"name": 5'));
	add('off が数', Rep(base, '{ "x": 100, "y": 286 }', '{ "x": 100, "y": 286, "off": 1 }'));
	add('name が長い', Rep(base, '標準の盤', 'あいうえおかきくけこさ'));
	add('name に改行', Rep(base, '標準の盤', 'a\\nb'));
	add('name に U+202E', Rep(base, '標準の盤', 'a\\u202eb'));
	add('name が空白だけ（必須）', Rep(base, '標準の盤', '   '), 4);
	add('サロゲートペア（通る）', Rep(base, '標準の盤', '\\u3042\\ud83d\\ude00'));
	add('大きすぎる', base + ' '.repeat(16 * 1024));
	add('深すぎる', Rep(base, '"version": 1,', '"version": 1, "d": [[[[[[[[1]]]]]]]],'));
	add('すき間が狭い（厳密）', Rep(base, '{ "x": 100, "y": 286 }', '{ "x": 70, "y": 286 }'));
	add('すき間が狭い（警告にする）', Rep(base, '{ "x": 100, "y": 286 }', '{ "x": 70, "y": 286 }'), 2);
	add('name なし（必須）', Rep(base, '"name": "標準の盤",', ''), 4);
	add('BOM つき', '﻿' + base);
	for (const c of cases) {
		check('JSON: ' + c.name + '（読み込み）', wasmJson(api, c.json, c.flags), ref(['json', String(c.flags), tmpFile(c.json)]));
		check('JSON: ' + c.name + '（検査だけ）', wasmCheck(api, c.json, c.flags), ref(['check', String(c.flags), tmpFile(c.json)]));
	}
	/* 失敗した読み込みは今の盤を変えない */
	{
		api.load(base, 0);
		const before = api.toJson().text;
		api.load('{ bad', 0);
		cond('失敗した読み込みは盤を変えない', api.toJson().text === before);
		api.check(Rep(base, '"gravity": 5', '"gravity": 9'), 0);
		cond('検査だけは盤を変えない', api.toJson().text === before);
	}

	/* ===== すき間の検査（赤く描く部品） ===== */
	const gapBoards = [
		['既定', base],
		['バンパーを近づけた', Rep(base, '{ "x": 100, "y": 286 }', '{ "x": 70, "y": 286 }')],
		['的を壁の近くへ', Rep(base, '"x1": 28, "x2": 44, "y": 354', '"x1": 9, "x2": 20, "y": 354')],
		['ランプの出口を壁へ', Rep(base, '"out": { "x": 50, "y": 250 }', '"out": { "x": 16, "y": 250 }')],
		['スリングを壁へ', '{"format":"sbo-pinball-board","version":2,"slings":[{"x1":6,"y1":158,"x2":20,"y2":178}]}'],
		['使わない部品は検査しない', Rep(base, '{ "x": 100, "y": 286 }', '{ "x": 70, "y": 286, "off": true }')]
	];
	for (const [name, j] of gapBoards) check('すき間: ' + name, wasmGap(api, j), ref(['gap', tmpFile(j)]));
	{
		const g = (() => { api.load(gapBoards[1][1], 3); return api.gap(); })();
		cond('近づけたバンパーが赤になる', g.bad > 0 && g.bumper[1] === 1);
	}

	fs.rmSync(TMP, { recursive: true, force: true });
	console.log((nNg === 0 ? '一致' : '不一致') + '：' + nOk + ' 件 OK・' + nNg + ' 件 NG');
	process.exit(nNg === 0 ? 0 : 1);
})().catch(e => { console.error(e); process.exit(2); });
