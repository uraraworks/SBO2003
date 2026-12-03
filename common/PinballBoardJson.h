/* ========================================================================= */
/* ファイル名：	PinballBoardJson.h											 */
/* 概要：		ピンボールの盤の JSON（盤エディタ・提案とやり取りする形式）の書き出し・読み込み */
/*				形式の設計は docs/pinball-board-json.md。PinballShape ↔ JSON 文字列。	 */
/*				サーバー・管理者ウィンドウ・テストで共有する（C++11・外部ライブラリなし）	 */
/* ========================================================================= */
/*
 * 使い方：
 *   書き出し：PinballBoardToJson (S, Meta, &strJson, &strErr)
 *   読み込み：PinballBoardFromJson (psz, nLen, nFlags, &S, &Meta, &strErr, &aWarn)
 *             失敗した時は *pS・*pMeta を変えない（理由は *pstrErr に日本語で。どの項目かが分かる）。
 *
 * 読み込みのモード（nFlags）：
 *   0（厳密）            範囲外・個数外・型違い・すき間・重なりを誤りとして断る。盤の提案・データ API への書き込みはこれ
 *   PBJ_CLAMP            範囲外の値は範囲に丸めて読み、丸めた所を警告に出す（個数・型・形式の誤りは断る）
 *   PBJ_GAP_WARN         すき間・重なり・壁へのめり込みを誤りにせず、警告に出す（管理者ウィンドウのエディタはこれ。赤い警告で直せるため）
 *   PBJ_NAME_REQUIRED    name（1〜31 バイト）を必須にする（提案・保存の時）
 *
 * 決めたこと（docs/pinball-board-json.md の「要確認」「未決事項」）：
 *   ・x1 == x2（長さ 0 の横線）は、コードが禁じていないので通す
 *   ・58.0 のように整数値の小数は許す（58.5 は断る）。指数表記（1e3）・NaN・Infinity は断る
 *   ・本文の上限 16 KiB・深さ 6・1 つのオブジェクトのキー 32・全体のキー 512・配列 16・文字列 255 バイト・数の絶対値 100000
 *   ・不明なキーは無視する（深さ・キー数・長さの上限は数える）。重複したキーは断る
 *   ・盤の高さ（PB_H）はビルドの値のまま。y の上限は PB_SH_Y_MAX（今は 388）
 *   ・先頭の BOM（UTF-8）は読み飛ばす（クリップボード・ファイルの経由で付くことがあるため）
 *   ・書き出しは範囲に丸めた形（PinballShape::Clamp）を、既定と同じ値も省かず全部書く（ロールオーバー rollovers・スリングショット slings は、1 つ以上ある盤だけ書く。その盤は version 2）
 */

#pragma once

#include "Pinball.h"
#include "PinballGap.h"
#include <string>
#include <vector>
#include <stdio.h>
#include <string.h>

#define PBJ_FORMAT			"sbo-pinball-board"
#define PBJ_VERSION			(2)			/* この読み手が知っている形式の版（2：ロールオーバー rollovers・スリングショット slings を足した。書き出しは、この部品が 1 つもない盤は版 1 のまま） */
#define PBJ_SHAPE_STANDARD	"standard"

#define PBJ_MAX_BYTES		(16 * 1024)	/* 本文の大きさの上限 */
#define PBJ_MAX_DEPTH		(6)			/* ネストの深さ（トップ＝1） */
#define PBJ_MAX_OBJ_KEYS	(32)		/* 1 つのオブジェクトのキー数 */
#define PBJ_MAX_KEYS		(512)		/* 全体のキー数（重複含む） */
#define PBJ_MAX_ARRAY		(16)		/* 配列の長さ */
#define PBJ_MAX_STR			(255)		/* 文字列 1 つの長さ（バイト） */
#define PBJ_MAX_NUM			(100000)	/* 数の絶対値 */
#define PBJ_NAME_MAX		(31)		/* name・author の長さ（UTF-8 のバイト。台の aszBoardName の欄＝32 バイト（終端込み）） */
#define PBJ_DESC_MAX		(200)		/* description の長さ（バイト） */

#define PBJ_CLAMP			(1)
#define PBJ_GAP_WARN		(2)
#define PBJ_NAME_REQUIRED	(4)

/* 盤のメタ情報（PinballShape に無い項目。作者・説明の保存先は未決なので、サブゲーム情報には入らない） */
struct PinballBoardMeta {
	std::string strName;
	std::string strAuthor;
	std::string strDesc;
};

