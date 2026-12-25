/* ========================================================================= */
/* ファイル名：	SboSvrNpcBrain.h											 */
/* 概要：		NPC（村人）の「動きの頭脳」スクリプト（Lua。定義ファイル）	 */
/* 作成日：		2026/12/22													 */
/* ========================================================================= */
/*
 * 段階 1（docs/npc-brain.md）。ランダム移動（CCharProcMOVERAND）の村人が、キャラの dwNpcScriptID で指す
 * スクリプト（NPCSCRIPTINFO）を持つ時、CCharProcMOVERAND::Proc は今までの C++ の動きの代わりに、
 * このスクリプトの decide(obs) に「次にやること」を決めさせる。スクリプトが返すのは意図（step・face・wait）だけで、
 * 実際の移動（1 歩の間隔・壁・行動範囲・イベントのマス・他のキャラとの重なり）はサーバーが今までと同じ決まりで適用する。
 *
 * 段階 3a：動かない(NPCTYPE_NOMOVE)・通り抜け可の動かない(NPCTYPE_NOBLOCK)・止まるかランダム(NPCTYPE_STOPRAND) も decide(obs) を使える。
 * 使える命令は種別ごとに決まっていて（NPCALLOW_*）、動かない 2 種は face・wait・effect、止まるかランダムは effect・wait だけ（村人は step・face・wait。effect は村人・戦闘では不正）。
 * 不正な命令は他の失敗と同じ扱い（その回だけ今までの C++ の動きへ退避）。追尾の敵(NPCTYPE_SEARCH)は戦闘 2 と同じ pick_target・should_giveup・pick_move を使う（C++ 側）。
 *
 * 段階 3b：検索してついていく2(NPCTYPE_SEARCH2。CCharProcSEARCH2)の敵は pick_target（探索で見つけた 1 人だけが候補。id＝目標にする・nil＝目標にしない）と
 * should_giveup（既定が「続ける」の間だけ 200ms おきに聞く。true＝あきらめて待機に戻る）を使える。探索・移動の本体は C++。使えない・失敗した時は今までと同じ（目標にする・続ける）。
 *
 * 段階 3c：傭兵（雇われた NPC。CCharProcMERCENARY）は、雇う元の NPC の dwNpcScriptID を引き継ぎ、専用のフック merc_pick_enemy（戦う相手選び）・
 * merc_giveup（戦っている相手をあきらめるか）・merc_use_item（持たせた回復の道具を誰に使うか）だけを使う（村人の decide は使わない）。
 * C++ は既定の判断を先に最後まで済ませ、その結果を obs.default… で渡して聞く（ゲームの乱数は使わない）。経路探索・扉・ワープ・列の管理は C++ のまま。
 *
 * 段階 2a：戦闘 2（CCharProcSEARCH）の敵も同じ dwNpcScriptID でスクリプトを持てる。敵のスクリプトの pick_target(obs) は、
 * サーバーが除外（見える・同じ空間・隠れていない等）を済ませた候補の中から、狙う相手の id か nil（狙わない）を返す。
 * 1 本のスクリプトに decide（村人用）と pick_target（敵用）の両方があってよい。必要なフックだけ定義すればよい。
 *
 * 段階 2e：戦闘 1（ランダム移動で、攻撃されると立ち止まって戦い、追いかけない敵）のスクリプトの battle_decide(obs) は、戦っている最中（CCharProcMOVERAND::ProcBattle が呼ばれる回）に 1 回、
 * 戦いを続けるか・終えるか・向きを変えるかを決める。END＝戦いを終える、CONTINUE＝続ける（向き変えなし）、face(向き)＝向きを変えて続ける、nil＝C++ の既定どおり。
 * C++ は既定の判断（相手が倒れた/いなくなったら終了・近くから 15 秒離れたら終了・となりにいれば向く）を先に最後まで計算し、obs.defaultAction・obs.defaultDir として渡す。追いかけない（step の選択肢は無い）。
 *
 * 段階 2d：敵のスクリプトの pick_magic(obs) は、敵が使う特技の枠を決める。枠番号 0〜15＝その枠を使う、NONE＝特技を使わず普通に殴る、nil＝C++ の既定どおり。
 * C++ は既定の選び方（くじ）を最後まで済ませてから、その結果を obs.defaultSlot として渡して聞く（乱数の消費順は変わらない）。
 *
 * 段階 2c：敵のスクリプトの pick_move(obs) は、相手を追う時の 1 歩の向きを決める。向き（DIR.*）＝その向きへ 1 歩試す（だめなら歩かない）、WAIT＝この回は歩かない、nil＝C++ の既定どおり。
 * 道さがしは関数 path_dir() を呼んだ時だけ行う（1 回の判断で最大 1 回）。
 *
 * 段階 2b：敵のスクリプトの should_giveup(obs) は、追っている間の「あきらめる」判断（見失い・離れすぎ・詰まり）を決める。
 * true＝あきらめる、false＝続ける、nil＝C++ の既定どおり。計時は C++ のままで、C++ の既定で諦める状態が一定時間続いたら Lua の返り値に関わらず諦める。
 *
 * 安全の考え方は SboSvrSoccerBrain.h と同じ（サンドボックス・命令数の上限・メモリの上限・時計なし・失敗したら退避）。
 * サッカーの頭脳とは別の部品として作った（サッカー側の挙動を変えないため。割り当て関数・フック・使える関数の表は写しを持つ）。
 *
 * Lua の状態はスクリプト 1 本につき 1 つで、そのスクリプトを使う全 NPC が共有する（約 1600 体いても状態は 1 つ）。
 * NPC ごとの記憶は、状態の中の mem という表（NPC のテーブル番号で引く）に持つ。
 *
 * 安全装置：
 *   ・1 回の判断の命令数の上限（NPCBRAIN_INSN_MAX。時計は使わないので、同じ入力なら同じ結果）
 *   ・メモリの上限（NPCBRAIN_MEM_MAX。状態 1 つ＝使う全 NPC の mem の合計）
 *   ・標準ライブラリは base・string・table・math だけで、load・require・io・os・print・pcall・math.random 等は無い
 *   ・エラー・上限超え・命令として読めない返り値は、判断ごとに FALSE を返す（呼び側が今までの C++ の動きへ退避する）。
 *     NPC が続けて NPCBRAIN_FAIL_MAX 回失敗したらその NPC は使わず、スクリプト全体で続けて NPCBRAIN_SCRIPT_FAIL_MAX 回
 *     （成功なしで）失敗したらスクリプトが変わるまで全員使わない
 */

