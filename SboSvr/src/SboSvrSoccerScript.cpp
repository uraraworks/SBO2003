/* ========================================================================= */
/* ファイル名：	SboSvrSoccerScript.cpp										 */
/* 概要：		サッカーの指示書スクリプトの語彙表と変換（仕様は SboSvrSoccerScript.h と docs/soccer-script.md） */
/* 作成日：		2026/12/01													 */
/* ========================================================================= */
#include "SboSvrSoccerScript.h"
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <algorithm>

using DungeonGen::JVal;
using SboScript::Line;
using SboScript::Word;
using SboScript::Error;
using SboScript::Match;

/* ========================================================================= */
/* 語彙表（ここだけ差し替えれば、別の用途のスクリプトになる）						 */
/* ========================================================================= */

namespace {

const int NOFIX = INT_MIN;										/* 数を書いて決める（固定の値が無い） */

/* 構文の語（行頭の語・「もし…なら」の語） */
const char *const KW_NAME		= "作戦";							/* 作戦 名前 */
const char *const KW_DESC		= "説明";							/* 説明 文 */
const char *const KW_ID			= "番号";							/* 番号 N（作戦の id。指示書では使わない） */
const char *const KW_ROLES		= "役割";							/* 役割 名前 名前 … */
const char *const KW_CELL		= "持ち場";							/* 持ち場 名前 項目 数 項目 数 … */
const char *const KW_NUM		= "数";								/* 数 名前 数（params の名前を直接書く） */
const char *const KW_RULE		= "ルール";							/* ルール 名前 ＋ 字下げした中身 */
const char *const KW_IF			= "もし";
const char *const KW_THEN		= "なら";
const char *const KW_AND		= "かつ";
const char *const KW_ALWAYS		= "いつでも";
const char *const KW_IS			= "は";								/* 役割名 は 行動 */
const char *const KW_NOT1		= "でない";
const char *const KW_NOT2		= "ではない";

/* 条件：雛形・固定の値（nFixed。数を書く形は NOFIX）。同じ条件で固定の形を先に並べる（書き出しで先に当てる） */
struct CondDef {
	int			nType;
	const char	*pszSpec;
	int			nFixed;
};
const CondDef s_aCond[] = {
	{SCOND_BALL_OWN,		"ボールが自陣",								0},
	{SCOND_BALL_ENEMY,		"ボールが敵陣",								0},
	{SCOND_BALL_WALL,		"ボールが壁際",								0},
	{SCOND_BALL_WALL,		"ボールが壁際 {N}マス以内",					NOFIX},
	{SCOND_BALL_CENTER,		"ボールが中央",								0},
	{SCOND_BALL_CENTER,		"ボールが中央 {N}マス以内",					NOFIX},
	{SCOND_PUSHER_OWN,		"押したのは味方",							0},
	{SCOND_PUSHER_ENEMY,	"押したのは敵",								0},
	{SCOND_PUSHER_NONE,		"押した者なし",								0},
	{SCOND_NEAREST,			"ボールに一番近いのは {R:役割名}",			0},
	{SCOND_REMAIN_LE,		"残り {N}秒以下",							NOFIX},
	{SCOND_REMAIN_GE,		"残り {N}秒以上",							NOFIX},
	{SCOND_DIFF_GE,			"点差 {N}点以上",							NOFIX},
	{SCOND_DIFF_LE,			"点差 {N}点以下",							NOFIX},
	{SCOND_STALEMATE,		"膠着",										0},
	{SCOND_STALEMATE,		"膠着 引く側",								1},
	{SCOND_STALEMATE,		"膠着 逃がす側",							2},
	{SCOND_BALL_AT,			"ボールが {P:持ち場名} にある",				0},
	{SCOND_BALL_AT,			"ボールが {P:持ち場名} から{N}マス以内にある",	NOFIX},
	{SCOND_ENEMY_AT,		"敵が {P:持ち場名} にいる",					0},
	{SCOND_ENEMY_AT,		"敵が {P:持ち場名} から{N}マス以内にいる",	NOFIX},
	{SCOND_MATE_AT,			"味方が {P:持ち場名} にいる",				0},
	{SCOND_MATE_AT,			"味方が {P:持ち場名} から{N}マス以内にいる",	NOFIX},
	{SCOND_PUSH_FAILED,		"押しが失敗",								0},
	{SCOND_PUSH_FAILED,		"押しが失敗 {N}秒以上",						NOFIX},
	{SCOND_BALL_NEAR,		"ボールが自分の隣",							0},
	{SCOND_BALL_NEAR,		"ボールが自分の隣 上",						1},
	{SCOND_BALL_NEAR,		"ボールが自分の隣 下",						2},
	{SCOND_BALL_NEAR,		"ボールが自分の隣 左",						3},
	{SCOND_BALL_NEAR,		"ボールが自分の隣 右",						4},
	{SCOND_BALL_NEAR,		"ボールが自分の隣 前",						5},
	{SCOND_BALL_NEAR,		"ボールが自分の隣 後ろ",					6},
	{SCOND_MY_PUSH_FAILED,	"自分の押しが失敗",							0},
	{SCOND_MY_PUSH_FAILED,	"自分の押しが失敗 {N}ミリ秒以内",			NOFIX}
};
const int s_nCond = (int)(sizeof (s_aCond) / sizeof (s_aCond[0]));

/* 行動：語（別名は | で区切る。読み取りだけ）。行動のあとに持ち場の名前を 1 語足せる（省けば役割名の持ち場） */
struct ActDef {
	int			nType;
	const char	*pszWord;
	const char	*pszAlias;
};
const ActDef s_aAct[] = {
	{SACT_WAIT,			"待つ",					"待機"},
	{SACT_PUSH_AROUND,	"回り込んで押す",		"ゴールへ押す|押す"},
	{SACT_TAP,			"ちょん押し",			""},
	{SACT_RECEIVE,		"先回り",				"受け位置へ先回り"},
	{SACT_SWITCH_PUSH,	"押し替える",			""},
	{SACT_WAIT_RETURN,	"戻り球を待つ",			""},
	{SACT_HOLD,			"持ち場に残る",			"持ち場へ戻る"},
	{SACT_CUT_BACK,		"折り返しを切る",		""},
	{SACT_SIDE_PUSH,	"横へ逃がす",			""},
	{SACT_STAND,		"立つ",					""},
	{SACT_PUSH_DIR,		"向きを決めて押す",		""},
	{SACT_WAIT_AT,		"先読みして待つ",		""},
	{SACT_FOLLOW,		"ボールに付いていく",	"付いていく"},
	{SACT_APPROACH_PUSH,	"隣へ寄って押す",	""}
};
const int s_nAct = (int)(sizeof (s_aAct) / sizeof (s_aAct[0]));

/* 持ち場の項目：params の名前の末尾（<名前>X など）↔ 項目の語。長い末尾を先に当てる（GX を X より先） */
struct ParamItem {
	const char	*pszSuffix;
	const char	*pszWord;
	const char	*pszAlias;
	bool		bDir;											/* 値が向き（0〜5。語でも数でも書ける） */
};
const ParamItem s_aParamItem[] = {
	{"X",		"距離",		"",			false},					/* 自陣ゴールラインからの距離 */
	{"Y",		"行",		"",			false},					/* マップの行（絶対値） */
	{"GX",		"GX",		"格子列",	false},					/* 自陣ゴール基準の格子の列 */
	{"GY",		"GY",		"格子行",	false},					/* ゴール行の中央を 3 とした格子の行 */
	{"Face",	"向き",		"立つ向き",	true},
	{"Dir",		"押す向き",	"",			true},
	{"Ahead",	"先",		"",			false},					/* follow：ボールの何列先（攻める向きが正） */
	{"Off",		"横ずれ",	"行ずれ",	false},					/* follow：ボールの何行ずれ */
	{"Max",		"上限",		"",			false},					/* follow：前へ出る上限の列 */
	{"Slack",	"余裕",		"",			false},					/* follow：動かないずれのマス数 */
	{"Order",	"歩く順",	"",			false}					/* 歩く動き全般：0=従来どおり 1=横を先に 2=縦を先に */
};
const int s_nParamItem = (int)(sizeof (s_aParamItem) / sizeof (s_aParamItem[0]));

/* 向きの語（<名前>Face・<名前>Dir の値） */
struct DirWord {
	const char	*pszWord;
	int			nValue;
};
const DirWord s_aDirWord[] = {
	{"上", 0}, {"下", 1}, {"ゴール方向", 2}, {"自陣側", 3}, {"壁側", 4}, {"中央側", 5}
};
const int s_nDirWord = (int)(sizeof (s_aDirWord) / sizeof (s_aDirWord[0]));

} /* namespace */

