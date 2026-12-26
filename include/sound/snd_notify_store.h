// sound/snd_public_async_q.cpp: notifications returned by the sound thread.
#pragma once
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"

struct SndPlayback;
static_assert(sizeof(SndNotify) == 0x28 && __builtin_offsetof(SndNotify, type) == 8 &&
              __builtin_offsetof(SndNotify, context) == 0x10, "SndNotify (Store)");

SndNotify *SND_GetNewNotify();
void SND_NotifyPush(SndNotify *cmd);
SndNotify *SND_NotifyPeek();
void SND_NotifyProcess(const SndNotify *cmd);
#endif
