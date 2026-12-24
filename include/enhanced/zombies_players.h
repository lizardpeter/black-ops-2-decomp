#pragma once

// Zombies with more than four players in one team (P0185 to P0188; Store ZM): a playlist with room for eight
// (enhanced/demonware/local_playlists.cpp) is what asks for it. docs/enhanced-build.md, "More than four in Zombies".

constexpr int zombiesPlayersOriginal = 4;

// The most players the match has room for: com_maxclients
int ZombiesPlayers_Most();

struct ScriptParseTree;
// The map's scripts are looked up as it loads: the one that ends a match with a fifth player gets the match's number, and
// those that put each player on one of four places count to eight.
void ZombiesPlayers_Script(const char *name, ScriptParseTree *script);
// Before the map's entities are made: with room for more than four players it gets the places for them.
void ZombiesPlayers_MapStart();
