# SBO2003 ブラウザ版

Windows 版クライアント（SboCli）を Emscripten でブラウザ向けにビルドするための一式です。
ゲームのソースはほぼそのまま使い、Windows の API を小さな互換層で置き換えています。

## いまの状態

| 項目 | 状態 |
| --- | --- |
| ログイン画面 | ページを開くとすぐシェル HTML のホーム画面（読み込み中はボタンが押せない）。ブラウザ版のゲームはロゴ・タイトルを飛ばして最初からログイン画面（`?logo=1` を付けるとロゴ・タイトルから。画素比較テスト用） |
| アカウント名・パスワード入力 | HTML の入力欄を canvas の上に重ねて入力できる |
| サーバーへの接続 | WebSocket で接続し、ログイン・キャラ作成・マップでの移動まで動く（Node.js 版サーバーで確認） |
| 効果音 | Web Audio で直接鳴らす（AudioBufferSourceNode。スマホでの遅れ対策） |
| BGM（MIDI） | MIDI のまま、ページ側の JS シンセ（spessasynth_lib）とサウンドフォント（GeneralUser GS）で鳴らす。入れ替えた曲は音声ファイル（.m4a）で鳴らす（[下](#音声ファイルm4aの-bgm)） |
| ゲームパッド | ブラウザの Gamepad API（`sbocli.html` の「ゲームパッド」の項）。ボタンを仮想パッドと同じ `padKey` に流す。割当は設定画面（フッターの「ゲームパッド設定」）で変え、`localStorage` の `sbo_gamepad_map` に保存 |
| 管理者ウィンドウ | Web 版には入れていない（MFC のダイアログのため） |
| 保存データ（INI など） | ブラウザの IndexedDB に保存される |

## ビルド

Emscripten（emsdk）が必要です。`~/emsdk` にあれば自動で読み込みます。

```sh
tools/web/build.sh          # リリースビルド
tools/web/build.sh debug    # デバッグビルド（-O0 -g、エラー時に関数名が出る）
```

出力は `out/web/dist/` に出ます（`sbocli.html` / `.js` / `.wasm` / `.data`、BGM 用の `bgm/`）。
ブラウザで開くには HTTP サーバーが必要です。

```sh
cd out/web/dist && python3 -m http.server 8000
# → http://localhost:8000/sbocli.html
```

GitHub の archive URL が使えない環境では、先に `tools/web/prefetch-ports-via-git.sh` で
Emscripten のポート（SDL2 など）を取り込んでください。

## BGM（MIDI）のしくみ

Windows 版は LibMusic.dll（ソース無し）で MIDI を鳴らしていました。ブラウザ版では

1. MIDI はほかのリソースと同じく `.data` に入れて preload する
2. ゲームが `g_LibMusic.Open` を呼ぶと、`LibMusicLoader_web.cpp` が MIDI のバイト列を `window.SboBgm.open` に渡す
3. `sbo_bgm.js` が spessasynth_lib の AudioWorklet シンセで鳴らす（ループ・音量もここ）

シンセ本体とサウンドフォント（約 8MB）は `.data` に入れず、ページを開いたあとで読み込みます。
ブラウザは操作されるまで音を出させてくれないので、最初のキー入力かクリックで鳴り始めます。
BGM の全体の音量は `sbo_bgm.js` の `MASTER_GAIN` で調整できます。
ループは毎回「曲の頭 → 曲の終わり（End of Track）」です。ゲームの MIDI の多くには RPG ツクール式のループの印（CC#111）が
入っていて、spessasynth はそのままだと 2 周目から印の位置へ戻る（前奏が飛ぶ）ので、`sbo_bgm.js` の `prepareLoop` が
読み込む時に印を消し、`loopStart`・`loopEnd` のマーカーを足しています（最後の音から 4 拍より長く空く曲は最後の音でループ）。
開発者ツールのコンソールで `SboBgm.status()` を呼ぶと、再生位置などを確認できます。

### 音声ファイル（.m4a）の BGM

MIDI の曲を音声ファイルの新しい曲に入れ替えていくため、MIDI と音声が混在できます（元の MIDI は残します）。

- 音声ファイルは**非公開側**（SBO2003-private）の `SboSoundData/Audio/` に置きます（MIDI と同じ扱いで、公開リポジトリには入れません。`.gitignore` 済み）。
  `tools/web/build.sh` が `SboSoundData/Audio/*.m4a` を `dist/bgm/audio/` にコピーし（無ければ何もしません）、
  Actions では `tools/public/fetch-private-assets.sh` が MIDI と一緒に取ってきます。
- 番号と曲の対応は `common/BgmAudio.h` の表 `g_aBgmAudio`（番号は 1000 から。1000=`town_morning.m4a` 始まりの町（新）、1001=`pixel_duel.m4a` 爆弾ゲーム場（新））。
  曲を足す時はこの表の末尾に 1 行足します（管理者ウィンドウの BGM 一覧の末尾・サーバーの検証・データ API はこの表を見ます。
  Web の管理ページの曲名表 `web/account/admin-mapdoc.js` の `BGM` にも足してください）。
- マップの BGM 番号（`MAPINFO.wBGM`、データ API のキーは今までどおり `byBGM`）は WORD です。SOUND_ の番号（〜256）なら MIDI、表にある番号なら音声ファイルで鳴ります。
- 再生は `sbo_bgm.js` の音声の道（`openAudio`）。audio 要素を MIDI と同じゲインにつなぎ（iPhone は `audio.volume` が効かないため）、
  ループは曲の最後まで鳴ってから 2.5 秒の間を空けて頭から。音量のつり合いは `AUDIO_GAIN`（MIDI の `MASTER_GAIN` とは別）で調整します。
- 配信（`server/node/sbosvr_net.js`）は `.m4a` を `audio/mp4` で、Range リクエスト（Safari の audio 要素に必要）に答えて配ります。版付き URL なので一度落とした曲はブラウザが長く覚えます。

## サーバーにつなぐ

いちばん簡単なのは、Mac / Linux で Node.js 版のサーバーを動かすことです（手順は `docs/vscode-mac.md`）。
サーバーがこのブラウザ版も配るので、<http://localhost:8080/> を開くだけで遊べます。

Windows 版のサーバー（TCP のみ）につなぐ時は、ブラウザは TCP を直接使えないので
WebSocket ↔ TCP の中継（ブリッジ）を挟みます。ブリッジは SBOP2 の WebSocketBridge と同じものです。

```sh
cd tools/web/bridge
npm install
TCP_HOST=127.0.0.1 TCP_PORT=2004 WS_PORT=9100 npm start
```

クライアントは `?ws=` で接続先を指定します。

```
http://localhost:8000/sbocli.html?ws=ws://localhost:9100
```

指定しない場合、Node.js 版サーバーが配ったページなら同じサーバーの `/ws` につなぎます。
それ以外は INI の「Server / Address」と「Port / PortNo」から `ws://アドレス:ポート` を作ります。
https のページから開いた時は `wss://` になります。

そのほかの URL パラメータ:

- `?scale=2` … 表示倍率（省略時は画面に収まる整数倍）
- `?pad=1` / `?pad=0` … 仮想パッドを出す／出さない（省略時はスマホなどタッチ操作の端末だけ出す）
- `?perf=1` … 処理時間を 1 秒ごとに画面の左上へ出す（フレーム・描画・canvas への転送の平均と最大。`Module.sboPerf` でも見られる）

## スマホで遊ぶ

タッチ操作の端末では、画面を全体に広げて仮想パッドを出します（SBOP2 と同じ作り）。

- 縦持ち: ゲーム画面 → パッド → メッセージログ の順に縦に並べる
- 横持ち: スティック｜ゲーム画面｜ボタン の 3 列（ログはチャットボタンのシートで読む）
- スティックは上下左右の 4 方向（このゲームは斜めに歩けないため）
- ボタン: キャンセル(Z)・決定(X)・調べる(S、目の前に人がいれば「話す」、扉なら開ける)・表示(Tab)・戦闘(Ctrl)・チャット
- チャットボタンで下から入力シートが開き、発言とログの確認ができる
- シートの「吹き出し」タブで吹き出しを選べる（押すとすぐ出してシートを閉じる。最近使ったものと、前に開いていたタブを覚える）。PC 版の吹き出しウィンドウの小窓はスマホでは出さない
- 吹き出しウィンドウは画面に重なるので、スマホでは最初は出さない（オプションから出せる）
- 管理者ウィンドウ・デバッグ情報などの小窓も画面が隠れるので、スマホでは出さない（管理作業は PC で）

## メッセージログ

Windows 版のメッセージログウィンドウは、ブラウザ版ではページの HTML のチャット欄で代用します
（`web/client_impl/SboCliMsgLogWindow_web.cpp`）。PC は画面右下のパネル、スマホは上のとおりです。
ログはファイルには保存しません。

## 更新履歴（/changes）

プレイヤー向けの「何が変わったか」のページです（`web/changes/changes.html`、API は `server/node/sbosvr_changes.js`）。
ゲームのフッターと「おかえりなさい」の画面から開け、前に見た時より新しい更新があると「NEW」が付きます。

- 中身はサーバーの `SBODATA/SboWebChanges.json`。管理ページ（`/admin` の「更新履歴」）で足す・直す・公開/非公開・消すができます。
- `web/changes/changes.json` が最初の中身です。**プレイヤーに関係する変更のプルリクエストでは、ここの先頭に 1 件足してください。**
  デプロイ後の最初の読み込みで、まだ取り込んでいない `id` の項目だけが**非公開で**入ります（管理ページで直した・消した項目は上書きしません）。
  main には試し中の変更も入るので、プレイヤーに見せてよくなったら管理ページで「公開する」を押します。
  前の日付のまま公開すると「NEW」は付かないので、新しく見せたい時は「直す」で日付を今日にします。
  （保存ファイル `SboWebChanges.json` がまだ無い最初の 1 回、たとえばローカルの新しい環境では、changes.json のとおり公開で入ります）
  - 項目は 1 件を 1 行の JSON にし、先頭へ追加する行の末尾にカンマを付けます（配列の最後の項目にはカンマを付けません）。
  - 新しい `id` は日本時間の実時刻をゼロ埋めした `YYYY-MM-DD-HHmmss`（例 `2026-12-06-130405`）です。同じ秒の ID がある場合は次の秒に採番し、既存の ID は維持します。
  - `kind` は「新機能」「改善」「修正」のどれか。
  - `text` はプレイヤーに分かる言葉で（ファイル名や関数名は書かない）。`pr` は公開リポジトリのプルリクエスト番号の配列（無ければ省く）。
  - 管理者だけ・開発だけの変更（管理ページ、デプロイ、テストなど）は載せません。

## ドット絵工房（/kobo）

プレイヤーみんなでゲームのドット絵を描き合うページです（`web/account/kobo.html`・`kobo-draw.html`・`kobo*.js`・`dot-kobo.js`、管理は `/admin` の「ドット絵工房」タブ `admin-kobo.js`、サーバーは `server/node/sbosvr_kobo.js`）。
管理者がお題を出し、プレイヤーが案を描いて出し（作業中／出した）、描き足し・コメント・なじんでるで直し合い、管理者が採用します。
仕様・API・確認のしかた（wasm 無しで動く `tools/kobo/stub-server.js` と `tools/kobo/test-api.js`）は `docs/kobo.md` を見てください。
採用した絵は管理ページの「ゲーム画像に貼って保存」でゲーム画像ごと保存し、`SboGrpData/grp` に置き換えてコミットします。

## ピンボール盤工房（/pinball-lab）

ピンボールの盤（バンパー・ターゲット・狙い的・ランプの配置と物理）を作って、その場で試し打ちするページです（`web/account/pinball-lab.html`・`pinball-lab.js`・`pinball-lab-core.js`。編集・試し打ちはログイン不要で、作りかけはこの端末の localStorage。「提案する」だけログインが要り、サーバーは `server/node/sbosvr_pinball_lab.js`、管理は `/admin` の「盤工房」タブ `admin-pinball.js`）。
物理と盤 JSON の検査は、ゲームと同じ C++（`common/Pinball.h`・`PinballBoardJson.h`・`PinballGap.h`）を wasm にした `pinball_lab.wasm`（`web/pinball-lab/pinball_lab.cpp`。`tools/pinball-lab/build.sh`。`tools/web/build.sh` が一緒に作って `dist/` に置く）を使います。JS に物理は書き直していません。
使い方：盤は空から始まり、右側（狭い画面では盤の下）の部品パレット（選択・バンパー・ターゲット・狙い的・ランプ）で種類を選んで盤をクリックすると置けます（置いたあとは「選択」に戻る。続けて置くなら「続けて置く」か Shift）。「サンプルを読み込む」で標準の配置を出せ、盤の下のカードは見出しの ▼ でひらきます。部品ゼロの盤は提案できません。
構成・API・提案の仕組み・確かめ方（wasm と C++ の比較 `node tools/pinball-lab/compare.js`、提案 API の `node tools/pinball-lab/test-api.js`）は `docs/pinball-lab.md` を見てください。ページへのリンクはまだどこにも張っていません（URL を直接開く）。

## NPC（村人）の動きの Lua エディタ（/npc-script）

ランダム移動の村人の動きのスクリプト（Lua）を、管理者が編集・保存し、村人に割り当てる・解除するページです（管理者専用。`web/account/npc-script.html`・`npc-script.js`。`/admin` にログインしてから開きます。サーバーは `server/node/sbosvr_data.js` の `/api/admin/npcscript/*`）。作りと見た目はサッカーの頭脳エディタ（`/soccer-brain`）と同じです。「見本を挿入」の見本は `docs/npc-brain-*.lua`（`tools/web/build.sh` が配ります）。使い方・仕組みは `docs/npc-brain.md` の「管理画面のエディタ」。

### Lua の試験場（/npc-script-lab）

保存していない Lua スクリプトを、本番と同じ NpcBrain（サーバーの wasm）で試験用の盤面に対して動かして確かめる管理者専用ページです（`web/account/npc-script-lab.html`・`npc-script-lab.js`。サーバーは `server/node/sbosvr_data.js` の `/api/admin/npcscript/lab/run`）。盤面（壁・自分・相手・開始位置・行動範囲）を置き、村人の `decide` は軌跡と命令の列、敵のフックは返り値の解釈と C++ の既定との違いを見られます。ゲーム中の本物のキャラ・マップには触れません。見本は `docs/npc-brain-*.lua`（`tools/web/build.sh` が配ります）。使い方・簡易再現の範囲は `docs/npc-brain.md` の「試験場」。

## ドット絵エディタ（/dot）

ゲームの画像（`SboGrpData/grp` の PNG）を描き直す管理者用のページです（`web/account/dot.html`・`dot-*.js`。管理ページの「ドット絵」タブから開く）。
PC の Chrome / Edge で、手元のリポジトリのフォルダを「作業フォルダを開く」で選ぶと、その中の PNG を直接上書きします。ゲームの絵はサーバーへは送りません（サーバーに置くのは一時保存の控えだけ）。

- 保存は必ず 256 色パレットの PNG（`dot-png.js`。SBOP2 の lib/indexed-png.js から）。ゲームの読み込み（`ReadGrpData2`）は基本的にパレット形式で、透明は「黒 (0,0,0) の色」です（土地取りすごろくの `land_cells.png`・`land_ui.png` だけは RGBA の PNG で、読み込み時に透明を黒にします。docs/land-sugoroku.md）。
- 操作は EDGE 風: 右クリック = スポイト、Cmd（Ctrl）+左クリック = 拡大、Cmd（Ctrl）+右クリック = 縮小。`?` でショートカット一覧。
- 「一時保存」は元のファイルを書き換えずに控えを残します（レイヤーごと）。管理ページ（/admin）にログインしていればサーバー（`SBODATA/SboWebDotDrafts/`、`server/node/sbosvr_dotdraft.js` の `/api/admin/dot/drafts/*`）に置くので、PC・タブレットなどほかの端末でも続きを描けます。最後の書き出しは今まで通り PC の作業フォルダへ。
  - ログインしていない・サーバーに届かない時は、この端末のブラウザ（IndexedDB `sbo-dot-editor`）に置きます。一覧の「この端末」の控えは、ログイン後に「サーバーへ移す」で移せます。
  - ほかの端末で先に上書きされた控えを上書きしようとすると、消さずに別の控えとして保存します。
  - 自動の控え（描いて 3 秒後）と、ファイルへ初めて上書きする前の元の絵の控えは、その端末のブラウザだけに残ります。
  - サーバー側のテスト: `node tests/server/test_dotdraft.js`。ローカルで試す時は `node tools/kobo/stub-server.js` でも動きます。
- 「ゲームで試す」は IndexedDB `sbo-dot-preview` に絵を入れ、同じブラウザでゲーム（`/`）を開き直すと main の前に `/res/SboGrpData/grp/` のファイルを差し替えて表示します（`web/shell/sbocli.html`）。このブラウザだけの話で、画面の左上に「試し表示中」と「やめて読み直す」が出ます。

## 仕組み

```
ゲームのソース（UTF-8）
   │ tools/web/src_prepass.py    #include のパスや全角空白など、VC6 由来の書き方を直す
   ▼
out/web/src
   │
   │ em++（platform/include の windows.h などを使う）
   ▼
platform/     … Win32 互換層（サーバーと共通）
web/          … ブラウザ専用の部分（HTML 部品・入口）
web/client_impl   … Windows 専用クラスの Web 版（Windows 版の実装は削除済み）
```

- **文字コード**: ソースもゲーム内部の文字列も UTF-8 です（サーバーとの通信・データファイルも UTF-8）。
  文字数の計算は `common/SboText` の関数でまとめて行い、表示幅は ASCII と半角カナを 1、それ以外を 2 と数えます。
  古い Shift_JIS のデータは、サーバーの初回起動時にバックアップ（`SBODATA_SJIS_日時`）を取ってから UTF-8 に変換します
  （`SboSvr/src/SboSvrDataUtf8.cpp`、変換済みの目印は `SBODATA/SboDataUtf8.txt`）。
- **絵文字**: 発言では絵文字を使えます。本文のフォント（BIZ UDゴシック）に無い文字は、白黒の Noto Emoji
  （`web/font/NotoEmoji-Regular.ttf`）で描きます（`platform/w32_gdi.cpp` の SplitTextRuns）。
  白黒なので、文字色や縁取りがほかの文字と同じように効きます。キャラ名には使えません（`SboTextIsNameSafe`）。
- **画面**: 最初に作られたトップレベルウィンドウを canvas に対応させます。GDI は 32bit DIB に描き、
  描画が終わったら canvas へ転送します。
- **文字**: SDL_ttf で 1bit 描画します。16 ドットのマスの字（ウィンドウ・メッセージなど、ほとんどの字）は
  16 ドット用のドット絵フォント DotGothic16（`web/font/DotGothic16-Regular.ttf`）で、それ以外の大きさと
  DotGothic16 に無い字は BIZ UDゴシック（`web/font/`）で描きます（どちらも SIL Open Font License）。
  BIZ UDゴシックを 15 ドットに縮めると線が 1 ドットと 2 ドットの所が混ざるため、16 ドットはドット絵フォントにしています。
- **入力欄・ボタン**: EDIT / BUTTON コントロールは HTML の `<input>` / `<button>` を重ねて代用します。
- **リソース DLL**: `tools/web/gen_resources.py` が `.rc` からリソース表を作り、
  `FindResource` / `LoadResource` / `LoadString` はその表と preload したファイルを使います。
- **メインループ**: `SboCliMain` のループを 1 回分ずつ（`MainLoopStep`）に分け、
  ブラウザでは `emscripten_set_main_loop` から描画フレームごとに呼びます。
- **保存先**: 実行ファイルは `/sbo/SboCli.exe` にあることにしています。`/sbo` は IndexedDB に保存されます。

## ファイル

| 場所 | 内容 |
| --- | --- |
| `platform/w32_core.cpp` | ウィンドウ・メッセージキュー・タイマー・キーボード/マウス |
| `platform/w32_gdi.cpp` | DC・ビットマップ・BitBlt・文字描画（文字と画面転送はブラウザ版のみ） |
| `platform/w32_sjis.cpp` | 文字列の境目の処理（ブラウザに渡す前の UTF-8 チェック、古いデータ用の SJIS ⇔ UTF-8） |
| `platform/w32_file.cpp` | ファイル・INI・LoadLibrary・リソース |
| `platform/include/` | windows.h などの代わり（中身は `win32compat.h`） |
| `web/w32_html.cpp` | EDIT / BUTTON を HTML 部品で代用 |
| `web/w32_perf.cpp` | 処理時間の計測（`?perf=1`） |
| `web/web_main.cpp` | 入口（IndexedDB を読み込んでから `SboCliMain` を呼ぶ） |
| `web/client_impl/` | CDXAudio（Web Audio）、CUraraSockTCP（WebSocket）、LibMusic・MAC アドレス・管理画面の代わり |
| `web/shell/sbocli.html` | ページの HTML（キー・マウスの受け渡しもここ） |
| `web/shell/img/` | ログイン前ホーム画面の背景（ロゴ入り・人物なしの 1 枚絵。縦長は 1024 幅、PC 横長は 2240x1280（中央 512/1792 がスマホ絵と同じ列）。縦長 `loginbg-mobile.webp`・横長 `loginbg-wide.webp`）。ビルドで `/login/` に置く |
| `web/changes/` | 更新履歴のページ（`/changes`）と最初の中身 `changes.json` |
| `web/about/` | 紹介ページ（`/about`）。はじめての人向けに、どんなゲームかをスクショ付きで。画像は `web/about/img/*.png`（ビルドで `/about/` に置く）。最近の更新・遊んでいる人数はその場で `/api/changes`・`/health` を読む |
| `web/credits/` | クレジットのページ（`/credits`）。BGM・効果音などの曲名・ファイル名・作者は `credits.json`。曲や効果音を足したらここにも 1 行足す |
| `web/bgm/sbo_bgm.js` | BGM プレイヤー（`LibMusicLoader_web.cpp` から `window.SboBgm` を呼ぶ） |
| `web/vendor/spessasynth/` | MIDI シンセ spessasynth_lib（Apache-2.0）。更新は `tools/web/update_spessasynth.sh` |
| `web/soundfont/` | サウンドフォント GeneralUser GS 2.0.3（SF3、ライセンスは同じ場所の txt） |
| `tools/web/` | 前処理・リソース表・ビルドスクリプト・ブリッジ |

## 今後

1. 戦闘・アイテム・チャットなど、遊びの中身を一通り確かめる
2. 保存データも UTF-8 にする（SBOP2 と同じ方針）
