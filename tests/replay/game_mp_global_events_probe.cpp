// Check temporary event creation, linking and the disabled piece count at spawn.
#include "game_mp_script_probe.h"
void Scr_StopAllRumbles();
void GScr_EnableAllDestructiblePieces();

static void (*const methods[])() = {
	Scr_StopAllRumbles,
	GScr_EnableAllDestructiblePieces,
};
scr_const_t scr_const;
int disabledPieceCount;

struct State
{
	gentity_t entity;
	int beforeSpawn;
	int after;
	int linked;
	ScriptResult vm;
};
static State state, expected;
static int *count;

gentity_t *G_Spawn()
{
	state.beforeSpawn = *count;
	return &state.entity;
}
void SV_LinkEntity(gentity_t *ent) { state.linked = ent == &state.entity ? ent->s.eType : -1; }
void Scr_SetString(unsigned short *to, unsigned from) { *to = from; }
extern "C" MS gentity_t *Spawn() { return G_Spawn(); }
extern "C" MS void Link(gentity_t *ent) { SV_LinkEntity(ent); }
extern "C" MS void SetString(unsigned short *to, unsigned from) { Scr_SetString(to, from); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	for (int seed = 0; seed < 128; ++seed)
	{
		scr_const.tempEntity = 91 + seed;
		*reinterpret_cast<scr_const_t *>(image + offsets[4]) = scr_const;
		level.time = binary.game->time = 201 + 16 * seed;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			for (int pass = 0; pass < 2; ++pass)
			{
				memset(&state, 0, sizeof(state));
				memset(&state.entity, 127 + seed, sizeof(state.entity));
				count = pass ? &disabledPieceCount : reinterpret_cast<int *>(image + offsets[5]);
				*count = seed;
				RunScript(pass ? source : binary, methods[i], pass ? nullptr : image + rvas[i]);
				state.vm = result;
				state.after = *count;
				if (!pass)
					memcpy(&expected, &state, sizeof(state));
				else if (memcmp(&expected, &state, sizeof(state)))
					return (i + 1) * 1000 + seed;
			}
		}
	}
	return 0;
}