namespace PbJson {

/* ------------------------------------------------------------------------- */
/* 文字（UTF-8）															 */
/* ------------------------------------------------------------------------- */

/* UTF-8 の 1 文字を読む（i を進める）。壊れた列・長すぎる表現・サロゲート・U+10FFFF 超えは false */
static inline bool DecodeUtf8(const unsigned char *p, size_t n, size_t *pi, unsigned int *pcp)
{
	size_t i = *pi;
	unsigned int c = p[i], cp;
	int nExtra, k;

	if (c < 0x80) {
		*pcp = c; *pi = i + 1;
		return true;
	}
	if (c >= 0xC2 && c <= 0xDF) { nExtra = 1; cp = c & 0x1F; }
	else if (c >= 0xE0 && c <= 0xEF) { nExtra = 2; cp = c & 0x0F; }
	else if (c >= 0xF0 && c <= 0xF4) { nExtra = 3; cp = c & 0x07; }
	else return false;
	if (i + nExtra >= n) {
		return false;
	}
	for (k = 1; k <= nExtra; k ++) {
		unsigned int d = p[i + k];
		if ((d & 0xC0) != 0x80) return false;
		cp = (cp << 6) | (d & 0x3F);
	}
	if (nExtra == 2 && cp < 0x800) return false;
	if (nExtra == 3 && (cp < 0x10000 || cp > 0x10FFFF)) return false;
	if (cp >= 0xD800 && cp <= 0xDFFF) return false;
	*pcp = cp; *pi = i + nExtra + 1;
	return true;
}

static inline void PutUtf8(std::string &s, unsigned int c)
{
	if (c < 0x80) {
		s += (char)c;
	} else if (c < 0x800) {
		s += (char)(0xC0 | (c >> 6));
		s += (char)(0x80 | (c & 0x3F));
	} else if (c < 0x10000) {
		s += (char)(0xE0 | (c >> 12));
		s += (char)(0x80 | ((c >> 6) & 0x3F));
		s += (char)(0x80 | (c & 0x3F));
	} else {
		s += (char)(0xF0 | (c >> 18));
		s += (char)(0x80 | ((c >> 12) & 0x3F));
		s += (char)(0x80 | ((c >> 6) & 0x3F));
		s += (char)(0x80 | (c & 0x3F));
	}
}

/* 名前・作者・説明に使えない文字（制御文字・行区切り・双方向の制御・BOM・ゼロ幅。表示を偽装する文字） */
static inline bool IsForbiddenChar(unsigned int c)
{
	return (c < 0x20) || (c >= 0x7F && c <= 0x9F) || c == 0x2028 || c == 0x2029 ||
		(c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069) || c == 0x200E || c == 0x200F ||
		c == 0xFEFF || (c >= 0x200B && c <= 0x200D);
}

static inline std::string Num(long long n)
{
	char sz[32];

	snprintf (sz, sizeof (sz), "%lld", n);
	return sz;
}

/* 名前・作者・説明の検査。前後の空白（半角・全角）を取って *pOut に返す。長さはバイト数。切り詰めず誤りにする */
static inline bool CheckText(const std::string &strIn, int nMaxBytes, bool bRequired, const char *pszPath, std::string *pOut, std::string *pErr)
{
	const unsigned char *p = (const unsigned char *)strIn.data ();
	size_t n = strIn.size (), i = 0, nBeg, nEnd;
	unsigned int cp;

	while (i < n) {
		if (!DecodeUtf8 (p, n, &i, &cp)) {
			*pErr = std::string (pszPath) + " に UTF-8 として正しくない文字があります";
			return false;
		}
		if (IsForbiddenChar (cp)) {
			char sz[32];
			snprintf (sz, sizeof (sz), "U+%04X", cp);
			*pErr = std::string (pszPath) + " に使えない文字（制御文字・改行・見えない文字・向きを変える文字。" + sz + "）があります";
			return false;
		}
	}
	nBeg = 0; nEnd = n;
	for (;;) {
		if (nBeg < nEnd && p[nBeg] == ' ') nBeg ++;
		else if (nEnd - nBeg >= 3 && p[nBeg] == 0xE3 && p[nBeg + 1] == 0x80 && p[nBeg + 2] == 0x80) nBeg += 3;
		else break;
	}
	for (;;) {
		if (nEnd > nBeg && p[nEnd - 1] == ' ') nEnd --;
		else if (nEnd - nBeg >= 3 && p[nEnd - 3] == 0xE3 && p[nEnd - 2] == 0x80 && p[nEnd - 1] == 0x80) nEnd -= 3;
		else break;
	}
	*pOut = strIn.substr (nBeg, nEnd - nBeg);
	if (bRequired && pOut->empty ()) {
		*pErr = std::string (pszPath) + " は 1〜" + Num (nMaxBytes) + " バイトで指定してください（空・空白だけは不可）";
		return false;
	}
	if ((int)pOut->size () > nMaxBytes) {
		*pErr = std::string (pszPath) + " は " + Num (nMaxBytes) + " バイト（全角なら約 " + Num (nMaxBytes / 3) + " 文字）までです（今は " + Num ((long long)pOut->size ()) + " バイト）";
		return false;
	}
	return true;
}

/* ------------------------------------------------------------------------- */
/* 読み取り（盤 JSON 専用の小さな読み手。深さ・キー数・長さの上限を読みながら見る）		 */
/* ------------------------------------------------------------------------- */
struct Val {
	enum { NUL, BOOL_, NUM, STR, ARR, OBJ } t;
	bool b;
	long long n;			/* NUM：整数値（bInt の時） */
	bool bInt;				/* NUM：整数として読めるか（58.5 は false。58.0 は true） */
	std::string s;
	std::vector<Val> a;
	std::vector<std::pair<std::string, Val> > o;

	Val() : t(NUL), b(false), n(0), bInt(true) {}
	const Val *Get(const char *pszKey) const {
		for (size_t i = 0; i < o.size (); i ++) {
			if (o[i].first == pszKey) return &o[i].second;
		}
		return NULL;
	}
};

class Parser {
public:
	Parser(const unsigned char *p, size_t n, std::string *pErr) : m_b (p), m_p (p), m_e (p + n), m_pErr (pErr), m_nKeys (0) {}

	bool Parse(Val *pV) {
		if (!Value (pV, 1)) return false;
		Ws ();
		if (m_p != m_e) return Fail ("JSON の後ろに余分な文字があります");
		return true;
	}

private:
	const unsigned char *m_b, *m_p, *m_e;
	std::string *m_pErr;
	int m_nKeys;

