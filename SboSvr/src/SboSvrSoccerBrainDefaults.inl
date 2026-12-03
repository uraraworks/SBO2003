/* 自動生成（tools/soccer/make-brain-defaults.py）。直接は直さない。
   元は docs/soccer-brain-base1.lua・docs/soccer-brain-base2.lua（既定の作戦 id1・id2 の頭脳スクリプト） */
static const char s_szBrainBase1[] = R"BRAINLUA(-- 基本作戦 id1「押し継ぎ型」の頭脳スクリプト（docs/soccer-brain.md の段階 3）
--
-- ルール表（SboSvrSoccerTactic.cpp の SoccerTacticDefaults の id1。Lua が失敗した時の退避にも使う）と
-- 同じ判断を Lua で書いたものです。役割は 選手1＝追い手・選手2＝受け手・選手3＝守り。
-- 選手ごとに、上のルールから順に条件を見て、最初に当てはまったルールの行動を 1 手にします。
-- 関数の名前は表の行動に対応しています（pushAround＝回り込んで押す・approachPush＝隣へ寄って押す・follow＝付いていく など）。
-- 乱数・記憶は使いません（毎回、見えている場面だけで決める）。
-- 命令には act（行動の名前）を、返す表には rule（採用したルールの番号。表の並びと同じ）を付けています。これは試せるページの
-- 行動ログ・行動の回数・tap の押し済み（obs.me[i].tapDone）のためで、動きには関係ありません。
-- 向き：0=上 1=下 2=左 3=右。座標はマップの列・行。持ち場 {自陣ゴールラインからの距離, 行}。

local UP, DOWN, LEFT, RIGHT = 0, 1, 2, 3
local DX = { [0] = 0, [1] = 0, [2] = -1, [3] = 1 }
local DY = { [0] = -1, [1] = 1, [2] = 0, [3] = 0 }
local abs = math.abs

-- 場面（decide の頭で入れる）
local X1, Y1, X2, Y2, CY, AD, BX, BY, ST, PU, NEAR

local function clamp(v, lo, hi)
  if v < lo then return lo elseif v > hi then return hi end
  return v
end

-- 向きの候補を順に見て、最初に進めるものへ 1 歩（無ければ待つ）
local function first(p, a, b)
  if can_walk(p.x + DX[a], p.y + DY[a]) then return step(a) end
  if b and can_walk(p.x + DX[b], p.y + DY[b]) then return step(b) end
  return WAIT
end

-- o：0=長い軸から 1=横を先 2=縦を先
local function goto_(p, tx, ty, o)
  local dx, dy = tx - p.x, ty - p.y
  local h = (dx < 0) and LEFT or RIGHT
  local v = (dy < 0) and UP or DOWN
  if dx == 0 and dy == 0 then return WAIT end
  if dx == 0 then return first(p, v) end
  if dy == 0 then return first(p, h) end
  if o == 1 then return first(p, h, v) end
  if o == 2 then return first(p, v, h) end
  if abs(dx) >= abs(dy) then return first(p, h, v) end
  return first(p, v, h)
end

-- 進めない時は横（縦）へ 1 歩ずれる
local function approach(p, tx, ty, o)
  local m = goto_(p, tx, ty, o)
  if m == WAIT and (p.x ~= tx or p.y ~= ty) then
    if p.x == tx then m = first(p, LEFT, RIGHT) elseif p.y == ty then m = first(p, UP, DOWN) end
  end
  return m
end

local function faceTo(p, d)
  if p.dir ~= d then return face(d) end
  return WAIT
end

local function cell(c)
  local x = (AD > 0) and X1 + c[1] or X2 - c[1]
  return clamp(x, X1, X2), clamp(c[2], Y1, Y2)
end

-- 隣のボールの向き（隣でなければ nil）
local function ballDir(p)
  local dx, dy = BX - p.x, BY - p.y
  if abs(dx) + abs(dy) ~= 1 then return nil end
  if dx < 0 then return LEFT elseif dx > 0 then return RIGHT elseif dy < 0 then return UP end
  return DOWN
