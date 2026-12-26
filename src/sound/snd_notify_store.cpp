// sound/snd_public_async_q.cpp: dispatch notifications returned to the game thread.
#ifdef T6_STORE
#include "sound/snd_notify_store.h"
#include "sound/snd_entity_store.h"
#include "cgame/cg_sound_subtitle_store.h"

extern const dvar_t *sv_running;
void CL_AddReliableCommand(LocalClientNum_t localClientNum, const char *text);

char *va(const char *format, ...);

// 008C1710  sound/snd_public_async.cpp:976 (inlined)
static void SND_SetEntState(SndEntHandle handle)
{
	if (!g_snd_init || !SoundEntityIsCurrent(handle))
		return;
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->type = SND_COMMAND_SET_ENT_STATE;
		auto &state = cmd->context.set_ent_state;
		state.handle = handle;
		CG_GetSoundEntityOrientation(handle, &state.origin, state.orientation, &state.velocity);
		SND_CommandPush(cmd);
	}
}

// 008C3010  sound/snd_public_async.cpp:2048 (inlined)
static void SND_FreePlayback(SndPlayback *p)
{
	p->id = -1;
	__atomic_fetch_sub(&g_snd_playbacksInUse, 1u, __ATOMIC_SEQ_CST);
	SndPlayback *previous;
	do
	{
		// B0727: next and the comparand are separate reads of the free-list head.
		p->next = __atomic_load_n(&g_snd_playbackFreeList, __ATOMIC_RELAXED);
		previous = __atomic_load_n(&g_snd_playbackFreeList, __ATOMIC_RELAXED);
		__atomic_compare_exchange_n(&g_snd_playbackFreeList, &previous, p, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
	} while (previous != p->next);
}

// 004B6530  cgame/cg_sound.cpp:496 (inlined)
static void CG_ScriptSndLengthNotify(int msec, int lengthNotifyData)
{
	if (!Dvar_GetBool(sv_running))
		return;
	const LocalClientNum_t client = primaryLocalClient;
#ifdef T6_STORE_SP
	const auto *clients = reinterpret_cast<const clientUIActive_sp_t *>(clientUIActives);
#else
	const auto *clients = clientUIActives;
#endif
	if (clients[client].flags & 1)
		CL_AddReliableCommand(client, va("sl %i %i", lengthNotifyData, msec));
}

// 008C5090  sound/snd_public_async_q.cpp:792 (14056F790)
void SND_NotifyProcess(const SndNotify *cmd)
{
	const auto &context = cmd->context;
	switch (cmd->type)
	{
	case SND_NOTIFY_ENT_UPDATE:
		SND_SetEntState(context.ent_update.handle);
		break;
	case SND_NOTIFY_SUBTITLE:
		CG_SubtitleSndLengthNotify(context.subtitle.lengthMs, context.subtitle.subtitle);
		break;
	case SND_NOTIFY_LENGTH:
		CG_ScriptSndLengthNotify(context.length.lengthMs, context.length.ent);
		break;
	case SND_NOTIFY_PLAYBACK_UPDATE:
		context.playback_update.playback->attenuation = context.playback_update.attenuation;
		context.playback_update.playback->lengthMs = context.playback_update.lengthMs;
		context.playback_update.playback->playedMs = context.playback_update.playedMs;
		break;
	case SND_NOTIFY_PLAYBACK_FREE:
		SND_FreePlayback(context.playback_free.playback);
		break;
	case SND_NOTIFY_BANK_FREE:
		--g_snd_banksLoading;
		break;
	default:
		break;
	}
}
#endif
