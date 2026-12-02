#!/usr/bin/env python3
# ===========================================================================
# サッカー場（マップ007）の見た目の画像と、試合の再生に使う選手の駒の画像を、実際のマップパーツ・キャラ画像から描き出す
#
#   python3 tools/soccer/make-soccer-court.py            公開リポジトリの素材（SboGrpData/grp の map01〜05.png・char05.png）と、
#                                                        下の COURT_ROWS・PARTS（コート周辺だけの控え）から作る。非公開データは要らない
#   python3 tools/soccer/make-soccer-court.py --private  非公開データ（tools/server/find-data.sh で探す Release/SBODATA の
#                                                        SboDataMapInfo007.dat・SboDataMapPartsInfo.dat）から控えを読み直して表示する
#                                                        （マップ007のコートを作り直した時に、出た表を下の COURT_ROWS・PARTS へ貼る）
#
# 出力（web/account/ に置く。soccer-sim.js が読む）:
#   soccer-sim-court.png   コート周辺（床 x32〜42・y63〜67 と、外周の壁 x31/x43・y62/y68）を 1 マス 32 ドット（元の画像の 2 倍）で描いた絵（13×7 マス）。
#                          ゴール・得点板の置き場・入口はマップのまま（得点の数字・選手・ボールは再生側が重ねて描く）
#   soccer-sim-court-front.png  ゴールの網（手前の層）だけを描いた透過の絵（上と同じ大きさ）。本物のゲームでは「隠れる系」の当たり判定のパーツ
#                          （3・4・8・9・18）の本体の絵がキャラより手前に描かれる（背景画像には描かない）ので、再生ではボール・選手の上に重ねる
#   soccer-sim-objs.png    ボールと得点板の絵（キャラ画像 22・24 = char02.png の 7・9 段目。1 コマ 32×32 ドット）。上の段がボール 8 コマ（NPCTYPE_BLOCK2。
#                          コマは byEfect）、下の段が得点板 0〜7（NPCTYPE_SCORE。表示の番号 byEfect＝得点。サッカーでは 0〜5 を使う）。
#                          マップ007のボールは npcId 442（(37,65)・キャラ画像 22）、得点板は npcId 340・341（(35,62)・(39,62)・キャラ画像 24）
#   soccer-sim-chars.png   選手の駒。上の段が赤チーム（キャラ画像 69）・下の段が青チーム（キャラ画像 68）。
#                          1 段は 向き 4（0=上 1=下 2=左 3=右）× 歩きのコマ 2 を 1 コマ 32×32 ドットで並べたもの（横 8 コマ×縦 2 段）。黒は透明
#
# 画像番号の決まり（SboCli/src/SboCliDrawScreen.cpp の MazeGrpSource と同じ）:
#   キャラ画像 N は char(N/16+1).png の上から (N%16) 番目の段。1 段は 向き(0..3)×歩き(0..1) の 8 コマで、元の画像では 1 コマ 16×16
#   マップパーツの絵は map01〜05.png（1 枚 16×16 マス・1 マス 16 ドット）の番号 grp（背景 back があれば先に重ねる。level はパーツの透け具合 %）。
#   隠れる系の当たり判定（3・4・8・9・18）のパーツは、本体を描かない（屋根として外す。admin-mapview.js と同じ）
# 依存: Pillow・numpy
# ===========================================================================
import os
import struct
import subprocess
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
GRP = os.path.join(ROOT, 'SboGrpData', 'grp')
OUT = os.path.join(ROOT, 'web', 'account')
T = 16
MAP_ID = 7
X0, Y0, X1, Y1 = 31, 62, 43, 68			# 描く範囲（マス。両端を含む）
CHAR_RED, CHAR_BLUE = 69, 68			# 赤チーム・青チームのキャラ画像
CHAR_BALL, CHAR_BOARD = 22, 24			# ボール・得点板のキャラ画像
HIDE_MAIN = (3, 4, 8, 9, 18)

# マップ007の x31〜43・y62〜68 のパーツ番号（上の行が y62）
COURT_ROWS = [
	[444, 445, 445, 445, 445, 445, 38, 445, 445, 445, 445, 445, 444],
	[444, 183, 140, 141, 141, 141, 158, 141, 141, 141, 148, 183, 444],
	[444, 142, 163, 168, 161, 149, 150, 151, 161, 169, 172, 147, 444],
	[444, 143, 160, 173, 161, 152, 153, 154, 161, 173, 162, 146, 444],
	[444, 144, 163, 170, 161, 156, 155, 157, 161, 171, 172, 145, 444],
	[444, 183, 167, 166, 166, 166, 165, 166, 166, 166, 164, 183, 444],
	[445, 445, 445, 445, 445, 445, 445, 445, 445, 445, 445, 445, 445],
]
# パーツ番号 → (grp, back, level, hit)
PARTS = {
	38: (35, 4, 0, 1),
	140: (304, 304, 0, 0),
	141: (305, 0, 0, 0),
	142: (313, 321, 0, 4),
	143: (329, 321, 0, 3),
	144: (345, 321, 0, 9),
	145: (346, 321, 0, 9),
	146: (330, 321, 0, 3),
	147: (314, 321, 0, 4),
	148: (307, 0, 0, 0),
	149: (310, 0, 0, 0),
	150: (311, 0, 0, 0),
	151: (312, 0, 0, 0),
	152: (326, 0, 0, 0),
	153: (327, 0, 0, 0),
	154: (328, 0, 0, 0),
	155: (343, 0, 0, 0),
	156: (342, 0, 0, 0),
	157: (344, 0, 0, 0),
	158: (306, 0, 0, 0),
	160: (320, 0, 0, 0),
	161: (321, 0, 0, 0),
	162: (323, 0, 0, 0),
	163: (336, 0, 0, 0),
	164: (355, 0, 0, 0),
	165: (354, 0, 0, 0),
	166: (353, 0, 0, 0),
	167: (352, 0, 0, 0),
	168: (309, 0, 0, 0),
	169: (308, 0, 0, 0),
	170: (325, 0, 0, 0),
	171: (324, 0, 0, 0),
	172: (339, 0, 0, 0),
	173: (322, 0, 0, 0),
	183: (361, 0, 0, 1),
	444: (439, 0, 0, 1),
	445: (440, 0, 0, 1),
}


