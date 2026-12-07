/* Copyright(C)URARA-works 2003-2026 */
/* ========================================================================= */
/* ファイル名：	SboCliScene.cpp												 */
/* 内容：		寸劇（その人の画面の中だけで役者が動く演出）				 */
/* 備考：		NPC の本当の位置はサーバーに 1 つしか無く、イベントで NPC を歩かせると	 */
/*				同じ NPC が見えている全員の画面で動いてしまう。寸劇は、サーバーから	 */
/*				届いた手順（CMD_SCENE。本人にだけ届く）を、この画面の中だけで動かす。	 */
/*				・役者は CHARINFO を 1 つずつ持つクライアントだけのキャラ（サーバーの		 */
/*				  CHARINFO とは別。g_aCharInfo には入れず、描く間だけ SceneDrawBegin で	 */
/*				  足して、SceneDrawEnd で外す。こうすると名前・吹き出し・影も普通の NPC と	 */
/*				  同じ描画で出る）												 */
/*				・手順は順番に実行する。歩く手順は歩き終わるまで次へ進まない（noWait=1 を	 */
/*				  除く）。同じ役者の次の手順は、その役者が歩き終わるまで待つ			 */
/*				・歩きは 1 マス 280ms（普通の歩きと同じ。32 ドット）で、縦→横の単純な経路。	 */
/*				  当たり判定は見ない												 */
/*				・appear で出た役者と同じ NPC（サーバーが dwHideTblID で教える）は、	 */
/*				  寸劇が終わるまで描かない（役者と本物が重ならない）。終わったら、		 */
/*				  今 g_aCharInfo にある本物の状態どおりに見える（サーバーが送ってきた最新の状態）*/
/*				・再生中はプレイヤーの移動・コマンドを止める。Esc・決定で飛ばせる		 */
/*				  （役者は寸劇の終わりで全部消えるので、飛ばしたら最後の状態＝終了）	 */
/*				・マップが変わった・切断した・本人が倒れた時は捨てる				 */
/*				・effect の手順は、マスごとに体の無いキャラ（エフェクトだけ）を作り、	 */
/*				  描く間だけ g_aCharInfo へ足す（g_aCharPos には入れないので体・名前は	 */
/*				  描かれず、DrawChar2 がエフェクトだけを描く）						 */
/* ========================================================================= */

#include "stdafx.h"
#include "Glbldata.h"
#include "SboCliScene.h"
#include "SboCliRecvCmd.h"
#include <vector>

#define SCENE_TILE_MS		280												/* 1 マス歩く時間(ms)。普通の歩き（32 ドット × 8.75ms）と同じ */
#define SCENE_ID_BASE		0xFFFF0000										/* 役者の pID・テーブル ID の先頭（本物のキャラの番号とは重ならない） */
#define SCENE_PATH_MAX		512												/* 1 回の歩きで進むマスの上限 */
#define SCENE_SKIP_GUARD	500												/* 始まってからこの間は、キーで飛ばさない（台詞を閉じた決定キーで飛んでしまわないように。ms） */
#define SCENE_ANIME_MS		300												/* 絵のコマを切り替える間隔（普通のキャラと同じ。ms） */
#define SCENE_EFC_MAX		64												/* 同時に出せるエフェクトのマスの数（7×7 が 1 つ＋α） */
#define SCENE_EFC_ID_BASE	(SCENE_ID_BASE + 0x100)							/* エフェクトのマスのテーブル ID の先頭 */

/* 役者の作業用 */
typedef struct _SCENEACTORWORK {
	SCENEACTORSEND		Src;												/* サーバーが決めた見た目・名前・隠す NPC */
	PCHARINFO			pChar;												/* 出ている間だけ（NULL=出ていない） */
	BOOL				bHide;												/* 本物の NPC を隠し始めた（appear で出た後は、寸劇が終わるまで隠す） */
	BOOL				bWalking;											/* 歩いている */
	std::vector<unsigned short>	aPathX;										/* 歩く経路（1 マスごとの行き先） */
	std::vector<unsigned short>	aPathY;
	int					nPathIdx;											/* 今歩いているマスの番号 */
	DWORD				dwTileStart;										/* 今のマスへ歩き始めた時刻 */
} SCENEACTORWORK;