#pragma once

#include <string>
#include <vector>
#include <memory>
#include <map>
#include <functional>

#define NPCBRAIN_SCRIPT_MAX			(16384)							/* スクリプトの長さの上限（バイト） */
#define NPCBRAIN_MEM_MAX			(2 * 1024 * 1024)				/* Lua の状態 1 つが使えるメモリの上限（バイト） */
#define NPCBRAIN_INSN_MAX			(60000)							/* 1 回の判断で実行できる Lua の命令数の上限（おおよそ。1000 命令ごとに数える） */
#define NPCBRAIN_LOAD_INSN_MAX		(300000)						/* スクリプトを読み込む時（最上位の実行）の命令数の上限 */
#define NPCBRAIN_FAIL_MAX			(20)							/* NPC 1 体が続けて失敗したら、スクリプトが変わるまでその NPC では使わなくする回数 */
#define NPCBRAIN_SCRIPT_FAIL_MAX	(60)							/* スクリプト全体で、成功なしで続けて失敗したら、スクリプトが変わるまで使わなくする回数 */
#define NPCBRAIN_LOG_MAX			(16)							/* スクリプトの log() の控えの数（新しい方を残す） */
#define NPCBRAIN_WAIT_MAX			(60000)							/* wait(ms) の上限（ミリ秒。これより長い指定は丸める） */
#define NPCBRAIN_ROUTE_MAX			(16)							/* 観測に載せる巡回の道しるべの数の上限 */
#define NPCBRAIN_CAND_MAX			(48)							/* pick_target の観測に載せる狙いの候補の数の上限（超えたら近い方から残す） */

/* スクリプトが返す命令 */
enum {
	NPCCMD_WAIT = 0,												/* nWaitMs ミリ秒、判断を呼ばない */
	NPCCMD_STEP,													/* nDir の向きへ 1 歩（向きも変わる） */
	NPCCMD_FACE,													/* nDir の向きへ向き直る */
	NPCCMD_EFFECT,													/* 見た目の効果 nEffect（0〜7）にする（止まるかランダム・動かない NPC。byEfect = nEffect | 0x80） */
};

/* decide が使える命令（Decide の nAllow。種別ごとに呼び側が決める。使えない命令を返したら不正＝その回は退避） */
#define NPCALLOW_STEP		(1)
#define NPCALLOW_FACE		(2)
#define NPCALLOW_WAIT		(4)
#define NPCALLOW_EFFECT		(8)
#define NPCALLOW_VILLAGER	(NPCALLOW_STEP | NPCALLOW_FACE | NPCALLOW_WAIT)		/* 村人（ランダム移動） */
#define NPCALLOW_STILL		(NPCALLOW_FACE | NPCALLOW_WAIT | NPCALLOW_EFFECT)	/* 動かない・通り抜け可の動かない */
#define NPCALLOW_STOPRAND	(NPCALLOW_WAIT | NPCALLOW_EFFECT)					/* 止まるかランダム */
#define NPCEFFECT_MAX		(7)											/* effect(n) の n の上限（0〜7） */

typedef struct _NPCBRAINCMD {
	int		nKind;													/* NPCCMD_* */
	int		nDir;													/* 向き（0=上 1=下 2=左 3=右。STEP・FACE） */
	int		nWaitMs;												/* 待つ長さ（WAIT。0〜NPCBRAIN_WAIT_MAX） */
	int		nEffect;												/* 効果の番号（EFFECT。0〜NPCEFFECT_MAX） */
} NPCBRAINCMD;

/* 観測（スクリプトの obs の元）。NPC の状況をそのまま渡す。can_walk の問い合わせ先も持つ */
typedef struct _NPCBRAINOBS {
	int		nX, nY, nDir;											/* 自分の位置・向き */
	int		nStartX, nStartY;										/* 開始位置 */
	int		nAreaX, nAreaY;											/* 行動範囲（0=制限なし 255=動かない） */
	bool	bNoArea;												/* 行動範囲を観測に載せない（動かない・止まるかランダムの NPC。areaX・areaY は nil） */
	bool	bHasEffect;												/* 効果を観測に載せる（動かない・止まるかランダムの NPC。obs.effect・止まるかランダムは obs.effectMax） */
	int		nEffect;												/* 今の効果（byEfect の下位 7 ビット） */
	int		nEffectMax;												/* 台詞の 1 文字目で決まる効果の個数の上限（止まるかランダムだけ。0=無し） */
	int		nMapW, nMapH;											/* マップの幅・高さ（マス） */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
	bool	bPc;													/* 目の前で向かい合っているプレイヤーがいる */
	int		nPcDir;													/* そのプレイヤーの向き（いなければ -1） */
	int		nRestLeftMs;											/* 休み（wait）の残り（ミリ秒。0=休んでいない） */
	int		nWalkLeft;												/* 歩きの残り（歩きの途中なら 1。そうでなければ 0） */
	int		nRouteCount;											/* 巡回の道しるべの数（2 以上で巡回するキャラ。それ以外は 0） */
	int		nRouteMode;												/* 巡回の回り方（0=往復 1=ぐるっと）。NPCROUTEMODE_* */
	int		nRouteWait;												/* 各道しるべで止まる秒数 */
	int		anRouteX[NPCBRAIN_ROUTE_MAX];							/* 道しるべ */
	int		anRouteY[NPCBRAIN_ROUTE_MAX];
	bool	(*pfnCanWalk)(void *pCtx, int x, int y);				/* can_walk(x, y) の判定（サーバーの移動可否判定） */
	void	*pCtx;
} NPCBRAINOBS;

