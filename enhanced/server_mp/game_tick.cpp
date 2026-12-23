// enhanced/server_mp/game_tick.cpp: the game world in 10 ms ticks (P0163, B0247). Store ZM so far.
//
// The host runs the game in 50 ms frames, and with sv_snapshotRate above 20 it also sends snapshots between them
// (P0060). A client shows everything but itself between its last two snapshots, so what moves only in game frames would
// stand still for four snapshots of five and make its whole 50 ms of way in the fifth. So the two halves of G_RunFrame
// are uncoupled here. The moving half (animation, then every entity's own run: actors, vehicles, missiles, movers,
// items) goes in ticks of 10 ms, at frame + 10, 20, 30 and 40 ms and then in the frame itself. The script half
// (triggers, notifies, the script clock, players' end of frame, votes, killcams) stays in the 50 ms frame, so a script's
// wait, a trigger's damage and everything else that happens once a frame keeps its pace. Players aren't in either: they
// move with every command of theirs. 10 ms because 50 divides by it.
//
// The game's code has its 50 ms written into its instructions, some folded with other numbers (300 degrees a second as
// 15 a think). records/tick-sites.tsv lists every one and what it becomes; tools/recon/tick_edits.py turns the list into
// enhanced/tick_edits.h. They are all checked first, written when the ticks start and put back when sv_snapshotRate goes
// back to 20, on the server thread, the only one that runs this code. If one byte differs from the list (another
// build), nothing is changed.
#include "enhanced/game_tick.h"

#ifdef T6_STORE_ZM
#define T6_SOURCE "server_mp/game_tick.cpp"

#include "game_mp/g_local_mp.h"
#include "client/cl_parse.h"
#include "server/server.h"
#include "t6_static.h"
#include "universal/dvar.h"

#include <string.h>
#include <windows.h>

#define SV_FRAME_MSEC 50
#define STEPS (SV_FRAME_MSEC / GAME_TICK_MSEC)
#define PAGE_EXECUTE_READWRITE 0x40
#define EXE_BASE 0x140000000ull  // the addresses below; the exe itself can load anywhere

// An instruction of the exe: where, its length, its bytes, and either the bytes it becomes or the number it reads
// instead (its last four bytes are the number's distance from its end).
struct TickEdit
{
	unsigned long long va;
	int length;
	const char *original;
	const char *edited;  // or null, and
	int value;           // which of the build's numbers
};
#include "enhanced/tick_edits.h"
#define G_RUN_FRAME_CALL 0x1403D8915ull   // SV_ServerThread's
#define G_RUN_FRAME 0x14029E990ull
#define ANIM_INIT_CALL 0x14029EEDEull     // G_RunFrame's, for every entity: rbx the entity, xmm3 the frame's seconds
#define ANIM_INIT 0x1404A7720ull
#define ANIM_UPDATE_LOAD 0x14030959Eull   // G_DObjUpdateServerTime's movss xmm2, 0.05: rbx the entity
#define RUN_ENTITY_CALL 0x14029F19Dull    // G_RunFrame's call of G_RunFrameForEntity
#define G_RUN_FRAME_FOR_ENTITY 0x14029DF50ull
#define ACTOR_MSEC 0x1E38                 // actor_t: the physics' frame, milliseconds

struct GameTick
{
	unsigned char *exe;     // null: not available
	unsigned char *nearby;  // memory the exe's instructions reach: the numbers and the small functions below
	int animInit;           // where these are in it
	int animUpdate;
	int runEntity;          // a jump to SV_GameTick_RunEntity
	bool on;                // the edits are written
	int frame;              // the game frame the steps belong to
	int done;               // and how many of them have run
};
static GameTick steps = {nullptr, nullptr, 0, 0, 0, false, -1, 0};

// Where the state is kept: a function, so the tests can reach it (the DLL exports functions only)
GameTick *SV_GameTickState()
{
	return &steps;
}

