-- 土地取りすごろくの CPU の購入判断（地方そろえ重視の見本）。
-- ・同じ地方をすでに持っているなら、所持金が少なめでも買う（通行料を取りやすくする）
-- ・序盤（1〜2 周目）は手持ちを厚めに残す、終盤（最後の 2 周）は残さず買う
-- ・値段のわりに通行料が安い土地は、よほど余裕がない限り買わない
function land_buy(obs)
  local me = obs.players[obs.me]
  local left = me.gold - obs.price
  if left < 0 then return false end
  local reserve = obs.reserve
  if obs.round <= 2 then reserve = reserve + 100 end
  if obs.maxLaps - obs.round <= 1 then reserve = 0 end
  if obs.regionMine > 0 then reserve = reserve - 150 end
  if obs.regionOthers > 0 and obs.regionMine == 0 then reserve = reserve + 100 end
  if obs.toll * 8 < obs.price then reserve = reserve + 200 end
  return left >= reserve
end
