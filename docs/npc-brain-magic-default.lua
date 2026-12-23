-- 今までの特技の選び方（C++ の既定の結果をそのまま採用）
--   C++ は既定の選び方（くじ）を最後まで済ませてから、その結果を obs.defaultSlot に入れて聞いてくる。
--   defaultSlot が枠番号（0〜15）ならその枠、-1 なら特技を使わず普通に殴る（NONE）。
-- 使い方: npcScript に入れて、戦闘2（byNpcType=13）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック（段階 2d）」）。
-- 注意: インデントは空白（タブは保存できない）。

function pick_magic(obs)
  if obs.defaultSlot < 0 then return NONE end
  return obs.defaultSlot
end