	bool Fail(const std::string &str) {
		*m_pErr = str + "（先頭から " + Num ((long long)(m_p - m_b)) + " バイト目付近）";
		return false;
	}
	void Ws() {
		while (m_p < m_e && (*m_p == ' ' || *m_p == '\t' || *m_p == '\r' || *m_p == '\n')) m_p ++;
	}
	bool Lit(const char *psz) {
		size_t n = strlen (psz);
		if ((size_t)(m_e - m_p) >= n && memcmp (m_p, psz, n) == 0) { m_p += n; return true; }
		return false;
	}
	bool Hex4(unsigned int *pc) {
		unsigned int c = 0;
		for (int k = 0; k < 4; k ++) {
			if (m_p >= m_e) return false;
			unsigned char h = *m_p ++;
			c <<= 4;
			if (h >= '0' && h <= '9') c |= h - '0';
			else if (h >= 'a' && h <= 'f') c |= h - 'a' + 10;
			else if (h >= 'A' && h <= 'F') c |= h - 'A' + 10;
			else return false;
		}
		*pc = c;
		return true;
	}
	bool String(std::string *ps) {
		ps->clear ();
		m_p ++;		/* " */
		for (;;) {
			if (m_p >= m_e) return Fail ("文字列が閉じていません");
			unsigned char c = *m_p;
			if (c == '"') { m_p ++; return true; }
			if (c < 0x20) return Fail ("文字列の中に改行・制御文字があります");
			if (c == '\\') {
				m_p ++;
				if (m_p >= m_e) return Fail ("文字列が閉じていません");
				c = *m_p ++;
				switch (c) {
				case '"': *ps += '"'; break;
				case '\\': *ps += '\\'; break;
				case '/': *ps += '/'; break;
				case 'b': *ps += '\b'; break;
				case 'f': *ps += '\f'; break;
				case 'n': *ps += '\n'; break;
				case 'r': *ps += '\r'; break;
				case 't': *ps += '\t'; break;
				case 'u': {
					unsigned int u, lo;
					if (!Hex4 (&u)) return Fail ("\\u の後ろは 16 進数 4 桁にしてください");
					if (u >= 0xDC00 && u <= 0xDFFF) return Fail ("文字列に単独のサロゲート（\\u" "DC00〜DFFF）があります");
					if (u >= 0xD800 && u <= 0xDBFF) {
						if (!(m_e - m_p >= 2 && m_p[0] == '\\' && m_p[1] == 'u')) return Fail ("文字列に単独のサロゲート（\\u" "D800〜DBFF）があります");
						m_p += 2;
						if (!Hex4 (&lo) || lo < 0xDC00 || lo > 0xDFFF) return Fail ("サロゲートペアの後ろ半分が正しくありません");
						u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
					}
					PutUtf8 (*ps, u);
					break;
				}
				default: return Fail ("文字列に不正なエスケープ（\\ の後ろ）があります");
				}
			} else if (c < 0x80) {
				*ps += (char)c; m_p ++;
			} else {
				size_t i = (size_t)(m_p - m_b), n = (size_t)(m_e - m_b);
				unsigned int cp;
				if (!DecodeUtf8 (m_b, n, &i, &cp)) return Fail ("UTF-8 として正しくない文字があります");
				ps->append ((const char *)m_p, (m_b + i) - m_p);
				m_p = m_b + i;
			}
			if ((int)ps->size () > PBJ_MAX_STR) return Fail ("文字列が長すぎます（" + Num (PBJ_MAX_STR) + " バイトまで）");
		}
	}
	bool Number(Val *pV) {
		bool bNeg = false;
		int nDig = 0;
		long long n = 0;

		pV->t = Val::NUM; pV->bInt = true;
		if (*m_p == '-') { bNeg = true; m_p ++; }
		if (m_p >= m_e || *m_p < '0' || *m_p > '9') return Fail ("数の書き方が正しくありません");
		if (*m_p == '0') {
			m_p ++;
			if (m_p < m_e && *m_p >= '0' && *m_p <= '9') return Fail ("数の先頭に 0 は置けません");
		} else {
			while (m_p < m_e && *m_p >= '0' && *m_p <= '9') {
				if (++ nDig > 7) return Fail ("数が大きすぎます（絶対値 " + Num (PBJ_MAX_NUM) + " 以下）");
				n = n * 10 + (*m_p - '0'); m_p ++;
			}
		}
		if (m_p < m_e && *m_p == '.') {
			m_p ++;
			if (m_p >= m_e || *m_p < '0' || *m_p > '9') return Fail ("数の書き方が正しくありません");
			while (m_p < m_e && *m_p >= '0' && *m_p <= '9') {
				if (*m_p != '0') pV->bInt = false;
				m_p ++;
			}
		}
		if (m_p < m_e && (*m_p == 'e' || *m_p == 'E')) return Fail ("指数表記（1e3 など）は使えません。整数で書いてください");
		if (n > PBJ_MAX_NUM) return Fail ("数が大きすぎます（絶対値 " + Num (PBJ_MAX_NUM) + " 以下）");
		pV->n = bNeg ? -n : n;
		return true;
	}
	bool Value(Val *pV, int nDepth) {
		Ws ();
		if (m_p >= m_e) return Fail ("JSON が途中で終わっています");
		unsigned char c = *m_p;

		if (c == '{' || c == '[') {
			if (nDepth > PBJ_MAX_DEPTH) return Fail ("入れ子が深すぎます（" + Num (PBJ_MAX_DEPTH) + " 段まで）");
			m_p ++;
			if (c == '{') {
				pV->t = Val::OBJ;
				Ws ();
				if (m_p < m_e && *m_p == '}') { m_p ++; return true; }
				for (;;) {
					std::pair<std::string, Val> kv;
					Ws ();
					if (m_p >= m_e || *m_p != '"') return Fail ("オブジェクトのキーは文字列で書いてください");
					if (!String (&kv.first)) return false;
					if (++ m_nKeys > PBJ_MAX_KEYS) return Fail ("キーが多すぎます（全体で " + Num (PBJ_MAX_KEYS) + " 個まで）");
					if ((int)pV->o.size () >= PBJ_MAX_OBJ_KEYS) return Fail ("1 つのオブジェクトのキーが多すぎます（" + Num (PBJ_MAX_OBJ_KEYS) + " 個まで）");
					if (pV->Get (kv.first.c_str ())) return Fail ("キー \"" + kv.first + "\" が重複しています");
					Ws ();
					if (m_p >= m_e || *m_p != ':') return Fail ("キーの後ろに : がありません");
					m_p ++;
					if (!Value (&kv.second, nDepth + 1)) return false;
					pV->o.push_back (kv);
					Ws ();
					if (m_p < m_e && *m_p == ',') { m_p ++; continue; }
					if (m_p < m_e && *m_p == '}') { m_p ++; return true; }
					return Fail ("オブジェクトの , か } がありません");
				}
			}
			pV->t = Val::ARR;
			Ws ();
			if (m_p < m_e && *m_p == ']') { m_p ++; return true; }
			for (;;) {
				Val e;
				if ((int)pV->a.size () >= PBJ_MAX_ARRAY) return Fail ("配列が長すぎます（" + Num (PBJ_MAX_ARRAY) + " 個まで）");
				if (!Value (&e, nDepth + 1)) return false;
				pV->a.push_back (e);
				Ws ();
				if (m_p < m_e && *m_p == ',') { m_p ++; continue; }
				if (m_p < m_e && *m_p == ']') { m_p ++; return true; }
				return Fail ("配列の , か ] がありません");
			}
		}
		if (c == '"') { pV->t = Val::STR; return String (&pV->s); }
		if (c == 't') { if (Lit ("true")) { pV->t = Val::BOOL_; pV->b = true; return true; } return Fail ("true と書いてください"); }
		if (c == 'f') { if (Lit ("false")) { pV->t = Val::BOOL_; pV->b = false; return true; } return Fail ("false と書いてください"); }
		if (c == 'n') { if (Lit ("null")) { pV->t = Val::NUL; return true; } return Fail ("null と書いてください"); }
		if (c == '-' || (c >= '0' && c <= '9')) return Number (pV);
		return Fail ("JSON として読めない文字があります");
	}
};

/* ------------------------------------------------------------------------- */
/* 盤への取り込み																 */
/* ------------------------------------------------------------------------- */
struct Ctx {
	unsigned int nFlags;
	std::string *pErr;
	std::vector<std::string> *pWarn;