end

-- 隣のボールを押してよいか（自陣ゴールの方へは押さない・先にボールが入れる）
local function canPush(p, fwd)
  local d = ballDir(p)
  if not d then return false end
  if DX[d] ~= 0 and DX[d] * AD < 0 then return false end
  if fwd and DX[d] ~= AD then return false end
  return can_ball(BX + DX[d], BY + DY[d])
end

-- ボールの先がふさがる時：縦から押して別の行へずらす（端の行へはずらさない）
local function sidestep(p)
  local s0 = (BY > CY) and -1 or 1
  for k = 0, 1 do
    local s = (k == 0) and s0 or -s0
    local py = BY - s
    if not (BY + s <= Y1 or BY + s >= Y2 or not can_ball(BX, BY + s) or not is_floor(BX, py)) then
      if p.x == BX and p.y == py then return PUSH end
      return goto_(p, BX, py)
    end
  end
  return WAIT
end

-- 壁の跳ね返りで壁ぎわ・隅のボールを引き出す押す向き（無ければ nil）。front=ボールの先が壁（上下の端の行）
local function pullDir(front)
  if not front then
    local d = (AD > 0) and LEFT or RIGHT
    if not can_ball(BX + DX[d], BY) and is_floor(BX - DX[d], BY) then return d end
    return nil
  end
  local d = (BY <= Y1) and UP or ((BY >= Y2) and DOWN or nil)
  if d and not can_ball(BX, BY + DY[d]) and is_floor(BX, BY - DY[d]) then return d end
  return nil
end

local function pull(p, d)
  local sx, sy = BX - DX[d], BY - DY[d]
  if p.x == sx and p.y == sy then return PUSH end
  return approach(p, sx, sy)
end

-- 回り込んで押す：ボールの手前（攻める向きと反対側の隣）へ行って押す
local function pushAround(p)
  local tx = BX - AD
  local h = (tx < p.x) and LEFT or RIGHT
  local tb = (BY < p.y) and UP or DOWN
  local d
  if not can_ball(BX + AD, BY) then
    d = pullDir(true)
    if d then return pull(p, d) end
    return sidestep(p)
  end
  if not is_floor(tx, BY) then
    d = pullDir(false)
    if d then return pull(p, d) end
    return sidestep(p)
  end
  if p.x == tx and p.y == BY then return PUSH end
  if (p.x - BX) * AD >= 0 then
    if p.y == BY then
      local v = (p.y > CY) and UP or DOWN
      return first(p, v, v ~ 1)
    end
    return first(p, h, tb ~ 1)
  end
  if p.x ~= tx then return first(p, h, tb) end
  return first(p, tb)
end

-- 受け位置へ先回り：味方が押す先のマスの、中央の行と反対側の脇で待つ
local function receive(p)
  local lx = BX + AD
  local side = (BY > CY) and 1 or -1
  local ry = BY + side
  if not is_floor(lx, ry) then return WAIT end
  if p.x == lx and p.y == ry then return faceTo(p, (side < 0) and DOWN or UP) end
  return goto_(p, lx, ry)
end

-- 隣へ寄って押す：pr.dir=5 なら中央の行の方へ押せる隣（ボールの外側）へ。pr が無ければ隣のボールをその場で押す
local function approachPush(p, pr)
  if not pr then
    if canPush(p, false) then return PUSH end
    return pushAround(p)
  end
  local d = (BY > CY) and UP or ((BY < CY) and DOWN or nil)
  if not d then return pushAround(p) end
  local sx, sy = BX - DX[d], BY - DY[d]
  if not can_ball(BX + DX[d], BY + DY[d]) or not is_floor(sx, sy) then return pushAround(p) end
  if p.x == sx and p.y == sy then return PUSH end
  local m = approach(p, sx, sy, pr.order)
  if m == WAIT then return pushAround(p) end
  return m
end

