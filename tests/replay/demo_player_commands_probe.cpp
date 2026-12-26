// Native replay for the Store's theater console commands.
#include "ddl/ddl_state.h"
#include "demo/demo.h"
#include "universal/dvar.h"

#include <asm/prctl.h>
#include <cstdlib>
#include <cstring>
#include <sys/syscall.h>
#include <unistd.h>

#define MS __attribute__((ms_abi))

void Demo_SwitchPlayer_f();
void Demo_SwitchControls_f();
void Demo_RepositionDollyCamMarker_f();
void Demo_UpdateDollyCamMarkerParameters_f();

demoMain demo;
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
LocalClientNum_t primaryLocalClient = LOCAL_CLIENT_0;
const dvar_t *demo_enableDollyCam, *demo_dollycamMarkerTimeScaleMode, *demo_dollycamMarkerTimeScaleValue;
ddlState_t store_profileRootState;
unsigned char store_profileBuffers[4][0x7D3];

namespace
{
struct Result
{
	demoPlayback playback;
	int trace[48];
	int calls;
};
Result original, reconstructed;
Result *out;
CmdArgs args;
const char *argv[4];
dvar_t enable, mode, speed;
ddlMemberDef_t member;
ddlDef_t definition;
ddlState_t *root;
unsigned char *profile;
int lookupCount, failedLookup, profileValue, offset;

void Log(int value)
{
	out->trace[out->calls++] = value;
}
}  // namespace

void *Sys_GetValue(int valueIndex)
{
	return valueIndex == 4 ? &args : nullptr;
}

void Demo_SwitchPlayer(LocalClientNum_t lc, bool anticlockwise, int clientNum)
{
	Log(lc);
	Log(anticlockwise);
	Log(clientNum);
}

int DDL_Lookup_MoveTo(const ddlState_t *from, const char *name, ddlState_t *state)
{
	Log(1);
	Log(from == root);
	Log(std::strcmp(name, "demo_controllerConfig") == 0);
	if (++lookupCount == failedLookup)
		return 0;
	*state = {};
	state->absoluteOffset = offset;
	state->member = &member;
	state->ddl = &definition;
	return 1;
}

extern "C" unsigned int DDL_Buffer_ReadBits(unsigned char *buffer, int start, int size)
{
	Log(2);
	Log(buffer == profile);
	Log(start);
	Log(size);
	return profileValue;
}

bool Store_SetProfileInt(ControllerIndex_t controller, ddlState_t *state, int value, unsigned char *buffer)
{
	Log(3);
	Log(controller);
	Log(state->absoluteOffset);
	Log(value);
	Log(buffer == profile);
	return true;
}

static void MS Switch(LocalClientNum_t lc, bool direction, int player) { Demo_SwitchPlayer(lc, direction, player); }
static int MS Lookup(const ddlState_t *from, const char *name, ddlState_t *to) { return DDL_Lookup_MoveTo(from, name, to); }
static unsigned MS Read(unsigned char *buf, int start, int size) { return DDL_Buffer_ReadBits(buf, start, size); }
static bool MS Set(ControllerIndex_t controller, ddlState_t *state, int value, unsigned char *buffer)
{
	return Store_SetProfileInt(controller, state, value, buffer);
}
static int MS Atoi(const char *s) { return std::atoi(s); }
static double MS Atof(const char *s) { return std::atof(s); }
extern "C" void *CommandHook(int i)
{
	void *hooks[] = {(void *)Switch, (void *)Lookup, (void *)Read, (void *)Set, (void *)Atoi, (void *)Atof};
	return hooks[i];
}

static void InitControls(unsigned seed)
{
	const char *settings[] = {"0", " 2", "3", "1"};
	argv[1] = settings[seed / 6 % 4];
	args.argc[args.nesting] = 1 + seed % 3;
	demo.state = seed % 17 == 0 ? DEMO_STATE_IDLE : DEMO_STATE_PLAYING;
	clientGameStates[0].controllerIndex = (ControllerIndex_t)(seed % 4);
	lookupCount = 0;
	failedLookup = seed / 12 % 3;
	profileValue = seed / 3 % 4;
	member.type = seed / 36 == 1 ? DDL_STRUCT_TYPE : DDL_UINT_TYPE;
	member.size = seed / 36 == 2 ? 66 : 4;
	member.arraySize = 2;
	offset = seed / 36 == 3 ? 128 : 64;
	definition.size = 128;
}

