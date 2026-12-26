// The original listener calls the original context validator. Compare the entire queue and the gate decisions.
#include "cgame/cg_sound_spatial_store.h"
#include "client/client.h"
#include "sound/snd_bank_store.h"
#include "sound/snd_globals_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
void CG_SoundUpdateListeners(LocalClientNum_t client);
int g_snd_init;
extern "C" {
int g_snd_magic;
int store_uiRefresh_menuType;
}
int campaign_menuState;
bool win_noSound;
cg_t *cgArray;
clientUIActive_t clientUIActives[1];
unsigned int g_snd_defaultHash;
SndDriverGlobals *g_snd_global_constants;
struct State
{
	int *init, *magic;
	bool *noSound;
	SndDriverGlobals **driver;
	cg_t **cg;
	int *catchers, *menu;
	unsigned int *defaultHash;
};
struct Result
{
	unsigned int log[48];
	int calls, gets, pushes;
	SndCommand cmds[4];
};
static Result *out;
static int failMask;
static bool dedicated, duckFound;

static unsigned int hash(const char *name)
{
	unsigned int id = 0;
	for (; *name; ++name)
		id = id * 37 + static_cast<unsigned char>(*name);
	return id;
}
static void record(unsigned int event) { out->log[out->calls++] = event; }
extern "C" MS void error_hook(errorParm_t code, const char *message, int magic)
{
	record(code);
	record(hash(message));
	record(magic);
}
void Com_Error(errorParm_t code, const char *message, ...) { error_hook(code, message, g_snd_magic); }
bool Com_IsDedicatedServer()
{
	record(2);
	return dedicated;
}
unsigned int SND_FindAliasId(const char *name)
{
	record(hash(name));
	return hash(name);
}
const SndDuck *SND_GetDuckById(unsigned int id)
{
	static SndDuck duck;
	record(3);
	record(id);
	return duckFound ? &duck : nullptr;
}
SndCommand *SND_GetNewCommand()
{
	record(4);
	int n = out->gets++;
	return failMask & (1 << n) ? nullptr : &out->cmds[n];
}
void SND_CommandPush(SndCommand *cmd)
{
	record(5 + static_cast<unsigned int>(cmd - out->cmds));
	++out->pushes;
}
extern "C" MS bool dedicated_hook() { return Com_IsDedicatedServer(); }
extern "C" MS unsigned int hash_hook(const char *name) { return SND_FindAliasId(name); }
extern "C" MS const SndDuck *duck_hook(unsigned int id) { return SND_GetDuckById(id); }
extern "C" MS SndCommand *get_hook() { return SND_GetNewCommand(); }
extern "C" MS void push_hook(SndCommand *cmd) { SND_CommandPush(cmd); }

using Update = void (MS *)(LocalClientNum_t);
using Context = void (MS *)(const char *, const char *);
extern "C" int compare(State *s, void *function, int direct, int flags, int failures, int stance, float aim, int tableMode)
{
	*s->init = g_snd_init = flags & 1;
	*s->magic = g_snd_magic = flags & 2 ? 0x23459876 : 0x12345678;
	*s->noSound = win_noSound = flags & 4;
	dedicated = flags & 8;
	*s->catchers = clientUIActives[0].keyCatchers = flags & 16 ? 0x18 : 1;
	*s->menu = campaign_menuState = store_uiRefresh_menuType = flags & 32 ? 3 : 2;
	*s->defaultHash = g_snd_defaultHash = 0xF1861250;
	duckFound = flags & 64;
	failMask = failures;
	SndContext contexts[3]{};
	contexts[0].type = hash("plr_stance");
	contexts[0].values[0] = hash("stand");
	contexts[1].type = hash("other");
	contexts[1].values[1] = hash("missing");
	contexts[2].type = hash("plr_stance");
	contexts[2].values[3] = hash("prone");
	contexts[2].values[7] = hash("crouch");
	SndDriverGlobals driver{};
	driver.contextCount = tableMode == 1 ? 0 : 3;
	driver.contexts = tableMode == 2 ? nullptr : contexts;
	*s->driver = g_snd_global_constants = tableMode == 3 ? nullptr : &driver;
#ifdef T6_STORE_SP
	static cg_sp_t cg;
	static snapshot_sp_t snap;
	snap.clientNum = 9;
	cg.clientNum = 0;
	cg.clientTeams[0].team = 3;
	auto &view = cg;
	auto &ps = cg;
#else
	static cg_t cg;
	static snapshot_s snap;
	snap.ps.clientNum = 9;
	cg.clientNum = 4;
	cg.bgs.clientinfo[4].team = 3;
	auto &view = cg.refdef;
	auto &ps = cg.predictedPlayerState;
#endif
	*s->cg = cgArray = reinterpret_cast<cg_t *>(&cg);
	cg.nextSnap = &snap;
	ps.eFlags = stance;
	ps.fWeaponPosFrac = aim;
	for (int i = 0; i < 3; ++i)
	{
		view.vieworg[i] = -12.75f + i * 4;
		for (int j = 0; j < 3; ++j)
			view.viewaxis[i][j] = (i * 3 + j) * 0.3125f;
	}
	const char *type = flags & 128 ? "unknown" : "plr_stance";
	const char *values[] = {"", "stand", "prone", "crouch", "missing"};
	Result results[2];
	for (int i = 0; i < 2; ++i)
	{
		out = &results[i];
		std::memset(out, 0, sizeof(*out));
		std::memset(out->cmds, 0xA5, sizeof(out->cmds));
		if (direct)
			i ? SND_SetContext(type, values[stance]) : reinterpret_cast<Context>(function)(type, values[stance]);
		else
			i ? CG_SoundUpdateListeners(LOCAL_CLIENT_0) : reinterpret_cast<Update>(function)(LOCAL_CLIENT_0);
	}
	return std::memcmp(&results[0], &results[1], sizeof(Result));
}