void SoccerScriptVocab(std::vector<std::string> &aCond, std::vector<std::string> &aAct, std::vector<std::string> &aParamItem, std::vector<std::string> &aDirWord)
{
	int i;

	aCond.clear (); aAct.clear (); aParamItem.clear (); aDirWord.clear ();
	for (i = 0; i < s_nCond; i ++) {
		aCond.push_back (SboScript::SpecText (s_aCond[i].pszSpec));
	}
	for (i = 0; i < s_nAct; i ++) {
		aAct.push_back (s_aAct[i].pszWord);
	}
	for (i = 0; i < s_nParamItem; i ++) {
		aParamItem.push_back (s_aParamItem[i].pszWord);
	}
	for (i = 0; i < s_nDirWord; i ++) {
		aDirWord.push_back (s_aDirWord[i].pszWord);
	}
}

/* ========================================================================= */
/* 下請け																	 */
/* ========================================================================= */

namespace {

std::string Num(int n)
{
	char sz[32];

	snprintf (sz, sizeof (sz), "%d", n);
	return sz;
}

JVal JNum(int n)
{
	JVal v;

	v.t = JVal::NUM;
	v.n = n;
	return v;
}

JVal JStr(const std::string &s)
{
	JVal v;

	v.t = JVal::STR;
	v.s = s;
	return v;
}

JVal JBool(bool b)
{
	JVal v;

	v.t = JVal::BOOL_;
	v.b = b;
	return v;
}

JVal JArr(void)
{
	JVal v;

	v.t = JVal::ARR;
	return v;
}

JVal JObj(void)
{
	JVal v;

	v.t = JVal::OBJ;
	return v;
}

void JAdd(JVal &Obj, const char *pszKey, const JVal &v)
{
	Obj.o.push_back (std::make_pair (std::string (pszKey), v));
}

bool EndsWith(const std::string &s, const std::string &p)
{
	return (s.size () >= p.size ()) && (s.compare (s.size () - p.size (), p.size (), p) == 0);
}

bool IsWord(const Word &W, const char *psz)
{
	return !W.bQuoted && (W.strText == psz);
}

/* 別名（| 区切り）を含めて語が同じか */
bool WordIs(const std::string &strText, const char *pszWord, const char *pszAlias)
{
	std::string s = pszAlias ? pszAlias : "";
	size_t i = 0;

	if (strText == pszWord) {
		return true;
	}
	while (i < s.size ()) {
		size_t nEnd = s.find ('|', i);

		if (nEnd == std::string::npos) {
			nEnd = s.size ();
		}
		if (s.compare (i, nEnd - i, strText) == 0 && (nEnd - i) == strText.size ()) {
			return true;
		}
		i = nEnd + 1;
	}
	return false;
}

/* 先頭からの共通の文字数（近い書き方を案内する目安） */
int CommonChars(const std::string &a, const std::string &b)
{
	size_t i = 0;
	int n = 0;

	while ((i < a.size ()) && (i < b.size ()) && (a[i] == b[i])) {
		i ++;
	}
	/* 文字の途中で切れないよう戻す */
	while ((i > 0) && (i < a.size ()) && (((unsigned char)a[i] & 0xC0) == 0x80)) {
		i --;
	}
	for (size_t j = 0; j < i; j ++) {
		if (((unsigned char)a[j] & 0xC0) != 0x80) {
			n ++;
		}
	}
	return n;
}

/* 近い書き方を並べた案内（最大 4 つ）。近いものが無ければ全部の先頭の語 */
std::string CondSuggest(const std::string &strHead)
{
	std::string str;
	int i, nBest = 0, nShown = 0;

	for (i = 0; i < s_nCond; i ++) {
		nBest = std::max (nBest, CommonChars (strHead, SboScript::SpecHead (s_aCond[i].pszSpec)));
	}
	for (i = 0; i < s_nCond; i ++) {
		bool bNear = (nBest >= 2) && (CommonChars (strHead, SboScript::SpecHead (s_aCond[i].pszSpec)) >= nBest);

		if ((nBest >= 2) ? bNear : (i == 0 || s_aCond[i].nType != s_aCond[i - 1].nType)) {
			if (nShown >= ((nBest >= 2) ? 4 : 30)) {
				continue;
			}
			str += (nShown ? " / " : "") + SboScript::SpecText (s_aCond[i].pszSpec);
			nShown ++;
		}
	}
	return str;
}

std::string ActSuggest(const std::string &strWord)
{
	std::string str;
	int i, nBest = 0, nShown = 0;

	for (i = 0; i < s_nAct; i ++) {
		nBest = std::max (nBest, CommonChars (strWord, s_aAct[i].pszWord));
	}
	for (i = 0; i < s_nAct; i ++) {
		if ((nBest >= 1) ? (CommonChars (strWord, s_aAct[i].pszWord) >= nBest) : true) {
			if (nShown >= ((nBest >= 1) ? 4 : 30)) {
				continue;
			}
			str += (nShown ? " / " : "") + std::string (s_aAct[i].pszWord);
			nShown ++;
		}
	}
	return str;
}

/* 持ち場が決まっているか（GX・GY か X・Y の、軸ごとのどちらか） */
bool HasAxis(const std::map<std::string, int> &mapParam, const std::string &strName, char cAxis)
{
	std::string strG = strName + "G" + cAxis, strP = strName + cAxis;

	return (mapParam.find (strG) != mapParam.end ()) || (mapParam.find (strP) != mapParam.end ());
}

/* 条件・行動が引く先（持ち場の名前）の記録。最後にまとめて、params に有るか確かめる */
struct RefSrc {
	int			nKind;											/* 0=条件の持ち場（両軸が要る）・1=立つ・2=向きを決めて押す・3=先読みして待つ */
	std::string	strParam;
	int			nLine, nCol;
};

} /* namespace */

