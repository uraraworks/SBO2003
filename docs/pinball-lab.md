# ピンボール盤工房（/pinball-lab）

ピンボールの盤（バンパー・ターゲット・狙い的・ランプ・ロールオーバー・スリングショットの配置と物理）を、プレイヤーがブラウザで作って、その場で試し打ちできる独立した Web ページです。
ドット絵工房（`/kobo`）と同じ扱いで、ゲームの中の「話しかける」ではなく、URL で開くページにしました（ゲーム内の盤工房＝PR #458 は閉じた）。
**表示名（タイトル・見出し・説明）は「ピンボール盤工房」**。将来、ほかの工房（盤の絵の工房など）が出てきても並べられるよう、「ピンボール」の名前を付けています。

- URL とファイルの名前は **`/pinball-lab`** にした。`kobo`（ドット絵工房の `/kobo`・`kobo*.html`・`kobo*.js`）と同じく「`<名前>`＋拡張子」で、`web/account/pinball-lab*.html|js` を `tools/web/build.sh` がまとめて配る（`kobo*` と同じ `for` の形）。ほかのピンボールの工房を作る時は `/pinball-art-lab` のように、`pinball-lab` の前後に言葉を足す。
- **段階 A**：編集と試し打ち。ログイン不要で、作りかけはこの端末の localStorage だけ。段階 B を足しても、未ログインでも編集・試し打ち・書き出しは今まで通り使える（提案だけログインが要る）。リンクはどこにも張らず、URL を直接開く。
- **段階 B（実装済み・まだ公開していない）**：提案の送信・自分の提案の一覧・管理者の採用／見送り（下の「提案（段階 B）」）。リンクはまだどこにも張っていない。公開する時に `web/changes/changes.json` へ更新履歴を足す。

盤の JSON の形式は `docs/pinball-board-json.md`、盤そのものの仕様は `docs/pinball.md`。

## 構成

| ファイル | 役目 |
|---|---|
| `web/pinball-lab/pinball_lab.cpp` | wasm の元。`common/Pinball.h`（物理・ゲーム）・`PinballBoardJson.h`（盤 JSON の読み書き・検査）・`PinballGap.h`（すき間の検査）だけに依存する（SDL・互換層・ゲーム本体なし）。C の関数（`pbl_*`）を export する |
| `tools/pinball-lab/build.sh` | 上を Emscripten で `pinball_lab.wasm`（約 85KB）にする。`--no-entry`＋`STANDALONE_WASM`（JS の糊なしの wasm 1 つ）。`tools/web/build.sh` の中からも呼ばれる |
| `web/account/pinball-lab-core.js` | wasm の**薄い橋渡し**（`PinballLabCore`）。文字列・配列の受け渡しだけ。ブラウザと Node の両方で使える |
| `web/account/pinball-lab.html`・`pinball-lab.js` | ページ（見た目・編集・表示・入力）。盤のモデルは盤 JSON のオブジェクトそのもの |
| `tools/pinball-lab/ref_dump.cpp`・`compare.js` | wasm と C++ の結果の比較（下の「確かめ方」） |

**物理を JS に書き直していない**：球の動き・当たり・得点・範囲の丸め・JSON の検査・すき間の検査は、ゲーム（サーバー・クライアント）と同じ C++ の計算（整数の固定小数点）を wasm で動かす。JS は「盤を JSON にして wasm へ渡す」「`pbl_step` を 120Hz 相当で呼ぶ」「返ってきた位置を描く」だけ。

### 配信（サーバー）

- ページ：`sbosvr_net.js` が `/pinball-lab` を `/pinball-lab.html` に読み替える（`/kobo` と同じ）。API は無い。
- 版付き URL・キャッシュ・圧縮は既存の静的配信のまま：HTML の `<script src="…">` には `?v=<ハッシュ>` が付き、`window.SBO_ASSET_VER` に版の一覧が入る。`pinball-lab.js` は `SBO_ASSET_VER['pinball_lab.wasm']` を付けて wasm を `fetch` する（`.wasm` は `VER_EXT`・`ZIP_EXT`・`MIME` に元から入っている＝immutable で長く覚え、br／gzip で配る）。**配信側の変更はルーティングの 1 か所だけ**。
- 背景に薄く敷くゲームの盤の絵は、管理ページ用に `dist/admin-grp/` へ全部コピーされる `pinball_bg.png`（160×448）を借りる（追加のコピーなし）。無くても図形だけで動く。
- `tools/web/build.sh` が `dist/` に `pinball-lab.html`・`pinball-lab-core.js`・`pinball-lab.js`・`pinball_lab.wasm` を置く（wasm は `out/web/gen/pinball-lab/` に作ってからコピー）。

