-- 隣押し型（チームの頭脳スクリプトの試作ブレイン。docs/soccer-brain.md）
--
-- 3 人を 1 本で指揮します。考え方はルール表の「押し継ぎ型・守り重視型」と同じです。
--   ・ボールが自分の隣にあって、押してよい向きなら、動かずその場で押す（誰でも。一番近い人が割り込める）
--   ・押してよい向きは、前（攻める向き）と、ボールを中央の行へ寄せる縦の向き。自陣ゴールの方へは押さない
--   ・壁にボールを押し付けると、ボールは跳ね返って押した人の方へ戻る（SBO の押す処理）。この「引き寄せ」も使う
--     （壁際・隅のボールは、中央の行側から壁へ向けて押して、中央の行へ跳ね返らせる）
--   ・離れていれば、ボールの手前（押したい向きの反対側の隣）のマスへ回り込む（ボールのマスは通れないので道を探す）
--   ・押しが失敗した（押し返された・動かなかった）追い手は、しばらく別の側（縦）から押し直す
--   ・役割分担：ボールに一番近い人が追い手（行ったり来たりしないよう、2 マス以上近い人が出るまで交代しない）、
--     残る 2 人はボールの後ろに付いていく（隣に来たら押す）
--   ・膠着（obs.stalemate）：1 なら追い手が 3 マス後ろへ下がる、2 なら追い手がボールを縦（中央の行の方）へ逃がす
--
-- 向き：0=上 1=下 2=左 3=右（DIR.UP など）。座標は obs の通り（マップの列・行）。

local UP, DOWN, LEFT, RIGHT = 0, 1, 2, 3
local DX = { [0] = 0, [1] = 0, [2] = -1, [3] = 1 }
local DY = { [0] = -1, [1] = 1, [2] = 0, [3] = 0 }
local REV = { [0] = 1, [1] = 0, [2] = 3, [3] = 2 }

-- 試合の間ずっと残る記憶
local chaser = nil                      -- 追い手の番号（obs.me の並び）
local altUntil = { 0, 0, 0 }            -- この時刻（obs.now）まで、別の側から押し直す
local altDir = { 0, 0, 0 }              -- そのとき押す向き（縦）
local sideSign = 0                      -- 中央の行にボールがある時に、縦へ逃がす向き（上 -1 / 下 +1）

local function sgn(v)
  if v > 0 then return 1 elseif v < 0 then return -1 else return 0 end
end

local function dirOf(dx, dy)
  if dx == 1 then return RIGHT elseif dx == -1 then return LEFT
  elseif dy == 1 then return DOWN elseif dy == -1 then return UP end
  return nil
end

