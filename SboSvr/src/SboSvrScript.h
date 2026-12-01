/* ========================================================================= */
/* ファイル名：	SboSvrScript.h												 */
/* 概要：		指示書スクリプトの汎用層（字句・字下げのブロック・「もし 条件 なら」の分解・書式の当てはめ・行番号つきエラー） */
/* 作成日：		2026/12/01													 */
/* ========================================================================= */
/*
 * 「スクリプト」は、人間・外の AI が書きやすい日本語に近い簡易テキストで、作戦表（条件→行動のルール表）と同じ能力を書く方法。
 * 任意のプログラムは実行しない（書いたテキストを、決まった語彙表で作戦表のデータに直すだけ。結果は決定的）。
 *
 * 層の分け方（サッカー以外の傭兵・ミニゲーム CPU・敵 NPC にも流用できるようにするため）：
 *   ①汎用層（このファイル）：サッカーを知らない。次だけを受け持つ。
 *      ・字句：1 行ずつ「単語」に分ける（空白区切り。"…" と 「…」 で囲めば空白・# を含められる。# ＃ // 以降は行末までコメント）。桁（何文字目）を覚える
 *      ・字下げ：字下げが深い行は直前の浅い行の子になる（ブロック）
 *      ・「もし 条件 かつ 条件 なら …」の分解（SplitIf）
 *      ・書式（"残り {N}秒以下" のような、語の並びの雛形）への当てはめ（MatchSpec）
 *      ・エラー（何行目・何文字目・理由・直し方のヒント）と、書き出す時の語の引用（QuoteWord・QuoteText）
 *   ②語彙表（SboSvrSoccerScript.cpp）：条件名・行動名・パラメータ名の日本語 ↔ 内部名の対応。ここだけ差し替えれば別の用途に使える。
 *
 * 書式の雛形（MatchSpec）：空白で区切った語の並び。
 *   ・ふつうの語（「ボールが自陣」）…その語そのまま
 *   ・{N}…数。「{N}秒以下」のように前後に文字を付けられる（「60秒以下」の 60 を取る。全角数字・マイナス可）
 *   ・{P}・{R} など {大文字 1 字}（N 以外）…任意の 1 語（名前）を取る
 */

#pragma once

#include <string>
#include <vector>
#include <utility>

#define SBOSCRIPT_MAX_BYTES		(24 * 1024)				/* スクリプト全体の大きさの上限（バイト） */
#define SBOSCRIPT_MAX_LINES		(1000)					/* 行数の上限 */

namespace SboScript {

struct Word {
	std::string	strText;								/* 単語（引用符は外した中身） */
	int			nCol;									/* 始まりの桁（1 から。全角も 1 文字） */
	int			nEndCol;								/* 終わりの次の桁 */
	bool		bQuoted;								/* "…"・「…」で囲まれていた（語の決まり文句としては扱わない） */
	Word() : nCol (1), nEndCol (1), bQuoted (false) {}
};

struct Line {
	int					nLine;							/* 行番号（1 から。空行・コメントだけの行も数える） */
	int					nIndent;						/* 字下げの幅 */
	std::vector<Word>	aWord;
	int					nParent;						/* 親の行（aLine の添え字。無ければ -1） */
	Line() : nLine (0), nIndent (0), nParent (-1) {}
};

struct Error {
	int			nLine;									/* 0 ＝行を特定できない（全体の問題） */
	int			nCol;									/* 0 ＝桁を特定できない */
	std::string	strReason;								/* 理由 */
	std::string	strHint;								/* 直し方のヒント（空でもよい） */
	Error() : nLine (0), nCol (0) {}
};

struct Match {											/* MatchSpec の結果 */
	std::vector<int>			aNum;					/* {N} の数（雛形に出てくる順） */
	std::vector<int>			aNumWord;				/* その数を取った語の添え字（nFrom からの相対） */
	std::vector<std::string>	aStr;					/* {P} など名前の語（出てくる順） */
	std::vector<int>			aStrWord;
};

extern bool Tokenize(const std::string &strText, std::vector<Line> &aLine, Error &Err);	/* 字句に分ける（空行・コメントだけの行は捨てる）。だめなら false */
extern void BuildBlocks(std::vector<Line> &aLine);												/* 字下げから nParent を決める */
extern std::string FormatError(const Error &Err);												/* 「3行目 5文字目：理由（ヒント）」 */
extern void SetError(Error &Err, int nLine, int nCol, const std::string &strReason, const std::string &strHint);

extern bool IsReservedWord(const std::string &strText);										/* 構文の決まり文句（もし・なら・かつ・は・でない・いつでも）か */
extern std::string QuoteWord(const std::string &strText);										/* 1 語としてそのまま書ける形（必要なら "…" で囲む） */
extern std::string QuoteText(const std::string &strText);										/* 行の残り（名前・説明）として書ける形（必要なら "…" で囲む） */
extern std::string RestText(const Line &L, size_t nFrom);										/* 語 nFrom 以降を空白 1 つでつないだ文字列（引用符つきの語はそのまま） */
extern bool ParseInt(const std::string &strText, int &n);										/* 整数（全角数字・マイナスも可。9 桁まで） */
extern int  CharCount(const std::string &strText);												/* 文字数（UTF-8 のコードポイント） */

/* 「もし 条件 かつ 条件 なら …」。L の語 nFrom（もし の次）から。aPhrase＝条件ごとの語の範囲 [開始, 終了)、nAfter＝なら の次の語の添え字 */
extern bool SplitIf(const Line &L, size_t nFrom, const char *pszThen, const char *pszAnd, std::vector<std::pair<size_t, size_t> > &aPhrase, size_t &nAfter, Error &Err);

/* 語 aWord[nFrom, nTo) が雛形 pszSpec に当てはまるか。当てはまらなければ false で、合った語の数を nScore に、理由を Err に入れる */
extern bool MatchSpec(const std::vector<Word> &aWord, size_t nFrom, size_t nTo, const char *pszSpec, Match &M, int &nScore, Error &Err);
extern std::string SpecText(const char *pszSpec);												/* 案内用の見せ方（{N}→○、{P}→持ち場名 など） */
extern std::string SpecHead(const char *pszSpec);												/* 雛形の最初の語 */

} /* namespace SboScript */