/* 狙いの候補 1 人分（敵の pick_target の obs.candidates の 1 項目。サーバーが除外を済ませたもの） */
typedef struct _NPCPICKCAND {
	unsigned long	dwID;											/* キャラのテーブル番号（pick_target はこの値を返す） */
	int		nX, nY;													/* 位置 */
	int		nDist;													/* 距離（自分との |dx|+|dy|。C++ の最寄り選びと同じ物差し） */
	int		nHP, nHPMax;											/* HP・最大 HP */
	bool	bCurrent;												/* 前に狙っていた相手 */
	bool	bMerc;													/* 傭兵 */
} NPCPICKCAND;

/* 観測（pick_target 用。敵 1 体の状況と、見える・狙える候補の一覧） */
typedef struct _NPCPICKOBS {
	int		nX, nY, nDir;											/* 自分の位置・向き */
	int		nStartX, nStartY;										/* 開始位置 */
	int		nSearchCx, nSearchCy;									/* 索敵の範囲（マス） */
	int		nHP, nHPMax;											/* 自分の HP・最大 HP */
	int		nMapW, nMapH;											/* マップの幅・高さ（マス） */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
	std::vector<NPCPICKCAND>	aCand;								/* 候補（C++ の最寄り選びと同じ並び＝マップの人の並び順） */
} NPCPICKOBS;

/* 観測（should_giveup 用。戦闘 2 の敵が追っている間の「あきらめる」判断。段階 2b） */
#define NPCGIVEUP_NONE		(0)										/* 既定の判断は「あきらめない」 */
#define NPCGIVEUP_LOST		(1)										/* 見失い（範囲外・隠れが続いた） */
#define NPCGIVEUP_LEASH		(2)										/* 開始位置から離れすぎ */
#define NPCGIVEUP_STUCK		(3)										/* 進めない状態が続いた */
typedef struct _NPCGIVEUPOBS {
	int		nReason;												/* C++ の既定の判断が諦める理由（NPCGIVEUP_*。0=諦めない） */
	int		nLostMs, nStuckMs;										/* 範囲外が続いている時間（範囲内なら 0）・進めない時間 */
	int		nDistX, nDistY;											/* 相手との差（相手 - 自分） */
	int		nHomeDistX, nHomeDistY;									/* 開始位置からの差（自分 - 開始位置） */
	int		nAreaX, nAreaY;											/* 行動範囲（0=制限なし 255=動かない） */
	int		nSearchCx, nSearchCy;									/* 索敵の範囲（マス） */
	unsigned long	dwTargetID;										/* 追っている相手のテーブル番号 */
	int		nHpPct, nTargetHpPct;									/* 自分・相手の HP（%） */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
} NPCGIVEUPOBS;

/* 観測（pick_move 用。戦闘 2 の敵が相手を追う時の「1 歩の向き」。段階 2c）。
   道さがしの結果は高いので観測には入れず、スクリプトが path_dir() を呼んだ時だけ pfnPathDir で調べる（1 回の判断で最大 1 回。2 回目からは同じ答え） */
#define NPCMOVE_ANS_NIL		(-1)									/* nil＝C++ の既定どおり */
#define NPCMOVE_ANS_WAIT	(4)										/* この回は歩かない（WAIT） */
typedef struct _NPCMOVEOBS {
	int		nX, nY, nDir;											/* 自分の位置・向き */
	int		nDX, nDY;												/* 相手との差（相手 - 自分） */
	int		nMainDir, nSubDir;										/* C++ の既定の遠い軸・もう一方の軸の向き（無ければ -1） */
	bool	abCanStep[4];											/* 上下左右へ 1 歩進めるか（CanStep） */
	bool	bDetour;												/* 回り込み中か */
	unsigned long	dwTargetID;										/* 追っている相手のテーブル番号 */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
	int		(*pfnPathDir)(void *pCtx);								/* path_dir() の元（道さがし。向き 0〜3 か -1） */
	void	*pCtx;
	bool	bPathCalled;											/* （出力）path_dir() を呼んだ */
	int		nPathDir;												/* （出力）その答え */
} NPCMOVEOBS;

