// Exercise the index validator both directly and through each caller. Compare entity bytes,
// the VM's result slots and the number of array appends.
#include "game_mp_script_probe.h"
#include "game_mp/g_zbarrier_mp_store.h"

void GScr_GetNumZBarrierPieces(scr_entref_t);
void GScr_GetZBarrierPieceState(scr_entref_t);
void GScr_IsZBarrierOpen(scr_entref_t);
void GScr_IsZBarrierClosed(scr_entref_t);
void GScr_HideZBarrierPiece(scr_entref_t);
void GScr_ShowZBarrierPiece(scr_entref_t);
void GScr_ZBarrierPieceUseDefaultModel(scr_entref_t);
void GScr_ZBarrierPieceUseAlternateModel(scr_entref_t);
void GScr_ZBarrierPieceUseBoxRiseLogic(scr_entref_t);
void GScr_ZBarrierPieceUseUpgradedModel(scr_entref_t);
void GScr_GetUpgradedPieceNumLives(scr_entref_t);
void GScr_GetZBarrierPieceIndicesInState(scr_entref_t);
void GScr_GetZBarrierPieceAnimState(scr_entref_t);
void GScr_GetZBarrierPieceAnimSubState(scr_entref_t);
void GScr_ZBarrierSupportsZombieTaunts(scr_entref_t);
void GScr_ZBarrierSupportsZombieReachThroughAttacks(scr_entref_t);
void GScr_GetZBarrierTauntAnimState(scr_entref_t);
void GScr_GetZBarrierReachThroughAttackAnimState(scr_entref_t);
void GScr_GetZBarrierNumAttackSlots(scr_entref_t);
void GScr_GetZBarrierAttackSlotHorzOffset(scr_entref_t);

int GScr_GetZBarrierPieceIndex(gentity_t *ent);
static void (*const methods[])(scr_entref_t) = {
	GScr_GetNumZBarrierPieces,
	GScr_GetZBarrierPieceState,
	GScr_IsZBarrierOpen,
	GScr_IsZBarrierClosed,
	GScr_HideZBarrierPiece,
	GScr_ShowZBarrierPiece,
	GScr_ZBarrierPieceUseDefaultModel,
	GScr_ZBarrierPieceUseAlternateModel,
	GScr_ZBarrierPieceUseBoxRiseLogic,
	GScr_ZBarrierPieceUseUpgradedModel,
	GScr_GetUpgradedPieceNumLives,
	GScr_GetZBarrierPieceIndicesInState,
	GScr_GetZBarrierPieceAnimState,
	GScr_GetZBarrierPieceAnimSubState,
	GScr_ZBarrierSupportsZombieTaunts,
	GScr_ZBarrierSupportsZombieReachThroughAttacks,
	GScr_GetZBarrierTauntAnimState,
	GScr_GetZBarrierReachThroughAttackAnimState,
	GScr_GetZBarrierNumAttackSlots,
	GScr_GetZBarrierAttackSlotHorzOffset,
};

scr_const_t scr_const;
static ZBarrierDef def;
static ZBarrierType barrier;
struct State
{
	int arrays;
	int appends;
	int strings;
	unsigned text;
	int index;
	gentity_t entity;
	ScriptResult script;
};
static State state, expected;
static gentity_t initial;

unsigned Scr_GetConstLowercaseString(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 7);
	return args.strings[index];
}
void Scr_AddConstString(scriptInstance_t inst, unsigned name)
{
	state.strings += inst + 1;
	state.text = name;
}
void Scr_MakeArray(scriptInstance_t inst) { state.arrays += inst + 1; }
void Scr_AddArray(scriptInstance_t inst) { state.appends += inst + 1; }
extern "C" MS unsigned Lower(scriptInstance_t inst, unsigned i) { return Scr_GetConstLowercaseString(inst, i); }
extern "C" MS void AddString(scriptInstance_t inst, unsigned name) { Scr_AddConstString(inst, name); }
extern "C" MS void MakeArray(scriptInstance_t inst) { Scr_MakeArray(inst); }
extern "C" MS void Append(scriptInstance_t inst) { Scr_AddArray(inst); }
extern "C" MS char *Format(const char *format, int n, int index) { return va(format, n, index); }

static int (MS *originalIndex)(gentity_t *);
static void MS CheckIndex(gentity_t *ent) { state.index = originalIndex(ent); }
static void SourceIndex(gentity_t *ent) { state.index = GScr_GetZBarrierPieceIndex(ent); }
static const unsigned methodCount = sizeof(methods) / sizeof(methods[0]);

static void Run(ScriptContext context, unsigned i, unsigned char *original, scr_entref_t ref)
{
	state = {};
	auto *ent = &context.entities[ref.entnum];
	*ent = initial;
	if (i == methodCount)
		RunScript(context, SourceIndex, original ? reinterpret_cast<unsigned char *>(CheckIndex) : nullptr, ent);
	else
		RunScript(context, methods[i], original, ref);
	state.script = result;
	state.entity = *ent;
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	originalIndex = reinterpret_cast<decltype(originalIndex)>(image + rvas[methodCount]);
	scr_const._ = 17;
	scr_const.closed = 33;
	scr_const.opening = 44;
	scr_const.open = 55;
	scr_const.closing = 66;
	scr_const.targetted_by_zombie = 77;
	*reinterpret_cast<scr_const_t *>(image + offsets[4]) = scr_const;
	barrier.zbarrierDef = &def;
	source.game->zbarrierTypes[31] = binary.game->zbarrierTypes[31] = &barrier;
	unsigned random = 0x39A80;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 384; ++seed)
	{
		initial.s.eType = seed % 11 ? ET_ZBARRIER : ET_GENERAL;
		initial.s.lerp.u.zbarrier.barrierTypeIndex = 31;
		def.numBoardsInBarrier = seed % 7;
		def.taunts = seed % 3;
		def.reachThroughAttacks = (seed / 3) % 3;
		def.zombieTauntAnimState = next();
		def.zombieReachThroughAnimState = next();
		def.numAttackSlots = next();
		def.attackSpotHorzOffset = seed * -0.75f;
		for (int i = 0; i < 6; ++i)
		{
			auto &board = def.boards[i];
			board.zombieBoardTearStateName = next();
			board.zombieBoardTearSubStateName = next();
			board.numRepsToPullProBoard = next();
			initial.s.lerp.u.zbarrier.pieces[i].flags = next();
			initial.zbarrier.pieces[i].state = seed % 4 ? seed % 6 : next() % 6;
		}
		args.count = 1;
		args.integers[0] = seed % 9 - 1;
		args.strings[0] = 33 + ((seed / 2) % 6) * 11;
		scr_entref_t ref = {static_cast<unsigned short>(seed + 100), static_cast<unsigned short>(seed % 13 == 0), 0};
		for (unsigned i = 0; i <= methodCount; ++i)
		{
			Run(binary, i, image + rvas[i], ref);
			memcpy(&expected, &state, sizeof(state));
			Run(source, i, nullptr, ref);
			if (memcmp(&expected, &state, sizeof(state)))
				return 1000 * (i + 1) + seed;
		}
	}
	return 0;
}
