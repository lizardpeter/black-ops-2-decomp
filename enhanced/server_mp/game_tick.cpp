// enhanced/server_mp/game_tick.cpp: the whole game on one 10 ms tick (P0163, B0247).
//
// The host runs the game in 50 ms frames, and with sv_snapshotRate above 20 it also sends snapshots between them
// (P0060). A client shows everything but itself between its last two snapshots, so what moves only in game frames would
// stand still for four snapshots of five and make its whole 50 ms of way in the fifth. So G_RunFrame itself runs every
// 10 ms here, all of it: triggers, scripts, animation, every entity, players' end of frame. At frame + 10, 20, 30 and
// 40 ms from the network loop, just before a snapshot round, then in the frame.
//
// What counted frames now counts time:
// - The code has its 50 ms written into its instructions, some folded with other numbers (300 degrees a second as 15 a
//   think). records/tick-sites.tsv lists every one and what it becomes; tools/recon/tick_edits.py turns the list into
//   enhanced/tick_edits.h.
// - A script's wait is a number of frames, 20 a second. The script clock goes up every tick, so a wait is five times as
//   many: the same time to the millisecond, from whatever tick it starts on.
// - A trigger tells its script on every frame someone is in it, and so does a touch. The first is on the next tick; then
//   the same two are told again every 50 ms, the pace scripts are written for. (A hurt trigger already keeps its own.)
// - What a player can ride (a mover, a vehicle) has a history of its last 32 frames, 1.55 s, for judging a player's
//   command where the ride was at its time. It is thinned to reach back 1.45 s.
//
// 10 ms because 50 divides by it. Whether a map runs so is settled when its game starts, by sv_snapshotRate, before any
// script has asked for a wait. Every instruction is checked first; if one byte differs from the list (another build),
// nothing is changed.
#include "enhanced/game_tick.h"

#if defined(T6_STORE) && !defined(T6_STORE_SP)
#define T6_SOURCE "server_mp/game_tick.cpp"

#include "game_mp/g_local_mp.h"
#include "client/cl_parse.h"
#include "enhanced/zombies_players.h"
#include "server/server.h"
#include "t6_static.h"
#include "universal/dvar.h"

#include <math.h>
#include <string.h>
#include <windows.h>

#define SV_FRAME_MSEC 50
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
#ifdef T6_STORE_ZM
#define G_RUN_FRAME_CALL 0x1403D8915ull   // SV_ServerThread's
#define G_RUN_FRAME 0x14029E990ull
#define G_INIT_GAME_CALL 0x1403D1E1Bull   // SV_InitGameVM's
#define G_INIT_GAME 0x14029A450ull
#define TRIGGER_CALL 0x1403063D9ull       // a touched trigger's call of G_Trigger (name made up for both)
#define G_TRIGGER 0x1403061D0ull
#define TOUCH_TEST 0x140258703ull         // cmp dword ptr [scripts running], 0 before a touch is told to scripts
#define TOUCH_TEST_BYTES "\x83\x3D\x96\x97\x22\x02\x00"
#define SCRIPTS_RUNNING 0x142481EA0ull
#define WAIT_ADD 0x140517652ull           // VM_Execute's wait: the script clock + the frames to wait
#define LEAN_AVERAGE 0x14031719Cull       // a ground vehicle's mean speed: three numbers times its lean smoothing's 0.5
#define MOVED_COUNT 0x14265C93Cull        // how many movers have moved this frame (bgame/bg_mover.cpp)
#define MOVER_TREE 0x143037A98ull         // every mover's history, by its entity's address
#define NOTE_MOVER 0x1406F18B0ull         // puts an entity's place now into its history (name made up)
static const unsigned long long NOTE_MOVER_CALLS[] = {0x1402B0526, 0x1402B0E6F, 0x1402B116C, 0x140525F6D};
#else
#define G_RUN_FRAME_CALL 0x1403D8705ull
#define G_RUN_FRAME 0x1402A0510ull
#define G_INIT_GAME_CALL 0x1403D1D6Bull
#define G_INIT_GAME 0x14029BF20ull
#define TRIGGER_CALL 0x1403061F9ull
#define G_TRIGGER 0x140305FF0ull
#define TOUCH_TEST 0x140259C43ull
#define TOUCH_TEST_BYTES "\x83\x3D\xD6\xA1\x22\x02\x00"
#define SCRIPTS_RUNNING 0x142483E20ull
#define WAIT_ADD 0x1405164C2ull
#define LEAN_AVERAGE 0x140316ACCull
#define MOVED_COUNT 0x14265E8BCull
#define MOVER_TREE 0x143039A18ull
#define NOTE_MOVER 0x1406F42B0ull
static const unsigned long long NOTE_MOVER_CALLS[] = {0x1402B1F06, 0x1402B284F, 0x1402B2B4C, 0x1405249BD};
#define MOMENTUM 0x14052D31Cull           // Path_UpdateMovementDelta: how much of its old direction an actor keeps a think
#define MOMENTUM_BYTES "\x41\x0F\x28\xC9\x41\x0F\x28\xD1"  // movaps xmm1, xmm9; movaps xmm2, xmm9
#endif
#define TRIGGER_AGAIN_MSEC 50
#define LEAN_AVERAGE_BYTES "\xF3\x0F\x59\xDC\xF3\x0F\x59\xCC\xF3\x0F\x59\xD4"
#define WAIT_ADD_BYTES "\x03\x7D\x8C\x48\x89\x44\x24\x28\x81\xE7\xFF\xFF\xFF\x00"