static BOOL				s_bPlay = FALSE;									/* 再生中 */
static DWORD			s_dwMapID = 0;										/* 寸劇を流しているマップ */
static DWORD			s_dwStartTime = 0;									/* 始まった時刻 */
static int				s_nActor = 0;
static int				s_nStep = 0;
static SCENEACTORWORK	s_aWork[MAX_SCENEACTOR];
static SCENESTEP		s_aStep[MAX_SCENESTEP];
static int				s_nPc = 0;											/* 次に実行する手順 */
static BOOL				s_bWaiting = FALSE;									/* wait の手順の途中 */
static DWORD			s_dwWaitStart = 0;
static int				s_nBlock = -1;										/* この役者が歩き終わるまで次へ進まない（-1=無し） */
static DWORD			s_dwLastAnime = 0;
static int				s_nDrawBase = -1;									/* SceneDrawBegin で役者を足す前の g_aCharInfo の数（-1=足していない） */
static BYTE				s_byEatUp = 0;										/* 飛ばしたキーを離した時の通知は、ゲーム本体へ渡さない */

/* エフェクトのマス（effect の手順で出す。体の無いキャラ） */
typedef struct _SCENEEFCWORK {
	PCHARINFO			pChar;												/* 出ている間だけ（NULL=空き） */
	DWORD				dwEnd;												/* くり返しをやめる時刻（dwRepeat=FALSE なら使わない） */
	BOOL				bRepeat;											/* 最後のコマの後、dwEnd まで頭からくり返す */
	int					nStep;												/* 出した手順の番号（待つ手順の判定に使う） */
} SCENEEFCWORK;
static SCENEEFCWORK		s_aEfc[SCENE_EFC_MAX];
static int				s_nEfcBlock = -1;									/* この手順のエフェクトが消えるまで次へ進まない（-1=無し） */

/* 役者が本物のキャラの一覧に入っていない間だけ使う、安全なキャラ番号か */
static BOOL IsMyCharOK(void)
{
	return ((g_nMyCharID >= 0) && (g_nMyCharID < g_aCharInfo.GetSize ()));
}

/* 役者を消す */
static void ActorDelete(SCENEACTORWORK *pWork)
{
	if (pWork->pChar) {
		SAFE_DELETE_ARRAY (pWork->pChar->pszSpeech);
		SAFE_DELETE (pWork->pChar);
	}
	pWork->pChar = NULL;
	pWork->bWalking = FALSE;
	pWork->aPathX.clear ();
	pWork->aPathY.clear ();
}

/* 役者を (x,y) に向き byDir で出す（出ていれば置き直す） */
static void ActorAppear(int nNo, int x, int y, BYTE byDir)
{
	SCENEACTORWORK *pWork = &s_aWork[nNo];
	PCHARINFO pChar = pWork->pChar;

	if (pChar == NULL) {
		pChar = new CHARINFO;
		ZeroMemory ((PBYTE)pChar, sizeof (CHARINFO));
		pChar->dwTargetTblID3 = (DWORD)-1;
		pChar->dwTailTblID = (DWORD)-1;
		pChar->dwTailBackTblID = (DWORD)-1;
		pChar->dwXBack = (DWORD)-1;
		pChar->dwYBack = (DWORD)-1;
		pChar->pID = SCENE_ID_BASE + nNo;
		pChar->dwTblID = SCENE_ID_BASE + nNo;
		pChar->byNpcType = NPCTYPE_NOMOVE;
		pChar->byGameState = GAMESTATE_MOVE;
		pChar->wGrpMain = pWork->Src.wGrpMain;
		pChar->wGrpID = pWork->Src.wGrpID;
		pChar->wGrpSub = pWork->Src.wGrpSub;
		pChar->clName = pWork->Src.clName;
		pChar->dwMapID = s_dwMapID;
		pChar->wMaxHP = pChar->wHP = 1;
		CopyMemory (pChar->szName, pWork->Src.szName, sizeof (pChar->szName) - 1);
		pChar->dwLastAnime = timeGetTime ();
		pWork->pChar = pChar;
	}
	pWork->bWalking = FALSE;
	pWork->aPathX.clear ();
	pWork->aPathY.clear ();
	RenewCharBridgeLayer (pChar, x, y);
	pChar->dwX = (DWORD)x;
	pChar->dwY = (DWORD)y;
	pChar->byDirection = byDir;
	pChar->byDotMove = 0;
	pWork->bHide = TRUE;
	g_bDraw = TRUE;
}

