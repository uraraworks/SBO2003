-- ランダム歩き（今の C++ のランダム移動に近い動き）
--   2〜4 歩まとめて歩く → 1〜4 秒休む → ときどき（約 35%）休みの前に見回す、をくり返す。
--   歩き出す向きは、歩ける向きの中から選ぶ（壁・行動範囲の外・イベントのマスは can_walk が false を返す）。
--   向かい合っているプレイヤーがいる間は、その人の方を向いて立ち止まる。
-- 使い方: npcScript に入れて、ランダム移動（byNpcType=2）の村人の dwNpcScriptID にその番号を入れる（docs/npc-brain.md）。
-- 注意: インデントは空白（タブは保存できない）。

function decide(obs)
  local m = obs.mem                       -- この村人だけの記憶（村人ごとに別の表）

  -- 目の前で向かい合っているプレイヤーがいる：振り向いて止まる
  if obs.pc then
    local want = OPPOSITE[obs.pcDir]
    if obs.dir ~= want then return face(want) end
    return wait(3000)
  end

  -- まとめ歩きの途中
  if (m.left or 0) > 0 then
    if can_walk(obs.x + DX[m.dir], obs.y + DY[m.dir]) then
      m.left = m.left - 1
      return step(m.dir)
    end
    m.left = 0                            -- 進めなくなった：ここで休む
    m.rest = 0
    return wait(500 + random(1000))
  end

  -- 休み
  if m.rest == 1 then
    if random(100) <= 35 then
      m.rest = 2                          -- 休みの前に 1 回見回す
      return face(random(4) - 1)
    end
    m.rest = 0
    return wait(1000 + random(3000))
  elseif m.rest == 2 then
    m.rest = 0
    return wait(1000 + random(3000))
  end

  -- 歩き出す向きを選ぶ（歩ける向きの中から）
  local dirs = {}
  for d = 0, 3 do
    if can_walk(obs.x + DX[d], obs.y + DY[d]) then dirs[#dirs + 1] = d end
  end
  if #dirs == 0 then
    return wait(1000 + random(3000))      -- どこにも行けない
  end
  m.dir = dirs[random(#dirs)]
  m.left = 1 + random(3)                  -- この 1 歩のあと、あと 1〜3 歩（合わせて 2〜4 歩）
  m.rest = 1
  return step(m.dir)
end
