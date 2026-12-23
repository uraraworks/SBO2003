-- 追尾の敵が、いちばん HP の低い相手（割合）を狙う
--   索敵の範囲で見える相手のうち、HP の割合（hp / hpMax）が最も低い相手を狙う（同じなら近い方）。
--   前に狙っていた相手（c.current）は、割合の差が 10% 以内ならそのまま狙い続ける（ころころ変えない）。
--   追尾の敵は戦闘2の敵と同じ pick_target・should_giveup・pick_move を使える（pick_magic は特技を使わないので対象外）。
-- 使い方: npcScript に入れて、追尾（byNpcType=12）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「追尾の敵」）。
-- 注意: インデントは空白（タブは保存できない）。

local function pct(c)
  if c.hpMax <= 0 then return 100 end
  return c.hp * 100 / c.hpMax
end

function pick_target(obs)
  local best, cur = nil, nil
  for i = 1, #obs.candidates do
    local c = obs.candidates[i]
    if c.current then cur = c end
    if best == nil or pct(c) < pct(best) or (pct(c) == pct(best) and c.dist < best.dist) then best = c end
  end
  if best == nil then return nil end
  if cur ~= nil and pct(cur) - pct(best) <= 10 then return cur.id end
  return best.id
end
