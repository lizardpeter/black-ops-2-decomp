// game_mp/g_scr_main_mp.cpp, Store MP and Zombies
#ifdef T6_STORE
#include "game/g_script_args_store.h"

enum meansOfDeath_t : int;
meansOfDeath_t G_MeansOfDeathFromScriptParam(int scrParam);
void GlassSv_RadiusDamage(const vec3_t &origin, float radius, float coneAngleCos, vec3_t *coneDirection,
                          float innerDamage, float outerDamage, int mod);

// 0061EEC0  g_scr_main_mp.cpp:8640 (1402DF350)
void GScr_GlassRadiusDamage()
{
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, origin);
	float radius = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	float innerDamage = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
	float outerDamage = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3);
	int mod = 15;  // MOD_EXPLOSIVE
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 4 && Scr_GetType(SCRIPTINSTANCE_SERVER, 4) != VAR_UNDEFINED)
		mod = G_MeansOfDeathFromScriptParam(4);
	GlassSv_RadiusDamage(origin, radius, 1.0f, nullptr, innerDamage, outerDamage, mod);
}
#endif
