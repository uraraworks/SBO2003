# バランス調整ダッシュボード

本番データ（`report.py --refresh` で作る simdata.json）と、サーバーと同じ戦闘コード（`common/BattleSim.h`）を wasm にして、
ブラウザだけで「数字を変えたら目標チェックがすぐ変わる」ようにした 1 枚 HTML です。データは書き換えません（変更は覚え書きの一覧になるだけ）。

- 見る人の画面: 目標1（雑魚1体を1人で）の職×段階の表、目標3（ボス格を2〜3人／1人）、職業表・装備・敵・特技の数字を変える欄、変更の一覧。差分（▲▼）は元のデータとの比較。
- 数字の出し方は `report.py --goal-check` と同じ（`tools/balance/goal.json` の基準）。1 行 1 シナリオの入力行は Python 版と完全に同じことを確認済み。違いは乱数の引き方だけ（行ごとに seed 固定なので、変えていない所の差分は必ず 0）。

## 作り直し
```sh
. ~/emsdk/emsdk_env.sh                       # emsdk 7.0.0（共有キャッシュは sbo2003-buildcache の README）
tools/balance/dashboard/build.sh /tmp/dash    # /tmp/dash/sim_wasm.js（wasm 埋め込み）
python3 tools/balance/dashboard/make_page.py simdata.json /tmp/dash/sim_wasm.js dashboard.html
```
simdata.json は `python3 tools/balance/report.py --refresh --simdata simdata.json`（SBO2003_AI_KEY が要る・読むだけ）。
`battlesim_core.h` は CLI（battlesim.cpp）と wasm（dashboard/sim_wasm.cpp）の共通部分。
