// server/: the server's own state. server_t lists its fields up to the last one reconstructed code uses, at the
// server PDB's offsets or the Store revision's (SV_ClearServer's memset of all 0x16090 bytes at the Store MP's sv,
// 14210A6C0, ZM 142108740; G_Spawn's inlined SV_LocateGameData for the fields).
#pragma once

#include "game_mp/g_local_mp.h"

struct server_t
{
#ifdef T6_STORE
	unsigned char unknown0[0xA610];
#else
	unsigned char unknown0[0x9E10];
#endif
	gentity_t *gentities;
	int gentitySize;
	int num_entities;
	playerState_s *gameClients;
	int gameClientSize;
	actor_t *gameActors;
	int gameActorSize;
#ifdef T6_STORE
	unsigned char unknownA63C[0x16090 - 0xA63C];
#else
	unsigned char unknown9E2C[0x15888 - 0x9E2C];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(server_t) == 0x16090, "server_t");
static_assert(__builtin_offsetof(server_t, gentities) == 0xA610, "server_t.gentities");
static_assert(__builtin_offsetof(server_t, gameActorSize) == 0xA638, "server_t.gameActorSize");
#else
static_assert(sizeof(server_t) == 0x15888, "server_t");
static_assert(__builtin_offsetof(server_t, gentities) == 0x9E10, "server_t.gentities");
static_assert(__builtin_offsetof(server_t, gameActorSize) == 0x9E28, "server_t.gameActorSize");
#endif

extern server_t sv;  // sv_main_mp.cpp

#ifdef T6_STORE
// 006EBCB0  server/sv_game.cpp:460 (inlined in the Store build)
inline void SV_LocateGameData(gentity_t *gEnts, int numGEntities, int sizeofGEntity_t, playerState_s *clients,
                              int sizeofGameClient, actor_t *gameActors, int sizeofGameActors)
{
	sv.gentities = gEnts;
	sv.gentitySize = sizeofGEntity_t;
	sv.num_entities = numGEntities;
	sv.gameClients = clients;
	sv.gameClientSize = sizeofGameClient;
	sv.gameActors = gameActors;
	sv.gameActorSize = sizeofGameActors;
}
#else
void SV_LocateGameData(gentity_t *gEnts, int numGEntities, int sizeofGEntity_t, playerState_s *clients,
                       int sizeofGameClient, actor_t *gameActors, int sizeofGameActors);
#endif
