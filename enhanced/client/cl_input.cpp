// enhanced/client/cl_input.cpp: mouse look without acceleration or smoothing (P0002; B0017, B0018), in MW2019's
// units (P0003).
//
// CL_MouseMove as in the Store build (src/client/cl_input.cpp, its T6_STORE branches), with these changes:
// - MW2019 sensitivity (P0003): one count turns the view by m_sens * 0.0066 degrees, at any field of view, hip fire
//   and aiming down sights alike. The profile's sensitivity (the menu's slider), the cgame's FOV scale, m_yaw and
//   m_pitch's size have no effect; m_pitch's sign still inverts the pitch (the menu's option), and 0 still stops it.
//   The moves the mouse makes with +strafe or without free look, and the commands' pitchmove and yawmove, use the
//   counts scaled as the original's at m_yaw 0.022 (m_sens * 0.3).
// - The view angles are kept in double precision between calls (P0003), so the same movement over more frames
//   (higher polling rates and frame rates) gives the same angle. Anything else that changes them (spawning, the
//   cgame's limits, aim assist) is picked up the next time.
// - No acceleration (P0002): cl_mouseAccel has no effect.
// - No smoothing (P0002): CL_GetMouseMovement takes this frame's movement only; m_filter has no effect.
// - A frame of 0 ms (possible at 1000 FPS and above) keeps the movement for the next frame, where the original took
//   it and dropped it (B0017).
// - The yaw is brought back within [-180, 180) at the end, so its precision doesn't wear down after many turns the
//   same way (B0018); the commands' angles are the same, since a short angle wraps at 360.
// The rest (turn caps, strafing with +strafe, aim assist's auto-melee, the airburst sight) is as the original.
//
// IN_Stance_Up releases the KB_DOWN the stance key held while driving (P0057, B0014).
//
// Movement in fixed 5 ms steps at any frame rate (P0095, B0027): see CL_CreateSteps and enhanced/fixed_movement.h.
// With cl_fixedMovement 0: packets to an internet host every 8 ms (P0058, B0137): see CL_ReadyToSendPacket. One command a millisecond where
// nothing is lost by it (P0059, B0141): see CL_CreateNewCommands.
// Store build only.
#ifdef T6_STORE
#define T6_SOURCE "client/cl_input.cpp"

#include "client/client.h"
#include "enhanced/camera_latch.h"
#include "enhanced/exact_weapon_time.h"
#include "enhanced/fixed_movement.h"

#include "aim_assist/aim_assist.h"
#include "bgame/bg_public.h"
#include "demo/demo.h"
#include "game/gamerprofile.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/com_math.h"
#include "universal/dvar.h"
#include "win32/win_gamepad.h"
#include "win32/win_local.h"

#include <math.h>

bool CG_ShouldUpdateViewAngles(LocalClientNum_t localClientNum);
void SetMeleeChargeCmd(const AimOutput *aimOutput, usercmd_s *cmd);
void CL_UpdateAirburstMarkDistance(LocalClientNum_t localClientNum, playerState_s *ps, usercmd_s *cmd,
                                   float forwardmove, float rightmove, float pitchmove, float yawmove,
                                   float moveScale);

extern const dvar_t *cl_freelook;
const dvar_t *m_sens;  // MW2019 units: registered on first use (CL_MouseSensitivity)
extern const dvar_t *m_pitch;
extern const dvar_t *m_forward;
extern const dvar_t *m_side;

T6_GLOBAL clientMouse_t mouseIn;
T6_STATIC kbutton_t playersKb[1][NUM_BUTTONS] T6_AT("", "playersKb");

// This frame's movement and the start of the next frame's; no averaging with the last frame (m_filter).
void CL_GetMouseMovement(clientActive_t *cl, float *mx, float *my)
{
	*mx = (float)mouseIn.mouseDx[mouseIn.mouseIndex];
	*my = (float)mouseIn.mouseDy[mouseIn.mouseIndex];
	mouseIn.mouseIndex ^= 1;
	mouseIn.mouseDx[mouseIn.mouseIndex] = 0;
	mouseIn.mouseDy[mouseIn.mouseIndex] = 0;
}

