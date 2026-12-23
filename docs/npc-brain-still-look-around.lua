-- 動かない NPC が見回す
--   その場から動かず、上・右・下・左の順に向きを変えながら 2 秒ずつ見回す（face と wait を交互に返す）。
--   プレイヤーが目の前で向かい合っている間は、そちらを向いて 3 秒待つ（その間の wait は本体が延ばす）。
-- 使い方: npcScript に入れて、動かない（byNpcType=1）か通り抜け可の動かない（byNpcType=14）NPC の dwNpcScriptID にその番号を入れる（docs/npc-brain.md の「動かない・止まるかランダム」）。
-- 使える命令は face・wait・effect だけ（step を返すとその回は今までの動き＝何もしない、に戻る）。呼ばれる間隔は 0.5 秒。
-- 注意: インデントは空白（タブは保存できない）。

local LOOK = { DIR.UP, DIR.RIGHT, DIR.DOWN, DIR.LEFT }

function decide(obs)
  local m = obs.mem

  if obs.pc then
    local want = OPPOSITE[obs.pcDir]
    if obs.dir ~= want then return face(want) end
    return wait(3000)
  end

  if m.turned then
    m.turned = false
    return wait(2000)                      -- 向いたら 2 秒そのまま
  end
  m.i = (m.i or 0) % #LOOK + 1             -- 次に向く方向（1〜4 を回る）
  m.turned = true
  return face(LOOK[m.i])
end