## ページ

画面は左に盤（canvas。設計座標 160×448 を等倍の整数倍で描く。縦持ちの狭い画面では盤の高さを画面に合わせ、幅は余白に収める）、右に入力欄。狭い画面では盤が先で、入力欄が下に並ぶ。

- **盤の表示**：壁・アーチ・フリッパー・穴の線は wasm が返す固定の形（`pbl_geom`）。バンパー（丸）・ターゲット（黄の線）・狙い的（青の線）・ランプの入口（緑の線）と出口（緑の○。出る速さの向きの線つき）・使わないバンパー・ターゲット（点線。狙い的・ランプは「使わない」＝置いていないので出さない）・すき間が狭い部品（赤）。ゲームの盤の絵は薄く敷く（チェックで切れる）。
- **編集**（試し打ちを止めている間）：
  - 部品をクリック／タッチで選び、ドラッグで動かす（**2 ドット単位**。範囲は wasm の定数 `pbl_const` から）。線の部品は両端をつかむと長さが変わる。ランプは出口の○もドラッグできる。
  - 選んだ部品はカーソルキーで 1 ドットずつ動く。Delete で消す。
  - **部品パレット**（右側のカード列の先頭にある、折りたたまないカード。狭い画面では盤の次に出る。マップエディタと同じ使い方。各ボタンは「アイコン＋名前＋置いた数/上限」で、アイコンは盤の描き方と同じ色・形の小さな canvas＝バンパーは橙の丸・ターゲットは金色の横線・狙い的は水色の横線・ランプは緑の線と出口の○＋点線、選択は矢印）：「選択」（部品を選んで動かす。ふだんの道具）・「バンパー」（上限 16）・「ターゲット」（上限 12）・「狙い的」（2 個まで）・「ランプ」（2 個まで）。種類を選んで盤をクリック／タッチすると、その位置（**2 ドット単位**にスナップ）に置き、置いたあとは「選択」に戻る（**続けて置くには「続けて置く」のチェックか Shift を押しながらクリック**。Esc で「選択」に戻る）。ボタンには「置いた数/上限」を出す。
    - 置く形：バンパーはクリック位置が中心。ターゲット・狙い的は横線で、クリック位置を中心に標準の幅 16。ランプはサンプル（`pbl_default`）のランプの形（入口の幅・出口の位置・出る速さ）を、入口の中心がクリック位置に来るよう動かしたもの（盤の右半分をクリックするとサンプルの右のランプの形、左半分なら左の形。その側が使用済みなら空いている方）。位置は範囲（`BX_MIN` など）に収め、収めた時は一言出す。上限に達していたら置かずに理由を出す。
    - 既存の部品と重なる所にも置ける（赤くなる＝すき間の検査の警告は今まで通り）。
    - **狙い的・ランプの扱い**：盤 JSON では 2 個固定（`aims`・`ramps` は書くならちょうど 2 個）。そこで「使わない（`off`）＝置いていない」とみなし、**置く＝空いている枠の `off` を外して位置を入れる／消す＝その枠を `off` にする**で、バンパー・ターゲットと同じ「置く／消す」に揃えた。`off` の枠は盤にも出さず、選べない。「この部品を使う」の欄も出さない（バンパー・ターゲットだけ残る）。消した枠の位置の値は JSON に残る（検査のため範囲内の値が要る）。
  - **レーン・スリング（物理の版 9）**：パレットに「レーン」（黄緑の細い横線。1 クリックに 1 本・最大 3 本。幅 16）と「スリング」（ピンクの太い斜めの線。最大 2 つ。クリック位置が盤の左半分なら「＼」・右半分なら「／」で、大きさ 24×20）を足した。どちらも選択・ドラッグ（スリングは両端をつかんで動かせる）・カーソルキー・Delete・「この部品を使う」・数字欄（レーン x1・x2・y、スリング x1・y1・x2・y2）が使える。盤 JSON は `rollovers`・`slings`（0 個の時はキーごと書かない。あれば `version: 2`）。試し打ちでは、通ったレーンが明るくなり、スキルショットで光るレーンは点滅し、全部点くと統計欄と盤の右上に「×2」「×3」が出る（スキルショットが決まると「SKILL SHOT +1000」）。スリングに当たると白く光る。すき間の検査はスリングを赤く出せる（ロールオーバーは検査しない）。
  - 「選んだ部品を消す」（バンパー・ターゲットは配列から削除＝後ろが前へ詰まり、使わない指定も一緒に動く。狙い的・ランプは上のとおり `off` にする）。
  - 「この部品を使う」（バンパー・ターゲットだけ。外すと点線＝使わない。足した部品＝バンパー 10 個目以降・ターゲット 7 個目以降は付けられない。盤 JSON の規則）。
  - 選んだ部品の数字欄、物理 10 項目の入力欄（範囲は wasm から）、名前（31 バイトまで）・作者・ひとこと（200 バイトまで）。長すぎる分は入力のたびに削る。
  - 「元に戻す」（60 回まで）。
  - **空の盤から始める**：作りかけが無い時（初めて開いた時）の盤は、**部品が 1 つも無い空の盤**（固定の形・物理の既定値はそのまま。バンパー 0・ターゲット 0・狙い的とランプは 2 つとも `off`。wasm の `pbl_default` の盤から JS が部品を空にして作る）。wasm は部品ゼロの盤を許す（バンパー 0〜16・ターゲット 0〜12。狙い的・ランプは 2 個固定）ので、最小構成の制限は無い。
  - 「サンプルを読み込む」＝標準の配置（`pbl_default`。バンパー 9・ターゲット 6・狙い的 2・ランプ 2・レーン 3・スリング 2）に置き換える。「盤を空にする」＝配置・物理・名前を空の盤に戻す。どちらも、今の盤が空の盤と違う（作りかけがある）時は確認ダイアログを出し、「元に戻す」で戻せる。「物理の数値を既定に戻す」（物理カードの中）＝物理 10 項目だけを標準の値に戻す（配置・名前はそのまま。元に戻せる）。
  - **カードの折りたたみ**：盤・盤の上のボタン列・部品パレットのカードは常に出す。盤の下／横のカード（検査の結果・選んだ部品・物理・盤の名前など・提案する・自分の提案・JSON）は最初は閉じていて、見出しの ▼ を押すとひらく（▲）。`<details>`/`<summary>` なので Enter・Space でも操作できる。開閉は保存しない。部品を選ぶと「選んだ部品」は自動でひらく。検査の結果に警告・エラーがある時は見出しに「警告あり（n）」「エラーあり（n）」の印が出る。管理者が提案の盤を開いている時のバナーは折りたたまない。
