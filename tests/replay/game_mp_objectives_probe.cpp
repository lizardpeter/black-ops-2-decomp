// Include every byte of every objective and both masks to catch partial updates.
#include "game_mp_script_probe.h"

void Scr_Objective_Delete();
void Scr_Objective_Position();
void Scr_Objective_OnEntity();
void Scr_Objective_ClearEntity();
void Scr_Objective_SetVisibleToPlayer();
void Scr_Objective_SetInvisibleToPlayer();
void Scr_Objective_SetVisibleToAll();
void Scr_Objective_SetInvisibleToAll();
void Scr_Objective_SetPlayerUsing();
void Scr_Objective_ClearPlayerUsing();
void Scr_Objective_ClearAllUsing();
void Scr_Objective_SetProgress();
void Scr_Objective_SetGamemodeFlags();
void Scr_Objective_GetGamemodeFlags();
void GScr_Objective_Team();
void GScr_Objective_VisibleTeams();

static void (*const methods[])() = {
	Scr_Objective_Delete,
	Scr_Objective_Position,
	Scr_Objective_OnEntity,
	Scr_Objective_ClearEntity,
	Scr_Objective_SetVisibleToPlayer,
	Scr_Objective_SetInvisibleToPlayer,
	Scr_Objective_SetVisibleToAll,
	Scr_Objective_SetInvisibleToAll,
	Scr_Objective_SetPlayerUsing,
	Scr_Objective_ClearPlayerUsing,
	Scr_Objective_ClearAllUsing,
	Scr_Objective_SetProgress,
	Scr_Objective_SetGamemodeFlags,
	Scr_Objective_GetGamemodeFlags,
	GScr_Objective_Team,
	GScr_Objective_VisibleTeams,
};

extern "C" MS char *Format(const char *fmt, int n, int max) { return va(fmt, n, max); }

struct State
{
	objective_t objectives[32];
	int masks[32][2];
	gentity_t entities[2];
	ScriptResult script;
};
static State initial, expected, actual;
static gclient_t player;

static void Run(State &out, ScriptContext context, unsigned i, unsigned char *original)
{
	auto &game = *context.game;
	memcpy(game.objectives, initial.objectives, sizeof(initial.objectives));
	memcpy(game.objectivesClientMask, initial.masks, sizeof(initial.masks));
	memcpy(context.entities + 5, initial.entities, sizeof(initial.entities));
	RunScript(context, methods[i], original);
	memcpy(out.objectives, game.objectives, sizeof(out.objectives));
	memcpy(out.masks, game.objectivesClientMask, sizeof(out.masks));
	memcpy(out.entities, context.entities + 5, sizeof(out.entities));
	out.script = result;
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	unsigned random = 0x589244;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 256; ++seed)
	{
		for (auto &objective : initial.objectives)
		{
			memset(&objective, next() >> 24, sizeof(objective));
			objective.entNum = seed & 4 ? ENTITYNUM_NONE : 5;
		}
		for (auto &mask : initial.masks)
			for (int &word : mask)
				word = next();
		initial.entities[0].r.inuse = seed & 2;
		initial.entities[0].r.svFlags = next();
		initial.entities[1].s.number = (seed / 4) % 32;
		initial.entities[1].r.svFlags = next();
		initial.entities[1].client = seed & 1 ? &player : nullptr;
		args.count = 2;
		args.integers[0] = seed % 34 - 1;
		args.integers[1] = next();
		args.teams[1] = next();
		args.numbers[1] = (seed - 70) / 100.0f;
		args.vector.x = seed * 0.9f;
		args.vector.y = seed * -0.1f;
		args.vector.z = -0.5f;
		args.entity.entnum = 6;
		args.entity.classnum = seed % 5 == 0;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			Run(expected, Context(image, offsets), i, image + rvas[i]);
			Run(actual, Context(nullptr, offsets), i, nullptr);
			if (memcmp(&expected, &actual, sizeof(actual)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
