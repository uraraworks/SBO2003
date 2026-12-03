# ===========================================================================
# SBO2003 サーバー（SboSvr）をビルドする（Emscripten で wasm にして Node.js で動かす）
#
#     cmake --preset mac-debug && cmake --build --preset mac-debug
#     出力: out/server/SboSvr.js（+ .wasm）  起動: node out/server/SboSvr.js --data <フォルダ>
#
# wasm32 はポインタが 4 バイトなので、構造体の大きさが Windows 版と同じになる。
#
# Windows 版のソースはそのまま使い、platform/ の Win32 互換層と
# server/ の差し替え実装（ソケット・画面なし起動）でビルドする。
# ブラウザ版クライアントは tools/web/build.sh でビルドする（こちらは使わない）。
# ===========================================================================
cmake_minimum_required(VERSION 3.16)
project(Sbo2003 C CXX)

if(NOT EMSCRIPTEN)
	message(FATAL_ERROR "Emscripten でビルドしてください（cmake --preset mac-debug）")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Debug)
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# ---------------------------------------------------------------------------
# 前処理（UTF-8 のソース → 文字列リテラルを SJIS にしたソース）
#   設定時に一度流してソース一覧を作り、ビルドのたびにも流し直す
#   （中身が変わったファイルだけ書き直すので、変更の無いものは再コンパイルされない）
# ---------------------------------------------------------------------------
set(SBO_GEN "${CMAKE_BINARY_DIR}/sbosvr")
set(SBO_SRC "${SBO_GEN}/src")
execute_process(
	COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/server/prepare.py"
		"${CMAKE_SOURCE_DIR}" "${SBO_GEN}" --sources
	RESULT_VARIABLE SBO_PREPARE_RESULT)
if(NOT SBO_PREPARE_RESULT EQUAL 0)
	message(FATAL_ERROR "前処理（tools/server/prepare.py）に失敗しました")
endif()
include("${SBO_GEN}/sources.cmake")

# ソースが増減した時に設定し直す
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${CMAKE_SOURCE_DIR}/tools/server/sources.txt"
	"${CMAKE_SOURCE_DIR}/tools/server/prepare.py")

add_custom_target(sbosvr_prepare
	COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/server/prepare.py"
		"${CMAKE_SOURCE_DIR}" "${SBO_GEN}"
	COMMENT "前処理（SJIS 化）"
	VERBATIM)

# ---------------------------------------------------------------------------
# 実行ファイル
# ---------------------------------------------------------------------------
# サーバー本体とテスト（tests/server）で共有するソース
set(SBOSVR_PLATFORM_SOURCES
	platform/w32_core.cpp
	platform/w32_gdi.cpp
	platform/w32_ctrl.cpp
	platform/w32_dlg.cpp
	platform/w32_sjis.cpp
	platform/w32_file.cpp
	server/CUraraSockTCP_svr.cpp
	server/w32_headless.cpp
	server/SvrStub.cpp
	server/web_account_svr.cpp
	server/web_status_svr.cpp
	server/web_data_svr.cpp
	server/web_dungeon_svr.cpp)

# ---------------------------------------------------------------------------
# Lua 5.4（third_party/lua。サッカーNPCの「チームの頭脳」スクリプト用。docs/soccer-brain.md）
#   コア＋ base・string・table・math だけ。io・os・package・debug・coroutine は置いていない。
#   エラーの巻き戻し（lua_error）は setjmp/longjmp。Emscripten の既定（JS の例外で代用）でそのまま動く。
# ---------------------------------------------------------------------------
file(GLOB SBO_LUA_SOURCES "${CMAKE_SOURCE_DIR}/third_party/lua/*.c")
add_library(sbo_lua STATIC ${SBO_LUA_SOURCES})
target_include_directories(sbo_lua PUBLIC "${CMAKE_SOURCE_DIR}/third_party/lua")
target_compile_options(sbo_lua PRIVATE -O2 -w -include "${CMAKE_SOURCE_DIR}/third_party/lua/sbo_lua_extra.h")

add_executable(SboSvr
	${SBOSVR_GAME_SOURCES}
	${SBOSVR_PLATFORM_SOURCES}
	server/server_main.cpp)
add_dependencies(SboSvr sbosvr_prepare)
target_link_libraries(SboSvr PRIVATE sbo_lua)

