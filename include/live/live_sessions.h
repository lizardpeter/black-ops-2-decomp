// live/live_sessions.h: an online session and who is registered in it (from the server PDB: 0x790 bytes there, 0x798
// in the Store, where sessionName widens).
#pragma once

#include "client_mp/party.h"
#include "qcommon/qcommon.h"

struct SessionStaticData
{
	char *sessionName;
	bool registerUsersWithVoice;
	bool isDedicated;
};

// ClientInfo in the PDB
struct SessionUser
{
	bool registered;
	bool voiceRegistered;
	unsigned long long xuid;
	int natType;
	netadr_t addr;
	int voiceConnectivityBits;
	int lastConnectivityTestTime[1];
	bool friends;
	int flags;
	bool muted;
	int performanceValue;
	bool privateSlot;
};
static_assert(sizeof(SessionUser) == 0x48, "SessionUser");

struct RegisteredUser
{
	bool active;
	unsigned long long xuid;
	bool privateSlot;
	int performanceValue;
};

struct SessionDynamicData
{
	bool sessionHandle;
	XSESSION_INFO sessionInfo;
	bool keysGenerated;
	bool sessionStartCalled;
	unsigned long long sessionNonce;
	int privateSlots;
	int publicSlots;
	int flags;
	bool qosListenEnabled;
	SessionUser users[19];
	ControllerIndex_t sessionCreateController;
	int sessionDeleteTime;
	int actualPublicSlots;
	int voiceConnectivityBits;
	RegisteredUser internalRegisteredUsers[19];
};

struct SessionData
{
	SessionStaticData staticData;
	SessionDynamicData dyn;
};
#ifdef T6_STORE
static_assert(sizeof(SessionData) == 0x798, "SessionData (Store)");
static_assert(__builtin_offsetof(SessionData, dyn.sessionInfo) == 0x11, "SessionData (Store)");             // 1401E41D0
static_assert(__builtin_offsetof(SessionData, dyn.privateSlots) == 0x58, "SessionData (Store)");            // 1401E41D0
static_assert(__builtin_offsetof(SessionData, dyn.flags) == 0x60, "SessionData (Store)");                   // 140199220
static_assert(__builtin_offsetof(SessionData, dyn.users) == 0x68, "SessionData (Store)");                   // 1401C7770
static_assert(__builtin_offsetof(SessionData, dyn.sessionCreateController) == 0x5C0, "SessionData (Store)");  // 1401EFDA0
static_assert(__builtin_offsetof(SessionData, dyn.voiceConnectivityBits) == 0x5CC, "SessionData (Store)");  // 1401CEBB0
#else
static_assert(sizeof(SessionData) == 0x790, "SessionData");
#endif

extern SessionData g_serverSession;
extern SessionData g_partyPresenceSession;
