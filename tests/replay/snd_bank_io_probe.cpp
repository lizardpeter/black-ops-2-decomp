// Native Store bank reads. The host and the mapped executable both submit to the same stream recorder.
#include "sound/snd_bank_store.h"
#include "sound/snd_notify_store.h"
#include "qcommon/qcommon.h"
#include <cstdarg>
#include <cstring>
#include <cstdio>
#include <windows.h>
#include "universal/q_shared.h"

#define MS __attribute__((ms_abi))
alignas(64) SndBankGlobals g_sb;

struct BankTrace
{
	unsigned long long offset, size;
	long long index;
	int calls, file, timeout;
	bool callback, bank, requestId, pending, error;
	int closed[2], closes;
	int notify, code;
	bool message;
};

static BankTrace trace;
static SndBank *current;
static void *originalCallback;
static SndBankGlobals *originalGlobals;
static bool accept, canNotify;
static SndNotify notification;

static bool request(int file, unsigned long long offset, unsigned long long size, void *data, int timeout,
                    bool correctCallback, void *user, int *id, SndBankGlobals *sb)
{
	trace.calls = trace.calls * 10 + 1;
	trace.file = file;
	trace.offset = offset;
	trace.size = size;
	trace.index = data == &sb->bankHeader ? -1 : static_cast<SndAssetBankEntry *>(data) - sb->bankEntries;
	trace.timeout = timeout;
	trace.callback = correctCallback;
	trace.bank = user == current;
	trace.requestId = id == &current->streamRequestId;
	trace.pending = current->pendingIo;
	trace.error = current->ioError;
	if (id)
		*id = accept ? 91 : -1;
	return accept;
}

bool Stream_AddRequest(int file, unsigned long long offset, unsigned long long size, void *data, int timeout,
                       stream_priority, void (*callback)(int, stream_status, unsigned int, void *), void *user, int *id)
{
	return request(file, offset, size, data, timeout, callback == SND_BankReadCallback, user, id, &g_sb);
}

extern "C" MS bool request_hook(int file, unsigned long long offset, unsigned long long size, void *data, int timeout,
                                int, void *callback, void *user, int *id)
{
	return request(file, offset, size, data, timeout, callback == originalCallback, user, id, originalGlobals);
}

void Stream_CloseFile(int file)
{
	trace.calls = trace.calls * 10 + 2;
	trace.closed[trace.closes++] = file;
}

extern "C" MS void close_hook(int file) { Stream_CloseFile(file); }

SndNotify *SND_GetNewNotify()
{
	trace.calls = trace.calls * 10 + 3;
	notification = {};
	return canNotify ? &notification : nullptr;
}

extern "C" MS SndNotify *notify_hook() { return SND_GetNewNotify(); }

void SND_NotifyPush(SndNotify *notify)
{
	trace.calls = trace.calls * 10 + 4;
	trace.notify = notify == &notification ? notify->type : -1;
}

extern "C" MS void push_hook(SndNotify *notify) { SND_NotifyPush(notify); }

extern "C" MS void error_hook(int code, const char *format, const char *name)
{
	trace.calls = trace.calls * 10 + 5;
	trace.code = code;
	trace.message = !std::strcmp(format, "ERROR: sound bank failed to load %s. You have a build problem.\n") &&
	                name == current->name;
}

void Com_Error(errorParm_t code, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	error_hook(code, format, va_arg(args, const char *));
	va_end(args);
}

extern "C" int allocate(SndBankGlobals *sb, int (MS *original)(const char *, int))
{
	SndBank bank = {};
	const int counts[] = {-1, 0, 1, 15, 16, 16368, 16384, 16385, 2147483647};
	const unsigned int starts[] = {0, 1, 14, 15, 16, 16383, 0xFFFFFFFF};
	for (unsigned int slot = 0; slot < 32; ++slot)
	{
		sb->banks[slot] = g_sb.banks[slot] = &bank;
		for (unsigned int start : starts)
			for (int flags = 0; flags < 4; ++flags)
			{
				bank.loadAssetBank.indicesAllocated = flags & 1;
				bank.loadAssetBank.entryOffset = start;
				bank.loadAssetBank.header.entryCount = 1;
				bank.streamAssetBank.indicesAllocated = flags & 2;
				bank.streamAssetBank.entryOffset = 10;
				bank.streamAssetBank.header.entryCount = 19;
				for (int n : counts)
					if (original("bank", n) != SND_AllocateEntries("bank", n))
						return slot + 1;
			}
		sb->banks[slot] = g_sb.banks[slot] = nullptr;
	}
	return 0;
}

