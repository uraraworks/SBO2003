/* ========================================================================= */
/* ファイル名：	ref_dump.cpp												 */
/* 概要：		ピンボール盤工房の wasm（web/pinball-lab/pinball_lab.cpp）の比較用の基準	 */
/*				C++ の common/Pinball.h・PinballBoardJson.h・PinballGap.h を直接呼んで、	 */
/*				wasm（pinball-lab-core.js 経由）と同じ条件の結果を文字列にして出す。		 */
/*				tools/pinball-lab/compare.js が両方の出力を比べる（tests/server/pinball_test.cpp と同じ条件）。	 */
/*   ビルド: g++ -std=c++14 -O1 -I. tools/pinball-lab/ref_dump.cpp -o <出力>  （リポジトリのルートで）	 */
/*   使い方: ref_dump json <flags> <盤.json>   読んで（成功は正規化した JSON と警告・失敗は理由）		 */
/*           ref_dump check <flags> <盤.json> 検査だけ（成功は警告・失敗は理由）				 */
/*           ref_dump gap <盤.json>           すき間の検査（CLAMP|GAP_WARN で読んだ盤）			 */
/*           ref_dump sim <盤.json|-> <入力列> 試し打ち（入力列は 1 ステップ 1 つの整数：1=左 2=右 4=↓。- は既定の盤）	 */
/* ========================================================================= */
#include "common/PinballBoardJson.h"
#include <stdio.h>
#include <string>
#include <vector>

static bool ReadFile(const char *pszPath, std::string *pstr)
{
	FILE *fp = fopen (pszPath, "rb");
	char sz[4096];
	size_t n;

	if (!fp) return false;
	pstr->clear ();
	while ((n = fread (sz, 1, sizeof (sz), fp)) > 0) pstr->append (sz, n);
	fclose (fp);
	return true;
}

static int Parse(const std::string &str, unsigned int nFlags, PinballShape *pS, PinballBoardMeta *pM, std::string *pOut)
{
	std::string strErr;
	std::vector<std::string> aWarn;
	size_t i;

	if (!PinballBoardFromJson (str.data (), str.size (), nFlags, pS, pM, &strErr, &aWarn)) {
		*pOut = strErr;
		return 0;
	}
	pOut->clear ();
	for (i = 0; i < aWarn.size (); i ++) {
		if (i > 0) *pOut += "\n";
		*pOut += aWarn[i];
	}
	return 1;
}

