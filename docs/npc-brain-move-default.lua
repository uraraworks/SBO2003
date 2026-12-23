-- 今までの追い方（C++ の既定の1歩を Lua で再現）
--   回り込み中は道さがしの道を先に、そうでなければ遠い軸（mainDir）へ。進めなければ道さがし（path_dir）、
--   それもだめならもう一方の軸（subDir）。どれもだめなら歩かない（WAIT）。
--   obs.canStep[DIR.UP 〜 DIR.RIGHT] はその向きへ 1 歩進めるか。path_dir() は呼んだ時だけ道さがしをして向き(0〜3)か -1 を返す（1 回の判断で最大 1 回の実行）。
-- 使い方: npcScript に入れて、戦闘2（byNpcType=13）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック（段階 2c）」）。
-- 注意: インデントは空白（タブは保存できない）。ほかのプレイヤーにふさがれた時に「ぶつかった相手へ狙いを変える」C++ の動きは、この見本には含まれない。

function pick_move(obs)
  if obs.detour then
    local d = path_dir()
    if d >= 0 and obs.canStep[d] then return d end
  end
  if obs.canStep[obs.mainDir] then return obs.mainDir end
  local d = path_dir()
  if d >= 0 and obs.canStep[d] then return d end
  if obs.subDir >= 0 and obs.canStep[obs.subDir] then return obs.subDir end
  return WAIT
end
