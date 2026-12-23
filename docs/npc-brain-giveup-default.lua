-- 今までのあきらめ方（C++ の既定を Lua で再現）
--   追っている間、C++ の既定が諦める状態（見失い・離れすぎ・詰まり）なら諦め、そうでなければ続ける。
--   obs.reason は 'lost'（見失い）・'leash'（離れすぎ）・'stuck'（詰まり）のどれか、諦めない時は nil。
-- 使い方: npcScript に入れて、戦闘2（byNpcType=13）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「敵のフック（段階 2b）」）。
-- 注意: インデントは空白（タブは保存できない）。

function should_giveup(obs)
  return obs.reason ~= nil
end
