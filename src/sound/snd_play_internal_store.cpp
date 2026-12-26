// sound/snd_public_async.cpp: snapshot an emitter into the play command before publication.
#ifdef T6_STORE
#include "sound/snd_playback_store.h"
#include "cgame/cg_sound_spatial_store.h"
#include "client/client.h"

#ifdef T6_STORE_SP
// Client flags are still the first word in Campaign, but 1404F6C66 uses a 24-byte stride.
struct clientUIActive_sp_t
{
	int flags;
	unsigned char unknown4[0x18 - 4];
};
static_assert(sizeof(clientUIActive_sp_t) == 0x18, "Campaign client UI state");
extern bitarray<512> cg_fakeEntitiesInuseBitArray_sp[1];
#else
static_assert(__builtin_offsetof(centity_t, nextState.lerp.useCount) == 0x26C, "sound entity use count");
#endif

// CG_SoundGetUseCount (004B67D0) is inlined, and in Campaign so is CG_SoundEntInUse (004B8620).
static bool SoundEntityIsCurrent(SndEntHandle ent)
{
	const int index = ent.handle & 0xFFF;
	if ((ent.handle & (1 << 19)) || index == 0xFFF)
		return false;
	const auto client = static_cast<LocalClientNum_t>((ent.handle >> 17) & 3);
#ifdef T6_STORE_SP
	const auto *clients = reinterpret_cast<const clientUIActive_sp_t *>(clientUIActives);
	if (!(clients[client].flags & 0x20))
		return false;
	const centity_sp_t &cent = cg_entitiesArray_sp[client][index];
	// B0751: as in MP, the first fake entity skips the allocation check.
	if (index > MAX_GENTITIES &&
	    ((cent.packed_bits[1] & 1) || !cg_fakeEntitiesInuseBitArray_sp[client].testBit(index - MAX_GENTITIES)))
		return false;
	const int useCount = cent.useCount;
#else
	if (!(clientUIActives[client].flags & 0x20) || !CG_SoundEntInUse(ent))
		return false;
	const int useCount = CG_GetEntity(client, index)->nextState.lerp.useCount;
#endif
	return ((useCount ^ (ent.handle >> 12)) & 0x1F) == 0;
}

// 008C06E0:79 / 14056C8F0 / 14056DC50 / 1404F6B30
void SND_PlayInternal(unsigned int id, int fadeTimeMs, float attenuation, SndEntHandle entHandle, const vec3_t *position,
                      const vec3_t *direction, bool notify, SndPlayback *playback, bool startPaused, bool setScriptValues,
                      float scriptPitch, float scriptPitchRate, float scriptAttenuation, float scriptAttenuationRate)
{
#ifdef T6_STORE_SP
	const int limit = MAX_GENTITIES + 512;
#else
	const int limit = MAX_LOCAL_CENTITIES;
#endif
	const int index = entHandle.handle & 0xFFF;
	// B0755: both reserved indices pass validation, but only 0xFFF is excluded by the entity-state path.
	if (index >= limit && index < 0xFFE)
		Com_Error(ERR_DROP, "Invalid sound handle");
	if (!g_snd_init || !id)
		return;
	SndCommand *cmd = SND_GetNewCommand();
	if (!cmd)
		return;
	cmd->type = SND_COMMAND_PLAY;
	SndCommandPlay &play = cmd->context.play;
	play.alias = id;
	play.fadeTimeMs = fadeTimeMs;
	play.attenuation = attenuation;
	play.entHandle = entHandle;
	play.notify = notify;
	play.playback = playback;
	play.startPaused = startPaused;
	play.setScriptValues = setScriptValues;
	play.scriptPitch = scriptPitch;
	play.scriptPitchRate = scriptPitchRate;
	play.scriptAttenuation = scriptAttenuation;
	play.scriptAttenuationRate = scriptAttenuationRate;
	const bool setEntState = SoundEntityIsCurrent(entHandle);
	if (setEntState)
		CG_GetSoundEntityOrientation(entHandle, &play.origin, play.orientation, &play.velocity);
	play.setEntState = setEntState;
	play.position = position ? *position : vec3_t{};
	play.direction = direction ? *direction : vec3_t{};
	SND_CommandPush(cmd);
}
#endif
