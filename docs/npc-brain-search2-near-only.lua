-- 近くの人だけ追う（検索してついていく2）
--   探索で見つけた人が FAR マスより遠ければ目標にせず（探索は続く）、近い人だけ追う。
--   追っている相手が GIVEUP マスより遠ざかったら、あきらめて待機に戻る（そのあと 5 秒は新しく探さない）。
-- 使い方: npcScript に入れて、検索してついていく2（byNpcType=23）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「検索してついていく2（23）の敵（段階 3b）」）。
-- 注意: インデントは空白（タブは保存できない）。

local FAR = 8           -- これより遠い人は目標にしない（|横|+|縦| のマス数）
local GIVEUP = 12       -- 追っている相手がこれより遠ざかったらあきらめる

function pick_target(obs)
  local c = obs.candidates[1]
  if c ~= nil and c.dist <= FAR then
    return c.id
  end
  return nil
end

function should_giveup(obs)
  return math.abs(obs.distX) + math.abs(obs.distY) > GIVEUP
end