struct GameTick
{
	unsigned char *exe;     // null: not available
	unsigned char *nearby;  // memory the exe's instructions reach: the numbers and the small functions below
	int trigger;            // where these are in it
	int touch;
	int wait;
	int average;
	int momentum;
	int mover;
	bool on;                // the edits are written
};
static GameTick steps = {nullptr, nullptr, 0, 0, 0, 0, 0, 0, false};

// Who was told of whom, and when: entity numbers, open addressing. What is older than TRIGGER_AGAIN_MSEC is free.
struct Told
{
	unsigned int key;  // 0: never used
	int time;
};
#define TOLD_COUNT 4096
#define TOLD_TRIES 32  // in a row that a pair can be in: more at once in one place than any map has
static Told told[TOLD_COUNT];

// A mover's places, the newest at `newest`, and the tree they are found in (names made up)
struct MoverPlace
{
	vec3_t origin;
	vec3_t angles;
	int time;
};
struct MoverHistory
{
	MoverPlace places[32];
	int newest;
};
static_assert(__builtin_offsetof(MoverHistory, newest) == 0x380, "MoverHistory");
struct MoverNode
{
	MoverHistory *history;
	unsigned int entity;  // the low half of its address
	MoverNode *below, *above;
};
static_assert(__builtin_offsetof(MoverNode, below) == 0x10, "MoverNode");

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
		WriteCall(TRIGGER_CALL, steps.nearby + steps.trigger, 5);
		WriteCall(TOUCH_TEST, steps.nearby + steps.touch, 5);
		Write(Exe(TOUCH_TEST) + 5, "\x85\xC0", 2);                    // test eax, eax
		Write(Exe(WAIT_ADD), "\x48\x89\x44\x24\x28", 5);              // mov [rsp + 28h], rax, from between the two
		WriteCall(WAIT_ADD + 5, steps.nearby + steps.wait, 8);
		Write(Exe(WAIT_ADD) + 13, "\x90", 1);
		WriteCall(LEAN_AVERAGE, steps.nearby + steps.average, 8);
		Write(Exe(LEAN_AVERAGE) + 8, "\x90\x90\x90\x90", 4);
		for (const unsigned long long call : NOTE_MOVER_CALLS)
			WriteCall(call, steps.nearby + steps.mover, 5);
#ifdef MOMENTUM
		WriteCall(MOMENTUM, steps.nearby + steps.momentum, 8);
#endif
	}
	else
	{
		WriteCall(TRIGGER_CALL, Exe(G_TRIGGER), 5);
		Write(Exe(TOUCH_TEST), TOUCH_TEST_BYTES, 7);
		Write(Exe(WAIT_ADD), WAIT_ADD_BYTES, 14);
		Write(Exe(LEAN_AVERAGE), LEAN_AVERAGE_BYTES, 12);
		for (const unsigned long long call : NOTE_MOVER_CALLS)
			WriteCall(call, Exe(NOTE_MOVER), 5);
#ifdef MOMENTUM
		Write(Exe(MOMENTUM), MOMENTUM_BYTES, 8);
#endif
	}
	steps.on = on;
}

