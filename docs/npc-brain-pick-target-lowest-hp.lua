-- いちばん HP の低い相手を狙う
--   索敵の範囲で見える相手のうち、HP が最も低い相手を狙う（同じ HP なら近い方、それも同じなら並びの早い方）。
--   見逃しはしない。
--   前に狙っていた相手（c.current）が候補にいて、HP の差が 1 以下なら、狙いをころころ変えない。
-- 使い方: npcScript に入れて、戦闘2（byNpcType=13）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック」）。
-- 注意: インデントは空白（タブは保存できない）。

local function better(a, b)
  if b == nil then return true end
  if a.hp ~= b.hp then return a.hp < b.hp end
  return a.dist < b.dist
end

function pick_target(obs)
  local best, cur = nil, nil
  for i = 1, #obs.candidates do
    local c = obs.candidates[i]
    if c.current then cur = c end
    if better(c, best) then best = c end
  end
  if best == nil then return nil end
  -- 今の相手が最低 HP と 1 しか違わないなら、そのまま
  if cur ~= nil and cur.hp - best.hp <= 1 then return cur.id end
  return best.id
end
