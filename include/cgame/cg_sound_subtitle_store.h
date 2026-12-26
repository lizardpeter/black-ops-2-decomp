// CG_SubtitlePrint (004B6430), shared by the Store notification paths.
#pragma once
#ifdef T6_STORE
#include "cgame_mp/cg_local_mp.h"
#include "universal/dvar.h"

extern int com_errorEntered;
extern const dvar_t *cg_subtitleWidthStandard;
extern const dvar_t *cg_subtitleWidthWidescreen;

static_assert(__builtin_offsetof(cgs_t, viewAspect) == 0x10 && __builtin_offsetof(ClientGameState, flags) == 0,
              "subtitle viewport and client flags");

inline bool CG_SubtitleSettings(int msec, const char *lengthNotifyData, LocalClientNum_t &localClientNum, int &lineWidth)
{
	if (!msec || com_errorEntered || !cgArray || !lengthNotifyData)
		return false;
	localClientNum = primaryLocalClient;
	if (localClientNum == INVALID_LOCAL_CLIENT || !(clientGameStates[localClientNum].flags & 1))
		return false;
	const dvar_t *width = cgsArray->viewAspect <= 4.0f / 3.0f ? cg_subtitleWidthStandard : cg_subtitleWidthWidescreen;
	lineWidth = Dvar_GetInt(width);
	return true;
}

#ifdef T6_STORE_SP
void CL_SubtitlePrint(LocalClientNum_t localClientNum, const char *txt, int duration, int pixelWidth);

// 1404F9747: Campaign inlines the notification into SND_NotifyProcess.
inline void CG_SubtitleSndLengthNotify(int msec, const char *lengthNotifyData)
{
	LocalClientNum_t localClientNum;
	int lineWidth;
	if (CG_SubtitleSettings(msec, lengthNotifyData, localClientNum, lineWidth))
		CL_SubtitlePrint(localClientNum, lengthNotifyData, msec <= 3000 ? 3000 : msec, lineWidth);  // B0728
}
#else
void CG_SubtitleSndLengthNotify(int msec, const char *lengthNotifyData);
#endif
#endif