/* 観測（pick_magic 用。戦闘 2 の敵が使う特技の枠選び。段階 2d） */
#define NPCMAGIC_SLOTS		(16)									/* 特技の枠の数（MAX_USEMAGIC） */
#define NPCMAGIC_ANS_NIL	(-2)									/* nil＝C++ の既定どおり */
#define NPCMAGIC_ANS_NONE	(-1)									/* NONE＝特技を使わず普通に殴る */
typedef struct _NPCMAGICSLOT {
	int		nSlot;													/* 枠番号 0〜15 */
	int		nID;													/* 特技 ID（0=空） */
	bool	bHeal;													/* 回復系か */
	bool	bNeedHeal;												/* 今、回復が要るか（回復系だけ意味がある） */
	bool	bReach;													/* 離れた相手に届くか（bRange の時の回復系でない枠だけ意味がある） */
} NPCMAGICSLOT;
typedef struct _NPCMAGICOBS {
	NPCMAGICSLOT	aSlot[NPCMAGIC_SLOTS];
	bool	bRange;													/* 離れた相手に届く特技だけの番か */
	int		nHpPct, nManaPct;										/* 自分の HP・マナ（%） */
	int		nTargetHpPct;											/* 相手の HP（%） */
	unsigned long	dwTargetID;										/* 相手のテーブル番号 */
	int		nDistance;												/* 相手との距離（|横|+|縦| のマス数） */
	int		nAllyHpMinPct;											/* 近くの仲間の一番低い HP（%。いなければ -1） */
	int		nDefaultSlot;											/* C++ の既定の結果（-1=使わず普通に殴る） */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
} NPCMAGICOBS;

/* 観測（battle_decide 用。戦闘 1 の敵が戦っている最中の判断。段階 2e） */
#define NPCBATTLE_ANS_NIL		(-1)								/* nil＝C++ の既定どおり */
#define NPCBATTLE_ANS_END		(0)									/* END＝戦いを終える */
#define NPCBATTLE_ANS_CONTINUE	(1)									/* CONTINUE＝続ける（向き変えなし） */
#define NPCBATTLE_ANS_FACE		(2)									/* face(向き)＝向きを変えて続ける（向きは nDir） */
typedef struct _NPCBATTLEOBS {
	int		nX, nY, nDir;											/* 自分の位置・向き */
	unsigned long	dwTargetID;										/* 戦っている相手のテーブル番号 */
	bool	bTargetAdjacent;										/* 相手がとなり（|dx|+|dy|=1）にいる */
	int		nDX, nDY;												/* 相手との差（相手 - 自分） */
	int		nLostMs;												/* 相手が近く（探索範囲＋2 マス）から離れている時間（近くにいる間は 0） */
	int		nHpPct, nTargetHpPct;									/* 自分・相手の HP（%） */
	int		nDefaultAction;											/* C++ の既定の判断（NPCBATTLE_ANS_END・CONTINUE・FACE） */
	int		nDefaultDir;											/* 既定が FACE の時の向き（それ以外は -1） */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
} NPCBATTLEOBS;

/* 傭兵の戦う相手の候補 1 人分（merc_pick_enemy の obs.candidates の 1 項目。サーバーが除外［種別・空間・BOT のボス・倒れ・あきらめ中・雇い主から遠い・関係ない・行けない］を済ませたもの） */
typedef struct _NPCMERCCAND {
	unsigned long	dwID;											/* 敵のテーブル番号（merc_pick_enemy はこの値を返す） */
	int		nX, nY;													/* 位置 */
	int		nDist;													/* 自分からの近さ（C++ の既定の選びと同じ物差し。となりなら |dx|+|dy|、そうでなければ歩く道のり＋1） */
	int		nDistOwner;												/* 雇い主との |dx|+|dy| */
	int		nHP, nHPMax;											/* 敵の HP・最大 HP */
	bool	bTargetsOwner;											/* その敵が雇い主を狙っている */
	bool	bTargetsMe;												/* その敵が自分（傭兵）を狙っている */
	bool	bOwnerTargets;											/* 雇い主がその敵を狙っている */
} NPCMERCCAND;

/* 観測（merc_pick_enemy 用。傭兵が戦う相手を探す。段階 3c） */
#define NPCMERC_ANS_NIL		(-2)									/* nil＝C++ の既定どおり */
#define NPCMERC_ANS_NONE	(-1)									/* NONE＝戦う相手を選ばない（それ以外は敵のテーブル番号） */
typedef struct _NPCMERCPICKOBS {
	int		nX, nY, nDir;											/* 自分（傭兵）の位置・向き */
	int		nOwnerX, nOwnerY;										/* 雇い主の位置 */
	int		nHpPct, nOwnerHpPct;									/* 自分・雇い主の HP（%） */
	int		nMapW, nMapH;											/* マップの幅・高さ（マス） */
	int		nDefaultID;												/* C++ の既定の結果（敵のテーブル番号。-1＝選ばない） */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
	std::vector<NPCMERCCAND>	aCand;								/* 候補（既定と同じ並び＝マップの NPC の並び順。多い時は近い方から NPCBRAIN_CAND_MAX 件） */
} NPCMERCPICKOBS;

/* 観測（merc_giveup 用。傭兵が戦っている間の「この敵をあきらめるか」。段階 3c） */
typedef struct _NPCMERCGIVEUPOBS {
	int		nX, nY;													/* 自分（傭兵）の位置 */
	unsigned long	dwEnemyID;										/* 戦っている敵のテーブル番号 */
	int		nEnemyX, nEnemyY;										/* 敵の位置 */
	int		nDistEnemy;												/* 敵との |dx|+|dy| */
	int		nDistOwner;												/* 自分と雇い主の |dx|+|dy| */
	int		nEnemyDistOwner;										/* 敵と雇い主の |dx|+|dy| */
	bool	bFront;													/* 敵が目の前（殴れる位置）にいる */
	int		nHpPct, nEnemyHpPct, nOwnerHpPct;						/* 自分・敵・雇い主の HP（%） */
	int		nStuckMs;												/* 殴れず近づけもしない時間（C++ の既定は 3000 でその敵をあきらめる） */
	int		nFightMs;												/* この敵と戦い始めてからの時間 */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
} NPCMERCGIVEUPOBS;

