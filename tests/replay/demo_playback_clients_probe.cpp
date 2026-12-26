// verify_demo_playback_clients.py drives this native replay of the Store theater's player selection and tags.
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "live/live.h"
#include "universal/dvar.h"

#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
using Xuid = unsigned long long;

void Demo_TagPlayers(LocalClientNum_t localClientNum, demoTaggedPlayers *players);
void Demo_PopulateClipPlayerTags();
Xuid Demo_GetPlayerXUID(ControllerIndex_t controllerIndex);
bool Demo_ShouldEntityBeVisibleToClient(int entNum);

demoMain demo;
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
winUserData_t s_winUserData[4];
const dvar_t *demo_client;
int cl_maxLocalClients = 1;

namespace
{
cg_t cg;
clientActive_t cl;
centity_t entities[18];
demoPlayback playback;
dvar_t followed;
struct Result
{
	Xuid xuid;
	bool visible;
	demoTaggedPlayers tags;
	demoDefaultMetaInfo info;
	int trace[64];
	int calls;
};
Result original, reconstructed;
Result *out;
unsigned visibleMask;

void Log(int value)
{
	out->trace[out->calls++] = value;
}
}  // namespace

cg_t *cgArray = &cg;
clientActive_t *clients = &cl;
centity_t *cg_entitiesArray[1] = {entities};

bool Com_IsDedicatedServer()
{
	Log(-1);
	return false;
}

bool CG_CanSeeFriendlyHead(LocalClientNum_t lc, const centity_t *cent)
{
	const int client = (int)(cent - entities);
	Log(lc);
	Log(client);
	return (visibleMask & (1u << client)) != 0;
}

void Dvar_SetIntFromSource(const dvar_t *dvar, int value, DvarSetSource source)
{
	Log(dvar == demo_client);
	Log(value);
	Log(source);
}

static bool MS Dedicated() { return Com_IsDedicatedServer(); }
static bool MS Visible(LocalClientNum_t lc, const centity_t *cent) { return CG_CanSeeFriendlyHead(lc, cent); }
static void MS SetInt(const dvar_t *dvar, int value, DvarSetSource source) { Dvar_SetIntFromSource(dvar, value, source); }
static int MS Atoi(const char *s) { return std::atoi(s); }
extern "C" void *DemoClientHook(int i)
{
	void *hooks[] = {(void *)Dedicated, (void *)Visible, (void *)SetInt, (void *)Atoi};
	return hooks[i];
}

static void InitTags(unsigned seed)
{
	const int counts[] = {0, 3, 18, 18};
	demo.header.maxClients = counts[seed % 4];
	demo.footer.numConnectedPlayers = seed % 13 == 0 ? 0 : 36;
	const int times[] = {-1, 99, 100, 101, 199, 200, 201, 301};
	cg.time = times[seed / 16];
	cg.clientNum = seed % 18;
	for (int i = 0; i < 36; ++i)
	{
		demoConnectedPlayers &player = demo.footer.connectedPlayers[i];
		player.playerIndex = 49 - i;
		player.clientNum = (ClientNum_t)(i % 18);
		player.connectTime = i < 18 ? 100 : 200;
		player.disconnectTime = player.connectTime + 100;
		entities[i % 18].packed_bits[0] = ((i + seed) % 3) ? 3 : 1;
	}
	visibleMask = seed * 0xA358919Du;
	const int start[] = {0, 3, 29, 30};
	out->tags.count = start[seed / 4 % 4];
	for (int i = 0; i < out->tags.count; ++i)
		out->tags.playerIndex[i] = i;
}

static void InitClip(unsigned seed)
{
	demo.playback = &playback;
	std::memset(&playback.clipRecordInfo, 0xA5, sizeof(playback.clipRecordInfo));
	playback.segmentCount = seed % 21;
	for (int i = 0; i < playback.segmentCount; ++i)
	{
		demoTaggedPlayers &tags = playback.segments[i].taggedPlayers;
		tags.count = (seed + i) % 31;
		for (int j = 0; j < tags.count; ++j)
			tags.playerIndex[j] = (i * 7 + j) % 31 - 1;
	}
}