int main(int argc, char **argv)
{
	std::string strMode = (argc > 1) ? argv[1] : "";
	std::string strJson, strMsg;
	PinballShape S;
	PinballBoardMeta M;

	S.SetDefault ();
	if ((strMode == "json" || strMode == "check") && argc >= 4) {
		if (!ReadFile (argv[3], &strJson)) return 2;
		if (!Parse (strJson, (unsigned int)atoi (argv[2]), &S, &M, &strMsg)) {
			printf ("ERR\n%s\n", strMsg.c_str ());
			return 0;
		}
		printf ("OK\n%s\n", strMsg.c_str ());
		if (strMode == "json") {
			std::string strOut, strErr;
			if (!PinballBoardToJson (S, M, &strOut, &strErr)) {
				printf ("TOJSON-ERR\n%s\n", strErr.c_str ());
			} else {
				printf ("---\n%s\n", strOut.c_str ());
			}
		}
		return 0;
	}
	if (strMode == "gap" && argc >= 3) {
		PinballGapResult R;
		int i;

		if (!ReadFile (argv[2], &strJson)) return 2;
		if (!Parse (strJson, PBJ_CLAMP | PBJ_GAP_WARN, &S, &M, &strMsg)) {
			printf ("ERR\n%s\n", strMsg.c_str ());
			return 0;
		}
		S.Clamp ();
		PinballGapCheck (S, &R);
		printf ("%d:", R.nBad);
		for (i = 0; i < PB_SHAPE_BUMPERS_MAX; i ++) printf ("%d", R.abBumper[PbBumperSlot (i)] ? 1 : 0);
		for (i = 0; i < PB_SHAPE_TARGETS_MAX; i ++) printf ("%d", R.abTarget[i] ? 1 : 0);
		for (i = 0; i < PB_SHAPE_AIMS; i ++) printf ("%d", R.abAim[i] ? 1 : 0);
		for (i = 0; i < PB_SHAPE_RAMPS; i ++) printf ("%d", R.abRampOut[i] ? 1 : 0);
		for (i = 0; i < PB_SHAPE_SLINGS; i ++) printf ("%d", R.abSling[i] ? 1 : 0);
		printf ("\n");
		return 0;
	}
	if (strMode == "sim" && argc >= 4) {
		PinballGame g;
		std::vector<int> aIn;
		FILE *fp;
		int n, nPrevDown = 0, nCharge = 0, nDrains = 0, nSaves = 0, nEvAcc = 0, nBonusNo = 0, i;
		unsigned int dwFlashAcc = 0, dwFlash2Acc = 0;

		if (strcmp (argv[2], "-") == 0) {
			S.SetLabSample ();		/* pbl_default と同じ（ロールオーバー・スリングつきのサンプルの盤） */
		} else {
			if (!ReadFile (argv[2], &strJson)) return 2;
			if (!Parse (strJson, PBJ_CLAMP | PBJ_GAP_WARN, &S, &M, &strMsg)) {
				printf ("ERR\n%s\n", strMsg.c_str ());
				return 0;
			}
		}
		fp = fopen (argv[3], "rb");
		if (!fp) return 2;
		while (fscanf (fp, "%d", &n) == 1) aIn.push_back (n);
		fclose (fp);
		S.Clamp ();
		S.NormalizeUnused ();
		g.Start (NULL, &S);
		for (i = 0; i < (int)aIn.size (); i ++) {
			int nInput = aIn[i], bDown = (nInput & 4) ? 1 : 0, nEv;

			g.SetFlipper (0, (nInput & 1) != 0);
			g.SetFlipper (1, (nInput & 2) != 0);
			if (g.nPhase == PB_PHASE_READY) {
				if (bDown) {
					nCharge ++;
				} else if (nPrevDown) {
					g.Launch (nCharge * 1000 / PB_STEP_HZ);
					nCharge = 0;
				}
			} else {
				nCharge = 0;
			}
			nPrevDown = bDown;
			nEv = g.Step ();
			dwFlashAcc |= g.nFlash; g.nFlash = 0;
			dwFlash2Acc |= g.nFlash2; g.nFlash2 = 0;
			nEvAcc |= nEv;
			if (nEv & PB_EV_DRAIN) nDrains ++;
			if (nEv & PB_EV_SAVE) nSaves ++;
			if (nEv & PB_EV_BALLBONUS) nBonusNo ++;
			if ((i % 10) == 9 || i == (int)aIn.size () - 1) {
				printf ("%d phase=%d x=%d y=%d vx=%d vy=%d angL=%d angR=%d mask=%u flash=%u ev=%d score=%u left=%d combo=%d ramp=%d drains=%d saves=%d comboPct=%d hits=%d bonus=%d bonusNo=%d flash2=%u roll=%u lvl=%d skill=%d skillOk=%d\n",
					(int)g.dwStep, g.nPhase, g.nX, g.nY, g.nVx, g.nVy, g.nAngL, g.nAngR, g.nTargetMask, dwFlashAcc, nEvAcc, g.dwScore, g.nBallsLeft, g.nCombo, g.nRamp, nDrains, nSaves,
					PbComboMulPct (g.nCombo), g.nBallHits, g.nLastBonus, nBonusNo,
					dwFlash2Acc, g.nRollMask, g.nRollLevel,
					(g.nPhase == PB_PHASE_PLAY) ? (g.bSkillOk ? g.nSkillLane : -1) : (g.nPhase == PB_PHASE_READY) ? g.SkillLaneNext () : -1,
					(g.nPhase == PB_PHASE_PLAY) ? g.bSkillOk : (g.nPhase == PB_PHASE_READY && g.SkillLaneNext () >= 0 && !g.bSkillGot) ? 1 : 0);
				dwFlashAcc = 0; dwFlash2Acc = 0; nEvAcc = 0;
			}
		}
		return 0;
	}
	fprintf (stderr, "使い方は先頭のコメントを見てください\n");
	return 1;
}