/* 観測（merc_use_item 用。傭兵が持たせてもらった回復の道具を使う相手。段階 3c） */
#define NPCMERCITEM_ANS_NIL		(-2)								/* nil＝C++ の既定どおり */
#define NPCMERCITEM_ANS_NONE	(-1)								/* NONE＝使わない */
#define NPCMERCITEM_ANS_SELF	(0)									/* SELF＝自分に使う */
#define NPCMERCITEM_ANS_OWNER	(1)									/* OWNER＝雇い主に使う（雇い主が生きていて、となり［|dx|+|dy|≦1］にいる時だけ） */
typedef struct _NPCMERCITEMOBS {
	int		nHpPct, nOwnerHpPct;									/* 自分・雇い主の HP（%） */
	bool	bOwnerNear;												/* 雇い主が生きていて、となりにいる（OWNER を返せる） */
	int		nOwnerDist;												/* 雇い主との |dx|+|dy| */
	int		nItemCount;												/* 持っている道具の数 */
	int		nDefault;												/* C++ の既定の結果（NPCMERCITEM_ANS_SELF・OWNER・NONE） */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
} NPCMERCITEMOBS;

/* 観測（merc_follow・merc_approach 用。傭兵の歩く 1 歩。段階 3d）
   merc_follow＝雇い主の列から外れた傭兵が雇い主へ近づく 1 歩、merc_approach＝戦う敵へ近づく 1 歩。
   道さがしの結果は高いので観測には入れず、スクリプトが path_dir() を呼んだ時だけ pfnPathDir で調べる（1 回の判断で最大 1 回） */
#define NPCMERCWALK_FOLLOW		(0)									/* merc_follow */
#define NPCMERCWALK_APPROACH	(1)									/* merc_approach */
#define NPCMERCWALK_ANS_NIL		(-1)								/* nil＝C++ の既定どおり */
#define NPCMERCWALK_ANS_WAIT	(4)									/* この回は歩かない（WAIT） */
#define NPCMERCWALK_ANS_WARP	(5)									/* 雇い主のとなりへ今すぐ移る（WARP。merc_follow だけ） */
typedef struct _NPCMERCWALKOBS {
	int		nKind;													/* NPCMERCWALK_FOLLOW・APPROACH */
	int		nX, nY, nDir;											/* 自分（傭兵）の位置・向き */
	int		nTargetX, nTargetY;										/* 近づく先（follow＝雇い主・approach＝敵）の位置 */
	unsigned long	dwTargetID;										/* approach の時の敵のテーブル番号（follow は (unsigned long)-1） */
	int		nDX, nDY;												/* 近づく先との差（先 - 自分） */
	int		nDist;													/* |dx|+|dy| */
	int		nMainDir, nSubDir;										/* C++ の既定の遠い軸・もう一方の軸の向き（無ければ -1） */
	bool	abCanStep[4];											/* 上下左右へ 1 歩進めるか（CanStep） */
	bool	abDoor[4];												/* 上下左右に、開ければ通れる閉まった扉があるか（その向きを返すと開ける） */
	int		nOwnerX, nOwnerY, nOwnerDist;							/* 雇い主の位置・自分との |dx|+|dy| */
	int		nHpPct, nOwnerHpPct;									/* 自分・雇い主の HP（%） */
	int		nStuckMs;												/* follow＝雇い主に近づけないままの時間（4000 で C++ が強制的に移る）・approach＝殴れず近づけない時間（3000 でその敵をあきらめる） */
	int		nStepMs;												/* 前の 1 歩からの時間 */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
	int		(*pfnPathDir)(void *pCtx);								/* path_dir() の元（道さがし。向き 0〜3 か -1） */
	int		(*pfnCanStep)(void *pCtx, int x, int y);				/* can_walk() の元（1 歩進めるか 0/1） */
	void	*pCtx;
	bool	bPathCalled;											/* （出力）path_dir() を呼んだ */
	int		nPathDir;												/* （出力）その答え */
} NPCMERCWALKOBS;

/* 観測（merc_rejoin 用。列から外れた傭兵が、列のいちばん後ろのとなりまで来て、列に入り直せる時。段階 3d） */
#define NPCMERCREJOIN_ANS_NIL	(-1)								/* nil＝C++ の既定どおり（入り直す） */
typedef struct _NPCMERCREJOINOBS {
	int		nX, nY, nDir;											/* 自分（傭兵）の位置・向き */
	unsigned long	dwEndID;										/* 列のいちばん後ろ（雇い主かその後ろの人）のテーブル番号 */
	int		nEndX, nEndY;											/* その位置 */
	int		nOwnerX, nOwnerY;										/* 雇い主の位置 */
	int		nHpPct, nOwnerHpPct;									/* 自分・雇い主の HP（%） */
	bool	bOwnerBattle;											/* 雇い主が戦闘モードか */
	unsigned long	dwNow;											/* 時刻（ミリ秒。サーバーの時計） */
} NPCMERCREJOINOBS;

