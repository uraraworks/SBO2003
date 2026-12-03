/* ========================================================================= */
/* ファイル名：	SboSvrSoccerScript.h										 */
/* 概要：		サッカーの指示書スクリプト（作戦表を日本語に近い簡易テキストで書く方法）の語彙表と変換 */
/* 作成日：		2026/12/01													 */
/* ========================================================================= */
/*
 * 仕様は docs/soccer-script.md。汎用の字句・構文は SboSvrScript.h（サッカーを知らない）、ここは「語彙表」＝条件名・行動名・パラメータ名の
 * 日本語 ↔ 内部名（SCOND_*・SACT_*・params の末尾 X/Y/GX/GY/Face/Dir/Ahead/Off/Max/Slack/Order）の対応と、作戦表への変換・書き出し。
 * 語彙表は SboSvrSoccerScript.cpp の先頭の表（s_aCond・s_aAct・s_aParamItem・s_aDirWord）1 か所に集約している。
 * 傭兵・ミニゲーム CPU・敵 NPC など別の用途に使う時は、この表と変換だけを差し替える（汎用層はそのまま）。
 *
 *   ・SoccerScriptParse：スクリプト → 作戦表（JSON の形の JVal。id・name・desc・roles・params・rules）。だめなら行番号つきのエラー。
 *     できた JVal は、このあと必ず既存の作戦表の検証（SboSvrSoccerConfig.cpp の ReadTactic）に通す（SoccerScriptToTacticJson・SoccerSheetFromScript）。
 *   ・SoccerScriptWrite：作戦表（SOCCERTACTIC）→ スクリプト。書き出したものを読み直すと同じ作戦表になる（往復で一致する）。
 */

#pragma once

#include <string>
#include <vector>
#include <map>
#include "DungeonGen/MiniJson.h"
#include "SboSvrScript.h"
#include "SboSvrSoccerTactic.h"

/* スクリプトの行と、作戦表の部品の対応（検証で見つかった問題を、元の行に結び付けるため） */
struct SoccerScriptRuleSrc {
	int					nLine;												/* ルールの行 */
	int					nCondLine;											/* 「もし」の行（無ければルールの行） */
	std::vector<int>	aActLine;											/* 役割ごとの行動の行（do の並び） */
	SoccerScriptRuleSrc() : nLine (0), nCondLine (0) {}
};
struct SoccerScriptMap {
	int								nNameLine, nDescLine, nRolesLine, nIdLine;	/* 0 ＝書かれていない */
	std::map<std::string, int>		mapParamLine;						/* params の名前 → 行 */
	std::vector<SoccerScriptRuleSrc> aRule;
	std::string						strName, strDesc;					/* スクリプトの「作戦」「説明」の行（無ければ空） */
	bool							bName, bDesc;
	SoccerScriptMap() : nNameLine (0), nDescLine (0), nRolesLine (0), nIdLine (0), bName (false), bDesc (false) {}
};

extern bool SoccerScriptParse(const std::string &strScript, DungeonGen::JVal &Tactic, SoccerScriptMap &Map, SboScript::Error &Err);	/* スクリプト → 作戦表（JVal） */
extern std::string SoccerScriptWrite(const SOCCERTACTIC &T, bool bMeta);	/* 作戦表 → スクリプト。bMeta＝false なら「作戦」「説明」「番号」の行を書かない（名前・説明を別の欄で持つ画面用） */

/* 語彙表の中身（テスト・文書との突き合わせ用） */
extern void SoccerScriptVocab(std::vector<std::string> &aCond, std::vector<std::string> &aAct, std::vector<std::string> &aParamItem, std::vector<std::string> &aDirWord);
