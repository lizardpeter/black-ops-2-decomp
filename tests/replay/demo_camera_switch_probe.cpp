// Native replay for Store theater camera switches. Compare the complete playback and client game states,
// the client's view angles, the predicates' return values and the sequence of external calls.
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "universal/dvar.h"

#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))

void Demo_SwitchCameraMode(LocalClientNum_t localClientNum, demoCameraMode newCamMode);
void Demo_SwitchFreeCamMode(LocalClientNum_t localClientNum, bool anticlockwise);

demoMain demo;
const dvar_t *demo_pause, *demo_enableDollyCam;
clientActive_t *clients;
int cl_maxLocalClients = 1;
cg_t *cgArray;

namespace
{
struct Result
{
	demoPlayback playback;
	cg_t cg;
	vec3_t viewangles;
	bool value;
	int trace[32];
	int calls;
};
Result original, reconstructed;
Result *out;
clientActive_t active;
dvar_t pauseDvar, enableDvar;

void Log(int value)
{
	out->trace[out->calls++] = value;
}
}  // namespace

void AxisToAngles(const vec3_t *axis, vec3_t &angles)
{
	Log(1);
	Log(axis == out->playback.refdef.viewaxis);
	Log(&angles == &active.viewangles);
	angles = {{axis[0].x, axis[1].y, axis[2].z}};
}

void EndShellShock(LocalClientNum_t lc)
{
	Log(2);
	Log(lc);
	Log(out->playback.cameraMode);
}

void Demo_UpdateDollyCamMarkerWindowVisibility(LocalClientNum_t lc)
{
	Log(3);
	Log(lc);
	Log(out->playback.cameraMode);
	Log(out->playback.freeCameraMode);
	Log(out->cg.refdef.worldFogUseSystemTime);
}

void IK_ResetTime() { Log(4); }
void Flame_Reset() { Log(5); }
void Demo_ClearGhostDollyCam(LocalClientNum_t lc) { Log(6); }

void Demo_Error(LocalClientNum_t lc, const char *title, const char *message)
{
	Log(7);
	Log(lc);
	Log(std::strcmp(title, "MENU_NOTICE") == 0);
	Log(std::strcmp(message, "MENU_DEMO_DOLLYCAM_NO_MARKERS") == 0);
}

void vectoangles(const vec3_t &direction, vec3_t &angles)
{
	Log(8);
	Log(&angles == &out->playback.freeCameraAngles);
	angles = {{direction.y, direction.z, direction.x}};
}

static void MS Axis(const vec3_t *axis, vec3_t &angles) { AxisToAngles(axis, angles); }
static void MS Shock(LocalClientNum_t lc) { EndShellShock(lc); }
static void MS Update(LocalClientNum_t lc) { Demo_UpdateDollyCamMarkerWindowVisibility(lc); }
static void MS ResetIK() { IK_ResetTime(); }
static void MS ResetFlame() { Flame_Reset(); }
// The Store's Demo_ClearGhostDollyCam ignores its local client, and this caller leaves ECX unset.
static void MS ClearGhost() { Demo_ClearGhostDollyCam(LOCAL_CLIENT_0); }
static void MS Error(LocalClientNum_t lc, const char *title, const char *message) { Demo_Error(lc, title, message); }
static void MS Vector(const vec3_t &direction, vec3_t &angles) { vectoangles(direction, angles); }
static int MS Atoi(const char *s) { return std::atoi(s); }

extern "C" void *CameraHook(int i)
{
	void *hooks[] = {(void *)Axis, (void *)Shock, (void *)Update, (void *)ResetIK, (void *)ResetFlame,
	                 (void *)ClearGhost, (void *)Error, (void *)Vector, (void *)Atoi};
	return hooks[i];
}

