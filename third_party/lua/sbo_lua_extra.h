/* SBO 用の Lua の追加設定（third_party/lua のソースは変えず、コンパイル時に -include で読ませる）。
 *   ・文字列のハッシュの種を固定にする：標準では時刻とアドレスから種を作るので、pairs の並びが実行ごとに変わりうる。
 *     固定にして、同じ seed の試合が同じ結果になるようにする（SboSvrSoccerBrain.cpp）。 */
#define luai_makeseed(L)	(0x5b0c0de5u)