- **検査の結果**：編集のたびに wasm が (1) 範囲に丸めて読む（`PBJ_CLAMP|PBJ_GAP_WARN`。すき間などの警告は日本語）、(2) 提案に出せる形か（厳密な検査＝`PBJ_NAME_REQUIRED`。名前が無い・すき間が狭いなどの理由。**使う部品が 1 つも無い盤は、wasm は通すが画面もサーバーも「部品を 1 つ以上置いてください」で断る**）を答える。結果は盤の横に並ぶ。
- **試し打ち**：部品が 0 個でも動く（球は打ち出されて、そのまま穴へ落ちる）。ボタンで ON/OFF（ON の間は編集を止める）。**X か ←＝左、→＝右、↓を押して離すと打ち出し**（押した長さで強さが変わる＝ゲームと同じ溜め）。スマホ用に画面ボタン（左・右・打ち出し。同時押しできる）。得点・何球目（3 球）・落ちた回数・コンボ・打ち出しの溜めのゲージを出す。3 球落ちたら「おしまい」で、↓を離すともう一度。球数・ボールセーブ・得点などの台の設定は既定（`PinballConfig::SetDefault`）。
- **JSON**：「書き出す（コピー）」＝今の盤を JSON にして欄へ出し、クリップボードへコピー（失敗したら欄を選んでコピーを促す）。「読み込む」＝欄の JSON を読む（範囲外は丸めて警告、読めなければ理由を日本語で出して今の盤はそのまま）。読み込みは「元に戻す」で取り消せる。
- **スマホ**：盤の canvas だけ `touch-action: none`（盤の上は 1 本指でドラッグ。ページのスクロールは盤の外の余白・入力欄で）。入力欄の文字は 16px（iPhone で拡大されない）。

