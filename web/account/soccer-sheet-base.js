/* 指示書の登録ページ（soccer-sheet.js）の「基本の作戦」（作戦表 tactic とコメントつきスクリプト script）。tools/soccer/make-sheet-bases.py が docs の JSON と md から作る（手で直さない） */
window.SBO_SHEET_BASES = [
 {
  "group": "基本",
  "name": "押し継ぎ型",
  "desc": "ボールが隣なら動かず押し、取られたら別の側から押し直す。受け手は先回りで押し継ぎ、守りは自陣でボールの3マス後ろに付く",
  "lua": true,
  "tactic": {
   "roles": [
    "chaser",
    "relay",
    "keeper"
   ],
   "params": {
    "chaserX": 4,
    "chaserY": 65,
    "relayX": 6,
    "relayY": 64,
    "backX": 3,
    "backY": 66,
    "keeperX": 1,
    "keeperY": 65,
    "keeperAhead": -3,
    "keeperOff": 0,
    "keeperMax": 5,
    "keeperSlack": 1,
    "retreatAhead": -3,
    "retreatOff": 0,
    "retreatSlack": 1,
    "toCenterDir": 5,
    "toCenterOrder": 1
   },
   "rules": [
    {
     "name": "膠着で押し手を引く",
     "when": [
      {
       "type": "stalemate",
       "value": 1
      }
     ],
     "do": [
      {
       "act": "follow",
       "param": "retreat"
      },
      {
       "act": "hold"
      },
      {
       "act": "hold"
      }
     ]
    },
    {
     "name": "膠着で横へ逃がす",
     "when": [
      {
       "type": "stalemate",
       "value": 2
      }
     ],
     "do": [
      {
       "act": "sidePush"
      },
      {
       "act": "hold"
      },
      {
       "act": "hold"
      }
     ]
    },
    {
     "name": "押しが失敗したら中央側から",
     "when": [
      {
       "type": "myPushFailed"
      }
     ],
     "do": [
      {
       "act": "approachPush",
       "param": "toCenter"
      },
      {
       "act": "pushAround"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    },
    {
     "name": "前のボールをその場で押す",
     "when": [
      {
       "type": "ballNear",
       "value": 5
      }
     ],
     "do": [
      {
       "act": "approachPush"
      },
      {
       "act": "approachPush"
      },
      {
       "act": "approachPush"
      }
     ]
    },
    {
     "name": "隣のボールを中央側へ押す",
     "when": [
      {
       "type": "ballNear"
      }
     ],
     "do": [
      {
       "act": "approachPush",
       "param": "toCenter"
      },
      {
       "act": "pushAround"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    },
    {
     "name": "敵が押している自陣",
     "when": [
      {
       "type": "pusherEnemy"
      },
      {
       "type": "ballOwn"
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "waitReturn",
       "param": "back"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    },
    {
     "name": "敵が押している",
     "when": [
      {
       "type": "pusherEnemy"
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "pushAround"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    },
    {
     "name": "敵陣の壁際で押し継ぎ",
     "when": [
      {
       "type": "ballEnemy"
      },
      {
       "type": "ballWall",
       "value": 1
      },
      {
       "type": "pusherOwn"
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "receive"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    },
    {
     "name": "受け手が近い",
     "when": [
      {
       "type": "nearest",
       "role": "relay"
      },
      {
       "type": "ballEnemy"
      }
     ],
     "do": [
      {
       "act": "tap"
      },
      {
       "act": "pushAround"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    },
    {
     "name": "通常",
     "when": [],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "receive"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    }
   ]
  },
  "script": "# ===== 押し継ぎ型（組み込みの既定 番号 1） =====\n\n# 選手 1・2・3 の順の役割名（追い手・受け手・守り）\n役割 chaser relay keeper\n\n# ---- 持ち場（名前つきの立ち位置） ----\n# back：受け手が戻り球を待つ位置（自陣ゴールから 3 マス、行 66）\n持ち場 back 距離 3 行 66\n# chaser：追い手の定位置（ゴールから 4 マス、行 65）\n持ち場 chaser 距離 4 行 65\n# keeper：守りがボールに付いていく設定（先 -3 ＝ボールの 3 マス後ろ、横ずれ 0 ＝同じ行、上限 5 ＝前へ出るのは 5 マスまで、余裕 1 ＝1 マスのずれなら動かない）\n持ち場 keeper 距離 1 行 65 先 -3 横ずれ 0 上限 5 余裕 1\n# relay：受け手の定位置（ゴールから 6 マス、行 64）\n持ち場 relay 距離 6 行 64\n# toCenter：隣へ寄って押す時の向き（中央の行の方へ押す。ボールの外側の隣から、横を先に歩いて寄る）\n持ち場 toCenter 押す向き 中央側 歩く順 1\n# retreat：膠着で引く側の追い手が下がる位置（先 -3 ＝ボールの 3 マス後ろ、横ずれ 0 ＝同じ行、余裕 1 ＝1 マスのずれなら動かない）\n持ち場 retreat 先 -3 横ずれ 0 余裕 1\n\n# ---- ルール（上から順に見て、最初に当てはまった 1 つだけを使う） ----\n\n# 膠着していて、自分が押し手を引く側の時\nルール 膠着で押し手を引く\n  もし 膠着 引く側 なら  # 条件：膠着中で、自チームが引く側\n    chaser は ボールに付いていく retreat  # 追い手は待つのでなく、実際にボールの 3 マス後ろへ下がる（前に立ったままだと相手が押せない）\n    relay は 持ち場に残る  # 受け手は定位置 relay へ戻って残る\n    keeper は 持ち場に残る  # 守りは定位置 keeper へ戻って残る\n\n# 膠着していて、自分が横へ逃がす側の時\nルール 膠着で横へ逃がす\n  もし 膠着 逃がす側 なら  # 条件：膠着中で、自チームが逃がす側\n    chaser は 横へ逃がす  # 追い手がボールを横へ 1 つ押して、詰まりを外す\n    relay は 持ち場に残る  # 受け手は定位置に残る\n    keeper は 持ち場に残る  # 守りは定位置に残る\n\n# 自分の押しが押し返された時（ボールが押した先へ行かなかった時）\nルール 押しが失敗したら中央側から\n  もし 自分の押しが失敗 なら  # 条件：自分の最後の押しが 800 ミリ秒以内に押し返された（選手ごとに見る）\n    chaser は 隣へ寄って押す toCenter  # 追い手はボールの外側の隣へ寄り直し、中央の行の方へ押す\n    relay は 回り込んで押す  # 受け手は回り込んで押し直す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n\n# ボールが自分の前の隣にある時（誰でも）\nルール 前のボールをその場で押す\n  もし ボールが自分の隣 前 なら  # 条件：ボールが自分の前（攻める向き）の隣のマスにある（選手ごとに見る）\n    chaser は 隣へ寄って押す  # 追い手は動かずにその場で前へ押す\n    relay は 隣へ寄って押す  # 受け手もその場で押す（近い者が割り込める）\n    keeper は 隣へ寄って押す  # 守りもその場で押す\n\n# ボールが自分の上下・後ろの隣にある時\nルール 隣のボールを中央側へ押す\n  もし ボールが自分の隣 なら  # 条件：ボールが自分の隣（上下・後ろ）にある（選手ごとに見る）\n    chaser は 隣へ寄って押す toCenter  # 追い手は、押せるならその場で押し、そうでなければ外側の隣へ寄って、中央の行の方へ押す\n    relay は 回り込んで押す  # 受け手は今まで通り回り込んで押す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n\n# 敵に押されて、ボールが自陣に入っている時\nルール 敵が押している自陣\n  もし 押したのは敵 かつ ボールが自陣 なら  # 条件：ボールを押したのは敵で、ボールは自陣側\n    chaser は 回り込んで押す  # 追い手はボールの手前へ回り込んで押し返す\n    relay は 戻り球を待つ back  # 受け手は back で待ち、ボールが戻ってきたら押す\n    keeper は ボールに付いていく keeper  # 守りはボールの 3 マス後ろに付いていく\n\n# 敵がボールを押した時（ボールがどこにあっても。自陣の外ならこのルールになる）\nルール 敵が押している\n  もし 押したのは敵 なら  # 条件：ボールを押したのは敵（ボールの位置は問わない）\n    chaser は 回り込んで押す  # 追い手はボールの手前（敵ゴールと反対側の隣マス）へ回り込んで押し返す\n    relay は 回り込んで押す  # 受け手も同じマスへ回り込み、ボールの進路の手前から逆向きに押し返す\n    keeper は ボールに付いていく keeper  # 守りは自陣でボールの後ろに付いたまま\n\n# 敵陣の壁際で、味方が押したボールを押し継ぐ時\nルール 敵陣の壁際で押し継ぎ\n  もし ボールが敵陣 かつ ボールが壁際 1マス以内 かつ 押したのは味方 なら  # 条件：敵陣で、壁から 1 マス以内で、押したのは味方\n    chaser は 回り込んで押す  # 追い手は回り込んで押す\n    relay は 先回り  # 受け手は押す先の脇へ先回りして待つ\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n\n# 受け手のほうがボールに近い時（受け手に押させる）\nルール 受け手が近い\n  もし ボールに一番近いのは relay かつ ボールが敵陣 なら  # 条件：味方で一番近いのが受け手で、ボールは敵陣\n    chaser は ちょん押し  # 追い手は隣のボールを 1 回だけ押して終わる\n    relay は 回り込んで押す  # 受け手が回り込んで押す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n\n# どれにも当てはまらない時（いつもの動き）\nルール 通常\n  いつでも  # 条件なし（いつでも当てはまる）\n    chaser は 回り込んで押す  # 追い手は回り込んで押す\n    relay は 先回り  # 受け手は押す先の脇へ先回りする\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n"
 },
 {
  "group": "基本",
  "name": "守り重視型",
  "desc": "ボールが隣なら動かず押し、取られたら別の側から押し直す。守りは自陣でボールの4マス後ろ・1行上、中央の人は2マス後ろ・1行下に付く",
  "lua": true,
  "tactic": {
   "roles": [
    "chaser",
    "keeper",
    "mid"
   ],
   "params": {
    "chaserX": 4,
    "chaserY": 65,
    "keeperX": 1,
    "keeperY": 64,
    "midX": 4,
    "midY": 66,
    "waitX": 5,
    "waitY": 65,
    "keeperAhead": -4,
    "keeperOff": -1,
    "keeperMax": 4,
    "keeperSlack": 1,
    "midAhead": -2,
    "midOff": 1,
    "midSlack": 1,
    "farX": 5,
    "farY": 66,
    "retreatAhead": -3,
    "retreatOff": 0,
    "retreatSlack": 1,
    "sideX": 3,
    "sideY": 64,
    "toCenterDir": 5,
    "toCenterOrder": 1
   },
   "rules": [
    {
     "name": "膠着で押し手を引く",
     "when": [
      {
       "type": "stalemate",
       "value": 1
      }
     ],
     "do": [
      {
       "act": "follow",
       "param": "retreat"
      },
      {
       "act": "stand",
       "param": "side"
      },
      {
       "act": "follow",
       "param": "mid"
      }
     ]
    },
    {
     "name": "膠着で横へ逃がす",
     "when": [
      {
       "type": "stalemate",
       "value": 2
      }
     ],
     "do": [
      {
       "act": "sidePush"
      },
      {
       "act": "stand",
       "param": "side"
      },
      {
       "act": "stand",
       "param": "far"
      }
     ]
    },
    {
     "name": "負けていて残りわずか",
     "when": [
      {
       "type": "remainLe",
       "value": 60
      },
      {
       "type": "diffLe",
       "value": -1
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "hold"
      },
      {
       "act": "pushAround"
      }
     ]
    },
    {
     "name": "壁際で戻り球",
     "when": [
      {
       "type": "ballWall"
      },
      {
       "type": "pusherEnemy"
      }
     ],
     "do": [
      {
       "act": "waitReturn",
       "param": "wait"
      },
      {
       "act": "follow",
       "param": "keeper"
      },
      {
       "act": "follow",
       "param": "mid"
      }
     ]
    },
    {
     "name": "押しが失敗したら中央側から",
     "when": [
      {
       "type": "myPushFailed"
      }
     ],
     "do": [
      {
       "act": "approachPush",
       "param": "toCenter"
      },
      {
       "act": "follow",
       "param": "keeper"
      },
      {
       "act": "follow",
       "param": "mid"
      }
     ]
    },
    {
     "name": "前のボールをその場で押す",
     "when": [
      {
       "type": "ballNear",
       "value": 5
      }
     ],
     "do": [
      {
       "act": "approachPush"
      },
      {
       "act": "approachPush"
      },
      {
       "act": "follow",
       "param": "mid"
      }
     ]
    },
    {
     "name": "自陣のボールをその場で押す",
     "when": [
      {
       "type": "ballNear"
      },
      {
       "type": "ballOwn"
      }
     ],
     "do": [
      {
       "act": "approachPush"
      },
      {
       "act": "follow",
       "param": "keeper"
      },
      {
       "act": "follow",
       "param": "mid"
      }
     ]
    },
    {
     "name": "隣のボールを中央側へ押す",
     "when": [
      {
       "type": "ballNear"
      }
     ],
     "do": [
      {
       "act": "approachPush",
       "param": "toCenter"
      },
      {
       "act": "follow",
       "param": "keeper"
      },
      {
       "act": "follow",
       "param": "mid"
      }
     ]
    },
    {
     "name": "敵に押されている自陣",
     "when": [
      {
       "type": "ballOwn"
      },
      {
       "type": "pusherEnemy"
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "follow",
       "param": "keeper"
      },
      {
       "act": "follow",
       "param": "mid"
      }
     ]
    },
    {
     "name": "敵に押されている",
     "when": [
      {
       "type": "pusherEnemy"
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "follow",
       "param": "keeper"
      },
      {
       "act": "pushAround"
      }
     ]
    },
    {
     "name": "中央",
     "when": [
      {
       "type": "ballCenter",
       "value": 1
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "follow",
       "param": "keeper"
      },
      {
       "act": "tap"
      }
     ]
    },
    {
     "name": "通常",
     "when": [],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "follow",
       "param": "keeper"
      },
      {
       "act": "follow",
       "param": "mid"
      }
     ]
    }
   ]
  },
  "script": "# ===== 守り重視型（組み込みの既定 番号 2） =====\n\n# 選手 1・2・3 の順の役割名（追い手・守り・中央の人）\n役割 chaser keeper mid\n\n# ---- 持ち場（名前つきの立ち位置） ----\n# chaser：追い手の定位置（ゴールから 4 マス、行 65）\n持ち場 chaser 距離 4 行 65\n# keeper：守り（ボールの 4 マス後ろ・1 行上に付く。前へ出るのは 4 マスまで。1 マスのずれなら動かない）\n持ち場 keeper 距離 1 行 64 先 -4 横ずれ -1 上限 4 余裕 1\n# mid：中央の人（ボールの 2 マス後ろ・1 行下に付く。上限なし。1 マスのずれなら動かない）\n持ち場 mid 距離 4 行 66 先 -2 横ずれ 1 余裕 1\n# wait：追い手が戻り球を待つ位置（ゴールから 5 マス、行 65）\n持ち場 wait 距離 5 行 65\n# toCenter：隣へ寄って押す時の向き（中央の行の方へ押す。ボールの外側の隣から、横を先に歩いて寄る）\n持ち場 toCenter 押す向き 中央側 歩く順 1\n# retreat：膠着で引く側の追い手が下がる位置（先 -3 ＝ボールの 3 マス後ろ、横ずれ 0 ＝同じ行、余裕 1 ＝1 マスのずれなら動かない）\n持ち場 retreat 先 -3 横ずれ 0 余裕 1\n# side：膠着の時に守りが寄る位置（ゴールから 3 マス、行 64。ゴール前の脇）\n持ち場 side 距離 3 行 64\n# far：膠着で逃がす側の時に中央の人が寄る位置（ゴールから 5 マス、行 66。自陣の奥）\n持ち場 far 距離 5 行 66\n\n# ---- ルール（上から順に見て、最初に当てはまった 1 つだけを使う） ----\n\n# 膠着していて、自分が押し手を引く側の時\nルール 膠着で押し手を引く\n  もし 膠着 引く側 なら  # 条件：膠着中で、自チームが引く側\n    chaser は ボールに付いていく retreat  # 追い手は待つのでなく、実際にボールの 3 マス後ろへ下がる\n    keeper は 立つ side  # 守りはゴール前の脇（side）へ寄る\n    mid は ボールに付いていく mid  # 中央の人はボールに付いていく\n\n# 膠着していて、自分が横へ逃がす側の時\nルール 膠着で横へ逃がす\n  もし 膠着 逃がす側 なら  # 条件：膠着中で、自チームが逃がす側\n    chaser は 横へ逃がす  # 追い手がボールを横へ 1 つ押して、詰まりを外す\n    keeper は 立つ side  # 守りは追い手の通り道をあけて、ゴール前の脇（side）に立つ\n    mid は 立つ far  # 中央の人も通り道をあけて、自陣の奥（far）に立つ\n\n# 負けていて残りわずかの時（追い込み）\nルール 負けていて残りわずか\n  もし 残り 60秒以下 かつ 点差 -1点以下 なら  # 条件：残り 60 秒以下で、1 点以上負けている\n    chaser は 回り込んで押す  # 追い手は回り込んで押す\n    keeper は 持ち場に残る  # 守りだけは定位置に残る（取られた時の最後の守り）\n    mid は 回り込んで押す  # 中央の人も押しに行く\n\n# 壁際で、敵が押したボールが戻ってきそうな時\nルール 壁際で戻り球\n  もし ボールが壁際 かつ 押したのは敵 なら  # 条件：ボールが壁際で、押したのは敵\n    chaser は 戻り球を待つ wait  # 追い手は wait で待ち、ボールが戻ってきたら押す\n    keeper は ボールに付いていく keeper  # 守りはボールの 4 マス後ろに付いていく\n    mid は ボールに付いていく mid  # 中央の人はボールの 2 マス後ろ・1 行下に付いていく\n\n# 自分の押しが押し返された時（ボールが押した先へ行かなかった時）\nルール 押しが失敗したら中央側から\n  もし 自分の押しが失敗 なら  # 条件：自分の最後の押しが 800 ミリ秒以内に押し返された（選手ごとに見る）\n    chaser は 隣へ寄って押す toCenter  # 追い手はボールの外側の隣へ寄り直し、中央の行の方へ押す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n    mid は ボールに付いていく mid  # 中央の人はボールに付いていく\n\n# ボールが自分の前の隣にある時\nルール 前のボールをその場で押す\n  もし ボールが自分の隣 前 なら  # 条件：ボールが自分の前（攻める向き）の隣のマスにある（選手ごとに見る）\n    chaser は 隣へ寄って押す  # 追い手は動かずにその場で前へ押す\n    keeper は 隣へ寄って押す  # 守りもその場で押す\n    mid は ボールに付いていく mid  # 中央の人は押さずに付いていく（押す人が増えて行き来するのを避ける）\n\n# 自陣で、ボールが自分の隣にある時\nルール 自陣のボールをその場で押す\n  もし ボールが自分の隣 かつ ボールが自陣 なら  # 条件：ボールが自分の隣にあり、ボールは自陣側（選手ごとに見る）\n    chaser は 隣へ寄って押す  # 追い手は押せるならその場で押す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n    mid は ボールに付いていく mid  # 中央の人はボールに付いていく\n\n# ボールが自分の上下・後ろの隣にある時\nルール 隣のボールを中央側へ押す\n  もし ボールが自分の隣 なら  # 条件：ボールが自分の隣（上下・後ろ）にある（選手ごとに見る）\n    chaser は 隣へ寄って押す toCenter  # 追い手は、押せるならその場で押し、そうでなければ外側の隣へ寄って、中央の行の方へ押す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n    mid は ボールに付いていく mid  # 中央の人はボールに付いていく\n\n# 敵に押されて、ボールが自陣に入っている時\nルール 敵に押されている自陣\n  もし ボールが自陣 かつ 押したのは敵 なら  # 条件：ボールは自陣側で、押したのは敵\n    chaser は 回り込んで押す  # 追い手は回り込んで押し返す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n    mid は ボールに付いていく mid  # 中央の人もボールに付いていく\n\n# 敵がボールを押した時（ボールがどこにあっても。自陣の外ならこのルールになる）\nルール 敵に押されている\n  もし 押したのは敵 なら  # 条件：ボールを押したのは敵（ボールの位置は問わない）\n    chaser は 回り込んで押す  # 追い手はボールの手前へ回り込んで押し返す\n    keeper は ボールに付いていく keeper  # 守りは自陣でボールの後ろに付いたまま\n    mid は 回り込んで押す  # 中央の人も回り込み、ボールの進路の手前から逆向きに押し返す\n\n# ボールが中央の列（またはその 1 マス以内）にある時\nルール 中央\n  もし ボールが中央 1マス以内 なら  # 条件：ボールが中央の列から 1 マス以内\n    chaser は 回り込んで押す  # 追い手は回り込んで押す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n    mid は ちょん押し  # 中央の人は隣のボールを 1 回だけ押す\n\n# どれにも当てはまらない時（いつもの動き）\nルール 通常\n  いつでも  # 条件なし（いつでも当てはまる）\n    chaser は 回り込んで押す  # 追い手は回り込んで押す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n    mid は ボールに付いていく mid  # 中央の人もボールに付いていく\n"
 },
 {
  "group": "サンプル",
  "name": "押し継ぎ型・先読み",
  "desc": "押し継ぎの改良版。壁際で受け手が中央へ折り返し、押しが失敗したら守備へ切り替える",
  "lua": false,
  "tactic": {
   "roles": [
    "chaser",
    "relay",
    "keeper"
   ],
   "params": {
    "chaserGX": 6,
    "chaserGY": 3,
    "relayGX": 8,
    "relayGY": 2,
    "backGX": 5,
    "backGY": 4,
    "keeperGX": 3,
    "keeperGY": 3,
    "guardAGX": 5,
    "guardAGY": 2,
    "guardAFace": 2,
    "guardBGX": 5,
    "guardBGY": 4,
    "guardBFace": 2,
    "relayWaitGX": 7,
    "relayWaitGY": 2,
    "relayWaitFace": 2,
    "liftDir": 5,
    "followGX": 9,
    "followGY": 3,
    "followFace": 2,
    "keeperAhead": -3,
    "keeperOff": 0
   },
   "rules": [
    {
     "name": "膠着で押し手を引く",
     "when": [
      {
       "type": "stalemate",
       "value": 1
      }
     ],
     "do": [
      {
       "act": "wait"
      },
      {
       "act": "hold"
      },
      {
       "act": "hold"
      }
     ]
    },
    {
     "name": "膠着で横へ逃がす",
     "when": [
      {
       "type": "stalemate",
       "value": 2
      }
     ],
     "do": [
      {
       "act": "sidePush"
      },
      {
       "act": "hold"
      },
      {
       "act": "hold"
      }
     ]
    },
    {
     "name": "押しが失敗したら守備",
     "when": [
      {
       "type": "pushFailed",
       "value": 4
      }
     ],
     "do": [
      {
       "act": "stand",
       "param": "guardA"
      },
      {
       "act": "stand",
       "param": "guardB"
      },
      {
       "act": "hold"
      }
     ]
    },
    {
     "name": "敵が押している自陣",
     "when": [
      {
       "type": "pusherEnemy"
      },
      {
       "type": "ballOwn"
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "waitReturn",
       "param": "back"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    },
    {
     "name": "敵陣の壁際で押し継ぎ",
     "when": [
      {
       "type": "ballEnemy"
      },
      {
       "type": "ballWall",
       "value": 1
      },
      {
       "type": "pusherOwn"
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "receive"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    },
    {
     "name": "受け手が近ければ中央へ折り返す",
     "when": [
      {
       "type": "nearest",
       "role": "relay"
      },
      {
       "type": "ballEnemy"
      }
     ],
     "do": [
      {
       "act": "stand",
       "param": "follow"
      },
      {
       "act": "pushDir",
       "param": "lift"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    },
    {
     "name": "通常",
     "when": [],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "waitAt",
       "param": "relayWait"
      },
      {
       "act": "follow",
       "param": "keeper"
      }
     ]
    }
   ]
  },
  "script": "# ===== 押し継ぎ型・先読み（サンプル 番号 3） =====\n\n# 選手 1・2・3 の順の役割名（追い手・受け手・守り）\n役割 chaser relay keeper\n\n# ---- 持ち場（GX：自陣ゴール基準の列、GY：ゴール行の中央を 3 とした行） ----\n# back：受け手が戻り球を待つ位置（ゴール前 3 マス、GY 4 ＝ゴール行の中央の 1 行下）\n持ち場 back GX 5 GY 4\n# chaser：追い手の定位置\n持ち場 chaser GX 6 GY 3\n# follow：折り返しの時に追い手が立つ位置（敵ゴール方向を向く）\n持ち場 follow GX 9 GY 3 向き ゴール方向\n# guardA：守備へ切り替えた時に追い手が立つ位置（上側。敵ゴール方向を向く）\n持ち場 guardA GX 5 GY 2 向き ゴール方向\n# guardB：守備へ切り替えた時に受け手が立つ位置（下側。敵ゴール方向を向く）\n持ち場 guardB GX 5 GY 4 向き ゴール方向\n# keeper：守りがボールに付いていく設定（先 -3 ＝ボールの 3 マス後ろ、横ずれ 0 ＝同じ行）\n持ち場 keeper GX 3 GY 3 先 -3 横ずれ 0\n# lift：押す向き（中央の行の方）だけを決めた持ち場\n持ち場 lift 押す向き 中央側\n# relay：受け手の定位置\n持ち場 relay GX 8 GY 2\n# relayWait：受け手が待ち構える位置（敵ゴール方向を向く）\n持ち場 relayWait GX 7 GY 2 向き ゴール方向\n\n# ---- ルール（上から順に見て、最初に当てはまった 1 つだけを使う） ----\n\n# 膠着していて、自分が押し手を引く側の時\nルール 膠着で押し手を引く\n  もし 膠着 引く側 なら  # 条件：膠着中で、自チームが引く側\n    chaser は 待つ  # 追い手は動かず待つ\n    relay は 持ち場に残る  # 受け手は定位置 relay へ戻って残る\n    keeper は 持ち場に残る  # 守りは定位置 keeper へ戻って残る\n\n# 膠着していて、自分が横へ逃がす側の時\nルール 膠着で横へ逃がす\n  もし 膠着 逃がす側 なら  # 条件：膠着中で、自チームが逃がす側\n    chaser は 横へ逃がす  # 追い手がボールを横へ 1 つ押して、詰まりを外す\n    relay は 持ち場に残る  # 受け手は定位置に残る\n    keeper は 持ち場に残る  # 守りは定位置に残る\n\n# 押しが 4 秒以上うまくいかない時（守備へ切り替える）\nルール 押しが失敗したら守備\n  もし 押しが失敗 4秒以上 なら  # 条件：ボールが 4 秒以上動いていない\n    chaser は 立つ guardA  # 追い手は guardA へ歩いて、向きを合わせて待つ\n    relay は 立つ guardB  # 受け手は guardB へ歩いて、向きを合わせて待つ\n    keeper は 持ち場に残る  # 守りは定位置に残る\n\n# 敵に押されて、ボールが自陣に入っている時\nルール 敵が押している自陣\n  もし 押したのは敵 かつ ボールが自陣 なら  # 条件：ボールを押したのは敵で、ボールは自陣側\n    chaser は 回り込んで押す  # 追い手は回り込んで押し返す\n    relay は 戻り球を待つ back  # 受け手は back で待ち、ボールが戻ってきたら押す\n    keeper は ボールに付いていく keeper  # 守りはボールの 3 マス後ろに付いていく\n\n# 敵陣の壁際で、味方が押したボールを押し継ぐ時\nルール 敵陣の壁際で押し継ぎ\n  もし ボールが敵陣 かつ ボールが壁際 1マス以内 かつ 押したのは味方 なら  # 条件：敵陣で、壁から 1 マス以内で、押したのは味方\n    chaser は 回り込んで押す  # 追い手は回り込んで押す\n    relay は 先回り  # 受け手は押す先の脇へ先回りして待つ\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n\n# 受け手のほうがボールに近い時（中央へ折り返す）\nルール 受け手が近ければ中央へ折り返す\n  もし ボールに一番近いのは relay かつ ボールが敵陣 なら  # 条件：味方で一番近いのが受け手で、ボールは敵陣\n    chaser は 立つ follow  # 追い手は follow へ歩いて、向きを合わせて待つ\n    relay は 向きを決めて押す lift  # 受け手は、ボールを中央の行の方へ押せる位置へ回り込んで押す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n\n# どれにも当てはまらない時（いつもの動き）\nルール 通常\n  いつでも  # 条件なし（いつでも当てはまる）\n    chaser は 回り込んで押す  # 追い手は回り込んで押す\n    relay は 先読みして待つ relayWait  # 受け手は relayWait で待ち、隣にボールが来たら押す\n    keeper は ボールに付いていく keeper  # 守りはボールの後ろに付いていく\n"
 },
 {
  "group": "サンプル",
  "name": "ニダディフェンス",
  "desc": "壁際役が壁へ逃がし、ゴール側に残る役が待ち、反対側の役が折り返しを切る",
  "lua": false,
  "tactic": {
   "roles": [
    "wall",
    "goalside",
    "cutter"
   ],
   "params": {
    "wallGX": 6,
    "wallGY": 3,
    "goalsideGX": 3,
    "goalsideGY": 3,
    "goalsideFace": 2,
    "cutterGX": 6,
    "cutterGY": 4,
    "frontGX": 3,
    "frontGY": 3,
    "goalsideWaitGX": 4,
    "goalsideWaitGY": 3,
    "goalsideWaitDir": 2,
    "pushOutDir": 5,
    "slotGX": 4,
    "slotGY": 3,
    "readyGX": 5,
    "readyGY": 3,
    "readyFace": 2
   },
   "rules": [
    {
     "name": "膠着で押し手を引く",
     "when": [
      {
       "type": "stalemate",
       "value": 1
      }
     ],
     "do": [
      {
       "act": "wait"
      },
      {
       "act": "hold"
      },
      {
       "act": "hold"
      }
     ]
    },
    {
     "name": "膠着で横へ逃がす",
     "when": [
      {
       "type": "stalemate",
       "value": 2
      }
     ],
     "do": [
      {
       "act": "sidePush"
      },
      {
       "act": "hold"
      },
      {
       "act": "hold"
      }
     ]
    },
    {
     "name": "押しが失敗したら壁際役が中央へ上げる",
     "when": [
      {
       "type": "pushFailed",
       "value": 4
      },
      {
       "type": "ballOwn"
      },
      {
       "type": "ballWall",
       "value": 1
      }
     ],
     "do": [
      {
       "act": "pushDir",
       "param": "pushOut"
      },
      {
       "act": "stand",
       "param": "goalside"
      },
      {
       "act": "cutBack"
      }
     ]
    },
    {
     "name": "ゴール前に相手が来たら待ち構える",
     "when": [
      {
       "type": "ballOwn"
      },
      {
       "type": "enemyAt",
       "param": "slot",
       "value": 1
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "waitAt",
       "param": "goalsideWait"
      },
      {
       "act": "cutBack"
      }
     ]
    },
    {
     "name": "自陣の壁際は壁際役が中央へ上げる",
     "when": [
      {
       "type": "ballOwn"
      },
      {
       "type": "ballWall",
       "value": 1
      }
     ],
     "do": [
      {
       "act": "pushDir",
       "param": "pushOut"
      },
      {
       "act": "stand",
       "param": "goalside"
      },
      {
       "act": "cutBack"
      }
     ]
    },
    {
     "name": "敵に押されている自陣",
     "when": [
      {
       "type": "ballOwn"
      },
      {
       "type": "pusherEnemy"
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "waitAt",
       "param": "goalsideWait"
      },
      {
       "act": "cutBack"
      }
     ]
    },
    {
     "name": "ボールがゴール前なら残る役が出る",
     "when": [
      {
       "type": "ballAt",
       "param": "front",
       "value": 1
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "pushAround"
      },
      {
       "act": "cutBack"
      }
     ]
    },
    {
     "name": "敵陣では壁際役と反対側の役で押す",
     "when": [
      {
       "type": "ballEnemy"
      }
     ],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "stand",
       "param": "ready"
      },
      {
       "act": "pushAround"
      }
     ]
    },
    {
     "name": "通常",
     "when": [],
     "do": [
      {
       "act": "pushAround"
      },
      {
       "act": "stand",
       "param": "goalside"
      },
      {
       "act": "hold",
       "param": "cutter"
      }
     ]
    }
   ]
  },
  "script": "# ===== ニダディフェンス（サンプル 番号 4） =====\n\n# 選手 1・2・3 の順の役割名（壁際役・ゴール側に残る役・折り返しを切る役）\n役割 wall goalside cutter\n\n# ---- 持ち場（GX：自陣ゴール基準の列、GY：ゴール行の中央を 3 とした行） ----\n# cutter：折り返しを切る役の定位置\n持ち場 cutter GX 6 GY 4\n# front：ゴール前 1 マスのマス（ボールがここに来たかを調べるのに使う）\n持ち場 front GX 3 GY 3\n# goalside：ゴール側に残る役の定位置（ゴール前。敵ゴール方向を向く）\n持ち場 goalside GX 3 GY 3 向き ゴール方向\n# goalsideWait：ゴール側に残る役が先読みして待つマス（押す向きは敵ゴール方向）\n持ち場 goalsideWait GX 4 GY 3 押す向き ゴール方向\n# pushOut：壁際役が押す向き（中央の行の方）だけを決めた持ち場\n持ち場 pushOut 押す向き 中央側\n# ready：敵陣にいる時にゴール側に残る役が控える位置（敵ゴール方向を向く）\n持ち場 ready GX 5 GY 3 向き ゴール方向\n# slot：敵が来たかを調べるマス（ゴール前 2 マス）\n持ち場 slot GX 4 GY 3\n# wall：壁際役の定位置\n持ち場 wall GX 6 GY 3\n\n# ---- ルール（上から順に見て、最初に当てはまった 1 つだけを使う） ----\n\n# 膠着していて、自分が押し手を引く側の時\nルール 膠着で押し手を引く\n  もし 膠着 引く側 なら  # 条件：膠着中で、自チームが引く側\n    wall は 待つ  # 壁際役は動かず待つ\n    goalside は 持ち場に残る  # ゴール側に残る役は定位置 goalside へ戻って残る\n    cutter は 持ち場に残る  # 折り返しを切る役は定位置 cutter へ戻って残る\n\n# 膠着していて、自分が横へ逃がす側の時\nルール 膠着で横へ逃がす\n  もし 膠着 逃がす側 なら  # 条件：膠着中で、自チームが逃がす側\n    wall は 横へ逃がす  # 壁際役がボールを横へ 1 つ押して、詰まりを外す\n    goalside は 持ち場に残る  # ゴール側に残る役は定位置に残る\n    cutter は 持ち場に残る  # 折り返しを切る役は定位置に残る\n\n# 自陣の壁際でボールが 4 秒以上動かない時（壁際役が中央へ押し上げる）\nルール 押しが失敗したら壁際役が中央へ上げる\n  もし 押しが失敗 4秒以上 かつ ボールが自陣 かつ ボールが壁際 1マス以内 なら  # 条件：4 秒以上動かず、自陣で、壁から 1 マス以内\n    wall は 向きを決めて押す pushOut  # 壁際役は、中央の行の方へ押せる位置へ回り込んで押す\n    goalside は 立つ goalside  # ゴール側に残る役はゴール前に立つ\n    cutter は 折り返しを切る  # 折り返しを切る役は、ボールの行と反対側の列に入る\n\n# 自陣のゴール前に敵が来た時（待ち構える）\nルール ゴール前に相手が来たら待ち構える\n  もし ボールが自陣 かつ 敵が slot から1マス以内にいる なら  # 条件：ボールは自陣側で、敵が slot から 1 マス以内にいる\n    wall は 回り込んで押す  # 壁際役は回り込んで押す\n    goalside は 先読みして待つ goalsideWait  # ゴール側に残る役は goalsideWait で待ち、隣にボールが来たら押す\n    cutter は 折り返しを切る  # 折り返しを切る役は折り返しのコースを切る\n\n# 自陣の壁際にボールがある時（壁際役が中央へ押し上げる）\nルール 自陣の壁際は壁際役が中央へ上げる\n  もし ボールが自陣 かつ ボールが壁際 1マス以内 なら  # 条件：ボールは自陣側で、壁から 1 マス以内\n    wall は 向きを決めて押す pushOut  # 壁際役は、中央の行の方へ押せる位置へ回り込んで押す\n    goalside は 立つ goalside  # ゴール側に残る役はゴール前に立つ\n    cutter は 折り返しを切る  # 折り返しを切る役は折り返しのコースを切る\n\n# 敵に押されて、ボールが自陣に入っている時\nルール 敵に押されている自陣\n  もし ボールが自陣 かつ 押したのは敵 なら  # 条件：ボールは自陣側で、押したのは敵\n    wall は 回り込んで押す  # 壁際役は回り込んで押し返す\n    goalside は 先読みして待つ goalsideWait  # ゴール側に残る役は goalsideWait で待つ\n    cutter は 折り返しを切る  # 折り返しを切る役は折り返しのコースを切る\n\n# ボールがゴール前（front から 1 マス以内）に入った時\nルール ボールがゴール前なら残る役が出る\n  もし ボールが front から1マス以内にある なら  # 条件：ボールが front から 1 マス以内にある\n    wall は 回り込んで押す  # 壁際役は回り込んで押す\n    goalside は 回り込んで押す  # ゴール側に残る役も出て押す\n    cutter は 折り返しを切る  # 折り返しを切る役は折り返しのコースを切る\n\n# ボールが敵陣にある時（攻めに出る）\nルール 敵陣では壁際役と反対側の役で押す\n  もし ボールが敵陣 なら  # 条件：ボールが敵陣側\n    wall は 回り込んで押す  # 壁際役は回り込んで押す\n    goalside は 立つ ready  # ゴール側に残る役は ready の位置で控える\n    cutter は 回り込んで押す  # 折り返しを切る役も回り込んで押す\n\n# どれにも当てはまらない時（いつもの動き）\nルール 通常\n  いつでも  # 条件なし（いつでも当てはまる）\n    wall は 回り込んで押す  # 壁際役は回り込んで押す\n    goalside は 立つ goalside  # ゴール側に残る役はゴール前に立つ\n    cutter は 持ち場に残る cutter  # 折り返しを切る役は定位置 cutter に残る\n"
 }
];
