#pragma once
#include "game/g_script.h"

// name made up: the check each of these commands starts with
static inline gentity_t *GetCommandPlayer(scr_entref_t entref)
{
	if (entref.classnum)
	{
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, "not an entity");
		return nullptr;
	}
	gentity_t *ent = &g_entities[entref.entnum];
	if (!ent->client)
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, va("entity %i is not a player", entref.entnum));
	return ent;
}
