// sound/snd_public_async.cpp, Store. Addresses are the server PDB, MP, Zombies and Campaign.
#ifdef T6_STORE
#include "sound/snd_playback_store.h"
#include "qcommon/qcommon.h"

// 008C2F20:2009, inlined in both callers. The Store removes the server's diagnostic on exhaustion.
static SndPlayback *SND_AllocatePlayback(unsigned int aliasId, SndEntHandle entHandle)
{
	if (g_snd_magic != 0x23459876)
		Com_Error(ERR_DROP, "The sound globals have been overwritten %x\n", g_snd_magic);
	for (;;)
	{
		SndPlayback *p = __atomic_load_n(&g_snd_playbackFreeList, __ATOMIC_RELAXED);
		if (!p)
			return nullptr;
		if (!__atomic_compare_exchange_n(&g_snd_playbackFreeList, &p, p->next, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
			continue;
		p->aliasId = aliasId;
		p->entHandle = entHandle;
		p->attenuation = 1.0f;
		p->lengthMs = 0;
		p->playedMs = 0;
		__atomic_fetch_add(&g_snd_playbacksInUse, 1u, __ATOMIC_SEQ_CST);
		p->id = __atomic_add_fetch(&g_snd_playbackIdCounter, 1, __ATOMIC_SEQ_CST);
		return p;
	}
}

// 008C3910:311 / 14056CBC0 / 14056DF20 / 1404F6E40
int SND_PlaybackBundle(unsigned int alias, int, float attenuation, SndEntHandle entHandle,
                       const vec3_t *position, const vec3_t *, bool, bool,
                       float scriptPitch, float, float scriptAttenuation, float)
{
	if (!g_snd_init)
		return -1;
	SndPlayback *p = SND_AllocatePlayback(alias, entHandle);
	// B0753: the two vehicle calls are specialized to zero fade, no direction or notification, unpaused and unit rates.
	SND_PlayInternal(alias, 0, attenuation, entHandle, position, nullptr, false, p, false, true,
	                 scriptPitch, 1.0f, scriptAttenuation, 1.0f);
	return p ? p->id : -1;
}

// 008C39D0:350 / 14056CD10 / 14056E070 / 1404F6F90
int SND_Playback(unsigned int alias, int fadeTimeMs, float attenuation, SndEntHandle entHandle, const vec3_t *position,
                 const vec3_t *, bool, bool startPaused)
{
	if (!g_snd_init)
		return -1;
	SndPlayback *p = SND_AllocatePlayback(alias, entHandle);
	// B0750: no direction or notification. B0754: both entry points still play if the handle pool is empty.
	SND_PlayInternal(alias, fadeTimeMs, attenuation, entHandle, position, nullptr, false, p, startPaused, false,
	                 1.0f, 0.25f, 1.0f, 0.1f);
	return p ? p->id : -1;
}
#endif
