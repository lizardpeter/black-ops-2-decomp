// client_mp/party.h: the lobby and party state (only what the reconstruction reads so far).
#pragma once

#include "qcommon/qcommon.h"
#include "universal/dvar.h"

// The most members a party has (the bounds assert's text shows it expanded: "(unsigned)(18)").
#define MAX_PARTY_MEMBERS 18

// A banned player kept for a while (0x10 bytes in both builds).
struct lobbyBanSlot_t
{
	unsigned long long bannedXuid;
	int banTime;
};
static_assert(sizeof(lobbyBanSlot_t) == 0x10, "lobbyBanSlot_t");

// The party's host (0x80 bytes in both builds: no pointers).
struct PartyHostDetails
{
	netadr_t addr;
	unsigned char sessionInfo[0x3D];  // XSESSION_INFO (0x3D bytes), not mapped yet
	unsigned long long xuid;
	int lastPacketTime;
	int lastPacketSentTime;
	int numPrivateSlots;
	int numPublicSlots;
	ClientNum_t hostNum;
	bool accepted;
	unsigned int challenge;
	bool isDedicated;
};
static_assert(sizeof(PartyHostDetails) == 0x80, "PartyHostDetails");
static_assert(__builtin_offsetof(PartyHostDetails, xuid) == 0x58, "PartyHostDetails");
static_assert(__builtin_offsetof(PartyHostDetails, hostNum) == 0x70, "PartyHostDetails");

// A party member (0x140 bytes on the server, 0x148 in the Store: a pointer-sized field widens before player).
// Only status and player are read by reconstructed code so far; the rest is padded, named from the server PDB
// (SessionData pointers / migrateData / PartyProfiles and so on are not mapped yet).
struct PartyMember
{
	unsigned char status;
#ifdef T6_STORE
	char unknown1[0x38 - 1];  // 0x01..0x37
#else
	char unknown1[0x30 - 1];  // 0x01..0x2F
#endif
	unsigned long long player;
	char gamertag[32];
	char unknown2[0x108 - 32];  // the rest of the 0x140 / 0x148-byte member
};
#ifdef T6_STORE
static_assert(sizeof(PartyMember) == 0x148, "PartyMember (Store)");
static_assert(__builtin_offsetof(PartyMember, player) == 0x38, "PartyMember.player (Store)");
static_assert(__builtin_offsetof(PartyMember, gamertag) == 0x40, "PartyMember.gamertag (Store)");  // 14044DA7F
#else
static_assert(sizeof(PartyMember) == 0x140, "PartyMember");
static_assert(__builtin_offsetof(PartyMember, player) == 0x30, "PartyMember.player");
#endif

// PartyData_s: 0xB238 bytes on the server. The Store's is larger (g_partyData 142D66F70, g_lobbyData 142D72DE0);
// its Party_ShouldDisplayChangelistWarning (1401CBFE0) reads inParty at +0xA094 and hostChangelist at +0xBDDC, its
// PartyHost_HandleJoinPartyRequest (1401E7820) the bans at +0x9E30 (through g_lobbyData), currentHost.hostNum at
// +0x9FA8 and partyId at +0xA0CC. partyMembers (19 members) is at +0x208 on the server (PDB) and +0x210 in the
// Store, where member.player is at +0x248 (142D671B8, stride 0x148; PartyMigrate_ClientRead 1401EF000).
struct PartyData_s
{
#ifdef T6_STORE
	struct SessionData *session;
	struct SessionData *presenceSession;
	char pad0[0x210 - 0x10];
	PartyMember partyMembers[19];
	char pad0b[0x9E30 - 0x1A68];
	lobbyBanSlot_t lobbyBans[16];
	int partyJoinTime;
	PartyHostDetails currentHost;
	char pad1[0xA061 - 0x9FB8];
	bool readyToStart;  // hostData.readyToStart
	char pad1b[0xA08C - 0xA062];
	int areWeHost;
	int joiningAnotherParty;
	int inParty;
	int party_systemActive;
	char pad2[0xA0CC - 0xA09C];
	int partyId;
	char pad3[0xA0D8 - 0xA0D0];
	unsigned int mapPackFlags;  // the content packs that everybody has
	char pad3b[0xBDBC - 0xA0DC];
	unsigned char playlistHistory[8];  // names made up: the entries that were played last
	int playlistHistoryPos;
	char pad3c[0xBDDC - 0xBDC8];
	int hostChangelist;
#else
	char pad0[0x208];
	PartyMember partyMembers[19];
	char pad0b[0x9290 - 0x19C8];
	lobbyBanSlot_t lobbyBans[16];
	int partyJoinTime;
	PartyHostDetails currentHost;
	char pad1[0x94F4 - 0x9418];
	int inParty;
	char pad2[0x9528 - 0x94F8];
	int partyId;
	char pad3[0xB228 - 0x952C];
	int hostChangelist;
	char pad4[0xB238 - 0xB22C];
#endif
};
#ifdef T6_STORE
static_assert(__builtin_offsetof(PartyData_s, partyMembers) == 0x210, "PartyData_s.partyMembers (Store)");
static_assert(__builtin_offsetof(PartyData_s, partyMembers[0].player) == 0x248, "PartyData_s.player (Store)");
static_assert(__builtin_offsetof(PartyData_s, lobbyBans) == 0x9E30, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, currentHost) == 0x9F38, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, areWeHost) == 0xA08C, "PartyData_s.areWeHost (Store)");
static_assert(__builtin_offsetof(PartyData_s, joiningAnotherParty) == 0xA090, "PartyData_s.joiningAnotherParty (Store)");
static_assert(__builtin_offsetof(PartyData_s, inParty) == 0xA094, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, party_systemActive) == 0xA098, "PartyData_s.party_systemActive (Store)");
static_assert(__builtin_offsetof(PartyData_s, partyId) == 0xA0CC, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, hostChangelist) == 0xBDDC, "PartyData_s (Store)");
#else
static_assert(sizeof(PartyData_s) == 0xB238, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, partyMembers) == 0x208, "PartyData_s.partyMembers");
static_assert(__builtin_offsetof(PartyData_s, partyMembers[0].player) == 0x238, "PartyData_s.player");
static_assert(__builtin_offsetof(PartyData_s, lobbyBans) == 0x9290, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, currentHost) == 0x9398, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, inParty) == 0x94F4, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, partyId) == 0x9528, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, hostChangelist) == 0xB228, "PartyData_s");
#endif

