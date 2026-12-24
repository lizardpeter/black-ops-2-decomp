// bgame/bg_actor.cpp, Store build: the names of the actors' animation states.
#pragma once
#ifdef T6_STORE
struct ActorAnimStateName  // name made up
{
	unsigned short *name;  // a script string of scr_const
	int category;          // of store_actorAnimStateCategories
	int unknownC;
};
static_assert(sizeof(ActorAnimStateName) == 0x10, "ActorAnimStateName");
extern ActorAnimStateName store_actorAnimStates[47];              // names made up; the server's s_animStateNames and
extern unsigned short *const store_actorAnimStateCategories[8];  // s_animStateCategories
#endif
