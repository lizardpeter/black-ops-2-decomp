// qcommon/common.cpp: small functions that only the Store build keeps out of line, or only it has.
#define T6_SOURCE "qcommon/common.cpp"
#ifdef T6_STORE
#include "t6_static.h"
#include "gfx_d3d/r_store_local.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/win_common.h"
#include "win32/win_shared.h"

extern char com_errorMessage[];
extern const dvar_t *com_statmon;
void Sys_Error(const char *error, ...);
bool G_ExitAfterConnectPaths();
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);

// A warning on the screen: until when it shows, and its picture (names made up)
struct StatMonWarning
{
	int endTime;
	Material *material;
};
static_assert(sizeof(StatMonWarning) == 0x10, "StatMonWarning");
extern StatMonWarning store_144056070[14];
extern int store_144056150;             // how many of them were ever set
extern "C" int store_142CB7DC4;         // nonzero once materials can be loaded

// 14039AE90 (server 006BC890, qcommon/common.cpp:2196)
void Com_ErrorAbort()
{
	Sys_Error("%s", com_errorMessage);
}

// 1403B6FA0 (name unknown; the server has no such function)
// With com_statmon, shows warning `type` with a picture for `duration` ms. The picture is kept from the first time on.
void sub_1403B6FA0(int type, int duration, const char *materialName)
{
	if (!com_statmon || !Dvar_GetBool(com_statmon) || G_ExitAfterConnectPaths())
		return;

	Sys_EnterCriticalSection(CRITSECT_STATMON);
	StatMonWarning *warning = &store_144056070[type];
	warning->endTime = Sys_Milliseconds() + duration;
	if (!warning->material && store_142CB7DC4)
		warning->material = *materialName ? Material_RegisterHandle(materialName, 1, true, -1) : rgp.defaultMaterial;
	if (type >= store_144056150)
		store_144056150 = type + 1;
	Sys_LeaveCriticalSection(CRITSECT_STATMON);
}
#endif
