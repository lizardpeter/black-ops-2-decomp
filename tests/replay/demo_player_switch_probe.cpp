// Native replay for demo_player_switch.cpp. Compare the entire cg, playback and player state as well as
// the return value, com_codeTimeScale and calls to the rest of the game.
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "universal/dvar.h"

#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))

float Demo_GetInterpolatedTimeScaleForDollyCamMarker(LocalClientNum_t localClientNum, int marker);
void Demo_SwitchPlayer(LocalClientNum_t localClientNum, bool anticlockwise, int clientNum);
void Demo_UpdateCurrentSnapshot(LocalClientNum_t localClientNum, playerState_s *ps);
demoMain demo;
cgs_t *cgsArray;
cg_t *cgArray;
centity_t *cg_entitiesArray[1];
clientActive_t *clients;
int cl_maxLocalClients = 1;
const dvar_t *demo_client, *cg_fov, *demo_pause;
float com_codeTimeScale;

namespace
{
struct Result
{
	cg_t cg;
	cgs_t cgs;
	clSnapshot_t snap;
	clSnapshot_t ring[8];
	demoPlayback playback;
	playerState_s ps;
	float speed;
	float codeTimeScale;
	bool changed;
	int followedClient;
	int trace[96];
	int calls;
};
Result original, reconstructed;
Result *out;
centity_t entities[18];
clientActive_t active;
snapshot_s frames[2];
dvar_t followed, fov, pauseDvar;

void Log(int value)
{
	out->trace[out->calls++] = value;
}
}  // namespace

void EndShellShock(LocalClientNum_t lc)
{
	Log(1);
	Log(lc);
	Log(out->cg.v_dmg_time);
}

void CG_ResetLowHealthOverlay(cg_t *cg)
{
	Log(2);
	Log(cg == &out->cg);
	Log(cg->v_dmg_time);
	Log(cg->refdef.flameFx.duration);
}

bool Com_IsDedicatedServer()
{
	Log(3);
	return false;
}

void Dvar_SetIntFromSource(const dvar_t *dvar, int value, DvarSetSource source)
{
	Log(4);
	Log(dvar == demo_client);
	Log(value);
	Log(source);
	Log(out->cg.refdef.worldFogSnapTransition);
	Log(out->playback.switchedPlayers);
	if (dvar == &followed && dvar->type == DVAR_TYPE_INT)
		followed.current.integer = value;
}

void CG_MenuShowNotify(LocalClientNum_t lc, int menu)
{
	Log(5);
	Log(lc);
	Log(menu);
	Log(out->cg.weaponSelectTime);
	Log(out->cg.bThirdPerson);
}

bool CG_CanSeeFriendlyHead(LocalClientNum_t lc, const centity_t *cent)
{
	Log(6);
	Log(lc);
	Log((int)(cent - entities));
	return cent == &entities[0];
}

static void MS Shock(LocalClientNum_t lc) { EndShellShock(lc); }
static void MS Overlay(cg_t *cg) { CG_ResetLowHealthOverlay(cg); }
static bool MS Dedicated() { return Com_IsDedicatedServer(); }
static void MS SetInt(const dvar_t *dvar, int value, DvarSetSource source) { Dvar_SetIntFromSource(dvar, value, source); }
static void MS Menu(LocalClientNum_t lc, int menu) { CG_MenuShowNotify(lc, menu); }
static bool MS Visible(LocalClientNum_t lc, const centity_t *cent) { return CG_CanSeeFriendlyHead(lc, cent); }
static void *MS Copy(void *dest, const void *src, size_t len) { return std::memcpy(dest, src, len); }
static int MS Atoi(const char *s) { return std::atoi(s); }
static double MS Atof(const char *s) { return std::atof(s); }

extern "C" void *SwitchHook(int i)
{
	void *hooks[] = {(void *)Shock, (void *)Overlay, (void *)Dedicated, (void *)SetInt,
	                 (void *)Menu, (void *)Visible, (void *)Copy, (void *)Atoi, (void *)Atof};
	return hooks[i];
}

