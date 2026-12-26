// The player's movement in fixed steps, whatever the frame rate (P0095, records/bugs.tsv B0027, B0189).
//
// The server and the client's prediction both move the player one command at a time, by the time between two commands'
// serverTimes. The original makes a command a frame, so the size of a step is the frame's time. Here commands are made
// for whole multiples of STEP_MSEC only (steps), and those are what is sent. The time since the last step is covered by
// one more command, the partial step, made anew every frame and never sent: the prediction runs it after the steps, so
// the view is where the player is now, and starts again from the last step the next frame.
#pragma once

#include "bgame/bg_public.h"
#include "client/client.h"

enum
{
	STEP_MSEC = 5,         // 200 a second: whole milliseconds, and whole gravity (800 a second: 4 units/s a step)
	STEPS_PER_FRAME = 24,  // after a longer hitch the first step covers the rest; a packet holds 32 commands
};

// cl_fixedMovement: 1 (the default) as above, 0 the original's step a frame (with P0058 and P0059)
bool CL_FixedMovement();

// The newest command is a partial step (enhanced/client/cl_input.cpp).
bool CL_HasPartialStep();

// The time of the step a time falls in: what happens during a partial step has the time it will have in the step.
inline int CL_StepTime(int time)
{
	// B0908: a prediction beyond the final complete step has no representable
	// next boundary. Keep its actual time until the server clock restarts.
	if (time <= 0 || time > 2147483647 / STEP_MSEC * STEP_MSEC)
		return time;
	return ((time - 1) / STEP_MSEC + 1) * STEP_MSEC;
}

// The angles (short, as commands hold them) the newest frame looks at. A step can hold others: the ones the trigger was
// pulled at.
const int *CL_NewestAngles();

// The predicted state after the last step (enhanced/cgame_mp/cg_predict_mp.cpp), what a packet reports: the server
// leaves the origin out of the next snapshot when the two agree. False when there is none.
bool CG_PredictedStep(int *commandTime, vec3_t *origin, vec3_t *velocity);
