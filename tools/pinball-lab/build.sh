#!/bin/bash
# ===========================================================================
# ピンボール盤工房（/pinball-lab）の物理 wasm をビルドする
#
#   使い方: tools/pinball-lab/build.sh [出力フォルダ]   （省略時は out/pinball-lab）
#   出力:   <出力フォルダ>/pinball_lab.wasm（JS の糊は無い。ページが WebAssembly.instantiate で直接読む）
#
# ソースは web/pinball-lab/pinball_lab.cpp（common/Pinball.h・PinballBoardJson.h・PinballGap.h だけに依存。SDL・互換層なし）。
# 前提: Emscripten（emsdk）。~/emsdk があれば自動で読み込む。tools/web/build.sh（release）からも呼ばれる。
# ===========================================================================
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="${1:-$ROOT/out/pinball-lab}"

if ! command -v em++ >/dev/null 2>&1; then
	if [ -f "$HOME/emsdk/emsdk_env.sh" ]; then
		# shellcheck disable=SC1091
		source "$HOME/emsdk/emsdk_env.sh" >/dev/null 2>&1
	else
		echo "[pinball-lab] em++ が見つかりません。emsdk を用意してください" >&2
		exit 1
	fi
fi

mkdir -p "$OUT"
# STANDALONE_WASM + --no-entry：JS の糊なしの wasm 1 つ。メモリは固定（入出力欄・状態は静的な配列。増やさない）
# 公開する関数は pbl_ で始まるもの（EXPORTED_FUNCTIONS で全部並べる）
EXPORTS="_pbl_in_buf,_pbl_in_max,_pbl_out_buf,_pbl_msg_len,_pbl_physics_ver,_pbl_const,_pbl_default,_pbl_load,_pbl_check,_pbl_to_json,_pbl_gap,_pbl_flash_bit,_pbl_mask_bit,_pbl_start,_pbl_step,_pbl_state,_pbl_state_len,_pbl_geom,_pbl_geom_len"
em++ -std=gnu++17 -O2 -fno-strict-aliasing -fno-exceptions -fno-rtti \
	-sSTANDALONE_WASM=1 --no-entry \
	-sINITIAL_MEMORY=1MB -sSTACK_SIZE=128KB -sALLOW_MEMORY_GROWTH=1 \
	-sFILESYSTEM=0 -sEXPORTED_FUNCTIONS="$EXPORTS" \
	"$ROOT/web/pinball-lab/pinball_lab.cpp" -o "$OUT/pinball_lab.wasm"
echo "[pinball-lab] 完了: $OUT/pinball_lab.wasm ($(wc -c < "$OUT/pinball_lab.wasm") バイト)"
