// sound/snd_bank.cpp, Store x64. Fields from the server PDB, offsets from the Store accesses.
#pragma once
#ifdef T6_STORE
struct SndPatch;
struct SndAlias
{
	const char *name;
	unsigned int id;
	const char *subtitle;
	const char *secondaryname;
	unsigned int assetId;
	const char *assetFileName;
	unsigned int flags0;
	char unknown[0x6E - 0x34];
	unsigned char minPriorityThreshold;
	unsigned char maxPriorityThreshold;
	unsigned char probability;
	unsigned char occlusionLevel;
	unsigned char minPriority;
	unsigned char maxPriority;
	unsigned char pan;
	unsigned char limitCount;
	unsigned char entityLimitCount;
	unsigned char duckGroup;
};
struct SndAliasList
{
	const char *name;
	unsigned int id;
	SndAlias *head;
	int count;
	int sequence;
};
struct SndIndexEntry
{
	unsigned short value;
	unsigned short next;
};
struct SndRadverb
{
	char name[32];
	unsigned int id;
	char unknown[0x64 - 0x24];
};
struct SndDuck
{
	char name[32];
	unsigned int id;
	char unknown[0x58 - 0x24];
};
enum SndBankState : int
{
	SND_BANK_STATE_READY_TO_USE = 7
};
struct SndBank
{
	const char *name;
	unsigned int aliasCount;
	SndAliasList *alias;
	SndIndexEntry *aliasIndex;
	unsigned int radverbCount;
	SndRadverb *radverbs;
	unsigned int duckCount;
	SndDuck *ducks;
	char unknown[0x12D0 - 0x40];
	SndBankState state;
};
struct SndAliasLookupNode
{
	unsigned int id;
	SndAliasList *list;
};
struct SndAliasLookupCache
{
	SndAliasLookupNode cache[1024];
};
struct SndBankGlobals
{
	char unknown[0x50810];
	unsigned int bankCount;
	unsigned int patchCount;
	SndBank *banks[32];
	SndPatch *patches[8];
	void *blockingEvent;
	bool blockingEventInit;
	bool blockingSuccess;
	bool loadGate;
	char unknown2[0x6D500 - 0x50963];
	SndAliasLookupCache aliasCache;
	unsigned int missingAliasCache[1024];
	unsigned int aliasCacheHit;
	unsigned int aliasCacheMiss;
	unsigned int aliasCacheCollision;
};
static_assert(sizeof(SndAlias) == 0x78 && __builtin_offsetof(SndAlias, assetId) == 0x20 &&
              __builtin_offsetof(SndAlias, flags0) == 0x30 && __builtin_offsetof(SndAlias, minPriorityThreshold) == 0x6E &&
              __builtin_offsetof(SndAlias, maxPriorityThreshold) == 0x6F &&
              __builtin_offsetof(SndAlias, minPriority) == 0x72 && __builtin_offsetof(SndAlias, maxPriority) == 0x73, "SndAlias");
static_assert(sizeof(SndAliasList) == 0x20 && __builtin_offsetof(SndAliasList, id) == 8 &&
              __builtin_offsetof(SndAliasList, head) == 0x10 && __builtin_offsetof(SndAliasList, count) == 0x18, "SndAliasList");
static_assert(sizeof(SndIndexEntry) == 4 && __builtin_offsetof(SndIndexEntry, next) == 2, "SndIndexEntry");
static_assert(sizeof(SndRadverb) == 0x64 && __builtin_offsetof(SndRadverb, id) == 0x20, "SndRadverb");
static_assert(sizeof(SndDuck) == 0x58 && __builtin_offsetof(SndDuck, id) == 0x20, "SndDuck");
static_assert(__builtin_offsetof(SndBank, aliasCount) == 8 && __builtin_offsetof(SndBank, alias) == 0x10 &&
              __builtin_offsetof(SndBank, aliasIndex) == 0x18 && __builtin_offsetof(SndBank, radverbCount) == 0x20 &&
              __builtin_offsetof(SndBank, radverbs) == 0x28 && __builtin_offsetof(SndBank, duckCount) == 0x30 &&
              __builtin_offsetof(SndBank, ducks) == 0x38 && __builtin_offsetof(SndBank, state) == 0x12D0, "SndBank");
static_assert(sizeof(SndAliasLookupNode) == 16 && __builtin_offsetof(SndAliasLookupNode, list) == 8, "SndAliasLookupNode");
static_assert(__builtin_offsetof(SndBankGlobals, bankCount) == 0x50810 &&
              __builtin_offsetof(SndBankGlobals, banks) == 0x50818 &&
              __builtin_offsetof(SndBankGlobals, patches) == 0x50918 &&
              __builtin_offsetof(SndBankGlobals, loadGate) == 0x50962 &&
              __builtin_offsetof(SndBankGlobals, aliasCache) == 0x6D500 &&
              __builtin_offsetof(SndBankGlobals, missingAliasCache) == 0x71500 &&
              __builtin_offsetof(SndBankGlobals, aliasCacheHit) == 0x72500 &&
              __builtin_offsetof(SndBankGlobals, aliasCacheMiss) == 0x72504 &&
              __builtin_offsetof(SndBankGlobals, aliasCacheCollision) == 0x72508, "SndBankGlobals");
extern SndBankGlobals g_sb;
void SNDL_AddBank(SndBank *bank);
unsigned int SND_AliasCount();
SndAliasList *SND_BankAliasLookup(unsigned int id);
SndAliasList *SND_BankAliasLookupCache(unsigned int id);
unsigned int SND_FindAliasId(const char *name);
SndAliasList *SND_FindAlias(const char *name);
const SndDuck *SND_GetDuckById(unsigned int id);
const SndRadverb *SND_GetRadverb(unsigned int id);
void *SND_FindRowRadverb(unsigned int id);
#endif
