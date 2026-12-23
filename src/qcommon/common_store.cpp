// qcommon/common.cpp: small functions that only the Store build keeps out of line, or only it has.
#define T6_SOURCE "qcommon/common.cpp"
#ifdef T6_STORE
#include "t6_static.h"
#include "client_mp/party.h"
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
extern PartyData_s g_lobbyData, g_partyData;
extern "C" unsigned int store_143ED8224;        // the game mode bits Com_GameMode_IsMode tests
extern "C" unsigned int store_sessionModeFlags;  // the session mode bits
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

// 140430860 (name unknown): what the player is doing, as a number for each session and game mode, -1 for none. The
// frame gives it to 1404071C0 (1 if negative) for each controller.
int sub_140430860()
{
	if (g_lobbyData.inParty)
	{
		if (store_sessionModeFlags & 1)
			return 11;
		if (store_sessionModeFlags & 2)
			return 20;
		if (!store_143ED8224)
			return 1;
		if (store_143ED8224 & 8)
			return 17;
		if (store_143ED8224 & 0x40)
			return 19;
		if (store_143ED8224 & 2)
			return 18;
		return store_143ED8224 & 0x20 ? 21 : 16;
	}

	if ((store_sessionModeFlags & 2) && (clientGameStates[0].flags & 1))
		return 12;
	if ((store_sessionModeFlags & 1) || (store_143ED8224 & 4))
		return 11;
	if (!g_partyData.inParty)
		return -1;
	if (store_143ED8224 & 8)
		return 14;
	return store_143ED8224 & 0x40 ? 15 : 2;
}
#endif
