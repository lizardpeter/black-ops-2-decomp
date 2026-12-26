// game_mp/g_scr_main_mp.cpp: team restrictions and script use notifications.
#ifdef T6_STORE
#include "game_mp/g_trigger_use_store.h"

static_assert(__builtin_offsetof(gentity_t, trigger.excludeTeam) == 0x26B, "trigger.excludeTeam");
static_assert(__builtin_offsetof(gentity_t, team) == 0x18F, "gentity_t.team");
static_assert(__builtin_offsetof(gentity_t, handler) == 0x18E, "gentity_t.handler");
static_assert(__builtin_offsetof(scr_const_t, trigger) == 0x138, "scr_const.trigger");

// 006171B0  g_scr_main_mp.cpp:2903 (1402D2D30)
void ScrCmd_UseBy(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	gentity_t *other = Scr_GetEntity(0);
	Scr_AddEntity(other);
	Scr_Notify(entity, scr_const.trigger, 1);
	auto use = entityHandlers[entity->handler].use;
	if (use)
		use(entity, other, other);
}

// 00630200  g_scr_main_mp.cpp:13408 (1402E91E0)
void GScr_SetTeamForTrigger(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	if (!IsUsableTrigger(entity))
		UsableTriggerError("setteamfortrigger: trigger entity must be of type %s, %s, %s, %s or %s");
	entity->team = static_cast<unsigned char>(Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0));
	entity->trigger.excludeTeam = false;
}

// 00630310  g_scr_main_mp.cpp:13431 (1402E9330)
void GScr_SetExcludeTeamForTrigger(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	if (!IsUsableTrigger(entity))
		UsableTriggerError("setteamfortrigger: trigger entity must be of type %s, %s, %s, %s or %s");
	entity->team = static_cast<unsigned char>(Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0));
	entity->trigger.excludeTeam = true;
}
#endif