typedef int(WINAPI *VirtualProtectFn)(void *, unsigned long long, unsigned long, unsigned long *);

static void Write(unsigned char *at, const void *bytes, int length)
{
	const VirtualProtectFn protect = reinterpret_cast<VirtualProtectFn>(
		reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "VirtualProtect")));  // the exe has no import of it
	unsigned long old;
	if (!protect || !protect(at, length, PAGE_EXECUTE_READWRITE, &old))
		return;
	memcpy(at, bytes, length);
	protect(at, length, old, &old);
}

static unsigned char *Exe(unsigned long long va)
{
	return steps.exe + (va - EXE_BASE);
}

// The distance an instruction ending at `end` stores to reach `target`
static int Distance(const unsigned char *target, const unsigned char *end)
{
	return (int)(target - end);
}

static void WriteCall(unsigned long long va, const unsigned char *target, int length)
{
	unsigned char call[8] = {0xE8, 0, 0, 0, 0, 0x90, 0x90, 0x90};
	const int distance = Distance(target, Exe(va) + 5);
	memcpy(call + 1, &distance, 4);
	Write(Exe(va), call, length);
}

static void SwitchSteps(bool on)
{
	for (const TickEdit &edit : TICK_EDITS)
	{
		unsigned char bytes[16];
		memcpy(bytes, on && edit.edited ? edit.edited : edit.original, edit.length);
		if (on && !edit.edited)
		{
			const int distance = Distance(steps.nearby + edit.value * 16, Exe(edit.va) + edit.length);
			memcpy(bytes + edit.length - 4, &distance, 4);
		}
		Write(Exe(edit.va), bytes, edit.length);
	}
	if (on)
	{
		WriteCall(ANIM_INIT_CALL, steps.nearby + steps.animInit, 5);
		WriteCall(ANIM_UPDATE_LOAD, steps.nearby + steps.animUpdate, 8);
		WriteCall(RUN_ENTITY_CALL, steps.nearby + steps.runEntity, 5);
	}
	else
	{
		WriteCall(ANIM_INIT_CALL, Exe(ANIM_INIT), 5);
		Write(Exe(ANIM_UPDATE_LOAD), "\xF3\x0F\x10\x15\xBA\x7C\x6A\x00", 8);
		WriteCall(RUN_ENTITY_CALL, Exe(G_RUN_FRAME_FOR_ENTITY), 5);
	}
	for (int i = 0; i < level.num_entities; ++i)
	{
		actor_t *const actor = g_entities[i].actor;
		if (g_entities[i].r.inuse && actor)
			*(int *)((unsigned char *)actor + ACTOR_MSEC) = on ? GAME_TICK_MSEC : SV_FRAME_MSEC;
	}
	steps.on = on;
}

struct XAnimState
{
	float currentAnimTime;
	float oldTime;
	short cycleCount;
	short oldCycleCount;
};
struct DObj  // what this file reads
{
	struct Tree
	{
		unsigned char unknown0[8];
		unsigned short children;
	} *localTree;
	unsigned char unknown8[0x90 - 8];
};
struct bgs_clock_t  // bgs_t's start, name made up
{
	unsigned char unknown0[0x20];
	int time;
	int latestSnapshotTime;
	int frametime;
};
void XAnimUpdateOldTime(DObj *obj, unsigned int infoIndex, XAnimState *syncState, float dtime, bool parentHasTime, bool *childHasTimeForParent);
void G_DObjUpdateServerTime(gentity_t *ent, int bNotify, void (*callback)());
void G_RunFrameForEntity(gentity_t *ent);
void ScriptPump();
extern "C" short serverObjMap[];
extern "C" unsigned char level_bgs[];

// What goes in ticks: everything but the players
static bool Ticks(const gentity_t *ent)
{
	return ent->r.inuse && !ent->client;
}