/* 経路の nIdx 番目のマスへ歩き始める（向きは進む向き） */
static void ActorStepTile(SCENEACTORWORK *pWork, int nIdx)
{
	PCHARINFO pChar = pWork->pChar;
	int x = pWork->aPathX[nIdx], y = pWork->aPathY[nIdx];
	int dx = x - (int)pChar->dwX, dy = y - (int)pChar->dwY;

	if (dy < 0) {
		pChar->byDirection = 0;
	} else if (dy > 0) {
		pChar->byDirection = 1;
	} else if (dx < 0) {
		pChar->byDirection = 2;
	} else if (dx > 0) {
		pChar->byDirection = 3;
	}
	RenewCharBridgeLayer (pChar, x, y);
	pChar->dwX = (DWORD)x;
	pChar->dwY = (DWORD)y;
	pChar->byDotMove = 32;
	pWork->nPathIdx = nIdx;
	g_bDraw = TRUE;
}

/* (x,y) まで縦→横の単純な経路で歩き始める（当たり判定は見ない） */
static void ActorWalk(int nNo, int x, int y, DWORD dwNow)
{
	SCENEACTORWORK *pWork = &s_aWork[nNo];
	PCHARINFO pChar = pWork->pChar;
	int cx, cy;

	if (pChar == NULL) {
		return;
	}
	cx = (int)pChar->dwX;
	cy = (int)pChar->dwY;
	pWork->aPathX.clear ();
	pWork->aPathY.clear ();
	while ((cy != y) && ((int)pWork->aPathX.size () < SCENE_PATH_MAX)) {
		cy += (cy < y) ? 1 : -1;
		pWork->aPathX.push_back ((unsigned short)cx);
		pWork->aPathY.push_back ((unsigned short)cy);
	}
	while ((cx != x) && ((int)pWork->aPathX.size () < SCENE_PATH_MAX)) {
		cx += (cx < x) ? 1 : -1;
		pWork->aPathX.push_back ((unsigned short)cx);
		pWork->aPathY.push_back ((unsigned short)cy);
	}
	if (pWork->aPathX.empty ()) {
		return;
	}
	pWork->bWalking = TRUE;
	pWork->dwTileStart = dwNow;
	ActorStepTile (pWork, 0);
}

/* 歩きを進める（マスの区切りは歩き始めの時刻に 280ms ずつ足して数えるので、フレームの間隔で遅れない） */
static void ActorWalkProc(SCENEACTORWORK *pWork, DWORD dwNow)
{
	PCHARINFO pChar = pWork->pChar;

	while (pWork->bWalking && pChar) {
		int nElapsed = (int)(dwNow - pWork->dwTileStart);

		if (nElapsed < 0) {
			nElapsed = 0;
		}
		if (nElapsed >= SCENE_TILE_MS) {
			if (pWork->nPathIdx + 1 < (int)pWork->aPathX.size ()) {
				pWork->dwTileStart += SCENE_TILE_MS;
				ActorStepTile (pWork, pWork->nPathIdx + 1);
				continue;
			}
			pChar->byDotMove = 0;
			pWork->bWalking = FALSE;
			g_bDraw = TRUE;
			break;
		}
		BYTE byDot = (BYTE)max (32 - nElapsed * 4 / 35, 0);
		if (pChar->byDotMove != byDot) {
			pChar->byDotMove = byDot;
			g_bDraw = TRUE;
		}
		break;
	}
}

/* 吹き出しのコマを進める（普通のキャラの TimerProcCharComEfc と同じ。待ち時間は ×100ms） */
static void ActorBalloonProc(PCHARINFO pChar, DWORD dwNow)
{
	PCOMEFCINFO pComEfc;

	if ((pChar->byComEfc == 0) || (pChar->byComEfc > MAX_COMEFC) || (g_pComEfcInfo == NULL)) {
		return;
	}
	pComEfc = &g_pComEfcInfo[pChar->byComEfc - 1];
	if ((pComEfc->pAnime == NULL) || (pComEfc->byAnimeCount == 0) || (pChar->byComEfcAnime >= pComEfc->byAnimeCount)) {
		pChar->byComEfc = 0;
		pChar->byComEfcAnime = 0;
		pChar->dwTimeComEfc = 0;
		return;
	}
	if (dwNow - pChar->dwTimeComEfc < (DWORD)(pComEfc->pAnime[pChar->byComEfcAnime].byWait * 100)) {
		return;
	}
	pChar->byComEfcAnime ++;
	if (pChar->byComEfcAnime >= pComEfc->byAnimeCount) {
		pChar->byComEfc = 0;
		pChar->byComEfcAnime = 0;
		pChar->dwTimeComEfc = 0;
	} else {
		pChar->dwTimeComEfc = dwNow;
	}
	g_bDraw = TRUE;
}

