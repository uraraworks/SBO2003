#!/usr/bin/env python3
"""バランス調整ダッシュボードの 1 枚 HTML を作る（アーティファクト用）。
使い方: python3 make_page.py simdata.json sim_wasm.js 出力.html [goal.json]
simdata.json は tools/balance/report.py --refresh で作る（本番から読むだけ）。sim_wasm.js は build.sh の出力。"""
import json, os, sys
here = os.path.dirname(os.path.abspath(__file__))
simdata, wasm, out = sys.argv[1:4]
goal = sys.argv[4] if len(sys.argv) > 4 else os.path.join(here, '..', 'goal.json')
t = open(os.path.join(here, 'template.html'), encoding='utf-8').read()
j = lambda p: json.dumps(json.load(open(p, encoding='utf-8')), ensure_ascii=False, separators=(',', ':')).replace('</', '<\\/')
t = t.replace('/*SIMDATA*/null', j(simdata)).replace('/*GOAL*/null', j(goal)).replace('/*SIMWASM*/', open(wasm, encoding='utf-8').read().replace('</script', '<\\/script'))
open(out, 'w', encoding='utf-8').write(t)
print('書き出し:', out, '%.0f KB' % (os.path.getsize(out) / 1024))
