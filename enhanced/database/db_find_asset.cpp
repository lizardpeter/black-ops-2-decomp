// database/db_registry.cpp, enhanced (P0157; Store ZM): the render thread doesn't wait for what will never come.
//
// A thread that asks for an asset while zones are loading waits for it. Once the zones are read, the asset is there or
// it never will be, but the wait goes on until the zones' assets have taken their places, which the main thread does.
// While a loading screen is up the main thread first waits for the render thread to finish its picture. So a picture
// that names a missing asset (a text or an image of a map pack that is not loaded yet) stopped the game for good
// (B0211). Here the render thread then gets the default asset, as everyone does once loading is over.
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#include "database/db_registry.h"
#include "enhanced/zombies_players.h"
#include "enhanced/frame_timing.h"
#include "gfx_d3d/r_dx.h"
#include "qcommon/threads.h"

#include <windows.h>

#include <stddef.h>
#include <string.h>

struct XAssetEntry
{
	XAssetType type;
	XAssetHeader header;
	unsigned char zoneIndex;  // 0: a default, made for a name no zone has
	bool inuse;
	unsigned short nextHash;
	unsigned short nextOverride;
};
static_assert(sizeof(XAssetEntry) == 0x18 && offsetof(XAssetEntry, zoneIndex) == 0x10, "XAssetEntry");

extern "C" {
extern HANDLE s_databaseCompletedEvent;   // the zones asked for are read
extern HANDLE s_databaseCompletedEvent2;  // and their assets have taken their places
extern int s_loadingGump;
extern bool s_minimumFastFileLoaded, g_initializing;
extern CRITICAL_SECTION s_dbHashSection;
extern bool s_quitRequested;
extern char s_quitReason[];
extern unsigned long s_databaseThreadId;
}
extern HANDLE store_144070008;  // the renderer is to start (CL_StartGraphics, RB_RenderThread)

XAssetEntry *DB_FindXAssetEntry(XAssetType type, const char *name);
XAssetEntry *DB_CreateDefaultEntry(XAssetType type, const char *name);
void Sys_GumpLoaded();  // DB_PostLoadXZone (Store ZM 140214FB0)
int Sys_Milliseconds();
[[noreturn]] void Sys_Error(const char *fmt, ...);
int Com_sprintf(char *dest, int size, const char *fmt, ...);

namespace
{
constexpr XAssetType scriptParseTree = (XAssetType)0x30, addonMapEnts = (XAssetType)0x34;

bool IsSet(HANDLE event)
{
	return WaitForSingleObject(event, 0) == WAIT_OBJECT_0;
}

XAssetEntry *Find(XAssetType type, const char *name)
{
	EnterCriticalSection(&s_dbHashSection);
	XAssetEntry *entry = DB_FindXAssetEntry(type, name);
	LeaveCriticalSection(&s_dbHashSection);
	return entry;
}

void CheckQuitRequest()
{
	if (!s_quitRequested || !Sys_IsMainThread())
		return;
	Sys_Error(s_quitReason[0] ? s_quitReason : "Error quit was not requested in the main thread\n");
}

// Types a missing asset of which is null, not a default
bool HasNoDefault(XAssetType type)
{
	switch ((int)type)
	{
	case 0x18: case 0x1E: case ASSET_TYPE_RAWFILE: case 0x2C: case 0x2E: case 0x37: case 0x38:
		return true;
	}
	return false;
}

bool StartsWith(const char *text, const char *start)
{
	while (*start)
		if (*text++ != *start++)
			return false;
	return true;
}

// maps/so_<mode>_<map>.d3dbsp is the map's own maps/<map>.d3dbsp or maps/mp/<map>.d3dbsp
const char *MapName(const char *name, char (&map)[0x80])
{
	// Most lookups are not map aliases. Only scan the whole string for this prefix.
	if (!StartsWith(name, "maps/so_"))
		return name;
	const size_t length = strlen(name);
	if (strcmp(name + length - 7, ".d3dbsp"))
		return name;
	const char *rest = name + 8;
	while (*rest && *rest != '_')
		++rest;
	// B0905: no separator means rest points at the terminator. Keep malformed
	// names literal instead of passing a pointer beyond the end to Com_sprintf.
	if (!*rest || rest == name + 8 || rest + 1 >= name + length - 7)
		return name;
	Com_sprintf(map, sizeof(map), StartsWith(rest, "_mp_") ? "maps/mp/%s" : "maps/%s", rest + 1);
	return map;
}
}  // namespace

// Store ZM 140213CF0
XAssetHeader DB_FindXAssetHeader(XAssetType type, const char *name, bool errorIfMissing, int waitTime)
{
	(void)errorIfMissing;  // it only decides what the original prints, which the Store build compiled out
	char map[0x80];
	name = MapName(name, map);
	XAssetEntry *entry;
	unsigned start = 0;
	bool started = false;
	long long retryStart = 0;
	for (;;)
	{
		CheckQuitRequest();
		entry = Find(type, name);
		if (entry && (entry->zoneIndex || IsSet(s_databaseCompletedEvent2)))
			break;
		if (type == addonMapEnts)
		{
			XAssetHeader none;
			none.data = nullptr;
			return none;
		}
		if (GetCurrentThreadId() == s_databaseThreadId)
			break;
		if (!started)
		{
			started = true;
			retryStart = FrameTiming_Now();
			start = (unsigned)Sys_Milliseconds();
			if (IsSet(s_databaseCompletedEvent2))
			{
				Sleep(0);
				continue;
			}
		}
		if (IsSet(s_databaseCompletedEvent2) || s_loadingGump || (s_minimumFastFileLoaded && g_initializing))
			break;
		if (IsSet(s_databaseCompletedEvent))
		{
			if (Sys_IsMainThread())
				Sys_GumpLoaded();
			else if (Sys_IsRenderThread() && r_glob.isRenderingRemoteUpdate)
			{
				if (!IsSet(store_144070008))
					break;  // the original waits on
				Sys_GumpLoaded();
			}
		}
		if (waitTime != -1 && (int)((unsigned)Sys_Milliseconds() - start) >= waitTime)
			break;
		Sleep(0);
	}
	if (retryStart)
		FrameTiming_RecordLoad(LOAD_TIMING_ASSET_RETRY, retryStart);
	if (!entry)
	{
		EnterCriticalSection(&s_dbHashSection);
		entry = DB_FindXAssetEntry(type, name);
		if (!entry)
		{
			XAssetHeader header;
			header.data = nullptr;
			if (!HasNoDefault(type))
				header = DB_CreateDefaultEntry(type, name)->header;
			LeaveCriticalSection(&s_dbHashSection);
			return header;
		}
		LeaveCriticalSection(&s_dbHashSection);
	}
	entry->inuse = true;
	if (type == scriptParseTree)
		ZombiesPlayers_Script(name, static_cast<ScriptParseTree *>(entry->header.data));  // P0185
	return entry->header;
}
#endif
