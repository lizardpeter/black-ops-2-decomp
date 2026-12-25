// client/cl_input.cpp, enhanced, for the campaign: the mouse turns the view as in the other modes (P0002, B0017,
// B0018): raw counts, m_sens in MW2019 units, angles in double precision; and what later counts will do to it is
// published for the late latch (P0165). enhanced/client/cl_input.cpp has the reasons.
//
// The campaign's CL_MouseMove (140193760) takes the same steps as Store MP's (1401930F0). What differs is where
// clientActive_t and usercmd_s keep things, WEAPON_DEPLOYED's number, and an aim assist lerp of its own; the campaign
// has no demo playback to except. The layouts here are only the fields this function uses.
#if defined(T6_STORE) && defined(T6_STORE_SP)
#define T6_SOURCE "client/cl_input.cpp"

#include "aim_assist/aim_assist.h"
#include "client/client.h"
#include "enhanced/camera_latch.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_gamepad.h"
#include "win32/win_local.h"

#include <math.h>

namespace
{
template <typename T> T &At(void *base, int offset)
{
	return *reinterpret_cast<T *>(static_cast<char *>(base) + offset);
}

// clientActive_t in the campaign
enum
{
	CL_PS = 0xB8,
	CL_FOV_SCALE = 0x1C44,
	CL_MAX_PITCH_SPEED = 0x1C48,
	CL_MAX_YAW_SPEED = 0x1C4C,
	CL_VIEWANGLES = 0x1CC0,
	PS_PM_TYPE = 0x4,
	PS_PM_FLAGS = 0xC,
	PS_OTHER_FLAGS = 0x18,
	PS_EFLAGS2 = 0x100,
	PS_WEAPONSTATE = 0x178,
	PS_LINK_FLAGS = 0x404,
	CAMPAIGN_WEAPON_DEPLOYED = 0x2B,
	CAMPAIGN_WEAPON_MELEE_FIRST = 0x37,  // three states aim assist leaves automatic melee out of
};

// usercmd_s in the campaign
struct CampaignCmd
{
	int serverTime;
	int buttons[2];
	unsigned char unknownC[0x24 - 0xC];
	signed char forwardmove;
	signed char rightmove;
	signed char upmove;
	signed char pitchmove;
	signed char yawmove;
	unsigned char unknown29[0x2E - 0x29];
	short meleeChargeYaw;
	unsigned char meleeChargeDist;
	unsigned char unknown31[0x40 - 0x31];
};
static_assert(sizeof(CampaignCmd) == 0x40, "usercmd_s (campaign)");
static_assert(__builtin_offsetof(CampaignCmd, meleeChargeYaw) == 0x2E, "usercmd_s.meleeChargeYaw (campaign)");

struct CampaignAimOutput
{
	float pitch;
	float yaw;
	float meleeChargeYaw;
	unsigned char meleeChargeDist;
	unsigned char room[0x20 - 0xD];
};

const double DEGREES_PER_COUNT = 0.0066;  // MW2019's, per unit of m_sens
const double ORIGINAL_YAW = 0.022;        // the default m_yaw the moves are scaled to

double s_viewAngles[2];
float s_viewAnglesWritten[2];

double ViewAngle(clientActive_t *cl, int axis)
{
	const float now = At<float>(cl, CL_VIEWANGLES + 4 * axis);
	if (!(now == s_viewAnglesWritten[axis]))
		s_viewAngles[axis] = now;
	return s_viewAngles[axis];
}

void SetViewAngle(clientActive_t *cl, int axis, double angle)
{
	s_viewAngles[axis] = angle;
	s_viewAnglesWritten[axis] = (float)angle;
	At<float>(cl, CL_VIEWANGLES + 4 * axis) = s_viewAnglesWritten[axis];
}

void WrapViewYaw(clientActive_t *cl)
{
	double yaw = ViewAngle(cl, 1);
	if (yaw >= 180.0 || yaw < -180.0)
	{
		yaw = fmod(yaw, 360.0);
		if (yaw >= 180.0)
			yaw -= 360.0;
		else if (yaw < -180.0)
			yaw += 360.0;
		SetViewAngle(cl, 1, yaw);
	}
}

signed char ClampChar(int v)
{
	return (signed char)(v < -128 ? -128 : v > 127 ? 127 : v);
}

float Min127(float v)
{
	return v > 127.0f ? 127.0f : v;
}

double Limit(double turn, float cap, bool linked)
{
	if (linked && !(cap > 0.0f && cap <= 360.0f))
		cap = 360.0f;
	if (!(cap > 0.0f))
		return turn;
	const double limit = (double)frame_msec * cap * 0.001;
	return turn > limit ? limit : turn < -limit ? -limit : turn;
}
}  // namespace

