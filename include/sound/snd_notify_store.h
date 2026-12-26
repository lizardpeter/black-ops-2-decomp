// sound/snd_public_async_q.cpp: notifications returned by the sound thread.
#pragma once
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"

struct SndPlayback;
enum SndNotifyType : int
{
	SND_NOTIFY_NOP,
	SND_NOTIFY_ENT_UPDATE,
	SND_NOTIFY_SUBTITLE,
	SND_NOTIFY_LENGTH,
	SND_NOTIFY_PLAYBACK_UPDATE,
	SND_NOTIFY_PLAYBACK_FREE,
	SND_NOTIFY_BANK_FREE
};

struct SndNotify
{
	SndNotify *next;
	SndNotifyType type;
	union
	{
		struct
		{
			SndEntHandle handle;
		} ent_update;
		struct
		{
			unsigned int lengthMs;
			const char *subtitle;
		} subtitle;
		struct
		{
			unsigned int lengthMs;
			unsigned int ent;
		} length;
		struct
		{
			SndPlayback *playback;
		} playback_free;
		struct
		{
			SndPlayback *playback;
			float attenuation;
			unsigned int lengthMs;
			unsigned int playedMs;
		} playback_update;
	} context;
};
static_assert(sizeof(SndNotify) == 0x28 && __builtin_offsetof(SndNotify, type) == 8 &&
              __builtin_offsetof(SndNotify, context) == 0x10, "SndNotify (Store)");

SndNotify *SND_GetNewNotify();
void SND_NotifyPush(SndNotify *cmd);
SndNotify *SND_NotifyPeek();
void SND_NotifyProcess(const SndNotify *cmd);
#endif
