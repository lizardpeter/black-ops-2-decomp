// Native replay of the Store frame-rate switch, queue comparisons, callbacks and TOC checks.
#include "sound/snd_bank_store.h"
#include "sound/snd_public_async_store.h"
#include <windows.h>
#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))

extern "C" int rates(unsigned int (MS *original)(const SndAssetBankEntry *))
{
	SndAssetBankEntry entry = {};
	for (unsigned int i = 0; i < 256; ++i)
	{
		entry.frameRateIndex = static_cast<unsigned char>(i);
		if (original(&entry) != SND_AssetBankGetFrameRate(&entry))
			return static_cast<int>(i + 1);
	}
	return 0;
}

SndBankGlobals g_sb;

using Compare = int (MS *)(const void *, const void *);
using Callback = void (MS *)(int, stream_status, unsigned int, void *);

extern "C" int comparators(Compare entries, Compare loads)
{
	const unsigned int ids[] = {0, 1, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF};
	for (unsigned int i : ids)
		for (unsigned int j : ids)
		{
			SndAssetBankEntry a = {}, b = {};
			a.id = i;
			b.id = j;
			if (entries(&a, &b) != SND_EntryCompare(&a, &b))
				return 1;
		}
	const int values[] = {-2147483647 - 1, -1, 0, 1, 2147483647};
	for (int i = 0; i < 100; ++i)
		for (int j = 0; j < 100; ++j)
		{
			SndAssetToLoad a = {}, b = {};
			a.state = static_cast<SndLoadState>(i / 25);
			b.state = static_cast<SndLoadState>(j / 25);
			a.bankFileId = values[i / 5 % 5];
			b.bankFileId = values[j / 5 % 5];
			a.fileOffset = values[i % 5];
			b.fileOffset = values[j % 5];
			a.size = 512;
			if (loads(&a, &b) != SND_CompareAssetLoads(&a, &b))
				return 2;
		}
	return 0;
}

extern "C" int callbacks(Callback asset, Callback bank)
{
	for (int i = -1; i <= STREAM_STATUS_COUNT; ++i)
		for (int state = 0; state < 4; ++state)
		{
			const auto status = static_cast<stream_status>(i);
			SndAssetToLoad a = {};
			a.state = static_cast<SndLoadState>(state);
			SndAssetToLoad b;
			std::memcpy(&b, &a, sizeof(a));
			asset(7, status, 0x1000, &a);
			SND_LoadAssetCallback(7, status, 0x1000, &b);
			if (std::memcmp(&a, &b, sizeof(a)))
				return 1;
			SndBank x = {};
			x.pendingIo = (state & 1) != 0;
			x.ioError = (state & 2) != 0;
			SndBank y;
			std::memcpy(&y, &x, sizeof(x));
			bank(7, status, 0x1000, &x);
			SND_BankReadCallback(7, status, 0x1000, &y);
			if (std::memcmp(&x, &y, sizeof(x)))
				return 2;
		}
	return 0;
}

extern "C" int queue(SndBankGlobals *sb, SndAssetToLoad *(MS *next)())
{
	const unsigned int counts[] = {0, 1, 99, 2047, 2048};
	for (unsigned int count : counts)
		for (unsigned int ready : counts)
		{
			sb->assetLoadIndex = g_sb.assetLoadIndex = count;
			for (unsigned int i = 0; i < 2048; ++i)
				sb->assetLoadQueue[i].state = g_sb.assetLoadQueue[i].state =
				    i >= ready ? SND_LOAD_READY : static_cast<SndLoadState>(i % 3);
			const auto *a = next();
			const auto *b = SND_FindNextAssetToLoad();
			if ((a ? a - sb->assetLoadQueue : -1) != (b ? b - g_sb.assetLoadQueue : -1))
				return 1;
		}
	return 0;
}

static Compare originalCompare;

static int bridge(const void *a, const void *b)
{
	return originalCompare(a, b);
}

extern "C" MS void sort_entries(void *rows, size_t count, size_t stride, Compare compare)
{
	originalCompare = compare;
	std::qsort(rows, count, stride, bridge);
}

extern "C" int toc(SndBankGlobals *sb, bool (MS *check)(SndBank *, SndRuntimeAssetBank *))
{
	const long long sizes[] = {-1, 0, 100, 101, 149, 150, 0x100000000LL};
	const unsigned int counts[] = {0, 1, 2, 3};
	for (long long size : sizes)
		for (unsigned int count : counts)
			for (int flags = 0; flags < 4; ++flags)
			{
				SndRuntimeAssetBank a = {};
				a.filename[0] = flags & 1 ? 'z' : 0;
				a.indicesLoaded = (flags & 2) != 0;
				a.entryOffset = 13;
				a.header.entryCount = count;
				a.header.fileSize = size;
				SndRuntimeAssetBank b = a;
				const SndAssetBankEntry input[] = {
				    {0xFFFFFFFF, 100, 75, 0, 0, 0, 0, 0},
				    {0, 1, 100, 0, 0, 0, 0, 0},
				    {1, 5, 149, 0, 0, 0, 0, 0}
				};
				auto *left = &sb->bankEntries[a.entryOffset];
				auto *right = &g_sb.bankEntries[b.entryOffset];
				std::memcpy(left, input, sizeof(input));
				std::memcpy(right, input, sizeof(input));
				if (check(nullptr, &a) != SND_TocCheck(nullptr, &b) ||
				    std::memcmp(&a, &b, sizeof(a)) || std::memcmp(left, right, sizeof(input)))
					return 1;
			}
	return 0;
}

