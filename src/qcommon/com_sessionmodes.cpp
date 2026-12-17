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
