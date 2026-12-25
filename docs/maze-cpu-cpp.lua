-- 迷路対戦の CPU の再現見本：C++ の CPU（よわい・ふつう・つよい。common/MazeAttack.h の MazeCpuChoose）の考え方を Lua だけで書き直したもの。
-- obs.level（台の CPU 強さ 1〜3）で考え方を切り替え、obs.rand（C++ が手を選ぶ前の乱数の状態）から C++ と同じ xorshift32 の乱数を作るので、
-- 同じ盤・同じ乱数なら C++ の CPU と同じ手を指す（tests/server の TestMazeLua が obs.default と突き合わせている）。
-- 調整する時は、このスクリプトを写して書き換える（評価の式・先読みの深さ・壁を置く条件など）。
-- ※「つよい」は 2 手先読みで命令数が多い。上限（maze_choose は 6000 万命令。「つよい」で約 1600 万）に収まる範囲で書くこと。

local N = 7                     -- 盤の一辺
local WALL_MAX = 12             -- 盤に置ける壁の最大数
local DX = {[0] = 0, 0, -1, 1}
local DY = {[0] = -1, 1, 0, 0}

-- ---- 盤面（自分=1・相手=2。壁の通れない辺は個数で数えて、置く・外すを繰り返せるようにする） ----
local PX, PY, GOAL, WL = {}, {}, {}, {}
local blockDown, blockRight = {}, {}   -- 辺（セル i の下・右）を塞いでいる壁の数。i = y * N + x + 1
local hset, vset = {}, {}               -- 置かれている壁（交点 y * 6 + x + 1）
local wallCount = 0
local winner = nil

local function ci(x, y) return y * N + x + 1 end
local function wi(x, y) return y * (N - 1) + x + 1 end

local function edge_blocked(x, y, d)
    if d == 0 then return y > 0 and blockDown[ci(x, y - 1)] > 0
    elseif d == 1 then return blockDown[ci(x, y)] > 0
    elseif d == 2 then return x > 0 and blockRight[ci(x - 1, y)] > 0
    else return blockRight[ci(x, y)] > 0 end
end

local function add_wall(x, y, o, delta)
    if o == 0 then   -- 横壁：x 列と x+1 列の、y 行と y+1 行の間を塞ぐ
        blockDown[ci(x, y)] = blockDown[ci(x, y)] + delta
        blockDown[ci(x + 1, y)] = blockDown[ci(x + 1, y)] + delta
        hset[wi(x, y)] = delta > 0
    else             -- 縦壁：x 列と x+1 列の間の、y 行と y+1 行を塞ぐ
        blockRight[ci(x, y)] = blockRight[ci(x, y)] + delta
        blockRight[ci(x, y + 1)] = blockRight[ci(x, y + 1)] + delta
        vset[wi(x, y)] = delta > 0
    end
    wallCount = wallCount + delta
end

-- 最短手数（壁だけ考える・コマは無視）。着けないなら -1。par=true なら親も返す（壁の候補の印付け用）
local dist, qx, qy, parx, pary = {}, {}, {}, {}, {}
local function bfs(sx, sy, goal, par)
    for i = 1, N * N do dist[i] = -1 end
    dist[ci(sx, sy)] = 0
    local head, tail = 1, 1
    qx[1], qy[1] = sx, sy
    while head <= tail do
        local x, y = qx[head], qy[head]
        head = head + 1
        if y == goal then return dist[ci(x, y)], x, y end
        for d = 0, 3 do
            local nx, ny = x + DX[d], y + DY[d]
            if nx >= 0 and nx < N and ny >= 0 and ny < N and dist[ci(nx, ny)] < 0 and not edge_blocked(x, y, d) then
                dist[ci(nx, ny)] = dist[ci(x, y)] + 1
                if par then parx[ci(nx, ny)], pary[ci(nx, ny)] = x, y end
                tail = tail + 1
                qx[tail], qy[tail] = nx, ny
            end
        end
    end
    return -1
end

local function shortest(who) return (bfs(PX[who], PY[who], GOAL[who], false)) end

