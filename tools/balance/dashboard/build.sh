#!/bin/sh
# sim_wasm.cpp → sim_wasm.js（wasm 埋め込み）。emsdk を有効にしてから: tools/balance/dashboard/build.sh [出力先]
set -e
cd "$(dirname "$0")/../../.."
OUT=${1:-/tmp/sbo-balance-dash}
mkdir -p "$OUT"
em++ -std=c++11 -O2 -I. tools/balance/dashboard/sim_wasm.cpp -o "$OUT/sim_wasm.js" \
  -s MODULARIZE=1 -s EXPORT_NAME=SboSim -s SINGLE_FILE=1 -s ENVIRONMENT=web,worker,node \
  -s EXPORTED_FUNCTIONS=_sbo_sim_run,_malloc,_free -s EXPORTED_RUNTIME_METHODS=ccall,UTF8ToString -s ALLOW_MEMORY_GROWTH=1
echo "出力: $OUT/sim_wasm.js"
