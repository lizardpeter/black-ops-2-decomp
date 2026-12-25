// cgame/cg_scr_main.cpp and cgame_mp/cg_scr_main_mp.cpp, Store build: what the client scripts' shorter commands share
#pragma once
#ifdef T6_STORE
#include "cgame/cg_script_store.h"
#include "client/cl_parse.h"
#include "clientscript/cscr_internal_store.h"
#include "clientscript/cscr_variable.h"
#include "game/g_script_args_store.h"
#include "game/g_scr_main_store.h"
#include "sound/snd_public_async_store.h"

struct surfaceName_t  // name made up: what a surface type is called, and what the map's compiler makes of it
{
	const char *name;
	unsigned int unknown8[4];
};
static_assert(sizeof(surfaceName_t) == 0x18, "surfaceName_t (Store)");
extern surfaceName_t store_surfaceNames[];  // name made up; the first type, 0, has no entry
enum { SURFACE_TYPE_COUNT = 0x20 };  // Com_SurfaceTypeToName's

enum SndDuckCategoryType : int
{
	SND_DUCK_CATEGORY_ALIAS = 0,
	SND_DUCK_CATEGORY_AMBIENT = 1,
	SND_DUCK_CATEGORY_SCRIPT = 2,
	SND_DUCK_CATEGORY_HEALTH = 8,
	SND_DUCK_CATEGORY_LEVELFADE = 0xA,
};
enum SndCallLocation : int
{
	SND_CALL_LOCATION_SCRIPT = 0,
};
unsigned int SND_FindAliasId(const char *name);

inline const char *CScr_GetString(unsigned int index)  // name made up: Scr_GetString of the client's instance
{
	return SL_ConvertToString(Scr_GetConstString(SCRIPTINSTANCE_CLIENT, index));
}
// name made up: the entity a command was called on, untested, and the local player's own from the snapshots
inline centity_t *CScr_GetAnyEntity(scr_entref_t entref)
{
	return CG_GetEntity(static_cast<LocalClientNum_t>(entref.client), entref.entnum);
}
// Com_SessionMode_IsMode (inlined); name made up
inline bool SessionModeIs(eSessionModes mode)
{
	return (store_sessionModeFlags & (1u << mode)) != 0;
}
unsigned int CScr_GetArray(unsigned int index);

// name made up: floorf (down) and ceilf as the Store inlines them: a number no int holds stays as it is
inline float RoundToWhole(float value, bool down)
{
	const int whole = _mm_cvttss_si32(_mm_set_ss(value));
	if (whole == static_cast<int>(0x80000000) || static_cast<float>(whole) == value)
		return value;
	const int negative = _mm_movemask_ps(_mm_set1_ps(value)) & 1;
	return static_cast<float>(down ? whole - negative : whole + (negative ^ 1));
}
#endif
