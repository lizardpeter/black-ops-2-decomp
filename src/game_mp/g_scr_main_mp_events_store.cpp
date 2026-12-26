// game_mp/g_scr_main_mp.cpp, Store MP and Zombies
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "game_mp/g_event_store.h"

gentity_t *G_TempEntity(const vec3_t &origin, int event);
int G_RumbleIndex(const char *name);

// 00618470  g_scr_main_mp.cpp:3483 (1402D43E0)
void ScrCmd_StopRumble(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	int rumble = G_RumbleIndex(name);
	if (!rumble)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("unknown rumble name '%s'", name));
	ent->r.svFlags &= ~1;
	if (ent->client)
		ent->client->ps.eFlags &= ~0x1000;
	else
		ent->s.lerp.eFlags &= ~0x1000;
	G_AddEvent(ent, 0x74, rumble);
}

// 0061F780  g_scr_main_mp.cpp:8980 (1402DFF40)
void GScr_SendKillstreakDamageEvent(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	gentity_t *event = G_TempEntity(vec3_t{}, 0x7A);
	int damage = Scr_GetNumParam(SCRIPTINSTANCE_SERVER) ? Scr_GetInt(SCRIPTINSTANCE_SERVER, 0) : 0;
	event->s.clientMask[0] = -1;
	event->s.eventParm = damage;
	// B1029: the script must supply a client entity. GetEntity also accepts nonplayers.
	int client = ent->client->ps.clientNum;
	event->s.clientMask[client >> 5] &= ~(1u << (client & 31));
}
#endif
