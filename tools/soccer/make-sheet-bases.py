#!/usr/bin/env python3
"""指示書の登録ページ（web/account/soccer-sheet.js）の「基本の作戦」の元データ web/account/soccer-sheet-base.js を作る。
元は docs/soccer-default-tactics.json（既定の 2 種）と docs/soccer-sample-tactics.json（サンプル 2 種）。
各作戦には、作戦表（tactic）と、コメントつきのスクリプト（script）の両方を持たせる。
スクリプトの元は docs/soccer-default-scripts.md の ```script の枠（作戦の名前で対応づける）。
docs の JSON か md を直したら、このスクリプトで作り直す（python3 tools/soccer/make-sheet-bases.py）。"""
import json, os, re
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')

def load(name):
    return json.load(open(os.path.join(root, 'docs', name), encoding='utf-8'))['records'][0]['detail']['tactics']

def load_scripts():
    """docs/soccer-default-scripts.md の script の枠を、作戦の名前（「作戦 名前」の行）→ 文章 の表にする"""
    md = open(os.path.join(root, 'docs', 'soccer-default-scripts.md'), encoding='utf-8').read()
    table = {}
    for m in re.finditer(r'```script\n(.*?)```', md, re.S):
        body = m.group(1)
        name = re.search(r'^作戦 (.+)$', body, re.M).group(1).strip()
        table[name] = body
    return table

def for_sheet(script):
    """指示書の登録ページ用：名前・説明・番号は別の欄にあるので、その 3 行（と直前のコメント行）は外す"""
    lines = script.split('\n')
    keep = []
    for i, ln in enumerate(lines):
        if re.match(r'(作戦|説明|番号) ', ln):
            while keep and keep[-1].startswith('#') and not keep[-1].startswith('# ====='):
                keep.pop()
            continue
        keep.append(ln)
    text = '\n'.join(keep)
    return re.sub(r'\n{3,}', '\n\n', text).strip('\n') + '\n'

scripts = load_scripts()
out = []
for group, tactics in (('基本', load('soccer-default-tactics.json')), ('サンプル', load('soccer-sample-tactics.json'))):
    for t in tactics:
        # 指示書にする時は id・name・desc は要らない（名前と説明は指示書のものになる）
        body = {k: t[k] for k in ('roles', 'params', 'rules')}
        if t['name'] not in scripts:
            raise SystemExit('docs/soccer-default-scripts.md に「作戦 %s」のスクリプトがありません' % t['name'])
        # 基本の作戦（既定）は本番では Lua の頭脳で動く。ここに入れるのは同じ動きのルール表（退避版）なので、desc の先頭の「【Lua】」は外し、lua: true の印を付ける（登録ページが説明を出す）
        out.append({'group': group, 'name': t['name'], 'desc': re.sub(r'^【Lua】', '', t.get('desc', '')), 'lua': group == '基本', 'tactic': body, 'script': for_sheet(scripts[t['name']])})

js = ('/* 指示書の登録ページ（soccer-sheet.js）の「基本の作戦」（作戦表 tactic とコメントつきスクリプト script）。tools/soccer/make-sheet-bases.py が docs の JSON と md から作る（手で直さない） */\n'
      'window.SBO_SHEET_BASES = ' + json.dumps(out, ensure_ascii=False, indent=1) + ';\n')
open(os.path.join(root, 'web', 'account', 'soccer-sheet-base.js'), 'w', encoding='utf-8').write(js)
print('書きました:', len(out), '件', len(js), '文字')
