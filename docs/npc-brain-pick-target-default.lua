-- 今までの狙い方（C++ の既定を Lua で再現）
--   索敵の範囲で見える相手のうち、いちばん近い相手（同じ距離なら並びの早い方）を狙う。
--   ただし 30% は見逃す（そのときは狙わず、うろつきを続ける）。
--   候補はサーバーが「見える・同じ空間・隠れていない・BOT やボスの除外」を済ませたものだけ。
-- 使い方: npcScript に入れて、戦闘2（byNpcType=13）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック」）。
-- 注意: インデントは空白（タブは保存できない）。乱数は random(n)（1〜n。種付き）を使う。

local MISS = 30                           -- 見逃す確率（%）。0 にすると必ず狙う

function pick_target(obs)
  local best = nil
  for i = 1, #obs.candidates do
    local c = obs.candidates[i]
    if best == nil or c.dist < best.dist then
      best = c
    end
  end
  if best == nil then return nil end      -- 候補がいない
  if random(100) <= MISS then return nil end   -- 見逃す
  return best.id
end
