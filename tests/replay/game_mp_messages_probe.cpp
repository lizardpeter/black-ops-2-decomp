// Compare the exact command strings, destination clients, reliability and send order.
// Include spectators of other players, disabled forwarding and clients outside com_maxclients.
#include "game_mp_script_probe.h"
#include "server/server.h"
#include "universal/dvar.h"

void PlayerCmd_CameraActivate(scr_entref_t);
void PlayerCmd_CloseMenu(scr_entref_t);
void PlayerCmd_CloseInGameMenu(scr_entref_t);
void PlayerCmd_PlayClientAirstrike(scr_entref_t);
void PlayerCmd_PlayClientNapalm(scr_entref_t);
void ScrCmd_PlayLocalSound(scr_entref_t);
void ScrCmd_StopLocalSound(scr_entref_t);
void PlayerCmd_SetRiotshieldFailHint(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_CameraActivate,
	PlayerCmd_CloseMenu,
	PlayerCmd_CloseInGameMenu,
	PlayerCmd_PlayClientAirstrike,
	PlayerCmd_PlayClientNapalm,
	ScrCmd_PlayLocalSound,
	ScrCmd_StopLocalSound,
	PlayerCmd_SetRiotshieldFailHint,
};
serverStatic_t svs;
static client_t clients[18];
static gclient_t spectators[18];
static dvar_t maximum, broadcast;
const dvar_t *com_maxclients = &maximum;
const dvar_t *g_broadcastLocalSound = &broadcast;
static unsigned alias;
static char strings[128];
struct CommandRecord
{
	int destination;
	int kind;
	char text[192];
};
struct State
{
	gclient_t client;
	int messages;
	int alias;
	int bufferSize;
	CommandRecord sent[19];
	ScriptResult vm;
};
static State state, initial, expected;

int Dvar_GetInt(const dvar_t *dvar) { return dvar->current.integer; }
bool Dvar_GetBool(const dvar_t *dvar) { return dvar->current.enabled; }
unsigned SND_FindAliasId(const char *name)
{
	state.alias = name == strings + 28 ? 1 : -1;
	return alias;
}
extern "C" int _snprintf_legacy(char *buffer, size_t count, const char *format, ...)
{
	state.bufferSize = static_cast<int>(count);
	va_list args;
	va_start(args, format);
	int written = vsnprintf(buffer, count, format, args);
	va_end(args);
	return written;
}
void SV_SendServerCommand(client_t *client, svscmd_type type, const char *format, ...)
{
	CommandRecord &record = state.sent[state.messages++];
	record.destination = client ? static_cast<int>(client - clients) : -1;
	record.kind = type;
	va_list args;
	va_start(args, format);
	vsnprintf(record.text, sizeof(record.text), format, args);
	va_end(args);
}
void SV_GameSendServerCommand(ClientNum_t number, svscmd_type type, const char *text)
{
	CommandRecord &record = state.sent[state.messages++];
	record.destination = number;
	record.kind = 10 + type;
	snprintf(record.text, sizeof(record.text), "%s", text);
}
extern "C" MS unsigned Alias(const char *name) { return SND_FindAliasId(name); }
extern "C" MS int Print(char *buffer, size_t size, const char *fmt, int command, int sound)
{
	return _snprintf_legacy(buffer, size, fmt, command, sound);
}
extern "C" MS void Send(client_t *client, svscmd_type type, const char *fmt, const char *text)
{
	SV_SendServerCommand(client, type, fmt, text);
}
extern "C" MS void GameSend(ClientNum_t client, svscmd_type type, const char *text)
{
	SV_GameSendServerCommand(client, type, text);
}
extern "C" MS char *Format(const char *fmt, int first, unsigned long long second, unsigned long long third,
                            double z, int heading, int kind, int a, int b, int owner, int exitType, int time, int last)
{
	if (!strstr(fmt, "%f"))
		return va(fmt, first, static_cast<int>(second));
	double x, y;
	memcpy(&x, &second, sizeof(x));
	memcpy(&y, &third, sizeof(y));
	return va(fmt, first, x, y, z, heading, kind, a, b, owner, exitType, time, last);
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	maximum.type = DVAR_TYPE_INT;
	broadcast.type = DVAR_TYPE_BOOL;
	*reinterpret_cast<const dvar_t **>(image + offsets[4]) = com_maxclients;
	*reinterpret_cast<const dvar_t **>(image + offsets[5]) = g_broadcastLocalSound;
	*reinterpret_cast<client_t **>(image + offsets[6]) = svs.clients = clients;
	level.clients = binary.game->clients = spectators;
	scrMemTreePub.mt_buffer = strings;
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[7]) = scrMemTreePub;
	strcpy(strings + 28, "test_sound");
	strcpy(strings + 52, "alpha");
	strcpy(strings + 76, "north");
	strcpy(strings + 100, "exit");
	unsigned random = 78123;
	auto next = [&]() { return random = 1664525u * random + 1013904223u; };
	for (int seed = 0; seed < 270; ++seed)
	{
		scr_entref_t ref = {static_cast<unsigned short>(seed % 18), static_cast<unsigned short>(seed == 268), 0};
		gentity_t entity = {};
		entity.s.number = 17 - ref.entnum;
		entity.s.clientNum = (ref.entnum + 1) % 18;
		entity.client = seed == 269 ? nullptr : &state.client;
		initial.client.ps.unpredictableEventSequence = seed;
		maximum.current.integer = seed % 19;
		broadcast.current.enabled = seed % 4 < 2;
		level.time = binary.game->time = next();
		level.maxclients = binary.game->maxclients = next() % 19;
		for (auto &spectator : spectators)
		{
			spectator.spectatorClient = next() % 3 ? ref.entnum : 21;
			spectator.team = next() % 3 ? 9 : 2;
		}
		alias = seed % 7 ? next() : 0;
		args.vector = {{seed * 1.27f, -4.5f, -315.5f}};
		args.integers[0] = seed % 3 - 1;
		args.integers[1] = next();
		args.integers[4] = next();
		args.integers[6] = next();
		args.strings[0] = 1;
		args.strings[2] = 2;
		args.strings[3] = 3;
		args.strings[5] = 4;
		strings[76] = seed % 5 ? 'n' : 0;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			auto &target = binary.entities[ref.entnum];
			auto &actual = source.entities[ref.entnum];
			memcpy(&target, &entity, sizeof(entity));
			memcpy(&state, &initial, sizeof(state));
			RunScript(binary, methods[i], image + rvas[i], ref);
			state.vm = result;
			memcpy(&expected, &state, sizeof(state));
			memcpy(&actual, &entity, sizeof(entity));
			memcpy(&state, &initial, sizeof(state));
			RunScript(source, methods[i], nullptr, ref);
			state.vm = result;
			if (memcmp(&state, &expected, sizeof(state)) || memcmp(&target, &actual, sizeof(entity)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