// A joining subparty's member (0x10 bytes on the server, 0x18 in the Store: gamertag widens).
struct SubpartyMember
{
	int memberIndex;
	char *gamertag;
	int lastTeam;
	unsigned int affinityBits;
};

// A joining subparty (0x14C bytes on the server, 0x1E0 in the Store).
struct SubpartyInfo
{
	SubpartyMember members[MAX_PARTY_MEMBERS];
	bool links[MAX_PARTY_MEMBERS];
	int count;
	float skill;
	int skillRanking;
	int searchStartUTC;
	int score;
	int team;
};
#ifdef T6_STORE
static_assert(sizeof(SubpartyInfo) == 0x1E0, "SubpartyInfo (Store)");
static_assert(__builtin_offsetof(SubpartyInfo, count) == 0x1C4, "SubpartyInfo (Store)");
#else
static_assert(sizeof(SubpartyInfo) == 0x14C, "SubpartyInfo");
static_assert(__builtin_offsetof(SubpartyInfo, count) == 0x134, "SubpartyInfo");
#endif

// PartyHost_AttemptJoinParty's answer: why the join failed, or the challenge sent back with the accept.
struct JoinPartyResponse
{
	const char *failureReason;
	unsigned int challenge;
};

struct XNADDR
{
	unsigned char addrBuff[37];
};

struct liveAddr
{
	XNADDR xnaddr;
};

// An address with its DemonWare form (0x3C bytes in both builds).
struct platformNetAdr
{
	netadr_t netAddr;
	liveAddr liveaddr;
};
static_assert(sizeof(platformNetAdr) == 0x3C, "platformNetAdr");

extern PartyData_s g_lobbyData;
extern PartyData_s g_partyData;
extern const dvar_t *party_maxChangeListDiff;
extern const dvar_t *party_disconnectPlayerOnJoinFailed;
extern const dvar_t *party_forceJoinFailureReason;  // the server's only: the Store has no such dvar

class bdSecurityID;

// party.cpp
int Party_CountMembersAtAddr(PartyData_s *party, netadr_t addr, int startSlot);
void Party_MsgPrint(netsrc_t sock, netadr_t adr, const char *data, bool doubleSend);
bool Party_NetAdrToPlatformNetAdr(netadr_t netAddr, platformNetAdr *platNetAddr);
bool Party_ShouldDisplayChangelistWarning(PartyData_s *party);
int Party_IsInTempBannedXuidList(unsigned long long xuid);

// partyhost.cpp
void Party_CloseDWConnectionIfDone(PartyData_s *party, netadr_t addr);
bool PartyHost_AttemptJoinParty(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	int netVersion, int msgChecksum, int playlistVersion, int playlistID, unsigned long long lanChalRespKey, int ping,
	int newSubPartyCount, int clientChangeList, SubpartyInfo *newSubParties, JoinPartyResponse *response);
void PartyHost_HandleJoinPartyRequest(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg);

// DW/dwNet.cpp
bool dwNetadrToCommonAddr(netadr_t netadr, unsigned char *commonAddrBuf, const unsigned int commonAddrBufSize,
	bdSecurityID *const id);
bool dwCloseConnection(netadr_t *const netadr);
