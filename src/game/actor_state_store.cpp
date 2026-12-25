// game/actor_state.cpp, Store build: the states an actor is in and the changes asked for. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "game/actor_state.cpp"
#ifdef T6_STORE
#include "game/actor_local_store.h"

enum ai_state_transition_t
{
	AIS_TRANSITION_CANONICAL = -1,
	AIS_TRANSITION_NONE = 0,
	AIS_TRANSITION_SET = 1,
	AIS_TRANSITION_PUSH = 2,
	AIS_TRANSITION_POP = 3,
};
extern const int g_eSimplificationRules[4][4];  // by the one before and the last: what does for both, or that nothing does

// 00892430  game/actor_state.cpp:407 (14054A860): the last two changes made one for as long as they can be; a dead actor
// keeps its first only
void Actor_SimplifyStateTransitions(actor_t *actor)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(actor);
	while (self->transitionCount >= 2)
	{
		if (!self->Physics.bIsAlive)
		{
			self->transitionCount = 1;
			return;
		}
		int rule = g_eSimplificationRules[self->transitions[self->transitionCount - 2].eTransition]
		                                 [self->transitions[self->transitionCount - 1].eTransition];
		if (rule == AIS_TRANSITION_CANONICAL)
			return;
		if (rule == AIS_TRANSITION_NONE)
		{
			self->transitionCount -= 2;
		}
		else
		{
			self->transitions[self->transitionCount - 2].eTransition = rule;
			self->transitions[self->transitionCount - 2].eState = self->transitions[self->transitionCount - 1].eState;
			--self->transitionCount;
		}
	}
}
#endif
