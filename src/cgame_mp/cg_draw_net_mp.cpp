// cgame_mp/cg_draw_net_mp.cpp (CoDMPServer_PC: cg_draw_net_mp.obj)
//
// The network warnings drawn over the game. So far "Connection interrupted".
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\cgame_mp\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "cg_draw_net_mp.cpp"
#define T6_SOURCE "cgame_mp/cg_draw_net_mp.cpp"

#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "gfx_d3d/r_font.h"
#include "ui/ui.h"
#include "universal/dvar.h"

#include "t6_assert.h"

extern const dvar_t *cl_paused;  // qcommon/common.cpp
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);

// 0043DAF0  cgame_mp/cg_draw_net_mp.cpp:155
// Store MP 1400DA680, ZM 1400DC640 (the Store adds the renderScreen test).
// "Connection interrupted" and the network icon, while the server has acknowledged none of the commands still in the
// 128-command ring: the oldest one's time is past the last acknowledged command's (the next snapshot's commandTime)
// and not past the cgame's time (after a map_restart the ring can hold commands from later). Not while the server
// restarts, a demo plays or the host migrates, nor in a paused Zombies game. B0001: the ring holds one command per
// client frame, so this measures frames, not time.
void CG_DrawDisconnect(LocalClientNum_t localClientNum)
{
	if (CL_IsServerRestarting(localClientNum) || Demo_IsPlaying()
	    || CL_GetLocalClientMigrationState(localClientNum) != CMSTATE_INACTIVE)
		return;
	cg_t *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
#ifdef T6_STORE
	if (cgameGlob->renderScreen)
		return;
#endif
	usercmd_s cmd;
	CL_GetUserCmd(localClientNum, CL_GetCurrentCmdNumber(localClientNum) - 127, &cmd);
	if (cmd.serverTime <= cgameGlob->nextSnap->ps.commandTime || cmd.serverTime > cgameGlob->time)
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
