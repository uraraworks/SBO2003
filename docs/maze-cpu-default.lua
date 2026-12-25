-- 迷路対戦の CPU の見本：C++ の CPU と同じ手を指す（obs.default をそのまま返す）。
-- 調整の出発点に使う。nil を return しても同じ（C++ の CPU の手になる）。
function maze_choose(obs)
    return obs.default
end
