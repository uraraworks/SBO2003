-- 戦闘1の今までの戦い方（C++ の既定の結果をそのまま採用）
--   C++ は既定の判断（相手が倒れた/いなくなったら終了・近くから 15 秒離れたら終了・となりにいれば向く）を
--   最後まで済ませてから、その結果を obs.defaultAction（'continue'|'end'|'face'）・obs.defaultDir に入れて聞いてくる。
--   それをそのまま返す。
-- 使い方: npcScript に入れて、戦闘1（byNpcType=11）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック（段階 2e）」）。
-- 注意: インデントは空白（タブは保存できない）。

function battle_decide(obs)
  if obs.defaultAction == 'end' then return END end
  if obs.defaultAction == 'face' then return face(obs.defaultDir) end
  return CONTINUE
end
