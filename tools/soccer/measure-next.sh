#!/bin/bash
# nextX/nextY の的中率を測る（docs/soccer-brain.md の「向きの 1 歩先」）。
# 使い方: tools/soccer/measure-next.sh <データの複製> [A の基本の Lua（既定 docs/soccer-brain-base1.lua）] [相手 id1|id2] [seed 数]
set -e
cd "$(dirname "$0")/../.."
DATA="$1"; BASE="${2:-docs/soccer-brain-base1.lua}"; FOE="${3:-id1}"; SEEDS="${4:-8}"
OUT=out/measure-next.lua
cat "$BASE" tools/soccer/measure-next.lua > "$OUT"
case "$BASE" in *base2*) FB=@2;; *) FB=@1;; esac
SOCCER_TABLE=1 SOCCER_TABLE_LOG=2 SOCCER_TABLE_A="$OUT$FB" SOCCER_TABLE_B="$FOE" SOCCER_TABLE_SEEDS="$SEEDS" node out/server-release/SboSvrTests.js "$DATA"
