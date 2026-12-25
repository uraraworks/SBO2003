-- SBOじゃんの CPU：今までの C++ の判断をそのまま返す見本（付けても動きが変わりません。ここから書き換えて調整します）
-- 台NPC（台詞 @j<番号>）の dwNpcScriptID にこのスクリプトの番号を入れると効きます。docs/janjan.md の「CPU を Lua で変える」を見てください。

-- 捨てる牌：obs.default は今までの C++ が選んだ牌。手牌（obs.hand）にある牌の番号を返す。nil なら今までどおり
function jan_discard(obs)
  return obs.default
end

-- 他の人の捨て牌への申し出："ron"・"soroi"・"none"・{kind="gumi", a=, b=}。nil なら今までどおり
function jan_claim(obs)
  return obs.default
end

-- 自分の番に引いて上がれる時、上がるか：true で上がる・false で見送って捨てる。nil なら上がる
function jan_tsumo(obs)
  return true
end
