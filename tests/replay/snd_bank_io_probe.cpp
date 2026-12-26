// Native Store bank reads. The host and the mapped executable both submit to the same stream recorder.
#include "sound/snd_bank_store.h"
#include "sound/snd_notify_store.h"
#include "qcommon/qcommon.h"
#include <cstdarg>
#include <cstring>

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
	trace.index = static_cast<SndAssetBankEntry *>(data) - sb->bankEntries;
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