-- 付いていく：ボールの ahead 列先・off 行ずれ。f={ahead, off, max, slack}。slack マス以内なら動かない
local function follow(p, f)
  local tx = clamp(BX + AD * f[1], X1 + 1, X2 - 1)
  local ty = clamp(BY + f[2], Y1, Y2)
  if f[3] then
    local dist = (AD > 0) and tx - X1 or X2 - tx
    if dist > f[3] then tx = (AD > 0) and X1 + f[3] or X2 - f[3] end
  end
  if tx == BX and ty == BY then tx = tx - AD end
  if not is_floor(tx, ty) then return WAIT end
  if (p.x == tx and p.y == ty) or (abs(p.x - tx) <= f[4] and abs(p.y - ty) <= f[4] and (p.x ~= BX or p.y ~= BY)) then
    return faceTo(p, (AD > 0) and RIGHT or LEFT)
  end
  return approach(p, tx, ty)
end

local function hold(p, c)
  local x, y = cell(c)
  return goto_(p, x, y)
end

local function waitReturn(p, c)
  if canPush(p, true) then return PUSH end
  return hold(p, c)
end

-- 膠着で逃がす側：縦から押して中央の行の方へずらす（中央の行・ずらせない時は回り込んで押す）
local function sidePush(p)
  local m = (BY == CY) and WAIT or sidestep(p)
  if m == WAIT then m = pushAround(p) end
  return m
end

-- ちょん押し：隣のボールを 1 回だけ押す（押したあとは行動が変わるまで押し直さない）
local function tap(p)
  if not p.tapDone and canPush(p, false) then return PUSH end
  return WAIT
end

-- 条件
local function wall(n) return math.min(BY - Y1, Y2 - BY, BX - X1, X2 - BX) <= n end
local function own() return (BX * 2 - X1 - X2) * AD < 0 end
local function foe() return (BX * 2 - X1 - X2) * AD > 0 end
local function near(p, front)
  local dx, dy = BX - p.x, BY - p.y
  return abs(dx) + abs(dy) == 1 and (not front or dx == AD)
end
-- 自分の最後の押しから 800ms 以内に、押し返された（ボールが押した先に無い）か敵に押された
local function failed(p)
  if p.pushAgoMs >= 0 and p.pushAgoMs <= 800 then
    if p.pushBy == 2 then return true end
    if p.pushBy == 0 then return BX ~= p.pushExpX or BY ~= p.pushExpY end
  end
  return false
end

-- 行動に名前（act）を付けた命令にする
local function A(name, fn)
  return function(p, i)
    local m = fn(p, i)
    return { kind = m.kind, dir = m.dir, act = name }
  end
end
local pushAround, receive, sidePush, tap = A("pushAround", pushAround), A("receive", receive), A("sidePush", sidePush), A("tap", tap)
local function fo(f) return A("follow", function(p) return follow(p, f) end) end
local function ho(c) return A("hold", function(p) return hold(p, c) end) end
local function ap(pr) return A("approachPush", function(p) return approachPush(p, pr) end) end
local function wr(c) return A("waitReturn", function(p) return waitReturn(p, c) end) end

-- 役割ごとの持ち場・付いていく位置
local HOME_RELAY, HOME_KEEPER, HOME_BACK = { 6, 64 }, { 1, 65 }, { 3, 66 }
local RETREAT = { -3, 0, nil, 1 }        -- 引く側の追い手：ボールの 3 マス後ろ・同じ行
local KEEPER = { -3, 0, 5, 1 }           -- 守り：ボールの 3 マス後ろ（自陣ゴールの列から 5 列まで）
local TOCENTER = { order = 1 }           -- 中央の行の方へ押す

