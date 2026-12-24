// enhanced/client/camera_latch.cpp: the late latch's main-thread side (P0165; docs/late-latch.md): what the mouse does to
// the view, whether a scene's camera may be turned after the fact, and the wider view it is then culled with.
//
// The render thread and the GPU then turn the scene's camera by the counts that came after the ones CL_MouseMove took
// (enhanced/gfx_vk/vk_latch.h). The next frame's CL_MouseMove takes those counts and turns the player's view by
// them, so the latch only shows early what the next frame shows anyway: nothing the player does is decided by it.
// Vulkan build only.
#if defined(T6_STORE) && defined(T6_VULKAN)
#define T6_SOURCE "client/camera_latch.cpp"
#include "client/client.h"
#include "enhanced/raw_input.h"
#include "gfx_d3d/r_dpvs_store.h"
#include "ui/ui.h"
#include "universal/dvar.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

#include <math.h>

extern const dvar_t *r_lateLatch;  // enhanced/gfx_vk/r_init.cpp

// ---- what the mouse does to the view ----------------------------------------------------------------------------------

namespace {

struct MouseView
{
	bool fresh;    // this frame's CL_MouseMove has said
	bool follows;
	int baseX, baseY;
	float yawPerCount, pitchPerCount;
	float turn;
};
MouseView s_mouse;

// A frame's scene parameters, kept until the render thread has drawn it: one entry per GfxBackEndData.
struct SceneLatch
{
	const GfxBackEndData *data;
	CameraLatchParams params;
};
SceneLatch s_scenes[4];

constexpr float DEGREES = 0.017453292f;
constexpr float PITCH_LIMIT = 85.0f * DEGREES;  // the game's own (delta angles included)
// How far the latch may turn: at least this, more the faster the view turned this frame.
constexpr float LEAST_TURN = 1.5f * DEGREES;

}  // namespace

void CameraLatch_MouseTurned(bool follows, float yawPerCount, float pitchPerCount, float turn)
{
	s_mouse.fresh = true;
	s_mouse.follows = follows;
	IN_TakenMouseTotals(&s_mouse.baseX, &s_mouse.baseY);
	s_mouse.yawPerCount = yawPerCount;
	s_mouse.pitchPerCount = pitchPerCount;
	s_mouse.turn = turn;
}

void CameraLatch_MouseHeld()
{
	s_mouse.fresh = true;
}

// ---- the scene --------------------------------------------------------------------------------------------------------

namespace {

// The game's projection (R_SetViewParmsForScene): x and y scaled, w the depth, z a constant. The latch's arithmetic is
// for that one only.
bool IsSceneProjection(const float m[4][4])
{
	return m[0][0] > 0.0f && m[1][1] > 0.0f && m[2][3] == 1.0f && m[0][1] == 0.0f && m[0][2] == 0.0f && m[0][3] == 0.0f &&
		m[1][0] == 0.0f && m[1][2] == 0.0f && m[1][3] == 0.0f && m[2][0] == 0.0f && m[2][1] == 0.0f && m[2][2] == 0.0f &&
		m[3][0] == 0.0f && m[3][1] == 0.0f && m[3][3] == 0.0f;
}

// Whether the scene is seen through the eyes the mouse turns: within 12 degrees of where the player looks (kicks, sway
// and leaning move it a little). A killcam, a spectated player, a remote missile or a cutscene is not.
bool SeenByPlayer(const GfxViewParms *viewParms)
{
	const clientActive_t *cl = CL_GetLocalClientGlobals(LOCAL_CLIENT_0);
#ifdef T6_STORE_SP
	// the campaign's clientActive_t: its player state starts at 0xB8, with the delta angles at 0x98 as Store MP's has
	const float *viewangles = reinterpret_cast<const float *>(reinterpret_cast<const char *>(cl) + 0x1CC0);
	const float *deltaAngles = reinterpret_cast<const float *>(reinterpret_cast<const char *>(cl) + 0xB8 + 0x98);
#else
	const float *viewangles = &cl->viewangles.x, *deltaAngles = &cl->snap.ps.delta_angles.x;
#endif
	const float pitch = (viewangles[0] + deltaAngles[0]) * DEGREES;
	const float yaw = (viewangles[1] + deltaAngles[1]) * DEGREES;
	const float level = cosf(pitch);
	const float forward[3] = {level * cosf(yaw), level * sinf(yaw), -sinf(pitch)};
	const float *axis = viewParms->axis[0];
	return forward[0] * axis[0] + forward[1] * axis[1] + forward[2] * axis[2] > 0.978f;
}

unsigned SceneMode(const GfxViewParms *viewParms)
{
	unsigned mode = r_lateLatch ? static_cast<unsigned>(Dvar_GetInt(r_lateLatch)) : 0u;
	const GfxBackEndData *data = frontEndDataOut;
	// (r_lockPvs culls with a view kept from before, which is not one of the frame's)
	const bool framesOwn = viewParms >= data->viewParms && viewParms < data->viewParms + sizeof(data->viewParms) / sizeof(data->viewParms[0]);
	const bool fresh = s_mouse.fresh;
	s_mouse.fresh = false;
	if (mode == CAMERA_LATCH_OFF || mode > CAMERA_LATCH_GPU || !fresh || !s_mouse.follows || !framesOwn || s_hiResShot.active ||
	    gfxvk::g_renderer == nullptr || !IsSceneProjection(viewParms->projectionMatrix.m) || !SeenByPlayer(viewParms))
		return CAMERA_LATCH_OFF;
	return mode == CAMERA_LATCH_GPU && !gfxvk::LatchOnGpu(&gfxvk::g_renderer->latch) ? static_cast<unsigned>(CAMERA_LATCH_CPU) : mode;
}

SceneLatch *SceneOf(const GfxBackEndData *data)
{
	for (SceneLatch &scene : s_scenes)
	{
		if (scene.data == nullptr)
			scene.data = data;
		if (scene.data == data)
			return &scene;
	}
	return nullptr;
}

}  // namespace

