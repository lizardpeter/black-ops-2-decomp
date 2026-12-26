// verify_cscr_stringtable.py. Build chains from real collisions ("Aa" and "BB" have the same
// base-31 hash), and capture the entire hash table, string arena, free list and call trace.
#include "clientscript/cscr_internal_store.h"
#include "clientscript/cscr_stringtable_store.h"

#include <csetjmp>
#include <cstring>

#define MS __attribute__((ms_abi))

scrMemTreePub_t scrMemTreePub;
scrStringGlob_t gScrStringGlob;

namespace
{
constexpr unsigned int slots = 0xC000, bytes = 24 * 100;
HashEntry table[slots];
alignas(8) char arena[bytes];
char keys[4][512];
struct Result
{
	unsigned int id, initialized, revisit, entered, left, lockError, allocated, released, freedBytes, dump, error;
	HashEntry after[slots];
	char strings[bytes];
};
Result *out;
void *critical;
std::jmp_buf trap;

RefString *Entry(unsigned int id)
{
	return (RefString *)(arena + id * 24);
}
}  // namespace

void Sys_EnterCriticalSection(CriticalSection lock)
{
	out->lockError += lock != CRITSECT_SCRIPT_STRING;
	++out->entered;
}
void Sys_LeaveCriticalSection(CriticalSection lock)
{
	out->lockError += lock != CRITSECT_SCRIPT_STRING;
	++out->left;
}
unsigned int MT_AllocIndex(int size)
{
	out->allocated = size;
	return 68;
}
void MT_FreeIndex(unsigned int id, int size)
{
	out->released = id;
	out->freedBytes = size;
}
void Scr_DumpScriptVariables(scriptInstance_t inst) { out->dump = inst + 1; }
void Com_Error(errorParm_t code, const char *fmt, ...)
{
	out->error = code == ERR_DROP && !std::strcmp(fmt, "\x15" "exceeded maximum number of script strings\n") ? 1 : 2;
	std::longjmp(trap, 1);
}

extern "C" MS void EnterHook(void *lock)
{
	out->lockError += lock != critical;
	++out->entered;
}
extern "C" MS void LeaveHook(void *lock)
{
	out->lockError += lock != critical;
	++out->left;
}
extern "C" MS unsigned int AllocHook(int size) { return MT_AllocIndex(size); }
extern "C" MS void FreeHook(unsigned int id, int size) { MT_FreeIndex(id, size); }
extern "C" MS void DumpHook(scriptInstance_t inst) { Scr_DumpScriptVariables(inst); }
extern "C" MS void ErrorHook(errorParm_t code, const char *fmt) { Com_Error(code, fmt); }
extern "C" MS int CompareHook(const void *a, const void *b, __SIZE_TYPE__ len) { return std::memcmp(a, b, len); }
extern "C" MS void *CopyHook(void *a, const void *b, __SIZE_TYPE__ len) { return std::memcpy(a, b, len); }

extern "C" void TableRun(unsigned char *base, unsigned int *rva, int op, int count, int target, unsigned int len,
                         unsigned int user, int flags, Result *result)
{
	out = result;
	critical = base ? base + rva[8] : nullptr;
	scrStringGlob_t &g = base ? *(scrStringGlob_t *)(base + rva[6]) : gScrStringGlob;
	(base ? (scrMemTreePub_t *)(base + rva[7]) : &scrMemTreePub)->mt_buffer = arena;
	g.hashTable = table;
	g.nextFreeEntry = nullptr;
	g.inited = true;
	std::memset(table, 0, sizeof(table));
	std::memset(arena, 0xCD, sizeof(arena));
	for (int i = 0; i < 4; ++i)
	{
		std::memset(keys[i], 'X', sizeof(keys[i]));
		std::memcpy(keys[i], i & 1 ? "BB" : "Aa", 2);
		std::memcpy(keys[i] + 2, i & 2 ? "BB" : "Aa", 2);
		if (len)
			keys[i][len - 1] = 0;
		if (flags & 4)
			keys[i][0] = (char)0xED;
	}
	const char *key = keys[target];
	unsigned int hash = GetHashCode(key, len);
	if (!(flags & 1))
	{
		table[0].status_next = 13;
		table[0].u.prev = 15;
		table[13].status_next = 15;
		table[15].u.prev = 13;
	}
	if (!count)
	{
		table[13].status_next = hash;
		table[hash].u.prev = 13;
		table[hash].status_next = 15;
		table[15].u.prev = hash;
	}
	else if (count < 0)
	{
		// A different bucket has borrowed this slot. Inserting a new head relocates its occupant.
		table[hash] = {HASH_STAT_MOVABLE | 16, {1}};
		table[16] = {HASH_STAT_MOVABLE | 18, {18}};
		table[18] = {HASH_STAT_HEAD | hash, {35}};
	}
	else
	{
		unsigned int chain[3] = {hash, 20, 21};
		for (int i = 0; i < count; ++i)
		{
			unsigned int index = chain[i], id = 1 + i * 18;
			table[index].status_next = (i ? HASH_STAT_MOVABLE : HASH_STAT_HEAD) | chain[(i + 1) % count];
			table[index].u.str = id;
			auto *ref = Entry(id);
			ref->u.s.refCount = (op == 5 && i == target && !(flags & 2)) ? 0 : 2;
			ref->u.s.byteLen = (unsigned char)(len + ((flags & 8) ? 1 : 0));
			ref->u.s.user = 2;
			std::memcpy(ref->str, keys[i], len);
		}
	}
	void *fn = base ? base + rva[op] : nullptr;
	if (!setjmp(trap))
	{
		switch (op)
		{
		case 0:
		{
			const char *text = fn ? ((const char *(MS *)(unsigned int))fn)(target) : SL_ConvertToString(target);
			out->id = text ? text - arena : 0;
			break;
		}
		case 1:
			out->id = fn ? ((unsigned int(MS *)(const char *, unsigned int))fn)(key, len) : GetHashCode(key, len);
			break;
		case 2:
			if (fn)
				((void(MS *)())fn)();
			else
				SL_Shutdown();
			break;
		case 3:
			out->id = fn ? ((unsigned int(MS *)(const char *, unsigned int))fn)(key, len)
			             : SL_FindStringOfSize(key, len);
			break;
		case 4:
			out->id = fn ? ((unsigned int(MS *)(const char *, unsigned int, unsigned int))fn)(key, user, len)
			             : SL_GetStringOfSize(key, user, len);
			break;
		case 5:
		{
			unsigned int id = 1 + target * 18;
			if (fn)
				((void(MS *)(unsigned int, RefString *, unsigned int))fn)(id, Entry(id), len);
			else
				SL_FreeString(id, Entry(id), len);
			break;
		}
		}
	}
	out->initialized = g.inited;
	out->revisit = g.nextFreeEntry ? g.nextFreeEntry - table : 0;
	std::memcpy(out->after, table, sizeof(table));
	std::memcpy(out->strings, arena, sizeof(arena));
}
