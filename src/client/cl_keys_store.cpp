// client/cl_keys.cpp (CoDMPServer_PC: cl_keys.obj), more of the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "client/cl_keys.cpp"

#include "client/client.h"
#include "t6_static.h"

extern bool store_bindingsModified;  // name made up: set whenever a key's binding changes
int Key_StringToKeynum(LocalClientNum_t localClientNum, const char *str, bool shouldFlip);
void CL_GamepadButtonEvent(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, int key, int down,
	unsigned int time, int buttonEvent);

// 004FE960  client/cl_keys.cpp:2178 (1401A5790): "unbind2 <key>", a key's second binding goes
void Key_Unbind2_f()
{
	if (Cmd_Argc() != 2)
		return;
	const int key = Key_StringToKeynum(LOCAL_CLIENT_0, Cmd_Argv(1), true);
	if (key == -1)
		return;
	store_bindingsModified = true;
	playerKeys[0].keys[key].binding[1] = KEY_BIND_NONE;
}

// 004FEA30  client/cl_keys.cpp:3649 (1401A7750): every key that is down comes up
void Key_ClearStates(LocalClientNum_t localClientNum)
{
	PlayerKeyState &state = playerKeys[localClientNum];
	state.anyKeyDown = 0;
	for (int key = 0; key < 256; ++key)
	{
		if (state.keys[key].down)
			CL_GamepadButtonEvent(localClientNum, Com_LocalClient_GetControllerIndex(localClientNum), key, 0, 0, 0);
		state.keys[key].down = 0;
		state.keys[key].repeats = 0;
	}
}
#endif
