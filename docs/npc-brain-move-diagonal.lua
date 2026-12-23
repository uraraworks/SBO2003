-- ななめに回り込んで近づく
--   まっすぐ（遠い軸だけ）近づかず、縦と横を交互に 1 歩ずつ進んで、階段のようにななめに詰める。
--   どちらも進めない時だけ道さがし（path_dir）に頼り、それもだめなら歩かない（WAIT）。
-- 使い方: npcScript に入れて、戦闘2（byNpcType=13）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック（段階 2c）」）。
-- 注意: インデントは空白（タブは保存できない）。

function pick_move(obs)
  local a, b = obs.mainDir, obs.subDir
  if b >= 0 and obs.mem.last == a then a, b = b, a end   -- 前と同じ向きを続けず、もう一方の軸を先に試す
  if a >= 0 and obs.canStep[a] then obs.mem.last = a return a end
  if b >= 0 and obs.canStep[b] then obs.mem.last = b return b end
  local d = path_dir()
  if d >= 0 and obs.canStep[d] then obs.mem.last = d return d end
  return WAIT
end
