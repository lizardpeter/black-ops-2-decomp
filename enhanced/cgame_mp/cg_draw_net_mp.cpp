// Enhanced cgame_mp/cg_draw_net_mp.cpp: "Connection interrupted" by time, not by frames (P0036, B0001).
#ifdef T6_STORE
#define T6_SOURCE "cgame_mp/cg_draw_net_mp.cpp"

#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "gfx_d3d/r_font.h"
#include "ui/ui.h"
#include "universal/dvar.h"

extern const dvar_t *cl_paused;  // qcommon/common.cpp
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);

// How long the server may leave our input unacknowledged before the warning shows: the original's window, 127
// commands of the 128-command ring, at the 60 frames a second the game was tuned for (com_maxfps defaults to 60 in
// CoDMPServer_PC and the consoles; the Store and Steam exes ship it at 0, uncapped, where the same 127 commands last
// 127 ms at 1000 FPS).
static const int CONNECTION_INTERRUPTED_MSEC = 127 * 1000 / 60;

// The faithful function measures the unacknowledged input in client frames: the command 127 back in the ring against
// the last command the server acknowledged (the next snapshot's commandTime). One command is made a frame, so at
// high frame rates the ring spans less time than a healthy round trip and the warning shows on a good connection
// (B0001). Here the same test is made at the time CONNECTION_INTERRUPTED_MSEC before the newest command: the server
// has acknowledged nothing from that long ago. Everything else is the original's: when it isn't shown (a restart, a
// demo, a host migration, a screenshot render, a paused Zombies game), the map_restart guard (that time not past the
// cgame's), and what it draws.
void CG_DrawDisconnect(LocalClientNum_t localClientNum)
{
	if (CL_IsServerRestarting(localClientNum) || Demo_IsPlaying()
	    || CL_GetLocalClientMigrationState(localClientNum) != CMSTATE_INACTIVE)
		return;
	cg_t *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
	if (cgameGlob->renderScreen)
		return;
	usercmd_s newest;
	CL_GetUserCmd(localClientNum, CL_GetCurrentCmdNumber(localClientNum), &newest);
	// the newest command's time less the window, wrapping as the game's int times do
	const int unacknowledgedSince =
		static_cast<int>(static_cast<unsigned int>(newest.serverTime) - CONNECTION_INTERRUPTED_MSEC);
	if (unacknowledgedSince <= cgameGlob->nextSnap->ps.commandTime || unacknowledgedSince > cgameGlob->time)
		return;
	if (Com_SessionMode_IsMode(SESSIONMODE_ZOMBIES)
	    && (Dvar_GetInt(cl_paused) || Com_SessionMode_CanPauseZombiesGame()))
		return;
	const ScreenPlacement *scrPlace = ScrPlace_GetView(localClientNum);
	const char *s = UI_SafeTranslateString("CGAME_CONNECTIONINTERUPTED");
	Font_s *font = UI_GetFontHandle(scrPlace, UI_FONT_DEFAULT, 0.5f);
	const int w = UI_TextWidth(localClientNum, s, 0, font, 0.5f);
	UI_DrawText(scrPlace, s, 0x7FFFFFFF, font, static_cast<float>((640 - w) / 2), 100.0f, 0, 0, 0.5f, colorWhite, 3,
	            LOCAL_CLIENT_0);
	Material *material = Material_RegisterHandle("net_new_animation", 7, true, -1);
	UI_DrawHandlePic(scrPlace, 288.0f, 320.0f, 64.0f, 64.0f, 0, 0, colorWhite, material);
}
#endif
