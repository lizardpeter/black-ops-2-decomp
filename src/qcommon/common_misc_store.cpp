// qcommon/common.cpp, com_loadutils.cpp, com_sessionmodes.cpp, files.cpp and threads.cpp (CoDMPServer_PC: common.obj,
// ...), the Store build's functions: small ones.
#ifdef T6_STORE
#define T6_SOURCE "qcommon/common.cpp"

#include <stdlib.h>

#include "client/cl_main_store.h"
#include "database/db_registry.h"
#include "game/g_scr_main_store.h"
#include "live/live_stats_store.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/com_files_store.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

extern const dvar_t *sv_mapname;
extern const dvar_t *sv_running;
extern const dvar_t *bot_enemies;
T6_STATIC float com_codeTimeScale T6_AT("", "com_codeTimeScale");
extern int store_142155E08;  // set before a file is touched

// 006B9660  qcommon/com_loadutils.cpp:114 (140397090)
const char *Com_LoadRawTextFile(const char *fullpath)
{
	const RawFile *rawfile = DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, fullpath, true, -1).rawfile;
	return rawfile ? rawfile->buffer : nullptr;
}

// 006BBBA0  qcommon/common.cpp:945 (140399BC0): every caller asks about the map that runs
bool Com_IsRunningMenuLevel(const char *name)
{
	if (!sv_mapname)
		return false;
	name = Store_DvarGetString(sv_mapname);
	return Store_DvarGetBool(sv_running) && !I_strcmp(name, "ui");
}

// 006BB900  qcommon/com_sessionmodes.cpp:96 (1403970C0)
bool Com_SessionMode_IsPublicBotGame()
{
	return Com_SessionMode_IsMode(SESSIONMODE_ONLINE) && !Com_SessionMode_IsMode(SESSIONMODE_PRIVATE) &&
		Store_DvarGetInt(bot_enemies) > 0;
}

// 006BF2F0  qcommon/common.cpp:5934 (1403A3850): the time scale goes from one to another over deltaMsec; when it is
// part of the way already it starts that much earlier
void Com_SetSlowMotion(float startTimescale, float endTimescale, int deltaMsec)
{
	SlowMotionCommon &slowmo = g_slowmoCommon;
	slowmo.delayMsec = 0;
	if (endTimescale == startTimescale)
	{
		com_codeTimeScale = endTimescale;
		slowmo.viewTimescale = endTimescale;
		slowmo.enable = false;
		slowmo.viewEnable = false;
		return;
	}
	const float inverse = 1.0f / (endTimescale - startTimescale);
	const float delta = (float)deltaMsec;
	slowmo.type = 0;
	slowmo.enable = true;
	slowmo.viewType = 0;
	slowmo.viewEnable = true;
	slowmo.startTimescale = startTimescale;
	slowmo.viewStartTimescale = startTimescale;
	slowmo.endTimescale = endTimescale;
	slowmo.viewEndTimescale = endTimescale;
	slowmo.startMsec = (int)((startTimescale - com_codeTimeScale) * delta * inverse) + com_frameTime;
	slowmo.endMsec = (int)((endTimescale - com_codeTimeScale) * delta * inverse) + com_frameTime;
	slowmo.viewStartMsec = (int)((startTimescale - slowmo.viewTimescale) * delta * inverse) + com_frameTime;
	slowmo.viewEndMsec = (int)((endTimescale - slowmo.viewTimescale) * delta * inverse) + com_frameTime;
}

// qcommon/files.cpp (1403AA120): "touchFile <name>"
void FS_TouchFile_f()
{
	if (Cmd_Argc() != 2)
		return;
	store_142155E08 = 1;
	const char *filename = Cmd_Argv(1);
	const FsThread thread = FS_GetCurrentThread();
	if (thread != FS_THREAD_INVALID)
		FS_FOpenFileReadForThread(filename, nullptr, thread);
}
#endif
