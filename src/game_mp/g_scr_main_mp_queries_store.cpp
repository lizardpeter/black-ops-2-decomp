// game_mp/g_scr_main_mp.cpp: script queries on sound aliases and the world.
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "sound/snd_bank_store.h"

float CM_GetWaterHeight(const vec3_t &point, float top, float bottom);
static_assert(__builtin_offsetof(gentity_t, vehicle) == 0x180, "gentity_t.vehicle");

// 00615600  g_scr_main_mp.cpp:1357 (1402D0870)
void GScr_GetBrushModelCenter()
{
	const gentity_t *entity = Scr_GetEntity(0);
	vec3_t center;
	for (int i = 0; i < 3; ++i)
		center[i] = (entity->absmax[i] + entity->absmin[i]) * 0.5f;
	Scr_AddVector(SCRIPTINSTANCE_SERVER, center);
}

// 00617D10  g_scr_main_mp.cpp:3103 (1402D3810)
void ScrCmd_SoundExists()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, SND_FindAlias(name) != nullptr);
}

// 00617D40  g_scr_main_mp.cpp:3111 (1402D38E0)
void ScrCmd_SoundGetPlaybackTime()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, SND_GetPlaybackTime(name));
}

// 0061E8F0  g_scr_main_mp.cpp:8423 (1402DE9F0)
void GScr_GetWaterHeight()
{
	vec3_t point;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, point);
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, CM_GetWaterHeight(point, 200.0f, -200.0f));
}

// 00627B90  g_scr_main_mp.cpp:15257 (1402ECAF0)
void GScr_IsVehicle()
{
	bool vehicle = Scr_GetType(SCRIPTINSTANCE_SERVER, 0) == VAR_POINTER
	            && Scr_GetPointerType(SCRIPTINSTANCE_SERVER, 0) == VAR_ENTITY
	            && Scr_GetEntity(0)->vehicle != nullptr;
	Scr_AddInt(SCRIPTINSTANCE_SERVER, vehicle);
}
#endif