def keyed(path):
	a = np.array(Image.open(path).convert('RGBA'))
	a[(a[:, :, 0] == 0) & (a[:, :, 1] == 0) & (a[:, :, 2] == 0), 3] = 0
	return Image.fromarray(a)


def read_private():
	d = subprocess.check_output([os.path.join(ROOT, 'tools', 'server', 'find-data.sh')]).decode().strip()
	buf = open(os.path.join(d, 'SboDataMapInfo%03d.dat' % MAP_ID), 'rb').read()
	p, tok = 0, {}
	while p < len(buf):
		if buf[p] == 0:
			p += 1
			continue
		e = buf.index(b'\0', p)
		lab = buf[p:e].decode('latin1')
		sz = struct.unpack_from('<I', buf, e + 1)[0]
		tok[lab] = buf[e + 5:e + 5 + sz]
		p = e + 5 + sz
	w = int.from_bytes(tok['nCX'], 'little')
	tiles = struct.unpack('<%dH' % (len(tok['pwMap']) // 2), tok['pwMap'])
	rows = [[tiles[x + y * w] for x in range(X0, X1 + 1)] for y in range(Y0, Y1 + 1)]
	pb = open(os.path.join(d, 'SboDataMapPartsInfo.dat'), 'rb').read()
	n = struct.unpack_from('<H', pb, 0)[0]
	p, parts = 2, []
	for _ in range(n):
		vt, ht, at, ac, lv, _u, g, bk, _u2, ptr = struct.unpack_from('<5BBHHHI', pb, p)
		p += 16
		if ptr:
			p += 6 * ac
		parts.append((g, bk, lv, ht))
	used = sorted({v for r in rows for v in r})
	print('COURT_ROWS = [')
	for r in rows:
		print('\t%s,' % r)
	print(']\nPARTS = {')
	for u in used:
		print('\t%d: %s,' % (u, parts[u]))
	print('}')


def main():
	if '--private' in sys.argv:
		read_private()
		return
	sheets = [keyed(os.path.join(GRP, 'map%02d.png' % (i + 1))) for i in range(5)]

	def cell(no):
		s, i = no // 256, no % 256
		return sheets[s].crop(((i % 16) * T, (i // 16) * T, (i % 16) * T + T, (i // 16) * T + T))

	def main_cell(g, lv):
		c = cell(g)
		if lv:
			a = np.array(c)
			a[:, :, 3] = (a[:, :, 3] * (lv / 100.0)).astype('uint8')
			c = Image.fromarray(a)
		return c

	def tile(no):
		g, bk, lv, ht = PARTS[no]
		im = Image.new('RGBA', (T, T), (0, 0, 0, 255))
		im.alpha_composite(cell(bk if bk else g))
		if ht not in HIDE_MAIN:
			im.alpha_composite(main_cell(g, lv))
		return im

	def front_tile(no):
		g, bk, lv, ht = PARTS[no]
		im = Image.new('RGBA', (T, T))
		if ht in HIDE_MAIN:
			im.alpha_composite(main_cell(g, lv))
		return im

	court = Image.new('RGBA', (T * (X1 - X0 + 1), T * (Y1 - Y0 + 1)))
	for y, row in enumerate(COURT_ROWS):
		for x, no in enumerate(row):
			court.paste(tile(no), (x * T, y * T))
	front = Image.new('RGBA', court.size)
	for y, row in enumerate(COURT_ROWS):
		for x, no in enumerate(row):
			front.paste(front_tile(no), (x * T, y * T))
	court = court.resize((court.width * 2, court.height * 2), Image.NEAREST)
	court.convert('RGB').save(os.path.join(OUT, 'soccer-sim-court.png'), optimize=True)
	front = front.resize((front.width * 2, front.height * 2), Image.NEAREST)
	front.save(os.path.join(OUT, 'soccer-sim-court-front.png'), optimize=True)

	objs = Image.new('RGBA', (8 * 32, 2 * 32))
	for row, grp in enumerate((CHAR_BALL, CHAR_BOARD)):
		sheet = keyed(os.path.join(GRP, 'char%02d.png' % (grp // 16 + 1)))
		for k in range(8):
			c = sheet.crop((k * T, (grp % 16) * T, k * T + T, (grp % 16) * T + T)).resize((32, 32), Image.NEAREST)
			objs.paste(c, (k * 32, row * 32))
	objs.save(os.path.join(OUT, 'soccer-sim-objs.png'), optimize=True)

	chars = Image.new('RGBA', (8 * 32, 2 * 32))
	for row, grp in enumerate((CHAR_RED, CHAR_BLUE)):
		sheet = keyed(os.path.join(GRP, 'char%02d.png' % (grp // 16 + 1)))
		for k in range(8):
			c = sheet.crop((k * T, (grp % 16) * T, k * T + T, (grp % 16) * T + T)).resize((32, 32), Image.NEAREST)
			chars.paste(c, (k * 32, row * 32))
	chars.save(os.path.join(OUT, 'soccer-sim-chars.png'), optimize=True)
	print('web/account/ の soccer-sim-court.png・soccer-sim-court-front.png・soccer-sim-objs.png・soccer-sim-chars.png を作りました')


main()
