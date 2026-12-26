// clientscript/cscr_stringlist.cpp, Store string table. The high two status bits above the link
// distinguish a bucket's own entry from a displaced one. Entry zero heads the free list.
#pragma once
#ifdef T6_STORE
#include "universal/win_common.h"

constexpr CriticalSection CRITSECT_SCRIPT_STRING = (CriticalSection)0x1E;  // 1441FB858, s_criticalSection + 30 * 40

enum
{
	HASH_STAT_FREE = 0,
	HASH_STAT_MOVABLE = 0x10000,
	HASH_STAT_HEAD = 0x20000,
	HASH_STAT_MASK = 0x30000,
	HASH_NEXT_MASK = 0xFFFF,
};

struct HashEntry
{
	unsigned int status_next;
	union
	{
		unsigned int prev;
		unsigned int str;
	} u;
};
static_assert(sizeof(HashEntry) == 8 && __builtin_offsetof(HashEntry, u) == 4, "HashEntry");

struct scrStringGlob_t
{
	HashEntry *hashTable;
	bool inited;
	HashEntry *nextFreeEntry;
};
static_assert(__builtin_offsetof(scrStringGlob_t, inited) == 8, "scrStringGlob_t.inited");
static_assert(__builtin_offsetof(scrStringGlob_t, nextFreeEntry) == 16, "scrStringGlob_t.nextFreeEntry");
extern scrStringGlob_t gScrStringGlob;

unsigned int GetHashCode(const char *str, unsigned int len);
unsigned int SL_FindStringOfSize(const char *str, unsigned int len);
void SL_Shutdown();
#endif
