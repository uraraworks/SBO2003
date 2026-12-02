# ピンボール盤工房（/pinball-lab）

ピンボールの盤（バンパー・ターゲット・狙い的・ランプの配置と物理）を、プレイヤーがブラウザで作って、その場で試し打ちできる独立した Web ページです。
ドット絵工房（`/kobo`）と同じ扱いで、ゲームの中の「話しかける」ではなく、URL で開くページにしました（ゲーム内の盤工房＝PR #458 は閉じた）。
**表示名（タイトル・見出し・説明）は「ピンボール盤工房」**。将来、ほかの工房（盤の絵の工房など）が出てきても並べられるよう、「ピンボール」の名前を付けています。

- URL とファイルの名前は **`/pinball-lab`** にした。`kobo`（ドット絵工房の `/kobo`・`kobo*.html`・`kobo*.js`）と同じく「`<名前>`＋拡張子」で、`web/account/pinball-lab*.html|js` を `tools/web/build.sh` がまとめて配る（`kobo*` と同じ `for` の形）。ほかのピンボールの工房を作る時は `/pinball-art-lab` のように、`pinball-lab` の前後に言葉を足す。
- **いまの段階（段階 A）**：編集と試し打ちまで。サーバーには何も送らず、何も保存しない（作りかけはこの端末の localStorage だけ）。ログイン・認証なし。リンクはどこにも張らず、URL を直接開く。
- **段階 B（次）**：提案の送信・管理者の採用など（末尾の「段階 B で作るもの」）。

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

- **盤の表示**：壁・アーチ・フリッパー・穴の線は wasm が返す固定の形（`pbl_geom`）。バンパー（丸）・ターゲット（黄の線）・狙い的（青の線）・ランプの入口（緑の線）と出口（緑の○。出る速さの向きの線つき）・使わない部品（点線）・すき間が狭い部品（赤）。ゲームの盤の絵は薄く敷く（チェックで切れる）。
- **編集**（試し打ちを止めている間）：
  - 部品をクリック／タッチで選び、ドラッグで動かす（**2 ドット単位**。範囲は wasm の定数 `pbl_const` から）。線の部品は両端をつかむと長さが変わる。ランプは出口の○もドラッグできる。
  - 選んだ部品はカーソルキーで 1 ドットずつ動く。Delete で消す。
  - 「バンパーを足す」（上限 16）「ターゲットを足す」（上限 12）：置き場所は、盤の真ん中から外へ向かって「すき間の検査（wasm）が今より悪くならない最初の場所」を探して決める。「選んだ部品を消す」（バンパー・ターゲットだけ。後ろが前へ詰まり、使わない指定も一緒に動く）。
  - 「この部品を使う」（外すと点線＝使わない。足した部品＝バンパー 10 個目以降・ターゲット 7 個目以降は付けられない。盤 JSON の規則）。
  - 選んだ部品の数字欄、物理 10 項目の入力欄（範囲は wasm から）、名前（31 バイトまで）・作者・ひとこと（200 バイトまで）。長すぎる分は入力のたびに削る。
  - 「元に戻す」（60 回まで）・「既定に戻す」（配置・物理・名前を標準の盤へ。確認あり）。
- **検査の結果**：編集のたびに wasm が (1) 範囲に丸めて読む（`PBJ_CLAMP|PBJ_GAP_WARN`。すき間などの警告は日本語）、(2) 提案に出せる形か（厳密な検査＝`PBJ_NAME_REQUIRED`。名前が無い・すき間が狭いなどの理由）を答える。結果は盤の横に並ぶ。
- **試し打ち**：ボタンで ON/OFF（ON の間は編集を止める）。**X か ←＝左、→＝右、↓を押して離すと打ち出し**（押した長さで強さが変わる＝ゲームと同じ溜め）。スマホ用に画面ボタン（左・右・打ち出し。同時押しできる）。得点・何球目（3 球）・落ちた回数・コンボ・打ち出しの溜めのゲージを出す。3 球落ちたら「おしまい」で、↓を離すともう一度。球数・ボールセーブ・得点などの台の設定は既定（`PinballConfig::SetDefault`）。
- **JSON**：「書き出す（コピー）」＝今の盤を JSON にして欄へ出し、クリップボードへコピー（失敗したら欄を選んでコピーを促す）。「読み込む」＝欄の JSON を読む（範囲外は丸めて警告、読めなければ理由を日本語で出して今の盤はそのまま）。読み込みは「元に戻す」で取り消せる。
- **スマホ**：盤の canvas だけ `touch-action: none`（盤の上は 1 本指でドラッグ。ページのスクロールは盤の外の余白・入力欄で）。入力欄の文字は 16px（iPhone で拡大されない）。