static void InitSwitch(unsigned seed)
{
	const int counts[] = {0, 1, 4, 18};
	demo.header.maxClients = counts[(seed / 4) % 4];
	const int count = demo.header.maxClients;
	const int current[] = {0, 1, count - 1, 2, -1, 0, 3, 17, 1, 0, 2, 7};
	followed.type = DVAR_TYPE_INT;
	followed.current.integer = current[seed / 16];
	demo_client = &followed;
	switch (seed / 16)
	{
	case 5: demo_client = nullptr; break;
	case 6: followed.type = DVAR_TYPE_FLOAT; followed.current.value = 3.75f; break;
	case 7: followed.type = DVAR_TYPE_ENUM; break;
	case 8: followed.type = DVAR_TYPE_BOOL; followed.current.enabled = true; break;
	case 9: followed.type = DVAR_TYPE_STRING; followed.current.string = " 0"; break;
	}
	for (int i = 0; i < count; ++i)
	{
		const unsigned kind = seed / 16 == 4 ? 0 : (i + seed / 4) % 5;
		demo.snapshot.client[i].clientIndex = kind == 0 ? -1 : i;
		demo.snapshot.ps[i].commandTime = kind == 1 ? 0 : 234;
		demo.snapshot.ps[i].clientNum = kind == 2 ? (i + 1) % 18 : i;
		entities[i].packed_bits[0] = kind == 0 ? 1 : 3;
		demo.snapshot.ent[i].eType = kind == 1 ? ET_PLAYER_CORPSE : ET_PLAYER;
	}
}

static void InitPlayback(unsigned seed, bool direct)
{
	demoPlayback &p = out->playback;
	const unsigned variant = seed % 15;
	demo.playbackInited = variant != 0;
	demo.state = variant == 1 ? DEMO_STATE_IDLE : DEMO_STATE_PLAYING;
	demo.header.isDemoClip = variant == 2;
	demo.shutdownInProgress = variant == 7;
	p.completed = variant == 6 || variant == 7;
	p.cameraMode = variant == 3 ? DEMO_CAMERA_MODE_THIRDPERSON : DEMO_CAMERA_MODE_FREECAM;
	p.freeCameraMode = variant == 4 ? DEMO_FREECAM_MODE_EDIT : DEMO_FREECAM_MODE_DOLLY;
	p.clipState = variant == 5 ? DEMO_CLIP_PREVIEW : seed % 2 ? DEMO_CLIP_RECORD_CONTINUOUS : DEMO_CLIP_IDLE;
	p.segmentCount = seed % 20;
	p.dollyCamMarkerCount = variant == 8 ? 0 : 4;
	const int times[] = {50, 100, 101, 200, 255, 300, 399, 410};
	out->cg.time = times[direct ? seed / 8 : seed / 15];
	for (int i = 0; i < 4; ++i)
	{
		demoDollyCameraMarker &m = p.dollyCamMarkers[i];
		m.time = (i + 1) * 100;
		m.timeScaleMode = (demoDollyCameraTimeScaleMode)(direct ? seed % 4 : variant % 3);
		m.timeScaleValue = variant == 11 ? -2.0f : (i + 1) * 0.375f;
	}
	if (direct && seed % 8 == 5)
		p.dollyCamMarkers[1].time = p.dollyCamMarkers[0].time;
	p.timeScale = 0.75f;
	p.fov = variant == 13 ? 85.5f : 90.0f;
	cg_fov = &fov;
	fov.type = DVAR_TYPE_FLOAT;
	fov.current.value = 85.5f;
	switch (variant)
	{
	case 0: cg_fov = nullptr; break;
	case 1: fov.type = DVAR_TYPE_STRING; fov.current.string = "95.625"; break;
	case 2: fov.type = DVAR_TYPE_INT; fov.current.integer = 70; break;
	case 3: fov.current.value = __builtin_nanf(""); break;
	case 4: p.fov = __builtin_nanf(""); break;
	}
	out->cg.bThirdPerson = true;
	out->cg.weaponSelectTime = -5;
	out->ps.clientNum = seed % 18;
	demo.footer.numConnectedPlayers = 1;
	demo.footer.connectedPlayers[0].clientNum = (ClientNum_t)out->ps.clientNum;
	demo.footer.connectedPlayers[0].disconnectTime = 500;
	out->ps.pm_flags = seed & 1 ? 0x12AB : 0x1AAB;
	const unsigned weapons[] = {0, 0x100, 0x107, 7, 0x302};
	out->ps.weapon.weaponData = weapons[seed % 5];
	active.snap.ps.weapon.weaponData = 7;
}

