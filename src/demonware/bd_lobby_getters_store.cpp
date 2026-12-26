// bdLobby/bdLobbyService.cpp, Store client: lazy construction of per-lobby services.
#define T6_SOURCE "demonware/bd_lobby_service.cpp"
#ifdef T6_STORE
#include "demonware/bd_lobby_service_store.h"

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void *BdConstructContentStreaming(void *storage, void *manager);
extern "C" void *BdConstructPooledStorage(void *storage, void *manager);
extern "C" bdEventLog *BdConstructEventLog(bdEventLog *log, void *manager);

// 009D4010  bdLobbyConnection::getStatus  (140803EF0)
extern "C" int BdLobbyConnectionGetStatus(const LobbyConnection *connection)
{
	return connection->m_status;
}

// 009BFB10  bdLobbyService::getStatus  (1407ED830)
int bdLobbyService_getStatus(void *service)
{
	auto *lobby = static_cast<LobbyService *>(service);
	if (!lobby->connection)
		return 0;
	const int status = BdLobbyConnectionGetStatus(reinterpret_cast<LobbyConnection *>(lobby->connection));
	return status == 2 && !lobby->connectionReady ? 1 : status;
}

namespace
{
bool connected(LobbyService *lobby, const char *method, int line, bool requireReady = true,
               const char *message = "Not connected.")
{
	if (lobby->connection)
	{
		const int status = BdLobbyConnectionGetStatus(reinterpret_cast<LobbyConnection *>(lobby->connection));
		if ((!requireReady || lobby->connectionReady) && status == 2)
			return true;
	}
	BdPlatformLog(1, "warn/", "lobby service",
	              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdLobbyService.cpp)",
	              method, line, message);
	return false;
}

using Constructor = void *(*)(void *, void *);

// The one-pointer service constructors are folded to the same address as bdEventLog's (1407EAB20).
void *getService(void *service, void *LobbyService::*field, const char *method, int line,
                 bool requireReady = true, unsigned size = 8, Constructor construct = nullptr,
                 const char *message = "Not connected.")
{
	auto *lobby = static_cast<LobbyService *>(service);
	if (!connected(lobby, method, line, requireReady, message))
		return nullptr;
	void *&cached = lobby->*field;
	if (!cached)
	{
		if (void *storage = BdAllocate(size))
			cached = construct ? construct(storage, lobby->m_taskManager) :
			                    BdConstructEventLog(static_cast<bdEventLog *>(storage), lobby->m_taskManager);
		else
			cached = nullptr;
	}
	return cached;
}
}  // namespace

// 1407ECE90
extern "C" void *BdLobbyGetAntiCheat(void *service)
{
	return getService(service, &LobbyService::m_antiCheat, "bdLobbyService::getAntiCheat", 765);
}

// 1407ECF40
extern "C" void *BdLobbyGetContentStreaming(void *service)
{
	return getService(service, &LobbyService::m_contentStreamingManager, "bdLobbyService::getContentStreaming",
	                  581, true, 8288, BdConstructContentStreaming,
	                  "Not connected to LSG. The Content Streaming service is therefore inaccessible.");
}

// 1407ECFF0
extern "C" void *BdLobbyGetCounter(void *service)
{
	return getService(service, &LobbyService::m_counter, "bdLobbyService::getCounter", 551);
}

// 1407ED0A0
extern "C" void *BdLobbyGetDML(void *service)
{
	return getService(service, &LobbyService::m_DML, "bdLobbyService::getDML", 780);
}

// 1407ED150
extern "C" bdEventLog *BdLobbyGetEventLog(void *service)
{
	return static_cast<bdEventLog *>(getService(service, &LobbyService::m_eventLogManager,
	                                              "bdLobbyService::getEventLog", 521));
}

// 1407ED200
extern "C" void *BdLobbyGetGroup(void *service)
{
	return getService(service, &LobbyService::m_group, "bdLobbyService::getGroup", 566);
}

// 1407ED2B0
extern "C" void *BdLobbyGetKeyArchive(void *service)
{
	return getService(service, &LobbyService::m_keyArchive, "bdLobbyService::getKeyArchive", 536);
}