-- ルール（上から順。選手 1・2・3 の行動）
local RULES = {
  { function() return ST == 1 end, { fo(RETREAT), ho(HOME_RELAY), ho(HOME_KEEPER) } },          -- 膠着で押し手を引く
  { function() return ST == 2 end, { sidePush, ho(HOME_RELAY), ho(HOME_KEEPER) } },             -- 膠着で横へ逃がす
  { failed, { ap(TOCENTER), pushAround, fo(KEEPER) } },                                         -- 押しが失敗したら中央側から
  { function(p) return near(p, true) end, { ap(), ap(), ap() } },                               -- 前のボールをその場で押す
  { function(p) return near(p) end, { ap(TOCENTER), pushAround, fo(KEEPER) } },                 -- 隣のボールを中央側へ押す
  { function() return PU == 1 and own() end, { pushAround, wr(HOME_BACK), fo(KEEPER) } },       -- 敵が押している自陣
  { function() return PU == 1 end, { pushAround, pushAround, fo(KEEPER) } },                    -- 敵が押している
  { function() return foe() and wall(1) and PU == 0 end, { pushAround, receive, fo(KEEPER) } }, -- 敵陣の壁際で押し継ぎ
  { function() return NEAR == 2 and foe() end, { tap, pushAround, fo(KEEPER) } },               -- 受け手が近い
  { function() return true end, { pushAround, receive, fo(KEEPER) } },                          -- 通常
}

function decide(obs)
  local c, me = obs.court, obs.me
  X1, Y1, X2, Y2 = c.x1, c.y1, c.x2, c.y2
  CY = (Y1 + Y2) // 2
  AD, BX, BY, ST, PU = obs.attackDir, obs.ball.x, obs.ball.y, obs.stalemate, obs.pusher
  -- ボールに一番近い選手（同じ近さなら番号の若い方）
  local best = 99999
  for i = 1, #me do
    local d = abs(me[i].x - BX) + abs(me[i].y - BY)
    if d < best then best = d; NEAR = i end
  end
  local cmds = { WAIT, WAIT, WAIT, rule = #RULES }
  for i = 1, #me do
    for r = 1, #RULES do
      if RULES[r][1](me[i]) then
        local a = RULES[r][2][i]
        if a then cmds[i] = a(me[i], i) end
        if r < cmds.rule then cmds.rule = r end
        break
      end
    end
  end
  return cmds
end
)BRAINLUA";
static const char s_szBrainBase2[] = R"BRAINLUA(-- 基本作戦 id2「守り重視型」の頭脳スクリプト（docs/soccer-brain.md の段階 3）
--
-- ルール表（SboSvrSoccerTactic.cpp の SoccerTacticDefaults の id2。Lua が失敗した時の退避にも使う）と
-- 同じ判断を Lua で書いたものです。役割は 選手1＝追い手・選手2＝守り（4 マス後ろ・1 行上）・選手3＝中央（2 マス後ろ・1 行下）。
-- 選手ごとに、上のルールから順に条件を見て、最初に当てはまったルールの行動を 1 手にします。
-- 関数の名前は表の行動に対応しています（pushAround＝回り込んで押す・approachPush＝隣へ寄って押す・follow＝付いていく など）。
-- 乱数・記憶は使いません（毎回、見えている場面だけで決める）。
-- 命令には act（行動の名前）を、返す表には rule（採用したルールの番号。表の並びと同じ）を付けています。これは試せるページの
-- 行動ログ・行動の回数・tap の押し済み（obs.me[i].tapDone）のためで、動きには関係ありません。
-- 向き：0=上 1=下 2=左 3=右。座標はマップの列・行。持ち場 {自陣ゴールラインからの距離, 行}。

local UP, DOWN, LEFT, RIGHT = 0, 1, 2, 3
local DX = { [0] = 0, [1] = 0, [2] = -1, [3] = 1 }
local DY = { [0] = -1, [1] = 1, [2] = 0, [3] = 0 }
local abs = math.abs

-- 場面（decide の頭で入れる）
local X1, Y1, X2, Y2, CY, AD, BX, BY, ST, PU, OBS

local function clamp(v, lo, hi)
  if v < lo then return lo elseif v > hi then return hi end
  return v
end

-- 向きの候補を順に見て、最初に進めるものへ 1 歩（無ければ待つ）
local function first(p, a, b)
  if can_walk(p.x + DX[a], p.y + DY[a]) then return step(a) end
  if b and can_walk(p.x + DX[b], p.y + DY[b]) then return step(b) end
  return WAIT