const GfxViewParms *CameraLatch_BeginScene(GfxViewParms *viewParms)
{
	unsigned mode = SceneMode(viewParms);
	SceneLatch *scene = mode != CAMERA_LATCH_OFF ? SceneOf(frontEndDataOut) : nullptr;
	if (scene == nullptr)
		mode = CAMERA_LATCH_OFF;
	CameraLatch_Mark(viewParms, mode);
	if (mode == CAMERA_LATCH_OFF)
		return viewParms;
	CameraLatchParams &p = scene->params;
	p = {};
	p.baseX = p.fallbackX = s_mouse.baseX;
	p.baseY = p.fallbackY = s_mouse.baseY;
	p.yawPerCount = s_mouse.yawPerCount;
	p.pitchPerCount = s_mouse.pitchPerCount;
	const float (*axis)[3] = viewParms->axis;  // forward, left, up
	p.up[0] = -axis[1][2];
	p.up[1] = axis[2][2];
	p.up[2] = axis[0][2];
	p.maxTurn = CameraLatch_Clamp(LEAST_TURN + 2.0f * s_mouse.turn, LEAST_TURN, CAMERA_LATCH_MAX_TURN);
	const float down = asinf(CameraLatch_Clamp(-axis[0][2], -1.0f, 1.0f));
	p.minPitch = CameraLatch_Clamp(-PITCH_LIMIT - down, -CAMERA_LATCH_MAX_TURN, 0.0f);
	p.maxPitch = CameraLatch_Clamp(PITCH_LIMIT - down, 0.0f, CAMERA_LATCH_MAX_TURN);
	p.scaleX = viewParms->projectionMatrix.m[0][0];
	p.scaleY = viewParms->projectionMatrix.m[1][1];
	// The view to cull with: dpvsGlob points into it until the frame's surface jobs are done, which they are before the
	// frame is handed over (R_ToggleSmpFrameCmd), so one is enough.
	alignas(16) static GfxViewParms wide;
	wide = *viewParms;
	CameraLatch_WidenedScales(p, &wide.projectionMatrix.m[0][0], &wide.projectionMatrix.m[1][1]);
	R_SetupViewProjectionMatrices(&wide, false, false);
	return &wide;
}

const CameraLatchParams *CameraLatch_SceneParams(const GfxBackEndData *data)
{
	for (const SceneLatch &scene : s_scenes)
		if (scene.data == data)
			return &scene.params;
	return nullptr;
}

// ---- the mouse now ----------------------------------------------------------------------------------------------------

namespace {

CameraLatchLive *s_live;
unsigned s_sequence;
volatile long s_liveLock;

void WriteLive(int x, int y)  // the lock held
{
	typedef int Record __attribute__((vector_size(16)));
	const unsigned sequence = ++s_sequence;
	const Record record = {x, y, static_cast<int>(sequence), static_cast<int>(CameraLatch_Check(x, y, sequence))};
	*reinterpret_cast<volatile Record *>(s_live) = record;  // one store
}

struct LiveLock
{
	LiveLock()
	{
		while (_InterlockedExchange(&s_liveLock, 1) != 0)
			__builtin_ia32_pause();
	}
	~LiveLock() { _InterlockedExchange(&s_liveLock, 0); }
};

}  // namespace

void CameraLatch_MouseNow(int *x, int *y)
{
	IN_RawMouseTotals(x, y);
}

void CameraLatch_SetLive(CameraLatchLive *record)
{
	LiveLock lock;
	s_live = record;
	int x, y;
	IN_RawMouseTotals(&x, &y);
	if (s_live != nullptr)
		WriteLive(x, y);
}

void CameraLatch_MouseReported(int x, int y)
{
	LiveLock lock;
	if (s_live != nullptr)
		WriteLive(x, y);
}
#endif
