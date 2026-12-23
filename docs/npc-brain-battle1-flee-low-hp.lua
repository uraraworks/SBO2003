-- HP が 3 割を切ったら戦いを終え、相手が殴れる位置にいなければ見失ったことにする
--   ・自分の HP が 30% を切ったら戦いを終える（END。終えたあとは今までどおり少し休んで歩き出す。追いかけない・逃げる歩きは入っていない）
--   ・相手がとなりにいない状態が 3 秒続いたら見失ったことにして戦いを終える（C++ の既定は 15 秒）
--   ・それ以外は C++ の既定どおり（nil）
-- 使い方: npcScript に入れて、戦闘1（byNpcType=11）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック（段階 2e）」）。
-- 注意: インデントは空白（タブは保存できない）。

local LOW = 30          -- この HP% を切ったら戦いを終える
local LOST_MS = 3000    -- となりにいない状態がこの時間続いたら終える

function battle_decide(obs)
  if obs.hpPct < LOW then return END end
  if obs.targetAdjacent then
    obs.mem.apart = nil
    return nil
  end
  -- 相手がとなりにいない時間を数える（mem は敵ごとの記憶。dt は前回の呼び出しからのミリ秒）
  obs.mem.apart = (obs.mem.apart or 0) + obs.dt
  if obs.mem.apart >= LOST_MS then
    obs.mem.apart = nil
    return END
  end
  return nil
end