end

-- o：0=長い軸から 1=横を先 2=縦を先
local function goto_(p, tx, ty, o)
  local dx, dy = tx - p.x, ty - p.y
  local h = (dx < 0) and LEFT or RIGHT
  local v = (dy < 0) and UP or DOWN
  if dx == 0 and dy == 0 then return WAIT end
  if dx == 0 then return first(p, v) end
  if dy == 0 then return first(p, h) end
  if o == 1 then return first(p, h, v) end
  if o == 2 then return first(p, v, h) end
  if abs(dx) >= abs(dy) then return first(p, h, v) end
  return first(p, v, h)
end

-- 進めない時は横（縦）へ 1 歩ずれる
local function approach(p, tx, ty, o)
  local m = goto_(p, tx, ty, o)
  if m == WAIT and (p.x ~= tx or p.y ~= ty) then
    if p.x == tx then m = first(p, LEFT, RIGHT) elseif p.y == ty then m = first(p, UP, DOWN) end
  end
  return m
end

local function faceTo(p, d)
  if p.dir ~= d then return face(d) end
  return WAIT
end

local function cell(c)
  local x = (AD > 0) and X1 + c[1] or X2 - c[1]
  return clamp(x, X1, X2), clamp(c[2], Y1, Y2)
end

-- 隣のボールの向き（隣でなければ nil）
local function ballDir(p)
  local dx, dy = BX - p.x, BY - p.y
  if abs(dx) + abs(dy) ~= 1 then return nil end
  if dx < 0 then return LEFT elseif dx > 0 then return RIGHT elseif dy < 0 then return UP end
  return DOWN
end

-- 隣のボールを押してよいか（自陣ゴールの方へは押さない・先にボールが入れる）
local function canPush(p, fwd)
  local d = ballDir(p)
  if not d then return false end
  if DX[d] ~= 0 and DX[d] * AD < 0 then return false end
  if fwd and DX[d] ~= AD then return false end
  return can_ball(BX + DX[d], BY + DY[d])
end

-- ボールの先がふさがる時：縦から押して別の行へずらす（端の行へはずらさない）
local function sidestep(p)
  local s0 = (BY > CY) and -1 or 1
  for k = 0, 1 do
    local s = (k == 0) and s0 or -s0
    local py = BY - s
    if not (BY + s <= Y1 or BY + s >= Y2 or not can_ball(BX, BY + s) or not is_floor(BX, py)) then
      if p.x == BX and p.y == py then return PUSH end
      return goto_(p, BX, py)
    end
  end
  return WAIT
end

-- 壁の跳ね返りで壁ぎわ・隅のボールを引き出す押す向き（無ければ nil）。front=ボールの先が壁（上下の端の行）
local function pullDir(front)
  if not front then
    local d = (AD > 0) and LEFT or RIGHT
    if not can_ball(BX + DX[d], BY) and is_floor(BX - DX[d], BY) then return d end
    return nil
  end
  local d = (BY <= Y1) and UP or ((BY >= Y2) and DOWN or nil)
  if d and not can_ball(BX, BY + DY[d]) and is_floor(BX, BY - DY[d]) then return d end
  return nil
end

local function pull(p, d)
  local sx, sy = BX - DX[d], BY - DY[d]
  if p.x == sx and p.y == sy then return PUSH end
  return approach(p, sx, sy)
end

-- 回り込んで押す：ボールの手前（攻める向きと反対側の隣）へ行って押す
local function pushAround(p)
  local tx = BX - AD
  local h = (tx < p.x) and LEFT or RIGHT
  local tb = (BY < p.y) and UP or DOWN
  local d
  if not can_ball(BX + AD, BY) then
    d = pullDir(true)
    if d then return pull(p, d) end
    return sidestep(p)
  end
  if not is_floor(tx, BY) then
    d = pullDir(false)
    if d then return pull(p, d) end
    return sidestep(p)
  end
  if p.x == tx and p.y == BY then return PUSH end
  if (p.x - BX) * AD >= 0 then
    if p.y == BY then
      local v = (p.y > CY) and UP or DOWN
      return first(p, v, v ~ 1)
    end
    return first(p, h, tb ~ 1)
  end
  if p.x ~= tx then return first(p, h, tb) end
  return first(p, tb)