### 保存（localStorage）

- キー `pinball_lab_draft:v1`、中身 `{ v: 1, at: <保存時刻>, board: <盤 JSON のオブジェクト> }`。編集のたびに 0.3 秒おいて保存（読み書きとも `try/catch`。使えない・壊れていてもページは動き、空の盤から始める）。
- 次に開いた時は、保存された盤を wasm の `pbl_load`（丸めて読む）で読み直して続きから（「前回の続きから開きました（日時）」と出す）。読めなければ空の盤（作りかけが無い時も空の盤）。以前の版が保存した作りかけ（部品入りの盤）もそのまま読む。
- 元に戻す・選択・試し打ちは保存しない。保存先はこの端末のこのブラウザだけ（サーバー・他の端末には行かない）。

## wasm の API（`pbl_*`。`pinball_lab.cpp`）

文字列は wasm のメモリの**入力欄**（`pbl_in_buf`。64KB）へ UTF-8 で書いて長さを渡し、結果の文字列は**出力欄**（`pbl_out_buf`、長さは `pbl_msg_len`）から読む。配列（状態・形）は `int32` の配列のポインタを返す（JS は毎回 `new Int32Array(memory.buffer, ptr, n)`。メモリが増えると `buffer` が変わるため）。位置・速度は固定小数点（1 ドット＝256）で、JS が描く時に 256 で割る。

