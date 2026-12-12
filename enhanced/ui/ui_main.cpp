// ui/ui_main.cpp, enhanced: UI_IsFullscreen for the console (P0026).
//
// Console_Key asks (through CL_AllLocalClientsDisconnected) whether a full-screen menu is up. The Store build has no
// such function: its menus are all LUI (it has no lui_enabled dvar and no old-style menus). The server's
// UI_IsFullscreen (00711240) returns 0 whenever lui_enabled is set, so for the Store it is 0. Store build only.
#ifdef T6_STORE
#include "qcommon/qcommon.h"

int UI_IsFullscreen(LocalClientNum_t localClientNum)
{
	(void)localClientNum;
	return 0;
}
#endif