// MW2019's mouse scale: degrees per count per unit of m_sens
#define MOUSE_DEGREES_PER_COUNT 0.0066
// The original's turn per scaled count at its default m_yaw: the moves and commands take the counts scaled to it
#define MOUSE_ORIGINAL_YAW 0.022

// m_sens, registered the first time the mouse moves the view (the dvar system is up by then). A value the config
// set before that (seta m_sens ...) is kept: registering a dvar that already exists takes its value.
static float CL_MouseSensitivity()
{
	if (!m_sens)
		m_sens = _Dvar_RegisterFloat("m_sens", 1.5f, 0.01f, 100.0f, 1,
		                             "Mouse sensitivity in MW2019 units: 0.0066 degrees per count each, at any "
		                             "field of view");
	return Dvar_GetFloat(m_sens);
}

// The view angles (pitch, yaw) as this file last wrote them, in double precision. A float that differs from the
// one written was changed elsewhere: it is taken as it is.
static double s_viewAngles[2];
static float s_viewAnglesWritten[2];

static double CL_ViewAngle(clientActive_t *cl, int axis)
{
	if (!(cl->viewangles[axis] == s_viewAnglesWritten[axis]))
		s_viewAngles[axis] = cl->viewangles[axis];
	return s_viewAngles[axis];
}

static void CL_SetViewAngle(clientActive_t *cl, int axis, double angle)
{
	s_viewAngles[axis] = angle;
	s_viewAnglesWritten[axis] = (float)angle;
	cl->viewangles[axis] = s_viewAnglesWritten[axis];
}

// The view's yaw back into [-180, 180) by whole turns (B0018): exact, and the commands' short angles don't change,
// since they wrap at 360.
static void CL_WrapViewYaw(clientActive_t *cl)
{
	double yaw = CL_ViewAngle(cl, 1);
	if (yaw >= 180.0 || yaw < -180.0)
	{
		yaw = fmod(yaw, 360.0);  // exact: the remainder of two doubles is representable
		if (yaw >= 180.0)
			yaw -= 360.0;
		else if (yaw < -180.0)
			yaw += 360.0;
		CL_SetViewAngle(cl, 1, yaw);
	}
}

// The Store's /fp:fast forms of these comparisons, as in the faithful CL_MouseMove
#define MOUSE_CAP_OUT_OF_RANGE(cap) (!((cap) > 0.0f && (cap) <= 360.0f))
#define MOUSE_MIN_127(v) ((v) > 127.0f ? 127.0f : (v))

// P0165: what counts arriving after this frame's will do to the view, for the late latch (enhanced/camera_latch.h).
// It turns the camera only where the view follows the mouse freely by the counts alone: not where the game holds the
// view, limits its speed or moves it itself, nor while a menu or the console has the mouse.
static void CL_PublishMouseView(const clientActive_t *cl, LocalClientNum_t localClientNum, float countsX, float countsY,
                                float sensitivity)
{
#ifdef T6_EXPLICIT
	const playerState_s &ps = cl->snap.ps;
	const kbutton_t *kb = playersKb[localClientNum];
	const bool follows = g_wv.recenterMouse && !(ps.pm_flags & PMF_FROZEN) && ps.weaponstate != WEAPON_DEPLOYED &&
		!(ps.otherFlags & POF_NO_MOVE_INPUT) && !(ps.eFlags2 & EF2_VIEW_LOCKED) && !Demo_IsPlaying() &&
		ps.pm_type != PM_NORMAL_LINKED && ps.pm_type < PM_INTERMISSION && !kb[KB_STRAFE].active &&
		(kb[KB_MLOOK].active || Dvar_GetBool(cl_freelook)) && !(cl->cgameMaxYawSpeed > 0.0f) && !(cl->cgameMaxPitchSpeed > 0.0f);
	const float pitchScale = Dvar_GetFloat(m_pitch);
	const float perCount = (float)(sensitivity * MOUSE_DEGREES_PER_COUNT * 0.017453292519943295);
	const float yaw = fabsf(countsX) * perCount, pitch = fabsf(countsY) * perCount;
	CameraLatch_MouseTurned(follows, -perCount, pitchScale > 0.0f ? perCount : pitchScale < 0.0f ? -perCount : 0.0f,
	                        yaw > pitch ? yaw : pitch);
#endif
	(void)cl, (void)localClientNum, (void)countsX, (void)countsY, (void)sensitivity;
}

