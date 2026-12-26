// sound/snd_bank.cpp. Server addresses and lines, then Store MP addresses.
#ifdef T6_STORE
#include "sound/snd_bank_store.h"

#include <stdlib.h>
#include <string.h>

#include "gfx_d3d/r_dx.h"
#include "sound/snd_public_async_store.h"

extern CRITICAL_SECTION store_sndBankCritSect;  // name made up: CRITSECT_SOUND_BANK
extern unsigned int g_snd_defaultHash;         // name made up: g_snd.defaultHash
void SND_PatchApply(const SndPatch *patch);

// snd_asset_bank.cpp 008B4100:239 (140561610)
unsigned int SND_AssetBankGetFrameRate(const SndAssetBankEntry *entry)
{
	static const unsigned int rates[] = {8000, 12000, 16000, 24000, 32000, 44100, 48000, 96000, 192000};
	return entry->frameRateIndex < 9 ? rates[entry->frameRateIndex] : 0;
}

// snd_asset_bank.cpp 008B4060:206, inlined in both Store searches
static bool SND_AssetBankFindEntry(unsigned int id, SndAssetBankEntry *entries, unsigned int count,
                                   SndAssetBankEntry **entry)
{
	int low = 0;
	int high = static_cast<int>(count - 1);
	while (low <= high)
	{
		const int mid = (low + high) / 2;
		if (entries[mid].id < id)
			low = mid + 1;
		else if (entries[mid].id > id)
			high = mid - 1;
		else
		{
			*entry = &entries[mid];
			return true;
		}
	}
	return false;
}

// 008B48A0:674 (140561E70)
bool SND_AssetBankFindEntry(unsigned int id, SndAssetBankEntry **entry, int *fileHandle, bool streamed)
{
	EnterCriticalSection(&store_sndBankCritSect);
	for (const SndBank *bank : g_sb.banks)
	{
		if (!bank)
			continue;
		const SndRuntimeAssetBank &assets = streamed ? bank->streamAssetBank : bank->loadAssetBank;
		if (assets.indicesLoaded &&
		    SND_AssetBankFindEntry(id, &g_sb.bankEntries[assets.entryOffset], assets.header.entryCount, entry))
		{
			if (fileHandle)
				*fileHandle = assets.fileHandle;
			LeaveCriticalSection(&store_sndBankCritSect);
			return true;
		}
	}
	LeaveCriticalSection(&store_sndBankCritSect);
	return false;
}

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

// 008B4980:719, inlined in SND_GetPlaybackTime
static bool SND_AssetBankFindLoaded(unsigned int id, SndAssetBankEntry **entry, void **data)
{
	EnterCriticalSection(&store_sndBankCritSect);
	for (const SndBank *bank : g_sb.banks)
	{
		if (!bank || !bank->loadedAssets.entryCount)
			continue;
		const SndLoadedAssets &loaded = bank->loadedAssets;
		if (SND_AssetBankFindEntry(id, loaded.entries, loaded.entryCount, entry) && (*entry)->offset != 0xFFFFFFFF)
		{
			if (data)
				*data = loaded.data + (*entry)->offset;
			LeaveCriticalSection(&store_sndBankCritSect);
			return true;
		}
	}
	LeaveCriticalSection(&store_sndBankCritSect);
	return false;
}

// 008B42A0:161, inlined. B0712: the server's 2048-entry queue assertion is absent from Store.
static void SND_AddAssetToLoad(int bankFileId, unsigned int assetId, unsigned int fileOffset, unsigned int size,
                               void *destination, unsigned int memoryOffset, SndBank *bank)
{
	SndAssetToLoad &load = g_sb.assetLoadQueue[g_sb.assetLoadIndex];
	load.bankFileId = bankFileId;
	load.fileOffset = static_cast<int>(fileOffset);
	load.size = static_cast<int>(size);
	load.destination = destination;
	load.assetId = assetId;
	load.memoryOffset = memoryOffset;
	load.bank = bank;
	load.loadId = g_sb.assetLoadId++;
	load.streamRequestId = -1;
	load.state = SND_LOAD_READY;
	++g_sb.assetLoadIndex;
}

// 008B5E80:519 (140561A00)
void SND_EnqueueLoadedAssets(SndBank *bank)
{
	SndLoadedAssets &loaded = bank->loadedAssets;
	loaded.loadedCount = 0;
	unsigned int count = 0;
	unsigned int dataSize = 0;
	for (unsigned int i = 0; i < bank->aliasCount; ++i)
	{
		const SndAliasList &list = bank->alias[i];
		for (int j = 0; j < list.count; ++j)
		{
			const SndAlias &alias = list.head[j];
			if (!alias.assetId || (alias.flags0 & 0x10000))
				continue;
			SndAssetBankEntry *entry;
			void *otherData = nullptr;
			SND_AssetBankFindLoaded(alias.assetId, &entry, &otherData);
			unsigned int index = 0;
			while (index < count && loaded.entries[index].id != alias.assetId)
				++index;
			if (index < count || otherData)
				continue;
			int file;
			if (!SND_AssetBankFindEntry(alias.assetId, &entry, &file, false))
			{
				// B0713: a miss searches the same load banks again, ignoring the result.
				SND_AssetBankFindEntry(alias.assetId, &entry, nullptr, false);
				continue;
			}
			// B0712: the totals advance even when the destination was too small for this asset.
			if (count < loaded.entryCount && dataSize + entry->size <= loaded.dataSize)
			{
				if (dataSize > loaded.dataSize)
					break;
				loaded.entries[count] = *entry;
				SND_AddAssetToLoad(file, entry->id, entry->offset, entry->size, loaded.data + dataSize, dataSize, bank);
				loaded.entries[count].offset = dataSize;
			}
			++count;
			dataSize += entry->size;
		}
	}
	loaded.entryCount = count;
	loaded.dataSize = dataSize;
	qsort(loaded.entries, loaded.entryCount, sizeof(*loaded.entries), SND_EntryCompare);
}

// CoDMPServer_s_PC 007B6760:2264 (140563A00), inlined in CoDMPServer_PC SND_LoadSoundsWait.
bool SND_HasLoadingBanks()
{
	return g_snd_init && !g_snd_bankUpdateStatus;
}

// 008B4FE0:1311 (140562610)
int SND_GetPlaybackTime(const char *name)
{
	const unsigned int id = SND_FindAliasId(name);
	const SndAliasList *list = id ? SND_BankAliasLookup(id) : nullptr;
	if (!list)
		return -1;
	int longest = -1;
	// B0702: only the first 64 variants are considered. A zero asset id discards even a previous hit.
	for (unsigned int i = 0; i < static_cast<unsigned int>(list->count) && i < 64; ++i)
	{
		if (!i && !list->head)
			continue;
		const unsigned int assetId = list->head[i].assetId;
		if (!assetId)
			return 0;
		SndAssetBankEntry *entry = nullptr;
		int fileHandle;
		const bool streamed = SND_AssetBankFindEntry(assetId, &entry, &fileHandle, true);
		if (!streamed && !SND_AssetBankFindLoaded(assetId, &entry, nullptr))
			continue;
		// B0703: the original multiplies in 32 bits and does not guard a zero frame rate.
		const unsigned int ms = entry->frameCount * 1000u / SND_AssetBankGetFrameRate(entry);
		const int duration = static_cast<int>(ms + (streamed ? 500 : 250));
		if (duration > longest)
			longest = duration;
	}
	return longest;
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
