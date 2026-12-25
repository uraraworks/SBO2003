# 土地取りすごろくの CPU を Lua で書く

土地取りすごろく（モノポリー風。[land-sugoroku.md](land-sugoroku.md)）の **CPU が「止まった空き地を買うか」を決める判断** を、サーバーの再起動なしに Lua で書き換えられます。
仕組みは NPC の動き（[npc-brain.md](npc-brain.md)）と同じ土台（`NpcBrain`・データ API の `npcScript`）を使います。**判断だけ Lua、実行は C++** です。

## 使い方

1. データ API の `npcScript` にスクリプトを足す（`function land_buy(obs) … end` を 1 つ以上書く）。見本は [land-cpu-default.lua](land-cpu-default.lua)（今の既定と同じ判断）と [land-cpu-region.lua](land-cpu-region.lua)（地方そろえ重視）。
2. サブゲーム情報（すごろくの台。`byType` のすごろく・`byRule` が土地取り）の `detail.wLandScriptID` に、そのスクリプトの番号（`wID`）を入れる。`0` なら今までの C++ の判断。
3. 次に始まるゲームから効く（スクリプトの中身を `npcScript` で書き換えれば、再起動なしで次の判断から変わる）。

## フック land_buy(obs)

CPU が空き地に止まって購入を決める時に 1 回呼ばれます。`true`＝買う、`false`＝買わない、`nil`＝既定どおり。

| obs の項目 | 意味 |
| --- | --- |
| `me` | 自分の席（1〜4。`obs.players[obs.me]` が自分） |
| `players[]` | 席ごと `{gold, assets, lands, laps, pos, alive, cpu}`（所持金・総資産・持っている土地の数・周回数・いるコマ・遊んでいるか・CPU か） |
| `cell`・`region` | 止まったコマ（0〜27）・その地方（0〜7） |
| `price`・`toll` | その土地の値段・通行料 |
| `regionLands`・`regionMine`・`regionOthers` | その地方の土地の数（3）・自分が持つ数・他人が持つ数 |
| `reserve` | 既定の「残しておく所持金」（300） |
| `round`・`maxLaps` | 何周目か・終わる周回数 |
| `defaultBuy` | C++ の既定の判断（買うなら true） |
| `now`・`dt`・`mem` | 時刻(ms)・前回からの経過・席ごとの記憶（ゲームの始まりで空になる） |

## 安全の決まり

- スクリプトなし・番号 0・`land_buy` が無い・エラー・命令数の上限超え・`true/false/nil` 以外を返した、のどれでも **今までの C++ の判断と完全に同じ** になります（乱数は使いません）。
- 所持金が値段に足りないのに `true` を返しても、買えません（見送り扱い）。
- 続けて失敗した場合の自動停止・サンドボックス・命令数の上限は NPC のスクリプトと同じです。
- 保存時はデータ API が `wLandScriptID` の番号（`npcScript` にある wID か 0）を確かめます。

## 仕組みとテスト

- フックの入口は `NpcBrain::CallHook`（汎用フック。`SboSvrNpcBrain.cpp` の `s_apszGenericHooks` に `land_buy` を載せています）。呼び出しは `SboSvrSubGameProcLand.cpp` の `LandCpuDecideBuy`。
- 台の項目は `SUBGAME_SUGOROKUINFO::wLandScriptID`（保存は項目名つきの列に `wLandScriptID` を足しただけなので、古いデータはそのまま読めます）。
- 回帰テストは `tests/server` の `AY4`（true/false/nil・エラーで退避・obs の確認・番号 0 と存在しない番号・所持金不足・保存の往復）。
