-- 今までの傭兵（C++ の既定を Lua で再現）
--   戦う相手は C++ の既定（いちばん近い敵）を採用し（merc_pick_enemy）、戦っている間はあきらめず（merc_giveup）、
--   持たせた回復の道具は C++ の既定（自分の HP が 4 割以下なら自分・となりの雇い主の HP が 3 割以下なら雇い主）で使う（merc_use_item）。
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
