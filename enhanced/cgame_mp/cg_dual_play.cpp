// cgame_mp/cg_main_mp.cpp's CG_SetDualPlayHud (src/cgame_mp/cg_fov_mode_store.cpp), enhanced (P0192, B0409).
//
// The original gives the grenade icons and the view's scale one set of values for the picture two players share on one
// screen (r_dualPlayEnable) and another, their defaults, for the ordinary one, which it writes whenever the client game
// starts: over whatever the player had. Here the ordinary picture is the player's own: only turning the shared one on
// changes anything, and turning it off puts back what was there.
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "universal/dvar.h"

namespace
{
struct Setting
{
	const char *name;
	float shared;  // the original's for two players on one screen
	float own;     // the player's, while that is on
};

struct DualPlay
{
	bool on;
	Setting settings[6];
	float pivot[2];
} dualPlay = {
	false,
	{
		{"cg_hudGrenadeIconHeight", 37.5f},
		{"cg_hudGrenadeIconWidth", 37.5f},
		{"cg_hudGrenadeIconOffset", 75.0f},
		{"cg_hudGrenadePointerHeight", 18.0f},
		{"cg_hudGrenadePointerWidth", 37.5f},
		{"cg_fovScale", 0.0f},  // three quarters of the player's
	},
};
}  // namespace

void Dvar_SetVec2(const dvar_t *dvar, float x, float y);  // 14046D040

// 140101410 (ZM 140103B80)
void CG_SetDualPlayHud(bool on)
{
	if (on == dualPlay.on)
		return;
	dualPlay.on = on;
	for (Setting &setting : dualPlay.settings)
	{
		const dvar_t *dvar = Dvar_FindVar(setting.name);
		if (!dvar)
			continue;
		if (on)
			setting.own = dvar->current.value;
		const float shared = setting.shared != 0.0f ? setting.shared : setting.own * 0.75f;
		Dvar_SetFloatFromSource(dvar, on ? shared : setting.own, DVAR_SOURCE_INTERNAL);
	}
	if (const dvar_t *dvar = Dvar_FindVar("cg_hudGrenadePointerPivot"))
	{
		if (on)
		{
			dualPlay.pivot[0] = dvar->current.vector[0];
			dualPlay.pivot[1] = dvar->current.vector[1];
		}
		Dvar_SetVec2(dvar, on ? 18.0f : dualPlay.pivot[0], on ? 40.5f : dualPlay.pivot[1]);
	}
}
#endif
