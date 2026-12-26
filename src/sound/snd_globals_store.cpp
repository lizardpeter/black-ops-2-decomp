#ifdef T6_STORE
#include "sound/snd_globals_store.h"

// All three Store searches retry once with the default id. Duplicate ids resolve to the first entry.
template <typename T>
static const T *FindPreset(unsigned int id, const T *presets, unsigned int count)
{
	for (;;)
	{
		for (unsigned int i = 0; i < count; ++i)
			if (presets[i].id == id)
				return &presets[i];
		if (id == g_snd_defaultHash)
			return nullptr;
		id = g_snd_defaultHash;
	}
}

// CoDMPServer_PC 008BC380:50, Store MP 14056A170
const SndMaster *SND_GetMaster(unsigned int id)
{
	const SndDriverGlobals *g = g_snd_global_constants;
	return g ? FindPreset(id, g->masters, g->masterCount) : nullptr;
}

// CoDMPServer_PC 008BC4F0:108, Store MP 14056A1D0
const SndSidechainDuck *SND_GetVoiceDuck(unsigned int id)
{
	const SndDriverGlobals *g = g_snd_global_constants;
	return g ? FindPreset(id, g->voiceDucks, g->voiceDuckCount) : nullptr;
}

// CoDMPServer_PC 008BC5B0:145, Store MP 14056A220
const SndFutz *SND_GetFutz(unsigned int id)
{
	const SndDriverGlobals *g = g_snd_global_constants;
	return g ? FindPreset(id, g->futzes, g->futzCount) : nullptr;
}
#endif
