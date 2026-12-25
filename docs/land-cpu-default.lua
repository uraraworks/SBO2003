-- 土地取りすごろくの CPU の購入判断（今の C++ の既定と同じ）。
-- 買っても所持金が obs.reserve（300G）以上残るなら買う。
function land_buy(obs)
  local me = obs.players[obs.me]
  return (me.gold - obs.price) >= obs.reserve
end
