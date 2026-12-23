-- 今までの検索してついていく2（C++ の既定を Lua で再現）
--   探索で見つけた人は必ず目標にし（pick_target）、追っている間はあきらめない（should_giveup）。
--   目標がいなくなった（マップ・空間が違う・ログオフ・倒れた・探索範囲の外・隠れた）時は、スクリプトに聞かずに C++ が待機へ戻る。
-- 使い方: npcScript に入れて、検索してついていく2（byNpcType=23）の敵の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「検索してついていく2（23）の敵（段階 3b）」）。
-- 注意: インデントは空白（タブは保存できない）。

function pick_target(obs)
  return obs.candidates[1].id     -- 見つけた 1 人（候補はいつもこの人だけ）を目標にする。nil を返すと目標にしない
end

function should_giveup(obs)
  return false                    -- あきらめない（obs.reason はいつも nil）
end
