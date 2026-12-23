// game/g_hudelem.cpp, Store build: hud elements scripts create.
#pragma once
#ifdef T6_STORE
#include "game/g_script.h"

struct game_hudelem_s
{
	hudelem_s elem;
	int clientNum;  // whose alone, or 0x3FF for a team's or everyone's
	int team;
	int archived;
};
static_assert(sizeof(game_hudelem_s) == 0x88, "game_hudelem_s");
extern game_hudelem_s g_hudelems[];

game_hudelem_s *HECmd_GetHudElem(scr_entref_t entref);

// The table of the fields scripts read and set
struct game_hudelem_field_t
{
	const char *name;
	unsigned int constId;
	int ofs;
	int size;
	int type;  // fieldtype_t
	int mask;
	int shift;
	void (*setter)(game_hudelem_s *hud, int offset);
	void (*getter)(game_hudelem_s *hud, int offset);
};
static_assert(__builtin_offsetof(game_hudelem_field_t, shift) == 0x1C, "game_hudelem_field_t.shift");
#endif
