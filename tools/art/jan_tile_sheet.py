# SboGrpData/grp/janjan/jan_tiles.png（正。手描き素材）と牌5枚の個別PNGの相互変換（編集用）。配置表は SboCliDrawScreen.cpp の s_JanTileSheet と同じ。
# 牌5枚を1枚にまとめる／分けて戻す。 使い方: python3 jan_tile_sheet.py pack <入力フォルダ> <出力png> / split <png> <出力フォルダ>
import sys, os
from PIL import Image
# 名前, x, y, 幅, 高さ（1倍の実寸。間は透明8ドット）
L = [("jan_tile_front", 8, 8, 32, 40), ("jan_tile_back", 56, 8, 32, 40),
     ("jan_tile_sel32", 104, 4, 36, 44), ("jan_tile_front16", 156, 8, 16, 20),
     ("jan_tile_back16", 188, 8, 16, 20)]
W, H = 212, 56
if sys.argv[1] == "pack":
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    for n, x, y, w, h in L:
        im.paste(Image.open(os.path.join(sys.argv[2], n + ".png")).convert("RGBA"), (x, y))
    im.save(sys.argv[3])
else:
    im = Image.open(sys.argv[2]).convert("RGBA"); os.makedirs(sys.argv[3], exist_ok=True)
    for n, x, y, w, h in L:
        im.crop((x, y, x + w, y + h)).save(os.path.join(sys.argv[3], n + ".png"))
