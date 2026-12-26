// game/actor_navigation.cpp, Store build: the paths actors and bots go. Each comment gives the server's address and the
// Store MP's.
#define T6_SOURCE "game/actor_navigation.cpp"
#ifdef T6_STORE
#include "game/actor_local_store.h"

// 00878D10  game/actor_navigation.cpp:2440 (140537750)
void Path_Clear(path_t *pPath)
{
	if (pPath->wNegotiationStartNode > 0)
	{
		--gameWorldCurrent->nodes[pPath->pts[pPath->wNegotiationStartNode].iNodeNum].userCount;  // Path_DecrementNodeUserCount
		pPath->wNegotiationStartNode = 0;
	}
	if (pPath->wPathLen > 0)
		pPath->iPathClearedTime = level.time;
	pPath->lookaheadPos.x = 0.0f;
	pPath->lookaheadPos.y = 0.0f;
	pPath->lookaheadPos.z = 0.0f;
	pPath->pathChangeNotifyNode = -1;
	pPath->wPathLen = 0;
	pPath->wOrigPathLen = 0;
	pPath->lookaheadHitsStairs = false;
}
#endif
