// enhanced/gfx_d3d/r_rendercmds.cpp: the hand-off of a frame to the render thread, timed (P0009), with the main thread
// helping the front end's jobs finish instead of polling them (P0054).
//
// The faithful R_ToggleSmpFrameCmd (src/gfx_d3d/r_rendercmds.cpp) with its two waits timed for com_frameTiming: the
// wait for the render thread (with one frame on the CPU it is already done by then, and returns at once) and the
// wait for the front end's jobs. Store build only.
#ifdef T6_STORE
#include "enhanced/frame_timing.h"
#include "enhanced/gfx_vk/r_latency.h"

#include "gfx_d3d/r_rendercmds.h"
#include "qcommon/threads.h"
#include "ui/ui.h"
#include "universal/com_workercmds.h"
#include "universal/win_common.h"

#include <windows.h>

extern jqModule fx_spawnModule, fx_update_spotModule, fx_updateModule, fx_update_remainingModule,
	r_add_staticmodelModule, r_add_staticmodel_sunModule, r_add_bspModule, r_add_bsp_sunModule, r_dpvs_staticModule,
	r_dpvs_sceneentModule, r_dpvs_dynmodelModule, r_dpvs_dynbrushModule, dobj_skelModule, dobj_skinModule,
	fx_drawModule, fx_marks_drawModule, r_model_skinModule, nuge_physicsModule, r_add_draw_callsModule;
extern jqBatchGroup r_sceneentGroup;
struct jqQueue;
// The job queue's own help (server jobqueue.cpp): whether the group has queued batches, and running batches on this
// thread as a temporary worker until the callback says stop. Sys_AssistSingleCallback stops after one batch.
bool jqAreJobsQueued(jqBatchGroup *GroupID);
void jqAssistWithBatches(bool (*callback)(void *), void *context, jqBatchGroup *GroupID, jqQueue *Queue);
bool Sys_AssistSingleCallback(void *context);

// Runs the group's queued batches on this thread, one at a time, until none are queued; true if it ran any. Only the
// group's own: jqAssistWithBatches given a group pops batches of that group alone.
static bool R_AssistFrontendGroup(jqBatchGroup *group)
{
	bool helped = false;
	while (jqAreJobsQueued(group))
	{
		int count = 1;
		jqAssistWithBatches(Sys_AssistSingleCallback, &count, group, nullptr);
		helped = true;
	}
	return helped;
}

// P0054 (B0028): the original waited for the front end's 20 job groups by polling them with Sleep(0) between polls,
// so the main thread spun while batches waited in the queue for a worker. It now runs those groups' queued batches
// itself, and yields as the original did only while the last ones execute on workers. Only the front end's own
// groups: the engine's Sys_AssistAndWaitWorkerCmdInternal goes on to run any batch in the queue, and on the main
// thread that took a loading job that waits for the main thread (the game hung loading a Zombies match). The
// original's check that all 20 are idle at once still decides when the frame is handed over. (Each group is named
// in the code rather than taken from a table: the hybrid link resolves the exe's data only in code.)
static void R_WaitFrontendWorkerCmds()
{
	while (!R_FinishedFrontendWorkerCmds())
	{
		bool helped = R_AssistFrontendGroup(&fx_spawnModule.Group);
		helped |= R_AssistFrontendGroup(&fx_update_spotModule.Group);
		helped |= R_AssistFrontendGroup(&fx_updateModule.Group);
		helped |= R_AssistFrontendGroup(&fx_update_remainingModule.Group);
		helped |= R_AssistFrontendGroup(&r_add_staticmodelModule.Group);
		helped |= R_AssistFrontendGroup(&r_add_staticmodel_sunModule.Group);
		helped |= R_AssistFrontendGroup(&r_add_bspModule.Group);
		helped |= R_AssistFrontendGroup(&r_add_bsp_sunModule.Group);
		helped |= R_AssistFrontendGroup(&r_dpvs_staticModule.Group);
		helped |= R_AssistFrontendGroup(&r_dpvs_sceneentModule.Group);
		helped |= R_AssistFrontendGroup(&r_dpvs_dynmodelModule.Group);
		helped |= R_AssistFrontendGroup(&r_dpvs_dynbrushModule.Group);
		helped |= R_AssistFrontendGroup(&r_sceneentGroup);
		helped |= R_AssistFrontendGroup(&dobj_skelModule.Group);
		helped |= R_AssistFrontendGroup(&dobj_skinModule.Group);
		helped |= R_AssistFrontendGroup(&fx_drawModule.Group);
		helped |= R_AssistFrontendGroup(&fx_marks_drawModule.Group);
		helped |= R_AssistFrontendGroup(&r_model_skinModule.Group);
		helped |= R_AssistFrontendGroup(&nuge_physicsModule.Group);
		helped |= R_AssistFrontendGroup(&r_add_draw_callsModule.Group);
		if (!helped)
			Sleep(0);
	}
}

// P0133: the frame that draws a high-resolution screenshot's tile. The render thread says a frame is done before it
// swaps it, so while the screenshot starts (s_hiResShot.active, set by the main thread) the frame before may still be
// about to swap: the original took that one for a tile, and copied it into textures that didn't exist yet (B0181).
static volatile bool s_handedHiResTile;

// Whether the frame handed over last is a screenshot's tile. The render thread asks as it starts a frame, before the
// main thread can hand over the next.
bool R_HandedHiResTile()
{
	return s_handedHiResTile;
}

// src: Store 14071B880 R_ToggleSmpFrameCmd. Enhanced: its waits timed (P0009); the jobs waited for by helping (P0054).
void R_ToggleSmpFrameCmd(unsigned int type)
{
	long long start = FrameTiming_Now();
#ifdef T6_EXPLICIT
	R_VkHandOffWaits(false);
#endif
	Sys_WaitRenderer();
#ifdef T6_EXPLICIT
	R_VkHandOffWaits(true);
#endif
	FrameTiming_Add(FRAME_TIMING_WAIT_RENDERER, start);
	start = FrameTiming_Now();
	R_WaitFrontendWorkerCmds();
	FrameTiming_Add(FRAME_TIMING_WAIT_JOBS, start);
	R_UpdateSkinCacheUsage();
	// the render thread holds this through its present call
#ifdef T6_EXPLICIT
	start = FrameTiming_Now();
	R_VkHandOffWaits(false);
#endif
	Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
#ifdef T6_EXPLICIT
	R_VkHandOffWaits(true);
	FrameTiming_Add(FRAME_TIMING_WAIT_RENDERER, start);
#endif
	GfxBackEndData *data = frontEndDataOut;
	s_handedHiResTile = s_hiResShot.active;
	R_ToggleSmpFrame();
#ifdef T6_EXPLICIT
	R_VkFrameHandedOver();  // P0166
#endif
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
