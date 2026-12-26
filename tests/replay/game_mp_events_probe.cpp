// Keep both event paths intact. Supply existing rumble names or an empty argument.
#include "game_mp_script_probe.h"
#include "server/server.h"

void ScrCmd_StopRumble(scr_entref_t);
void GScr_SendKillstreakDamageEvent(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	ScrCmd_StopRumble,
	GScr_SendKillstreakDamageEvent,
};
scr_const_t scr_const;
server_t sv;
static char strings[56];
struct State
{
	gentity_t ent;
	gclient_t client;
	gentity_t temp;
	int selected;
	int linked;
	int lookup;
	ScriptResult vm;
};
static State initial, state, expected;

gentity_t *GetEntity(scr_entref_t ref)
{
	state.selected = ref.entnum;
	return &state.ent;
}
gentity_t *G_Spawn() { return &state.temp; }
void SV_LinkEntity(gentity_t *ent) { state.linked = ent == &state.temp ? ent->s.eType : -1; }
void Scr_SetString(unsigned short *to, unsigned from) { *to = from; }
unsigned SL_FindLowercaseString(const char *name)
{
	state.lookup = name == strings + 28 ? 1 : -1;
	return 21;
}
extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS gentity_t *Spawn() { return G_Spawn(); }
extern "C" MS void Link(gentity_t *ent) { SV_LinkEntity(ent); }
extern "C" MS void SetString(unsigned short *to, unsigned from) { Scr_SetString(to, from); }
extern "C" MS unsigned Lookup(const char *name) { return SL_FindLowercaseString(name); }
extern "C" MS char *Format(const char *fmt, const char *name) { return va(fmt, name); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scr_const.tempEntity = 91;
	scr_const._ = 13;
	*reinterpret_cast<scr_const_t *>(image + offsets[4]) = scr_const;
	auto &server = *reinterpret_cast<server_t *>(image + offsets[5]);
	scrMemTreePub.mt_buffer = strings;
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[6]) = scrMemTreePub;
	const scr_entref_t ref = {12, 0, 8};
	args.strings[0] = 1;
	for (int seed = 0; seed < 360; ++seed)
	{
		level.time = binary.game->time = 300 * seed;
		args.count = seed % 3;
		args.integers[0] = seed - 18;
		strcpy(strings + 28, seed % 7 ? "blast" : "");
		for (int slot = 1; slot < 48; ++slot)
			sv.configstrings[0x3F2 + slot] = server.configstrings[0x3F2 + slot] = slot == seed % 47 + 1 ? 21 : 14;
		initial.ent.r.svFlags = 255;
		initial.ent.s.lerp.eFlags = initial.client.ps.eFlags = -1;
		initial.ent.s.eventSequence = initial.client.ps.unpredictableEventSequence = seed & 255;
		initial.client.ps.clientNum = seed % 18;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			initial.ent.client = methods[i] == ScrCmd_StopRumble && (seed & 1) ? nullptr : &state.client;
			memcpy(&state, &initial, sizeof(state));
			RunScript(binary, methods[i], image + rvas[i], ref);
			state.vm = result;
			memcpy(&expected, &state, sizeof(state));
			memcpy(&state, &initial, sizeof(state));
			RunScript(source, methods[i], nullptr, ref);
			state.vm = result;
			if (memcmp(&state, &expected, sizeof(state)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
