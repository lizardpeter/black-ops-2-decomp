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

// Types from the server PDB; sizes differ only where noted.
struct bdSecurityIDBytes  // a bdSecurityID (the class itself is DemonWare's)
{
	unsigned char ab[8];
};

struct XSESSION_INFO
{
	bdSecurityIDBytes sessionID;
	XNADDR hostAddress;
	unsigned char keyExchangeKey[16];  // a bdSecurityKey
};
static_assert(sizeof(XSESSION_INFO) == 0x3D, "XSESSION_INFO");

// The party's host (0x80 bytes in both builds: no pointers).
struct PartyHostDetails
{
	netadr_t addr;
	XSESSION_INFO sessionInfo;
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

struct PartyMemberTeam
{
	int team;
	int switchTeam;
	int switchTeamTime;
	int lastTeam;
};

struct PartySceNpId
{
	char handle[20];
	unsigned char opt[8];
	unsigned char reserved[8];
};

// PartyMember::status: 0 no member, 3 and above a player who is there (the servers' PartyMember tests are all
// against these values; the PDB has no enum for them)

// A party member (0x140 bytes on the server, 0x148 in the Store, which has 8 bytes more before player).
struct PartyMember
{
	unsigned char status;
	int ackedMembers;
	int lastPacketTime;
	int lastHeartbeatTime;
	int lastPartyStateAck;
	int lastDemoHeartBeatTime;
	unsigned int challenge;
	int subpartyIndex;
	int reportedConnState;  // connstate_t (client/client.h)
	bool invited;
	bool headsetPresent;
	bool inLivePartyVoice;
	bool inLivePartyTalking;
	bool finishedLoadingDemo;
	bool isReady;
	bool isGuest;
	bool isSplitscreenClient;
#ifdef T6_STORE
	unsigned char unknown2C[4];
#endif
	int natType;  // Store: +0x30, IsMatchMakingImpactedDueToParty 1406D3D10
#ifdef T6_STORE
	unsigned char unknown34[4];
#endif
	unsigned long long player;
	char gamertag[32];
	ControllerIndex_t localControllerIndex;
	int playerEmblem;
	PartySceNpId npid;
	char clanAbbrev[5];
	bool clanAbbrev_IsEliteValidated;
	int codPoints;
	unsigned int affinityBits;
	platformNetAdr platformAddr;
	int availableMapPackFlags;
	bdSecurityIDBytes privatePartyId;
	int rank;      // rankPosition in a league
	int prestige;  // divisionID in a league
	int deaths;
	float skillRating;
	float skillVariance;
	PartyMemberTeam teamInfo;
	int score;
	int vetoedMap;
	int downloadPercent;
	bool readyForPlayback;
	int maximumPing;
	int specialFlags;
	int clanTagFeature;
	int voiceConnectivityBits;
	unsigned long long leagueTeamID;
	int leagueMemberCount;
	int searchStartUTC;
	int uploadBandwidth;
	unsigned char probation;
	unsigned char recentPlaylistEntries[3];
	unsigned int serverchallenge;
	int serverChallengeDeadline;
};
#ifdef T6_STORE
static_assert(sizeof(PartyMember) == 0x148, "PartyMember (Store)");
static_assert(__builtin_offsetof(PartyMember, finishedLoadingDemo) == 0x28, "PartyMember (Store)");  // 1401E0660
static_assert(__builtin_offsetof(PartyMember, player) == 0x38, "PartyMember.player (Store)");
static_assert(__builtin_offsetof(PartyMember, gamertag) == 0x40, "PartyMember.gamertag (Store)");  // 14044DA7F
static_assert(__builtin_offsetof(PartyMember, platformAddr) == 0x9C, "PartyMember (Store)");  // 1401DEE80
static_assert(__builtin_offsetof(PartyMember, teamInfo) == 0xF8, "PartyMember (Store)");      // 1401C8920
#else
static_assert(sizeof(PartyMember) == 0x140, "PartyMember");
static_assert(__builtin_offsetof(PartyMember, player) == 0x30, "PartyMember.player");
static_assert(__builtin_offsetof(PartyMember, teamInfo) == 0xF0, "PartyMember.teamInfo");
#endif

struct MigrateMemberData
{
	ClientNum_t nominee;
	int nomineeUpload;
	int nomineeNAT;
	bool nomineeOnLSP;
	bool heardFrom;
	int lastHeardFrom;
	int lastSentTo;
	bool inSameGeographicalRegion;
};

struct MigrateData
{
	int indexBits;
	int startTime;
	MigrateMemberData memberData[MAX_PARTY_MEMBERS];
};
static_assert(sizeof(MigrateData) == 0x200, "MigrateData");

struct PartyMemberProfile
{
	int updateTime;
	int sendTime;
	int ackTime;
	int acked;
	char DDL[1024];
};

enum PartyLeagueState
{
	LEAGUE_WAITING_FOR_STATS = 0,
	LEAGUE_FORMING_TEAMS = 1,
	LEAGUE_CANNOT_FORM_TEAMS = 2,
	LEAGUE_SENDING_OUTCOMES = 3,
	LEAGUE_READY_TO_GO = 4,
};

enum LeagueDataState
{
	LEAGUE_DATA_REQUESTING_BASE = 0,
	LEAGUE_DATA_BASE_RECEIVED = 1,
	LEAGUE_DATA_SENDING_OUTCOMES = 2,
	LEAGUE_DATA_OUTCOMES_ACKED = 3,
};

struct LeagueStats
{
	unsigned char data[0x34];  // not mapped yet
};

struct LeagueOutcomes
{
	LeagueStats base;
	LeagueStats winner;
	LeagueStats loser;
};

struct PartyMemberLeagueData
{
	LeagueDataState state;
	int stateChangeTime;
	int stateUpdateTime;
	unsigned long long teamID;
	unsigned long long subdivisionID;
	int divisionID;
	int memberCount;
	char teamName[32];
	LeagueOutcomes outcomes;
};
static_assert(sizeof(PartyMemberLeagueData) == 0xE8, "PartyMemberLeagueData");

struct PartyLeagueTeamData
{
	unsigned long long teamID;
	bool valid;
	char name[32];
};
static_assert(sizeof(PartyLeagueTeamData) == 0x30, "PartyLeagueTeamData");

struct PartyHostData
{
	int partyGameStateChangeTime;
	int partyStateChangeTime;
	int stateSequenceNumber;
	int expectedPlayers;
	int vetoPassTime;
	int uiState;
	int uiEvent;
	int uiEventTime;
	int sessionSendTime;
	int lastValidLeagueTime;
#ifdef T6_STORE
	unsigned char votePossible;
	bool readyToStart;  // IsServerRunning 1405B27D0; on the server the sixth of these seven
	bool unknown2A[3];  // the server's other flags, their order here not known
	bool startToggled;  // name made up: PartyHostToggleStart 1406B9B50 turns it over, PartyHostIsReadyToStart reads it
	bool fullyAwake;    // name made up: PartyHostFullyAwake 1406BA2C0 returns it
#else
	unsigned char votePossible;
	bool preloadingMap;
	bool firstLobby;
	bool migrateAfterRound;
	bool stopAfterRound;
	bool readyToStart;
	bool initialAckComplete;
#endif
};
static_assert(sizeof(PartyHostData) == 0x30, "PartyHostData");

struct partyMergeData_t
{
	int timeSinceLastJoin;
	int lastSessionSearch;
	int dedicatedState;  // MergeDedicatedState
};

struct PartyStatePacket_s
{
	int sequenceNumber;
	int totalSize;
	int size;
	int offset;
};

struct SessionData;

// PartyData_s: 0xB238 bytes on the server. The Store's is 0xBDF0 (g_partyData 142D66F70; other globals start at
// +0xBE58 from it; g_lobbyData 142D72DE0, others from +0xBDF0): wider pointers in SubpartyInfo and three members
// the server's PDB doesn't have. The offsets were checked against the functions named beside the asserts.
struct PartyData_s
{
	SessionData *session;
	SessionData *presenceSession;
	MigrateData migrateData;
	PartyMember partyMembers[19];
	PartyMemberProfile partyProfiles[19];
	PartyLeagueState leagueState;
	PartyMemberLeagueData memberLeagueData[19];
	PartyLeagueTeamData leagueTeamData[9];
	SubpartyInfo subparties[19];
	int subpartyCount;
	lobbyBanSlot_t lobbyBans[16];
	int partyJoinTime;
	PartyHostDetails currentHost;
	PartyHostDetails potentialHost;
	PartyHostData hostData;
	partyMergeData_t mergeData;
	float qosPercent;
	int qosSuccesses;
	int qosTotal;
	int localPlayerFlags[1];
	int lastMemberUpdateTime[1];
	int memberUpdateInterval[1];
	int areWeHost;
	int joiningAnotherParty;
	int inParty;
	int party_systemActive;
	int veto;
	bool enteringStartReadyState;
	bool ready;
	int wagerTime;
	int allowedTeams;
	bool teamBased;
	unsigned long long demoFileId;
	int demoFileSize;
	bool demoIsUserFile;
	bool finishedLoadingDemo;
	bool retryDemoDownload;
	unsigned long long demoAuthorXUID;
#ifdef T6_STORE
	int privacyStatus;  // name made up: the profile stat party_privacyStatus, 140199220 stores it here
#endif
	int partyId;
	int nextSessionSearchTime;
	int mapPackSearchFlags;
	int mapPackFlags;
	unsigned long long leagueTeamID;
	char leagueTeamName[32];
	int lastPartyStateTime;
	int gameStartTime;
	int interEndTime;
	int partyTimer;
#ifdef T6_STORE
	int unknownA118;  // not in the server's PDB
#endif
	int restartMatchmakingTimer;
	int goResumeTime;
	int hostTimeouts;
	unsigned char lobbyFlags;
	PartyData_s *partyToNotify;
	bool registeredWithArbitration;
	bool rejoining;
	unsigned char stateMsgBuf[7200];
	PartyStatePacket_s partyStatePackets[6];
	unsigned char lastEntries[8];
	int currentEntry;
	int lastQosEntry;
	bool qosDataReady;
	int lobbyBeginTime;
	bool stateParsed;
	int soundEvents;
	int hostChangelist;
	int partyStartTimeMs;
	int nextChallengeSend;
	unsigned int serverChallenge;
};
#ifdef T6_STORE
static_assert(sizeof(PartyData_s) == 0xBDF0, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, partyMembers) == 0x210, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, partyMembers[0].player) == 0x248, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, memberLeagueData) == 0x67A0, "PartyData_s (Store)");  // 1401DB6F0
static_assert(__builtin_offsetof(PartyData_s, subpartyCount) == 0x9E28, "PartyData_s (Store)");  // 1401DCC20
static_assert(__builtin_offsetof(PartyData_s, lobbyBans) == 0x9E30, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, currentHost) == 0x9F38, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, potentialHost) == 0x9FB8, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, hostData.readyToStart) == 0xA061, "PartyData_s (Store)");  // 1405B27D0
static_assert(__builtin_offsetof(PartyData_s, hostData) == 0xA038, "PartyData_s (Store)");  // 1401CC160 (uiEvent +0x14)
static_assert(__builtin_offsetof(PartyData_s, mergeData) == 0xA068, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, areWeHost) == 0xA08C, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, joiningAnotherParty) == 0xA090, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, inParty) == 0xA094, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, party_systemActive) == 0xA098, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, demoFileId) == 0xA0B0, "PartyData_s (Store)");  // 1401C7C80
static_assert(__builtin_offsetof(PartyData_s, partyId) == 0xA0CC, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, mapPackFlags) == 0xA0D8, "PartyData_s (Store)");  // 1401C8EF0
static_assert(__builtin_offsetof(PartyData_s, gameStartTime) == 0xA10C, "PartyData_s (Store)");  // 1401CC160
static_assert(__builtin_offsetof(PartyData_s, partyTimer) == 0xA114, "PartyData_s (Store)");  // 1401CC160
static_assert(__builtin_offsetof(PartyData_s, restartMatchmakingTimer) == 0xA11C, "PartyData_s (Store)");  // 1406B9AD0
static_assert(__builtin_offsetof(PartyData_s, lobbyFlags) == 0xA128, "PartyData_s (Store)");  // 1401CC160
static_assert(__builtin_offsetof(PartyData_s, partyToNotify) == 0xA130, "PartyData_s (Store)");  // 1401E49D0
static_assert(__builtin_offsetof(PartyData_s, rejoining) == 0xA139, "PartyData_s (Store)");  // 1401CC160
static_assert(__builtin_offsetof(PartyData_s, stateMsgBuf) == 0xA13A, "PartyData_s (Store)");  // 1401CF740
static_assert(__builtin_offsetof(PartyData_s, partyStatePackets) == 0xBD5C, "PartyData_s (Store)");  // 1401CF740
static_assert(__builtin_offsetof(PartyData_s, lastEntries) == 0xBDBC, "PartyData_s (Store)");  // 1401AF5B0
static_assert(__builtin_offsetof(PartyData_s, currentEntry) == 0xBDC4, "PartyData_s (Store)");  // 1401AF5B0
static_assert(__builtin_offsetof(PartyData_s, stateParsed) == 0xBDD4, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, hostChangelist) == 0xBDDC, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, serverChallenge) == 0xBDE8, "PartyData_s (Store)");  // 1401D17F0
#else
static_assert(sizeof(PartyData_s) == 0xB238, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, partyMembers) == 0x208, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, partyMembers[0].player) == 0x238, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, lobbyBans) == 0x9290, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, currentHost) == 0x9398, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, hostData) == 0x9498, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, inParty) == 0x94F4, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, partyId) == 0x9528, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, stateMsgBuf) == 0x9586, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, hostChangelist) == 0xB228, "PartyData_s");
#endif

// PartyHost_AttemptJoinParty's answer: why the join failed, or the challenge sent back with the accept.
struct JoinPartyResponse
{
	const char *failureReason;
	unsigned int challenge;
};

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
