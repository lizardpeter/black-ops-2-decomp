// sound/snd_bank.cpp. Server addresses and lines, then Store MP addresses.
#ifdef T6_STORE
#include "sound/snd_bank_store.h"

#include <string.h>

#include "gfx_d3d/r_dx.h"
#include "sound/snd_public_async_store.h"

extern CRITICAL_SECTION store_sndBankCritSect;  // name made up: CRITSECT_SOUND_BANK
extern unsigned int g_snd_defaultHash;         // name made up: g_snd.defaultHash
void SND_PatchApply(const SndPatch *patch);

// 008B6180:812 (140561F90)
void SNDL_AddBank(SndBank *bank)
{
	g_sb.loadGate = true;
	EnterCriticalSection(&store_sndBankCritSect);
	if (!g_sb.bankCount)
		memset(g_sb.banks, 0, sizeof(g_sb.banks));
	// B0700: the Store code trusts bankCount and increments it only after dropping the lock.
	g_sb.banks[g_sb.bankCount] = bank;
	for (const SndPatch *patch : g_sb.patches)
		if (patch)
			SND_PatchApply(patch);
	LeaveCriticalSection(&store_sndBankCritSect);
	++g_sb.bankCount;
}

// 008B4CD0:1028 (140562230)
unsigned int SND_AliasCount()
{
	EnterCriticalSection(&store_sndBankCritSect);
	unsigned int count = 0;
	for (const SndBank *bank : g_sb.banks)
		if (bank)
			count += bank->aliasCount;
	LeaveCriticalSection(&store_sndBankCritSect);
	return count;
}

// 008B4DA0:1088 (140562440), with SND_FindInIndex inlined
SndAliasList *SND_BankAliasLookup(unsigned int id)
{
	EnterCriticalSection(&store_sndBankCritSect);
	SndAliasList *result = nullptr;
	for (unsigned int i = g_sb.bankCount; i && !result; --i)
	{
		const SndBank *bank = g_sb.banks[i - 1];
		if (!bank->aliasCount)
			continue;
		// B0701: the collision chain is trusted. Only 0xFFFF terminates a miss.
		for (unsigned int index = id % bank->aliasCount; index != 0xFFFF; )
		{
			const SndIndexEntry &entry = bank->aliasIndex[index];
			SndAliasList *list = &bank->alias[entry.value];
			if (list->id == id)
			{
				if (bank->state == SND_BANK_STATE_READY_TO_USE || (list->head->flags0 & 0x18000) == 0x10000)
					result = list;
				break;
			}
			index = entry.next;
		}
	}
	LeaveCriticalSection(&store_sndBankCritSect);
	return result;
}

// 008B4ED0:1118 (140562520)
SndAliasList *SND_BankAliasLookupCache(unsigned int id)
{
	if (!id)
		return nullptr;
	const unsigned int index = id & 0x3FF;
	SndAliasLookupNode &node = g_sb.aliasCache.cache[index];
	if (node.id == id)
	{
		++g_sb.aliasCacheHit;
		return node.list;
	}
	if (node.id)
		++g_sb.aliasCacheCollision;
	++g_sb.aliasCacheMiss;
	if (g_sb.missingAliasCache[index] == id)
		return nullptr;
	SndAliasList *list = SND_BankAliasLookup(id);
	if (list)
	{
		node.list = list;
		node.id = id;
	}
	else
		g_sb.missingAliasCache[index] = id;
	return list;
}

// 008B6720:1177 (1405625C0), with SND_FindAliasFromId inlined
SndAliasList *SND_FindAlias(const char *name)
{
	if (!g_snd_init || !name || !*name)
		return nullptr;
	const unsigned int id = SND_FindAliasId(name);
	if (!g_snd_init || !id)
		return nullptr;
	SndAliasList *list = SND_BankAliasLookup(id);
	return list && list->count ? list : nullptr;
}

// The same reverse search occurs in SND_FindRowRadverb and SND_GetRadverb.
static SndRadverb *FindRadverbInBanks(unsigned int id)
{
	for (unsigned int i = g_sb.bankCount; i; --i)
	{
		const SndBank *bank = g_sb.banks[i - 1];
		if (bank)
			for (unsigned int j = 0; j < bank->radverbCount; ++j)
				if (bank->radverbs[j].id == id)
					return &bank->radverbs[j];
	}
	return nullptr;
}

// 008B5100:1378 (1405627C0)
const SndRadverb *SND_GetRadverb(unsigned int id)
{
	EnterCriticalSection(&store_sndBankCritSect);
	const SndRadverb *result = FindRadverbInBanks(id);
	if (!result && id != g_snd_defaultHash)
		result = SND_GetRadverb(g_snd_defaultHash);
	LeaveCriticalSection(&store_sndBankCritSect);
	return result;
}

// 008B52B0:1413 (140562880)
const SndDuck *SND_GetDuckById(unsigned int id)
{
	EnterCriticalSection(&store_sndBankCritSect);
	const SndDuck *result = nullptr;
	for (unsigned int i = g_sb.bankCount; i && !result; --i)
	{
		const SndBank *bank = g_sb.banks[i - 1];
		if (bank)
			for (unsigned int j = 0; j < bank->duckCount; ++j)
				if (bank->ducks[j].id == id)
				{
					result = &bank->ducks[j];
					break;
				}
	}
	LeaveCriticalSection(&store_sndBankCritSect);
	return result;
}

// 008B5390:1559 (140562A60)
void *SND_FindRowRadverb(unsigned int id)
{
	EnterCriticalSection(&store_sndBankCritSect);
	SndRadverb *result = FindRadverbInBanks(id);
	LeaveCriticalSection(&store_sndBankCritSect);
	return result;
}
#endif
