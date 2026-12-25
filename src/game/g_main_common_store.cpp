// game/g_main_common.cpp, Store build: what the server game does with all the players. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "game/g_main_common.cpp"
#ifdef T6_STORE
#include "client/cl_parse.h"
#include "game/g_scr_main_store.h"

extern "C" void qsort(void *base, unsigned long long count, unsigned long long size, int (*compare)(const void *, const void *));
extern const dvar_t *g_connectpaths;

// server_mp's SV_GetClientState (inlined): of a slot in svs.clients, 0x4E380 bytes each
static int SV_ClientState(int clientNum)  // name made up
{
	return *reinterpret_cast<int *>(svs_clients + 0x4E380 * static_cast<long long>(clientNum));
}

enum
{
	SB_TYPE_SCORE = 2,  // of scoreboardColumnType_t
	SB_TYPE_KDRATIO = 12,
};

// 005E8000  game/g_main_common.cpp:1103 (140297D60): who comes first among two client numbers: those who play over those
// who are leaving, connecting or watching, then the higher first column of the scoreboard, then the fewer deaths
int SortRanks(const void *a, const void *b)
{
	const int numberA = *static_cast<const int *>(a);
	const int numberB = *static_cast<const int *>(b);
	const gclient_t *ca = &level.clients[numberA];
	const gclient_t *cb = &level.clients[numberB];
	if (SV_ClientState(numberA) == 2)
		return 1;
	if (SV_ClientState(numberB) == 2)
		return -1;
	if (ca->connected == 1)  // connecting
		return 1;
	if (cb->connected == 1)
		return -1;
	if (ca->team == TEAM_SPECTATOR && cb->team == TEAM_SPECTATOR)
	{
		if (ca < cb)
			return -1;
		return ca > cb;
	}
	if (ca->team == TEAM_SPECTATOR)
		return 1;
	if (cb->team == TEAM_SPECTATOR)
		return -1;
	float valueA;
	float valueB;
	if (level.scoreboardColumnTypes[0] == SB_TYPE_SCORE)
	{
		valueA = static_cast<float>(ca->score);
		valueB = static_cast<float>(cb->score);
	}
	else if (level.scoreboardColumnTypes[0] == SB_TYPE_KDRATIO)
	{
		float deathsA = static_cast<float>(ca->deaths);
		if (deathsA == 0.0f)
			deathsA = 1.0f;
		float deathsB = static_cast<float>(cb->deaths);
		valueA = static_cast<float>(ca->kills) / deathsA;
		if (deathsB == 0.0f)
			deathsB = 1.0f;
		valueB = static_cast<float>(cb->kills) / deathsB;
	}
	else
	{
		valueA = static_cast<float>(ca->scoreboardColumns[0]);
		valueB = static_cast<float>(cb->scoreboardColumns[0]);
	}
	if (valueA > valueB)
		return -1;
	if (valueA < valueB)
		return 1;
	if (ca->deaths < cb->deaths)
		return -1;
	return ca->deaths > cb->deaths;
}

// 005E81D0  game/g_main_common.cpp:1269 (140297EB0)
bool G_ExitAfterConnectPaths()
{
	return Dvar_GetInt(g_connectpaths) > 1;
}

// 005E8220  game/g_main_common.cpp:1312 (140297F10): who is connected, best first, and each one's place
void CalculateRanks()
{
	level.numConnectedClients = 0;
	level.numVotingClients = 0;
	for (int i = 0; i < level.maxclients; ++i)
	{
		if (!level.clients[i].connected)
			continue;
		level.sortedClients[level.numConnectedClients++] = i;
		if (level.clients[i].team != TEAM_SPECTATOR && level.clients[i].connected == CON_CONNECTED)
			++level.numVotingClients;
	}
	qsort(level.sortedClients, level.numConnectedClients, sizeof(int), SortRanks);
	for (int i = 0; i < level.numConnectedClients; ++i)
		level.clients[level.sortedClients[i]].place = i + 1;
	level.bUpdateScoresForIntermission = 1;
}
#endif