void CL_MouseMove(LocalClientNum_t localClientNum, usercmd_s *cmd, float frametime_base)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	float oldYaw = cl->viewangles.y;
	float oldPitch = cl->viewangles.x;
	if (!frame_msec)
	{
#ifdef T6_EXPLICIT
		CameraLatch_MouseHeld();
#endif
		return;  // the movement waits for the next frame (B0017)
	}
	float countsX;
	float countsY;
	CL_GetMouseMovement(cl, &countsX, &countsY);
	float sensitivity = CL_MouseSensitivity();
	CL_PublishMouseView(cl, localClientNum, countsX, countsY, sensitivity);
	if (cl->snap.ps.pm_flags & PMF_FROZEN)
		return;
	if (cl->snap.ps.weaponstate == WEAPON_DEPLOYED)
		return;
	double degreesPerCount = (double)sensitivity * MOUSE_DEGREES_PER_COUNT;
	float scale = sensitivity * (float)(MOUSE_DEGREES_PER_COUNT / MOUSE_ORIGINAL_YAW);
	float mx = countsX * scale;
	float my = countsY * scale;
	if ((cl->snap.ps.otherFlags & POF_NO_MOVE_INPUT) && !Demo_IsPlaying())
	{
		cmd->forwardmove = 0;
		cmd->rightmove = 0;
		cmd->pitchmove = 0;
		cmd->yawmove = 0;
	}
	else
	{
		if (mx < 0.0f || mx > 0.0f || my < 0.0f || my > 0.0f)
		{
			kbutton_t *kb = playersKb[localClientNum];
			int yawMove = 0;
			int pitchMove = 0;
			bool bLinkedView = cl->snap.ps.pm_type == PM_NORMAL_LINKED && !(cl->snap.ps.linkFlags & 1);
			if (kb[KB_STRAFE].active)
			{
				float side = Dvar_GetFloat(m_side) * mx;
				cmd->rightmove = ClampChar(cmd->rightmove + (int)floorf(side + 0.5f));
			}
			else
			{
				double yaw = countsX * degreesPerCount;
				float cap = cl->cgameMaxYawSpeed;
				if (bLinkedView && MOUSE_CAP_OUT_OF_RANGE(cap))
					cap = 360.0f;
				if (cap > 0.0f)
				{
					double limit = (double)frame_msec * cap * 0.001;  // a limit the game sets (vehicles, turrets)
					yaw = yaw > limit ? limit : yaw < -limit ? -limit : yaw;
				}
				CL_SetViewAngle(cl, 1, CL_ViewAngle(cl, 1) - yaw);
				yawMove = -(int)MOUSE_MIN_127(mx);
			}
			if ((!kb[KB_MLOOK].active && !Dvar_GetBool(cl_freelook)) || kb[KB_STRAFE].active)
			{
				my = Dvar_GetFloat(m_forward) * my;
				cmd->forwardmove = ClampChar(cmd->forwardmove - (int)floorf(my + 0.5f));
			}
			else
			{
				float pitchScale = Dvar_GetFloat(m_pitch);  // its sign: inverted (the menu's option), or 0: no pitch
				double pitch = countsY * degreesPerCount * (pitchScale > 0.0f ? 1.0 : pitchScale < 0.0f ? -1.0 : 0.0);
				float cap = cl->cgameMaxPitchSpeed;
				if (bLinkedView && MOUSE_CAP_OUT_OF_RANGE(cap))
					cap = 360.0f;
				if (cap > 0.0f)
				{
					double limit = (double)frame_msec * cap * 0.001;
					pitch = pitch > limit ? limit : pitch < -limit ? -limit : pitch;
				}
				CL_SetViewAngle(cl, 0, CL_ViewAngle(cl, 0) + pitch);
				int sign = pitchScale > 0.0f ? 1 : -1;
				pitchMove = (int)(MOUSE_MIN_127(my) * sign);
			}
			cmd->pitchmove = ClampChar(cmd->pitchmove + pitchMove);
			cmd->yawmove = ClampChar(cmd->yawmove + yawMove);
		}
		if (!Demo_IsPlaying() && (cl->snap.ps.eFlags2 & EF2_VIEW_LOCKED))
		{
			cl->viewangles.y = oldYaw;
			cl->viewangles.x = oldPitch;
			CL_WrapViewYaw(cl);
			return;
		}
	}
	if (!GPad_InUse(localClientNum) && CG_ShouldUpdateViewAngles(localClientNum))
	{
		AimInput aimInput;
		aimInput.deltaTime = frametime_base;
		aimInput.pitch = cl->viewangles.x;
		aimInput.pitchAxis = 0.0f;
		aimInput.pitchMax = 0.0f;
		aimInput.yaw = cl->viewangles.y;
		aimInput.yawAxis = 0.0f;
		aimInput.yawMax = 0.0f;
		aimInput.forwardAxis = 0.0f;
		aimInput.rightAxis = 0.0f;
		aimInput.button_bits = cmd->button_bits;
		aimInput.localClientNum = LOCAL_CLIENT_0;
		AimOutput aimOutput;
		AimAssist_UpdateMouseInput(&aimInput, &aimOutput);
		cl->viewangles.x = aimOutput.pitch;
		cl->viewangles.y = aimOutput.yaw;
		SetMeleeChargeCmd(&aimOutput, cmd);
	}
	CL_WrapViewYaw(cl);  // after aim assist, which may turn the view too
	CL_UpdateAirburstMarkDistance(localClientNum, &cl->snap.ps, cmd, cmd->forwardmove, cmd->rightmove,
	                              cmd->pitchmove, cmd->yawmove, 127.0f);
}

