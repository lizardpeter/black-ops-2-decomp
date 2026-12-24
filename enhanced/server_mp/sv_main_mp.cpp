// enhanced/server_mp/sv_main_mp.cpp: snapshots between game frames (P0060).
//
// The host runs the game in 50 ms frames and sends one snapshot round a frame: 20 a second. Players move on every
// command, which the server thread's network loop (SV_RunEventLoop) processes between frames, so a snapshot sent
// between frames carries their newest positions (docs/tick-rate.md). sv_snapshotRate (20 to 125, 20 the original) adds
// rounds between frames from the network loop: at svs.time + k * 1000 / rate for each k the game clock has passed
// (sv.timeResidual, the milliseconds the main thread has counted toward the next frame, plus the real time since it
// counted them), stamped with that time and
// with svs.time put back afterwards, so game frames, scripts and the killcam archive keep their 50 ms. A round is
// SV_SendSnapshotRound (enhanced/server_mp/sv_snapshot_mp.cpp): the snapshots and the antilag position record.
// The network loop runs every 1000 / sv_network_fps ms (100 by default, read when the server thread starts), so rates
// above it need sv_network_fps raised (200, its maximum, for 125).
// Store build only.
#ifdef T6_STORE
#define T6_SOURCE "server_mp/sv_main_mp.cpp"

#include "enhanced/game_tick.h"
#include "enhanced/snapshot_rate.h"
#include "server/server.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

#include <windows.h>

void Com_ServerPacketEvent();
void SV_SendSnapshotRound();  // enhanced/server_mp/sv_snapshot_mp.cpp

extern HANDLE allowServerNetworkEvent __asm__("t6s@qcommon/threads.cpp@@allowServerNetworkEvent");
extern HANDLE serverNetworkCompletedEvent __asm__("t6s@qcommon/threads.cpp@@serverNetworkCompletedEvent");
extern T6_THREAD unsigned long g_currentThreadId;  // qcommon/threads.cpp
extern unsigned __int64 gEventLoopTicks;           // server_mp/sv_main_mp.cpp

#define SV_FRAME_MSEC 50  // the game frame (SV_Frame, SV_ServerThread)

// The rounds between frames: the rate dvar, the game frame they belong to and the last of its rounds sent
struct SnapshotRounds
{
	const dvar_t *rate;  // sv_snapshotRate
	int frameTime;
	int sent;
};
static SnapshotRounds rounds = {nullptr, -1, 0};

// Where the state is kept: a function, not a bare global, so the tests can reach it (the DLL exports functions only)
SnapshotRounds *SV_SnapshotRounds()
{
	return &rounds;
}

int SV_SnapshotRate()
{
	return rounds.rate ? Dvar_GetInt(rounds.rate) : 1000 / SV_FRAME_MSEC;
}

// P0060: registered at startup on the main thread (Com_ExecStartupConfigs), before t6_enhanced.cfg runs, so the file
// keeps it. Name made up.
void SV_SnapshotRate_Register()
{
	if (!rounds.rate)
		rounds.rate = _Dvar_RegisterInt("sv_snapshotRate", 20, 20, 125, 1,
		                                    "Snapshots a second the host sends: 20 is the original, one a game frame; "
		                                    "more are sent between frames. Above 100 needs sv_network_fps 200");
	SV_GameTick_Install();   // P0163
	CL_KeepMoreSnapshots();  // P0171
}

// P0060: the round due between game frames, if any. On the server thread, with the main thread outside any game frame
// (sv.allowNetPackets), and only between frames: svs.time has caught up with sv.levelTime.
static void SV_SendSnapshotsBetweenFrames()
{
	if (!rounds.rate || svs.time != sv.levelTime)
		return;
	const int rate = Dvar_GetInt(rounds.rate);
	if (rate <= 1000 / SV_FRAME_MSEC)
		return;
	if (rounds.frameTime != svs.time)
	{
		rounds.frameTime = svs.time;
		rounds.sent = 0;
	}
	// The time since the frame: the main thread counts it into sv.timeResidual only when it runs SV_Frame, at its own
	// frame rate, so add the real milliseconds since that count began (com_frameTime, its frame's start). The main
	// thread sets com_frameTime before it adds to the residual, so a read between the two comes out short, never long.
	int elapsed = sv.timeResidual + (Sys_Milliseconds() - com_frameTime);
	if (elapsed >= SV_FRAME_MSEC)
		elapsed = SV_FRAME_MSEC - 1;  // the main thread is late with the next frame: the last round waits for it
	const int due = elapsed * rate / 1000;  // the rounds this frame's time has passed
	const int offset = due * 1000 / rate;
	if (due <= rounds.sent || offset <= 0 || offset >= SV_FRAME_MSEC)
		return;
	rounds.sent = due;
	SV_GameTick_Run(offset);  // P0163: the game world is where it should be by then
	const int frameTime = svs.time;
	svs.time = frameTime + offset;
	SV_SendSnapshotRound();
	svs.time = frameTime;
}

// 006F2140  server_mp/sv_main_mp.cpp:2407 (Store MP 1403D8010, ZM 1403D8220)
// The original's (src/server_mp/sv_main_mp.cpp), and after the packets, the round due between frames (P0060).
void SV_RunEventLoop()
{
	LARGE_INTEGER start;
	QueryPerformanceCounter(&start);
	WaitForSingleObject(allowServerNetworkEvent, INFINITE);
	if (!g_currentThreadId)
		g_currentThreadId = GetCurrentThreadId();
	ResetEvent(serverNetworkCompletedEvent);
	if (sv.allowNetPackets)
	{
		Com_ServerPacketEvent();
		SV_SendSnapshotsBetweenFrames();
	}
	SetEvent(serverNetworkCompletedEvent);
	LARGE_INTEGER end;
	QueryPerformanceCounter(&end);
	gEventLoopTicks += end.QuadPart - start.QuadPart;
}
#endif