// 1407ED360
bdLeague *bdLobbyService_getLeague(void *service)
{
	return static_cast<bdLeague *>(getService(service, &LobbyService::m_league, "bdLobbyService::getLeague", 916));
}

// 1407ED410
extern "C" void *BdLobbyGetMatchMaking(void *service)
{
	return getService(service, &LobbyService::m_matchMaking, "bdLobbyService::getMatchMaking", 411);
}

// 1407ED4C0
void *bdLobbyService_getMessaging(void *service)
{
	return getService(service, &LobbyService::m_messaging, "bdLobbyService::getMessaging", 396);
}

// 1407ED570
extern "C" void *BdLobbyGetPooledStorage(void *service)
{
	return getService(service, &LobbyService::m_pooledStorageManager, "bdLobbyService::getPooledStorage",
	                  612, true, 8304, BdConstructPooledStorage,
	                  "Not connected to LSG. The Pooled Storage service is therefore inaccessible.");
}

// 1407ED620
extern "C" void *BdLobbyGetProfiles(void *service)
{
	return getService(service, &LobbyService::m_profiles, "bdLobbyService::getProfiles", 381);
}

// 1407ED6D0
extern "C" void *BdLobbyGetRichPresence(void *service)
{
	return getService(service, &LobbyService::m_richPresence, "bdLobbyService::getRichPresence", 825);
}

// 1407ED780
extern "C" void *BdLobbyGetStats(void *service)
{
	return getService(service, &LobbyService::m_statsManager, "bdLobbyService::getStats", 425);
}

// 1407ED870
extern "C" void *BdLobbyGetStorage(void *service)
{
	return getService(service, &LobbyService::m_storageManager, "bdLobbyService::getStorage", 471);
}

// 1407ED920
extern "C" void *BdLobbyGetTags(void *service)
{
	return getService(service, &LobbyService::m_tags, "bdLobbyService::getTags", 643);
}

// 009C9830  bdTitleUtilities::bdTitleUtilities  (1407F4F40)
extern "C" bdTitleUtilities *BdConstructTitleUtilities(bdTitleUtilities *utilities, void *manager)
{
	utilities->m_remoteTaskManager = manager;
	utilities->m_eventLog = nullptr;
	return utilities;
}

// 009C9850  bdTitleUtilities::setEventLog  (1407E29D0)
extern "C" void BdTitleUtilitiesSetEventLog(bdTitleUtilities *utilities, bdEventLog *log)
{
	utilities->m_eventLog = log;
}

// 1407ED9D0
bdTitleUtilities *bdLobbyService_getTitleUtilities(void *service)
{
	auto *lobby = static_cast<LobbyService *>(service);
	if (!connected(lobby, "bdLobbyService::getTitleUtilities", 501))
		return nullptr;
	if (!lobby->m_titleUtilitiesManager)
	{
		auto *storage = static_cast<bdTitleUtilities *>(BdAllocate(sizeof(bdTitleUtilities)));
		lobby->m_titleUtilitiesManager = storage ? BdConstructTitleUtilities(storage, lobby->m_taskManager) : nullptr;
		if (lobby->m_titleUtilitiesManager)
			BdTitleUtilitiesSetEventLog(lobby->m_titleUtilitiesManager, BdLobbyGetEventLog(service));  // B0558
	}
	return lobby->m_titleUtilitiesManager;
}

// 1407EDB40 and 1407EDD40 check only the connection's status (B0559).
extern "C" void *BdLobbyGetTwitch(void *service)
{
	return getService(service, &LobbyService::m_twitch, "bdLobbyService::getTwitch", 673, false);
}

// 1407EDBE0
extern "C" void *BdLobbyGetTwitter(void *service)
{
	return getService(service, &LobbyService::m_twitter, "bdLobbyService::getTwitter", 703);
}

// 1407EDC90
extern "C" void *BdLobbyGetVoteRank(void *service)
{
	return getService(service, &LobbyService::m_voteRankManager, "bdLobbyService::getVoteRank", 658);
}

extern "C" void *BdLobbyGetYouTube(void *service)
{
	return getService(service, &LobbyService::m_youTube, "bdLobbyService::getYouTube", 688, false);  // B0559
}
#endif
