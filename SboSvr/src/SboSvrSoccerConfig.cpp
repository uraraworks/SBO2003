/* ========================================================================= */
/* ファイル名：	SboSvrSoccerConfig.cpp										 */
/* 概要：		サッカーの設定（サブゲーム情報 SUBGAMEID_SOCCER）の検証・保存形式・反映 */
/* 作成日：		2026/11/29													 */
/* ========================================================================= */
/* 仕様は SboSvrSoccerConfig.h と docs/soccer.md を参照 */
#include "include.h"
#include "Glbldata.h"
#include "CharProc/CharProcSOCCER.h"
#include "SboSvrSoccerTactic.h"
#include "SboSvrSoccerBrain.h"
#include "SboSvrSoccerConfig.h"
#include "SboSvrSoccerScript.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <map>

using DungeonGen::JVal;

/* ========================================================================= */
/* 実行側の今の値																 */
/* ========================================================================= */

namespace {

SOCCERCOURT					s_Court;										/* 今のコート（試合の間は変わらない） */
SOCCERENTRY					s_Entry;										/* 今の登場場所 */
SOCCERCOURT					s_CourtPending;									/* 保留中（次の試合開始で今の値になる） */
SOCCERENTRY					s_EntryPending;
bool						s_bPendingDirty = false;
bool						s_bInit = false;
int							s_nWinScore = SOCCER_WIN_SCORE;
DWORD						s_dwTimeLimitMs = SOCCER_TIME_LIMIT_MS;
BOOL						s_bNoticeFive = TRUE;
BOOL						s_bNoticeOne = TRUE;
/* 調整値の表（rules の項目名・既定・最小・最大。SOCCERTUNE_* の並び） */
struct TuneDef {
	const char	*pszKey;
	int			nDef, nMin, nMax;
	int			nBias;											/* 保存値 = 値 + nBias（0 を「未設定＝既定」と区別したい項目用。helperMode は 0 が有効な値なので 1 を足して持つ） */
};
const TuneDef s_aTuneDef[SOCCERTUNE_MAX] = {
	{"judgeMs",				320,	300,	5000,	0},				/* 膠着の「拍」の長さ（yieldBeats の基準）。選手の歩きの速さには効かない（歩きは stepMs。判断は常に細かく見て、1 歩の時刻が来た選手から動かす） */
	{"enterSec",			30,		5,		600,	0},
	{"lineupSec",			5,		2,		600,	0},				/* 整列の待ち。経路探索で歩くので、行けない時だけ時間切れの配置になる（短め） */
	{"leaveSec",			30,		5,		600,	0},
	{"stallSec",			20,		5,		600,	0},
	{"stalemateSec",		6,		2,		300,	0},
	{"stalemateRange",		2,		1,		10,		0},
	{"stalemateRestartSec",	20,		5,		600,	0},
	{"yieldBeats",			8,		1,		200,	0},
	{"restartMax",			5,		1,		99,		0},
	{"matchExtraSec",		240,	30,		3600,	0},
	{"resetAfterSec",		180,	30,		3600,	0},
	{"hearRange",			5,		1,		20,		0},
	{"helperMode",			1,		0,		1,		1},				/* 練習試合で人間が足りない側を味方 NPC で埋めるか（0=埋めない・1=埋める）。保存は 1 or 2 */
	{"helperLeaveSec",		10,		1,		600,	0},				/* 練習試合で、コートから人間が全員いなくなってから試合を終えるまでの秒数 */
	{"ballReturnSec",		12,		0,		60,		1},				/* ゴールのあと、ボールを押して中央へ戻す上限の秒数（0=押し戻さずワープ）。保存は 1〜61 */
	{"greetJitterMs",		1500,	0,		5000,	1},				/* あいさつを選手ごとにずらす最大のミリ秒（0=全員一斉）。保存は 1〜5001 */
	{"kickoffWaitMs",		3000,	0,		10000,	1},				/* キックオフの「...」の吹き出しを出してから笛を吹くまでの待ちのミリ秒（0=続けて笛）。保存は 1〜10001 */
	{"whistleWaitMs",		700,	0,		5000,	1},				/* キックオフの笛の吹き出しを出してから動き出すまでの待ちのミリ秒（0=待たない）。保存は 1〜5001 */
	{"scoreboardMode",		1,		0,		1,		1},				/* 得点板の書き換え方（0=従来どおり自動・1=選手が歩いていって操作）。保存は 1 or 2 */
	{"scoreboardPushMs",	400,	200,	2000,	0},				/* 歩いて書き換える時の「押す」の間隔のミリ秒 */
	{"scoreboardMaxSec",	30,		0,		120,	1},				/* 歩いて書き換える動きの上限の秒数（超えたら自動書き換えに退避。0=最初から自動）。保存は 1〜121 */
	{"stepMs",				280,	200,	1000,	0},				/* 選手の 1 歩の間隔のミリ秒。クライアントは 1 マスを約 253ms（歩き始めを 27ms 先に進めるので 280−27）で歩き終えるので、280ms なら止まらず次の 1 歩になる（これより短いと、前の歩きの途中で次の位置が届いて飛ぶ） */
	{"endReturnBall",		1,		0,		1,		1},				/* 試合が終わったあと、ボールが中央になければ、選手が押して中央へ戻してから退場するか（0=従来どおり退場の始まりでワープ・1=押し戻す。上限秒数は ballReturnSec）。保存は 1 or 2 */
	{"simMaxSec",			600,	60,		1800,	0},				/* 試せるページ（シミュレーション）で進める試合時間の上限の秒数。試合時間（rules の timeSec）がこれより長い試合は、この秒数で終える（実時間は使わず進めるので、サーバーを長く止めない上限） */
	{"pushReactMs",			250,	0,		2000,	1}				/* 選手 NPC がボールを押せる状態になってから実際に押すまでの反応の遅れのミリ秒（選手ごと・押すたびに ±30% ばらける。0=遅れなし）。保存は 1〜2001 */
};
static_assert (sizeof (s_aTuneDef) / sizeof (s_aTuneDef[0]) == SOCCERTUNE_MAX, "調整値の表と SOCCERTUNE_* の数が合っていない");
static_assert (SOCCERTUNE_MAX <= SOCCERCFG_TUNE_MAX, "調整値の保存の枠（SOCCERCFG_TUNE_MAX）が足りない。増やすと保存の形が変わる");
DWORD						s_adwTune[SOCCERTUNE_MAX];						/* 今の調整値（Refresh で入れる。始めは既定） */
bool						s_bTuneInit = false;

/* 受付・選手の台詞の表（detail.texts の項目名・既定文・長さの上限）。コマンド語などの短い語は {} を含められない（文は {名前} で試合の中身を差し込める） */
struct TextDef {
	const char	*pszKey;
	const char	*pszDef;
	int			nMax;
	bool		bWord;													/* コマンド語・短い語（{} 不可） */
	int			nNumMax;												/* 0 でなければ「数の項目」（0〜nNumMax の整数。JSON では数で書く・文字列の数字でもよい。pszDef は数字の文字列） */
};
const TextDef s_aTextDef[] = {
	{"cmdTactic",		"作戦",			SOCCERCFG_TEXT_WORD_MAX, true},
	{"cmdSheet",		"指示書",		SOCCERCFG_TEXT_WORD_MAX, true},
	{"cmdRegister",		"指示書登録",	SOCCERCFG_TEXT_WORD_MAX, true},
	{"cmdStart",		"試合",			SOCCERCFG_TEXT_WORD_MAX, true},
	{"cmdEnd",			"終了",			SOCCERCFG_TEXT_WORD_MAX, true},
	{"cmdReset",		"リセット",		SOCCERCFG_TEXT_WORD_MAX, true},
	{"replyTactic",		"{team}の作戦を{tactic}に変えました。",						SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyTacticNone",	"{team}には{tactic}という作戦はありません。（{tactics}）",	SOCCERCFG_TEXT_SENT_MAX, false},
	{"replySheet",		"{team}の作戦を指示書「{tactic}」に変えました。",			SOCCERCFG_TEXT_SENT_MAX, false},
	{"replySheetNone",	"{team}には「{tactic}」という指示書はありません。（基本：{tactics}）",	SOCCERCFG_TEXT_SENT_MAX, false},
	{"replySheetPrivate","「{tactic}」は他の人の非公開の指示書なので使えません。",	SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyRegister",	"指示書の登録ページを開きます。",							SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyIdle",		"いまは試合中ではありません。",								SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyStart",		"試合を始めます。コートから離れて見ていてください。",		SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyBusy",		"いまは試合中です。",										SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyStartFail",	"いまは試合を始められません。コートに人がいないか確かめてください。", SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyEnd",		"試合を中断しました。",										SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyEndNg",		"いまは中断できません。試合に出ている人（コートにいる人）が「{cmdEnd}」と話すと中断できます。", SOCCERCFG_TEXT_SENT_MAX, false},
	/* 受付に話しかけた時の説明（ページごとに入力待ち。ページの区切りは @n、改行は @1。「発言コマンドの説明」を選ぶと出る。最後のページもキーを押してから閉じる） */
	{"talkExplain",		"近く（{range}マス以内）で話すと、私が聞き取ります。@1聞き取れる言葉を、順に教えます。@n「（チーム名）{cmdTactic}（作戦名）」@1…その作戦に変える@1「（チーム名）{cmdSheet}（指示書名）」@1…自分や公開された指示書に変える@n「{cmdStart}」…試合を始める@1「{cmdEnd}」「{cmdReset}」…試合を中断する@1「{cmdRegister}」…指示書の登録ページを開く@nチーム：{teams}@1作戦：{tactics}", SOCCERCFG_TEXT_LONG_MAX, false},
	/* 受付に話しかけた時の項目メニュー（問い・項目名。台詞末尾の @m ＋項目名の改行区切りはプログラムが組む。項目名は短い語（{} 不可）） */
	{"talkMenuAsk",		"こちらサッカーの受付です。どうしますか？",					SOCCERCFG_TEXT_SENT_MAX, false},
	{"talkMenuItemStart",	"試合を始める",											SOCCERCFG_TEXT_WORD_MAX, true},
	{"talkMenuItemSheet",	"指示書の登録",											SOCCERCFG_TEXT_WORD_MAX, true},
	{"talkMenuItemExplain",	"発言コマンドの説明",									SOCCERCFG_TEXT_WORD_MAX, true},
	{"talkMenuItemQuit",	"やめる",												SOCCERCFG_TEXT_WORD_MAX, true},
	/* 互換キー（旧「はい・いいえ」メニューの問い。受け付けて保存するが、いまは使わない＝効果なし） */
	{"talkMenuStart",	"試合を始めますか？（「いいえ」で次の選択肢）",				SOCCERCFG_TEXT_SENT_MAX, false},
	{"talkMenuSheet",	"指示書の登録ページを開きますか？（「いいえ」で次の選択肢）",	SOCCERCFG_TEXT_SENT_MAX, false},
	{"talkMenuAgain",	"もう一度、説明を聞きますか？（「いいえ」でやめます）",		SOCCERCFG_TEXT_SENT_MAX, false},
	/* 受付に話しかけた時の、試合の状態に応じた案内 */
	{"talkReset",		"試合を片付けました。もう一度話しかけると、新しい試合を始められます。", SOCCERCFG_TEXT_SENT_MAX, false},
	{"talkBusyCourt",	"いまは試合中です。コートの人が「{cmdEnd}」と話すと中断できます。",	SOCCERCFG_TEXT_SENT_MAX, false},
	{"talkBusyWait",	"いまは試合中です。止めたい時は、近くで「{cmdEnd}」と話してください。",				SOCCERCFG_TEXT_SENT_MAX, false},
	{"talkCourtHuman",	"コートに人がいるので始められません。コートから出てください。", SOCCERCFG_TEXT_SENT_MAX, false},
	{"talkNoSpace",		"選手の入り口がふさがっているので始められません。",			SOCCERCFG_TEXT_SENT_MAX, false},
	{"greetPlayer",		"よろしくお願いします",									SOCCERCFG_TEXT_SENT_MAX, false},
	{"greetEnd",		"ありがとうございました",									SOCCERCFG_TEXT_SENT_MAX, false},
	{"coinHeads",		"表",			SOCCERCFG_TEXT_WORD_MAX, true},
	{"coinTails",		"裏",			SOCCERCFG_TEXT_WORD_MAX, true},
	{"coinToss",		"コイントス {coin} {first}が先攻です",						SOCCERCFG_TEXT_SENT_MAX, false},
	/* 練習試合（段階3-c：コートに人間がいる時の開始） */
	{"helperMark",		"（助）",		SOCCERCFG_TEXT_MARK_MAX, true},
	{"replyPractice",	"練習試合を始めます。{left}（人{leftHumans}・NPC{leftNpc}）対 {right}（人{rightHumans}・NPC{rightNpc}）。{helperNote}", SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyHelperOn",	"人が足りない側は、名前に{helperMark}が付いた味方NPCが入ります。",	SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyHelperOff",	"人が足りない側は、そのままの人数で試合します。",			SOCCERCFG_TEXT_SENT_MAX, false},
	{"replyTooMany",	"練習試合は片側3人までです。コートの人数を減らしてください。",	SOCCERCFG_TEXT_SENT_MAX, false},
	{"practiceLeave",	"コートに人がいなくなったので、練習試合を終わります。",		SOCCERCFG_TEXT_SENT_MAX, false},
	/* ゴールの吹き出し（COMEFC の番号。0=出さない。25=笑顔（吹き出し情報の番号 24 の絵）・26=泣き顔（同 25）） */
	{"cheerBalloon",	"25",			SOCCERCFG_TEXT_WORD_MAX, true, MAX_COMEFC},
	{"sadBalloon",		"26",			SOCCERCFG_TEXT_WORD_MAX, true, MAX_COMEFC},
	/* キックオフの「...」の吹き出し（75=「.」「..」「...」と変わるアニメの吹き出し。0=出さない） */
	{"kickoffBalloon",	"75",			SOCCERCFG_TEXT_WORD_MAX, true, MAX_COMEFC},
	/* キックオフの笛の吹き出し（19=笛の絵。吹き出し情報の番号 19 は efc01.png の笛の絵を指す。0=出さない） */
	{"whistleBalloon",	"19",			SOCCERCFG_TEXT_WORD_MAX, true, MAX_COMEFC}
};
const int s_nTextDef = (int)(sizeof (s_aTextDef) / sizeof (s_aTextDef[0]));
/* 文の中で使える {名前} */
const char *const s_apszTextVar[] = { "team", "tactic", "tactics", "teams", "coin", "first", "range", "cmdTactic", "cmdSheet", "cmdRegister", "cmdStart", "cmdEnd", "cmdReset",
	"left", "right", "leftHumans", "rightHumans", "leftNpc", "rightNpc", "helperNote", "helperMark", NULL };
std::map<std::string, std::string>	s_mapText;						/* 設定で変えた文（項目名→文。無い項目は既定） */

std::vector<SoccerTeam>		s_aTeam;										/* 設定のチーム（空 = 既定の 2 チーム） */
bool						s_bActive = false;								/* サブゲーム情報の設定を使っている */

/* 保存値を範囲に収める（範囲外・0 は既定） */
int TuneValue(int nValue, int k)
{
	int nReal = nValue - s_aTuneDef[k].nBias;

	if (nValue < s_aTuneDef[k].nBias) {
		return s_aTuneDef[k].nDef;
	}
	return ((nReal >= s_aTuneDef[k].nMin) && (nReal <= s_aTuneDef[k].nMax)) ? nReal : s_aTuneDef[k].nDef;
}

void Init(void)
{
	if (!s_bTuneInit) {
		for (int k = 0; k < SOCCERTUNE_MAX; k ++) {
			s_adwTune[k] = (DWORD)s_aTuneDef[k].nDef;
		}
		s_bTuneInit = true;
	}
	if (!s_bInit) {
		s_Court = s_CourtPending = SoccerGetCourtDefault ();
		s_Entry = s_EntryPending = SoccerGetEntryDefault ();
		s_bInit = true;
	}
}

/* 設定 → コート・登場場所 */
void InfoToCourt(const SUBGAME_SOCCERINFO *p, SOCCERCOURT &C, SOCCERENTRY &E)
{
	C.dwMapID = p->dwMapID;
	C.nX1 = p->wX1;			C.nY1 = p->wY1;
	C.nX2 = p->wX2;			C.nY2 = p->wY2;
	C.nGoalY1 = p->wGoalY1;	C.nGoalY2 = p->wGoalY2;
	C.nBallX = p->wBallX;	C.nBallY = p->wBallY;
	C.nGateX = p->wGateX;	C.nGateY = p->wGateY;
	C.nScoreY = p->wScoreY;
	E.nSpawnY = p->wSpawnY;
	E.anSpawnX[0] = p->wSpawnX0;
	E.anSpawnX[1] = p->wSpawnX1;
	/* 後ろの選手が並ぶ向きは、チーム 0 が左側なら左へ・右側なら右へ（チーム 1 は逆） */
	E.anSpawnStep[0] = (p->wSpawnX0 <= p->wSpawnX1) ? -1 : 1;
	E.anSpawnStep[1] = -E.anSpawnStep[0];
}

} /* namespace */

/* 試せるページ（シミュレーション）の間だけ、コートのマップを作り物のマップへ差し替える（座標・ゴール・得点板の行は今のコートのまま） */
static bool			s_bSimMap = false;
static SOCCERCOURT	s_CourtSim;

void SoccerConfigSimMap(BOOL bOn, DWORD dwMapID)
{
	Init ();
	s_bSimMap = (bOn != FALSE);
	s_CourtSim = s_Court;
	s_CourtSim.dwMapID = dwMapID;
}

const SOCCERCOURT &SoccerGetCourt(void)
{
	Init ();
	return s_bSimMap ? s_CourtSim : s_Court;
}

const SOCCERENTRY &SoccerGetEntry(void)
{
	Init ();
	return s_Entry;
}

/* ========================================================================= */
/* JSON の部品																	 */
/* ========================================================================= */

namespace {

JVal MakeNum(double n)
{
	JVal v;
	v.t = JVal::NUM;
	v.n = n;
	return v;
}

JVal MakeStr(const std::string &s)
{
	JVal v;
	v.t = JVal::STR;
	v.s = s;
	return v;
}

JVal MakeBool(bool b)
{
	JVal v;
	v.t = JVal::BOOL_;
	v.b = b;
	return v;
}

JVal MakeArr(void)
{
	JVal v;
	v.t = JVal::ARR;
	return v;
}

JVal MakeObj(void)
{
	JVal v;
	v.t = JVal::OBJ;
	return v;
}

void Add(JVal &Obj, const char *pszKey, const JVal &v)
{
	Obj.o.push_back (std::make_pair (std::string (pszKey), v));
}

std::string Num(int n)
{
	char sz[32];

	snprintf (sz, sizeof (sz), "%d", n);
	return sz;
}

/* 項目名の並びに無いキーがあれば断る */
BOOL CheckKeys(const JVal &Obj, const char *const *apszKey, const std::string &strPath, std::string &strErr)
{
	size_t i;
	int j;

	for (i = 0; i < Obj.o.size (); i ++) {
		BOOL bFound = FALSE;

		for (j = 0; apszKey[j]; j ++) {
			if (Obj.o[i].first == apszKey[j]) {
				bFound = TRUE;
				break;
			}
		}
		if (!bFound) {
			strErr = strPath + Obj.o[i].first + " は知らない項目です";
			return FALSE;
		}
	}
	return TRUE;
}

/* 整数（範囲つき） */
BOOL GetInt(const JVal &v, int nMin, int nMax, int &n, const std::string &strPath, std::string &strErr)
{
	if ((v.t != JVal::NUM) || (v.n != floor (v.n))) {
		strErr = strPath + " は整数で指定してください";
		return FALSE;
	}
	if ((v.n < nMin) || (v.n > nMax)) {
		strErr = strPath + " は " + Num (nMin) + "〜" + Num (nMax) + " にしてください";
		return FALSE;
	}
	n = (int)v.n;
	return TRUE;
}

/* 0/1 か true/false */
BOOL GetFlag(const JVal &v, int &n, const std::string &strPath, std::string &strErr)
{
	if (v.t == JVal::BOOL_) {
		n = v.b ? 1 : 0;
		return TRUE;
	}
	return GetInt (v, 0, 1, n, strPath, strErr);
}

/* 名前の文字列（空でない・長さの上限・制御文字なし） */
BOOL GetName(const JVal &v, size_t nMax, BOOL bAllowEmpty, std::string &str, const std::string &strPath, std::string &strErr)
{
	size_t i;

	if (v.t != JVal::STR) {
		strErr = strPath + " は文字列で指定してください";
		return FALSE;
	}
	if (v.s.empty () && !bAllowEmpty) {
		strErr = strPath + " は空にできません";
		return FALSE;
	}
	if (v.s.size () > nMax) {
		strErr = strPath + " は " + Num ((int)nMax) + " バイト以内にしてください";
		return FALSE;
	}
	for (i = 0; i < v.s.size (); i ++) {
		if ((unsigned char)v.s[i] < 0x20) {
			strErr = strPath + " に制御文字は使えません";
			return FALSE;
		}
	}
	str = v.s;
	return TRUE;
}

} /* namespace */

/* ========================================================================= */
/* 作戦の表（JSON ⇔ SOCCERTACTIC）											 */
/* ========================================================================= */

namespace {

/* 使える条件の名前を並べた文字列（断る時の案内） */
std::string CondNames(void)
{
	std::string str;
	int i;

	for (i = 0; i < SCOND_MAX; i ++) {
		str += (i ? ", " : "");
		str += SoccerCondName (i);
	}
	return str;
}

std::string ActNames(void)
{
	std::string str;
	int i;

	for (i = 0; i < SACT_MAX; i ++) {
		str += (i ? ", " : "");
		str += SoccerActName (i);
	}
	return str;
}

/* 格子マスの名前（param）を使う条件・行動 */
BOOL CondNeedsCell(int nType)
{
	return (nType == SCOND_BALL_AT) || (nType == SCOND_ENEMY_AT) || (nType == SCOND_MATE_AT);
}

BOOL ActNeedsCell(int nType)
{
	return (nType == SACT_STAND) || (nType == SACT_PUSH_DIR) || (nType == SACT_WAIT_AT);
}

BOOL ReadCond(const JVal &v, const std::vector<std::string> &aRole, SOCCERCOND &Cond, const std::string &strPath, std::string &strErr)
{
	static const char *const apszKey[] = { "type", "role", "param", "value", "not", NULL };
	const JVal *p;
	int n;

	if (v.t != JVal::OBJ) {
		strErr = strPath + " はオブジェクトで指定してください";
		return FALSE;
	}
	if (!CheckKeys (v, apszKey, strPath + ".", strErr)) {
		return FALSE;
	}
	p = v.Get ("type");
	if ((p == NULL) || (p->t != JVal::STR)) {
		strErr = strPath + ".type は条件の名前（文字列）で指定してください";
		return FALSE;
	}
	Cond.nType = SoccerCondFromName (p->s.c_str ());
	if (Cond.nType < 0) {
		strErr = strPath + ".type の「" + p->s + "」は知らない条件です（使えるのは " + CondNames () + "）";
		return FALSE;
	}
	Cond.strRole.clear ();
	if ((p = v.Get ("role")) != NULL) {
		if (!GetName (*p, SOCCERCFG_NAME_MAX, TRUE, Cond.strRole, strPath + ".role", strErr)) {
			return FALSE;
		}
	}
	if (Cond.nType == SCOND_NEAREST) {
		size_t i;
		BOOL bFound = FALSE;

		for (i = 0; i < aRole.size (); i ++) {
			if (aRole[i] == Cond.strRole) {
				bFound = TRUE;
			}
		}
		if (!bFound) {
			strErr = strPath + ".role の「" + Cond.strRole + "」は、この作戦の roles にありません";
			return FALSE;
		}
	}
	Cond.strParam.clear ();
	if ((p = v.Get ("param")) != NULL) {
		if (!GetName (*p, SOCCERCFG_NAME_MAX, TRUE, Cond.strParam, strPath + ".param", strErr)) {
			return FALSE;
		}
	}
	if (CondNeedsCell (Cond.nType) && Cond.strParam.empty ()) {
		strErr = strPath + ".param に、params の格子マスの名前（<名前>GX・<名前>GY など）を指定してください";
		return FALSE;
	}
	Cond.nValue = 0;
	if ((p = v.Get ("value")) != NULL) {
		if (!GetInt (*p, CondNeedsCell (Cond.nType) ? 0 : -9999, CondNeedsCell (Cond.nType) ? 20 : 9999, Cond.nValue, strPath + ".value", strErr)) {
			return FALSE;
		}
		/* 条件ごとの範囲（ballNear の向き 0〜6・myPushFailed のミリ秒 0 か 100〜3000） */
		{
			std::string strRange;

			if (!SoccerCondValueOk (Cond.nType, Cond.nValue, strRange)) {
				strErr = strPath + ".value は " + strRange + " にしてください";
				return FALSE;
			}
		}
	}
	Cond.bNot = false;
	if ((p = v.Get ("not")) != NULL) {
		if (!GetFlag (*p, n, strPath + ".not", strErr)) {
			return FALSE;
		}
		Cond.bNot = (n != 0);
	}
	return TRUE;
}

BOOL ReadAction(const JVal &v, SOCCERACTION &Act, const std::string &strPath, std::string &strErr)
{
	static const char *const apszKey[] = { "act", "param", NULL };
	const JVal *p;
	std::string strAct;

	/* 名前だけ（文字列）でも書ける */
	if (v.t == JVal::STR) {
		strAct = v.s;
		Act.strParam.clear ();
	} else if (v.t == JVal::OBJ) {
		if (!CheckKeys (v, apszKey, strPath + ".", strErr)) {
			return FALSE;
		}
		p = v.Get ("act");
		if ((p == NULL) || (p->t != JVal::STR)) {
			strErr = strPath + ".act は行動の名前（文字列）で指定してください";
			return FALSE;
		}
		strAct = p->s;
		Act.strParam.clear ();
		if ((p = v.Get ("param")) != NULL) {
			if (!GetName (*p, SOCCERCFG_NAME_MAX, TRUE, Act.strParam, strPath + ".param", strErr)) {
				return FALSE;
			}
		}
	} else {
		strErr = strPath + " は行動の名前かオブジェクトで指定してください";
		return FALSE;
	}
	Act.nType = SoccerActFromName (strAct.c_str ());
	if (Act.nType < 0) {
		strErr = strPath + " の「" + strAct + "」は知らない行動です（使えるのは " + ActNames () + "）";
		return FALSE;
	}
	if (ActNeedsCell (Act.nType) && Act.strParam.empty ()) {
		strErr = strPath + " の「" + strAct + "」には param（params の持ち場の名前）を指定してください";
		return FALSE;
	}
	return TRUE;
}

BOOL ReadRule(const JVal &v, const std::vector<std::string> &aRole, SOCCERRULE &Rule, const std::string &strPath, std::string &strErr)
{
	static const char *const apszKey[] = { "name", "when", "do", NULL };
	const JVal *p;
	size_t i;

	if (v.t != JVal::OBJ) {
		strErr = strPath + " はオブジェクトで指定してください";
		return FALSE;
	}
	if (!CheckKeys (v, apszKey, strPath + ".", strErr)) {
		return FALSE;
	}
	if ((p = v.Get ("name")) != NULL) {
		if (!GetName (*p, SOCCERCFG_NAME_MAX * 2, TRUE, Rule.strName, strPath + ".name", strErr)) {
			return FALSE;
		}
	}
	if ((p = v.Get ("when")) != NULL) {
		if (p->t != JVal::ARR) {
			strErr = strPath + ".when は配列で指定してください";
			return FALSE;
		}
		if (p->a.size () > (size_t)SOCCERCFG_COND_MAX) {
			strErr = strPath + ".when の条件は最大 " + Num (SOCCERCFG_COND_MAX) + " 個までです";
			return FALSE;
		}
		for (i = 0; i < p->a.size (); i ++) {
			SOCCERCOND Cond;

			if (!ReadCond (p->a[i], aRole, Cond, strPath + ".when[" + Num ((int)i) + "]", strErr)) {
				return FALSE;
			}
			Rule.aCond.push_back (Cond);
		}
	}
	p = v.Get ("do");
	if ((p == NULL) || (p->t != JVal::ARR)) {
		strErr = strPath + ".do は役割ごとの行動の配列で指定してください";
		return FALSE;
	}
	if (p->a.size () > aRole.size ()) {
		strErr = strPath + ".do の行動が roles の数（" + Num ((int)aRole.size ()) + "）より多いです";
		return FALSE;
	}
	for (i = 0; i < p->a.size (); i ++) {
		SOCCERACTION Act;

		if (!ReadAction (p->a[i], Act, strPath + ".do[" + Num ((int)i) + "]", strErr)) {
			return FALSE;
		}
		Rule.aAct.push_back (Act);
	}
	return TRUE;
}

/* 検査の理由（" の書き間違い：brain:3: …" など）から、行番号と理由を取り出す（行が無ければ nLine=0・理由は文全体） */
void SoccerBrainParseError(const std::string &strWhy, SboScript::Error &Err)
{
	size_t nPos = strWhy.find ("brain:");

	Err.nLine = 0;
	Err.nCol = 0;
	Err.strReason = strWhy;
	if (nPos != std::string::npos) {
		size_t k = nPos + 6;
		int nLine = 0;

		while ((k < strWhy.size ()) && (strWhy[k] >= '0') && (strWhy[k] <= '9') && (nLine < 100000)) {
			nLine = nLine * 10 + (strWhy[k] - '0');
			k ++;
		}
		if ((k > nPos + 6) && (k < strWhy.size ()) && (strWhy[k] == ':')) {
			Err.nLine = nLine;
			Err.strReason = strWhy.substr (k + 1);
			while (!Err.strReason.empty () && (Err.strReason[0] == ' ')) {
				Err.strReason.erase (0, 1);
			}
			return;
		}
	}
	while (!Err.strReason.empty () && (Err.strReason[0] == ' ')) {
		Err.strReason.erase (0, 1);
	}
	if (Err.strReason.compare (0, strlen ("の書き間違い："), "の書き間違い：") == 0) {		/* 行が無い時の「の書き間違い：」は理由に含めない（画面の理由の欄が読みやすいように） */
		Err.strReason.erase (0, strlen ("の書き間違い："));
	}
}

/* 頭脳スクリプトの保存前の検査（長さ・制御文字・構文・最上位の実行・decide 関数）。だめなら FALSE で strWhy に「は …」「に …」「の書き間違い：…」の続きの文
   （ReadTactic が ".brainScript" の後ろへ付ける。管理者の頭脳エディタの「検査」APIも同じ関数を通す＝保存と同じ検査） */
BOOL SoccerBrainTextCheck(const std::string &strScript, std::string &strWhy)
{
	size_t i;
	std::string strLua;

	if (strScript.size () > (size_t)SOCCERBRAIN_SCRIPT_MAX) {
		strWhy = " は " + Num (SOCCERBRAIN_SCRIPT_MAX) + " バイト以内にしてください（" + Num ((int)strScript.size ()) + " バイトありました）";
		return FALSE;
	}
	for (i = 0; i < strScript.size (); i ++) {
		unsigned char c = (unsigned char)strScript[i];

		if ((c < 0x20) && (c != '\n') && (c != '\r') && (c != '\t')) {
			strWhy = " に制御文字は使えません（改行・タブは使えます）";
			return FALSE;
		}
	}
	if (!SoccerBrainCheck (strScript, strLua)) {
		strWhy = " の書き間違い：" + strLua;
		return FALSE;
	}
	return TRUE;
}

BOOL ReadTactic(const JVal &v, SOCCERTACTIC &T, const std::string &strPath, std::string &strErr)
{
	static const char *const apszKey[] = { "id", "name", "desc", "roles", "params", "rules", "brainScript", NULL };
	const JVal *p;
	size_t i, j;
	int n;

	if (v.t != JVal::OBJ) {
		strErr = strPath + " はオブジェクトで指定してください";
		return FALSE;
	}
	if (!CheckKeys (v, apszKey, strPath + ".", strErr)) {
		return FALSE;
	}
	p = v.Get ("id");
	if ((p == NULL) || !GetInt (*p, 0, 9999, T.nID, strPath + ".id", strErr)) {
		if (p == NULL) {
			strErr = strPath + ".id（作戦の番号 0〜9999）を指定してください";
		}
		return FALSE;
	}
	if ((p = v.Get ("name")) != NULL) {
		if (!GetName (*p, SOCCERCFG_NAME_MAX * 2, TRUE, T.strName, strPath + ".name", strErr)) {
			return FALSE;
		}
	}
	if ((p = v.Get ("desc")) != NULL) {
		if (!GetName (*p, SOCCERCFG_DESC_MAX, TRUE, T.strDesc, strPath + ".desc", strErr)) {
			return FALSE;
		}
	}
	p = v.Get ("roles");
	if ((p == NULL) || (p->t != JVal::ARR) || p->a.empty ()) {
		strErr = strPath + ".roles は役割名の配列（1〜" + Num (SOCCER_TEAM_MAX) + " 個）で指定してください";
		return FALSE;
	}
	if (p->a.size () > (size_t)SOCCER_TEAM_MAX) {
		strErr = strPath + ".roles は " + Num (SOCCER_TEAM_MAX) + " 個までです（1 チームの人数）";
		return FALSE;
	}
	for (i = 0; i < p->a.size (); i ++) {
		std::string str;

		if (!GetName (p->a[i], SOCCERCFG_NAME_MAX, FALSE, str, strPath + ".roles[" + Num ((int)i) + "]", strErr)) {
			return FALSE;
		}
		for (j = 0; j < T.aRole.size (); j ++) {
			if (T.aRole[j] == str) {
				strErr = strPath + ".roles に同じ名前「" + str + "」が 2 つあります";
				return FALSE;
			}
		}
		T.aRole.push_back (str);
	}
	if ((p = v.Get ("params")) != NULL) {
		if (p->t != JVal::OBJ) {
			strErr = strPath + ".params はオブジェクト（名前→数）で指定してください";
			return FALSE;
		}
		for (i = 0; i < p->o.size (); i ++) {
			if (p->o[i].first.empty () || (p->o[i].first.size () > (size_t)SOCCERCFG_NAME_MAX)) {
				strErr = strPath + ".params の名前は 1〜" + Num (SOCCERCFG_NAME_MAX) + " バイトにしてください";
				return FALSE;
			}
			/* 格子位置（GX・GY）・向き（Face・Dir）は名前の末尾で範囲が決まる */
			{
				int nMin = -9999, nMax = 9999;

				SoccerTacticParamLimit (p->o[i].first, nMin, nMax);
				if (!GetInt (p->o[i].second, nMin, nMax, n, strPath + ".params." + p->o[i].first, strErr)) {
					return FALSE;
				}
			}
			T.mapParam[p->o[i].first] = n;
		}
	}
	p = v.Get ("rules");
	if ((p == NULL) || (p->t != JVal::ARR)) {
		strErr = strPath + ".rules はルールの配列で指定してください";
		return FALSE;
	}
	if (p->a.size () > (size_t)SOCCER_RULE_MAX) {
		strErr = strPath + ".rules のルールは最大 " + Num (SOCCER_RULE_MAX) + " 個までです（" + Num ((int)p->a.size ()) + " 個ありました）";
		return FALSE;
	}
	for (i = 0; i < p->a.size (); i ++) {
		SOCCERRULE Rule;

		if (!ReadRule (p->a[i], T.aRole, Rule, strPath + ".rules[" + Num ((int)i) + "]", strErr)) {
			return FALSE;
		}
		T.aRule.push_back (Rule);
	}
	/* チームの頭脳スクリプト（Lua。docs/soccer-brain.md）：長さ・文字・構文・最上位の実行・decide 関数を見て、だめなら書き込む前に断る。
	   rules は、スクリプトが使えない時の退避として残る（空でもよい。空なら退避の間は全員待つ） */
	if ((p = v.Get ("brainScript")) != NULL) {
		if (p->t != JVal::STR) {
			strErr = strPath + ".brainScript は文字列（Lua のスクリプト）で指定してください";
			return FALSE;
		}
		if (!p->s.empty ()) {
			std::string strWhy;

			if (!SoccerBrainTextCheck (p->s, strWhy)) {
				strErr = strPath + ".brainScript" + strWhy;
				return FALSE;
			}
			T.strBrain = p->s;
		}
	}
	/* 格子マス・向きの名前が params にあるか（条件と行動が引く先。書き間違いを下見で断る） */
	for (i = 0; i < T.aRule.size (); i ++) {
		const SOCCERRULE &R = T.aRule[i];
		std::string strRule = strPath + ".rules[" + Num ((int)i) + "]";

		for (j = 0; j < R.aCond.size (); j ++) {
			if (CondNeedsCell (R.aCond[j].nType) && !SoccerTacticCellDefined (T, R.aCond[j].strParam.c_str (), true)) {
				strErr = strRule + ".when[" + Num ((int)j) + "].param の「" + R.aCond[j].strParam + "」は、params に " + R.aCond[j].strParam + "GX と " + R.aCond[j].strParam + "GY（または " + R.aCond[j].strParam + "X と " + R.aCond[j].strParam + "Y）の両方がありません";
				return FALSE;
			}
		}
		for (j = 0; j < R.aAct.size (); j ++) {
			const SOCCERACTION &A = R.aAct[j];
			std::map<std::string, int>::const_iterator it;

			if (!ActNeedsCell (A.nType)) {
				continue;
			}
			strErr = strRule + ".do[" + Num ((int)j) + "].param の「" + A.strParam + "」は";
			if (A.nType == SACT_PUSH_DIR) {
				it = T.mapParam.find (A.strParam + "Dir");
				if (it == T.mapParam.end ()) {
					strErr += "、params に " + A.strParam + "Dir（押す向き）がありません";
					return FALSE;
				}
				if (it->second == 3) {
					strErr += "、自陣側（Dir 3）へは押せません（0=上 1=下 2=ゴール方向 4=壁側 5=中央側）";
					return FALSE;
				}
			} else if (!SoccerTacticCellDefined (T, A.strParam.c_str (), false) &&
				((A.nType == SACT_WAIT_AT) || (T.mapParam.find (A.strParam + "Face") == T.mapParam.end ()))) {
				strErr += "、params に持ち場（" + A.strParam + "GX・GY か " + A.strParam + "X・Y）" + ((A.nType == SACT_STAND) ? "か " + A.strParam + "Face" : std::string ()) + "がありません";
				return FALSE;
			}
			strErr.clear ();
		}
	}
	return TRUE;
}

BOOL ReadTactics(const JVal &Arr, std::vector<SOCCERTACTIC> &aTactic, const std::string &strPath, std::string &strErr)
{
	size_t i, j;

	if (Arr.t != JVal::ARR) {
		strErr = strPath + " は配列で指定してください";
		return FALSE;
	}
	if (Arr.a.size () > (size_t)SOCCERCFG_TACTIC_MAX) {
		strErr = strPath + " の作戦は最大 " + Num (SOCCERCFG_TACTIC_MAX) + " 個までです";
		return FALSE;
	}
	aTactic.clear ();
	for (i = 0; i < Arr.a.size (); i ++) {
		SOCCERTACTIC T;

		if (!ReadTactic (Arr.a[i], T, strPath + "[" + Num ((int)i) + "]", strErr)) {
			return FALSE;
		}
		for (j = 0; j < aTactic.size (); j ++) {
			if (aTactic[j].nID == T.nID) {
				strErr = strPath + "[" + Num ((int)i) + "].id " + Num (T.nID) + " が重なっています";
				return FALSE;
			}
		}
		aTactic.push_back (T);
	}
	return TRUE;
}

JVal TacticToJVal(const SOCCERTACTIC &T)
{
	JVal Obj = MakeObj (), Arr, Prm;
	size_t i, j;
	std::map<std::string, int>::const_iterator it;

	Add (Obj, "id", MakeNum (T.nID));
	Add (Obj, "name", MakeStr (T.strName));
	if (!T.strDesc.empty ()) {
		Add (Obj, "desc", MakeStr (T.strDesc));
	}
	Arr = MakeArr ();
	for (i = 0; i < T.aRole.size (); i ++) {
		Arr.a.push_back (MakeStr (T.aRole[i]));
	}
	Add (Obj, "roles", Arr);
	Prm = MakeObj ();
	for (it = T.mapParam.begin (); it != T.mapParam.end (); ++ it) {
		Add (Prm, it->first.c_str (), MakeNum (it->second));
	}
	Add (Obj, "params", Prm);
	Arr = MakeArr ();
	for (i = 0; i < T.aRule.size (); i ++) {
		const SOCCERRULE &R = T.aRule[i];
		JVal Rule = MakeObj (), When = MakeArr (), Do = MakeArr ();

		Add (Rule, "name", MakeStr (R.strName));
		for (j = 0; j < R.aCond.size (); j ++) {
			JVal C = MakeObj ();

			Add (C, "type", MakeStr (SoccerCondName (R.aCond[j].nType)));
			if (!R.aCond[j].strRole.empty ()) {
				Add (C, "role", MakeStr (R.aCond[j].strRole));
			}
			if (!R.aCond[j].strParam.empty ()) {
				Add (C, "param", MakeStr (R.aCond[j].strParam));
			}
			if (R.aCond[j].nValue != 0) {
				Add (C, "value", MakeNum (R.aCond[j].nValue));
			}
			if (R.aCond[j].bNot) {
				Add (C, "not", MakeBool (true));
			}
			When.a.push_back (C);
		}
		Add (Rule, "when", When);
		for (j = 0; j < R.aAct.size (); j ++) {
			JVal A = MakeObj ();

			Add (A, "act", MakeStr (SoccerActName (R.aAct[j].nType)));
			if (!R.aAct[j].strParam.empty ()) {
				Add (A, "param", MakeStr (R.aAct[j].strParam));
			}
			Do.a.push_back (A);
		}
		Add (Rule, "do", Do);
		Arr.a.push_back (Rule);
	}
	Add (Obj, "rules", Arr);
	if (!T.strBrain.empty ()) {
		Add (Obj, "brainScript", MakeStr (T.strBrain));
	}
	return Obj;
}

std::string TacticsToJson(const std::vector<SOCCERTACTIC> &aTactic)
{
	JVal Arr = MakeArr ();
	std::string str;
	size_t i;

	for (i = 0; i < aTactic.size (); i ++) {
		Arr.a.push_back (TacticToJVal (aTactic[i]));
	}
	DungeonGen::WriteJson (Arr, str);
	return str;
}

/* ---- チーム ---- */

BOOL ReadTeams(const JVal &Arr, std::vector<SoccerTeam> &aTeam, const std::string &strPath, std::string &strErr)
{
	static const char *const apszKey[] = { "name", "wGrpID", "tacticId", NULL };
	size_t i;

	if (Arr.t != JVal::ARR) {
		strErr = strPath + " は配列で指定してください";
		return FALSE;
	}
	if (Arr.a.size () == 1 || Arr.a.size () > (size_t)SOCCERCFG_TEAM_MAX) {
		strErr = strPath + " のチームは 2〜" + Num (SOCCERCFG_TEAM_MAX) + " 個で指定してください（空の配列 [] なら既定の 2 チーム）";
		return FALSE;
	}
	aTeam.clear ();
	for (i = 0; i < Arr.a.size (); i ++) {
		const JVal &v = Arr.a[i];
		const JVal *p;
		std::string strP = strPath + "[" + Num ((int)i) + "]";
		SoccerTeam Team;
		int n;

		if (v.t != JVal::OBJ) {
			strErr = strP + " はオブジェクトで指定してください";
			return FALSE;
		}
		if (!CheckKeys (v, apszKey, strP + ".", strErr)) {
			return FALSE;
		}
		p = v.Get ("name");
		if ((p == NULL) || !GetName (*p, SOCCERCFG_NAME_MAX, FALSE, Team.strName, strP + ".name", strErr)) {
			if (p == NULL) {
				strErr = strP + ".name（チーム名）を指定してください";
			}
			return FALSE;
		}
		if ((p = v.Get ("wGrpID")) != NULL) {
			if (!GetInt (*p, 0, 65535, n, strP + ".wGrpID", strErr)) {
				return FALSE;
			}
			Team.wGrpID = (WORD)n;
		}
		if ((p = v.Get ("tacticId")) != NULL) {
			if (!GetInt (*p, 0, 9999, n, strP + ".tacticId", strErr)) {
				return FALSE;
			}
			Team.nTacticID = n;
		}
		aTeam.push_back (Team);
	}
	return TRUE;
}

std::string TeamsToJson(const std::vector<SoccerTeam> &aTeam)
{
	JVal Arr = MakeArr ();
	std::string str;
	size_t i;

	for (i = 0; i < aTeam.size (); i ++) {
		JVal T = MakeObj ();

		Add (T, "name", MakeStr (aTeam[i].strName));
		Add (T, "wGrpID", MakeNum (aTeam[i].wGrpID));
		Add (T, "tacticId", MakeNum (aTeam[i].nTacticID));
		Arr.a.push_back (T);
	}
	DungeonGen::WriteJson (Arr, str);
	return str;
}

/* 保存してある文字列 → 配列（空・読めない時は FALSE） */
BOOL ParseBlob(const char *pszBlob, size_t nBufSize, JVal &Arr)
{
	if ((memchr (pszBlob, 0, nBufSize) == NULL) || (pszBlob[0] == '\0')) {
		return FALSE;
	}
	return DungeonGen::ParseJson (pszBlob, Arr) && (Arr.t == JVal::ARR);
}

} /* namespace */

/* ========================================================================= */
/* 既定値・検証・JSON															 */
/* ========================================================================= */

void SoccerConfigSetDefault(PSUBGAME_SOCCERINFO pInfo)
{
	const SOCCERCOURT &C = SoccerGetCourtDefault ();
	const SOCCERENTRY &E = SoccerGetEntryDefault ();

	ZeroMemory (pInfo, sizeof (SUBGAME_SOCCERINFO));
	pInfo->dwMapID = C.dwMapID;
	pInfo->wX1 = (WORD)C.nX1;		pInfo->wY1 = (WORD)C.nY1;
	pInfo->wX2 = (WORD)C.nX2;		pInfo->wY2 = (WORD)C.nY2;
	pInfo->wGoalY1 = (WORD)C.nGoalY1;	pInfo->wGoalY2 = (WORD)C.nGoalY2;
	pInfo->wBallX = (WORD)C.nBallX;	pInfo->wBallY = (WORD)C.nBallY;
	pInfo->wGateX = (WORD)C.nGateX;	pInfo->wGateY = (WORD)C.nGateY;
	pInfo->wScoreY = (WORD)C.nScoreY;
	pInfo->wSpawnY = (WORD)E.nSpawnY;
	pInfo->wSpawnX0 = (WORD)E.anSpawnX[0];
	pInfo->wSpawnX1 = (WORD)E.anSpawnX[1];
	pInfo->wTimeSec = (WORD)(SOCCER_TIME_LIMIT_MS / 1000);
	pInfo->byWinScore = SOCCER_WIN_SCORE;
	pInfo->byNoticeFive = 1;
	pInfo->byNoticeOne = 1;
	for (int k = 0; k < SOCCERTUNE_MAX; k ++) {
		pInfo->wTune[k] = (WORD)(s_aTuneDef[k].nDef + s_aTuneDef[k].nBias);
	}
}

namespace {

/* コートの組み合わせを確かめる */
BOOL CheckCourt(const SUBGAME_SOCCERINFO &W, std::string &strErr)
{
	PMAPINFO pMap;
	int x1 = W.wX1, y1 = W.wY1, x2 = W.wX2, y2 = W.wY2;
	int nGX = W.wGateX, nGY = W.wGateY;
	BOOL bGateOK;

	if ((int)W.dwMapID >= g_aMapInfo.GetSize () || ((pMap = g_aMapInfo[W.dwMapID]) == NULL)) {
		strErr = "court.mapId のマップがありません（0〜" + Num (g_aMapInfo.GetSize () - 1) + "）";
		return FALSE;
	}
	if ((x2 - x1 < 2) || (y2 < y1)) {
		strErr = "court の床の範囲は、x2 が x1 より 2 以上大きく、y2 が y1 以上になるようにしてください";
		return FALSE;
	}
	if ((x2 >= (int)pMap->nCX) || (y2 >= (int)pMap->nCY)) {
		strErr = "court の床の範囲がマップの外です（マップは " + Num ((int)pMap->nCX) + "×" + Num ((int)pMap->nCY) + "）";
		return FALSE;
	}
	if ((W.wGoalY1 > W.wGoalY2) || ((int)W.wGoalY1 < y1) || ((int)W.wGoalY2 > y2)) {
		strErr = "court.goalY1〜goalY2 は床の範囲（y1〜y2）の中で、goalY1 が goalY2 以下になるようにしてください";
		return FALSE;
	}
	if (((int)W.wBallX <= x1) || ((int)W.wBallX >= x2) || ((int)W.wBallY < y1) || ((int)W.wBallY > y2)) {
		strErr = "court.ballX・ballY（ボールの定位置）は、床の中でゴールの列（x1・x2）以外にしてください";
		return FALSE;
	}
	bGateOK = (((nGX >= x1) && (nGX <= x2) && ((nGY == y1 - 1) || (nGY == y2 + 1))) ||
			   ((nGY >= y1) && (nGY <= y2) && ((nGX == x1 - 1) || (nGX == x2 + 1))));
	if (!bGateOK) {
		strErr = "court.gateX・gateY（入口）は、床の外で床に隣り合うマスにしてください";
		return FALSE;
	}
	if ((nGX >= (int)pMap->nCX) || (nGY >= (int)pMap->nCY) || ((int)W.wSpawnY >= (int)pMap->nCY) ||
		((int)W.wSpawnX0 >= (int)pMap->nCX) || ((int)W.wSpawnX1 >= (int)pMap->nCX) || ((int)W.wScoreY >= (int)pMap->nCY)) {
		strErr = "court の入口・登場場所・得点板がマップの外です";
		return FALSE;
	}
	if (W.wSpawnX0 == W.wSpawnX1) {
		strErr = "court.spawnX0 と spawnX1 は別の列にしてください";
		return FALSE;
	}
	if (((int)W.wSpawnY >= y1) && ((int)W.wSpawnY <= y2) &&
		(((int)W.wSpawnX0 >= x1 && (int)W.wSpawnX0 <= x2) || ((int)W.wSpawnX1 >= x1 && (int)W.wSpawnX1 <= x2))) {
		strErr = "court の登場場所（spawnY・spawnX0・spawnX1）は床の外にしてください";
		return FALSE;
	}
	return TRUE;
}

BOOL ApplyCourt(SUBGAME_SOCCERINFO &W, const JVal &v, std::string &strErr)
{
	static const char *const apszKey[] = { "mapId", "x1", "y1", "x2", "y2", "goalY1", "goalY2", "ballX", "ballY",
										   "gateX", "gateY", "spawnY", "spawnX0", "spawnX1", "scoreY", NULL };
	struct { const char *pszKey; WORD *pw; } aWord[] = {
		{ "x1", &W.wX1 }, { "y1", &W.wY1 }, { "x2", &W.wX2 }, { "y2", &W.wY2 }, { "goalY1", &W.wGoalY1 }, { "goalY2", &W.wGoalY2 },
		{ "ballX", &W.wBallX }, { "ballY", &W.wBallY }, { "gateX", &W.wGateX }, { "gateY", &W.wGateY },
		{ "spawnY", &W.wSpawnY }, { "spawnX0", &W.wSpawnX0 }, { "spawnX1", &W.wSpawnX1 }, { "scoreY", &W.wScoreY }
	};
	const JVal *p;
	size_t i;
	int n;

	if (v.t != JVal::OBJ) {
		strErr = "court はオブジェクトで指定してください";
		return FALSE;
	}
	if (!CheckKeys (v, apszKey, "court.", strErr)) {
		return FALSE;
	}
	if ((p = v.Get ("mapId")) != NULL) {
		if (!GetInt (*p, 0, 65535, n, "court.mapId", strErr)) {
			return FALSE;
		}
		W.dwMapID = (DWORD)n;
	}
	for (i = 0; i < sizeof (aWord) / sizeof (aWord[0]); i ++) {
		if ((p = v.Get (aWord[i].pszKey)) != NULL) {
			if (!GetInt (*p, 0, 1023, n, std::string ("court.") + aWord[i].pszKey, strErr)) {
				return FALSE;
			}
			*aWord[i].pw = (WORD)n;
		}
	}
	return TRUE;
}

BOOL ApplyRules(SUBGAME_SOCCERINFO &W, const JVal &v, std::string &strErr)
{
	static const char *const apszKey[] = { "byWinScore", "timeSec", "noticeFive", "noticeOne",
		"judgeMs", "enterSec", "lineupSec", "leaveSec", "stallSec", "stalemateSec", "stalemateRange", "stalemateRestartSec",
		"yieldBeats", "restartMax", "matchExtraSec", "resetAfterSec", "hearRange", "helperMode", "helperLeaveSec", "ballReturnSec", "greetJitterMs", "kickoffWaitMs", "whistleWaitMs", "scoreboardMode", "scoreboardPushMs", "scoreboardMaxSec", "stepMs", "endReturnBall", "simMaxSec", "pushReactMs", NULL };
	int k;
	const JVal *p;
	int n;

	if (v.t != JVal::OBJ) {
		strErr = "rules はオブジェクトで指定してください";
		return FALSE;
	}
	if (!CheckKeys (v, apszKey, "rules.", strErr)) {
		return FALSE;
	}
	if ((p = v.Get ("byWinScore")) != NULL) {
		if (!GetInt (*p, 1, SOCCERCFG_WIN_MAX, n, "rules.byWinScore", strErr)) {
			return FALSE;
		}
		W.byWinScore = (BYTE)n;
	}
	if ((p = v.Get ("timeSec")) != NULL) {
		if (!GetInt (*p, SOCCERCFG_TIME_MIN, SOCCERCFG_TIME_MAX, n, "rules.timeSec", strErr)) {
			return FALSE;
		}
		W.wTimeSec = (WORD)n;
	}
	if ((p = v.Get ("noticeFive")) != NULL) {
		if (!GetFlag (*p, n, "rules.noticeFive", strErr)) {
			return FALSE;
		}
		W.byNoticeFive = (BYTE)n;
	}
	if ((p = v.Get ("noticeOne")) != NULL) {
		if (!GetFlag (*p, n, "rules.noticeOne", strErr)) {
			return FALSE;
		}
		W.byNoticeOne = (BYTE)n;
	}
	for (k = 0; k < SOCCERTUNE_MAX; k ++) {
		if ((p = v.Get (s_aTuneDef[k].pszKey)) != NULL) {
			if (!GetInt (*p, s_aTuneDef[k].nMin, s_aTuneDef[k].nMax, n, std::string ("rules.") + s_aTuneDef[k].pszKey, strErr)) {
				return FALSE;
			}
			W.wTune[k] = (WORD)(n + s_aTuneDef[k].nBias);
		}
	}
	return TRUE;
}

/* 保存してある texts（JSON のオブジェクト）→ 項目名→文 */
void LoadTextMap(const char *pszBlob, size_t nBufSize, std::map<std::string, std::string> &mapText)
{
	JVal Obj;
	size_t i;

	mapText.clear ();
	if ((memchr (pszBlob, 0, nBufSize) == NULL) || (pszBlob[0] == '\0') || !DungeonGen::ParseJson (pszBlob, Obj) || (Obj.t != JVal::OBJ)) {
		return;
	}
	for (i = 0; i < Obj.o.size (); i ++) {
		if (Obj.o[i].second.t == JVal::STR) {
			mapText[Obj.o[i].first] = Obj.o[i].second.s;
		} else if ((Obj.o[i].second.t == JVal::NUM) && (Obj.o[i].second.n >= 0) && (Obj.o[i].second.n <= 9999) && (Obj.o[i].second.n == floor (Obj.o[i].second.n))) {
			mapText[Obj.o[i].first] = Num ((int)Obj.o[i].second.n);			/* 数の項目（吹き出し番号）は JSON の数で保存する */
		}
	}
}

/* 文の {名前} が知っているものだけで、閉じているか */
BOOL CheckTextVars(const std::string &str, const std::string &strPath, std::string &strErr)
{
	size_t nPos = 0, nEnd;
	int i;

	while ((nPos = str.find ('{', nPos)) != std::string::npos) {
		BOOL bFound = FALSE;

		nEnd = str.find ('}', nPos);
		if (nEnd == std::string::npos) {
			strErr = strPath + " の { が } で閉じていません";
			return FALSE;
		}
		for (i = 0; s_apszTextVar[i]; i ++) {
			if (str.compare (nPos + 1, nEnd - nPos - 1, s_apszTextVar[i]) == 0) {
				bFound = TRUE;
			}
		}
		if (!bFound) {
			std::string strNames;

			for (i = 0; s_apszTextVar[i]; i ++) {
				strNames += std::string (i ? ", " : "") + s_apszTextVar[i];
			}
			strErr = strPath + " の {" + str.substr (nPos + 1, nEnd - nPos - 1) + "} は知らない差し込みです（使えるのは " + strNames + "）";
			return FALSE;
		}
		nPos = nEnd + 1;
	}
	return TRUE;
}

/* 今の texts に Detail.texts を当てる。オブジェクト＝書いた項目だけ変える（空文字でその項目を既定に戻す）・[]＝すべて既定に戻す */
BOOL ApplyTexts(SUBGAME_SOCCERINFO &W, const JVal &v, std::string &strErr)
{
	std::map<std::string, std::string> mapText;
	std::map<std::string, std::string>::iterator it;
	std::string str, strJson;
	size_t i;
	int k;
	JVal Obj;

	LoadTextMap (W.szTexts, sizeof (W.szTexts), mapText);
	if (v.t == JVal::ARR) {
		if (!v.a.empty ()) {
			strErr = "texts はオブジェクトで指定してください（[] ならすべて既定の文に戻します）";
			return FALSE;
		}
		mapText.clear ();
	} else if (v.t == JVal::OBJ) {
		for (i = 0; i < v.o.size (); i ++) {
			const std::string &strKey = v.o[i].first;
			const TextDef *pDef = NULL;

			for (k = 0; k < s_nTextDef; k ++) {
				if (strKey == s_aTextDef[k].pszKey) {
					pDef = &s_aTextDef[k];
				}
			}
			if (pDef == NULL) {
				std::string strNames;

				for (k = 0; k < s_nTextDef; k ++) {
					strNames += std::string (k ? ", " : "") + s_aTextDef[k].pszKey;
				}
				strErr = "texts." + strKey + " は知らない項目です（使えるのは " + strNames + "）";
				return FALSE;
			}
			if (pDef->nNumMax > 0) {
				/* 数の項目：整数（または数字の文字列）。空文字でその項目を既定に戻す */
				const JVal &Val = v.o[i].second;
				int nNum;

				if ((Val.t == JVal::STR) && Val.s.empty ()) {
					mapText.erase (strKey);
					continue;
				}
				if (Val.t == JVal::STR) {
					char *pEnd = NULL;
					long lNum = strtol (Val.s.c_str (), &pEnd, 10);

					if ((Val.s.size () > 4) || (pEnd == NULL) || (*pEnd != '\0') || (lNum < 0) || (lNum > pDef->nNumMax) || !isdigit ((unsigned char)Val.s[0])) {
						strErr = "texts." + strKey + " は 0〜" + Num (pDef->nNumMax) + " の整数で指定してください";
						return FALSE;
					}
					nNum = (int)lNum;
				} else if (!GetInt (Val, 0, pDef->nNumMax, nNum, "texts." + strKey, strErr)) {
					return FALSE;
				}
				mapText[strKey] = Num (nNum);
				continue;
			}
			if (!GetName (v.o[i].second, (size_t)pDef->nMax, TRUE, str, "texts." + strKey, strErr)) {
				return FALSE;
			}
			if (str.empty ()) {
				mapText.erase (strKey);									/* 空 = 既定に戻す */
				continue;
			}
			if (pDef->bWord) {
				if ((str.find ('{') != std::string::npos) || (str.find ('}') != std::string::npos)) {
					strErr = "texts." + strKey + " に { } は使えません";
					return FALSE;
				}
				if ((str[0] == ' ') || (str[str.size () - 1] == ' ')) {
					strErr = "texts." + strKey + " の前後に空白は付けられません";
					return FALSE;
				}
			} else if (!CheckTextVars (str, "texts." + strKey, strErr)) {
				return FALSE;
			}
			mapText[strKey] = str;
		}
	} else {
		strErr = "texts はオブジェクトで指定してください（[] ならすべて既定の文に戻します）";
		return FALSE;
	}
	/* 試合のコマンド語（開始・終了・リセット）は互いに別の語にする（同じだと、どちらの意味か決まらない） */
	{
		std::string strStart, strEnd, strReset, strTactic, strSheet, strRegister;

		for (k = 0; k < s_nTextDef; k ++) {
			std::string strNow = s_aTextDef[k].pszDef;

			if ((it = mapText.find (s_aTextDef[k].pszKey)) != mapText.end ()) {
				strNow = it->second;
			}
			if (strcmp (s_aTextDef[k].pszKey, "cmdStart") == 0) strStart = strNow;
			if (strcmp (s_aTextDef[k].pszKey, "cmdEnd") == 0) strEnd = strNow;
			if (strcmp (s_aTextDef[k].pszKey, "cmdReset") == 0) strReset = strNow;
			if (strcmp (s_aTextDef[k].pszKey, "cmdTactic") == 0) strTactic = strNow;
			if (strcmp (s_aTextDef[k].pszKey, "cmdSheet") == 0) strSheet = strNow;
			if (strcmp (s_aTextDef[k].pszKey, "cmdRegister") == 0) strRegister = strNow;
		}
		if (strTactic == strSheet) {
			strErr = "texts の cmdTactic（作戦を変える語）は、cmdSheet（指示書に変える語）と別の語にしてください";
			return FALSE;
		}
		if ((strRegister == strStart) || (strRegister == strEnd) || (strRegister == strReset)) {
			strErr = "texts の cmdRegister（指示書の登録ページを開く語）は、cmdStart・cmdEnd・cmdReset と別の語にしてください";
			return FALSE;
		}
		if ((strStart == strEnd) || (strStart == strReset)) {
			strErr = "texts の cmdStart（試合を始める語）は、cmdEnd・cmdReset（中断する語）と別の語にしてください";
			return FALSE;
		}
	}
	/* 表の並びで JSON にする（変えた項目だけ） */
	Obj = MakeObj ();
	for (k = 0; k < s_nTextDef; k ++) {
		if ((it = mapText.find (s_aTextDef[k].pszKey)) != mapText.end ()) {
			if (s_aTextDef[k].nNumMax > 0) {
				Add (Obj, s_aTextDef[k].pszKey, MakeNum (atoi (it->second.c_str ())));		/* 数の項目は数で出す */
			} else {
				Add (Obj, s_aTextDef[k].pszKey, MakeStr (it->second));
			}
		}
	}
	if (Obj.o.empty ()) {
		W.szTexts[0] = '\0';
		return TRUE;
	}
	DungeonGen::WriteJson (Obj, strJson);
	if (strJson.size () >= sizeof (W.szTexts)) {
		strErr = "texts が大きすぎます（JSON で " + Num ((int)sizeof (W.szTexts) - 1) + " バイトまで）。短くしてください";
		return FALSE;
	}
	strcpy (W.szTexts, strJson.c_str ());
	return TRUE;
}

/* 保存してある（または既定の）作戦の表 */
void EffectiveTactics(const SUBGAME_SOCCERINFO &W, std::vector<SOCCERTACTIC> &aTactic)
{
	JVal Arr;
	std::string strErr;

	if (!ParseBlob (W.szTactics, sizeof (W.szTactics), Arr) || !ReadTactics (Arr, aTactic, "tactics", strErr) || aTactic.empty ()) {
		SoccerTacticDefaults (aTactic);
	}
}

} /* namespace */

BOOL SoccerConfigApply(PSUBGAME_SOCCERINFO pInfo, const JVal &Detail, std::string &strErr)
{
	static const char *const apszKey[] = { "court", "rules", "teams", "tactics", "texts", NULL };
	std::vector<SUBGAME_SOCCERINFO> aWork (1);
	SUBGAME_SOCCERINFO &W = aWork[0];
	const JVal *p;
	std::vector<SoccerTeam> aTeam;
	std::vector<SOCCERTACTIC> aTactic;
	size_t i, j;

	if (Detail.t != JVal::OBJ) {
		strErr = "detail はオブジェクトで指定してください";
		return FALSE;
	}
	if (!CheckKeys (Detail, apszKey, "detail.", strErr)) {
		return FALSE;
	}
	CopyMemory (&W, pInfo, sizeof (W));
	if ((p = Detail.Get ("court")) != NULL) {
		if (!ApplyCourt (W, *p, strErr)) {
			return FALSE;
		}
	}
	if ((p = Detail.Get ("rules")) != NULL) {
		if (!ApplyRules (W, *p, strErr)) {
			return FALSE;
		}
	}
	if ((p = Detail.Get ("teams")) != NULL) {
		std::string str;

		if (p->t == JVal::ARR && p->a.empty ()) {
			W.szTeams[0] = '\0';
		} else {
			if (!ReadTeams (*p, aTeam, "teams", strErr)) {
				return FALSE;
			}
			str = TeamsToJson (aTeam);
			if (str.size () >= sizeof (W.szTeams)) {
				strErr = "teams が大きすぎます";
				return FALSE;
			}
			strcpy (W.szTeams, str.c_str ());
		}
	}
	if ((p = Detail.Get ("tactics")) != NULL) {
		std::string str;

		if (p->t == JVal::ARR && p->a.empty ()) {
			W.szTactics[0] = '\0';
		} else {
			if (!ReadTactics (*p, aTactic, "tactics", strErr)) {
				return FALSE;
			}
			str = TacticsToJson (aTactic);
			if (str.size () >= sizeof (W.szTactics)) {
				strErr = "tactics（作戦の表）が大きすぎます。作戦かルールを減らしてください";
				return FALSE;
			}
			strcpy (W.szTactics, str.c_str ());
		}
	}
	if ((p = Detail.Get ("texts")) != NULL) {
		if (!ApplyTexts (W, *p, strErr)) {
			return FALSE;
		}
	}
	if (!CheckCourt (W, strErr)) {
		return FALSE;
	}
	/* チームの作戦番号は、使う作戦の表（設定の作戦、無ければ既定の 2 種）にあるものだけ */
	{
		JVal Arr;
		std::vector<SOCCERTACTIC> aEff;

		EffectiveTactics (W, aEff);
		aTeam.clear ();
		if (ParseBlob (W.szTeams, sizeof (W.szTeams), Arr) && !ReadTeams (Arr, aTeam, "teams", strErr)) {
			return FALSE;
		}
		for (i = 0; i < aTeam.size (); i ++) {
			BOOL bFound = FALSE;

			for (j = 0; j < aEff.size (); j ++) {
				if (aEff[j].nID == aTeam[i].nTacticID) {
					bFound = TRUE;
				}
			}
			if (!bFound) {
				strErr = "teams[" + Num ((int)i) + "].tacticId の作戦 " + Num (aTeam[i].nTacticID) + " が、作戦の表（tactics）にありません";
				return FALSE;
			}
		}
	}
	CopyMemory (pInfo, &W, sizeof (W));
	return TRUE;
}

std::string SoccerConfigToJson(const SUBGAME_SOCCERINFO *p)
{
	std::string str;
	JVal Arr;

	str = "{\"court\":{\"mapId\":" + Num ((int)p->dwMapID) +
		",\"x1\":" + Num (p->wX1) + ",\"y1\":" + Num (p->wY1) + ",\"x2\":" + Num (p->wX2) + ",\"y2\":" + Num (p->wY2) +
		",\"goalY1\":" + Num (p->wGoalY1) + ",\"goalY2\":" + Num (p->wGoalY2) +
		",\"ballX\":" + Num (p->wBallX) + ",\"ballY\":" + Num (p->wBallY) +
		",\"gateX\":" + Num (p->wGateX) + ",\"gateY\":" + Num (p->wGateY) +
		",\"spawnY\":" + Num (p->wSpawnY) + ",\"spawnX0\":" + Num (p->wSpawnX0) + ",\"spawnX1\":" + Num (p->wSpawnX1) +
		",\"scoreY\":" + Num (p->wScoreY) + "}" +
		",\"rules\":{\"byWinScore\":" + Num (p->byWinScore) + ",\"timeSec\":" + Num (p->wTimeSec) +
		",\"noticeFive\":" + Num (p->byNoticeFive ? 1 : 0) + ",\"noticeOne\":" + Num (p->byNoticeOne ? 1 : 0);
	for (int k = 0; k < SOCCERTUNE_MAX; k ++) {
		str += std::string (",\"") + s_aTuneDef[k].pszKey + "\":" + Num (TuneValue (p->wTune[k], k));
	}
	str += "}";
	str += ",\"teams\":";
	str += ParseBlob (p->szTeams, sizeof (p->szTeams), Arr) ? std::string (p->szTeams) : std::string ("[]");
	str += ",\"tactics\":";
	str += ParseBlob (p->szTactics, sizeof (p->szTactics), Arr) ? std::string (p->szTactics) : std::string ("[]");
	{
		std::map<std::string, std::string> mapText;

		LoadTextMap (p->szTexts, sizeof (p->szTexts), mapText);
		str += ",\"texts\":";
		str += mapText.empty () ? std::string ("{}") : std::string (p->szTexts);
	}
	str += "}";
	return str;
}

/* ========================================================================= */
/* 反映																		 */
/* ========================================================================= */

void SoccerConfigCommitPending(void)
{
	Init ();
	if (s_bPendingDirty) {
		s_Court = s_CourtPending;
		s_Entry = s_EntryPending;
		s_bPendingDirty = false;
	}
}

void SoccerConfigRefresh(void)
{
	const SUBGAME_SOCCERINFO *pInfo = NULL;
	std::vector<SOCCERTACTIC> aTactic;
	int i;

	Init ();
	for (i = 0; i < g_aSubaGameInfo.GetSize (); i ++) {
		PSUBGAMEINFO pSub = g_aSubaGameInfo[i];

		if (pSub && (pSub->byType == SUBGAMEID_SOCCER) && pSub->pInfo) {
			pInfo = (const SUBGAME_SOCCERINFO *)pSub->pInfo;
			break;
		}
	}
	s_aTeam.clear ();
	s_mapText.clear ();
	if (pInfo == NULL) {
		/* 設定が無い：組み込みの既定 */
		s_CourtPending = SoccerGetCourtDefault ();
		s_EntryPending = SoccerGetEntryDefault ();
		s_nWinScore = SOCCER_WIN_SCORE;
		s_dwTimeLimitMs = SOCCER_TIME_LIMIT_MS;
		s_bNoticeFive = s_bNoticeOne = TRUE;
		s_bActive = false;
		for (i = 0; i < SOCCERTUNE_MAX; i ++) {
			s_adwTune[i] = (DWORD)s_aTuneDef[i].nDef;
		}
		SoccerTacticDefaults (aTactic);
	} else {
		JVal Arr;
		std::string strErr;
		std::vector<SoccerTeam> aTeam;

		InfoToCourt (pInfo, s_CourtPending, s_EntryPending);
		s_nWinScore = (pInfo->byWinScore >= 1) ? pInfo->byWinScore : SOCCER_WIN_SCORE;
		s_dwTimeLimitMs = (DWORD)((pInfo->wTimeSec >= SOCCERCFG_TIME_MIN) ? pInfo->wTimeSec : SOCCER_TIME_LIMIT_MS / 1000) * 1000;
		s_bNoticeFive = pInfo->byNoticeFive ? TRUE : FALSE;
		s_bNoticeOne = pInfo->byNoticeOne ? TRUE : FALSE;
		s_bActive = true;
		for (i = 0; i < SOCCERTUNE_MAX; i ++) {
			s_adwTune[i] = (DWORD)TuneValue (pInfo->wTune[i], i);
		}
		if (ParseBlob (pInfo->szTeams, sizeof (pInfo->szTeams), Arr) && ReadTeams (Arr, aTeam, "teams", strErr)) {
			s_aTeam = aTeam;
		}
		EffectiveTactics (*pInfo, aTactic);
		LoadTextMap (pInfo->szTexts, sizeof (pInfo->szTexts), s_mapText);
	}
	SoccerTacticLoad (aTactic);												/* 作戦の表はすぐ入れ替える（選手は判断のたびに引き直す） */
	s_bPendingDirty = true;
	if (SoccerMatchGetState () == SOCCERSTATE_IDLE) {
		SoccerConfigCommitPending ();										/* 試合が無ければコート・登場場所もすぐ */
	}
}

int SoccerConfigGetTeamCount(void)
{
	return (int)s_aTeam.size ();
}

SoccerTeam SoccerConfigGetTeam(int nIndex)
{
	if ((nIndex < 0) || (nIndex >= (int)s_aTeam.size ())) {
		return SoccerTeamDefault ((nIndex == 1) ? 1 : 0);
	}
	return s_aTeam[nIndex];
}

void SoccerConfigGetRules(int *pnWinScore, DWORD *pdwTimeLimitMs, BOOL *pbNoticeFive, BOOL *pbNoticeOne)
{
	*pnWinScore = s_nWinScore;
	*pdwTimeLimitMs = s_dwTimeLimitMs;
	*pbNoticeFive = s_bNoticeFive;
	*pbNoticeOne = s_bNoticeOne;
}

BOOL SoccerConfigIsActive(void)
{
	return s_bActive ? TRUE : FALSE;
}

DWORD SoccerConfigTune(int nIndex)
{
	Init ();
	return ((nIndex >= 0) && (nIndex < SOCCERTUNE_MAX)) ? s_adwTune[nIndex] : 0;
}

const char *SoccerConfigTuneName(int nIndex)
{
	return ((nIndex >= 0) && (nIndex < SOCCERTUNE_MAX)) ? s_aTuneDef[nIndex].pszKey : NULL;
}

void SoccerConfigTuneRange(int nIndex, int *pnDef, int *pnMin, int *pnMax)
{
	if ((nIndex < 0) || (nIndex >= SOCCERTUNE_MAX)) {
		*pnDef = *pnMin = *pnMax = 0;
		return;
	}
	*pnDef = s_aTuneDef[nIndex].nDef;
	*pnMin = s_aTuneDef[nIndex].nMin;
	*pnMax = s_aTuneDef[nIndex].nMax;
}

/* ========================================================================= */
/* 受付・選手の台詞															 */
/* ========================================================================= */

int SoccerConfigTextCount(void)
{
	return s_nTextDef;
}

const char *SoccerConfigTextKey(int nIndex)
{
	return ((nIndex >= 0) && (nIndex < s_nTextDef)) ? s_aTextDef[nIndex].pszKey : NULL;
}

std::string SoccerConfigTextDefault(const char *pszKey)
{
	int k;

	for (k = 0; k < s_nTextDef; k ++) {
		if (strcmp (pszKey, s_aTextDef[k].pszKey) == 0) {
			return s_aTextDef[k].pszDef;
		}
	}
	return std::string ();
}

std::string SoccerConfigText(const char *pszKey)
{
	std::map<std::string, std::string>::iterator it = s_mapText.find (pszKey);

	if (it != s_mapText.end () && !it->second.empty ()) {
		return it->second;
	}
	return SoccerConfigTextDefault (pszKey);
}

int SoccerConfigTextNum(const char *pszKey)
{
	int k;

	for (k = 0; k < s_nTextDef; k ++) {
		if ((strcmp (pszKey, s_aTextDef[k].pszKey) == 0) && (s_aTextDef[k].nNumMax > 0)) {
			int nNum = atoi (SoccerConfigText (pszKey).c_str ());

			return ((nNum >= 0) && (nNum <= s_aTextDef[k].nNumMax)) ? nNum : atoi (s_aTextDef[k].pszDef);
		}
	}
	return 0;
}

std::string SoccerTextFormat(const std::string &strTmpl, const std::map<std::string, std::string> &mapVar)
{
	std::string strRet;
	size_t nPos = 0, nOpen, nClose;

	while ((nOpen = strTmpl.find ('{', nPos)) != std::string::npos) {
		nClose = strTmpl.find ('}', nOpen);
		if (nClose == std::string::npos) {
			break;
		}
		std::map<std::string, std::string>::const_iterator it = mapVar.find (strTmpl.substr (nOpen + 1, nClose - nOpen - 1));

		strRet += strTmpl.substr (nPos, nOpen - nPos);
		if (it != mapVar.end ()) {
			strRet += it->second;
		}
		nPos = nClose + 1;
	}
	strRet += strTmpl.substr (nPos);
	return strRet;
}

std::string SoccerConfigTextF(const char *pszKey, const std::map<std::string, std::string> &mapVar)
{
	return SoccerTextFormat (SoccerConfigText (pszKey), mapVar);
}

/* ========================================================================= */
/* プレイヤーの指示書（段階 3-d）												 */
/* ========================================================================= */

namespace {

std::vector<SoccerSheet>	s_aSheet;										/* 登録されている指示書（Node が渡した写し） */

/* 指示書の名前：1〜31 バイト・制御文字と @（受付の台詞の制御コード）は使えない・前後に空白（半角・全角）は付けられない（聞き取りで前後の空白を落とすため） */
BOOL SheetNameOk(const std::string &strName, std::string &strErr)
{
	size_t i;

	if (strName.empty ()) {
		strErr = "名前は空にできません";
		return FALSE;
	}
	if (strName.size () > (size_t)SOCCERCFG_NAME_MAX) {
		strErr = "名前は " + Num (SOCCERCFG_NAME_MAX) + " バイト以内にしてください（日本語はほぼ 10 文字）";
		return FALSE;
	}
	for (i = 0; i < strName.size (); i ++) {
		if (((unsigned char)strName[i] < 0x20) || (strName[i] == 0x7F)) {
			strErr = "名前に制御文字は使えません";
			return FALSE;
		}
		if (strName[i] == '@') {
			strErr = "名前に @ は使えません";
			return FALSE;
		}
	}
	if ((strName[0] == ' ') || (strName[strName.size () - 1] == ' ') ||
		(strName.compare (0, 3, "\xE3\x80\x80") == 0) ||
		((strName.size () >= 3) && (strName.compare (strName.size () - 3, 3, "\xE3\x80\x80") == 0))) {
		strErr = "名前の前後に空白は付けられません";
		return FALSE;
	}
	return TRUE;
}

BOOL SheetDescOk(const std::string &strDesc, std::string &strErr)
{
	size_t i;

	if (strDesc.size () > (size_t)SOCCERCFG_DESC_MAX) {
		strErr = "説明は " + Num (SOCCERCFG_DESC_MAX) + " バイト以内にしてください";
		return FALSE;
	}
	for (i = 0; i < strDesc.size (); i ++) {
		if ((unsigned char)strDesc[i] < 0x20) {
			strErr = "説明に制御文字は使えません";
			return FALSE;
		}
	}
	return TRUE;
}

/* 作戦表（JVal）を検証して T に読む。id は無ければ 0・あっても 0 にする。名前は strName、説明は pstrDesc（NULL なら作戦表のまま）。正規化した JSON も返す */
BOOL ReadSheetTactic(JVal v, const std::string &strName, const std::string *pstrDesc, SOCCERTACTIC &T, std::string &strNormal, std::string &strErr, bool bAllowBrain = false)
{
	if (v.t != JVal::OBJ) {
		strErr = "tactic（作戦表）はオブジェクトで指定してください";
		return FALSE;
	}
	if (v.Get ("id") == NULL) {
		v.o.insert (v.o.begin (), std::make_pair (std::string ("id"), MakeNum (0)));
	}
	T = SOCCERTACTIC ();
	if (!ReadTactic (v, T, "tactic", strErr)) {
		return FALSE;
	}
	if (!bAllowBrain && !T.strBrain.empty ()) {
		strErr = "brainScript（チームの頭脳スクリプト）は、プレイヤーの指示書には使えません（作戦の表だけ）";
		return FALSE;
	}
	T.nID = 0;
	T.strName = strName;
	if (pstrDesc) {
		T.strDesc = *pstrDesc;
	}
	strNormal.clear ();
	DungeonGen::WriteJson (TacticToJVal (T), strNormal);
	if (strNormal.size () > (size_t)SOCCERCFG_SHEET_JSON_MAX + (bAllowBrain ? (size_t)SOCCERBRAIN_SCRIPT_MAX * 2 : 0)) {	/* 頭脳スクリプトを許す試せるページでは、その分（エスケープ込み）を足す */
		strErr = "tactic（作戦表）が大きすぎます（" + Num ((int)strNormal.size ()) + " バイト。上限は " + Num (SOCCERCFG_SHEET_JSON_MAX) + " バイト）。ルールか params を減らしてください";
		return FALSE;
	}
	return TRUE;
}

} /* namespace */

BOOL SoccerSheetCheck(const char *pszName, const char *pszDesc, const char *pszTacticJson, std::string &strOut)
{
	std::string strName = pszName ? pszName : "", strDesc = pszDesc ? pszDesc : "", strNormal;
	JVal v;
	SOCCERTACTIC T;
	size_t i;

	if (!SheetNameOk (strName, strOut)) {
		return FALSE;
	}
	if (!SheetDescOk (strDesc, strOut)) {
		return FALSE;
	}
	if ((pszTacticJson == NULL) || (strlen (pszTacticJson) > (size_t)SOCCERCFG_TACTICS_JSON) || !DungeonGen::ParseJson (pszTacticJson, v)) {
		strOut = "tactic（作戦表）が JSON として読めないか、大きすぎます";
		return FALSE;
	}
	if (!ReadSheetTactic (v, strName, &strDesc, T, strNormal, strOut)) {
		return FALSE;
	}
	strOut = strNormal;
	return TRUE;
}

/* ------------------------------------------------------------------------- */
/* 指示書スクリプト（SboSvrSoccerScript.cpp の変換に、既存の作戦表の検証を必ず通す）		 */
/* ------------------------------------------------------------------------- */

namespace {

/* 作戦表の検証（ReadTactic）の理由（"tactic.rules[2].when[0].param …" の形）から、元のスクリプトの行を探す。見つからなければ 0 */
int ScriptLineOfError(const std::string &strMsg, const SoccerScriptMap &Map)
{
	size_t p = strMsg.find (".rules[");

	if (p != std::string::npos) {
		int nRule = atoi (strMsg.c_str () + p + 7);

		if ((nRule >= 0) && (nRule < (int)Map.aRule.size ())) {
			const SoccerScriptRuleSrc &S = Map.aRule[nRule];
			size_t q;

			if (strMsg.find (".when[", p) != std::string::npos) {
				return S.nCondLine;
			}
			if ((q = strMsg.find (".do[", p)) != std::string::npos) {
				int nAct = atoi (strMsg.c_str () + q + 4);

				return ((nAct >= 0) && (nAct < (int)S.aActLine.size ())) ? S.aActLine[nAct] : S.nLine;
			}
			return S.nLine;
		}
	}
	if ((p = strMsg.find (".params.")) != std::string::npos) {
		size_t nEnd = strMsg.find (' ', p + 8);
		std::map<std::string, int>::const_iterator it = Map.mapParamLine.find (strMsg.substr (p + 8, (nEnd == std::string::npos ? strMsg.size () : nEnd) - p - 8));

		return (it != Map.mapParamLine.end ()) ? it->second : 0;
	}
	if (strMsg.find (".roles") != std::string::npos) {
		return Map.nRolesLine;
	}
	if (strMsg.find (".desc") != std::string::npos) {
		return Map.nDescLine;
	}
	if (strMsg.find (".name") != std::string::npos) {
		return Map.nNameLine;
	}
	if (strMsg.find (".id") != std::string::npos) {
		return Map.nIdLine;
	}
	return 0;
}

void ScriptErrorFromTactic(const std::string &strMsg, const SoccerScriptMap &Map, SboScript::Error &Err)
{
	SboScript::SetError (Err, ScriptLineOfError (strMsg, Map), 0, "作戦表の検証に通りません：" + strMsg, "");
}

} /* namespace */

BOOL SoccerScriptToTacticJson(const char *pszScript, std::string &strJson, SboScript::Error &Err)
{
	JVal Tactic;
	SoccerScriptMap Map;
	SOCCERTACTIC T;
	std::string strMsg;

	Err = SboScript::Error ();
	if (pszScript == NULL) {
		SboScript::SetError (Err, 0, 0, "スクリプトが渡されていません", "");
		return FALSE;
	}
	if (!SoccerScriptParse (pszScript, Tactic, Map, Err)) {
		return FALSE;
	}
	if (!ReadTactic (Tactic, T, "tactic", strMsg)) {
		ScriptErrorFromTactic (strMsg, Map, Err);
		return FALSE;
	}
	strJson.clear ();
	DungeonGen::WriteJson (TacticToJVal (T), strJson);
	return TRUE;
}

BOOL SoccerScriptCompile(const char *pszScript, const char *pszName, const char *pszDesc, std::string &strTactic, std::string &strNameOut, std::string &strDescOut, SboScript::Error &Err)
{
	JVal Tactic;
	SoccerScriptMap Map;
	SOCCERTACTIC T;
	std::string strMsg, strName, strDesc;
	bool bNameGiven = (pszName != NULL) && (*pszName != '\0');

	Err = SboScript::Error ();
	if (pszScript == NULL) {
		SboScript::SetError (Err, 0, 0, "スクリプトが渡されていません", "");
		return FALSE;
	}
	if (!SoccerScriptParse (pszScript, Tactic, Map, Err)) {
		return FALSE;
	}
	strName = bNameGiven ? pszName : Map.strName;
	strDesc = ((pszDesc != NULL) && (*pszDesc != '\0')) ? pszDesc : Map.strDesc;
	if (strName.empty ()) {
		SboScript::SetError (Err, 0, 0, "名前が決まっていません", "名前の欄に書くか、スクリプトの先頭に「作戦 名前」の行を書いてください");
		return FALSE;
	}
	if (!SheetNameOk (strName, strMsg) || !SheetDescOk (strDesc, strMsg)) {
		SboScript::SetError (Err, bNameGiven ? 0 : Map.nNameLine, 0, strMsg, "");
		return FALSE;
	}
	if (!ReadSheetTactic (Tactic, strName, &strDesc, T, strTactic, strMsg)) {
		ScriptErrorFromTactic (strMsg, Map, Err);
		return FALSE;
	}
	strNameOut = strName;
	strDescOut = strDesc;
	return TRUE;
}

BOOL SoccerTacticNormalizeJson(const char *pszTacticJson, std::string &strOut, std::string &strErr)
{
	JVal v;
	SOCCERTACTIC T;

	if ((pszTacticJson == NULL) || !DungeonGen::ParseJson (pszTacticJson, v) || (v.t != JVal::OBJ)) {
		strErr = "tactic（作戦表）が JSON のオブジェクトとして読めません";
		return FALSE;
	}
	if (v.Get ("id") == NULL) {
		v.o.insert (v.o.begin (), std::make_pair (std::string ("id"), MakeNum (0)));
	}
	if (!ReadTactic (v, T, "tactic", strErr)) {
		return FALSE;
	}
	strOut = SoccerTacticToJson (T);
	return TRUE;
}

std::string SoccerTacticToJson(const SOCCERTACTIC &T)
{
	std::string str;

	DungeonGen::WriteJson (TacticToJVal (T), str);
	return str;
}

BOOL SoccerScriptFromTacticJson(const char *pszTacticJson, BOOL bMeta, std::string &strScript, std::string &strErr)
{
	JVal v;
	SOCCERTACTIC T;

	if ((pszTacticJson == NULL) || (strlen (pszTacticJson) > (size_t)SOCCERCFG_TACTICS_JSON) || !DungeonGen::ParseJson (pszTacticJson, v)) {
		strErr = "tactic（作戦表）が JSON として読めないか、大きすぎます";
		return FALSE;
	}
	if (v.t != JVal::OBJ) {
		strErr = "tactic（作戦表）はオブジェクトで指定してください";
		return FALSE;
	}
	if (v.Get ("id") == NULL) {
		v.o.insert (v.o.begin (), std::make_pair (std::string ("id"), MakeNum (0)));
	}
	if (!ReadTactic (v, T, "tactic", strErr)) {
		return FALSE;
	}
	strScript = SoccerScriptWrite (T, bMeta != FALSE);
	return TRUE;
}

int SoccerSheetLoad(const char *pszJson, std::string &strErr)
{
	JVal Arr;
	std::vector<SoccerSheet> aNew;
	size_t i;

	if ((pszJson == NULL) || !DungeonGen::ParseJson (pszJson, Arr) || (Arr.t != JVal::ARR)) {
		strErr = "指示書の登録は配列の JSON で渡してください";
		return -1;
	}
	for (i = 0; i < Arr.a.size (); i ++) {
		const JVal &E = Arr.a[i];
		const JVal *pID = E.Get ("id"), *pOwner = E.Get ("owner"), *pName = E.Get ("name"), *pPublic = E.Get ("public"), *pTactic = E.Get ("tactic");
		SoccerSheet S;
		std::string strNormal, strWhy;

		if ((E.t != JVal::OBJ) || !pID || (pID->t != JVal::STR) || pID->s.empty () || (pID->s.size () > 32) ||
			!pOwner || (pOwner->t != JVal::STR) || pOwner->s.empty () || !pName || (pName->t != JVal::STR) || !pTactic) {
			continue;
		}
		if (!SheetNameOk (pName->s, strWhy) || !ReadSheetTactic (*pTactic, pName->s, NULL, S.Tactic, strNormal, strWhy)) {
			continue;
		}
		S.strID = pID->s;
		S.strOwner = pOwner->s;
		S.strName = pName->s;
		S.bPublic = pPublic && (((pPublic->t == JVal::BOOL_) && pPublic->b) || ((pPublic->t == JVal::NUM) && (pPublic->n != 0)));
		aNew.push_back (S);
	}
	s_aSheet.swap (aNew);
	return (int)s_aSheet.size ();
}

int SoccerSheetCount(void)
{
	return (int)s_aSheet.size ();
}

const SoccerSheet *SoccerSheetFindMine(const char *pszName, const char *pszAcc)
{
	size_t i;

	if ((pszName == NULL) || (pszAcc == NULL) || (pszAcc[0] == '\0')) {
		return NULL;
	}
	for (i = 0; i < s_aSheet.size (); i ++) {
		if ((s_aSheet[i].strOwner == pszAcc) && (s_aSheet[i].strName == pszName)) {
			return &s_aSheet[i];
		}
	}
	return NULL;
}

const SoccerSheet *SoccerSheetFindPublic(const char *pszName, const char *pszAcc)
{
	size_t i;

	if (pszName == NULL) {
		return NULL;
	}
	for (i = 0; i < s_aSheet.size (); i ++) {
		if (s_aSheet[i].bPublic && (s_aSheet[i].strName == pszName) && (!pszAcc || (s_aSheet[i].strOwner != pszAcc))) {
			return &s_aSheet[i];
		}
	}
	return NULL;
}

BOOL SoccerSheetIsOthersPrivate(const char *pszName, const char *pszAcc)
{
	size_t i;

	if (pszName == NULL) {
		return FALSE;
	}
	for (i = 0; i < s_aSheet.size (); i ++) {
		if (!s_aSheet[i].bPublic && (s_aSheet[i].strName == pszName) && (!pszAcc || (s_aSheet[i].strOwner != pszAcc))) {
			return TRUE;
		}
	}
	return FALSE;
}

/* 頭脳スクリプトの保存前の検査（保存しない。管理者の頭脳エディタ用。docs/soccer-brain.md「段階 2」）。
   {"ok":true,"bytes":N,"limit":16384} か {"ok":false,"error":"…","line":N,"reason":"…"}。line は Lua のメッセージの "brain:行番号:" から（無ければ 0）。
   中身の検査は作戦の保存（ReadTactic）と同じ関数（SoccerBrainTextCheck）なので、ここで通れば保存も通る */
std::string SoccerBrainCheckJson(const char *pszScript)
{
	JVal o = MakeObj ();
	std::string strScript = pszScript ? pszScript : "", strWhy, str;

	Add (o, "limit", MakeNum (SOCCERBRAIN_SCRIPT_MAX));
	Add (o, "bytes", MakeNum ((int)strScript.size ()));
	if (strScript.empty ()) {
		strWhy = " が空です";
	}
	if (!strScript.empty () && SoccerBrainTextCheck (strScript, strWhy)) {
		Add (o, "ok", MakeBool (true));
	} else {
		SboScript::Error Err;

		SoccerBrainParseError (strWhy, Err);
		Add (o, "ok", MakeBool (false));
		Add (o, "error", MakeStr ("brainScript" + strWhy));
		Add (o, "line", MakeNum (Err.nLine));
		Add (o, "reason", MakeStr (Err.strReason));
	}
	DungeonGen::WriteJson (o, str);
	return str;
}

/* ------------------------------------------------------------------------- */
/* 試せるページ（シミュレーション）の入口										 */
/* ------------------------------------------------------------------------- */

namespace {

#define SOCCERSIM_REQ_MAX	(262144)								/* 受け取る要求の大きさの上限（バイト。作戦表 2 つ＋スクリプトに十分） */

/* 失敗の JSON */
std::string SimErrJson(const std::string &strMsg, const char *pszSide, const SboScript::Error *pErr)
{
	JVal o = MakeObj ();

	Add (o, "ok", MakeBool (false));
	Add (o, "error", MakeStr (strMsg));
	if (pszSide) {
		Add (o, "side", MakeStr (pszSide));
	}
	if (pErr) {
		Add (o, "line", MakeNum (pErr->nLine));
		Add (o, "col", MakeNum (pErr->nCol));
		Add (o, "reason", MakeStr (pErr->strReason));
		Add (o, "hint", MakeStr (pErr->strHint));
	}
	std::string str;
	DungeonGen::WriteJson (o, str);
	return str;
}

/* 片側の指定（{kind, name?, id?, tactic?, script?}）を読む。だめなら FALSE で strOut に失敗の JSON */
BOOL SimReadSide(const JVal *pSide, const char *pszSide, SoccerSimSide &Out, std::string &strOut)
{
	const JVal *pKind, *pName, *pID, *pTactic, *pScript;
	std::string strKind, strName, strWhy;
	const char *pszWord = (strcmp (pszSide, "left") == 0) ? "左" : "右";

	if ((pSide == NULL) || (pSide->t != JVal::OBJ)) {
		strOut = SimErrJson(std::string (pszWord) + "チームの作戦が指定されていません", pszSide, NULL);
		return FALSE;
	}
	pKind = pSide->Get ("kind");
	pName = pSide->Get ("name");
	pID = pSide->Get ("id");
	pTactic = pSide->Get ("tactic");
	pScript = pSide->Get ("script");
	strKind = (pKind && (pKind->t == JVal::STR)) ? pKind->s : "";
	if (pName && (pName->t != JVal::STR)) {
		strOut = SimErrJson(std::string (pszWord) + "チームの name は文字列で指定してください", pszSide, NULL);
		return FALSE;
	}
	strName = pName ? pName->s : "";
	if (strName.size () > (size_t)SOCCERCFG_NAME_MAX) {
		strName.resize (SOCCERCFG_NAME_MAX);
		while (!strName.empty () && (((unsigned char)strName[strName.size () - 1] & 0xC0) == 0x80)) {
			strName.resize (strName.size () - 1);					/* 文字の途中で切らない */
		}
		if (!strName.empty () && ((unsigned char)strName[strName.size () - 1] >= 0xC0)) {
			strName.resize (strName.size () - 1);
		}
	}
	if (strKind == "base") {
		const SOCCERTACTIC *pT = NULL;

		if (pID && (pID->t == JVal::NUM)) {
			pT = SoccerTacticGet ((int)pID->n);
		} else if (!strName.empty ()) {
			pT = SoccerTacticFindByName (strName.c_str ());
		}
		if (pT == NULL) {
			strOut = SimErrJson(std::string (pszWord) + "チームの基本の作戦「" + strName + "」はありません", pszSide, NULL);
			return FALSE;
		}
		Out.nKind = 0;
		Out.nTacticID = pT->nID;
		Out.strLabel = pT->strName;
		return TRUE;
	}
	if (strKind == "tactic") {
		JVal Tactic;
		std::string strNormal;
		SOCCERTACTIC T;

		if ((pTactic == NULL) || (pTactic->t != JVal::OBJ)) {
			strOut = SimErrJson(std::string (pszWord) + "チームの tactic（作戦表）はオブジェクトで指定してください", pszSide, NULL);
			return FALSE;
		}
		if (strName.empty ()) {
			strName = "無題";
		}
		if (!ReadSheetTactic (*pTactic, strName, NULL, T, strNormal, strWhy, true)) {
			SboScript::Error Err;

			SoccerBrainParseError (strWhy, Err);				/* brainScript の書き間違いなら、行番号つきで返す（管理者の頭脳エディタが行を示す） */
			strOut = SimErrJson(std::string (pszWord) + "チームの作戦表が使えません：" + strWhy, pszSide, (strWhy.find ("brainScript") != std::string::npos && Err.nLine > 0) ? &Err : NULL);
			return FALSE;
		}
		Out.nKind = 1;
		Out.Tactic = T;
		Out.strLabel = strName;
		return TRUE;
	}
	if (strKind == "brain") {
		/* 頭脳スクリプト（Lua）だけを渡して試す：{kind:"brain", script, name?, fallback?}。fallback は退避（頭脳が失敗した時）と整列の持ち場・役割に使う
		   基本の作戦の番号（既定 1）。保存と同じ検査を通す。管理者の頭脳エディタ用（Node 側で管理者だけに開く） */
		const JVal *pFb = pSide->Get ("fallback");
		const SOCCERTACTIC *pBase;
		SboScript::Error Err;

		if ((pScript == NULL) || (pScript->t != JVal::STR)) {
			strOut = SimErrJson(std::string (pszWord) + "チームの script（Lua のスクリプト）は文字列で指定してください", pszSide, NULL);
			return FALSE;
		}
		if (pFb && (pFb->t != JVal::NUM)) {
			strOut = SimErrJson(std::string (pszWord) + "チームの fallback（退避に使う基本の作戦の番号）は数で指定してください", pszSide, NULL);
			return FALSE;
		}
		if (strName.empty ()) {
			strName = "頭脳";
		}
		if (pScript->s.empty ()) {
			strOut = SimErrJson(std::string (pszWord) + "チームの script が空です", pszSide, NULL);
			return FALSE;
		}
		if (!SoccerBrainTextCheck (pScript->s, strWhy)) {
			SoccerBrainParseError (strWhy, Err);
			strOut = SimErrJson(std::string (pszWord) + "チームの頭脳スクリプトが使えません：" + strWhy, pszSide, &Err);
			return FALSE;
		}
		pBase = SoccerTacticGet (pFb ? (int)pFb->n : 1);
		if (pBase == NULL) {
			strOut = SimErrJson(std::string (pszWord) + "チームの退避に使う基本の作戦（fallback）がありません", pszSide, NULL);
			return FALSE;
		}
		Out.nKind = 1;
		Out.Tactic = *pBase;
		Out.Tactic.nID = 0;
		Out.Tactic.strName = strName;
		Out.Tactic.strBrain = pScript->s;
		Out.strLabel = strName;
		return TRUE;
	}
	if (strKind == "script") {
		std::string strTactic, strNameOut, strDescOut;
		SboScript::Error Err;
		JVal Tactic;
		SOCCERTACTIC T;
		std::string strNormal;

		if ((pScript == NULL) || (pScript->t != JVal::STR)) {
			strOut = SimErrJson(std::string (pszWord) + "チームの script（スクリプト）は文字列で指定してください", pszSide, NULL);
			return FALSE;
		}
		if (strName.empty ()) {
			strName = "試し";
		}
		if (!SoccerScriptCompile (pScript->s.c_str (), strName.c_str (), "", strTactic, strNameOut, strDescOut, Err)) {
			strOut = SimErrJson(std::string (pszWord) + "チームのスクリプト " + SboScript::FormatError (Err), pszSide, &Err);
			return FALSE;
		}
		if (!DungeonGen::ParseJson (strTactic.c_str (), Tactic) || !ReadSheetTactic (Tactic, strNameOut, &strDescOut, T, strNormal, strWhy)) {
			strOut = SimErrJson(std::string (pszWord) + "チームのスクリプトを作戦表にできませんでした：" + strWhy, pszSide, NULL);
			return FALSE;
		}
		Out.nKind = 1;
		Out.Tactic = T;
		Out.strLabel = strNameOut;
		return TRUE;
	}
	strOut = SimErrJson(std::string (pszWord) + "チームの kind は base・tactic・script・brain のどれかで指定してください", pszSide, NULL);
	return FALSE;
}

} /* namespace */

std::string SoccerSimRunJson(const char *pszRequest)
{
	JVal v;
	SoccerSimSide Side[2];
	std::string strOut, strErr;
	const JVal *pSeed, *pMaxSec;
	DWORD dwSeed = 1, dwMaxSec = 0;

	if ((pszRequest == NULL) || (strlen (pszRequest) > (size_t)SOCCERSIM_REQ_MAX) || !DungeonGen::ParseJson (pszRequest, v) || (v.t != JVal::OBJ)) {
		return SimErrJson ("試合の指定が JSON として読めないか、大きすぎます", NULL, NULL);
	}
	if (!SimReadSide (v.Get ("left"), "left", Side[0], strOut) || !SimReadSide (v.Get ("right"), "right", Side[1], strOut)) {
		return strOut;
	}
	pSeed = v.Get ("seed");
	if (pSeed) {
		if ((pSeed->t != JVal::NUM) || (pSeed->n < 0) || (pSeed->n > 4294967295.0) || (pSeed->n != floor (pSeed->n))) {
			return SimErrJson ("seed は 0〜4294967295 の整数で指定してください", NULL, NULL);
		}
		dwSeed = (DWORD)pSeed->n;
	}
	pMaxSec = v.Get ("maxSec");
	if (pMaxSec) {
		if ((pMaxSec->t != JVal::NUM) || (pMaxSec->n < 10) || (pMaxSec->n > 86400) || (pMaxSec->n != floor (pMaxSec->n))) {
			return SimErrJson("maxSec は 10〜86400 の整数（秒）で指定してください", NULL, NULL);
		}
		dwMaxSec = (DWORD)pMaxSec->n;
	}
	if (!SoccerSimRun (Side[0], Side[1], dwSeed, strOut, strErr, dwMaxSec)) {
		return SimErrJson (strErr, NULL, NULL);
	}
	return strOut;
}

std::string SoccerSimBaseListJson(void)
{
	JVal a = MakeArr ();
	int i, nCount = SoccerTacticCount ();
	std::string str;

	for (i = 0; i < nCount; i ++) {
		const SOCCERTACTIC *pT = SoccerTacticAt (i);
		JVal o = MakeObj ();

		if (pT == NULL) {
			continue;
		}
		Add (o, "id", MakeNum (pT->nID));
		Add (o, "name", MakeStr (pT->strName));
		Add (o, "desc", MakeStr (pT->strDesc));
		a.a.push_back (o);
	}
	DungeonGen::WriteJson (a, str);
	return str;
}

/* 今効いている作戦の表（設定が無ければ既定の 2 種）を、作戦表の JSON の配列にする（brainScript も入る）。管理者の頭脳エディタが、
   データ API の detail.tactics（丸ごと置き換え）へ書く時の元に使う */
std::string SoccerTacticsFullJson(void)
{
	int i, nCount = SoccerTacticCount ();
	std::string str = "[";
	bool bFirst = true;

	for (i = 0; i < nCount; i ++) {
		const SOCCERTACTIC *pT = SoccerTacticAt (i);

		if (pT == NULL) {
			continue;
		}
		if (!bFirst) {
			str += ",";
		}
		bFirst = false;
		str += SoccerTacticToJson (*pT);
	}
	return str + "]";
}

/* 頭脳スクリプト（Lua）を外した写し（指示書スクリプトにはルール表だけを書き出す。既定の作戦は Lua を持つ） */
static SOCCERTACTIC RuleOnly(const SOCCERTACTIC &T)
{
	SOCCERTACTIC C = T;

	C.strBrain.clear ();
	return C;
}

/* 基本の作戦（番号か名前）をスクリプトに書き出す */
std::string SoccerBaseScriptJson(int nID, const char *pszName)
{
	const SOCCERTACTIC *pT = NULL;
	std::string strScript, strErr;
	JVal o = MakeObj ();

	if (nID > 0) {
		pT = SoccerTacticGet (nID);
	} else if ((pszName != NULL) && (pszName[0] != 0)) {
		pT = SoccerTacticFindByName (pszName);
	}
	if (pT == NULL) {
		Add (o, "ok", MakeBool (false));
		Add (o, "error", MakeStr ("その基本の作戦はありません"));
	} else if (!SoccerScriptFromTacticJson (SoccerTacticToJson (RuleOnly (*pT)).c_str (), TRUE, strScript, strErr)) {
		Add (o, "ok", MakeBool (false));
		Add (o, "error", MakeStr (strErr));
	} else {
		Add (o, "ok", MakeBool (true));
		Add (o, "id", MakeNum (pT->nID));
		Add (o, "name", MakeStr (pT->strName));
		Add (o, "script", MakeStr (strScript));
	}
	std::string str;
	DungeonGen::WriteJson (o, str);
	return str;
}