/* エフェクトのマスを消す */
static void EfcDelete(SCENEEFCWORK *pWork)
{
	if (pWork->pChar) {
		SAFE_DELETE (pWork->pChar);
	}
	pWork->pChar = NULL;
	pWork->bRepeat = FALSE;
	pWork->nStep = -1;
}

/* エフェクトの効果音（エフェクト情報に音があれば鳴らす。受信のエフェクト変更と同じ） */
static void EfcPlaySound(BYTE byEfect)
{
	PEFCINFO pEfc = g_EfcInfo.GetPtr (byEfect - 1);
	BYTE byNo = 0;
	int i;

	if ((pEfc == NULL) || (pEfc->bySound == 0) || !g_bComEfcONOFF) {
		return;
	}
	for (i = 0; ; i ++) {
		if (adwSoundNoTbl[i] == -1) {
			break;
		}
		if (pEfc->bySound == adwSoundNoTbl[i]) {
			byNo = i;
			break;
		}
	}
	DXAudio.PlaySecoundary (&aSoundTbl[adwSoundNoTbl[byNo]]);
}

/* effect の手順：(wX,wY) を中心に広さ byDir の各マスへエフェクトを出す */
static void EfcStart(int nStep, const SCENESTEP *pStep, DWORD dwNow)
{
	BYTE byEfect = (BYTE)pStep->wBalloon;
	int nRange = min ((int)pStep->byDir, (int)SCENE_EFFECT_RANGE_MAX);
	int x, y, i;

	if ((byEfect == 0) || (g_EfcInfo.GetPtr (byEfect - 1) == NULL) || (g_EfcInfo.GetCountAnime (byEfect - 1) <= 0)) {
		return;
	}
	for (y = (int)pStep->wY - nRange; y <= (int)pStep->wY + nRange; y ++) {
		for (x = (int)pStep->wX - nRange; x <= (int)pStep->wX + nRange; x ++) {
			PCHARINFO pChar;

			if ((x < 0) || (y < 0)) {
				continue;
			}
			for (i = 0; i < SCENE_EFC_MAX; i ++) {
				if (s_aEfc[i].pChar == NULL) {
					break;
				}
			}
			if (i >= SCENE_EFC_MAX) {
				return;		/* いっぱいなら残りは出さない */
			}
			pChar = new CHARINFO;
			ZeroMemory ((PBYTE)pChar, sizeof (CHARINFO));
			pChar->dwTargetTblID3 = (DWORD)-1;
			pChar->dwTailTblID = (DWORD)-1;
			pChar->dwTailBackTblID = (DWORD)-1;
			pChar->dwXBack = (DWORD)-1;
			pChar->dwYBack = (DWORD)-1;
			pChar->pID = SCENE_EFC_ID_BASE + i;
			pChar->dwTblID = SCENE_EFC_ID_BASE + i;
			pChar->byNpcType = NPCTYPE_NOMOVE;
			pChar->byGameState = GAMESTATE_MOVE;
			pChar->dwMapID = s_dwMapID;
			pChar->wMaxHP = pChar->wHP = 1;
			pChar->dwX = (DWORD)x;
			pChar->dwY = (DWORD)y;
			pChar->byEfect = byEfect;
			pChar->byEfcAnime = 0;
			pChar->dwTimeEfc = dwNow;
			s_aEfc[i].pChar = pChar;
			s_aEfc[i].bRepeat = (pStep->wWait > 0);
			s_aEfc[i].dwEnd = dwNow + min ((DWORD)pStep->wWait, (DWORD)SCENE_WAIT_MAX);
			s_aEfc[i].nStep = nStep;
		}
	}
	EfcPlaySound (byEfect);
	g_bDraw = TRUE;
}

