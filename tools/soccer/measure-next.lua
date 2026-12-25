
-- ===== 測定用（docs/soccer-brain.md の「向きの 1 歩先」）。基本作戦の Lua のあとに連結して使う（tools/soccer/measure-next.sh）。
-- 動きは変えない。obs.foe[i].nextX/nextY（今の向きへもう 1 歩進んだマスの読み）が、そのキャラの次の 1 歩と合うかを数える。
-- 数える単位＝「キャラが 1 マス動いた（到着した）時に出した読み」1 回。次に起きたことで分類する：
--   hit    読んだマスへ動いた                 miss_turn  読みと別のマスへ動いた
--   stay_ok 止まる（nextX=今のマス）と読み、800ms 動かなかった      stay_moved 止まると読んだが動いた
--   idle   動くと読んだが 800ms 動かなかった（向きだけ変えた・押した・止まった・押されて動けない）
-- 計数は log に出す（f＝相手・m＝自分。w（歩いた向きのまま）n（それ以外）ごとに hit miss_turn stay_ok stay_moved idle の順。最後の行だけ見る）
local M_st, M_c = {}, {}
local function M_add(k) M_c[k] = (M_c[k] or 0) + 1 end
local function M_track(tag, e, now)
  local s = M_st[tag]
  local walked = e.walked and "w" or "n"
  if s == nil then
    M_st[tag] = { x = e.x, y = e.y, px = e.nextX, py = e.nextY, t = now, pend = true, w = walked }
    return
  end
  if e.x ~= s.x or e.y ~= s.y then
    if s.pend and math.abs(e.x - s.x) + math.abs(e.y - s.y) == 1 then
      local move = (s.px ~= s.x or s.py ~= s.y)
      local k
      if move then k = (e.x == s.px and e.y == s.py) and "hit" or "miss_turn"
      else k = "stay_moved" end
      M_add(tag:sub(1, 1) .. "_" .. s.w .. "_" .. k)
    end
    M_st[tag] = { x = e.x, y = e.y, px = e.nextX, py = e.nextY, t = now, pend = true, w = walked }
  elseif s.pend and now - s.t > 800 then
    s.pend = false
    local move = (s.px ~= s.x or s.py ~= s.y)
    M_add(tag:sub(1, 1) .. "_" .. s.w .. "_" .. (move and "idle" or "stay_ok"))
  end
end
-- foe_can_push_after(i)：相手 i が、向きへもう 1 歩進んだマスで押す形になるか。そうなる到着ごとに 1 回数え、1200ms 以内に、相手が読みどおりのマスへ押したか（hit）・相手が別のマスへ押したか（other）・味方が先に押したか（mine）・ボールが動かなかったか（none）
local P_st, P_c = {}, { hit = 0, other = 0, mine = 0, none = 0, lead = 0 }
local function M_push(obs)
  local bx, by = obs.ball.x, obs.ball.y
  for i = 1, #obs.foe do
    local f = obs.foe[i]
    local s = P_st[i]
    if s and (bx ~= s.bx or by ~= s.by) then
      if obs.pusher == 0 then P_c.mine = P_c.mine + 1
      elseif bx == s.ex and by == s.ey then P_c.hit = P_c.hit + 1; P_c.lead = P_c.lead + (obs.now - s.t)
      else P_c.other = P_c.other + 1 end
      P_st[i] = nil
      s = nil
    elseif s and obs.now - s.t > 1200 then
      P_c.none = P_c.none + 1
      P_st[i] = nil
      s = nil
    end
    local last = M_st["f" .. i]
    if s == nil and last and last.t == obs.now and not ball_after(f.x, f.y) then
      local ex, ey = foe_can_push_after(i)
      if ex and (f.nextX ~= f.x or f.nextY ~= f.y) then P_st[i] = { ex = ex, ey = ey, bx = bx, by = by, t = obs.now } end
    end
  end
end
local M_decide = decide
function decide(obs)
  for i = 1, #obs.foe do M_track("f" .. i, obs.foe[i], obs.now) end
  for i = 1, #obs.me do M_track("m" .. i, obs.me[i], obs.now) end
  M_push(obs)
  if obs.now % 500 < 10 then
    for _, p in ipairs({ "f", "m" }) do
      local out = {}
      for _, w in ipairs({ "w", "n" }) do
        for _, k in ipairs({ "hit", "miss_turn", "stay_ok", "stay_moved", "idle" }) do
          out[#out + 1] = (M_c[p .. "_" .. w .. "_" .. k] or 0)
        end
      end
      log(p .. " " .. table.concat(out, " "))
    end
    log("p " .. P_c.hit .. " " .. P_c.other .. " " .. P_c.mine .. " " .. P_c.none .. " " .. P_c.lead)
  end
  return M_decide(obs)
end