### 保存（localStorage）

- キー `pinball_lab_draft:v1`、中身 `{ v: 1, at: <保存時刻>, board: <盤 JSON のオブジェクト> }`。編集のたびに 0.3 秒おいて保存（読み書きとも `try/catch`。使えない・壊れていてもページは動き、標準の盤から始める）。
- 次に開いた時は、保存された盤を wasm の `pbl_load`（丸めて読む）で読み直して続きから（「前回の続きから開きました（日時）」と出す）。読めなければ標準の盤。
- 元に戻す・選択・試し打ちは保存しない。保存先はこの端末のこのブラウザだけ（サーバー・他の端末には行かない）。

## wasm の API（`pbl_*`。`pinball_lab.cpp`）

文字列は wasm のメモリの**入力欄**（`pbl_in_buf`。64KB）へ UTF-8 で書いて長さを渡し、結果の文字列は**出力欄**（`pbl_out_buf`、長さは `pbl_msg_len`）から読む。配列（状態・形）は `int32` の配列のポインタを返す（JS は毎回 `new Int32Array(memory.buffer, ptr, n)`。メモリが増えると `buffer` が変わるため）。位置・速度は固定小数点（1 ドット＝256）で、JS が描く時に 256 で割る。

| 関数 | 意味 |
|---|---|
| `pbl_default()` | 今の盤を標準の盤（名前などは空）にする |
| `pbl_load(len, flags)` | 入力欄の盤 JSON を今の盤にする。`flags` は `PBJ_*`（`PBJ_CLAMP`=1・`PBJ_GAP_WARN`=2・`PBJ_NAME_REQUIRED`=4。編集中は 3）。成功＝1（出力欄に警告を改行区切りで）・失敗＝0（出力欄に日本語の理由。**今の盤は変わらない**） |
| `pbl_check(len, flags)` | `pbl_load` と同じ検査だけ（今の盤は変えない）。提案前の厳密な検査（`flags=4`）に使う |
| `pbl_to_json()` | 今の盤を盤 JSON にして出力欄へ（範囲に丸めた形。`PinballBoardToJson`）。成功＝1・失敗＝0 |
| `pbl_gap()` | すき間の検査（`PinballGapCheck`）。狭い部品の数を返し、出力欄の 32 バイトに「バンパー 16・ターゲット 12・狙い的 2・ランプの出口 2」の 0/1（JSON の並びの番号） |
| `pbl_flash_bit(kind, i)`・`pbl_mask_bit(kind, i)` | 当たった印・倒れた印のビット番号（kind 0=バンパー 1=ターゲット 2=狙い的 3=ランプ入口） |
| `pbl_start()` | 今の盤で試し打ちを始める（球は打ち出しレーンで待つ） |
| `pbl_step(input)` | 1 ステップ（1/120 秒）進める。`input` のビット 1=左・2=右・4=↓。↓は押している間だけ溜まり、離した時に打ち出す。出来事（`PB_EV_*`）のビットを返す |
| `pbl_state()`・`pbl_state_len()` | 状態の `int32` 配列（下表）。`flash`・`events` は読むと 0 に戻る |
| `pbl_geom()`・`pbl_geom_len()` | 固定の形（壁の線・アーチ・フリッパーの軸・レーン・待ち位置・穴）。描画用 |
| `pbl_const(i)` | 定数。0=盤の幅 160・1=高さ 448・2=`PB_FP`・3=球の半径・4=バンパーの半径・5=フリッパーの太さの半分・6=ターゲットの太さの半分・7〜12=位置の範囲（バンパー x の最小・最大、的の x の最小・最大、y の最小・最大）・13=バンパー上限 16・14=ターゲット上限 12・15=ランプの出る速さの上限・16=既定のバンパー数 9・17=既定のターゲット数 6・18=ステップ数/秒 120・19=打ち出しの溜め切りまで(ms)・…（全部は `pinball-lab-core.js` の `CONST_NAMES`）。32〜51=物理 10 項目の最小・最大（`gravity` から `vMax` の順） |
| `pbl_physics_ver()` | 物理の版（`PB_PHYSICS_VER`。いま 7） |