/* エフェクトのコマを進める（TimerProcCharEfect と同じ。待ち時間は ×10ms）。終わったマスは消す */
static void EfcProc(DWORD dwNow)
{
	int i;

	for (i = 0; i < SCENE_EFC_MAX; i ++) {
		SCENEEFCWORK *pWork = &s_aEfc[i];
		PCHARINFO pChar = pWork->pChar;
		PEFCANIMEINFO pAnime;
		BYTE byID;

		if (pChar == NULL) {
			continue;
		}
		byID = pChar->byEfect - 1;
		pAnime = g_EfcInfo.GetPtrAnime (byID, pChar->byEfcAnime);
		if (pAnime == NULL) {
			EfcDelete (pWork);
			g_bDraw = TRUE;
			continue;
		}
		if (dwNow - pChar->dwTimeEfc < (DWORD)(pAnime->byWait * 10)) {
			continue;
		}
		pChar->byEfcAnime ++;
		pChar->dwTimeEfc = dwNow;
		if (pChar->byEfcAnime >= g_EfcInfo.GetCountAnime (byID)) {
			if (pWork->bRepeat && ((int)(pWork->dwEnd - dwNow) > 0)) {
				pChar->byEfcAnime = 0;
			} else {
				EfcDelete (pWork);
			}
		}
		g_bDraw = TRUE;
	}
}