| 関数 | 意味 |
|---|---|
| `pbl_default()` | 今の盤を**工房のサンプル**（名前などは空）にする（版 9：`PinballShape::SetLabSample`＝既定の盤にロールオーバー 3 本・スリング 2 つを足したもの。レーンは試し打ちの実測で、球がよく通る所（右の壁沿いを上る x≈138 と、アーチを回って左の壁沿いに降りる x≈22）に置いてある（`{120,139,y40}`・`{16,34,y40}`・`{12,30,y64}`。どれも約 5 割の球が通る。真ん中は 1 ％未満で、既定のスロットの位置では 1〜2 ％）。サーバーの既定の盤 `SetDefault` は変えない） |
| `pbl_load(len, flags)` | 入力欄の盤 JSON を今の盤にする。`flags` は `PBJ_*`（`PBJ_CLAMP`=1・`PBJ_GAP_WARN`=2・`PBJ_NAME_REQUIRED`=4。編集中は 3）。成功＝1（出力欄に警告を改行区切りで）・失敗＝0（出力欄に日本語の理由。**今の盤は変わらない**） |
| `pbl_check(len, flags)` | `pbl_load` と同じ検査だけ（今の盤は変えない）。提案前の厳密な検査（`flags=4`）に使う |
| `pbl_to_json()` | 今の盤を盤 JSON にして出力欄へ（範囲に丸めた形。`PinballBoardToJson`）。成功＝1・失敗＝0 |
| `pbl_gap()` | すき間の検査（`PinballGapCheck`）。狭い部品の数を返し、出力欄の 34 バイトに「バンパー 16・ターゲット 12・狙い的 2・ランプの出口 2・スリングショット 2」の 0/1（JSON の並びの番号。版 9 まで 32 バイト。ロールオーバーは検査しない） |
| `pbl_flash_bit(kind, i)`・`pbl_mask_bit(kind, i)` | 当たった印・倒れた印のビット番号（kind 0=バンパー 1=ターゲット 2=狙い的 3=ランプ入口。版 9 で 4=ロールオーバー・5=スリングショット。この 2 つは `state().flash2` のビット番号で、`flash` ではない） |
| `pbl_start()` | 今の盤で試し打ちを始める（球は打ち出しレーンで待つ） |
| `pbl_step(input)` | 1 ステップ（1/120 秒）進める。`input` のビット 1=左・2=右・4=↓。↓は押している間だけ溜まり、離した時に打ち出す。出来事（`PB_EV_*`）のビットを返す |
| `pbl_state()`・`pbl_state_len()` | 状態の `int32` 配列（下表）。`flash`・`events` は読むと 0 に戻る |
| `pbl_geom()`・`pbl_geom_len()` | 固定の形（壁の線・アーチ・フリッパーの軸・レーン・待ち位置・穴）。描画用 |
| `pbl_const(i)` | 定数。0=盤の幅 160・1=高さ 448・2=`PB_FP`・3=球の半径・4=バンパーの半径・5=フリッパーの太さの半分・6=ターゲットの太さの半分・7〜12=位置の範囲（バンパー x の最小・最大、的の x の最小・最大、y の最小・最大）・13=バンパー上限 16・14=ターゲット上限 12・15=ランプの出る速さの上限・16=既定のバンパー数 9・17=既定のターゲット数 6・18=ステップ数/秒 120・19=打ち出しの溜め切りまで(ms)・…（全部は `pinball-lab-core.js` の `CONST_NAMES`）。32〜51=物理 10 項目の最小・最大（`gravity` から `vMax` の順） |
| `pbl_physics_ver()` | 物理の版（`PB_PHYSICS_VER`。いま 9） |
| `pbl_const(52〜63)` | 版 9 で足した定数（`pinball-lab-core.js` の `CONST2_NAMES`）：52=`ROLLS_MAX`(3)・53=`SLINGS_MAX`(2)・54=`SY_MAX`（スリングの y の上限）・55=`SLING_R`・56=`ROLL_SCORE`(50)・57=`ROLL_MULT_MAX`(3)・58=`SKILL_BONUS`(1000)・59=`SLING_KICK`・60=`SLING_SCORE`(10)・61=`OFF_ROLL0`(19)・62=`OFF_SLING0`(22)・63=`FLASH2_SLING0`(3) |

`pbl_state` の並び（`pinball-lab-core.js` の `STATE_NAMES`。末尾に版 9 の `flash2`（ロールオーバー bit0〜2・スリング bit3〜4。読むと 0）・`rollMask`・`rollLevel`・`skillLane`（光るレーン。-1＝無し）・`skillOk`・`rollMul`（得点の倍率 1〜3）を足した）：`phase`（0=待ち 1=プレイ 3=終了）・`ballX`・`ballY`・`vx`・`vy`・`angL`・`angR`（フリッパーの段階 0〜12）・`holdL`・`holdR`・`targetMask`（倒れた印）・`flash`（当たった印。前回読んでから）・`score`・`ballsLeft`・`ballNo`（何球目）・`ballsTotal`・`drains`（落ちた回数。ボールセーブで戻った分も数える）・`saves`・`combo`・`ramp`・`rampNo`・`step`・`events`・`chargePct`（溜め 0〜100）・`launches`・`tipLx`・`tipLy`・`tipRx`・`tipRy`（フリッパーの先端）・`saveSteps`・`comboPct`（コンボの倍率。100＝×1.0）・`ballHits`（この球のヒット数）・`bonus`（直近の球ごとのボーナス点）・`bonusNo`（ボーナスが入った通し番号）。試し打ちの画面にも「COMBO n ×1.5」「BALL BONUS n」を出す。

`PinballLabCore.load(bytes)`（Promise）が `{ C, setDefault, load, check, toJson, gap, flashBit, maskBit, start, step, state, geom, physicsVer, PHASE, EV, KEY }` を返す。`load`・`check` は `{ ok, text, warnings[] }`、`toJson` は `{ ok, text }`。

## 確かめ方