static ClientNum_t InitDefault(unsigned seed)
{
	// Two clients connect at the same time. A third has no XUID. Client 1 also reconnects later.
	const int numbers[] = {1, 3, 2, 0, 1};
	const int times[] = {200, 200, 150, 400, 490};
	const int frame[] = {0, 150, 199, 200, 201, 250, 400, 510, 590, 700};
	cl.snap.serverTime = frame[seed % 10];
	demo.state = seed % 6 ? DEMO_STATE_PLAYING : DEMO_STATE_IDLE;
	demo.header.isDemoClip = seed % 9 == 0;
	demo.footer.numConnectedPlayers = seed < 10 ? 0 : 5;
	for (int i = 0; i < 5; ++i)
	{
		demoConnectedPlayers &p = demo.footer.connectedPlayers[i];
		p.clientNum = (ClientNum_t)numbers[i];
		p.xuid = i == 2 ? 0 : (Xuid)(i + 1) << 32 | 0x12345678;
		p.connectTime = times[i];
		p.disconnectTime = times[i] + 100;
	}
	const ControllerIndex_t controller = CONTROLLER_INDEX_0;
	clientGameStates[0].controllerIndex = controller;
	s_winUserData[controller].signInState = seed / 10 % 3;
	s_winUserData[controller].xuid = seed / 10 % 4 ? demo.footer.connectedPlayers[seed / 10 % 5].xuid : 321;
	demo.header.defaultClient = seed / 30 % 2 ? (ClientNum_t)3 : INVALID_CLIENT_INDEX;
	return seed >= 120 ? (ClientNum_t)(seed / 10 % 4) : INVALID_CLIENT_INDEX;
}

static int InitVisibility(unsigned seed)
{
	const int entity = seed & 1 ? 1023 : seed / 2;
	const unsigned client = seed % 64;
	followed.type = DVAR_TYPE_INT;
	followed.current.integer = client;
	switch (seed % 13)
	{
	case 0: demo_client = nullptr; break;
	case 1: followed.type = DVAR_TYPE_FLOAT; followed.current.value = client + 0.5f; break;
	case 2: followed.type = DVAR_TYPE_BOOL; followed.current.enabled = true; break;
	case 3: followed.type = DVAR_TYPE_STRING; followed.current.string = " 37"; break;
	case 4: followed.type = DVAR_TYPE_ENUM; break;
	}
	demo.snapshot.entClientMask[entity][0] = seed * 0xA228B6AFu;
	demo.snapshot.entClientMask[entity][1] = seed * 0x76A4F82Bu;
	return entity;
}

static void Run(unsigned char *image, const unsigned *offsets, void *fn, unsigned op, unsigned seed)
{
	out = image ? &original : &reconstructed;
	std::memset(out, 0, sizeof(*out));
	std::memset(&demo, 0, sizeof(demo));
	demo_client = &followed;
	const LocalClientNum_t lc = LOCAL_CLIENT_0;
	const ControllerIndex_t controller = CONTROLLER_INDEX_0;
	ClientNum_t requested = INVALID_CLIENT_INDEX;
	int entity = 0;
	switch (op)
	{
	case 0: InitTags(seed); break;
	case 1: InitClip(seed); break;
	case 2:
	{
		s_winUserData[controller].signInState = (int)(seed / 4) - 1;
		const Xuid xuids[] = {0, 1, 0xEEDDBBAA12340000ull, ~0ull};
		s_winUserData[controller].xuid = xuids[seed % 4];
		break;
	}
	case 3: requested = InitDefault(seed); break;
	case 4: entity = InitVisibility(seed); break;
	}
	if (image)
	{
		std::memcpy(image + offsets[0], &demo, sizeof(demo));
		std::memcpy(image + offsets[1], &demo_client, 8);
		std::memcpy(image + offsets[2], &cgArray, 8);
		std::memcpy(image + offsets[3], cg_entitiesArray, 8);
		std::memcpy(image + offsets[4], &clients, 8);
		std::memcpy(image + offsets[5], &cl_maxLocalClients, 4);
		std::memcpy(image + offsets[6], clientGameStates, sizeof(clientGameStates));
		std::memcpy(image + offsets[7], s_winUserData, sizeof(s_winUserData));
	}
	switch (op)
	{
	case 0:
		if (image)
			((void (MS *)(LocalClientNum_t, demoTaggedPlayers *))fn)(lc, &out->tags);
		else
			Demo_TagPlayers(lc, &out->tags);
		break;
	case 1:
		if (image)
			((void (MS *)())fn)();
		else
			Demo_PopulateClipPlayerTags();
		std::memcpy(&out->info, &playback.clipRecordInfo, sizeof(out->info));
		break;
	case 2:
		out->xuid = image ? ((Xuid (MS *)(ControllerIndex_t))fn)(controller) : Demo_GetPlayerXUID(controller);
		break;
	case 3:
		if (image)
			((void (MS *)(LocalClientNum_t, ClientNum_t))fn)(lc, requested);
		else
			Demo_SetDefaultClient(lc, requested);
		break;
	case 4:
		out->visible = image ? ((bool (MS *)(int))fn)(entity) : Demo_ShouldEntityBeVisibleToClient(entity);
		break;
	}
}

extern "C" const char *DemoClientRun(unsigned char *image, const unsigned *offsets, void *fn, unsigned op, unsigned seed)
{
	Run(image, offsets, fn, op, seed);
	Run(nullptr, offsets, fn, op, seed);
	if (std::memcmp(&original, &reconstructed, sizeof(Result)))
		return "tag list, clip metadata, return value or call trace differs";
	return nullptr;
}
