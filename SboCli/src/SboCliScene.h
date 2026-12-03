/* Copyright(C)URARA-works 2003-2026 */
/* ========================================================================= */
/* ファイル名：	SboCliScene.h												 */
/* 内容：		寸劇（その人の画面の中だけで役者が動く演出）				 */
/* ========================================================================= */

#pragma once

extern void		SceneStart				(PBYTE, DWORD);							/* 寸劇を始める（CMD_SCENE の中身。再生中なら前の寸劇は打ち切る） */
extern void		SceneEnd				(void);									/* 寸劇を終える（役者を全部消し、隠していた本物の NPC を戻す。マップ移動・切断・飛ばした時） */
extern BOOL		SceneIsPlaying			(void);									/* 寸劇の再生中か（再生中はプレイヤーの移動・コマンドを止める） */
extern void		SceneProc				(void);									/* 寸劇の処理（毎回のタイマーから呼ぶ） */
extern BOOL		SceneKeyProc			(BYTE, BYTE);							/* キー入力（再生中は全部ここで受ける。Esc・決定で飛ばす。受けたら TRUE） */
extern BOOL		SceneIsHidden			(PCHARINFO);							/* 寸劇の間、隠す本物の NPC か */
extern void		SceneDrawBegin			(void);									/* 画面を描く間だけ、役者をキャラの一覧へ足す */
extern void		SceneDrawEnd			(void);									/* 描き終わったら一覧から外す */