extern "C" int reads(SndBankGlobals *sb, bool (MS *original)(SndBank *, SndRuntimeAssetBank *), void *callback)
{
	originalGlobals = sb;
	originalCallback = callback;
	SndBank previous = {};
	previous.loadAssetBank.indicesAllocated = true;
	previous.loadAssetBank.header.entryCount = 7;
	const unsigned int counts[] = {0, 1, 100, 105, 16384, 16385};
	const long long offsets[] = {0, 0x80000001LL, 0x123456789LL};
	for (unsigned int count : counts)
		for (long long offset : offsets)
			for (int flags = 0; flags < 16; ++flags)
			{
				sb->banks[31] = g_sb.banks[31] = flags & 8 ? &previous : nullptr;
				SndBank a = {};
				a.ioError = true;
				a.streamAssetBank.filename[0] = flags & 1 ? 'z' : 0;
				a.streamAssetBank.fileHandle = 42;
				a.streamAssetBank.header.entryOffset = offset;
				a.streamAssetBank.header.entryCount = count;
				a.streamAssetBank.header.entrySize = flags & 2 ? 20 : 0x80000000;
				SndBank b;
				std::memcpy(&b, &a, sizeof(a));
				accept = flags & 4;
				current = &a;
				trace = {};
				const bool ok = original(&a, &a.streamAssetBank);
				BankTrace want;
				std::memcpy(&want, &trace, sizeof(trace));
				current = &b;
				trace = {};
				if (ok != SND_StartTocRead(&b, &b.streamAssetBank) || std::memcmp(&a, &b, sizeof(a)) ||
				    std::memcmp(&want, &trace, sizeof(trace)))
					return 1;
			}
	sb->banks[31] = g_sb.banks[31] = nullptr;
	return 0;
}

extern "C" int errors(SndBankGlobals *sb, void (MS *original)(SndBank *))
{
	SndBank other = {};
	for (int flags = 0; flags < 16; ++flags)
	{
		SndBank a = {};
		a.name = "bank";
		a.streamAssetBank.fileHandle = flags & 1 ? 31 : -1;
		a.loadAssetBank.fileHandle = flags & 2 ? 0 : -1;
		SndBank b;
		std::memcpy(&b, &a, sizeof(a));
		canNotify = flags & 4;
		sb->sequentialReadInProgress = flags & 8 ? &a : &other;
		g_sb.sequentialReadInProgress = flags & 8 ? &b : &other;
		current = &a;
		trace = {};
		original(&a);
		BankTrace want;
		std::memcpy(&want, &trace, sizeof(trace));
		current = &b;
		trace = {};
		SND_BankLoadError(&b);
		if (std::memcmp(&a, &b, sizeof(a)) || std::memcmp(&want, &trace, sizeof(trace)) ||
		    sb->sequentialReadInProgress != g_sb.sequentialReadInProgress)
			return flags + 1;
	}
	sb->sequentialReadInProgress = g_sb.sequentialReadInProgress = nullptr;
	return 0;
}

// The original can use either an optional sound directory or the installation directory.

stream_fh s_fileIDs[64];
char store_sndBankDirectory[256];
static char formatted[512];
static int fileMode;
static bool failOpen;
static char checksum[32];
static int checksumCount;

char *va(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	if (!std::strcmp(format, "%02x"))
	{
		const int value = va_arg(args, int);
		checksum[checksumCount++] = static_cast<char>(value);
		std::snprintf(formatted, sizeof(formatted), "%02x", value);
	}
	else
		std::vsnprintf(formatted, sizeof(formatted), format, args);
	va_end(args);
	return formatted;
}

extern "C" MS char *format_hook(const char *format, size_t arg, const char *language, const char *extension)
{
	if (!std::strcmp(format, "%02x"))
		return va(format, static_cast<int>(arg));
	return va(format, reinterpret_cast<const char *>(arg), language, extension);
}

// Only the byte-string operations used by the filename builder are modeled.
void I_strncpyz(char *dest, const char *src, int size)
{
	if (!src)
	{
		dest[0] = 0;
		return;
	}
	const size_t bytes = std::strlen(src) + 1;
	std::memcpy(dest, src, bytes < static_cast<size_t>(size) ? bytes : static_cast<size_t>(size));
	dest[size - 1] = 0;
}

void I_strncat(char *dest, int size, const char *src)
{
	const int used = static_cast<int>(std::strlen(dest));
	I_strncpyz(dest + used, src, size - used);
}

int Com_sprintf(char *dest, int size, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	const int result = std::vsnprintf(dest, size, format, args);
	va_end(args);
	dest[size - 1] = 0;
	return result;
}

extern "C" MS int sprintf_hook(char *dest, int size, const char *format, const char *directory, const char *name)
{
	return Com_sprintf(dest, size, format, directory, name);
}

const char *Sys_DefaultInstallPath()
{
	trace.calls = trace.calls * 10 + 6;
	return "C:\\Game";
}

extern "C" MS const char *path_hook() { return Sys_DefaultInstallPath(); }