	bool Fail(const std::string &str) const { *pErr = str; return false; }
	void Warn(const std::string &str) const { if (pWarn) pWarn->push_back (str); }
};

/* 整数の項目を 1 つ読む。範囲外は、丸めるモードなら丸めて警告・厳密なら誤り。型違い（数でない・小数）は常に誤り */
static inline bool GetInt(const Ctx &C, const Val *pV, const std::string &strPath, int nMin, int nMax, int *pn)
{
	long long n;

	if (pV->t != Val::NUM || !pV->bInt) {
		return C.Fail (strPath + " は整数で指定してください" + ((pV->t == Val::NUM) ? "（小数は不可）" : "（数でない値です）"));
	}
	n = pV->n;
	if (n < nMin || n > nMax) {
		if (!(C.nFlags & PBJ_CLAMP)) {
			return C.Fail (strPath + " は " + Num (nMin) + "〜" + Num (nMax) + " にしてください（今は " + Num (n) + "）");
		}
		C.Warn (strPath + " が範囲外（" + Num (n) + "）なので " + Num (nMin) + "〜" + Num (nMax) + " に丸めました");
		n = (n < nMin) ? nMin : nMax;
	}
	*pn = (int)n;
	return true;
}

/* 必須の整数のキー */
static inline bool NeedInt(const Ctx &C, const Val &Obj, const char *pszKey, const std::string &strPrefix, int nMin, int nMax, int *pn)
{
	const Val *p = Obj.Get (pszKey);

	if (p == NULL) {
		return C.Fail (strPrefix + pszKey + " がありません（必須）");
	}
	return GetInt (C, p, strPrefix + pszKey, nMin, nMax, pn);
}

/* 部品の「off」。bit が無い部品（bit < 0）に true を付けたら、厳密は誤り・丸めるモードは無視 */
static inline bool ReadOff(const Ctx &C, const Val &Obj, const std::string &strPath, int nBit, unsigned int *pdwOff)
{
	const Val *p = Obj.Get ("off");

	if (p == NULL) return true;
	if (p->t != Val::BOOL_) {
		return C.Fail (strPath + ".off は true か false で指定してください");
	}
	if (!p->b) return true;
	if (nBit < 0) {
		if (!(C.nFlags & PBJ_CLAMP)) {
			return C.Fail (strPath + ".off は付けられません（使わない指定ができるのは、バンパー 0〜8・ターゲット 0〜5・狙い的・ランプだけ。使わないなら配列から外してください）");
		}
		C.Warn (strPath + ".off は付けられない部品なので無視しました");
		return true;
	}
	*pdwOff |= 1u << nBit;
	return true;
}

static inline std::string Idx(const char *pszKey, int i)
{
	return std::string (pszKey) + "[" + Num (i) + "]";
}

static inline bool ReadArray(const Ctx &C, const Val &Top, const char *pszKey, int nMin, int nMax, const char *pszCountMsg, const Val **ppArr)
{
	const Val *p = Top.Get (pszKey);

	*ppArr = p;
	if (p == NULL) return true;
	if (p->t != Val::ARR) {
		return C.Fail (std::string (pszKey) + " は配列で指定してください");
	}
	if ((int)p->a.size () < nMin || (int)p->a.size () > nMax) {
		return C.Fail (std::string (pszKey) + " は " + pszCountMsg + "（今は " + Num ((long long)p->a.size ()) + " 個）");
	}
	return true;
}

static inline const char *GapPartName(int nKind)
{
	return (nKind == 0) ? "bumpers" : (nKind == 1) ? "targets" : (nKind == 2) ? "aims" : (nKind == 3) ? "ramps" : "slings";
}

} /* namespace PbJson */