target_include_directories(SboSvr PRIVATE
	"${CMAKE_SOURCE_DIR}/third_party/lua"
	"${CMAKE_SOURCE_DIR}/platform/include"
	"${SBO_SRC}"
	"${SBO_SRC}/SboSvr"
	"${SBO_SRC}/SboSvr/src"
	"${SBO_SRC}/common")
target_compile_options(SboSvr PRIVATE
	-fms-extensions -fno-strict-aliasing -w)
# 画面なしで動かす。実行ファイル名は GetModuleFileName が返す名前
target_compile_definitions(SboSvr PRIVATE W32_HEADLESS W32_EXE_NAME="SboSvr.exe")

set(SBO_PREJS "${CMAKE_SOURCE_DIR}/server/node/sbosvr_net.js")
set(SBO_PREJS_ACCOUNT "${CMAKE_SOURCE_DIR}/server/node/sbosvr_account.js")
set(SBO_PREJS_STATUS "${CMAKE_SOURCE_DIR}/server/node/sbosvr_status.js")
set(SBO_PREJS_FEEDBACK "${CMAKE_SOURCE_DIR}/server/node/sbosvr_feedback.js")
set(SBO_PREJS_KOBO "${CMAKE_SOURCE_DIR}/server/node/sbosvr_kobo.js")
set(SBO_PREJS_PBLAB "${CMAKE_SOURCE_DIR}/server/node/sbosvr_pinball_lab.js")
set(SBO_PREJS_CHANGES "${CMAKE_SOURCE_DIR}/server/node/sbosvr_changes.js")
set(SBO_PREJS_STATS "${CMAKE_SOURCE_DIR}/server/node/sbosvr_stats.js")
set(SBO_PREJS_DATA "${CMAKE_SOURCE_DIR}/server/node/sbosvr_data.js")
set(SBO_PREJS_MAPDESIGN "${CMAKE_SOURCE_DIR}/server/node/sbosvr_mapdesign.js")
set(SBO_PREJS_DUNGEON "${CMAKE_SOURCE_DIR}/server/node/sbosvr_dungeon.js")
set(SBO_PREJS_DOTDRAFT "${CMAKE_SOURCE_DIR}/server/node/sbosvr_dotdraft.js")
set(SBO_PREJS_SOCCER_SHEET "${CMAKE_SOURCE_DIR}/server/node/sbosvr_soccer_sheet.js")
target_compile_options(SboSvr PRIVATE -sUSE_ZLIB=1)
target_link_options(SboSvr PRIVATE
	-sUSE_ZLIB=1
	-sENVIRONMENT=node
	-sNODERAWFS=1
	-sEXIT_RUNTIME=1
	-sALLOW_MEMORY_GROWTH=1
	-sINITIAL_MEMORY=64MB
	-sSTACK_SIZE=4MB
	-sGLOBAL_BASE=1048576
	-sEXPORTED_FUNCTIONS=_main,_malloc,_free
	"-sDEFAULT_LIBRARY_FUNCS_TO_INCLUDE=$stringToUTF8,$UTF8ToString,$stringToNewUTF8"
	"--pre-js=${SBO_PREJS}"
	"--pre-js=${SBO_PREJS_ACCOUNT}"
	"--pre-js=${SBO_PREJS_STATUS}"
	"--pre-js=${SBO_PREJS_FEEDBACK}"
	"--pre-js=${SBO_PREJS_KOBO}"
	"--pre-js=${SBO_PREJS_PBLAB}"
	"--pre-js=${SBO_PREJS_CHANGES}"
	"--pre-js=${SBO_PREJS_STATS}"
	"--pre-js=${SBO_PREJS_DATA}"
	"--pre-js=${SBO_PREJS_MAPDESIGN}"
	"--pre-js=${SBO_PREJS_DUNGEON}"
	"--pre-js=${SBO_PREJS_DOTDRAFT}"
	"--pre-js=${SBO_PREJS_SOCCER_SHEET}")
set_property(TARGET SboSvr APPEND PROPERTY LINK_DEPENDS "${SBO_PREJS}" "${SBO_PREJS_ACCOUNT}" "${SBO_PREJS_STATUS}" "${SBO_PREJS_FEEDBACK}" "${SBO_PREJS_KOBO}" "${SBO_PREJS_PBLAB}" "${SBO_PREJS_CHANGES}" "${SBO_PREJS_STATS}" "${SBO_PREJS_DATA}" "${SBO_PREJS_MAPDESIGN}" "${SBO_PREJS_DUNGEON}" "${SBO_PREJS_DOTDRAFT}" "${SBO_PREJS_SOCCER_SHEET}")
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
	# C++ のソースでブレークポイントを使えるよう DWARF を残す（VSCode の WebAssembly DWARF Debugging 拡張で見られる）
	target_link_options(SboSvr PRIVATE -g -sASSERTIONS=1)
