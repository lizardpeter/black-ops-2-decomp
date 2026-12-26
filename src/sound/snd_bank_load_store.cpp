// sound/snd_bank.cpp, Store. Comments give the server address and line, then the Store MP address.
#ifdef T6_STORE
#include "sound/snd_bank_store.h"

#include <stdlib.h>

// snd_asset_bank.cpp 008B4040:151 (140561600)
int SND_EntryCompare(const void *a, const void *b)
{
	const unsigned int left = static_cast<const SndAssetBankEntry *>(a)->id;
	const unsigned int right = static_cast<const SndAssetBankEntry *>(b)->id;
	return (left > right) - (left < right);
}

// 008B4230:110 (140561690)
int SND_CompareAssetLoads(const void *a, const void *b)
{
	const auto &left = *static_cast<const SndAssetToLoad *>(a);
	const auto &right = *static_cast<const SndAssetToLoad *>(b);
	if (left.state != right.state)
		return left.state > right.state ? -1 : 1;
	if (left.bankFileId != right.bankFileId)
		return left.bankFileId < right.bankFileId ? -1 : 1;
	return (left.fileOffset > right.fileOffset) - (left.fileOffset < right.fileOffset);
}

// 008B4340:189 (1405616C0)
SndAssetToLoad *SND_FindNextAssetToLoad()
{
	for (unsigned int i = 0; i < g_sb.assetLoadIndex; ++i)
		if (g_sb.assetLoadQueue[i].state == SND_LOAD_READY)
			return &g_sb.assetLoadQueue[i];
	return nullptr;
}

// 008B4370:203 (140561710)
void SND_LoadAssetCallback(int, stream_status status, unsigned int, void *user)
{
	// B0704: queued, in progress, cancelled and failed all count as finished.
	switch (status)
	{
	case STREAM_STATUS_QUEUED:
	case STREAM_STATUS_INPROGRESS:
	case STREAM_STATUS_CANCELLED:
	case STREAM_STATUS_READFAILED:
	case STREAM_STATUS_EOF:
	case STREAM_STATUS_FINISHED:
		static_cast<SndAssetToLoad *>(user)->state = SND_LOAD_FINISHED;
		break;
	default:
		break;
	}
}

// 008B59E0:1844 (140562EF0)
void SND_BankReadCallback(int, stream_status status, unsigned int, void *user)
{
	auto *bank = static_cast<SndBank *>(user);
	switch (status)
	{
	case STREAM_STATUS_EOF:
	case STREAM_STATUS_FINISHED:
		bank->pendingIo = false;
		break;
	case STREAM_STATUS_QUEUED:
	case STREAM_STATUS_INPROGRESS:
	case STREAM_STATUS_CANCELLED:
	case STREAM_STATUS_READFAILED:
		// B0705: only success clears pendingIo. Device removal changes neither flag.
		bank->ioError = true;
		break;
	default:
		break;
	}
}

// 008B5CB0:1995 (1405635E0)
bool SND_TocCheck(SndBank *, SndRuntimeAssetBank *assets)
{
	if (!*assets->filename)
		return true;
	SndAssetBankEntry *entries = &g_sb.bankEntries[assets->entryOffset];
	for (unsigned int i = 0; i < assets->header.entryCount; ++i)
	{
		// B0706: size and offset are checked separately, without checking the end of the data.
		if (entries[i].size >= assets->header.fileSize || entries[i].offset >= assets->header.fileSize)
			return false;
	}
	qsort(entries, assets->header.entryCount, sizeof(*entries), SND_EntryCompare);
	assets->indicesLoaded = true;
	return true;
}
#endif