bool CG_ShouldUpdateViewAngles(LocalClientNum_t localClientNum);
void CL_UpdateAirburstMarkDistance(LocalClientNum_t localClientNum, playerState_s *ps, usercmd_s *cmd,
                                   float forwardmove, float rightmove, float pitchmove, float yawmove,
                                   float moveScale);

extern const dvar_t *cl_freelook;
extern const dvar_t *m_pitch;
extern const dvar_t *m_forward;
extern const dvar_t *m_side;
const dvar_t *m_sens;

T6_GLOBAL clientMouse_t mouseIn;
T6_STATIC kbutton_t playersKb[1][NUM_BUTTONS] T6_AT("", "playersKb");

// 140193760
void CL_MouseMove(LocalClientNum_t localClientNum, usercmd_s *command, float frametime_base)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	CampaignCmd *cmd = reinterpret_cast<CampaignCmd *>(command);
	void *ps = &At<char>(cl, CL_PS);
	if (!frame_msec)
	{
#ifdef T6_EXPLICIT
		CameraLatch_MouseHeld();
#endif
		return;  // the movement waits for the next frame (B0017)
	}
	const float oldPitch = At<float>(cl, CL_VIEWANGLES);
	const float oldYaw = At<float>(cl, CL_VIEWANGLES + 4);
	const float countsX = (float)mouseIn.mouseDx[mouseIn.mouseIndex];
	const float countsY = (float)mouseIn.mouseDy[mouseIn.mouseIndex];
	mouseIn.mouseIndex ^= 1;
	mouseIn.mouseDx[mouseIn.mouseIndex] = 0;
	mouseIn.mouseDy[mouseIn.mouseIndex] = 0;
	if (!m_sens)
		m_sens = _Dvar_RegisterFloat("m_sens", 1.5f, 0.01f, 100.0f, 1,
		                             "Mouse sensitivity in MW2019 units: 0.0066 degrees per count each, at any "
		                             "field of view");
	const float sensitivity = Dvar_GetFloat(m_sens);
	const float pitchScale = Dvar_GetFloat(m_pitch);
	const float pitchSign = pitchScale > 0.0f ? 1.0f : pitchScale < 0.0f ? -1.0f : 0.0f;
	const int pmType = At<int>(ps, PS_PM_TYPE);
	const int pmFlags = At<int>(ps, PS_PM_FLAGS);
	const int otherFlags = At<int>(ps, PS_OTHER_FLAGS);
	const bool viewLocked = (At<int>(ps, PS_EFLAGS2) & EF2_VIEW_LOCKED) != 0;
	const bool deployed = At<int>(ps, PS_WEAPONSTATE) == CAMPAIGN_WEAPON_DEPLOYED;
	const float yawCap = At<float>(cl, CL_MAX_YAW_SPEED);
	const float pitchCap = At<float>(cl, CL_MAX_PITCH_SPEED);
	const kbutton_t *kb = playersKb[localClientNum];
	const bool looks = kb[KB_MLOOK].active || Dvar_GetBool(cl_freelook);
#ifdef T6_EXPLICIT
	{
		const bool follows = g_wv.recenterMouse && !(pmFlags & PMF_FROZEN) && !deployed && !viewLocked &&
			!(otherFlags & POF_NO_MOVE_INPUT) && pmType == PM_NORMAL && !kb[KB_STRAFE].active && looks &&
			!(yawCap > 0.0f) && !(pitchCap > 0.0f);
		const float perCount = (float)(sensitivity * DEGREES_PER_COUNT * 0.017453292519943295);
		const float yaw = fabsf(countsX) * perCount, pitch = fabsf(countsY) * perCount;
		CameraLatch_MouseTurned(follows, -perCount, pitchSign * perCount, yaw > pitch ? yaw : pitch);
	}
