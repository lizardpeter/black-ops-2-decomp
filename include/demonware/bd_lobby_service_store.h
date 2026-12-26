// Store lobby service. The PC server PDB's service pointers precede the address and connection state.
// The Store client has additional data between the services and m_lobbyConnection.
#pragma once
#include "demonware/bd_host_lookup.h"
#include "demonware/bd_net_start.h"
#include "demonware/bd_event_log_store.h"

struct bdTimeStamp;
class bdLeague;
class bdTitleUtilities
{
public:
	void *m_remoteTaskManager;
	bdEventLog *m_eventLog;
	RemoteTaskRef getServerTime(bdTimeStamp *result);
};
static_assert(sizeof(bdTitleUtilities) == 16 && __builtin_offsetof(bdTitleUtilities, m_eventLog) == 8);

struct LobbyConnection
{
	BdReferencable reference;
	unsigned char unknown10[0x64 - 0x10];
	int m_status;
};
static_assert(__builtin_offsetof(LobbyConnection, m_status) == 0x64);

struct LobbyService
{
	void *vtable;
	void *m_taskManager;
	void *m_profiles;
	void *m_messaging;
	void *m_matchMaking;
	void *m_statsManager;
	void *m_friendsManager;
	void *m_teamsManager;
	void *m_storageManager;
	void *m_contentUnlockManager;
	bdTitleUtilities *m_titleUtilitiesManager;
	void *m_eventLogManager;
	void *m_keyArchive;
	void *m_counter;
	void *m_group;
	void *m_contentStreamingManager;
	void *m_pooledStorageManager;
	void *m_tags;
	void *m_voteRankManager;
	void *m_twitch;
	void *m_youTube;
	void *m_twitter;
	void *m_facebook;
	void *m_linkCode;
	void *m_antiCheat;
	void *m_DML;
	void *m_UCD;
	void *m_userGroups;
	void *m_richPresence;
	unsigned char unknownE8[0x110 - 0xE8];
	void *m_league;
	BdThreads::HostLookup lookup;
	unsigned char unknown360[12];
	BdNetAddress address;
	bool addressReady;
	unsigned status;
	void *eventHandler;
	BdReferencable *connection;
	unsigned char connectionReady;
	unsigned char beforeAuth[3];
	unsigned char auth[0xa0];
	unsigned char flags;
	unsigned unknown4b8;
};
static_assert(__builtin_offsetof(LobbyService, m_taskManager) == 8);
static_assert(__builtin_offsetof(LobbyService, m_titleUtilitiesManager) == 0x50);
static_assert(__builtin_offsetof(LobbyService, m_eventLogManager) == 0x58);
static_assert(__builtin_offsetof(LobbyService, m_contentStreamingManager) == 0x78);
static_assert(__builtin_offsetof(LobbyService, m_pooledStorageManager) == 0x80);
static_assert(__builtin_offsetof(LobbyService, m_twitch) == 0x98);
static_assert(__builtin_offsetof(LobbyService, m_youTube) == 0xA0);
static_assert(__builtin_offsetof(LobbyService, m_richPresence) == 0xE0);
static_assert(__builtin_offsetof(LobbyService, m_league) == 0x110);
static_assert(sizeof(LobbyService) == 0x4c0);
static_assert(__builtin_offsetof(LobbyService, lookup) == 0x118);
static_assert(__builtin_offsetof(LobbyService, address) == 0x36c);
static_assert(__builtin_offsetof(LobbyService, status) == 0x3f8);
static_assert(__builtin_offsetof(LobbyService, connection) == 0x408);
static_assert(__builtin_offsetof(LobbyService, connectionReady) == 0x410);
static_assert(__builtin_offsetof(LobbyService, auth) == 0x414);
static_assert(__builtin_offsetof(LobbyService, flags) == 0x4b4);

int bdLobbyService_getStatus(void *service);
bdLeague *bdLobbyService_getLeague(void *service);
void *bdLobbyService_getMessaging(void *service);
bdTitleUtilities *bdLobbyService_getTitleUtilities(void *service);
