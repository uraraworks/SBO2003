# Lua（サッカーNPCの「チームの頭脳」用に組み込み）

- 版：Lua 5.4.8（https://github.com/lua/lua のタグ `v5.4.8`、コミット `6e22fedb74cf0c9b6656e9fce8b7331db847c605`）
- ライセンス：MIT（`LICENSE`。Copyright (C) 1994-2025 Lua.org, PUC-Rio）
- ソースは **変更していない**。追加の設定は `sbo_lua_extra.h`（コンパイル時に `-include`）だけ。
- 使う部分だけ置いてある：コア（l*.c）と標準ライブラリのうち base・string・table・math。
  `lua.c`・`luac.c`・`onelua.c`・`ltests.*`・io・os・package（require）・debug・coroutine・utf8 は置いていない。
  サーバーが使う関数だけ有効にしてあり、危ない関数は `SboSvr/src/SboSvrSoccerBrain.cpp` で外している（`docs/soccer-brain.md`）。
- 更新する時は、同じ手順で別のタグを `git clone --depth 1 --branch <タグ>` し、上の一覧のファイルを置き換えてこのファイルのコミットを書き換える。