#endif
	if ((pmFlags & PMF_FROZEN) || deployed)
		return;
	const double degreesPerCount = (double)sensitivity * DEGREES_PER_COUNT;
	const float mx = countsX * sensitivity * (float)(DEGREES_PER_COUNT / ORIGINAL_YAW);
	float my = countsY * sensitivity * (float)(DEGREES_PER_COUNT / ORIGINAL_YAW);
	if (otherFlags & POF_NO_MOVE_INPUT)
	{
		cmd->forwardmove = 0;
		cmd->rightmove = 0;
		cmd->pitchmove = 0;
		cmd->yawmove = 0;
	}
	else
	{
		if (countsX || countsY)
		{
			int yawMove = 0;
			int pitchMove = 0;
			const bool linked = pmType == PM_NORMAL_LINKED && !(At<unsigned char>(ps, PS_LINK_FLAGS) & 1);
			if (kb[KB_STRAFE].active)
			{
				cmd->rightmove = ClampChar(cmd->rightmove + (int)floorf(Dvar_GetFloat(m_side) * mx + 0.5f));
			}
			else
			{
				SetViewAngle(cl, 1, ViewAngle(cl, 1) - Limit(countsX * degreesPerCount, yawCap, linked));
				yawMove = -(int)Min127(mx);
			}
			if (!looks || kb[KB_STRAFE].active)
			{
				my = Dvar_GetFloat(m_forward) * my;
				cmd->forwardmove = ClampChar(cmd->forwardmove - (int)floorf(my + 0.5f));
			}
			else
			{
				SetViewAngle(cl, 0, ViewAngle(cl, 0) + Limit(countsY * degreesPerCount * pitchSign, pitchCap, linked));
				pitchMove = (int)(Min127(my) * (pitchScale > 0.0f ? 1 : -1));
			}
			cmd->pitchmove = ClampChar(cmd->pitchmove + pitchMove);
			cmd->yawmove = ClampChar(cmd->yawmove + yawMove);
		}
		if (viewLocked)
		{
			At<float>(cl, CL_VIEWANGLES + 4) = oldYaw;
			At<float>(cl, CL_VIEWANGLES) = oldPitch;
			WrapViewYaw(cl);
			return;
		}
	}
	if (!GPad_InUse(localClientNum) && CG_ShouldUpdateViewAngles(localClientNum))
	{
		AimInput aimInput;
		aimInput.deltaTime = frametime_base;
		aimInput.pitch = At<float>(cl, CL_VIEWANGLES);
		aimInput.pitchAxis = 0.0f;
		aimInput.pitchMax = 0.0f;
		aimInput.yaw = At<float>(cl, CL_VIEWANGLES + 4);
		aimInput.yawAxis = 0.0f;
		aimInput.yawMax = 0.0f;
		aimInput.forwardAxis = 0.0f;
		aimInput.rightAxis = 0.0f;
		aimInput.button_bits.array[0] = cmd->buttons[0];
		aimInput.button_bits.array[1] = cmd->buttons[1];
		aimInput.localClientNum = LOCAL_CLIENT_0;
		CampaignAimOutput aimOutput = {aimInput.pitch, aimInput.yaw};
		AimAssistGlobals *aaGlob = &aaGlobArray[LOCAL_CLIENT_0];
		if (aaGlob->initialized)
		{
			AimAssist_UpdateTweakables(&aimInput, LOCAL_CLIENT_0);
			// the campaign's AimAssist_UpdateAdsLerp: its own weapon position, or 1 while a flagged weapon's ads
			// button is down
			At<float>(aaGlob, 0xD4) = At<float>(aaGlob, 0x50);
			if ((At<int>(aaGlob, 0x30) & 0x300) && ((unsigned)cmd->buttons[0] >> 20 & 1))
				At<float>(aaGlob, 0xD4) = 1.0f;
			if ((unsigned)(At<int>(aaGlob, 0x48) - CAMPAIGN_WEAPON_MELEE_FIRST) > 2)
				AimAssist_ApplyAutoMelee(&aimInput, reinterpret_cast<AimOutput *>(&aimOutput));
			aaGlob->prev_button_bits = aimInput.button_bits;
		}
		At<float>(cl, CL_VIEWANGLES) = aimOutput.pitch;
		At<float>(cl, CL_VIEWANGLES + 4) = aimOutput.yaw;
		cmd->meleeChargeYaw = (short)(int)(aimOutput.meleeChargeYaw * 182.04445f);
		cmd->meleeChargeDist = aimOutput.meleeChargeDist;
	}
	WrapViewYaw(cl);
	CL_UpdateAirburstMarkDistance(localClientNum, static_cast<playerState_s *>(ps), command, cmd->forwardmove,
	                              cmd->rightmove, cmd->pitchmove, cmd->yawmove, 127.0f);
}
#endif