static void InitFreeCam(unsigned seed)
{
	const unsigned variant = seed / 6;
	demoPlayback &p = out->playback;
	p.cameraMode = variant == 0 ? DEMO_CAMERA_MODE_THIRDPERSON : DEMO_CAMERA_MODE_FREECAM;
	p.freeCameraMode = (demoFreeCameraMode)(seed % 3);
	demo.state = variant == 1 ? DEMO_STATE_IDLE : DEMO_STATE_PLAYING;
	demo.playbackMode = variant == 2 ? 2 : 0;
	demo.playbackInited = variant != 3;
	demo.header.isDemoClip = variant == 4;
	p.clipState = variant == 5 ? DEMO_CLIP_PREVIEW : (int)(variant % 4);
	demo_enableDollyCam = variant == 6 ? nullptr : &enableDvar;
	enableDvar.type = DVAR_TYPE_BOOL;
	enableDvar.current.enabled = variant != 7;
	if (variant == 8)
	{
		enableDvar.type = DVAR_TYPE_STRING;
		enableDvar.current.string = "1";
	}
	p.dollyCamMarkerCount = variant <= 9 ? 0 : variant == 10 ? 1 : 4;
	for (int i = 0; i < p.dollyCamMarkerCount; ++i)
	{
		demoDollyCameraMarker &marker = p.dollyCamMarkers[i];
		marker.time = (i + 1) * 100;
		marker.origin = {{i * 3.5f, i + 7.0f, i * 9.25f}};
		marker.forward = {{i + 1.75f, i * 0.5f, i + 0.25f}};
	}
	const int times[] = {50, 100, 101, 200, 201, 299, 300, 399, 400, 401};
	cgArray->time = times[variant % 10];
	cgArray->extraCamActive = 13;
	cgArray->extraCamOrigin = {{-17.0f, 10.25f, 32.0f}};
	cgArray->extraCamAngles = {{8.0f, 10.0f, -22.0f}};
}

static void Run(unsigned char *image, const unsigned *offsets, void *fn, unsigned op, unsigned seed)
{
	out = image ? &original : &reconstructed;
	std::memset(out, 0, sizeof(*out));
	std::memset(&demo, 0, sizeof(demo));
	cgArray = &out->cg;
	clients = &active;
	active.viewangles = {{80.0f, 90.0f, 100.0f}};
	demoPlayback &p = out->playback;
	demo.playback = &p;
	demo.state = op < 2 && seed >= 6 ? DEMO_STATE_IDLE : DEMO_STATE_PLAYING;
	demo.playbackInited = op < 2 ? (seed / 3) % 2 : seed / 9 != 0;
	p.cameraMode = (demoCameraMode)(seed % 3);
	p.freeCameraMode = (demoFreeCameraMode)((seed / 9) % 3);
	p.refdef.vieworg = {{-1.0f, 2.0f, 3.0f}};
	for (int i = 0; i < 3; ++i)
		p.refdef.viewaxis[i][i] = i + 1.25f;
	p.freeCameraAngles = {{-5.0f, 90.0f, 45.0f}};
	p.freeCameraVelocity = {{0.5f, -4.0f, 10.0f}};
	cgArray->refdef.worldFogUseSystemTime = (seed / 9) & 1;
	cgArray->refdef.worldFogSnapTransition = (seed / 9) % 4 == 3;
	demo_pause = &pauseDvar;
	pauseDvar.type = DVAR_TYPE_BOOL;
	pauseDvar.current.enabled = seed / 9 % 3 != 0;
	p.overridePause = seed / 9 % 4 == 1;
	if (op == 3)
		InitFreeCam(seed);
	if (image)
	{
		std::memcpy(image + offsets[0], &demo, sizeof(demo));
		std::memcpy(image + offsets[1], &cgArray, 8);
		std::memcpy(image + offsets[2], &clients, 8);
		std::memcpy(image + offsets[3], &cl_maxLocalClients, 4);
		std::memcpy(image + offsets[4], &demo_pause, 8);
		std::memcpy(image + offsets[5], &demo_enableDollyCam, 8);
	}
	const demoCameraMode target = (demoCameraMode)(seed / 3 % 3);
	const bool anticlockwise = (seed / 3) & 1;
	if (op < 2)
		out->value = image ? ((bool (MS *)())fn)() : op == 0 ? Demo_IsThirdPersonCamera() : Demo_IsAnyFreeMoveCamera();
	else if (op == 2)
	{
		if (image)
			((void (MS *)(LocalClientNum_t, demoCameraMode))fn)(LOCAL_CLIENT_0, target);
		else
			Demo_SwitchCameraMode(LOCAL_CLIENT_0, target);
	}
	else if (image)
		((void (MS *)(LocalClientNum_t, bool))fn)(LOCAL_CLIENT_0, anticlockwise);
	else
		Demo_SwitchFreeCamMode(LOCAL_CLIENT_0, anticlockwise);
	out->viewangles = active.viewangles;
}

extern "C" const char *CameraRun(unsigned char *image, const unsigned *offsets, void *fn, unsigned op, unsigned seed)
{
	Run(image, offsets, fn, op, seed);
	if (op == 3 && seed == 48 && (original.trace[0] != 7 || original.playback.freeCameraMode != DEMO_FREECAM_MODE_DOLLY ||
	                            !original.cg.refdef.worldFogUseSystemTime))
		return "B0861/B0862: no markers, mode and fog decision";
	Run(nullptr, offsets, fn, op, seed);
	if (std::memcmp(&original, &reconstructed, sizeof(Result)))
		return "camera state, predicate, angles or call trace differs";
	return nullptr;
}