static void InitMarker(unsigned seed)
{
	const char *numbers[] = {"0", " 1", "27", "49", "2", "ignored"};
	const unsigned variant = seed % 16;
	argv[1] = numbers[seed / 16];
	args.argc[args.nesting] = variant == 0 ? 1 : 2;
	demo.state = variant == 1 ? DEMO_STATE_IDLE : DEMO_STATE_PLAYING;
	demo.header.isDemoClip = variant == 2;
	demo.playbackInited = variant != 3;
	demoPlayback &p = out->playback;
	p.cameraMode = variant == 4 ? DEMO_CAMERA_MODE_THIRDPERSON : DEMO_CAMERA_MODE_FREECAM;
	p.freeCameraMode = variant == 5 ? DEMO_FREECAM_MODE_DOLLY : DEMO_FREECAM_MODE_EDIT;
	p.clipState = variant == 6 ? DEMO_CLIP_PREVIEW : DEMO_CLIP_IDLE;
	p.repositioningDollyCamMarker = variant == 7;
	p.highlightedDollyCamMarker = 1;
	p.dollyCamMarkerCount = 50;
	for (auto &marker : p.dollyCamMarkers)
	{
		marker.timeScaleMode = DEMO_DOLLYCAM_TIMESCALE_MODE_FIXED;
		marker.timeScaleValue = -1.0f;
	}
	demo_enableDollyCam = variant == 8 ? nullptr : &enable;
	enable.type = DVAR_TYPE_BOOL;
	enable.current.enabled = variant != 9;
	demo_dollycamMarkerTimeScaleMode = variant == 10 ? nullptr : &mode;
	mode.type = DVAR_TYPE_INT;
	mode.current.integer = seed % 3;
	demo_dollycamMarkerTimeScaleValue = variant == 11 ? nullptr : &speed;
	speed.type = DVAR_TYPE_FLOAT;
	speed.current.value = 0.625f;
	switch (variant)
	{
	case 12: mode.type = DVAR_TYPE_FLOAT; mode.current.value = 1.75f; break;
	case 13: mode.type = DVAR_TYPE_BOOL; mode.current.enabled = true; break;
	case 14:
		mode.type = DVAR_TYPE_ENUM;
		speed.type = DVAR_TYPE_INT;
		speed.current.integer = 2;
		break;
	case 15:
		enable.type = mode.type = speed.type = DVAR_TYPE_STRING;
		enable.current.string = "1";
		mode.current.string = "2";
		speed.current.string = " 1.9375";
		break;
	}
}

static void Init(unsigned char *image, const unsigned *offsets, unsigned op, unsigned seed)
{
	std::memset(&demo, 0, sizeof(demo));
	out = image ? &original : &reconstructed;
	std::memset(out, 0, sizeof(*out));
	demo.playback = &out->playback;
	args.nesting = seed % 8;
	args.argv[args.nesting] = argv;
	if (op == 0)
	{
		const char *direction[] = {"0", "1", "", nullptr};
		const char *clients[] = {"0", "17", "-1", " 3", "bogus", "1more"};
		demo.playbackInited = seed % 7 != 0;
		args.argc[args.nesting] = seed % 5 == 0 ? 2 : 3;
		argv[1] = direction[seed % 4];
		argv[2] = clients[seed / 6];
	}
	else if (op == 1)
		InitControls(seed);
	else
		InitMarker(seed);
	const int controller = clientGameStates[0].controllerIndex;
	root = &store_profileRootState;
	profile = store_profileBuffers[controller];
	if (image)
	{
		std::memcpy(image + offsets[0], &demo, sizeof(demo));
		std::memcpy(image + offsets[1], &demo_enableDollyCam, 8);
		std::memcpy(image + offsets[2], &demo_dollycamMarkerTimeScaleMode, 8);
		std::memcpy(image + offsets[3], &demo_dollycamMarkerTimeScaleValue, 8);
		std::memcpy(image + offsets[4], &primaryLocalClient, 4);
		std::memcpy(image + offsets[5], clientGameStates, sizeof(clientGameStates));
		root = reinterpret_cast<ddlState_t *>(image + offsets[6]);
		profile = image + offsets[7] + controller * 0x7D3;
	}
}

extern "C" const char *CommandRun(unsigned char *image, const unsigned *offsets, void *fn, unsigned op, unsigned seed)
{
	Init(image, offsets, op, seed);
	// Original Cmd_Argc and Cmd_Argv: GS:[0x58] -> slot zero -> thread values at +0xB0 -> CmdArgs in slot 4.
	void *values[5] = {nullptr, nullptr, nullptr, nullptr, &args};
	void *block[24] = {};
	block[0xB0 / 8] = values;
	void *tls[] = {block};
	void *teb[12] = {};
	teb[0x58 / 8] = tls;
	unsigned long previous;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previous) || syscall(SYS_arch_prctl, ARCH_SET_GS, teb))
		return "could not set up command TLS";
	((void (MS *)())fn)();
	if (syscall(SYS_arch_prctl, ARCH_SET_GS, previous))
		return "could not restore GS";

	Init(nullptr, offsets, op, seed);
	void (*commands[])() = {Demo_SwitchPlayer_f, Demo_SwitchControls_f, Demo_RepositionDollyCamMarker_f,
	                        Demo_UpdateDollyCamMarkerParameters_f};
	commands[op]();
	if (op == 0 && seed == 4 && (original.calls != 3 || original.trace[1] != 1))
		return "B0858: direction string 0";
	if (op == 2 && seed == 12 && !original.playback.repositioningDollyCamMarker)
		return "B0859: requested marker differs from highlighted marker";
	if (std::memcmp(&original, &reconstructed, sizeof(Result)))
		return "playback or call trace differs";
	return nullptr;
}