- **wasm ⇔ C++ の比較**（`tools/pinball-lab/compare.js`）：`tools/pinball-lab/build.sh` で wasm を作ってから `node tools/pinball-lab/compare.js`（g++ が要る）。`ref_dump.cpp`（`common/Pinball*.h` を直接呼ぶ基準）をビルドして、同じ条件の結果を文字列で突き合わせる。**全部一致なら終了コード 0**。
  - 試し打ち：`tests/server/pinball_test.cpp` の「ボールのコピーから続けても同じ」と同じ打ち方（打ち出し 800ms → 400 ステップ → 左を上げて 400 ステップ）と、「決定的」と同じ疑似乱数でフリッパー・打ち出しを不規則に入れた 7200 ステップ（既定の盤と、配置・物理を変えた盤）。10 ステップごとの位置・速度・フリッパー・倒れた印・得点・残り球・コンボ・落ちた回数・当たった印・出来事が一致。
  - 盤 JSON：既定の盤の書き出し→読み込み→書き出し、`pinball_test.cpp` の「断る JSON」と同じ置換（範囲外・個数・型・形式・版・名前・文字種・大きさ・深さ・すき間など約 50 件）の**エラー文が一字一句同じ**こと（読み込みと検査だけの両方）。失敗した読み込みが盤を変えないこと。
  - すき間：赤くなる部品の組（バンパー・ターゲット・狙い的・ランプ出口）が C++ と同じ。
- C++ の単体テスト（物理は変えていない）：`g++ -std=c++14 -O1 -I. tests/server/pinball_test.cpp -o /tmp/pbtest-lab && /tmp/pbtest-lab`。
- ページ：ローカルでサーバー（`tools/server/run.sh`。`out/web/dist` を配る）を立てて `/pinball-lab` を開く。ブラウザの操作（パレットで置く・部品のドラッグ・消す・サンプル読み込み・物理欄・試し打ち・JSON 往復・保存→再読み込み・スマホ幅）は Playwright で確かめた。

## 提案（段階 B）

プレイヤーが作った盤を「提案」として送り、管理者が採用／見送りする。認証・保存・制限・管理画面の流儀はドット絵工房（`docs/kobo.md`）に合わせた。
サーバーは `server/node/sbosvr_pinball_lab.js`（`Module['sboPinballLab']`。`CMakeLists.txt` の pre-js に足し、`sbosvr_net.js` が kobo の次で `handleHttp` に回す）。

### 決めたこと

- **検査の方法**：サーバー（Node）から C 側の `PinballBoardJson.h` を直接は呼べないので、**段階 A の wasm（`pinball_lab.wasm`＋`pinball-lab-core.js`）を Node で読み込んで検査する**。ブラウザと同じ C++ の検査が通るので、ページの「提案に出せる形か」と結果が食い違わない。wasm は配信フォルダ（`sbosvr_net.js` の `wwwDir()`）から読む（`tools/web/build.sh` が `dist/` に置く）。確認用の stub は `Module['sboPinballLabWasm']`・`['sboPinballLabCore']` で場所を渡す。読めない時は API が 503 `checker`。
  - 検査は `PBJ_NAME_REQUIRED`（`flags=4`＝厳密。範囲外・個数・型・すき間・名前なしを誤りにする）。**使う部品が 0 個の盤は断る**（wasm は通すので、サーバーが正規の形で数える。`bad_board`＋「部品を 1 つ以上置いてください」。管理者の詳細の検査にも同じ規則）。通ったものだけ、`pbl_load`→`pbl_to_json` の**正規の形**にして保存する。
  - 提案の盤 JSON の名前・ひとこと（`description`）はサーバーが送られた値で入れ直し、**作者（`author`）は空**にする（作者はクライアントに名乗らせない。表示はアカウントのキャラ名か匿名）。