/* ------------------------------------------------------------------------- */
/* 公開：JSON から盤を読む													 */
/* ------------------------------------------------------------------------- */
static inline bool PinballBoardFromJson(const char *psz, size_t nLen, unsigned int nFlags, PinballShape *pS, PinballBoardMeta *pMeta, std::string *pstrErr, std::vector<std::string> *pWarn = NULL)
{
	using namespace PbJson;
	std::string strErrLocal;
	std::string &strErr = pstrErr ? *pstrErr : strErrLocal;
	Ctx C;
	Val Top;
	PinballShape S;
	PinballBoardMeta M;
	const unsigned char *pu = (const unsigned char *)psz;
	int i;

	C.nFlags = nFlags; C.pErr = &strErr; C.pWarn = pWarn;
	strErr.clear ();
	if (pWarn) pWarn->clear ();
	if (psz == NULL || nLen == 0) {
		return C.Fail ("盤の JSON が空です");
	}
	if (nLen > PBJ_MAX_BYTES) {
		return C.Fail ("盤の JSON が大きすぎます（" + Num ((long long)nLen) + " バイト。" + Num (PBJ_MAX_BYTES) + " バイトまで）");
	}
	if (nLen >= 3 && pu[0] == 0xEF && pu[1] == 0xBB && pu[2] == 0xBF) {		/* BOM は読み飛ばす */
		pu += 3; nLen -= 3;
	}
	{
		Parser P (pu, nLen, &strErr);
		if (!P.Parse (&Top)) return false;
	}
	if (Top.t != Val::OBJ) {
		return C.Fail ("盤の JSON は { } のオブジェクトで書いてください");
	}

	/* 形式・版・形 */
	{
		const Val *p = Top.Get ("format");
		if (p == NULL || p->t != Val::STR || p->s != PBJ_FORMAT) {
			return C.Fail (std::string ("format は \"") + PBJ_FORMAT + "\" にしてください（盤の JSON ではありません）");
		}
		p = Top.Get ("version");
		if (p == NULL) {
			return C.Fail ("version がありません（必須。今は " + Num (PBJ_VERSION) + "）");
		}
		if (p->t != Val::NUM || !p->bInt || p->n < 1) {
			return C.Fail ("version は 1 以上の整数にしてください");
		}
		if (p->n > PBJ_VERSION) {
			return C.Fail ("この盤はより新しい形式（version " + Num (p->n) + "）です。エディタ・ゲームを更新してください（この読み手は version " + Num (PBJ_VERSION) + " まで）");
		}
		p = Top.Get ("shape");
		if (p != NULL && (p->t != Val::STR || p->s != PBJ_SHAPE_STANDARD)) {
			return C.Fail (std::string ("shape は \"") + PBJ_SHAPE_STANDARD + "\" だけです（知らない形の名前では、配置の意味が変わるので読みません）");
		}
	}

	/* 名前・作者・説明 */
	{
		static const struct { const char *pszKey; int nMax; } s_aText[3] = { { "name", PBJ_NAME_MAX }, { "author", PBJ_NAME_MAX }, { "description", PBJ_DESC_MAX } };
		std::string *apOut[3] = { &M.strName, &M.strAuthor, &M.strDesc };

		for (i = 0; i < 3; i ++) {
			const Val *p = Top.Get (s_aText[i].pszKey);
			if (p == NULL) {
				if (i == 0 && (nFlags & PBJ_NAME_REQUIRED)) {
					return C.Fail ("name がありません（盤の名前は 1〜" + Num (PBJ_NAME_MAX) + " バイトで必須です）");
				}
				continue;
			}
			if (p->t != Val::STR) {
				return C.Fail (std::string (s_aText[i].pszKey) + " は文字列で指定してください");
			}
			if (!CheckText (p->s, s_aText[i].nMax, (i == 0) && (nFlags & PBJ_NAME_REQUIRED), s_aText[i].pszKey, apOut[i], &strErr)) {
				return false;
			}
		}
	}

	/* 物理（省いたキーは既定） */
	S.SetDefault ();
	{
		const Val *pPh = Top.Get ("physics");
		static const struct { const char *pszKey; int PinballShape::*pM; int nMin; int nMax; } s_aPh[10] = {
			{ "gravity",    &PinballShape::nGravity,    PB_SH_GRAVITY_MIN, PB_SH_GRAVITY_MAX },
			{ "eWall",      &PinballShape::nEWall,      0, PB_SH_E_MAX },
			{ "eArch",      &PinballShape::nEArch,      0, PB_SH_E_MAX },
			{ "eTarget",    &PinballShape::nETarget,    0, PB_SH_E_MAX },
			{ "eBumper",    &PinballShape::nEBumper,    0, PB_SH_E_MAX },
			{ "eFlipper",   &PinballShape::nEFlipper,   0, PB_SH_E_MAX },
			{ "bumperKick", &PinballShape::nBumperKick, 0, PB_SH_KICK_MAX },
			{ "flipPower",  &PinballShape::nFlipPower,  PB_SH_FLIPPOW_MIN, PB_SH_FLIPPOW_MAX },
			{ "launchPct",  &PinballShape::nLaunchPct,  PB_SH_LAUNCH_MIN, PB_SH_LAUNCH_MAX },
			{ "vMax",       &PinballShape::nVMax,       PB_SH_VMAX_MIN, PB_SH_VMAX_MAX }
		};

		if (pPh != NULL) {
			if (pPh->t != Val::OBJ) {
				return C.Fail ("physics はオブジェクトで指定してください");
			}
			for (i = 0; i < 10; i ++) {
				const Val *p = pPh->Get (s_aPh[i].pszKey);
				int n;
				if (p == NULL) continue;
				if (!GetInt (C, p, std::string ("physics.") + s_aPh[i].pszKey, s_aPh[i].nMin, s_aPh[i].nMax, &n)) return false;
				S.*(s_aPh[i].pM) = n;
			}
		}
	}

	/* 部品 */
	{
		const Val *pArr;
		unsigned int dwOff = 0;
		int nMaxB = PB_BUMPERS_MAX;

		/* バンパー：並びの i 番目が配列の枠 PbBumperSlot(i)。使わない指定の bit は PbOffBumperBit */
		if (!ReadArray (C, Top, "bumpers", 0, nMaxB, (std::string ("0〜") + Num (nMaxB) + " 個にしてください").c_str (), &pArr)) return false;
		if (pArr != NULL) {
			S.nBumpers = (int)pArr->a.size ();
			for (i = 0; i < S.nBumpers; i ++) {
				const Val &It = pArr->a[i];
				std::string strPath = Idx ("bumpers", i);
				int nSlot = PbBumperSlot (i), nX, nY;

				if (It.t != Val::OBJ) return C.Fail (strPath + " は { \"x\": .., \"y\": .. } のオブジェクトで指定してください");
				if (!NeedInt (C, It, "x", strPath + ".", PB_SH_BX_MIN, PB_SH_BX_MAX, &nX)) return false;
				if (!NeedInt (C, It, "y", strPath + ".", PB_SH_Y_MIN, PB_SH_Y_MAX, &nY)) return false;
				if (!ReadOff (C, It, strPath, PbOffBumperBit (i), &dwOff)) return false;
				S.aBumperX[nSlot] = nX; S.aBumperY[nSlot] = nY;
			}
		}
		/* ターゲット */
		if (!ReadArray (C, Top, "targets", 0, PB_TARGETS_MAX, (std::string ("0〜") + Num (PB_TARGETS_MAX) + " 個にしてください").c_str (), &pArr)) return false;
		if (pArr != NULL) {
			S.nTargets = (int)pArr->a.size ();
			for (i = 0; i < S.nTargets; i ++) {
				const Val &It = pArr->a[i];
				std::string strPath = Idx ("targets", i);

				if (It.t != Val::OBJ) return C.Fail (strPath + " は { \"x1\": .., \"x2\": .., \"y\": .. } のオブジェクトで指定してください");
				if (!NeedInt (C, It, "x1", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aTargetX1[i])) return false;
				if (!NeedInt (C, It, "x2", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aTargetX2[i])) return false;
				if (!NeedInt (C, It, "y", strPath + ".", PB_SH_Y_MIN, PB_SH_Y_MAX, &S.aTargetY[i])) return false;
				if (!ReadOff (C, It, strPath, PbOffTargetBit (i), &dwOff)) return false;
			}
		}
		/* 狙い的（書くならちょうど 2 個） */
		if (!ReadArray (C, Top, "aims", PB_SHAPE_AIMS, PB_SHAPE_AIMS, (std::string ("ちょうど ") + Num (PB_SHAPE_AIMS) + " 個で指定してください（省くと既定）").c_str (), &pArr)) return false;
		if (pArr != NULL) {
			for (i = 0; i < PB_SHAPE_AIMS; i ++) {
				const Val &It = pArr->a[i];
				std::string strPath = Idx ("aims", i);

				if (It.t != Val::OBJ) return C.Fail (strPath + " は { \"x1\": .., \"x2\": .., \"y\": .. } のオブジェクトで指定してください");
				if (!NeedInt (C, It, "x1", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aAimX1[i])) return false;
				if (!NeedInt (C, It, "x2", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aAimX2[i])) return false;
				if (!NeedInt (C, It, "y", strPath + ".", PB_SH_Y_MIN, PB_SH_Y_MAX, &S.aAimY[i])) return false;
				if (!ReadOff (C, It, strPath, PB_OFF_AIM0 + i, &dwOff)) return false;
			}
		}
		/* ランプ（書くならちょうど 2 個。out・v は入れ子） */
		if (!ReadArray (C, Top, "ramps", PB_SHAPE_RAMPS, PB_SHAPE_RAMPS, (std::string ("ちょうど ") + Num (PB_SHAPE_RAMPS) + " 個で指定してください（省くと既定）").c_str (), &pArr)) return false;
		if (pArr != NULL) {
			for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
				const Val &It = pArr->a[i];
				std::string strPath = Idx ("ramps", i);
				const Val *pOut, *pV;

				if (It.t != Val::OBJ) return C.Fail (strPath + " は { \"x1\", \"x2\", \"y\", \"out\", \"v\" } のオブジェクトで指定してください");
				if (!NeedInt (C, It, "x1", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aRampX1[i])) return false;
				if (!NeedInt (C, It, "x2", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aRampX2[i])) return false;
				if (!NeedInt (C, It, "y", strPath + ".", PB_SH_Y_MIN, PB_SH_Y_MAX, &S.aRampY[i])) return false;
				pOut = It.Get ("out"); pV = It.Get ("v");
				if (pOut == NULL) return C.Fail (strPath + ".out がありません（必須。出口 { \"x\": .., \"y\": .. }）");
				if (pOut->t != Val::OBJ) return C.Fail (strPath + ".out は { \"x\": .., \"y\": .. } のオブジェクトで指定してください");
				if (pV == NULL) return C.Fail (strPath + ".v がありません（必須。出口の速さ { \"x\": .., \"y\": .. }）");
				if (pV->t != Val::OBJ) return C.Fail (strPath + ".v は { \"x\": .., \"y\": .. } のオブジェクトで指定してください");
				if (!NeedInt (C, *pOut, "x", strPath + ".out.", PB_SH_BX_MIN, PB_SH_BX_MAX, &S.aRampOx[i])) return false;
				if (!NeedInt (C, *pOut, "y", strPath + ".out.", PB_SH_Y_MIN, PB_SH_Y_MAX, &S.aRampOy[i])) return false;
				if (!NeedInt (C, *pV, "x", strPath + ".v.", -PB_SH_RAMPV_MAX, PB_SH_RAMPV_MAX, &S.aRampVx[i])) return false;
				if (!NeedInt (C, *pV, "y", strPath + ".v.", -PB_SH_RAMPV_MAX, PB_SH_RAMPV_MAX, &S.aRampVy[i])) return false;
				if (!ReadOff (C, It, strPath, PB_OFF_RAMP0 + i, &dwOff)) return false;
			}
		}
		/* ロールオーバー（版 2。省くと 0 本。0〜PB_ROLLS_MAX 本。各 { x1, x2, y }） */
		if (!ReadArray (C, Top, "rollovers", 0, PB_SHAPE_ROLLS, (std::string ("0〜") + Num (PB_SHAPE_ROLLS) + " 本にしてください").c_str (), &pArr)) return false;
		if (pArr != NULL) {
			S.nRolls = (int)pArr->a.size ();
			for (i = 0; i < S.nRolls; i ++) {
				const Val &It = pArr->a[i];
				std::string strPath = Idx ("rollovers", i);

				if (It.t != Val::OBJ) return C.Fail (strPath + " は { \"x1\": .., \"x2\": .., \"y\": .. } のオブジェクトで指定してください");
				if (!NeedInt (C, It, "x1", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aRollX1[i])) return false;
				if (!NeedInt (C, It, "x2", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aRollX2[i])) return false;
				if (!NeedInt (C, It, "y", strPath + ".", PB_SH_Y_MIN, PB_SH_Y_MAX, &S.aRollY[i])) return false;
				if (!ReadOff (C, It, strPath, PB_OFF_ROLL0 + i, &dwOff)) return false;
			}
		}
		/* スリングショット（版 2。省くと 0 個。0〜PB_SLINGS_MAX 個。各 { x1, y1, x2, y2 }） */
		if (!ReadArray (C, Top, "slings", 0, PB_SHAPE_SLINGS, (std::string ("0〜") + Num (PB_SHAPE_SLINGS) + " 個にしてください").c_str (), &pArr)) return false;
		if (pArr != NULL) {
			S.nSlings = (int)pArr->a.size ();
			for (i = 0; i < S.nSlings; i ++) {
				const Val &It = pArr->a[i];
				std::string strPath = Idx ("slings", i);

				if (It.t != Val::OBJ) return C.Fail (strPath + " は { \"x1\": .., \"y1\": .., \"x2\": .., \"y2\": .. } のオブジェクトで指定してください");
				if (!NeedInt (C, It, "x1", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aSlingX1[i])) return false;
				if (!NeedInt (C, It, "y1", strPath + ".", PB_SH_Y_MIN, PB_SH_SY_MAX, &S.aSlingY1[i])) return false;
				if (!NeedInt (C, It, "x2", strPath + ".", PB_SH_TX_MIN, PB_SH_TX_MAX, &S.aSlingX2[i])) return false;
				if (!NeedInt (C, It, "y2", strPath + ".", PB_SH_Y_MIN, PB_SH_SY_MAX, &S.aSlingY2[i])) return false;
				if (!ReadOff (C, It, strPath, PB_OFF_SLING0 + i, &dwOff)) return false;
			}
		}
		S.dwOff = dwOff;
	}
	S.Clamp ();			/* x1 > x2 は入れ替える。盤が低いビルドで無い部品の bit は落ちる */
	S.NormalizeUnused ();

	/* すき間・重なり・壁へのめり込み（PinballGap.h の基準） */
	{
		PinballGapResult R;

		PinballGapCheck (S, &R);
		if (R.nBad > 0) {
			std::string strList;
			int k;

			for (k = 0; k < S.nBumpers; k ++) {
				if (R.abBumper[PbBumperSlot (k)]) strList += (strList.empty () ? "" : "、") + Idx (GapPartName (0), k);
			}
			for (k = 0; k < S.nTargets; k ++) {
				if (R.abTarget[k]) strList += (strList.empty () ? "" : "、") + Idx (GapPartName (1), k);
			}
			for (k = 0; k < PB_SHAPE_AIMS; k ++) {
				if (R.abAim[k]) strList += (strList.empty () ? "" : "、") + Idx (GapPartName (2), k);
			}
			for (k = 0; k < PB_SHAPE_RAMPS; k ++) {
				if (R.abRampOut[k]) strList += (strList.empty () ? "" : "、") + Idx (GapPartName (3), k) + "（出口）";
			}
			for (k = 0; k < S.nSlings; k ++) {
				if (R.abSling[k]) strList += (strList.empty () ? "" : "、") + Idx (GapPartName (4), k);
			}
			std::string strMsg = "配置のすき間が狭い・部品や壁と重なっている所があります: " + strList +
				"。球が詰まらない広さ（球の直径＋1 ドットより広い）が必要です（的は壁に接していれば可）。位置を離してください";
			if (!(nFlags & PBJ_GAP_WARN)) {
				return C.Fail (strMsg);
			}
			C.Warn (strMsg);
		}
	}

	*pS = S;
	if (pMeta) *pMeta = M;
	return true;
}

