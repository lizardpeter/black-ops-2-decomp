// Loop command batches and animation-script alias dispatch. Let the original pump call the original flush.
#include "cgame/cg_sound_store.h"
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "sound/snd_bank_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
unsigned int cg_snd_loop_count;
SndEntLoop cg_snd_loops[5];
cg_t *cgArray;
clientUIActive_t clientUIActives[1];
int g_snd_init;
void CG_FlushLoops();
void CG_PumpEntityLoopSound(LocalClientNum_t client, const centity_t *cent);
void CG_PlayAnimScriptSoundAlias(ClientNum_t client, SndAliasList *alias);

struct State
{
	int *init;
	unsigned int *count;
	SndEntLoop *loops;
	int *clientFlags;
	cg_t **cg;
};
struct Result
{
	unsigned int calls, count, alias;
	int client, entity, fade;
	bool hasPosition, notify;
	float attenuation;
	SndCommand cmd;
	SndEntLoop loops[5];
};
static Result *out;
static bool available;

SndCommand *SND_GetNewCommand()
{
	out->calls = 10 * out->calls + 1;
	return available ? &out->cmd : nullptr;
}
void SND_CommandPush(SndCommand *cmd)
{
	out->calls = 10 * out->calls + (cmd == &out->cmd ? 2 : 9);
}
SndEntHandle CG_SndEntHandle(LocalClientNum_t client, int entity)
{
	out->calls = 10 * out->calls + 3;
	out->client = client;
	out->entity = entity;
	return {0x1A2000u | static_cast<unsigned int>(entity)};
}
void CG_PlaySound(LocalClientNum_t client, int entity, const vec3_t *origin, int fade, bool notify, float attenuation,
                  unsigned int id)
{
	out->calls = 10 * out->calls + 4;
	out->client = client;
	out->entity = entity;
	out->hasPosition = origin != nullptr;
	out->fade = fade;
	out->notify = notify;
	out->attenuation = attenuation;
	out->alias = id;
}
extern "C" MS SndCommand *get_hook() { return SND_GetNewCommand(); }
extern "C" MS void push_hook(SndCommand *cmd) { SND_CommandPush(cmd); }
extern "C" MS SndEntHandle handle_hook(LocalClientNum_t c, int n) { return CG_SndEntHandle(c, n); }
extern "C" MS void play_hook(LocalClientNum_t c, int n, const vec3_t *p, int f, bool notify, float volume, unsigned int id)
{
	CG_PlaySound(c, n, p, f, notify, volume, id);
}
extern "C" MS void *copy_hook(void *to, const void *from, size_t n) { return std::memcpy(to, from, n); }

using Flush = void (MS *)();
using Pump = void (MS *)(LocalClientNum_t, const centity_t *);
using Alias = void (MS *)(ClientNum_t, SndAliasList *);
extern "C" int compare(State *retail, void *function, int which, int count, int flags, unsigned int id, int fade)
{
	static cg_t globals;
	globals.clientNum = 7;
	SndAliasList alias{};
	alias.id = id;
	const ClientNum_t client = static_cast<ClientNum_t>(flags & 8 ? 7 : 6);
#ifdef T6_STORE_SP
	centity_sp_t ent{};
	auto &state = ent;
#else
	centity_t ent{};
	auto &state = ent.nextState;
#endif
	state.number = 41;
	state.loopSoundId = id;
	state.loopSoundFade = static_cast<short>(fade);
	ent.poseOrigin.x = -12.75f;
	ent.poseOrigin.y = -0.0f;
	ent.poseOrigin.z = 2.625f;
	const auto *cent = reinterpret_cast<const centity_t *>(&ent);
	State local{&g_snd_init, &cg_snd_loop_count, cg_snd_loops, &clientUIActives[0].flags, &cgArray};
	Result results[2];
	available = flags & 2;
	for (int i = 0; i < 2; ++i)
	{
		State &s = i ? local : *retail;
		*s.init = flags & 1;
		*s.count = count;
		*s.cg = &globals;
		*s.clientFlags = flags & 4 ? 0x21 : 0x20;
		for (int k = 0; k < 5; ++k)
			std::memset(&s.loops[k], 0x30 + k, sizeof(SndEntLoop));
		out = &results[i];
		std::memset(out, 0, sizeof(*out));
		std::memset(&out->cmd, 0xA5, sizeof(out->cmd));
		if (which == 0)
			i ? CG_FlushLoops() : reinterpret_cast<Flush>(function)();
		else if (which == 1)
			i ? CG_PumpEntityLoopSound(LOCAL_CLIENT_0, cent) : reinterpret_cast<Pump>(function)(LOCAL_CLIENT_0, cent);
		else
			i ? CG_PlayAnimScriptSoundAlias(client, &alias) : reinterpret_cast<Alias>(function)(client, &alias);
		out->count = *s.count;
		std::memcpy(out->loops, s.loops, sizeof(out->loops));
	}
	return std::memcmp(&results[0], &results[1], sizeof(Result));
}
