// game_mp/g_scr_main_mp.cpp, Store build: level state, team equipment and vote config strings.
#ifdef T6_STORE
#include "game/g_scr_main_store.h"

extern const dvar_t *com_maxclients;

// 0061B7E0  g_scr_main_mp.cpp:6035 (1402D9110)
void GScr_WorldEntNumber()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, ENTITYNUM_WORLD);
}

// 0061BD00  g_scr_main_mp.cpp:6320 (1402D98C0)
void GScr_getStartTime()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, level.startTime);
}

// 0061F050  g_scr_main_mp.cpp:8695 (1402DF5B0)
void GScr_SetPlayerIgnoreRadiusDamage()
{
	level.bPlayerIgnoreRadiusDamageLatched = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
}

// 00621E30  g_scr_main_mp.cpp:10083 (1402E2D50)
void GScr_IsPlayerNumber()
{
	int number = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, number >= 0 && number < MAX_CLIENTS);
}

// 006220B0  g_scr_main_mp.cpp:10203 (1402E3120)
void GScr_GetTeamScore()
{
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, level.teamScores[team]);
}

// 00622120  g_scr_main_mp.cpp:10244 (1402E3200)
void GScr_SetTeamHasMeat()
{
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	level.teamHasMeat[team] = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
}

// 00622270  g_scr_main_mp.cpp:10323 (1402E33A0)
void GScr_GetTeamPlayersAlive()
{
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	int count = 0;
	int maxClients = Dvar_GetInt(com_maxclients);
	for (int i = 0; i < maxClients; ++i)
	{
		const gentity_t &ent = g_entities[i];
		if (ent.r.inuse && ent.client->team == team && ent.health > 0)
			++count;
	}
	Scr_AddInt(SCRIPTINSTANCE_SERVER, count);
}

// 00623840  g_scr_main_mp.cpp:11197 (1402E5670)
void GScr_SetRoundsPlayed()
{
	level.roundsPlayed = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
}

// 00623C10  g_scr_main_mp.cpp:11476 (1402E65C0)
void GScr_SetVoteString()
{
	SV_SetConfigstring(16, Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	SV_SetConfigstring(15, va("%i", level.voteTime));
	SV_SetConfigstring(17, va("%i", level.voteYes));
	SV_SetConfigstring(18, va("%i", level.voteNo));
}

// 00623C70  g_scr_main_mp.cpp:11497 (1402E6660)
void GScr_SetVoteTime()
{
	SV_SetConfigstring(15, va("%i", Scr_GetInt(SCRIPTINSTANCE_SERVER, 0)));
	SV_SetConfigstring(17, va("%i", level.voteYes));
	SV_SetConfigstring(18, va("%i", level.voteNo));
}

// 00623CD0  g_scr_main_mp.cpp:11518 (1402E66D0)
void GScr_SetVoteYesCount()
{
	SV_SetConfigstring(17, va("%i", Scr_GetInt(SCRIPTINSTANCE_SERVER, 0)));
	SV_SetConfigstring(18, va("%i", level.voteNo));
}

// 00623D10  g_scr_main_mp.cpp:11537 (1402E6720)
void GScr_SetVoteNoCount()
{
	SV_SetConfigstring(18, va("%i", Scr_GetInt(SCRIPTINSTANCE_SERVER, 0)));
}

// 006261F0  g_scr_main_mp.cpp:13799 (1402EA1E0)
void GScr_SetTeamSpyplane()
{
	int value = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	level.teamHasSpyplane[team] = value;
}

// 00626220  g_scr_main_mp.cpp:13816 (1402EA210)
void GScr_GetTeamSpyplane()
{
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, level.teamHasSpyplane[team]);
}

// 00626240  g_scr_main_mp.cpp:13833 (1402EA280)
void GScr_SetTeamSatellite()
{
	int value = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	level.teamHasSatellite[team] = value;
}

// 00626270  g_scr_main_mp.cpp:13851 (1402EA2B0)
void GScr_GetTeamSatellite()
{
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, level.teamHasSatellite[team]);
}

// 00627B80  g_scr_main_mp.cpp:15240 (1402ECA90)
void GScr_GetAITriggerFlags()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, 7);
}

// 00627BE0  g_scr_main_mp.cpp:15284 (1402ECC40)
void GScr_GetVehicleTriggerFlags()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, 16);
}

// 00627BE0  g_scr_main_mp.cpp:15284 (1402ECCF0)
void GScr_GetMaxVehicles()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, 16);
}

// 0062ACB0  g_scr_main_mp.cpp:17384 (1402F1270)
void GScr_SetHostMigrationStatus()
{
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
	{
		level.hostMigrationStart = level.time;
		level.hostMigrationActive = true;
	}
	else
	{
		level.hostMigrationActive = false;
	}
}
#endif
