// Native probe for P0048 (test_script_variables.py): the enhanced Scr_InitVariables against the original, and the
// original's own child allocation and free code driven over the pool the enhanced function builds.
#include "clientscript/cscr_variable.h"

#include <cstdint>
#include <cstring>

#define MS __attribute__((ms_abi))

scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];

namespace
{
constexpr std::size_t ARENA_SIZE = 0x900000;
alignas(4096) unsigned char arena[ARENA_SIZE];
alignas(4096) unsigned char saved[ARENA_SIZE];
std::size_t used;

void *Allocate(unsigned int size, unsigned int alignment)
{
	used = (used + alignment - 1) & ~static_cast<std::size_t>(alignment - 1);
	void *p = arena + used;
	used += size;
	return p;
}

void Reset()
{
	std::memset(arena, 0xCD, ARENA_SIZE);
	used = 0;
}
}  // namespace

void *Scr_AllocVariablePool(unsigned int size, unsigned int alignment) { return Allocate(size, alignment); }
extern "C" MS void *ScrVariablePoolHook(unsigned int size, unsigned int alignment) { return Allocate(size, alignment); }
extern "C" MS void *ScrMemsetHook(void *dest, int value, std::size_t n) { return std::memset(dest, value, n); }
extern "C" MS void ScrRemoveRefHook(int, unsigned int, unsigned int) {}  // a free child holds no value here

struct Rvas
{
	std::uint64_t init, glob, pub, lastAllocations, getNew, freeChild;
};

struct Compare
{
	std::uint32_t otherBytes;     // bytes that differ outside the child entries' two links
	std::uint32_t linkBytes;      // bytes that differ inside them
	std::uint32_t freeChildren;   // the enhanced free list's length from the head
	std::uint32_t lastChild;
	std::uint32_t headPrev;
};

// The enhanced function against the original for one instance, both from a fresh arena.
extern "C" void ScrCompareInit(unsigned char *image, const Rvas *rva, int inst, Compare *out)
{
	scrVarGlob_t *oglob = reinterpret_cast<scrVarGlob_t *>(image + rva->glob);
	Reset();
	reinterpret_cast<void(MS *)(scriptInstance_t)>(image + rva->init)(static_cast<scriptInstance_t>(inst));
	const std::size_t childAt = reinterpret_cast<unsigned char *>(oglob[inst].childVariableValue) - arena;
	std::memcpy(saved, arena, ARENA_SIZE);
	Reset();
	Scr_InitVariables(static_cast<scriptInstance_t>(inst));
	Compare c{};
	for (std::size_t i = 0; i < ARENA_SIZE; ++i)
	{
		if (arena[i] == saved[i])
			continue;
		const bool link = i >= childAt && i < childAt + STORE_VARIABLELIST_CHILD_SIZE * sizeof(ChildVariableValue) &&
		                  (i - childAt) % sizeof(ChildVariableValue) < 8;
		++(link ? c.linkBytes : c.otherBytes);
	}
	const ChildVariableValue *child = gScrVarGlob[inst].childVariableValue;
	for (std::uint32_t i = child[0].u.f.next; i != 0 && c.freeChildren <= STORE_VARIABLELIST_CHILD_SIZE; i = child[i].u.f.next)
		++c.freeChildren, c.lastChild = i;
	c.headPrev = child[0].u.f.prev;
	*out = c;
}

struct Stress
{
	std::uint32_t allocated;      // children the original handed out, in each of two rounds
	std::uint32_t distinct;       // of them, distinct and within the pool
	std::uint32_t above16Bits;    // of them, above 0xFFFF
	std::uint32_t reallocated;    // the second round, after freeing every one through the original
	std::uint32_t reallocDistinct;
	std::uint32_t freeAfter;      // the free list's length after freeing the second round
};

namespace
{
alignas(64) unsigned char seen[STORE_VARIABLELIST_CHILD_SIZE];
std::uint32_t got[STORE_VARIABLELIST_CHILD_SIZE];
}

// The enhanced pools put in the original's gScrVarGlob, then its GetNewVariableIndexInternal3 (and so its
// AllocChildVariable, both the free-list and the last-allocation paths) asked for every child, and its free path
// given them all back, twice.
extern "C" void ScrStress(unsigned char *image, const Rvas *rva, int inst, Stress *out)
{
	Reset();
	Scr_InitVariables(static_cast<scriptInstance_t>(inst));
	scrVarGlob_t *oglob = reinterpret_cast<scrVarGlob_t *>(image + rva->glob);
	oglob[inst] = gScrVarGlob[inst];
	reinterpret_cast<std::uint32_t *>(image + rva->lastAllocations)[inst] = 0;
	auto getNew = reinterpret_cast<unsigned int(MS *)(int, unsigned int, unsigned int, unsigned int *, unsigned int)>(
		image + rva->getNew);
	auto freeChild = reinterpret_cast<void(MS *)(int, ChildVariableValue *, unsigned int)>(image + rva->freeChild);
	const unsigned int count = STORE_VARIABLELIST_CHILD_SIZE - 1;
	Stress s{};
	for (int round = 0; round < 2; ++round)
	{
		std::memset(seen, 0, sizeof(seen));
		unsigned int bucket = 0, distinct = 0;
		for (unsigned int n = 0; n < count; ++n)
		{
			const unsigned int index = getNew(inst, 1, n & 0xFF, &bucket, (1u << 16) | n);
			got[n] = index;
			if (index != 0 && index < STORE_VARIABLELIST_CHILD_SIZE && !seen[index])
				seen[index] = 1, ++distinct;
			if (round == 0 && index > 0xFFFF)
				++s.above16Bits;
		}
		(round ? s.reallocated : s.allocated) = count;
		(round ? s.reallocDistinct : s.distinct) = distinct;
		// give them back in an order unlike the one they came in
		for (unsigned int n = 0; n < count; ++n)
		{
			const unsigned int index = got[(n * 7919u) % count];
			freeChild(inst, &gScrVarGlob[inst].childVariableValue[index], index);
		}
	}
	const ChildVariableValue *child = gScrVarGlob[inst].childVariableValue;
	for (std::uint32_t i = child[0].u.f.next; i != 0 && s.freeAfter <= STORE_VARIABLELIST_CHILD_SIZE; i = child[i].u.f.next)
		++s.freeAfter;
	*out = s;
}
