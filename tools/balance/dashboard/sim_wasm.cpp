/* バランス調整ダッシュボード用: battlesim の本体（tools/balance/battlesim_core.h）をブラウザで動かす wasm。
   サーバーと同じ common/BattleSim.h・BattleCalc.h をそのまま使うので、数字は battlesim CLI と一致する。
   ビルドは build.sh（emsdk 7.0.0、SINGLE_FILE で wasm を JS に埋め込む）。 */
#include <emscripten.h>
#include <string.h>
#include "tools/balance/battlesim_core.h"

static std::string g_out;

/* シナリオ（TSV 文字列）を回して結果の表（TSV）を返す。失敗したら先頭が "error:" の文字列。
   返したポインタは次に呼ぶまで有効（JS 側ですぐ文字列にコピーする）。 */
extern "C" EMSCRIPTEN_KEEPALIVE const char *sbo_sim_run(const char *tsv, unsigned seed, int runs, int rule, int renkei) {
    std::string err;
    if (!RunScenarios (tsv, seed, runs, rule, renkei, g_out, err)) g_out = err;
    return g_out.c_str ();
}
