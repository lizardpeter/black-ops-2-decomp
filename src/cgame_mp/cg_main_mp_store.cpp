// cgame_mp/cg_main_mp.cpp, Store build. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_scr_data_store.h"
#include "game/g_scr_main_store.h"

extern const dvar_t *g_gametype;

// 00468AE0  cgame_mp/cg_main_mp.cpp:2065 (140105D90)
void CScr_LoadGameTypeScript()
{
	char filename[64];
	Com_sprintf(filename, sizeof(filename), "%sgametypes/%s", "clientscripts/mp/", Store_DvarGetString(g_gametype));
	cg_scr_data.gametype.main = CScr_LoadScriptAndLabel(filename, "main");
	cg_scr_data.gametype.startupgametype = CScr_LoadScriptAndLabel("clientscripts/mp/_callbacks", "CodeCallback_StartGameType");
	cg_scr_data.gametype.precachegametype = CScr_LoadScriptAndLabel("clientscripts/mp/_callbacks", "CodeCallback_PrecacheGameType");
}

extern const dvar_t *cg_hudGrenadeIconHeight;
extern const dvar_t *cg_hudGrenadeIconWidth;
extern const dvar_t *cg_hudGrenadeIconOffset;
extern const dvar_t *cg_hudGrenadePointerHeight;
extern const dvar_t *cg_hudGrenadePointerWidth;
extern const dvar_t *cg_hudGrenadePointerPivot;
extern const dvar_t *cg_fovScale;
void Dvar_SetFloatFromSource(const dvar_t *dvar, float value, DvarSetSource source);
void Dvar_SetVec2(const dvar_t *dvar, float x, float y);

// 00464A20  cgame_mp/cg_main_mp.cpp:547 (140101410): the grenades' marks half as large again. The server leaves them alone for two
// players with a screen each (r_dualPlayEnable); the Store reads that dvar and does nothing with it.
void CG_SetupSplitscreenDvars(bool splitscreen)
{
	const float scale = splitscreen ? 1.5f : 1.0f;
	Dvar_SetFloatFromSource(cg_hudGrenadeIconHeight, 25.0f * scale, DVAR_SOURCE_INTERNAL);
	Dvar_SetFloatFromSource(cg_hudGrenadeIconWidth, 25.0f * scale, DVAR_SOURCE_INTERNAL);
	Dvar_SetFloatFromSource(cg_hudGrenadeIconOffset, 50.0f * scale, DVAR_SOURCE_INTERNAL);
	Dvar_SetFloatFromSource(cg_hudGrenadePointerHeight, 12.0f * scale, DVAR_SOURCE_INTERNAL);
	Dvar_SetFloatFromSource(cg_hudGrenadePointerWidth, 25.0f * scale, DVAR_SOURCE_INTERNAL);
	Dvar_SetVec2(cg_hudGrenadePointerPivot, 12.0f * scale, 27.0f * scale);
	Dvar_SetFloatFromSource(cg_fovScale, splitscreen ? 0.75f : 1.0f, DVAR_SOURCE_INTERNAL);
}
#endif