- **採用の範囲**：採用＝サブゲーム情報に `byType` 6 の新しいレコードを作る（`{byType:6, detail:{boardJson}}`。データ API の内部処理 `sbosvr_data.js` の `ext.applyOne`＝管理ページのレシピ保存と同じ「検査→反映→変更履歴 1 件」。管理ページの「AI連携」の変更履歴から元に戻せる）。さらに任意で「この台（サブゲーム番号）の選べる盤に追加」（`tableId`）も実装した：台の `byBoardCount`・`awBoardInfo`・`szBoardNameN` を更新（履歴はもう 1 件）。選べる盤が 0 件の台は、台自身を 1 番目（名前「もとの盤」）に残してから足す。8 件までで、`byType` 6 でない台・満杯は足せず、採用だけが成立して `tableError` を返す。盤のサブゲーム情報には名前の欄が無いので、**名前は台の「選べる盤の名前」に使う**（台へ足さない時は提案の記録 `adoptedName` にだけ残る）。
  - 採用後に履歴を「元に戻す」と、サブゲーム情報の側は戻るが、提案の記録は「採用」のまま残る（提案の状態を自動では戻さない）。
- **管理者の試し打ち**：管理画面内に窓は作らず、`/pinball-lab?proposal=<提案 id>` を新しい窓で開く。ページが `POST /api/admin/pinball-lab/get` を管理ページのログイン Cookie で呼んで盤を読み込む（未ログインなら案内を出して通常の編集ページのまま）。この時、ページは作りかけの保存・復元をしない（管理者の localStorage の作りかけを上書きしない）。
- **同じ盤**：盤の同一性＝名前・作者・ひとことを除いた正規の盤 JSON の SHA-256（`hash`）。自分の提案中・採用済みの盤と同じなら `duplicate` で断る。別の人の「提案中」と同じなら受けて、管理者の画面に `dupOf`（同じ盤の別の提案）を出す。取り下げた提案はハッシュを消す。
- **公開**：採用された盤の名前・作者だけを返す `publicView`（匿名は作者なし）は用意したが、どの API にも繋いでいない。他人の提案は管理者以外には見えない。

### 保存

- 一覧：`SBODATA/SboWebPinballLab.json`（`{version:1, proposals:[]}`。盤の中身は入れない）。盤 JSON：`SBODATA/pinball-lab/<id>.json`（正規の形。取り下げると消す）。どちらも別名で書いてから rename。
- 提案：`{id, account, name(出した時のキャラ名), anonymous, title(盤の名前), note(ひとこと), hash, status, reply, replyAt, agree(同意した文面の版), at, decidedAt, ip}`。採用すると `adoptedName`・`subGameId`・`historyId`、台に足すと `tableId`・`tableHistoryId` が付く。
- 状態：`pending`（提案中）→ `adopted`（採用）／`declined`（見送り）。`declined` は管理者が `reopen` で `pending` に戻せる（見送りの後でも採用できる）。`withdrawn`（取り下げ）は中身を消して印だけ残し、1 日の回数に数えるため 1 日で消える。

### API（すべて POST・JSON。エラーは `{error:'コード'}`）

プレイヤー（`token` は localStorage の `sbo_device_token`）：

| URL | 送る | 返す |
| --- | --- | --- |
| `/api/pinball-lab/me` | `{token}` | `{account, name, canPost}` |
| `/api/pinball-lab/propose` | `{token, board(盤 JSON のオブジェクトか文字列), name?, note?, anonymous, agree:true}` | `{ok, proposal}` |
| `/api/pinball-lab/my` | `{token}` | `{proposals:[{id,title,note,anonymous,authorName,status,reply,replyAt,at,decidedAt,adoptedName?,board}], limits}`（新しい順 50 件まで。`board` は盤 JSON の文字列＝開き直して続きから） |
| `/api/pinball-lab/withdraw` | `{token, id}` | `{ok}`（自分の・提案中だけ） |

管理者（`session`。Cookie でもよい）：

| URL | 送る | 返す |
| --- | --- | --- |
| `/api/admin/pinball-lab/list` | `{session, status?}` | `{proposals:[account・charName・dupOf・subGameId など付き], counts:{pending}}` |
| `/api/admin/pinball-lab/get` | `{session, id}` | `{ok, proposal:{…, board, check:{strictOk, strictText, warnings, readable}}}`（`check` はその時の検査） |
| `/api/admin/pinball-lab/decide` | `{session, id, action, name?, reply?, tableId?}` | `{ok, proposal, subGameId?, historyId?, tableError?}`。`action`＝`adopt`（`name` で盤名を直す・`reply` は任意・`tableId` で台へ追加）／`decline`（`reply` 必須）／`reply`（返事だけ書き直す）／`reopen` |

