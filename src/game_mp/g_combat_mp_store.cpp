// game_mp/g_combat_mp.cpp, Store build: damage. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "game_mp/g_combat_mp.cpp"
#ifdef T6_STORE
#include "game/g_script.h"

enum { MOD_NUM = 21 };  // of meansOfDeath_t
extern unsigned short *const modNames[MOD_NUM];

// 005D7860  game_mp/g_combat_mp.cpp:260 (140287BB0): 0, unknown, for a name that isn't one
int G_MeansOfDeathFromScriptParam(int scrParam)
{
	unsigned short name = static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_SERVER, scrParam));
	for (int i = 0; i < MOD_NUM; ++i)
	{
		if (*modNames[i] == name)
			return i;
	}
	Scr_ParamError(SCRIPTINSTANCE_SERVER, scrParam, va("Unknown means of death \"%s\"\n", SL_ConvertToString(name)));
	return 0;
}
#endif
