-- ときどき立ち止まって見回す
--   1〜3 歩歩いては立ち止まり、上・右・下・左の順に 4 方向を見回してから、また歩き出す。
--   見回す間は 600 ミリ秒ずつ向きを変える（face と wait を交互に返す）。
-- 注意: インデントは空白（タブは保存できない）。

local LOOK = { DIR.UP, DIR.RIGHT, DIR.DOWN, DIR.LEFT }

function decide(obs)
  local m = obs.mem

  if obs.pc then
    local want = OPPOSITE[obs.pcDir]
    if obs.dir ~= want then return face(want) end
    return wait(3000)
  end

  -- 見回している途中：m.look は次に向く方向の番号（1〜4）。向いたら 600 ミリ秒待つ
  if m.look then
    if m.looked then
      m.looked = false
      return wait(600)
    end
    if m.look > #LOOK then
      m.look = nil                         -- 見回し終わり
      return wait(500)
    end
    local d = LOOK[m.look]
    m.look = m.look + 1
    m.looked = true
    return face(d)
  end

  -- 歩いている途中
  if (m.left or 0) > 0 then
    if can_walk(obs.x + DX[m.dir], obs.y + DY[m.dir]) then
      m.left = m.left - 1
      return step(m.dir)
    end
    m.left = 0
  end
  if m.walked then
    m.walked = false
    m.look = 1                             -- 歩き終わったので見回す
    return wait(500)
  end

  -- 歩き出す
  local dirs = {}
  for d = 0, 3 do
    if can_walk(obs.x + DX[d], obs.y + DY[d]) then dirs[#dirs + 1] = d end
  end
  if #dirs == 0 then
    m.look = 1
    return wait(500)
  end
  m.dir = dirs[random(#dirs)]
  m.left = random(3) - 1                   -- この 1 歩のあと、あと 0〜2 歩
  m.walked = true
  return step(m.dir)
end
