#pragma once
#include "game_mp/g_local_mp.h"

// 00643CE0  game_mp/g_utils_mp.cpp:2041 (inlined)
static inline void G_AddEvent(gentity_t *ent, int event, unsigned int eventParm)
{
	if (ent->client)
	{
		playerState_s *ps = &ent->client->ps;  // BG_AddUnpredictableEventToPlayerstate
		ps->unpredictableEvents[ps->unpredictableEventSequence & 3] = event;
		ps->unpredictableEventParms[ps->unpredictableEventSequence & 3] = eventParm;
		ps->unpredictableEventSequence = static_cast<unsigned char>(ps->unpredictableEventSequence + 1);
	}
	else
	{
		// BG_AddEntityStateEvent
		ent->s.events[ent->s.eventSequence & 3] = static_cast<unsigned char>(event);
		ent->s.eventParms[ent->s.eventSequence & 3] = eventParm;
		ent->s.eventSequence = static_cast<unsigned char>(ent->s.eventSequence + 1);
	}
	ent->eventTime = level.time;
	ent->sharedEventTime = level.time;
}
