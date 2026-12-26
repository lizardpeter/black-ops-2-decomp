// sound/snd_public_async.cpp, Store.
#ifdef T6_STORE
#include "sound/snd_whizby_store.h"
#include "sound/snd_bank_store.h"
#include "sound/snd_playback_store.h"
#include <string.h>

SndAlias *SND_PickSoundAliasFromList(const SndAliasList *aliasList, int objectid, SndEntHandle sndEnt);

// 008C2590:1592 / 14056D530 / 14056E890 / 1404F77A0
void SND_Whizby(SndEntHandle sndEnt, const vec3_t &shotPosition, const vec3_t &shotDirection, const vec3_t &position,
                const vec3_t &center, const char *whizbySound, bool, const char *crackSound)
{
	const char *name = whizbySound && *whizbySound ? whizbySound : "prj_whizby";
	const SndAlias *alias = SND_PickSoundAliasFromList(SND_FindAlias(name), sndEnt.handle & 0xFFF, sndEnt);
	char whizbyAliasName[128];
	strcpy(whizbyAliasName, name);  // B0760: as on the server, no length check on the weapon's alias.

	vec3_t startPosition, endPosition;
	const float radius = alias ? alias->distMax * 2.0f - 10.0f : 250.0f;
	if (!SND_WhizbyPath(shotPosition, position, center, radius, startPosition, endPosition))
		return;

	if (g_snd_init)
		SND_PlayInternal(SND_FindAliasId(whizbyAliasName), 0, 1.0f, sndEnt, &startPosition, &shotDirection,
		                 false, nullptr, false, false, 1.0f, 0.25f, 1.0f, 0.1f);
	if (crackSound && *crackSound)
	{
		if (const unsigned int id = SND_FindAliasId(crackSound))
			SND_PlayInternal(id, 0, 1.0f, sndEnt, &startPosition, &shotDirection, false, nullptr,
			                 false, false, 1.0f, 0.25f, 1.0f, 0.1f);
	}
}
#endif
