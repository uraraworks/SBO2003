-- 広場をうろつく
--   開始位置（startX, startY）を中心に、広場の中をゆっくりうろつく。
--   中心から離れるほど、中心へ戻る向きを選びやすくする。ときどきは長く立ち止まる。
--   行動範囲（areaX・areaY）を設定しておくと、その外へは出ない（can_walk が false を返す）。
-- 注意: インデントは空白（タブは保存できない）。

local function dist(x, y, obs)
  return math.abs(x - obs.startX) + math.abs(y - obs.startY)
end

function decide(obs)
  local m = obs.mem

  if obs.pc then
    local want = OPPOSITE[obs.pcDir]
    if obs.dir ~= want then return face(want) end
    return wait(3000)
  end

  -- 歩いている途中（同じ向きへ、あと m.left 歩）
  if (m.left or 0) > 0 then
    if can_walk(obs.x + DX[m.dir], obs.y + DY[m.dir]) then
      m.left = m.left - 1
      return step(m.dir)
    end
    m.left = 0
  end

  -- 立ち止まる（歩いた後は必ず 1 回休む。3 回に 1 回くらいは長く）
  if m.moved then
    m.moved = false
    if random(3) == 1 then return wait(4000 + random(4000)) end
    return wait(1000 + random(2000))
  end

  -- 向きを選ぶ：中心に近づく向きは重み 3、遠ざかる向きは重み 1
  local here = dist(obs.x, obs.y, obs)
  local dirs, total = {}, 0
  for d = 0, 3 do
    local nx, ny = obs.x + DX[d], obs.y + DY[d]
    if can_walk(nx, ny) then
      local w = (dist(nx, ny, obs) < here) and 3 or 1
      dirs[#dirs + 1] = { d = d, w = w }
      total = total + w
    end
  end
  if total == 0 then return wait(2000) end
  local pick = random(total)
  for _, e in ipairs(dirs) do
    pick = pick - e.w
    if pick <= 0 then
      m.dir = e.d
      break
    end
  end
  m.left = 2 + random(4)                  -- あと 3〜6 歩（この 1 歩と合わせて）
  m.moved = true
  return step(m.dir)
end
