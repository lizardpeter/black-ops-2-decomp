// Drive tag allocation, bone validation, masks and loop fades through the public script methods.
// Leave the temporary entity and sound helpers in both programs intact, stubbing spawn and link.
#include "game_mp_script_probe.h"
#include "universal/dvar.h"
#include "server/server.h"

void ScrCmd_PlaySound(scr_entref_t);
void ScrCmd_PlaySoundOnTag(scr_entref_t);
void ScrCmd_PlaySoundToTeam(scr_entref_t);
void ScrCmd_PlayLoopSound(scr_entref_t);
void ScrCmd_StopLoopSound(scr_entref_t);
void ScrCmd_StopSounds(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	ScrCmd_PlaySound,
	ScrCmd_PlaySoundOnTag,
	ScrCmd_PlaySoundToTeam,
	ScrCmd_PlayLoopSound,
	ScrCmd_StopLoopSound,
	ScrCmd_StopSounds,
};
scr_const_t scr_const;
server_t sv;
static dvar_t maximum, developer;
const dvar_t *com_maxclients = &maximum;
const dvar_t *com_developer = &developer;
static char strings[128];
static gclient_t players[18];
static unsigned soundId, tag;
static int bone;
struct State
{
	gentity_t entity;
	gentity_t temp;
	gclient_t client;
	int selected;
	int linked;
	int created;
	int lookup;
	int alias;
	int checked;
	int config;
	ScriptResult vm;
};
static State initial, state, expected;

int Dvar_GetInt(const dvar_t *dvar) { return dvar->current.integer; }
gentity_t *GetEntity(scr_entref_t ref)
{
	state.selected = ref.entnum;
	return &state.entity;
}
gentity_t *G_Spawn()
{
	++state.created;
	return &state.temp;
}
void SV_LinkEntity(gentity_t *entity) { state.linked = entity == &state.temp ? entity->s.eType : -1; }
void Scr_SetString(unsigned short *to, unsigned from) { *to = from; }
unsigned SND_FindAliasId(const char *name)
{
	state.alias = name == strings + 28 ? 1 : -1;
	return soundId;
}
unsigned Scr_GetConstLowercaseString(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 9);
	return tag;
}
int SV_DObjGetBoneIndex(const gentity_t *entity, unsigned name)
{
	state.checked = entity == &state.entity && tag == name ? 1 : -1;
	return bone;
}
unsigned SL_FindLowercaseString(const char *name)
{
	state.lookup = name == strings + 52 ? 1 : -1;
	return 25;
}
void SV_SetConfigstring(int index, const char *name)
{
	state.config = name == strings + 52 ? index : -1;
}
void Com_Error(errorParm_t code, const char *fmt, ...)
{
	va_list values;
	va_start(values, fmt);
	vsnprintf(result.message, sizeof(result.message), fmt, values);
	va_end(values);
	result.error = code + 32;
	longjmp(onError, 1);
}

extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS gentity_t *Spawn() { return G_Spawn(); }
extern "C" MS void Link(gentity_t *entity) { SV_LinkEntity(entity); }
extern "C" MS void SetString(unsigned short *to, unsigned from) { Scr_SetString(to, from); }
extern "C" MS unsigned Alias(const char *name) { return SND_FindAliasId(name); }
extern "C" MS unsigned Lower(scriptInstance_t inst, unsigned i) { return Scr_GetConstLowercaseString(inst, i); }
extern "C" MS int Bone(const gentity_t *entity, unsigned name) { return SV_DObjGetBoneIndex(entity, name); }
extern "C" MS unsigned Lookup(const char *name) { return SL_FindLowercaseString(name); }
extern "C" MS void Config(int index, const char *name) { SV_SetConfigstring(index, name); }
extern "C" MS void Drop(errorParm_t code, const char *fmt, int start, const char *name) { Com_Error(code, fmt, start, name); }
extern "C" MS char *Format(const char *fmt, unsigned long long arg, const char *extra)
{
	if (strstr(fmt, "%s"))
		return va(fmt, reinterpret_cast<const char *>(arg), extra);
	if (strstr(fmt, "%f"))
	{
		double value;
		memcpy(&value, &arg, sizeof(value));
		return va(fmt, value);
	}
	return va(fmt, static_cast<int>(arg));
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	maximum.type = developer.type = DVAR_TYPE_INT;
	*reinterpret_cast<const dvar_t **>(image + offsets[4]) = com_maxclients;
	*reinterpret_cast<const dvar_t **>(image + offsets[8]) = com_developer;
	scr_const.tempEntity = 72;
	scr_const.tag_origin = 1;
	scr_const._ = 99;
	*reinterpret_cast<scr_const_t *>(image + offsets[5]) = scr_const;
	auto &server = *reinterpret_cast<server_t *>(image + offsets[6]);
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "test_sound");
	strcpy(strings + 52, "tag_flash");
	strcpy(strings + 76, "weapon_model");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[7]) = scrMemTreePub;
	unsigned random = 0x7213;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	const float fades[] = {-1, 0, 0.125f, 1.1234f, 32.0f, 32.01f, __builtin_nanf("")};
	const scr_entref_t ref = {27, 0, 412};
	for (int seed = 0; seed < 360; ++seed)
	{
		maximum.current.integer = seed % 19;
		developer.current.integer = seed % 3;
		for (int i = 0; i < 18; ++i)
		{
			players[i].team = next() % 4;
			g_entities[i].client = &players[i];
			g_entities[i].r.inuse = next() % 3 != 0;
			g_entities[i].s.number = 17 - i;
			binary.entities[i] = g_entities[i];
		}
		level.time = binary.game->time = next();
		soundId = seed % 7 ? next() : 0;
		tag = seed % 4 ? 2 : 1;
		bone = seed % 3 - 1;
		initial.entity.model = 7;
		initial.entity.client = seed & 1 ? &state.client : nullptr;
		initial.entity.s.number = 27;
		initial.entity.s.eventSequence = seed;
		initial.client.ps.unpredictableEventSequence = seed;
		initial.entity.s.loopSoundFade = next();
		initial.entity.s.loopSoundId = next();
		initial.entity.r.svFlags = next();
		initial.entity.currentOrigin = {{11.5f, -22.9f, 3.2f}};
		initial.temp.r.svFlags = next();
		initial.temp.s.clientMask[0] = next();
		sv.configstrings[0x436 + initial.entity.model] = 3;
		for (int i = 1; i < 64; ++i)
			sv.configstrings[0xA41 + i] = i > seed % 64 ? 99 : seed % 5 != 2 && i == 4 ? 25 : 17;
		memcpy(server.configstrings, sv.configstrings, sizeof(sv.configstrings));
		args.count = seed % 5;
		args.teams[1] = seed % 4;
		args.strings[0] = 1;
		args.strings[1] = 2;
		args.numbers[0] = args.numbers[1] = fades[seed % 7];
		args.entity.entnum = seed % 21;
		args.entity.classnum = seed % 11 == 0;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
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
