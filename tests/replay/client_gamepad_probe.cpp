// Check the Store input path, including button ordering and whether a callback sees the old axis value.
#include "client/cl_gamepad_store.h"
#include "win32/win_gamepad.h"
#include <cstring>
#include <initializer_list>

#define MS __attribute__((ms_abi))
GamePad s_gamePads[MAX_GPAD_COUNT];
GpadAxesGlob gaGlobs[MAX_LOCAL_CLIENTS];
extern const GamepadPhysicalAxis axisSameStick[6] = {
	GPAD_PHYSAXIS_RSTICK_Y, GPAD_PHYSAXIS_RSTICK_X, GPAD_PHYSAXIS_LSTICK_Y, GPAD_PHYSAXIS_LSTICK_X,
	GPAD_PHYSAXIS_NONE, GPAD_PHYSAXIS_NONE
};
StickToCodeMap menuScrollAnalogList[2] = {{GPAD_PHYSAXIS_LSTICK_Y, 28, 29}, {GPAD_PHYSAXIS_LSTICK_X, 31, 30}};
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
LocalClientNum_t primaryLocalClient;
int store_140E61798;

struct Trace
{
	int clock, calls;
	int event[2][7];
};
static Trace trace;
static const int *current;

int Sys_Milliseconds() { return ++trace.clock; }
extern "C" MS unsigned TimeHook() { return ++trace.clock; }

void CL_GamepadButtonEvent(LocalClientNum_t client, ControllerIndex_t port, int key, int down, unsigned time, int button)
{
	const int args[] = {client, port, key, down, (int)time, button, *current};
	if (trace.calls < 2)
		std::memcpy(trace.event[trace.calls], args, sizeof(args));
	++trace.calls;
}
extern "C" MS void ButtonHook(LocalClientNum_t client, ControllerIndex_t port, int key, int down, unsigned time, int button)
{
	CL_GamepadButtonEvent(client, port, key, down, time, button);
}

extern "C" int CheckPad(unsigned char *image, const unsigned *r, unsigned seed)
{
	auto next = [&]() { return seed = seed * 1664525u + 1013904223u; };
	const auto client = LOCAL_CLIENT_0;
	const auto port = CONTROLLER_INDEX_0;
	auto &state = clientGameStates[0];
	state.flags = (int)next();
	state.localClientNum = seed & 2 ? client : INVALID_LOCAL_CLIENT;
	state.controllerIndex = seed & 4 ? port : INVALID_CONTROLLER_PORT;
	state.networkID = (netsrc_t)(next() % 6);
	primaryLocalClient = seed & 8 ? client : INVALID_LOCAL_CLIENT;
	*reinterpret_cast<ClientGameState *>(image + r[10]) = state;
	*reinterpret_cast<LocalClientNum_t *>(image + r[11]) = primaryLocalClient;
	if (reinterpret_cast<ControllerIndex_t(MS *)(LocalClientNum_t)>(image + r[0])(client) !=
	    Com_LocalClient_GetControllerIndex(client)) return 1;
	if (reinterpret_cast<netsrc_t(MS *)(LocalClientNum_t)>(image + r[1])(client) != Com_LocalClient_GetNetworkID(client)) return 2;
	if (reinterpret_cast<LocalClientNum_t(MS *)()>(image + r[2])() != Com_LocalClients_GetPrimary()) return 3;
	for (auto test : {client, INVALID_LOCAL_CLIENT})
		if (reinterpret_cast<bool(MS *)(LocalClientNum_t)>(image + r[3])(test) != Com_LocalClient_IsPrimary(test)) return 4;
	if (reinterpret_cast<bool(MS *)()>(image + r[4])() != Com_LocalClients_NoneBeingUsed()) return 5;
	if (reinterpret_cast<LocalClientNum_t(MS *)(ControllerIndex_t)>(image + r[5])(port) !=
	    Com_ControllerIndex_GetLocalClientNum(port)) return 6;
	if (primaryLocalClient == client &&
	    reinterpret_cast<ControllerIndex_t(MS *)()>(image + r[6])() != Com_ControllerIndexes_GetPrimary()) return 7;

	state.localClientNum = client;
	state.controllerIndex = port;
	*reinterpret_cast<ClientGameState *>(image + r[10]) = state;
	auto &glob = gaGlobs[0];
	for (int i = 0; i < 6; ++i)
	{
		glob.axesValues[i] = (int)(next() % 160001) - 80000;
		glob.virtualAxes[i] = {(GamepadPhysicalAxis)((int)(next() % 7) - 1), (GamepadMapping)(next() >> 31)};
	}
	auto *axes = reinterpret_cast<GpadAxesGlob *>(image + r[12]);
	*axes = glob;
	for (int i = 0; i < 6; ++i)
	{
		float a = reinterpret_cast<float(MS *)(LocalClientNum_t, int)>(image + r[7])(client, i);
		float b = CL_GamepadAxisValue(client, i);
		if (std::memcmp(&a, &b, sizeof(a))) return 8;
	}
	const int axis = next() % 6, time = (int)next();
	unsigned edges = next();
	for (int i = 0; i < 4; ++i)
		for (int j = 0; j < 2; ++j, edges >>= 2)
		{
			s_gamePads[0].stickDown[i][j] = edges & 1;
			s_gamePads[0].stickDownLast[i][j] = edges & 2;
		}
	*reinterpret_cast<GamePad *>(image + r[13]) = s_gamePads[0];
	*reinterpret_cast<int *>(image + r[14]) = store_140E61798 = next() % 7;
	*reinterpret_cast<int *>(image + r[15]) = 1;  // Sys_Milliseconds initialized
	const int value = next() & 0x8000 ? glob.axesValues[axis] : (int)next();
	for (int op = 0; op < 2; ++op)
	{
		trace = {};
		current = &axes->axesValues[axis];
		if (op)
			reinterpret_cast<void(MS *)(ControllerIndex_t, int, int, int)>(image + r[9])(port, axis, value, time);
		else
			reinterpret_cast<void(MS *)(LocalClientNum_t, ControllerIndex_t, int, int)>(image + r[8])(client, port, axis, time);
		const Trace original = trace;
		trace = {};
		current = &glob.axesValues[axis];
		if (op)
			CL_GamepadEvent(port, axis, value, time);
		else
			CL_GamepadGenerateAPad(client, port, axis, time);
		if (std::memcmp(&trace, &original, sizeof(trace)) || std::memcmp(&glob, axes, sizeof(glob))) return 9 + op;
	}
	return 0;
}