/* ========================================================================= */
/* スクリプト → 作戦表														 */
/* ========================================================================= */

namespace {

/* 条件 1 つ（語の範囲 [nFrom, nTo)）。「いつでも」だけの時は bAlways を立てて Cond は空 */
bool ParseCond(const Line &L, size_t nFrom, size_t nTo, JVal &Cond, bool &bAlways, std::vector<RefSrc> &aRef, const std::vector<std::string> &aRole, SboScript::Error &Err)
{
	std::vector<Word> w (L.aWord.begin () + nFrom, L.aWord.begin () + nTo);
	bool bNot = false, bFound = false;
	int i, nBestScore = -1;
	SboScript::Error ErrBest;

	bAlways = false;
	if ((w.size () == 1) && IsWord (w[0], KW_ALWAYS)) {
		bAlways = true;
		return true;
	}
	/* 「でない」（離しても、「膠着でない」のようにくっつけても） */
	if (IsWord (w.back (), KW_NOT1) || IsWord (w.back (), KW_NOT2)) {
		bNot = true;
		w.pop_back ();
	} else if (!w.back ().bQuoted) {
		const char *const apszNot[2] = { KW_NOT2, KW_NOT1 };
		int n;

		for (n = 0; n < 2; n ++) {
			if ((w.back ().strText.size () > strlen (apszNot[n])) && EndsWith (w.back ().strText, apszNot[n])) {
				bNot = true;
				w.back ().strText.erase (w.back ().strText.size () - strlen (apszNot[n]));
				w.back ().nEndCol -= SboScript::CharCount (apszNot[n]);
				break;
			}
		}
	}
	if (w.empty ()) {
		SboScript::SetError (Err, L.nLine, L.aWord[nTo - 1].nCol, "「でない」の前に条件がありません", "「ボールが壁際 でない」のように、条件のあとに付けます");
		return false;
	}
	for (i = 0; i < s_nCond; i ++) {
		const CondDef &D = s_aCond[i];
		Match M;
		int nScore = 0;
		SboScript::Error E;

		if (!w[0].bQuoted && (w[0].strText != SboScript::SpecHead (D.pszSpec)) && !(SboScript::SpecHead (D.pszSpec).empty ())) {
			continue;
		}
		E.nLine = L.nLine;
		if (!SboScript::MatchSpec (w, 0, w.size (), D.pszSpec, M, nScore, E)) {
			if (nScore > nBestScore) {
				nBestScore = nScore;
				ErrBest = E;
			}
			continue;
		}
		/* 当てはまった */
		{
			int nValue = (D.nFixed == NOFIX) ? (M.aNum.empty () ? 0 : M.aNum[0]) : D.nFixed;
			bool bCell = (D.nType == SCOND_BALL_AT) || (D.nType == SCOND_ENEMY_AT) || (D.nType == SCOND_MATE_AT);
			int nMin = bCell ? 0 : -9999, nMax = bCell ? 20 : 9999;

			if ((D.nFixed == NOFIX) && ((nValue < nMin) || (nValue > nMax))) {
				SboScript::SetError (Err, L.nLine, w[M.aNumWord[0]].nCol, "数が範囲外です（" + Num (nMin) + "〜" + Num (nMax) + " まで）", "");
				return false;
			}
			/* 条件ごとの範囲（自分の押しが失敗：100〜3000 ミリ秒） */
			{
				std::string strRange;

				if ((D.nFixed == NOFIX) && (!SoccerCondValueOk (D.nType, nValue, strRange) || ((D.nType == SCOND_MY_PUSH_FAILED) && (nValue == 0)))) {
					SboScript::SetError (Err, L.nLine, w[M.aNumWord[0]].nCol, "数が範囲外です（" + ((D.nType == SCOND_MY_PUSH_FAILED) ? std::string ("100〜3000") : strRange) + " まで）", "省くなら「自分の押しが失敗」だけを書きます（既定は 800 ミリ秒）");
					return false;
				}
			}
			Cond = JObj ();
			JAdd (Cond, "type", JStr (SoccerCondName (D.nType)));
			if (D.nType == SCOND_NEAREST) {
				bool bRole = false;
				size_t r;

				for (r = 0; r < aRole.size (); r ++) {
					bRole = bRole || (aRole[r] == M.aStr[0]);
				}
				if (!bRole) {
					std::string strList;

					for (r = 0; r < aRole.size (); r ++) {
						strList += (r ? "・" : "") + aRole[r];
					}
					SboScript::SetError (Err, L.nLine, w[M.aStrWord[0]].nCol, "「" + M.aStr[0] + "」は「役割」の行に無い名前です", "この作戦の役割は " + strList + " です");
					return false;
				}
				JAdd (Cond, "role", JStr (M.aStr[0]));
			}
			if (bCell) {
				RefSrc R;

				R.nKind = 0;
				R.strParam = M.aStr[0];
				R.nLine = L.nLine;
				R.nCol = w[M.aStrWord[0]].nCol;
				aRef.push_back (R);
				JAdd (Cond, "param", JStr (M.aStr[0]));
			}
			if (nValue != 0) {
				JAdd (Cond, "value", JNum (nValue));
			}
			if (bNot) {
				JAdd (Cond, "not", JBool (true));
			}
		}
		bFound = true;
		break;
	}
	if (bFound) {
		return true;
	}
	if (nBestScore >= 0) {
		std::string strForms;

		for (i = 0; i < s_nCond; i ++) {
			if (SboScript::SpecHead (s_aCond[i].pszSpec) == w[0].strText) {
				strForms += (strForms.empty () ? "" : " / ") + SboScript::SpecText (s_aCond[i].pszSpec);
			}
		}
		Err = ErrBest;
		if (Err.nCol == 0) {
			Err.nCol = w[0].nCol;
		}
		Err.strHint = "この条件の書き方：" + strForms;
		return false;
	}
	SboScript::SetError (Err, L.nLine, w[0].nCol, "「" + w[0].strText + "」は使えない条件です", "近い書き方：" + CondSuggest (w[0].strText) + "。全部の条件は、文書「サッカーの指示書スクリプト」の命令一覧を見てください");
	return false;
}

} /* namespace */