end

-- 受け位置へ先回り：味方が押す先のマスの、中央の行と反対側の脇で待つ
local function receive(p)
  local lx = BX + AD
  local side = (BY > CY) and 1 or -1
  local ry = BY + side
  if not is_floor(lx, ry) then return WAIT end
  if p.x == lx and p.y == ry then return faceTo(p, (side < 0) and DOWN or UP) end
  return goto_(p, lx, ry)
end

-- 隣へ寄って押す：pr.dir=5 なら中央の行の方へ押せる隣（ボールの外側）へ。pr が無ければ隣のボールをその場で押す
local function approachPush(p, pr)
  if not pr then
    if canPush(p, false) then return PUSH end
    return pushAround(p)
  end
  local d = (BY > CY) and UP or ((BY < CY) and DOWN or nil)
  if not d then return pushAround(p) end
  local sx, sy = BX - DX[d], BY - DY[d]
  if not can_ball(BX + DX[d], BY + DY[d]) or not is_floor(sx, sy) then return pushAround(p) end
  if p.x == sx and p.y == sy then return PUSH end
  local m = approach(p, sx, sy, pr.order)
  if m == WAIT then return pushAround(p) end
  return m
end

-- 付いていく：ボールの ahead 列先・off 行ずれ。f={ahead, off, max, slack}。slack マス以内なら動かない
local function follow(p, f)
  local tx = clamp(BX + AD * f[1], X1 + 1, X2 - 1)
  local ty = clamp(BY + f[2], Y1, Y2)
  if f[3] then
    local dist = (AD > 0) and tx - X1 or X2 - tx
    if dist > f[3] then tx = (AD > 0) and X1 + f[3] or X2 - f[3] end
  end
  if tx == BX and ty == BY then tx = tx - AD end
  if not is_floor(tx, ty) then return WAIT end
  if (p.x == tx and p.y == ty) or (abs(p.x - tx) <= f[4] and abs(p.y - ty) <= f[4] and (p.x ~= BX or p.y ~= BY)) then
    return faceTo(p, (AD > 0) and RIGHT or LEFT)
  end
  return approach(p, tx, ty)
end

-- 立つ：持ち場へ歩く（着いたら待つ）
local function stand(p, c)
  local x, y = cell(c)
  if p.x == x and p.y == y then return WAIT end
  return approach(p, x, y)
end

local function hold(p, c)
  local x, y = cell(c)
  return goto_(p, x, y)
end

local function waitReturn(p, c)
  if canPush(p, true) then return PUSH end
  return hold(p, c)
end

-- 膠着で逃がす側：縦から押して中央の行の方へずらす（中央の行・ずらせない時は回り込んで押す）
local function sidePush(p)
  local m = (BY == CY) and WAIT or sidestep(p)
  if m == WAIT then m = pushAround(p) end
  return m
end

-- ちょん押し：隣のボールを 1 回だけ押す（押したあとは行動が変わるまで押し直さない）
local function tap(p)
  if not p.tapDone and canPush(p, false) then return PUSH end
  return WAIT
end

-- 条件
local function wall(n) return math.min(BY - Y1, Y2 - BY, BX - X1, X2 - BX) <= n end
local function own() return (BX * 2 - X1 - X2) * AD < 0 end
local function foe() return (BX * 2 - X1 - X2) * AD > 0 end
local function near(p, front)
  local dx, dy = BX - p.x, BY - p.y
  return abs(dx) + abs(dy) == 1 and (not front or dx == AD)
end
-- 自分の最後の押しから 800ms 以内に、押し返された（ボールが押した先に無い）か敵に押された
local function failed(p)
  if p.pushAgoMs >= 0 and p.pushAgoMs <= 800 then
    if p.pushBy == 2 then return true end
    if p.pushBy == 0 then return BX ~= p.pushExpX or BY ~= p.pushExpY end
  end
  return false
