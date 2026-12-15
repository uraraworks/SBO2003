#pragma once

/* 移動・帰還の道具と、使用者を受付から開始地点へ移す爆弾ゲーム参加の道具。
   対戦チームやすごろく参加方法を選ぶだけの道具は、ここでは移動とみなさない。 */
inline BOOL ItemUseMovesUser(PITEMINFO pItem)
{
	return (pItem->byType == ITEMTYPE_RURA) ||
		((pItem->byType == ITEMTYPE_SUBGAME) && pItem->pData &&
		 (((PITEMINFO_SUBGAME)pItem->pData)->byType == SUBGAMEID_BOMB));
}