bool SoccerScriptParse(const std::string &strScript, JVal &Tactic, SoccerScriptMap &Map, SboScript::Error &Err)
{
	std::vector<Line> aLine;
	std::vector<std::string> aRole;
	std::vector<RefSrc> aRef;
	JVal Params = JObj (), Rules = JArr ();
	std::map<std::string, int> mapParam;
	std::string strName, strDesc;
	int nId = 0;
	size_t i, j;

	Map = SoccerScriptMap ();
	if (!SboScript::Tokenize (strScript, aLine, Err)) {
		return false;
	}
	SboScript::BuildBlocks (aLine);
	if (aLine.empty ()) {
		SboScript::SetError (Err, 0, 0, "スクリプトが空です", "「役割 …」「持ち場 …」「ルール …」の順に書きます。例は文書「サッカーの指示書スクリプト」を見てください");
		return false;
	}
	i = 0;
	while (i < aLine.size ()) {
		const Line &L = aLine[i];
		const std::string &strKw = L.aWord[0].strText;
		bool bKw = !L.aWord[0].bQuoted;
		size_t nNext = i + 1;

		if (L.nParent >= 0) {
			SboScript::SetError (Err, L.nLine, L.aWord[0].nCol, "字下げした行は「ルール」の中にだけ書けます", "字下げを外して書いてください。字下げが使えるのは「ルール」の中だけです");
			return false;
		}
		if (bKw && ((strKw == KW_NAME) || (strKw == KW_DESC))) {
			bool bN = (strKw == KW_NAME);

			if ((bN ? Map.bName : Map.bDesc) || (L.aWord.size () < 2)) {
				SboScript::SetError (Err, L.nLine, (L.aWord.size () < 2) ? L.aWord[0].nEndCol : L.aWord[0].nCol,
					(L.aWord.size () < 2) ? "「" + strKw + "」の後ろに文を書いてください" : "「" + strKw + "」の行が 2 回あります", "");
				return false;
			}
			(bN ? strName : strDesc) = SboScript::RestText (L, 1);
			(bN ? Map.bName : Map.bDesc) = true;
			(bN ? Map.nNameLine : Map.nDescLine) = L.nLine;
		} else if (bKw && (strKw == KW_ID)) {
			if ((L.aWord.size () != 2) || !SboScript::ParseInt (L.aWord[1].strText, nId) || (nId < 0) || (nId > 9999)) {
				SboScript::SetError (Err, L.nLine, (L.aWord.size () < 2) ? L.aWord[0].nEndCol : L.aWord[1].nCol, "「番号」は 0〜9999 の数を 1 つ書きます", "例：番号 7");
				return false;
			}
			Map.nIdLine = L.nLine;
		} else if (bKw && (strKw == KW_ROLES)) {
			size_t k, m;

			if (Map.nRolesLine) {
				SboScript::SetError (Err, L.nLine, L.aWord[0].nCol, "「役割」の行が 2 回あります", "役割は 1 行にまとめて書きます。例：役割 追い手 受け手 守り");
				return false;
			}
			if (L.aWord.size () < 2) {
				SboScript::SetError (Err, L.nLine, L.aWord[0].nEndCol, "「役割」の後ろに役割の名前を書いてください", "例：役割 追い手 受け手 守り。1〜" + Num (SOCCER_TEAM_MAX) + " 個、選手 1・2・3 の順に書きます");
				return false;
			}
			for (k = 1; k < L.aWord.size (); k ++) {
				if (aRole.size () >= (size_t)SOCCER_TEAM_MAX) {
					SboScript::SetError (Err, L.nLine, L.aWord[k].nCol, "役割は " + Num (SOCCER_TEAM_MAX) + " 個までです（1 チームの人数）", "");
					return false;
				}
				if (L.aWord[k].strText.size () > 31) {
					SboScript::SetError (Err, L.nLine, L.aWord[k].nCol, "役割の名前が長すぎます（31 バイトまで。日本語はほぼ 10 文字）", "");
					return false;
				}
				for (m = 0; m < aRole.size (); m ++) {
					if (aRole[m] == L.aWord[k].strText) {
						SboScript::SetError (Err, L.nLine, L.aWord[k].nCol, "役割に同じ名前「" + L.aWord[k].strText + "」が 2 つあります", "");
						return false;
					}
				}
				aRole.push_back (L.aWord[k].strText);
			}
			Map.nRolesLine = L.nLine;
		} else if (bKw && ((strKw == KW_CELL) || (strKw == KW_NUM))) {
			bool bCell = (strKw == KW_CELL);
			size_t k = 2;
			std::string strBase;

			if (L.aWord.size () < 3) {
				SboScript::SetError (Err, L.nLine, L.aWord.back ().nEndCol, bCell ? "「持ち場」の後ろに、名前と「項目 数」の組を書いてください" : "「数」の後ろに、名前と数を書いてください",
					bCell ? "例：持ち場 追い手 GX 6 GY 3 向き ゴール方向" : "例：数 追い手GX 6");
				return false;
			}
			strBase = L.aWord[1].strText;
			if (!bCell) {
				int nTmp = 0;

				if ((L.aWord.size () != 3) || !SboScript::ParseInt (L.aWord[2].strText, nTmp)) {
					SboScript::SetError (Err, L.nLine, (L.aWord.size () > 2) ? L.aWord[2].nCol : L.aWord[1].nEndCol, "「数 名前 数」の形で、数は整数で書きます", "例：数 追い手GX 6");
					return false;
				}
			}
			while (k < L.aWord.size ()) {
				std::string strKey = strBase;
				int nVal = 0, nMin = -9999, nMax = 9999, nItem = -1, p;
				const Word *pVal;

				if (bCell) {
					for (p = 0; p < s_nParamItem; p ++) {
						if (!L.aWord[k].bQuoted && WordIs (L.aWord[k].strText, s_aParamItem[p].pszWord, s_aParamItem[p].pszAlias)) {
							nItem = p;
						}
					}
					if (nItem < 0) {
						std::string strList;

						for (p = 0; p < s_nParamItem; p ++) {
							strList += (p ? "・" : "") + std::string (s_aParamItem[p].pszWord);
						}
						SboScript::SetError (Err, L.nLine, L.aWord[k].nCol, "「" + L.aWord[k].strText + "」は使えない持ち場の項目です", "使える項目：" + strList);
						return false;
					}
					strKey += s_aParamItem[nItem].pszSuffix;
					if (k + 1 >= L.aWord.size ()) {
						SboScript::SetError (Err, L.nLine, L.aWord[k].nEndCol, "「" + L.aWord[k].strText + "」の後ろに数を書いてください", "例：" + L.aWord[k].strText + " 3");
						return false;
					}
					pVal = &L.aWord[k + 1];
				} else {
					pVal = &L.aWord[2];
				}
				if (strKey.size () > 31) {
					SboScript::SetError (Err, L.nLine, L.aWord[1].nCol, "名前が長すぎます（31 バイトまで）", "");
					return false;
				}
				{
					int nL = 0, nH = 0;

					if (SoccerTacticParamLimit (strKey, nL, nH)) {
						nMin = nL;
						nMax = nH;
					}
				}
				if ((nItem >= 0) && s_aParamItem[nItem].bDir && !pVal->bQuoted) {
					int d;
					bool bDirWord = false;

					for (d = 0; d < s_nDirWord; d ++) {
						if (pVal->strText == s_aDirWord[d].pszWord) {
							nVal = s_aDirWord[d].nValue;
							bDirWord = true;
						}
					}
					if (!bDirWord && !SboScript::ParseInt (pVal->strText, nVal)) {
						std::string strList;

						for (d = 0; d < s_nDirWord; d ++) {
							strList += (d ? "・" : "") + std::string (s_aDirWord[d].pszWord);
						}
						SboScript::SetError (Err, L.nLine, pVal->nCol, "向きは語か 0〜5 の数で書きます", "使える語：" + strList);
						return false;
					}
				} else if (!SboScript::ParseInt (pVal->strText, nVal)) {
					SboScript::SetError (Err, L.nLine, pVal->nCol, "「" + pVal->strText + "」は数として読めません", "整数で書きます。例：4、-2");
					return false;
				}
				if ((nVal < nMin) || (nVal > nMax)) {
					SboScript::SetError (Err, L.nLine, pVal->nCol, "数が範囲外です（" + Num (nMin) + "〜" + Num (nMax) + " まで）", "");
					return false;
				}
				if (mapParam.find (strKey) != mapParam.end ()) {
					SboScript::SetError (Err, L.nLine, bCell ? L.aWord[k].nCol : L.aWord[1].nCol, "「" + strKey + "」を二重に書いています（前は " + Num (Map.mapParamLine[strKey]) + " 行目）", "");
					return false;
				}
				mapParam[strKey] = nVal;
				Map.mapParamLine[strKey] = L.nLine;
				JAdd (Params, strKey.c_str (), JNum (nVal));
				k += bCell ? 2 : 3;
			}
		} else if (bKw && (strKw == KW_RULE)) {
			SoccerScriptRuleSrc Src;
			JVal Rule = JObj (), When = JArr (), Do = JArr ();
			std::vector<JVal> aActVal (aRole.size (), JVal ());
			std::vector<bool> abAct (aRole.size (), false);
			std::vector<int> aActLine (aRole.size (), 0);
			bool bIf = false;
			size_t nEnd = i + 1;

			if (aRole.empty ()) {
				SboScript::SetError (Err, L.nLine, L.aWord[0].nCol, "「ルール」より前に「役割」の行を書いてください", "例：役割 追い手 受け手 守り");
				return false;
			}
			if (Rules.a.size () >= (size_t)SOCCER_RULE_MAX) {
				SboScript::SetError (Err, L.nLine, L.aWord[0].nCol, "ルールは " + Num (SOCCER_RULE_MAX) + " 個までです", "ルールを減らしてください");
				return false;
			}
			while ((nEnd < aLine.size ()) && (aLine[nEnd].nIndent > L.nIndent)) {
				nEnd ++;
			}
			Src.nLine = L.nLine;
			Src.nCondLine = L.nLine;
			JAdd (Rule, "name", JStr (SboScript::RestText (L, 1)));
			for (j = i + 1; j < nEnd; j ++) {
				const Line &C = aLine[j];

				if (!C.aWord[0].bQuoted && ((C.aWord[0].strText == KW_IF) || (C.aWord[0].strText == KW_ALWAYS))) {
					if (bIf) {
						SboScript::SetError (Err, C.nLine, C.aWord[0].nCol, "1 つのルールに「もし」は 1 行だけです", "条件は「かつ」でつなぎます。例：もし 条件A かつ 条件B なら");
						return false;
					}
					bIf = true;
					Src.nCondLine = C.nLine;
					if (C.aWord[0].strText == KW_ALWAYS) {
						if (C.aWord.size () != 1) {
							SboScript::SetError (Err, C.nLine, C.aWord[1].nCol, "「いつでも」の後ろには何も書けません", "");
							return false;
						}
					} else {
						std::vector<std::pair<size_t, size_t> > aPhrase;
						size_t nAfter = 0, p;

						if (!SboScript::SplitIf (C, 1, KW_THEN, KW_AND, aPhrase, nAfter, Err)) {
							return false;
						}
						if (nAfter < C.aWord.size ()) {
							SboScript::SetError (Err, C.nLine, C.aWord[nAfter].nCol, "「なら」の後ろには何も書けません", "行動は、次の行から「役割名 は 行動」の形で書きます");
							return false;
						}
						for (p = 0; p < aPhrase.size (); p ++) {
							JVal Cond;
							bool bAlways = false;

							if (!ParseCond (C, aPhrase[p].first, aPhrase[p].second, Cond, bAlways, aRef, aRole, Err)) {
								return false;
							}
							if (bAlways) {
								continue;
							}
							if (When.a.size () >= (size_t)8) {
								SboScript::SetError (Err, C.nLine, C.aWord[aPhrase[p].first].nCol, "1 つのルールの条件は 8 個までです", "");
								return false;
							}
							When.a.push_back (Cond);
						}
					}
				} else {
					/* 役割名 は 行動 [持ち場] */
					size_t r, a;
					int nRole = -1;
					JVal Act = JObj ();
					std::string strList;

					for (r = 0; r < aRole.size (); r ++) {
						strList += (r ? "・" : "") + aRole[r];
						if (aRole[r] == C.aWord[0].strText) {
							nRole = (int)r;
						}
					}
					if (nRole < 0) {
						SboScript::SetError (Err, C.nLine, C.aWord[0].nCol, "「" + C.aWord[0].strText + "」は「役割」の行に無い名前で、「もし」「いつでも」でもありません", "この作戦の役割は " + strList + " です。行動の行は「" + aRole[0] + " は 待つ」の形です");
						return false;
					}
					if ((C.aWord.size () < 2) || !IsWord (C.aWord[1], KW_IS)) {
						SboScript::SetError (Err, C.nLine, (C.aWord.size () < 2) ? C.aWord[0].nEndCol : C.aWord[1].nCol, "役割名の後ろに「は」と行動を書いてください", "例：" + C.aWord[0].strText + " は 回り込んで押す");
						return false;
					}
					if (C.aWord.size () < 3) {
						SboScript::SetError (Err, C.nLine, C.aWord[1].nEndCol, "「は」の後ろに行動を書いてください", "行動：" + ActSuggest (""));
						return false;
					}
					a = (size_t)-1;
					for (r = 0; r < (size_t)s_nAct; r ++) {
						if (!C.aWord[2].bQuoted && WordIs (C.aWord[2].strText, s_aAct[r].pszWord, s_aAct[r].pszAlias)) {
							a = r;
						}
					}
					if (a == (size_t)-1) {
						SboScript::SetError (Err, C.nLine, C.aWord[2].nCol, "「" + C.aWord[2].strText + "」は使えない行動です", "近い行動：" + ActSuggest (C.aWord[2].strText) + "。全部の行動は、文書「サッカーの指示書スクリプト」の命令一覧を見てください");
						return false;
					}
					if (C.aWord.size () > 4) {
						SboScript::SetError (Err, C.nLine, C.aWord[4].nCol, "行動の後ろに書けるのは持ち場の名前 1 つだけです", "例：" + C.aWord[0].strText + " は " + s_aAct[a].pszWord + " 持ち場名");
						return false;
					}
					if (abAct[nRole]) {
						SboScript::SetError (Err, C.nLine, C.aWord[0].nCol, "この役割「" + aRole[nRole] + "」の行動は " + Num (aActLine[nRole]) + " 行目にもあります", "1 つのルールで、役割ごとの行動は 1 行です");
						return false;
					}
					JAdd (Act, "act", JStr (SoccerActName (s_aAct[a].nType)));
					if (C.aWord.size () == 4) {
						JAdd (Act, "param", JStr (C.aWord[3].strText));
						if ((s_aAct[a].nType == SACT_STAND) || (s_aAct[a].nType == SACT_PUSH_DIR) || (s_aAct[a].nType == SACT_WAIT_AT)) {
							RefSrc R;

							R.nKind = (s_aAct[a].nType == SACT_STAND) ? 1 : (s_aAct[a].nType == SACT_PUSH_DIR) ? 2 : 3;
							R.strParam = C.aWord[3].strText;
							R.nLine = C.nLine;
							R.nCol = C.aWord[3].nCol;
							aRef.push_back (R);
						}
					} else if ((s_aAct[a].nType == SACT_STAND) || (s_aAct[a].nType == SACT_PUSH_DIR) || (s_aAct[a].nType == SACT_WAIT_AT)) {
						SboScript::SetError (Err, C.nLine, C.aWord[2].nEndCol, "「" + std::string (s_aAct[a].pszWord) + "」には持ち場の名前が要ります", "例：" + C.aWord[0].strText + " は " + s_aAct[a].pszWord + " 前");
						return false;
					}
					abAct[nRole] = true;
					aActLine[nRole] = C.nLine;
					aActVal[nRole] = Act;
				}
			}
			{
				size_t nLast = 0, r;

				for (r = 0; r < aRole.size (); r ++) {
					if (abAct[r]) {
						nLast = r + 1;
					}
				}
				for (r = 0; r < nLast; r ++) {
					if (abAct[r]) {
						Do.a.push_back (aActVal[r]);
						Src.aActLine.push_back (aActLine[r]);
					} else {
						JVal Act = JObj ();

						JAdd (Act, "act", JStr ("wait"));
						Do.a.push_back (Act);
						Src.aActLine.push_back (Src.nLine);
					}
				}
			}
			JAdd (Rule, "when", When);
			JAdd (Rule, "do", Do);
			Rules.a.push_back (Rule);
			Map.aRule.push_back (Src);
			nNext = nEnd;
		} else {
			SboScript::SetError (Err, L.nLine, L.aWord[0].nCol, "「" + strKw + "」は行頭に書ける語ではありません",
				std::string ("行頭に書ける語は ") + KW_NAME + "・" + KW_DESC + "・" + KW_ID + "・" + KW_ROLES + "・" + KW_CELL + "・" + KW_NUM + "・" + KW_RULE + " です。行動の行は「" + KW_RULE + "」の下に字下げして書きます");
			return false;
		}
		if (!(bKw && (strKw == KW_RULE)) && (i + 1 < aLine.size ()) && (aLine[i + 1].nParent == (int)i)) {
			SboScript::SetError (Err, aLine[i + 1].nLine, aLine[i + 1].aWord[0].nCol, "この行の下に字下げした行は置けません", "字下げを外してください。字下げが使えるのは「ルール」の中だけです");
			return false;
		}
		i = nNext;
	}
	if (aRole.empty ()) {
		SboScript::SetError (Err, 0, 0, "「役割」の行がありません", "例：役割 追い手 受け手 守り。選手 1・2・3 の順に書きます");
		return false;
	}
	/* 持ち場の名前が params にあるか（条件・行動が引く先） */
	for (i = 0; i < aRef.size (); i ++) {
		const RefSrc &R = aRef[i];
		const std::string &s = R.strParam;
		bool bX = HasAxis (mapParam, s, 'X'), bY = HasAxis (mapParam, s, 'Y');
		std::map<std::string, int>::const_iterator it;

		if (R.nKind == 0) {
			if (!bX || !bY) {
				SboScript::SetError (Err, R.nLine, R.nCol, "持ち場「" + s + "」の位置が決まっていません。列と行の両方が要ります", "「持ち場 " + s + " GX 4 GY 3」のような行を足してください");
				return false;
			}
		} else if (R.nKind == 2) {
			it = mapParam.find (s + "Dir");
			if (it == mapParam.end ()) {
				SboScript::SetError (Err, R.nLine, R.nCol, "持ち場「" + s + "」に押す向きがありません", "「持ち場 " + s + " 押す向き 中央側」のような行を足してください");
				return false;
			}
			if (it->second == 3) {
				SboScript::SetError (Err, R.nLine, R.nCol, "自陣側（押す向き 3）へは押せません", "使える向き：上・下・ゴール方向・壁側・中央側");
				return false;
			}
		} else if (!bX && !bY && ((R.nKind == 3) || (mapParam.find (s + "Face") == mapParam.end ()))) {
			SboScript::SetError (Err, R.nLine, R.nCol, "持ち場「" + s + "」の位置" + ((R.nKind == 1) ? "か向き" : "") + "が決まっていません", "「持ち場 " + s + " GX 4 GY 3」のような行を足してください");
			return false;
		}
	}
	/* 作戦表（JSON の形） */
	Tactic = JObj ();
	{
		JVal Roles = JArr ();
		size_t r;

		for (r = 0; r < aRole.size (); r ++) {
			Roles.a.push_back (JStr (aRole[r]));
		}
		JAdd (Tactic, "id", JNum (nId));
		JAdd (Tactic, "name", JStr (strName));
		if (!strDesc.empty ()) {
			JAdd (Tactic, "desc", JStr (strDesc));
		}
		JAdd (Tactic, "roles", Roles);
		JAdd (Tactic, "params", Params);
		JAdd (Tactic, "rules", Rules);
	}
	Map.strName = strName;
	Map.strDesc = strDesc;
	return true;
}