/* ------------------------------------------------------------------------- */
/* 公開：盤を JSON にする														 */
/* ------------------------------------------------------------------------- */
/* 範囲に丸めた形（Clamp）を、既定と同じ値も省かず全部書く（x1 <= x2。使わない部品は "off": true）。
   名前・作者・説明が使えない（長すぎる・制御文字）時は false（理由は *pstrErr）。名前は空でもよい（読む時に PBJ_NAME_REQUIRED で見る） */
static inline bool PinballBoardToJson(const PinballShape &SIn, const PinballBoardMeta &MIn, std::string *pstrOut, std::string *pstrErr = NULL)
{
	using namespace PbJson;
	PinballShape S = SIn;
	std::string strErrLocal, strName, strAuthor, strDesc, out;
	std::string &strErr = pstrErr ? *pstrErr : strErrLocal;
	char sz[512];
	int i;

	if (!CheckText (MIn.strName, PBJ_NAME_MAX, false, "name", &strName, &strErr) ||
		!CheckText (MIn.strAuthor, PBJ_NAME_MAX, false, "author", &strAuthor, &strErr) ||
		!CheckText (MIn.strDesc, PBJ_DESC_MAX, false, "description", &strDesc, &strErr)) {
		return false;
	}
	S.Clamp ();

	struct Esc {
		static std::string Q(const std::string &s) {
			std::string r = "\"";
			for (size_t k = 0; k < s.size (); k ++) {
				if (s[k] == '"' || s[k] == '\\') r += '\\';
				r += s[k];
			}
			return r + "\"";
		}
	};
	out += "{\n";
	out += std::string ("  \"format\": \"") + PBJ_FORMAT + "\",\n";
	out += "  \"version\": " + Num ((S.nRolls > 0 || S.nSlings > 0) ? 2 : 1) + ",\n";		/* ロールオーバー・スリングショットがある盤だけ版 2（無い盤の書き出しは今までと同じ） */
	out += std::string ("  \"shape\": \"") + PBJ_SHAPE_STANDARD + "\",\n";
	out += "  \"name\": " + Esc::Q (strName) + ",\n";
	out += "  \"author\": " + Esc::Q (strAuthor) + ",\n";
	out += "  \"description\": " + Esc::Q (strDesc) + ",\n";
	snprintf (sz, sizeof (sz), "  \"physics\": {\n    \"gravity\": %d,\n    \"eWall\": %d,\n    \"eArch\": %d,\n    \"eTarget\": %d,\n    \"eBumper\": %d,\n    \"eFlipper\": %d,\n    \"bumperKick\": %d,\n    \"flipPower\": %d,\n    \"launchPct\": %d,\n    \"vMax\": %d\n  },\n",
		S.nGravity, S.nEWall, S.nEArch, S.nETarget, S.nEBumper, S.nEFlipper, S.nBumperKick, S.nFlipPower, S.nLaunchPct, S.nVMax);
	out += sz;
	#define PBJ_OFF_STR(nBit)	((((nBit) >= 0) && ((S.dwOff >> (nBit)) & 1u)) ? ", \"off\": true" : "")
	out += "  \"bumpers\": [";
	for (i = 0; i < S.nBumpers; i ++) {
		int nSlot = PbBumperSlot (i);
		snprintf (sz, sizeof (sz), "%s\n    { \"x\": %d, \"y\": %d%s }", i ? "," : "", S.aBumperX[nSlot], S.aBumperY[nSlot], PBJ_OFF_STR (PbOffBumperBit (i)));
		out += sz;
	}
	out += (S.nBumpers ? "\n  ],\n" : "],\n");
	out += "  \"targets\": [";
	for (i = 0; i < S.nTargets; i ++) {
		snprintf (sz, sizeof (sz), "%s\n    { \"x1\": %d, \"x2\": %d, \"y\": %d%s }", i ? "," : "", S.aTargetX1[i], S.aTargetX2[i], S.aTargetY[i], PBJ_OFF_STR (PbOffTargetBit (i)));
		out += sz;
	}
	out += (S.nTargets ? "\n  ],\n" : "],\n");
	out += "  \"aims\": [";
	for (i = 0; i < PB_SHAPE_AIMS; i ++) {
		snprintf (sz, sizeof (sz), "%s\n    { \"x1\": %d, \"x2\": %d, \"y\": %d%s }", i ? "," : "", S.aAimX1[i], S.aAimX2[i], S.aAimY[i], PBJ_OFF_STR (PB_OFF_AIM0 + i));
		out += sz;
	}
	out += "\n  ],\n";
	out += "  \"ramps\": [";
	for (i = 0; i < PB_SHAPE_RAMPS; i ++) {
		snprintf (sz, sizeof (sz), "%s\n    { \"x1\": %d, \"x2\": %d, \"y\": %d, \"out\": { \"x\": %d, \"y\": %d }, \"v\": { \"x\": %d, \"y\": %d }%s }", i ? "," : "",
			S.aRampX1[i], S.aRampX2[i], S.aRampY[i], S.aRampOx[i], S.aRampOy[i], S.aRampVx[i], S.aRampVy[i], PBJ_OFF_STR (PB_OFF_RAMP0 + i));
		out += sz;
	}
	out += "\n  ]";
	if (S.nRolls > 0) {
		out += ",\n  \"rollovers\": [";
		for (i = 0; i < S.nRolls; i ++) {
			snprintf (sz, sizeof (sz), "%s\n    { \"x1\": %d, \"x2\": %d, \"y\": %d%s }", i ? "," : "", S.aRollX1[i], S.aRollX2[i], S.aRollY[i], PBJ_OFF_STR (PB_OFF_ROLL0 + i));
			out += sz;
		}
		out += "\n  ]";
	}
	if (S.nSlings > 0) {
		out += ",\n  \"slings\": [";
		for (i = 0; i < S.nSlings; i ++) {
			snprintf (sz, sizeof (sz), "%s\n    { \"x1\": %d, \"y1\": %d, \"x2\": %d, \"y2\": %d%s }", i ? "," : "", S.aSlingX1[i], S.aSlingY1[i], S.aSlingX2[i], S.aSlingY2[i], PBJ_OFF_STR (PB_OFF_SLING0 + i));
			out += sz;
		}
		out += "\n  ]";
	}
	out += "\n}\n";
	#undef PBJ_OFF_STR
	*pstrOut = out;
	return true;
}