void IN_KeyUp(kbutton_t *b, int k, unsigned int time);
bool CG_IsSprinting(LocalClientNum_t localClientNum);

// 004EB730  client/cl_input.cpp:735 (Store MP 140192940, ZM 140195EB0)
// P0057 (B0014): pressed while driving, the stance key holds KB_DOWN (IN_Stance_Down, inlined in the Store's command
// switch), but the original's release let go of KB_VEHICLEMOVEDOWN, so KB_DOWN stayed held: the vehicle kept
// descending, and once out of it every stance change was ignored (IN_IsTempStanceKeyActive) until a key bound to
// +movedown was pressed and released. The release now lets go of the KB_DOWN this key holds, driving or not (the
// player may have left the vehicle with the key down), and then, driving, returns as before. Released by a key that
// doesn't hold KB_DOWN, this is the original (KB_VEHICLEMOVEDOWN is still released while driving, as the original).
void IN_Stance_Up(LocalClientNum_t localClientNum, int key, unsigned int time)
{
	if (CL_GetLocalClientConnectionState(localClientNum) < CA_CONNECTED)
		return;
	kbutton_t *kb = playersKb[localClientNum];
	IN_KeyUp(&kb[KB_STANCE], key, time);
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	if (key != 0 && (kb[KB_DOWN].down[0] == key || kb[KB_DOWN].down[1] == key))
		IN_KeyUp(&kb[KB_DOWN], key, time);
	if (cl->snap.ps.eFlags & EF_VEHICLE_DRIVER)
	{
		IN_KeyUp(&kb[KB_VEHICLEMOVEDOWN], key, time);
		return;
	}
	if (kb[KB_PRONE].active || kb[KB_DOWN].active)
		return;
	if (CG_IsSprinting(localClientNum))
	{
		cl->stance = CL_STANCE_CROUCH;
		cl->stanceHeld = false;
	}
	if (cl->stanceHeld && cl->stancePosition == CL_STANCE_CROUCH)
		cl->stance = CL_STANCE_STAND;
	cl->stanceHeld = false;
}

void CL_WritePacket(LocalClientNum_t localClientNum);
usercmd_s CL_CreateCmd(LocalClientNum_t localClientNum);
void MSG_SetDefaultUserCmd(playerState_s *ps, usercmd_s *cmd);

// The buttons that hold a state rather than a press: the stance (CL_AddCurrentStanceToCmd sets and clears them).
static const unsigned int stanceButtons[2] = {(0x80000000u >> BUTTON_PRONE) | (0x80000000u >> BUTTON_CROUCH) |
                                                  (0x80000000u >> BUTTON_STANCE_KEY),
                                              0};

// P0096: tells a host that counts weapon delays exactly to do so for this command (enhanced/exact_weapon_time.h). The
// prediction runs the same command, so it counts the same way.
static void MarkExactWeaponTime(const clientActive_t *cl, usercmd_s *cmd)
{
	if (cl->snap.ps.otherFlags & POF_EXACT_WEAPON_TIME)
		cmd->button_bits.setBit(BUTTON_EXACT_WEAPON_TIME);
}

