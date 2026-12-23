-- HP が半分以下なら早めに諦める
--   自分の HP が半分以下の間は、見失い・離れすぎ・詰まりの兆しが出たらすぐ諦めて帰る
--   （見失いが 1 秒・進めない時間が 3 秒・開始位置からの差が C++ の離れすぎの半分で諦める）。
--   HP が半分より多い間は C++ の既定どおり（nil）。
-- 使い方: npcScript に入れて、戦闘2（byNpcType=13）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック（段階 2b）」）。
-- 注意: インデントは空白（タブは保存できない）。

local LOW = 50          -- この HP%（以下）なら早めに諦める

function should_giveup(obs)
  if obs.hpPct > LOW then return nil end   -- 既定どおり
  if obs.reason ~= nil then return true end
  if obs.lostMs >= 1000 then return true end
  if obs.stuckMs >= 3000 then return true end
  local limX = math.max(obs.searchCx, obs.areaX == 255 and 0 or obs.areaX) + 2
  local limY = math.max(obs.searchCy, obs.areaY == 255 and 0 or obs.areaY) + 2
  if math.abs(obs.homeDistX) > limX or math.abs(obs.homeDistY) > limY then return true end
  return false
end
