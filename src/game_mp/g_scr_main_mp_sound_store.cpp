// game_mp/g_scr_main_mp.cpp: entity sound events and loop fades.
#ifdef T6_STORE
#include "game/g_scr_main_store.h"
#include "game_mp/g_event_store.h"

extern const dvar_t *com_developer;
extern const dvar_t *com_maxclients;
unsigned SND_FindAliasId(const char *name);
int SV_DObjGetBoneIndex(const gentity_t *entity, unsigned tag);
int G_TagIndex(const char *name);
gentity_t *G_PlaySoundAlias(gentity_t *entity, unsigned alias, unsigned notifyString, unsigned tag);

static_assert(__builtin_offsetof(entityState_s, loopSoundFade) == 0xEE, "entityState_s.loopSoundFade");
static_assert(__builtin_offsetof(entityState_s, secondBcAlias) == 0xA0, "entityState_s.secondBcAlias");
static_assert(__builtin_offsetof(scr_const_t, tag_origin) == 0x112, "scr_const.tag_origin");

// 00617D60  g_scr_main_mp.cpp:3135 (1402D3960)
void ScrCmd_PlaySound(scr_entref_t entref)
{
	unsigned alias = SND_FindAliasId(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	G_PlaySoundAlias(GetEntity(entref), alias, 0, 0);
}

// 00617E10  g_scr_main_mp.cpp:3177 (1402D3AC0)
void ScrCmd_PlaySoundOnTag(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	unsigned alias = 0;
	int tag = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		alias = SND_FindAliasId(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) >= 2)
	{
		unsigned name = Scr_GetConstLowercaseString(SCRIPTINSTANCE_SERVER, 1);
		if (name != scr_const.tag_origin && SV_DObjGetBoneIndex(entity, name) < 0)
		{
			// The Store inlines the developer check from SV_DObjDumpInfo without the diagnostic dump.
			Dvar_GetInt(com_developer);
			const char *model = SL_ConvertToString(sv.configstrings[CS_MODELS + entity->model]);
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 1,
			               va("tag '%s' does not exist on entity with model '%s'", SL_ConvertToString(name), model));
		}
		tag = G_TagIndex(Scr_GetString(SCRIPTINSTANCE_SERVER, 1));
	}
	if (entity)
		G_PlaySoundAlias(entity, alias, 0, tag);
}

// 00617F00  g_scr_main_mp.cpp:3223 (1402D3C70)
void ScrCmd_PlaySoundToTeam(scr_entref_t entref)
{
	// B1022: multiplayer reads the team but sends to every active player except the explicit exclusion.
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 1);
	gentity_t *except = nullptr;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) >= 3)
	{
		except = Scr_GetEntity(2);
		if (!except->client)
			Scr_ObjectError(SCRIPTINSTANCE_SERVER, va("entity %i is not a player", except->s.number));
	}
	unsigned alias = SND_FindAliasId(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	gentity_t *sound = G_PlaySoundAlias(GetEntity(entref), alias, 0, 0);
	if (!sound)
		return;
	sound->s.clientMask[0] = -1;
	int maxClients = Dvar_GetInt(com_maxclients);
	for (int i = 0; i < maxClients; ++i)
	{
		gentity_t *player = &g_entities[i];
		if (!player->r.inuse || player == except)
			continue;
	#ifdef T6_STORE_ZM
		if (player->client->team != team)
			continue;
	#else
		(void)team;
	#endif
		int number = player->s.number;
		sound->s.clientMask[number >> 5] &= ~(1u << (number & 31));
	}
}

// 006181A0  g_scr_main_mp.cpp:3366 (1402D4060)
void ScrCmd_PlayLoopSound(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	entity->r.svFlags &= ~1;
	entity->r.broadcastTime = -1;
	entity->s.loopSoundId = SND_FindAliasId(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	float fade = 0.0f;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 2)
	{
		fade = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
		if (!(fade >= 0.0f && fade <= 32.0f))
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 1,
			               va("playloopsound: invalid fade value %f. it must be between 0 and 32 seconds.", fade));
	}
	entity->s.loopSoundFade = static_cast<short>(fade * 1000.0f);
}

// 00618270  g_scr_main_mp.cpp:3391 (1402D4160)
void ScrCmd_StopLoopSound(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	entity->r.broadcastTime = static_cast<int>(static_cast<unsigned>(level.time) + 300);
	if (!Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
		entity->s.loopSoundId = 0;
		entity->s.loopSoundFade = 0;
		return;
	}
	// B1023: an explicit zero fade keeps the loop ID, unlike an omitted argument.
	float fade = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (!(fade >= 0.0f && fade <= 32.0f))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
		               va("stoploopsound: invalid fade value %f. it must be between 0 and 32 seconds.", fade));
	entity->s.loopSoundFade = static_cast<short>(fade * -1000.0f);
}

// 00618330  g_scr_main_mp.cpp:3425 (1402D4230)
void ScrCmd_StopSounds(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	entity->r.svFlags &= ~1;
	G_AddEvent(entity, 7, 0);  // EV_STOPSOUNDS
}
#endif
