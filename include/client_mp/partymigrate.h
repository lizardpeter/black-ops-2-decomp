// client_mp/partymigrate.h: the host-migration state reconstructed code reads (server client_mp/partymigrate.cpp).
#pragma once

#include "client_mp/party.h"
#include "qcommon/qcommon.h"

// One peer's migration packet statistics (8 bytes in both builds).
struct peerResults_t
{
	unsigned int receivedPacketCount;
	unsigned int totalLatencyMS;
};
static_assert(sizeof(peerResults_t) == 8, "peerResults_t");

enum migrateClientState_t
{
	MIGRATE_CLIENT_IDLE = 0,
	MIGRATE_CLIENT_SENDING_PACKETS = 1,
	MIGRATE_WAITING_FOR_RESPONSES = 2,
	MIGRATE_ACTIVE = 3,
	MIGRATE_BECOMING_HOST = 4,
	MIGRATE_CLIENT_NUM_STATES = 5,
};

// migrateClientData_t (0x150 bytes, no pointers: the same layout in both builds).
struct migrateClientData_t
{
	peerResults_t peerResults[18];
	unsigned long long nominees[18];
	migrateClientState_t clientState;
	unsigned int sentPacketCount;
	int lastPacketSendMs;
	int currentNominee;
	int migrateStartMs;
	int lasthostTimeMS;
	int hostStartMS;
	int lastCalcTime;
	int nextTestPacketSendMS;
	unsigned long long peerXor;
};
static_assert(sizeof(migrateClientData_t) == 0x150, "migrateClientData_t");
static_assert(__builtin_offsetof(migrateClientData_t, nominees) == 0x90, "migrateClientData_t.nominees");
static_assert(__builtin_offsetof(migrateClientData_t, lasthostTimeMS) == 0x134,
              "migrateClientData_t.lasthostTimeMS");

void PartyMigrate_ClientRead(PartyData_s *party, ControllerIndex_t localControllerIndex, msg_t *msg);

#ifdef T6_STORE
// What the host has of a client's test packets (16 bytes: the server's peerResults_t has the first two only).
struct migrateHostPeerResults_t
{
	int receivedPacketCount;
	int totalLatencyMS;
	float unknown8;  // the third number of the client's heartbeat answer
	int unknownC;
};

struct migrateHostData_t
{
	unsigned long long nominees[18];
	migrateHostPeerResults_t peerResults[18];
	ClientNum_t tokenHolder;
	unsigned int missingPeerLimit;
};
static_assert(sizeof(migrateHostData_t) == 0x1B8, "migrateHostData_t (Store)");  // cleared by 1401CC160
#endif