-- 壁を置けるか（範囲・重なり・十字・両者の道が残る）
local function can_place(x, y, o)
    if x < 0 or x > N - 2 or y < 0 or y > N - 2 then return false end
    if wallCount >= WALL_MAX then return false end
    if o == 0 then
        for k = x - 1, x + 1 do
            if k >= 0 and k <= N - 2 and hset[wi(k, y)] then return false end
        end
        if vset[wi(x, y)] then return false end
    else
        for k = y - 1, y + 1 do
            if k >= 0 and k <= N - 2 and vset[wi(x, k)] then return false end
        end
        if hset[wi(x, y)] then return false end
    end
    add_wall(x, y, o, 1)
    local ok = shortest(1) >= 0 and shortest(2) >= 0
    add_wall(x, y, o, -1)
    return ok
end

local function can_move(who, d)
    local nx, ny = PX[who] + DX[d], PY[who] + DY[d]
    if nx < 0 or nx >= N or ny < 0 or ny >= N then return false end
    if edge_blocked(PX[who], PY[who], d) then return false end
    if nx == PX[3 - who] and ny == PY[3 - who] then return false end
    return true
end

-- 手を指す・戻す。手は {k=1(進む) d=向き} か {k=2(壁) x y o}
local function apply(who, a)
    if a.k == 1 then
        a.ox, a.oy, a.ow = PX[who], PY[who], winner
        PX[who], PY[who] = PX[who] + DX[a.d], PY[who] + DY[a.d]
        if PY[who] == GOAL[who] then winner = who end
    else
        add_wall(a.x, a.y, a.o, 1)
        WL[who] = WL[who] - 1
    end
end
local function undo(who, a)
    if a.k == 1 then
        PX[who], PY[who], winner = a.ox, a.oy, a.ow
    else
        add_wall(a.x, a.y, a.o, -1)
        WL[who] = WL[who] + 1
    end
end

local function eval(who)
    if winner == who then return 100 end
    if winner then return -100 end
    local dm, dop = shortest(who), shortest(3 - who)
    if dm < 0 or dop < 0 then return 0 end
    return dop - dm
end

-- who の最短路の 1 つを塞ぐ壁の候補（cand[o][y * 6 + x + 1]）
local function mark_path_walls(who)
    local cand = {[0] = {}, [1] = {}}
    local d, ex, ey = bfs(PX[who], PY[who], GOAL[who], true)
    if d < 0 then return cand end
    while not (ex == PX[who] and ey == PY[who]) do
        local fx, fy = parx[ci(ex, ey)], pary[ci(ex, ey)]
        if fx == ex then   -- 縦に動く辺：横壁が塞ぐ
            local row = fy < ey and fy or ey
            for k = ex - 1, ex do
                if k >= 0 and k <= N - 2 and row <= N - 2 then cand[0][wi(k, row)] = true end
            end
        else               -- 横に動く辺：縦壁が塞ぐ
            local col = fx < ex and fx or ex
            for k = ey - 1, ey do
                if k >= 0 and k <= N - 2 and col <= N - 2 then cand[1][wi(col, k)] = true end
            end
        end
        ex, ey = fx, fy
    end
    return cand
end

-- 合法手を並べる（C++ の MazeCpuGenerate と同じ順：進む 0〜3、壁は y・x・向きの順）。radius>=0 なら壁は「相手の最短路を塞ぐもの＋自コマから radius マス以内」だけ
local function generate(who, radius)
    local list, n = {}, 0
    for d = 0, 3 do
        if can_move(who, d) then n = n + 1; list[n] = {k = 1, d = d} end
    end
    if WL[who] > 0 then
        local cand
        if radius >= 0 then cand = mark_path_walls(3 - who) end
        for y = 0, N - 2 do
            for x = 0, N - 2 do
                for o = 0, 1 do
                    local skip = false
                    if radius >= 0 and not cand[o][wi(x, y)] then
                        local dx, dy = x - PX[who], y - PY[who]
                        if dx < 0 then dx = -dx end
                        if dy < 0 then dy = -dy end
                        if dx > radius or dy > radius then skip = true end
                    end
                    if not skip and can_place(x, y, o) then n = n + 1; list[n] = {k = 2, x = x, y = y, o = o} end
                end
            end
        end
    end
    return list, n
end

-- ---- C++ と同じ乱数（xorshift32。0..n-1 は (乱数 >> 8) % n） ----
local rstate = 1
local function rnd_n(n)
    local x = rstate
    if x == 0 then x = 2463534242 end
    x = x ~ ((x << 13) & 0xFFFFFFFF)
    x = x ~ (x >> 17)
    x = x ~ ((x << 5) & 0xFFFFFFFF)
    rstate = x
    return (x >> 8) % n
end

local function to_cmd(a)
    if a.k == 1 then return go(a.d) end
    return put_wall(a.x, a.y, a.o)
