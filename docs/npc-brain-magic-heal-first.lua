-- HP が減ったら回復優先、相手の HP が低ければ殴る、それ以外は攻撃特技をランダムに
--   ・自分の HP が 50% 以下で、回復が要る回復系の枠があれば、その枠を使う
--   ・相手の HP が 20% 以下なら、特技を使わず普通に殴る（NONE）
--   ・それ以外は、使える攻撃特技の枠からランダムに 1 つ（離れた相手の番は、届く枠だけ）
--   ・使える枠が無ければ C++ の既定（nil）
-- obs.slots の各枠: slot（0〜15）・id（0=空）・heal（回復系か）・needHeal（今回復が要るか）・reach（離れた相手に届くか。obs.range の時だけ意味がある）
-- 使い方: npcScript に入れて、戦闘2（byNpcType=13）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック（段階 2d）」）。
-- 注意: インデントは空白（タブは保存できない）。不正な枠（空・届かない・回復が要らないのに回復系）を返すとエラー扱いで C++ の既定へ退避する。

local PINCH = 50        -- この HP%（以下）なら回復を優先
local FINISH = 20       -- 相手の HP% がこれ以下なら殴る

function pick_magic(obs)
  if obs.hpPct <= PINCH and not obs.range then
    for _, s in ipairs(obs.slots) do
      if s.heal and s.needHeal then return s.slot end
    end
  end
  if obs.targetHpPct <= FINISH then return NONE end
  local list = {}
  for _, s in ipairs(obs.slots) do
    if s.id ~= 0 and not s.heal and (not obs.range or s.reach) then list[#list + 1] = s.slot end
  end
  if #list == 0 then return nil end
  return list[random(#list)]
end
