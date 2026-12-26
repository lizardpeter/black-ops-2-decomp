// cgame/cg_sound.cpp. The Store folds CG_SubtitlePrint (004B6430) and CL_SubtitlePrint (004F07D0)
// into the sound thread's length notification in MP and Zombies.
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "cgame_mp/cg_local_mp.h"
#include "universal/dvar.h"

extern int com_errorEntered;
extern const dvar_t *cg_subtitleWidthStandard;
extern const dvar_t *cg_subtitleWidthWidescreen;
extern const dvar_t *loc_warnings;
extern const dvar_t *loc_warningsAsErrors;
const char *SE_GetString_FastFile(const char *psPackageAndStringReference);
char *va(const char *format, ...);
void CL_ConsolePrint(LocalClientNum_t localClientNum, int channel, const char *txt, int duration, int pixelWidth, int flags);

static_assert(__builtin_offsetof(cgs_t, viewAspect) == 0x10 && __builtin_offsetof(ClientGameState, flags) == 0,
              "subtitle viewport and client flags");

// 004B6520:488 / 14015EB60 / 140161CE0
void CG_SubtitleSndLengthNotify(int msec, const char *lengthNotifyData)
{
	if (!msec || com_errorEntered || !cgArray || !lengthNotifyData)
		return;
	const auto localClientNum = primaryLocalClient;
	if (localClientNum == INVALID_LOCAL_CLIENT || !(clientGameStates[localClientNum].flags & 1))
		return;
	const dvar_t *width = cgsArray->viewAspect <= 4.0f / 3.0f ? cg_subtitleWidthStandard : cg_subtitleWidthWidescreen;
	const int lineWidth = Dvar_GetInt(width);

	const char *subtitle = lengthNotifyData;
	if (subtitle[0] && subtitle[1] && subtitle[0] != '^')  // SEH_StringEd_GetString (007030E0)
	{
		if (const char *translation = SE_GetString_FastFile(subtitle))
			subtitle = translation;
		else if (Dvar_GetBool(loc_warnings))
		{
			if (Dvar_GetBool(loc_warningsAsErrors))
				Com_Error(ERR_LOCALIZATION, "Could not translate subtitle text: \"%s\"", subtitle);
			subtitle = va("^1UNLOCALIZED(^7%s^1)^7", subtitle);
		}
	}
	// B0756: the three-second minimum is a constant here, replacing the server's cg_subtitleMinTime.
	CL_ConsolePrint(localClientNum, 5, subtitle, msec <= 3000 ? 3000 : msec, lineWidth, 0);
}
#endif
