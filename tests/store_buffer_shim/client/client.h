// Host replay shim for include/client/client.h: only the Store key state that the replayed files read (the real
// header pulls in engine headers that don't build on the host). Same layout, same checks.
#pragma once
#include "qcommon/qcommon.h"

struct KeyState
{
	int down;
	int repeats;
	int binding[2];
};

struct PlayerKeyState
{
	unsigned char chatFieldEtc[0x124];  // chatField, chat_team, overstrikeMode, anyKeyDown
	KeyState keys[256];
	int locSelInputState;
};
static_assert(sizeof(KeyState) == 0x10 && sizeof(PlayerKeyState) == 0x1128, "PlayerKeyState (Store)");
static_assert(__builtin_offsetof(PlayerKeyState, keys) == 0x124, "PlayerKeyState.keys (Store)");

extern PlayerKeyState playerKeys[];
