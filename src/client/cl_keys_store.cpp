// client/cl_keys.cpp (CoDMPServer_PC: cl_keys.obj), more of the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "client/cl_keys.cpp"

#include <string.h>

#include "client/client.h"
#include "client/keycodes.h"
#include "t6_static.h"

bool Field_KeyDownEvent(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit, int key);
void CL_AddReliableCommand(LocalClientNum_t localClientNum, const char *text);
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

extern const char *keynames[256];
const ScreenPlacement *ScrPlace_GetView(LocalClientNum_t localClientNum);

// 004FE110  client/cl_keys.cpp:1471 (1401A4F30): a key's number from its name, its character or 0x and two digits; -1
// for none
int Key_StringToKeynum(LocalClientNum_t localClientNum, const char *str, bool shouldFlip)
{
	if (!str || !str[0])
		return -1;
	if (!str[1])
		return str[0];
	if (str[0] == '0' && str[1] == 'x' && strlen(str) == 4)
	{
		int value = 0;
		for (int i = 2; i < 4; ++i)
		{
			const int c = str[i];
			value *= 16;
			if (c >= '0' && c <= '9')
				value += c - '0';
			else if (c >= 'a' && c <= 'f')
				value += c - 'a' + 10;
		}
		return value;
	}
	for (int key = 0; key < 256; ++key)
	{
		if (keynames[key] && !I_stricmp(str, keynames[key]))
			return key;
	}
	return -1;
}

// 004FFB90  client/cl_keys.cpp:1400 (1401A4DF0): a key while the chat line is open: escape closes it, enter says it
void Message_Key(LocalClientNum_t localClientNum, int key)
{
	PlayerKeyState &state = playerKeys[localClientNum];
	if (key != K_ESCAPE)
	{
		if (key != K_ENTER && key != K_KP_ENTER)
		{
			Field_KeyDownEvent(localClientNum, ScrPlace_GetView(localClientNum), &state.chatField, key);
			return;
		}
		if (state.chatField.buffer[0] && clientUIActives[0].connectionState == CA_ACTIVE)
		{
			char buffer[1024];
			Com_sprintf(buffer, sizeof(buffer), state.chat_team ? "say_team \"%s\"\n" : "say \"%s\"\n",
				state.chatField.buffer);
			CL_AddReliableCommand(localClientNum, buffer);
		}
	}
	clientUIActives[0].keyCatchers &= ~KEYCATCH_MESSAGE;
	Field_Clear(&state.chatField);
}
#endif
