// enhanced/server_mp/ai_steps.cpp: Zombies' AI in 10 ms steps between game frames (P0163, B0247). Store ZM only.
//
// The host runs the game in 50 ms frames, and with sv_snapshotRate above 20 it also sends snapshots between them
// (P0060). A client shows everything but itself between its last two snapshots, so a zombie that moves only in game
// frames would stand still for four snapshots of five and make its whole 50 ms of way in the fifth. So the AI runs
// between frames too: at frame + 10, 20, 30 and 40 ms each actor's animation, thinking and movement take one 10 ms step,
// as G_RunFrame does them for 50, and the frame itself does the fifth. Scripts keep their clock (the VM counts frames),
// and so does everything that isn't an actor. 10 ms because 50 divides by it: a wait of 0.05 stays five steps exactly.
//
// The AI's code has its 50 ms written into its instructions, some folded with other numbers (300 degrees a second as
// 15 a think). EDITS lists every such instruction: what it is in the exe, checked before anything is written, and what
// it becomes. They are written when the steps start and put back when sv_snapshotRate goes back to 20, on the server
// thread, the only one that runs this code. If one byte differs from the list (another build), nothing is changed.
#ifdef T6_STORE
#define T6_SOURCE "server_mp/ai_steps.cpp"

#include "enhanced/ai_steps.h"
#include "game_mp/g_local_mp.h"
#include "client/cl_parse.h"
#include "server/server.h"
#include "t6_static.h"
#include "universal/dvar.h"

#include <string.h>
#include <windows.h>

#define SV_FRAME_MSEC 50
#define STEPS (SV_FRAME_MSEC / AI_STEP_MSEC)
#define PAGE_EXECUTE_READWRITE 0x40
#define EXE_BASE 0x140000000ull  // the addresses below; the exe itself can load anywhere

// The numbers the edited instructions read. A change of `x` a think becomes its fifth root, so five steps make one.
enum Value : unsigned char
{
	STEP_SECONDS,
	STEP_SECONDS_NEGATED,
	STEP_SECONDS_SQUARED,
	STEPS_A_SECOND,
	HISTORY_SHARE,
	TURN_STEP,
	TURN_STEP_PRONE,
	LOOK_GROWTH,
	LOOK_BRAKE,
	LINK_MOVE_KEEP,
	LINK_TURN_BLEND,
	VALUES
};
static const float VALUE[VALUES] = {
	0.01f, -0.01f, 0.0001f, 100.0f,
	0.02f,                // 0.1 / 5
	3.0f, 3.6f,           // 15 / 5, 18 / 5
	1.0844718f,           // 1.5 ^ (1/5)
	-0.1294494f,          // 0.5 ^ (1/5) - 1
	0.9440875f,           // 0.75 ^ (1/5)
	0.1294494f,           // 1 - 0.5 ^ (1/5)
};

