#!/usr/bin/env python3
# ===========================================================================
# 試合の再生（soccer-sim.js）で選手の頭の上に出す「吹き出し」の絵を、ゲームの吹き出しの素材から切り出す
#
#   python3 tools/soccer/make-soccer-balloons.py
#
# 材料（どちらも公開リポジトリにある）:
#   SboGrpData/grp/efc01.png                         吹き出しの絵の並び。1 コマ 16×16・横 8 コマ（クライアントは IDP_EFC01 を 2 倍に広げて 32×32 で描く。黒は透明）
#   Release/SBODATA(初期状態)/SboDataComEfcInfo.dat  吹き出し情報（COMEFCINFO。番号 1〜99）。1 つの番号につき アニメのコマ数・各コマの「待ち時間(×100 ミリ秒)」と
#                                                    「絵の番号 byGrpID」（コマの位置＝横 byGrpID%8・縦 byGrpID/8）。形式は SboSvrSaveLoadComEfc.cpp
#                                                    （カラム数・データ数・各カラムの名前と位置・データ。カラムは byAnimeCount・bySound・pAnime_byWait・pAnime_byGrpID）
#
# 出力（web/account/ に置く。soccer-sim.js が読む）:
#   soccer-sim-balloons.png  使っている絵のコマだけを、元と同じ並びのまま 2 倍（1 コマ 32×32）にして、黒を透明にした絵（横 8 コマ×必要な段）
#   soccer-sim-balloons.js   window.SBO_SOCCER_BALLOONS = { cell: 32, cols: 8, frames: { 吹き出し番号: [[待ち(×100ms), 絵の番号], …], … } }
#                            吹き出し番号→（絵の矩形＝cols・cell と絵の番号から出る）の表。クライアント（SboCliDrawScreen.cpp）の描き方と同じ：
#                            1 コマずつ「待ち×100 ミリ秒」見せて次のコマへ進み、最後のコマが終わると消える。ゲームの設定（texts の whistleBalloon など）で
#                            別の番号を選んでも、ここにある番号なら絵が出る（サーバーが管理画面で書き換えた吹き出し情報は反映されない＝初期状態の表）
# 依存: Pillow
# ===========================================================================
import json
import os
import struct

from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SRC_PNG = os.path.join(ROOT, 'SboGrpData', 'grp', 'efc01.png')
SRC_DAT = os.path.join(ROOT, 'Release', 'SBODATA(初期状態)', 'SboDataComEfcInfo.dat')
OUT_PNG = os.path.join(ROOT, 'web', 'account', 'soccer-sim-balloons.png')
OUT_JS = os.path.join(ROOT, 'web', 'account', 'soccer-sim-balloons.js')
CELL = 16          # 元の 1 コマ
COLS = 8           # 横のコマ数
SCALE = 2          # 出力は 2 倍（ゲームと同じ）


def read_dat(path):
    """吹き出し情報を {番号(1〜): [[wait, grpID], …]} で返す（コマが 0 の番号は含めない）"""
    d = open(path, 'rb').read()
    cols, n = struct.unpack_from('<II', d, 0)
    o = 8
    pos = {}
    for _ in range(cols):
        e = d.index(b'\0', o)
        name = d[o:e].decode('ascii')
        pos[name] = struct.unpack_from('<I', d, e + 1)[0]
        o = e + 5
    counts = list(d[pos['byAnimeCount']:pos['byAnimeCount'] + n])
    out = {}
    p = 0
    for i in range(n):
        c = counts[i]
        waits = list(d[pos['pAnime_byWait'] + p:pos['pAnime_byWait'] + p + c])
        grps = list(d[pos['pAnime_byGrpID'] + p:pos['pAnime_byGrpID'] + p + c])
        p += c
        if c:
            out[i + 1] = [[w, g] for w, g in zip(waits, grps)]
    return out


def main():
    frames = read_dat(SRC_DAT)
    used = sorted({g for fr in frames.values() for _, g in fr})
    src = Image.open(SRC_PNG).convert('RGBA')
    rows = max(used) // COLS + 1
    out = Image.new('RGBA', (COLS * CELL * SCALE, rows * CELL * SCALE), (0, 0, 0, 0))
    for g in used:
        x, y = (g % COLS) * CELL, (g // COLS) * CELL
        cell = src.crop((x, y, x + CELL, y + CELL)).resize((CELL * SCALE, CELL * SCALE), Image.NEAREST)
        px = cell.load()
        for yy in range(cell.height):
            for xx in range(cell.width):
                if px[xx, yy][:3] == (0, 0, 0):
                    px[xx, yy] = (0, 0, 0, 0)        # 黒は透明
        out.paste(cell, ((g % COLS) * CELL * SCALE, (g // COLS) * CELL * SCALE))
    out.save(OUT_PNG, optimize=True)
    body = json.dumps({'cell': CELL * SCALE, 'cols': COLS, 'frames': {str(k): v for k, v in sorted(frames.items())}}, separators=(',', ':'), ensure_ascii=False)
    with open(OUT_JS, 'w', encoding='utf-8') as f:
        f.write('/* 試合の再生の吹き出しの表。tools/soccer/make-soccer-balloons.py が作る（手で直さない）。soccer-sim-balloons.png のコマの並びと対応 */\n')
        f.write('window.SBO_SOCCER_BALLOONS = ' + body + ';\n')
    print('balloons', len(frames), 'cells', len(used), 'rows', rows, '->', OUT_PNG, OUT_JS)


if __name__ == '__main__':
    main()