int Stream_OpenFile(const char *path, int flags)
{
	trace.calls = trace.calls * 10 + 7;
	return failOpen || flags || path != current->streamAssetBank.filename ? -1 : 23;
}

extern "C" MS int open_hook(const char *path, int flags) { return Stream_OpenFile(path, flags); }

extern "C" int MultiByteToWideChar(UINT page, DWORD flags, const char *text, int length, wchar_t *out, int size)
{
	trace.calls = trace.calls * 10 + 8;
	if (!fileMode || page != 65001 || flags || length != -1 || size != 260)
		return 0;
	int n = 0;
	do
		out[n] = static_cast<unsigned char>(text[n]);
	while (text[n++]);
	return n;
}

extern "C" MS int convert_hook(UINT page, DWORD flags, const char *text, int length, wchar_t *out, int size)
{
	return MultiByteToWideChar(page, flags, text, length, out, size);
}

extern "C" DWORD GetFileAttributesW(const wchar_t *path)
{
	trace.calls = trace.calls * 10 + 9;
	return fileMode == 1 || !*path ? 0xFFFFFFFF : 0;
}

extern "C" MS DWORD attributes_hook(const wchar_t *path) { return GetFileAttributesW(path); }

extern "C" int header_reads(SndBankGlobals *sb, bool (MS *original)(bool, SndRuntimeAssetBank *, SndBank *),
                            void *callback, char *directory)
{
	originalGlobals = sb;
	originalCallback = callback;
	char longName[258];
	std::memset(longName, 'z', 257);
	longName[257] = 0;
	for (int flags = 0; flags < 128; ++flags)
	{
		fileMode = flags % 4;
		accept = flags & 4;
		failOpen = flags & 8;
		const bool streamed = flags & 16;
		std::strcpy(directory, fileMode == 3 ? "" : "D:\\Sound");
		std::strcpy(store_sndBankDirectory, directory);
		SndBank a = {};
		a.ioError = true;
		a.streamAssetBank.zone = flags & 32 ? longName : "zone";
		a.streamAssetBank.language = "english";
		if (flags & 64)
			a.streamAssetBank.zone = a.streamAssetBank.language = nullptr;
		std::memset(a.streamAssetBank.filename, '!', sizeof(a.streamAssetBank.filename));
		SndBank b;
		std::memcpy(&b, &a, sizeof(a));
		current = &a;
		trace = {};
		const bool ok = original(streamed, &a.streamAssetBank, &a);
		BankTrace want;
		std::memcpy(&want, &trace, sizeof(trace));
		current = &b;
		trace = {};
		if (ok != SND_StartHeaderRead(streamed, &b.streamAssetBank, &b) ||
		    std::memcmp(&a, &b, sizeof(a)) || std::memcmp(&want, &trace, sizeof(trace)))
			return flags + 1;
	}
	return 0;
}

extern "C" int validate(stream_fh *files, bool (MS *original)(SndBank *, SndRuntimeAssetBank *))
{
	const int handles[] = {-1, 0, 1, 63, 64};
	const long long offsets[] = {-1, 0, 1500, 4096, 4097};
	for (int handle : handles)
		for (long long offset : offsets)
			for (int variation = 0; variation <= 24; ++variation)
			{
				files[0].fileSize = s_fileIDs[0].fileSize = 4096;
				files[63].fileSize = s_fileIDs[63].fileSize = 4096;
				SndRuntimeAssetBank a = {};
				a.fileHandle = handle;
				a.filename[0] = variation == 1 ? 0 : 'z';
				a.header.magic = variation == 2 ? 0 : 0x23585532;
				a.header.version = variation == 3 ? 15 : 14;
				a.header.entrySize = variation == 4 ? 16 : 20;
				a.header.fileSize = variation == 5 ? 4095 : 4096;
				a.header.entryCount = variation == 6 ? 0 : 1;
				a.header.entryOffset = offset;
				a.header.checksumOffset = variation == 7 ? 4097 : 4096;
				for (int i = 0; i < 16; ++i)
					a.header.checksumChecksum[i] = a.linkTimeChecksum[i] = 0xF0 + i;
				if (variation >= 9)
					a.linkTimeChecksum[variation - 9] ^= 1;
				SndRuntimeAssetBank b = a;
				checksumCount = 0;
				const bool ok = original(nullptr, &a);
				char bytes[32];
				std::memcpy(bytes, checksum, 32);
				const int count = checksumCount;
				checksumCount = 0;
				if (ok != SND_HeaderCheck(nullptr, &b) || std::memcmp(&a, &b, sizeof(a)) ||
				    count != checksumCount || std::memcmp(checksum, bytes, count))
					return variation + 1;
			}
	return 0;
}

extern "C" MS void *clear_hook(void *p, int value, size_t n)
{
	return std::memset(p, value, n);
}
