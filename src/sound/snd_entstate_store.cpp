// sound/snd_public_async.cpp: sound entity position cache and game-thread update requests.
#ifdef T6_STORE
#include "sound/snd_entstate_store.h"
#include "sound/snd_notify_store.h"
#include "qcommon/qcommon.h"

#include <string.h>
#include <windows.h>

// Names made up for the corresponding fields of SndLocal.
extern "C"
{
	extern unsigned int g_snd_frame;
	extern SndEntState g_snd_entState[272];
	extern SndEntState *g_snd_entStateIndex[];
}

static void SND_RequestEntUpdate(SndEntHandle handle)
{
	if (SndNotify *cmd = SND_GetNewNotify())
	{
		cmd->type = SND_NOTIFY_ENT_UPDATE;
		cmd->context.ent_update.handle = handle;
		SND_NotifyPush(cmd);
	}
}

// 008C2770:1642 / 14056D810
SndEntState *SND_FindEntState(SndEntHandle handle, bool createNew)
{
	const unsigned int index = handle.handle & 0xFFF;
	if (index == 0xFFF || (handle.handle & 0x80000) || index == 0xFFE)
		return nullptr;
#ifdef T6_STORE_SP
	const unsigned int limit = 0x600;
#else
	const unsigned int limit = 0x700;
#endif
	if (index > limit)
		Com_Error(ERR_DROP, "Invalid sound handle");

	SndEntState *state = g_snd_entStateIndex[index];
	// B0729: the node reached at the traversal limit is returned even if its handle differs.
	for (int i = 0; state && state->handle.handle != handle.handle && i < 100; ++i)
		state = state->next;
	if (state || !createNew)
		return state;

	for (SndEntState &slot : g_snd_entState)
	{
		if (!slot.lastUsed)
		{
			memset(&slot, 0, sizeof(slot));
			slot.lastUsed = g_snd_frame;
			slot.handle = handle;
			slot.next = g_snd_entStateIndex[index];
			g_snd_entStateIndex[index] = &slot;
			return &slot;
		}
	}
	return nullptr;
}

// 008C3C90:1720 / 14056D920
bool SND_GetEntPosition(SndEntHandle handle, vec3_t &origin, vec3_t &velocity, vec3_t *const orientation)
{
	SndEntState *state = SND_FindEntState(handle, false);
	if (!state || !state->hasPosition)
	{
		SND_RequestEntUpdate(handle);
		return false;
	}
	origin = state->origin;
	velocity = state->velocity;
	for (int i = 0; i < 3; ++i)
		orientation[i] = state->orientation[i];
	return true;
}

// 008C2A60:1746 / 14056DA40
void SNDL_SetEntState(SndEntHandle handle, const vec3_t &origin, const vec3_t &velocity, const vec3_t *const orientation)
{
	if (SndEntState *state = SND_FindEntState(handle, true))
	{
		state->origin = origin;
		state->velocity = velocity;
		for (int i = 0; i < 3; ++i)
			state->orientation[i] = orientation[i];
		state->hasPosition = 1;
	}
}

#ifndef T6_STORE_SP
struct SndVoice
{
	unsigned char unknown0[0x14];
	SndEntHandle sndEnt;
	unsigned char unknown18[0x1E8 - 0x18];
};
static_assert(sizeof(SndVoice) == 0x1E8 && __builtin_offsetof(SndVoice, sndEnt) == 0x14, "Store SndVoice");
extern "C" SndVoice g_snd_voice[68];
extern "C" unsigned int g_snd_voiceAliasHash[68];
extern "C" unsigned int g_snd_entStateUsec;
extern double msecPerRawTimerTick;

// 008C3D50:1772 / 14056DAE0 (Campaign inlines this in its voice update)
void SND_EntStateFrame()
{
	LARGE_INTEGER start, end;
	QueryPerformanceCounter(&start);
	for (int i = 0; i < 68; ++i)
	{
		if (!g_snd_voiceAliasHash[i])
			continue;
		if (SndEntState *state = SND_FindEntState(g_snd_voice[i].sndEnt, false))
		{
			if (state->lastUsed != g_snd_frame)
				SND_RequestEntUpdate(g_snd_voice[i].sndEnt);
			state->lastUsed = g_snd_frame;
		}
	}

	for (SndEntState &state : g_snd_entState)
	{
		if (!state.lastUsed || g_snd_frame - state.lastUsed <= 2)
			continue;
		SndEntState **link = &g_snd_entStateIndex[state.handle.handle & 0xFFF];
		for (int i = 0; *link && i < 100; ++i)
		{
			if (*link == &state)
			{
				*link = state.next;
				break;
			}
			link = &(*link)->next;
		}
		// B0729: the slot is cleared even if the bounded walk never reached it.
		state.lastUsed = 0;
		state.next = nullptr;
	}
	QueryPerformanceCounter(&end);
	const unsigned long long elapsed = static_cast<unsigned long long>(end.QuadPart) - start.QuadPart;
	g_snd_entStateUsec = static_cast<unsigned int>(static_cast<long long>(elapsed * msecPerRawTimerTick * 1000.0));
}
#endif
#endif