end

-- 2 手先読みの、相手の返し（相手が評価を最小にする手の値。bound を下回ったら打ち切り）
local function reply(me, bound)
    local list, n = generate(3 - me, 1)
    if n == 0 then return eval(me) end
    local nmin = 1000
    for i = 1, n do
        apply(3 - me, list[i])
        local v = eval(me)
        undo(3 - me, list[i])
        if v < nmin then nmin = v end
        if nmin < bound then break end
    end
    return nmin
end

local function choose(level)
    local me = 1
    if level <= 1 then
        if rnd_n(100) < 70 then      -- 70%：最短路の 1 歩
            local minD, cnt, idx = 1000, 0, {}
            for d = 0, 3 do
                if can_move(me, d) then
                    local a = {k = 1, d = d}
                    apply(me, a)
                    local dd = (winner == me) and 0 or shortest(me)
                    undo(me, a)
                    if dd >= 0 then
                        if dd < minD then minD = dd; cnt = 0 end
                        if dd == minD then cnt = cnt + 1; idx[cnt] = d end
                    end
                end
            end
            if cnt > 0 then return go(idx[rnd_n(cnt) + 1]) end
        end
        local list, n = generate(me, -1)   -- 30%：ランダムな合法手（壁は残っていれば確率的に）
        if n == 0 then return nil end
        local nWalls, nMoves = 0, 0
        for i = 1, n do if list[i].k == 2 then nWalls = nWalls + 1 else nMoves = nMoves + 1 end end
        local bWall = nWalls > 0 and (nMoves == 0 or rnd_n(100) < 40)
        local cnt, idx = 0, {}
        for i = 1, n do if (list[i].k == 2) == bWall then cnt = cnt + 1; idx[cnt] = i end end
        return to_cmd(list[idx[rnd_n(cnt) + 1]])
    end

    if level == 2 then
        local dMe, dOp = shortest(me), shortest(3 - me)
        local ahead = dMe >= 0 and dMe < dOp   -- 先に着ける：進む
        local list, n = generate(me, -1)
        if n == 0 then return nil end
        local best, cnt, idx = -100000, 0, {}
        for i = 1, n do
            local a = list[i]
            apply(me, a)
            local v = eval(me)
            local skip = false
            if a.k == 2 then
                if ahead then skip = true
                else
                    local dOp2 = shortest(3 - me)
                    if dOp2 <= dOp then skip = true end   -- 相手の手数が増えない壁は候補にしない
                end
            end
            undo(me, a)
            if not skip then
                local s = v * 2 + (a.k == 1 and 1 or 0)   -- 同評価なら進む手
                if s > best then best = s; cnt = 0 end
                if s == best then cnt = cnt + 1; idx[cnt] = i end
            end
        end
        if cnt == 0 then return nil end
        return to_cmd(list[idx[rnd_n(cnt) + 1]])
    end

    -- つよい：2 手先読み＋アルファ・ベータ
    local list, n = generate(me, 2)
    if n == 0 then
        list, n = generate(me, -1)   -- 絞り込みで尽きた時は全部から
        if n == 0 then return nil end
    end
    local best, cnt, idx = -100000, 0, {}
    for i = 1, n do
        local a = list[i]
        apply(me, a)
        local v
        if winner == me then v = 101 else v = reply(me, best) end   -- 相手の番が来る前に着く
        undo(me, a)
        if v > best then best = v; cnt = 0 end
        if v == best then cnt = cnt + 1; idx[cnt] = i end
    end
    return to_cmd(list[idx[rnd_n(cnt) + 1]])
end

function maze_choose(obs)
    -- 盤面を作る（最上位の変数は全台で共有されるので毎回作り直す）
    for i = 1, N * N do blockDown[i] = 0; blockRight[i] = 0 end
    for i = 1, (N - 1) * (N - 1) do hset[i] = false; vset[i] = false end
    wallCount = 0
    winner = nil
    PX[1], PY[1], PX[2], PY[2] = obs.x, obs.y, obs.oppX, obs.oppY
    GOAL[1], GOAL[2] = obs.goalRow, obs.oppGoalRow
    WL[1], WL[2] = obs.wallsLeft, obs.oppWallsLeft
    for i = 1, #obs.walls do
        local w = obs.walls[i]
        add_wall(w.x, w.y, w.o, 1)
    end
    rstate = obs.rand
    return choose(obs.level)
end
