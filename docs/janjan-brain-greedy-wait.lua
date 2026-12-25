-- SBOじゃんの CPU：待ち（あと 1 枚で上がれる牌）の残り枚数がいちばん多くなる捨て方を選ぶ見本。
-- 同じ枚数なら、残す価値（obs.value）がいちばん低い牌を捨てる。上がれるのに見送ることはしない。
-- 鳴き（jan_claim）は、役表の組になる組そろいだけ鳴く（点数が付かない組そろいは見送る）。ロン・そろいは今までどおり。

function jan_discard(obs)
  local best, bestScore = nil, -1
  local seen = {}
  for _, t in ipairs(obs.hand) do
    if not seen[t] then
      seen[t] = true
      -- 待ちの枚数を最優先（×1000）、次に「残す価値が低い」ほど高得点
      local score = obs.wait(t) * 1000 + (1000 - obs.value(t) * 10)
      if score > bestScore then
        best, bestScore = t, score
      end
    end
  end
  return best
end

function jan_claim(obs)
  local d = obs.default
  if d.kind == "gumi" then
    for _, g in ipairs(obs.gumi) do
      if g.point ~= nil and g.a == d.a and g.b == d.b then
        return d
      end
    end
    return "none"
  end
  return d
end
