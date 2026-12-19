// server_mp/sv_main_mp.cpp (CoDMPServer_PC: sv_main_mp.obj)
//
// The server's main loop. So far SV_RunEventLoop, the server thread's pass over the network between frames (the Store
// build's; the server's asserts and counts which thread owns the game).
#define T6_SOURCE "server_mp/sv_main_mp.cpp"

#include "server/server.h"
#include "t6_static.h"

#include <windows.h>

void Com_ServerPacketEvent();

extern HANDLE allowServerNetworkEvent __asm__("t6s@qcommon/threads.cpp@@allowServerNetworkEvent");
extern HANDLE serverNetworkCompletedEvent __asm__("t6s@qcommon/threads.cpp@@serverNetworkCompletedEvent");
extern T6_THREAD unsigned long g_currentThreadId;  // qcommon/threads.cpp
T6_GLOBAL unsigned __int64 gEventLoopTicks;

#ifdef T6_STORE
// 006F2140  server_mp/sv_main_mp.cpp:2407 (Store MP 1403D8010, ZM 1403D8220)
// The event loop SV_ServerThread runs between frames. It waits until the main thread allows the network (Sys_WaitAllowServerNetworkLoop), processes
// the queued packets while sv.allowNetPackets is set (the main thread clears it before it runs game frames), and
// signals completion (Sys_Reset/SetServerNetworkCompletedEvent, inlined: the Store keeps only their events and the
// thread id the reset caches), timing itself into gEventLoopTicks.
void SV_RunEventLoop()
{
	LARGE_INTEGER start;
	QueryPerformanceCounter(&start);
	WaitForSingleObject(allowServerNetworkEvent, INFINITE);
	if (!g_currentThreadId)
		g_currentThreadId = GetCurrentThreadId();
	ResetEvent(serverNetworkCompletedEvent);
	if (sv.allowNetPackets)
		Com_ServerPacketEvent();
	SetEvent(serverNetworkCompletedEvent);
	LARGE_INTEGER end;
	QueryPerformanceCounter(&end);
	gEventLoopTicks += end.QuadPart - start.QuadPart;
}
#endif
