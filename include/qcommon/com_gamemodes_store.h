// qcommon/com_gamemodes.cpp: the kind of match, as the Store builds test it inline
#pragma once
#ifdef T6_STORE
extern "C" unsigned int store_143ED8224;  // sGameModeState
enum eGameModes
{
	GAMEMODE_PUBLIC_MATCH = 0,
	GAMEMODE_PRIVATE_MATCH = 1,
	GAMEMODE_LOCAL_SPLITSCREEN = 2,
	GAMEMODE_WAGER_MATCH = 3,
	GAMEMODE_BASIC_TRAINING = 4,
	GAMEMODE_THEATER = 5,
	GAMEMODE_LEAGUE_MATCH = 6,
};
inline bool Com_GameMode_IsMode(eGameModes mode)
{
	return (store_143ED8224 & (1u << mode)) != 0;
}
#endif
