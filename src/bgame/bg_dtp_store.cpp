// bgame/bg_dtp.cpp (CoDMPServer_PC: bg_dtp.obj)
//
// The dive to prone. So far its end and what it lets the player do afterwards, Store builds.
#ifdef T6_STORE

#include "bgame/bg_pmove_store.h"
#include "universal/dvar.h"

extern const dvar_t *dtp;
extern const dvar_t *dtp_new_trajectory;
extern const dvar_t *dtp_post_move_pause;

// 0092F910  bg_dtp.cpp:140 (1406108E0)
void Dtp_Interrupt(pmove_t *pm)
{
	pm->ps->pm_flags &= ~PMF_DTP;
	pm->ps->jumpTime = 0;
	pm->ps->velocity.x = 0.0f;
	pm->ps->velocity.y = 0.0f;
	pm->ps->velocity.z = 0.0f;
	pm->ps->lastDtpEnd = pm->cmd.serverTime - (int)Dvar_GetFloat(dtp_post_move_pause) - 1;
	if (pm->ps->lastDtpEnd < 0)
		pm->ps->lastDtpEnd = 0;
	pm->ps->sprintButtonUpRequired = 0;
}

// 0092FB70  bg_dtp.cpp:235 (140610C50): false during the pause after a dive. Water ends a dive, unless the player is
// still on the way up.
int Dtp_CanMove(pmove_t *pm)
{
	if (Dvar_GetBool(dtp) && (pm->ps->pm_flags & PMF_DTP) && pm->ps->waterlevel > 0)
	{
		if (!Dvar_GetBool(dtp_new_trajectory) || pm->ps->velocity.z <= 0.0f)
			Dtp_Interrupt(pm);
	}
	if (Dvar_GetBool(dtp) && !(pm->ps->pm_flags & PMF_DTP) && pm->ps->lastDtpEnd)
	{
		if ((float)(pm->cmd.serverTime - pm->ps->lastDtpEnd) < Dvar_GetFloat(dtp_post_move_pause))
			return 0;
	}
	return 1;
}
#endif
