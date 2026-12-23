-- 巡回
--   キャラの巡回の道しるべ（管理画面や char の route で決めた 2 か所以上）を順にたどる。
--   obs.route が無いキャラ（道しるべが 2 つ未満）は、その場で立ち止まる。
--   route.mode: 0=最後まで行ったら折り返す 1=最後まで行ったら最初に戻る。route.wait: 各道しるべで止まる秒数。
--   道しるべの間は、遠い方の軸から 1 歩ずつ近づくだけ（経路探索はしない）。10 秒進めなければ次の道しるべへ。
-- 注意: インデントは空白（タブは保存できない）。

function decide(obs)
  local m = obs.mem
  local r = obs.route

  if obs.pc then
    local want = OPPOSITE[obs.pcDir]
    if obs.dir ~= want then return face(want) end
    return wait(3000)
  end
  if not r then return wait(5000) end

  local pts = r.points
  m.no = m.no or 1                         -- 次に向かう道しるべ（1 から）
  m.inc = m.inc or 1                       -- 進む向き（1=先へ -1=戻る）
  if m.no > #pts then m.no = 1; m.inc = 1 end

  local goal = pts[m.no]
  local dx, dy = goal.x - obs.x, goal.y - obs.y

  -- 道しるべに着いた：止まってから次へ
  if dx == 0 and dy == 0 then
    if r.mode == 1 then
      m.no = m.no % #pts + 1
    else
      if m.no + m.inc < 1 or m.no + m.inc > #pts then m.inc = -m.inc end
      m.no = m.no + m.inc
    end
    m.stuck = nil
    if r.wait > 0 then return wait(r.wait * 1000) end
    return wait(100)
  end

  -- 遠い方の軸を先に、だめならもう一方の軸
  local dirs = {}
  local function add(d) dirs[#dirs + 1] = d end
  if math.abs(dx) >= math.abs(dy) then
    add(dx < 0 and DIR.LEFT or DIR.RIGHT)
    if dy ~= 0 then add(dy < 0 and DIR.UP or DIR.DOWN) end
  else
    add(dy < 0 and DIR.UP or DIR.DOWN)
    if dx ~= 0 then add(dx < 0 and DIR.LEFT or DIR.RIGHT) end
  end
  for _, d in ipairs(dirs) do
    if can_walk(obs.x + DX[d], obs.y + DY[d]) then
      m.stuck = nil
      return step(d)
    end
  end

  -- 進めない（人が立っている等）：10 秒たっても進めなければ次の道しるべへ
  m.stuck = m.stuck or obs.now
  if obs.now - m.stuck >= 10000 then
    m.no = m.no % #pts + 1
    m.stuck = nil
  end
  return wait(500)
end
