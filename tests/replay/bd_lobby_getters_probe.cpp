// Per-lobby caches, connection checks and allocation failure. The folded one-pointer constructors
// and title utilities run on both sides. Stand in for the large streaming service constructors.
#include "demonware/bd_lobby_service_store.h"
#include <stdio.h>
#include <string.h>

#define MS __attribute__((ms_abi))
extern "C" void *BdLobbyGetAntiCheat(void *);
extern "C" void *BdLobbyGetContentStreaming(void *);
extern "C" void *BdLobbyGetCounter(void *);
extern "C" void *BdLobbyGetDML(void *);
extern "C" void *BdLobbyGetGroup(void *);
extern "C" void *BdLobbyGetKeyArchive(void *);
extern "C" void *BdLobbyGetMatchMaking(void *);
extern "C" void *BdLobbyGetPooledStorage(void *);
extern "C" void *BdLobbyGetProfiles(void *);
extern "C" void *BdLobbyGetRichPresence(void *);
extern "C" void *BdLobbyGetStats(void *);
extern "C" void *BdLobbyGetStorage(void *);
extern "C" void *BdLobbyGetTags(void *);
extern "C" void *BdLobbyGetTwitch(void *);
extern "C" void *BdLobbyGetTwitter(void *);
extern "C" void *BdLobbyGetVoteRank(void *);
extern "C" void *BdLobbyGetYouTube(void *);
extern "C" int BdLobbyConnectionGetStatus(const LobbyConnection *);
extern "C" bdTitleUtilities *BdConstructTitleUtilities(bdTitleUtilities *, void *);
extern "C" void BdTitleUtilitiesSetEventLog(bdTitleUtilities *, bdEventLog *);

struct Trace
{
	unsigned calls;
	unsigned sizes[4];
	unsigned streaming;
	char log[256];
};

static Trace *record;
static unsigned failAt;
static bool drop;
static LobbyService *current;
alignas(16) static unsigned char pool[4][8320];

extern "C" void *BdAllocate(size_t size)
{
	const unsigned n = record->calls++;
	if (drop)
		current->connectionReady = 0;
	record->sizes[n] = unsigned(size);
	return failAt == n + 1 ? nullptr : pool[n];
}

extern "C" void BdPlatformLog(int level, const char *prefix, const char *kind, const char *source,
                              const char *method, int line, const char *message, ...)
{
	snprintf(record->log, sizeof(record->log), "%d %s %s %s %s %d %s", level, prefix, kind, source, method, line,
	         message);
}

extern "C" void *BdConstructContentStreaming(void *object, void *manager)
{
	record->streaming = 1;
	memcpy(object, &manager, sizeof(manager));
	return object;
}

extern "C" void *BdConstructPooledStorage(void *object, void *manager)
{
	record->streaming = 2;
	memcpy(object, &manager, sizeof(manager));
	return object;
}

extern "C" MS void *AllocHook(size_t n) { return BdAllocate(n); }
extern "C" MS void *StreamingHook(void *s, void *m) { return BdConstructContentStreaming(s, m); }
extern "C" MS void *PooledHook(void *s, void *m) { return BdConstructPooledStorage(s, m); }
extern "C" MS void LogHook(int level, const char *prefix, const char *kind, const char *source, const char *method,
                           int line, const char *message)
{
	BdPlatformLog(level, prefix, kind, source, method, line, message);
}

static void *getter(int op, LobbyService *lobby)
{
	switch (op)
	{
	case 0: return BdLobbyGetAntiCheat(lobby);
	case 1: return BdLobbyGetContentStreaming(lobby);
	case 2: return BdLobbyGetCounter(lobby);
	case 3: return BdLobbyGetDML(lobby);
	case 4: return BdLobbyGetEventLog(lobby);
	case 5: return BdLobbyGetGroup(lobby);
	case 6: return BdLobbyGetKeyArchive(lobby);
	case 7: return bdLobbyService_getLeague(lobby);
	case 8: return BdLobbyGetMatchMaking(lobby);
	case 9: return bdLobbyService_getMessaging(lobby);
	case 10: return BdLobbyGetPooledStorage(lobby);
	case 11: return BdLobbyGetProfiles(lobby);
	case 12: return BdLobbyGetRichPresence(lobby);
	case 13: return BdLobbyGetStats(lobby);
	case 14: return BdLobbyGetStorage(lobby);
	case 15: return BdLobbyGetTags(lobby);
	case 16: return bdLobbyService_getTitleUtilities(lobby);
	case 17: return BdLobbyGetTwitch(lobby);
	case 18: return BdLobbyGetTwitter(lobby);
	case 19: return BdLobbyGetVoteRank(lobby);
	case 20: return BdLobbyGetYouTube(lobby);
	default: return nullptr;
	}
}

extern "C" unsigned RunLobby(void *fn, int op, LobbyService *lobby, LobbyConnection *connection, int mode,
                             unsigned char *out)
{
	record = reinterpret_cast<Trace *>(out);
	current = lobby;
	failAt = mode & 3;
	drop = mode == 4;
	memset(pool, 0x77, sizeof(pool));
	if (op == 21)
		return fn ? ((int (MS *)(void *))fn)(lobby) : bdLobbyService_getStatus(lobby);
	if (op == 22)
		return fn ? ((int (MS *)(const LobbyConnection *))fn)(connection) : BdLobbyConnectionGetStatus(connection);

	if (op == 23 || op == 24)
	{
		auto *utility = reinterpret_cast<bdTitleUtilities *>(pool[0]);
		if (op == 23)
		{
			auto *ret = fn ? ((bdTitleUtilities *(MS *)(bdTitleUtilities *, void *))fn)(utility, lobby->m_taskManager) :
			                 BdConstructTitleUtilities(utility, lobby->m_taskManager);
			if (ret != utility)
				return 7;
		}
		else
		{
			auto *log = static_cast<bdEventLog *>(lobby->m_eventLogManager);
			if (fn) ((void (MS *)(bdTitleUtilities *, bdEventLog *))fn)(utility, log);
			else BdTitleUtilitiesSetEventLog(utility, log);
		}
		memcpy(out + sizeof(Trace), utility, sizeof(*utility));
		return 0;
	}
	using Original = void *(MS *)(LobbyService *);
	void *a = fn ? Original(fn)(lobby) : getter(op, lobby);
	void *b = fn ? Original(fn)(lobby) : getter(op, lobby);
	memcpy(out + sizeof(Trace), &a, 8);
	memcpy(out + sizeof(Trace) + 8, &b, 8);
	for (unsigned i = 0; i < 4; ++i)
		memcpy(out + sizeof(Trace) + 16 + i * 32, pool[i], 32);
	return 0;
}
static_assert(sizeof(Trace) + 16 + 4 * 32 == 424);
