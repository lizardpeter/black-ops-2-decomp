// game_mp/g_main_mp.cpp, Store build: the server game's start. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "game_mp/g_main_mp.cpp"
#ifdef T6_STORE
#include "universal/dvar.h"

extern const dvar_t *g_connectpaths;
extern const dvar_t *g_removeRedundantLinks;
extern const dvar_t *g_ignoreVisData;

// 005E86D0  game_mp/g_main_mp.cpp:449 (1402983A0): the server also has g_loadScripts. The Store kept no description.
void G_RegisterRegisterToolDvars()
{
	// _Dvar_RegisterInt("g_connectpaths", 0, 0, 3, 0, ""), inlined
	const char *name = "g_connectpaths";
	DvarValue value;
	value.integer = 0;
	DvarLimits domain;
	domain.integer.min = 0;
	domain.integer.max = 3;
	if (dvar_t *dvar = Dvar_FindMalleableVar(name))
	{
		Dvar_Reregister(dvar, name, DVAR_TYPE_INT, 0, value, domain, "");
		g_connectpaths = dvar;
	}
	else
	{
		g_connectpaths = Dvar_RegisterNew(name, DVAR_TYPE_INT, 0, value, domain, "");
	}
	g_removeRedundantLinks = _Dvar_RegisterBool("g_removeRedundantLinks", true, 0, "");
	g_ignoreVisData = _Dvar_RegisterBool("g_ignoreVisData", false, 0, "");
}
#endif
