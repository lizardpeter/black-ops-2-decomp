#pragma once
#include "game/g_script_args_store.h"

static inline gentity_t *TurretEntity(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->pTurretInfo)
		SCR_ERROR(va("entity type '%s' is not a turret", SL_ConvertToString(ent->classname)));
	return ent;
}
