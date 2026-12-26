// demo/demo_common.cpp (CoDMPServer_PC: demo_common.obj)
#ifdef T6_STORE
#include "qcommon/qcommon.h"
#include "qcommon/com_gamemodes_store.h"
#include "universal/dvar.h"

bool G_ExitAfterConnectPaths();
extern const dvar_t *demo_enabled;
extern const dvar_t *demo_recordPrivateMatch;

// 00909370  demo/demo_common.cpp:2285 (Store MP 1405D9D10, ZM 1405D9380).
bool Demo_IsEnabled()
{
	// B0827: Store requires the online bit even when the server would allow demo_usefilesystem.
	if (G_ExitAfterConnectPaths() || !Com_SessionMode_IsMode(SESSIONMODE_ONLINE))
		return false;
	const bool privateMatch = Com_GameMode_IsMode(GAMEMODE_PRIVATE_MATCH);
	return Dvar_GetBool(demo_enabled) && (!privateMatch || Dvar_GetBool(demo_recordPrivateMatch));
}
#endif
