// Compare client and entity changes, voice boundaries, chat contents, class and death arguments.
#include "game_mp_script_probe.h"
#include "bgame/bg_unlockables_store.h"
#include "live/live_sessions.h"
#include "server/server.h"

void PlayerCmd_calcPlayerOptions(scr_entref_t);
void PlayerCmd_Suicide(scr_entref_t);
void PlayerCmd_IsTalking(scr_entref_t);
void PlayerCmd_SayAll(scr_entref_t);
void PlayerCmd_SayTeam(scr_entref_t);
void PlayerCmd_ForceSlick(scr_entref_t);
void PlayerCmd_IsHost(scr_entref_t);
void PlayerCmd_IsHostForBots(scr_entref_t);
void PlayerCmd_GetSnapshotAckIndex(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_calcPlayerOptions,
	PlayerCmd_Suicide,
	PlayerCmd_IsTalking,
	PlayerCmd_SayAll,
	PlayerCmd_SayTeam,
	PlayerCmd_ForceSlick,
	PlayerCmd_IsHost,
	PlayerCmd_IsHostForBots,
	PlayerCmd_GetSnapshotAckIndex,
};
SessionData g_serverSession;
serverStatic_t svs;
static client_t clients[3];
static SessionData *originalSession;
static gentity_t *active;
struct State
{
	gclient_t client;
	ScriptResult vm;
	int first, last;
	unsigned size;
	char context[32];
	int mode;
	char chat[96];
	int damage, cause, location, offset;
	Weapon weapon;
	bool directed;
	int classIndex;
	int host;
	int wrongEntity;
};
static State initial, state, expected;

void Scr_ConstructMessageString(int first, int last, const char *context, char *message, unsigned size)
{
	state.first = first;
	state.last = last;
	state.size = size;
	snprintf(state.context, sizeof(state.context), "%s", context);
	snprintf(message, size, "message %d through %d", first, last);
}
void G_Say(gentity_t *entity, gentity_t *, int mode, const char *text)
{
	state.wrongEntity += entity != active;
	state.mode = mode;
	snprintf(state.chat, sizeof(state.chat), "%s", text);
}
enum hitLocation_t : int;
void player_die(gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage, int cause, Weapon weapon,
                const vec3_t *direction, hitLocation_t location, int offset)
{
	state.wrongEntity += self != active || inflictor != active || attacker != active;
	state.damage = damage;
	state.cause = cause;
	state.location = location;
	state.offset = offset;
	state.weapon = weapon;
	state.directed = direction != nullptr;
}
bool Session_IsHost(SessionData *session, ClientNum_t client)
{
	state.host = (session == &g_serverSession || session == originalSession) ? client + 1 : -1;
	return client % 2;
}
CACRoot Scr_GetCACRoot(gentity_t *entity, loadoutClass_t index)
{
	state.wrongEntity += entity != active;
	state.classIndex = index + 1;
	return {};
}
extern "C" MS char *Format(const char *format, int n) { return va(format, n); }
extern "C" MS void Construct(int first, int last, const char *context, char *message, unsigned size)
{
	Scr_ConstructMessageString(first, last, context, message, size);
}
extern "C" MS void Say(gentity_t *entity, gentity_t *target, int mode, const char *text)
{
	G_Say(entity, target, mode, text);
}
extern "C" MS void Death(gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage, int cause, Weapon weapon,
                         const vec3_t *direction, hitLocation_t location, int offset)
{
	player_die(self, inflictor, attacker, damage, cause, weapon, direction, location, offset);
}
extern "C" MS bool Host(SessionData *session, ClientNum_t client) { return Session_IsHost(session, client); }
extern "C" MS CACRoot Root(gentity_t *entity, loadoutClass_t index) { return Scr_GetCACRoot(entity, index); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	originalSession = reinterpret_cast<SessionData *>(image + offsets[4]);
	reinterpret_cast<serverStatic_t *>(image + offsets[5])->clients = svs.clients = clients;
	const unsigned ages[] = {0, 1, 499, 500, 501, ~0u};
	unsigned random = 32165;
	auto next = [&]() { return random = 1664525u * random + 1013904223u; };
	for (int seed = 0; seed < 146; ++seed)
	{
		scr_entref_t ref = {1, static_cast<unsigned short>(seed == 144), 0};
		gentity_t entity = {};
		entity.s.number = 2;
		entity.health = 70;
		entity.client = seed == 145 ? nullptr : &state.client;
		clients[2].messageAcknowledge = next();
		binary.game->time = source.game->time = seed & 1 ? next() : 0x80000010;
		initial.client.lastVoiceTime = static_cast<unsigned>(level.time) - ages[seed % 6];
		initial.client.clientIndex = seed % 18;
		initial.client.ps.stats[0] = 35;
		initial.client.ps.pm_flags = next();
		initial.client.ps.eFlags2 = next();
		initial.client.ps.linkFlags = next();
		args.count = seed % 4;
		args.integers[0] = seed % 13;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			active = binary.entities + 1;
			memcpy(active, &entity, sizeof(entity));
			memcpy(&state, &initial, sizeof(state));
			RunScript(binary, methods[i], image + rvas[i], ref);
			state.vm = result;
			memcpy(&expected, &state, sizeof(state));
			active = source.entities + 1;
			memcpy(active, &entity, sizeof(entity));
			memcpy(&state, &initial, sizeof(state));
			RunScript(source, methods[i], nullptr, ref);
			state.vm = result;
			if (memcmp(active, binary.entities + 1, sizeof(entity)) || memcmp(&expected, &state, sizeof(state)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
