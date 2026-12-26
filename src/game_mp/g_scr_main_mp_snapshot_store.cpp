// game_mp/g_scr_main_mp.cpp: player, entity and dropped weapon lists and snapshot acknowledgement.
#ifdef T6_STORE
#include "game/g_scr_main_store.h"

extern const dvar_t *com_maxclients;
static_assert(__builtin_offsetof(gclient_t, connected) == 0x5428, "gclient_t.sess.connected");
static_assert(__builtin_offsetof(client_t, header.netchan.outgoingSequence) == 0x18, "netchan.outgoingSequence");
enum { CS_ACTIVE = 5 };

static bool GetPlayerTeamFilter(int &team)
{
	if (!Scr_GetNumParam(SCRIPTINSTANCE_SERVER) || Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0) == scr_const.all)
		return false;
	team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	return true;
}

// 00615130  g_scr_main_mp.cpp:1089 (1402CFFE0)
void Scr_GetPlayers()
{
	int team = 1;
	bool filter = GetPlayerTeamFilter(team);
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	int maxClients = Dvar_GetInt(com_maxclients);
	for (int i = 0; i < maxClients; ++i)
	{
		gclient_t *client = g_entities[i].client;
		if (client && client->connected == CON_CONNECTED && (!filter || client->team == team))
		{
			Scr_AddEntity(&g_entities[i]);
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}

// 006151F0  g_scr_main_mp.cpp:1150 (1402D0100)
void Scr_CountPlayers()
{
	int team = 1;
	bool filter = GetPlayerTeamFilter(team);
	int count = 0;
	int maxClients = Dvar_GetInt(com_maxclients);
	for (int i = 0; i < maxClients; ++i)
	{
		// B1016: unlike GetPlayers the count includes clients still connecting.
		gclient_t *client = g_entities[i].client;
		if (client && (!filter || client->team == team))
			++count;
	}
	Scr_AddInt(SCRIPTINSTANCE_SERVER, count);
}

// 006152B0  g_scr_main_mp.cpp:1216 (1402D0250)
void Scr_GetEntByNum()
{
	unsigned number = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (number < MAX_GENTITIES && g_entities[number].r.inuse)
		Scr_AddEntity(&g_entities[number]);
}

// 006222D0  g_scr_main_mp.cpp:10354 (1402E3490)
void GScr_GetDroppedWeapons()
{
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	for (const EntHandle &handle : level.droppedWeaponCue)
	{
		if (handle.number)
		{
			Scr_AddEntity(&g_entities[handle.number - 1]);
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}

// 006278C0  g_scr_main_mp.cpp:15098 (1402EC780)
void Scr_GetSnapshotIndexArray()
{
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	int maxClients = Dvar_GetInt(com_maxclients);
	for (int i = 0; i < maxClients; ++i)
	{
		const clientHeader_t &client = svs.clients[i].header;
		if (client.state == CS_ACTIVE)
			Scr_AddInt(SCRIPTINSTANCE_SERVER, static_cast<int>(static_cast<unsigned>(client.netchan.outgoingSequence) + 1));
		else
			Scr_AddUndefined(SCRIPTINSTANCE_SERVER);
		Scr_AddArray(SCRIPTINSTANCE_SERVER);
	}
	// B1017: the reader expects this deadline at index 18 even when maxClients is smaller.
	Scr_AddInt(SCRIPTINSTANCE_SERVER, static_cast<int>(static_cast<unsigned>(level.time) + 1000));
	Scr_AddArray(SCRIPTINSTANCE_SERVER);
}

// 00627940  g_scr_main_mp.cpp:15131 (1402EC900)
void Scr_SnapshotAcknowledged()
{
	if (Scr_GetPointerType(SCRIPTINSTANCE_SERVER, 0) != VAR_ARRAY)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("Parameter (%s) must be an array", Scr_GetTypeName(SCRIPTINSTANCE_SERVER, 0)));
	unsigned id = Scr_GetObject(SCRIPTINSTANCE_SERVER, 0);
	unsigned count = GetArraySize(SCRIPTINSTANCE_SERVER, id);
	bool acknowledged = true;
	for (unsigned i = 0; i < count; ++i)
	{
		unsigned key = GetArrayVariable(SCRIPTINSTANCE_SERVER, id, i);
		const ChildVariableValue &entry = gScrVarGlob[SCRIPTINSTANCE_SERVER].childVariableValue[key];
		if (entry.type != VAR_INTEGER)
			continue;
		int value = static_cast<int>(entry.u.value);
		if (i >= MAX_CLIENTS)
		{
			if (level.time >= value)
				acknowledged = true;
		}
		else if (svs.clients[i].header.state == CS_ACTIVE && value < svs.clients[i].messageAcknowledge)
		{
			// B1018: advancing past the stored index clears the result until the deadline.
			acknowledged = false;
		}
	}
	if (acknowledged)
		Scr_AddInt(SCRIPTINSTANCE_SERVER, 1);
	else
		Scr_AddUndefined(SCRIPTINSTANCE_SERVER);
}
#endif
