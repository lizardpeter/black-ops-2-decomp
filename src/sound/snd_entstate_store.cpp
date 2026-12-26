// sound/snd_public_async.cpp: sound entity position cache and game-thread update requests.
#ifdef T6_STORE
#include "sound/snd_entstate_store.h"
#include "sound/snd_notify_store.h"
#include "sound/snd_voice_store.h"
#include "sound/snd_bank_store.h"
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

extern "C" unsigned int g_snd_entStateUsec;
#ifndef T6_STORE_SP
extern double msecPerRawTimerTick;
#endif

// 008C3D50:1772 / 14056DAE0 (Campaign inlines this in its voice update)
#ifdef T6_STORE_SP
static
#endif
void SND_EntStateFrame()
{
#ifndef T6_STORE_SP
	LARGE_INTEGER start, end;
	QueryPerformanceCounter(&start);
#endif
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
#ifdef T6_STORE_SP
	g_snd_entStateUsec = 0;
#else
	QueryPerformanceCounter(&end);
	const unsigned long long elapsed = static_cast<unsigned long long>(end.QuadPart) - start.QuadPart;
	g_snd_entStateUsec = static_cast<unsigned int>(static_cast<long long>(elapsed * msecPerRawTimerTick * 1000.0));
#endif
}

// The PDB prototype has an int argument. The Store callee overwrites its home slot with scratch data
// before reading it, and neither caller sets up an argument.
void SNDL_UpdateStaticSounds(int);
extern "C"
{
	extern int g_snd_paused;
	extern int g_snd_looptime;
	extern int g_snd_pfutzLoops[8];
	extern int g_snd_gfutzLoopId;
}

// 008B0270  sound/snd.cpp:1118 (inlined)
static void SND_ContinueLoopingPlayback(int playbackId)
{
	if (playbackId == -1)
		return;
	for (SndVoice &voice : g_snd_voice)
	{
		if (voice.playbackId == playbackId)
		{
			voice.looptime = g_snd_looptime;
			return;
		}
	}
}

// 008BE980  sound/snd_local.cpp:1114 (14056B6B0, the SND_COMMAND_UPDATE_CG handler)
void SNDL_UpdateLoopingSounds()
{
	SND_EntStateFrame();
	SNDL_UpdateStaticSounds(0);
	if (g_snd_paused)
		return;

	for (int playbackId : g_snd_pfutzLoops)
		SND_ContinueLoopingPlayback(playbackId);
	SND_ContinueLoopingPlayback(g_snd_gfutzLoopId);

	for (int i = 0; i < 68; ++i)
	{
		SndVoice &voice = g_snd_voice[i];
		if (!g_snd_voiceAliasHash[i] || !(voice.alias->flags0 & 1))
			continue;
		// UCOMISS followed by JE also skips an unordered goal (B0730).
		if (voice.fade.goal == 0.0f || __builtin_isnan(voice.fade.goal) ||
		    voice.looptime == g_snd_looptime || (voice.sndEnt.handle & 0xFFF) == 0xFFE)
			continue;
		if (!voice.alias->fadeOut || voice.aliasFadeOut)
		{
			SND_StopVoice(i);
			continue;
		}
		voice.aliasFadeOut = true;
		const float seconds = voice.alias->fadeOut * 0.001f;
		voice.fade.rate = seconds < 0.00001f ? 0.0f : 1.0f / seconds;
		voice.fade.goal = 0.0f;
		if (voice.fade.rate == 0.0f)
			voice.fade.value = 0.0f;
	}
	g_snd_looptime = static_cast<int>(static_cast<unsigned int>(g_snd_looptime) + 1);
}
#endif