static void InitUpdate(unsigned seed)
{
	followed.type = seed % 3 ? DVAR_TYPE_INT : DVAR_TYPE_STRING;
	if (followed.type == DVAR_TYPE_STRING)
		followed.current.string = "5";
	else
		followed.current.integer = seed % 18;
	demo_client = seed % 4 ? &followed : nullptr;
	active.snapshots = out->ring;
	active.packetBackupMask = (1 << (seed % 4)) - 1;
	active.snap.messageNum = 13 + seed / 4;
	active.snap.ping = seed + 90;
	active.snap.serverCommandNum = 240 + seed;
	active.snap.ps.commandTime = -1;
	out->cg.snap = &frames[0];
	out->cg.nextSnap = seed % 5 ? &frames[1] : nullptr;
	out->cgs.processedSnapshotNum = seed % 9;
	std::memset(out->ring, 0x67, sizeof(out->ring));
}

// Select a player through Demo_SwitchPlayer. A paused switch uses the changed dvar to select the incoming
// state, refresh the current snapshot and (when recording) append the new player and any visible players.
static void InitFlow(unsigned seed)
{
	InitUpdate(seed);
	const unsigned variant = seed / 8;
	demoPlayback &p = out->playback;
	demo.playbackInited = variant != 1;
	demo.state = variant == 2 ? DEMO_STATE_IDLE : DEMO_STATE_PLAYING;
	demo.header.isDemoClip = variant == 3;
	demo.shutdownInProgress = variant == 4;
	p.completed = variant == 4 || variant == 5;
	p.cameraMode = variant == 6 ? DEMO_CAMERA_MODE_FREECAM : DEMO_CAMERA_MODE_THIRDPERSON;
	p.clipState = variant == 7 ? DEMO_CLIP_PREVIEW : variant == 8 ? DEMO_CLIP_IDLE : DEMO_CLIP_RECORD_CONTINUOUS;
	p.segmentCount = 2;
	p.overridePause = variant == 9;
	demo_pause = &pauseDvar;
	pauseDvar.type = DVAR_TYPE_BOOL;
	pauseDvar.current.enabled = variant != 10;
	demo_client = &followed;
	followed.type = DVAR_TYPE_INT;
	followed.current.integer = (seed & 4) ? 3 : 0;
	demo.header.maxClients = demo.footer.numConnectedPlayers = 4;
	for (int i = 0; i < 4; ++i)
	{
		demoConnectedPlayers &player = demo.footer.connectedPlayers[3 - i];
		player.clientNum = (ClientNum_t)i;
		player.disconnectTime = 500;
		entities[i].packed_bits[0] = 2;
		demo.snapshot.client[i].clientIndex = i == 1 && variant != 11 ? -1 : i;
		playerState_s &ps = demo.snapshot.ps[i];
		ps.clientNum = i;
		ps.commandTime = i == 2 && variant != 11 ? 0 : i + 200;
		ps.pm_flags = PMF_FROZEN;
		ps.weapon.weaponData = i + 7;
	}
}