/* ========================================================================= */
/* 作戦表 → スクリプト														 */
/* ========================================================================= */

namespace {

/* params の名前 → （名前, 項目の番号）。項目の語が付かない（末尾が無い・名前が空になる）なら -1 */
int SplitParamKey(const std::string &strKey, std::string &strBase)
{
	int nBest = -1, i;
	size_t nBestLen = 0;

	for (i = 0; i < s_nParamItem; i ++) {
		size_t nLen = strlen (s_aParamItem[i].pszSuffix);

		if ((strKey.size () > nLen) && EndsWith (strKey, s_aParamItem[i].pszSuffix) && (nLen > nBestLen)) {
			nBest = i;
			nBestLen = nLen;
		}
	}
	if (nBest >= 0) {
		strBase = strKey.substr (0, strKey.size () - nBestLen);
	}
	return nBest;
}

std::string CondText(const SOCCERCOND &C)
{
	int i, nUse = -1;
	std::string str, strSpec;
	size_t nTok = 0;

	for (i = 0; i < s_nCond; i ++) {
		if (s_aCond[i].nType != C.nType) {
			continue;
		}
		if (s_aCond[i].nFixed == C.nValue) {
			nUse = i;
			break;
		}
		if ((s_aCond[i].nFixed == NOFIX) && (nUse < 0)) {
			nUse = i;
		}
	}
	if (nUse < 0) {
		for (i = 0; i < s_nCond; i ++) {
			if (s_aCond[i].nType == C.nType) {
				nUse = i;
				break;
			}
		}
	}
	if (nUse < 0) {
		return "";
	}
	strSpec = s_aCond[nUse].pszSpec;
	/* 雛形の語を 1 つずつ書き出す（{N} は値、{R} は役割、{P} は持ち場の名前） */
	while (nTok < strSpec.size ()) {
		size_t nEnd = strSpec.find (' ', nTok);
		std::string t;
		size_t nOpen;

		if (nEnd == std::string::npos) {
			nEnd = strSpec.size ();
		}
		t = strSpec.substr (nTok, nEnd - nTok);
		nTok = nEnd + 1;
		if (t.empty ()) {
			continue;
		}
		nOpen = t.find ('{');
		if (!str.empty ()) {
			str += ' ';
		}
		if (nOpen == std::string::npos) {
			str += t;
		} else {
			size_t nClose = t.find ('}', nOpen);
			std::string strPre = t.substr (0, nOpen), strPost = (nClose == std::string::npos) ? "" : t.substr (nClose + 1);

			if (t[nOpen + 1] == 'N') {
				str += strPre + Num (C.nValue) + strPost;
			} else if (t[nOpen + 1] == 'R') {
				str += SboScript::QuoteWord (C.strRole);
			} else {
				str += SboScript::QuoteWord (C.strParam);
			}
		}
	}
	if (C.bNot) {
		str += std::string (" ") + KW_NOT1;
	}
	return str;
}

} /* namespace */

