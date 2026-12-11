// cgame/cg_draw_debug.cpp (CoDMPServer_PC: cg_draw_debug.obj)
//
// The debug text in the screen's corners. So far the changelist warning.
#define T6_SOURCE "cgame/cg_draw_debug.cpp"

#include "cgame/cg_local.h"
#include "client_mp/party.h"
#include "gfx_d3d/r_font.h"
#include "ui/ui.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

bool G_ExitAfterConnectPaths();
float CG_GetCornerDebugPrintScale_X();
float CG_CornerDebugPrint(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, float posX, float posY,
                          float labelWidth, const char *text, const char *label, const vec4_t &color, Font_s *font);
int Com_GetChangelist();
#ifdef T6_STORE
// cgMedia.smallDevFont: the Store's cgMedia_t isn't mapped yet, so its font is named on its own (140D771D0)
extern Font_s *store_smallDevFont;
#define CG_SMALL_DEV_FONT store_smallDevFont
#else
extern const dvar_t *cg_debugInfoCornerOffset;
void Dvar_GetVec2(const dvar_t *dvar, vec2_t &result);
Font_s *CL_RegisterFont(const char *fontName, int imageTrack);
#define CG_SMALL_DEV_FONT cgMedia.smallDevFont
#endif

// 00430A40  cgame/cg_draw_debug.cpp:3685 (inlined in the Store's CL_DrawScreen, 1401BC660)
// In red at the top right: the lobby's and the party's host changelists, where they're further from ours than
// party_maxChangeListDiff.
void CG_DrawChangelistMismatch(LocalClientNum_t localClientNum)
{
	if (G_ExitAfterConnectPaths())
		return;
	if (!CG_SMALL_DEV_FONT)
	{
#ifdef T6_STORE
		CG_SMALL_DEV_FONT = R_RegisterFont("fonts/smallDevFont", 1);  // CL_RegisterFont inlined
#else
		CG_SMALL_DEV_FONT = CL_RegisterFont("fonts/smallDevFont", 1);
#endif
		if (!CG_SMALL_DEV_FONT)
			return;
	}
	Font_s *const font = CG_SMALL_DEV_FONT;
	float y = 0.0f;
	const float scale = CG_GetCornerDebugPrintScale_X();
	const float labelWidth = (float)R_TextWidth(localClientNum, "wwwwwwww", 0, font) * scale;
#ifdef T6_STORE
	// the Store has no cg_debugInfoCornerOffset
	const float x = scrPlaceFull.virtualViewableMax[0] - scrPlaceFull.virtualViewableMin[0];
#else
	vec2_t offset;
	Dvar_GetVec2(cg_debugInfoCornerOffset, offset);
	const float x = scrPlaceFull.virtualViewableMax[0] - scrPlaceFull.virtualViewableMin[0] + offset.v[0];
#endif
	if (Party_ShouldDisplayChangelistWarning(&g_lobbyData))
		y = CG_CornerDebugPrint(localClientNum, &scrPlaceFull, x, 0.0f, labelWidth,
		                        va("c: %i s: %i", Com_GetChangelist(), g_lobbyData.hostChangelist), " LOBBY", colorRed,
		                        CG_SMALL_DEV_FONT);
	if (Party_ShouldDisplayChangelistWarning(&g_partyData))
		CG_CornerDebugPrint(localClientNum, &scrPlaceFull, x, y, labelWidth,
		                    va("c: %i s: %i", Com_GetChangelist(), g_partyData.hostChangelist), " PARTY", colorRed,
		                    CG_SMALL_DEV_FONT);
}
