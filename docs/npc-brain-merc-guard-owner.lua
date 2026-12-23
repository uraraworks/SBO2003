-- 雇い主を守る傭兵
--   戦う相手：雇い主を狙っている敵 → 自分を狙っている敵 → いちばん近い敵、の順に選ぶ（merc_pick_enemy）。
--   あきらめ：自分の HP が 3 割以下なのに敵の HP がまだ半分以上ある時は、その敵をあきらめて雇い主のそばへ戻る（merc_giveup。あきらめた敵は 6 秒は相手にしない）。
--   回復の道具：雇い主がとなりにいて HP が半分以下なら雇い主に、自分の HP が 4 割以下なら自分に使う。そうでなければ使わない（merc_use_item）。
-- 使い方: npcScript に入れて、傭兵所の NPC（台詞が @m で始まる NPC）の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「傭兵（段階 3c）」）。
-- 注意: インデントは空白（タブは保存できない）。

function merc_pick_enemy(obs)
  local best, bestScore = nil, 0
  for _, c in ipairs(obs.candidates) do
    local score = c.dist
    if c.targetsOwner then
      score = score - 100         -- 雇い主を狙っている敵を最優先
    elseif c.targetsMe then
      score = score - 50          -- 次に、自分を狙っている敵
    end
    if best == nil or score < bestScore then
      best, bestScore = c, score
    end
  end
  if best == nil then return NONE end
  return best.id
end

function merc_giveup(obs)
  return obs.hpPct <= 30 and obs.enemyHpPct >= 50
end

function merc_use_item(obs)
  if obs.ownerNear and obs.ownerHpPct <= 50 then return OWNER end
  if obs.hpPct <= 40 then return SELF end
  return NONE
end