end

-- 行動に名前（act）を付けた命令にする
local function A(name, fn)
  return function(p, i)
    local m = fn(p, i)
    return { kind = m.kind, dir = m.dir, act = name }
  end
end
local pushAround, receive, sidePush, tap = A("pushAround", pushAround), A("receive", receive), A("sidePush", sidePush), A("tap", tap)
local function fo(f) return A("follow", function(p) return follow(p, f) end) end
local function ho(c) return A("hold", function(p) return hold(p, c) end) end
local function ap(pr) return A("approachPush", function(p) return approachPush(p, pr) end) end
local function wr(c) return A("waitReturn", function(p) return waitReturn(p, c) end) end
local function st(c) return A("stand", function(p) return stand(p, c) end) end

-- 役割ごとの持ち場・付いていく位置
local HOME_KEEPER, HOME_WAIT, HOME_SIDE, HOME_FAR = { 1, 64 }, { 5, 65 }, { 3, 64 }, { 5, 66 }
local RETREAT = { -3, 0, nil, 1 }        -- 引く側の追い手：ボールの 3 マス後ろ・同じ行
local KEEPER = { -4, -1, 4, 1 }          -- 守り：ボールの 4 マス後ろ・1 行上（自陣ゴールの列から 4 列まで）
local MID = { -2, 1, nil, 1 }            -- 中央：ボールの 2 マス後ろ・1 行下
local TOCENTER = { order = 1 }           -- 中央の行の方へ押す

-- ルール（上から順。選手 1・2・3 の行動）
local RULES = {
  { function() return ST == 1 end, { fo(RETREAT), st(HOME_SIDE), fo(MID) } },                       -- 膠着で押し手を引く
  { function() return ST == 2 end, { sidePush, st(HOME_SIDE), st(HOME_FAR) } },                     -- 膠着で横へ逃がす
  { function() return OBS.remainSec <= 60 and OBS.score.diff <= -1 end, { pushAround, ho(HOME_KEEPER), pushAround } }, -- 負けていて残りわずか
  { function() return wall(0) and PU == 1 end, { wr(HOME_WAIT), fo(KEEPER), fo(MID) } },            -- 壁際で戻り球
  { failed, { ap(TOCENTER), fo(KEEPER), fo(MID) } },                                                -- 押しが失敗したら中央側から
  { function(p) return near(p, true) end, { ap(), ap(), fo(MID) } },                                -- 前のボールをその場で押す
  { function(p) return near(p) and own() end, { ap(), fo(KEEPER), fo(MID) } },                      -- 自陣のボールをその場で押す
  { function(p) return near(p) end, { ap(TOCENTER), fo(KEEPER), fo(MID) } },                        -- 隣のボールを中央側へ押す
  { function() return own() and PU == 1 end, { pushAround, fo(KEEPER), fo(MID) } },                 -- 敵に押されている自陣
  { function() return PU == 1 end, { pushAround, fo(KEEPER), pushAround } },                        -- 敵に押されている
  { function() return math.abs(BX * 2 - X1 - X2) <= 2 end, { pushAround, fo(KEEPER), tap } },       -- 中央
  { function() return true end, { pushAround, fo(KEEPER), fo(MID) } },                              -- 通常
}

function decide(obs)
  local c, me = obs.court, obs.me
  X1, Y1, X2, Y2 = c.x1, c.y1, c.x2, c.y2
  CY = (Y1 + Y2) // 2
  AD, BX, BY, ST, PU, OBS = obs.attackDir, obs.ball.x, obs.ball.y, obs.stalemate, obs.pusher, obs
  local cmds = { WAIT, WAIT, WAIT, rule = #RULES }
  for i = 1, #me do
    for r = 1, #RULES do
      if RULES[r][1](me[i]) then
        local a = RULES[r][2][i]
        if a then cmds[i] = a(me[i], i) end
        if r < cmds.rule then cmds.rule = r end
        break
      end
    end
  end
  return cmds
end
)BRAINLUA";
