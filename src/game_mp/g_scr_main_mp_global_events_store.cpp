// game_mp/g_scr_main_mp.cpp, Store MP and Zombies
#ifdef T6_STORE
#include "game_mp/g_local_mp.h"

gentity_t *G_TempEntity(const vec3_t &origin, int event);
// Name made up. IsDestructiblePieceDisabled (007C5DD0) searches this many entries.
extern int disabledPieceCount;

// 00623EE0  g_scr_main_mp.cpp:11674 (1402E6960)
void Scr_StopAllRumbles()
{
	G_TempEntity(vec3_t{}, 0x75)->s.eventParm = 0;
}

// 00627CF0  g_scr_main_mp.cpp:15367 (1402ECED0)
void GScr_EnableAllDestructiblePieces()
{
	disabledPieceCount = 0;  // EnableAllDestructiblePieces, inlined (007C5DC0)
	G_TempEntity(vec3_t{}, 0xD3)->s.eventParm = 0;
}
#endif
