-- 止まるかランダム：一定の間隔で効果を順番に変える
--   0.6 秒ごとに、効果を 0 → 1 → … → 台詞の 1 文字目で決まる個数（無ければ 8。最大 8）の手前 → 0 …と順番に変える。
--   今までの動き（150 ミリ秒ごとにランダム）の代わりになる。話しかけて止めた時（停止状態）は呼ばれない。
-- 使い方: npcScript に入れて、止まるかランダム（byNpcType=8）の NPC の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「動かない・止まるかランダム」）。
-- 使える命令は effect(0〜7)・wait(ミリ秒) だけ。effect の範囲外や face・step はその回だけ今までの動き（ランダム）へ戻る。
-- 注意: インデントは空白（タブは保存できない）。

local INTERVAL = 600

function decide(obs)
  local m = obs.mem

  -- まだ次の時刻になっていなければ待つ（呼ばれるのは 150 ミリ秒おきなので、残りだけ wait する）
  local due = m.due or obs.now
  if obs.now < due then return wait(due - obs.now) end

  local count = math.min(obs.effectMax or 8, 8)
  m.n = ((m.n or -1) + 1) % count
  m.due = obs.now + INTERVAL
  return effect(m.n)
end
