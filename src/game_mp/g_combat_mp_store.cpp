// game_mp/g_combat_mp.cpp, Store builds
#ifdef T6_STORE
#include "clientscript/cscr_memorytree.h"
#include "clientscript/cscr_vm.h"
#include "universal/q_shared.h"

enum meansOfDeath_t : int
{
	MOD_UNKNOWN = 0
};
extern unsigned short *modNames[21];

// 005D7860 game_mp/g_combat_mp.cpp:260 (Store MP 140287BB0)
meansOfDeath_t G_MeansOfDeathFromScriptParam(int scrParam)
{
	unsigned short name = static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_SERVER, scrParam));
	for (int i = 0; i < 21; ++i)
	{
		if (*modNames[i] == name)
			return static_cast<meansOfDeath_t>(i);
	}
	Scr_ParamError(SCRIPTINSTANCE_SERVER, scrParam, va("Unknown means of death \"%s\"\n", SL_ConvertToString(name)));
	return MOD_UNKNOWN;
}
#endif