/* 頭脳 1 つ分（スクリプト 1 本）の記録（テスト・調べもの用） */
typedef struct _NPCBRAINSTAT {
	int			nLoads;												/* 読み込んだ回数（スクリプトが変わるたび 1 ずつ） */
	int			nCalls;												/* 判断の回数 */
	int			nErrors;											/* 失敗した判断の回数（エラー・上限超え・メモリ超え・命令として読めない返り値） */
	int			nInsnMax;											/* 1 回の判断の命令数（おおよそ）の最大 */
	int			nMemMax;											/* 使ったメモリの最大（バイト） */
	bool		bDisabled;											/* 使わなくなっている（読み込み失敗・続けて失敗） */
	std::string	strLastError;										/* 最後のエラー */
	std::vector<std::string>	aLog;								/* スクリプトの log() の控え（新しい方 NPCBRAIN_LOG_MAX 件） */
	_NPCBRAINSTAT() : nLoads (0), nCalls (0), nErrors (0), nInsnMax (0), nMemMax (0), bDisabled (false) {}
} NPCBRAINSTAT;

struct lua_State;

class NpcBrain
{
public:
	~NpcBrain();

	/* 作る（dwSeed は random() の種。同じ種なら同じ並び） */
	static std::shared_ptr<NpcBrain> Create(unsigned long dwSeed);

	/* スクリプトを読み込む（最上位を実行し、decide 関数があるか見る）。失敗したら FALSE で理由。失敗しても Script() は覚える。
	   読み込み直すと Lua の状態は作り直す（全 NPC の mem は消える）。世代 Gen() が 1 つ進む */
	bool Load(const std::string &strScript, std::string &strErr);
	const std::string &Script(void) const { return m_strScript; }
	unsigned long Gen(void) const { return m_dwGen; }

	/* 1 回の判断。dwKey は NPC の識別（mem の引き出し。キャラのテーブル番号）。TRUE=命令を受け取った。FALSE=だめ（理由は strErr。呼び側が退避する） */
	bool Decide(unsigned long dwKey, const NPCBRAINOBS &Obs, NPCBRAINCMD &Cmd, std::string &strErr, int nAllow = NPCALLOW_VILLAGER);

	/* 敵の狙い選び。dwKey は NPC の識別。TRUE=スクリプトが決めた（dwPickID は選んだ候補の dwID。(unsigned long)-1 は「狙わない」）。
	   FALSE=だめ（pick_target が無い・エラー・上限超え・候補に無い値。理由は strErr。呼び側が今までの C++ の選び方へ退避する） */
	bool PickTarget(unsigned long dwKey, const NPCPICKOBS &Obs, unsigned long &dwPickID, std::string &strErr);

	/* 敵の「あきらめる」判断（段階 2b）。nAnswer：1=あきらめる（true） 0=あきらめず続ける（false） -1=何も返さない（C++ の既定どおり）。
	   FALSE=だめ（should_giveup が無い・エラー・上限超え・真偽でも nil でもない返り値。呼び側が C++ の既定へ退避する） */
	bool ShouldGiveUp(unsigned long dwKey, const NPCGIVEUPOBS &Obs, int &nAnswer, std::string &strErr);

	/* 敵の「追う 1 歩の向き」（段階 2c）。nAnswer：0〜3=その向きへ 1 歩試す・NPCMOVE_ANS_WAIT=この回は歩かない・NPCMOVE_ANS_NIL=何も返さない（C++ の既定どおり）。
	   FALSE=だめ（pick_move が無い・エラー・上限超え・向きでも WAIT でも nil でもない返り値。呼び側が C++ の既定へ退避する） */
	bool PickMove(unsigned long dwKey, NPCMOVEOBS &Obs, int &nAnswer, std::string &strErr);

	/* 敵の「使う特技の枠」（段階 2d）。nAnswer：0〜15=その枠を使う・NPCMAGIC_ANS_NONE=使わず普通に殴る・NPCMAGIC_ANS_NIL=何も返さない（C++ の既定どおり）。
	   FALSE=だめ（pick_magic が無い・エラー・上限超え・枠でも NONE でも nil でもない返り値・不正な枠［空枠・bRange の時に届かない／回復系・回復が要らないのに回復系］。呼び側が C++ の既定へ退避する） */
	bool PickMagic(unsigned long dwKey, const NPCMAGICOBS &Obs, int &nAnswer, std::string &strErr);

	/* 戦闘 1 の敵が戦っている最中の判断（段階 2e）。nAnswer：NPCBATTLE_ANS_END・CONTINUE・FACE（向きは nDir）・NIL（何も返さない＝C++ の既定どおり）。
	   FALSE=だめ（battle_decide が無い・エラー・上限超え・END でも CONTINUE でも face でも nil でもない返り値［step・wait・数・向きが 0〜3 でない face 等］。呼び側が C++ の既定へ退避する） */
	bool BattleDecide(unsigned long dwKey, const NPCBATTLEOBS &Obs, int &nAnswer, int &nDir, std::string &strErr);

	/* 傭兵の戦う相手選び（段階 3c）。nAnswer：敵のテーブル番号（0 以上。候補にある id か既定と同じ id）・NPCMERC_ANS_NONE＝選ばない・NPCMERC_ANS_NIL＝何も返さない（C++ の既定どおり）。
	   FALSE=だめ（merc_pick_enemy が無い・エラー・上限超え・候補にない id・数でも NONE でも nil でもない返り値。呼び側が C++ の既定へ退避する） */
	bool MercPickEnemy(unsigned long dwKey, const NPCMERCPICKOBS &Obs, int &nAnswer, std::string &strErr);

	/* 傭兵の「戦っている敵をあきらめるか」（段階 3c）。nAnswer：1=あきらめる 0=続ける -1=何も返さない（C++ の既定どおり＝続ける）。
	   FALSE=だめ（merc_giveup が無い・エラー・上限超え・真偽でも nil でもない返り値。呼び側が C++ の既定［続ける］へ退避する） */
	bool MercGiveUp(unsigned long dwKey, const NPCMERCGIVEUPOBS &Obs, int &nAnswer, std::string &strErr);

