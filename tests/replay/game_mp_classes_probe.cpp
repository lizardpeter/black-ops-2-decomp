// Identify both pointers returned by Scr_GetCACRoot, including team presets and the different
// session or game modes. The original and source share only the client stats storage.
#include "game_mp_script_probe.h"
#include "server/server.h"
#include "bgame/bg_unlockables_store.h"
#include "qcommon/com_gamemodes_store.h"

void GScr_IsItemPurchased(scr_entref_t);
void GScr_IsItemLocked(scr_entref_t);
void GScr_GetLoadoutItem(scr_entref_t);
void GScr_GetLoadoutItemRef(scr_entref_t);
void GScr_GetLoadoutAllocation(scr_entref_t);
void GScr_GetPregameClass(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	GScr_IsItemPurchased,
	GScr_IsItemLocked,
	GScr_GetLoadoutItem,
	GScr_GetLoadoutItemRef,
	GScr_GetLoadoutAllocation,
	GScr_GetPregameClass,
};
unsigned char s_currentGametypeSettings[64];
ddlState_t s_gametypeSettingsCacStates[10];
ddlState_t g_gamerProfileCacState, g_statsLeagueCacState, g_statsCustomMatchCacState, g_statsCacState;
serverStatic_t svs;
unsigned store_143ED8224;
enum GameTypeSettingsType : int;
static client_t clients[4];
static gclient_t player;
static gentity_t entity;
static unsigned session, teams, presets;
static int indexValue;
static bool locked;
static const char *refName;
static ScriptContext active;
static unsigned char *presetBuffer;
static ddlState_t *states[14];

struct Trace
{
	int selected;
	int challenge;
	int checkPurchased;
	int settings;
	int index;
	int column;
	int buffer;
	int root;
	int customClass;
	char name[48];
	ScriptResult vm;
};
static Trace trace;
bool Com_SessionMode_IsMode(eSessionModes mode) { return (session & (1u << mode)) != 0; }
unsigned Com_GametypeSettings_GetUInt(GameTypeSettingsType setting)
{
	trace.settings = trace.settings * 10 + setting;
	return setting == 4 ? teams : presets;
}
gentity_t *GetEntity(scr_entref_t ref)
{
	trace.selected = ref.entnum + ref.classnum * 100;
	return &entity;
}
bool IsItemLockedForChallenge(scr_entref_t ref, int index, bool check)
{
	trace.selected = ref.entnum + ref.classnum * 100;
	trace.challenge = index;
	trace.checkPurchased = 1 + check;
	return locked;
}
int GScr_GetLoadoutItemIndex(scr_entref_t ref)
{
	trace.selected = ref.entnum + ref.classnum * 100;
	return indexValue;
}
int BG_UnlockablesGetUsedAllocation(const CACRoot &root, loadoutClass_t customClass)
{
	trace.customClass = customClass;
	trace.buffer = root.buffer == presetBuffer ? 1 : root.buffer == clients[3].stats ? 2 : -1;
	trace.root = -1;
	for (int i = 0; i < 14; ++i)
		if (root.rootState == states[i])
			trace.root = i;
	return 18 + trace.root;
}
const char *BG_UnlockablesGetColStringForItemIndex(int index, int column)
{
	trace.index = index;
	trace.column = column;
	return refName;
}
static unsigned InternName(const char *value, unsigned user, unsigned size)
{
	if (user || strlen(value) + 1 != size)
		__builtin_trap();
	snprintf(trace.name, sizeof(trace.name), "%s", value);
	return 0x4352;
}
void Scr_AddString(scriptInstance_t inst, const char *value)
{
	Scr_ClearOutParams(inst);
	auto &vm = active.vm[inst];
	++vm.inparamcount;
	++vm.top;
	vm.top->type = VAR_STRING;
	vm.top->u.stringValue = InternName(value, 0, strlen(value) + 1);
}

extern "C" MS unsigned Setting(GameTypeSettingsType setting) { return Com_GametypeSettings_GetUInt(setting); }
extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS bool Locked(scr_entref_t ref, int index, bool check) { return IsItemLockedForChallenge(ref, index, check); }
extern "C" MS int ItemIndex(scr_entref_t ref) { return GScr_GetLoadoutItemIndex(ref); }
extern "C" MS int Allocation(const CACRoot &root, loadoutClass_t customClass)
{
	return BG_UnlockablesGetUsedAllocation(root, customClass);
}
extern "C" MS const char *Column(int index, int column) { return BG_UnlockablesGetColStringForItemIndex(index, column); }
extern "C" MS void Add(scriptInstance_t inst, const char *value) { Scr_AddString(inst, value); }
extern "C" MS unsigned Intern(const char *value, unsigned user, unsigned size) { return InternName(value, user, size); }

static void SetupRoots(unsigned char *image, const unsigned *offsets)
{
	presetBuffer = image ? image + offsets[7] : s_currentGametypeSettings;
	for (int i = 0; i < 10; ++i)
		states[i] = image ? reinterpret_cast<ddlState_t *>(image + offsets[8]) + i : &s_gametypeSettingsCacStates[i];
	ddlState_t *other[] = {&g_gamerProfileCacState, &g_statsLeagueCacState, &g_statsCustomMatchCacState, &g_statsCacState};
	for (int i = 0; i < 4; ++i)
		states[10 + i] = image ? reinterpret_cast<ddlState_t *>(image + offsets[9 + i]) : other[i];
}
extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	*reinterpret_cast<client_t **>(image + offsets[4]) = svs.clients = clients;
	entity.s.number = 3;
	for (int seed = 0; seed < 540; ++seed)
	{
		const scr_entref_t ref = {7, static_cast<unsigned short>(seed % 4), 123};
		entity.client = seed % 13 ? &player : nullptr;
		player.team = seed % 10;
		args.count = seed % 3;
		args.integers[0] = seed % 17 - 1;
		teams = seed % 4;
		presets = seed % 5 ? 1 : 0;
		session = image[offsets[5]] = seed % 7 ? 1 : 2;
		store_143ED8224 = *reinterpret_cast<unsigned *>(image + offsets[6]) = 1u << (seed % 7);
		locked = seed & 1;
		indexValue = seed % 3 ? 83 : -1;
		refName = seed % 4 == 0 ? nullptr : seed % 4 == 1 ? "" : "item_mp";
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			trace = {};
			active = binary;
			SetupRoots(image, offsets);
			RunScript(active, methods[i], image + rvas[i], ref);
			trace.vm = result;
			Trace expected = trace;
			trace = {};
			active = source;
			SetupRoots(nullptr, offsets);
			RunScript(active, methods[i], nullptr, ref);
			trace.vm = result;
			if (memcmp(&trace, &expected, sizeof(trace)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