/* その手順で出したエフェクトがまだ残っているか */
static BOOL EfcIsAlive(int nStep)
{
	int i;

	for (i = 0; i < SCENE_EFC_MAX; i ++) {
		if (s_aEfc[i].pChar && (s_aEfc[i].nStep == nStep)) {
			return TRUE;
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：SceneEnd															 */
/* 内容：寸劇を終える（役者を全部消す。隠していた本物の NPC は SceneIsHidden が FALSE に		 */
/*       なるので、今 g_aCharInfo にある状態（サーバーが送ってきた最新）のまま見える）		 */
/* ========================================================================= */
void SceneEnd(void)
{
	int i;

	SceneDrawEnd ();		/* 描画の途中で呼ばれても、足した役者は先に外す */
	for (i = 0; i < MAX_SCENEACTOR; i ++) {
		ActorDelete (&s_aWork[i]);
		s_aWork[i].bHide = FALSE;
		s_aWork[i].Src.dwHideTblID = 0xFFFFFFFF;
	}
	for (i = 0; i < SCENE_EFC_MAX; i ++) {
		EfcDelete (&s_aEfc[i]);
	}
	s_nEfcBlock = -1;
	if (s_bPlay) {
		g_bDraw = TRUE;
	}
	s_bPlay = FALSE;
	s_nActor = s_nStep = s_nPc = 0;
	s_bWaiting = FALSE;
	s_nBlock = -1;
}

BOOL SceneIsPlaying(void)
{
	return s_bPlay;
}

/* ========================================================================= */
/* 関数名：SceneStart														 */
/* 内容：寸劇を始める（CMD_SCENE。サーバーの値を信用せず、大きさ・範囲を確かめる）		 */
/* ========================================================================= */
void SceneStart(PBYTE pData, DWORD dwDataSize)
{
	PCMDPARA_SCENE pPara = (PCMDPARA_SCENE)pData;
	const SCENEACTORSEND *paActor;
	const SCENESTEP *paStep;
	int i, nActor, nStep;

	if ((g_byGameState < GAMESTATE_MOVE) || !IsMyCharOK ()) {
		return;
	}
	if (dwDataSize < sizeof (CMDPARA_SCENE)) {
		return;
	}
	nActor = pPara->byActorCount;
	nStep = pPara->byStepCount;
	if ((nActor > MAX_SCENEACTOR) || (nStep > MAX_SCENESTEP) || (nStep == 0)) {
		return;
	}
	if (dwDataSize < sizeof (CMDPARA_SCENE) + nActor * sizeof (SCENEACTORSEND) + nStep * sizeof (SCENESTEP)) {
		return;
	}
	/* 今いるマップ用の寸劇だけ（マップを移った後に届いたものは捨てる） */
	if (pPara->dwMapID != g_aCharInfo[g_nMyCharID]->dwMapID) {
		return;
	}
	paActor = (const SCENEACTORSEND *)(pData + sizeof (CMDPARA_SCENE));
	paStep = (const SCENESTEP *)(pData + sizeof (CMDPARA_SCENE) + nActor * sizeof (SCENEACTORSEND));

	SceneEnd ();		/* 再生中なら前の寸劇は打ち切る */
	for (i = 0; i < MAX_SCENEACTOR; i ++) {
		ZeroMemory (&s_aWork[i].Src, sizeof (s_aWork[i].Src));
		s_aWork[i].Src.dwHideTblID = 0xFFFFFFFF;
		s_aWork[i].pChar = NULL;
		s_aWork[i].bHide = FALSE;
		s_aWork[i].bWalking = FALSE;
	}
	for (i = 0; i < nActor; i ++) {
		s_aWork[i].Src = paActor[i];
		s_aWork[i].Src.szName[sizeof (s_aWork[i].Src.szName) - 1] = 0;
	}
	CopyMemory (s_aStep, paStep, nStep * sizeof (SCENESTEP));
	s_nActor = nActor;
	s_nStep = nStep;
	s_nPc = 0;
	s_bWaiting = FALSE;
	s_nBlock = -1;
	s_nEfcBlock = -1;
	s_dwMapID = pPara->dwMapID;
	s_dwStartTime = timeGetTime ();
	s_dwLastAnime = s_dwStartTime;
	s_bPlay = TRUE;
	g_bDraw = TRUE;
}

/* ========================================================================= */
/* 関数名：ActorStep														 */
/* 内容：役者 1 人への手順 1 つを実行する（待つ手順は呼び出し側で扱う）		 */
/* ========================================================================= */
static void ActorStep(int nActor, const SCENESTEP *pStep, DWORD dwNow)
{
	switch (pStep->byOp) {
	case SCENEOP_APPEAR:
		if (!(s_aWork[nActor].Src.byFlag & SCENEACTOR_NOLOOK)) {
			ActorAppear (nActor, pStep->wX, pStep->wY, (BYTE)(pStep->byDir & 3));
		}
		break;
	case SCENEOP_WALK:
		ActorWalk (nActor, pStep->wX, pStep->wY, dwNow);
		if (!pStep->byNoWait && s_aWork[nActor].bWalking) {
			s_nBlock = nActor;
		}
		break;
	case SCENEOP_FACE:
		if (s_aWork[nActor].pChar) {
			s_aWork[nActor].pChar->byDirection = (BYTE)(pStep->byDir & 3);
			g_bDraw = TRUE;
		}
		break;
	case SCENEOP_BALLOON:
		if (s_aWork[nActor].pChar && (pStep->wBalloon >= 1) && (pStep->wBalloon <= MAX_COMEFC) && g_pComEfcInfo &&
			g_pComEfcInfo[pStep->wBalloon - 1].pAnime && g_pComEfcInfo[pStep->wBalloon - 1].byAnimeCount) {
			s_aWork[nActor].pChar->byComEfc = (BYTE)pStep->wBalloon;
			s_aWork[nActor].pChar->byComEfcAnime = 0;
			s_aWork[nActor].pChar->dwTimeComEfc = dwNow;
			g_bDraw = TRUE;
		}
		break;
	case SCENEOP_VANISH:
		ActorDelete (&s_aWork[nActor]);
		g_bDraw = TRUE;
		break;
	}
}

/* ========================================================================= */
/* 関数名：SceneProc														 */
/* 内容：寸劇の処理（毎回のタイマーから）。歩きを進め、手順を順番に実行する			 */
/* ========================================================================= */
void SceneProc(void)
{
	DWORD dwNow;
	int i;

	if (!s_bPlay) {
		return;
	}
	/* 切断・ログイン画面へ戻った・マップが変わった・倒れた時は捨てる */
	if ((g_byGameState < GAMESTATE_MOVE) || !IsMyCharOK () ||
		(g_aCharInfo[g_nMyCharID]->dwMapID != s_dwMapID) || (g_aCharInfo[g_nMyCharID]->byCharState == CHARSTATE_DEAD)) {
		SceneEnd ();
		return;
	}
	dwNow = timeGetTime ();

	/* 絵のコマ・吹き出し・歩き */
	if (dwNow - s_dwLastAnime >= SCENE_ANIME_MS) {
		s_dwLastAnime = dwNow;
		for (i = 0; i < s_nActor; i ++) {
			if (s_aWork[i].pChar) {
				s_aWork[i].pChar->byAnime = 1 - s_aWork[i].pChar->byAnime;
				g_bDraw = TRUE;
			}
		}
	}
	for (i = 0; i < s_nActor; i ++) {
		if (s_aWork[i].pChar) {
			ActorWalkProc (&s_aWork[i], dwNow);
			ActorBalloonProc (s_aWork[i].pChar, dwNow);
		}
	}
	EfcProc (dwNow);

	/* 手順を順番に実行する */
	while (s_nPc < s_nStep) {
		const SCENESTEP *pStep = &s_aStep[s_nPc];
		int nActor = pStep->byActor;

		/* 歩き終わるまで待つ手順の途中 */
		if (s_nBlock >= 0) {
			if (s_aWork[s_nBlock].bWalking) {
				break;
			}
			s_nBlock = -1;
		}
		/* エフェクトが消えるまで待つ手順の途中 */
		if (s_nEfcBlock >= 0) {
			if (EfcIsAlive (s_nEfcBlock)) {
				break;
			}
			s_nEfcBlock = -1;
		}
		if (pStep->byOp == SCENEOP_EFFECT) {
			/* エフェクトは役者を見ない（全体）。歩いている役者がいても待たずに出す */
			EfcStart (s_nPc, pStep, dwNow);
			if (!pStep->byNoWait && EfcIsAlive (s_nPc)) {
				s_nEfcBlock = s_nPc;
			}
			s_nPc ++;
			continue;
		}
		if (pStep->byOp == SCENEOP_WAIT) {
			if (!s_bWaiting) {
				s_bWaiting = TRUE;
				s_dwWaitStart = dwNow;
			}
			if ((int)(dwNow - s_dwWaitStart) < (int)min ((int)pStep->wWait, (int)SCENE_WAIT_MAX)) {
				break;
			}
			s_bWaiting = FALSE;
			s_nPc ++;
			continue;
		}
		if ((pStep->byOp >= SCENEOP_MAX) || ((nActor >= s_nActor) && (nActor != SCENE_ACTOR_ALL))) {
			s_nPc ++;		/* 知らない手順・いない役者は飛ばす */
			continue;
		}
		if (nActor == SCENE_ACTOR_ALL) {
			/* 全員への手順（向き・吹き出し・消す）。出す・歩くは位置が要るので飛ばす。誰かが歩いている間は待つ */
			BOOL bWalking = FALSE;

			if ((pStep->byOp == SCENEOP_APPEAR) || (pStep->byOp == SCENEOP_WALK)) {
				s_nPc ++;
				continue;
			}
			for (i = 0; i < s_nActor; i ++) {
				if (s_aWork[i].bWalking) {
					bWalking = TRUE;
				}
			}
			if (bWalking) {
				break;
			}
			for (i = 0; i < s_nActor; i ++) {
				ActorStep (i, pStep, dwNow);
			}
			s_nPc ++;
			continue;
		}
		/* その役者が歩いている間は待つ */
		if (s_aWork[nActor].bWalking) {
			break;
		}
		ActorStep (nActor, pStep, dwNow);
		s_nPc ++;
	}

	/* 全部の手順を終えて、歩いている役者もいなければ終わり */
	if ((s_nPc >= s_nStep) && (s_nBlock < 0)) {
		BOOL bWalking = FALSE;
		for (i = 0; i < s_nActor; i ++) {
			if (s_aWork[i].bWalking) {
				bWalking = TRUE;
			}
		}
		for (i = 0; i < SCENE_EFC_MAX; i ++) {
			if (s_aEfc[i].pChar) {
				bWalking = TRUE;		/* 出ているエフェクトが消えるまで終わらない */
			}
		}
		if (!bWalking) {
			SceneEnd ();
		}
	}
}

/* ========================================================================= */
/* 関数名：SceneKeyProc														 */
/* 内容：キー入力。再生中は全部ここで受けて、ゲーム本体（歩く・コマンド）へは渡さない	 */
/*       Esc（スマホはキャンセル）でだけ飛ばす。決定・Enter では飛ばさない（台詞を	 */
/*       送るつもりで押して、役者が一気に終わりの場所へ飛んで見えないように）	 */
/* ========================================================================= */
BOOL SceneKeyProc(BYTE byEvent, BYTE byCode)
{
	if (!s_bPlay) {
		/* 飛ばしたキーを離した時の通知は、ゲーム本体へ渡さない（離した時に何かが起きないように） */
		if ((s_byEatUp != 0) && (byEvent == KEY_UP) && (byCode == s_byEatUp)) {
			s_byEatUp = 0;
			return TRUE;
		}
		if (byEvent == KEY_DOWN) {
			s_byEatUp = 0;
		}
		return FALSE;
	}
	if ((byEvent == KEY_DOWN) && (byCode == VK_ESCAPE)) {
		if ((DWORD)(timeGetTime () - s_dwStartTime) >= SCENE_SKIP_GUARD) {
			s_byEatUp = byCode;
			SceneEnd ();
		}
	}
	return TRUE;
}

/* ========================================================================= */
/* 関数名：SceneIsHidden													 */
/* 内容：寸劇の間、描かない本物の NPC か（役者が appear した後、寸劇が終わるまで）		 */
/* ========================================================================= */
BOOL SceneIsHidden(PCHARINFO pChar)
{
	int i;

	if (!s_bPlay || (pChar == NULL)) {
		return FALSE;
	}
	for (i = 0; i < s_nActor; i ++) {
		if (pChar == s_aWork[i].pChar) {
			return FALSE;		/* 役者自身は隠さない */
		}
	}
	for (i = 0; i < s_nActor; i ++) {
		if (s_aWork[i].bHide && (s_aWork[i].Src.dwHideTblID != 0xFFFFFFFF) && (pChar->dwTblID == s_aWork[i].Src.dwHideTblID)) {
			return TRUE;
		}
	}
	return FALSE;
}

/* ========================================================================= */
/* 関数名：SceneDrawBegin / SceneDrawEnd									 */
/* 内容：画面を描く間だけ、出ている役者をキャラの一覧（g_aCharInfo・g_aCharPos）へ足す		 */
/*       足すのは一覧の最後なので、自分のキャラ番号は変わらない。描き終わったら外す		 */
/*       （通信の処理・タイマーの処理は役者を見ない）							 */
/* ========================================================================= */
void SceneDrawBegin(void)
{
	PCHARINFO pMy;
	int i, nNo;

	s_nDrawBase = -1;
	if (!s_bPlay || !IsMyCharOK ()) {
		return;
	}
	pMy = g_aCharInfo[g_nMyCharID];
	for (i = 0; i < s_nActor; i ++) {
		PCHARINFO pChar = s_aWork[i].pChar;

		if (pChar == NULL) {
			continue;
		}
		if (s_nDrawBase < 0) {
			s_nDrawBase = g_aCharInfo.GetSize ();
		}
		g_aCharInfo.Add (pChar);
		/* 行は RenewCharPosInfo と同じ決め方（自分のマスの行が DRAW_PARTS_Y + 1） */
		nNo = DRAW_PARTS_Y + 1 + ((int)pChar->dwY - (int)pMy->dwY);
		if ((nNo >= 0) && (nNo < DRAW_PARTS_Y * 2 + 3)) {
			g_aCharPos[nNo].Add (g_aCharInfo.GetSize () - 1);
		}
	}
	/* エフェクトのマスは一覧にだけ足す（g_aCharPos に入れないので体・名前は描かれず、エフェクトだけ描かれる） */
	for (i = 0; i < SCENE_EFC_MAX; i ++) {
		if (s_aEfc[i].pChar == NULL) {
			continue;
		}
		if (s_nDrawBase < 0) {
			s_nDrawBase = g_aCharInfo.GetSize ();
		}
		g_aCharInfo.Add (s_aEfc[i].pChar);
	}
}

void SceneDrawEnd(void)
{
	int i, j, nCount;

	if (s_nDrawBase < 0) {
		return;
	}
	for (i = 0; i < DRAW_PARTS_Y * 2 + 3; i ++) {
		for (j = g_aCharPos[i].GetSize () - 1; j >= 0; j --) {
			if ((int)g_aCharPos[i][j] >= s_nDrawBase) {
				g_aCharPos[i].RemoveAt (j);
			}
		}
	}
	nCount = g_aCharInfo.GetSize () - s_nDrawBase;
	if (nCount > 0) {
		g_aCharInfo.RemoveAt (s_nDrawBase, nCount);
	}
	s_nDrawBase = -1;
}

/* ========================================================================= */
/* 関数名：RecvDataProcSCENE												 */
/* 内容：受信データ処理(寸劇)。サーバーが話した本人にだけ送る				 */
/*       台詞の窓が開いている間は SboCliRecvCmd.cpp の MapPendHold が溜め、	 */
/*       窓が閉じてからここへ来る（窓が無ければすぐ来る）。pData は呼び出し元が捨てる */
/* ========================================================================= */
void RecvDataProcSCENE(PBYTE pData, DWORD dwDataSize)
{
	SceneStart (pData, dwDataSize);
}