	/* 傭兵の「持たせた回復の道具を使う相手」（段階 3c）。nAnswer：NPCMERCITEM_ANS_SELF・OWNER・NONE・NIL。
	   FALSE=だめ（merc_use_item が無い・エラー・上限超え・SELF でも OWNER でも NONE でも nil でもない返り値・OWNER なのに bOwnerNear が false。呼び側が C++ の既定へ退避する） */
	bool MercUseItem(unsigned long dwKey, const NPCMERCITEMOBS &Obs, int &nAnswer, std::string &strErr);

	/* 傭兵の歩く 1 歩（段階 3d）。Obs.nKind が FOLLOW なら merc_follow、APPROACH なら merc_approach を呼ぶ。nAnswer：0〜3=その向きへ 1 歩試す（閉まった扉なら開ける）・NPCMERCWALK_ANS_WAIT・WARP（FOLLOW だけ）・NIL（何も返さない＝C++ の既定どおり）。
	   FALSE=だめ（フックが無い・エラー・上限超え・向き／WAIT／WARP／nil 以外の返り値・approach で WARP。呼び側が C++ の既定へ退避する） */
	bool MercWalk(unsigned long dwKey, NPCMERCWALKOBS &Obs, int &nAnswer, std::string &strErr);

	/* 傭兵が列に入り直すか（段階 3d）。nAnswer：1=入り直す 0=入り直さない -1=何も返さない（C++ の既定＝入り直す）。
	   FALSE=だめ（merc_rejoin が無い・エラー・上限超え・真偽でも nil でもない返り値。呼び側が C++ の既定へ退避する） */
	bool MercRejoin(unsigned long dwKey, const NPCMERCREJOINOBS &Obs, int &nAnswer, std::string &strErr);

	/* 汎用のフック（サブゲームの CPU など。サッカー・NPC の専用フックとは別に、名前で呼ぶ）。
	   pszHook の関数（s_apszGenericHooks に載せた名前だけ）を、fnPush が積んだ観測の表（mem 付き）で呼び、返り値を fnParse に読ませる。
	   fnPush：観測の表を 1 つ積む（lua_* だけ。エラーを投げない）。fnParse：スタックの一番上の返り値を読み、使えれば true・使えなければ false で strErr に理由
	   （nil＝既定どおりの扱いは呼び側が決める。fnParse の中で luaL_error を呼ばないこと）。
	   FALSE=だめ（その関数が無い・エラー・上限超え・fnParse が false。理由は strErr。呼び側が今までの C++ の動きへ退避する）。
	   nInsnLimit は 1 回の判断の命令数の上限（重い判断だけ上げる）。dwKey は mem の引き出し（NPC のテーブル番号と重ならない値にすること）、dwNow は obs.dt の計算用の時刻 */
	typedef std::function<void(lua_State *)> NPCHOOKPUSH;
	typedef std::function<bool(lua_State *, std::string &)> NPCHOOKPARSE;
	bool CallHook(const char *pszHook, unsigned long dwKey, unsigned long dwNow, const NPCHOOKPUSH &fnPush, const NPCHOOKPARSE &fnParse, std::string &strErr, long nInsnLimit = NPCBRAIN_INSN_MAX);
	bool HasHook(const char *pszHook);

	/* 定義してあるフック（Load が調べる）。decide=村人の動き、pick_target=敵の狙い選び、should_giveup=敵のあきらめ、pick_move=敵の追う 1 歩、pick_magic=敵の特技の枠選び、battle_decide=戦闘 1 の敵の戦い方 */
	bool HasDecide(void) const { return m_bHasDecide; }
	bool HasPickTarget(void) const { return m_bHasPick; }
	bool HasShouldGiveUp(void) const { return m_bHasGiveUp; }
	bool HasPickMove(void) const { return m_bHasMove; }
	bool HasPickMagic(void) const { return m_bHasMagic; }
	bool HasBattleDecide(void) const { return m_bHasBattle; }
	bool HasMercPickEnemy(void) const { return m_bHasMercPick; }
	bool HasMercGiveUp(void) const { return m_bHasMercGiveUp; }
	bool HasMercUseItem(void) const { return m_bHasMercItem; }
	bool HasMercFollow(void) const { return m_bHasMercFollow; }
	bool HasMercApproach(void) const { return m_bHasMercApproach; }
	bool HasMercRejoin(void) const { return m_bHasMercRejoin; }

	/* その NPC の記憶（mem）を捨てる（NPC が消えた時・失敗した時） */
	void Forget(unsigned long dwKey);

	const NPCBRAINSTAT &Stat(void) const { return m_Stat; }
	bool IsDisabled(void) const { return m_Stat.bDisabled; }

