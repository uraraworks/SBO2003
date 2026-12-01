#!/usr/bin/env python3
"""指示書の登録ページ（web/account/soccer-sheet.js）の「基本の作戦」の元データ web/account/soccer-sheet-base.js を作る。
元は docs/soccer-default-tactics.json（既定の 2 種）と docs/soccer-sample-tactics.json（サンプル 2 種）。
docs の JSON を直したら、このスクリプトで作り直す（python3 tools/soccer/make-sheet-bases.py）。"""
import json, os
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')

def load(name):
    return json.load(open(os.path.join(root, 'docs', name), encoding='utf-8'))['records'][0]['detail']['tactics']

out = []
for group, tactics in (('基本', load('soccer-default-tactics.json')), ('サンプル', load('soccer-sample-tactics.json'))):
    for t in tactics:
        # 指示書にする時は id・name・desc は要らない（名前と説明は指示書のものになる）
        body = {k: t[k] for k in ('roles', 'params', 'rules')}
        out.append({'group': group, 'name': t['name'], 'desc': t.get('desc', ''), 'tactic': body})

js = ('/* 指示書の登録ページ（soccer-sheet.js）の「基本の作戦」。tools/soccer/make-sheet-bases.py が docs の JSON から作る（手で直さない） */\n'
      'window.SBO_SHEET_BASES = ' + json.dumps(out, ensure_ascii=False, indent=1) + ';\n')
open(os.path.join(root, 'web', 'account', 'soccer-sheet-base.js'), 'w', encoding='utf-8').write(js)
print('書きました:', len(out), '件', len(js), '文字')