// Whether to tell scripts that `ent` and `other` touch: at once, then every TRIGGER_AGAIN_MSEC. `kind` keeps triggers and
// touches apart.
static bool TellAgain(int ent, int other, int kind)
{
	const unsigned int key = 0x80000000u | kind << 20 | (ent & 0x3FF) << 10 | (other & 0x3FF);
	Told *spare = nullptr;
	for (unsigned int i = 0, at = key * 2654435761u >> 20; i < TOLD_TRIES; ++i, at = (at + 1) % TOLD_COUNT)
	{
		Told *const entry = &told[at];
		const int age = level.time - entry->time;
		const bool old = age < 0 || age >= TRIGGER_AGAIN_MSEC;  // below 0: from another map
		if (entry->key == key)
		{
			if (!old)
				return false;
			entry->time = level.time;
			return true;
		}
		if (!spare && (!entry->key || old))
			spare = entry;
		if (!entry->key)
			break;
	}
	if (spare)
	{
		spare->key = key;
		spare->time = level.time;
	}
	return true;
}

// In place of a touched trigger's G_Trigger. Names made up.
void SV_GameTick_Trigger(gentity_t *trigger, gentity_t *other)
{
	if (TellAgain(trigger->s.number, other->s.number, 0))
		reinterpret_cast<void (*)(gentity_t *, gentity_t *)>(Exe(G_TRIGGER))(trigger, other);
}

// In place of the test before a touch is told to scripts: whether to go on
int SV_GameTick_Touch(gentity_t *ent, gentity_t *other)
{
	return *(int *)Exe(SCRIPTS_RUNNING) && TellAgain(ent->s.number, other->s.number, 1);
}

#ifdef MOMENTUM
// The share of its direction an actor keeps a think, as a tick's: kept five times over, it is the same
float SV_GameTick_Momentum(float share)
{
	return powf(share, (float)GAME_TICK_MSEC / SV_FRAME_MSEC);
}
#endif

// In place of the calls that note where a mover is. The two newest places stay a tick apart: what rides it is carried by
// their difference on each think. The older ones are kept up to 50 ms apart: when a new tick's place comes, the last one
// takes the slot of the one before it if that leaves no wider gap.
void *SV_GameTick_NoteMover(gentity_t *ent, const float *origin, const float *angles, int time)
{
	const unsigned int entity = (unsigned int)(unsigned long long)ent;
	for (const MoverNode *node = *(MoverNode **)Exe(MOVER_TREE); node; node = entity < node->entity ? node->below : node->above)
	{
		if (node->entity != entity)
			continue;
		MoverHistory *const history = node->history;
		// the original's own test for an entity whose place it doesn't note
		if (!history || (*(const int *)((const char *)ent + 8) >= 0 && !*(void *const *)((const char *)ent + 0x180)))
			break;
		MoverPlace *const last = &history->places[history->newest];
		MoverPlace *const second = &history->places[(history->newest + 31) % 32];
		const MoverPlace *const third = &history->places[(history->newest + 30) % 32];
		if (last->time < time && last->time - third->time <= SV_FRAME_MSEC)
		{
			*second = *last;
			last->time = time;  // so the original writes the new place here
		}
		break;
	}
	return reinterpret_cast<void *(*)(gentity_t *, const float *, const float *, int)>(Exe(NOTE_MOVER))(ent, origin, angles, time);
}

static void RunFrame(int time)
{
	const int frameTime = svs.time;
	svs.time = time;
	// SV_ServerThread empties this list before its frame. A mover on it twice would be put back in the wrong place after
	// a player's command: where the command saw it.
	*(int *)Exe(MOVED_COUNT) = 0;
	reinterpret_cast<void (*)(int)>(Exe(G_RUN_FRAME))(time);
	svs.time = frameTime;
}

void SV_GameTick_Run(int msec)
{
	if (!steps.on || level.time < svs.time)
		return;
	const int until = svs.time + (msec < SV_FRAME_MSEC ? msec : SV_FRAME_MSEC - 1);
	while (level.time + GAME_TICK_MSEC <= until)
		RunFrame(level.time + GAME_TICK_MSEC);
}

// In place of SV_ServerThread's call of G_RunFrame: the ticks the network loop hasn't got to, then the frame's own
void SV_GameTick_RunFrame(int levelTime)
{
	if (steps.on && levelTime - level.time <= SV_FRAME_MSEC)
	{
		while (level.time + GAME_TICK_MSEC < levelTime)
			RunFrame(level.time + GAME_TICK_MSEC);
	}
	RunFrame(levelTime);
}

// In place of SV_InitGameVM's call of G_InitGame: how this map's game runs is settled before its first script
void SV_GameTick_InitGame(int levelTime, int randomSeed, int restart, int registerDvars, int savegame)
{
	const dvar_t *const rate = Dvar_FindVar("sv_snapshotRate");
	const bool want = rate && Dvar_GetInt(rate) > 1000 / SV_FRAME_MSEC;
	if (want != steps.on)
		SwitchSteps(want);
	memset(told, 0, sizeof(told));
#ifdef T6_STORE_ZM
	ZombiesPlayers_MapStart();  // P0188
#endif
	reinterpret_cast<void (*)(int, int, int, int, int)>(Exe(G_INIT_GAME))(levelTime, randomSeed, restart, registerDvars, savegame);
}

