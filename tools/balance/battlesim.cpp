/* バランステスト用の戦闘シミュレータ CLI（native、emscripten 不要）。
   ビルド: g++ -std=c++11 -O2 -I. tools/balance/battlesim.cpp -o /tmp/battlesim
   実行:   /tmp/battlesim [seed] [試行回数] [敵の狙い方 0|1] [連携 1|0] < scenarios.tsv
   入力形式は tools/balance/README.md を参照。本体は battlesim_core.h（ブラウザ用の sim_wasm.cpp と共有）。 */
#include "tools/balance/battlesim_core.h"

int main(int argc, char **argv) {
    unsigned seed = argc > 1 ? (unsigned)strtoul (argv[1], NULL, 10) : 1;
    int nRuns = argc > 2 ? atoi (argv[2]) : 1000;
    int nRule = argc > 3 ? atoi (argv[3]) : 0;
    int bRenkei = argc > 4 ? atoi (argv[4]) : 1;
    std::string in, out, err;
    char buf[4096];
    size_t n;
    while ((n = fread (buf, 1, sizeof buf, stdin)) > 0) in.append (buf, n);
    if (!RunScenarios (in, seed, nRuns, nRule, bRenkei, out, err)) {
        fputs (out.c_str (), stdout);
        fprintf (stderr, "%s\n", err.c_str ());
        return 1;
    }
    fputs (out.c_str (), stdout);
    return 0;
}