static void Run(unsigned char *image, const unsigned *offsets, void *fn, unsigned op, unsigned seed)
{
	out = image ? &original : &reconstructed;
	std::memset(out, 0, sizeof(*out));
	std::memset(&demo, 0, sizeof(demo));
	demo.playback = &out->playback;
	demo.playbackInited = (seed & 2) != 0;
	cgArray = &out->cg;
	cgsArray = &out->cgs;
	cgArray->v_dmg_time = -17;
	std::memset(&cgArray->refdef, 0x35, sizeof(cgArray->refdef));
	cgArray->refdef.worldFogSnapTransition = false;
	cg_entitiesArray[0] = entities;
	clients = &active;
	com_codeTimeScale = 2.75f;
	if (op <= 1)
	{
		InitSwitch(seed);
		out->playback.switchedPlayers = op == 0 && (seed & 1);
	}
	else
	{
		// Different starting patterns expose short copies and selection of the wrong ring slot.
		std::memset(&active.snap, 0, sizeof(active.snap));
		if (op == 4)
			std::memset(&out->ps, 0x2A, sizeof(out->ps));
		InitPlayback(seed, op == 3);
		if (op == 4)
			InitUpdate(seed);
		if (op == 5)
			InitFlow(seed);
	}
	if (image)
	{
		std::memcpy(image + offsets[0], &demo, sizeof(demo));
		std::memcpy(image + offsets[1], &demo_client, 8);
		std::memcpy(image + offsets[2], &cgArray, 8);
		std::memcpy(image + offsets[3], cg_entitiesArray, 8);
		std::memcpy(image + offsets[4], &cg_fov, 8);
		std::memcpy(image + offsets[5], &clients, 8);
		std::memcpy(image + offsets[6], &cl_maxLocalClients, 4);
		std::memcpy(image + offsets[7], &com_codeTimeScale, 4);
		std::memcpy(image + offsets[8], &cgsArray, 8);
		std::memcpy(image + offsets[9], &demo_pause, 8);
	}
	const LocalClientNum_t lc = LOCAL_CLIENT_0;
	switch (op)
	{
	case 0:
		if (image)
			((void (MS *)(LocalClientNum_t))fn)(lc);
		else
			Demo_SetupForPlayerSwitch(lc);
		break;
	case 1:
	{
		const int target = seed < 160 ? -1 : seed % 4;
		const bool reverse = seed & 1, live = seed & 2;
		using Switch = bool (MS *)(LocalClientNum_t, bool, int, bool);
		out->changed = image ? ((Switch)fn)(lc, reverse, target, live)
		                     : Demo_SwitchPlayerInternal(lc, reverse, target, live);
		break;
	}
	case 2:
		if (image)
			((void (MS *)(LocalClientNum_t, playerState_s *))fn)(lc, &out->ps);
		else
			Demo_SetupPlaybackForClient(lc, &out->ps);
		break;
	case 3:
	{
		const int marker = seed % 8 == 5 ? 0 : (seed / 4) % 4;
		out->speed = image ? ((float (MS *)(LocalClientNum_t, int))fn)(lc, marker)
		                   : Demo_GetInterpolatedTimeScaleForDollyCamMarker(lc, marker);
		break;
	}
	case 4:
		if (image)
			((void (MS *)(LocalClientNum_t, playerState_s *))fn)(lc, &out->ps);
		else
			Demo_UpdateCurrentSnapshot(lc, &out->ps);
		std::memcpy(&out->snap, &active.snap, sizeof(active.snap));
		break;
	case 5:
	{
		const int target = seed & 2 ? int(seed & 1) : -1;
		if (image)
			((void (MS *)(LocalClientNum_t, bool, int))fn)(lc, seed & 1, target);
		else
			Demo_SwitchPlayer(lc, seed & 1, target);
		std::memcpy(&out->snap, &active.snap, sizeof(active.snap));
		out->followedClient = followed.current.integer;
		break;
	}
	}
	out->codeTimeScale = com_codeTimeScale;
	if (image)
		std::memcpy(&out->codeTimeScale, image + offsets[7], 4);
}

extern "C" const char *SwitchRun(unsigned char *image, const unsigned *offsets, void *fn, unsigned op, unsigned seed)
{
	Run(image, offsets, fn, op, seed);
	// Pin a paused switch with two skipped candidates and tags in footer order, plus the quirks in bugs.tsv.
	if (op == 5 && seed == 0)
	{
		const demoTaggedPlayers &tags = original.playback.segments[2].taggedPlayers;
		if (original.followedClient != 3 || original.snap.ps.commandTime != 203 || original.cg.clientNum != 3 ||
		    tags.count != 2 || tags.playerIndex[0] != 0 || tags.playerIndex[1] != 3)
			return "paused switch from 0 to 3 and continuous recording";
	}
	if (op == 1 && seed == 76 && (!original.changed || !original.cg.refdef.worldFogSnapTransition || original.calls))
		return "B0850: no selection, but success and a fog snap";
	if (op == 3 && seed == 5 && original.speed != -__builtin_inff())
		return "B0851: coincident marker times";
	if (op == 4 && !(seed & 1) && ((original.snap.ps.pm_flags & PMF_FROZEN) ||
	    !(original.cg.predictedPlayerState.pm_flags & PMF_FROZEN) ||
	    !(original.ring[original.snap.messageNum & active.packetBackupMask].ps.pm_flags & PMF_FROZEN)))
		return "B0857: PMF_FROZEN in predicted state and ring only";
	Run(nullptr, offsets, fn, op, seed);
	if (std::memcmp(&original, &reconstructed, sizeof(Result)))
	{
		if (std::memcmp(&original.cg, &reconstructed.cg, sizeof(cg_t)))
			return "cg";
		if (std::memcmp(&original.playback, &reconstructed.playback, sizeof(demoPlayback)))
			return "playback";
		if (std::memcmp(&original.ps, &reconstructed.ps, sizeof(playerState_s)))
			return "player state";
		return "return value, time scale or call trace";
	}
	return nullptr;
}