// 004EF7A0  client/cl_input.cpp:2905 (Store MP 1401954D0, ZM 140198B20)
// P0059 (B0141): a frame in the same millisecond as the last command replaces it instead of adding another, when
// nothing is lost by that. Above 1000 FPS the original made several commands with the same serverTime; the server
// runs only the first (SV_UserMove: a later serverTime than the last run), so the newer input of the others reached
// it a millisecond later, in the next command, and they filled packets toward CL_WritePacket's cap of 32. Every
// frame still makes a command (the view turns every frame). It replaces the last one if that has the same
// serverTime, hasn't been sent, and holds no press the new one lacks (a key tapped and released within the
// millisecond: its command is kept so the tap reaches the server, as in the original); stance buttons are a state,
// the newest wins. The server then runs the latest input of each millisecond, and there is one command a
// millisecond. Anything else (another millisecond, a sent command, a released tap, still connecting, a host
// migration) is the original.
static void CL_CreateFrameCommand(LocalClientNum_t localClientNum)
{
	if (CL_GetLocalClientConnectionState(localClientNum) < CA_PRIMED)
		return;
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	cl->cmdNumber = (int)((unsigned int)cl->cmdNumber + 1u);  // wrapping, as the original's add
	int cmdNum = cl->cmdNumber & 0x7F;
	if (CL_GetLocalClientMigrationState(localClientNum) != CMSTATE_INACTIVE &&
	    CL_GetLocalClientMigrationState(localClientNum) != CMSTATE_NEWHOSTCONNECT)
	{
		// the host is migrating: send a neutral command
		MSG_SetDefaultUserCmd(&cl->snap.ps, &cl->cmds[cmdNum]);
		return;
	}
	usercmd_s cmd = CL_CreateCmd(localClientNum);
	MarkExactWeaponTime(cl, &cmd);
	usercmd_s *last = &cl->cmds[((unsigned int)cl->cmdNumber - 1u) & 0x7F];
	if (CL_GetLocalClientConnectionState(localClientNum) == CA_ACTIVE && cmd.serverTime == last->serverTime)
	{
		const clientConnection_t *clc = CL_GetLocalClientConnection(localClientNum);
		const int sentUpTo = cl->outPackets[((unsigned)clc->netchan.outgoingSequence - 1u) & cl->packetBackupMask].p_cmdNumber;
		bool keepsPresses = true;
		for (int i = 0; i < 2; ++i)
			if ((unsigned int)last->button_bits.array[i] & ~(unsigned int)cmd.button_bits.array[i] & ~stanceButtons[i])
				keepsPresses = false;
		// wrapping like the command numbers (CL_WritePacket counts them by difference): sent if not after sentUpTo
		const int unsent = (int)((unsigned int)cl->cmdNumber - 1u - (unsigned int)sentUpTo);
		if (unsent > 0 && keepsPresses)
		{
			cl->cmdNumber = (int)((unsigned int)cl->cmdNumber - 1u);
			*last = cmd;
			return;
		}
	}
	cl->cmds[cmdNum] = cmd;
}


// ---- P0095: movement in fixed steps (enhanced/fixed_movement.h) ------------------------------------------------

static const dvar_t *cl_fixedMovement;

bool CL_FixedMovement()
{
	if (!cl_fixedMovement)
		cl_fixedMovement = _Dvar_RegisterBool("cl_fixedMovement", true, 1,
		                                      "Move the player in fixed 5 ms steps at any frame rate, drawn at the frame's "
		                                      "own time; 0: a step a frame, as the original");
	return Dvar_GetBool(cl_fixedMovement);
}

static struct
{
	bool partial;             // the newest command is a partial step
	unsigned int held[2];     // the last frame's buttons
	unsigned int pressed[2];  // every button down in a frame since the last step
	bool fired;               // the trigger was pulled since the last step, looking at firedAngles
	int firedAngles[3];
	int angles[3];            // the newest frame's
} s_steps;

bool CL_HasPartialStep()
{
	return s_steps.partial;
}

const int *CL_NewestAngles()
{
	return s_steps.angles;
}

