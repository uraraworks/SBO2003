/* Copyright(C)URARA-works 2003-2006 */
/* ========================================================================= */
/* 概要：		定数と構造体定義											 */
/* 作成：		年がら年中春うらら(URARA-works)								 */
/* 作成開始日：	2003/04/29													 */
/* ========================================================================= */

#pragma once

#include "LandSugoroku.h"										/* 土地取りすごろくの定数（通信の構造体 CMDPARA_LANDSTATE が使う） */

/* ========================================================================= */
/* マクロ定義																 */
/* ========================================================================= */
#define SAFE_DELETE(p)       { if(p) { delete (p);     (p)=NULL; } }
#define SAFE_DELETE_ARRAY(p) { if(p) { delete[] (p);   (p)=NULL; } }
#define SAFE_RELEASE(p)      { if(p) { (p)->Release(); (p)=NULL; } }
#define SAFE_DESTROYWND(p)   { if(p) { DestroyWindow(p); (p)=NULL; } }

/* ========================================================================= */
/* 定数定義																	 */
/* ========================================================================= */
#define WNDTITLE			"スクラップブックオンライン "			/* ウィンドウタイトル */
#define VERTEXT				"Ver0.116(感謝祭)"						/* バージョン */
#define VERSIONVAL			44										/* バージョン番号（44: 文字列を UTF-8 にした） */
#define DLLVER				"34"									/* DLLバージョン */
#define GRPDATADLLVER		"5"										/* グラフィックデータDLLバージョン */
#define MAX_ACCNAME			14										/* 最大アカウント名文字数 */
#define TURNGAGE_LAP		20										/* ターンゲージ1周の%（1周溜まると早撃ちでき、威力は周の数×この%） */
#define TURNGAGE_LAPMAX		(100 / TURNGAGE_LAP)					/* ターンゲージが満タンになる周の数 */
#define TURNGAGE_LATETIME	300										/* 殴った直後、X でコマンドを開かない時間(ms)。ジャストに押し遅れた時のため(1周の半分まで) */
#define CHAREFC_BIG			(0x01000000)							/* 文字エフェクトの色に足すと大きい文字で出す(ジャスト・構えなど) */
#define COMEFC_TELL			4										/* 敵の攻撃の予兆に出す吹き出し(白い丸に「!」) */
#define COMEFC_GUARD		68										/* 構え(防御)を始めた時に出す吹き出し(盾) */
#define TELL_VIEWTIME		1000									/* 予兆の「!」を出しておく時間(ms)。敵が殴るまで */
#define AUTOGAGE_LOSTTIME	500										/* 目の前から敵がいなくなってから自動ゲージを消すまでの時間(ms) */
#define TURNGAGE_JUSTTIME	300										/* ゲージ満タン後、ジャストで押せる時間(ms)。押さなければ自動で殴る */
#define GUARD_HOLDTIME		300										/* Z をこれだけ押し続けると構える(ms)。短く押すと今までどおり攻撃をやめる */
#define ENEMYTELL_TIME		1000									/* 敵が攻撃する何ms前に予兆「！」を出すか */
#define ATACKRATE_AREA		50										/* なぎ払い・貫通で、狙った相手以外に当たる時の威力(%) */
#define ATACKRATE_JUST		101										/* 攻撃要求の威力欄でジャストを表す値（威力は100%として扱う） */
#define MAX_CHARNAME		15										/* 最大キャラ名文字数（表示幅の上限は MAX_CHARNAME_WIDTH） */
#define MAX_CHARNAMEBUF		64										/* キャラ名の欄のバイト数（終端含む。UTF-8 や絵文字でも入るように広めにとる） */
#define MAX_ITEMNAME		64										/* アイテム名の欄のバイト数（終端含む） */
#define MAX_JOBNAME			64										/* 職業名の欄のバイト数（終端含む） */
#define MAX_EQUNAME			64										/* 装備情報名の欄のバイト数（終端含む） */
#define MAX_MAGICNAME		64										/* 魔法名の欄のバイト数（終端含む） */
#define MAX_MAGICEXPLAIN	512										/* 魔法説明文の欄のバイト数（終端含む） */
#define MAX_COMEFC			99										/* 最大吹き出し種類 */
#define MAX_MYITEM			20										/* 最大所持アイテム */
#define IMPORTANT_USEBASE	0x80									/* CMD_USEITEM の byData がこの値以上なら「大事な物の欄の (byData - この値) 番目（空きを飛ばして数える）を使う」。dwData には品の種類IDを入れる */
#define MAX_IMPORTANT		30										/* 大事な物の欄の大きさ（鍵・依頼の品など。手持ちとは別。1個1枠） */
#define MAX_SHOPITEM		10										/* 最大売り物数 */
#define MAX_SHOPMSG			12										/* メッセージ数 */
#define MAX_LENCHAREFC		32										/* 文字エフェクトの欄のバイト数（終端含む） */
#define MAX_COUNTCHAREFC	5										/* 文字エフェクト数 */
#define MAX_LEAVEITEM		100										/* 預けられるアイテム数 */
#define MAX_LEAVEGOLD		10000000								/* 預けられるお金 */
#define MAX_SUBGAME			255										/* 最大サブゲーム数 */
#define MAX_SUBSTATUS		6										/* 保存しないサブステータス情報サイズ */
#define MAX_EQUTYPE			10										/* 装備可能アイテム数 */
#define MAX_PARTYMEMBER		6										/* 最大パーティ数 */
#define MAX_USEMAGIC		16										/* 覚えられる魔法数 */
#define MAX_NPCROUTE		16										/* NPCの巡回ルートの道しるべの最大数 */
#define MAX_MAGICKEY		5										/* 特技ショートカットの枠数（1〜5 キー） */
#define MAX_TOWNWARP		4										/* 町転送の行き先帳に覚えておける町の数 */
#define MAX_TOWNWARPNAME	64										/* 町転送の行き先の名前の大きさ（UTF-8） */
#define MAX_DGTMPL			8										/* 番外編ダンジョンで選べるテンプレート（職業）の数 */
#define MAX_DGTMPLNAME		24										/* その表示名の大きさ（UTF-8。終端含む） */
/* 町転送で選べる行き先の数（復活位置を含む）。Lv1～4:1 Lv5～9:2 Lv10～14:3 Lv15～:4 */
#define TOWNWARP_SLOT(byLevel)	(1 + (((byLevel) / 5 < 3) ? ((byLevel) / 5) : 3))
#define MAX_MAKER			100										/* 最大作り手数（NPCの台詞 "@cNN" の NN が 2 桁なので 100 まで） */
#define MAX_RECIPE			500										/* 最大レシピ数 */
#define MAX_RECIPEMAT		4										/* レシピの材料の種類 */
#define MAX_MAKERNAME		64										/* 作り手の名前の欄のバイト数（終端含む） */
#define MAX_MAKERMSG		256										/* 作り手の台詞の欄のバイト数（終端含む） */
#define MAX_TRIALROOM		100										/* お試し個室の最大数 */
#define MAX_NPCSCRIPT		256										/* NPC の動きのスクリプトの最大数 */
#define MAX_NPCSCRIPTNAME	64										/* NPC の動きのスクリプトの名前の欄のバイト数（終端含む） */
#define MAX_NPCSCRIPTBODY	16385									/* NPC の動きのスクリプトの本文の欄のバイト数（終端含む。本文は 16384 バイトまで） */
#define MAX_TRIALROOMNAME	64										/* お試し個室の名前の欄のバイト数（終端含む） */
#define MAX_TRIALROOMDESC	512										/* お試し個室の説明文の欄のバイト数（終端含む） */
#define MAX_AFFIX			1000									/* 付与（接頭辞・接尾辞）の最大数 */
#define MAX_AFFIXNAME		32										/* 付与の名前の欄のバイト数（終端含む） */
#define MAX_ITEMDERIVE		(65535 - 16384)							/* 派生アイテムの最大数（番号は 16384 から） */
#define ITEMID_DERIVE_BASE	16384									/* アイテム番号がこれ以上なら派生アイテム（付与付き・未鑑定）の番号 */
#define MAX_JOBMAGIC		32										/* 職業別に呪文を覚えておける職業数（職業IDがこれ未満の職業が対象） */
#define MAX_QUEST			512										/* 最大依頼数（依頼番号 wID は 1〜511。一度きり依頼のクリア済みの印が 512 ビットなのでこれ未満） */
#define MAX_QUESTNPC		8										/* 1つの依頼に付けられる「見えるNPC」の数 */
#define MAX_QUESTSTEP		4										/* 1つの依頼の段の数（段ごとに「いまの目的」を書く） */
#define MAX_QUESTCOUNT		4										/* 依頼の数の欄（倒した数など。ステップ2で使う） */
#define MAX_QUESTNAME		64										/* 依頼の名前の欄のバイト数（終端含む） */
#define MAX_QUESTMSG		256										/* 依頼の説明・台詞の欄のバイト数（終端含む） */
#define MAX_QUESTGOAL		128										/* 依頼の「いまの目的」の欄のバイト数（終端含む） */
#define MAX_QUESTINTRO		1024									/* 依頼の「導入のお話」の欄のバイト数（終端含む。NPC の台詞と同じ制御コード @0 @1 @2） */
#define MAX_QUESTLIST		16										/* ギルドの一覧に出す依頼の最大数 */
#define MAX_QUESTDONEBYTE	(MAX_QUEST / 8)							/* 一度きり依頼のクリア済みの印の大きさ（バイト） */
#define MAX_QUESTKILLTMP	4										/* 討伐依頼で数える敵の数（QUESTINFO の awKillStTmp） */
#define MAX_QUESTCLEAR		8										/* 達成時刻を覚える依頼の数（CHARINFO の awQuestClearID。直近の分だけ。古い順に押し出す） */
#define MAX_QUESTREPEATHOURS	8760								/* 再受注までの時間の上限（時間。1 年） */
#define MAX_QUESTKILLNEED	999										/* 討伐依頼の必要数の上限 */
#define MAX_QUESTDONESET	2										/* 依頼を完了した時に立てる印の数（QUESTINFO の awDoneSetFlag） */
#define MAX_STORY			256										/* 最大思い出の本のシナリオ数（シナリオ番号 wID は 1〜255） */
#define MAX_STORYFLAGRANGE	2										/* シナリオをやり直す時に消す印の範囲の数（STORYINFO の awFlagFrom・awFlagTo） */
#define MAX_STORYNUM		4										/* シナリオをやり直す時に 0 に戻す数値の数（STORYINFO の abyNum） */
#define MAX_STORYQUEST		4										/* シナリオをやり直す時に受け直せるようにする依頼の数（STORYINFO の awQuest） */
#define MAX_STORYTAKEITEM	8										/* シナリオをやり直す時に取り上げる持ち物の数（STORYINFO の awTakeItem） */
#define MAX_STORYCHEST		8										/* シナリオをやり直す時に開けた記録を戻す宝箱の数（STORYINFO の awTakeChest。「無し」は FLAG_NOBIT） */
#define MAX_STORYGOAL		8										/* シナリオの「いまの目的」の行の数（STORYINFO の aGoal。コマンド窓の「目的」に出る） */
#define QUESTNPC_NOSTEP		(0xFF)									/* 見えるNPCで「段を変えない」を表す値（byNextStep）、「どの段でも」を表す値（byStepMax） */

/* キャラのフラグ（ずっと残る印と数値）と、フラグで台詞を出し分ける会話データ。番号の割り振りは目安で、コードでは強制しない
   印: 1〜199 本筋 / 200〜599 地域 / 600〜899 お使い / 900〜1023 予備。数値も同じ考え方で 0〜127 */
#define MAX_FLAGBIT			1024									/* 印（ON/OFF）の数 */
#define MAX_FLAGBITBYTE		(MAX_FLAGBIT / 8)						/* 印の大きさ（バイト。abyFlag） */
#define MAX_FLAGNUM			128										/* 数値（0〜255）の数（abyFlagNum） */
#define MAX_FLAGNAME		96										/* 名前の欄のバイト数（UTF-8・終端含む。全角 20 字ほど） */
#define MAX_FLAGNAMEINFO	(MAX_FLAGBIT + MAX_FLAGNUM)				/* 名前表の最大件数（印と数値の番号ごとに 1 件まで。削除済みの枠も数える） */
#define MAX_CHESTNO			2048									/* 「印で変わるマス」の宝箱の番号の数（0〜2047。全マップ通しの番号） */
#define MAX_CHESTBYTE		(MAX_CHESTNO / 8)						/* 開けた宝箱の記録の大きさ（バイト。abyChestOpened） */
#define MAX_RECYCLEBOX		1024									/* リサイクル箱の番号の数（1〜1024。全マップ通しの番号。宝箱の番号とは別。0 は「無し」） */
#define QUEST_KILLTMP_NONE	(0xFFFF)								/* 討伐依頼で数える敵の「空き」（stTmp の id 0 のプヨンも数えられるよう 0 ではなくこれにする） */
#define FLAG_NOBIT			(0xFFFF)								/* 印の番号の「無し」（印 0 も使えるよう 0 ではなくこれにする） */
/* 印の番号（FLAG_NOBIT=無し）を、通信・保存用の「番号+1（0=無し）」にする・戻す。
   0 のままのデータが「印 0」の条件にならないようにするため */
inline WORD CharFlagToWire(WORD wFlag)
{
	return (wFlag < MAX_FLAGBIT) ? (WORD)(wFlag + 1) : (WORD)0;
}
inline WORD CharFlagFromWire(WORD wWire)
{
	return ((wWire >= 1) && (wWire <= MAX_FLAGBIT)) ? (WORD)(wWire - 1) : (WORD)FLAG_NOBIT;
}
/* 番号+1 の形のまま、範囲外だけ 0（無し）に直す */
inline WORD CharFlagWireFix(WORD wWire)
{
	return (wWire <= MAX_FLAGBIT) ? wWire : (WORD)0;
}
#define FLAG_NONUM			(0xFF)									/* 数値の番号の「無し」 */
#define MAX_TALK			1000									/* 会話セット番号の上限（番号は 1〜999。0 は使わない） */
#define MAX_SCENE			1000									/* 寸劇番号の上限（番号 wID は 1〜999。0 は「寸劇なし」） */
#define MAX_SCENEACTOR		8										/* 寸劇の役者の数（SCENEINFO の aActor） */
#define MAX_SCENESTEP		64										/* 寸劇の手順の数（SCENEINFO の aStep） */
#define MAX_SCENENAME		64										/* 寸劇の名前（管理用のメモ）の欄のバイト数（終端含む） */
#define SCENE_ACTOR_ALL		0xFF									/* 手順の役者の番号：全体（待つ手順など） */
#define SCENE_WAIT_MAX		60000									/* 寸劇の「待つ」の最大（ミリ秒） */
#define SCENE_EFFECT_RANGE_MAX	3										/* 寸劇の effect の広さの最大（3=7×7） */
#define MAX_TALKLINE		16										/* 1 つの会話セットの行数 */
#define MAX_TALKNEED		4										/* 行の「立っている必要のある印」「立っていてはいけない印」の数 */
#define MAX_TALKCOND		2										/* 行の数値の条件の数 */
#define MAX_TALKSET			2										/* 行の「話した後に立てる印」「消す印」の数 */
#define MAX_TALKACT			2										/* 行の「話した後の数値の動き」の数 */
#define MAX_TALKNAME		64										/* 会話セットの名前（管理用メモ）の欄のバイト数（終端含む） */
#define MAX_TALKMSG			1024									/* 台詞の欄のバイト数（終端含む）。1 セット（16 行）が通信の 1 パケットに収まる大きさ */
#define MAX_TALKNOMSG		128										/* 「いいえ」の返事の欄のバイト数（終端含む）。台詞より短くして、1 セット（16 行）が 1 パケットに収まるようにしてある */
#define TALK_NOMSG_DEFAULT	"そうですか。また声をかけてくださいね。"	/* 「いいえ」の返事が空の時の既定（行の話し手が分からないので、だれが言っても自然な一言） */
#define TALK_GIVE_GOLD_MAX	999999									/* 行で渡すお金（dwGiveGold）の上限（所持金の上限と同じ） */
#define TALK_GIVE_EXP_MAX	99999999								/* 行で渡す経験値（dwGiveExp）の上限（レベルの必要経験値より十分大きく、加算であふれない大きさ） */
#define TALK_VIEW_TIMEOUT	(60 * 1000)								/* 会話で印が動いた後の「見え直し・寸劇」を、台詞の窓が閉じるのを待って送るのを待つ時間（ミリ秒。過ぎたら窓が閉じていなくても送る） */
#define TALK_ASK_TIMEOUT	(60 * 1000)								/* 「はい・いいえ」の答えを待つ時間（ミリ秒。過ぎた答えは無視する） */
#define TALK_ASK_RANGE		2										/* 「はい・いいえ」に答える時、話しかけた NPC との間に許す距離（マス。話しかける時と同じ） */
#define MAX_SUBGAME_WARMEMBER	4									/* 戦場ゲーム最大参加人数 */

/* 入力できる長さ（表示幅。半角1文字=1、全角1文字=2）
 * 欄のバイト数は UTF-8 化（1文字が最大4バイト）に備えて広げてあるので、
 * 画面に収まる長さはこちらで決める */
#define MAX_CHARNAME_WIDTH		(MAX_CHARNAME - 1)						/* キャラ名（全角7文字） */
#define MAX_ITEMNAME_WIDTH		30										/* アイテム名 */
#define MAX_JOBNAME_WIDTH		30										/* 職業名 */
#define MAX_EQUNAME_WIDTH		30										/* 装備情報名 */
#define MAX_MAGICNAME_WIDTH		30										/* 魔法名 */
#define MAX_MAGICEXPLAIN_WIDTH	255										/* 魔法説明文 */
#define MAX_LENCHAREFC_WIDTH	14										/* 文字エフェクト */

/* 古い保存データの欄のバイト数（読み込み時の互換用） */
#define OLD_MAX_ITEMNAME		31										/* アイテム名（szName 列） */
#define OLD_MAX_LENCHAREFC		15										/* 文字エフェクト（szCharEfc 列） */

#define SENDHARTBEATTIME	10000									/* 接続チェック送信周期 */
#define DRAW_PARTS_X	7											/* マップ表示数(横) */
#define DRAW_PARTS_Y	7											/* マップ表示数(縦) */

#define MAPFLG_EVENT	(0x01)										/* マップフラグ(イベント) */
#define MAPFLG_ITEM		(0x02)										/* マップフラグ(アイテム) */

#define FLGCHARPOS_NOANIME	(0x01)									/* 移動アニメーション無し */

/* 処理中のフラグ */
#define CHARINFOFLG_MOVE		(0x01)								/* キャラフラグ：移動した */
#define CHARINFOFLG_DIRECTION	(0x02)								/* キャラフラグ：向き変更 */
#define CHARINFOFLG_SPEECH		(0x04)								/* キャラフラグ：発言した */
#define CHARINFOFLG_COMEFC		(0x08)								/* キャラフラグ：吹き出しが出る */
#define CHARINFOFLG_MOVEPARENT	(0x10)								/* キャラフラグ：前のキャラが動いた */
#define CHARINFOFLG_BTLCMD		(0x20)								/* キャラフラグ：戦闘コマンド表示中 */

/* 保存する用のフラグ */
#define CHARINFOSAVEFLG_FEMALE	(0x01)								/* キャラフラグ：性別:女 */

/* アイテム用のフラグ */
#define ITEMFLG_DROP			(0x01)								/* アイテムフラグ：捨てられない */
#define ITEMFLG_LOST			(0x02)								/* アイテムフラグ：使うとなくなる */
#define ITEMFLG_TRADE			(0x04)								/* アイテムフラグ：取り引き不可 */
#define ITEMFLG_IMPORTANT		(0x08)								/* アイテムフラグ：大事な物（手持ちではなく大事な物の欄に入る） */

#define CHARGHOST_DEFSPECTATOR (3)
#define DEFSPECTATOR_LEAVE     (255) /* CMD_TALKANSWER: dwTblID = 本人 */
#define CHARGHOST_NAMEONLY		(2)								/* byGhost: 体を描かず名前だけ見せる（目印用。1=半透明（霊）） */

/* マップ用のフラグ */
#define MAPFLG_EFECT			(0x01)								/* エフェクトを許可 */
#define MAPFLG_BATTLE			(0x02)								/* 戦闘モードを許可 */
#define MAPFLG_SUBGAME			(0x04)								/* サブゲームマップ */
#define MAPFLG_DARK				(0x08)								/* 暗闇 */
#define MAPFLG_SPEECH			(0x10)								/* マップ内放送 */
#define MAPFLG_MOVE				(0x20)								/* 移動系効果禁止 */
#define MAPFLG_MAGIC			(0x40)								/* 魔法禁止 */
#define MAPFLG_NOCHARLIGHT		(0x80)								/* キャラの灯り無し(マップの光源と明かりの道具だけで見える) */

/* アカウント状態 */
#define ACCSTATE_NORMAL			(0x00)								/* 通常状態 */
#define ACCSTATE_DISABLE		(0x01)								/* ログイン禁止中 */
#define ACCSTATE_ADMINON		(0x02)								/* 管理人業務中 */

/* すごろく */
#define SUBSUGOROKU_WAITTIME_JOIN	(60)							/* 待ち時間(参加受付) */
/* コマンド */
enum {
	CMD_CONNECT = 1,												/* 接続応答 */
	CMD_LOGINREQ,													/* ログイン要求 */
	CMD_LOGINRES,													/* ログイン応答 */
	CMD_CHGSTATE,													/* 状態遷移 */
	CMD_CHARINFO2,													/* キャラ情報通知2 */
	CMD_MAPINFO,													/* マップ情報通知 */
	CMD_MAPPARTSINFO,												/* マップパーツ情報通知 */
	CMD_CHGDIRECTION,												/* 向き変更要求 */
	CMD_CHARPOS,													/* キャラ座標通知 */
	CMD_CHARINFOREQ,				/* 10 */						/* キャラ情報要求 */
	CMD_SPEECH,														/* 発言通知 */
	CMD_ONLINE,														/* オンライン数通知 */
	CMD_HARTBEAT,													/* 生存確認 */
	CMD_COUNTEVENT,													/* イベント数通知 */
	CMD_EVENTPOS,													/* イベント座標通知 */
	CMD_CHECKEVENT,													/* イベントチェック要求 */
	CMD_CHGBGM,														/* BGM変更 */
	CMD_VIEWMSG,													/* メッセージ表示 */
	CMD_PLAYSOUND,													/* 効果音再生 */
	CMD_MAPMSG,						/* 20 */						/* メッセージ通知 */
	CMD_OPENDOOR,													/* 扉開け要求 */
	CMD_CHGCHARGRP,													/* 着せ替え要求 */
	CMD_CHGNAMESEX,													/* 名前と性別更新 */
	CMD_SYSMSG,														/* システムメッセージ */
	CMD_GMCALL,														/* 管理人呼び出し */
	CMD_CHARPUSH,													/* 押して要求 */
	CMD_COMEFC,														/* 吹き出し通知 */
	CMD_ERR,														/* エラー通知 */
	CMD_ADDSCORE,													/* 得点追加要求 */
	CMD_TALKRAND,					/* 30 */						/* 話してランダム要求 */
	CMD_STOPRAND,													/* 止まるかランダム切り替え */
	CMD_CEFINFO,													/* 吹き出し情報通知 */
	CMD_FADEINOUT,													/* フェードイン・アウト */
	CMD_ITEMINFO,													/* アイテム情報通知 */
	CMD_GETITEM,													/* アイテム取得 */
	CMD_CHARITEM,													/* 所持アイテム情報 */
	CMD_DROPITEM,													/* アイテム捨てる */
	CMD_USEITEM,													/* アイテム使う */
	CMD_MAPCHARINFO,												/* マップ内キャラ数通知 */
	CMD_NAMECOLOR,					/* 40 */						/* 名前の色設定 */
	CMD_SHOP,														/* 店情報 */
	CMD_EFC,														/* エフェクト情報更新 */
	CMD_EFCINFO,													/* エフェクト情報通知 */
	CMD_EFCREQ,														/* エフェクト発動 */
	CMD_TARGETCHAR,													/* ターゲット要求 */
	CMD_CHARSTATUSHP,												/* キャラステータス(HPのみ)通知 */
	CMD_CHARSTATUSGOLD,												/* キャラステータス(GOLDのみ)通知 */
	CMD_TARGETCHARPC,												/* ついていく要求 */
	CMD_ADDCHAREFC,													/* 文字エフェクト追加 */	
	CMD_CHGEQU,						/* 50 */						/* 装備変更 */
	CMD_CHGMAPCOLOR,												/* マップ色変換 */
	CMD_LEAVEITEM,													/* アイテム預ける */
	CMD_LEAVEITEMGET,												/* 預けてるアイテム取得 */
	CMD_COUNTSUBGAME,												/* サブゲーム数通知 */
	CMD_SUBSTATUS,													/* サブステータス情報 */
	CMD_SUBGAME,													/* サブゲーム用コマンド */
	CMD_TRADE,														/* 取り引きコマンド */
	CMD_TRADEINFO,													/* 取り引き情報 */
	CMD_TRADEPROC,													/* 取り引き決定 */
	CMD_SYSMSG2,					/* 60 */						/* ID指定システムメッセージ */
	CMD_LEAVEGOLD,													/* お金預ける */
	CMD_LEAVEGOLDGET,												/* 預けてるお金取得 */
	CMD_SETSTARTPOS,												/* 復活座標設定 */
	CMD_CHGPASSWORD,												/* パスワード変更 */
	CMD_CHGCHARGRPBACK,												/* キャラ画像記録 */
	CMD_MSGCMD,														/* メッセージコマンド */
	CMD_PARTY,														/* 仲間コマンド */
	CMD_CHARSTATUSHPMANA,											/* キャラステータス(HPとMANA)通知 */
	CMD_JOBCHG,														/* 職業変更 */
	CMD_USEMAGIC,					/* 70 */						/* 魔法使用 */
	CMD_TARGETCHG,													/* ターゲット変更要求 */
	CMD_SHOPBUY,													/* アイテム購入 */
	CMD_DIFENCE,													/* 防御 */
	CMD_THROWSNOW,													/* 雪を投げる */
	CMD_EFECTCHG,													/* エフェクト変更 */
	CMD_RESURRECTION,												/* 蘇生 */
	CMD_REQ_ATTACK,													/* 攻撃要求 */
	CMD_MAIN_CHAR,													/* キャラ系コマンド */
/* 以下、管理者用コマンド CMD_MAPPARTSADD より上には置かない事。判別に使ってるので。 */
	CMD_MAPPARTSADD,												/* マップパーツ追加 */
	CMD_CHARSTATUS,													/* キャラステータス通知 */
	CMD_MAPPARTS,													/* マップパーツ更新 */
	CMD_MAPPARTSRELOAD,												/* マップパーツ更新要求 */
	CMD_MAPPARTSADDANIME,											/* マップパーツアニメ追加 */
	CMD_ADDMAP,														/* マップ追加 */
	CMD_MAPMSGREQ,													/* メッセージ要求 */
	CMD_CHGMSG,														/* メッセージ更新 */
	CMD_CHARINFO,													/* キャラ情報通知 */
	CMD_CHGMAP,						/* 10 */						/* マップ書き換え */
	CMD_ADDDELMAP,													/* マップ幅増減 */
	CMD_SAVEMAP,													/* マップ保存 */
	CMD_CHGMAPINFO,													/* マップ情報更新 */
	CMD_EVENTADD,													/* イベント情報追加 */
	CMD_EVENTGET,													/* イベント情報取得 */
	CMD_CHGEVENT,													/* イベント情報更新 */
	CMD_ADDCHAR,													/* キャラ追加 */
	CMD_BANCHAR,													/* キャラ強制ログオフ */
	CMD_ADDMSG,														/* メッセージ追加 */
	CMD_MSG,						/* 20 */						/* メッセージ更新 */
	CMD_MAPMOVE,													/* マップ移動 */
	CMD_DELCHAR,													/* キャラ削除 */
	CMD_ACCADD,														/* アカウント追加 */
	CMD_GETACC,														/* アカウント名・パスワード取得 */
	CMD_CHGACC,														/* アカウント名・パスワード更新 */
	CMD_GETACCINFO,													/* アカウント情報要求 */
	CMD_CHGACCSTATE,												/* アカウント状態更新 */
	CMD_CLIVERSION,													/* クライアントバージョン通知 */
	CMD_CHGCEF,														/* 吹き出し情報更新 */
	CMD_CHGADMINON,					/* 30 */						/* 管理人ON/OFF通知 */
	CMD_ADDITEM,													/* アイテム追加 */
	CMD_CHGITEM,													/* アイテム情報更新 */
	CMD_REQCHARITEM,												/* 所持アイテム情報要求 */
	CMD_PLAYSOUNDALL,												/* 効果音放送 */
	CMD_SVRINFO,													/* サーバー情報 */
	CMD_ADDSHOP,													/* 店追加要求 */
	CMD_CHGSHOP,													/* 店情報更新 */
	CMD_ADDEFC,														/* エフェクト追加 */
	CMD_CHGEFC,														/* エフェクト更新 */
	CMD_REQCHARSTATUS,				/* 40 */						/* ステータス情報要求 */
	CMD_STTMPLATE,													/* ステータステンプレート情報 */
	CMD_SUBGAMEGET,													/* サブゲーム情報取得 */
	CMD_SUBGAMEADD,													/* サブゲーム情報追加 */
	CMD_SUBGAMEINFO,												/* サブゲーム情報通知 */
	CMD_SUBGAMEINFOALL,												/* 全サブゲーム情報通知 */
	CMD_LEAVEINFOGET,												/* 預かり所情報取得 */
	CMD_LEAVEINFO,													/* 預かり所情報 */
	CMD_ACC_SEARCH,													/* アカウント検索 */
	CMD_ADMINWINDOW,												/* 管理者ウィンドウ表示 */
	CMD_JOBINFO,													/* 職業情報 */
	CMD_JOBINFOREQ,					/* 50 */						/* 職業情報要求 */
	CMD_MAGICINFO,													/* 魔法情報 */
	CMD_MAGICINFOREQ,												/* 魔法情報要求 */
	CMD_MAGICUSERINFO,												/* 魔法利用者情報 */
	CMD_MAGICUSERINFOREQ,											/* 魔法利用者情報要求 */
	CMD_EQUUSERINFO,												/* 装備職業情報 */
	CMD_EQUUSERINFOREQ,												/* 装備職業情報要求 */
/* 以下、ブラウザ版のアカウント関係（管理者用ではないが、番号をずらさないよう最後に足す） */
	CMD_WEBACCOUNT,													/* ブラウザ版のアカウント関係 */
/* 以下、管理者用（CMD_WEBACCOUNT より後ろに足す） */
	CMD_ADMINUNDO,													/* 管理者画面の「元に戻す」 */
/* 以下、プレイヤー用（番号をずらさないよう最後に足す。管理者用の判定から外すこと） */
	CMD_REQ_GUARD,													/* 構え(防御)の開始・終了 */
	CMD_HASTE,														/* 加速の状態通知(サーバー→本人) */
	CMD_MAKERINFO,													/* 作り手情報(サーバー→クライアント) */
	CMD_RECIPEINFO,													/* レシピ情報(サーバー→クライアント) */
	CMD_RECIPEMAKE,													/* レシピで作ってもらう(クライアント→サーバー。結果はサーバー→クライアント) */
	CMD_BATTLEMODE,													/* 戦闘モードの切り替え通知(クライアント→サーバー。傭兵が見る) */
/* 以下、管理者用（CMD_MAPPARTSADD 以上は自動で管理者専用になる。CMD_RECIPEMAKE より後ろに足す） */
	CMD_NPCROUTE,													/* NPCの巡回ルート */
/* 以下、プレイヤー用（サーバー→本人だけ。サーバーは受け取らない） */
	CMD_TOWNWARP,													/* 町転送の行き先一覧(サーバー→本人) */
/* 以下、プレイヤー用（ギルドの仕事依頼。CMD_QUEST はクライアント→サーバーも受ける。管理者用の判定から外すこと） */
	CMD_QUEST,														/* ギルドの仕事依頼（一覧・受ける・取り消す・渡す。結果はサーバー→クライアント） */
	CMD_QUESTSTATE,													/* 依頼の進み具合(サーバー→本人。自分と仲間の依頼と、自分の物語の目的) */
	CMD_SORTITEM,													/* 道具欄・預かり所の並べ替え（クライアント→サーバー。結果は CMD_CHARITEM・CMD_LEAVEITEMGET で返る） */
	CMD_LEAVEITEMDISPOSE,											/* 預かり所の品を引き取らずに売る・捨てる（クライアント→サーバー。結果は CMD_LEAVEITEMGET で返る） */
	CMD_CHARBUFF,													/* 攻撃力・守備力アップの残り時間(サーバー→本人とパーティの仲間。サーバーは受け取らない) */
/* 以下、管理者用（CMD_MAPPARTSADD 以上は自動で管理者専用になる。CMD_CHARBUFF より後ろに足す） */
	CMD_ADMINSPACE,													/* 管理者の空間の切り替え（空間の一覧・切り替え。結果はサーバー→クライアント） */
	CMD_ADMINQUEST,													/* 管理者ウィンドウのギルドの依頼の編集（一覧・書き込み。結果はサーバー→クライアント） */
	CMD_ADMINRESURRECT,												/* 管理者ウィンドウからキャラをHP満タンで蘇生（CMDPARA_DATA1 の dwTblID が相手） */
/* 以下、プレイヤー用（CMD_MAGICKEY はクライアント→サーバーも受ける。管理者用の判定から外すこと） */
	CMD_MAGICKEY,													/* 特技ショートカットの登録（変更はクライアント→サーバー、ログイン時の全枠はサーバー→本人） */
	CMD_TALKMSG,													/* 会話データで選ばれた台詞(サーバー→本人だけ。サーバーは受け取らない) */
/* 以下、管理者用（CMD_MAPPARTSADD 以上は自動で管理者専用になる。CMD_TALKMSG より後ろに足す） */
	CMD_ADMINFLAGNAME,												/* 管理者ウィンドウのフラグの名前表の編集（一覧・書き込み。結果はサーバー→クライアント） */
	CMD_ADMINTALK,													/* 管理者ウィンドウの会話データの編集（一覧・書き込み。結果はサーバー→クライアント） */
	CMD_ADMINCHARFLAG,												/* 管理者ウィンドウのキャラのフラグの取得・変更（結果はサーバー→クライアント） */
/* 以下、プレイヤー用（取引所。クライアント→サーバーも受ける。管理者用の判定から外すこと） */
	CMD_MARKETLIST,													/* 取引所の一覧（要求はクライアント→サーバー、一覧はサーバー→クライアント） */
	CMD_MARKETPUT,													/* 取引所に出品する（クライアント→サーバー。結果はサーバー→クライアント） */
	CMD_MARKETBUY,													/* 取引所で買う（クライアント→サーバー。結果はサーバー→クライアント） */
	CMD_MARKETTAKEBACK,												/* 取引所の自分の出品を引き取る（クライアント→サーバー。結果はサーバー→クライアント） */
	CMD_MARKETGOLDGET,												/* 取引所に貯まった売上を受け取る（クライアント→サーバー。結果はサーバー→クライアント） */
/* 以下、管理者用（CMD_MAPPARTSADD 以上は自動で管理者専用になる。CMD_MARKETGOLDGET より後ろに足す） */
	CMD_ADMINSTORY,													/* 管理者ウィンドウの思い出の本の編集（一覧・書き込み。結果はサーバー→クライアント） */
/* 以下、プレイヤー用（クライアント→サーバーも受ける。管理者用の判定から外すこと） */
	CMD_TALKANSWER,													/* 会話データの「はい・いいえ」の答え（クライアント→サーバー。CMDPARA_DATA1 の byData=1 がはい・0 がいいえ、dwTblID=話しかけた NPC。サッカー受付の項目メニュー（台詞末尾の @m）への答えだけ、byData は選んだ番号（0 始まり）。返事はサーバー→本人の CMD_TALKMSG） */
/* 以下、管理者用（CMD_MAPPARTSADD 以上は自動で管理者専用になる。CMD_TALKANSWER より後ろに足す） */
	CMD_ADMINVIEWALL,												/* 管理者ウィンドウの「印で隠れたNPCも表示」の切り替え（クライアント→サーバー。CMDPARA_DATA1 の byData=1 がオン・0 がオフ。保存しない） */
	CMD_ADMINFLAGGROUP,												/* 管理者ウィンドウのフラグのグループの編集（一覧・書き込み。結果はサーバー→クライアント） */
/* 以下、プレイヤー用（サーバー→本人だけ。サーバーは受け取らない） */
	CMD_MAPSWAP,													/* 印で変わるマスの、その人の分の差し替え一覧（サーバー→本人だけ。CMDPARA_MAPSWAP） */
/* 以下、プレイヤー用（リサイクルボックス。クライアント→サーバーも受ける。管理者用の判定から外すこと） */
	CMD_RECYCLELIST,												/* リサイクルボックスの中身（要求はクライアント→サーバー、一覧はサーバー→クライアント） */
	CMD_RECYCLEPUT,													/* リサイクルボックスに入れる（クライアント→サーバー。結果はサーバー→クライアント） */
	CMD_RECYCLETAKE,												/* リサイクルボックスからもらう（クライアント→サーバー。結果はサーバー→クライアント） */
	CMD_RECYCLECLOSE,												/* リサイクルボックスの窓を閉じた（クライアント→サーバー。箱を閉じた絵に戻す） */
/* 以下、管理者用（CMD_MAPPARTSADD 以上は自動で管理者専用になる。CMD_RECYCLECLOSE より後ろに足す） */
	CMD_ADMINCHEST,													/* 管理者ウィンドウのキャラの開けた宝箱の記録（全宝箱の一覧・取得・変更。結果はサーバー→クライアント） */
	CMD_ADMINSWAP,													/* 管理者ウィンドウの「印で変わるマス・宝箱」（いまいるマップの差し替え表の取得・足す・直す・消す。結果はサーバー→クライアント） */
/* 以下、プレイヤー用（付与。管理者用の判定から外すこと） */
	CMD_AFFIXINFO,													/* 付与表の1行(サーバー→クライアント。ログイン時と変更時) */
	CMD_ITEMDERIVE,													/* 派生アイテム表の行(サーバー→クライアント。ログイン時と新しく振った時) */
	CMD_APPRAISE,													/* 鑑定屋で鑑定してもらう(クライアント→サーバー。結果はサーバー→クライアント) */
	CMD_DUNGEONMAP,													/* テーマで作った気まぐれダンジョンの探索マップ用の情報(共有差分は双方向。CMDPARA_DUNGEONMAP。マップ情報の直後と作り直した直後に送る) */
	CMD_DUNGEONSEL,													/* 番外編ダンジョンの入口で入る姿（テンプレート）を選ぶ(CMDPARA_DUNGEONSEL。一覧を開く・閉じるはサーバー→クライアント、選ぶ・やめるはクライアント→サーバー。プレイヤー用) */
/* 以下、プレイヤー用（サーバー→本人だけ。サーバーは受け取らない） */
	CMD_DGDEFSTATUS,												/* 番外編の拠点防衛の状態（拠点HP・波・残り秒・残り敵数。CMDPARA_DGDEFSTATUS） */
	CMD_DGDEFMAP,													/* 番外編の拠点防衛の全体地図（範囲・拠点・泉・仲間と敵の位置。CMDPARA_DGDEFMAP。サーバー→組の全員） */
	CMD_DGSTATUS,													/* 番外編ダンジョン（拠点防衛以外）の状況パネル（題・残り敵数・経過秒・目標。CMDPARA_DGSTATUS。サーバー→組の全員） */
/* 以下、プレイヤー用（落ち物パズル。CMD_PUZZLEKEY はクライアント→サーバーも受ける。管理者用の判定から外すこと） */
	CMD_PUZZLEKEY,													/* 落ち物パズルのキー入力（クライアント→サーバー。CMDPARA_PUZZLEKEY の byData が PUZZLEKEY_*、dwTblID=本人、dwSerial=連番） */
	CMD_PUZZLESTATE,												/* 落ち物パズルの盤面・操作中の落ち物・得点（サーバー→座っている人・対戦相手・台の近くの人。CMDPARA_PUZZLESTATE） */
	CMD_PUZZLESE,												/* 落ち物パズルの効果音（サーバー→台の近くの人。CMDPARA_PUZZLESE。盤面が見える距離にいる人だけに届く） */
/* 以下、プレイヤー用（ピンボール。CMD_PINBALLKEY はクライアント→サーバーも受ける。管理者用の判定から外すこと） */
	CMD_PINBALLKEY,													/* ピンボールのキー入力（クライアント→サーバー。CMDPARA_PINBALLKEY の byData が PINBALLKEY_*、dwTblID=本人、dwSerial=連番） */
	CMD_PINBALLSTATE,												/* ピンボールのボール・フリッパー・得点・残り球（サーバー→座っている人・台の近くの人。CMDPARA_PINBALLSTATE） */
/* 以下、プレイヤー用（迷路対戦。CMD_MAZEKEY はクライアント→サーバーも受ける。管理者用の判定から外すこと） */
	CMD_MAZEKEY,													/* 迷路対戦の操作（クライアント→サーバー。CMDPARA_MAZEKEY の byAct が MAZEACT_*） */
	CMD_MAZESTATE,													/* 迷路対戦の盤面・コマ・壁（サーバー→座っている人・台の近くの人。CMDPARA_MAZESTATE） */
/* 以下、プレイヤー用（SBOじゃん。CMD_JANKEY はクライアント→サーバーも受ける。管理者用の判定から外すこと） */
	CMD_JANSTATE,													/* SBOじゃんの卓の状態（サーバー→座っている人・卓の近くの人。受取人ごとに作る。CMDPARA_JANSTATE） */
	CMD_JANKEY,														/* SBOじゃんの操作（クライアント→サーバー。CMDPARA_JANKEY。byAct が JAN_ACT_*） */
/* 以下、管理者用（CMD_MAPPARTSADD 以上は自動で管理者専用になる。CMD_JANKEY より後ろに足す） */
	CMD_ADMINTRIALROOM,												/* 管理者ウィンドウのお試し個室の編集（一覧・書き込み。結果はサーバー→クライアント） */
/* 以下、プレイヤー用（土地取りすごろく。サーバー→遊んでいる人と観戦者のみ。クライアントは送らない） */
	CMD_LANDSTATE,												/* 土地取りすごろくの盤の状態（各マスの持ち主・各自の所持金・周回・手番。CMDPARA_LANDSTATE） */
/* 以下、プレイヤー用（BOT宣言。クライアント→サーバーのみ。公式クライアントは送らない。管理者用の判定から外すこと） */
	CMD_BOTDECLARE,												/* BOT宣言（ゲームに入る前に送る。以後その接続のキャラは BOT 扱い。CMDPARA_BOTDECLARE） */
/* 以下、プレイヤー用（マップの時間帯・季節。サーバー→そのマップにいる全員のみ。クライアントは送らない） */
	CMD_MAPLOOK,												/* マップの時間帯・季節の切り替え通知（MAPINFO 全体を送り直さずこれだけ送る。CMDPARA_MAPLOOK） */
/* 以下、プレイヤー用（印・数値で変わる範囲＝レイヤー。サーバー→本人だけ。クライアントは送らない） */
	CMD_MAPLAYER,												/* いま効いているレイヤーの一覧（その人の分。直後に CMD_MAPSWAP が続く。CMDPARA_MAPLAYER） */
/* 以下、プレイヤー用（ピンボールの効果音。サーバー→台の近くの人のみ。クライアントは送らない） */
	CMD_PINBALLSE,												/* ピンボールの効果音（サーバー→台の近くの人。CMDPARA_PINBALLSE。盤が見える距離にいる人だけに届く） */
/* 以下、プレイヤー用（画面だけの寸劇。サーバー→本人だけ。クライアントは送らない） */
	CMD_SCENE,													/* 寸劇（その人の画面の中だけで役者が動く演出。会話の行が使われた時、台詞の後に本人にだけ届く。CMDPARA_SCENE） */
/* 以下、プレイヤー用（会話の窓を閉じた知らせ。クライアント→サーバー。管理者用の判定から外すこと） */
	CMD_TALKCLOSE,												/* 会話データの台詞の窓を閉じた（クライアント→サーバー。CMDPARA_DATA1 の dwTblID=本人。サーバーは、会話で印・数値が動いた時に保留していた「見え直し（印で見えるNPC・マス・レイヤー・目的）と寸劇」を、これを受けて本人に送る。送らない古いクライアントは、歩いた・マップを移った・TALK_VIEW_TIMEOUT 経ったときに送る。byData=1 は台詞の途中の制御コード @v の「ここで反映」で、保留を今送ってもらう。サーバーは送った後、返事として本人に CMD_TALKCLOSE（byData=1。保留が無くても返す）を送る＝送り終えた合図。クライアントは合図と寸劇の終わりを待って台詞の続きを流す） */
	CMD_MAX
};

/* キャラ系コマンド */
enum {
	CMDCHAR_NONE = 0,
	CMDCHAR_STATEINFO,												/* 状態通知 */
	CMDCHAR_TAIL,													/* ついていく要求 */
	CMDCHAR_MAX
};

/* サブゲーム[爆弾ゲーム]用コマンド */
enum {
	CMDSUBBOMB_SETBOMB = 1,											/* 爆弾設置 */
	CMDSUBBOMB_TIME,												/* 残り時間通知 */
	CMDSUBBOMB_INFO,												/* 設定 */
	CMDSUBBOMB_START,												/* 試合開始 */
	CMDSUBBOMB_STOP,												/* 試合中止 */
	CNDSUBBOMB_GETITEM,												/* アイテム取得 */
	CNDSUBBOMB_REMOCON,												/* リモコン使用 */
};

/* サブゲーム[迷路]用コマンド */
enum {
	CMDSUBBOMB_MAZERENEW = 1,										/* 迷路作成 */
};

/* サブゲーム[ダンジョン]用コマンド */
enum {
	CMDSUBBOMB_DUNGEONRENEW = 1,									/* ダンジョン作成 */
	CMDSUBBOMB_DUNGEONREBUILDNOW,									/* 日替わりダンジョンを今すぐ作り直す（中の組は外へ戻し、新しいランダムなシードで作る） */
};

/* サブゲーム[戦場ゲーム]用コマンド */
enum {
	CMDSUBWAR_CHGSTATE = 1,										/* 状態遷移 */
	CMDSUBWAR_SELECTTEAM,										/* チーム選択 */
	CMDSUBWAR_QUIT,												/* ゲームから抜ける */
	CMDSUBWAR_SELECTRULE,										/* ルール選択 */
	CMDSUBWAR_SELECTJOB,										/* 職業選択 */
	CMDSUBWAR_SELECTTURN,										/* 順番選択 */
	CMDSUBWAR_WAIT,												/* 待機 */
	CMDSUBWAR_ATACK,											/* 攻撃 */
	CMDSUBWAR_DIFENCE,											/* 防御 */
	CMDSUBWAR_MAGIC,											/* 魔法 */
	CMDSUBWAR_MAGIC_TARGET,										/* 対象者一覧 */
};

/* サブゲーム[すごろく]用コマンド */
enum {
	CMDSUBSUGOROKU_CHGSTATE = 1,								/* 状態遷移 */
	CMDSUBSUGOROKU_JOINMODE,									/* 参加モード */
	CMDSUBSUGOROKU_QUIT,										/* ゲームから抜ける */
	CMDSUBSUGOROKU_DICE,										/* サイコロ振る */
	CMDSUBSUGOROKU_MSG,											/* メッセージ */
	CMDSUBSUGOROKU_LANDBUY,										/* 土地取り：空き地を買うかの返事（クライアント→サーバー。byData=1 買う・0 やめる） */
};

/* 戦場ゲーム：参加人数 */
enum {
	SUBGAME_WAR_MEMBER_3 = 0,									/* ３人 */
	SUBGAME_WAR_MEMBER_4,										/* ４人 */
};

/* 戦場ゲーム：ゲーム状態 */
enum {
	SUBGAME_WAR_STATE_INIT = 0,									/* 初期状態 */
	SUBGAME_WAR_STATE_CLEAN,									/* 初期化 */
	SUBGAME_WAR_STATE_READY,									/* 準備完了 */
	SUBGAME_WAR_STATE_JOIN,										/* 参加者募集中 */
	SUBGAME_WAR_STATE_SELECTTEAM,								/* チーム選択 */
	SUBGAME_WAR_STATE_SELECTRULE,								/* ルール選択 */
	SUBGAME_WAR_STATE_SELECTJOB,								/* 職業選択 */
	SUBGAME_WAR_STATE_SELECTTURN,								/* 順番設定 */
	SUBGAME_WAR_STATE_GAMEPREPARE,								/* 試合準備 */
	SUBGAME_WAR_STATE_GAME,										/* 試合中 */
	SUBGAME_WAR_STATE_WAIT,										/* 他のプレイヤー待ち */
	SUBGAME_WAR_STATE_TURN,										/* 行動選択 */
	SUBGAME_WAR_STATE_TURNCONTINUE,								/* 行動選択続行 */
	SUBGAME_WAR_STATE_SELECTDIFENCE,							/* 防御行動選択 */
	SUBGAME_WAR_STATE_WAITMAGICINFO,							/* 魔法対象者一覧待ち */
	SUBGAME_WAR_STATE_SELECTMAGICTARGET,						/* 魔法対象者選択 */
	SUBGAME_WAR_STATE_QUIT,										/* 終了 */
};

/* 戦場ゲーム：職業 */
enum {
	SUBGAME_WAR_JOB_FIGHTER = 0,								/* 戦士 */
	SUBGAME_WAR_JOB_MARTIAL,									/* 武道家 */
	SUBGAME_WAR_JOB_WITCH,										/* 魔法使い */
	SUBGAME_WAR_JOB_PRIEST,										/* 僧侶 */
	SUBGAME_WAR_JOB_MAX
};

/* 戦場ゲーム：防御行動 */
enum {
	SUBGAME_WAR_DIFENCE_NORMAL = 0,								/* 通常防御 */
	SUBGAME_WAR_DIFENCE_AVOID,									/* 見切り */
	SUBGAME_WAR_DIFENCE_PASSIVE,								/* 受け身 */
	SUBGAME_WAR_DIFENCE_COUNTER,								/* カウンター */
	SUBGAME_WAR_DIFENCE_MAGICCOUNTER,							/* 魔法跳ね返し */
};

/* 戦場ゲーム：魔法 */
enum {
	SUBGAME_WAR_MAGIC_NONE = 0,
	SUBGAME_WAR_MAGIC_FIRE,										/* 炎 */
	SUBGAME_WAR_MAGIC_QURE,										/* 回復 */
	SUBGAME_WAR_MAGIC_RESUSCITATION,							/* 蘇生 */
};

/* すごろく：ルール */
enum {
	SUBGAME_SUGOROKU_RULE_GOAL_STOP = 0,						/* ゴール(ぴったり) */
	SUBGAME_SUGOROKU_RULE_GOAL_NONSTOP,							/* ゴール(通過) */
	SUBGAME_SUGOROKU_RULE_LAND,									/* 土地取り（周回型。ロジックは common/LandSugoroku.h・docs/land-sugoroku.md） */
	SUBGAME_SUGOROKU_RULE_MAX
};

/* すごろく：イベント */
enum {
	SUBGAME_SUGOROKU_EVENT_NONE = 0,
	SUBGAME_SUGOROKU_EVENT_START,								/* スタート */
	SUBGAME_SUGOROKU_EVENT_GOAL,								/* ゴール */
	SUBGAME_SUGOROKU_EVENT_GO,									/* 進む */
	SUBGAME_SUGOROKU_EVENT_BACK,								/* 戻る */
	SUBGAME_SUGOROKU_EVENT_BACKSTART,							/* スタートに戻る */
	SUBGAME_SUGOROKU_EVENT_WAIT,								/* 休み */
	SUBGAME_SUGOROKU_EVENT_MAX
};

/* すごろく：パーツ */
enum {
	SUBGAME_SUGOROKU_PARTS_NONE = 0,							/* 何もなし */
	SUBGAME_SUGOROKU_PARTS_EVENT,								/* イベント */
	SUBGAME_SUGOROKU_PARTS_BACKSTART,							/* スタートに戻る */
	SUBGAME_SUGOROKU_PARTS_GO_1,								/* 1マス進む */
	SUBGAME_SUGOROKU_PARTS_GO_2,								/* 2マス進む */
	SUBGAME_SUGOROKU_PARTS_GO_3,								/* 3マス進む */
	SUBGAME_SUGOROKU_PARTS_GO_4,								/* 4マス進む */
	SUBGAME_SUGOROKU_PARTS_GO_5,								/* 5マス進む */
	SUBGAME_SUGOROKU_PARTS_GO_6,								/* 6マス進む */
	SUBGAME_SUGOROKU_PARTS_BACK_1,								/* 1マス戻る */
	SUBGAME_SUGOROKU_PARTS_BACK_2,								/* 2マス戻る */
	SUBGAME_SUGOROKU_PARTS_BACK_3,								/* 3マス戻る */
	SUBGAME_SUGOROKU_PARTS_BACK_4,								/* 4マス戻る */
	SUBGAME_SUGOROKU_PARTS_BACK_5,								/* 5マス戻る */
	SUBGAME_SUGOROKU_PARTS_BACK_6,								/* 6マス戻る */
	SUBGAME_SUGOROKU_PARTS_WAIT,								/* 1回休み */
	SUBGAME_SUGOROKU_PARTS_MAX
};

/* すごろく：ゲーム状態 */
enum {
	SUBGAME_SUGOROKU_STATE_INIT = 0,							/* 初期状態 */
	SUBGAME_SUGOROKU_STATE_CLEAN,								/* 初期化 */
	SUBGAME_SUGOROKU_STATE_READY,								/* 準備完了 */
	SUBGAME_SUGOROKU_STATE_JOIN,								/* 参加者募集中 */
	SUBGAME_SUGOROKU_STATE_JOINMODE,							/* 参加モード選択 */
	SUBGAME_SUGOROKU_STATE_COMMAND,								/* 行動選択 */
	SUBGAME_SUGOROKU_STATE_IDLE,								/* 平常状態 */
	SUBGAME_SUGOROKU_STATE_MOVE,								/* 移動中 */
	SUBGAME_SUGOROKU_STATE_WAIT,								/* 待ち状態 */
	SUBGAME_SUGOROKU_STATE_GOAL,								/* ゴール後の後処理状態 */
	SUBGAME_SUGOROKU_STATE_LANDBUY,								/* 土地取り：空き地を買うかの返事待ち（サーバー側だけの状態。クライアントへは送らない） */
};

/* 取り引きコマンド */
enum {
	CMDTRADE_IN = 1,												/* 取り引き開始 */
	CMDTRADE_OUT,													/* 取り引き終了 */
};

/* 仲間コマンド */
enum {
	CMDPARTY_JOIN = 1,												/* 誘う */
	CMDPARTY_JOINOK,												/* 参加する */
	CMDPARTY_JOINNO,												/* 参加しない */
	CMDPARTY_BREAKUP,												/* 解散 */
	CMDPARTY_BREAK,													/* 抜ける */
	CMDPARTY_JOINCANCEL,											/* 応答拒否 */
	CMDPARTY_NOTIFY,												/* 通知 */
	CMDPARTY_GOLD,													/* 分配方法 */
	CMDPARTY_MERCOUT,												/* 雇っている傭兵と別れる */
};

/* お金分配方法 */
enum {
	PARTYGOLD_TARGET = 0,											/* 止めをさしたプレイヤー */
	PARTYGOLD_ALL,													/* 全員で分配 */
	PARTYGOLD_MAX,
};

/* エラーコード */
enum {
	SBOERR_NONE = 0,
	SBOERR_NAME,													/* 名前がすでに登録されている */
};

/* ステータステンプレート情報コマンド種別 */
enum {
	CMDSTTMPLATETYPE_ADD = 0,										/* 追加 */
	CMDSTTMPLATETYPE_CHG,											/* 更新 */
	CMDSTTMPLATETYPE_ALL,											/* 全て更新 */
};

/* 管理権限レベル */
enum {
	ADMINLV_USER = 0,												/* 一般ユーザー */
	ADMINLV_ADMINISTRATOR,											/* 全て許可 */
};

/* キャラ状態 */
enum {
	CHARSTATE_LOGOFF = 0,											/* ログオフ状態 */
	CHARSTATE_MOVE,													/* 歩き中 */
	CHARSTATE_DEAD,													/* 死亡中 */
};

/* 酔っ払いレベル */
enum {
	CHARSTATEDRUNK_NONE = 0,										/* 平常 */
	CHARSTATEDRUNK_DRANKARD,										/* 陶酔 */
	CHARSTATEDRUNK_COMA,											/* 泥酔 */
	CHARSTATEDRUNK_COMA2,											/* 狂酔 */
	CHARSTATEDRUNK_MAX
};

/* ゲーム状態 */
enum {
	GAMESTATE_LOGOFF = 0,										/* ログオフ状態 */
	GAMESTATE_LOGO,												/* ロゴ表示中 */
	GAMESTATE_TITLE,											/* タイトル表示中 */
	GAMESTATE_LOGIN,											/* ログイン画面 */
	GAMESTATE_CONNECTLOST,										/* 接続途切れた状態 */
	GAMESTATE_MOVE,												/* 歩き中 */
	GAMESTATE_NPC,												/* NPCとして歩き中 */
};

/* キャラグラフィック種別(メイン) */
enum {
	CHARGRP_MAIN_NORMAL = 0,									/* 標準 */
	CHARGRP_MAIN_SUBWAR,										/* サブゲーム：戦場ゲーム */
	CHARGRP_MAIN_1632,											/* 横16縦32サイズ */
	CHARGRP_MAIN_3232,											/* 横32縦32サイズ */
	CHARGRP_MAIN_4848,											/* 横48縦48サイズ */
};

/* キャラグラフィック種別(サブ：戦場ゲーム) */
enum {
	CHARGRP_SUBWAR_SUB_NORMAL = 0,								/* 標準 */
	CHARGRP_SUBWAR_SUB_DEAD,									/* やられ中 */
	CHARGRP_SUBWAR_SUB_NORMAL2,									/* 標準(暗いほう) */
	CHARGRP_SUBWAR_SUB_DEAD2,									/* やられ中(暗いほう) */
};

/* 音楽/効果音ID */
enum {
	SOUND_OK = 1,												/* 決定 */
	SOUND_BLOCK,												/* 衝突 */
	SOUND_MOVE,													/* 移動 */
	SOUND_MSG,													/* メッセージ */
	SOUND_DOWN,					/* 5 */							/* 落ちる */
	SOUND_DOOR,													/* 扉 */
	SOUND_BOX,													/* 宝箱 */
	SOUND_LVUP,													/* レベルアップ */
	SOUND_WC,													/* トイレ流す */
	SOUND_ATACK1,				/* 10 */						/* こちら攻撃 */
	SOUND_ATACK2,												/* 会心の一撃 */
	SOUND_ATACK3,												/* あちら攻撃 */
	SOUND_DAMAGE,												/* ダメージ */
	SOUND_MAGIC,												/* 呪文 */
	/* これ以上前にBGMは追加しない事 */
	SOUND_MIDI_BATTLE1,			/* 15 */
	SOUND_MIDI_BOSS1,
	SOUND_MIDI_BOSS2,
	SOUND_MIDI_CASTLE1,
	SOUND_MIDI_CASTLE2,
	SOUND_MIDI_CASTLE3,			/* 20 */
	SOUND_MIDI_CHURCH1,
	SOUND_MIDI_CHURCH2,
	SOUND_MIDI_CLIMAX,
	SOUND_MIDI_FIELD1,
	SOUND_MIDI_FIELD2,			/* 25 */
	SOUND_MIDI_FIELD3,
	SOUND_MIDI_FIELD4,
	SOUND_MIDI_FIELD5,
	SOUND_MIDI_FIELD6,
	SOUND_MIDI_LASTBATTLE,		/* 30 */
	SOUND_MIDI_MEMORY,
	SOUND_MIDI_MENU,
	SOUND_MIDI_MISSION,
	SOUND_MIDI_MOUTAIN,
	SOUND_MIDI_PINCH1,			/* 35 */
	SOUND_MIDI_PINCH2,
	SOUND_MIDI_SANCT,
	SOUND_MIDI_SHRINE,
	SOUND_MIDI_TOWER1,
	SOUND_MIDI_TOWER2,			/* 40 */
	SOUND_MIDI_TOWER3,
	SOUND_MIDI_TOWN1,
	SOUND_MIDI_TOWN1NIGHT,
	SOUND_MIDI_TOWN2,
	SOUND_MIDI_VILLAGE,			/* 45 */
	SOUND_MIDI_CLOCK,
	SOUND_MIDI_HALF,
	SOUND_MIDI_MBOX007,
	SOUND_MIDI_NEKO,
	SOUND_MIDI_OPENING,			/* 50 */
	SOUND_MIDI_ORGANEXACISE,
	SOUND_MIDI_TIRUTOKI,
	SOUND_MIDI_TOMADOI,
	SOUND_BARD,
	SOUND_CURE,					/* 55 */
	SOUND_FAIL,
	SOUND_HEE,
	SOUND_SIREN,
	SOUND_PINPON,
	SOUND_WHISTLE,				/* 60 */
	SOUND_VOICE,
	SOUND_GU,
	SOUND_CHOKI,
	SOUND_PA,
	SOUND_RURA,					/* 65 */
	SOUND_MIDI_MBOX001,
	SOUND_MIDI_CREAM,
	SOUND_MIDI_NATUNO,
	SOUND_HAKUSYU,
	SOUND_CONFIRM,				/* 70 */
	SOUND_MIDI_FOREST,
	SOUND_BOM25,
	SOUND_BOM28_A,
	SOUND_GUN08,
	SOUND_GUN16,				/* 75 */
	SOUND_BURST00,
	SOUND_CLOSE01,
	SOUND_VOICE011,
	SOUND_POWER01,
	SOUND_POWER01_B,			/* 80 */
	SOUND_PYORO33,
	SOUND_PYORO57_B,
	SOUND_POWER26,
	SOUND_POWER32,
	SOUND_GUN10,				/* 85 */
	SOUND_GORO02,
	SOUND_GORO03,
	SOUND_GUN11,
	SOUND_POWER10,
	SOUND_FREEZE02,				/* 90 */
	SOUND_FREEZE00,
	SOUND_PYORO08,
	SOUND_HIT12,
	SOUND_POWER17,
	SOUND_POWER14,				/* 91 */
	SOUND_PUU23,
	SOUND_SMOKE03,
	SOUND_FREEZE01,
	SOUND_FREEZE03,				/* 95 */
	SOUND_POWER07,
	SOUND_POWER16,
	SOUND_PUU27,
	SOUND_MECHA09,
	SOUND_MECHA09_R,			/* 100 */
	SOUND_POWER23,
	SOUND_PUU38,
	SOUND_BOM17_A,
	SOUND_DON07,
	SOUND_GUN14_C,				/* 101 */
	SOUND_BOM14,
	SOUND_GUN13_B,
	SOUND_BOM26_A,
	SOUND_BOM26_C,				/* 105 */
	SOUND_PUSH40,
	SOUND_PUU06,
	SOUND_PUU09,
	SOUND_PUU10,
	SOUND_DON00,				/* 106 */
	SOUND_DRAG02,
	SOUND_HIT_S02,
	SOUND_HIT17,
	SOUND_HIT65,				/* 110 */
	SOUND_HIT67,
	SOUND_HITS01_B,
	SOUND_POWER22,
	SOUND_POWER09,
	SOUND_POWER19,				/* 115 */
	SOUND_POWER33,
	SOUND_HIS_S06,
	SOUND_BOSU09,
	SOUND_HIT_b02_B,
	SOUND_SWING36_B,			/* 120 */
	SOUND_HIT07,
	SOUND_HIT10_B,
	SOUND_HIT25,
	SOUND_HIT26,
	SOUND_SHA00,				/* 125 */
	SOUND_SHA04,
	SOUND_FREEZE04,
	SOUND_SWING14,
	SOUND_HIT68,
	SOUND_HIT70,				/* 130 */
	SOUND_SEE,
	SOUND_MIDI_BOKYO,
	SOUND_MIDI_AIRSHIP1,
	SOUND_MIDI_MAIN2,
	SOUND_ATACKMISS,			/* 135 */
	SOUND_DAMAGE0,
	SOUND_BOMBSET,
	SOUND_BOMBBOMBER,
	SOUND_MIDI_YUKIZATO,
	SOUND_MIDI_BACATION,		/* 140 */
	SOUND_MIDI_BATTLE,
	SOUND_MIDI_DANCE,
	SOUND_MIDI_DENNEN,
	SOUND_MIDI_DESTRATION,
	SOUND_MIDI_DREAMING,
	SOUND_MIDI_KAZAN,
	SOUND_MIDI_KOUJOUTITAI,
	SOUND_MIDI_MINAMI,
	SOUND_MIDI_OYASUMI03,
	SOUND_MIDI_RYOSHU,			/* 150 */
	SOUND_MIDI_SINSIN,
	SOUND_MIDI_SNOW,
	SOUND_MIDI_YELLOW,
	SOUND_MIDI_ANSWER,
	SOUND_MIDI_NOUSONN,
	SOUND_PUSH51_C,
	SOUND_SHOOT15,
	SOUND_CURSOR08,
	SOUND_POWER21,
	SOUND_FM001,				/* 160 */
	SOUND_PI52,
	SOUND_MIDI_W0053,
	SOUND_MIDI_W0054,
	SOUND_MIDI_W0077,
	SOUND_MIDI_W0035,
	SOUND_MIDI_W0021,
	SOUND_MIDI_W0068,
	SOUND_MIDI_W0102,
	SOUND_MIDI_W0030,
	SOUND_MIDI_W0075,			/* 170 */
	SOUND_MIDI_W0016,
	SOUND_MIDI_W0040,
	SOUND_MIDI_W0069,
	SOUND_MIDI_W0071,
	SOUND_MIDI_W0014,
	SOUND_MIDI_W0113,
	SOUND_MIDI_W0081,
	SOUND_CAT,
	SOUND_MIDI_W0020,
	SOUND_MIDI_W0029,			/* 180 */
	SOUND_MIDI_W0039,
	SOUND_MIDI_W0041,
	SOUND_MIDI_W0057,
	SOUND_MIDI_W0067,
	SOUND_MIDI_W0120,
	SOUND_MIDI_W0123,
	SOUND_MIDI_W0125,
	SOUND_MIDI_W0130,
	SOUND_MIDI_W0136,
	SOUND_MIDI_WJ013,			/* 190 */
	SOUND_MIDI_WJ014,
	SOUND_MIDI_WS003,
	SOUND_MIDI_W0043,
	SOUND_CRASH18_C,
	SOUND_DON12,
	SOUND_FM003,
	SOUND_LIP01,
	SOUND_SWING32,
	SOUND_KANE,
	SOUND_MIDI_KIRAKIRA,		/* 200 */
	SOUND_MIDI_SILENT,
	SOUND_MIDI_TIRUFUSE,
	SOUND_MIDI_HAPPYBIRTHDAY,
	SOUND_MIDI_JINGLEBELL,
	SOUND_MIDI_SHOGATU,
	SOUND_MIDI_S_NIGHT_S,
	SOUND_MIDI_JANGURU,
	SOUND_LVUP2,
	SOUND_MIDI_OMOIDE,
	SOUND_MIDI_W0101,
	SOUND_MIDI_W0045,
	SOUND_MIDI_W0064,
	SOUND_MIDI_W0132,
	SOUND_VOICE012,
	SOUND_VOICE028,
	SOUND_BYORO02A,
	SOUND_BYORO06A,
	SOUND_PUQU1,				/* 220 */
	SOUND_PUQU2,
	SOUND_ONPA,
	SOUND_KIDAN,
	SOUND_KIDANHIT,
	SOUND_LASER,
	SOUND_TUTI1,
	SOUND_TUTI2,
	SOUND_TUTIHIT,
	SOUND_ONPAATACK,
	SOUND_EFFECT142,			/* 230 */
	SOUND_GUN24,
	SOUND_LVUP_SOUND,
	SOUND_SANRENGEKI,
	SOUND_SANRENZAN,
	SOUND_JUJITUKI,
	SOUND_JUJITUKI2,
	SOUND_SYOKAN,
	SOUND_DAIBAKUHATU,
	SOUND_TRAP,
	SOUND_BARA,					/* 240 */
	SOUND_TUTIDAI,
	SOUND_MIDI_WO002,
	SOUND_MIDI_WO006,
	SOUND_MIDI_W0009,
	SOUND_MIDI_W0100,
	SOUND_CHAT,					/* 発言した時の音（SBOP2 の chat.wav） */
	SOUND_PUZZLE_ROTATE,		/* 落ち物パズル：ブロックの向きを変えた時（パンチ素振り） */
	SOUND_PUZZLE_LOCK,			/* 落ち物パズル：ブロックが定着した時（ピンポン玉が跳ねる） */
	SOUND_PUZZLE_CLEAR,			/* 落ち物パズル：列が揃って消えた時（壁をドンと叩く） */
	SOUND_MAX
};

/* エフェクト種別 */
enum {
	EFECTTYPE_NONE = 0,
	EFECTTYPE_ATACK,											/* 攻撃1 */
	EFECTTYPE_ATACK2,											/* 攻撃2 */
	EFECTTYPE_MAGIC,											/* 魔法 */
	EFECTTYPE_SWORD1,											/* 剣撃1 */
	EFECTTYPE_SWORD2,											/* 剣撃2 */
	EFECTTYPE_WHIP,												/* 鞭 */
	EFECTTYPE_SPEAR,											/* 槍 */
	EFECTTYPE_STRICK,											/* 叩撃 */
	EFECTTYPE_BLOW1,											/* 打撃1 */
	EFECTTYPE_BLOW2,											/* 打撃2 */
	EFECTTYPE_TOE,												/* 爪 */
	EFECTTYPE_HOIMI,											/* ホイミ */
	EFECTTYPE_STSTUS,											/* 状態回復 */
};

/* 発言コマンド配信種別 */
enum {
	SPEECHCMD_AROUND = 0,										/* 画面内 */
	SPEECHCMD_ALL,												/* 全プレイヤー */
	SPEECHCMD_GM,												/* 管理者用内線 */
	SPEECHCMD_SPEECHEDIT,										/* 自己紹介設定 */
	SPEECHCMD_BATTLE1,											/* 戦闘関連(ログ保存しない) */
	SPEECHCMD_BATTLE2,											/* 戦闘関連(ログ保存する) */
	SPEECHCMD_MAP,												/* マップ内放送 */
	SPEECHCMD_SCREEN,											/* 画面内放送 */
	SPEECHCMD_SCREENCHAR,										/* 画面内放送(キャラの色) */
	SPEECHCMD_PARTY,											/* パーティ発言(画面内の人＋画面外の仲間に届く) */
};

/* イベント種別 */
enum {
	EVENTTYPE_MOVE = 0,											/* 座標変更 */
	EVENTTYPE_MAPCHG,											/* マップ間移動 */
	EVENTTYPE_MSG,												/* メッセージ */
	EVENTTYPE_DOOR,												/* 扉 */
	EVENTTYPE_HPMANA,											/* HP/MANA回復 */
	EVENTTYPE_STATUSINIT,										/* ステータス初期化 */
	EVENTTYPE_ONCHARMAP,										/* キャラが乗っている間マップ変更 */
	EVENTTYPE_MAX,
};

/* 移動時のエフェクト種別 */
enum {
	EVENTMOVEEFECT_SILENT = 0,									/* 無音 */
	EVENTMOVEEFECT_MOVE,										/* 階段音 */
	EVENTMOVEEFECT_DOWN,										/* 落ちる音 */
	EVENTMOVEEFECT_SEE,											/* 波の音 */
	EVENTMOVEEFECT_MAX,
};

/* メッセージ発動種別 */
enum {
	EVENTMSGTYPE_MOVE = 0,										/* 自動発動 */
	EVENTMSGTYPE_FRONT,											/* 一歩前 */
	EVENTMSGTYPE_TALK,											/* 話しかける */
	EVENTMSGTYPE_MAX,
};

/* 扉種別 */
enum {
	EVENTDOOTTYPE_NONE = 0,
	EVENTDOOTTYPE_ENEMY,										/* 敵を全部倒すと開く（敵がいない間は開きっぱなし。敵が出るとまた閉まる） */
	EVENTDOOTTYPE_KEY,											/* 鍵（大事な物）を持っていると開く（鍵は減らない） */
	EVENTDOOTTYPE_MAX,
};

/* 回復種別 */
enum {
	EVENTHPMANATYPE_HP = 0,										/* HP回復 */
	EVENTHPMANATYPE_MANA,										/* MANA回復 */
	EVENTHPMANATYPE_HPMANA,										/* HP/MANA回復 */
	EVENTHPMANATYPE_MAX,
};

/* 店メッセージ種別 */
enum {
	SHOPMSG_OPEN = 0,											/* 取り引き開始 */
	SHOPMSG_CLOSE,												/* 取り引き終了時 */
	SHOPMSG_CONTINUE,											/* 次への繋ぎ */
	SHOPMSG_BUY,												/* 買う時 */
	SHOPMSG_BUYGOLD,											/* 所持金不足 */
	SHOPMSG_BUYTAKE,											/* もう持てない時 */
	SHOPMSG_BUYCONF,											/* 買うか確認 */
	SHOPMSG_BUYCLOSE,											/* 買い終わった時 */
	SHOPMSG_SELL,												/* 売る時 */
	SHOPMSG_SELLCONF,											/* 買い取り確認 */
	SHOPMSG_SELLNO,												/* 買い取り不可 */
	SHOPMSG_SELLCLOSE,											/* 買い取り終わった時 */
};

/* 預かり所状態 */
enum {
	LEAVESTATE_OPEN = 0,										/* 取り引き開始 */
	LEAVESTATE_SELECT,											/* 選択(預ける) */
	LEAVESTATE_SELECTGET,										/* 選択(引き取る) */
	LEAVESTATE_ITEM,											/* アイテム選択 */
	LEAVESTATE_ITEMSELECTGET,									/* 引き取るアイテム選択 */
	LEAVESTATE_GOLD,											/* 預ける金額設定 */
	LEAVESTATE_GOLDGET,											/* 引き取る金額設定 */
	LEAVESTATE_ITEMSORTSWAP,									/* 並べ替え：入れ替える2つを選ぶ（引き取る時と同じ一覧） */
	LEAVESTATE_ITEMSELECTDISPOSE,								/* 手放す：品を選ぶ（引き取る時と同じ一覧） */
	LEAVESTATE_DISPOSEMENU,										/* 手放す：売る・捨てるを選ぶ */
	LEAVESTATE_DISPOSECOUNT,									/* 手放す：個数を決める */
	LEAVESTATE_ITEMPUTWAIT,										/* 預けた結果をサーバーから待っている */
};

/* 冒険者登録所状態 */
enum {
	JOBSTATE_OPEN = 0,											/* 選択メニュー */
	JOBSTATE_JOBSELECT,											/* 職業選択 */
};

/* マップパーツ当たり判定 */
enum {
	PARTSHIT_NONE = 0,											/* ぶつからない */
	PARTSHIT_BLOCK1,											/* ぶつかる(音付き) */
	PARTSHIT_BLOCK2,											/* ぶつかる(音無し) */
	PARTSHIT_HIDE1,												/* 隠れる */
	PARTSHIT_HIDE2,												/* 隠れる(ぶつかる) */
	PARTSHIT_COUNTER,											/* カウンター */
	PARTSHIT_FOOTMARK_SNOW,										/* 足跡(雪) */
	PARTSHIT_FOOTMARK_SAND,										/* 足跡(砂) */
	PARTSHIT_HIDE3,												/* 隠れる3 */
	PARTSHIT_HIDE4,												/* 隠れる4(ぶつかる) */
	PARTSHIT_HIDE5,												/* 隠れる5(背景ごと隠れる) */
	PARTSHIT_HIDE6,												/* 隠れる6(ぶつかる/音無し) */
	PARTSHIT_MOVEFRONT,											/* 一歩前へ進む */
	PARTSHIT_MOVEUP,											/* 一歩上へ進む */
	PARTSHIT_MOVEDOWN,											/* 一歩下へ進む */
	PARTSHIT_MOVERIGHT,											/* 一歩左へ進む */
	PARTSHIT_MOVELEFT,											/* 一歩右へ進む */
	PARTSHIT_WATERRIPPLE,										/* 水の波紋 */
	PARTSHIT_HIDE7,												/* 隠れる7(隠れる3で背景ごと隠れる) */
	PARTSHIT_BRIDGEV,											/* 橋(縦に渡る。上下から乗った人は上、左右から入った人は下を通る) */
	PARTSHIT_BRIDGEH,											/* 橋(横に渡る。左右から乗った人は上、上下から入った人は下を通る) */
	PARTSHIT_MAX
};

/* NPC種別 */
enum {
	NPCTYPE_INIT = 0,											/* 未設定 */
	NPCTYPE_NOMOVE,												/* 移動しない */
	NPCTYPE_MOVERAND,											/* ランダムに移動 */
	NPCTYPE_BLOCK,												/* 押せる */
	NPCTYPE_BLOCK2,												/* 押せる(サイコロ) */
	NPCTYPE_PUT,												/* NPC発生 */
	NPCTYPE_SCORE,												/* 得点板 */
	NPCTYPE_TALKRAND,											/* 話すとランダム */
	NPCTYPE_STOPRAND,											/* 止まってるかランダムか */
	NPCTYPE_BLOCK3,												/* 押せる(サイコロ２) */
	NPCTYPE_BLOCK4,					/* 10 */					/* 押せる(サイコロ３) */
	NPCTYPE_BATTLE1,											/* ランダム移動、最初に攻撃してきたキャラをターゲットに。追いかけない。 */
	NPCTYPE_SEARCH,												/* 周り２キャラの範囲で検索してついていく */
	NPCTYPE_BATTLE2,											/* 周り２キャラの範囲で検索してついていって攻撃 */
	NPCTYPE_NOBLOCK,											/* 移動しない(通り抜け可) */
	NPCTYPE_BOMB,												/* 爆弾（サブゲーム用） */
	NPCTYPE_USEMAGIC,											/* 重なったキャラに魔法発動 */
	NPCTYPE_ATACK,												/* 重なったキャラに攻撃 */
	NPCTYPE_BOMBBLOCK,											/* 爆弾ゲームの壁 */
	NPCTYPE_BOMBITEM,											/* 爆弾ゲームのアイテム */
	NPCTYPE_USEMAGICPARENT,										/* 魔法発動し続ける */
	NPCTYPE_CHGPUSH,											/* 押せて話すと切り替え */
	NPCTYPE_RESERVE4,
	NPCTYPE_SEARCH2,											/* 検索してついていく2 */
	NPCTYPE_MIMIC,											/* 宝箱の敵（ふだんは宝箱のふり。調べると正体を現して戦闘２になる） */
	NPCTYPE_SOCCER,												/* サッカー選手（ボールを敵ゴールへ押していく。コートは CharProcSOCCER.h） */
	NPCTYPE_MAX
};

/* 傭兵（プレイヤーが雇うと出てくる。保存せず、管理画面では選べないように NPCTYPE_MAX より後ろの番号） */
#define NPCTYPE_MERCENARY	(100)
/* ギルドの依頼の「見えるNPC」（ワープポータル・宝箱など。依頼を受けた人と仲間にだけ見える。保存せず、動かず、誰ともぶつからない） */
#define NPCTYPE_QUESTNPC	(101)

/* 宝箱の敵の絵ID（char13.png の3〜5行目＝木・銀・赤の宝箱の敵。上向きの2コマがただの宝箱で、他の向きが顔のある敵） */
#define MIMIC_GRPID_FIRST	(194)
#define MIMIC_GRPID_LAST	(196)

/* NPC巡回ルートの回り方 */
enum {
	NPCROUTEMODE_BACK = 0,										/* 最後まで行ったら折り返す */
	NPCROUTEMODE_LOOP,											/* 最後まで行ったら最初に戻る */
	NPCROUTEMODE_MAX
};

/* NPC移動種別 */
enum {
	NPCMOVETYPE_NOMOVE = 0,										/* 移動しない */
	NPCMOVETYPE_RAND,											/* ランダムに移動 */
};

/* アイテム種別 */
enum {
	ITEMTYPE_NONE = 0,											/* 効果無し */
	ITEMTYPE_RURA,												/* 特定位置へ移動 */
	ITEMTYPE_HPUP,												/* HP回復 */
	ITEMTYPE_WEAPON,											/* 武器 */
	ITEMTYPE_ARMOR,												/* 鎧 */
	ITEMTYPE_SHILD,												/* 盾 */
	ITEMTYPE_HELMET,											/* 兜 */
	ITEMTYPE_SEED,												/* 種 */
	ITEMTYPE_SUBGAME,											/* サブゲーム参加 */
	ITEMTYPE_SAKE,												/* 酒 */
	ITEMTYPE_MSG,												/* メッセージ表示 */
	ITEMTYPE_GRPCHG,											/* キャラ画像変更 */
	ITEMTYPE_LIGHT,												/* 明かり */
	ITEMTYPE_HPDOWN,											/* HP減少 */
	ITEMTYPE_MAGIC,												/* 魔法習得 */
	ITEMTYPE_MANAUP,											/* Mana回復 */
	ITEMTYPE_HPMANAUP,											/* HP・Mana回復 */
	ITEMTYPE_EQU_HAND,											/* 装備(小手) */
	ITEMTYPE_EQU_LEG,											/* 装備(靴) */
	ITEMTYPE_EQU_ACC1,											/* 装備(首飾り) */
	ITEMTYPE_EQU_ACC2,											/* 装備(指輪1) */
	ITEMTYPE_EQU_ACC3,											/* 装備(指輪2) */
	ITEMTYPE_RESURRECTION,										/* 蘇生 */
	ITEMTYPE_USEMAGIC,											/* 特技発動(詳細は ITEMINFO_MAGIC と同じ形。byID=発動する特技) */
	ITEMTYPE_MAX
};

/* 装備効果種別 */
enum {
	EQUTYPE_NONE = 0,											/* 効果無し */
	EQUTYPE_DF,													/* 守備力 */
	EQUTYPE_DFMAGIC,											/* 魔法防御 */
};

/* 性別による種別 */
enum {
	SEXDISTINCTION_ALL = 0,										/* 全員 */
	SEXDISTINCTION_MALE,										/* 男性のみ */
	SEXDISTINCTION_FEMALE,										/* 女性のみ */
	SEXDISTINCTION_MAX
};

/* ステータス種別 */
enum {
	STATUSTYPE_PW = 0,											/* 力 */
	STATUSTYPE_DEX,												/* 素早さ */
	STATUSTYPE_ST,												/* 体力 */
	STATUSTYPE_IT,												/* 賢さ */
	STATUSTYPE_LK,												/* 運のよさ */
	STATUSTYPE_MAXHP,											/* 最大HP */
	STATUSTYPE_MAXMANA,											/* 最大MANA */
	STATUSTYPE_PW2,												/* 力減少 */
	STATUSTYPE_DEX2,											/* 素早さ減少 */
	STATUSTYPE_ST2,												/* 体力減少 */
	STATUSTYPE_IT2,												/* 賢さ減少 */
	STATUSTYPE_LK2,												/* 運のよさ減少 */
	STATUSTYPE_MAXHP2,											/* 最大HP減少 */
	STATUSTYPE_MAXMANA2,										/* 最大MANA減少 */
	STATUSTYPE_AT,												/* 攻撃力 */
	STATUSTYPE_DF,												/* 守備力 */
	STATUSTYPE_DFMAGIC,											/* 魔法防御 */
	STATUSTYPE_ATTR_FIRE,										/* 属性(火) */
	STATUSTYPE_ATTR_WATER,										/* 属性(水) */
	STATUSTYPE_ATTR_WIND,										/* 属性(風) */
	STATUSTYPE_ATTR_EARTH,										/* 属性(土) */
	STATUSTYPE_ATTR_LIGHT,										/* 属性(光) */
	STATUSTYPE_ATTR_DARK,										/* 属性(闇 */
};

/* サブゲーム種別 */
enum {
	SUBGAMEID_NONE = 0,
	SUBGAMEID_BOMB,												/* 爆弾ゲーム */
	SUBGAMEID_MAZE,												/* 迷路 */
	SUBGAMEID_DUNGEON,											/* ダンジョン */
	SUBGAMEID_WAR,												/* 戦場ゲーム */
	SUBGAMEID_SUGOROKU,											/* すごろく */
	SUBGAMEID_PINBALL,											/* ピンボール（台の設定。台NPCの台詞 @i<このサブゲームの番号> で使う。docs/pinball.md） */
	SUBGAMEID_MAZETABLE = 7,									/* 迷路対戦の台（迷路ダンジョン SUBGAMEID_MAZE とは別物。NPC台詞 @k<サブゲーム番号> で使う）。6 はピンボール */
	SUBGAMEID_JANJAN = 8,										/* SBOじゃんの台（台NPCの台詞 @j<このサブゲームの番号> で使う。docs/janjan.md） */
	SUBGAMEID_SOCCER = 9,										/* サッカー（コート・ルール・チーム・作戦。サブゲーム情報の最初の 1 件が使われる。docs/soccer.md） */
	SUBGAMEID_MAX
};

/* オブジェクト種別 */
enum {
	OBJTYPE_NONE = 0,
	OBJTYPE_FOOTMARK_SNOW,										/* 足跡(雪) */
	OBJTYPE_FOOTMARK_SAND,										/* 足跡(砂) */
	OBJTYPE_WATERRIPPLE,										/* 水の波紋 */
	OBJTYPE_MAX
};

/* メッセージコマンド */
enum {
	MSGCMD_NONE = 0,
	MSGCMD_DICE,												/* サイコロ(1～6) */
	MSGCMD_KENO,												/* ケノ(1～80) */
	MSGCMD_COIN,												/* コイン(裏表) */
	MSGCMD_WDICE,												/* 戦場ゲーム */
	MSGCMD_2D6,													/* サイコロ(1～6を2個) */
	MSGCMD_3D6,													/* サイコロ(1～6を3個) */
	MSGCMD_1D10,												/* サイコロ(1～10) */
	MSGCMD_1D20,												/* サイコロ(1～20) */
	MSGCMD_CLOCK,												/* 現在時刻 */
	MSGCMD_WHERE,												/* 最も人が集まっている場所 */
	MSGCMD_MAX
};

/* システムメッセージ */
enum {
	SYSMSG_ATACK1 = 1,											/* "%sの攻撃" */
	SYSMSG_ATACK2,												/* "%sのクリティカルヒット" */
	SYSMSG_DAMAGE1,												/* "%sに%dのダメージ" */
	SYSMSG_MISS,												/* "ミス" */
	SYSMSG_NODAMAGE,											/* "ダメージを与えられませんでした" */
	SYSMSG_BATTLEEND1,											/* "%sを倒しました" */
	SYSMSG_BATTLEEND2,											/* "%sは%sに倒されました" */
	SYSMSG_GETEXP,												/* "%sは%uポイントの経験値を得ました" */
	SYSMSG_BATTLEEND3,											/* "%sは%ldゴールド手に入れました" */
	SYSMSG_DEAD,												/* "%sは死んでしまいました" */
	SYSMSG_TARGET1,												/* "ターゲットを%sに設定" */
	SYSMSG_TARGET2,												/* "ターゲットを解除" */
	SYSMSG_GETITEM1,											/* "%sは%sを持っていました" */
	SYSMSG_GETITEM2,											/* "しかし持てないのであきらめました" */
	SYSMSG_GETITEM3,											/* "%sは%sを手に入れました" */
	SYSMSG_NOPROC,												/* "%sには効果がありません" */
	SYSMSG_HPMAX,												/* "%sのHPは完全に回復しました" */
	SYSMSG_HPADD,												/* "%sのHPが%dポイント回復しました" */
	SYSMSG_NOPROC2,												/* "ここで使う必要はありません" */
	SYSMSG_NOUSE,												/* "ここでは使えません" */
	SYSMSG_USESPECIALTY,										/* "%sは%sを使用しました" */
	SYSMSG_RESURRECTION,										/* "%sは生き返りました" */
};

/* 魔法効果種別 */
enum {
	MAGICTYPE_NONE = 0,											/* 効果無し */
	MAGICTYPE_HPDOWN,											/* HP減少 */
	MAGICTYPE_HPUP,												/* HP増加 */
	MAGICTYPE_LIGHT,											/* 明かり */
	MAGICTYPE_PUT,												/* 魔法発生 */
	MAGICTYPE_RETURN,											/* 帰還 */
	MAGICTYPE_HPDOWNAT,											/* HP減少(攻撃力) */
	MAGICTYPE_PUTSELF,											/* 魔法発生(自分) */
	MAGICTYPE_RESURRECTION,										/* 蘇生 */
	MAGICTYPE_HPDOWNHPCOST,										/* HP減少(HP消費) */
	MAGICTYPE_HPDOWNRATE,										/* HP減少(率) */
	MAGICTYPE_HASTE,											/* 加速(付加データ1:速くなる率(%) 2:秒数) */
	MAGICTYPE_POISON,											/* 毒(付加データ1:2秒ごとのダメージ 2:秒数 3:成功率(%、0なら100)) */
	MAGICTYPE_SLEEP,											/* 眠り(付加データ1:秒数 2:成功率(%、0なら100)) */
	MAGICTYPE_ATUP,												/* 攻撃力アップ(付加データ1:上がる率(%) 2:秒数 3:最低でも上がる量) */
	MAGICTYPE_DFUP,												/* 守備力アップ(付加データ1:上がる率(%) 2:秒数 3:最低でも上がる量) */
	MAGICTYPE_HIDE,												/* 隠れる(付加データ2:秒数。自分にかける。敵が見つけられる範囲が半分になる) */
};

/* 魔法利用情報 */
enum {
	MAGICUSETYPE_WALK = 0,										/* 平常状態 */
	MAGICUSETYPE_BATTLE,										/* 戦闘状態 */
	MAGICUSETYPE_WALKBATTLE,									/* 平常状態と戦闘状態 */
};

/* 魔法使用対象 */
enum {
	MAGICTARGET_PC = 0,											/* PC */
	MAGICTARGET_NPC,											/* NPC */
	MAGICTARGET_ALL,											/* 両方 */
};

/* 魔法発動人数 */
enum {
	MAGICTARGETCOUNT_ONE = 0,									/* 一人 */
	MAGICTARGETCOUNT_ALL,										/* 全員 */
};

/* 魔法発動種別 */
enum {
	MAGICTARGETTYPE_SELF = 0,									/* 自分 */
	MAGICTARGETTYPE_FRONT,										/* 前方 */
	MAGICTARGETTYPE_CIRCLE,										/* 周囲 */
	MAGICTARGETTYPE_SCREEN,										/* 画面内 */
	MAGICTARGETTYPE_FRONTSIDE,									/* 前方横一列 */
	MAGICTARGETTYPE_SELECT,										/* 選択 */
	MAGICTARGETTYPE_SELECT2,									/* 選択(自分以外) */
};

/* 属性 */
enum {
	ATTRTYPE_NONE = 0,											/* 無し */
	ATTRTYPE_FIRE,												/* 火 */
	ATTRTYPE_WATER,												/* 水 */
	ATTRTYPE_WIND,												/* 風 */
	ATTRTYPE_EARTH,												/* 土 */
	ATTRTYPE_LIGHT,												/* 光 */
	ATTRTYPE_DARK,												/* 闇 */
	ATTRTYPE_MAX
};

/* 攻撃種別 */
enum {
	ATACKTYPE_NORMAL = 0,										/* 直接攻撃 */
	ATACKTYPE_ARROW,											/* 矢 */
	ATACKTYPE_SWEEP,											/* なぎ払い(目の前と、自分の左右のマスにも当たる。斧など) */
	ATACKTYPE_PIERCE,											/* 貫通(目の前と、その1マス先にも当たる。槍など) */
	ATACKTYPE_BOW,										/* 弓（既存の飛び道具とは別の武器種） */
	ATACKTYPE_MAX
};

/* キャラ情報タイマーイベント */
enum {
	CHARINFOTIMEREVENT_NONE = 0,
	CHARINFOTIMEREVENT_PW,										/* 力 */
	CHARINFOTIMEREVENT_ST,										/* 体力 */
	CHARINFOTIMEREVENT_DEX,										/* 素早さ */
	CHARINFOTIMEREVENT_HPUPDOWN,								/* HP増減 */
	CHARINFOTIMEREVENT_DIFENCE,									/* 防御力倍 */
	CHARINFOTIMEREVENT_HASTE,									/* 加速(byData=速くなる率%) */
	CHARINFOTIMEREVENT_POISON,									/* 毒(byData=2秒ごとのダメージ) */
	CHARINFOTIMEREVENT_SLEEP,									/* 眠り(dwTimeLast=眠った時のHP。減ったら起きる) */
	CHARINFOTIMEREVENT_ATUP,									/* 攻撃力アップ(byData=上がる率%、dwTimeInterval=最低でも上がる量) */
	CHARINFOTIMEREVENT_DFUP,									/* 守備力アップ(byData=上がる率%、dwTimeInterval=最低でも上がる量) */
	CHARINFOTIMEREVENT_HIDE,									/* 隠れる(時間が来るか、攻撃したら解ける) */
};


/* ========================================================================= */
/* 構造体定義																 */
/* ========================================================================= */

/* キャラ情報タイマーイベント */
typedef struct _CHARINFOTIMEREVENT {
	BYTE		byType;											/* 種別 */
	BYTE		byData;											/* 使用する値 */
	BYTE		byEfect;										/* 発動時のエフェクト番号 */
	DWORD		dwTimeLast;										/* 最終更新時間 */
	DWORD		dwTimeInterval;									/* 更新間隔 */
	DWORD		dwTimeStart;									/* 開始時間 */
	DWORD		dwTimeValid;									/* 有効時間 */
} CHARINFOTIMEREVENT, *PCHARINFOTIMEREVENT;

/* 座標情報 */
typedef struct _POSINFO {
	DWORD		dwMapID;											/* マップID */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
} POSINFO, *PPOSINFO;

/* サブゲーム情報 */
typedef struct _SUBGAMEINFO {
	BYTE		byType;												/* 種別 */
	PVOID		pInfo;												/* 詳細情報 */
} SUBGAMEINFO, *PSUBGAMEINFO;

#define MAX_DGTEXT 16384									/* 番外編の文言一覧（終端込みのバイト数） */

/* サブゲーム：ダンジョン情報 */
typedef struct _SUBGAME_DUNGEONINFO {
	DWORD		dwMapID;											/* マップID */
	BYTE		byX1;												/* エリア情報（開始X） */
	BYTE		byY1;												/* エリア情報（開始Y） */
	BYTE		byX2;												/* エリア情報（終了X） */
	BYTE		byY2;												/* エリア情報（終了Y） */
	BYTE		byCharX;											/* 管理人キャラ座標(X) */
	BYTE		byCharY;											/* 管理人キャラ座標(Y) */
	BYTE		byStartX;											/* スタート地点(X) */
	BYTE		byStartY;											/* スタート地点(Y) */
	BYTE		byGoalX;											/* ゴール地点(移動元X) */
	BYTE		byGoalY;											/* ゴール地点(移動元Y) */
	BYTE		byTmpX;												/* 作業中(X) */
	BYTE		byTmpY;												/* 作業中(Y) */
	WORD		wChipIDStart;										/* 開始地点へのマップチップID */
	WORD		wChipIDGoal;										/* ゴール地点のマップチップID */
	WORD		wChipIDRoad;										/* 道のマップチップID */
	WORD		wChipIDBlock;										/* 壁のマップチップID */
	DWORD		dwThemeID;											/* ダンジョン生成のテーマ番号（0=今までの作り方。SboWebDungeonThemes.json の id） */
	BYTE		byTmplCount;										/* 番外編：選べるテンプレートの数（0=番外編にしない。今までどおり誰でも入れる。最大 MAX_DGTMPL） */
	WORD		wTmplID[MAX_DGTMPL];								/* 番外編：テンプレート番号（ステータステンプレートの番号） */
	char		szTmplName[MAX_DGTMPL][MAX_DGTMPLNAME];				/* 番外編：選ぶ窓に出す表示名（空ならテンプレートの名前） */
	BYTE		byRebuildMode;										/* 作り直しの方式（DGREBUILD_*。0=今まで通り・無人5秒で新しいシードで作り直す／1=日替わり。0 以外の時だけ保存の列が増える） */
	BYTE		byClearMode;										/* クリア条件（DGCLEAR_*。0=ゴールのワープに着く／1=補充しない印の敵を全部倒す／2=拠点防衛。0 以外の時だけ保存の列が増える） */
	WORD		wDefBaseHP;											/* 拠点防衛：拠点の最大HP（0=1000。0 以外の時だけ保存の列が増える） */
	WORD		wDefBaseStTmp;										/* 拠点防衛：拠点の見た目に使うステータステンプレート番号（0=既定） */
	BYTE		byDefWaveCount;										/* 拠点防衛：波の数（1〜） */
	BYTE		byDefPrepSec;										/* 拠点防衛：波と波の間の準備時間・秒（0=20） */
	WORD		wDefWaveMaxSec;										/* 拠点防衛：1つの波の最長時間・秒（0=180。過ぎたら残りがいても次の波へ） */
	BYTE		byDefSpringRange;									/* 拠点防衛：泉の範囲＝泉の中心から何マス以内で Mana が戻るか（0=2） */
	BYTE		byDefSpringX;										/* 拠点防衛：泉の位置X（byDefSpringX・byDefSpringY が両方 0 なら拠点の位置） */
	BYTE		byDefSpringY;										/* 拠点防衛：泉の位置Y */
	BYTE		byFixStartX;										/* 固定の形（byRebuildMode=2）：中の開始位置X（外の入口 byStartX/Y に乗ると組の空間のここへ移る。両方 0 なら外の入口と同じマス） */
	BYTE		byFixStartY;										/* 固定の形：中の開始位置Y */
	BYTE		byDefSpringPct;										/* 拠点防衛：泉の回復＝約1秒ごとに戻る Mana の割合（最大Manaの%。0=10） */
	BYTE		byDefArena;											/* 拠点防衛：観戦あり（1=組は闘技場の空間で、一度に1組だけ。ふつうの世界の観客席から見られる） */
	BYTE		byViewX1, byViewY1, byViewX2, byViewY2;				/* 拠点防衛の観戦：観客席の範囲（ふつうの世界の同じマップ。全部 0=観客席なし） */
	BYTE		*pMapTmp;											/* 作成するマップ */
	DWORD		dwTblID;											/* 管理人キャラのテーブルID */
	DWORD		dwCountTmp;											/* 参加人数カウント用 */
	DWORD		dwTimeCheck;										/* 最後に人数チェックした時間 */
	DWORD		dwTblIDCheck;										/* 最後に人数チェックしたテーブルID */
	DWORD		dwBuildNo;											/* 作り直し番号（テーマで作るたびに進む。実行中だけ・保存しない） */
	WORD		*pwGenParts;										/* テーマで作った結果のパーツ（範囲の大きさ。実行中だけ・保存しない） */
	DWORD		dwGenMapID;										/* 生成時のマップと範囲（設定変更後の古い生成結果への入場を防ぐ） */
	BYTE		byGenX1, byGenY1, byGenX2, byGenY2;
	WORD		wGenCX;												/* 生成結果の横サイズ */
	WORD		wGenCY;												/* 生成結果の縦サイズ */
	WORD		wGenStartX;											/* 生成の start（範囲の左上からの座標） */
	WORD		wGenStartY;
	WORD		wGenGoalX;											/* 生成の goal（範囲の左上からの座標） */
	WORD		wGenGoalY;
	BYTE		*pbyAutoMap;										/* 探索マップ用の情報（CMDPARA_DUNGEONMAP の送るままの中身。実行中だけ・保存しない） */
	DWORD		dwAutoMapSize;										/* その大きさ */
	DWORD		dwDailyVer;											/* 日替わり：今の形の版の通し番号（SboDungeonDaily.json の no。0=まだ。実行中だけ・保存しない） */
	DWORD		dwDailyCheck;										/* 日替わり：最後に日付・人数を見た時刻（約1秒ごと。実行中だけ） */
	DWORD		dwDailyEmpty;										/* 日替わり：範囲が無人になった時刻（0=誰かいる／まだ戻していない。実行中だけ） */
	DWORD		dwDailyRetry;										/* 日替わり：作れなかった時の次に試す時刻（0=すぐ。実行中だけ） */
	BYTE		byDailyUsed;										/* 日替わり：最後に戻してから誰かが入った（実行中だけ） */
	char szMessages[MAX_DGTEXT];							/* キー＝文を1行ずつ。空欄は既定文 */
} SUBGAME_DUNGEONINFO, *PSUBGAME_DUNGEONINFO;

/* 番外編ダンジョンの作り直しの方式（SUBGAME_DUNGEONINFO::byRebuildMode） */
#define DGREBUILD_RANDOM	0										/* 今まで通り（無人5秒で、そのつど新しいシードで作り直す＝気まぐれ） */
#define DGCLEAR_GOAL		0										/* クリア条件：ゴールのワープに着く（今まで通り） */
#define DGCLEAR_KILLALL		1										/* クリア条件：その組の空間の、補充しない印の敵を全部倒す（そういう敵がいない設定ならゴールと同じ） */
#define DGREBUILD_DAILY		1										/* 日替わり（日付とダンジョン番号からシードを決める＝その日は同じ形。日付が変わったら無人の時に作り直す） */
#define DGREBUILD_FIXED		2										/* 作り直さない（範囲のマス目は手で作ったものをそのまま使う。生成・探索マップ用の情報は作らない） */
#define DGCLEAR_DEFENSE		2										/* クリア条件：拠点防衛（拠点を守って全部の波をしのぐ。負けは拠点HP 0） */

/* サブゲーム：ダンジョン情報(保存データ) */
typedef struct _SUBGAME_DUNGEONINFOSAVE {
	DWORD		dwMapID;											/* マップID */
	BYTE		byX1;												/* エリア情報（開始X） */
	BYTE		byY1;												/* エリア情報（開始Y） */
	BYTE		byX2;												/* エリア情報（終了X） */
	BYTE		byY2;												/* エリア情報（終了Y） */
	BYTE		byCharX;											/* 管理人キャラ座標(X) */
	BYTE		byCharY;											/* 管理人キャラ座標(Y) */
	BYTE		byStartX;											/* スタート地点(X) */
	BYTE		byStartY;											/* スタート地点(Y) */
	BYTE		byGoalX;											/* ゴール地点(移動元X) */
	BYTE		byGoalY;											/* ゴール地点(移動元Y) */
	WORD		wChipIDStart;										/* 開始地点へのマップチップID */
	WORD		wChipIDGoal;										/* ゴール地点のマップチップID */
	WORD		wChipIDRoad;										/* 道のマップチップID */
	WORD		wChipIDBlock;										/* 壁のマップチップID */
	DWORD		dwThemeID;											/* ダンジョン生成のテーマ番号（0=今までの作り方） */
	BYTE		byTmplCount;										/* 番外編：選べるテンプレートの数（0=番外編にしない） */
	WORD		wTmplID[MAX_DGTMPL];								/* 番外編：テンプレート番号 */
	char		szTmplName[MAX_DGTMPL][MAX_DGTMPLNAME];				/* 番外編：表示名 */
	BYTE		byRebuildMode;										/* 作り直しの方式（DGREBUILD_*） */
	BYTE		byClearMode;										/* クリア条件（DGCLEAR_*） */
	WORD		wDefBaseHP;											/* 拠点防衛：拠点の最大HP */
	WORD		wDefBaseStTmp;										/* 拠点防衛：拠点の見た目のテンプレート番号 */
	BYTE		byDefWaveCount;										/* 拠点防衛：波の数 */
	BYTE		byDefPrepSec;										/* 拠点防衛：準備時間・秒 */
	WORD		wDefWaveMaxSec;										/* 拠点防衛：1つの波の最長時間・秒 */
	BYTE		byDefSpringRange;									/* 拠点防衛：泉の範囲（マス） */
	BYTE		byDefSpringX;										/* 拠点防衛：泉の位置X */
	BYTE		byDefSpringY;										/* 拠点防衛：泉の位置Y */
	BYTE		byFixStartX;										/* 固定の形：中の開始位置X */
	BYTE		byFixStartY;										/* 固定の形：中の開始位置Y */
	BYTE		byDefSpringPct;										/* 拠点防衛：泉の回復（最大Manaの%/秒） */
	BYTE		byDefArena;											/* 拠点防衛：観戦あり */
	BYTE		byViewX1, byViewY1, byViewX2, byViewY2;				/* 拠点防衛の観戦：観客席の範囲 */
	char szMessages[MAX_DGTEXT];							/* 番外編の文言一覧 */
} SUBGAME_DUNGEONINFOSAVE, *PSUBGAME_DUNGEONINFOSAVE;

/* サブゲーム：迷路情報 */
typedef struct _SUBGAME_MAZEINFO {
	DWORD		dwMapID;											/* マップID */
	BYTE		byX1;												/* エリア情報（開始X） */
	BYTE		byY1;												/* エリア情報（開始Y） */
	BYTE		byX2;												/* エリア情報（終了X） */
	BYTE		byY2;												/* エリア情報（終了Y） */
	BYTE		byCharX;											/* 管理人キャラ座標(X) */
	BYTE		byCharY;											/* 管理人キャラ座標(Y) */
	BYTE		byStartX;											/* スタート地点(X) */
	BYTE		byStartY;											/* スタート地点(Y) */
	BYTE		byGoalFromX;										/* ゴール地点(移動元X) */
	BYTE		byGoalFromY;										/* ゴール地点(移動元Y) */
	BYTE		byGoalToX;											/* ゴール地点(移動先X) */
	BYTE		byGoalToY;											/* ゴール地点(移動先Y) */
	BYTE		byTmpX;												/* 作業中(X) */
	BYTE		byTmpY;												/* 作業中(Y) */
	WORD		wChipIDStart;										/* 開始地点へのマップチップID */
	WORD		wChipIDGoal;										/* ゴール地点のマップチップID */
	WORD		wChipIDRoad;										/* 道のマップチップID */
	WORD		wChipIDBlock;										/* 壁のマップチップID */
	WORD		wChipIDRoad2;										/* 道に混ぜるマップチップID(0=混ぜない) */
	BYTE		byRoad2Rate;										/* 道に混ぜる割合(%) */
	WORD		wChipIDBlock2;										/* 壁に混ぜるマップチップID(0=混ぜない) */
	BYTE		byBlock2Rate;										/* 壁に混ぜる割合(%) */
	WORD		wChipIDBlockFace;									/* 壁の手前の面のマップチップID(0=使わない) */
	BYTE		byPathWidth;										/* 通路の太さ(1～3マス、0=2マス) */
	WORD		wChipIDBridgeV;										/* 立体交差の橋(縦に渡る)のマップチップID(0=使わない) */
	WORD		wChipIDBridgeH;										/* 立体交差の橋(横に渡る)のマップチップID(0=使わない) */
	BYTE		byCrossRate;										/* 立体交差の多さ(%。0=作らない) */
	BYTE		byWorkWidth;										/* 作成中の通路の太さ */
	WORD		wWorkCX;											/* 作成中の設計図の横マス数 */
	WORD		wWorkCY;											/* 作成中の設計図の縦マス数 */
	BYTE		*pMapTmp;											/* 作成するマップ */
	DWORD		dwTblID;											/* 管理人キャラのテーブルID */
	DWORD		dwCountTmp;											/* 参加人数カウント用 */
	DWORD		dwTimeCheck;										/* 最後に人数チェックした時間 */
	DWORD		dwTblIDCheck;										/* 最後に人数チェックしたテーブルID */
} SUBGAME_MAZEINFO, *PSUBGAME_MAZEINFO;

/* サブゲーム：迷路情報(保存データ) */
typedef struct _SUBGAME_MAZEINFOSAVE {
	DWORD		dwMapID;											/* マップID */
	BYTE		byX1;												/* エリア情報（開始X） */
	BYTE		byY1;												/* エリア情報（開始Y） */
	BYTE		byX2;												/* エリア情報（終了X） */
	BYTE		byY2;												/* エリア情報（終了Y） */
	BYTE		byCharX;											/* 管理人キャラ座標(X) */
	BYTE		byCharY;											/* 管理人キャラ座標(Y) */
	BYTE		byStartX;											/* スタート地点(X) */
	BYTE		byStartY;											/* スタート地点(Y) */
	BYTE		byGoalFromX;										/* ゴール地点(移動元X) */
	BYTE		byGoalFromY;										/* ゴール地点(移動元Y) */
	BYTE		byGoalToX;											/* ゴール地点(移動先X) */
	BYTE		byGoalToY;											/* ゴール地点(移動先Y) */
	WORD		wChipIDStart;										/* 開始地点へのマップチップID */
	WORD		wChipIDGoal;										/* ゴール地点のマップチップID */
	WORD		wChipIDRoad;										/* 道のマップチップID */
	WORD		wChipIDBlock;										/* 壁のマップチップID */
} SUBGAME_MAZEINFOSAVE, *PSUBGAME_MAZEINFOSAVE;

/* サブゲーム：爆弾ゲーム情報 */
typedef struct _SUBGAME_BOMBINFO {
	DWORD		dwMapID;											/* マップID */
	DWORD		dwX;												/* 参加受付X座標 */
	DWORD		dwY;												/* 参加受付Y座標 */
	DWORD		dwStartX;											/* 参加開始X座標 */
	DWORD		dwStartY;											/* 参加開始Y座標 */
	BYTE		byX1;												/* エリア情報（開始X） */
	BYTE		byY1;												/* エリア情報（開始Y） */
	BYTE		byX2;												/* エリア情報（終了X） */
	BYTE		byY2;												/* エリア情報（終了Y） */
	BYTE		byGameTime;											/* 制限時間 */
	BYTE		byGameTimeNow;										/* 残り時間 */
	BYTE		byMaxBomb;											/* 最大設置数 */
	BYTE		byMaxFire;											/* 最大火力 */
	DWORD		dwLastTime;											/* 前回の時間更新 */
	DWORD		dwTblIDGameMaster;									/* ゲームマスターのテーブルID */
	BYTE		byFlgGameNow	: 1;								/* 試合中？ */
	BYTE		byFlgUseBlock	: 1;								/* 壊れる壁使う／使わない */
	BYTE		byFlgUseItem	: 1;								/* アイテム使う／使わない */
	BYTE		byFlgProgress	: 1;								/* 途中参加あり？ */
	BYTE		byReserve		: 4;								/* 予約 */
} SUBGAME_BOMBINFO, *PSUBGAME_BOMBINFO;

/* サブゲーム：爆弾ゲーム情報(保存データ) */
typedef struct _SUBGAME_BOMBINFOSAVE {
	DWORD		dwMapID;											/* マップID */
	DWORD		dwX;												/* 参加受付X座標 */
	DWORD		dwY;												/* 参加受付Y座標 */
	DWORD		dwStartX;											/* 参加開始X座標 */
	DWORD		dwStartY;											/* 参加開始Y座標 */
	BYTE		byX1;												/* エリア情報（開始X） */
	BYTE		byY1;												/* エリア情報（開始Y） */
	BYTE		byX2;												/* エリア情報（終了X） */
	BYTE		byY2;												/* エリア情報（終了Y） */
} SUBGAME_BOMBINFOSAVE, *PSUBGAME_BOMBINFOSAVE;

/* サブゲーム(クライアント側)：爆弾ゲーム情報 */
typedef struct _SUBGAMECLIENT_BOMBINFO {
	BYTE		byGameTimeNow;										/* 残り時間 */
	BYTE		byGameTime;											/* 制限時間 */
	BYTE		byMaxBomb;											/* 最大設置数 */
	BYTE		byMaxFire;											/* 最大火力 */
	BYTE		byFlgGameNow	: 1;								/* 試合中？ */
	BYTE		byFlgUseBlock	: 1;								/* 壊れる壁使う／使わない */
	BYTE		byFlgUseItem	: 1;								/* アイテム使う／使わない */
	BYTE		byFlgProgress	: 1;								/* 途中参加あり？ */
	BYTE		byReserve		: 4;								/* 予約 */
	DWORD		dwTblIDGameMaster;									/* ゲームマスターのテーブルID */
	char		szGameMasterName[MAX_CHARNAMEBUF];					/* ゲームマスターの名前（画面の外にいても出せるように） */
} SUBGAMECLIENT_BOMBINFO, *PSUBGAMECLIENT_BOMBINFO;

/* サブステータス情報(爆弾ゲーム) */
typedef struct _SUBSTATUS_BOMB {
	BYTE		byType;												/* サブゲーム種別 */
	BYTE		byID;												/* サブゲームID */
	BYTE		byPower;											/* 威力 */
	BYTE		byMaxCount;											/* 置ける数 */
	BYTE		byCount;											/* 置いた数 */
	BYTE		byFlgGameMaster		: 1;							/* ゲームマスター？ */
	BYTE		byFlgEntry			: 1;							/* 参加中 */
	BYTE		byFlgRemocon		: 1;							/* リモコン */
	BYTE		byFlgBlockThrough	: 1;							/* 壁すり抜け */
	BYTE		byFlgBombThrough	: 1;							/* 爆弾すり抜け */
	BYTE		byFlgRegistFire		: 1;							/* 無敵 */
	BYTE		byFlgReserve		: 2;							/* 予約 */
} SUBSTATUS_BOMB, *PSUBSTATUS_BOMB;

/* サブゲーム：戦場ゲーム情報 */
typedef struct _SUBGAME_WARINFO {
	DWORD		dwMapID;											/* マップID */
	BYTE		byMember;											/* １チームの参加人数 */
	BYTE		byX;												/* 参加受付X座標 */
	BYTE		byY;												/* 参加受付Y座標 */
	BYTE		byX1;												/* エリア情報（開始X） */
	BYTE		byY1;												/* エリア情報（開始Y） */
	BYTE		byX2;												/* エリア情報（終了X） */
	BYTE		byY2;												/* エリア情報（終了Y） */
	BYTE		byHP1X;												/* チーム１のHP(X) */
	BYTE		byHP2X;												/* チーム２のHP(X) */
	BYTE		byHPY;												/* チームのHP(Y) */
	BYTE		byJudgeX;											/* 審判キャラX座標 */
	BYTE		byJudgeY;											/* 審判キャラY座標 */
	BYTE		byRes1X;											/* チーム１の蘇生カウンタX座標 */
	BYTE		byRes2X;											/* チーム２の蘇生カウンタX座標 */
	BYTE		byResY;												/* チームの蘇生カウンタY座標 */
	BYTE		byStart1X;											/* チーム１の開始X座標 */
	BYTE		byStart2X;											/* チーム２の開始X座標 */
	BYTE		byStartY;											/* チームの開始Y座標 */
	BYTE		byCastle1X;											/* チーム１の城X座標 */
	BYTE		byCastle2X;											/* チーム２の城X座標 */
	BYTE		byCastleY;											/* チームの城Y座標 */

	BYTE		byRule;												/* ルール */
	BYTE		byState;											/* ゲーム状態 */
	BYTE		byAllMember;										/* 現在の参加人数 */
	BYTE		byTurn;												/* 行動しているチーム */
	BYTE		byTurn1;											/* チーム１の行動キャラ */
	BYTE		byTurn2;											/* チーム２の行動キャラ */
	BYTE		abyJob1[MAX_SUBGAME_WARMEMBER];						/* チーム１の職業 */
	BYTE		abyJob2[MAX_SUBGAME_WARMEMBER];						/* チーム２の職業 */
	DWORD		dwWaitTblID;										/* 応答待ちキャラのテーブルID */
	DWORD		dwFirstTimeProc;									/* 最初に処理した時間 */
	DWORD		dwLastTimeProc;										/* 最後に処理した時間 */
	DWORD		dwNextTimeProc;										/* 次の処理待ち時間 */
	DWORD		dwTblIDJudge;										/* 審判キャラのテーブルID */
	DWORD		adwTblID1[MAX_SUBGAME_WARMEMBER];					/* チーム１のテーブルID */
	DWORD		adwTblID2[MAX_SUBGAME_WARMEMBER];					/* チーム２のテーブルID */
	DWORD		adwTblIDHP1[MAX_SUBGAME_WARMEMBER];					/* チーム１のHPのテーブルID */
	DWORD		adwTblIDHP2[MAX_SUBGAME_WARMEMBER];					/* チーム２のHPのテーブルID */
	DWORD		adwTblIDRes1[MAX_SUBGAME_WARMEMBER];				/* チーム１の蘇生カウンタのテーブルID */
	DWORD		adwTblIDRes2[MAX_SUBGAME_WARMEMBER];				/* チーム２の蘇生カウンタのテーブルID */
	DWORD		adwTblIDTargetRes1[MAX_SUBGAME_WARMEMBER];			/* チーム１のやられ中キャラのテーブルID */
	DWORD		adwTblIDTargetRes2[MAX_SUBGAME_WARMEMBER];			/* チーム２のやられ中キャラのテーブルID */
} SUBGAME_WARINFO, *PSUBGAME_WARINFO;

/* サブゲーム：戦場ゲーム情報(保存データ) */
typedef struct _SUBGAME_WARINFOSAVE {
	DWORD		dwMapID;											/* マップID */
	BYTE		byMember;											/* １チームの参加人数 */
	BYTE		byX;												/* 参加受付X座標 */
	BYTE		byY;												/* 参加受付Y座標 */
	BYTE		byX1;												/* エリア情報（開始X） */
	BYTE		byY1;												/* エリア情報（開始Y） */
	BYTE		byX2;												/* エリア情報（終了X） */
	BYTE		byY2;												/* エリア情報（終了Y） */
	BYTE		byHP1X;												/* チーム１のHP(X) */
	BYTE		byHP2X;												/* チーム２のHP(X) */
	BYTE		byHPY;												/* チームのHP(Y) */
	BYTE		byJudgeX;											/* 審判キャラX座標 */
	BYTE		byJudgeY;											/* 審判キャラY座標 */
	BYTE		byRes1X;											/* チーム１の蘇生カウンタX座標 */
	BYTE		byRes2X;											/* チーム２の蘇生カウンタX座標 */
	BYTE		byResY;												/* チームの蘇生カウンタY座標 */
	BYTE		byStart1X;											/* チーム１の開始X座標 */
	BYTE		byStart2X;											/* チーム２の開始X座標 */
	BYTE		byStartY;											/* チームの開始Y座標 */
	BYTE		byCastle1X;											/* チーム１の城X座標 */
	BYTE		byCastle2X;											/* チーム２の城X座標 */
	BYTE		byCastleY;											/* チームの城Y座標 */
} SUBGAME_WARINFOSAVE, *PSUBGAME_WARINFOSAVE;

/* サブステータス情報(戦場ゲーム) */
typedef struct _SUBSTATUS_WAR {
	BYTE		byType;												/* サブゲーム種別 */
	BYTE		byID;												/* サブゲームID */
	BYTE		byJob;												/* 職業 */
	BYTE		byState;											/* 状態 */
	BYTE		byReserve;
	BYTE		byFlgTeam			: 2;							/* チーム */
	BYTE		byFlgReserve		: 6;							/* 予約 */
} SUBSTATUS_WAR, *PSUBSTATUS_WAR;

/* サブゲーム(クライアント側)：戦場ゲーム情報 */
typedef struct _SUBGAMECLIENT_WARINFO {
	BYTE		byMove;												/* 移動残り歩数 */
} SUBGAMECLIENT_WARINFO, *PSUBGAMECLIENT_WARINFO;

/* サブゲーム：すごろく情報(イベント情報) */
typedef struct _SUGOROKUEVENTINFO {
	BYTE		byX;												/* X座標 */
	BYTE		byY;												/* Y座標 */
	BYTE		byEventType;										/* イベント種別 */
	BYTE		byPara1;											/* パラメータ */
} SUGOROKUEVENTINFO, *PSUGOROKUEVENTINFO;

/* サブゲーム：すごろく情報(パーツ情報) */
typedef struct _SUGOROKUPARTSINFO {
	BYTE		byType;												/* 種別 */
	WORD		wPartsID;											/* パーツID */
} SUGOROKUPARTSINFO, *PSUGOROKUPARTSINFO;

/* サブゲーム：すごろく情報(プレイヤー情報) */
typedef struct _SUGOROKUPLAYERINFO {
	BYTE		byDirection;										/* 向き */
	BYTE		byBack;												/* 逆走？ */
	BYTE		byNoCheck;											/* イベントチェック不要？ */
	BYTE		byWait;												/* 休み回数 */
	BYTE		byGoal;												/* ゴールした？ */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
	DWORD		dwTblID;											/* テーブルID */
} SUGOROKUPLAYERINFO, *PSUGOROKUPLAYERINFO;

/* サブゲーム：すごろく情報 */
typedef struct _SUBGAME_SUGOROKUINFO {
	DWORD		dwMapID;											/* マップID */
	BYTE		byX;												/* 参加受付X座標 */
	BYTE		byY;												/* 参加受付Y座標 */
	BYTE		byRule;												/* ルール */
	BYTE		byMaxCount;											/* 最大参加人数 */
	BYTE		byLandLaps;										/* 土地取りの終了する周回数（0=既定 LAND_LAPS。範囲 LAND_LAPS_MIN〜LAND_LAPS_MAX） */
	WORD		wLandScriptID;										/* 土地取りの CPU の頭脳（npcScript の wID。0=なし＝今までの C++ の判断。docs/land-brain.md） */
	BYTE		byState;											/* 状態 */
	BYTE		byProcNo;											/* 処理中のキャラ番号 */
	BYTE		byLastMove;											/* 残り歩数 */
	DWORD		dwStartX;											/* スタート地点(X) */
	DWORD		dwStartY;											/* スタート地点(Y) */
	DWORD		dwGoalX;											/* ゴール地点(X) */
	DWORD		dwGoalY;											/* ゴール地点(Y) */
	DWORD		dwLastProc;											/* 最後に処理した時間 */
	DWORD		dwFirstTimeProc;									/* 最初に処理した時間 */
	DWORD		dwLastTimeProc;										/* 最後に処理した時間 */
	DWORD		dwNextTimeProc;										/* 次の処理待ち時間 */
	CmyArray<DWORD, DWORD>	adwPlayerTblID;							/* 参加者テーブルID */
	CmyArray<DWORD, DWORD>	adwViewerTblID;							/* 見学者テーブルID */
	CmyArray<SUGOROKUEVENTINFO, SUGOROKUEVENTINFO>	aEventInfo;		/* イベント情報 */
	CmyArray<SUGOROKUPARTSINFO, SUGOROKUPARTSINFO>	aPartsInfo;		/* パーツ情報 */
	CmyArray<SUGOROKUPLAYERINFO, SUGOROKUPLAYERINFO>	aPlayerInfo;	/* プレイヤー情報 */
	LPVOID		pLand;												/* 土地取り(SUBGAME_SUGOROKU_RULE_LAND)の進行（SboSvrSubGameProcLand.cpp の LANDSVR。ゲームが始まってから終わるまでだけ持つ。保存しない） */
} SUBGAME_SUGOROKUINFO, *PSUBGAME_SUGOROKUINFO;

/* サブゲーム：すごろく情報(保存データ) */
typedef struct _SUBGAME_SUGOROKUINFOSAVE {
	DWORD		dwMapID;											/* マップID */
	BYTE		byX;												/* 参加受付X座標 */
	BYTE		byY;												/* 参加受付Y座標 */
	BYTE		byRule;												/* ルール */
	BYTE		byMaxCount;											/* 最大参加人数 */
	BYTE		byLandLaps;										/* 土地取りの終了する周回数（0=既定 LAND_LAPS。範囲 LAND_LAPS_MIN〜LAND_LAPS_MAX） */
	WORD		wLandScriptID;										/* 土地取りの CPU の頭脳（npcScript の wID。0=なし＝今までの C++ の判断。docs/land-brain.md） */
	CmyArray<SUGOROKUEVENTINFO, SUGOROKUEVENTINFO>	aEventInfo;		/* イベント情報 */
	CmyArray<SUGOROKUPARTSINFO, SUGOROKUPARTSINFO>	aPartsInfo;		/* パーツ情報 */
} SUBGAME_SUGOROKUINFOSAVE, *PSUBGAME_SUGOROKUINFOSAVE;

/* サブゲーム：ピンボール情報（台1つぶんの設定。台NPCの台詞 "@i<サブゲーム情報の番号>" がこの情報を指す）
 *   実行中の値を持たない（遊んでいる最中の状態は SboSvrPinball.cpp の台の表に持つ）ので、INFO と INFOSAVE は同じ並び。
 *   既定値・範囲の丸めは common/PinballInfo.h。0 のままでも遊べるよう、サーバーは範囲に丸めて使う。
 *   項目を足す時は、末尾の abyReserved から切り出すか、この構造体の最後に足す（保存は項目名つきの列なので、
 *   足した項目は SboSvrSaveLoadSubGameInfo.cpp の s_aPinballField に 1 行足すだけ。前の版のサーバーはその項目を読み飛ばす） */
#define PINBALLINFO_VERSION		(9)								/* 保存の版（項目を足したら上げる。読む側は未知の項目を読み飛ばすので、上げなくても壊れない） */
#define PINBALLINFO_BOARDS		(8)								/* 選べる盤の最大件数（版 4） */
#define PINBALLINFO_BOARDNAME	(32)							/* 盤の名前の欄のバイト数（終端含む。全角 8 文字＝24 バイト程度。UTF-8） */
#define PINBALLINFO_RESERVED	(13)							/* 将来の項目用に空けてある保存領域（バイト） */
typedef struct _SUBGAME_PINBALLINFO {
	WORD		wCoinItem;											/* コインのアイテム番号（0=無料） */
	BYTE		byCoinCount;										/* 必要な枚数（0=無料） */
	BYTE		byBalls;											/* 球数（1〜9。既定 3） */
	BYTE		bySaveSec;											/* ボールセーブの秒数（0=なし。既定 8） */
	BYTE		byBandSide;											/* 得点・残り球の帯の側（0=盤の右・1=盤の左） */
	WORD		wScoreBumper;										/* バンパーの得点（既定 100） */
	WORD		wScoreTarget;										/* ターゲットの得点（既定 300） */
	WORD		wScoreBonus;										/* ターゲットを全部倒した時のボーナス（既定 1000） */
	WORD		wComboMs;											/* コンボが続く時間（ミリ秒。既定 2000） */
	signed char	cDx;												/* 盤の左上が台NPCのマスの左上から何マスか（横。負は左。既定 -2） */
	signed char	cDy;												/* 同（縦。負は上。既定 -6） */
	signed char	cSeatDx;											/* 座る場所の、台NPCのマスからの相対位置（横。既定 0） */
	signed char	cSeatDy;											/* 同（縦。既定 1） */
	WORD		wVsSec;												/* 対戦の時間（秒。10〜600。既定 90。版 2 で追加） */
	BYTE		byPair;												/* ペア番号（同じマップ・同じ番号の台 2 台が対戦できる。0=ペアなし。版 2 で追加） */
	BYTE		byVersion;											/* 保存の版（PINBALLINFO_VERSION） */
	BYTE		abyReserved[PINBALLINFO_RESERVED];					/* 将来用（0 で保存する） */
	/* ここから版 3 で追加（盤の形と絵。末尾に足した。既定値・範囲は common/PinballInfo.h と common/Pinball.h の PinballShape）。
	   保存データに無い（古いデータ）項目は既定値（今までの定数・配置）になる */
	BYTE		byArt;												/* 絵のセット番号（0〜9。0=pinball_bg.png・pinball_parts.png、1〜=pinball_bg<番号>.png・pinball_parts<番号>.png。無ければ 0 番→図形。形・物理とは無関係） */
	WORD		wGravity;											/* 重力（1〜20。既定 5） */
	WORD		wEWall;												/* 壁の反発（0〜300 /256。既定 150） */
	WORD		wEArch;												/* アーチの反発（既定 90） */
	WORD		wETarget;											/* ターゲットの反発（既定 150） */
	WORD		wEBumper;											/* バンパーの反発（既定 256） */
	WORD		wEFlipper;											/* フリッパーの反発（既定 110） */
	WORD		wBumperKick;										/* バンパーが返す速さの下限（0〜1500。既定 640） */
	WORD		wFlipPower;											/* フリッパーの強さ（25〜200 ％。既定 100） */
	WORD		wLaunchPct;											/* 打ち出しの強さの倍率（50〜150 ％。既定 100） */
	WORD		wVMax;												/* 球の速さの上限（300〜1500。既定 900） */
	WORD		awBumperX[9];										/* バンパー 9 個の中心の x（15〜132。設計座標。0〜2 下側・3〜5 上側・6〜7 中ほど・8 フリッパーの上の真ん中） */
	WORD		awBumperY[9];										/* 同 y（20〜388。盤の上端からのドット） */
	WORD		awTargetX1[6];										/* ターゲット 6 つ（0〜2 下側・3〜5 上側）の横線の左端 x（8〜139） */
	WORD		awTargetX2[6];										/* 同 右端 x（左端より小さければ入れ替える） */
	WORD		awTargetY[6];										/* 同 y（20〜388） */
	/* ここから版 4 で追加（座る時に選べる盤。0 件なら今まで通り＝メニューなし・この台自身の設定で始まる） */
	BYTE		byBoardCount;										/* 選べる盤の件数（0〜8。0=メニューなし。1=その盤で始まる。2 以上=座る時に盤の選択モード（左右で盤を切り替えて X で始める）） */
	BYTE		byBoardPad;											/* 将来用（0） */
	WORD		awBoardInfo[PINBALLINFO_BOARDS];					/* 各盤の設定が入っているサブゲーム情報の番号（byType 6 のもの。盤の形・物理・絵だけを使う。自分自身の番号も可） */
	char		aszBoardName[PINBALLINFO_BOARDS][PINBALLINFO_BOARDNAME];	/* 各盤の名前（メニューに出す。UTF-8。空なら「盤N」） */
	/* ここから版 5 で追加（狙い的。保存データに無い古いデータは既定の位置） */
	WORD		awAimX1[2];											/* 狙い的 2 つ（0=左・1=右）の横線の左端 x（8〜139。既定 [30,90]） */
	WORD		awAimX2[2];											/* 同 右端 x（左端より小さければ入れ替える。既定 [70,127]） */
	WORD		awAimY[2];											/* 同 y（20〜388。既定 [224,224]） */
	/* ここから版 6 で追加（ランプ。2 つ＝0 が左・1 が右。保存データに無い古いデータは既定の値） */
	WORD		awRampX1[2];										/* ランプの入口（横線）の左端 x（8〜139。既定 [8,94]） */
	WORD		awRampX2[2];										/* 同 右端 x（左端より小さければ入れ替える。既定 [53,139]） */
	WORD		awRampY[2];											/* 同 y（20〜388。既定 [330,330]） */
	WORD		awRampOx[2];										/* ランプの出口の x（15〜132。既定 [50,110]） */
	WORD		awRampOy[2];										/* 同 y（20〜388。既定 [250,250]） */
	short		asRampVx[2];										/* 出口から出る球の横の速さ（1/120 秒あたりの 1/256 ドット。-900〜900。右向きが正。既定 [60,-60]） */
	short		asRampVy[2];										/* 同 縦の速さ（-900〜900。負が上向き。既定 [-420,-420]） */
	/* ここから版 7 で追加（使わない部品。保存データに無い古いデータは 0＝全部使う） */
	DWORD		dwPartsOff;											/* 使わない部品のビット（common/Pinball.h の PB_OFF_*。bit 0〜8=バンパー 0〜8・bit 9〜14=ターゲット 0〜5・bit 15〜16=狙い的 0〜1・bit 17〜18=ランプ 0〜1・bit 19〜21=ロールオーバー 0〜2・bit 22〜23=スリングショット 0〜1（版 9）。立てた部品は判定せず描かない。範囲外のビットは丸めて落とす。既定 0。「シンプルな台」は (1<<8)|(3<<15)|(3<<17)） */
	/* ここから版 8 で追加（部品の個数。保存データに無い古いデータは既定の個数＝バンパー 9・ターゲット 6。配列は先頭の「個数」ぶんだけ使い、足した分は下の Ex の配列に入る） */
	BYTE		byBumperCount;										/* バンパーの個数（0〜16。既定 9）。配列の番号（枠）は awBumperX の 0〜8 に続けて awBumperXEx の 0〜6 ＝ 9〜15 */
	BYTE		byTargetCount;										/* ターゲットの個数（0〜12。既定 6）。配列は awTargetX1 の 0〜5 に続けて awTargetX1Ex の 0〜5 ＝ 6〜11 */
	WORD		awBumperXEx[7];										/* 足したバンパー（枠 9〜15）の中心の x */
	WORD		awBumperYEx[7];										/* 同 y */
	WORD		awTargetX1Ex[6];									/* 足したターゲット（6〜11）の横線の左端 x */
	WORD		awTargetX2Ex[6];									/* 同 右端 x */
	WORD		awTargetYEx[6];										/* 同 y */
	/* ここから版 9 で追加（ロールオーバー・スリングショット。保存データに無い古いデータは 0 本・0 個＝無し。配列は先頭の個数ぶんだけ使う） */
	BYTE		byRollCount;										/* ロールオーバーのレーンの本数（0〜3。既定 0） */
	BYTE		bySlingCount;										/* スリングショットの数（0〜2。既定 0） */
	WORD		awRollX1[3];										/* ロールオーバー（アーチの下の通り抜けの横線）の左端 x（8〜139） */
	WORD		awRollX2[3];										/* 同 右端 x（左端より小さければ入れ替える） */
	WORD		awRollY[3];											/* 同 y（20〜388） */
	WORD		awSlingX1[2];										/* スリングショット（フリッパーの上の斜め壁）の一端の x（8〜139） */
	WORD		awSlingY1[2];										/* 同 y（20〜浅い所。common/Pinball.h の PB_SH_SY_MAX まで） */
	WORD		awSlingX2[2];										/* もう一端の x */
	WORD		awSlingY2[2];										/* 同 y */
} SUBGAME_PINBALLINFO, *PSUBGAME_PINBALLINFO;

/* サブゲーム：ピンボール情報(保存データ。管理者ウィンドウとの通信にも使う。INFO と同じ並び) */
typedef struct _SUBGAME_PINBALLINFOSAVE {
	WORD		wCoinItem;											/* コインのアイテム番号（0=無料） */
	BYTE		byCoinCount;										/* 必要な枚数（0=無料） */
	BYTE		byBalls;											/* 球数 */
	BYTE		bySaveSec;											/* ボールセーブの秒数（0=なし） */
	BYTE		byBandSide;											/* 帯の側（0=右・1=左） */
	WORD		wScoreBumper;										/* バンパーの得点 */
	WORD		wScoreTarget;										/* ターゲットの得点 */
	WORD		wScoreBonus;										/* ターゲット全部のボーナス */
	WORD		wComboMs;											/* コンボが続く時間（ミリ秒） */
	signed char	cDx;												/* 盤の左上（横） */
	signed char	cDy;												/* 盤の左上（縦） */
	signed char	cSeatDx;											/* 座る場所（横） */
	signed char	cSeatDy;											/* 座る場所（縦） */
	WORD		wVsSec;												/* 対戦の時間（秒） */
	BYTE		byPair;												/* ペア番号（0=ペアなし） */
	BYTE		byVersion;											/* 保存の版 */
	BYTE		abyReserved[PINBALLINFO_RESERVED];					/* 将来用 */
	/* ここから版 3（INFO と同じ並び） */
	BYTE		byArt;												/* 絵のセット番号 */
	WORD		wGravity;											/* 物理 */
	WORD		wEWall;
	WORD		wEArch;
	WORD		wETarget;
	WORD		wEBumper;
	WORD		wEFlipper;
	WORD		wBumperKick;
	WORD		wFlipPower;
	WORD		wLaunchPct;
	WORD		wVMax;
	WORD		awBumperX[9];										/* バンパーの配置 */
	WORD		awBumperY[9];
	WORD		awTargetX1[6];										/* ターゲットの配置 */
	WORD		awTargetX2[6];
	WORD		awTargetY[6];
	/* ここから版 4（INFO と同じ並び） */
	BYTE		byBoardCount;										/* 選べる盤の件数 */
	BYTE		byBoardPad;
	WORD		awBoardInfo[PINBALLINFO_BOARDS];					/* 各盤のサブゲーム情報の番号 */
	char		aszBoardName[PINBALLINFO_BOARDS][PINBALLINFO_BOARDNAME];	/* 各盤の名前 */
	/* ここから版 5（INFO と同じ並び） */
	WORD		awAimX1[2];											/* 狙い的の配置 */
	WORD		awAimX2[2];
	WORD		awAimY[2];
	/* ここから版 6（INFO と同じ並び） */
	WORD		awRampX1[2];										/* ランプの配置 */
	WORD		awRampX2[2];
	WORD		awRampY[2];
	WORD		awRampOx[2];
	WORD		awRampOy[2];
	short		asRampVx[2];
	short		asRampVy[2];
	/* ここから版 7（INFO と同じ並び） */
	DWORD		dwPartsOff;											/* 使わない部品のビット */
	/* ここから版 8（INFO と同じ並び） */
	BYTE		byBumperCount;										/* バンパーの個数 */
	BYTE		byTargetCount;										/* ターゲットの個数 */
	WORD		awBumperXEx[7];										/* 足したバンパー */
	WORD		awBumperYEx[7];
	WORD		awTargetX1Ex[6];									/* 足したターゲット */
	WORD		awTargetX2Ex[6];
	WORD		awTargetYEx[6];
	/* ここから版 9（INFO と同じ並び） */
	BYTE		byRollCount;										/* ロールオーバーの本数 */
	BYTE		bySlingCount;										/* スリングショットの数 */
	WORD		awRollX1[3];
	WORD		awRollX2[3];
	WORD		awRollY[3];
	WORD		awSlingX1[2];
	WORD		awSlingY1[2];
	WORD		awSlingX2[2];
	WORD		awSlingY2[2];
} SUBGAME_PINBALLINFOSAVE, *PSUBGAME_PINBALLINFOSAVE;

/* サブゲーム：SBOじゃんの台の情報（台1つぶんの設定。台NPCの台詞 "@j<サブゲーム情報の番号>" がこの情報を指す）
 *   実行中の値を持たない（遊んでいる最中の状態は SboSvrJan.cpp の卓の表に持つ）ので、INFO と INFOSAVE は同じ並び。
 *   チケットは迷路対戦の台（SUBGAME_MAZETABLEINFO）と同じ欄名・同じ意味。既定値・範囲の丸めは common/Janjan.h の JanjanInfoSetDefault / JanjanInfoClamp。
 *   項目を足す時は、この構造体の最後に足し、SboSvrSaveLoadSubGameInfo.cpp の s_aszNameJANJAN と s_aJanjanCol に 1 行ずつ足す（保存は項目名つきの列。足りない項目は既定値） */
#ifndef JANJAN_ROLE_MAX
#define JANJAN_ROLE_MAX				(16)							/* 役表の行の上限（common/Janjan.h と同じ値） */
#endif
#ifndef JANJAN_ROLE_NAME
#define JANJAN_ROLE_NAME			(25)							/* 役の名前の欄（UTF-8。全角 8 文字＝24 バイト＋終端。common/Janjan.h と同じ値） */
#endif
/* SBOじゃんの役表の 1 行（特別な 3 つ組。意味は common/Janjan.h の「役表」。全部 BYTE なので詰め物なし・30 バイト。通信（JANROLES）にも同じ形で載せる） */
typedef struct _JANJANROLE {
	char		szName[JANJAN_ROLE_NAME];						/* 役の名前（UTF-8・終端あり。全角 8 文字ほど） */
	BYTE		abyTile[3];										/* 絵柄 3 つ（各 0〜15。順不同の集合。丸めると昇順になる） */
	BYTE		byMeld;											/* 鳴ける相手（0=誰の捨て牌でも 1=左隣だけ 2=鳴き不可＝手の中だけ） */
	BYTE		byPoint;										/* 点数（1〜99） */
} JANJANROLE;
static_assert (sizeof (JANJANROLE) == 30, "JANJANROLE");

typedef struct _SUBGAME_JANJANINFO {
	BYTE		byCpuLevel;										/* CPU強さ（1=よわい・2=ふつう・3=つよい。0=既定の 2） */
	WORD		wTicketItemID;									/* 参加チケットのアイテム番号（byTicketNum が 0 なら使わない） */
	BYTE		byTicketNum;									/* 座る時に使うチケットの枚数（0=無料。席のマスでコマンド→道具→チケットを使って「はい」で座る。無料ならSキー） */
	WORD		wWaitSec;										/* 参加募集の待ち時間（秒。最初の人が座ってから開始まで。0=既定の 60。5〜600 に丸める） */
	/* ここから役表（特別な 3 つ組。0 件＝今まで通り。保存・管理者ウィンドウとの通信は後ろの項目の有無を見分ける） */
	BYTE		byRoleCount;									/* 役表の行の数（0〜JANJAN_ROLE_MAX） */
	BYTE		byRolePad;
	JANJANROLE	aRole[JANJAN_ROLE_MAX];							/* 役表（byRoleCount 行ぶん有効） */
} SUBGAME_JANJANINFO, *PSUBGAME_JANJANINFO;

/* サブゲーム：SBOじゃんの台の情報(保存データ。管理者ウィンドウとの通信にも使う。実行用と同じ中身) */
typedef SUBGAME_JANJANINFO SUBGAME_JANJANINFOSAVE, *PSUBGAME_JANJANINFOSAVE;

/* サブゲーム：サッカーの設定（コート・ルール・チーム・作戦の表。docs/soccer.md）
 *   データ API（subGame の byType 9）とデータファイル専用。通信（管理者ウィンドウ）には載せない（クライアントには種別だけ送る）。
 *   チームと作戦は入れ子の配列なので、検証済みの JSON 文字列で持つ（空 = 既定の 2 チーム・既定の作戦 2 種）。
 *   読み書きと既定値は SboSvr/src/SboSvrSoccerConfig.cpp。座標は SboSvrSoccer.h / CharProcSOCCER.h の SOCCERCOURT・SOCCERENTRY と同じ意味。 */
#define SOCCERCFG_TEAMS_JSON		(1024)							/* チームの JSON（終端含む） */
#define SOCCERCFG_TACTICS_JSON		(65536)							/* 作戦の表の JSON（終端含む） */
#define SOCCERCFG_TEXTS_JSON		(4096)							/* 受付・選手の台詞（texts の JSON オブジェクト。既定から変えた項目だけ。終端含む） */
#define SOCCERCFG_TUNE_MAX			(26)								/* 調整値（rules の judgeMs・stalemateSec など。SboSvrSoccerConfig.h の SOCCERTUNE_*）の枠の数。今は 26 個すべて使っている（増やすとメモリ上の形が変わる。保存は JSON なので保存データには影響しない） */
typedef struct _SUBGAME_SOCCERINFO {
	DWORD		dwMapID;										/* コートのマップ（map の dwID） */
	WORD		wX1, wY1, wX2, wY2;								/* 床の範囲（両端を含む） */
	WORD		wGoalY1, wGoalY2;								/* ゴールの縦の範囲（床の左端・右端のこの行） */
	WORD		wBallX, wBallY;									/* ボールの定位置 */
	WORD		wGateX, wGateY;									/* 入口のマス（床の外で床に隣り合うマス） */
	WORD		wSpawnY;										/* 登場場所の行 */
	WORD		wSpawnX0, wSpawnX1;								/* チーム 0・1 の先頭の登場場所の列 */
	WORD		wScoreY;										/* 得点板 NPC の行（±1 行まで探す） */
	WORD		wTimeSec;										/* 試合時間（秒） */
	BYTE		byWinScore;										/* 先取で終わる点 */
	BYTE		byNoticeFive;									/* 残り 5 分の案内（1=出す） */
	BYTE		byNoticeOne;									/* 残り 1 分の案内（1=出す） */
	WORD		wTune[SOCCERCFG_TUNE_MAX];					/* 調整値（SOCCERTUNE_* の並び。単位・範囲・既定は SboSvrSoccerConfig.cpp の表） */
	char		szTeams[SOCCERCFG_TEAMS_JSON];					/* チームの配列（JSON。空 = 既定） */
	char		szTactics[SOCCERCFG_TACTICS_JSON];				/* 作戦の配列（JSON。空 = 既定） */
	char		szTexts[SOCCERCFG_TEXTS_JSON];					/* 受付の聞き取りのコマンド語・返事・説明・あいさつ・コイントスの文（JSON のオブジェクト。空 = すべて既定） */
} SUBGAME_SOCCERINFO, *PSUBGAME_SOCCERINFO;

/* サブステータス情報(すごろく) */
typedef struct _SUBSTATUS_SUGOROKU {
	BYTE		byType;												/* サブゲーム種別 */
	BYTE		byID;												/* サブゲームID */
	BYTE		byState;											/* 状態 */
	BYTE		byReserve1;
	BYTE		byReserve2;
	BYTE		byFlgViewer			: 1;							/* 観客として参加 */
	BYTE		byFlgReserve		: 7;							/* 予約 */
} SUBSTATUS_SUGOROKU, *PSUBSTATUS_SUGOROKU;

/* サブゲーム：迷路対戦の台の情報（実行用）。NPC の台詞 "@k<サブゲーム番号>" から参照する（common/MazeTable.h）。実行中だけの状態は持たない */
typedef struct _SUBGAME_MAZETABLEINFO {
	char		szName[MAX_CHARNAMEBUF];							/* 台の名前（管理用の呼び名。ゲーム中は使わない） */
	char		chDx;												/* 盤の左上が台NPCのマスの左上から何タイルか（X。既定 -5） */
	char		chDy;												/* 同（Y。既定 -9） */
	char		chSdx;												/* 座る場所1（プレイヤー0＝下側）の台NPCからの相対位置（X。既定 0） */
	char		chSdy;												/* 同（Y。既定 1） */
	char		chSdx2;												/* 座る場所2（プレイヤー1＝上側）の台NPCからの相対位置（X。既定 0） */
	char		chSdy2;												/* 同（Y。既定 -10） */
	WORD		wFloorA;											/* 床パーツA（マップパーツID。0=既定のコード描画の単色） */
	WORD		wFloorB;											/* 床パーツB（市松の相手。0ならAだけの単色） */
	WORD		wGap;												/* 隙間パーツ（壁の通り道の地。0=既定） */
	BYTE		byCpuLevel;											/* CPU強さ（0=CPUなし・1=よわい・2=ふつう・3=つよい） */
	WORD		wCpuGrpID;											/* CPUのキャラ画像（NPCの見た目 wGrpID と同じ意味。0=色付きの丸） */
	char		szCpuName[MAX_CHARNAMEBUF];							/* CPUの名前表示（空なら「CPU」） */
	WORD		wTicketItemID;										/* 参加チケットのアイテム番号（byTicketNum が 0 なら使わない） */
	BYTE		byTicketNum;										/* 座る時に使うチケットの枚数（0=無料。席のマスでコマンド→道具→チケットを使うと座る。Sキーでは座れない） */
	WORD		wCpuScriptID;										/* CPUの頭脳スクリプト番号（NPCSCRIPTINFO の wID。0=なし＝今までの C++ の CPU。docs/maze-attack.md。後ろに足した項目） */
} SUBGAME_MAZETABLEINFO, *PSUBGAME_MAZETABLEINFO;

/* サブゲーム：迷路対戦の台の情報(保存データ。実行用と同じ中身) */
typedef SUBGAME_MAZETABLEINFO SUBGAME_MAZETABLEINFOSAVE, *PSUBGAME_MAZETABLEINFOSAVE;

/* 座標用構造体 */
typedef struct _XYINFO {
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
} XYINFO, *PXYINFO;

/* 吹き出しアニメーション情報 */
typedef struct _COMEFCANIMEINFO {
	BYTE		byWait;												/* 待ち時間(×１０ミリ秒) */
	BYTE		byGrpID;											/* グラフィックID */
} COMEFCANIMEINFO, *PCOMEFCANIMEINFO;

/* 吹き出し情報 */
typedef struct _COMEFCINFO {
	BYTE				byAnimeCount;								/* アニメーションコマ数 */
	BYTE				bySound;									/* 使った時に鳴らす音 */
	PCOMEFCANIMEINFO	pAnime;										/* アニメーション情報 */
} COMEFCINFO, *PCOMEFCINFO;

/* エフェクトアニメーション情報 */
typedef struct _EFCANIMEINFOOLD {
	BYTE		byWait;												/* 待ち時間(×１０ミリ秒) */
	WORD		wGrpID;												/* グラフィックID */
} EFCANIMEINFOOLD, *PEFCANIMEINFOOLD;

/* エフェクト情報 */
typedef struct _EFCINFOOLD {
	BYTE				byAnimeCount;								/* アニメーションコマ数 */
	BYTE				byLevel;									/* 透明度 */
	BYTE				bySound;									/* 効果音ID */
	PEFCANIMEINFOOLD	pAnime;										/* アニメーション情報 */
} EFCINFOOLD, *PEFCINFOOLD;

/* アニメーション情報 */
typedef struct _ANIMEINFO {
	BYTE		byWait;												/* 待ち時間(×１０ミリ秒) */
	BYTE		byLevel;											/* 透明度 */
	WORD		wGrpID;												/* グラフィックID */
	WORD		wBackID;											/* 重ね合わせ時の背景ID */
} ANIMEINFO, *PANIMEINFO;

/* 文字エフェクト情報 */
typedef struct _CHAREFCINFO {
	COLORREF	color;												/* 表示色 */
	BYTE		byStage;											/* 処理番号 */
	char		chY;												/* 表示Y座標 */
	DWORD		dwLastProc;											/* 最後に処理した時間 */
	char		szMsg[MAX_LENCHAREFC];								/* 表示文字列 */
} CHAREFCINFO, *PCHAREFCINFO;

/* マップパーツ情報 */
typedef struct _MAPPARTSINFO {
	BYTE		byViewType;											/* 表示種別 */
	BYTE		byHitType;											/* 当たり判定種別 */
	BYTE		byAnimeType;										/* アニメーション種別 */
	BYTE		byAnimeNo;											/* アニメーションコマ番号 */
	BYTE		byAnimeCount;										/* アニメーションコマ数 */
	BYTE		byLevel;											/* 透明度 */
	BYTE		byLight;											/* 灯りの範囲(マス。0なら光らない。暗いマップで周りを照らす) */
	WORD		wGrpID;												/* グラフィックID */
	WORD		wBackID;											/* 重ね合わせ時の背景ID */
	BYTE		byDamage;											/* ダメージ床：1歩ごとのダメージ(0ならダメージ床ではない。HPは1で止まり倒れない) */
	BYTE		byPoison;											/* ダメージ床：踏むと毒になる秒数(0なら毒にならない。毒の強さは byDamage) */
	BYTE		byLow;												/* 低い：1なら、ぶつかるが灯り・矢・飛ぶ特技・見通しは越える(水面・柵など。カウンターと同じ) */
	BYTE		byAmbient;											/* 環境音の種類(AMBIENT_。0=なし。全マップ共通。マップごとの上書きは MAPINFO の aPartsAmbient) */
	DWORD		dwLastAnime;										/* 最後にアニメーションした時間 */
	ANIMEINFO	*pAnimeInfo;										/* アニメーション情報 */
} MAPPARTSINFO, *PMAPPARTSINFO;

/* 「低い」「環境音」は保存形式の大きさを変えないよう、保存用の byLight の空きビットに入れる。
   灯りは 0〜7 なので下位 3 ビット(0x07)、環境音(0〜AMBIENT_MAX=10)は次の 4 ビット(0x78)、「低い」は最上位ビット(0x80)。
   今のデータ(灯りだけ・低いだけ)はそのまま読める。環境音が AMBIENT_MAX を超える値で読めた時は 0(なし)にする */
#define MAPPARTS_SAVE_LOWBIT		0x80
#define MAPPARTS_SAVE_LIGHT(p)		((BYTE)((p)->byLight & 0x07))
#define MAPPARTS_SAVE_LOW(p)		((BYTE)(((p)->byLight & MAPPARTS_SAVE_LOWBIT) ? 1 : 0))
#define MAPPARTS_SAVE_AMBIENT(p)	((BYTE)(((((p)->byLight >> 3) & 0x0F) <= AMBIENT_MAX) ? (((p)->byLight >> 3) & 0x0F) : 0))
#define MAPPARTS_MAKE_SAVELIGHT(p)	((BYTE)(((p)->byLight & 0x07) | ((((p)->byAmbient <= AMBIENT_MAX) ? (p)->byAmbient : 0) << 3) | ((p)->byLow ? MAPPARTS_SAVE_LOWBIT : 0)))

/* マップパーツ情報保存用 */
typedef struct _MAPPARTSINFOSAVE {
	BYTE		byViewType;											/* 表示種別 */
	BYTE		byHitType;											/* 当たり判定種別 */
	BYTE		byAnimeType;										/* アニメーション種別 */
	BYTE		byAnimeCount;										/* アニメーションコマ数 */
	BYTE		byLevel;											/* 透明度 */
	BYTE		byLight;											/* 灯りの範囲(マス。0なら光らない。暗いマップで周りを照らす) */
	WORD		wGrpID;												/* グラフィックID */
	WORD		wBackID;											/* 重ね合わせ時の背景ID */
	BYTE		byDamage;											/* ダメージ床：1歩ごとのダメージ(0ならダメージ床ではない。HPは1で止まり倒れない) */
	BYTE		byPoison;											/* ダメージ床：踏むと毒になる秒数(0なら毒にならない。毒の強さは byDamage) */
	ANIMEINFO	*pAnimeInfo;										/* アニメーション情報 */
} MAPPARTSINFOSAVE, *PMAPPARTSINFOSAVE;

/* イベント情報 */
typedef struct _EVENTINFO {
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
	BYTE		byType;												/* 種別 */
	PVOID		pData;												/* データ */
} EVENTINFO, *PEVENTINFO;

/* アイテム配置情報 */
typedef struct _ITEMPOSINFO {
	DWORD		dwMapID;											/* マップID */
	DWORD		dwID;												/* アイテムID */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
} ITEMPOSINFO, *PITEMPOSINFO;

/* アイテム情報 */
typedef struct _ITEMINFO {
	char		szName[MAX_ITEMNAME];								/* アイテム名 */
	BYTE		byType;												/* 種別 */
	BYTE		byData;												/* 付加データ */
	BYTE		byFlg;												/* フラグ */
	BYTE		bySound;											/* 使った時に鳴らす音 */
	BYTE		bySexDistinction;									/* 性別による種別 */
	BYTE		byEraseProbability;									/* 無くなる確率 */
	WORD		wGrpID;												/* グラフィックID */
	DWORD		dwGold;												/* 値段 */
	PVOID		pData;												/* 詳細情報 */
	LPSTR		pMsg;												/* 使った時のメッセージ */
} ITEMINFO, *PITEMINFO;

/* アイテム情報(指定座標へ移動) */
typedef struct _ITEMINFO_RURA {
	DWORD		dwEnableMapID;										/* 使用限定するマップID(先頭ビットはフラグ) */
	DWORD		dwMapID;											/* 移動先マップID */
	DWORD		dwX;												/* 移動先X座標 */
	DWORD		dwY;												/* 移動先Y座標 */
} ITEMINFO_RURA, *PITEMINFO_RURA;

/* アイテム情報(HP回復) */
typedef struct _ITEMINFO_HPUP {
	BYTE		byRate;												/* 確立で回復？ */
	WORD		wMin;												/* 最低回復値 */
	WORD		wMax;												/* 最大回復値 */
} ITEMINFO_HPUP, *PITEMINFO_HPUP;

/* アイテム情報(武器) */
typedef struct _ITEMINFO_WEAPON {
	BYTE		byEfcID;											/* 攻撃時に発動するエフェクト番号 */
	BYTE		byMin;												/* 攻撃力減少幅 */
	BYTE		byAtackType;										/* 攻撃種別 */
	BYTE		byData1;											/* 付加データ1 */
	BYTE		byData2;											/* 付加データ2 */
	BYTE		byData3;											/* 付加データ3 */
	BYTE		byData4;											/* 付加データ4 */
	BYTE		byData5;											/* 付加データ5 */
	WORD		wEqu;												/* 装備できるキャラ情報 */
} ITEMINFO_WEAPON, *PITEMINFO_WEAPON;

/* アイテム情報(鎧) */
typedef struct _ITEMINFO_ARMOR {
	WORD		wEqu;												/* 装備できるキャラ情報 */
} ITEMINFO_ARMOR, *PITEMINFO_ARMOR;

/* アイテム情報(盾) */
typedef struct _ITEMINFO_SHILD {
	WORD		wEqu;												/* 装備できるキャラ情報 */
} ITEMINFO_SHILD, *PITEMINFO_SHILD;

/* アイテム情報(兜) */
typedef struct _ITEMINFO_HELMET {
	WORD		wEqu;												/* 装備できるキャラ情報 */
} ITEMINFO_HELMET, *PITEMINFO_HELMET;

/* アイテム情報(種) */
typedef struct _ITEMINFO_SEED {
	BYTE		byType;												/* 種類 */
	WORD		wMax;												/* 上限値 */
} ITEMINFO_SEED, *PITEMINFO_SEED;

/* アイテム情報(サブゲーム参加) */
typedef struct _ITEMINFO_SUBGAME {
	BYTE		byType;												/* 種類 */
} ITEMINFO_SUBGAME, *PITEMINFO_SUBGAME;

/* アイテム情報(酒) */
typedef struct _ITEMINFO_SAKE {
	char		chPoint;											/* 度数 */
} ITEMINFO_SAKE, *PITEMINFO_SAKE;

/* アイテム情報(装備(小手)) */
typedef struct _ITEMINFO_EQU_HAND {
	WORD		wEqu;												/* 装備できるキャラ情報 */
} ITEMINFO_EQU_HAND, *PITEMINFO_EQU_HAND;

/* アイテム情報(装備(靴)) */
typedef struct _ITEMINFO_EQU_LEG {
	WORD		wEqu;												/* 装備できるキャラ情報 */
} ITEMINFO_EQU_LEG, *PITEMINFO_EQU_LEG;

/* アイテム情報(装備(首飾り)) */
typedef struct _ITEMINFO_EQU_ACC1 {
	BYTE		byEquType;											/* 装備効果 */
	WORD		wEqu;												/* 装備できるキャラ情報 */
} ITEMINFO_EQU_ACC1, *PITEMINFO_EQU_ACC1;

/* アイテム情報(装備(指輪1)) */
typedef struct _ITEMINFO_EQU_ACC2 {
	BYTE		byEquType;											/* 装備効果 */
	WORD		wEqu;												/* 装備できるキャラ情報 */
} ITEMINFO_EQU_ACC2, *PITEMINFO_EQU_ACC2;

/* アイテム情報(装備(指輪2)) */
typedef struct _ITEMINFO_EQU_ACC3 {
	BYTE		byEquType;											/* 装備効果 */
	WORD		wEqu;												/* 装備できるキャラ情報 */
} ITEMINFO_EQU_ACC3, *PITEMINFO_EQU_ACC3;

/* アイテム情報(メッセージ表示) */
typedef struct _ITEMINFO_MSG {
	BYTE		byType;												/* 表示種別 */
	BYTE		byEfectID;											/* エフェクト番号 */
	char		szCharEfc[MAX_LENCHAREFC];							/* 文字エフェクト */
	LPSTR		pMsgTo;												/* 他のキャラに使った時のメッセージ */
	LPSTR		pMsgMe;												/* 他のキャラに使われた時のメッセージ */
} ITEMINFO_MSG, *PITEMINFO_MSG;

/* アイテム情報(キャラ画像変更) */
typedef struct _ITEMINFO_GRPCHG {
	WORD		wGrpID;												/* 変更するグラフィックID（０は記録した画像） */
} ITEMINFO_GRPCHG, *PITEMINFO_GRPCHG;

/* アイテム情報(明かり) */
typedef struct _ITEMINFO_LIGHT {
	BYTE		byLevel;											/* 明るさレベル */
	WORD		wTime;												/* 維持時間 */
} ITEMINFO_LIGHT, *PITEMINFO_LIGHT;

/* アイテム情報(HP減少) */
typedef struct _ITEMINFO_HPDOWN {
	BYTE		byEfectID;											/* エフェクト番号 */
	BYTE		byRate;												/* 確立で減少？ */
	WORD		wMin;												/* 最低減少値 */
	WORD		wMax;												/* 最大減少値 */
} ITEMINFO_HPDOWN, *PITEMINFO_HPDOWN;

/* アイテム情報(魔法習得) */
typedef struct _ITEMINFO_MAGIC {
	BYTE		byID;												/* 習得する魔法 */
} ITEMINFO_MAGIC, *PITEMINFO_MAGIC;

/* アイテム情報(Mana回復) */
typedef struct _ITEMINFO_MANAUP {
	BYTE		byRate;												/* 確立で減少？ */
	WORD		wMin;												/* 最低回復値 */
	WORD		wMax;												/* 最大回復値 */
} ITEMINFO_MANAUP, *PITEMINFO_MANAUP;

/* アイテム情報(HP・Mana回復) */
typedef struct _ITEMINFO_HPMANAUP {
	BYTE		byRateHP;											/* 確立で減少？(HP) */
	BYTE		byRateMana;											/* 確立で減少？(Mana) */
	WORD		wMinHP;												/* 最低回復値(HP) */
	WORD		wMaxHP;												/* 最大回復値(HP) */
	WORD		wMinMana;											/* 最低回復値(Mana) */
	WORD		wMaxMana;											/* 最大回復値(Mana) */
} ITEMINFO_HPMANAUP, *PITEMINFO_HPMANAUP;

/* アイテム情報(蘇生) */
typedef struct _ITEMINFO_RESURRECTION {
	BYTE		byRate;												/* 回復率 */
} ITEMINFO_RESURRECTION, *PITEMINFO_RESURRECTION;

/* 装備情報 */
typedef struct _EQUUSERINFO {
	char		szName[MAX_EQUNAME];								/* 名前 */
	BYTE		byCount;											/* 保存している職業数 */
	PBYTE		paJobIDTbl;											/* 職業一覧 */
} EQUUSERINFO, *PEQUUSERINFO;

/* 魔法利用者種別情報 */
typedef struct _MAGICUSERINFO {
	char		szName[MAX_EQUNAME];								/* 名前 */
	BYTE		byCount;											/* 保存している職業数 */
	PBYTE		paJobIDTbl;											/* 職業一覧 */
} MAGICUSERINFO, *PMAGICUSERINFO;

/* 魔法情報 */
typedef struct _MAGICINFO {
	char		szName[MAX_MAGICNAME];								/* 名前 */
	BYTE		byType;												/* 効果種別 */
	BYTE		byTypeInfoID;										/* 種別情報ID */
	BYTE		byUserInfo;											/* 利用情報 */
	BYTE		byTarget;											/* 使用対象 */
	BYTE		byTargetType;										/* 発動種別 */
	BYTE		byTargetArea;										/* 発動範囲 */
	BYTE		byTargetCount;										/* 発動人数 */
	BYTE		byTargetEfectID;									/* エフェクト番号（相手） */
	BYTE		byUserEfectID;										/* エフェクト番号（利用者） */
	BYTE		byTime;												/* 詠唱時間(1で1秒10で10秒) */
	BYTE		byAttr;												/* 属性 */
	WORD		wData1;												/* 付加データ */
	WORD		wData2;												/* 付加データ */
	WORD		wData3;												/* 付加データ */
	WORD		wData4;												/* 付加データ */
	WORD		wMana;												/* 消費Mana */
	char		szExplain[MAX_MAGICEXPLAIN];						/* 説明文（空なら数値から自動で作る） */
	BYTE		byCancelCastOnMove;								/* 0=移動中は減速、1=移動で中断 */
} MAGICINFO, *PMAGICINFO;

/* 店情報 */
typedef struct _SHOPINFO {
	BYTE		byCountItem;										/* 売り物数 */
	WORD		awItem[MAX_SHOPITEM];								/* 売り物 */
	LPSTR		apMsg[MAX_SHOPMSG];									/* メッセージへのポインタテーブル */
	DWORD		dwItemCRC;											/* 売り物用チェックサム */
	DWORD		dwMsgCRC[MAX_SHOPMSG];								/* メッセージ用チェックサム */
} SHOPINFO, *PSHOPINFO;

/* オブジェクト情報 */
typedef struct _OBJINFO {
	BYTE		byTypeMain;											/* 種別（メイン） */
	BYTE		byTypeSub;											/* 種別（サブ） */
	BYTE		byX;												/* X座標 */
	BYTE		byY;												/* Y座標 */
	WORD		wGrpID;												/* グラフィックID */
	BYTE		byHitType;											/* 当たり判定種別 */
	BYTE		byAnimeType;										/* アニメーション種別 */
	BYTE		byAnimeNo;											/* アニメーションコマ番号 */
	BYTE		byAnimeCount;										/* アニメーションコマ数 */
	BYTE		byLevel;											/* 透明度 */
	BYTE		byData[8];											/* 汎用データ */
	DWORD		dwLastAnime;										/* 最後にアニメーションした時間 */
	ANIMEINFO	*pAnimeInfo;										/* アニメーション情報 */
} OBJINFO, *POBJINFO;

/* 暗くする範囲（マップの一部だけ暗くする。地上から階段で洞窟へ降りるマップなど） */
#define MAX_MAPDARKAREA		8										/* 1マップに置ける範囲の数 */
#define MAPDARK_BRIGHT		0										/* 暗くしない */
#define MAPDARK_DARK		1										/* 暗くする */
#define MAPDARK_HIDE		2										/* 明るい。ただし壁や扉の向こうは見えない */
typedef struct _MAPDARKAREA {
	WORD			wX1;											/* 左上X */
	WORD			wY1;											/* 左上Y */
	WORD			wX2;											/* 右下X（この列も含む） */
	WORD			wY2;											/* 右下Y（この行も含む） */
	BYTE			byDark;											/* 範囲の種類(MAPDARK_*) */
	BYTE			byReserve;										/* 予備 */
} MAPDARKAREA, *PMAPDARKAREA;

/* マップの光源（天井の灯りなど、パーツが無くても照らす所） */
#define MAX_MAPLIGHT		16										/* 1マップに置ける光源の数 */
#define MAPLIGHT_RANGE_MAX	7										/* 灯りの範囲の上限(マス。パーツの灯りも同じ) */
typedef struct _MAPLIGHT {
	WORD			wX;												/* X */
	WORD			wY;												/* Y */
	BYTE			byRange;										/* 灯りの範囲(マス。1〜7) */
	BYTE			byPower;										/* 強さ(%。1〜100、0 は 100 と同じ) */
	BYTE			byFlg;											/* MAPLIGHTFLG_* */
	BYTE			byReserve;										/* 予備 */
} MAPLIGHT, *PMAPLIGHT;
#define MAPLIGHTFLG_NOFLICKER	(0x01)								/* ゆらめかない */
#define MAPLIGHTFLG_WARM		(0x02)								/* 暖色(炎のような橙色) */

/* マップごとのパーツの灯りの上書き（パーツの灯りの範囲 byLight は全マップ共通なので、
   このマップだけ別の範囲にしたいパーツを並べる。0 にするとこのマップでは光らない） */
#define MAX_MAPPARTSLIGHT	8										/* 1マップに置けるパーツの灯りの上書きの数 */
typedef struct _MAPPARTSLIGHT {
	WORD			wParts;											/* パーツ番号 */
	BYTE			byLight;										/* このマップでの灯りの範囲(マス。0〜7。0=光らない) */
	BYTE			byReserve;										/* 予備 */
} MAPPARTSLIGHT, *PMAPPARTSLIGHT;

/* マップごとの時間帯と季節（管理者が手動で切り替える。マップごとに持ち、そのマップにいる全員に同じ見た目で効く） */
#define MAPTIMEZONE_NONE	0										/* 設定なし（ふだんの見た目） */
#define MAPTIMEZONE_MORNING	1										/* 朝 */
#define MAPTIMEZONE_NOON	2										/* 昼 */
#define MAPTIMEZONE_EVENING	3										/* 夕 */
#define MAPTIMEZONE_NIGHT	4										/* 夜 */
#define MAPSEASON_NONE		0										/* 設定なし（ふだんの見た目） */
#define MAPSEASON_SPRING	1										/* 春 */
#define MAPSEASON_SUMMER	2										/* 夏 */
#define MAPSEASON_AUTUMN	3										/* 秋 */
#define MAPSEASON_WINTER	4										/* 冬 */
/* 季節ごとのパーツの置き換え表（今の季節が bySeason の行だけ、マップのパーツ wFrom を wTo で描く。見た目だけで当たり判定は変えない） */
#define MAX_MAPSEASONPARTS	64										/* 1マップに置ける置き換えの数（全季節の合計） */
typedef struct _MAPSEASONPARTS {
	BYTE			bySeason;										/* 季節(MAPSEASON_SPRING〜WINTER) */
	BYTE			byReserve;										/* 予備 */
	WORD			wFrom;											/* 置き換え前のパーツ番号 */
	WORD			wTo;											/* 置き換え後のパーツ番号 */
} MAPSEASONPARTS, *PMAPSEASONPARTS;

/* 環境音（マスの近くで鳴る音。同じ種類は画面まわりで 1 本にまとめ、一番近い音源までの距離で音量を決める。時間帯で鳴る/鳴らないが変わる） */
#define AMBIENT_NONE		0										/* 鳴らさない */
#define AMBIENT_WAVE		1										/* 波 */
#define AMBIENT_RIVER		2										/* 川 */
#define AMBIENT_WIND		3										/* 風 */
#define AMBIENT_RAIN		4										/* 雨 */
#define AMBIENT_FIRE		5										/* 焚き火 */
#define AMBIENT_CAVE		6										/* 洞窟の水滴 */
#define AMBIENT_INSECT		7										/* 虫 */
#define AMBIENT_FORGE		8										/* 鍛冶の槌 */
#define AMBIENT_BIRD		9										/* 鳥 */
#define AMBIENT_TAVERN		10										/* 酒場のざわめき */
#define AMBIENT_MAX			10										/* 種類の最大 */
/* マップごとのパーツの音の上書き（パーツの byAmbient は全マップ共通。このマップだけ別の種類にする。0=このマップでは鳴らさない） */
#define MAX_MAPPARTSAMBIENT	8										/* 1マップに置けるパーツの音の上書きの数 */
typedef struct _MAPPARTSAMBIENT {
	WORD			wParts;											/* パーツ番号 */
	BYTE			byAmbient;										/* このマップでの音の種類(AMBIENT_) */
	BYTE			byReserve;										/* 予備 */
} MAPPARTSAMBIENT, *PMAPPARTSAMBIENT;
/* マスに置く音源（パーツと関係なく、そのマスから鳴る） */
#define MAX_MAPAMBIENTSRC	16										/* 1マップに置ける音源の数 */
typedef struct _MAPAMBIENTSRC {
	WORD			wX;												/* X */
	WORD			wY;												/* Y */
	BYTE			byKind;											/* 音の種類(AMBIENT_) */
	BYTE			byRange;										/* 届く範囲(マス。1〜16) */
	BYTE			byVolume;										/* 音量(0〜100) */
	BYTE			byReserve;										/* 予備 */
} MAPAMBIENTSRC, *PMAPAMBIENTSRC;

/* 印で変わるマス（その人の記録を見て、マスのパーツをその人の画面だけ別のパーツに差し替える。サーバーだけが持つ。
   差し替えるのはパーツの 1 層（pwMap）だけ）。種類が 3 つある。
   (a) MAPSWAPKIND_FLAG 印で変わる（物語のしかけ用。依頼を終えた人にだけ橋がかかる、崩れた壁が通れる、など）：
       wFlag の印を見る。byCmp=0 は「印が立っている時に差し替え」、1 は「印が立っていない時に差し替え」。
   (b) MAPSWAPKIND_CHEST 宝箱：wChestNo（全マップ通しの番号 0〜2047）の「開けた宝箱の記録」（キャラの abyChestOpened）が
       立っている人にだけ wParts（開いた後のパーツ）に差し替える。記録がまだ立っていない人が目の前のそのマスを調べると、
       wGiveItem を渡して（持ち物がいっぱいなら渡さず、記録も立てない）記録を立てて szMsg を出す。印で変わる行の wFlag・byCmp は使わない。
       wNeedFlag（キャラの印 0〜1023。FLAG_NOBIT=条件なし）があれば、その印が立っている人だけ開けられる。立っていない人が調べると、
       開けず（品を渡さない・記録も立てない・開いた絵にしない）szLockMsg（空なら既定文）をその人だけに出す
   (c) MAPSWAPKIND_RECYCLE リサイクル箱（docs/recycle.md）：wBoxNo（全マップ通しの番号 1〜MAX_RECYCLEBOX。宝箱の番号とは別。
       中身はこの番号ごとに持つ）。閉じた絵は「ふだんのマップのパーツそのもの」で、wParts は開いた絵。正面で調べた人の画面だけ、
       窓を開いている間 wParts に差し替わる（キャラの wRecycleBox が自分の番号の時）。印・開けた記録は使わない */
#define MAX_MAPSWAP			64										/* 1マップに置ける「印で変わるマス」の数 */
#define MAX_MAPSWAPMSG		96										/* 調べた時の文のバイト数（UTF-8・終端含む） */
#define MAX_MAPSWAPMEMO		64										/* 管理用のメモのバイト数（UTF-8・終端含む） */
#define MAPSWAPCMP_ON		0										/* 印が立っている時に差し替える */
#define MAPSWAPCMP_OFF		1										/* 印が立っていない時に差し替える */
#define MAPSWAPKIND_FLAG	0										/* 印で変わる */
#define MAPSWAPKIND_CHEST	1										/* 宝箱 */
#define MAPSWAPKIND_RECYCLE	2										/* リサイクル箱 */
typedef struct _MAPSWAP {
	WORD			wX;												/* X */
	WORD			wY;												/* Y */
	WORD			wFlag;											/* 印の番号(0〜1023。印で変わる行) */
	BYTE			byCmp;											/* MAPSWAPCMP_*（印で変わる行） */
	BYTE			byKind;											/* MAPSWAPKIND_* */
	WORD			wParts;											/* 差し替え後のパーツ番号 */
	WORD			wGiveItem;										/* 調べた時に渡すアイテム(0=無し。宝箱の行) */
	union {
		WORD		wChestNo;										/* 宝箱の番号(0〜2047。全マップ通しで重ならない。宝箱の行) */
		WORD		wBoxNo;											/* リサイクル箱の番号(1〜MAX_RECYCLEBOX。全マップ通しで重ならない。リサイクル箱の行。同じ欄を使う) */
	};
	char			szMsg[MAX_MAPSWAPMSG];							/* 調べた時の文(UTF-8。空=無し。宝箱の行) */
	char			szMemo[MAX_MAPSWAPMEMO];						/* 管理用のメモ(UTF-8。例「ルシー 港の倉庫の奥」。プレイヤーには出さない) */
	/* ここから後ろは後から足した欄。マップの保存では aSwap には含めず、別の項目 aSwapLock に書く（古いデータ・古いサーバーと互換） */
	WORD			wNeedFlag;										/* 開けるのに要る印の番号(0〜1023。FLAG_NOBIT=条件なし。宝箱の行) */
	char			szLockMsg[MAX_MAPSWAPMSG];						/* 印が無くて開けられない時の文(UTF-8。空=既定文。宝箱の行) */
} MAPSWAP, *PMAPSWAP;
#define MAPSWAP_BASESIZE	(offsetof (MAPSWAP, wNeedFlag))		/* 保存の aSwap の 1 行の大きさ(wNeedFlag より前) */
#define MAPSWAP_LOCKSIZE	(sizeof (WORD) + MAX_MAPSWAPMSG)		/* 保存の aSwapLock の 1 行の大きさ(wNeedFlag と szLockMsg) */

/* 印・数値で変わる範囲（レイヤー。サーバーだけが持つ。保存する）。
   物語の進み具合（キャラごとの印 0〜1023・数値 0〜127 番の値 0〜255）で、マップの四角い範囲を、その人の画面だけ別のパーツに差し替える。
   見た目と通れるか（当たり判定）の両方に効く（本人のサーバー側の移動判定も、その人の見え方で行う。敵 NPC は今までどおり元のマップ）。
   「印で変わるマス」（MAPSWAP。1 マスずつ・印の ON/OFF だけ）より下に重なる（最後に効くのは MAPSWAP）。レイヤーどうしは番号の大きいほうが上。
   中身は 2 通り。
   (a) MAPLAYERMODE_FILL    範囲を wParts 1 種類で塗りつぶす（wParts=0 も「パーツ 0 にする」として効く）
   (b) MAPLAYERMODE_CELLS   範囲ぶんのパーツ番号の並び awCells（左上から右へ・下へ。byW×byH 個）を丸ごと持つ。値 0 のマスは差し替えない（元のまま）
   条件 byCmp は 5 種（wNo は印の番号 または 数値の番号。wValue は数値の比較の N）。条件を満たす人の画面だけ差し替わる */
#define MAX_MAPLAYER		16										/* 1マップに置けるレイヤーの数 */
#define MAX_MAPLAYERSIZE	32										/* レイヤーの幅・高さの上限（マス。下限は 1） */
#define MAX_MAPLAYERCELL	(MAX_MAPLAYERSIZE * MAX_MAPLAYERSIZE)	/* 並びの最大の個数 */
#define MAPLAYERCMP_FLAGON	0										/* 印 wNo が立っている */
#define MAPLAYERCMP_FLAGOFF	1										/* 印 wNo が立っていない */
#define MAPLAYERCMP_NUMGE	2										/* 数値 wNo ≧ wValue */
#define MAPLAYERCMP_NUMLE	3										/* 数値 wNo ≦ wValue */
#define MAPLAYERCMP_NUMEQ	4										/* 数値 wNo ＝ wValue */
#define MAPLAYERCMP_MAX		4										/* byCmp の最大 */
#define MAPLAYERMODE_FILL	0										/* 塗りつぶし */
#define MAPLAYERMODE_CELLS	1										/* パーツ番号の並び */
typedef struct _MAPLAYER {
	WORD			wX;												/* 範囲の左上 X */
	WORD			wY;												/* 範囲の左上 Y */
	BYTE			byW;											/* 幅（1〜MAX_MAPLAYERSIZE） */
	BYTE			byH;											/* 高さ（1〜MAX_MAPLAYERSIZE） */
	BYTE			byCmp;											/* MAPLAYERCMP_* */
	BYTE			byMode;											/* MAPLAYERMODE_* */
	WORD			wNo;											/* 印の番号(0〜1023) または 数値の番号(0〜127) */
	WORD			wValue;											/* 数値の比較の N（0〜255。印の条件では 0） */
	WORD			wParts;											/* 塗りつぶすパーツ番号（MAPLAYERMODE_FILL。CELLS の時は 0） */
	WORD			awCells[MAX_MAPLAYERCELL];						/* パーツ番号の並び（MAPLAYERMODE_CELLS。byW×byH 個。ここから後ろは FILL では使わず 0） */
} MAPLAYER, *PMAPLAYER;
#define MAPLAYER_HEADSIZE	(offsetof (MAPLAYER, awCells))			/* 保存の 1 件の先頭（awCells より前）の大きさ。CELLS の時だけ、この後ろに byW×byH 個の WORD が続く */

/* マップ情報 */
typedef struct _MAPINFO {
	DWORD			dwID;											/* マップID */
	int				nCX;											/* 横サイズ */
	int				nCY;											/* 縦サイズ */
	int				nStartX;										/* 初期位置(X) */
	int				nStartY;										/* 初期位置(Y) */
	int				nEntranceX;										/* 入り口(X) */
	int				nEntranceY;										/* 入り口(Y) */
	WORD			wBGM;											/* 音楽ID(SOUND_ の番号 または BGM_AUDIO_FIRST 以降の音声BGM) */
	BYTE			byCountShop;									/* 店の数 */
	BYTE			byFlg;											/* 各フラグ */
	BYTE			byLightLevel;									/* 明るさレベル */
	BYTE			byWeather;										/* 天候 */
	char			*pszName;										/* マップ名 */
	BYTE			*pbyRoofLV;										/* 屋根レベル */
	BYTE			*pbyFlg;										/* 各フラグ情報 */
	WORD			*pwMap;											/* マップパーツ */
	DWORD			*pdwMapChar;									/* キャラの配置状況 */
	int				nEventCount;									/* 登録イベント数 */
	int				nItemCount;										/* 登録アイテム数 */
	int				nMsgCount;										/* 登録メッセージ数 */
	int				nProcEvent;										/* イベント処理ID */
	PEVENTINFO		pEvent;											/* イベント情報 */
	PITEMPOSINFO	pItem;											/* アイテム配置情報 */
	LPSTR			*pMsg;											/* メッセージ情報 */
	DWORD			*paTblNoPC;										/* PC番号テーブル */
	DWORD			*paTblNoNPC;									/* NPC番号テーブル */
	DWORD			dwCountTblNoPC;									/* PC番号テーブル数 */
	DWORD			dwCountTblNoNPC;								/* NPC番号テーブル数 */
	PSHOPINFO		pShopInfo;										/* 店情報 */
	COLORREF		clChg;											/* 色変換 */
	BYTE			byDarkAreaCount;								/* 暗くする範囲の数（0ならマップ全体が明るさの設定どおり） */
	MAPDARKAREA		aDarkArea[MAX_MAPDARKAREA];						/* 暗くする・暗くしない範囲 */
	BYTE			byLightCount;									/* 光源の数 */
	MAPLIGHT		aLight[MAX_MAPLIGHT];							/* 光源 */
	BYTE			byPartsLightCount;								/* パーツの灯りの上書きの数 */
	MAPPARTSLIGHT	aPartsLight[MAX_MAPPARTSLIGHT];					/* パーツの灯りの上書き（このマップだけ） */
	BYTE			byViewRange;									/* 見える範囲(マス。0=制限なし。壁の向こうと範囲の外は見えない) */
	WORD			wViewHideParts;									/* 見えない所に描くパーツ(0=黒) */
	BYTE			bySwapCount;									/* 印で変わるマスの数（サーバーだけ。クライアントへは 0 で送る） */
	MAPSWAP			aSwap[MAX_MAPSWAP];								/* 印で変わるマス */
	WORD			wBoxHigh;										/* このマップで今までに使ったリサイクル箱の番号の最大（0=まだ無し。消した箱の番号を使い回さないための覚え。サーバーだけ。保存する） */
	BYTE			byTimeZone;										/* 時間帯(MAPTIMEZONE_)。手動で切り替え */
	BYTE			bySeason;										/* 季節(MAPSEASON_)。手動で切り替え */
	BYTE			bySeasonPartsCount;								/* 季節のパーツ置き換えの数 */
	MAPSEASONPARTS	aSeasonParts[MAX_MAPSEASONPARTS];				/* 季節のパーツ置き換え表 */
	BYTE			byPartsAmbientCount;							/* パーツの音の上書きの数 */
	MAPPARTSAMBIENT	aPartsAmbient[MAX_MAPPARTSAMBIENT];				/* パーツの音の上書き（このマップだけ） */
	BYTE			byAmbientSrcCount;								/* 音源の数 */
	MAPAMBIENTSRC	aAmbientSrc[MAX_MAPAMBIENTSRC];					/* マスに置く音源 */
	BYTE			byAmbientBase;									/* マップ全体の薄い音の種類(AMBIENT_。0=なし) */
	BYTE			byAmbientBaseVol;								/* その音量(0〜100) */
	WORD			wChestHigh;										/* このマップで今までに使った宝箱の番号の最大+1（0=まだ無し。消した宝箱の番号を使い回さないための覚え。サーバーだけ。保存する） */
	BYTE			byLayerCount;									/* 印・数値で変わる範囲（レイヤー）の数（サーバーだけ。クライアントへは 0 で送る） */
	MAPLAYER		aLayer[MAX_MAPLAYER];							/* レイヤー（番号の大きいほうが上。MAPSWAP の下） */
} MAPINFO, *PMAPINFO;

/* 橋のパーツか（1=縦に渡る橋 2=横に渡る橋 0=橋ではない） */
static inline int GetBridgeAxis(BYTE byHitType)
{
	if (byHitType == PARTSHIT_BRIDGEV) {
		return 1;
	}
	if (byHitType == PARTSHIT_BRIDGEH) {
		return 2;
	}
	return 0;
}

/* 向き(0上 1下 2左 3右)の軸（1=縦 2=横） */
static inline int GetDirectionAxis(BYTE byDirection)
{
	return (byDirection <= 1) ? 1 : 2;
}

/* 立体交差の橋の上(1)か下(2)か
   高速道路に乗ったかどうかのように、地面から橋のマスに入った時に進む向きで決め
   (橋の向きに進めば上、横切れば下)、橋のマスから橋のマスへ動く間はそのまま覚えておく。
   nAxisFrom/nAxisTo は動く前・後のマスの橋の向き(GetBridgeAxis)、nMoveAxis は進む向きの軸 */
static inline int GetBridgeLayerNext(int nLayerNow, int nAxisFrom, int nAxisTo, int nMoveAxis)
{
	if (nAxisTo == 0) {
		return 0;
	}
	if (nAxisFrom && nLayerNow) {
		return nLayerNow;
	}
	return (nAxisTo == nMoveAxis) ? 1 : 2;
}

/* 何も覚えていない時(ログインした・画面に入ってきた)は、立っている向きで決める */
static inline int GetBridgeLayerByDirection(int nAxis, BYTE byDirection)
{
	if (nAxis == 0) {
		return 0;
	}
	return (nAxis == GetDirectionAxis (byDirection)) ? 1 : 2;
}

/* 橋のマスからその向きへ進めないか
   上を渡っている人は、橋の向きにはどこへでも進めるが、横へは橋のマスにしか移れない(広い橋の上で横にずれる)。
   下をくぐっている人は、横切る向きにはどこへでも進めるが、橋の向きへは橋のマスにしか移れない(広い橋の下) */
static inline BOOL IsBridgeMoveBlock(int nLayerNow, int nAxisFrom, int nAxisTo, int nMoveAxis)
{
	if ((nAxisFrom == 0) || (nLayerNow == 0)) {
		return FALSE;
	}
	if (nAxisTo) {
		return FALSE;
	}
	if (nLayerNow == 1) {
		return (nMoveAxis != nAxisFrom);
	}
	return (nMoveAxis == nAxisFrom);
}

/* (x,y) の範囲の種類(MAPDARK_*)
   範囲が無ければマップ全体が暗い（今までどおり）。「暗くする」範囲が1つでもあれば、
   どの範囲にも入らない所は明るい。それ以外（「暗くしない」「壁の向こうは見えない」だけ）なら、
   入らない所は暗い。範囲が重なった所は後ろの範囲を優先する */
static inline BYTE GetMapDarkType(const MAPINFO *pMap, DWORD x, DWORD y)
{
	int i, nCount;
	BYTE byType;

	nCount = (pMap->byDarkAreaCount < MAX_MAPDARKAREA) ? pMap->byDarkAreaCount : MAX_MAPDARKAREA;
	byType = MAPDARK_DARK;
	for (i = 0; i < nCount; i ++) {
		if (pMap->aDarkArea[i].byDark == MAPDARK_DARK) {
			byType = MAPDARK_BRIGHT;
			break;
		}
	}
	for (i = 0; i < nCount; i ++) {
		const MAPDARKAREA *pArea = &pMap->aDarkArea[i];
		if ((x >= pArea->wX1) && (x <= pArea->wX2) && (y >= pArea->wY1) && (y <= pArea->wY2)) {
			byType = pArea->byDark;
		}
	}
	return byType;
}

/* (x,y) が入っている「明るく壁で隠す」範囲の番号(1から。入っていない・優先される範囲が別の種類なら 0)
   範囲ごとに別の部屋として扱う(灯りは部屋の境目を越えない・中からは自分の部屋だけ見える) */
static inline int GetMapHideAreaNo(const MAPINFO *pMap, DWORD x, DWORD y)
{
	int i, nCount, nNo;

	nCount = (pMap->byDarkAreaCount < MAX_MAPDARKAREA) ? pMap->byDarkAreaCount : MAX_MAPDARKAREA;
	nNo = 0;
	for (i = 0; i < nCount; i ++) {
		const MAPDARKAREA *pArea = &pMap->aDarkArea[i];
		if ((x >= pArea->wX1) && (x <= pArea->wX2) && (y >= pArea->wY1) && (y <= pArea->wY2)) {
			nNo = (pArea->byDark == MAPDARK_HIDE) ? (i + 1) : 0;
		}
	}
	return nNo;
}

/* (x,y) がマップの暗い場所か */
static inline BOOL IsMapDarkPos(const MAPINFO *pMap, DWORD x, DWORD y)
{
	return (GetMapDarkType (pMap, x, y) == MAPDARK_DARK) ? TRUE : FALSE;
}

/* マップ情報保存用 */
typedef struct _MAPINFOSAVE {
	DWORD			dwID;											/* マップID */
	int				nCX;											/* 横サイズ */
	int				nCY;											/* 縦サイズ */
	int				nStartX;										/* 初期位置(X) */
	int				nStartY;										/* 初期位置(Y) */
	WORD			wBGM;											/* 音楽ID(SOUND_ の番号 または BGM_AUDIO_FIRST 以降の音声BGM) */
	BYTE			byCountShop;									/* 店の数 */
	BYTE			byFlg;											/* 各フラグ */
	char			*pszName;										/* マップ名 */
	BYTE			*pbyRoofLV;										/* 屋根レベル */
	WORD			*pwMap;											/* マップパーツ */
	int				nEventCount;									/* 登録イベント数 */
	int				nMsgCount;										/* 登録メッセージ数 */
	COLORREF		clChg;											/* 色変換 */
} MAPINFOSAVE, *PMAPINFOSAVE;

/* キャラ情報 */
/* コマンドの連打を止める間隔の種別（サーバーだけ。CHARINFO::adwRateLast の添字） */
enum {
	RATE_GMCALL = 0,											/* 管理人呼び出し */
	RATE_PARTYJOIN,												/* 仲間の誘い */
	RATE_TRADE,													/* 取り引きの申し込み */
	RATE_MSGCMD,												/* メッセージコマンド(サイコロ類) */
	RATE_COMEFC,												/* 吹き出し */
	RATE_CHGCHARGRP,											/* 着せ替え */
	RATE_NAMECOLOR,												/* 名前の色 */
	RATE_ADDSCORE,												/* 得点板 */
	RATE_MAX
};

typedef struct _CHARINFO {
	DWORD		pID;												/* プレイヤーID */
	BYTE		byAdminLV;											/* 管理権限レベル */
	BYTE		byGameState;										/* ゲーム状態 */
	BYTE		byCharState;										/* キャラ状態 */
	BYTE		byAccState;											/* アカウント状態 */
	BYTE		byDirection;										/* 向き */
	BYTE		byDirectionBack;									/* 向き */
	BYTE		byDirectionBack2;									/* 向き */
	BYTE		byRoofLV;											/* 屋根レベル */
	BYTE		byEfect;											/* エフェクト状態 */
	BYTE		byEfectIdle;										/* 常に表示するエフェクト */
	BYTE		byEfcAnime;											/* エフェクトアニメ番号 */
	/* 弓の固定軌道。実行中のみ使用し、キャラ保存や既存パケットには含めない */
	DWORD dwBowOwnerPID;
	DWORD dwBowStartTime, dwBowDuration, dwBowElapsed;
	int nBowStartX, nBowStartY, nBowEndX, nBowEndY; /* ピクセル */
	int nBowDrawX, nBowDrawY;
	BYTE		byDotMove;											/* ドット移動量 */
	BYTE		byAnime;											/* アニメーション番号 */
	BYTE		byNpcType;											/* NPC移動種別 */
	BYTE		byFlg;												/* いろいろフラグ */
	BYTE		bySpeechFlg;										/* 発言種別 */
	BYTE		byFadeLevel;										/* 明度 */
	BYTE		byComEfc;											/* 吹き出し種別 */
	BYTE		byComEfcAnime;										/* 吹き出しアニメ番号 */
	BYTE		byAreaX;											/* 移動範囲（横） */
	BYTE		byAreaY;											/* 移動範囲（縦） */
	BYTE		byPutCount;											/* 最大NPC発生数 */
	BYTE		byPutCountNow;										/* 現在のNPC発生数 */
	BYTE		byPutOnce;											/* NPC発生：1=補充しない（決めた数を出したら、それ以上は出さない。倒されても出し直さない） */
	BYTE		byPutWave;											/* NPC発生：拠点防衛の波番号（0=ふつう。1〜=防衛モードの組の空間で、その波の時だけ出す） */
	BYTE		byBossMode;											/* NPC発生：ボス扱いの上書き（0=自動(最大発生数1かつ発生周期300以上でボス) 1=必ずボス 2=ボスにしない）。BOT宣言したキャラとは互いに見えない・戦えない */
	BYTE		byPutDone;											/* NPC発生：補充しない印の時に、これまでに出した数（実行中だけ・保存しない。ダンジョンの作り直しで 0 に戻す） */
	BYTE		byCharEfcProc;										/* 処理中の文字エフェクト番号 */
	BYTE		byDrunkPoint;										/* 酔いポイント */
	BYTE		byDrunkLV;											/* 酔いレベル */
	BYTE		byDropProbability;									/* ドロップ率 */
	BYTE		byTurnLV;											/* ターンゲージ(TURNGAGE_LAP ごとに1周) */
	BYTE		byTurnMagicLV;										/* 魔法ターンゲージ */
	BYTE		byMoveProbabilityX;									/* 移動確率X(NPC) */
	BYTE		byMoveProbabilityY;									/* 移動確率Y(NPC) */
	BYTE		bySearchCx;											/* 検索範囲X */
	BYTE		bySearchCy;											/* 検索範囲Y */
	BYTE		byLightLevel;										/* 明るさレベル */
	BYTE		byLightLevelBack;									/* 明るさレベル（最初） */
	BYTE		byHide;												/* 隠れている(0以外。敵に見つかりにくく、画面では半透明) */
	BYTE		byGhost;											/* 半透明（霊）で描く(0以外。見た目だけ。他人にも送る。隠れると違い、敵に見つかりにくくはならない) */
	BYTE		byAtackRate;										/* 攻撃力の割合 */

	BYTE		abySubStatus[MAX_SUBSTATUS];						/* 保存しないサブステータス */
	BYTE		bySaveFlg;											/* 保存用フラグ */
	BYTE		byPW;												/* 力 */
	BYTE		byDEX;												/* 素早さ */
	BYTE		byST;												/* 体力 */
	BYTE		byIT;												/* 賢さ */
	BYTE		byLK;												/* 運のよさ */
	BYTE		byJOB;												/* 職業 */
	BYTE		byLevel;											/* レベル */
	BYTE		abyMagic[MAX_USEMAGIC];								/* 呪文 */
	BYTE		abyJobMagic[MAX_JOBMAGIC][MAX_USEMAGIC];			/* 転職前の職業で覚えていた呪文（職業ID別） */
	BYTE		byOptBgm;											/* 音楽ON/OFFのアカウント設定(OPTBGM_*) */
	BYTE		abyMagicKey[MAX_MAGICKEY];							/* 特技ショートカットに登録した特技ID（0=空。保存する） */
	WORD		awKeyItem[MAX_MAGICKEY];							/* ショートカットに登録した装備品・道具のアイテムの種類ID（0=特技の枠か空き。abyMagicKey と同じ枠を共有。保存する） */
	BYTE		abyJobMagicKey[MAX_JOBMAGIC][MAX_MAGICKEY];			/* 転職前の職業で使っていたショートカットの特技ID（職業ID別。保存する） */
	WORD		awJobKeyItem[MAX_JOBMAGIC][MAX_MAGICKEY];			/* 転職前の職業で使っていたショートカットの装備品・道具（職業ID別。保存する） */
	DWORD		dwJobMagicKeySaved;									/* abyJobMagicKey・awJobKeyItem を覚えている職業のビット（職業ID番目のビット。保存する） */
	BYTE		byOptMagicBar;										/* 特技ショートカットの帯のアカウント設定(OPTMAGICBAR_*。保存する) */
	BYTE		byRouteCount;										/* 巡回ルートの道しるべ数(2以上で巡回する) */
	BYTE		byRouteMode;										/* 巡回ルートの回り方(NPCROUTEMODE_*) */
	BYTE		byRouteWait;										/* 巡回ルートの各道しるべで止まる秒数 */
	BYTE		abyRouteX[MAX_NPCROUTE];							/* 巡回ルートの道しるべ(横) */
	BYTE		abyRouteY[MAX_NPCROUTE];							/* 巡回ルートの道しるべ(縦) */
	DWORD		dwNpcID;											/* NPC番号（保存する NPC ごとに決まった番号。再起動しても変わらない。0 は未設定） */
	DWORD		dwNpcScriptID;										/* 動きのスクリプト番号（NPCSCRIPTINFO の wID。0=なし。ランダム移動の村人・戦闘2の敵だけ。保存する） */
	BYTE		byTownWarpCount;									/* 町転送の行き先帳に覚えている町の数 */
	WORD		wQuestID;											/* 受けているギルドの依頼の番号（QUESTINFO の wID。0=受けていない。保存する） */
	BYTE		byQuestStep;										/* 依頼の段（0〜。保存する） */
	WORD		wQuestFlg;											/* 依頼中のフラグ（ビット0=フラグ1〜ビット15=フラグ16。保存する） */
	WORD		awQuestCount[MAX_QUESTCOUNT];						/* 依頼の数（倒した数など。ステップ2で使う。保存する） */
	DWORD		dwQuestAcceptTime;									/* 依頼を受けた時刻（time_t の秒。保存する） */
	BYTE		abyQuestDone[MAX_QUESTDONEBYTE];					/* 一度きりの依頼のクリア済みの印（依頼番号のビット。保存する） */
	WORD		awQuestClearID[MAX_QUESTCLEAR];						/* 達成した依頼の番号（再受注の待ちのため、直近 MAX_QUESTCLEAR 件。0=空き。保存する） */
	DWORD		adwQuestClearTime[MAX_QUESTCLEAR];					/* その達成時刻（time_t の秒。保存する） */
	BYTE		abyQuestRewarded[MAX_QUESTDONEBYTE];				/* 依頼の報酬をもうもらっている印（依頼番号のビット。保存する。思い出の本でやり直しても消えない。報酬は初回だけ） */
	BYTE		abyFlag[MAX_FLAGBITBYTE];							/* キャラのフラグ（印。ビット番号=印の番号。保存する。サーバーだけが持ち、クライアントへは送らない） */
	BYTE		abyFlagNum[MAX_FLAGNUM];							/* キャラのフラグ（数値 0〜255。保存する。サーバーだけが持つ） */
	BYTE		abyChestOpened[MAX_CHESTBYTE];						/* 開けた宝箱の記録（「印で変わるマス」の宝箱の番号のビット。保存する。印とは別。思い出の本でやり直しても、STORYINFO の awTakeChest に指定した宝箱だけ戻る。それ以外は戻さない＝宝は一度きり。サーバーだけが持つ） */
	BYTE		abyTownWarpX[MAX_TOWNWARP];							/* 行き先帳の町の座標(X)（新しく記録した順） */
	BYTE		abyTownWarpY[MAX_TOWNWARP];							/* 行き先帳の町の座標(Y) */
	DWORD		adwTownWarpMapID[MAX_TOWNWARP];						/* 行き先帳の町のマップID */
	BYTE		byTownWarpSel;										/* 町転送で選んだ行き先(0=復活位置。保存しない) */
	BYTE		byTownWarpDest;										/* 町転送の床：行き先が決まっている(1)（保存しない） */
	DWORD		dwTownWarpOwnerPID;									/* 町転送の床：置いた人のpID(サーバー。置いた人が別のマップへ行っても床を残し、ログアウトしたら消すため) */
	char		chAttrFire;											/* 属性(火) */
	char		chAttrWater;										/* 属性(水) */
	char		chAttrWind;											/* 属性(風) */
	char		chAttrEarth;										/* 属性(土) */
	char		chAttrLight;										/* 属性(光) */
	char		chAttrDark;											/* 属性(闇) */
	char		chTimerPW;											/* タイマー補正(力) */
	char		chTimerST;											/* タイマー補正(体力) */
	char		chTimerDEX;											/* タイマー補正(素早さ) */
	WORD		wAT;												/* 攻撃力 */
	WORD		wDF;												/* 守備力 */
	WORD		wDFMagic;											/* 魔法防御 */
	WORD		wMaxHP;												/* 最大HP */
	WORD		wHP;												/* HP */
	WORD		wMaxMana;											/* 最大Mana */
	WORD		wMana;												/* Mana */
	WORD		waEqu[MAX_EQUTYPE];									/* 装備品 */

	WORD		wSearchTmp;											/* キャラ検索用テンポラリ */
	WORD		wGrpID;												/* グラフィックID */
	WORD		wGrpIDBack;											/* グラフィックID記録用 */
	WORD		wGrpMain;											/* グラフィック種別(メイン) */
	WORD		wGrpSub;											/* グラフィック種別(サブ) */
	WORD		wGrpTmpID;											/* 一時的グラフィックID */
	WORD		wGrpTmpMain;										/* 一時的グラフィック種別(メイン) */
	WORD		wGrpTmpSub;											/* 一時的グラフィック種別(サブ) */
	WORD		wMakeYear;											/* キャラ作成年 */
	WORD		wMakeMonth;											/* キャラ作成月 */
	WORD		wMakeDay;											/* キャラ作成日 */
	WORD		wTimePutInterval;									/* 発生周期 */
	WORD		wLightTime;											/* 明かり維持時間 */
	WORD		waItem[MAX_MYITEM];									/* 所持アイテム */
	WORD		waImportant[MAX_IMPORTANT];							/* 大事な物の欄（0=空。同じ物を複数持ってよい。保存する。本人にだけ CMD_CHARITEM で送り、他人には送らない） */
	DWORD		dwTargetTblID;										/* ターゲット先のテーブルID */
	DWORD		dwTargetTblID2;										/* ターゲット先のテーブルID */
	DWORD		dwTargetTblID3;										/* ターゲット先のテーブルID */
	DWORD		dwTailTblID;										/* ついていっているキャラのテーブルID */
	DWORD		dwTailBackTblID;									/* ついてきているキャラのテーブルID */
	DWORD		dwAtackTblID;										/* 攻撃するキャラのテーブルID */
	DWORD		dwGold;												/* 所持金 */
	DWORD		dwLeaveID;											/* 預かり所ID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwParentTblID;										/* 親のテーブルID */
	DWORD		dwStTmplateID;										/* ステータステンプレートID */
	DWORD		dwPartyID;											/* 仲間情報ID */
	DWORD		dwMapID;											/* マップID */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
	DWORD		dwXBack;											/* X座標 */
	DWORD		dwYBack;											/* Y座標 */
	DWORD		dwStartMapID;										/* 開始マップID */
	DWORD		dwStartX;											/* 開始X座標 */
	DWORD		dwStartY;											/* 開始Y座標 */
	DWORD		dwLastDotMove;										/* 最後に移動した時間 */
	DWORD		dwTimeStep;											/* 今のマスへ歩き始めた時間(サーバー。町転送の床で歩き終わりを待つ) */
	DWORD		dwTimeReturnHold;									/* 町転送の床に捕まった時間(サーバー。発動まで先へ歩かせない) */
	DWORD		dwTimeMapMove;										/* マップ間移動で着いた時間(サーバー。着いた直後に届く古いイベント問い合わせを捨てる) */
	DWORD		dwXMapMove;											/* マップ間移動で着いたX座標(サーバー) */
	DWORD		dwYMapMove;											/* マップ間移動で着いたY座標(サーバー) */
	DWORD		dwLastAnime;										/* 最後にアニメーションした時間 */
	DWORD		dwLastHartBeat;										/* 最後に生存確認を受けた時間 */
	DWORD		dwLastSpeech;										/* 最後に発言した時間 */
	DWORD		dwLastPut;											/* 最後に発生させた時間 */
	DWORD		dwLastBattle;										/* 最後に戦闘関連で行動した時間 */
	DWORD		dwLastSake;											/* 最後に酒を飲んだ時間 */
	DWORD		dwLastSakeHikku;									/* 最後の「ﾋｯｸ」な時間 */
	DWORD		dwLastTurnLV;										/* 最後にターンゲージを動かした時間 */
	BYTE		byVoluntaryWalk;									/* クライアントの自発歩行アニメーション */
	DWORD		dwMagicCastElapsed;								/* 詠唱の積算進行量（半ミリ秒単位） */
	DWORD		dwLastTurnMagicLV;									/* 最後に魔法ターンゲージを動かした時間 */
	DWORD		dwTimeDelete;										/* 削除開始時間 */
	DWORD		dwTimeAdd;											/* 表示開始時間 */
	DWORD		dwTimeEfc;											/* エフェクト開始時間 */
	DWORD		dwTimeEfcAnime;										/* 最後にエフェクトアニメした時間 */
	DWORD		dwTimeComEfc;										/* 吹き出し表示開始時間 */
	DWORD		dwTimeComEfcAnime;									/* 最後に吹き出しアニメした時間 */
	DWORD		dwTimeTurnLV;										/* ターンゲージ開始時間 */
	DWORD		dwTimeTurnMagicLV;									/* 魔法ターンゲージ開始時間 */
	DWORD		dwTimeLight;										/* 明かりつけた時間 */
	DWORD		dwLoginCount;										/* ログイン数 */
	DWORD		dwTimeLogin;										/* ログイン時刻 */
	DWORD		dwPlayTime;											/* 総プレイ時間 */
	DWORD		dwLastIPAddress;									/* 最終IPアドレス */
	DWORD		dwSpeechCRC;										/* 発言内容のチェックサム */
	DWORD		dwExp;												/* 経験値 */
	char		szName[MAX_CHARNAMEBUF];							/* キャラ名 */
	char		szAcc[MAX_ACCNAME];									/* アカウント名 */
	char		szPas[MAX_ACCNAME];									/* パスワード */
	char		szMacAdr[6];										/* MACアドレス */
	LPSTR		pszSpeech;											/* 発言 */
	LPSTR		pszNpcSpeech;										/* NPC発言 */
	COLORREF	clName;												/* 名前の色 */
	COLORREF	clSpeech;											/* 発言の色 */
	CHAREFCINFO	aCharEfcInfo[MAX_COUNTCHAREFC];						/* 文字エフェクト */
	CmyArray<PCHARINFOTIMEREVENT, PCHARINFOTIMEREVENT> aTimerEvent;	/* タイマーイベント */
	PVOID		pProc;												/* 処理 */
	BYTE		byBridgeLayer;										/* 立体交差の橋の上(1)か下(2)か(0=わからない。保存・送信しない) */
	BYTE		byBridgeLayerBack;									/* 1つ前のマスでの橋の上か下か(橋から出ていく途中の描画用) */
	DWORD		dwBridgeMapID;										/* byBridgeLayer を決めた時のマップID */
	DWORD		dwBridgeX;											/* byBridgeLayer を決めた時の座標(X) */
	DWORD		dwBridgeY;											/* byBridgeLayer を決めた時の座標(Y) */
	BOOL        bDefSpectator;                                      /* 防衛戦の観戦中。保存しない */
	DWORD		dwSpaceID;											/* 空間番号(0=ふつうの世界。保存しない。同じマップの同じ場所でも、空間が違えば見えない・ぶつからない・攻撃できない) */
	BYTE		byMimic;											/* 直接置いた宝箱の敵が正体を現した後(1)。保存する時は宝箱の敵(NPCTYPE_MIMIC)として保存する（サーバーだけ。送信しない） */
	WORD		wShowFlag;											/* NPC：この印が立っている人にだけ見える（番号+1。0=条件なし。0 初期化のままで条件なしになる。サーバーだけ。保存する。送信は wShowFlagNo） */
	WORD		wHideFlag;											/* NPC：この印が立っている人には見えない（番号+1。0=条件なし。両方ある時は両方を満たす人にだけ見える） */
	WORD		wRecycleBox;										/* いま窓を開いているリサイクル箱の番号（0=開いていない。サーバーだけ。保存しない） */
	BYTE		byViewAllNpc;										/* 管理者：印で隠れたNPCも全部見る(1)（CMD_ADMINVIEWALL。サーバーだけ。保存しない。ログインし直すと 0） */
	DWORD		adwRateLast[RATE_MAX];								/* コマンド種別ごとに最後に受け付けた時間（0=まだ。サーバーだけ。保存しない） */
	DWORD		dwSpeechWinStart;									/* 発言の数え始めの時間（サーバーだけ。保存しない） */
	BYTE		bySpeechWinCount;									/* その間に受け付けた発言の数 */
	BYTE		byBot;												/* BOT宣言をした(1)（CMD_BOTDECLARE。サーバーだけ。保存・送信しない。ログアウト・切断で 0 に戻る） */
} CHARINFO, *PCHARINFO;

/* キャラ情報通知 */
typedef struct _CMDPARA_CHARINFO {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		byAdminLV;											/* 管理権限レベル */
	BYTE		byCharState;										/* キャラ状態 */
	BYTE		byAccState;											/* アカウント状態 */
	BYTE		byDirection;										/* 向き */
	BYTE		byRoofLV;											/* 屋根レベル */
	BYTE		byEfect;											/* エフェクト状態 */
	BYTE		byEfectIdle;										/* 常に表示するエフェクト */
	BYTE		byNpcType;											/* NPC移動種別 */
	BYTE		byAreaX;											/* 移動範囲（横） */
	BYTE		byAreaY;											/* 移動範囲（縦） */
	BYTE		byPutCount;											/* 最大NPC発生数 */
	BYTE		byPutOnce;											/* NPC発生：1=補充しない */
	BYTE		byPutWave;											/* NPC発生：拠点防衛の波番号（0=ふつう） */
	BYTE		byDropProbability;									/* ドロップ率 */
	BYTE		byMoveProbabilityX;									/* 移動確率X(NPC) */
	BYTE		byMoveProbabilityY;									/* 移動確率Y(NPC) */
	BYTE		bySearchCx;											/* 検索範囲X */
	BYTE		bySearchCy;											/* 検索範囲Y */
	BYTE		byLightLevel;										/* 明るさレベル */
	BYTE		byHide;												/* 隠れている(0以外。他人にも送る) */
	BYTE		byGhost;											/* 半透明（霊）で描く(0以外。見た目だけ。他人にも送る。隠れると違い、敵に見つかりにくくはならない) */
	WORD		wGrpID;												/* グラフィックID */
	WORD		wGrpMain;											/* グラフィック種別(メイン) */
	WORD		wGrpSub;											/* グラフィック種別(サブ) */
	WORD		wGrpTmpID;											/* 一時的グラフィックID */
	WORD		wGrpTmpMain;										/* 一時的グラフィック種別(メイン) */
	WORD		wGrpTmpSub;											/* 一時的グラフィック種別(サブ) */
	WORD		wTimePutInterval;									/* 発生周期 */
	WORD		wMakeYear;											/* キャラ作成年 */
	WORD		wMakeMonth;											/* キャラ作成月 */
	WORD		wMakeDay;											/* キャラ作成日 */
	WORD		wMaxHP;												/* 最大HP */
	WORD		wHP;												/* HP */
	WORD		wMaxMana;											/* 最大Mana */
	WORD		wMana;												/* Mana */
	DWORD		dwMapID;											/* マップID */
	DWORD		dwStartMapID;										/* 開始マップID */
	DWORD		dwStartX;											/* 開始X座標 */
	DWORD		dwStartY;											/* 開始Y座標 */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
	DWORD		dwLoginCount;										/* ログイン数 */
	DWORD		dwPlayTime;											/* 総プレイ時間 */
	DWORD		dwStTmplateID;										/* ステータステンプレートID */
	DWORD		dwLastIPAddress;									/* 最終IPアドレス */
	DWORD		dwTailTblID;										/* ついていっているキャラのテーブルID */
	DWORD		dwTailBackTblID;									/* ついてきているキャラのテーブルID */
	DWORD		dwNpcID;											/* NPC番号（保存する NPC ごとに決まった番号。管理者画面に出す） */
	WORD		wShowFlagNo;										/* NPC：この印が立っている人にだけ見える（番号+1。0=無し。本人と管理者にだけ入れる。0 のままの送り手でも「無し」になるよう +1 にしている） */
	WORD		wHideFlagNo;										/* NPC：この印が立っている人には見えない（番号+1。0=無し） */
	DWORD		dwNpcScriptID;										/* NPC：動きのスクリプト番号（0=なし。管理者画面だけに送る。他人には 0 にする） */
	char		szName[MAX_CHARNAMEBUF];							/* キャラ名 */
	char		szAcc[MAX_ACCNAME];									/* アカウント名 */
	char		szPas[MAX_ACCNAME];									/* パスワード */
	char		szMacAdr[6];										/* MACアドレス */
	LPSTR		pszNpcSpeech;										/* NPC発言 */
	COLORREF	clName;												/* 名前の色 */
	COLORREF	clSpeech;											/* 発言の色 */
} CMDPARA_CHARINFO, *PCMDPARA_CHARINFO;

/* キャラ情報通知2 */
typedef struct _CMDPARA_CHARINFO2 {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwMapID;											/* マップID */
	BYTE		byAdminLV;											/* 管理権限レベル */
	BYTE		byCharState;										/* キャラ状態 */
	BYTE		byDirection;										/* 向き */
	BYTE		byRoofLV;											/* 屋根レベル */
	BYTE		byEfect;											/* エフェクト状態 */
	BYTE		byEfectIdle;										/* 常に表示するエフェクト */
	BYTE		byNpcType;											/* NPC移動種別 */
	BYTE		byLightLevel;										/* 明るさレベル */
	BYTE		byHide;												/* 隠れている(0以外。他人にも送る) */
	BYTE		byGhost;											/* 半透明（霊）で描く(0以外。見た目だけ。他人にも送る。隠れると違い、敵に見つかりにくくはならない) */
	WORD		wGrpID;												/* グラフィックID */
	WORD		wGrpMain;											/* グラフィック種別(メイン) */
	WORD		wGrpSub;											/* グラフィック種別(サブ) */
	WORD		wGrpTmpID;											/* 一時的グラフィックID */
	WORD		wGrpTmpMain;										/* 一時的グラフィック種別(メイン) */
	WORD		wGrpTmpSub;											/* 一時的グラフィック種別(サブ) */
	WORD		wMaxHP;												/* 最大HP */
	WORD		wHP;												/* HP */
	WORD		wMaxMana;											/* 最大Mana */
	WORD		wMana;												/* Mana */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
	char		szName[MAX_CHARNAMEBUF];							/* キャラ名 */
	LPSTR		pszNpcSpeech;										/* NPC発言 */
	COLORREF	clName;												/* 名前の色 */
	COLORREF	clSpeech;											/* 発言の色 */
} CMDPARA_CHARINFO2, *PCMDPARA_CHARINFO2;

/* 預かり所情報 */
typedef struct _LEAVEINFO {
	BYTE		byUse;												/* １なら使用中 */
	BYTE		byCount;											/* アイテム数 */
	BYTE		byItemCount[MAX_LEAVEITEM];							/* アイテム個数 */
	WORD		waItem[MAX_LEAVEITEM];								/* アイテム */
	DWORD		dwGold;												/* お金 */
} LEAVEINFO, *PLEAVEINFO;

typedef struct _LEAVEINFO2 {
	BYTE		byUse;												/* １なら使用中 */
	BYTE		byCount;											/* アイテム数 */
	WORD		waItem[MAX_LEAVEITEM];								/* アイテム */
	DWORD		dwGold;												/* お金 */
} LEAVEINFO2, *PLEAVEINFO2;

/* 預けてるアイテム取得 */
typedef struct _CMDPARA_LEAVEITEMGET {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCount;											/* アイテム数 */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		byItemCount[MAX_LEAVEITEM];							/* アイテム個数 */
	WORD		waItem[MAX_LEAVEITEM];								/* アイテム */
} CMDPARA_LEAVEITEMGET, *PCMDPARA_LEAVEITEMGET;

/* 預かり所情報通知 */
typedef struct _CMDPARA_LEAVEINFO {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCount;											/* アイテム数 */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		byItemCount[MAX_LEAVEITEM];							/* アイテム個数 */
	WORD		waItem[MAX_LEAVEITEM];								/* アイテム */
	DWORD		dwGold;												/* お金 */
} CMDPARA_LEAVEINFO, *PCMDPARA_LEAVEINFO;

/* ステータステンプレート情報 */
typedef struct _STATUSTEMPLATEINFO {
	char		szName[MAX_CHARNAMEBUF];							/* キャラ名 */
	BYTE		byLevel;											/* レベル */
	BYTE		byPW;												/* 力 */
	BYTE		byDEX;												/* 素早さ */
	BYTE		byST;												/* 体力 */
	BYTE		byIT;												/* 賢さ */
	BYTE		byLK;												/* 運のよさ */
	BYTE		byNpcType;											/* 職業 */
	BYTE		byDropProbability;									/* ドロップ率 */
	BYTE		byMoveProbabilityX;									/* 移動確率X */
	BYTE		byMoveProbabilityY;									/* 移動確率Y */
	BYTE		bySearchCx;											/* 検索範囲X */
	BYTE		bySearchCy;											/* 検索範囲Y */
	BYTE		abyMagic[MAX_USEMAGIC];								/* 呪文 */
	char		chAttrFire;											/* 属性(火) */
	char		chAttrWater;										/* 属性(水) */
	char		chAttrWind;											/* 属性(風) */
	char		chAttrEarth;										/* 属性(土) */
	char		chAttrLight;										/* 属性(光) */
	char		chAttrDark;											/* 属性(闇) */
	WORD		wMaxHP;												/* 最大HP */
	WORD		wMaxMana;											/* 最大Mana */
	WORD		wDFMagic;											/* 魔法防御 */
	WORD		waItem[MAX_MYITEM];									/* 所持アイテム */
	DWORD		dwGold;												/* 所持金 */
	DWORD		dwExp;												/* 経験値 */
	BYTE		byStatusResist;										/* 毒・眠りの効きにくさ(%、100で効かない) */
	BYTE		byNoFloorDamage;									/* ダメージ床が効かない(1)。毒沼・溶岩でHPが減らず毒にもならず、よけずに素通りする（ボス向け） */
	BYTE		byGhost;											/* 半透明（霊）で描く(1)。見た目だけ。湧いた敵にコピーする */
	BYTE		byAffixRate;										/* 装備を落とす時に付与が付く確率(%。古いデータは 10) */
	BYTE		byAffixRank;										/* 付く付与の格の最大(1〜3。古いデータは 1) */
} STATUSTEMPLATEINFO, *PSTATUSTEMPLATEINFO;

/* キャラ追加通知 */
typedef struct _CMDPARA_ADDCHARINFO {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byDirection;										/* 向き */
	BYTE		byNpcType;											/* NPC移動種別 */
	WORD		wGrpID;												/* グラフィックID */
	DWORD		dwMapID;											/* マップID */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
	char		szName[MAX_CHARNAMEBUF];							/* キャラ名 */
	LPSTR		pszNpcSpeech;										/* NPC発言 */
} CMDPARA_ADDCHARINFO, *PCMDPARA_ADDCHARINFO;

/* イベントデータ(移動) */
typedef struct _EVENTINFO_MOVE {
	DWORD		dwX;												/* 移動先X座標 */
	DWORD		dwY;												/* 移動先Y座標 */
	BYTE		byEfect;											/* エフェクト種類 */
} EVENTINFO_MOVE, *PEVENTINFO_MOVE;

/* イベントデータ(マップ間移動) */
typedef struct _EVENTINFO_MAPCHG {
	DWORD		dwX;												/* 移動先X座標 */
	DWORD		dwY;												/* 移動先Y座標 */
	DWORD		dwMapID;											/* マップID */
	BYTE		byEfect;											/* エフェクト種類 */
	BYTE		byRandomRange;										/* ばらける範囲（0:しない 1〜:移動先から何マス以内にある同じパーツのマスからくじ） */
} EVENTINFO_MAPCHG, *PEVENTINFO_MAPCHG;

/* イベントデータ(メッセージ) */
typedef struct _EVENTINFO_MSG {
	DWORD		dwNo;												/* メッセージID */
	BYTE		byType;												/* 0:自動 1:調べる 2:話すと同じ */
	WORD		wGrpID;												/* 書き換えるグラフィックID */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
} EVENTINFO_MSG, *PEVENTINFO_MSG;

/* 扉の追加マス（扉の位置から (sbyOffX, sbyOffY) ずらしたマス。扉が閉まっている間は wClosedParts、開いている間は wOpenParts になる。
   見た目と通れる判定の両方が扉の開閉に付いてくる） */
#define MAX_DOOREXTRA		(8)											/* 扉の追加マスの最大数 */
#define DOOREXTRA_OFFMAX	(8)											/* ずらし幅の最大（-8〜8） */
typedef struct _DOOREXTRA {
	signed char	sbyOffX;											/* 扉からのずらし幅X */
	signed char	sbyOffY;											/* 扉からのずらし幅Y */
	WORD		wClosedParts;										/* 閉まっている時のパーツ */
	WORD		wOpenParts;											/* 開いている時のパーツ */
} DOOREXTRA, *PDOOREXTRA;

/* イベントデータ(扉) */
typedef struct _EVENTINFO_DOOR {
	DWORD		dwTimeOpen;											/* 開けた時間 */
	WORD		wGrpID;												/* 扉のグラフィックID */
	WORD		wBackGrpID;											/* 背景のグラフィックID */
	BYTE		byTimeClose;										/* 閉まるまでの時間(100ms) */
	BYTE		byType;												/* 種別 */
	WORD		wAreaX1;											/* 敵を数える範囲 左上X（種別が「敵を全部倒す」の時。全部0ならマップ全体） */
	WORD		wAreaY1;											/* 敵を数える範囲 左上Y */
	WORD		wAreaX2;											/* 敵を数える範囲 右下X */
	WORD		wAreaY2;											/* 敵を数える範囲 右下Y */
	DWORD		dwCheckTime;										/* 最後に敵を数えた時間（サーバーだけ。保存しない） */
	WORD		wKeyItem;											/* 必要な鍵の品の種類ID（種別が「鍵」の時） */
	WORD		wEnemyStTmp;										/* 数える敵の種類（ステータステンプレート番号。65535=指定なしで全部数える。種別が「敵を全部倒す」の時） */
	BYTE		byExtraCount;										/* 追加マスの数（0〜MAX_DOOREXTRA。0 なら今までどおり扉のマスだけ） */
	DOOREXTRA	aExtra[MAX_DOOREXTRA];								/* 追加マス（扉の開閉に合わせて、扉の位置からずらしたマスのパーツも切り替える） */
	char		szLockMsg[MAX_MAPSWAPMSG];							/* 鍵を持っていなくて開けられない時の文(UTF-8。空=既定文。種別が「鍵」の時) */
} EVENTINFO_DOOR, *PEVENTINFO_DOOR;

/* イベントデータ(HP/Mana回復) */
typedef struct _EVENTINFO_HPMANA {
	BYTE		byType;												/* 種別 */
} EVENTINFO_HPMANA, *PEVENTINFO_HPMANA;

/* イベントデータ(キャラが乗っている間マップ変更) */
typedef struct _EVENTINFO_ONCHARMAP {
	WORD		wGrpIDOn;											/* グラフィックID（キャラが乗っている） */
	WORD		wGrpIDOff;											/* グラフィックID（キャラが乗っていない） */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
	DWORD		dwCheckTime;										/* 最後にチェックした時間 */
} EVENTINFO_ONCHARMAP, *PEVENTINFO_ONCHARMAP;

/* 仲間情報 */
typedef struct _PARTYINFO {
	BYTE		byGold;												/* お金分配方法 */
	DWORD		adwTblID[MAX_PARTYMEMBER];							/* パーティメンバー */
} PARTYINFO, *PPARTYINFO;

/* 汎用データ１ */
typedef struct _CMDPARA_DATA1 {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byData;												/* データ */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
} CMDPARA_DATA1, *PCMDPARA_DATA1;

/* 預けた結果（サーバー→クライアントの CMD_LEAVEITEM の byData） */
#define LEAVEITEMRES_OK			(0)									/* 預けた */
#define LEAVEITEMRES_FULL		(1)									/* 預かり所がいっぱい（100種類まで） */
#define LEAVEITEMRES_QUEST		(2)									/* 依頼の品は預けられない */

/* 汎用データ２ */
typedef struct _CMDPARA_DATA2 {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	int			nData;												/* データ */
} CMDPARA_DATA2, *PCMDPARA_DATA2;

/* 汎用データ３ */
typedef struct _CMDPARA_DATA3 {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwData;												/* データ */
} CMDPARA_DATA3, *PCMDPARA_DATA3;

/* 汎用データ４ */
typedef struct _CMDPARA_DATA4 {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byData;												/* データ */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwData;												/* データ */
} CMDPARA_DATA4, *PCMDPARA_DATA4;

/* 汎用データ５ */
typedef struct _CMDPARA_DATA5 {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byData;												/* データ */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwData1;											/* データ１ */
	DWORD		dwData2;											/* データ２ */
} CMDPARA_DATA5, *PCMDPARA_DATA5;

/* お店で買う（クライアント→サーバー）
   先頭は CMDPARA_DATA5 と同じ並び。個数が付かない古い形（CMDPARA_DATA5 の大きさ）は1個として扱う */
typedef struct _CMDPARA_SHOPBUY {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byData;												/* 予備 */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwData1;											/* 店の番号 */
	DWORD		dwData2;											/* 店の何番目の品か */
	DWORD		dwCount;											/* 買う個数 */
} CMDPARA_SHOPBUY, *PCMDPARA_SHOPBUY;

/* 汎用データ６ */
typedef struct _CMDPARA_DATA6 {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwData1;											/* データ１ */
	DWORD		dwData2;											/* データ２ */
} CMDPARA_DATA6, *PCMDPARA_DATA6;

/* ログイン要求 */
typedef struct _CMDPARA_LOGINREQ {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	char		szAcc[MAX_ACCNAME];									/* アカウント名 */
	char		szPas[MAX_ACCNAME];									/* パスワード */
	char		szMacAdr[6];										/* MACアドレス */
} CMDPARA_LOGINREQ, *PCMDPARA_LOGINREQ;

/* ブラウザ版のアカウント関係（CMD_WEBACCOUNT の byCmdSub） */
enum {
	WEBACC_TOKENLOGIN = 0,										/* 端末トークンでログイン要求（クライアント→サーバー） */
	WEBACC_TOKENREQ,											/* 端末トークン発行要求（クライアント→サーバー） */
	WEBACC_TOKEN,												/* 端末トークン通知（サーバー→クライアント） */
	WEBACC_OPTBGM,												/* 音楽ON/OFFのアカウント設定（両方向。byData に OPTBGM_*） */
	WEBACC_OPTMAGICBAR,											/* 特技ショートカットの帯の表示設定（両方向。byData に OPTMAGICBAR_*） */
	WEBACC_OPENSHEET,											/* サッカーの指示書の登録ページ（ゲーム内のポップアップ）を開かせる（サーバー→クライアント。受付に「指示書登録」と話した人へ。ブラウザ版だけが開く） */
};

/* 音楽ON/OFFのアカウント設定（CHARINFO の byOptBgm） */
enum {
	OPTBGM_NONE = 0,											/* まだ決めていない（端末の設定に従う） */
	OPTBGM_ON,													/* 音楽を鳴らす */
	OPTBGM_OFF,													/* 音楽を止める */
};

/* 特技ショートカットの帯の表示設定（CHARINFO の byOptMagicBar。0 が既定=表示） */
enum {
	OPTMAGICBAR_SHOW = 0,										/* 帯を出す */
	OPTMAGICBAR_HIDE,											/* 帯を出さない（キーでの発動はできる） */
};

/* 特技ショートカット（CMD_MAGICKEY の byCmdSub） */
enum {
	MAGICKEY_SET = 0,											/* 1枠を登録・解除する（クライアント→サーバー。byNo 番目に byMagicID か wItemID。どちらも 0 なら外す） */
	MAGICKEY_ALL,												/* 全枠を知らせる（サーバー→本人。abyMagicKey・awKeyItem） */
};

/* 特技ショートカット */
typedef struct _CMDPARA_MAGICKEY {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(MAGICKEY_*) */
	BYTE		byNo;												/* 枠の番号(0〜MAX_MAGICKEY-1。MAGICKEY_SET) */
	BYTE		byMagicID;											/* 登録する特技ID(0=特技ではない。MAGICKEY_SET) */
	BYTE		abyMagicKey[MAX_MAGICKEY];							/* 全枠の特技ID(MAGICKEY_ALL) */
	WORD		wItemID;											/* 登録する装備品・道具のアイテムの種類ID(0=アイテムではない。MAGICKEY_SET。byMagicID も 0 なら枠を外す) */
	WORD		awKeyItem[MAX_MAGICKEY];							/* 全枠の装備品・道具のアイテムの種類ID(MAGICKEY_ALL。0=特技の枠か空き) */
} CMDPARA_MAGICKEY, *PCMDPARA_MAGICKEY;

#define MAX_WEBTOKEN		64										/* 端末トークンの文字数（16進） */

/* ブラウザ版のアカウント関係 */
typedef struct _CMDPARA_WEBACCOUNT {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(WEBACC_*) */
	DWORD		pID;												/* プレイヤーID */
	char		szToken[MAX_WEBTOKEN + 1];							/* 端末トークン */
	char		szMacAdr[6];										/* MACアドレス */
	BYTE		byData;												/* サブコマンドごとのデータ（WEBACC_OPTBGM の OPTBGM_*） */
} CMDPARA_WEBACCOUNT, *PCMDPARA_WEBACCOUNT;

/* 管理者画面の「元に戻す」（CMD_ADMINUNDO の byCmdSub） */
enum {
	ADMINUNDO_SCREEN = 0,										/* いま開いている画面の通知（クライアント→サーバー） */
	ADMINUNDO_INFOREQ,											/* 戻せる変更の問い合わせ（クライアント→サーバー） */
	ADMINUNDO_INFO,												/* 戻せる変更の通知（サーバー→クライアント） */
	ADMINUNDO_EXEC,												/* 元に戻す（クライアント→サーバー） */
	ADMINUNDO_RESULT,											/* 元に戻した結果（サーバー→クライアント） */
};

/* 「元に戻す」の単位になる管理者画面（ADMINSCR_*）。変更はその時に開いていた画面で記録する */
enum {
	ADMINSCR_NONE = 0,											/* 画面なし・対応していない画面 */
	ADMINSCR_MAPPARTS,											/* パーツ（マップの塗り替え） */
	ADMINSCR_MAPINFO,											/* マップ情報 */
	ADMINSCR_EVENT,												/* イベント情報 */
	ADMINSCR_MSG,												/* メッセージ */
	ADMINSCR_SHOP,												/* 店情報 */
	ADMINSCR_CHARSTATUS,										/* ステータス情報 */
	ADMINSCR_CHARITEM,											/* 所持アイテム情報 */
	ADMINSCR_CHARMAGIC,											/* 所持魔法情報 */
	ADMINSCR_STTMP,												/* ステータステンプレート情報 */
	ADMINSCR_ITEM,												/* アイテム一覧 */
	ADMINSCR_CEF,												/* ふきだし */
	ADMINSCR_EFC,												/* 効果いろいろ */
	ADMINSCR_JOBINFO,											/* 職業情報（レベルアップ情報も） */
	ADMINSCR_MAGICINFO,											/* 魔法情報 */
	ADMINSCR_MAGICUSERINFO,										/* 魔法利用者情報 */
	ADMINSCR_EQUUSERINFO,										/* 装備職業情報 */
	ADMINSCR_NPCROUTE,											/* NPCの巡回 */
	ADMINSCR_SWAP,												/* 印で変わるマス・宝箱 */
	ADMINSCR_MAX
};

#define MAX_ADMINUNDOMSG	400										/* 「元に戻す」の案内文の大きさ（UTF-8） */

/* 管理者の空間の切り替え（CMD_ADMINSPACE の byCmdSub） */
enum {
	ADMINSPACE_LISTREQ = 0,										/* 空間の一覧の問い合わせ（クライアント→サーバー） */
	ADMINSPACE_LIST,											/* 空間の一覧の通知（サーバー→クライアント。いま居る空間も入る） */
	ADMINSPACE_SET,												/* その空間へ切り替える（クライアント→サーバー。0=ふつうの世界。結果は LIST で返る） */
};

#define SPACE_NORMAL		(0)										/* ふつうの世界の空間番号 */
#define MAX_ADMINSPACE		(24)									/* 一覧に載せる空間の数の上限 */
#define MAX_ADMINSPACENAME	(64)									/* 空間の名前（依頼名・マップ名）の大きさ（UTF-8） */

#pragma pack(push, 1)
/* 管理者画面の「元に戻す」 */
typedef struct _CMDPARA_ADMINUNDO {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINUNDO_*) */
	BYTE		byScreen;											/* 画面(ADMINSCR_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=戻した 0=戻せなかった） */
	WORD		wCount;												/* 戻せる回数（INFO・RESULT） */
	DWORD		dwStepID;											/* 戻す変更の番号（INFO で知らせ、EXEC で指定） */
	char		szMsg[MAX_ADMINUNDOMSG];							/* 案内文（サーバー→クライアント） */
} CMDPARA_ADMINUNDO, *PCMDPARA_ADMINUNDO;

/* 一覧の 1 件（空間 1 つ） */
typedef struct _ADMINSPACEENTRY {
	DWORD		dwSpaceID;											/* 空間番号（0 以外） */
	WORD		wQuestID;											/* 討伐チャレンジの依頼番号 */
	WORD		wMember;											/* いまその空間にいる人数（管理者も数える） */
	DWORD		dwMapID;											/* 戦う場所のマップID */
	char		szQuest[MAX_ADMINSPACENAME];						/* 依頼の名前（UTF-8） */
	char		szMap[MAX_ADMINSPACENAME];							/* マップの名前（UTF-8） */
} ADMINSPACEENTRY, *PADMINSPACEENTRY;

/* 管理者の空間の切り替え */
typedef struct _CMDPARA_ADMINSPACE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINSPACE_*) */
	BYTE		byResult;											/* 結果（LIST: 1=SET を受け付けた 0=受け付けなかった／ただの一覧） */
	BYTE		byCount;											/* 一覧の件数（LIST） */
	DWORD		dwSpaceID;											/* SET: 切り替え先の空間番号 / LIST: 本人がいま居る空間番号 */
	ADMINSPACEENTRY	aEntry[MAX_ADMINSPACE];							/* 一覧（LIST。ふつうの世界(0)は入らない） */
} CMDPARA_ADMINSPACE, *PCMDPARA_ADMINSPACE;
#pragma pack(pop)

/* ========================================================================= */
/* レシピ（町の作り手NPC（料理人など）に材料を渡して、アイテムを作ってもらう）	 */
/*   NPC の台詞 "@cNN"（NN=作り手の番号 00〜99）で作り手の画面が開く。		 */
/*   作り手の表とレシピの表はサーバーが持ち、SBODATA に保存する。			 */
/*   材料は持ち物（装備中・捨てられない物を除く）を先に、足りない分を			 */
/*   預かり所から使う。できた物は持ち物へ、いっぱいなら預かり所へ送る。		 */
/* ========================================================================= */

/* 作り手・レシピの状態 */
enum {
	RECIPESTATE_NONE = 0,										/* 削除済み（空き枠。新しく作る時に使い回す） */
	RECIPESTATE_ON,												/* 有効 */
	RECIPESTATE_OFF,											/* 停止中（一覧に出ない） */
};

/* 作り手の種類 */
enum {
	MAKERKIND_RECIPE = 0,										/* レシピで作る（今までの作り手） */
	MAKERKIND_APPRAISE,											/* 鑑定屋（手持ちの未鑑定の装備を、お金を払って鑑定する） */
};

/* 作り手情報 */
typedef struct _MAKERINFO {
	BYTE		byState;											/* 状態(RECIPESTATE_*) */
	BYTE		byKind;												/* 種類(MAKERKIND_*。古いデータは 0=レシピ) */
	char		szName[MAX_MAKERNAME];								/* 名前（例：料理人） */
	char		szMsgTalk[MAX_MAKERMSG];							/* 話しかけた時の台詞 */
	char		szMsgDone[MAX_MAKERMSG];							/* 作った時の台詞 */
	char		szMsgLack[MAX_MAKERMSG];							/* 材料が足りない時の台詞（鑑定屋は代金が足りない時） */
	char		szMsgNone[MAX_MAKERMSG];							/* 鑑定屋：鑑定する物が無い時の台詞 */
	char		szMsgMore[MAX_MAKERMSG];							/* 鑑定屋：鑑定した後、まだ鑑定する物がある時に続ける台詞 */
	char		szMsgEnd[MAX_MAKERMSG];								/* 鑑定屋：鑑定した後、もう鑑定する物が無い時に続ける台詞 */
} MAKERINFO, *PMAKERINFO;

/* お試し個室の状態 */
enum {
	TRIALROOMSTATE_CLOSED = 0,									/* 閉じている（入れない） */
	TRIALROOMSTATE_OPEN,										/* 開いている */
};

/* お試し個室（試し中の新機能を遊べる部屋。入口のNPCの台詞 "@xNN"（NN=番号 2 桁）。サーバーだけが持ち、クライアントへは送らない） */
typedef struct _TRIALROOMINFO {
	BYTE		byState;											/* 状態(TRIALROOMSTATE_*) */
	char		szName[MAX_TRIALROOMNAME];							/* 名前 */
	char		szDesc[MAX_TRIALROOMDESC];							/* 入口で出す説明文（改行可） */
	WORD		wLoanStTmp;											/* 貸すステータステンプレートの番号 */
	DWORD		dwMapID, dwX, dwY;									/* 入るマップ・座標 */
	DWORD		dwX1, dwY1, dwX2, dwY2;								/* 個室の範囲の四角（入るマップの中。この外に出ると出たことにする） */
} TRIALROOMINFO, *PTRIALROOMINFO;

/* NPC の動きのスクリプト（Lua。docs/npc-brain.md。キャラの dwNpcScriptID が wID を指す） */
typedef struct _NPCSCRIPTINFO {
	BYTE		byState;											/* 状態(0=使わない 1=使う。使わない時、指している NPC は今までの動きに戻る) */
	WORD		wID;												/* スクリプト番号（1〜。配列の番号+1。足した時に決まり、変わらない） */
	char		szName[MAX_NPCSCRIPTNAME];							/* 名前（管理用のメモ） */
	char		szScript[MAX_NPCSCRIPTBODY];						/* スクリプト本文（Lua。UTF-8） */
} NPCSCRIPTINFO, *PNPCSCRIPTINFO;

/* レシピ情報 */
typedef struct _RECIPEINFO {
	BYTE		byState;											/* 状態(RECIPESTATE_*) */
	BYTE		byMaker;											/* 作り手の番号（MAKERINFO の番号） */
	WORD		wSort;												/* 並び順（小さい順。同じなら番号順） */
	WORD		wItem;												/* できるアイテムID */
	BYTE		byCount;											/* できる個数（1〜） */
	BYTE		byKind;												/* 種類(RECIPEKIND_*。古いデータは 0=普通) */
	WORD		awMatItem[MAX_RECIPEMAT];							/* 材料のアイテムID（0なら使わない欄） */
	BYTE		abyMatCount[MAX_RECIPEMAT];							/* 材料の個数 */
	DWORD		dwGold;												/* 手数料（ゴールド） */
	WORD		wAffix;												/* 鍛える・付け替える：付ける付与の番号（ITEMAFFIXINFO の wID） */
	WORD		wEquMask;											/* 鍛える・付け替える：対象の装備種別ビット（AFFIXEQU_*。0=付与側の wEquMask に従う） */
	BYTE		byAllowPlain;										/* 鍛える・付け替える：1=普通の装備（付与の無い物）も対象にしてよい */
} RECIPEINFO, *PRECIPEINFO;

/* レシピの種類（RECIPEINFO の byKind）。鍛える・付け替えるは 手持ちの装備 1 つが対象で、wItem・byCount は使わない（付与の定義は後ろの付与の節） */
enum {
	RECIPEKIND_NORMAL = 0,										/* 普通（材料から wItem を byCount 個作る） */
	RECIPEKIND_FORGE,											/* 鍛える（対象の後ろの付与を wNext の段へ進める。無ければ wAffix を付ける） */
	RECIPEKIND_SWAP,											/* 付け替える（wAffix の位置の付与を wAffix に置き換える） */
};

/* 作り手の台詞を選ぶ番号 */
enum {
	MAKERMSG_TALK = 0,											/* 話しかけた時 */
	MAKERMSG_DONE,												/* 作った時 */
	MAKERMSG_LACK,												/* 材料が足りない時 */
};

/* 作ってもらった結果(CMDPARA_RECIPEMAKE の byResult) */
enum {
	RECIPERESULT_OK = 0,										/* 作れた */
	RECIPERESULT_LACKMAT,										/* 材料が足りない */
	RECIPERESULT_LACKGOLD,										/* 手数料が足りない */
	RECIPERESULT_NOROOM,										/* 持ち物も預かり所もいっぱいで渡せない */
	RECIPERESULT_INVALID,										/* 作れない（無いレシピ・作り手が近くにいない など） */
	RECIPERESULT_UNKNOWN,										/* 鍛える・付け替える：対象が未鑑定（先に鑑定を） */
	RECIPERESULT_MAXED,											/* 鍛える：これ以上は鍛えられない（wNext が無い） */
	RECIPERESULT_SAME,											/* 付け替える：もう同じ付与が付いている */
};

#pragma pack(push, 1)
/* 作り手情報通知（サーバー→クライアント。ログイン時と変更時） */
typedef struct _CMDPARA_MAKERINFO {
	BYTE		byCmd;												/* コマンドID */
	WORD		wID;												/* 作り手の番号 */
	WORD		wCount;												/* 作り手の総数（空き枠を含む） */
	MAKERINFO	Info;												/* 作り手情報 */
} CMDPARA_MAKERINFO, *PCMDPARA_MAKERINFO;

/* レシピ情報通知（サーバー→クライアント。ログイン時と変更時） */
typedef struct _CMDPARA_RECIPEINFO {
	BYTE		byCmd;												/* コマンドID */
	WORD		wID;												/* レシピの番号 */
	WORD		wCount;												/* レシピの総数（空き枠を含む） */
	RECIPEINFO	Info;												/* レシピ情報 */
} CMDPARA_RECIPEINFO, *PCMDPARA_RECIPEINFO;

/* 作ってもらう要求（クライアント→サーバー）と結果（サーバー→クライアント） */
typedef struct _CMDPARA_RECIPEMAKE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byResult;											/* 結果(RECIPERESULT_*。要求の時は使わない) */
	BYTE		byMaker;											/* 作り手の番号 */
	WORD		wRecipeID;											/* レシピの番号 */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		byNo;												/* 鍛える・付け替える：対象の手持ちの位置(0〜MAX_MYITEM-1)。普通のレシピでは 0（要求のみ） */
} CMDPARA_RECIPEMAKE, *PCMDPARA_RECIPEMAKE;
#pragma pack(pop)

/* ========================================================================= */
/* 付与（ディアブロ式の接頭辞・接尾辞）										 */
/*   装備に「鋭い」「の加護」などが付き、強さと売値が変わる。				 */
/*   アイテムの番号は WORD のまま：0〜16383 は今までの普通のアイテム、		 */
/*   16384 以降は派生表（ITEMDERIVEINFO）の行番号 + 16384 で、				 */
/*   元のアイテム・前の付与・後ろの付与・未鑑定かどうかを表す。				 */
/*   同じ組み合わせは同じ番号になる（サーバーが探して、無ければ作る）。		 */
/*   付与表・派生表はサーバーが持ち、SBODATA に保存してログイン時に全部送る。 */
/*   詳しくは docs/item-affix.md												 */
/* ========================================================================= */

/* 付与が付く装備種別のビット(ITEMAFFIXINFO の wEquMask) */
enum {
	AFFIXEQU_WEAPON = 0x01,										/* 武器 */
	AFFIXEQU_ARMOR	= 0x02,										/* 鎧 */
	AFFIXEQU_SHILD	= 0x04,										/* 盾 */
	AFFIXEQU_HELMET	= 0x08,										/* 兜 */
	AFFIXEQU_HAND	= 0x10,										/* 小手 */
	AFFIXEQU_LEG	= 0x20,										/* 靴 */
	AFFIXEQU_NECK	= 0x40,										/* 首飾り */
	AFFIXEQU_RING	= 0x80,										/* 指輪（1・2とも） */
	AFFIXEQU_ALL	= 0xFF,
};

/* 付与の位置 */
enum {
	AFFIXPOS_FRONT = 0,											/* 名前の前に付く（鋭い） */
	AFFIXPOS_BACK,												/* 名前の後ろに付く（の加護） */
};

/* 付与情報（1行。wID が 1 以上の通し番号で、0 は「付与なし」） */
typedef struct _ITEMAFFIXINFO {
	WORD		wID;												/* 付与の番号（1〜。派生表から参照される。変えない・使い回さない） */
	BYTE		byPos;												/* 位置(AFFIXPOS_*) */
	char		szName[MAX_AFFIXNAME];								/* 名前（鋭い・腐った・＋1・の加護 など） */
	WORD		wEquMask;											/* 付く装備種別(AFFIXEQU_* のビット) */
	char		chRate;												/* 主の値（byData）に対する%（負も可） */
	char		chAdd;												/* 主の値への固定加算（負も可） */
	char		chDFMagic;											/* 魔法防御の加算（負も可） */
	BYTE		byRank;												/* 格(1〜3。敵の byAffixRank 以下だけ出る) */
	WORD		wWeight;											/* 出やすさ（重み。0 なら出ない） */
	WORD		wGoldRate;											/* 売値の倍率%（100=そのまま） */
	BYTE		byBad;												/* ハズレ印（1。表示用） */
	WORD		wNext;												/* 鍛えた時の次の段の付与の番号（0=これ以上は鍛えられない。＋1→＋2→＋3 など） */
} ITEMAFFIXINFO, *PITEMAFFIXINFO;

/* 派生アイテム情報（1行。番号は ITEMID_DERIVE_BASE + 行番号） */
typedef struct _ITEMDERIVEINFO {
	WORD		wBase;												/* 元のアイテム番号 */
	WORD		wPre;												/* 前の付与の番号（0=なし） */
	WORD		wSuf;												/* 後ろの付与の番号（0=なし） */
	BYTE		byUnknown;											/* 未鑑定(1)。付与の効果（強さ・売値）は出ない */
} ITEMDERIVEINFO, *PITEMDERIVEINFO;

#pragma pack(push, 1)
/* 派生表の1回の通知に入れる行数 */
#define ITEMDERIVE_PERPACKET	64

/* 付与表の1行の通知（サーバー→クライアント。ログイン時と変更時） */
typedef struct _CMDPARA_AFFIXINFO {
	BYTE			byCmd;											/* コマンドID */
	WORD			wIndex;											/* 付与表の添字 */
	WORD			wCount;											/* 付与表の総数 */
	ITEMAFFIXINFO	Info;											/* 付与情報 */
} CMDPARA_AFFIXINFO, *PCMDPARA_AFFIXINFO;

/* 派生表の通知（サーバー→クライアント。ログイン時はまとめて、新しく振った時は1行）。
   送る大きさは offsetof(aInfo) + byCount * sizeof(ITEMDERIVEINFO) */
typedef struct _CMDPARA_ITEMDERIVE {
	BYTE			byCmd;											/* コマンドID */
	WORD			wStart;											/* aInfo[0] の派生表の添字 */
	BYTE			byCount;										/* 行数 */
	ITEMDERIVEINFO	aInfo[ITEMDERIVE_PERPACKET];					/* 派生情報 */
} CMDPARA_ITEMDERIVE, *PCMDPARA_ITEMDERIVE;

/* 鑑定の結果(CMDPARA_APPRAISE の byResult) */
enum {
	APPRAISERESULT_OK = 0,										/* 鑑定できた */
	APPRAISERESULT_LACKGOLD,									/* お金が足りない */
	APPRAISERESULT_INVALID,										/* 鑑定できない（未鑑定ではない・作り手が近くにいない など） */
};

/* 鑑定してもらう要求（クライアント→サーバー）と結果（サーバー→クライアント） */
typedef struct _CMDPARA_APPRAISE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byResult;											/* 結果(APPRAISERESULT_*。要求の時は使わない) */
	BYTE		byMaker;											/* 作り手（鑑定屋）の番号 */
	BYTE		byNo;												/* 手持ちの位置(0〜MAX_MYITEM-1) */
	DWORD		dwGold;												/* 払ったお金（結果のみ） */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
} CMDPARA_APPRAISE, *PCMDPARA_APPRAISE;
#pragma pack(pop)

/* ========================================================================= */
/* ギルドの仕事依頼（ステップ1：実験場で流れを試す）							 */
/*   NPC の台詞 "@gNN"（NN=ギルド番号 00〜99）に話すと、そのギルドの依頼の	 */
/*   一覧が開く。受けた人（とそのパーティの仲間）にだけ、依頼データに書いた	 */
/*   「見えるNPC」（ワープポータル・宝箱など。台詞は "@q"）が出る。			 */
/*   依頼のデータはサーバーだけが持ち（SBODATA/SboDataQuestInfo.dat）、		 */
/*   クライアントへは一覧を開いた時に必要な分だけ送る。						 */
/*   進み具合（どの依頼・どの段・フラグ）はキャラごとに保存する。			 */
/* ========================================================================= */

/* 依頼の状態(QUESTINFO の byState) */
enum {
	QUESTSTATE_OFF = 0,											/* 止める（一覧に出ない。受けている人はそのまま続けられる） */
	QUESTSTATE_ON,												/* 出す */
};

/* 見えるNPCの種類(QUESTNPCINFO の byKind) */
enum {
	QUESTNPCKIND_NONE = 0,										/* なし（出さない） */
	QUESTNPCKIND_PORTAL,										/* ワープポータル（話すと行き先へ移る） */
	QUESTNPCKIND_CHEST,											/* 宝箱（話すとアイテムが手に入る） */
	QUESTNPCKIND_PERSON,										/* 人（台詞だけ） */
	QUESTNPCKIND_GATE,											/* 討伐チャレンジの入口（乗ると近くの仲間と一緒に行き先へ移り、貸し出しの状態になる） */
	QUESTNPCKIND_ENEMY,											/* 討伐チャレンジの敵（挑戦が始まった時に出る。強さは wStTmp のステータステンプレート） */
	QUESTNPCKIND_MAX
};

/* 依頼の見えるNPC */
typedef struct _QUESTNPCINFO {
	DWORD		dwMapID;											/* 出るマップID */
	BYTE		byX;												/* 出る座標(X) */
	BYTE		byY;												/* 出る座標(Y) */
	BYTE		byDir;												/* 向き（0=上 1=下 2=左 3=右） */
	BYTE		byKind;												/* 種類(QUESTNPCKIND_*。0=なし) */
	WORD		wGrpID;												/* 見た目（キャラ画像ID） */
	char		szName[MAX_CHARNAMEBUF];							/* 名前 */
	char		szSpeech[MAX_QUESTMSG];								/* 話した時の台詞（話した人にだけ出る） */
	BYTE		byStepMin;											/* この段から出る */
	BYTE		byStepMax;											/* この段まで出る（255=どの段でも） */
	BYTE		byFlgNeed;											/* このフラグが立っていたら出る（0=条件なし 1〜16） */
	BYTE		byFlgHide;											/* このフラグが立っていたら消える（0=条件なし 1〜16） */
	DWORD		dwDestMapID;										/* ポータルの行き先のマップID（今の所、同じマップの別の座標か別のマップ） */
	BYTE		byDestX;											/* ポータルの行き先(X) */
	BYTE		byDestY;											/* ポータルの行き先(Y) */
	WORD		wItem;												/* 宝箱で渡すアイテム（0=なし） */
	BYTE		bySetFlg;											/* 話したら立てるフラグ（0=なし 1〜16） */
	BYTE		byNextStep;											/* 話したら段をこれにする（255=変えない） */
	WORD		wStTmp;												/* 敵の強さ（ステータステンプレートの番号。種類が敵の時） */
} QUESTNPCINFO, *PQUESTNPCINFO;

/* 依頼情報（サーバーだけが持つ） */
typedef struct _QUESTINFO {
	WORD		wID;												/* 依頼番号（1〜511。ほかの依頼と重ならない。クリア済みの印のビット番号にもなる） */
	BYTE		byState;											/* 状態(QUESTSTATE_*) */
	BYTE		byGuild;											/* ギルド番号（NPC の台詞 "@gNN" の NN） */
	WORD		wSort;												/* 一覧の並び順（小さい順。同じなら番号順） */
	BYTE		byOnce;												/* 1=一度きり（クリアしたら二度と受けられない） */
	char		szName[MAX_QUESTNAME];								/* 依頼の名前 */
	char		szExplain[MAX_QUESTMSG];							/* 説明 */
	char		szMsgAccept[MAX_QUESTMSG];							/* 受けた時の台詞 */
	char		szMsgDone[MAX_QUESTMSG];							/* 達成した時の台詞 */
	DWORD		dwGold;												/* 報酬のお金 */
	DWORD		dwExp;												/* 報酬の経験値 */
	WORD		wRewardItem;										/* 報酬のアイテム（0=なし） */
	WORD		wQuestItem;											/* 依頼の品（ギルドで回収する・取り消した時に消す。0=回収しない） */
	BYTE		byStepCount;										/* 段の数（1〜4）。最後の段に達していて依頼の品を持っていれば、ギルドで渡せる */
	char		aszGoal[MAX_QUESTSTEP][MAX_QUESTGOAL];				/* 段ごとの「いまの目的」 */
	QUESTNPCINFO	aNpc[MAX_QUESTNPC];								/* 見えるNPC */
	BYTE		byChallenge;										/* 討伐チャレンジの種類(QUESTCHALLENGE_*。0=ふつうの依頼) */
	WORD		wLoanStTmp;											/* 討伐チャレンジの貸し出しセット（ステータステンプレートの番号） */
	BYTE		byMemberMin;										/* 討伐チャレンジに必要な人数（0・1=一人でもよい、2 以上はパーティを組んでいないと受けられない） */
	WORD		awDoneSetFlag[MAX_QUESTDONESET];					/* 完了した時に立てるキャラの印（0xFFFF=無し。ただし 0 で埋めたままだと「印 0」になるので、足す時は FLAG_NOBIT で埋める） */
	BYTE		byDoneNumNo;										/* 完了した時に動かすキャラの数値の番号（0〜127。FLAG_NONUM=無し） */
	BYTE		byDoneNumOp;										/* 数値の動き(TALKNUMOP_*。する/足す) */
	BYTE		byDoneNumVal;										/* 数値の動きの値 */
	WORD		wNeedFlag;											/* この印が立っている人だけ受けられる（FLAG_NOBIT=条件なし） */
	WORD		wNotFlag;											/* この印が立っている人は受けられない（FLAG_NOBIT=条件なし） */
	char		szIntro[MAX_QUESTINTRO];							/* 導入のお話（受ける前に読ませる長い文。空なら読ませずにすぐ確認。保存する） */
	BYTE		byLevelMin;											/* 受けられる最低レベル（0=制限なし。足りない人には一覧に出さず、受けられない。管理者・受けている人は対象外） */
	WORD		wCancelStory;									/* 依頼を取り消した時に最初に戻す思い出の本のお話（STORYINFO の wID。0=何もしない。つながる後のお話も戻す。保存する） */
	WORD		awKillStTmp[MAX_QUESTKILLTMP];						/* 討伐依頼で数える敵（ステータステンプレートの番号。QUEST_KILLTMP_NONE=空き。id 0 も有効。保存する） */
	WORD		wKillNeed;											/* 討伐依頼の必要数（0=討伐依頼ではない。倒した数が届くとギルドで報告できる。保存する） */
	DWORD		dwRepeatHours;										/* 達成してから再び受けられるまでの時間（時間。0=制限なし。実時間でログアウト中も進む。保存する） */
} QUESTINFO, *PQUESTINFO;

/* 討伐チャレンジの種類(QUESTINFO の byChallenge) */
enum {
	QUESTCHALLENGE_NONE = 0,									/* ふつうの依頼 */
	QUESTCHALLENGE_OTHERWORLD,									/* 異空間（挑戦中の組にだけ見える。組ごとに別の空間で、何組でも同時に） */
	QUESTCHALLENGE_ARENA,										/* 闘技場（ふつうの世界の人も観戦できる。手は出せない。同じ依頼は一度に 1 組） */
	QUESTCHALLENGE_DUNGEON,										/* ダンジョン（入口の行き先が番外編ダンジョンの範囲。組ごとに作った空間へ入り、そのクリア条件で成功。敵・ゴールはダンジョン側の設定） */
	QUESTCHALLENGE_MAX
};

/* ========================================================================= */
/* 思い出の本（クリア済みのミニシナリオをキャラごとにやり直す）				 */
/*   NPC の台詞 "@r" の語り部に話すと、そのキャラがクリアしたシナリオの		 */
/*   一覧が開く。選ぶと、そのシナリオ（とそれにつながる後のシナリオ）の		 */
/*   印・数値・依頼のクリア済みの印を消して、最初からやり直せる。			 */
/*   シナリオのデータはサーバーだけが持つ（SBODATA/SboDataStoryInfo.dat）。	 */
/*   報酬は初回だけ（abyQuestRewarded は消さない）。						 */
/* ========================================================================= */

/* シナリオの状態(STORYINFO の byState) */
enum {
	STORYSTATE_OFF = 0,											/* 止める（本の一覧に出ない。やり直しの巻き込みには入る） */
	STORYSTATE_ON,												/* 出す */
};

/* シナリオの「いまの目的」の 1 行（条件は会話データの行と同じ形・同じ判定。上から見て最初に全部合った行の szGoal を出す）。
   印・数値の「無し」は 0 ではなく FLAG_NOBIT・FLAG_NONUM にする */
typedef struct _STORYGOAL {
	WORD		awNeed[MAX_TALKNEED];								/* 立っている必要のある印（FLAG_NOBIT=無し） */
	WORD		awNot[MAX_TALKNEED];								/* 立っていてはいけない印（FLAG_NOBIT=無し） */
	BYTE		abyCondNo[MAX_TALKCOND];							/* 数値の条件の数値番号（FLAG_NONUM=無し） */
	BYTE		abyCondCmp[MAX_TALKCOND];							/* 比べ方(TALKCMP_*) */
	BYTE		abyCondVal[MAX_TALKCOND];							/* 比べる値 */
	char		szGoal[MAX_QUESTGOAL];								/* いまの目的の文（空の行は飛ばす） */
} STORYGOAL, *PSTORYGOAL;

/* 思い出の本のシナリオ（サーバーだけが持つ。印・数値の「無し」は 0 ではなく FLAG_NOBIT・FLAG_NONUM にする） */
typedef struct _STORYINFO {
	WORD		wID;												/* シナリオ番号（1〜255。足す時に自動で振られ、変えられない） */
	BYTE		byState;											/* 状態(STORYSTATE_*) */
	WORD		wSort;												/* 一覧の並び順（小さい順。同じなら番号順） */
	char		szName[MAX_QUESTNAME];								/* 名前 */
	char		szExplain[MAX_QUESTMSG];							/* 本に出す一行説明 */
	WORD		wClearFlag;											/* この印が立っている人の本に出る＝クリアした印（0〜1023） */
	WORD		wPrevStory;											/* 前のお話のシナリオ番号（0=無し。このお話をやり直すと、これにつながる後のお話も最初に戻る） */
	WORD		awFlagFrom[MAX_STORYFLAGRANGE];						/* やり直す時に消す印の範囲の先頭（FLAG_NOBIT=無し。0 で埋めたままだと「印 0」になるので、足す時は FLAG_NOBIT で埋める） */
	WORD		awFlagTo[MAX_STORYFLAGRANGE];						/* 同じく範囲の最後（その印も含む。FLAG_NOBIT=無し） */
	BYTE		abyNum[MAX_STORYNUM];								/* やり直す時に 0 に戻す数値の番号（FLAG_NONUM=無し） */
	WORD		awQuest[MAX_STORYQUEST];							/* やり直す時にクリア済みの印を消す依頼の番号（QUESTINFO の wID。0=無し） */
	BYTE		byCountNum;											/* やり直した回数を数える数値の番号（選んだシナリオだけ +1。255 で止まる。FLAG_NONUM=数えない） */
	WORD		awTakeItem[MAX_STORYTAKEITEM];						/* やり直す時に取り上げるアイテム番号（0=無し。大事な物欄と手持ち（装備中を除く）から全部消す。預かり所は触らない） */
	WORD		awTakeChest[MAX_STORYCHEST];						/* やり直す時に開けた記録を戻す宝箱の番号（0〜2047。FLAG_NOBIT=無し。宝箱 0 も使えるので、足す時は FLAG_NOBIT で埋める。指定した宝箱だけ戻り、もう一度開けられる） */
	STORYGOAL	aGoal[MAX_STORYGOAL];								/* 「いまの目的」の行（クリアしていない人に、上から見て最初に合う行をコマンド窓の「目的」に出す。合う行が無ければ出さない） */
} STORYINFO, *PSTORYINFO;

/* CMD_QUEST のサブコマンド(byType) */
enum {
	QUESTCMD_LISTREQ = 0,										/* 一覧の要求（クライアント→サーバー。dwNpcTblID=話したギルドの人） */
	QUESTCMD_LISTITEM,											/* 一覧の1件（サーバー→クライアント。byIndex 番目・全部で byCount 件。0 件なら byCount=0 だけ届く） */
	QUESTCMD_ACCEPT,											/* 受ける（クライアント→サーバー。wQuestID） */
	QUESTCMD_CANCEL,											/* 取り消す（クライアント→サーバー） */
	QUESTCMD_HANDIN,											/* 渡す（クライアント→サーバー） */
	QUESTCMD_RESULT,											/* 結果（サーバー→クライアント。byResult と szMsg） */
	QUESTCMD_STORYREQ,											/* 思い出の本の一覧の要求（クライアント→サーバー。dwNpcTblID=話した語り部） */
	QUESTCMD_STORYITEM,											/* 思い出の本の一覧の1件（サーバー→クライアント。byIndex 番目・全部で byCount 件。0 件なら byCount=0 だけ届く。wQuestID=シナリオ番号・szName・szExplain・szGoal=いっしょに最初に戻る後のお話の名前） */
	QUESTCMD_STORYRESET,										/* 思い出をやり直す（クライアント→サーバー。wQuestID=シナリオ番号・dwNpcTblID=語り部。結果は RESULT） */
	QUESTCMD_INTROREQ,											/* 導入のお話の要求（クライアント→サーバー。wQuestID・dwNpcTblID=話したギルドの人） */
	QUESTCMD_INTRO,												/* 導入のお話（サーバー→クライアント。wQuestID。本文は構造体の後ろに終端付きで続く可変長） */
};

/* 一覧の印(CMDPARA_QUEST の byMark) */
enum {
	QUESTMARK_FREE = 0,											/* 受けられる */
	QUESTMARK_MINE,												/* 受けている */
	QUESTMARK_LOCKED,											/* 今は受けられない（別の依頼を受けている・仲間が別の依頼を受けている） */
	QUESTMARK_READY,											/* 受けていて、渡せる（最後の段で、依頼の品を持っている） */
};

/* 結果(CMDPARA_QUEST の byResult) */
enum {
	QUESTRESULT_NG = 0,											/* できなかった */
	QUESTRESULT_ACCEPT,											/* 受けた */
	QUESTRESULT_CANCEL,											/* 取り消した */
	QUESTRESULT_DONE,											/* 達成した（報酬を渡した） */
	QUESTRESULT_STORY,											/* 思い出をやり直せるようにした */
};

#pragma pack(push, 1)
/* ギルドの仕事依頼（送受信とも同じ形） */
typedef struct _CMDPARA_QUEST {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byType;												/* サブコマンド(QUESTCMD_*) */
	BYTE		byResult;											/* 結果(QUESTRESULT_*。RESULT) */
	BYTE		byMark;												/* 一覧の印(QUESTMARK_*。LISTITEM) */
	BYTE		byIndex;											/* 一覧の何番目か（LISTITEM） */
	BYTE		byCount;											/* 一覧の全部の件数（LISTITEM） */
	WORD		wQuestID;											/* 依頼番号 */
	DWORD		dwTblID;											/* 本人のテーブルID */
	DWORD		dwNpcTblID;											/* ギルドの人のテーブルID */
	char		szName[MAX_QUESTNAME];								/* 依頼の名前（LISTITEM） */
	char		szExplain[MAX_QUESTMSG];							/* 説明（LISTITEM） */
	char		szGoal[MAX_QUESTGOAL];								/* いまの目的（LISTITEM。受けている依頼だけ） */
	char		szReward[MAX_QUESTGOAL];							/* 報酬の文（LISTITEM） */
	char		szMsg[MAX_QUESTMSG];								/* 台詞・お知らせ（RESULT） */
	BYTE		byIntro;											/* 1=導入のお話がある（LISTITEM。受けると決める前に INTROREQ で読める） */
} CMDPARA_QUEST, *PCMDPARA_QUEST;

/* 依頼の進み具合の1人分 */
typedef struct _QUESTSTATEENTRY {
	DWORD		dwTblID;											/* その人のテーブルID */
	char		szCharName[MAX_CHARNAMEBUF];						/* その人の名前 */
	WORD		wQuestID;											/* 受けている依頼の番号（0=受けていない） */
	BYTE		byStep;												/* 段 */
	char		szQuestName[MAX_QUESTNAME];							/* 依頼の名前 */
	char		szGoal[MAX_QUESTGOAL];								/* いまの目的 */
	WORD		awCount[MAX_QUESTCOUNT];							/* 数 */
} QUESTSTATEENTRY, *PQUESTSTATEENTRY;

/* 物語の「いまの目的」の1件（自分の分だけ。STORYINFO の aGoal から選んだ行） */
typedef struct _STORYGOALENTRY {
	char		szName[MAX_QUESTNAME];								/* シナリオの名前 */
	char		szGoal[MAX_QUESTGOAL];								/* いまの目的 */
} STORYGOALENTRY, *PSTORYGOALENTRY;

/* 依頼の進み具合（サーバー→本人。ログイン時・変わった時・パーティが変わった時）
   0 番目は本人。続けて、同じパーティの仲間（オンラインの人。依頼を受けている人だけ）。
   byStoryCount 以降は後から足した部分（可変長）。サーバーは byStoryCount 件ぶんだけ送る。
   古いサーバーからは byStoryCount の手前までしか届かない（その時は物語の目的は無し） */
typedef struct _CMDPARA_QUESTSTATE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCount;											/* 人数 */
	QUESTSTATEENTRY	aEntry[MAX_PARTYMEMBER];						/* 本人と仲間 */
	BYTE		byStoryCount;										/* 物語の目的の件数（0〜MAX_STORYGOAL。wSort 順。本人の分だけ） */
	STORYGOALENTRY	aStory[MAX_STORYGOAL];							/* 物語の目的（byStoryCount 件ぶんだけ届く） */
} CMDPARA_QUESTSTATE, *PCMDPARA_QUESTSTATE;

/* 攻撃力・守備力アップの残り時間（サーバー→本人とパーティの仲間。かかった時・切れた時・パーティに入った時）
   残りが 0 ならかかっていない。HP の枠にアイコンを出すのに使う */
typedef struct _CMDPARA_CHARBUFF {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwTblID;											/* 誰の分か */
	DWORD		dwATUP;												/* 攻撃力アップの残り(ms) */
	DWORD		dwDFUP;												/* 守備力アップの残り(ms) */
} CMDPARA_CHARBUFF, *PCMDPARA_CHARBUFF;
#pragma pack(pop)

/* ========================================================================= */
/* 取引所（商人ギルドの出張所。台詞が "@b" のNPCが受付。docs/market.md）		 */
/*   受付の近く（同じマップで 3 マス以内）でしか使えない。品は 1 件 = 1 個。	 */
/*   手数料は値段の 5%（切り捨て）。出品者の手取り = 値段 - 手数料。			 */
/*   値段は 1〜999999。下限は品の元の売値（価値/4・最低1。店の売値と同じ式）。	 */
/*   1 アカウント 5 件まで（期限切れも数える）。期限は 7 日（過ぎると買えない）。*/
/*   自分のアカウントの出品は「買う」一覧に出ず、買えない。売上はアカウント単位。*/
/* ========================================================================= */
#define MARKET_MAXPUT			(5)									/* 1 アカウントの出品数の上限（期限切れを含む） */
#define MARKET_LISTMAX			(100)								/* 一覧 1 回で届く件数の上限（新しい順） */
#define MARKET_DAYS				(7)									/* 出品の期限（日） */
#define MARKET_LIMITSEC			(MARKET_DAYS * 24 * 60 * 60)		/* 出品の期限（秒） */
#define MARKET_FEE_PERCENT		(5)									/* 手数料（%。切り捨て） */
#define MARKET_PRICEMAX			(999999)							/* 値段の上限（所持金の上限と同じ） */
#define MARKET_RANGE			(3)									/* 受付からの距離（マス）。これより遠いと使えない */

/* 一覧の種類（CMD_MARKETLIST の byType） */
enum {
	MARKETLIST_BUY = 0,											/* 買う一覧（出品中で、自分のアカウント以外の品。新しい順） */
	MARKETLIST_MINE,											/* 自分のアカウントの出品（出品中と期限切れ。新しい順） */
};

/* 出品の状態（MARKETENTRY の byState） */
enum {
	MARKETSTATE_ON = 0,											/* 出品中 */
	MARKETSTATE_EXPIRED,										/* 期限切れ（買えない。出品者が引き取る） */
};

/* 結果（CMDPARA_MARKET の byResult。サーバー→クライアント） */
enum {
	MARKETRES_OK = 0,											/* できた */
	MARKETRES_NOGOLD,											/* 所持金が足りない（BUY） */
	MARKETRES_ITEMFULL,											/* 手持ちがいっぱい（BUY・TAKEBACK） */
	MARKETRES_GONE,												/* もう無い・値段や品が変わった（BUY・TAKEBACK） */
	MARKETRES_LIMIT,											/* 出品が 5 件に達している（PUT） */
	MARKETRES_NGITEM,											/* 出せない品：装備中・取引不可・依頼の品・手持ちに無い（PUT） */
	MARKETRES_PRICE,											/* 値段が下限未満・上限超え（PUT） */
	MARKETRES_OWN,												/* 自分のアカウントの品は買えない（BUY） */
	MARKETRES_GOLDMAX,											/* 所持金が上限で受け取れない（GOLDGET） */
	MARKETRES_NOGOLDSALE,										/* 受け取れる売上が無い（GOLDGET） */
	MARKETRES_FAR,												/* 受付の近くにいない（全部） */
};

#pragma pack(push, 1)
/* 取引所の要求と結果（PUT・BUY・TAKEBACK・GOLDGET と、LIST の要求。要求も結果も同じ形）
   クライアント→サーバー（byResult は 0 でよい。使う欄は下の表）
     CMD_MARKETLIST     : byType=MARKETLIST_*
     CMD_MARKETPUT      : byNo=手持ちの位置(0〜MAX_MYITEM-1)・dwPrice=値段
     CMD_MARKETBUY      : dwID=出品ID・wItemID=見えていた品・dwPrice=見えていた値段
     CMD_MARKETTAKEBACK : dwID=出品ID
     CMD_MARKETGOLDGET  : （無し）
   サーバー→クライアント（LIST の返事は CMDPARA_MARKETLIST）。byResult=MARKETRES_*
     PUT OK       : dwID=出品ID・wItemID・dwPrice=値段・dwGold=手取り
     BUY OK       : dwID・wItemID・dwPrice=払った額
     TAKEBACK OK  : dwID・wItemID
     GOLDGET OK   : dwGold=受け取った額・dwPrice=受付に残った売上
     結果が OK 以外の時も、要求の dwID などをそのまま返す
   どの結果も、返したあとに CMD_CHARITEM・所持金の更新が本人に届く */
typedef struct _CMDPARA_MARKET {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byResult;											/* 結果(MARKETRES_*。サーバー→クライアント) */
	BYTE		byType;												/* 一覧の種類(MARKETLIST_*。CMD_MARKETLIST) */
	BYTE		byNo;												/* 手持ちの位置(CMD_MARKETPUT) */
	WORD		wItemID;											/* 品の種類ID */
	DWORD		dwTblID;											/* 本人のテーブルID */
	DWORD		dwID;												/* 出品ID */
	DWORD		dwPrice;											/* 値段 */
	DWORD		dwGold;												/* 金額（手取り・受け取った額） */
} CMDPARA_MARKET, *PCMDPARA_MARKET;

/* 一覧の 1 件 */
typedef struct _MARKETENTRY {
	DWORD		dwID;												/* 出品ID */
	WORD		wItemID;											/* 品の種類ID */
	BYTE		byState;											/* 状態(MARKETSTATE_*) */
	DWORD		dwPrice;											/* 値段 */
	DWORD		dwRemain;											/* 残り秒（期限切れは 0） */
	char		szSeller[MAX_CHARNAMEBUF];							/* 出品者の名前（終端あり） */
} MARKETENTRY, *PMARKETENTRY;

/* 取引所の一覧（サーバー→クライアント。CMD_MARKETLIST の返事）
   届く大きさは offsetof(CMDPARA_MARKETLIST, aEntry) + byCount * sizeof(MARKETENTRY)
   （byCount 件ぶんだけで、MARKET_LISTMAX 件ぶんには満たない）。
   dwSale は本人のアカウントの売上（どの種類の一覧にも付く） */
typedef struct _CMDPARA_MARKETLIST {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byType;												/* 一覧の種類(MARKETLIST_*) */
	BYTE		byCount;											/* 件数（0〜MARKET_LISTMAX） */
	DWORD		dwTblID;											/* 本人のテーブルID */
	DWORD		dwSale;												/* 受付に貯まっている売上（ゴールド） */
	MARKETENTRY	aEntry[MARKET_LISTMAX];								/* 一覧（新しい順） */
} CMDPARA_MARKETLIST, *PCMDPARA_MARKETLIST;
#pragma pack(pop)

/* ========================================================================= */
/* リサイクルボックス（お金を取らない「おすそわけ」の共有の箱。docs/recycle.md）	 */
/*   マップに置いた箱（MAPSWAPKIND_RECYCLE）の正面で S キーで調べると開く。	 */
/*   箱から 3 マス以内（同じマップ）でしか使えない。中身は箱番号 wBoxNo ごと	 */
/*   （全マップ通しの番号）に別々。												 */
/*   1 つの箱に 20 種類まで・1 種類 255 個まで。入れる時は同じ品の個数を選ぶ。	 */
/*   もらうのは 1 回に 1 個。1 アカウントが 1 日（日本時間の 0 時まで）に 3 個まで。*/
/*   装備中・依頼の品・大事な物・取り引き不可の品は入れられない。				 */
/* ========================================================================= */
#define RECYCLE_MAXKIND			(20)								/* 1 つの箱に入る品の種類の上限 */
#define RECYCLE_MAXCOUNT		(255)								/* 1 種類の個数の上限 */
#define RECYCLE_DAYLIMIT		(3)									/* 1 アカウントが 1 日にもらえる個数（日本時間の 0 時に戻る） */
#define RECYCLE_RANGE			(3)									/* 箱からの距離（マス）。これより遠いと使えない */
#define RECYCLE_LOGMAX			(1000)								/* 記録を残す件数（新しいほうから） */

/* 結果（CMDPARA_RECYCLE の byResult。サーバー→クライアント） */
enum {
	RECYCLERES_OK = 0,											/* できた */
	RECYCLERES_FAR,												/* 箱の近くにいない（全部） */
	RECYCLERES_NGITEM,											/* 入れられない品：装備中・依頼の品・大事な物・取り引き不可・手持ちに無い（PUT） */
	RECYCLERES_NOHAVE,											/* 手持ちが選んだ個数より少ない・個数が 0（PUT） */
	RECYCLERES_KINDFULL,										/* 20 種類に達していて、新しい種類は入らない（PUT） */
	RECYCLERES_COUNTFULL,										/* その品が 255 個に達している・255 を超える（PUT） */
	RECYCLERES_EMPTY,											/* 箱にその品が無い（TAKE） */
	RECYCLERES_ITEMFULL,										/* 手持ちがいっぱい（TAKE） */
	RECYCLERES_DAILY,											/* 今日もらえる個数を使い切った（TAKE） */
};

#pragma pack(push, 1)
/* リサイクルボックスの要求と結果（PUT・TAKE と、LIST の要求。要求も結果も同じ形）
   クライアント→サーバー（byResult は 0 でよい。どの箱かは、調べて開いた箱をサーバーが覚えている）
     CMD_RECYCLELIST : （無し）
     CMD_RECYCLEPUT  : wItemID=入れる品の種類ID・byCount=入れる個数（1〜255）
     CMD_RECYCLETAKE : wItemID=もらう品の種類ID（個数は 1 個）
   サーバー→クライアント（LIST の返事は CMDPARA_RECYCLELIST）。byResult=RECYCLERES_*
     OK の時 byCount=入れた・もらった個数、byLeft=今日あとでもらえる個数
     OK 以外の時も、要求の wItemID などをそのまま返す（byLeft は今日あと何個かを入れる）
   どの結果も、返したあとに CMD_CHARITEM の更新が本人に届く */
typedef struct _CMDPARA_RECYCLE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byResult;											/* 結果(RECYCLERES_*。サーバー→クライアント) */
	BYTE		byCount;											/* 個数 */
	BYTE		byLeft;												/* 今日あとでもらえる個数（サーバー→クライアント） */
	WORD		wItemID;											/* 品の種類ID */
	DWORD		dwTblID;											/* 本人のテーブルID */
} CMDPARA_RECYCLE, *PCMDPARA_RECYCLE;

/* 一覧の 1 件（箱の中の 1 種類） */
typedef struct _RECYCLEENTRY {
	WORD		wItemID;											/* 品の種類ID */
	BYTE		byCount;											/* 個数（1〜255） */
} RECYCLEENTRY, *PRECYCLEENTRY;

/* リサイクルボックスの中身（サーバー→クライアント。CMD_RECYCLELIST の返事）
   届く大きさは offsetof(CMDPARA_RECYCLELIST, aEntry) + byKind * sizeof(RECYCLEENTRY)
   byOpen=1 は、調べて箱が開いた時にサーバーから勝手に届く（クライアントは窓を開いてメニューを出す）。0 は要求への返事 */
typedef struct _CMDPARA_RECYCLELIST {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byKind;												/* 入っている種類の数（0〜RECYCLE_MAXKIND） */
	BYTE		byLeft;												/* 今日あとでもらえる個数（0〜RECYCLE_DAYLIMIT） */
	BYTE		byOpen;												/* 1=箱が開いた知らせ（要求なしで届く）・0=要求への返事 */
	DWORD		dwTblID;											/* 本人のテーブルID */
	RECYCLEENTRY aEntry[RECYCLE_MAXKIND];							/* 中身（入れた順） */
} CMDPARA_RECYCLELIST, *PCMDPARA_RECYCLELIST;
#pragma pack(pop)

/* 管理者ウィンドウのギルドの依頼の編集（CMD_ADMINQUEST の byCmdSub） */
enum {
	ADMINQUEST_LISTREQ = 0,										/* 一覧の問い合わせ（クライアント→サーバー） */
	ADMINQUEST_ITEM,											/* 一覧の 1 件（サーバー→クライアント。nNo 番目・全部で wCount 件。0 件なら wCount=0 だけ届く） */
	ADMINQUEST_SET,												/* 書き込み（クライアント→サーバー。nNo=-1 なら足す。データAPIと同じ確認を通す） */
	ADMINQUEST_RESULT,											/* 書き込みの結果（サーバー→クライアント。byResult・szMsg。うまくいった時は続けて ITEM も届く） */
};

#define MAX_ADMINQUESTMSG	256										/* 書き込みの結果の文（UTF-8） */
#define MAX_ADMINSTORYMSG	256										/* 思い出の本の書き込みの結果の文（UTF-8） */
#define MAX_ADMINFLAGGROUPMSG	256									/* フラグのグループの書き込みの結果の文（UTF-8） */

#pragma pack(push, 1)
/* 管理者ウィンドウのギルドの依頼の編集（送受信とも同じ形） */
typedef struct _CMDPARA_ADMINQUEST {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINQUEST_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=書き込んだ 0=書き込めなかった） */
	BYTE		byReserve;											/* 予備 */
	WORD		wCount;												/* 依頼の全部の件数（ITEM） */
	int			nNo;												/* 依頼の配列の番号（ITEM・SET・RESULT。SET の -1 は足す） */
	QUESTINFO	Info;												/* 依頼（ITEM・SET） */
	char		szMsg[MAX_ADMINQUESTMSG];							/* 結果の文（RESULT。うまくいかなかった理由） */
} CMDPARA_ADMINQUEST, *PCMDPARA_ADMINQUEST;
#pragma pack(pop)

/* 管理者ウィンドウのお試し個室の編集（CMD_ADMINTRIALROOM の byCmdSub） */
enum {
	ADMINTRIALROOM_LISTREQ = 0,									/* 一覧の問い合わせ（クライアント→サーバー） */
	ADMINTRIALROOM_ITEM,										/* 一覧の 1 件（サーバー→クライアント。nNo 番目・全部で wCount 件。0 件なら wCount=0 だけ届く） */
	ADMINTRIALROOM_SET,											/* 書き込み（クライアント→サーバー。nNo=-1 なら足す。削除は無く、止めるのは byState=0。データAPIと同じ確認を通す） */
	ADMINTRIALROOM_RESULT,										/* 書き込みの結果（サーバー→クライアント。byResult・szMsg。うまくいった時は続けて ITEM も届く） */
};

#define MAX_ADMINTRIALROOMMSG	256									/* お試し個室の書き込みの結果の文（UTF-8） */

#pragma pack(push, 1)
/* 管理者ウィンドウのお試し個室の編集（送受信とも同じ形） */
typedef struct _CMDPARA_ADMINTRIALROOM {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINTRIALROOM_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=書き込んだ 0=書き込めなかった） */
	BYTE		byReserve;											/* 予備 */
	WORD		wCount;												/* お試し個室の全部の件数（ITEM・RESULT） */
	int			nNo;												/* お試し個室の配列の番号（ITEM・SET・RESULT。SET の -1 は足す） */
	TRIALROOMINFO	Info;											/* お試し個室（ITEM・SET） */
	char		szMsg[MAX_ADMINTRIALROOMMSG];						/* 結果の文（RESULT。うまくいかなかった理由） */
} CMDPARA_ADMINTRIALROOM, *PCMDPARA_ADMINTRIALROOM;
#pragma pack(pop)

/* 管理者ウィンドウの思い出の本の編集（CMD_ADMINSTORY の byCmdSub） */
enum {
	ADMINSTORY_LISTREQ = 0,										/* 一覧の問い合わせ（クライアント→サーバー） */
	ADMINSTORY_ITEM,											/* 一覧の 1 件（サーバー→クライアント。nNo 番目・全部で wCount 件。0 件なら wCount=0 だけ届く） */
	ADMINSTORY_SET,												/* 書き込み（クライアント→サーバー。nNo=-1 なら足す。データAPIと同じ確認を通す） */
	ADMINSTORY_RESULT,											/* 書き込みの結果（サーバー→クライアント。byResult・szMsg。うまくいった時は続けて ITEM も届く） */
};

#pragma pack(push, 1)
/* 管理者ウィンドウの思い出の本の編集（送受信とも同じ形） */
typedef struct _CMDPARA_ADMINSTORY {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINSTORY_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=書き込んだ 0=書き込めなかった） */
	BYTE		byReserve;											/* 予備 */
	WORD		wCount;												/* シナリオの全部の件数（ITEM） */
	int			nNo;												/* シナリオの配列の番号（ITEM・SET・RESULT。SET の -1 は足す） */
	STORYINFO	Info;												/* シナリオ（ITEM・SET） */
	char		szMsg[MAX_ADMINSTORYMSG];							/* 結果の文（RESULT。うまくいかなかった理由） */
} CMDPARA_ADMINSTORY, *PCMDPARA_ADMINSTORY;
#pragma pack(pop)

/* ========================================================================= */
/* キャラのフラグと会話データ													 */
/*   フラグはキャラごとに保存する「印 1024 個（ON/OFF）」と「数値 128 個		 */
/*   （0〜255）」。サーバーだけが持ち、クライアントへは送らない。			 */
/*   会話データは NPC の台詞を "@tNNN"（NNN=会話セット番号 1〜999）にすると	 */
/*   使える。話した人のフラグとレベルで行を選び、その人にだけ台詞を出す。	 */
/*   名前表（フラグの番号→名前）と会話データはサーバーの設定データ			 */
/*   （SBODATA/SboDataFlagNameInfo.dat・SboDataTalkInfo.dat）で、			 */
/*   台詞そのものはクライアントへ送らない（選ばれた 1 行だけ CMD_TALKMSG）。	 */
/* ========================================================================= */

/* フラグの種類(FLAGNAMEINFO の byKind) */
enum {
	FLAGKIND_BIT = 0,											/* 印（ON/OFF。番号 0〜1023） */
	FLAGKIND_NUM,												/* 数値（0〜255。番号 0〜127） */
	FLAGKIND_MAX
};

/* 名前表の状態(FLAGNAMEINFO の byState) */
enum {
	FLAGNAMESTATE_NONE = 0,										/* 削除済み（枠だけ残る。同じ種類・番号を足し直す時はこの枠を使う） */
	FLAGNAMESTATE_ON,											/* 有効 */
};

/* フラグの名前表の 1 件（印か数値の 1 つに付ける名前。種類と番号は同じ組が 1 件まで） */
typedef struct _FLAGNAMEINFO {
	BYTE		byState;											/* 状態(FLAGNAMESTATE_*) */
	BYTE		byKind;												/* 種類(FLAGKIND_*) */
	WORD		wNo;												/* 番号（印は 0〜1023、数値は 0〜127） */
	char		szName[MAX_FLAGNAME];								/* 名前（管理用。プレイヤーには出ない） */
} FLAGNAMEINFO, *PFLAGNAMEINFO;

/* フラグのグループ（印・数値の番号の帯に「メイン名」を付けて、「ルシー-3」のように メイン-サブ で扱う。
   見せ方・入力・絞り込みだけの層で、中で使う番号（会話データ・依頼・NPC の見える条件・思い出の本など）は変わらない） */
#define MAX_FLAGGROUP		256										/* グループの最大件数（グループ番号 wID は 1〜255。削除済みの枠も数える） */
#define MAX_FLAGGROUPNAME	64										/* メイン名の欄のバイト数（UTF-8・終端含む。全角 20 字ほど） */

/* グループの状態(FLAGGROUPINFO の byState) */
enum {
	FLAGGROUPSTATE_NONE = 0,									/* 削除済み（枠だけ残る。番号の帯はほかのグループが使える） */
	FLAGGROUPSTATE_ON,											/* 有効 */
};

/* 1 つのグループが持てる番号の帯の本数（サブ番号は帯の順に続けて数える。後から番号が飛んだ場所に「続きの帯」を足せる） */
#define MAX_FLAGGROUPBAND	16
#define FLAGGROUPBAND_NONE	0xFFFF									/* 使わない帯（awFrom に入れる） */

/* フラグのグループの 1 件（同じ種類で番号の帯が重なる有効なグループは作れない。同じグループの帯同士も重ねられない） */
typedef struct _FLAGGROUPINFO {
	WORD		wID;												/* グループ番号（1〜255。足す時に自動で振られ、変わらない） */
	BYTE		byState;											/* 状態(FLAGGROUPSTATE_*) */
	BYTE		byKind;												/* 種類(FLAGKIND_*。印か数値か) */
	char		szName[MAX_FLAGGROUPNAME];							/* メイン名（例：「ルシー」。管理用。プレイヤーには出ない） */
	WORD		awFrom[MAX_FLAGGROUPBAND];							/* 番号の帯の先頭（その番号も含む。使わない帯は FLAGGROUPBAND_NONE。帯 1 は必須） */
	WORD		awTo[MAX_FLAGGROUPBAND];							/* 番号の帯の最後（その番号も含む） */
	WORD		wSort;												/* 並び順（一覧で小さい順。同じなら番号順） */
} FLAGGROUPINFO, *PFLAGGROUPINFO;

/* 帯をすべて空にする（memset 0 のあとに呼ぶ） */
inline void FlagGroupClearBands(FLAGGROUPINFO *p)
{
	for (int i = 0; i < MAX_FLAGGROUPBAND; i ++) {
		p->awFrom[i] = FLAGGROUPBAND_NONE;
		p->awTo[i] = 0;
	}
}

/* 帯 nBand（0 始まり）を使っているか */
inline BOOL FlagGroupBandUsed(const FLAGGROUPINFO *p, int nBand)
{
	return (nBand >= 0) && (nBand < MAX_FLAGGROUPBAND) && (p->awFrom[nBand] != FLAGGROUPBAND_NONE);
}

/* 使っている帯の本数（先頭から詰めて使う前提だが、空の帯が間にあっても飛ばして数える） */
inline int FlagGroupBandCount(const FLAGGROUPINFO *p)
{
	int n = 0;
	for (int i = 0; i < MAX_FLAGGROUPBAND; i ++) {
		if (FlagGroupBandUsed(p, i)) {
			n ++;
		}
	}
	return n;
}

/* 有効なグループの帯に、その種類の番号 wNo が入るか */
inline BOOL FlagGroupHas(const FLAGGROUPINFO *p, BYTE byKind, WORD wNo)
{
	if ((p->byState != FLAGGROUPSTATE_ON) || (p->byKind != byKind)) {
		return FALSE;
	}
	for (int i = 0; i < MAX_FLAGGROUPBAND; i ++) {
		if (FlagGroupBandUsed(p, i) && (wNo >= p->awFrom[i]) && (wNo <= p->awTo[i])) {
			return TRUE;
		}
	}
	return FALSE;
}

/* グループの中での番号（サブ。1 始まり。帯の順に続けて数える）。FlagGroupHas が真の時に使う。入らなければ 0 */
inline int FlagGroupSub(const FLAGGROUPINFO *p, WORD wNo)
{
	int nBase = 0;
	for (int i = 0; i < MAX_FLAGGROUPBAND; i ++) {
		if (!FlagGroupBandUsed(p, i)) {
			continue;
		}
		if ((wNo >= p->awFrom[i]) && (wNo <= p->awTo[i])) {
			return nBase + (int)wNo - (int)p->awFrom[i] + 1;
		}
		nBase += (int)p->awTo[i] - (int)p->awFrom[i] + 1;
	}
	return 0;
}

/* グループのサブの総数（すべての帯の番号の数の合計） */
inline int FlagGroupSubCount(const FLAGGROUPINFO *p)
{
	int nCount = 0;
	for (int i = 0; i < MAX_FLAGGROUPBAND; i ++) {
		if (FlagGroupBandUsed(p, i)) {
			nCount += (int)p->awTo[i] - (int)p->awFrom[i] + 1;
		}
	}
	return nCount;
}

/* サブ nSub（1 始まり）にあたる番号。範囲外なら FALSE */
inline BOOL FlagGroupNoOfSub(const FLAGGROUPINFO *p, int nSub, WORD &wNo)
{
	if (nSub < 1) {
		return FALSE;
	}
	for (int i = 0; i < MAX_FLAGGROUPBAND; i ++) {
		if (!FlagGroupBandUsed(p, i)) {
			continue;
		}
		int nLen = (int)p->awTo[i] - (int)p->awFrom[i] + 1;
		if (nSub <= nLen) {
			wNo = (WORD)(p->awFrom[i] + nSub - 1);
			return TRUE;
		}
		nSub -= nLen;
	}
	return FALSE;
}

/* 帯の書き方の文字列（例「100-139, 300-319, 500-509」）を読む（管理者ウィンドウの入力・テスト用）
 * ・帯の区切りは「,」「、」、範囲は「-」「〜」「~」。空白は無視。数字 1 つだけ（「120」）なら 120〜120
 * ・全角の数字・記号は半角に直して読む（文字は UTF-8）
 * ・pawFrom・pawTo は MAX_FLAGGROUPBAND 個ぶん。読めたら TRUE で nCount に本数（1〜MAX_FLAGGROUPBAND）を入れる
 * ・番号は 0〜nMaxNo-1、先頭 <= 最後、帯同士が重ならないことまで確かめる。だめなら FALSE で pszErr に理由 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
inline BOOL FlagGroupParseBands(const char *pszText, int nMaxNo, WORD *pawFrom, WORD *pawTo, int &nCount, char *pszErr, int nErrSize)
{
	char szNorm[512];
	int nLen = 0, nPos = 0;
	const unsigned char *p = (const unsigned char *)pszText;

	nCount = 0;
	pszErr[0] = 0;
	/* 全角を半角に直し、空白を除く */
	for (int i = 0; p[i]; i ++) {
		char c = 0;
		if (p[i] == ' ' || p[i] == '\t' || p[i] == '\r' || p[i] == '\n') {
			continue;
		} else if ((p[i] >= '0' && p[i] <= '9') || p[i] == ',' || p[i] == '-') {
			c = (char)p[i];
		} else if (p[i] == '~') {
			c = '-';
		} else if ((p[i] & 0xF0) == 0xE0 && (p[i + 1] & 0xC0) == 0x80 && (p[i + 2] & 0xC0) == 0x80) {		/* 全角（UTF-8 の 3 バイト） */
			unsigned int u = ((p[i] & 0x0F) << 12) | ((p[i + 1] & 0x3F) << 6) | (p[i + 2] & 0x3F);
			i += 2;
			if (u == 0x3000) {													/* 全角空白 */
				continue;
			} else if (u >= 0xFF10 && u <= 0xFF19) {							/* ０〜９ */
				c = (char)('0' + (u - 0xFF10));
			} else if (u == 0x3001 || u == 0xFF0C) {							/* 、 ， */
				c = ',';
			} else if (u == 0x301C || u == 0xFF5E || u == 0xFF0D || u == 0x2212 || u == 0x30FC) {	/* 〜 ～ － − ー */
				c = '-';
			} else {
				snprintf (pszErr, nErrSize, "読めない文字があります。数字・「-」（または「〜」）・「,」（または「、」）だけで入れてください。\n例：100-139, 300-319");
				return FALSE;
			}
		} else {
			snprintf (pszErr, nErrSize, "読めない文字があります。数字・「-」（または「〜」）・「,」（または「、」）だけで入れてください。\n例：100-139, 300-319");
			return FALSE;
		}
		if (nLen >= (int)sizeof (szNorm) - 1) {
			snprintf (pszErr, nErrSize, "入力が長すぎます。");
			return FALSE;
		}
		szNorm[nLen ++] = c;
	}
	szNorm[nLen] = 0;
	if (nLen == 0) {
		snprintf (pszErr, nErrSize, "番号の帯を入れてください。\n例：100-139, 300-319");
		return FALSE;
	}
	/* 「,」で分けて 1 本ずつ読む */
	while (nPos <= nLen) {
		char szPart[512], szOrig[512];
		int nEnd = nPos, nDash = -1;
		unsigned long ulFrom, ulTo;

		while (szNorm[nEnd] && szNorm[nEnd] != ',') {
			nEnd ++;
		}
		memcpy (szPart, szNorm + nPos, nEnd - nPos);
		szPart[nEnd - nPos] = 0;
		nPos = nEnd + 1;
		if (szPart[0] == 0) {
			snprintf (pszErr, nErrSize, "「,」の前後に番号がありません。\n例：100-139, 300-319");
			return FALSE;
		}
		strcpy (szOrig, szPart);
		for (int i = 0; szPart[i]; i ++) {
			if (szPart[i] == '-') {
				if (nDash >= 0) {
					nDash = -2;
					break;
				}
				nDash = i;
			}
		}
		if (nDash == -2 || nDash == 0 || (nDash > 0 && szPart[nDash + 1] == 0)) {
			snprintf (pszErr, nErrSize, "「%s」は帯として読めません。「100-139」のように先頭と最後を「-」でつなぐか、数字 1 つで入れてください。", szOrig);
			return FALSE;
		}
		if (nDash > 0) {
			szPart[nDash] = 0;
		}
		if (strlen (szPart) > 5 || (nDash > 0 && strlen (szPart + nDash + 1) > 5)) {
			snprintf (pszErr, nErrSize, "「%s」の番号が大きすぎます。番号は 0〜%d で入れてください。", szOrig, nMaxNo - 1);
			return FALSE;
		}
		ulFrom = strtoul (szPart, NULL, 10);
		ulTo = (nDash > 0) ? strtoul (szPart + nDash + 1, NULL, 10) : ulFrom;
		if (nCount >= MAX_FLAGGROUPBAND) {
			snprintf (pszErr, nErrSize, "帯は %d 本までです。", MAX_FLAGGROUPBAND);
			return FALSE;
		}
		if (ulFrom >= (unsigned long)nMaxNo || ulTo >= (unsigned long)nMaxNo) {
			snprintf (pszErr, nErrSize, "「%s」の番号は 0〜%d の範囲で入れてください。", szOrig, nMaxNo - 1);
			return FALSE;
		}
		if (ulFrom > ulTo) {
			snprintf (pszErr, nErrSize, "「%s」は、先頭 <= 最後 になるように入れてください。", szOrig);
			return FALSE;
		}
		for (int i = 0; i < nCount; i ++) {
			if ((unsigned long)pawFrom[i] <= ulTo && ulFrom <= (unsigned long)pawTo[i]) {
				snprintf (pszErr, nErrSize, "帯が重なっています。（%u〜%u と %lu〜%lu）", (unsigned)pawFrom[i], (unsigned)pawTo[i], ulFrom, ulTo);
				return FALSE;
			}
		}
		pawFrom[nCount] = (WORD)ulFrom;
		pawTo[nCount] = (WORD)ulTo;
		nCount ++;
	}
	return TRUE;
}

/* 数値の条件の比べ方(TALKLINEINFO の abyCondCmp) */
enum {
	TALKCMP_GE = 0,												/* 以上 */
	TALKCMP_EQ,													/* ちょうど */
	TALKCMP_LE,													/* 以下 */
	TALKCMP_MAX
};

/* 数値の動き(TALKLINEINFO の abyActOp・QUESTINFO の byDoneNumOp) */
enum {
	TALKNUMOP_SET = 0,											/* ○にする */
	TALKNUMOP_ADD,												/* ○足す（255 で止まる） */
	TALKNUMOP_MAX
};

/* 会話セットの 1 行（条件に合う行の中から、順位が一番小さい行を話す） */
typedef struct _TALKLINEINFO {
	BYTE		byRank;												/* 順位（小さいほど先に見る。同じ順位が複数ならくじで 1 行） */
	BYTE		byLvMin;											/* レベル下限（0=気にしない） */
	BYTE		byLvMax;											/* レベル上限（0=気にしない） */
	WORD		awNeed[MAX_TALKNEED];								/* 立っている必要のある印（FLAG_NOBIT=無し） */
	WORD		awNot[MAX_TALKNEED];								/* 立っていてはいけない印（FLAG_NOBIT=無し） */
	BYTE		abyCondNo[MAX_TALKCOND];							/* 数値の条件の数値番号（FLAG_NONUM=無し） */
	BYTE		abyCondCmp[MAX_TALKCOND];							/* 比べ方(TALKCMP_*) */
	BYTE		abyCondVal[MAX_TALKCOND];							/* 比べる値 */
	char		szSpeech[MAX_TALKMSG];								/* 台詞（NPC の台詞と同じ書き方。@0 でページ送りなど） */
	WORD		awSetOn[MAX_TALKSET];								/* 話した後に立てる印（FLAG_NOBIT=無し） */
	WORD		awSetOff[MAX_TALKSET];								/* 話した後に消す印（FLAG_NOBIT=無し） */
	BYTE		abyActNo[MAX_TALKACT];								/* 話した後に動かす数値の番号（FLAG_NONUM=無し） */
	BYTE		abyActOp[MAX_TALKACT];								/* 動かし方(TALKNUMOP_*) */
	BYTE		abyActVal[MAX_TALKACT];								/* 動かす値 */
	WORD		wGiveItem;											/* 話した後に渡すアイテム（0=渡さない。毎回渡す。一度きりにしたい時は印で組む） */
	WORD		wQuestID;											/* 受けている依頼の条件（0=条件なし。0 以外ならその依頼を今受けている人だけ） */
	BYTE		byQuestStepMin;										/* 依頼の段の下限（wQuestID が 0 以外の時） */
	BYTE		byQuestStepMax;										/* 依頼の段の上限（255=どの段でも） */
	WORD		wNeedItem;											/* 持っている物の条件（0=条件なし。0 以外なら、そのアイテムを手持ちか大事な物の欄に 1 つ以上持っている人だけ。預かり所は見ない） */
	WORD		wTakeItem;											/* 話した後に取り上げるアイテム（0=取り上げない。手持ち→大事な物の欄の順に 1 つ。装備中は取らない。持っていなければ印・数値・渡すは動かさない） */
	BYTE		byAsk;												/* 0=今まで通り 1=台詞のあと「はい・いいえ」で聞く（はいの時だけ印・数値・渡す・取り上げるを反映。いいえは何も動かさず szNoMsg を言う） */
	char		szNoMsg[MAX_TALKNOMSG];								/* 「いいえ」の時の返事（byAsk=1 の時だけ。空なら TALK_NOMSG_DEFAULT） */
	DWORD		dwGiveGold;											/* 話した後に渡すお金（0=渡さない。所持金の上限 999999 で止まる。印・数値を動かす時＝取り上げる→渡すが通った時だけ渡す） */
	DWORD		dwGiveExp;											/* 話した後に渡す経験値（0=渡さない。レベルアップ処理を通す。最高レベルなら増えない。dwGiveGold と同じ時に渡す） */
	WORD		wScene;												/* 話し終えた後に、本人の画面だけで流す寸劇の番号（SCENEINFO の wID。0=なし。印・品の受け渡しが通った時だけ。古いファイルには無く、0 で読める） */
} TALKLINEINFO, *PTALKLINEINFO;

/* 会話セットの状態(TALKINFO の byState) */
enum {
	TALKSTATE_NONE = 0,											/* 削除済み（枠だけ残る。同じ番号を足し直す時はこの枠を使う。話しかけても何も言わない） */
	TALKSTATE_ON,												/* 有効 */
};

/* 会話セット（サーバーだけが持つ） */
typedef struct _TALKINFO {
	BYTE		byState;											/* 状態(TALKSTATE_*) */
	WORD		wID;												/* 会話セット番号（1〜999。NPC の台詞 "@tNNN" の NNN。ほかのセットと重ならない） */
	BYTE		byLineCount;										/* 使っている行の数（0〜16。先頭からこの数だけ使う） */
	char		szName[MAX_TALKNAME];								/* 名前（管理用のメモ） */
	TALKLINEINFO	aLine[MAX_TALKLINE];							/* 行 */
} TALKINFO, *PTALKINFO;

/* ------------------------------------------------------------------------- */
/* 寸劇（画面だけの演出）													 */
/*   物語の演出（扉が開いたら 4 人が部屋へ歩いて入る、など）を、その人の画面の中だけで見せる。*/
/*   NPC の本当の位置はサーバーに 1 つしか無く、NPC を歩かせると見えている全員の画面で動いてしまうので、*/
/*   寸劇は役者（クライアントだけのキャラ）を本人の画面の中だけで動かす。	 */
/*   寸劇のデータはサーバーだけが持つ（SBODATA/SboDataSceneInfo.dat）。会話の行（TALKLINEINFO の wScene）が */
/*   使われた時、台詞（CMD_TALKMSG）の後に、本人にだけ中身を CMD_SCENE で送る。 */
/* ------------------------------------------------------------------------- */

/* 寸劇の手順の種類(SCENESTEP の byOp) */
enum {
	SCENEOP_APPEAR = 0,											/* 役者を (wX,wY) に向き byDir で出す（同じ npcId の本物の NPC は、寸劇の間その人の画面で隠れる） */
	SCENEOP_WALK,												/* (wX,wY) まで歩く（縦→横の単純な経路。マス単位・普通の歩きの速さ。当たり判定は見ない） */
	SCENEOP_FACE,												/* 向き byDir を変える */
	SCENEOP_WAIT,												/* wWait ミリ秒待つ（全体。役者は見ない） */
	SCENEOP_BALLOON,											/* 吹き出し wBalloon（ゲーム内の吹き出し番号 1〜99）を出す */
	SCENEOP_VANISH,												/* 役者を消す */
	SCENEOP_EFFECT,												/* (wX,wY) を中心に、広さ byDir（0=1 マス 1=3×3 2=5×5 3=7×7）の各マスへエフェクト wBalloon（特技の byTargetEfectID と同じ番号 1〜255）を出す。役者は見ない（全体）。wWait>0 なら、その間くり返す。byNoWait=0 なら消えるまで次へ進まない */
	SCENEOP_MAX
};

/* 寸劇の状態(SCENEINFO の byState) */
enum {
	SCENESTATE_NONE = 0,										/* 使わない（会話の行から参照されても再生しない。枠だけ残る） */
	SCENESTATE_ON,												/* 使う */
};

/* 寸劇の役者 */
typedef struct _SCENEACTOR {
	DWORD		dwNpcID;											/* 見た目と名前を借りる NPC の npcId（0=借りない。サーバーが送る時に、その NPC の絵・名前を役者に写す。同じ NPC が見えていれば寸劇の間は隠す） */
	WORD		wGrpMain;											/* 絵の種類(CHARGRP_MAIN_*。dwNpcID が 0 か見つからない時に使う) */
	WORD		wGrpID;												/* 絵の ID（同上） */
	WORD		wGrpSub;											/* 絵の種類（サブ。同上） */
	char		szName[MAX_CHARNAMEBUF];							/* 名前（同上。空なら名前は出ない） */
} SCENEACTOR, *PSCENEACTOR;

/* 寸劇の手順（基本は順番に実行。byNoWait=1 なら、この手順が終わるのを待たずに次の手順を始める） */
typedef struct _SCENESTEP {
	BYTE		byActor;											/* 役者の番号（0〜MAX_SCENEACTOR-1。SCENE_ACTOR_ALL=全体） */
	BYTE		byOp;												/* 種類(SCENEOP_*) */
	BYTE		byDir;												/* 向き（0=上 1=下 2=左 3=右。appear・face）。effect では広さ（0〜3） */
	BYTE		byNoWait;											/* 1=終わるのを待たずに次の手順を始める（歩く手順で、何人かを同時に歩かせる時） */
	WORD		wX;													/* X（appear・walk） */
	WORD		wY;													/* Y（appear・walk） */
	WORD		wWait;												/* 待つ時間（ミリ秒。wait。SCENE_WAIT_MAX まで）。effect ではくり返す時間（0=1 回だけ） */
	WORD		wBalloon;											/* 吹き出しの番号（balloon。1〜MAX_COMEFC）。effect ではエフェクトの番号（1〜255） */
} SCENESTEP, *PSCENESTEP;

/* 寸劇（サーバーだけが持つ） */
typedef struct _SCENEINFO {
	BYTE		byState;											/* 状態(SCENESTATE_*) */
	WORD		wID;												/* 寸劇の番号（1〜999。会話の行の wScene が指す。ほかの寸劇と重ならない） */
	char		szName[MAX_SCENENAME];								/* 名前（管理用のメモ） */
	BYTE		byActorCount;										/* 使っている役者の数（0〜MAX_SCENEACTOR） */
	BYTE		byStepCount;										/* 使っている手順の数（0〜MAX_SCENESTEP） */
	SCENEACTOR	aActor[MAX_SCENEACTOR];								/* 役者 */
	SCENESTEP	aStep[MAX_SCENESTEP];								/* 手順 */
} SCENEINFO, *PSCENEINFO;

/* 管理者ウィンドウのフラグの名前表の編集（CMD_ADMINFLAGNAME の byCmdSub） */
enum {
	ADMINFLAGNAME_LISTREQ = 0,									/* 一覧の問い合わせ（クライアント→サーバー） */
	ADMINFLAGNAME_ITEM,											/* 一覧の続き（サーバー→クライアント。nNo 番目から byCount 件。wCount=全部の件数。0 件なら wCount=0 だけ届く） */
	ADMINFLAGNAME_SET,											/* 書き込み（クライアント→サーバー。nNo=-1 なら足す。削除は byState=0。aInfo[0] を使う） */
	ADMINFLAGNAME_RESULT,										/* 書き込みの結果（サーバー→クライアント。byResult・szMsg。うまくいった時は続けて ITEM も届く） */
};

#define MAX_ADMINFLAGNAMEBATCH	16									/* ADMINFLAGNAME_ITEM 1 つに入れる件数 */

#pragma pack(push, 1)
/* 管理者ウィンドウのフラグの名前表の編集（送受信とも同じ形） */
typedef struct _CMDPARA_ADMINFLAGNAME {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINFLAGNAME_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=書き込んだ 0=書き込めなかった） */
	BYTE		byCount;											/* aInfo に入っている件数（ITEM） */
	WORD		wCount;												/* 名前表の全部の件数（ITEM・RESULT） */
	int			nNo;												/* 名前表の配列の番号（ITEM は先頭。SET・RESULT。SET の -1 は足す） */
	FLAGNAMEINFO	aInfo[MAX_ADMINFLAGNAMEBATCH];					/* 名前表（ITEM・SET） */
	char		szMsg[MAX_ADMINQUESTMSG];							/* 結果の文（RESULT。うまくいかなかった理由） */
} CMDPARA_ADMINFLAGNAME, *PCMDPARA_ADMINFLAGNAME;

/* 管理者ウィンドウのフラグのグループの編集（CMD_ADMINFLAGGROUP の byCmdSub） */
enum {
	ADMINFLAGGROUP_LISTREQ = 0,									/* 一覧の問い合わせ（クライアント→サーバー） */
	ADMINFLAGGROUP_ITEM,										/* 一覧の 1 件（サーバー→クライアント。nNo 番目・全部で wCount 件。0 件なら wCount=0 だけ届く） */
	ADMINFLAGGROUP_SET,											/* 書き込み（クライアント→サーバー。nNo=-1 なら足す。削除は byState=0。データAPIと同じ確認を通す） */
	ADMINFLAGGROUP_RESULT,										/* 書き込みの結果（サーバー→クライアント。byResult・szMsg。うまくいった時は続けて ITEM も届く） */
};

/* 管理者ウィンドウのフラグのグループの編集（送受信とも同じ形） */
typedef struct _CMDPARA_ADMINFLAGGROUP {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINFLAGGROUP_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=書き込んだ 0=書き込めなかった） */
	BYTE		byReserve;											/* 予備 */
	WORD		wCount;												/* グループの全部の件数（ITEM・RESULT） */
	int			nNo;												/* グループの配列の番号（ITEM・SET・RESULT。SET の -1 は足す） */
	FLAGGROUPINFO	Info;											/* グループ（ITEM・SET） */
	char		szMsg[MAX_ADMINFLAGGROUPMSG];						/* 結果の文（RESULT。うまくいかなかった理由） */
} CMDPARA_ADMINFLAGGROUP, *PCMDPARA_ADMINFLAGGROUP;

/* 管理者ウィンドウの会話データの編集（CMD_ADMINTALK の byCmdSub） */
enum {
	ADMINTALK_LISTREQ = 0,										/* 一覧の問い合わせ（クライアント→サーバー） */
	ADMINTALK_ITEM,												/* 一覧の 1 件（サーバー→クライアント。nNo 番目・全部で wCount 件。0 件なら wCount=0 だけ届く） */
	ADMINTALK_SET,												/* 書き込み（クライアント→サーバー。nNo=-1 なら足す。削除は byState=0。データAPIと同じ確認を通す） */
	ADMINTALK_RESULT,											/* 書き込みの結果（サーバー→クライアント。byResult・szMsg。うまくいった時は続けて ITEM も届く） */
	ADMINTALK_MAP,												/* マップの名前（サーバー→クライアント。CMDPARA_ADMINTALKUSE。LISTREQ への返事の先頭にマップの数だけ届く） */
	ADMINTALK_USE,												/* 使用先（サーバー→クライアント。CMDPARA_ADMINTALKUSE。"@t番号" の台詞を持つ NPC 1 体ごとに、MAP の後・ITEM の前に届く） */
};

/* 管理者ウィンドウの会話データの編集（送受信とも同じ形） */
typedef struct _CMDPARA_ADMINTALK {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINTALK_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=書き込んだ 0=書き込めなかった） */
	BYTE		byReserve;											/* 予備 */
	WORD		wCount;												/* 会話セットの全部の件数（ITEM・RESULT） */
	int			nNo;												/* 会話セットの配列の番号（ITEM・SET・RESULT。SET の -1 は足す） */
	TALKINFO	Info;												/* 会話セット（ITEM・SET） */
	char		szMsg[MAX_ADMINQUESTMSG];							/* 結果の文（RESULT。うまくいかなかった理由） */
} CMDPARA_ADMINTALK, *PCMDPARA_ADMINTALK;

/* 管理者ウィンドウの会話セット一覧に出す、マップの名前・会話セットの使用先（サーバー→クライアントだけ。ADMINTALK_MAP・ADMINTALK_USE）。
   会話セットは全マップ分が 1 つの一覧に並ぶので、どのマップの NPC が使っているかを一緒に知らせる */
typedef struct _CMDPARA_ADMINTALKUSE {
	BYTE		byCmd;												/* コマンドID(CMD_ADMINTALK) */
	BYTE		byCmdSub;											/* サブコマンド(ADMINTALK_MAP か ADMINTALK_USE) */
	WORD		wTalkNo;											/* 会話セット番号（USE。NPC の台詞の "@t" の後ろの数字） */
	DWORD		dwMapID;											/* マップID（MAP・USE） */
	DWORD		dwNpcID;											/* NPC番号（USE。CHARINFO の dwNpcID。0 は未設定） */
	char		szName[MAX_CHARNAMEBUF];							/* 名前（MAP: マップの名前 / USE: NPC の名前。UTF-8） */
} CMDPARA_ADMINTALKUSE, *PCMDPARA_ADMINTALKUSE;

/* 管理者ウィンドウのキャラのフラグ（CMD_ADMINCHARFLAG の byCmdSub） */
enum {
	ADMINCHARFLAG_GET = 0,										/* 取得（クライアント→サーバー。dwTblID のキャラの印と数値を全部返す） */
	ADMINCHARFLAG_INFO,											/* 取得の結果（サーバー→クライアント。dwTblID・abyFlag・abyFlagNum） */
	ADMINCHARFLAG_SET,											/* 変更（クライアント→サーバー。byKind が印なら wNo の印を wValue(0/1) に、数値なら wNo の数値を wValue(0〜255) に。結果は INFO と RESULT） */
	ADMINCHARFLAG_RESULT,										/* 変更の結果（サーバー→クライアント。byResult・szMsg） */
	ADMINCHARFLAG_SETQUEST,										/* 依頼の段・依頼内の旗の変更（クライアント→サーバー。wNo=0 なら依頼の段を wValue(0〜MAX_QUESTSTEP-1) に、wNo=1〜16 なら依頼内の旗 wNo を wValue(0/1) に。依頼を受けていなければ断る。結果は RESULT と INFO） */
};

/* 管理者ウィンドウのキャラのフラグの取得・変更（送受信とも同じ形） */
typedef struct _CMDPARA_ADMINCHARFLAG {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINCHARFLAG_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=変えた 0=変えられなかった） */
	BYTE		byKind;												/* 種類(FLAGKIND_*。SET) */
	DWORD		dwTblID;											/* 相手のキャラのテーブルID */
	WORD		wNo;												/* 番号（SET） */
	WORD		wValue;												/* 値（SET） */
	BYTE		abyFlag[MAX_FLAGBITBYTE];							/* 印（INFO） */
	BYTE		abyFlagNum[MAX_FLAGNUM];							/* 数値（INFO） */
	WORD		wQuestID;											/* 受けている依頼の番号（INFO。0=受けていない） */
	BYTE		byQuestStep;										/* 依頼の段（INFO） */
	WORD		wQuestFlg;											/* 依頼内の旗（INFO。ビット0=旗1〜ビット15=旗16） */
	char		szMsg[MAX_ADMINQUESTMSG];							/* 結果の文（RESULT。うまくいかなかった理由） */
} CMDPARA_ADMINCHARFLAG, *PCMDPARA_ADMINCHARFLAG;

/* 管理者ウィンドウのキャラの開けた宝箱の記録（CMD_ADMINCHEST の byCmdSub）。印（フラグ）とは別の記録（abyChestOpened） */
enum {
	ADMINCHEST_GET = 0,											/* 取得（クライアント→サーバー。全宝箱の一覧 ROWS を何回かに分けて返し、続けて dwTblID のキャラの記録 INFO を返す） */
	ADMINCHEST_ROWS,											/* 全宝箱の一覧の一部（サーバー→クライアント。wTotal 件のうち wStart 番目から byRows 件。宝箱番号の順。消した宝箱は含まない） */
	ADMINCHEST_INFO,											/* 記録（サーバー→クライアント。dwTblID・abyOpened） */
	ADMINCHEST_SET,												/* 変更（クライアント→サーバー。wNo の宝箱を wValue(1=開けた 0=開けていない) に。結果は RESULT と INFO） */
	ADMINCHEST_CLEAR,											/* 全部「開けていない」に戻す（クライアント→サーバー。結果は RESULT と INFO） */
	ADMINCHEST_RESULT,											/* 変更の結果（サーバー→クライアント。byResult・szMsg） */
};
#define ADMINCHEST_ROWMAX	8										/* 一覧 1 回に載せる宝箱の数 */
#define MAX_ADMINCHESTMAP	32										/* 一覧のマップ名のバイト数（UTF-8・終端含む。長ければ切る） */
typedef struct _ADMINCHESTROW {
	WORD		wChestNo;											/* 宝箱の番号（0〜2047） */
	WORD		wMapNo;												/* マップの番号 */
	WORD		wX;													/* X */
	WORD		wY;													/* Y */
	WORD		wGiveItem;											/* 渡す品（0=無し） */
	char		szMap[MAX_ADMINCHESTMAP];							/* マップ名（無ければ空） */
	char		szItem[MAX_ITEMNAME];								/* 品名（無ければ空） */
	char		szMemo[MAX_MAPSWAPMEMO];							/* 管理用のメモ */
} ADMINCHESTROW, *PADMINCHESTROW;

/* 管理者ウィンドウのキャラの開けた宝箱の記録（送受信とも同じ形） */
typedef struct _CMDPARA_ADMINCHEST {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINCHEST_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=変えた 0=変えられなかった） */
	BYTE		byRows;												/* aRow に入っている件数（ROWS） */
	DWORD		dwTblID;											/* 相手のキャラのテーブルID */
	WORD		wNo;												/* 宝箱の番号（SET） */
	WORD		wValue;												/* 値（SET） */
	WORD		wTotal;												/* 全宝箱の件数（ROWS） */
	WORD		wStart;												/* aRow の先頭が何番目か（ROWS） */
	BYTE		abyOpened[MAX_CHESTBYTE];							/* 開けた宝箱の記録（INFO） */
	ADMINCHESTROW	aRow[ADMINCHEST_ROWMAX];						/* 宝箱の行（ROWS） */
	char		szMsg[MAX_ADMINQUESTMSG];							/* 結果の文（RESULT。うまくいかなかった理由） */
} CMDPARA_ADMINCHEST, *PCMDPARA_ADMINCHEST;

/* 管理者ウィンドウの「印で変わるマス・宝箱」（CMD_ADMINSWAP の byCmdSub）。いまいるマップの差し替え表（MAPINFO の aSwap）を見て、1 行ずつ足す・直す・消す。
   確かめ（範囲・重なり）と番号の自動の振り方は、データ API（map の swaps）と同じ関数（SboSvrMapSwapEdit.cpp）を通る */
enum {
	ADMINSWAP_GET = 0,											/* 取得（クライアント→サーバー。送ってきた人のいるマップの表を INFO で返す） */
	ADMINSWAP_INFO,												/* 表（サーバー→クライアント。dwMapID のマップの byCount 行・次に使える番号の目安） */
	ADMINSWAP_ADD,												/* 1 行足す（クライアント→サーバー。Row。結果は RESULT と INFO） */
	ADMINSWAP_SET,												/* wIndex の行を Row に直す（クライアント→サーバー。結果は RESULT と INFO） */
	ADMINSWAP_DEL,												/* wIndex の行を消す（クライアント→サーバー。結果は RESULT と INFO） */
	ADMINSWAP_RESTORE,											/* 表を丸ごと aRow の byCount 行に置き換える（「元に戻す」用。管理者の画面からは送らない） */
	ADMINSWAP_RESULT,											/* 変更の結果（サーバー→クライアント。byResult・szMsg） */
};
/* 行のうち「指定した欄」（ADMINSWAPROW の byHas）。種類に合わない欄を指定すると断る。指定しない番号はサーバーが自動で振る */
#define ADMINSWAPHAS_FLAG		(0x01)							/* wFlag（印の番号。印の行） */
#define ADMINSWAPHAS_CMP		(0x02)							/* byCmp（印の行） */
#define ADMINSWAPHAS_NO			(0x04)							/* wNo（宝箱の番号・リサイクル箱の番号。種類で決まる） */
#define ADMINSWAPHAS_GIVEITEM	(0x08)							/* wGiveItem（宝箱の行） */
#define ADMINSWAPHAS_MSG		(0x10)							/* szMsg（宝箱の行） */
#define ADMINSWAPHAS_MEMO		(0x20)							/* szMemo（宝箱・リサイクル箱の行） */
#define ADMINSWAPHAS_NEED		(0x40)							/* wNeedFlag（宝箱の行。開けるのに要る印。FLAG_NOBIT=条件なし） */
#define ADMINSWAPHAS_LOCKMSG	(0x80)							/* szLockMsg（宝箱の行。開けられない時の文） */
typedef struct _ADMINSWAPROW {
	BYTE		byKind;												/* MAPSWAPKIND_* */
	BYTE		byHas;												/* 指定した欄（ADMINSWAPHAS_* の組み合わせ。INFO では、その種類で使う欄が入る） */
	BYTE		byCmp;												/* MAPSWAPCMP_*（印の行） */
	BYTE		byDummy;											/* 予備 */
	WORD		wX;													/* X */
	WORD		wY;													/* Y */
	WORD		wParts;												/* 差し替え後のパーツ番号 */
	WORD		wFlag;												/* 印の番号（印の行） */
	WORD		wGiveItem;											/* 渡す品（宝箱の行。0=無し） */
	WORD		wNo;												/* 宝箱の番号（宝箱の行）・リサイクル箱の番号（リサイクル箱の行） */
	char		szMsg[MAX_MAPSWAPMSG];								/* 調べた時の文（宝箱の行） */
	char		szMemo[MAX_MAPSWAPMEMO];							/* 管理用のメモ（宝箱・リサイクル箱の行） */
	WORD		wNeedFlag;											/* 開けるのに要る印（宝箱の行。FLAG_NOBIT=条件なし。管理者ウィンドウには入力欄が無く、サーバーが保持する） */
	char		szLockMsg[MAX_MAPSWAPMSG];							/* 開けられない時の文（宝箱の行） */
} ADMINSWAPROW, *PADMINSWAPROW;

/* 管理者ウィンドウの「印で変わるマス・宝箱」（送受信とも同じ形） */
typedef struct _CMDPARA_ADMINSWAP {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(ADMINSWAP_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=変えた 0=変えられなかった） */
	BYTE		byCount;											/* aRow の行数（INFO・RESTORE） */
	DWORD		dwMapID;											/* マップID（INFO・ADD・SET・DEL・RESTORE。画面を開いたマップから移っていたら ADD・SET・DEL は断る） */
	WORD		wIndex;												/* 行の番号（SET・DEL。0 から） */
	WORD		wNextChest;											/* 次に自動で振る宝箱の番号（INFO。全マップ通し。MAX_CHESTNO 以上なら使い切り） */
	WORD		wNextBox;											/* 次に自動で振るリサイクル箱の番号（INFO。全マップ通し。MAX_RECYCLEBOX を超えれば使い切り） */
	ADMINSWAPROW	Row;											/* 足す・直す 1 行（ADD・SET） */
	ADMINSWAPROW	aRow[MAX_MAPSWAP];								/* 表（INFO・RESTORE） */
	char		szMsg[MAX_ADMINQUESTMSG];							/* 結果の文（RESULT。うまくいかなかった理由） */
} CMDPARA_ADMINSWAP, *PCMDPARA_ADMINSWAP;

/* 会話データで選ばれた台詞（サーバー→本人だけ。この後ろに wSize バイトの台詞（UTF-8・終端の 0 を含む）が続く。
   通信の可変長の文字列（CMDPARA_SPEECH など）と同じ並べ方
   NPC の台詞と同じ書き方（@0 でページ送りなど）で、普通の町の人と同じ会話の窓に出す） */
typedef struct _CMDPARA_TALKMSG {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwTblID;											/* 話しかけた相手（NPC）のテーブルID */
	WORD		wSize;												/* 台詞のバイト数（終端の 0 を含む） */
} CMDPARA_TALKMSG, *PCMDPARA_TALKMSG;

/* 寸劇（サーバー→本人だけ。CMD_SCENE）。この後ろに SCENEACTORSEND が byActorCount 個、続けて SCENESTEP が byStepCount 個続く。
   役者の見た目・名前（npcId の NPC から借りる分）と、隠す本物の NPC のテーブル ID はサーバーが決めて送る（クライアントは npcId を知らない）。
   マップ ID が今のマップと違う・大きさが合わない時は捨てる。クライアントは台詞の窓が閉じるまで溜めて、閉じてから再生する */
#define SCENEACTOR_NOLOOK	1									/* SCENEACTORSEND の byFlag：見た目が決まらなかった役者（体を描かない。手順は動く） */
typedef struct _SCENEACTORSEND {
	BYTE		byFlag;												/* SCENEACTOR_* */
	WORD		wGrpMain;											/* 絵の種類(CHARGRP_MAIN_*) */
	WORD		wGrpID;												/* 絵の ID */
	WORD		wGrpSub;											/* 絵の種類（サブ） */
	DWORD		dwHideTblID;										/* 寸劇の間隠す本物の NPC のテーブル ID（0xFFFFFFFF=隠さない） */
	COLORREF	clName;												/* 名前の色（0=白） */
	char		szName[MAX_CHARNAMEBUF];							/* 名前 */
} SCENEACTORSEND, *PSCENEACTORSEND;
typedef struct _CMDPARA_SCENE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byActorCount;										/* 役者の数（0〜MAX_SCENEACTOR） */
	BYTE		byStepCount;										/* 手順の数（0〜MAX_SCENESTEP） */
	WORD		wSceneID;											/* 寸劇の番号（SCENEINFO の wID） */
	DWORD		dwMapID;											/* 寸劇を流すマップ（本人が今いるマップ） */
} CMDPARA_SCENE, *PCMDPARA_SCENE;

/* 印で変わるマスの差し替え一覧（サーバー→本人だけ。いま効いている差し替え全部。前の一覧は取り消して置き換える。
   この後ろに wCount 件の MAPSWAPSEND が続く（差し替わっている行と調べられる行だけ）。マップ ID が今のマップと違えば捨てる） */
typedef struct _MAPSWAPSEND {
	WORD		wX;													/* X */
	WORD		wY;													/* Y */
	WORD		wParts;												/* この人の画面で使うパーツ番号（MAPSWAPSEND_APPLY の時だけ） */
	BYTE		byFlg;												/* MAPSWAPSEND_* の組み合わせ */
} MAPSWAPSEND, *PMAPSWAPSEND;
#define MAPSWAPSEND_APPLY	(0x01)									/* いま差し替わっている（wParts を使う） */
#define MAPSWAPSEND_EXAMINE	(0x02)									/* この人が目の前で調べると開く（Sキーで調べる問い合わせを送ってよいマス） */
typedef struct _CMDPARA_MAPSWAP {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwMapID;											/* マップID */
	WORD		wCount;												/* 件数 */
} CMDPARA_MAPSWAP, *PCMDPARA_MAPSWAP;

/* 印・数値で変わる範囲（レイヤー）の、その人の分の一覧（サーバー→本人だけ。いま条件を満たしているレイヤーだけを番号の小さい順に。
   前の一覧は取り消して置き換える。マップ ID が今のマップと違えば捨てる）。
   この後ろに wCount 件の MAPLAYERSEND が続き、MAPLAYERMODE_CELLS のものは各 MAPLAYERSEND の直後に byW×byH 個の WORD が続く。
   クライアントはこの一覧を手元のマップに書いた後、続けて届く CMD_MAPSWAP を上から重ねる（サーバーは必ずこの順で、MAPSWAP も一緒に送る） */
typedef struct _MAPLAYERSEND {
	WORD		wX;													/* 範囲の左上 X */
	WORD		wY;													/* 範囲の左上 Y */
	BYTE		byW;												/* 幅 */
	BYTE		byH;												/* 高さ */
	BYTE		byMode;												/* MAPLAYERMODE_* */
	BYTE		byReserve;											/* 予備 */
	WORD		wParts;												/* 塗りつぶすパーツ番号（MAPLAYERMODE_FILL の時） */
} MAPLAYERSEND, *PMAPLAYERSEND;
typedef struct _CMDPARA_MAPLAYER {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwMapID;											/* マップID */
	WORD		wCount;												/* 件数 */
} CMDPARA_MAPLAYER, *PCMDPARA_MAPLAYER;

/* 探索マップ（テーマで作った気まぐれダンジョン）用の情報（サーバー→クライアント。保存しない・実行中だけ）。
   この後ろに wRoomCount 件の DUNGEONMAPROOM、続けて wLinkCount 件の DUNGEONMAPLINK が続く。座標は全部マップ座標。
   byValid が 0 なら「探索マップを使わない」（クライアントは覚えている地図を全部消す）。
   dwBuildNo（作り直し番号）がクライアントの覚えているものと違えば、記録を全部消す */
typedef struct _DUNGEONMAPROOM {
	WORD		wX;													/* 部屋の外枠(壁を含む)の左上X */
	WORD		wY;													/* 左上Y */
	WORD		wW;													/* 幅 */
	WORD		wH;													/* 高さ */
	WORD		wGroup;												/* グループ番号（壁ごと抜いた(type 3)出入口でつながった部屋は同じ番号。いっしょに開ける） */
} DUNGEONMAPROOM, *PDUNGEONMAPROOM;
#define DUNGEONMAPLINK_ARCH		(1)									/* 出入口（アーチ） */
#define DUNGEONMAPLINK_DOOR		(2)									/* 扉 */
#define DUNGEONMAPLINK_OPEN		(3)									/* 壁ごと抜いた（広間） */
typedef struct _DUNGEONMAPLINK {
	WORD		wRoomA;												/* つながる部屋（部屋の一覧の番号） */
	WORD		wRoomB;
	WORD		wX;													/* 出入口の穴の範囲 左上X */
	WORD		wY;													/* 左上Y */
	WORD		wW;													/* 幅 */
	WORD		wH;													/* 高さ */
	BYTE		byType;												/* DUNGEONMAPLINK_* */
} DUNGEONMAPLINK, *PDUNGEONMAPLINK;
typedef struct _CMDPARA_DUNGEONMAP {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byValid;											/* 1=探索マップを使う / 0=使わない（以下は無視） */
	DWORD		dwMapID;											/* マップID */
	DWORD		dwBuildNo;											/* 作り直し番号 */
	WORD		wX1;												/* ダンジョンの範囲（マップ座標） */
	WORD		wY1;
	WORD		wX2;
	WORD		wY2;
	WORD		wRoomCount;											/* 部屋の数 */
	WORD		wLinkCount;											/* 出入口の数 */
	char		szName[160];										/* 中にいる間に出すマップ名（テーマの名前。日替わりは「（今日のダンジョン）」付き。空ならマップの名前のまま） */
} CMDPARA_DUNGEONMAP, *PCMDPARA_DUNGEONMAP;

/* 共有探索：byValid=3 の地形情報の末尾に DWORD 空間番号を付ける。
   byValid=2 は以下のヘッダー＋wCount 件の WORD（範囲内の相対マス番号。
   最上位ビットはその位置で Visit、無ければ Seen）＋byMember 件の位置。
   クライアント→サーバーでは dwTblID が本人、位置の一覧は付けない。 */
typedef struct _CMDPARA_DUNGEONMAPDIFF {
	BYTE byCmd, byValid;
	DWORD dwMapID, dwBuildNo, dwSpaceID, dwTblID;
	WORD wCount;
	BYTE byMember;
} CMDPARA_DUNGEONMAPDIFF, *PCMDPARA_DUNGEONMAPDIFF;
typedef struct _DUNGEONMAPPOS {
	DWORD dwTblID;
	WORD wX, wY;
} DUNGEONMAPPOS;

/* 番外編ダンジョンの入口で、入る姿（テンプレート）を選ぶ（CMD_DUNGEONSEL）。
   サーバー→クライアント：DUNGEONSEL_OPEN で選ぶ窓を開く（byCount 件の名前・dwWait は締め切りまでのミリ秒）、DUNGEONSEL_CLOSE で閉じる。
   クライアント→サーバー：DUNGEONSEL_PICK で byIndex 番目を選ぶ、DUNGEONSEL_CANCEL でやめる（dwTblID は本人のテーブルID） */
enum {
	DUNGEONSEL_OPEN = 1,											/* 選ぶ窓を開く（サーバー→クライアント） */
	DUNGEONSEL_CLOSE,												/* 選ぶ窓を閉じる（サーバー→クライアント） */
	DUNGEONSEL_PICK,												/* 選ぶ（クライアント→サーバー。byIndex=一覧の何番目か） */
	DUNGEONSEL_CANCEL,												/* 入るのをやめる（クライアント→サーバー） */
	DUNGEONSEL_BEGIN,											/* 旧クライアントの読み終えた通知（サーバーでは無視） */
	DUNGEONSEL_LEAVEASK,											/* 「ダンジョンから抜けますか？」のはい・いいえを出す（サーバー→クライアント。szTitle=文言） */
	DUNGEONSEL_LEAVECLOSE,											/* 抜ける確認を閉じる（サーバー→クライアント） */
	DUNGEONSEL_LEAVEYES,											/* 抜ける確認に「はい」（クライアント→サーバー） */
	DUNGEONSEL_LEAVENO,												/* 抜ける確認に「いいえ」（クライアント→サーバー） */
};
typedef struct _CMDPARA_DUNGEONSEL {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byType;												/* DUNGEONSEL_* */
	BYTE		byCount;											/* 一覧の件数（OPEN） */
	BYTE		byIndex;											/* 選んだ番号（PICK） */
	DWORD		dwTblID;											/* 本人のテーブルID（クライアント→サーバー） */
	DWORD		dwWait;												/* 締め切りまでの残り時間（ミリ秒。OPEN） */
	char		aszName[MAX_DGTMPL][MAX_DGTMPLNAME];				/* 表示名（UTF-8。OPEN） */
	char szTitle[128];									/* 姿選びの題名（空なら既定文） */
} CMDPARA_DUNGEONSEL, *PCMDPARA_DUNGEONSEL;
#pragma pack(pop)

/* 番外編の拠点防衛の状態（CMD_DGDEFSTATUS。サーバー→組の全員。画面上の「拠点HP・波」の帯に使う）
   変わった時と、準備中は1秒ごと、それ以外も数秒ごとに送る。DGDEFSTATUS_NONE は帯を消す（外へ出た時） */
enum {
	DGDEFSTATUS_NONE = 0,											/* 帯を消す */
	DGDEFSTATUS_PREP,												/* 準備中（次の波まで） */
	DGDEFSTATUS_WAVE,												/* 波の最中 */
	DGDEFSTATUS_WIN,												/* 勝ち */
	DGDEFSTATUS_LOSE,												/* 負け */
};
#pragma pack(push, 1)
typedef struct _CMDPARA_DGDEFSTATUS {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byState;											/* DGDEFSTATUS_* */
	BYTE		byWave;												/* 今の波（準備中は次に来る波。1〜） */
	BYTE		byWaveMax;											/* 波の数 */
	WORD		wBaseHP;											/* 拠点の今のHP */
	WORD		wBaseMaxHP;											/* 拠点の最大HP */
	WORD		wRestSec;											/* 準備中：次の波までの残り秒 */
	WORD		wEnemy;												/* 波の最中：残りの敵の数 */
} CMDPARA_DGDEFSTATUS, *PCMDPARA_DGDEFSTATUS;

/* 番外編の拠点防衛の全体地図（CMD_DGDEFMAP。サーバー→組の全員。約 1 秒ごと）
   この後ろに byMember 件の DUNGEONMAPPOS（仲間の位置。自分も含む）、続けて wEnemy 件の敵の座標（BYTE の X, Y の組。詰めた形）が続く。
   範囲の中のマス目はクライアントが持っているマップ情報から描く。敵は DGDEFMAP_MAXENEMY 体まで（超えた分は送らない）。
   拠点・泉が無い時は DGDEFMAP_NONE */
#define DGDEFMAP_MAXENEMY	(200)									/* 1 回に送る敵の数の上限 */
#define DGDEFMAP_NONE		(0xFFFF)								/* 拠点・泉の位置が無い */
typedef struct _CMDPARA_DGDEFMAP {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byMember;											/* 仲間の数（後ろに DUNGEONMAPPOS が並ぶ） */
	WORD		wEnemy;												/* 敵の数（その後ろに BYTE の X, Y が並ぶ） */
	DWORD		dwMapID;											/* マップID */
	WORD		wX1;												/* 防衛の範囲（マップ座標） */
	WORD		wY1;
	WORD		wX2;
	WORD		wY2;
	WORD		wBaseX;												/* 拠点の位置（無ければ DGDEFMAP_NONE） */
	WORD		wBaseY;
	WORD		wSpringX;											/* 泉の中心（無ければ DGDEFMAP_NONE） */
	WORD		wSpringY;
	BYTE		bySpringRange;										/* 泉の範囲（中心から何マス以内か） */
} CMDPARA_DGDEFMAP, *PCMDPARA_DGDEFMAP;
#pragma pack(pop)

/* 番外編ダンジョン（拠点防衛以外）の状況パネル（CMD_DGSTATUS。サーバー→組の全員。画面の左上の小さなパネルに使う）
   変わった時と数秒ごとに送る（経過秒はクライアントが届いた時刻から進める）。DGSTATUS_NONE はパネルを消す（外へ出た時）。
   拠点防衛は CMD_DGDEFSTATUS だけを使い、これは送らない */
enum {
	DGSTATUS_NONE = 0,												/* パネルを消す */
	DGSTATUS_RUN,													/* 挑戦中（経過秒が進む） */
	DGSTATUS_CLEAR,													/* クリアした（経過秒は止まる） */
};
enum {
	DGSTATUS_GOAL_WARP = 0,											/* 目標：奥のゴールへ（敵の数は出さない） */
	DGSTATUS_GOAL_KILLALL,											/* 目標：敵を全部倒す */
};
#define DGSTATUS_TITLE_LEN	(40)									/* 題の長さ（UTF-8 のバイト数。終わりの 0 を含む） */
#pragma pack(push, 1)
typedef struct _CMDPARA_DGSTATUS {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byState;											/* DGSTATUS_* */
	BYTE		byGoal;												/* DGSTATUS_GOAL_* */
	WORD		wEnemy;												/* 残りの敵の数（byGoal が DGSTATUS_GOAL_KILLALL の時だけ） */
	WORD		wEnemyMax;											/* 敵の総数（同上。0 なら敵数を出さない） */
	DWORD		dwElapsedSec;										/* 経過秒（クリア後はクリアまでの秒） */
	char		szTitle[DGSTATUS_TITLE_LEN];						/* 題（テーマ名など。UTF-8） */
} CMDPARA_DGSTATUS, *PCMDPARA_DGSTATUS;
#pragma pack(pop)

/* 落ち物パズル（台に座って遊ぶ。ロジックは common/FallingPuzzle.h。台を 2 台ペアにすると対戦。
   CMD_PUZZLESTATE は、座っている人・対戦相手の台・台の近くにいる人（観戦。席が空の待機中の台も）に、台ごとに送る）
   CMD_PUZZLEKEY: クライアント→サーバー。座っている間のキー入力（CMDPARA_DATA1 の byData に PUZZLEKEY_*） */
enum {
	PUZZLEKEY_LEFT = 1,												/* 左へ */
	PUZZLEKEY_RIGHT,												/* 右へ */
	PUZZLEKEY_DOWN,													/* 1 段落とす（ソフトドロップ） */
	PUZZLEKEY_ROTATE,												/* 右に回す（X キー） */
	PUZZLEKEY_LEAVE,												/* 席を立つ（S・ESC キー） */
	PUZZLEKEY_ROTATE_L,												/* 左に回す（Z キー。あとから足したので番号は末尾） */
};
/* CMD_PUZZLESTATE の byKind */
enum {
	PUZZLESTATE_NONE = 0,											/* 席を立った・片付いた（クライアントは重ね描きを消す） */
	PUZZLESTATE_FULL,												/* 盤面全体（後ろに byCols*byRows バイトの盤面が続く）。盤面・次の落ち物・得点が変わった時 */
	PUZZLESTATE_MOVE,												/* 操作中の落ち物の位置・向きだけ（盤面は続かない。前の FULL の盤面を使う） */
	PUZZLESTATE_OVER,												/* ゲームオーバー（盤面付き。しばらく残して見せ、席を立ったら NONE が届く） */
};
/* CMDPARA_PUZZLESTATE の byIdle のビット（待機中の台の、受け取った本人向けの案内） */
#define PUZZLEIDLE_ON		(0x01)									/* 待機中（席が空） */
#define PUZZLEIDLE_SEAT		(0x02)									/* 受け取った本人が座る場所のマスに立っている（盤面の中央に「INSERT COIN」「道具→コイン」を点滅。本人にだけ付く） */
#define PUZZLEIDLE_FREE		(0x04)									/* この台は必要な枚数が 0（SEAT と一緒に付く。「PUSH START（Sキー）」を出す） */
#define PUZZLEIDLE_REPLAY	(0x08)									/* リプレイ再生中の台（ON と一緒に付く。盤面全体 FULL の末尾に CMDPARA_PUZZLEREPLAY が付く。盤は遊んでいる台と同じに描く） */
/* 台の帯（次の落ち物・得点）をフィールドのどちら側に出すか（台詞 @p の 7 番目の値） */
#define PUZZLESIDE_RIGHT	(0)										/* 帯はフィールドの右 */
#define PUZZLESIDE_LEFT		(1)										/* 帯はフィールドの左 */
#pragma pack(push, 1)
typedef struct _CMDPARA_PUZZLESTATE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byKind;												/* PUZZLESTATE_* */
	BYTE		byStreak;											/* 勝ち残りの連勝数（対戦に勝って続けている側の盤面。2 以上で盤面の横に「N連勝」を出す。旧クライアントは予約の 0 として無視する） */
	BYTE		bySide;												/* PUZZLESIDE_*（帯をフィールドのどちら側に出すか） */
	BYTE		byCols;												/* 盤面の横（ブロック数） */
	BYTE		byRows;												/* 盤面の縦（ブロック数） */
	BYTE		byPiece;											/* 操作中の落ち物の種類（0〜6） */
	BYTE		byRot;												/* 操作中の落ち物の向き（0〜3） */
	BYTE		byNext;												/* 次の落ち物の種類（0〜6） */
	BYTE		byLevel;											/* レベル */
	signed char	cX;													/* 操作中の落ち物の箱の左上（ブロック座標。上にはみ出すと Y は負） */
	signed char	cY;
	short		sFieldX;											/* フィールドの左上（マップのドット座標。台の席の座標から決める） */
	short		sFieldY;
	WORD		wLines;												/* 消したライン数 */
	DWORD		dwScore;											/* 得点 */
	DWORD		dwNpc;												/* 台NPCのテーブルID（盤面を見分ける印。受け取る側は台ごとに盤面を覚える） */
	BYTE		byMine;												/* 受け取った本人が、この台の席に座っているか（1=本人の盤面・0=相手や観戦の盤面） */
	BYTE		byVs;												/* 対戦中か（1=相手がいる） */
	BYTE		byGarbage;											/* 待ちお邪魔の段数（盤面の横のバーに出す） */
	BYTE		byCount;											/* 対戦開始までのカウントダウン残り秒（0=始まっている） */
	BYTE		byIdle;												/* 待機中の台（bit0=席に誰もいない。盤面の枠と井戸（空か最後の盤面）だけ描き、落ち物・帯・バー・カウントダウンは出さない）。
																			   待機中の台で、受け取った本人だけに PUZZLEIDLE_SEAT（座る場所に立っている→「INSERT COIN」を出す）・PUZZLEIDLE_FREE（必要な枚数が 0→「PUSH START」）の bit が付く。旧クライアントは 0 以外を「待機中」として扱うので壊れない */
	BYTE		byOver;												/* 1=ゲームオーバーの「GAME OVER」を盤面の上に出す間（待機中の最後の盤面に付く。本人以外にも見える。消える時にサーバーが 0 の FULL を送る） */
	DWORD		dwAck;												/* この台の席の人のキーを、ここまで処理した（CMDPARA_PUZZLEKEY の dwSerial）。座っている本人が先読みの差し引きに使う */
} CMDPARA_PUZZLESTATE, *PCMDPARA_PUZZLESTATE;
/* リプレイ再生中の台（byIdle に PUZZLEIDLE_REPLAY が付いている時だけ）の、盤面全体（FULL）のパケットの一番末尾に付ける再生の情報。
   CMDPARA_PUZZLESTATE ＋ 盤面（byCols*byRows バイト）＋ これ。位置だけの MOVE には付かない。
   新しいクライアントは、REPLAY の印がある FULL だけ、大きさが「状態＋盤面＋これ」の時に末尾から読む。
   古いクライアントは、FULL の大きさが「状態＋盤面」でないと受け取らず捨てる（その台の盤面が出ない。落ちはしない）ので、更新を促すこと */
#define PUZZLEREPLAY_VERSION	(1)
#define PUZZLEREPLAY_NAME		(40)								/* 名前の欄（終端込み。長ければ切る） */
#define PUZZLEREPLAY_DATE		(20)								/* 日時の欄（"2026/11/29 12:34"） */
typedef struct _CMDPARA_PUZZLEREPLAY {
	BYTE		byVersion;											/* PUZZLEREPLAY_VERSION */
	BYTE		byRank;												/* リプレイ内の順位（1〜） */
	char		szName[PUZZLEREPLAY_NAME];							/* 記録したプレイヤー名（UTF-8） */
	char		szDate[PUZZLEREPLAY_DATE];							/* 記録した日時 */
} CMDPARA_PUZZLEREPLAY, *PCMDPARA_PUZZLEREPLAY;
#pragma pack(pop)

/* CMD_PUZZLEKEY の中身（CMDPARA_DATA1 と同じ並び（pack しない）の後ろに連番を足したもの。連番なしの古い送り方も受ける） */
typedef struct _CMDPARA_PUZZLEKEY {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byData;												/* PUZZLEKEY_* */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwSerial;											/* キーごとの連番（1 から。サーバーは処理した最後の連番を CMDPARA_PUZZLESTATE の dwAck で返す） */
} CMDPARA_PUZZLEKEY, *PCMDPARA_PUZZLEKEY;

/* CMD_PUZZLESE の bySe（落ち物パズルの効果音の種類） */
enum {
	PUZZLESE_ROTATE = 1,											/* ブロックの向きを変えた（座っている本人には送らない。本人は押した時にすぐ鳴らす） */
	PUZZLESE_LOCK,												/* ブロックが定着した（本人にも送る） */
	PUZZLESE_CLEAR,												/* 列が揃って消えた（本人にも送る。この時は定着の音の代わりに鳴らす） */
};
#pragma pack(push, 1)
typedef struct _CMDPARA_PUZZLESE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySe;												/* PUZZLESE_* */
	DWORD		dwNpc;												/* 台NPCのテーブルID（その台の盤面を持っている人だけが鳴らす） */
} CMDPARA_PUZZLESE, *PCMDPARA_PUZZLESE;
#pragma pack(pop)

/* 土地取りすごろく（周回型。ロジックは common/LandSugoroku.h、仕様は docs/land-sugoroku.md）
   CMD_LANDSTATE は、遊んでいる人と観戦者に、状態が変わるたびに盤の全体を 1 通で送る
   （開始前や参加していない人にも、盤の近くに来た時に待機中の盤 LANDSTATE_IDLE を 1 通だけ送る。離れたら NONE）
   （28 コマの持ち主と名前・値段・各自の所持金と周回・手番・サイコロ・購入の問い合わせ）。
   クライアントは盤の各コマ（マップ 3×3 マス＝96×96 ドット）の上に「土地名・値段・持ち主の色・開発段階の場所」を重ね描きし、
   帯に各自の所持金と 28 コマの一覧を出す。
   盤の左上のマップ座標は wOriginX・wOriginY（盤 24×24 マスの左上＝スタートのコマの左上のマス）。コマ番号 → 盤の位置は LandCellOffset・LandCellTile */
enum {
	LANDSTATE_NONE = 0,												/* 重ね描きを消す（ゲームが終わった・抜けた） */
	LANDSTATE_FULL,													/* 盤の全体 */
	LANDSTATE_IDLE,													/* 開始前（待機中）の盤。全部未購入・参加者 0（byPlayers=0）で、盤の絵・土地名・値段・28 コマの一覧だけ見せる。盤の近くに来た人に入室時 1 回だけ送る */
};
#define LANDSTATE_OWNER_NONE	(255)								/* byOwner: 空き地（銀行） */
#define LANDSTATE_ME_VIEWER		(255)								/* byMe: 観戦者 */
#define LANDSTATE_NAME_LEN		(32)								/* 遊んでいる人の名前の欄（UTF-8・終端含む。長い名前は文字の途中で切って送る） */
#pragma pack(push, 1)
typedef struct _CMDPARA_LANDSTATE_PLAYER {
	char		szName[LANDSTATE_NAME_LEN];							/* キャラ名 */
	int			nGold;												/* 所持金(G) */
	int			nAssets;											/* 総資産（現金＋土地の値段） */
	BYTE		byLaps;												/* 周回数 */
	BYTE		byAlive;											/* 遊んでいるか（0=脱落） */
	BYTE		bySkip;												/* 残りの休み回数 */
	BYTE		byLands;											/* 持っている土地の数 */
	BYTE		byPos;												/* いるコマ番号（帯の一覧に駒の位置を出す） */
	BYTE		byCpu;												/* 1=CPU の席（実キャラがいないので、盤の上に駒を描く） */
	WORD		wCpuGrpID;											/* CPU の駒に使うキャラ画像（NPC の wGrpID と同じ意味の通常グラフィック。LAND_CPU_GRP。CPU でない席は 0） */
} CMDPARA_LANDSTATE_PLAYER;
typedef struct _CMDPARA_LANDSTATE_CELL {
	BYTE		byKind;												/* LANDCELL_* */
	BYTE		byOwner;											/* 持ち主の番号（LANDSTATE_OWNER_NONE=空き地） */
	WORD		wPrice;												/* 値段(G)（土地だけ） */
	char		szShort[LAND_SHORT_BUF];							/* 短い名前（UTF-8。全名が 1 コマ（96 ドット）に収まらない時に使う） */
	char		szName[LAND_NAME_BUF];								/* 土地の名前（UTF-8。収まる時はこれを出す） */
} CMDPARA_LANDSTATE_CELL;
typedef struct _CMDPARA_LANDSTATE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byKind;												/* LANDSTATE_*（NONE の時は後ろは意味を持たない） */
	BYTE		byPlayers;											/* 遊んでいる人の数（脱落者も数える。1〜LAND_MAX_PLAYERS） */
	BYTE		byMe;												/* 受け取った本人の番号（観戦者は LANDSTATE_ME_VIEWER。本人の色・「あなたの番」に使う） */
	BYTE		byTurn;												/* 手番の人の番号 */
	BYTE		byPhase;											/* LANDPHASE_*（0=サイコロ待ち 1=移動中 2=購入待ち 3=終了） */
	BYTE		byAsk;												/* 1=本人に「買いますか？」を出す（byMe == byTurn で購入待ちの時だけ 1。本人にだけ付く） */
	BYTE		byAskCell;											/* 問い合わせるマス */
	BYTE		byDice1;											/* 最後の出目（0=まだ） */
	BYTE		byDice2;
	BYTE		byWinMask;											/* 終了した時の勝者（ビット = 番号。同点は複数） */
	BYTE		byOverReason;										/* LANDOVER_* */
	WORD		wOriginX;											/* 盤の左上（スタートのコマの左上のマス）のマップ座標 */
	WORD		wOriginY;
	WORD		wSecLeft;											/* 手番の制限時間の残り秒（サイコロ・購入待ちの時。届いた時刻から減らして見せる） */
	WORD		wRound;												/* 何周目の手番か（1 から） */
	WORD		wMaxLaps;											/* 終了する周回数 */
	WORD		wAskPrice;											/* 問い合わせる土地の値段(G) */
	char		szAskName[LAND_NAME_BUF];							/* 問い合わせる土地の名前 */
	CMDPARA_LANDSTATE_PLAYER	aPlayer[LAND_MAX_PLAYERS];
	CMDPARA_LANDSTATE_CELL		aCell[LAND_CELLS];
} CMDPARA_LANDSTATE, *PCMDPARA_LANDSTATE;
#pragma pack(pop)

/* ピンボール（台に座って遊ぶ。ロジックは common/Pinball.h。台詞が "@i<サブゲーム情報の番号>" の台NPC。設定は SUBGAME_PINBALLINFO。docs/pinball.md）
   CMD_PINBALLKEY: クライアント→サーバー。押した時と離した時だけ送る（CMDPARA_PINBALLKEY の byData に PINBALLKEY_*）
   CMD_PINBALLSTATE: サーバー→座っている人と台の近くの人。約 0.1 秒ごとと、状態が変わった時 */
enum {
	PINBALLKEY_LEFT_DOWN = 1,										/* 左のフリッパーを上げる（←を押した） */
	PINBALLKEY_LEFT_UP,												/* 左のフリッパーを下ろす（←を離した） */
	PINBALLKEY_RIGHT_DOWN,											/* 右のフリッパーを上げる（→を押した） */
	PINBALLKEY_RIGHT_UP,											/* 右のフリッパーを下ろす（→を離した） */
	PINBALLKEY_LAUNCH_DOWN,											/* 打ち出しを溜め始める（↓を押した） */
	PINBALLKEY_LAUNCH_UP,											/* 打ち出す（↓を離した。押していた時間が強さ） */
	PINBALLKEY_LEAVE,												/* 席を立つ（ESC） */
	/* ここから盤の選択モード（CMDPARA_PINBALLSELECT の間だけ。古いサーバーは知らない値を無視する。docs/pinball.md の「盤の選択」） */
	PINBALLKEY_SELECT_PREV,											/* 前の盤へ（←。選択モードの間だけ） */
	PINBALLKEY_SELECT_NEXT,											/* 次の盤へ（→） */
	PINBALLKEY_SELECT_START,										/* この盤で始める（X） */
};
/* CMD_PINBALLSTATE の byKind */
enum {
	PINBALLSTATE_NONE = 0,											/* 席を立った・片付いた（クライアントは重ね描きを消す） */
	PINBALLSTATE_FULL,												/* 状態（盤面は決まった形なので、ボール・フリッパー・得点などだけ） */
	PINBALLSTATE_OVER,												/* ゲームオーバー（本人に。しばらく残して見せ、席を立ったら NONE が届く） */
};
/* CMDPARA_PINBALLSTATE の byIdle のビット（落ち物パズルの PUZZLEIDLE_* と同じ意味） */
#define PINBALLIDLE_ON		(0x01)									/* 待機中（席が空） */
#define PINBALLIDLE_SEAT	(0x02)									/* 受け取った本人が座る場所のマスに立っている */
#define PINBALLIDLE_FREE	(0x04)									/* この台は必要な枚数が 0（SEAT と一緒に付く） */
#define PINBALLIDLE_REPLAY	(0x08)									/* リプレイ再生中の台（ON と一緒に付く。パケットの末尾に CMDPARA_PINBALLREPLAY が付く。盤は遊んでいる台と同じに描く） */
#define PINBALLIDLE_SELECT	(0x10)									/* 盤の選択モード（受け取った本人が座って盤を選んでいる間。ON は付かない。パケットの一番末尾に CMDPARA_PINBALLSELECT が付く。本人以外には ON の待機中の台として送る） */
#define PINBALLIDLE_REPSEL	(0x20)									/* リプレイの流し方の選択モード（待機中の台の近くで、受け取った本人が座らずに選んでいる間。ON・REPLAY・SEAT はそのまま付く。盤は待機中の台のまま。CMDPARA_PINBALLREPSEL が、リプレイの末尾（CMDPARA_PINBALLREPLAY）の手前に付く。本人にだけ付ける） */
#pragma pack(push, 1)
typedef struct _CMDPARA_PINBALLSTATE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byKind;												/* PINBALLSTATE_* */
	BYTE		bySide;												/* 帯をどちら側に出すか（PUZZLESIDE_*） */
	BYTE		byMine;												/* 受け取った本人が、この台の席に座っているか（1=本人の台・0=観戦の台） */
	BYTE		byIdle;												/* 待機中の台（PINBALLIDLE_*。盤の枠だけ描く） */
	BYTE		byOver;												/* 1=ゲームオーバーの「GAME OVER」を盤の上に出す間（待機中の台に付く。消える時にサーバーが 0 を送る） */
	BYTE		byPhase;											/* PB_PHASE_*（common/Pinball.h） */
	BYTE		byBalls;											/* 残り球（今の球を含む） */
	BYTE		byTargets;											/* 倒れたターゲットの印（ビット i がターゲット i） */
	WORD		wFlash;											/* 前回の通知から当たった印（バンパー・ターゲット・狙い的・ランプの入口。光らせる）。下位 16 ビット。17 ビット目以降は byHeld の bit3〜（PB_FLASH_HELD_SHIFT） */
	BYTE		byCombo;											/* 連続ヒット数 */
	BYTE		byAngL;												/* 左フリッパーの段階（0〜PB_FLIP_STEPS） */
	BYTE		byAngR;												/* 右フリッパーの段階 */
	BYTE		byHeld;												/* bit0=左を上げている・bit1=右を上げている・bit2=打ち出しを溜めている・bit3〜5=当たった印の 17〜19 ビット目（bit3 が 17 ビット目＝狙い的 1。wFlash に入りきらない分）・bit6=ランプの中（PB_HELD_RAMP。残りステップ数を sVx に入れる）・bit7=ランプの中で右のランプ（PB_HELD_RAMP_R） */
	BYTE		byCharge;											/* 溜めている打ち出しの強さ（0〜100 ％。bit0〜6）。bit7（PB_CHARGE_RAMPOK）=ランプの入口に入れる球（打ち返したあと、バンパー・ターゲット・ランプに当たっていない） */
	BYTE		bySave;												/* ボールセーブの残り秒（0=なし） */
	short		sFieldX;											/* 盤の左上（マップのドット座標。台の席の座標から決める） */
	short		sFieldY;
	int			nBallX;												/* ボールの中心（1/256 ドット） */
	int			nBallY;
	short		sVx;												/* ボールの速度（1/120 秒あたりの 1/256 ドット）。byHeld の bit6（ランプの中）の時は球が止まっているので、ここに残りステップ数を入れる（sVy は 0） */
	short		sVy;
	DWORD		dwScore;											/* 得点 */
	DWORD		dwNpc;												/* 台NPCのテーブルID（盤を見分ける印） */
	DWORD		dwStep;												/* サーバーの固定ステップ数（先読みの巻き直しの目印） */
	DWORD		dwAck;												/* この台の席の人のキーを、ここまで処理した（CMDPARA_PINBALLKEY の dwSerial） */
	/* ここから台の設定（サブゲーム情報 SUBGAME_PINBALLINFO から。クライアントの先読み・帯の表示・座る場所の判定に使う） */
	BYTE		byBallsMax;											/* 球数（帯の球の数。先読みでも使う） */
	BYTE		bySaveSecMax;										/* ボールセーブの秒数 */
	signed char	cSeatDx;											/* 座る場所（台NPCのマスからの相対位置。S キーで座れるマスの判定） */
	signed char	cSeatDy;
	WORD		wComboMs;											/* コンボが続く時間（ミリ秒） */
	WORD		wScoreBumper;										/* バンパーの得点 */
	WORD		wScoreTarget;										/* ターゲットの得点 */
	WORD		wScoreBonus;										/* ターゲット全部のボーナス */
	/* ここから対戦（ペアの 2 台。時間制）。対戦でない台は byVs=0 で、ほかは 0 */
	BYTE		byVs;												/* 0=対戦なし・1=対戦中・2=カウントダウン中（操作できない） */
	BYTE		byCount;											/* カウントダウンの数（3・2・1。それ以外は 0。盤の真ん中に大きく出す） */
	WORD		wVsRemain;											/* 対戦の残り時間（1/10 秒。カウントダウン中は対戦の長さ） */
	DWORD		dwOppScore;											/* 相手の得点（盤の上に小さく出す） */
	BYTE		byStreak;											/* この席の連勝数（2 以上の時だけ「N連勝」を出す） */
	BYTE		byBallNo;											/* 対戦で穴に落ちた球の数（先読みのボールセーブ判定用） */
	BYTE		byLaunchNo;											/* 対戦で打ち出した回数の下位 8 ビット（先読みの乱数列の位置） */
	DWORD		dwSeed;												/* 対戦の乱数の種（ペアの 2 台で同じ） */
} CMDPARA_PINBALLSTATE, *PCMDPARA_PINBALLSTATE;

/* CMDPARA_PINBALLSTATE の直後に、盤の形が既定と違う時（または絵のセット番号が 0 でない時）だけ続けて付ける。
   付いていない（パケットの大きさが CMDPARA_PINBALLSTATE だけ）なら、既定の盤の形・絵のセット 0。
   古いクライアントは大きさが足りていれば先頭だけ読むので、付いていても落ちない（盤の形は既定のままになる）。
   新しいクライアントは、付いていない古いサーバーの状態も受け付ける。 */
#define PINBALLSHAPE_VERSION	(1)									/* 盤の形の並びの版（クライアントが知らない版なら無視して既定の形） */
typedef struct _CMDPARA_PINBALLSHAPE {
	BYTE		byVersion;											/* PINBALLSHAPE_VERSION */
	BYTE		byArt;												/* 絵のセット番号（0〜9） */
	WORD		wGravity;											/* 物理（SUBGAME_PINBALLINFO と同じ意味。範囲に丸めた値） */
	WORD		wEWall;
	WORD		wEArch;
	WORD		wETarget;
	WORD		wEBumper;
	WORD		wEFlipper;
	WORD		wBumperKick;
	WORD		wFlipPower;
	WORD		wLaunchPct;
	WORD		wVMax;
	WORD		awBumperX[9];										/* バンパーの配置（設計座標） */
	WORD		awBumperY[9];
	WORD		awTargetX1[6];										/* ターゲットの配置 */
	WORD		awTargetX2[6];
	WORD		awTargetY[6];
	/* ここから狙い的（版は変えない。先頭からここまでの並びは今までと同じなので、古いクライアントは今までどおり読んで狙い的だけ知らない）。
	   新しいクライアントは、パケットの大きさが PINBALLSHAPE_BASE_SIZE ちょうどの形（古いサーバー）なら狙い的を既定の位置にして読む */
	WORD		awAimX1[2];											/* 狙い的 2 つ（0=左・1=右）の横線の左端 x */
	WORD		awAimX2[2];
	WORD		awAimY[2];
	/* ここからランプ（物理の版 5。版は変えない。狙い的までの並びは今までと同じなので、古いクライアントは今までどおり読んでランプだけ知らない）。
	   新しいクライアントは、パケットの大きさが PINBALLSHAPE_AIM_SIZE ちょうどの形（ランプを知らないサーバー）ならランプを既定の値にして読む */
	WORD		awRampX1[2];										/* ランプ 2 つ（0=左・1=右）の入口（横線）の左端 x */
	WORD		awRampX2[2];
	WORD		awRampY[2];
	WORD		awRampOx[2];										/* 出口の位置 */
	WORD		awRampOy[2];
	short		asRampVx[2];										/* 出口から出る球の速度 */
	short		asRampVy[2];
	/* ここから使わない部品（物理の版は変えない。ランプまでの並びは今までと同じなので、古いクライアントは今までどおり読んで、使わない部品の指定だけ知らない＝全部描いて全部判定する）。
	   新しいクライアントは、パケットの大きさが PINBALLSHAPE_RAMP_SIZE ちょうどの形（使わない部品を知らないサーバー）なら 0（全部使う）にして読む */
	DWORD		dwOff;												/* 使わない部品のビット（SUBGAME_PINBALLINFO の dwPartsOff と同じ。範囲に丸めた値）。個数を減らして無くなった部品（枠が個数の外の既定のバンパー・ターゲット）は、古いクライアントが描かないよう、このビットも立てて送る */
	/* ここから部品の個数（保存の版 8。版は変えない。使わない部品までの並びは今までと同じなので、古いクライアントは今までどおり読んで、個数と足した部品だけ知らない＝既定の個数のつもりで読む）。
	   新しいクライアントは、パケットの大きさが PINBALLSHAPE_OFF_SIZE ちょうどの形（個数を知らないサーバー）なら、既定の個数（バンパー 9・ターゲット 6）にして読む */
	BYTE		byBumperCount;										/* バンパーの個数（0〜16） */
	BYTE		byTargetCount;										/* ターゲットの個数（0〜12） */
	WORD		awBumperXEx[7];										/* 足したバンパー（枠 9〜15）の配置。awBumperX の 0〜8 に続く */
	WORD		awBumperYEx[7];
	WORD		awTargetX1Ex[6];									/* 足したターゲット（6〜11）の配置。awTargetX1 の 0〜5 に続く */
	WORD		awTargetX2Ex[6];
	WORD		awTargetYEx[6];
	/* ここから毎回の状態（盤の形と一緒にしか付かない）。CMDPARA_PINBALLSTATE の wFlash・byHeld・byTargets に入りきらない分。足した部品が無ければ 0 */
	DWORD		dwFlashEx;											/* 当たった印の PB_FLASH_BITS ビット目以降（足したバンパー・ターゲットの印。ビット 0 が PB_FLASH_BITS ビット目） */
	DWORD		dwTargetsEx;										/* 倒れたターゲットの印の 8 ビット目以降（足したターゲット。ビット 0 が 8 ビット目） */
	/* ここからロールオーバー・スリングショット（物理の版 9。版は変えない。ここまでの並びは今までと同じなので、古いクライアントは今までどおり読んで、この部品を知らない＝盤に無いものとして遊ぶ）。
	   新しいクライアントは、パケットの大きさが PINBALLSHAPE_ROLL_SIZE ちょうどの形（この部品を知らないサーバー）なら、ロールオーバー・スリングショットを 0（無し）にして読む */
	BYTE		byRollCount;										/* ロールオーバーの本数（0〜3） */
	BYTE		bySlingCount;										/* スリングショットの数（0〜2） */
	WORD		awRollX1[3];										/* ロールオーバーの横線の左端 x */
	WORD		awRollX2[3];
	WORD		awRollY[3];
	WORD		awSlingX1[2];										/* スリングショットの一端 (x1,y1)・もう一端 (x2,y2) */
	WORD		awSlingY1[2];
	WORD		awSlingX2[2];
	WORD		awSlingY2[2];
	/* ここから毎回の状態（盤の形と一緒にしか付かない。ロールオーバー・スリングショットが無い盤では 0） */
	BYTE		byFlash2;											/* 前回の通知から当たった印（PB_FLASH2_*。bit0〜2=ロールオーバー 0〜2・bit3〜4=スリングショット 0〜1） */
	BYTE		byRollMask;											/* 点灯しているロールオーバー（ビット i がレーン i） */
	BYTE		byRollLevel;										/* 倍率の段（0〜2。倍率は 1+段。表示は「×2」「×3」） */
	BYTE		bySkill;											/* スキルショット：bit0〜2=光るレーン番号+1（0=無し）・bit3=まだ狙える（PinballGame::bSkillOk）・bit4=この球は決めた（bSkillGot） */
} CMDPARA_PINBALLSHAPE, *PCMDPARA_PINBALLSHAPE;
#define PINBALLSHAPE_BASE_SIZE	((DWORD)offsetof (CMDPARA_PINBALLSHAPE, awAimX1))	/* 狙い的を足す前の CMDPARA_PINBALLSHAPE の大きさ */
#define PINBALLSHAPE_AIM_SIZE	((DWORD)offsetof (CMDPARA_PINBALLSHAPE, awRampX1))	/* 狙い的まで入っていて、ランプを足す前の CMDPARA_PINBALLSHAPE の大きさ */
#define PINBALLSHAPE_RAMP_SIZE	((DWORD)offsetof (CMDPARA_PINBALLSHAPE, dwOff))		/* ランプまで入っていて、使わない部品を足す前の CMDPARA_PINBALLSHAPE の大きさ */
#define PINBALLSHAPE_OFF_SIZE	((DWORD)offsetof (CMDPARA_PINBALLSHAPE, byBumperCount))	/* 使わない部品まで入っていて、部品の個数を足す前の CMDPARA_PINBALLSHAPE の大きさ */
#define PINBALLSHAPE_ROLL_SIZE	((DWORD)offsetof (CMDPARA_PINBALLSHAPE, byRollCount))	/* 部品の個数まで入っていて、ロールオーバー・スリングショットを足す前の CMDPARA_PINBALLSHAPE の大きさ（版 8 のサーバーの形ちょうど） */

/* 古いクライアント・古いサーバーとの互換：狙い的・ランプ・使わない部品までの大きさ（各版の CMDPARA_PINBALLSHAPE ちょうど）を変えない（尾に足しただけ） */
static_assert (PINBALLSHAPE_BASE_SIZE == 94 && PINBALLSHAPE_AIM_SIZE == 106 && PINBALLSHAPE_RAMP_SIZE == 134 && PINBALLSHAPE_OFF_SIZE == 138 && PINBALLSHAPE_ROLL_SIZE == 212 && sizeof (CMDPARA_PINBALLSHAPE) == 252, "CMDPARA_PINBALLSHAPE");

/* リプレイ再生中の台（byIdle に PINBALLIDLE_REPLAY が付いている時だけ）の、パケットの一番末尾に付ける再生の情報。
   CMDPARA_PINBALLSTATE ［＋ CMDPARA_PINBALLSHAPE（既定と違う盤の時だけ）］ ＋ これ。
   古いクライアントは、これを付けただけのパケット（CMDPARA_PINBALLSHAPE より小さい）は先頭だけ読み、盤の形が付く時は形の位置が変わらないので今までどおり読む（待機中の台として描く）。
   新しいクライアントは、REPLAY の印がある時だけ、末尾からこれを読み、残りの大きさで盤の形の有無を決める */
#define PINBALLREPLAY_VERSION	(1)
#define PINBALLREPLAY_NAME		(40)								/* 名前の欄（終端込み。長ければ切る） */
#define PINBALLREPLAY_DATE		(20)								/* 日時の欄（"2026/11/29 12:34"） */
typedef struct _CMDPARA_PINBALLREPLAY {
	BYTE		byVersion;											/* PINBALLREPLAY_VERSION */
	BYTE		byRank;												/* ランキングの順位（1〜） */
	char		szName[PINBALLREPLAY_NAME];							/* 記録したプレイヤー名（UTF-8） */
	char		szDate[PINBALLREPLAY_DATE];							/* 記録した日時 */
} CMDPARA_PINBALLREPLAY, *PCMDPARA_PINBALLREPLAY;
#pragma pack(pop)

/* 盤の選択モード（byIdle に PINBALLIDLE_SELECT が付いている時だけ）の、パケットの一番末尾に付ける選択の情報。
   CMDPARA_PINBALLSTATE ［＋ CMDPARA_PINBALLSHAPE（既定と違う盤の時だけ）］ ＋ これ。盤の形・絵は、選んでいる盤のものが SHAPE で付く（左右で切り替えるたびに送り直す）。
   大きさは PINBALLSHAPE_BASE_SIZE より小さいので、古いクライアントは盤の形が無いパケットとして先頭だけ読み、
   形が付く時は形の位置が変わらないので今までどおり読む（byIdle が 0 でないので待機中の台として描く。左右で盤が切り替わり、↓を離すと始まる）。
   新しいクライアントは SELECT の印がある時だけ末尾からこれを読み、残りの大きさで盤の形の有無を決める */
#define PINBALLSELECT_VERSION	(1)
#define PINBALLSELECT_NAME		(32)								/* 盤の名前の欄（終端込み。PINBALLINFO_BOARDNAME と同じ） */
#define PINBALLSELECT_MARK		(0x01)								/* byFlag：ペアの台で、先に遊んでいる人がこの盤で遊んでいる（「遊んでいる盤」の目印） */
#pragma pack(push, 1)
typedef struct _CMDPARA_PINBALLSELECT {
	BYTE		byVersion;											/* PINBALLSELECT_VERSION */
	BYTE		byIndex;											/* 選んでいる盤（0 から） */
	BYTE		byCount;											/* 選べる盤の件数（2 以上） */
	BYTE		byFlag;												/* PINBALLSELECT_MARK */
	char		szName[PINBALLSELECT_NAME];							/* 選んでいる盤の名前（UTF-8。空なら「盤N」にしてある） */
} CMDPARA_PINBALLSELECT, *PCMDPARA_PINBALLSELECT;
#pragma pack(pop)
static_assert (sizeof (CMDPARA_PINBALLSELECT) == 36 && sizeof (CMDPARA_PINBALLSELECT) < PINBALLSHAPE_BASE_SIZE, "CMDPARA_PINBALLSELECT");

/* リプレイの流し方の選択モード（byIdle に PINBALLIDLE_REPSEL が付いている時だけ）の、選択の情報。台NPCに S キーで話しかけた本人にだけ付ける（座らない。盤の選択モードと同じ見た目・操作）。
   CMDPARA_PINBALLSTATE ［＋ CMDPARA_PINBALLSHAPE］ ＋ これ ［＋ CMDPARA_PINBALLREPLAY（リプレイ再生中の台の時だけ。いつも一番末尾）］。
   キーは盤の選択モードと同じ PINBALLKEY_SELECT_PREV・SELECT_NEXT・SELECT_START（X で決定）・LEAVE（ESC でやめる）を、座っていない人から受ける（新しい CMD・キーは足さない）。
   大きさは PINBALLSHAPE_BASE_SIZE より小さいので、古いクライアントは盤の形が無いパケットとして読む（形が付く時は形の位置が変わらない。リプレイ再生中は末尾の CMDPARA_PINBALLREPLAY を今まで通り読める。
   古いクライアントは選択の表示も操作も出せないので、30 秒たつか台から離れると選択モードは終わる）。新しいクライアントは REPSEL の印がある時だけ、末尾（REPLAY を外した後）からこれを読む */
#define PINBALLREPSEL_VERSION	(1)
#pragma pack(push, 1)
typedef struct _CMDPARA_PINBALLREPSEL {
	BYTE		byVersion;											/* PINBALLREPSEL_VERSION */
	BYTE		byIndex;											/* 選んでいる選択肢（0 から。順番・ランダム・1位〜・停止の並び） */
	BYTE		byCount;											/* 選択肢の数（流せるリプレイの件数 + 3） */
	BYTE		byKind;												/* 0=順番 1=ランダム 2=順位指定（byRank 位） 3=停止（common/PinballInfo.h の PBI_REPSEL_*） */
	BYTE		byRank;												/* 順位指定の時：ランキングの順位（1〜） */
	BYTE		byNow;												/* この台の今の流し方と同じ選択肢なら 1（「今の設定」の目印） */
	DWORD		dwScore;											/* 順位指定の時：得点 */
	char		szName[PINBALLREPLAY_NAME];							/* 順位指定の時：記録したプレイヤー名（UTF-8） */
	char		szDate[PINBALLREPLAY_DATE];							/* 順位指定の時：記録した日時（無ければ空） */
} CMDPARA_PINBALLREPSEL, *PCMDPARA_PINBALLREPSEL;
#pragma pack(pop)
static_assert (sizeof (CMDPARA_PINBALLREPSEL) == 70 && sizeof (CMDPARA_PINBALLREPSEL) < PINBALLSHAPE_BASE_SIZE, "CMDPARA_PINBALLREPSEL");

/* CMD_PINBALLSE の bySe（ピンボールの効果音の種類。どの SE を鳴らすかはクライアントの SboCliPinball.cpp の表 1 か所で決める） */
enum {
	PINBALLSE_BUMPER = 1,											/* バンパーに当たった */
	PINBALLSE_TARGET,												/* ターゲットを倒した */
	PINBALLSE_AIM,													/* 狙い的に当たった */
	PINBALLSE_RAMP_IN,												/* ランプの入口に入った */
	PINBALLSE_RAMP_OUT,												/* ランプの出口から出た */
	PINBALLSE_FLIPPER,												/* フリッパーを上げた（座っている本人には送らない。本人は押した時にすぐ鳴らす） */
	PINBALLSE_DRAIN,												/* 球が落ちた（ボールセーブで戻った時も） */
	PINBALLSE_LAUNCH,												/* 打ち出した */
	PINBALLSE_BALLBONUS,											/* 球ごとのボーナスが入った（物理の版 8。音ではなく画面の「BALL BONUS n」を約 1.5 秒出す合図。点は CMDPARA_PINBALLSE の wValue。古いクライアントは PINBALLSE_MAX 以上の種類を無視する） */
	PINBALLSE_SLING,												/* スリングショットに当たった（物理の版 9。音は既存の SE を使い回す。古いクライアントは PINBALLSE_MAX 以上の種類を無視する） */
	PINBALLSE_SKILL,												/* スキルショットが決まった（物理の版 9。音ではなく画面の「SKILL SHOT +n」を約 1.5 秒出す合図。点は CMDPARA_PINBALLSE の wValue。古いクライアントは PINBALLSE_MAX 以上の種類を無視する） */
	PINBALLSE_MAX
};
#pragma pack(push, 1)
typedef struct _CMDPARA_PINBALLSE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySe;												/* PINBALLSE_* */
	DWORD		dwNpc;												/* 台NPCのテーブルID（その台の盤を持っている人だけが鳴らす） */
	WORD		wValue;												/* 種類に付く値（PINBALLSE_BALLBONUS の時は球ごとのボーナス点。ほかは 0。末尾に足した欄で、古いサーバーはこの欄ぶん短い CMDPARA_PINBALLSE を送る＝クライアントは大きさを見て 0 とみなす） */
} CMDPARA_PINBALLSE, *PCMDPARA_PINBALLSE;
#pragma pack(pop)

/* CMD_PINBALLKEY の中身（CMDPARA_PUZZLEKEY と同じ並び） */
typedef struct _CMDPARA_PINBALLKEY {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byData;												/* PINBALLKEY_* */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwSerial;											/* キーごとの連番（1 から。サーバーは処理した最後の連番を CMDPARA_PINBALLSTATE の dwAck で返す） */
} CMDPARA_PINBALLKEY, *PCMDPARA_PINBALLKEY;

/* 迷路対戦（台に座って遊ぶ 7×7 の 2 人対戦。ロジックは common/MazeAttack.h、台の設定は SUBGAME_MAZETABLEINFO（NPC台詞 "@k<サブゲーム番号>"。common/MazeTable.h）。
   台は席が 2 つ。席 1 に座るとプレイヤー 0（下側スタート）、席 2 に座るとプレイヤー 1（上側スタート）。
   片方だけ座っている間はひとり練習（相手の手番はサーバーが自動で飛ばす）。ひとり練習中のところへもう一方が座ると、
   「乱入しますか？」（会話の「はい・いいえ」と CMD_TALKANSWER）を聞き、はい＝盤を初期化して 2 人対戦（3・2・1 のカウントダウンのあと開始。
   手番は交互で 1 手 30 秒。時間切れは手番を飛ばし、連続 3 回で不戦敗。勝敗が決まると 3 秒見せてから盤を初期化して続け、先手は交代）。
   席を立つ・切断・マップ移動・倒れた時は残った側の勝ちで、残った人はひとり練習に戻る。
   サブゲーム情報のCPU強さが 1 以上の台は、人がひとりで座った時に「CPUと対戦しますか？」と聞き、はい＝空いている側の席をCPUが受け持つ（MAZESTATE_CPU）。
   CPU対戦中にもう一方の席に座ろうとすると「交代して対戦しますか？」と聞き、はい＝CPUを外して人対人にする。
   CMD_MAZESTATE は、座っている人と台の近くにいる人（観戦。席が空の待機中の台も）に、台ごとに送る）
   CMD_MAZEKEY: クライアント→サーバー。座っている間の操作。サーバーが検証し、不正なら無視して状態を送り直す */
enum {
	MAZEACT_MOVE = 1,												/* コマを進める（byDir: 0=上 1=下 2=左 3=右） */
	MAZEACT_WALL,													/* 壁を置く（byX, byY=壁の交点 0〜5、byOrient: 0=横壁 1=縦壁） */
	MAZEACT_LEAVE,													/* 席を立つ（ESC キー） */
	MAZEACT_RESTART,												/* やり直す（ひとり練習で盤を初期状態に戻す。勝ちを見せている間・2 人対戦中は無視） */
};
/* CMD_MAZESTATE の byKind */
enum {
	MAZEKIND_NONE = 0,												/* 片付いた・見えなくなった（クライアントは重ね描きを消す。ほかの項目は 0） */
	MAZEKIND_FULL,													/* 盤面全体（変わるたびに全部送る。小さいので差分は作らない） */
};
/* CMDPARA_MAZESTATE の byState のビット */
#define MAZESTATE_IDLE		(0x01)									/* 待機中（席が空。初期配置の盤を見せる） */
#define MAZESTATE_SEAT		(0x02)									/* 受け取った本人が、この台の席に座っている（人ごとに付け替える） */
#define MAZESTATE_WIN		(0x04)									/* 勝ちを見せている間（3 秒ほど。過ぎるとサーバーが盤を戻して FULL を送る。2 人対戦中は続けてカウントダウンになる） */
#define MAZESTATE_VS		(0x08)									/* 2 人対戦中（両方の席に人がいて対戦している。立ち去って 1 人になるか席が空になると消える） */
#define MAZESTATE_COUNT		(0x10)									/* 対戦開始前のカウントダウン中（byCount が残り秒。この間は操作できない） */
#define MAZESTATE_CPU		(0x20)									/* CPU対戦中（MAZESTATE_VS も立つ。空いている側の席をCPUが受け持ち、その側は dwChar=MAZE_NOCHAR・byHasName=0。byCpuLevel が強さ。CPUの手番は byTimeLeft=0） */
#define MAZE_NOCHAR			((DWORD)0xFFFFFFFF)						/* dwChar の無効値（その側に誰も座っていない） */
#define MAZEPARA_WALL_MAX	(12)									/* 置かれた壁の最大数（MAZE_WALL_MAX と同じ。1 人 6 枚×2） */
#pragma pack(push, 1)
typedef struct _MAZEWALLPARA {
	BYTE		byX;												/* 壁の交点の列（0〜5） */
	BYTE		byY;												/* 壁の交点の行（0〜5） */
	BYTE		byOrient;											/* 0=横壁（x〜x+1 列の y 行と y+1 行の境目）・1=縦壁（y〜y+1 行の x 列と x+1 列の境目） */
	BYTE		byOwner;											/* 置いたプレイヤー（0 / 1。壁の絵の色分け用） */
} MAZEWALLPARA, *PMAZEWALLPARA;
typedef struct _CMDPARA_MAZESTATE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byKind;												/* MAZEKIND_* */
	BYTE		byState;											/* MAZESTATE_* のビット */
	BYTE		byTurn;												/* 今の手番のプレイヤー（0 / 1。プレイヤー番号＝席の番号。ひとり練習では座っている人の側） */
	signed char	cWinner;											/* 勝者（0 / 1。-1 なら未決着） */
	BYTE		byPosX[2];											/* 2 匹のコマの列（0〜6）。[0]=プレイヤー 0（席 1・下側スタート）・[1]=プレイヤー 1（席 2・上側スタート） */
	BYTE		byPosY[2];											/* 2 匹のコマの行（0〜6） */
	BYTE		byWallLeft[2];										/* 各自の壁の残り枚数 */
	BYTE		byWallCount;										/* 置かれた壁の数（0〜MAZEPARA_WALL_MAX） */
	MAZEWALLPARA	aWall[MAZEPARA_WALL_MAX];						/* 置かれた壁（置いた順。byWallCount 個だけ有効） */
	short		sBoardX;											/* 盤の左上（マップのドット座標。10×10 タイル＝320×320 ドット。台の座標とサブゲーム情報から決める） */
	short		sBoardY;
	DWORD		dwNpc;												/* 台NPCのテーブルID（盤を見分ける印。受け取る側は台ごとに盤を覚える） */
	DWORD		dwChar[2];											/* 2 人分の座っているキャラのテーブルID。[0]=席 1（プレイヤー 0）・[1]=席 2（プレイヤー 1）。座っていない側は MAZE_NOCHAR。
																			   受け取った本人がどちらの席かは、自分のテーブルIDがどちらにあるかで分かる（MAZESTATE_SEAT は座っているかだけ） */
	WORD		wFloor[2];											/* 床に使うマップパーツID（市松の A・B。B が 0 なら A だけの単色。両方 0 ならコード描画。サブゲーム情報の床A・床B） */
	WORD		wGap;												/* 壁の通り道（隙間）の地に使うマップパーツID（0 ならコード描画。サブゲーム情報の隙間） */
	/* ここから 2 人対戦用（旧クライアントは後ろを無視する。ひとり練習・待機中は byCount・byTimeLeft・byTimeouts が 0） */
	BYTE		byCount;											/* 対戦開始までのカウントダウン残り秒（3・2・1。0=カウントダウン中でない。0 以外の間は MAZESTATE_COUNT も立つ。この間は操作できない） */
	BYTE		byTimeLeft;											/* 手番の人の残り秒（対戦中でカウントダウン・勝ち表示中でない時だけ 30〜1。0=出さない）。1 秒ごとにサーバーが FULL を送り直す */
	BYTE		byTimeouts[2];										/* 各プレイヤーの連続時間切れ回数（0〜2。3 回で不戦敗。手を指すと 0 に戻る） */
	BYTE		byHasName[2];										/* 各席に名前を出せる人がいるか（1=dwChar[i] のキャラがいる・0=空席） */
	DWORD		dwTurnChar;											/* 手番の人のキャラのテーブルID（その席が空なら MAZE_NOCHAR。残り秒を出す相手の見分けに使う） */
	BYTE		byCpuLevel;											/* この台のCPU強さ（0=CPUなしの台・1=よわい・2=ふつう・3=つよい。待機中の台にも入る。CPU対戦中かは MAZESTATE_CPU） */
	short		sSeatX[2];											/* 席 1・席 2 の座る場所（マップのタイル座標。クライアントが S キーで座れる場所か調べるのに使う。台の設定は送らない） */
	short		sSeatY[2];
	WORD		wCpuGrpID;											/* CPUのコマに使うキャラ画像（NPCの wGrpID と同じ意味。0=今までの色付きの丸。台のサブゲーム情報の wCpuGrpID） */
	char		szCpuName[MAX_CHARNAMEBUF];							/* CPUの名前表示（空ならクライアントは「CPU」） */
} CMDPARA_MAZESTATE, *PCMDPARA_MAZESTATE;
/* CMD_MAZEKEY の中身（クライアント→サーバー。使わない欄は 0） */
typedef struct _CMDPARA_MAZEKEY {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byAct;												/* MAZEACT_* */
	BYTE		byDir;												/* MAZEACT_MOVE の向き（0=上 1=下 2=左 3=右） */
	BYTE		byX;												/* MAZEACT_WALL の交点の列（0〜5） */
	BYTE		byY;												/* MAZEACT_WALL の交点の行（0〜5） */
	BYTE		byOrient;											/* MAZEACT_WALL の向き（0=横 1=縦） */
} CMDPARA_MAZEKEY, *PCMDPARA_MAZEKEY;
#pragma pack(pop)
/* SBOじゃん（台詞が "@j<コイン番号>,<枚数>,<CPUの強さ>" の台NPCが卓の中心。盤面ロジックは common/Janjan.h。
   段階 1 は人間 1 人＋CPU 3 人。CMD_JANSTATE は、座っている人・卓の近くにいる人（観戦。席が空の待機中の卓も）に、受取人ごとに作って送る） */
/* CMDPARA_JANKEY の byAct（クライアント→サーバー。反則・手番外は黙って捨てられる） */
#define JAN_ACT_LEAVE		(0)										/* 席を立つ */
#define JAN_ACT_DISCARD		(1)										/* 牌を捨てる（byParam=牌id） */
#define JAN_ACT_TSUMO		(2)										/* ツモ上がり */
#define JAN_ACT_RON			(3)										/* ロン */
#define JAN_ACT_SOROI		(4)										/* そろいで鳴く */
#define JAN_ACT_GUMI		(5)										/* 組そろいで鳴く（byParam=CMDPARA_JANSTATE の abyGumi の添字） */
#define JAN_ACT_PASS		(6)										/* 見送る（鳴き・ロンの待ちを飛ばす） */
#define JAN_ACT_START		(7)										/* 募集中に今すぐ開始する（開始役だけ。空席は CPU） */
/* CMDPARA_JANSTATE の byKind */
#define JANSTATE_NONE		(0)										/* 消す（席を立った・片付いた・離れた。クライアントは卓の絵を消す） */
#define JANSTATE_HELP		(2)										/* 役の一覧（遊び方）を開かせる（S キーで座れなかった時にサーバーが送る。dwNpc 以外は見ない） */
#define JANSTATE_STATE		(1)										/* 卓の状態（全体。毎回これで上書きする） */
#define JANSTATE_ROLES		(3)										/* 役表（CMDPARA_JANROLES。別の長さの通信。卓の状態を送った直後に、受取人がまだ持っていない・変わった時だけ送る。NONE で捨てる） */
/* CMDPARA_JANSTATE の byIdle のビット */
#define JANIDLE_ON			(0x01)									/* 待機（席に誰もいない空卓） */
#define JANIDLE_SEAT		(0x02)									/* 受取人が座る場所のマスに立っている（待機の卓で、本人にだけ付く） */
#define JANIDLE_FREE		(0x04)									/* この台は無料（SEAT と一緒に付く） */
/* CMDPARA_JANSTATE の byPhase（卓の進行） */
#define JANPHASE_IDLE		(0)										/* 待機（空卓） */
#define JANPHASE_PLAY		(1)										/* 進行中 */
#define JANPHASE_OVER		(2)										/* 終局表示（全員の手牌が表。dwLimitMs＝席を立たせるまでの残り（受取人全員に）。クライアントは JANJAN_OVER_MS からの経過で、上がりの宣言→手牌と組の公開の順に見せる） */
#define JANPHASE_RECRUIT	(3)										/* 参加募集中（最初の人が座ってから開始まで。dwLimitMs=開始までの残り。手牌は空。席の byState は座っている人だけ HUMAN・ほかは EMPTY） */
#define JANPHASE_DEAL		(4)										/* 配牌の演出中（手牌を裏→表の順に見せる。dwLimitMs＝演出の残り（受取人全員に）。サーバーは手番を進めない。旧クライアントは未知の値を「進行中で手牌なし」として扱う） */
/* CMDPARA_JANSTATE の byCanAct のビット（受取人が今できる操作） */
#define JAN_CAN_TSUMO		(0x01)
#define JAN_CAN_RON			(0x02)
#define JAN_CAN_SOROI		(0x04)
#define JAN_CAN_GUMI		(0x08)
#define JAN_CAN_PASS		(0x10)
#define JAN_CAN_START		(0x20)									/* 募集中の開始役（その卓で最初に座った人）本人にだけ立つ。決定で JAN_ACT_START を送れる */
/* JANSEATWIRE の byState */
#define JANSEAT_EMPTY		(0)										/* 空席 */
#define JANSEAT_HUMAN		(1)										/* 人間 */
#define JANSEAT_CPU			(2)										/* CPU */
#define JAN_TILE_HIDDEN		(0xFF)									/* 手牌の裏（見えない牌）／byLastTile のなし */
#define JAN_NAME_LEN		(32)									/* 席名の欄（終端含むバイト数。UTF-8） */
#define JAN_HAND_WIRE		(9)										/* 手牌の欄（配牌 8 枚＋引いた牌 1 枚） */
#define JAN_MELD_WIRE		(2)										/* 鳴いた組の欄 */
#define JAN_RIVER_WIRE		(32)									/* 捨て牌の欄 */
#define JAN_GUMI_WIRE		(4)										/* 組そろい・役表の組の選び方の欄（役表の組が先・点数が高い順） */
#pragma pack(push, 1)
typedef struct _JANMELDWIRE {
	BYTE		byKind;												/* JANJAN_MELD_*（0=そろい 1=組そろい） */
	BYTE		abyTile[3];											/* 牌id（昇順） */
} JANMELDWIRE;
typedef struct _JANSEATWIRE {
	BYTE		byState;											/* JANSEAT_*（0=空 1=人間 2=CPU） */
	char		szName[JAN_NAME_LEN];								/* 席名（UTF-8。\0 終端。人間=キャラ名・CPU=「CPU1」〜） */
	short		sScore;												/* 得点 */
	BYTE		byHandNum;											/* 手牌の枚数（隠した牌。引いた牌を含む） */
	BYTE		abyHand[JAN_HAND_WIRE];								/* 牌id。見せない牌は 0xFF（裏）。引いた牌は最後 */
	BYTE		byMeldNum;											/* 鳴いた組の数 */
	JANMELDWIRE	aMeld[JAN_MELD_WIRE];
	BYTE		byRiverNum;											/* 捨て牌の数 */
	BYTE		abyRiver[JAN_RIVER_WIRE];							/* 捨て牌（捨てた順。鳴かれた牌は抜ける） */
} JANSEATWIRE;
typedef struct _CMDPARA_JANSTATE {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwNpc;												/* 台NPCのテーブルID（卓を見分ける印。受け取る側は卓ごとに状態を覚える） */
	BYTE		byKind;												/* JANSTATE_* */
	BYTE		byMySeat;											/* 受取人が座っている席（0〜3）。座っていなければ 0xFF（観戦・待機の卓） */
	BYTE		byIdle;												/* JANIDLE_* のビット */
	BYTE		byPhase;											/* JANPHASE_* */
	BYTE		byTurn;												/* 手番の席（0〜3） */
	BYTE		byLogicPhase;										/* JANJAN_PHASE_*（0=引く番 1=捨てる番 2=終局） */
	BYTE		byPileLeft;											/* 山の残り枚数 */
	BYTE		byResult;											/* JANJAN_RESULT_*（0=続行 1=上がり 2=流局） */
	BYTE		byWinner;											/* 上がった席（byResult=1 の時） */
	BYTE		byWinHow;											/* JANJAN_HOW_*（0=ツモ 1=ロン） */
	WORD		wWinPoint;											/* 上がりで入った点数（byResult=1 の時。役表の組の合計・なければ 1） */
	BYTE		abyWinRole[3];										/* 上がりの組のうち役表の組の行番号＋1（0=なし。順不同。役表は JANSTATE_ROLES で届く） */
	BYTE		byCanAct;											/* 受取人が今できる操作（JAN_CAN_* のビット） */
	BYTE		byGumiNum;											/* 組そろい・役表の組の選び方の数（受取人が鳴ける時だけ。最大 JAN_GUMI_WIRE） */
	BYTE		abyGumi[JAN_GUMI_WIRE][2];							/* 組そろい・役表の組で手牌から出す 2 枚（牌id。CMDPARA_JANKEY の byParam はこの添字） */
	BYTE		byLastSeat;											/* 直前に捨てた席 */
	BYTE		byLastTile;											/* 直前に捨てた牌（まだロン・鳴きの対象の牌だけ。なければ 0xFF） */
	int			nFieldX;											/* 卓の左上（マップのドット座標。7×7 マスの左上） */
	int			nFieldY;
	DWORD		dwLimitMs;											/* 受取人本人の待ち残り(ms)。待ちが無ければ 0（送った時点の値。クライアントは自分で減らす） */
	JANSEATWIRE	aSeat[4];
} CMDPARA_JANSTATE, *PCMDPARA_JANSTATE;
/* CMD_JANSTATE（byKind=JANSTATE_ROLES）の中身：卓の役表。byCmd・dwNpc・byKind は CMDPARA_JANSTATE と同じ位置（長さで見分ける） */
typedef struct _CMDPARA_JANROLES {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwNpc;												/* 台NPCのテーブルID */
	BYTE		byKind;												/* JANSTATE_ROLES */
	BYTE		byRoleNum;											/* 役表の行の数（0〜JANJAN_ROLE_MAX。0＝役表なし） */
	JANJANROLE	aRole[JANJAN_ROLE_MAX];								/* 役表（丸めた後の値） */
} CMDPARA_JANROLES, *PCMDPARA_JANROLES;
/* CMD_JANKEY の中身（クライアント→サーバー。dwTblID は本人のキャラのテーブルID） */
typedef struct _CMDPARA_JANKEY {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwTblID;											/* 本人のキャラのテーブルID */
	BYTE		byAct;												/* JAN_ACT_* */
	BYTE		byParam;											/* DISCARD=牌id・GUMI=選んだ組の番号（abyGumi の添字） */
} CMDPARA_JANKEY, *PCMDPARA_JANKEY;
/* CMD_BOTDECLARE の中身（クライアント→サーバー。byCmd だけの 1 バイト。誰が送ったかは接続で決まるので、本人の番号などは持たない） */
typedef struct _CMDPARA_BOTDECLARE {
	BYTE		byCmd;												/* コマンドID(CMD_BOTDECLARE) */
} CMDPARA_BOTDECLARE, *PCMDPARA_BOTDECLARE;
#pragma pack(pop)

/* 並べ替えの対象(CMDPARA_SORTITEM の byTarget) */
enum {
	SORTITEMTARGET_MYITEM = 0,									/* 手持ちの道具 */
	SORTITEMTARGET_LEAVE,										/* 預かり所 */
	SORTITEMTARGET_MAGIC,										/* 覚えている特技（種類順=使える場面→効果→消費Mana） */
};

/* 並べ替えの方法(CMDPARA_SORTITEM の byMode) */
enum {
	SORTITEMMODE_SWAP = 1,										/* byNo1 番目と byNo2 番目を入れ替える */
	SORTITEMMODE_TYPE,											/* 種類順 */
	SORTITEMMODE_NAME,											/* 50音順 */
};

#pragma pack(push, 1)
/* 道具欄・預かり所の並べ替え（クライアント→サーバー） */
typedef struct _CMDPARA_SORTITEM {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byTarget;											/* 対象(SORTITEMTARGET_*) */
	BYTE		byMode;												/* 方法(SORTITEMMODE_*) */
	BYTE		byNo1;												/* 入れ替える1つ目の番号（SWAP） */
	BYTE		byNo2;												/* 入れ替える2つ目の番号（SWAP） */
	DWORD		dwTblID;											/* 本人のテーブルID */
} CMDPARA_SORTITEM, *PCMDPARA_SORTITEM;
#pragma pack(pop)

/* 預かり所の品を手放す方法(CMDPARA_LEAVEITEMDISPOSE の byMode) */
enum {
	LEAVEDISPOSE_SELL = 0,										/* 売る（店の買い取りと同じ 価値の1/4、最低1） */
	LEAVEDISPOSE_DROP,											/* 捨てる */
	LEAVEDISPOSE_TAKE,											/* 引き取る（個数入力の窓だけで使う。通信には載せない） */
	LEAVEDISPOSE_BUY,											/* お店で買う（個数入力の窓だけで使う。通信には載せない） */
};

/* 預かり所の品を個数を指定して引き取る（クライアント→サーバー）
   先頭は CMDPARA_DATA3 と同じ並び。個数が付かない古い形（CMDPARA_DATA3 の大きさ）は1個として扱う */
typedef struct _CMDPARA_LEAVEITEMTAKE {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwData;												/* 預かり所の何番目か */
	DWORD		dwCount;											/* 引き取る個数 */
} CMDPARA_LEAVEITEMTAKE, *PCMDPARA_LEAVEITEMTAKE;

#pragma pack(push, 1)
/* 預かり所の品を引き取らずに売る・捨てる（クライアント→サーバー） */
typedef struct _CMDPARA_LEAVEITEMDISPOSE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byMode;												/* 方法(LEAVEDISPOSE_*) */
	BYTE		byNo;												/* 預かり所の何番目か */
	BYTE		byCount;											/* 個数 */
	WORD		wItemID;											/* 品のID（番号がずれていないかの確かめ用） */
	DWORD		dwTblID;											/* 本人のテーブルID */
} CMDPARA_LEAVEITEMDISPOSE, *PCMDPARA_LEAVEITEMDISPOSE;
#pragma pack(pop)

/* NPCの巡回ルート(CMD_NPCROUTE)のサブコマンド */
enum {
	NPCROUTE_REQ = 0,											/* dwMapID のマップの巡回できるNPCのルートを要求（クライアント→サーバー） */
	NPCROUTE_INFO,												/* 1体ぶんのルート通知（サーバー→クライアント） */
	NPCROUTE_INFOEND,											/* 一覧の終わり（サーバー→クライアント） */
	NPCROUTE_SET,												/* 1体ぶんのルートを保存（クライアント→サーバー。道しるべ0個で巡回をやめる） */
	NPCROUTE_RESULT,											/* 保存結果（サーバー→クライアント。成功なら byResult=1、失敗なら szMsg にエラー文） */
};

#define MAX_NPCROUTEMSG		200										/* NPCの巡回のエラー文の大きさ（UTF-8） */

#pragma pack(push, 1)
/* NPCの巡回ルート（送受信とも同じ形。「元に戻す」にもこの形で記録する） */
typedef struct _CMDPARA_NPCROUTE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* サブコマンド(NPCROUTE_*) */
	BYTE		byResult;											/* 結果（RESULT: 1=保存した 0=保存できなかった） */
	DWORD		dwMapID;											/* マップID */
	DWORD		dwTblID;											/* テーブルID（サーバーの g_aCharInfo の番号） */
	BYTE		byRouteCount;										/* 道しるべ数 */
	BYTE		byRouteMode;										/* 回り方(NPCROUTEMODE_*) */
	BYTE		byRouteWait;										/* 各道しるべで止まる秒数 */
	BYTE		abyRouteX[MAX_NPCROUTE];							/* 道しるべ(横) */
	BYTE		abyRouteY[MAX_NPCROUTE];							/* 道しるべ(縦) */
	char		szMsg[MAX_NPCROUTEMSG];								/* エラー文（UTF-8。RESULT） */
} CMDPARA_NPCROUTE, *PCMDPARA_NPCROUTE;
#pragma pack(pop)

#pragma pack(push, 1)
/* 町転送の行き先一覧（サーバー→本人。ログイン時と復活位置を記録した時）
   0 番目は今の復活位置、1 番目からは行き先帳の町（新しく記録した順・復活位置の町は除く）。
   選べるのは先頭から TOWNWARP_SLOT(レベル) 個まで（クライアントとサーバーで同じ数え方） */
typedef struct _CMDPARA_TOWNWARP {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCount;											/* 行き先の数 */
	DWORD		adwMapID[MAX_TOWNWARP + 1];							/* マップID */
	char		aszName[MAX_TOWNWARP + 1][MAX_TOWNWARPNAME];		/* 町の名前（UTF-8） */
} CMDPARA_TOWNWARP, *PCMDPARA_TOWNWARP;
#pragma pack(pop)

/* マップ情報通知 */
typedef struct _CMDPARA_MAPINFO {
	BYTE		byCmd;												/* コマンドID */
	MAPINFO		MapInfo;											/* マップ情報 */
} CMDPARA_MAPINFO, *PCMDPARA_MAPINFO;

/* マップパーツ情報通知 */
typedef struct _CMDPARA_MAPPARTSINFO {
	BYTE		byCmd;												/* コマンドID */
	WORD		wCount;												/* データ数 */
} CMDPARA_MAPPARTSINFO, *PCMDPARA_MAPPARTSINFO;

#pragma pack(push, 1)
/* キャラ座標通知 */
typedef struct _CMDPARA_CHARPOS {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwMapID;											/* マップID */
	BYTE		byX;												/* X座標 */
	BYTE		byY;												/* Y座標 */
	BYTE		byDirection;										/* 向き */
	BYTE		byFlg;												/* フラグ */
} CMDPARA_CHARPOS, *PCMDPARA_CHARPOS;

#define FLGCHARPOS_BOW 0x02
#define FLGCHARPOS_BOWLAUNCH 0x04
/* 弓が接触した敵の CHARPOS。射手本人だけへ送り、既存ヘッダーを使う。 */
#define FLGCHARPOS_BOWHIT 0x08
typedef struct _BOWFLIGHTINFO {
	int nStartX, nStartY, nEndX, nEndY;
	DWORD dwDuration, dwElapsed;
} BOWFLIGHTINFO;
#pragma pack(pop)

/* キャラ情報要求 */
typedef struct _CMDPARA_CHARINFOREQ {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwTblIDReq;											/* 要求するプレイヤーID */
} CMDPARA_CHARINFOREQ, *PCMDPARA_CHARINFOREQ;

/* 発言通知 */
typedef struct _CMDPARA_SPEECH {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	WORD		wSize;												/* 文字数 */
	BYTE		byType;												/* 配信種別 */
	COLORREF	color;												/* 色 */
} CMDPARA_SPEECH, *PCMDPARA_SPEECH;

/* オンライン数通知 */
typedef struct _CMDPARA_ONLINE {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byAdmin;											/* 管理人数 */
	DWORD		dwData;												/* オンライン数 */
} CMDPARA_ONLINE, *PCMDPARA_ONLINE;

/* マップ書き換え */
typedef struct _CMDPARA_CHGMAP {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwID;												/* マップID */
	WORD		wMap;												/* 書き換えデータ */
	int			nX;													/* X座標 */
	int			nY;													/* Y座標 */
} CMDPARA_CHGMAP, *PCMDPARA_CHGMAP;

/* マップ幅増減 */
typedef struct _CMDPARA_ADDDELMAP {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwID;												/* マップID */
	BYTE		byType;												/* 0～3:追加 4～7:削除 */
	BYTE		byCount;											/* 幅 */
} CMDPARA_ADDDELMAP, *PCMDPARA_ADDDELMAP;

/* イベント情報追加要求 */
typedef struct _CMDPARA_EVENT {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	int			nData;												/* データ */
	DWORD		dwID;												/* マップID */
	DWORD		dwX;												/* 指定座標(X) */
	DWORD		dwY;												/* 指定座標(Y) */
} CMDPARA_EVENT, *PCMDPARA_EVENT;

/* イベント情報更新 */
typedef struct _CMDPARA_CHGEVENT {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwID;												/* マップID */
	DWORD		dwDataID;											/* イベントID */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
	BYTE		byType;												/* 種別 */
	PVOID		pData;												/* データ */
} CMDPARA_CHGEVENT, *PCMDPARA_CHGEVENT;

/* BGM変更（番号が 1 バイトに収まらないので WORD で送る） */
typedef struct _CMDPARA_CHGBGM {
	BYTE		byCmd;												/* コマンドID */
	WORD		wBGM;												/* 音楽ID(0=止める) */
} CMDPARA_CHGBGM, *PCMDPARA_CHGBGM;

/* マップ情報更新 */
typedef struct _CMDPARA_CHGMAPINFO {
	BYTE		byCmd;												/* コマンドID */
	WORD		wBGM;												/* 音楽ID */
	BYTE		byFlg;												/* 各フラグ */
	BYTE		byLightLevel;										/* 明るさレベル */
	BYTE		byWeather;											/* 天候 */
	DWORD		dwID;												/* マップID */
	int			nStartX;											/* 初期位置(X) */
	int			nStartY;											/* 初期位置(Y) */
	int			nEntranceX;											/* 入り口(X) */
	int			nEntranceY;											/* 入り口(Y) */
	COLORREF	clChg;												/* 色変換 */
	BYTE		byDarkAreaCount;									/* 暗くする範囲の数 */
	MAPDARKAREA	aDarkArea[MAX_MAPDARKAREA];							/* 暗くする・暗くしない範囲 */
	BYTE		byLightCount;										/* 光源の数 */
	MAPLIGHT	aLight[MAX_MAPLIGHT];								/* 光源 */
	BYTE		byPartsLightCount;									/* パーツの灯りの上書きの数 */
	MAPPARTSLIGHT	aPartsLight[MAX_MAPPARTSLIGHT];					/* パーツの灯りの上書き（このマップだけ） */
	BYTE		byViewRange;										/* 見える範囲(マス。0=制限なし) */
	WORD		wViewHideParts;										/* 見えない所に描くパーツ(0=黒) */
	BYTE		byTimeZone;											/* 時間帯(MAPTIMEZONE_) */
	BYTE		bySeason;											/* 季節(MAPSEASON_) */
	BYTE		bySeasonPartsCount;									/* 季節のパーツ置き換えの数 */
	MAPSEASONPARTS	aSeasonParts[MAX_MAPSEASONPARTS];				/* 季節のパーツ置き換え表 */
	BYTE		byPartsAmbientCount;								/* パーツの音の上書きの数 */
	MAPPARTSAMBIENT	aPartsAmbient[MAX_MAPPARTSAMBIENT];				/* パーツの音の上書き */
	BYTE		byAmbientSrcCount;									/* 音源の数 */
	MAPAMBIENTSRC	aAmbientSrc[MAX_MAPAMBIENTSRC];					/* マスに置く音源 */
	BYTE		byAmbientBase;										/* マップ全体の薄い音の種類 */
	BYTE		byAmbientBaseVol;									/* その音量 */
} CMDPARA_CHGMAPINFO, *PCMDPARA_CHGMAPINFO;

/* イベント座標通知 */
typedef struct _CMDPARA_EVENTPOS {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwCount;											/* データ数 */
} CMDPARA_EVENTPOS, *PCMDPARA_EVENTPOS;

/* 名前と性別更新 */
typedef struct _CMDPARA_NAMESEX {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		bySex;												/* 性別 */
	char		szName[MAX_CHARNAMEBUF];							/* キャラ名 */
} CMDPARA_NAMESEX, *PCMDPARA_NAMESEX;

/* マップ移動 */
typedef struct _CMDPARA_MAPMOVE {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwX;												/* 移動先X座標 */
	DWORD		dwY;												/* 移動先Y座標 */
	DWORD		dwMapID;											/* マップID */
	BYTE		byEfect;											/* エフェクト種類 */
} CMDPARA_MAPMOVE, *PCMDPARA_MAPMOVE;

/* キャラ押して要求 */
typedef struct _CMDPARA_CHARPUSH {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwTblIDPush;										/* 押すキャラのテーブルID */
} CMDPARA_CHARPUSH, *PCMDPARA_CHARPUSH;

/* アカウント追加 */
typedef struct _CMDPARA_ACCADD {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwTblID;											/* テーブルID */
	char		szAcc[MAX_ACCNAME];									/* アカウント名 */
	char		szPas[MAX_ACCNAME];									/* パスワード */
} CMDPARA_ACCADD, *PCMDPARA_ACCADD;

/* エフェクト情報通知 */
typedef struct _CMDPARA_CHGEFC {
	BYTE		byCmd;												/* コマンドID */
	WORD		wData;												/* データ */
//以下エフェクト情報
} CMDPARA_CHGEFC, *PCMDPARA_CHGEFC;

/* 吹き出し情報通知 */
typedef struct _CMDPARA_CHGCEF {
	BYTE		byCmd;												/* コマンドID */
	WORD		wCount;												/* データ数 */
} CMDPARA_CHGCEF, *PCMDPARA_CHGCEF;

/* アイテム情報更新 */
typedef struct _CMDPARA_CHGITEM {
	BYTE		byCmd;												/* コマンドID */
	char		szName[MAX_ITEMNAME];								/* アイテム名 */
	BYTE		byType;												/* 種別 */
	BYTE		byData;												/* 付加データ */
	BYTE		byFlg;												/* フラグ */
	BYTE		bySound;											/* 使った時に鳴らす音 */
	BYTE		bySexDistinction;									/* 性別による種別 */
	BYTE		byEraseProbability;									/* 無くなる確率 */
	WORD		wGrpID;												/* グラフィックID */
	DWORD		dwGold;												/* 値段 */
	DWORD		dwID;												/* アイテムID */
	PVOID		pData;												/* 詳細情報 */
	LPSTR		pMsg;												/* 使った時のメッセージ */
} CMDPARA_CHGITEM, *PCMDPARA_CHGITEM;

/* 所持アイテム情報 */
typedef struct _CMDPARA_CHARITEM {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	WORD		waItem[MAX_MYITEM];									/* 所持アイテム */
	WORD		waEqu[MAX_EQUTYPE];									/* 装備品 */
	WORD		waImportant[MAX_IMPORTANT];							/* 大事な物の欄（サーバー→本人のみ。クライアントから送られた分は使わない） */
} CMDPARA_CHARITEM, *PCMDPARA_CHARITEM;

/* サーバー情報 */
typedef struct _CMDPARA_SVRINFO {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwTime;												/* 稼動時間 */
	DWORD		dwMapCount;											/* 処理マップ数 */
	DWORD		dwCharCount;										/* 処理キャラ数 */
} CMDPARA_SVRINFO, *PCMDPARA_SVRINFO;

/* マップ内キャラ数通知 */
typedef struct _CMDPARA_MAPCHARINFO {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwCountPC;											/* PC数 */
	DWORD		dwCountNPC;											/* NPC数 */
} CMDPARA_MAPCHARINFO, *PCMDPARA_MAPCHARINFO;

/* 色設定 */
typedef struct _CMDPARA_NAMECOLOR {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	COLORREF	clName;												/* 名前の色 */
	COLORREF	clSpeech;											/* 発言の色 */
} CMDPARA_NAMECOLOR, *PCMDPARA_NAMECOLOR;

/* 店情報 */
typedef struct _CMDPARA_SHOP {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byID;												/* 店ID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		byCountItem;										/* 売り物数 */
	WORD		awItem[MAX_SHOPITEM];								/* 売り物 */
	LPSTR		apMsg[MAX_SHOPMSG];									/* メッセージへのポインタテーブル */
} CMDPARA_SHOP, *PCMDPARA_SHOP;

/* ステータス通知 */
typedef struct _CMDPARA_CHARSTATUS {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		bySaveFlg;											/* 保存用フラグ */
	BYTE		byPW;												/* 力 */
	BYTE		byDEX;												/* 素早さ */
	BYTE		byST;												/* 体力 */
	BYTE		byIT;												/* 賢さ */
	BYTE		byLK;												/* 運のよさ */
	BYTE		byNpcType;											/* NPC移動種別 */
	BYTE		byJOB;												/* 職業 */
	BYTE		byLevel;											/* レベル */
	BYTE		byDrunkPoint;										/* 酔いポイント */
	BYTE		byDrunkLV;											/* 酔いレベル */
	BYTE		byDropProbability;									/* ドロップ率 */
	BYTE		abyMagic[MAX_USEMAGIC];								/* 呪文 */
	char		chAttrFire;											/* 属性(火) */
	char		chAttrWater;										/* 属性(水) */
	char		chAttrWind;											/* 属性(風) */
	char		chAttrEarth;										/* 属性(土) */
	char		chAttrLight;										/* 属性(光) */
	char		chAttrDark;											/* 属性(闇) */
	WORD		wAT;												/* 攻撃力 */
	WORD		wDF;												/* 守備力 */
	WORD		wMaxHP;												/* 最大HP */
	WORD		wHP;												/* HP */
	WORD		wMaxMana;											/* 最大Mana */
	WORD		wMana;												/* Mana */
	WORD		wDFMagic;											/* 魔法防御 */
	WORD		waEqu[MAX_EQUTYPE];									/* 装備品 */
	DWORD		dwGold;												/* 所持金 */
	DWORD		dwExp;												/* 経験値 */
} CMDPARA_CHARSTATUS, *PCMDPARA_CHARSTATUS;

/* ステータス通知(HPのみ) */
typedef struct _CMDPARA_CHARSTATUSHP {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCharState;										/* キャラ状態 */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	WORD		wHP;												/* HP */
} CMDPARA_CHARSTATUSHP, *PCMDPARA_CHARSTATUSHP;

/* ステータス通知(HPとMANA) */
typedef struct _CMDPARA_CHARSTATUSHPMANA {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCharState;										/* キャラ状態 */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	WORD		wHP;												/* HP */
	WORD		wMaxHP;												/* 最大HP */
	WORD		wMana;												/* Mana */
	WORD		wMaxMana;											/* 最大Mana */
} CMDPARA_CHARSTATUSHPMANA, *PCMDPARA_CHARSTATUSHPMANA;

/* 文字エフェクト追加 */
typedef struct _CMDPARA_ADDCHAREFC {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	COLORREF	color;												/* 表示色 */
	char		szMsg[MAX_LENCHAREFC];								/* 表示文字列 */
} CMDPARA_ADDCHAREFC, *PCMDPARA_ADDCHAREFC;

/* マップの時間帯・季節・環境音の切り替え通知（手動で切り替えた時に、そのマップにいる全員へ。MAPINFO の送り直しは画面が固まるので使わない） */
typedef struct _CMDPARA_MAPLOOK {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwMapID;											/* マップID */
	BYTE		byTimeZone;											/* 時間帯(MAPTIMEZONE_) */
	BYTE		bySeason;											/* 季節(MAPSEASON_) */
	BYTE		bySeasonPartsCount;									/* 季節のパーツ置き換えの数 */
	MAPSEASONPARTS	aSeasonParts[MAX_MAPSEASONPARTS];				/* 季節のパーツ置き換え表 */
	BYTE		byPartsAmbientCount;								/* パーツの音の上書きの数（環境音。時間帯・季節と同じ通知に載せる） */
	MAPPARTSAMBIENT	aPartsAmbient[MAX_MAPPARTSAMBIENT];				/* パーツの音の上書き */
	BYTE		byAmbientSrcCount;									/* 音源の数 */
	MAPAMBIENTSRC	aAmbientSrc[MAX_MAPAMBIENTSRC];					/* マスに置く音源 */
	BYTE		byAmbientBase;										/* マップ全体の薄い音の種類 */
	BYTE		byAmbientBaseVol;									/* その音量 */
} CMDPARA_MAPLOOK, *PCMDPARA_MAPLOOK;

/* マップ色変換 */
typedef struct _CMDPARA_CHGMAPCOLOR {
	BYTE		byCmd;												/* コマンドID */
	DWORD		dwMapID;											/* マップID */
	COLORREF	color;												/* 変換色 */
} CMDPARA_CHGMAPCOLOR, *PCMDPARA_CHGMAPCOLOR;

/* 取り引き情報 */
typedef struct _CMDPARA_TRADEINFO {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byMode;												/* 状態 */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		bySum;												/* チェックサム */
	WORD		waItem[MAX_MYITEM];									/* アイテム */
	DWORD		dwGold;												/* 金額 */
} CMDPARA_TRADEINFO, *PCMDPARA_TRADEINFO;

/* 取り引き決定 */
typedef struct _CMDPARA_TRADEPROC {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySum1;												/* チェックサム1 */
	BYTE		bySum2;												/* チェックサム2 */
	DWORD		dwTblID1;											/* テーブルID1 */
	DWORD		dwTblID2;											/* テーブルID2 */
	WORD		waItem1[MAX_MYITEM];								/* アイテム1 */
	WORD		waItem2[MAX_MYITEM];								/* アイテム2 */
	DWORD		dwGold1;											/* 金額1 */
	DWORD		dwGold2;											/* 金額2 */
} CMDPARA_TRADEPROC, *PCMDPARA_TRADEPROC;

/* アカウント検索 */
typedef struct _CMDPARA_ACCSEARCH {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byMode;												/* 検索モード */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblIDStart;										/* 検索開始テーブルID */
	char		szName[MAX_CHARNAMEBUF];							/* キャラ名 */
} CMDPARA_ACCSEARCH, *PCMDPARA_ACCSEARCH;

/* サーバー情報アップロード情報 */
typedef struct _SERVERINFOUPLOADINFO {
	char		szServerName[MAX_PATH];								/* サーバー名 */
	char		szAccount[32];										/* アカウント名 */
	char		szPassword[32];										/* パスワード */
	char		szDirectory[MAX_PATH];								/* アップ先ディレクトリ */
} SERVERINFOUPLOADINFO, *PSERVERINFOUPLOADINFO;

/* メッセージコマンド */
typedef struct _CMDPARA_MSGCMD {
	BYTE		byCmd;												/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		byData;												/* データ */
	int			nData1;												/* パラメータ */
} CMDPARA_MSGCMD, *PCMDPARA_MSGCMD;

/* 仲間コマンド */
typedef struct _CMDPARA_PARTYCMD {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byCmdSub;											/* 仲間コマンドID */
	BYTE		byData;												/* データ */
	DWORD		dwTblIDFrom;										/* コマンド送信元 */
	DWORD		dwTblIDTo;											/* コマンド送信先 */
} CMDPARA_PARTYCMD, *PCMDPARA_PARTYCMD;

/* 職業情報通知 */
typedef struct _CMDPARA_JOBINFO {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byID;												/* 職業ID */
/* 以下 CInfoJob::GetSendData の形（名前は可変長・レベルアップ情報） */
} CMDPARA_JOBINFO, *PCMDPARA_JOBINFO;

/* 魔法情報通知 */
typedef struct _CMDPARA_MAGICINFO {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byID;												/* 職業ID */
	char		szName[MAX_MAGICNAME];								/* 名前 */
	BYTE		byType;												/* 効果種別 */
	BYTE		byTypeInfoID;										/* 種別情報ID */
	BYTE		byUserInfo;											/* 利用者種別情報 */
	BYTE		byTarget;											/* 使用対象 */
	BYTE		byTargetType;										/* 発動種別 */
	BYTE		byTargetArea;										/* 発動範囲 */
	BYTE		byTargetCount;										/* 発動人数 */
	BYTE		byTargetEfectID;									/* エフェクト番号（相手） */
	BYTE		byUserEfectID;										/* エフェクト番号（利用者） */
	BYTE		byTime;												/* 詠唱時間(1で1秒10で10秒) */
	BYTE		byAttr;												/* 属性 */
	WORD		wData1;												/* 付加データ */
	WORD		wData2;												/* 付加データ */
	WORD		wData3;												/* 付加データ */
	WORD		wData4;												/* 付加データ */
	WORD		wMana;												/* 消費Mana */
	char		szExplain[MAX_MAGICEXPLAIN];						/* 説明文（古い版との互換のため最後に置く） */
	BYTE		byCancelCastOnMove;								/* 0=移動中は減速、1=移動で中断 */
} CMDPARA_MAGICINFO, *PCMDPARA_MAGICINFO;

/* 魔法利用者情報通知 */
typedef struct _CMDPARA_MAGICUSERINFO {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byID;												/* 利用者情報ID */
	BYTE		byCount;											/* 職業数 */
	char		szName[MAX_EQUNAME];								/* 名前 */
} CMDPARA_MAGICUSERINFO, *PCMDPARA_MAGICUSERINFO;

/* 装備職業情報通知 */
typedef struct _CMDPARA_EQUUSERINFO {
	BYTE		byCmd;												/* コマンドID */
	BYTE		byID;												/* 利用者情報ID */
	BYTE		byCount;											/* 職業数 */
	char		szName[MAX_EQUNAME];								/* 名前 */
} CMDPARA_EQUUSERINFO, *PCMDPARA_EQUUSERINFO;

/* パケット基底構造体 */
typedef struct _PACKETBASE {
	BYTE		byCmdMain;											/* コマンドID(メイン) */
	BYTE		byCmdSub;											/* コマンドID(サブ) */
} PACKETBASE, *PPACKETBASE;

/* キャラ系:状態通知 */
typedef struct _CMDPARA_CHAR_STATEINFO {
	BYTE		byCmdMain;											/* コマンドID(メイン) */
	BYTE		byCmdSub;											/* コマンドID(サブ) */
	DWORD		dwTblID;											/* 対象キャラのテーブルID */
	DWORD		dwTailTblID;										/* ついていっているキャラのテーブルID */
} CMDPARA_CHAR_STATEINFO, *PCMDPARA_CHAR_STATEINFO;

/* 以下サブゲーム用 */
/* 汎用データ１ */
typedef struct _SUBCMDPARA_DATA1 {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySubGameID;										/* サブゲームID */
	BYTE		byCmdSub;											/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		byData;												/* データ */
} SUBCMDPARA_DATA1, *PSUBCMDPARA_DATA1;

/* 汎用データ２ */
typedef struct _SUBCMDPARA_DATA2 {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySubGameID;										/* サブゲームID */
	BYTE		byCmdSub;											/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwData;												/* データ */
} SUBCMDPARA_DATA2, *PSUBCMDPARA_DATA2;

/* 汎用データ３ */
typedef struct _SUBCMDPARA_DATA3 {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySubGameID;										/* サブゲームID */
	BYTE		byCmdSub;											/* コマンドID */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	BYTE		byData1;											/* データ1 */
	BYTE		byData2;											/* データ2 */
} SUBCMDPARA_DATA3, *PSUBCMDPARA_DATA3;

/* サブゲーム(クライアント側)：爆弾ゲーム情報 */
typedef struct _SUBCMDPARA_BOMBINFO {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySubGameID;										/* サブゲームID */
	BYTE		byCmdSub;											/* コマンドID */
	BYTE		byID;												/* サブゲームID */
	BYTE		byGameTime;											/* 制限時間 */
	BYTE		byMaxBomb;											/* 最大設置数 */
	BYTE		byMaxFire;											/* 最大火力 */
	BYTE		byFlgGameNow	: 1;								/* 試合中？ */
	BYTE		byFlgUseBlock	: 1;								/* 壊れる壁使う／使わない */
	BYTE		byFlgUseItem	: 1;								/* アイテム使う／使わない */
	BYTE		byFlgProgress	: 1;								/* 途中参加あり？ */
	BYTE		byReserve		: 4;								/* 予約 */
	DWORD		dwTblIDGameMaster;									/* ゲームマスターのテーブルID */
	char		szGameMasterName[MAX_CHARNAMEBUF];					/* ゲームマスターの名前（サーバー→クライアントだけ使う。古い版でも読めるよう末尾に足した） */
} SUBCMDPARA_BOMBINFO, *PSUBCMDPARA_BOMBINFO;

/* 爆弾設置 */
typedef struct _CMDPARA_BOMBSETBOMB {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySubGameID;										/* サブゲームID */
	BYTE		byCmdSub;											/* コマンドID */
	BYTE		byNpcType;											/* NPC移動種別 */
	DWORD		pID;												/* プレイヤーID */
	DWORD		dwTblID;											/* テーブルID */
	DWORD		dwX;												/* X座標 */
	DWORD		dwY;												/* Y座標 */
} CMDPARA_BOMBSETBOMB, *PCMDPARA_BOMBSETBOMB;

/* 行動順序通知 */
typedef struct _CMDPARA_WARSELECTTURN {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySubGameID;										/* サブゲームID */
	BYTE		byCmdSub;											/* コマンドID */
	BYTE		byCount;											/* メンバー数 */
	char		aszName[MAX_SUBGAME_WARMEMBER][MAX_CHARNAMEBUF];	/* メンバー名 */
} CMDPARA_WARSELECTTURN, *PCMDPARA_WARSELECTTURN;

/* 魔法対象者一覧通知 */
typedef struct _CMDPARA_WARSELECTMAGICTARGET {
	BYTE		byCmd;												/* コマンドID */
	BYTE		bySubGameID;										/* サブゲームID */
	BYTE		byCmdSub;											/* コマンドID */
	BYTE		byCount;											/* メンバー数 */
	BYTE		byMagic;											/* 魔法 */
	char		aszName[MAX_SUBGAME_WARMEMBER][MAX_CHARNAMEBUF];	/* メンバー名 */
	BYTE		abyNo[MAX_SUBGAME_WARMEMBER];						/* 配列番号 */
} CMDPARA_WARSELECTMAGICTARGET, *PCMDPARA_WARSELECTMAGICTARGET;

/* Copyright(C)URARA-works 2003-2006 */

/* 音声ファイルで鳴る BGM の番号表（WORD・BOOL などの型が決まった後に読み込む） */
#include "BgmAudio.h"

/* 付与（接頭辞・接尾辞）と派生アイテムの引き方（ITEMINFO・ITEMAFFIXINFO が決まった後に読み込む） */
#include "ItemAffix.h"
