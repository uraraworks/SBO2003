#!/usr/bin/env python3
# measure-next.sh の出力（標準入力）の「log」の行から、最後の f（相手）・m（自分）の計数を足して表にする。
import re, sys
tot = {"f": [0] * 10, "m": [0] * 10}
n = 0
push = [0, 0, 0, 0, 0]
for line in sys.stdin:
    if not line.startswith("  log "):
        continue
    n += 1
    pf = re.findall(r'"p (\d+) (\d+) (\d+) (\d+) (\d+)"', line)
    if pf:
        push = [a + int(b) for a, b in zip(push, pf[-1])]
    for tag in ("f", "m"):
        found = re.findall(r'"%s((?: \d+){10})"' % tag, line)
        if found:
            v = [int(x) for x in found[-1].split()]
            tot[tag] = [a + b for a, b in zip(tot[tag], v)]
names = ["的中", "別のマスへ", "止まる読みが当たり", "止まる読みで動いた", "動かず"]
print("matches(log lines)=%d" % n)
for tag, label in (("f", "相手"), ("m", "自分")):
    for k, w in enumerate(("歩いた向きのまま(w)", "それ以外(n)")):
        v = tot[tag][k * 5:(k + 1) * 5]
        s = sum(v)
        print("%s %s: 件数=%d  " % (label, w, s) + "  ".join("%s=%d(%.1f%%)" % (names[i], v[i], 100.0 * v[i] / s if s else 0) for i in range(5)))
    v = [a + b for a, b in zip(tot[tag][:5], tot[tag][5:])]
    s = sum(v)
    print("%s 全体: 件数=%d  " % (label, s) + "  ".join("%s=%d(%.1f%%)" % (names[i], v[i], 100.0 * v[i] / s if s else 0) for i in range(5)))
    mv = v[0] + v[1] + v[3]
    if mv:
        print("%s 実際に 1 マス動いた %d 回のうち、向きの 1 歩先だった割合 = %.1f%%" % (label, mv, 100.0 * v[0] / mv))
hit, other, mine, none, lead = push
t = hit + other + mine + none
if t:
    print("相手が 1 歩先で押す形（foe_can_push_after）: %d 回 → 読みどおりに相手が押した %d(%.1f%%)・相手が別のマスへ押した %d(%.1f%%)・味方が先に押した %d(%.1f%%)・1.2 秒ボールが動かず %d(%.1f%%)。読みどおりの時、到着から押すまで 平均 %d ms" % (t, hit, 100.0 * hit / t, other, 100.0 * other / t, mine, 100.0 * mine / t, none, 100.0 * none / t, lead // hit if hit else 0))
