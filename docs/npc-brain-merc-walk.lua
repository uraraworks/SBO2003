-- 傭兵の歩きの見本（merc_follow・merc_approach・merc_rejoin）
--   merc_follow  : 雇い主の列から外れている傭兵が、雇い主へ近づく 1 歩。8 マス以上離れたら早めに雇い主のとなりへ移る（WARP）。
--   merc_approach: 戦う敵へ近づく 1 歩。道さがし（path_dir）の向きに進める時はそれを使い、壁を先に回り込む。
--   merc_rejoin  : 列に入り直すか。雇い主が戦闘モードの間は列に入らず、すぐ戦える位置にいる。
-- 使い方: npcScript に入れて、傭兵所の NPC（台詞が @m で始まる NPC）の dwNpcScriptID にその番号を入れる。
--   雇われた傭兵が、元の NPC の番号を引き継いで使う（docs/npc-brain.md の「傭兵の歩き（段階 3d）」）。
-- 注意: インデントは空白（タブは保存できない）。

function merc_follow(obs)
  if obs.dist >= 8 then return WARP end
  return nil                        -- 今までの歩き方
end

function merc_approach(obs)
  local d = path_dir()              -- 道さがしの最初の 1 歩（道が無ければ -1）
  if d >= 0 and (obs.canStep[d] or obs.door[d]) then return d end
  return nil
end

function merc_rejoin(obs)
  if obs.ownerBattle then return false end
  return nil
end