// An instruction of the exe: where, its length, its bytes, and either the bytes it becomes or the number it reads
// instead (its last four bytes are the number's distance from its end).
struct Edit
{
	unsigned long long va;
	int length;
	const char *original;
	const char *edited;
	Value value;
};
static const Edit EDITS[] = {
	{0x140522773, 3, "\x83\xC0\x32", "\x83\xC0\x0A", VALUES},  // a new actor's first think: time + 50
	{0x1405229E4, 10, "\xC7\x86\x38\x1E\x00\x00\x32\x00\x00\x00", "\xC7\x86\x38\x1E\x00\x00\x0A\x00\x00\x00", VALUES},  // the physics' frame of a new actor: 50 ms
	{0x140525E84, 3, "\x83\xC0\x32", "\x83\xC0\x0A", VALUES},  // Actor_Think: the next think at time + 50
	{0x140525F8A, 3, "\x83\xC0\x32", "\x83\xC0\x0A", VALUES},  // .. with the AI off
	{0x1405283AF, 9, "\xF3\x44\x0F\x59\x0D\xA8\x8E\x48\x00", nullptr, STEP_SECONDS},  // moving out of another's way: 0.05
	{0x1405283B8, 8, "\xF3\x0F\x59\x35\xF0\x8C\x48\x00", nullptr, STEP_SECONDS_SQUARED},  // .. its square: 0.0025
	{0x14052CD41, 5, "\xB8\x1F\x85\xEB\x51", "\xB8\x67\x66\x66\x66", VALUES},  // a new half second every 10 thinks: time / 50 ..
	{0x14052CD4E, 3, "\xC1\xF9\x04", "\xC1\xF9\x02", VALUES},  // .. (the division's shift)
	{0x14052CD58, 5, "\xB8\x67\x66\x66\x66", "\xB8\x1F\x85\xEB\x51", VALUES},  // .. % 10; time / 10 % 50 now
	{0x14052CD5F, 3, "\xC1\xFA\x02", "\xC1\xFA\x04", VALUES},  // .. (its shift)
	{0x14052CD69, 5, "\x8D\x04\x92\x03\xC0", "\x6B\xC2\x32\x90\x90", VALUES},  // .. (times 50)
	{0x14052CD7A, 8, "\xF3\x0F\x59\x05\x62\x45\x48\x00", nullptr, HISTORY_SHARE},  // a share of half a second's direction, x: 0.1 a think
	{0x14052CDA3, 8, "\xF3\x0F\x59\x05\x39\x45\x48\x00", nullptr, HISTORY_SHARE},  // .. y
	{0x14052CDCF, 8, "\xF3\x0F\x59\x05\x0D\x45\x48\x00", nullptr, HISTORY_SHARE},  // .. x, the first of a new half second
	{0x14052CDEF, 8, "\xF3\x0F\x59\x05\xED\x44\x48\x00", nullptr, HISTORY_SHARE},  // .. y
	{0x14052D90C, 7, "\x0F\x59\x35\x3D\x4F\x48\x00", nullptr, LINK_TURN_BLEND},  // climbing onto something: half the turn left, a think
	{0x14052D92A, 8, "\xF3\x0F\x10\x15\x0E\x3C\x48\x00", nullptr, LINK_MOVE_KEEP},  // .. a quarter of the way left: 0.75 kept
	{0x14052E813, 8, "\xF3\x0F\x59\x35\x21\x33\x48\x00", nullptr, STEPS_A_SECOND},  // the move as a speed: 20
	{0x14053707D, 8, "\xF3\x0F\x10\x3D\xDB\xA1\x47\x00", nullptr, STEP_SECONDS},  // the head's turning: 0.05
	{0x140537094, 8, "\xF3\x0F\x59\x15\x5C\xA6\x47\x00", nullptr, LOOK_GROWTH},  // the head's turning speed near its goal: 1.5 times a think
	{0x1405370D3, 8, "\xF3\x0F\x59\x05\xA5\xAF\x47\x00", nullptr, STEP_SECONDS_NEGATED},  // .. -0.05
	{0x1405370ED, 8, "\xF3\x0F\x59\x05\xEF\xAF\x47\x00", nullptr, LOOK_BRAKE},  // .. half as fast each think: -0.5
	{0x14053E657, 9, "\xF3\x44\x0F\x10\x05\x00\x2C\x47\x00", nullptr, STEP_SECONDS},  // StepYaw: 0.05
	{0x14053EA6D, 8, "\xF3\x0F\x10\x05\x8B\x30\x47\x00", nullptr, TURN_STEP},  // the body's turn: 300 degrees a second * 0.05
	{0x14053EA9B, 8, "\xF3\x0F\x10\x05\x85\x30\x47\x00", nullptr, TURN_STEP_PRONE},  // .. 360, lying: * 0.05
	{0x14054BCAE, 9, "\xF3\x44\x0F\x10\x05\x85\x5E\x46\x00", nullptr, STEPS_A_SECOND},  // another's move as a speed: 20
};
#define G_RUN_FRAME_CALL 0x1403D8915ull   // SV_ServerThread's
#define G_RUN_FRAME 0x14029E990ull
#define ANIM_INIT_CALL 0x14029EEDEull     // G_RunFrame's, for every entity: rbx the entity, xmm3 the frame's seconds
#define ANIM_INIT 0x1404A7720ull
#define ANIM_UPDATE_LOAD 0x14030959Eull   // G_DObjUpdateServerTime's movss xmm2, 0.05: rbx the entity
#define ACTOR_MSEC 0x1E38                 // actor_t: the physics' frame, milliseconds

struct AiSteps
{
	unsigned char *exe;     // null: not available
	unsigned char *nearby;  // memory the exe's instructions reach: the numbers and the small functions below
	int animInit;           // where the two are in it
	int animUpdate;
	bool on;                // the edits are written
	int frame;              // the game frame the steps belong to
	int done;               // and how many of them have run
};
static AiSteps steps = {nullptr, nullptr, 0, 0, false, -1, 0};

