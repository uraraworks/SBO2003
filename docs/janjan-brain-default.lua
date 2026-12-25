-- SBOじゃんの CPU：今までの C++ の判断を Lua だけで書き直した見本（付けても動きは変わりません。ここから書き換えて調整します）
-- obs.default（C++ の答え）は使わず、同じ手順を Lua で計算します。tests/server の「jan lua replica」で C++ と同じ判断になることを確かめています。
-- 台NPC（台詞 @j<番号>）の dwNpcScriptID にこのスクリプトの番号を入れると効きます。docs/janjan.md の「CPU を Lua で変える」を見てください。

-- 牌 t を残す価値（同じ絵が多いほど・同じ組の別の絵があるほど・役表の組の仲間があるほど高い。孤立牌は 0）
local function tile_value(obs, t)
  local v = (obs.count(t) - 1) * 4                       -- 同じ絵
  local beg = (t // 4) * 4
  for a = beg, beg + 3 do                                -- 同じ組の別の絵
    if a < 16 and a ~= t and obs.count(a) > 0 then v = v + 2 end
  end
  for _, role in ipairs(obs.roles) do                    -- 役表の組：残り 2 つの絵のうち手牌にあるもの 1 つにつき +3
    local tl = role.tiles
    if tl[1] == t or tl[2] == t or tl[3] == t then
      local skip = true
      for j = 1, 3 do
        if skip and tl[j] == t then
          skip = false
        elseif obs.count(tl[j]) > 0 then
          v = v + 3
        end
      end
    end
  end
  return v
end

-- 捨てる牌：強さ 1=ランダム 2=孤立牌から捨てる 3=2 に加えて待ちを保つ捨て方を優先
-- obs.rand(n) は C++ の CPU と同じ並びの乱数（0〜n-1）。判断のあとゲームの乱数は進めない
function jan_discard(obs)
  local hand = obs.hand
  local n = #hand
  if n <= 0 then return nil end
  if obs.strength <= 1 then
    return hand[obs.rand(n) + 1]
  end
  local best, bestScore = nil, -1
  for i = 1, n do
    local t = hand[i]
    if i == 1 or hand[i - 1] ~= t then                   -- 同じ牌は 1 回だけ
      local score = 1000 - tile_value(obs, t) * 10
      if obs.strength >= 3 then
        score = score + obs.wait(t) * 1000               -- 待ちが残る捨て方を最優先
      end
      score = score * 4 + obs.rand(4)                    -- 同点はランダムで散らす
      if score > bestScore then
        best, bestScore = t, score
      end
    end
  end
  return best
end

-- 他の人の捨て牌への申し出：できるならロン→そろい→（強さ 2 以上で）組そろい
function jan_claim(obs)
  if obs.canRon then return "ron" end
  if obs.canSoroi then return "soroi" end
  if obs.strength >= 2 and #obs.gumi > 0 then
    local best, bestV, bestPt = 1, 1 << 30, 0
    for i, g in ipairs(obs.gumi) do
      local v = tile_value(obs, g.a) + tile_value(obs, g.b)
      local pt = g.point or 0                            -- 役表の組になる選び方を先に（点数が高いほど）。なければ残す価値の低い組み合わせ
      if pt > bestPt or (pt == bestPt and v < bestV) then
        best, bestV, bestPt = i, v, pt
      end
    end
    return {kind = "gumi", a = obs.gumi[best].a, b = obs.gumi[best].b}
  end
  return "none"
end

-- 自分の番に引いて上がれる時は上がる
function jan_tsumo(obs)
  return true
end
