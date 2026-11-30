#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
土地取りすごろくの素材が Web 版に入るかを確かめる（回帰防止）。

  1. SboGrpData.rc の IDP_LAND_CELLS / IDP_LAND_CELLS_ART / IDP_LAND_UI が実在する PNG を指している
  2. PNG の形式と大きさ（コマ絵 672x384 RGBA・UI 256x128 RGBA・アニメ絵 1344x768 RGB）
  3. gen_resources.py の出力（preload.txt と w32_resources.cpp）に 3 件とも入る
  4. ReadGrpData2 が RGB・RGBA を弾いていない（弾くとブラウザ版・exe で絵が空になる）

使い方: tools/web/check_land_assets.py [リポジトリルート]   失敗すると終了コード 1
"""
import os
import re
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..'))
# リソース名 → (幅, 高さ, PNG のカラータイプ。6=RGBA, 2=RGB)
WANT = {
	'IDP_LAND_CELLS': (672, 384, 6),
	'IDP_LAND_CELLS_ART': (1344, 768, 2),
	'IDP_LAND_UI': (256, 128, 6),
}
bad = []

rc = open(os.path.join(ROOT, 'SboGrpData/SboGrpData.rc'), encoding='utf-8', errors='replace').read()
files = {}
for name in WANT:
	m = re.search(r'^\s*' + name + r'\s+PNG\s+(?:\w+\s+)*"([^"]+)"', rc, re.M)
	if not m:
		bad.append('%s が SboGrpData.rc にありません' % name)
		continue
	files[name] = os.path.join(ROOT, 'SboGrpData', m.group(1).replace('\\\\', '/').replace('\\', '/'))

for name, path in files.items():
	w, h, t = WANT[name]
	try:
		d = open(path, 'rb').read(33)
	except OSError:
		bad.append('%s の PNG がありません: %s' % (name, path))
		continue
	pw, ph, bd, ct = struct.unpack('>IIBB', d[16:26])
	if (pw, ph, ct, bd) != (w, h, t, 8):
		bad.append('%s の形式が違います: %dx%d カラータイプ%d %dbit（期待 %dx%d カラータイプ%d 8bit）' % (name, pw, ph, ct, bd, w, h, t))

out = tempfile.mkdtemp()
r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools/web/gen_resources.py'), ROOT, out], capture_output=True, text=True)
if r.returncode != 0:
	bad.append('gen_resources.py が失敗しました: ' + r.stderr[-300:])
else:
	pre = open(os.path.join(out, 'preload.txt'), encoding='utf-8').read()
	tbl = open(os.path.join(out, 'w32_resources.cpp'), encoding='utf-8').read()
	for name, path in files.items():
		if ('"%s"' % name) not in tbl:
			bad.append('%s が w32_resources.cpp（リソース表）にありません' % name)
		if os.path.basename(path) not in pre:
			bad.append('%s が preload.txt（.data に入れる一覧）にありません' % os.path.basename(path))

src = open(os.path.join(ROOT, 'SboCli/src/SboCliMain.cpp'), encoding='utf-8', errors='replace').read()
a = src.index('void ReadGrpData2(LPSTR')
guard = src[a:a + 4000]
if 'bTrueColor' not in guard:
	bad.append('ReadGrpData2 が RGB・RGBA を読めなくなっています（bTrueColor の判定がありません）')

if bad:
	print('NG: 土地取りの素材の確認に失敗')
	for b in bad:
		print('  - ' + b)
	sys.exit(1)
print('OK: 土地取りの素材（%d 件）は .rc・形式・Web の preload・ReadGrpData2 とも問題なし' % len(WANT))
