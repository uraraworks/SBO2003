/* ========================================================================= */
/* ファイル名：	SboSvrScript.cpp											 */
/* 概要：		指示書スクリプトの汎用層（仕様は SboSvrScript.h と docs/soccer-script.md） */
/* 作成日：		2026/12/01													 */
/* ========================================================================= */
#include "SboSvrScript.h"
#include <stdio.h>
#include <string.h>

namespace SboScript {

/* ========================================================================= */
/* UTF-8 と文字の種類															 */
/* ========================================================================= */

static int CharLen(unsigned char c)
{
	if (c < 0x80) {
		return 1;
	}
	if ((c & 0xE0) == 0xC0) {
		return 2;
	}
	if ((c & 0xF0) == 0xE0) {
		return 3;
	}
	if ((c & 0xF8) == 0xF0) {
		return 4;
	}
	return 1;
}

static bool Is3(const std::string &s, size_t i, unsigned char a, unsigned char b, unsigned char c)
{
	return (i + 2 < s.size ()) && ((unsigned char)s[i] == a) && ((unsigned char)s[i + 1] == b) && ((unsigned char)s[i + 2] == c);
}

/* 空白（半角・タブ・全角空白・改行しない空白）の長さ。空白でなければ 0。nWidth＝字下げに数える幅 */
static int SpaceAt(const std::string &s, size_t i, int *pnWidth)
{
	unsigned char c = (unsigned char)s[i];
	int nW = 0, nLen = 0;

	if (c == ' ') {
		nW = 1; nLen = 1;
	} else if (c == '\t') {
		nW = 4; nLen = 1;
	} else if (Is3 (s, i, 0xE3, 0x80, 0x80)) {						/* U+3000 全角空白 */
		nW = 2; nLen = 3;
	} else if ((i + 1 < s.size ()) && (c == 0xC2) && ((unsigned char)s[i + 1] == 0xA0)) {	/* U+00A0 */
		nW = 1; nLen = 2;
	}
	if (pnWidth) {
		*pnWidth = nW;
	}
	return nLen;
}

static bool IsCommentAt(const std::string &s, size_t i)
{
	return (s[i] == '#') || Is3 (s, i, 0xEF, 0xBC, 0x83) || ((s[i] == '/') && (i + 1 < s.size ()) && (s[i + 1] == '/'));		/* # ＃ // */
}

int CharCount(const std::string &strText)
{
	int n = 0;
	size_t i = 0;

	while (i < strText.size ()) {
		i += CharLen ((unsigned char)strText[i]);
		n ++;
	}
	return n;
}

void SetError(Error &Err, int nLine, int nCol, const std::string &strReason, const std::string &strHint)
{
	Err.nLine = nLine;
	Err.nCol = nCol;
	Err.strReason = strReason;
	Err.strHint = strHint;
}

static std::string Num(int n)
{
	char sz[32];

	snprintf (sz, sizeof (sz), "%d", n);
	return sz;
}

std::string FormatError(const Error &Err)
{
	std::string str;

	if (Err.nLine > 0) {
		str = Num (Err.nLine) + "行目";
		if (Err.nCol > 0) {
			str += " " + Num (Err.nCol) + "文字目";
		}
		str += "：";
	}
	str += Err.strReason;
	if (!Err.strHint.empty ()) {
		str += "（" + Err.strHint + "）";
	}
	return str;
}

/* ========================================================================= */
/* 字句																		 */
/* ========================================================================= */

bool Tokenize(const std::string &strText, std::vector<Line> &aLine, Error &Err)
{
	size_t nPos = 0;
	int nLineNo = 0;

	aLine.clear ();
	if (strText.size () > (size_t)SBOSCRIPT_MAX_BYTES) {
		SetError (Err, 0, 0, "スクリプトが大きすぎます（" + Num ((int)strText.size ()) + " バイト。上限は " + Num (SBOSCRIPT_MAX_BYTES) + " バイト）", "ルールや持ち場を減らしてください");
		return false;
	}
	while (nPos <= strText.size ()) {
		size_t nEnd = strText.find ('\n', nPos);
		std::string s;
		Line L;
		size_t i = 0;
		int nCol = 1, nWidth = 0, nSp;

		if (nEnd == std::string::npos) {
			nEnd = strText.size ();
		}
		s = strText.substr (nPos, nEnd - nPos);
		nPos = nEnd + 1;
		nLineNo ++;
		if (nLineNo > SBOSCRIPT_MAX_LINES) {
			SetError (Err, nLineNo, 0, "行が多すぎます（上限は " + Num (SBOSCRIPT_MAX_LINES) + " 行）", "ルールを減らしてください");
			return false;
		}
		if (!s.empty () && (s[s.size () - 1] == '\r')) {
			s.erase (s.size () - 1);
		}
		if ((nLineNo == 1) && (s.size () >= 3) && Is3 (s, 0, 0xEF, 0xBB, 0xBF)) {		/* BOM */
			s.erase (0, 3);
		}
		L.nLine = nLineNo;
		/* 字下げ */
		while ((i < s.size ()) && ((nSp = SpaceAt (s, i, &nWidth)) > 0)) {
			L.nIndent += nWidth;
			i += nSp;
			nCol ++;
		}
		/* 単語 */
		while (i < s.size ()) {
			Word W;
			unsigned char c = (unsigned char)s[i];

			if ((nSp = SpaceAt (s, i, NULL)) > 0) {
				i += nSp;
				nCol ++;
				continue;
			}
			if (c < 0x20) {
				SetError (Err, nLineNo, nCol, "使えない制御文字があります", "文字を消して書き直してください");
				return false;
			}
			if (IsCommentAt (s, i)) {
				break;
			}
			W.nCol = nCol;
			if ((c == '"') || Is3 (s, i, 0xE3, 0x80, 0x8C) || Is3 (s, i, 0xE2, 0x80, 0x9C)) {		/* "…" 「…」 “…” */
				bool bAscii = (c == '"'), bClosed = false;

				W.bQuoted = true;
				i += bAscii ? 1 : 3;
				nCol ++;
				while (i < s.size ()) {
					unsigned char d = (unsigned char)s[i];

					if (bAscii && (d == '"')) {
						i ++; nCol ++; bClosed = true;
						break;
					}
					if (!bAscii && (Is3 (s, i, 0xE3, 0x80, 0x8D) || Is3 (s, i, 0xE2, 0x80, 0x9D))) {
						i += 3; nCol ++; bClosed = true;
						break;
					}
					if (bAscii && (d == '\\') && (i + 1 < s.size ())) {
						char e = s[i + 1];

						W.strText += (e == 'n') ? '\n' : (e == 't') ? '\t' : e;
						i += 2;
						nCol += 2;
						continue;
					}
					if (d < 0x20) {
						SetError (Err, nLineNo, nCol, "引用符の中に使えない制御文字があります", "");
						return false;
					}
					{
						int nLen = CharLen (d);

						W.strText += s.substr (i, nLen);
						i += nLen;
						nCol ++;
					}
				}
				if (!bClosed) {
					SetError (Err, nLineNo, W.nCol, "引用符が閉じていません", bAscii ? "\" で閉じてください" : "」で閉じてください");
					return false;
				}
			} else {
				while ((i < s.size ()) && (SpaceAt (s, i, NULL) == 0)) {
					int nLen = CharLen ((unsigned char)s[i]);

					if ((unsigned char)s[i] < 0x20) {
						SetError (Err, nLineNo, nCol, "使えない制御文字があります", "文字を消して書き直してください");
						return false;
					}
					W.strText += s.substr (i, nLen);
					i += nLen;
					nCol ++;
				}
			}
			W.nEndCol = nCol;
			L.aWord.push_back (W);
		}
		if (!L.aWord.empty ()) {
			aLine.push_back (L);
		}
		if (nEnd >= strText.size ()) {
			break;
		}
	}
	return true;
}

void BuildBlocks(std::vector<Line> &aLine)
{
	std::vector<int> aStack;
	size_t i;

	for (i = 0; i < aLine.size (); i ++) {
		while (!aStack.empty () && (aLine[aStack.back ()].nIndent >= aLine[i].nIndent)) {
			aStack.pop_back ();
		}
		aLine[i].nParent = aStack.empty () ? -1 : aStack.back ();
		aStack.push_back ((int)i);
	}
}

/* ========================================================================= */
/* 語の引用・数																 */
/* ========================================================================= */

bool IsReservedWord(const std::string &strText)
{
	static const char *const apsz[] = { "もし", "なら", "かつ", "は", "でない", "ではない", "いつでも", NULL };
	int i;

	for (i = 0; apsz[i]; i ++) {
		if (strText == apsz[i]) {
			return true;
		}
	}
	return false;
}

/* 空白・# ・引用符・// で始まる語を含むか */
static bool NeedsQuoteChars(const std::string &s)
{
	size_t i = 0;

	while (i < s.size ()) {
		unsigned char c = (unsigned char)s[i];

		if ((SpaceAt (s, i, NULL) > 0) || (c < 0x20) || (c == '"') || Is3 (s, i, 0xE3, 0x80, 0x8C) || Is3 (s, i, 0xE3, 0x80, 0x8D) ||
			Is3 (s, i, 0xE2, 0x80, 0x9C) || Is3 (s, i, 0xE2, 0x80, 0x9D)) {
			return true;
		}
		i += CharLen (c);
	}
	return false;
}

static std::string Quoted(const std::string &s)
{
	std::string str = "\"";
	size_t i;

	for (i = 0; i < s.size (); i ++) {
		if ((s[i] == '"') || (s[i] == '\\')) {
			str += '\\';
			str += s[i];
		} else if (s[i] == '\n') {
			str += "\\n";
		} else if (s[i] == '\t') {
			str += "\\t";
		} else {
			str += s[i];
		}
	}
	return str + "\"";
}

std::string QuoteWord(const std::string &strText)
{
	if (strText.empty () || NeedsQuoteChars (strText) || IsReservedWord (strText) || IsCommentAt (strText, 0)) {
		return Quoted (strText);
	}
	return strText;
}

std::string QuoteText(const std::string &strText)
{
	/* 空白 1 つ区切りの語の並びとして読み直しても同じになる時だけ、そのまま書く */
	size_t i = 0;
	bool bWordStart = true;

	if (strText.empty ()) {
		return strText;
	}
	while (i < strText.size ()) {
		unsigned char c = (unsigned char)strText[i];

		if (c == ' ') {
			if (bWordStart) {
				return Quoted (strText);						/* 先頭・連続した空白 */
			}
			bWordStart = true;
			i ++;
			continue;
		}
		if ((SpaceAt (strText, i, NULL) > 0) || (c < 0x20) || (c == '\\')) {
			return Quoted (strText);
		}
		if (bWordStart && (IsCommentAt (strText, i) || (c == '"') || Is3 (strText, i, 0xE3, 0x80, 0x8C) || Is3 (strText, i, 0xE2, 0x80, 0x9C))) {
			return Quoted (strText);
		}
		bWordStart = false;
		i += CharLen (c);
	}
	if (strText[strText.size () - 1] == ' ') {
		return Quoted (strText);
	}
	return strText;
}

std::string RestText(const Line &L, size_t nFrom)
{
	std::string str;
	size_t i;

	for (i = nFrom; i < L.aWord.size (); i ++) {
		if (i > nFrom) {
			str += ' ';
		}
		str += L.aWord[i].strText;
	}
	return str;
}

/* 全角数字・全角マイナスを半角にして整数に読む */
bool ParseInt(const std::string &strText, int &n)
{
	std::string s;
	size_t i = 0, nDigit = 0;
	bool bNeg = false;
	long long v = 0;

	while (i < strText.size ()) {
		if (Is3 (strText, i, 0xEF, 0xBC, 0x8D) || Is3 (strText, i, 0xE2, 0x88, 0x92)) {		/* － − */
			s += '-';
			i += 3;
		} else if ((i + 2 < strText.size ()) && ((unsigned char)strText[i] == 0xEF) && ((unsigned char)strText[i + 1] == 0xBC) &&
			((unsigned char)strText[i + 2] >= 0x90) && ((unsigned char)strText[i + 2] <= 0x99)) {		/* ０〜９ */
			s += (char)('0' + ((unsigned char)strText[i + 2] - 0x90));
			i += 3;
		} else {
			s += strText[i];
			i ++;
		}
	}
	i = 0;
	if (!s.empty () && (s[0] == '-')) {
		bNeg = true;
		i = 1;
	}
	for (; i < s.size (); i ++) {
		if ((s[i] < '0') || (s[i] > '9')) {
			return false;
		}
		v = v * 10 + (s[i] - '0');
		nDigit ++;
		if (nDigit > 9) {
			return false;
		}
	}
	if (nDigit == 0) {
		return false;
	}
	n = (int)(bNeg ? -v : v);
	return true;
}

/* ========================================================================= */
/* もし 条件 かつ 条件 なら …													 */
/* ========================================================================= */

bool SplitIf(const Line &L, size_t nFrom, const char *pszThen, const char *pszAnd, std::vector<std::pair<size_t, size_t> > &aPhrase, size_t &nAfter, Error &Err)
{
	size_t nThen = std::string::npos, i, nStart = nFrom;

	aPhrase.clear ();
	for (i = nFrom; i < L.aWord.size (); i ++) {
		if (!L.aWord[i].bQuoted && (L.aWord[i].strText == pszThen)) {
			nThen = i;
			break;
		}
	}
	if (nThen == std::string::npos) {
		SetError (Err, L.nLine, L.aWord.back ().nEndCol, std::string ("行の中に「") + pszThen + "」がありません",
			std::string ("「もし 条件 ") + pszAnd + " 条件 " + pszThen + "」の形で書きます");
		return false;
	}
	if (nThen == nFrom) {
		SetError (Err, L.nLine, L.aWord[nThen].nCol, std::string ("「もし」と「") + pszThen + "」の間に条件がありません",
			"条件は「いつでも」と書くか、「もし」の行ごと省きます");
		return false;
	}
	for (i = nFrom; i <= nThen; i ++) {
		bool bAnd = (i < nThen) && !L.aWord[i].bQuoted && (L.aWord[i].strText == pszAnd);

		if ((i == nThen) || bAnd) {
			if (i == nStart) {
				SetError (Err, L.nLine, L.aWord[i].nCol, std::string ("条件が空です。「") + pszAnd + "」の前後には条件が要ります", "");
				return false;
			}
			aPhrase.push_back (std::make_pair (nStart, i));
			nStart = i + 1;
		}
	}
	nAfter = nThen + 1;
	return true;
}

/* ========================================================================= */
/* 書式の当てはめ																 */
/* ========================================================================= */

namespace {

struct SpecTok {
	enum Kind { LIT, NUM, STR } kind;
	std::string	strPre, strPost;						/* LIT は strPre に語。NUM は前後の文字 */
	std::string	strLabel;								/* STR の案内名 */
	char		cSlot;									/* STR の記号（P・R など） */
};

/* 「{N}秒以下」「{P:持ち場}」「ボールが」を分ける */
std::vector<SpecTok> SplitSpec(const char *pszSpec)
{
	std::vector<SpecTok> a;
	std::string s = pszSpec ? pszSpec : "";
	size_t i = 0;

	while (i < s.size ()) {
		size_t nEnd = s.find (' ', i);
		std::string t;
		SpecTok T;
		size_t nOpen;

		if (nEnd == std::string::npos) {
			nEnd = s.size ();
		}
		t = s.substr (i, nEnd - i);
		i = nEnd + 1;
		if (t.empty ()) {
			continue;
		}
		nOpen = t.find ('{');
		T.kind = SpecTok::LIT;
		T.cSlot = 0;
		if (nOpen == std::string::npos) {
			T.strPre = t;
		} else {
			size_t nClose = t.find ('}', nOpen);
			std::string strIn = t.substr (nOpen + 1, (nClose == std::string::npos ? t.size () : nClose) - nOpen - 1);

			T.strPre = t.substr (0, nOpen);
			T.strPost = (nClose == std::string::npos) ? "" : t.substr (nClose + 1);
			T.cSlot = strIn.empty () ? 'N' : strIn[0];
			if (T.cSlot == 'N') {
				T.kind = SpecTok::NUM;
			} else {
				T.kind = SpecTok::STR;
				T.strLabel = (strIn.size () > 2) ? strIn.substr (2) : "名前";
			}
		}
		a.push_back (T);
	}
	return a;
}

bool StartsWith(const std::string &s, const std::string &p)
{
	return (s.size () >= p.size ()) && (s.compare (0, p.size (), p) == 0);
}

bool EndsWith(const std::string &s, const std::string &p)
{
	return (s.size () >= p.size ()) && (s.compare (s.size () - p.size (), p.size (), p) == 0);
}

} /* namespace */

std::string SpecText(const char *pszSpec)
{
	std::vector<SpecTok> a = SplitSpec (pszSpec);
	std::string str;
	size_t i;

	for (i = 0; i < a.size (); i ++) {
		if (i) {
			str += ' ';
		}
		if (a[i].kind == SpecTok::LIT) {
			str += a[i].strPre;
		} else if (a[i].kind == SpecTok::NUM) {
			str += a[i].strPre + "○" + a[i].strPost;
		} else {
			str += a[i].strPre + a[i].strLabel + a[i].strPost;
		}
	}
	return str;
}

std::string SpecHead(const char *pszSpec)
{
	std::vector<SpecTok> a = SplitSpec (pszSpec);

	return a.empty () ? std::string () : a[0].strPre;
}

bool MatchSpec(const std::vector<Word> &aWord, size_t nFrom, size_t nTo, const char *pszSpec, Match &M, int &nScore, Error &Err)
{
	std::vector<SpecTok> aTok = SplitSpec (pszSpec);
	size_t nCount = nTo - nFrom, i;
	int nLine = 0;

	M = Match ();
	nScore = 0;
	nLine = Err.nLine;										/* 呼び出し側が行番号を先に入れておく */
	for (i = 0; i < aTok.size (); i ++) {
		const SpecTok &T = aTok[i];

		if (i >= nCount) {
			SetError (Err, nLine, nCount ? aWord[nTo - 1].nEndCol : 0, "後ろに「" +
				(T.kind == SpecTok::LIT ? T.strPre : T.kind == SpecTok::NUM ? (T.strPre + "○" + T.strPost) : T.strLabel) + "」が要ります", "「" + SpecText (pszSpec) + "」の形です");
			return false;
		}
		const Word &W = aWord[nFrom + i];

		if (T.kind == SpecTok::LIT) {
			if (W.bQuoted || (W.strText != T.strPre)) {
				SetError (Err, nLine, W.nCol, "「" + W.strText + "」ではなく「" + T.strPre + "」と書きます", "「" + SpecText (pszSpec) + "」の形です");
				return false;
			}
		} else if (T.kind == SpecTok::NUM) {
			int n;
			std::string s = W.strText;

			if (W.bQuoted || !StartsWith (s, T.strPre) || !EndsWith (s, T.strPost) || (s.size () < T.strPre.size () + T.strPost.size ())) {
				SetError (Err, nLine, W.nCol, "「" + W.strText + "」は数のある書き方になっていません", "「" + SpecText (pszSpec) + "」のように、数に「" + T.strPost + "」を付けて書きます");
				return false;
			}
			s = s.substr (T.strPre.size (), s.size () - T.strPre.size () - T.strPost.size ());
			if (!ParseInt (s, n)) {
				SetError (Err, nLine, W.nCol, "「" + W.strText + "」の数が読めません", "「" + SpecText (pszSpec) + "」のように、整数で書きます");
				return false;
			}
			M.aNum.push_back (n);
			M.aNumWord.push_back ((int)i);
		} else {
			if (W.strText.empty ()) {
				SetError (Err, nLine, W.nCol, "名前が空です", "");
				return false;
			}
			M.aStr.push_back (W.strText);
			M.aStrWord.push_back ((int)i);
		}
		nScore ++;
	}
	if (nCount > aTok.size ()) {
		SetError (Err, nLine, aWord[nFrom + aTok.size ()].nCol, "「" + aWord[nFrom + aTok.size ()].strText + "」は余計です", "「" + SpecText (pszSpec) + "」の形で終わります");
		return false;
	}
	return true;
}

} /* namespace SboScript */