	/* 内部（Lua から呼ばれる関数が使う） */
	const NPCBRAINOBS		*m_pObs;
	const NPCPICKOBS		*m_pPickObs;
	const NPCGIVEUPOBS		*m_pGiveUpObs;
	NPCMOVEOBS				*m_pMoveObs;
	const NPCMAGICOBS		*m_pMagicObs;
	const NPCBATTLEOBS		*m_pBattleObs;
	const NPCMERCPICKOBS	*m_pMercPickObs;
	const NPCMERCGIVEUPOBS	*m_pMercGiveUpObs;
	const NPCMERCITEMOBS	*m_pMercItemObs;
	NPCMERCWALKOBS			*m_pMercWalkObs;
	const NPCMERCREJOINOBS	*m_pMercRejoinObs;
	const NPCHOOKPUSH		*m_pGenPush;									/* CallHook の fnPush・fnParse・呼ぶ関数の名前・fnParse が返した理由（Run の中で使う） */
	const NPCHOOKPARSE		*m_pGenParse;
	std::string				m_strGenHook, m_strGenErr;
	bool					m_bGameRand;									/* game_random() が本体の乱数を引く（本番の頭脳だけ。NpcBrainFor が立てる） */
	unsigned long			m_dwKey;
	int						m_nAllow;										/* 今の decide で使える命令（NPCALLOW_*） */
	unsigned long			m_dwDt;											/* 今の呼び出しの dt（obs.dt） */
	unsigned long			m_dwRand;
	long					m_nInsn, m_nInsnLimit;
	size_t					m_nMemUsed, m_nMemLimit;
	size_t					m_nMemMax;
	void					AddLog(const std::string &str);

	/* ログ用：スクリプトの名前（エラーのログに付ける）と、ログを出さない指定 */
	void SetLogInfo(const std::string &strLabel, bool bQuiet) { m_strLabel = strLabel; m_bQuiet = bQuiet; }

private:
	NpcBrain();
	NpcBrain(const NpcBrain &);
	NpcBrain &operator =(const NpcBrain &);
	void Close(void);
	void LogError(const char *pszWhat, const std::string &strErr, bool bForce = false);

	lua_State			*m_pL;
	std::string			m_strScript;
	unsigned long		m_dwSeed;
	unsigned long		m_dwGen;
	bool				m_bHasDecide, m_bHasPick, m_bHasGiveUp, m_bHasMove, m_bHasMagic, m_bHasBattle, m_bHasMercPick, m_bHasMercGiveUp, m_bHasMercItem, m_bHasGeneric, m_bHasMercFollow, m_bHasMercApproach, m_bHasMercRejoin;
	int					m_nFailRun;									/* 成功なしで続けて失敗した回数（スクリプト全体） */
	int					m_nLogged;									/* ログに出したエラーの数（出しすぎない） */
	std::string			m_strLabel;
	bool				m_bQuiet;
	std::map<unsigned long, unsigned long>	m_mapLastDecide;		/* NPC ごとの、前回 decide を呼んだ時刻（mem と同じ寿命。読み込み直し・失敗・NPC が消えたら捨てる） */
	std::map<unsigned long, unsigned long>	m_mapLastPick;			/* 同、pick_target */
	std::map<unsigned long, unsigned long>	m_mapLastGiveUp;		/* 同、should_giveup */
	std::map<unsigned long, unsigned long>	m_mapLastMove;			/* 同、pick_move */
	std::map<unsigned long, unsigned long>	m_mapLastMagic;			/* 同、pick_magic */
	std::map<unsigned long, unsigned long>	m_mapLastBattle;		/* 同、battle_decide */
	std::map<unsigned long, unsigned long>	m_mapLastMercPick;		/* 同、merc_pick_enemy */
	std::map<unsigned long, unsigned long>	m_mapLastMercGiveUp;	/* 同、merc_giveup */
	std::map<unsigned long, unsigned long>	m_mapLastMercItem;		/* 同、merc_use_item */
	std::map<unsigned long, unsigned long>	m_mapLastMercWalk[2];	/* 同、merc_follow・merc_approach */
	std::map<unsigned long, unsigned long>	m_mapLastMercRejoin;	/* 同、merc_rejoin */
	std::map<unsigned long, unsigned long>	m_mapLastGeneric;		/* 同、汎用のフック（CallHook） */
	unsigned long		TakeDt(std::map<unsigned long, unsigned long> &mapLast, unsigned long dwKey, unsigned long dwNow);
	NPCBRAINSTAT		m_Stat;
};

/* スクリプトの検査（保存時用）：長さ・構文・最上位の実行・フック関数（decide・pick_target・should_giveup・pick_move・pick_magic・battle_decide・merc_pick_enemy・merc_giveup・merc_use_item）が少なくとも 1 つあるか。だめなら FALSE で理由（"npc:行番号: …"） */
extern bool NpcBrainCheck(const std::string &strScript, std::string &strErr);

/* スクリプト番号（NPCSCRIPTINFO の wID）から、使える頭脳を返す（スクリプトが無い・byState=0・読み込み失敗・止めた時は NULL。
   スクリプトの中身が変わっていたら読み直す。同じスクリプトを使う全 NPC で同じ頭脳を共有する） */
extern NpcBrain *NpcBrainFor(unsigned long dwScriptID);

/* 全部の頭脳を捨てる（終了時・テスト用） */
extern void NpcBrainClearAll(void);

/* NPC の記憶を全部の頭脳から捨てる（NPC が消えた時） */
extern void NpcBrainForgetChar(unsigned long dwKey);

/* スクリプト番号の頭脳の記録（まだ一度も使われていなければ NULL。管理画面の「動きの記録」用） */
extern const NPCBRAINSTAT *NpcBrainStatOf(unsigned long dwScriptID);

/* 試験場（管理者のブラウザから、その場のスクリプト・盤面で本物の NpcBrain を動かして確かめる。SboSvrNpcBrainLab.cpp。docs/npc-brain.md の「試験場」）。
   ゲーム中のキャラ・マップ・乱数・時計には触れない。入力 {hook, script, seed?, now?, board, steps?, mode?, obs?, chain?} の JSON を渡すと、結果の JSON（{ok:true,…} か {ok:false,error,line?,reason?}）を返す */
extern std::string NpcBrainLabRunJson(const char *pszRequest);
