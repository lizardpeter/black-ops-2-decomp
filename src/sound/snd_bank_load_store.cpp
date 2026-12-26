// sound/snd_bank.cpp, Store. Comments give the server address and line, then the Store MP address.
#ifdef T6_STORE
#include "sound/snd_bank_store.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "qcommon/qcommon.h"
#include "sound/snd_notify_store.h"
#include "universal/q_shared.h"

WINUSERAPI int WINAPI MultiByteToWideChar(UINT codePage, DWORD flags, const char *text, int length, wchar_t *out, int size);
WINUSERAPI DWORD WINAPI GetFileAttributesW(const wchar_t *path);

const char *Sys_DefaultInstallPath();
int Stream_OpenFile(const char *path, int flags);
void Stream_CloseFile(int file);
bool Stream_AddRequest(int file, unsigned long long offset, unsigned long long size, void *data, int timeout,
                       stream_priority priority, void (*callback)(int, stream_status, unsigned int, void *),
                       void *user, int *requestId);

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

// 008B45F0:407 (140561760). Only the server's error message uses the filename.
int SND_AllocateEntries(const char *, int count)
{
	int next = 0;
	for (const SndBank *bank : g_sb.banks)
	{
		if (!bank)
			continue;
		const SndRuntimeAssetBank *both[] = {&bank->streamAssetBank, &bank->loadAssetBank};
		for (const SndRuntimeAssetBank *assets : both)
		{
			if (assets->indicesAllocated && assets->entryOffset != 0xFFFFFFFF)
			{
				const int end = static_cast<int>(assets->entryOffset + assets->header.entryCount);
				if (end > next)
					next = end;
			}
		}
	}
	// B0707: only the aligned tail is used, and the capacity comparison is signed.
	unsigned int start = static_cast<unsigned int>(next);
	while ((reinterpret_cast<size_t>(g_sb.bankEntries) + start * sizeof(SndAssetBankEntry)) & 63)
		++start;
	return static_cast<int>(start + count) > 0x4000 ? -1 : static_cast<int>(start);
}

// 008B5A80:1872, inlined in both Store reads. The priority argument is unused in Store.
static void SND_StreamRead(SndBank *bank, int file, int offset, int size, void *data)
{
	bank->pendingIo = true;
	bank->ioError = false;
	// B0708: a rejected request leaves the bank waiting for a callback.
	Stream_AddRequest(file, offset, size, data, 1000, STREAM_PRIO_NORMAL, SND_BankReadCallback,
	                  bank, &bank->streamRequestId);
}

// 008B5AC0:1899 (140562F40), with SND_GetRuntimeAssetBankFileName inlined
bool SND_StartHeaderRead(bool streamed, SndRuntimeAssetBank *assets, SndBank *bank)
{
	if (!assets->zone && !assets->language)
	{
		assets->filename[0] = 0;
		assets->fileHandle = -1;
		return false;
	}
	const char *name = va("%s.%s.%s", assets->zone, assets->language, streamed ? "sabs" : "sabl");
	bool found = false;
	if (*store_sndBankDirectory)
	{
		Com_sprintf(assets->filename, sizeof(assets->filename), "%s\\%s", store_sndBankDirectory, name);
		wchar_t path[260];
		found = MultiByteToWideChar(65001, 0, assets->filename, -1, path, 260) &&
		        GetFileAttributesW(path) != 0xFFFFFFFF;
		if (!found)
			memset(assets->filename, 0, sizeof(assets->filename));
	}
	if (!found)
	{
		I_strncpyz(assets->filename, Sys_DefaultInstallPath(), sizeof(assets->filename));
		I_strncat(assets->filename, sizeof(assets->filename), "\\sound\\");
		I_strncat(assets->filename, sizeof(assets->filename), name);
	}
	// B0710: even a failed open submits a read and reports success.
	assets->fileHandle = Stream_OpenFile(assets->filename, 0);
	SND_StreamRead(bank, assets->fileHandle, 0, sizeof(g_sb.bankHeader), &g_sb.bankHeader);
	return true;
}

// 008B3C90:26 inlined. The Store strips the log messages but still formats each byte through va.
static void SND_ChecksumToString(const unsigned char *checksum, char *text)
{
	*text = 0;
	for (unsigned int i = 0; i < 16; ++i)
		strcat(text, va("%02x", checksum[i]));
}

// 008B5B70:1931 (140563190), with SND_AssetBankValidateHeader inlined
bool SND_HeaderCheck(SndBank *, SndRuntimeAssetBank *assets)
{
	if (!*assets->filename)
		return true;
	const long long size = static_cast<unsigned int>(assets->fileHandle) < 64 ? s_fileIDs[assets->fileHandle].fileSize : 0;
	const SndAssetBankHeader &header = assets->header;
	if (header.magic != 0x23585532 || header.version != 14 || header.entrySize != sizeof(SndAssetBankEntry))
		return false;
	// B0711: a zero file size skips the bounds checks. Negative offsets also pass the upper-bound test.
	if (size && (header.fileSize != size || (header.entryCount && (!header.entryOffset || header.entryOffset > size)) ||
	             header.checksumOffset > size))
		return false;
	char text[33];
	const bool match = !memcmp(assets->linkTimeChecksum, header.checksumChecksum, 16);
	SND_ChecksumToString(assets->linkTimeChecksum, text);
	if (!match)
		SND_ChecksumToString(header.checksumChecksum, text);
	return match;
}

// 008B5C20:1958 (140563510)
bool SND_StartTocRead(SndBank *bank, SndRuntimeAssetBank *assets)
{
	if (!*assets->filename || !assets->header.entryCount)
		return false;
	assets->entryOffset = SND_AllocateEntries(assets->filename, static_cast<int>(assets->header.entryCount));
	if (assets->entryOffset == 0xFFFFFFFF)
		return false;
	assets->indicesAllocated = true;
	// B0709: SND_StreamRead takes a 32-bit file offset and rounds the request up to 2048 bytes.
	const unsigned int bytes = assets->header.entryCount * assets->header.entrySize;
	SND_StreamRead(bank, assets->fileHandle, static_cast<int>(assets->header.entryOffset),
	               static_cast<int>((bytes + 2047) & ~2047u), &g_sb.bankEntries[assets->entryOffset]);
	return true;
}

// 008B5D60:2047 (140563680), with SND_BankLoadedNotify inlined
void SND_BankLoadError(SndBank *bank)
{
	bank->state = SND_BANK_STATE_ERROR;
	g_sb.sequentialReadInProgress = g_sb.sequentialReadInProgress == bank ? nullptr : g_sb.sequentialReadInProgress;
	if (bank->streamAssetBank.fileHandle != -1)
		Stream_CloseFile(bank->streamAssetBank.fileHandle);
	if (bank->loadAssetBank.fileHandle != -1)
		Stream_CloseFile(bank->loadAssetBank.fileHandle);
	bank->loadAssetBank.fileHandle = -1;
	bank->streamAssetBank.fileHandle = -1;
	if (SndNotify *notify = SND_GetNewNotify())
	{
		notify->type = SND_NOTIFY_BANK_FREE;
		SND_NotifyPush(notify);
	}
	Com_Error(ERR_DROP, "ERROR: sound bank failed to load %s. You have a build problem.\n", bank->name);
}
#endif