endif()
set_target_properties(SboSvr PROPERTIES SUFFIX ".js")

# ---------------------------------------------------------------------------
# 回帰テスト（tests/server）。普段のビルドには含めず、tests/server/run.sh が作る
#   cmake --build --preset mac-release --target SboSvrTests
#   出力: SboSvrTests.js（通信は tests/server/mock_net.js で置き換え、時刻は固定にする）
# ---------------------------------------------------------------------------
# AO は実クライアントの受信と探索送信を本体から抽出して検証する。
set(SBO_CLIENT_AUTOMAP_TEST "${SBO_GEN}/client-automap-test.inc")
add_custom_target(sbosvr_client_automap_test
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/server/prepare-client-automap.py"
        "${CMAKE_SOURCE_DIR}" "${SBO_CLIENT_AUTOMAP_TEST}"
    BYPRODUCTS "${SBO_CLIENT_AUTOMAP_TEST}"
    VERBATIM)
add_executable(SboSvrTests EXCLUDE_FROM_ALL
	${SBOSVR_GAME_SOURCES}
	${SBOSVR_PLATFORM_SOURCES}
	tests/server/test_main.cpp)
add_dependencies(SboSvrTests sbosvr_prepare sbosvr_client_automap_test)
target_link_libraries(SboSvrTests PRIVATE sbo_lua)
target_include_directories(SboSvrTests PRIVATE
	"${CMAKE_SOURCE_DIR}/third_party/lua"
    "${SBO_GEN}"
	"${CMAKE_SOURCE_DIR}/platform/include"
	"${SBO_SRC}"
	"${SBO_SRC}/SboSvr"
	"${SBO_SRC}/SboSvr/src"
	"${SBO_SRC}/SboSvr/src/CharProc"
	"${SBO_SRC}/common")
target_compile_options(SboSvrTests PRIVATE
	-fms-extensions -fno-strict-aliasing -w -sUSE_ZLIB=1)
target_compile_definitions(SboSvrTests PRIVATE W32_HEADLESS W32_EXE_NAME="SboSvr.exe")
set(SBO_PREJS_MOCK "${CMAKE_SOURCE_DIR}/tests/server/mock_net.js")
target_link_options(SboSvrTests PRIVATE
	-sUSE_ZLIB=1
	-sENVIRONMENT=node
	-sNODERAWFS=1
	-sEXIT_RUNTIME=1
	-sALLOW_MEMORY_GROWTH=1
	-sINITIAL_MEMORY=64MB
	-sSTACK_SIZE=4MB
	-sGLOBAL_BASE=1048576
	-sEXPORTED_FUNCTIONS=_main,_malloc,_free
	"-sDEFAULT_LIBRARY_FUNCS_TO_INCLUDE=$stringToUTF8,$UTF8ToString,$stringToNewUTF8"
	# 時刻をテストから決められるようにする（timeGetTime / GetTickCount を差し替え）
	-Wl,--wrap=_Z11timeGetTimev
	-Wl,--wrap=_Z12GetTickCountv
	"--pre-js=${SBO_PREJS_MOCK}"
	"--pre-js=${SBO_PREJS_ACCOUNT}"
	"--pre-js=${SBO_PREJS_STATUS}"
	"--pre-js=${SBO_PREJS_FEEDBACK}"
	"--pre-js=${SBO_PREJS_KOBO}"
	"--pre-js=${SBO_PREJS_PBLAB}"
	"--pre-js=${SBO_PREJS_CHANGES}"
	"--pre-js=${SBO_PREJS_STATS}"
	"--pre-js=${SBO_PREJS_DATA}"
	"--pre-js=${SBO_PREJS_MAPDESIGN}"
	"--pre-js=${SBO_PREJS_DUNGEON}"
	"--pre-js=${SBO_PREJS_DOTDRAFT}"
	"--pre-js=${SBO_PREJS_SOCCER_SHEET}")
set_property(TARGET SboSvrTests APPEND PROPERTY LINK_DEPENDS "${SBO_PREJS_MOCK}")
set_target_properties(SboSvrTests PROPERTIES SUFFIX ".js")
