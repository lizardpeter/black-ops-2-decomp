// ragdoll/ragdoll_update.cpp, Store build. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "ragdoll/ragdoll_store.h"

struct RagdollStateEntry  // name made up: stateEntries' type
{
	bool (*enterFunc)(RagdollBody *body, RagdollBodyState curState, RagdollBodyState newState);
	bool (*exitFunc)(RagdollBody *body, RagdollBodyState curState, RagdollBodyState newState);
	void (*updateFunc)(RagdollBody *body, int msec);
};
extern RagdollStateEntry stateEntries[];

// 00806410  ragdoll/ragdoll_update.cpp:2357 (1404E7DD0)
bool Ragdoll_BodyNewState(RagdollBody *body, RagdollBodyState state)
{
	const RagdollBodyState curState = body->state;
	if (curState == state)
		return true;
	if (stateEntries[curState].exitFunc && !stateEntries[curState].exitFunc(body, curState, state))
		return false;
	body->state = state;
	if (stateEntries[state].enterFunc && !stateEntries[state].enterFunc(body, curState, state))
	{
		if (body->state == state)  // unless it went on to another
		{
			body->state = curState;
			return false;
		}
		return false;
	}
	body->stateMsec = 0;
	body->stateFrames = 0;
	body->stableTime = 0;
	return true;
}
#endif