// Where the state is kept: a function, so the tests can reach it (the DLL exports functions only)
AiSteps *SV_AiSteps()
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
	for (const Edit &edit : EDITS)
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
	}
	else
	{
		WriteCall(ANIM_INIT_CALL, Exe(ANIM_INIT), 5);
		Write(Exe(ANIM_UPDATE_LOAD), "\xF3\x0F\x10\x15\xBA\x7C\x6A\x00", 8);
	}
	for (int i = 0; i < level.num_entities; ++i)
	{
		actor_t *const actor = g_entities[i].actor;
		if (g_entities[i].r.inuse && actor)
			*(int *)((unsigned char *)actor + ACTOR_MSEC) = on ? AI_STEP_MSEC : SV_FRAME_MSEC;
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

static bool IsActor(const gentity_t *ent)
{
	return ent->r.inuse && ent->actor;
}

// G_RunFrame's own steps, for the actors alone, at frame + `msec`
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
	level.previousTime = level.time - AI_STEP_MSEC;
	level.frametime = AI_STEP_MSEC;
	clock->time = clock->latestSnapshotTime = level.time;
	clock->frametime = AI_STEP_MSEC;

	bool any = false;
	for (int i = 0; i < level.num_entities; ++i)
	{
		if (!IsActor(&g_entities[i]))
			continue;
		any = true;
		const short handle = serverObjMap[g_entities[i].s.number];
		DObj *const obj = (DObj *)objBuf + handle;
		if (!handle || !obj->localTree || !obj->localTree->children)
			continue;
		XAnimState sync = {};
		bool childHasTime;
		XAnimUpdateOldTime(obj, obj->localTree->children, &sync, AI_STEP_MSEC * 0.001f, true, &childHasTime);
	}
	if (any)
	{
		for (int i = 0; i < level.num_entities; ++i)
		{
			if (IsActor(&g_entities[i]) && !(g_entities[i].flags & 0x2000))
				G_DObjUpdateServerTime(&g_entities[i], 1, ScriptPump);
		}
		if (!++sv.skelTimeStamp)  // SV_ResetSkeletonCache: the poses worked out so far are old
			sv.skelTimeStamp = 1;
		sv.skelMemPos = 0;
		for (int i = 0; i < level.num_entities; ++i)
		{
			if (!IsActor(&g_entities[i]))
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

void SV_AiSteps_Run(int msec)
{
	if (!steps.on || level.time != steps.frame)
		return;
	while (steps.done < STEPS - 1 && (steps.done + 1) * AI_STEP_MSEC <= msec)
		Step(++steps.done * AI_STEP_MSEC);
}

// In place of SV_ServerThread's call of G_RunFrame: the steps the network loop hasn't got to, then the frame
void SV_AiSteps_RunFrame(int levelTime)
{
	if (levelTime == steps.frame + SV_FRAME_MSEC)
		SV_AiSteps_Run(SV_FRAME_MSEC);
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

void SV_AiSteps_Install()
{
	if (steps.exe)
		return;
	steps.exe = (unsigned char *)GetModuleHandleW(nullptr);
	bool known = Matches(G_RUN_FRAME_CALL, "\xE8\x76\x60\xEC\xFF", 5) && Matches(ANIM_INIT_CALL, "\xE8\x3D\x88\x20\x00", 5) &&
	             Matches(ANIM_UPDATE_LOAD, "\xF3\x0F\x10\x15\xBA\x7C\x6A\x00", 8);
	for (const Edit &edit : EDITS)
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
	for (int i = 0; i < VALUES; ++i, at += 16)
	{
		for (int k = 0; k < 4; ++k)  // four times: one of the instructions takes a vector
			memcpy(at + k * 4, &VALUE[i], 4);
	}
	const unsigned char *const seconds = steps.nearby + STEP_SECONDS * 16;
	const float frameSeconds = 0.05f;
	unsigned char *const frame = at;
	memcpy(frame, &frameSeconds, 4);
	at += 16;

	// cmp qword ptr [rbx + 160h], 0 (gentity_t.actor); je +8; movss xmm3, [seconds]; jmp XAnimUpdateOldTime
	steps.animInit = (int)(at - steps.nearby);
	memcpy(at, "\x48\x83\xBB\x60\x01\x00\x00\x00\x74\x08\xF3\x0F\x10\x1D\x00\x00\x00\x00\xE9\x00\x00\x00\x00", 23);
	int distance = Distance(seconds, at + 18);
	memcpy(at + 14, &distance, 4);
	distance = Distance(Exe(ANIM_INIT), at + 23);
	memcpy(at + 19, &distance, 4);
	at += 32;

	// the same test; movss xmm2, [seconds]; ret, or movss xmm2, [frame]; ret
	steps.animUpdate = (int)(at - steps.nearby);
	memcpy(at, "\x48\x83\xBB\x60\x01\x00\x00\x00\x74\x09\xF3\x0F\x10\x15\x00\x00\x00\x00\xC3\xF3\x0F\x10\x15\x00\x00\x00\x00\xC3", 28);
	distance = Distance(seconds, at + 18);
	memcpy(at + 14, &distance, 4);
	distance = Distance(frame, at + 27);
	memcpy(at + 23, &distance, 4);
	at += 32;

	// jmp [rip]; the DLL can be out of a call's reach
	memcpy(at, "\xFF\x25\x00\x00\x00\x00", 6);
	void (*const runFrame)(int) = SV_AiSteps_RunFrame;
	memcpy(at + 6, &runFrame, 8);
	WriteCall(G_RUN_FRAME_CALL, at, 5);
}
#endif
