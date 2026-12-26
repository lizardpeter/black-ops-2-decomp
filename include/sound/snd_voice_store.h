// SndLocal::voice and the parallel hash table. Names from SndVoice in the server PDB.
#pragma once
#ifdef T6_STORE
#include "sound/snd_mix_store.h"
#include "sound/snd_public_async_store.h"

struct SndAlias;
struct SndVoice
{
	unsigned char unknown0[0x14];
	SndEntHandle sndEnt;
	unsigned char unknown18[0x2C - 0x18];
	int looptime;
	unsigned char unknown30[0x40 - 0x30];
	int playbackId;
	unsigned char unknown44[0x88 - 0x44];
	const SndAlias *alias;
	unsigned char unknown90[0x11C - 0x90];
	SndFader fade;
	unsigned char unknown128[0x1E5 - 0x128];
	bool aliasFadeOut;
};
static_assert(sizeof(SndVoice) == 0x1E8 && offsetof(SndVoice, sndEnt) == 0x14 &&
              offsetof(SndVoice, looptime) == 0x2C && offsetof(SndVoice, playbackId) == 0x40 &&
              offsetof(SndVoice, alias) == 0x88 && offsetof(SndVoice, fade) == 0x11C &&
              offsetof(SndVoice, aliasFadeOut) == 0x1E5, "SndVoice (Store)");

extern "C" SndVoice g_snd_voice[68];
extern "C" unsigned int g_snd_voiceAliasHash[68];
void SND_StopVoice(int voiceIndex);
void SNDL_UpdateLoopingSounds();
#endif