エラーコード：`invalid_token`(401)・`no_char`・`agree`（同意なし）・`bad_board`（`message` に日本語の理由）・`long`（`what`＝name/note/reply）・`wait`（`waitSeconds`）・`too_many`（1 日の上限）・`pending_max`（提案中の上限）・`duplicate`（`mine`）・`not_found`(404)・`not_allowed`・`empty`（見送りの理由なし）・`checker`(503)・`data_unavailable`(503)・`adopt_failed`・`bad_table`・`session`(401)。

### 制限（`Module['sboPinballLabLimits']` で変えられる）

1 アカウント：提案は 1 分に 1 件（`newInterval`）・1 日 5 件（`perDay`。取り下げた分も数える）・提案中は 5 件まで（`pendingMax`）。盤 JSON は 16KiB まで（wasm の検査側の上限。受け取る本文は 64KB まで）、名前 31 バイト・ひとこと 200 バイト・返事 1000 字。提案は全体で 5000 件まで。

### ページ（/pinball-lab）

未ログインでも編集・試し打ち・書き出しは使え、「提案する」の欄にはログインの案内が出る（`/kobo` と同じ：ゲームにログインした端末の `sbo_device_token`。キャラが無ければ先に作る案内）。ログイン済みなら、作者の表示（キャラ名／匿名）・同意（自分で作った／GPLv3 で配布されることがある／採用されないこともある）・厳密な検査の結果（通らなければ理由を日本語で出してボタンを押せない）を出す。「自分の提案」に状態・管理者の返事・「盤を開く」（編集欄へ読み込み。元に戻せる）・「取り下げる」（提案中のみ）が並ぶ。名前・ひとこと・返事は `textContent` で出す（HTML として解釈しない）。

### 管理画面（/admin の「盤工房」タブ。`web/account/admin-pinball.js`）

タブのバッジは提案中の数。一覧は状態（提案中／採用／見送り／すべて）で絞り込み、提案者のキャラ名とアカウント（匿名でも分かる）・同じ盤の提案の印を出す。詳細は名前・作者の表示・ひとこと・検査の結果・盤 JSON・返事の欄。「試し打ち（新しい窓で開く）」、「採用する」（盤の名前を直せる・台の番号（任意）・返事）、「見送る」（返事が必須）、「返事だけ保存」、見送りの「提案中に戻す」。

### 確かめ方（段階 B）

- API：`node tools/pinball-lab/test-api.js`（要 `out/pinball-lab/pinball_lab.wasm`）。`tools/kobo/stub-server.js` を子プロセスで起動する（stub は盤工房の API・`/pinball-lab`・wasm も配る）。提案→一覧→取り下げ→管理者の採用／見送り→提案者に返事、検査に通らない盤・同意なし・回数超過・重複・他人の提案や管理者でない人の操作の拒否を確かめる。
- stub では C 側が無いので、データ API（`ext.applyOne`）は偽物で、サブゲーム情報の入れ物はメモリ上（`GET /__stub/subgames` で見る）。**本物のサブゲーム情報への書き込みは、wasm のサーバーをビルドしていないため未確認**（`applyOne` は `apiAdminRecipeSave` と同じ手順で書いた）。
- ページ・管理画面：`node tools/kobo/stub-server.js --port 8791 --data <フォルダ> --fast` を立てて Playwright で、提案→管理画面で見る→試し打ち→採用→（偽の）サブゲーム情報に盤ができる→提案者に返事、まで確かめた。

## まだ作っていないこと

- 遊べるかの自動検査（`docs/pinball-board-json.md` の 7 章）。
- 採用された盤の公開（名前・作者の一覧）。ページへのリンク（ゲーム内のお知らせ・ドット絵工房との行き来）。公開する時は `web/changes/changes.json` に更新履歴を足す（`CLAUDE.md`）。
