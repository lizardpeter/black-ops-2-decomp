// cgame/cg_sound.cpp, Store. Addresses are the server PDB, MP, Zombies and Campaign.
#define T6_SOURCE "cgame/cg_sound.cpp"
#ifdef T6_STORE
#include "cgame/cg_sound_store.h"
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "sound/snd_bank_store.h"
#include "t6_static.h"
#include <string.h>

T6_STATIC unsigned int cg_snd_loop_count T6_AT("", "cg_snd_loop_count");
T6_STATIC SndEntLoop cg_snd_loops[5] T6_AT("", "cg_snd_loops");

// 004B61B0:413 / 14015E9C0 / 140161B40 / 14015A950
void CG_FlushLoops()
{
	// SND_PlayLoops (008C3770) inlined. B0757: inactive sound or an empty command pool drops the whole batch.
	if (g_snd_init && cg_snd_loop_count)
	{
		if (SndCommand *cmd = SND_GetNewCommand())
		{
			cmd->type = SND_COMMAND_PLAY_LOOPS;
			memcpy(cmd->context.playLoops.loops, cg_snd_loops, cg_snd_loop_count * sizeof(SndEntLoop));
			cmd->context.playLoops.count = cg_snd_loop_count;
			SND_CommandPush(cmd);
		}
	}
	cg_snd_loop_count = 0;
	memset(cg_snd_loops, 0, sizeof(cg_snd_loops));
}

// 004B61E0:420 / 14015EA70 / 140161BF0 / 14015AA00
void CG_PumpEntityLoopSound(LocalClientNum_t localClientNum, const centity_t *cent)
{
	if (cg_snd_loop_count == 5)
		CG_FlushLoops();
#ifdef T6_STORE_SP
	const auto &state = *reinterpret_cast<const centity_sp_t *>(cent);
	const vec3_t &origin = state.poseOrigin;
#else
	static_assert(__builtin_offsetof(centity_t, nextState.loopSoundId) == 0x278 &&
	              __builtin_offsetof(centity_t, nextState.loopSoundFade) == 0x2E2, "Store MP/ZM entity loop");
	const auto &state = cent->nextState;
	const vec3_t &origin = cent->poseOrigin;
#endif
	cg_snd_loops[cg_snd_loop_count].id = state.loopSoundId;
	const SndEntHandle handle = CG_SndEntHandle(localClientNum, state.number);
	SndEntLoop &loop = cg_snd_loops[cg_snd_loop_count];
	loop.handle = handle;
	loop.origin = origin;
	loop.fade = state.loopSoundFade;
	++cg_snd_loop_count;
}

// 004B6280:448 / 14015EB10 / 140161C90 / 14015AAB0
void CG_PlayAnimScriptSoundAlias(ClientNum_t clientIndex, SndAliasList *aliasList)
{
	static_assert(__builtin_offsetof(SndAliasList, id) == 8 && __builtin_offsetof(cg_t, clientNum) == 0,
	              "alias id and local player");
	if ((clientUIActives[0].flags & 1) && cgArray->clientNum == clientIndex)
		CG_PlaySound(LOCAL_CLIENT_0, cgArray->clientNum, nullptr, 0, false, 1.0f, aliasList->id);
}
#endif
