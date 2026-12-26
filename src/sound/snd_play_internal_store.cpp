// sound/snd_public_async.cpp: snapshot an emitter into the play command before publication.
#ifdef T6_STORE
#include "sound/snd_entity_store.h"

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