int g_snd_init;
bool g_snd_bankUpdateStatus;
CRITICAL_SECTION store_sndBankCritSect;
static unsigned int lockTrace;
static void *originalLock;

extern "C" void EnterCriticalSection(LPCRITICAL_SECTION lock)
{
	lockTrace = 31 * lockTrace + (lock == &store_sndBankCritSect ? 1 : 3);
}

extern "C" void LeaveCriticalSection(LPCRITICAL_SECTION lock)
{
	lockTrace = 31 * lockTrace + (lock == &store_sndBankCritSect ? 2 : 4);
}

extern "C" MS void enter_hook(void *lock) { lockTrace = 31 * lockTrace + (lock == originalLock ? 1 : 3); }
extern "C" MS void leave_hook(void *lock) { lockTrace = 31 * lockTrace + (lock == originalLock ? 2 : 4); }

extern "C" int loading(int *init, bool *status, bool (MS *original)())
{
	for (int i = -1; i <= 1; ++i)
		for (int j = 0; j < 2; ++j)
		{
			*init = g_snd_init = i;
			*status = g_snd_bankUpdateStatus = j != 0;
			if (original() != SND_HasLoadingBanks())
				return 1;
		}
	return 0;
}

extern "C" int enqueue(SndBankGlobals *sb, void *lock, void (MS *original)(SndBank *))
{
	originalLock = lock;
	SndBank donor = {}, bank = {};
	char data[512] = {};
	SndAssetBankEntry entries[8] = {};
	SndAlias aliases[6] = {};
	SndAliasList lists[2] = {};
	lists[0].head = aliases;
	lists[0].count = 3;
	lists[1].head = aliases + 3;
	lists[1].count = 3;
	bank.alias = lists;
	const unsigned int ids[] = {90, 1, 90, 0, 100, 4};
	for (int i = 0; i < 6; ++i)
		aliases[i].assetId = ids[i];
	donor.loadAssetBank.header.entryCount = 3;
	donor.loadAssetBank.entryOffset = 7;
	donor.loadAssetBank.fileHandle = 30;
	donor.loadedAssets.data = data;
	donor.loadedAssets.entryCount = 1;
	SndAssetBankEntry existing = {};
	existing.id = 4;
	donor.loadedAssets.entries = &existing;
	const SndAssetBankEntry source[] = {
	    {1, 16, 500, 100, 5, 1, 0, 1}, {4, 6, 300, 180, 2, 2, 0, 8}, {90, 7, 200, 200, 1, 1, 1, 7}
	};
	std::memcpy(&sb->bankEntries[7], source, sizeof(source));
	std::memcpy(&g_sb.bankEntries[7], source, sizeof(source));
	sb->banks[31] = g_sb.banks[31] = &donor;
	for (int flags = 0; flags < 256; ++flags)
	{
		existing.offset = flags & 1 ? 0xFFFFFFFF : 0;
		donor.loadAssetBank.indicesLoaded = flags & 2;
		aliases[0].flags0 = (flags & 12) << 13;
		bank.aliasCount = flags & 16 ? 1 : 2;
		const unsigned int start = flags & 32 ? 2040 : 0;
		// Keep physical storage large enough to observe the original's totals even with a short logical capacity.
		SndLoadedAssets input = {};
		input.loadedCount = 3;
		input.entryCount = flags & 64 ? 1 : 8;
		input.dataSize = flags & 128 ? 5 : sizeof(data);
		input.entries = entries;
		input.data = data;
		sb->assetLoadIndex = g_sb.assetLoadIndex = start;
		sb->assetLoadId = g_sb.assetLoadId = 0xFFFFFFFF;
		std::memset(&sb->assetLoadQueue[start], 0xCC, 8 * sizeof(SndAssetToLoad));
		std::memset(&g_sb.assetLoadQueue[start], 0xCC, 8 * sizeof(SndAssetToLoad));
		std::memset(entries, 0, sizeof(entries));
		bank.loadedAssets = input;
		lockTrace = 0;
		original(&bank);
		const unsigned int locks = lockTrace;
		const SndLoadedAssets expected = bank.loadedAssets;
		SndAssetBankEntry wanted[8];
		std::memcpy(wanted, entries, sizeof(wanted));
		std::memset(entries, 0, sizeof(entries));
		bank.loadedAssets = input;
		lockTrace = 0;
		SND_EnqueueLoadedAssets(&bank);
		if (locks != lockTrace || sb->assetLoadIndex != g_sb.assetLoadIndex || sb->assetLoadId != g_sb.assetLoadId ||
		    std::memcmp(&expected, &bank.loadedAssets, sizeof(expected)) || std::memcmp(wanted, entries, sizeof(entries)) ||
		    std::memcmp(&sb->assetLoadQueue[start], &g_sb.assetLoadQueue[start], 8 * sizeof(SndAssetToLoad)))
			return flags + 1;
	}
	sb->banks[31] = g_sb.banks[31] = nullptr;
	return 0;
}
