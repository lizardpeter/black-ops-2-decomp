// bgame/bg_pmove.h: the player movement's working state (pmove_t), Store x64 layout; only the fields reconstructed
// code uses. The server PDB's is 0xC80 bytes with 0x44-byte commands.
#pragma once
#include "bgame/bg_public.h"
#include "universal/q_shared.h"

struct pmove_t
{
	playerState_s *ps;
	usercmd_s cmd;
	usercmd_s oldcmd;
	int tracemask;
	unsigned char unknown84[0x248 - 0x84];  // numtouch .. mantleDuration
	int viewChangeTime;
	float viewChange;  // a step's height, for the view to climb smoothly
	unsigned char unknown250[0x260 - 0x250];  // vehicleAngles, vehAnimState
	unsigned char handler;
	int localClientNum;
	unsigned char unknown268[0x15D0 - 0x268];  // m_gjkcc_input, proximity_data ..
};
static_assert(__builtin_offsetof(pmove_t, cmd) == 0x8 && __builtin_offsetof(pmove_t, oldcmd) == 0x44, "pmove_t (Store)");
static_assert(__builtin_offsetof(pmove_t, tracemask) == 0x80 && __builtin_offsetof(pmove_t, handler) == 0x260, "pmove_t (Store)");
static_assert(sizeof(pmove_t) == 0x15D0, "pmove_t (Store)");  // cg_pmove's stride, 140123BD1

void Pmove(pmove_t *pm);
