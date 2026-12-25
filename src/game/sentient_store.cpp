// game/sentient.cpp, Store build: what players and actors are to the AI. Each comment gives the server's address and the
// Store MP's.
#define T6_SOURCE "game/sentient.cpp"
#ifdef T6_STORE
#include "game/actor_local_store.h"

// 008A9910  game/sentient.cpp:935 (140559830)
void Sentient_ClaimNode(sentient_t *self, pathnode_t *pNode)
{
	pathnode_t *previous = self->pClaimedNode;
	if (previous == pNode)
		return;
	self->pPrevClaimedNode = previous;
	if (previous)
		Path_RelinquishNode(self, 0);  // Path_RelinquishNodeNow
	if (!pNode)
		return;
	if (pNode->spawnflags & PNF_PRIORITY && level.time <= pNode->iFreeTime)
		Path_ForceClaimNode(pNode, self);
	else
		Path_ClaimNode(pNode, self);
}
#endif