-- (sx,sy) から (tx,ty) へ、歩ける床だけを通る最短の道の「最初の 1 歩の向き」と歩数。道が無ければ nil
local function route(c, walk, sx, sy, tx, ty)
  if sx == tx and sy == ty then return nil, 0 end
  local w = c.x2 - c.x1 + 1
  local seen = { [(sy - c.y1) * w + (sx - c.x1)] = true }
  local qx, qy, qd, qn = { sx }, { sy }, { -1 }, { 0 }
  local head = 1
  while head <= #qx do
    local x, y, fd, n = qx[head], qy[head], qd[head], qn[head]
    head = head + 1
    for d = 0, 3 do
      local nx, ny = x + DX[d], y + DY[d]
      if nx >= c.x1 and nx <= c.x2 and ny >= c.y1 and ny <= c.y2 then
        local k = (ny - c.y1) * w + (nx - c.x1)
        if not seen[k] then
          seen[k] = true
          if walk(nx, ny) then
            local f = fd
            if f < 0 then f = d end
            if nx == tx and ny == ty then return f, n + 1 end
            qx[#qx + 1] = nx; qy[#qy + 1] = ny; qd[#qd + 1] = f; qn[#qn + 1] = n + 1
          end
        end
      end
    end
  end
  return nil
end

function decide(obs)
  local c, ball, me, ad = obs.court, obs.ball, obs.me, obs.attackDir
  local bx, by = ball.x, ball.y
  local cy = obs.court.kickY                     -- 中央の行
  local fwd = (ad > 0) and RIGHT or LEFT         -- 前（攻める向き）
  local cmds = { WAIT, WAIT, WAIT }

  -- 1 歩ごとの時刻が来ていない人は何もできない（命令は効かない）ので、考えずに待たせる。全員そうなら終わり
  local anyReady = false
  for i = 1, #me do
    if me[i].ready then anyReady = true end
  end
  if not anyReady then return cmds end

  -- 歩けるマスの控え（1 回の判断の間）
  local wc = {}
  local function walk(x, y)
    local k = y * 1000 + x
    local v = wc[k]
    if v == nil then v = can_walk(x, y); wc[k] = v end
    return v
  end

  -- 追い手を決める（一番近い人。2 マス以上近い人が出るまでは今の追い手のまま）
  local function dist(p) return math.abs(p.x - bx) + math.abs(p.y - by) end
  local best = 1
  for i = 2, #me do
    if dist(me[i]) < dist(me[best]) then best = i end
  end
  if chaser == nil or me[chaser] == nil or dist(me[best]) + 2 <= dist(me[chaser]) then
    chaser = best
  end

  -- ボールを pd へ押した時に、実際にボールが動く向き（壁などで進めなければ跳ね返って逆向き。どちらも無理なら nil）
  local effs = {}
  local function eff(pd)
    local e = effs[pd]
    if e == nil then
      if can_ball(bx + DX[pd], by + DY[pd]) then
        e = pd
      elseif can_ball(bx + DX[REV[pd]], by + DY[REV[pd]]) then
        e = REV[pd]
      else
        e = -1
      end
      effs[pd] = e
    end
    if e < 0 then return nil end
    return e
  end

  -- ボールを縦へ動かしたい向き（中央の行へ寄せる。中央の行なら、動かせる側へ）
  local function vertDir()
    local dy = sgn(cy - by)
    if dy == 0 then
      if sideSign == 0 then sideSign = (random(2) == 1) and -1 or 1 end
      dy = sideSign
      if not can_ball(bx, by + dy) then dy = -dy end
    end
    return (dy > 0) and DOWN or UP
  end

  for i = 1, #me do
    local p = me[i]
    if p.ready then
      -- 押しの失敗：自分の最後の押しから 800ms 以内に、ボールが押した先に無い → 1.5 秒は縦から押し直す
      if p.pushAgoMs >= 0 and p.pushAgoMs <= 800 and not (bx == p.pushExpX and by == p.pushExpY) and altUntil[i] <= obs.now then
        altUntil[i] = obs.now + 1500
        altDir[i] = vertDir()
      end
      -- ボールをこの向きに動かしたい（実際に動く向き。壁で跳ね返る分を含む）
      local ok = {}
      if obs.stalemate == 1 and i == chaser then
        -- 押し手を引く側：押さない
      elseif obs.stalemate == 2 and i == chaser then
        ok[vertDir()] = true
      elseif altUntil[i] > obs.now then
        ok[altDir[i]] = true
      else
        ok[fwd] = true
        if by ~= cy then ok[(cy > by) and DOWN or UP] = true end
      end

      local dx, dy = bx - p.x, by - p.y
      local d = nil
      if math.abs(dx) + math.abs(dy) == 1 then d = dirOf(dx, dy) end
      if d ~= nil and eff(d) ~= nil and ok[eff(d)] then
        cmds[i] = PUSH                                        -- 隣にボール：動かず押す
      else
        -- 行き先を決める
        local tx, ty = nil, nil
        if i == chaser then
          if obs.stalemate == 1 then
            tx, ty = bx - 3 * ad, by                          -- 3 マス後ろへ下がる
          else
            -- 押したい向き（前を優先）ごとに、ボールの手前のマス。近い方へ回り込む
            local bestN = 1000
            for _, pd in ipairs({ fwd, UP, DOWN, REV[fwd] }) do
              local e = eff(pd)
              if e ~= nil and ok[e] then
                local sx, sy = bx - DX[pd], by - DY[pd]
                if sx >= c.x1 and sx <= c.x2 and sy >= c.y1 and sy <= c.y2 and walk(sx, sy) then
                  local _, n = route(c, walk, p.x, p.y, sx, sy)
                  if p.x == sx and p.y == sy then n = 0 end
                  if n ~= nil and n < bestN then bestN = n; tx, ty = sx, sy end
                end
              end
            end
          end
        end
        if tx == nil then
          -- 付いていく：自陣側でボールの後ろ（2 人目は 2 マス後ろ・1 行下、3 人目は 4 マス後ろ・1 行上）
          local rank = (i == chaser) and 1 or ((i - (chaser or 1) + #me) % #me + 1)
          local back = (rank == 3) and 4 or 2
          local off = (rank == 3) and -1 or 1
          tx = math.max(c.x1 + 2, math.min(c.x2 - 2, bx - back * ad))
          ty = math.max(c.y1, math.min(c.y2, by + off))
          if obs.stalemate == 1 and i == chaser then
            tx, ty = bx - 3 * ad, by
          end
        end
        -- 行き先が壁などで立てなければ、近くの立てるマスにする
        if tx ~= nil and not (p.x == tx and p.y == ty) then
          local f = route(c, walk, p.x, p.y, tx, ty)
          if f == nil and not walk(tx, ty) then
            for _, dd in ipairs({ UP, DOWN, LEFT, RIGHT }) do
              local ax, ay = tx + DX[dd], ty + DY[dd]
              if ax >= c.x1 and ax <= c.x2 and ay >= c.y1 and ay <= c.y2 and walk(ax, ay) then
                f = route(c, walk, p.x, p.y, ax, ay)
                if f ~= nil then break end
              end
            end
          end
          if f ~= nil then cmds[i] = step(f) end
        end
      end
    end
  end
  return cmds
end
