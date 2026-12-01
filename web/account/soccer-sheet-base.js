/* 指示書の登録ページ（soccer-sheet.js）の「基本の作戦」。tools/soccer/make-sheet-bases.py が docs の JSON から作る（手で直さない） */
window.SBO_SHEET_BASES = [
 {
  "group": "基本",
  "name": "押し継ぎ型",
  "desc": "追い手が押し、受け手がボールの先へ先回りして押し継ぎ、守りの1人は自陣でボールの3マス後ろに付いていく",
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
    "keeperSlack": 1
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
  }
 },
 {
  "group": "基本",
  "name": "守り重視型",
  "desc": "追い手が押し、守りは自陣でボールの4マス後ろ・1行上に付き、中央の人はボールの2マス後ろ・1行下に付く",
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
    "midSlack": 1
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
       "act": "cutBack"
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
  }
 },
 {
  "group": "サンプル",
  "name": "押し継ぎ型・先読み",
  "desc": "押し継ぎの改良版。壁際で受け手が中央へ折り返し、押しが失敗したら守備へ切り替える",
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
  }
 },
 {
  "group": "サンプル",
  "name": "ニダディフェンス",
  "desc": "壁際役が壁へ逃がし、ゴール側に残る役が待ち、反対側の役が折り返しを切る",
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
  }
 }
];
