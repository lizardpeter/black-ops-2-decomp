// enhanced/gfx_d3d/r_rendercmds.cpp: the hand-off of a frame to the render thread, timed (P0009).
//
// The faithful R_ToggleSmpFrameCmd (src/gfx_d3d/r_rendercmds.cpp) with its two waits timed for com_frameTiming: the
// wait for the render thread (with one frame on the CPU it is already done by then, and returns at once) and the
// Sleep(0) polls of the front end's jobs (B0028). Store build only.
#ifdef T6_STORE
#include "enhanced/frame_timing.h"

#include "gfx_d3d/r_rendercmds.h"
#include "qcommon/threads.h"
#include "universal/com_workercmds.h"
#include "universal/win_common.h"

#include <windows.h>

// src: Store 14071B880 R_ToggleSmpFrameCmd. Enhanced: its waits timed.
void R_ToggleSmpFrameCmd(unsigned int type)
{
	long long start = FrameTiming_Now();
	Sys_WaitRenderer();
	FrameTiming_Add(FRAME_TIMING_WAIT_RENDERER, start);
	start = FrameTiming_Now();
	while (!R_FinishedFrontendWorkerCmds())
		Sleep(0);
	FrameTiming_Add(FRAME_TIMING_WAIT_JOBS, start);
	R_UpdateSkinCacheUsage();
	Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
	GfxBackEndData *data = frontEndDataOut;
	R_ToggleSmpFrame();
	Sys_WakeRenderer(data);
	Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
}

// ---- the console's draws (P0026) -------------------------------------------------------------------------------------
// The console draws with the server's text and stretch-pic commands. The Store has neither in that form: its only text
// command (14071C880) is R_AddCmdDrawTextWithCursorInternal (no cursor is -1), and its only stretch pic
// (14071C740) is the rotating one. These are the server's two on top of them, drawing what the server's draw.

struct Font_s;
struct Material;
union vec4_t;

void R_AddCmdDrawTextWithCursorInternal(const char *text, int maxChars, Font_s *font, float x, float y, float w,
                                        float xScale, float yScale, float rotation, const vec4_t &color, int style,
                                        int cursorPos, char cursor, float padding);
void store_R_AddCmdDrawStretchPicRotateXYInternal(float x, float y, float unused, float w, float h, float s0, float t0,
                                                  float s1, float t1, float angle, const vec4_t &color,
                                                  Material *material);

// server 00A2C5C0
void R_AddCmdDrawTextInternal(const char *text, int maxChars, Font_s *font, float x, float y, float xScale,
                              float yScale, float rotation, const vec4_t &color, int style)
{
	R_AddCmdDrawTextWithCursorInternal(text, maxChars, font, x, y, 1.0f, xScale, yScale, rotation, color, style, -1,
	                                   0, 0.0f);
}

// server 00A2C120
void R_AddCmdDrawStretchPicInternal(float x, float y, float w, float h, float s0, float t0, float s1, float t1,
                                    const vec4_t &color, Material *material)
{
	store_R_AddCmdDrawStretchPicRotateXYInternal(x, y, 1.0f, w, h, s0, t0, s1, t1, 0.0f, color, material);
}
#endif