static void AddCommand(clientActive_t *cl, const usercmd_s *cmd, int serverTime)
{
	cl->cmdNumber = (int)((unsigned int)cl->cmdNumber + 1u);  // wrapping, as the original's add
	usercmd_s *to = &cl->cmds[cl->cmdNumber & 0x7F];
	*to = *cmd;
	to->serverTime = serverTime;
}

// The partial step is only there until the next frame's.
static void DropPartialStep(clientActive_t *cl)
{
	if (s_steps.partial)
		cl->cmdNumber = (int)((unsigned int)cl->cmdNumber - 1u);
	s_steps.partial = false;
}

// A frame's command, in a game: a step for every multiple of STEP_MSEC since the last one, all with this frame's
// input, then the partial step up to now.
// - A button down in any frame since the last step is down in the next step, however short the press was.
// - The first step after the trigger is pulled looks where that frame looked, not where the step ends.
static void CL_CreateSteps(LocalClientNum_t localClientNum)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	DropPartialStep(cl);
	usercmd_s cmd = CL_CreateCmd(localClientNum);
	MarkExactWeaponTime(cl, &cmd);
	const int now = cmd.serverTime;
	const unsigned int attack = 0x80000000u >> BUTTON_ATTACK;
	if ((unsigned int)cmd.button_bits.array[0] & ~s_steps.held[0] & attack && !s_steps.fired)
	{
		s_steps.fired = true;
		for (int i = 0; i < 3; ++i)
			s_steps.firedAngles[i] = cmd.angles[i];
	}
	for (int i = 0; i < 3; ++i)
		s_steps.angles[i] = cmd.angles[i];
	usercmd_s first = cmd;
	for (int i = 0; i < 2; ++i)
	{
		s_steps.held[i] = (unsigned int)cmd.button_bits.array[i];
		s_steps.pressed[i] |= s_steps.held[i] & ~stanceButtons[i];
		first.button_bits.array[i] = (int)((unsigned int)cmd.button_bits.array[i] | s_steps.pressed[i]);
	}

	// B0908: widen the reset test, first boundary and loop increment. The step after
	// 2147483645 must compare greater than newest, never wrap back into the loop.
	long long last = cl->cmds[cl->cmdNumber & 0x7F].serverTime;
	// the server's clock was set back (a new round, a new map): start from it. A step back of a few milliseconds is only
	// the clock being nudged, and nothing new is due until it has caught up
	if (last > (long long)now + 1000)
		last = (long long)now - STEP_MSEC;
	const int newest = now >= 0 ? now / STEP_MSEC * STEP_MSEC : now;
	long long time = last < 0 ? last + 1 : ((long long)((int)last / STEP_MSEC) + 1) * STEP_MSEC;
	if (time < -2147483648LL)
		time = now;  // first representable command after the signed clock boundary
	if (newest - time > (STEPS_PER_FRAME - 1) * STEP_MSEC)
		time = (long long)newest - (STEPS_PER_FRAME - 1) * STEP_MSEC;
	bool stepped = false;
	for (; time <= newest; time += STEP_MSEC)
	{
		usercmd_s step = stepped ? cmd : first;
		if (!stepped && s_steps.fired)
			for (int i = 0; i < 3; ++i)
				step.angles[i] = s_steps.firedAngles[i];
		AddCommand(cl, &step, (int)time);
		stepped = true;
	}
	if (stepped)
	{
		s_steps.pressed[0] = s_steps.pressed[1] = 0;
		s_steps.fired = false;
	}
	if (now > cl->cmds[cl->cmdNumber & 0x7F].serverTime)
	{
		AddCommand(cl, stepped ? &cmd : &first, now);
		s_steps.partial = true;
	}
}

// 004EF7A0  client/cl_input.cpp:2905 (Store MP 1401954D0, ZM 140198B20)
void CL_CreateNewCommands(LocalClientNum_t localClientNum)
{
	if (CL_GetLocalClientConnectionState(localClientNum) < CA_PRIMED)
		return;
	const clientMigState_t migration = CL_GetLocalClientMigrationState(localClientNum);
	if (CL_FixedMovement() && CL_GetLocalClientConnectionState(localClientNum) == CA_ACTIVE &&
	    (migration == CMSTATE_INACTIVE || migration == CMSTATE_NEWHOSTCONNECT))
	{
		CL_CreateSteps(localClientNum);
		return;
	}
	DropPartialStep(CL_GetLocalClientGlobals(localClientNum));
	s_steps.pressed[0] = s_steps.pressed[1] = 0;
	s_steps.fired = false;
	CL_CreateFrameCommand(localClientNum);
}

