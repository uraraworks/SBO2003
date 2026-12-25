-- 今までの傭兵（C++ の既定を Lua で再現）
--   戦う相手は C++ の既定（いちばん近い敵）を採用し（merc_pick_enemy）、戦っている間はあきらめず（merc_giveup）、
--   持たせた回復の道具は C++ の既定（自分の HP が 4 割以下なら自分・となりの雇い主の HP が 3 割以下なら雇い主）で使う（merc_use_item）。
--   歩き（merc_follow・merc_approach）は C++ の StepToward を Lua で再現し（道さがし → 遠い軸 → もう一方の軸。
--   まっすぐ前がふさがった時の「横よけ」は game_random(2)＝本体の乱数を C++ と同じ場面で 1 回だけ引いて再現する）、
--   列には C++ の既定どおり入り直す（merc_rejoin）。
--   付けても付けなくても傭兵の動きは変わらない。
-- 使い方: npcScript に入れて、傭兵所の NPC（台詞が @m で始まる NPC）の dwNpcScriptID にその番号を入れる。
--   雇われた傭兵が、元の NPC の番号を引き継いで使う（docs/npc-brain.md の「傭兵（段階 3c）」）。
-- 注意: インデントは空白（タブは保存できない）。

function merc_pick_enemy(obs)
  if obs.defaultId < 0 then return NONE end
  return obs.defaultId            -- C++ の既定の結果（いちばん近い敵）
end

function merc_giveup(obs)
  return false                    -- あきらめない（3 秒殴れず近づけない時は C++ があきらめる）
end

function merc_use_item(obs)
  return obs.defaultTarget        -- SELF・OWNER・NONE のどれか（C++ の既定の結果）
end

-- 近づく 1 歩（C++ の StepToward と同じ決め方）。決められない時は nil
local function walk_step(obs)
  local d = path_dir()            -- 壁を回りこむ道があればそのとおりに歩く（進めない先が扉なら開ける）
  if d >= 0 and (obs.canStep[d] or obs.door[d]) then return d end
  if obs.mainDir >= 0 and obs.canStep[obs.mainDir] then return obs.mainDir end   -- 遠い方の軸を先に
  if obs.subDir >= 0 and obs.canStep[obs.subDir] then return obs.subDir end      -- だめならもう一方の軸
  if obs.subDir < 0 and obs.mainDir >= 0 then
    -- まっすぐ前がふさがっている時は横へよける（C++ と同じ：乱数を 1 回引き、通れない側ならその反対側）
    local side = (obs.mainDir >= 2) and DIR.UP or DIR.LEFT
    if game_random(2) == 1 then side = side + 1 end
    if obs.canStep[side] then return side end
    if obs.canStep[OPPOSITE[side]] then return OPPOSITE[side] end
  end
  return WAIT                     -- どこへも進めない（この回は歩かない。C++ と同じ）
end

function merc_follow(obs)
  return walk_step(obs)
end

function merc_approach(obs)
  return walk_step(obs)
end

function merc_rejoin(obs)
  return true                     -- 列のいちばん後ろのとなりまで来たら入り直す（既定）
end