std::string SoccerScriptWrite(const SOCCERTACTIC &T, bool bMeta)
{
	std::string str;
	std::vector<std::string> aBase;								/* 持ち場の名前（初めて出た順） */
	std::map<std::string, std::map<int, int> > mapCell;			/* 名前 → 項目の番号 → 値 */
	std::vector<std::pair<std::string, int> > aPlain;			/* 項目の語が付かない params */
	std::map<std::string, int>::const_iterator it;
	size_t i, j;
	int p;

	if (bMeta) {
		if (!T.strName.empty ()) {
			str += std::string (KW_NAME) + " " + SboScript::QuoteText (T.strName) + "\n";
		}
		if (!T.strDesc.empty ()) {
			str += std::string (KW_DESC) + " " + SboScript::QuoteText (T.strDesc) + "\n";
		}
		if (T.nID != 0) {
			str += std::string (KW_ID) + " " + Num (T.nID) + "\n";
		}
		if (!str.empty ()) {
			str += "\n";
		}
	}
	str += KW_ROLES;
	for (i = 0; i < T.aRole.size (); i ++) {
		str += " " + SboScript::QuoteWord (T.aRole[i]);
	}
	str += "\n";
	/* 持ち場 */
	for (it = T.mapParam.begin (); it != T.mapParam.end (); ++ it) {
		std::string strBase;
		int nItem = SplitParamKey (it->first, strBase);

		if (nItem < 0) {
			aPlain.push_back (std::make_pair (it->first, it->second));
			continue;
		}
		if (mapCell.find (strBase) == mapCell.end ()) {
			aBase.push_back (strBase);
		}
		mapCell[strBase][nItem] = it->second;
	}
	if (!aBase.empty () || !aPlain.empty ()) {
		str += "\n";
	}
	for (i = 0; i < aBase.size (); i ++) {
		const std::map<int, int> &m = mapCell[aBase[i]];

		str += std::string (KW_CELL) + " " + SboScript::QuoteWord (aBase[i]);
		for (p = 0; p < s_nParamItem; p ++) {
			std::map<int, int>::const_iterator ci = m.find (p);

			if (ci == m.end ()) {
				continue;
			}
			str += std::string (" ") + s_aParamItem[p].pszWord + " ";
			if (s_aParamItem[p].bDir && (ci->second >= 0) && (ci->second < s_nDirWord)) {
				str += s_aDirWord[ci->second].pszWord;
			} else {
				str += Num (ci->second);
			}
		}
		str += "\n";
	}
	for (i = 0; i < aPlain.size (); i ++) {
		str += std::string (KW_NUM) + " " + SboScript::QuoteWord (aPlain[i].first) + " " + Num (aPlain[i].second) + "\n";
	}
	/* ルール */
	for (i = 0; i < T.aRule.size (); i ++) {
		const SOCCERRULE &R = T.aRule[i];

		str += "\n" + std::string (KW_RULE);
		if (!R.strName.empty ()) {
			str += " " + SboScript::QuoteText (R.strName);
		}
		str += "\n";
		if (R.aCond.empty ()) {
			str += std::string ("  ") + KW_ALWAYS + "\n";
		} else {
			str += std::string ("  ") + KW_IF + " ";
			for (j = 0; j < R.aCond.size (); j ++) {
				str += (j ? std::string (" ") + KW_AND + " " : std::string ()) + CondText (R.aCond[j]);
			}
			str += std::string (" ") + KW_THEN + "\n";
		}
		for (j = 0; j < R.aAct.size () && j < T.aRole.size (); j ++) {
			const char *pszAct = NULL;

			for (p = 0; p < s_nAct; p ++) {
				if (s_aAct[p].nType == R.aAct[j].nType) {
					pszAct = s_aAct[p].pszWord;
				}
			}
			str += "    " + SboScript::QuoteWord (T.aRole[j]) + " " + KW_IS + " " + (pszAct ? pszAct : "待つ");
			if (!R.aAct[j].strParam.empty ()) {
				str += " " + SboScript::QuoteWord (R.aAct[j].strParam);
			}
			str += "\n";
		}
	}
	return str;
}
