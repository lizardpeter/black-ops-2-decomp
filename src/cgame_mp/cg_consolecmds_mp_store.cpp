// cgame_mp/cg_consolecmds_mp.cpp and cg_draw_mp.cpp, Store build. Each comment gives the server's address, file and line and
// the Store MP's address.
#ifdef T6_STORE
#include <math.h>
#include <stdlib.h>

#include "cgame/cg_script_store.h"
#include "cgame_mp/cg_draw_mp_store.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

void CG_PlayRumbleOnClient(LocalClientNum_t localClientNum, const char *rumbleName, int entityNum, int rumbleScale, int clientNum,
                           int unknown);  // the Store's parameters; their names, but the first two, are made up

struct shellshock_parms_t;
extern unsigned char bg_shellshockParms[][0x204];  // shellshock_parms_t
int BG_LoadShellShockDvars(const char *name);
void BG_SetShellShockParmsFromDvars(shellshock_parms_t *parms);

// name made up: the two voice commands: for whom the game lets speak, a spectator (the names in the snapshot's flags)
static void VoiceChat(const char *command)
{
	const snapshot_s *snap = cgArray->nextSnap;
	if (!snap || Cmd_Argc() != 2)
		return;
	if (snap->ps.pm_type != 6 && !(snap->ps.otherFlags & 4))
		return;
	Cbuf_AddText(LOCAL_CLIENT_0, va(command, Cmd_Argv(1)));
}

// 0042E070  cgame_mp/cg_consolecmds_mp.cpp:165 (1400CF0B0): "cg_shellshock <duration> <filename?>", to try one
void CG_ShellShock_f()
{
	if (!cgArray || !cgArray->nextSnap)
		return;
	if (Cmd_Argc() != 2 && (Cmd_Argc() != 3 || !BG_LoadShellShockDvars(Cmd_Argv(2))))
		return;
	const float seconds = static_cast<float>(atof(Cmd_Argv(1)));
	cg_t *cgameGlob = cgArray;
	const int duration = static_cast<int>(floorf(seconds * 1000.0f + 0.5f));
	BG_SetShellShockParmsFromDvars(reinterpret_cast<shellshock_parms_t *>(bg_shellshockParms[0]));
	cgameGlob->testShock.duration = duration;
	cgameGlob->testShock.time = cgameGlob->time;
}

// 0042E200  cgame_mp/cg_consolecmds_mp.cpp:260 (1400CF4D0)
void CG_VoiceChat_f()
{
	VoiceChat("cmd vsay %s\n");
}

// 0042E270  cgame_mp/cg_consolecmds_mp.cpp:289 (1400CF550)
void CG_TeamVoiceChat_f()
{
	VoiceChat("cmd vsay_team %s\n");
}

// 0042E2E0  cgame_mp/cg_consolecmds_mp.cpp:319 (1400CF5D0)
void CG_PlayRumble_f()
{
	if (cgArray && cgArray->nextSnap && Cmd_Argc() == 2)
		CG_PlayRumbleOnClient(LOCAL_CLIENT_0, Cmd_Argv(1), 0, 1, cgArray->nextSnap->ps.clientNum, 0);
}

// ---- the screen's effects -----------------------------------------------------------------------------------------------

extern const dvar_t *r_flameFX_FPS;
extern const dvar_t *r_flameFX_magnitude;
extern const dvar_t *r_flameFX_distortionScaleFactor;
extern const dvar_t *r_flameFX_fadeDuration;

// name made up: CG_SetupFlameFX and CG_SetupElectrifiedFX but for the effect they work on, both by the flames' dvars
static void SetupScreenFx(ScreenFx *fx, int enable)
{
	if (enable)
	{
		fx->enabled = true;
		fx->duration = 0;
		fx->distortionMagnitude = Dvar_GetFloat(r_flameFX_magnitude);
		// Dvar_GetVec2, inlined
		fx->distortionScale.x = r_flameFX_distortionScaleFactor ? r_flameFX_distortionScaleFactor->current.vector[0] : 0.0f;
		fx->distortionScale.y = r_flameFX_distortionScaleFactor ? r_flameFX_distortionScaleFactor->current.vector[1] : 0.0f;
		fx->frameRate = static_cast<float>(Dvar_GetInt(r_flameFX_FPS));
	}
	else if (!fx->duration)
	{
		fx->startMSec = cgArray->time;
		fx->currentTime = cgArray->time;
		fx->duration = static_cast<int>(Dvar_GetFloat(r_flameFX_fadeDuration) * 1000.0f);
	}
}

// (14016EAA0)
void CG_SetupFlameFX(LocalClientNum_t, int enable)
{
	SetupScreenFx(&cgArray->refdef.flameFx, enable);
}

// (14016EC20)
void CG_SetupElectrifiedFX(LocalClientNum_t, int enable)
{
	SetupScreenFx(&cgArray->refdef.electrifiedFx, enable);
}

// 00437340  cgame_mp/cg_draw_mp.cpp:976 (1400D4F40)
void CG_ClearElectrified(LocalClientNum_t localClientNum)
{
	s_screenElectrified[localClientNum].startTime = 0;
	s_screenElectrified[localClientNum].endTime = 0;
	s_screenElectrified[localClientNum].localClientNum = Com_LocalClients_GetPrimary();
	CG_SetupElectrifiedFX(localClientNum, 0);
}

// 00437650  cgame_mp/cg_draw_mp.cpp:1067 (1400D50A0)
void CG_ClearBurn(LocalClientNum_t localClientNum)
{
	s_screenBurn[localClientNum].startTime = 0;
	s_screenBurn[localClientNum].endTime = 0;
	s_screenBurn[localClientNum].localClientNum = Com_LocalClients_GetPrimary();
	CG_SetupFlameFX(localClientNum, 0);
}

// 00437390  cgame_mp/cg_draw_mp.cpp:992 (1400D4FE0): from the blur there is to endBlur, unless a more important one is on
void CG_Blur(LocalClientNum_t localClientNum, int time, float endBlur, BlurTime timeType, BlurPriority priority)
{
	ScreenBlur &blur = s_screenBlur[localClientNum];
	if (blur.priority > priority)
		return;
	const int now = timeType == BLUR_TIME_ABSOLUTE ? Sys_Milliseconds() : cgArray->time;
	blur.timeStart = now;
	blur.timeEnd = now + time;
	blur.start = cgArray->refdef.blurRadius;
	blur.end = endBlur;
	blur.time = timeType;
	blur.priority = priority;
}
#endif
