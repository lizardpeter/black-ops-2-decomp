// Check the level, the vote strings in transmission order and each integer returned to the VM.
#include "game_mp_script_probe.h"
#include "universal/dvar.h"

void GScr_WorldEntNumber();
void GScr_getStartTime();
void GScr_SetPlayerIgnoreRadiusDamage();
void GScr_IsPlayerNumber();
void GScr_GetTeamScore();
void GScr_SetTeamHasMeat();
void GScr_GetTeamPlayersAlive();
void GScr_SetRoundsPlayed();
void GScr_SetVoteString();
void GScr_SetVoteTime();
void GScr_SetVoteYesCount();
void GScr_SetVoteNoCount();
void GScr_SetTeamSpyplane();
void GScr_GetTeamSpyplane();
void GScr_SetTeamSatellite();
void GScr_GetTeamSatellite();
void GScr_GetAITriggerFlags();
void GScr_GetVehicleTriggerFlags();
void GScr_GetMaxVehicles();
void GScr_SetHostMigrationStatus();

static void (*const methods[])() = {
	GScr_WorldEntNumber,
	GScr_getStartTime,
	GScr_SetPlayerIgnoreRadiusDamage,
	GScr_IsPlayerNumber,
	GScr_GetTeamScore,
	GScr_SetTeamHasMeat,
	GScr_GetTeamPlayersAlive,
	GScr_SetRoundsPlayed,
	GScr_SetVoteString,
	GScr_SetVoteTime,
	GScr_SetVoteYesCount,
	GScr_SetVoteNoCount,
	GScr_SetTeamSpyplane,
	GScr_GetTeamSpyplane,
	GScr_SetTeamSatellite,
	GScr_GetTeamSatellite,
	GScr_GetAITriggerFlags,
	GScr_GetVehicleTriggerFlags,
	GScr_GetMaxVehicles,
	GScr_SetHostMigrationStatus,
};

static dvar_t maxClients;
const dvar_t *com_maxclients = &maxClients;
int Dvar_GetInt(const dvar_t *dvar) { return dvar->current.integer; }

struct ConfigStrings
{
	int count;
	int indices[4];
	char texts[4][32];
};
static ConfigStrings sent;
void SV_SetConfigstring(int index, const char *text)
{
	int slot = sent.count++;
	sent.indices[slot] = index;
	snprintf(sent.texts[slot], sizeof(sent.texts[slot]), "%s", text ? text : "(null)");
}
extern "C" MS char *Format(const char *fmt, int value) { return va(fmt, value); }
extern "C" MS void Config(int index, const char *text) { SV_SetConfigstring(index, text); }

static level_locals_t initial;
static gclient_t clients[18];
static char strings[48];

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	*reinterpret_cast<const dvar_t **>(image + offsets[4]) = com_maxclients;
	maxClients.type = DVAR_TYPE_INT;
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "change map");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[5]) = scrMemTreePub;
	unsigned random = 4441;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 128; ++seed)
	{
		maxClients.current.integer = seed % 19;
		for (int i = 0; i < 18; ++i)
		{
			clients[i].team = next() % 10;
			g_entities[i].client = &clients[i];
			g_entities[i].r.inuse = next() % 3 != 0;
			g_entities[i].health = static_cast<int>(next() % 4) - 1;
			binary.entities[i] = g_entities[i];
		}
		for (int i = 0; i < 10; ++i)
		{
			initial.teamScores[i] = next();
			initial.teamHasSpyplane[i] = next();
			initial.teamHasSatellite[i] = next();
			initial.teamHasMeat[i] = next();
		}
		initial.time = next();
		initial.startTime = next();
		initial.hostMigrationActive = seed & 2;
		initial.hostMigrationStart = next();
		initial.roundsPlayed = next();
		initial.bPlayerIgnoreRadiusDamageLatched = next();
		initial.voteTime = next();
		initial.voteYes = next();
		initial.voteNo = next();
		args.count = 2;
		args.teams[0] = seed % 10;
		args.integers[0] = seed < 32 ? seed - 2 : static_cast<int>(next());
		args.integers[1] = next();
		args.strings[0] = seed & 1;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			memcpy(binary.game, &initial, sizeof(initial));
			memcpy(source.game, &initial, sizeof(initial));
			sent = {};
			RunScript(binary, methods[i], image + rvas[i]);
			ScriptResult expected = result;
			ConfigStrings configs = sent;
			sent = {};
			RunScript(source, methods[i], nullptr);
			if (memcmp(binary.game, source.game, sizeof(initial)) || memcmp(&expected, &result, sizeof(result))
			    || memcmp(&sent, &configs, sizeof(sent)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
