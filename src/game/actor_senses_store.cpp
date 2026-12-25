// game/actor_senses.cpp, Store build: what an actor knows of the others. Each comment gives the server's address and the
// Store MP's.
#define T6_SOURCE "game/actor_senses.cpp"
#ifdef T6_STORE
#include "game/actor_local_store.h"

// 00890FA0  game/actor_senses.cpp:987 (140549B00)
void Actor_GetPerfectInfo(actor_t *actor, sentient_t *pOther)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(actor);
	Actor_CheckSurprisedBySentient(actor, pOther);
	sentient_info_t &info = self->sentientInfo[pOther - level.sentients];
	info.lastKnownPosTime = level.time;
	info.vLastKnownPos = pOther->ent->currentOrigin;
	info.pLastKnownNode = pOther->pNearestNode;
}
#endif