// 004EBF80  client/cl_input.cpp:2942 (inlined in the Store's CL_SendCmd)
// P0058 (B0137): a packet every 8 ms (125 a second) to a host on the internet, where the original waited 33 ms
// (30 a second): an input waits 4 ms for its packet on average instead of 17, at any frame rate. A packet carries the
// commands of its 8 ms and, again, those of the packet before (cl_packetdup 1), and CL_WritePacket keeps the newest
// 32: with one command a millisecond (P0059, CL_CreateNewCommands) that is about 16, at any frame rate. At 30 a second
// the original cut a packet's own commands above about 970 FPS. Otherwise as the original.
static inline int CL_PacketElapsed(int now, int then)
{
	// B0908: signed modular delta retains the short backwards-clock guard.
	return (int)((unsigned)now - (unsigned)then);
}

static inline int CL_ReadyToSendPacket(LocalClientNum_t localClientNum)
{
	clientConnection_t *clc = CL_GetLocalClientConnection(localClientNum);
	if (Demo_IsPlaying())
		return 0;
	connstate_t state = clientUIActives[0].connectionState;
	if (state == CA_CINEMATIC || state == CA_LOGO)
		return 0;
	if (CL_GetLocalClientMigrationState(localClientNum) == CMSTATE_LIMBO)
		return 0;
	if (state != CA_ACTIVE && state != CA_PRIMED && CL_PacketElapsed(cls.realtime, clc->lastPacketSentTime) < 1000)
		return 0;
	// P0095: a step goes out with the frame that made it, and nothing is sent between steps but an acknowledgement
	// when the server's clock stands still
	if (state == CA_ACTIVE && CL_FixedMovement())
	{
		clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
		const outPacket_t *sent = &cl->outPackets[((unsigned)clc->netchan.outgoingSequence - 1u) & cl->packetBackupMask];
		const int steps = (int)((unsigned int)cl->cmdNumber - (s_steps.partial ? 1u : 0u));
		return steps != sent->p_cmdNumber || CL_PacketElapsed(cls.realtime, sent->p_realtime) >= 1000 / 30;
	}
	if (clc->netchan.remoteAddress.type == NA_LOOPBACK || Sys_IsLANAddress(clc->netchan.remoteAddress))
		return 1;
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	int oldPacketNum = ((unsigned)clc->netchan.outgoingSequence - 1u) & cl->packetBackupMask;
	return CL_PacketElapsed(cls.realtime, cl->outPackets[oldPacketNum].p_realtime) >= 1000 / 125;
}

// The packet of a frame with a partial step: without it, and with the predicted state of the last step (its time names
// it, so the server can compare its own), not of the partial one. A driver's packet keeps the vehicle's latest state,
// and with it the latest time, which is no step's: the server then sends the origin.
static void WriteStepPacket(LocalClientNum_t localClientNum)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const vec3_t origin = cl->cgameOrigin, velocity = cl->cgameVelocity;
	const int time = cl->cgamePredictedDataServerTime;
	if (cl->cgamePlayerVehState.entity == 0x3FF)
		CG_PredictedStep(&cl->cgamePredictedDataServerTime, &cl->cgameOrigin, &cl->cgameVelocity);
	cl->cmdNumber = (int)((unsigned int)cl->cmdNumber - 1u);
	CL_WritePacket(localClientNum);
	cl->cmdNumber = (int)((unsigned int)cl->cmdNumber + 1u);
	cl->cgameOrigin = origin;
	cl->cgameVelocity = velocity;
	cl->cgamePredictedDataServerTime = time;
}

// 004EC0A0  client/cl_input.cpp:3060 (Store MP 1401955B0, ZM 140198C00)
void CL_SendCmd(LocalClientNum_t localClientNum)
{
	if (CL_ReadyToSendPacket(localClientNum))
	{
		if (s_steps.partial)
			WriteStepPacket(localClientNum);
		else
			CL_WritePacket(localClientNum);
	}
}
#endif