// In place of G_RunFrame's own call: the frame does the last tick, so what runs in ticks has a tick behind it, not a
// frame. Missiles and guns work with the time since level.previousTime.
void SV_GameTick_RunEntity(gentity_t *ent)
{
	const int previousTime = level.previousTime;
	if (steps.on && !ent->client)
		level.previousTime = level.time - GAME_TICK_MSEC;
	G_RunFrameForEntity(ent);
	level.previousTime = previousTime;
}

// The moving half of G_RunFrame, in its order, at frame + `msec`
static void Step(int msec)
{
	const int time = level.time, previousTime = level.previousTime, frametime = level.frametime;
	bgs_clock_t *const clock = (bgs_clock_t *)level_bgs;
	const bgs_clock_t oldClock = *clock;
	unsigned char *thread;
	__asm__("movq %%gs:0x58, %0; movq (%0), %0" : "=r"(thread));
	void **const bgs = (void **)(thread + 0x28);  // bg_public.h: the thread's bgs, set for the length of a frame
	void *const oldBgs = *bgs;
	*bgs = level_bgs;
	level.time = steps.frame + msec;
	level.previousTime = level.time - GAME_TICK_MSEC;
	level.frametime = GAME_TICK_MSEC;
	clock->time = clock->latestSnapshotTime = level.time;
	clock->frametime = GAME_TICK_MSEC;

	bool any = false;
	for (int i = 0; i < level.num_entities; ++i)
	{
		if (!Ticks(&g_entities[i]))
			continue;
		any = true;
		const short handle = serverObjMap[g_entities[i].s.number];
		DObj *const obj = (DObj *)objBuf + handle;
		if (!handle || !obj->localTree || !obj->localTree->children)
			continue;
		XAnimState sync = {};
		bool childHasTime;
		XAnimUpdateOldTime(obj, obj->localTree->children, &sync, GAME_TICK_MSEC * 0.001f, true, &childHasTime);
	}
	if (any)
	{
		for (int i = 0; i < level.num_entities; ++i)
		{
			if (Ticks(&g_entities[i]) && !(g_entities[i].flags & 0x2000))
				G_DObjUpdateServerTime(&g_entities[i], 1, ScriptPump);
		}
		if (!++sv.skelTimeStamp)  // SV_ResetSkeletonCache: the poses worked out so far are old
			sv.skelTimeStamp = 1;
		sv.skelMemPos = 0;
		for (int i = 0; i < level.num_entities; ++i)
		{
			if (!Ticks(&g_entities[i]))
				continue;
			g_entities[i].processedFrame = level.framenum - 1;  // each frame runs an entity once
			level.currentEntityThink = i;
			G_RunFrameForEntity(&g_entities[i]);
		}
		level.currentEntityThink = -1;
	}

	*bgs = oldBgs;
	level.time = time;
	level.previousTime = previousTime;
	level.frametime = frametime;
	*clock = oldClock;
}

void SV_GameTick_Run(int msec)
{
	if (!steps.on || level.time != steps.frame)
		return;
	while (steps.done < STEPS - 1 && (steps.done + 1) * GAME_TICK_MSEC <= msec)
		Step(++steps.done * GAME_TICK_MSEC);
}

// In place of SV_ServerThread's call of G_RunFrame: the steps the network loop hasn't got to, then the frame
void SV_GameTick_RunFrame(int levelTime)
{
	if (levelTime == steps.frame + SV_FRAME_MSEC)
		SV_GameTick_Run(SV_FRAME_MSEC);
	const dvar_t *const rate = Dvar_FindVar("sv_snapshotRate");
	const bool want = rate && Dvar_GetInt(rate) > 1000 / SV_FRAME_MSEC;
	if (want != steps.on)
		SwitchSteps(want);
	reinterpret_cast<void (*)(int)>(Exe(G_RUN_FRAME))(levelTime);
	steps.frame = levelTime;
	steps.done = 0;
}

static bool Matches(unsigned long long va, const char *bytes, int length)
{
	return memcmp(Exe(va), bytes, length) == 0;
}