`pbl_state` の並び（`pinball-lab-core.js` の `STATE_NAMES`）：`phase`（0=待ち 1=プレイ 3=終了）・`ballX`・`ballY`・`vx`・`vy`・`angL`・`angR`（フリッパーの段階 0〜12）・`holdL`・`holdR`・`targetMask`（倒れた印）・`flash`（当たった印。前回読んでから）・`score`・`ballsLeft`・`ballNo`（何球目）・`ballsTotal`・`drains`（落ちた回数。ボールセーブで戻った分も数える）・`saves`・`combo`・`ramp`・`rampNo`・`step`・`events`・`chargePct`（溜め 0〜100）・`launches`・`tipLx`・`tipLy`・`tipRx`・`tipRy`（フリッパーの先端）・`saveSteps`。

`PinballLabCore.load(bytes)`（Promise）が `{ C, setDefault, load, check, toJson, gap, flashBit, maskBit, start, step, state, geom, physicsVer, PHASE, EV, KEY }` を返す。`load`・`check` は `{ ok, text, warnings[] }`、`toJson` は `{ ok, text }`。

## 確かめ方

- **wasm ⇔ C++ の比較**（`tools/pinball-lab/compare.js`）：`tools/pinball-lab/build.sh` で wasm を作ってから `node tools/pinball-lab/compare.js`（g++ が要る）。`ref_dump.cpp`（`common/Pinball*.h` を直接呼ぶ基準）をビルドして、同じ条件の結果を文字列で突き合わせる。**全部一致なら終了コード 0**。
  - 試し打ち：`tests/server/pinball_test.cpp` の「ボールのコピーから続けても同じ」と同じ打ち方（打ち出し 800ms → 400 ステップ → 左を上げて 400 ステップ）と、「決定的」と同じ疑似乱数でフリッパー・打ち出しを不規則に入れた 7200 ステップ（既定の盤と、配置・物理を変えた盤）。10 ステップごとの位置・速度・フリッパー・倒れた印・得点・残り球・コンボ・落ちた回数・当たった印・出来事が一致。
  - 盤 JSON：既定の盤の書き出し→読み込み→書き出し、`pinball_test.cpp` の「断る JSON」と同じ置換（範囲外・個数・型・形式・版・名前・文字種・大きさ・深さ・すき間など約 50 件）の**エラー文が一字一句同じ**こと（読み込みと検査だけの両方）。失敗した読み込みが盤を変えないこと。
  - すき間：赤くなる部品の組（バンパー・ターゲット・狙い的・ランプ出口）が C++ と同じ。
- C++ の単体テスト（物理は変えていない）：`g++ -std=c++14 -O1 -I. tests/server/pinball_test.cpp -o /tmp/pbtest-lab && /tmp/pbtest-lab`。
- ページ：ローカルでサーバー（`tools/server/run.sh`。`out/web/dist` を配る）を立てて `/pinball-lab` を開く。ブラウザの操作（部品のドラッグ・足す消す・物理欄・試し打ち・JSON 往復・保存→再読み込み・スマホ幅）は Playwright で確かめた。

## 段階 B で作るもの（今回は作っていない）

1. **提案の送信**：盤 JSON を、名前・作者（キャラ名か匿名かを選ぶ）・ひとこと・同意（自分で作った／GPLv3 で配布されることがある／採用されないこともある、など。`docs/kobo.md` の同意の形）つきでサーバーへ送る。受け付けは厳密な検査（`PBJ_NAME_REQUIRED`）。ページの「検査の結果」にある「提案に出せる形か」の表示は、その検査の先取り。
2. **認証**：ドット絵工房と同じ、キャラを持つ端末の `sbo_device_token`（localStorage）。ログインしていない人は今まで通り編集・試し打ち・JSON の書き出しまでは使え、送信だけ断る。
3. **置き場**：提案の保存先（`docs/pinball-board-json.md` の「投稿の置き場」）。承認前の盤を、台の盤の選択へ出さない。1 日あたりの回数の制限・間隔の制限（`sbosvr_kobo.js` に倣う）。
4. **管理者の採用**：管理ページ（`/admin`）に「盤工房」タブ（`admin-kobo.js` に倣う）。提案の一覧・試し打ち・採用して台に載せる／見送り＋返事。
5. 提案者への返事・自分の提案の一覧、盤の同一性（内容のハッシュ）、遊べるかの自動検査（`docs/pinball-board-json.md` の 7 章）。
6. ページへのリンク（ゲーム内のお知らせ・ドット絵工房との行き来）。公開する時は `web/changes/changes.json` に更新履歴を足す（`CLAUDE.md`）。
