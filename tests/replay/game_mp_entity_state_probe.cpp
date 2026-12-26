// Exercise player and nonplayer storage separately. Compare the full entity and client, VM returns,
// error text, selection of attachment or ground entity, and contents at the time of relinking.
#include "game_mp_script_probe.h"
#include "universal/dvar.h"

void ScrCmd_SetVisibleToPlayer(scr_entref_t);
void ScrCmd_SetInvisibleToPlayer(scr_entref_t);
void ScrCmd_SetVisibleToTeam(scr_entref_t);
void ScrCmd_SetVisibleToAllExceptTeam(scr_entref_t);
void ScrCmd_GetLinkedEnt(scr_entref_t);
void ScrCmd_GetNormalHealth(scr_entref_t);
void ScrCmd_SetNormalHealth(scr_entref_t);
void GScr_SetCameraSpikeActive(scr_entref_t);
void ScrCmd_SetContents(scr_entref_t);
void ScrCmd_GetStance(scr_entref_t);
void GScr_DepthInWater(scr_entref_t);
void GScr_SetEntityWeapon(scr_entref_t);
void GScr_SetClientFlag(scr_entref_t);
void GScr_GetClientFlag(scr_entref_t);
void GScr_GetGroundEnt(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	ScrCmd_SetVisibleToPlayer,
	ScrCmd_SetInvisibleToPlayer,
	ScrCmd_SetVisibleToTeam,
	ScrCmd_SetVisibleToAllExceptTeam,
	ScrCmd_GetLinkedEnt,
	ScrCmd_GetNormalHealth,
	ScrCmd_SetNormalHealth,
	GScr_SetCameraSpikeActive,
	ScrCmd_SetContents,
	ScrCmd_GetStance,
	GScr_DepthInWater,
	GScr_SetEntityWeapon,
	GScr_SetClientFlag,
	GScr_GetClientFlag,
	GScr_GetGroundEnt,
};
scr_const_t scr_const;
WeaponVariantDef *bg_weaponVariantDefs[256];
static WeaponVariantDef variant;
static WeaponDef def;
static dvar_t maximum;
const dvar_t *com_maxclients = &maximum;
static char strings[48];
static gclient_t otherClients[18];
static gentity_t *active;
static gentity_t parent;
static tagInfo_t tag;
static Weapon weapon;
static float waterHeight;
struct State
{
	gclient_t client;
	int entity;
	unsigned constant;
	int selected;
	int linked;
	int contents;
	int found;
	int destination;
	char command[24];
	bool water;
	ScriptResult vm;
};
static State initial, state, expected;

int Dvar_GetInt(const dvar_t *dvar) { return dvar->current.integer; }
gentity_t *GetEntity(scr_entref_t ref)
{
	state.entity = ref.entnum;
	return active;
}
LocalClientNum_t Com_LocalClients_GetPrimary() { return LOCAL_CLIENT_0; }
unsigned Scr_GetEntityId(scriptInstance_t inst, int entnum, unsigned type, LocalClientNum_t client)
{
	return 0x1000 + entnum + 0x10000 * (type + client + inst);
}
void Scr_AddObject(scriptInstance_t inst, unsigned id) { state.selected = id + inst; }
void Scr_AddConstString(scriptInstance_t inst, unsigned id) { state.constant = id + inst; }
void SV_LinkEntity(gentity_t *entity)
{
	state.linked = entity == active ? 1 : -1;
	state.contents = entity->contents;
}
Weapon BG_FindWeaponForName(const char *name)
{
	state.found = name == strings + 28 ? 1 : -1;
	return weapon;
}
void SV_GameSendServerCommand(ClientNum_t client, svscmd_type type, const char *text)
{
	state.destination = client + 100 * type;
	snprintf(state.command, sizeof(state.command), "%s", text);
}
float CM_GetWaterHeight(const vec3_t &point, float top, float bottom)
{
	state.water = &point == &active->currentOrigin && top == 200.0f && bottom == -200.0f;
	return waterHeight;
}

extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS unsigned EntityId(scriptInstance_t inst, int n, unsigned type, LocalClientNum_t client)
{
	return Scr_GetEntityId(inst, n, type, client);
}
extern "C" MS void Object(scriptInstance_t inst, unsigned id) { Scr_AddObject(inst, id); }
extern "C" MS void Constant(scriptInstance_t inst, unsigned id) { Scr_AddConstString(inst, id); }
extern "C" MS void Link(gentity_t *entity) { SV_LinkEntity(entity); }
extern "C" MS Weapon Find(const char *name) { return BG_FindWeaponForName(name); }
extern "C" MS void Send(ClientNum_t client, svscmd_type type, const char *text) { SV_GameSendServerCommand(client, type, text); }
extern "C" MS float Water(const vec3_t &point, float top, float bottom) { return CM_GetWaterHeight(point, top, bottom); }
extern "C" MS char *Format(const char *fmt, unsigned long long arg, int extra)
{
	if (strstr(fmt, "%s"))
		return va(fmt, reinterpret_cast<const char *>(arg));
	return va(fmt, static_cast<int>(arg), extra);
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	maximum.type = DVAR_TYPE_INT;
	*reinterpret_cast<const dvar_t **>(image + offsets[4]) = com_maxclients;
	scr_const.prone = 17;
	scr_const.crouch = 43;
	scr_const.stand = 88;
	*reinterpret_cast<scr_const_t *>(image + offsets[5]) = scr_const;
	*reinterpret_cast<LocalClientNum_t *>(image + offsets[6]) = LOCAL_CLIENT_0;
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "test_mp");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[7]) = scrMemTreePub;
	bg_weaponVariantDefs[14] = &variant;
	variant.weapDef = &def;
	memcpy(image + offsets[8], bg_weaponVariantDefs, sizeof(bg_weaponVariantDefs));
	parent.s.number = 53;
	tag.parent = &parent;
	unsigned random = 0x7213;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	const float fractions[] = {0, -1, 0.125f, 0.5f, 1.0f, 1.5f, __builtin_nanf("")};
	const int ground[] = {0, 1, 6, 1022, 1023};
	const scr_entref_t ref = {27, 0, 412};
	for (int seed = 0; seed < 240; ++seed)
	{
		maximum.current.integer = seed % 19;
		for (int i = 0; i < 18; ++i)
		{
			otherClients[i].team = next() % 4;
			g_entities[i].client = &otherClients[i];
			g_entities[i].r.inuse = next() % 3 != 0;
			g_entities[i].s.number = 17 - i;
			binary.entities[i] = g_entities[i];
		}
		g_entities[1022].r.inuse = binary.entities[1022].r.inuse = 1;
		g_entities[1022].s.number = binary.entities[1022].s.number = 1022;
		gentity_t entity = {};
		entity.client = seed & 1 ? &state.client : nullptr;
		entity.s.number = 4;
		entity.s.clientMask[0] = next();
		entity.s.lerp.eFlags2 = next();
		entity.s.groundEntityNum = ground[seed % 5];
		entity.tagInfo = seed % 3 ? &tag : nullptr;
		entity.contents = next();
		entity.health = seed % 4 == 0 ? 0 : seed - 60;
		entity.maxHealth = seed % 3 ? 99 : 0;
		entity.currentOrigin[2] = 22.0f;
		waterHeight = fractions[seed % 7] * 44.0f;
		initial.client.maxHealth = seed % 9 ? 137 : 0;
		initial.client.ps.groundEntityNum = ground[(seed + 1) % 5];
		initial.client.ps.pm_flags = (seed / 2) % 4;
		initial.client.ps.weapon.weaponData = 14;
		initial.client.ps.weapFlags = next();
		initial.client.ps.eFlags2 = next();
		initial.client.ps.fWeaponPosFrac = fractions[seed % 7];
		def.guidedMissileType = seed % 3 ? 6 : 5;
		weapon.weaponData = seed % 5 == 0 ? 0 : seed % 5 == 1 ? 0x100 : next();
		args.count = 1 + (seed / 3) % 2;
		args.teams[0] = seed % 4;
		args.strings[0] = 1;
		args.integers[0] = seed % 19 - 1;
		args.integers[1] = seed & 1;
		args.numbers[0] = fractions[seed % 7];
		args.entity.entnum = seed % 18;
		args.entity.classnum = seed % 7 == 0;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			active = binary.entities + ref.entnum;
			memcpy(active, &entity, sizeof(entity));
			memcpy(&state, &initial, sizeof(state));
			RunScript(binary, methods[i], image + rvas[i], ref);
			state.vm = result;
			memcpy(&expected, &state, sizeof(state));
			active = source.entities + ref.entnum;
			memcpy(active, &entity, sizeof(entity));
			memcpy(&state, &initial, sizeof(state));
			RunScript(source, methods[i], nullptr, ref);
			state.vm = result;
			if (memcmp(&expected, &state, sizeof(state)) || memcmp(active, binary.entities + ref.entnum, sizeof(entity)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