void SV_GameTick_Install()
{
	if (steps.exe)
		return;
	steps.exe = (unsigned char *)GetModuleHandleW(nullptr);
	bool known = Matches(G_RUN_FRAME_CALL, "\xE8\x76\x60\xEC\xFF", 5) && Matches(ANIM_INIT_CALL, "\xE8\x3D\x88\x20\x00", 5) &&
	             Matches(ANIM_UPDATE_LOAD, "\xF3\x0F\x10\x15\xBA\x7C\x6A\x00", 8) &&
	             Matches(RUN_ENTITY_CALL, "\xE8\xAE\xED\xFF\xFF", 5);
	for (const TickEdit &edit : TICK_EDITS)
		known = known && Matches(edit.va, edit.original, edit.length);
	// within reach of every instruction above: after the exe, whose image is under 0x5000000 long
	for (unsigned long long at = 0x5000000; known && !steps.nearby && at < 0x60000000; at += 0x10000)
		steps.nearby = (unsigned char *)VirtualAlloc(steps.exe + at, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
	if (!steps.nearby)
	{
		steps.exe = nullptr;
		return;
	}
	unsigned char *at = steps.nearby;
	for (int i = 0; i < (int)(sizeof(TICK_VALUES) / sizeof(TICK_VALUES[0])); ++i, at += 16)
	{
		for (int k = 0; k < 4; ++k)  // four times: one of the instructions takes a vector
			memcpy(at + k * 4, &TICK_VALUES[i], 4);
	}
	const float tickSeconds = GAME_TICK_MSEC * 0.001f, frameSeconds = 0.05f;
	unsigned char *const seconds = at;
	memcpy(seconds, &tickSeconds, 4);
	at += 16;
	unsigned char *const frame = at;
	memcpy(frame, &frameSeconds, 4);
	at += 16;

	// cmp qword ptr [rbx + 158h], 0 (gentity_t.client: players keep the frame); jne +8; movss xmm3, [seconds]; jmp XAnimUpdateOldTime
	steps.animInit = (int)(at - steps.nearby);
	memcpy(at, "\x48\x83\xBB\x58\x01\x00\x00\x00\x75\x08\xF3\x0F\x10\x1D\x00\x00\x00\x00\xE9\x00\x00\x00\x00", 23);
	int distance = Distance(seconds, at + 18);
	memcpy(at + 14, &distance, 4);
	distance = Distance(Exe(ANIM_INIT), at + 23);
	memcpy(at + 19, &distance, 4);
	at += 32;

	// the same test; movss xmm2, [seconds]; ret, or movss xmm2, [frame]; ret
	steps.animUpdate = (int)(at - steps.nearby);
	memcpy(at, "\x48\x83\xBB\x58\x01\x00\x00\x00\x75\x09\xF3\x0F\x10\x15\x00\x00\x00\x00\xC3\xF3\x0F\x10\x15\x00\x00\x00\x00\xC3", 28);
	distance = Distance(seconds, at + 18);
	memcpy(at + 14, &distance, 4);
	distance = Distance(frame, at + 27);
	memcpy(at + 23, &distance, 4);
	at += 32;

	// jmp [rip]; the DLL can be out of a call's reach
	memcpy(at, "\xFF\x25\x00\x00\x00\x00", 6);
	void (*const runFrame)(int) = SV_GameTick_RunFrame;
	memcpy(at + 6, &runFrame, 8);
	WriteCall(G_RUN_FRAME_CALL, at, 5);
	at += 16;
	steps.runEntity = (int)(at - steps.nearby);
	memcpy(at, "\xFF\x25\x00\x00\x00\x00", 6);
	void (*const runEntity)(gentity_t *) = SV_GameTick_RunEntity;
	memcpy(at + 6, &runEntity, 8);
}
#else  // Multiplayer: not yet (docs/tick-rate.md)
void SV_GameTick_Install()
{
}

void SV_GameTick_Run(int)
{
}
#endif
