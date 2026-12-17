// Replay probe: clientscript/cscr_variable.cpp's Store Scr_InitVariables against the Store MP and ZM originals.
// verify_cscr_variable.py drives it. Both sides allocate from one arena, filled with a pattern before each run, and
// the result is each pool's offset in the arena, a hash of the whole arena and both instances' gScrVarGlob and
// gScrVarPub entries, and the child free list as AllocChildVariable would walk it from the head.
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
std::size_t used;

void *Allocate(unsigned int size, unsigned int alignment)
{
	used = (used + alignment - 1) & ~static_cast<std::size_t>(alignment - 1);
	void *p = arena + used;
	used += size;
	return p;
}

std::uint64_t Hash(const void *data, std::size_t n, std::uint64_t h = 1469598103934665603ull)
{
	const unsigned char *p = static_cast<const unsigned char *>(data);
	for (std::size_t i = 0; i < n; ++i)
		h = (h ^ p[i]) * 1099511628211ull;
	return h;
}

std::uint64_t Offset(const void *p)
{
	return p ? static_cast<std::uint64_t>(static_cast<const unsigned char *>(p) - arena) : ~0ull;
}
}  // namespace

void *Scr_AllocVariablePool(unsigned int size, unsigned int alignment) { return Allocate(size, alignment); }

extern "C" MS void *ScrVariablePoolHook(unsigned int size, unsigned int alignment) { return Allocate(size, alignment); }

// the original's memset import
extern "C" MS void *ScrMemsetHook(void *dest, int value, std::size_t n) { return std::memset(dest, value, n); }

struct Result
{
	std::uint64_t offsets[6];   // the inst's four pools and two save maps
	std::uint64_t arenaHash;
	std::uint64_t globalsHash;  // both instances' scrVarGlob_t and scrVarPub_t, pointers as arena offsets
	std::uint32_t freeChildren; // the child free list's length from the head
	std::uint32_t freeObjects;
	std::uint32_t lastChild;    // the last entry on it
	std::uint32_t pad;
};

// image: the mapped original (null for the reconstruction); glob, pub: its gScrVarGlob and gScrVarPub RVAs.
extern "C" void ScrInitVariablesRun(unsigned char *image, std::uint64_t initRva, std::uint64_t globRva,
                                    std::uint64_t pubRva, int inst, Result *out)
{
	std::memset(arena, 0xCD, ARENA_SIZE);
	used = 0;
	scrVarGlob_t *glob = image ? reinterpret_cast<scrVarGlob_t *>(image + globRva) : gScrVarGlob;
	scrVarPub_t *pub = image ? reinterpret_cast<scrVarPub_t *>(image + pubRva) : gScrVarPub;
	std::memset(glob, 0x5A, sizeof(scrVarGlob_t) * SCRIPT_INSTANCE_MAX);
	std::memset(pub, 0x5A, sizeof(scrVarPub_t) * SCRIPT_INSTANCE_MAX);
	if (image)
		reinterpret_cast<void(MS *)(scriptInstance_t)>(image + initRva)(static_cast<scriptInstance_t>(inst));
	else
		Scr_InitVariables(static_cast<scriptInstance_t>(inst));

	Result r{};
	const scrVarGlob_t &g = glob[inst];
	r.offsets[0] = Offset(g.objectVariableValue);
	r.offsets[1] = Offset(g.objectVariableChildren);
	r.offsets[2] = Offset(g.childVariableBucket);
	r.offsets[3] = Offset(g.childVariableValue);
	r.offsets[4] = Offset(pub[inst].saveIdMap);
	r.offsets[5] = Offset(pub[inst].saveIdMapRev);
	r.arenaHash = Hash(arena, ARENA_SIZE);
	std::uint64_t h = 1469598103934665603ull;
	for (int i = 0; i < SCRIPT_INSTANCE_MAX; ++i)
	{
		scrVarGlob_t gl = glob[i];
		scrVarPub_t pb = pub[i];
		if (i == inst)
		{
			gl.objectVariableValue = nullptr, gl.objectVariableChildren = nullptr;
			gl.childVariableBucket = nullptr, gl.childVariableValue = nullptr;
			pb.saveIdMap = nullptr, pb.saveIdMapRev = nullptr;
		}
		h = Hash(&gl, sizeof(gl), h);
		h = Hash(&pb, sizeof(pb), h);
	}
	r.globalsHash = h;
	for (std::uint32_t i = g.childVariableValue[0].u.f.next; i != 0 && r.freeChildren <= STORE_VARIABLELIST_CHILD_SIZE;
	     i = g.childVariableValue[i].u.f.next)
		++r.freeChildren, r.lastChild = i;
	for (std::uint32_t i = g.objectVariableValue[0].u.f.next; i != 0 && r.freeObjects <= STORE_VARIABLELIST_PARENT_SIZE;
	     i = g.objectVariableValue[i].u.f.next)
		++r.freeObjects;
	*out = r;
}
