-- 迷路対戦の CPU の見本：1 手先を見て「相手の残り手数 - 自分の残り手数」が一番大きくなる手を指す（同点は進む手を優先）。
-- candidates[i].myDist / oppDist は、その手を指した後の最短手数（勝つ手は myDist=0・win=true）。
function maze_choose(obs)
    local best, bestScore = nil, -1000
    for i = 1, #obs.candidates do
        local c = obs.candidates[i]
        local score = c.oppDist - c.myDist
        if c.win then score = 1000 end
        if c.kind == 'go' then score = score + 0.5 end   -- 同点なら進む
        if obs.wallsLeft <= 2 and c.kind == 'wall' then score = score - 3 end   -- 壁が残り少ないうちは温存
        if score > bestScore then best, bestScore = c, score end
    end
    return best   -- obs.candidates の 1 つをそのまま返せる（go(c.dir)・put_wall(c.x, c.y, c.o) と同じ）
end