static bool Matches(unsigned long long va, const char *bytes, int length)
{
	return memcmp(Exe(va), bytes, length) == 0;
}

static bool MatchesCall(unsigned long long va, unsigned long long target)
{
	const int distance = (int)(target - (va + 5));
	return Matches(va, "\xE8", 1) && memcmp(Exe(va) + 1, &distance, 4) == 0;
}

// jmp [rip], in 16 bytes; the DLL can be out of a call's reach
static void Jump(unsigned char **at, void *target)
{
	memcpy(*at, "\xFF\x25\x00\x00\x00\x00", 6);
	memcpy(*at + 6, &target, 8);
	*at += 16;
}

void SV_GameTick_Install()
{
	if (steps.exe)
		return;
	steps.exe = (unsigned char *)GetModuleHandleW(nullptr);
	bool known = MatchesCall(G_RUN_FRAME_CALL, G_RUN_FRAME) && MatchesCall(G_INIT_GAME_CALL, G_INIT_GAME) &&
	             MatchesCall(TRIGGER_CALL, G_TRIGGER) && Matches(TOUCH_TEST, TOUCH_TEST_BYTES, 7) &&
	             Matches(WAIT_ADD, WAIT_ADD_BYTES, 14) && Matches(LEAN_AVERAGE, LEAN_AVERAGE_BYTES, 12);
#ifdef MOMENTUM
	known = known && Matches(MOMENTUM, MOMENTUM_BYTES, 8);
#endif
	for (const unsigned long long call : NOTE_MOVER_CALLS)
		known = known && MatchesCall(call, NOTE_MOVER);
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
	Jump(&at, (void *)SV_GameTick_RunFrame);
	WriteCall(G_RUN_FRAME_CALL, at - 16, 5);
	Jump(&at, (void *)SV_GameTick_InitGame);
	WriteCall(G_INIT_GAME_CALL, at - 16, 5);
	steps.trigger = (int)(at - steps.nearby);
	Jump(&at, (void *)SV_GameTick_Trigger);

	steps.mover = (int)(at - steps.nearby);
	Jump(&at, (void *)SV_GameTick_NoteMover);

	steps.touch = (int)(at - steps.nearby);
	memcpy(at, "\x48\x89\xF9\x48\x89\xF2", 6);  // mov rcx, rdi; mov rdx, rsi: the two entities
	at += 6;
	Jump(&at, (void *)SV_GameTick_Touch);
	at += 10;

	// mov eax, [rbp - 74h]; test r15d, r15d; jne +3; lea eax, [rax + rax * 4]; add edi, eax; and edi, 0FFFFFFh; ret
	// The frames to wait, five times as many on the server (r15d 0); the client's scripts have their own 60 a second.
	steps.wait = (int)(at - steps.nearby);
	memcpy(at, "\x8B\x45\x8C\x45\x85\xFF\x75\x03\x8D\x04\x80\x01\xC7\x81\xE7\xFF\xFF\xFF\x00\xC3", 20);
	at += 32;

	// movss xmm4, [half]; the three multiplications by it; ret. Its flags are the caller's, and none of these changes them.
	const float half = 0.5f;
	memcpy(at, &half, 4);
	at += 16;
	steps.average = (int)(at - steps.nearby);
	memcpy(at, "\xF3\x0F\x10\x25\xE8\xFF\xFF\xFF" LEAN_AVERAGE_BYTES "\xC3", 21);
	at += 32;

#ifdef MOMENTUM
	// sub rsp, 28h; movaps xmm0, xmm9; call [rip + 12h]; movaps xmm9, xmm0; add rsp, 28h; the two it is in place of; ret
	steps.momentum = (int)(at - steps.nearby);
	memcpy(at, "\x48\x83\xEC\x28\x41\x0F\x28\xC1\xFF\x15\x12\x00\x00\x00\x44\x0F\x28\xC8\x48\x83\xC4\x28" MOMENTUM_BYTES "\xC3", 31);
	float (*const momentum)(float) = SV_GameTick_Momentum;
	memcpy(at + 32, &momentum, 8);
#endif
}
#else
void SV_GameTick_Install()
{
}

void SV_GameTick_Run(int)
{
}
#endif
