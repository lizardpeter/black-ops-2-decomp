// qcommon/com_sessionmodes.cpp (CoDMPServer_PC: com_sessionmodes.obj)
//
// The session modes: offline, System Link, online, private and Zombies, a bit each in one word.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\qcommon\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "com_sessionmodes.cpp"
#define T6_SOURCE "qcommon/com_sessionmodes.cpp"

#include "t6_assert.h"
#include "t6_static.h"
#include "qcommon/qcommon.h"

T6_STATIC int sSessionModeState T6_AT("", "sSessionModeState");

// 006BB610  qcommon/com_sessionmodes.cpp:131 (inlined in the Store build: a test of the word's bit)
bool Com_SessionMode_IsMode(eSessionModes mode)
{
	return (sSessionModeState & (1 << (mode & 0x1F))) != 0;
}

#if defined(T6_STORE) && !defined(T6_STORE_ZM)
// 006BB7F0  qcommon/com_sessionmodes.cpp:117. The Store MP build has no body for it: where the Zombies exe calls it
// (CG_DrawDisconnect ZM 1400DC640 calls 140397310), MP's 1400DA680 goes straight on, as for false.
bool Com_SessionMode_CanPauseZombiesGame()
{
	return false;
}
#endif

#ifdef T6_STORE
extern "C" bool store_141EF8675;  // bInBackupState

// com_sessionmodes.cpp (inlined; its message names com_gamemodes.cpp's function)
static void Com_SessionMode_SetMode(eSessionModes mode, bool enable)
{
	if (store_141EF8675)
		Com_Error(ERR_FATAL, "\x15" "Com_GameMode_SetMode: Can not set the mode when in backup block!");
	if (enable)
		sSessionModeState |= 1 << mode;
	else
		sSessionModeState &= ~(1 << mode);
}

// 006BB810  qcommon/com_sessionmodes.cpp (140397150): all but Zombies off
void Com_SessionMode_ResetModes()
{
	if (store_141EF8675)
		Com_Error(ERR_FATAL, "\x15" "Com_SessionMode_ResetModes: Can not reset the modes when in backup block!");
	Com_SessionMode_SetMode(SESSIONMODE_ONLINE, false);
	Com_SessionMode_SetMode(SESSIONMODE_PRIVATE, false);
	Com_SessionMode_SetMode(SESSIONMODE_SYSTEMLINK, false);
	Com_SessionMode_SetMode(SESSIONMODE_OFFLINE, false);
}
#endif
