// qcommon: common.cpp, cmd.cpp, and the types other files share from them.
#pragma once

enum errorParm_t
{
	ERR_FATAL = 0,
	ERR_DROP = 1,
	ERR_FROM_STARTUP = 2,
	ERR_SERVERDISCONNECT = 3,
	ERR_DISCONNECT = 4,
	ERR_SCRIPT = 5,
	ERR_SCRIPT_DROP = 6,
	ERR_LOCALIZATION = 7,
};

enum LocalClientNum_t
{
	INVALID_LOCAL_CLIENT = -1,
	LOCAL_CLIENT_0 = 0,
};

enum ControllerIndex_t
{
	INVALID_CONTROLLER_PORT = -1,
	CONTROLLER_INDEX_0 = 0,
};

enum ClientNum_t
{
	INVALID_CLIENT_INDEX = -1,
	CLIENT_INDEX_0 = 0,
	CLIENT_INDEX_COUNT = 18,
};

// q_shared.h: a client's and an actor's networked state (server PDB sizes); only fields read by the reconstruction are named.
struct alignas(8) clientState_s  // 8-aligned: it holds 64-bit fields (demoSnapshotData.client at 0x6F598)
{
	int clientIndex;  // ClientNum_t (9999 ends a frame's list in the parse ring)
	int team;  // team_t
	int ffaTeam;  // ffa_team_t
	unsigned char unknownC[0x120 - 0xC];
};
static_assert(sizeof(clientState_s) == 0x120, "clientState_s");

struct actorState_s
{
	int actorIndex;
	unsigned char unknown4[0x64 - 4];  // entityNum ..
};
static_assert(sizeof(actorState_s) == 0x64, "actorState_s");

// com_clients.cpp
#define MAX_LOCAL_CLIENTS 1  // a macro: the bounds asserts' text shows it expanded

enum UIContextIndex_t
{
	INVALID_UI_CONTEXT = -1,
	UI_CONTEXT_0 = 0,
};

enum netsrc_t
{
	NS_NULL = -1,
	NS_CLIENT1 = 0,
	NS_CLIENT2 = 1,
	NS_CLIENT3 = 2,
	NS_CLIENT4 = 3,
	NS_SERVER = 4,
	NS_MAXCLIENTS = 4,
	NS_PACKET = 5,
};

// net_chan.cpp: an address (0x14 bytes, no pointers: the same layout in both builds)
enum netadrtype_t
{
	NA_BOT = 0,
	NA_BAD = 1,
	NA_LOOPBACK = 2,
	NA_BROADCAST = 3,
	NA_IP = 4,
};

struct netadr_t
{
	union
	{
		unsigned char ip[4];
		unsigned int inaddr;
	};
	unsigned short port;
	netadrtype_t type;
	netsrc_t localNetID;
	unsigned short serverID;
};
static_assert(sizeof(netadr_t) == 0x14, "netadr_t");
static_assert(__builtin_offsetof(netadr_t, type) == 0x8, "netadr_t");

bool NET_OutOfBandPrint(netsrc_t sock, netadr_t adr, const char *data);
bool Sys_IsLANAddress(netadr_t adr);  // win_net.cpp: a private, link-local or loopback address, or this machine's

// net_chan.cpp: a connection's channel, up to the last field reconstructed code reads (0x6C8 bytes on the server).
// Its two pointers widen in the Store build (SV_SendClientMessages 1403E0DB0 reads unsentFragments at +0x3C,
// unsentOnLoan +0x40, unsentBuffer +0x50, lowest_send_count +0xF0 of the client's netchan).
struct netchan_t
{
	int outgoingSequence;
	netsrc_t sock;
	int dropped;
	int incomingSequence;
	netadr_t remoteAddress;
	int qport;
	int fragmentSequence;
	int fragmentLength;
	unsigned char *fragmentBuffer;
	int fragmentBufferSize;
	int unsentFragments;
	int unsentOnLoan;
	int unsentFragmentStart;
	int unsentLength;
	unsigned char *unsentBuffer;
	int unsentBufferSize;
	int reliable_fragments;
	unsigned char fragment_send_count[128];
	unsigned int fragment_ack[4];
	int lowest_send_count;
	// prof: not read yet
};
static_assert(__builtin_offsetof(netchan_t, remoteAddress) == 0x10, "netchan_t.remoteAddress");
#ifdef T6_STORE
static_assert(__builtin_offsetof(netchan_t, unsentFragments) == 0x3C, "netchan_t.unsentFragments");
static_assert(__builtin_offsetof(netchan_t, unsentOnLoan) == 0x40, "netchan_t.unsentOnLoan");
static_assert(__builtin_offsetof(netchan_t, unsentBuffer) == 0x50, "netchan_t.unsentBuffer");
static_assert(__builtin_offsetof(netchan_t, lowest_send_count) == 0xF0, "netchan_t.lowest_send_count");
#else
static_assert(__builtin_offsetof(netchan_t, unsentFragments) == 0x38, "netchan_t.unsentFragments");
static_assert(__builtin_offsetof(netchan_t, unsentBuffer) == 0x48, "netchan_t.unsentBuffer");
static_assert(__builtin_offsetof(netchan_t, lowest_send_count) == 0xE4, "netchan_t.lowest_send_count");
#endif

// msg.cpp: a network message being read (0x30 bytes on the server, 0x38 in the Store: its two pointers widen)
struct msg_t
{
	int overflowed;
	int readOnly;
	unsigned char *data;
	unsigned char *splitData;
	int maxsize;
	int cursize;
	int splitSize;
	int readcount;
	int bit;
	int lastEntityRef;
	int flush;
	netsrc_t targetLocalNetID;
};
#ifdef T6_STORE
static_assert(sizeof(msg_t) == 0x38, "msg_t (Store)");
static_assert(__builtin_offsetof(msg_t, readcount) == 0x24, "msg_t (Store)");  // MSG_ReadByte 1403AD200
#else
static_assert(sizeof(msg_t) == 0x30, "msg_t");
static_assert(__builtin_offsetof(msg_t, readcount) == 0x1C, "msg_t");
#endif

int MSG_ReadBit(msg_t *msg);
int MSG_ReadByte(msg_t *msg);
int MSG_ReadShort(msg_t *msg);
int MSG_ReadLong(msg_t *msg);
void MSG_ReadData(msg_t *msg, void *data, int len);
char *MSG_ReadString(msg_t *msg, char *string, unsigned int maxChars);
unsigned long long MSG_ReadInt64(msg_t *msg);
float MSG_ReadFloat(msg_t *msg);

// msg.cpp: MSG_ReadBitsCompress' Huffman tree node (left/right pointers, symbol at +0x1C; 0x101 is internal).
// The Store build inlines the traversal; the server calls Huff_offsetReceive.
#define MSG_DECOMPRESSED_MAX 0x10000
#ifdef T6_STORE
struct HuffNode
{
	HuffNode *left;
	HuffNode *right;
	HuffNode *parent;
	int weight;
	int symbol;
};
static_assert(__builtin_offsetof(HuffNode, symbol) == 0x1C, "HuffNode.symbol");
extern "C" HuffNode *msgHuff_decompressorTree;  // Store: 142085878, msgHuff.compressDecompress.tree
int MSG_ReadBitsCompress(const unsigned char *from, int size, unsigned char *to);  // 1403AC490
#else
int MSG_ReadBitsCompress(const unsigned char *from, int size, unsigned char *to, int toSizeBytes);  // 006CA2E0
#endif
int Com_DecompressWithZLib(const unsigned char *from, int inSizeBytes, unsigned char *to, int outSizeBytes);

// Entity state delta fields (the server PDB's NetField, NetFieldList and BitField). The Store's NetField is 0x18
// bytes, without the server's two debug strings; named from the server's.
#ifdef T6_STORE
struct NetField
{
	const char *name;
	int offset;  // of the field in its structure (BG_GetFieldOffset 1400B1380)
	int size;
	int bits;
	unsigned char changeHints;  // 2: read again after the changed fields (MSG_ReadDeltaFields 1403AE134)
	unsigned char unknown15[0x18 - 0x15];
};
static_assert(sizeof(NetField) == 0x18, "NetField (Store)");                   // MSG_ReadDeltaEntity 1403B0DF7
static_assert(__builtin_offsetof(NetField, offset) == 8, "NetField.offset (Store)");
static_assert(__builtin_offsetof(NetField, bits) == 0x10, "NetField.bits (Store)");  // 1403B0E11
static_assert(__builtin_offsetof(NetField, changeHints) == 0x14, "NetField.changeHints (Store)");  // 1403AE130

// One row of rowSize words per baseline set of changed fields; MSG_ReadDeltaEntity picks a row by a Rice-Golomb
// index with mbits low bits.
struct BitField
{
	const unsigned int *array;
	unsigned int rowSize;
	unsigned int count;
	unsigned int mbits;
};

struct NetFieldList
{
	const NetField *array;
	unsigned int count;
	unsigned char unknownC[0x18 - 0xC];  // bbPrintRandMax, bbPrintCount, bbChecksum
	BitField bitFields;
};
static_assert(sizeof(NetFieldList) == 0x30, "NetFieldList (Store)");  // MSG_GetStateFieldListForEntityType 1403B8B44
static_assert(__builtin_offsetof(NetFieldList, count) == 0x8, "NetFieldList.count (Store)");
static_assert(__builtin_offsetof(NetFieldList, bitFields) == 0x18, "NetFieldList.bitFields (Store)");
static_assert(__builtin_offsetof(NetFieldList, bitFields.mbits) == 0x28, "BitField.mbits (Store)");  // 1403B0CD4

enum netFieldTypes_t
{
	NET_FIELD_TYPE_ARCHIVED_ENTITY = 0,
	NET_FIELD_TYPE_ARCHIVED_ENTITY_STATE = 1,
	NET_FIELD_TYPE_CLIENT_STATE = 2,
	NET_FIELD_TYPE_ACTORSTATE = 3,
	NET_FIELD_TYPE_PLAYERSTATE = 4,
	NET_FIELD_TYPE_OBJECTIVE = 5,
	NET_FIELD_TYPE_HUDELEMS = 6,
	NET_FIELD_TYPE_MATCHSTATE = 7,
	NET_FIELD_TYPE_COUNT = 8,
};

const NetFieldList *MSG_GetStateFieldListForEntityType(int eType, bool isPlayingDemo);
const NetFieldList *MSG_GetNetFieldList(netFieldTypes_t type, bool isPlayingDemo);
void MSG_ReadDeltaField(msg_t *msg, int time, const void *from, void *to, const NetField *field, int print,
                        bool noXor);
void MSG_CopyFieldOver(const NetField *stateFields, const void *from, void *to, int fieldNum);
int MSG_ReadNumFieldsSkipped(msg_t *msg, int skippedFieldBits);  // Store: no maxVal (it was assert-only)
void MSG_ReadDeltaFields(msg_t *msg, int time, const void *from, void *to, int numFields, const NetField *stateFields,
                         int skippedFieldBits);
int MSG_ReadBits(msg_t *msg, int bits);
int MSG_ReadDeltaEntity(msg_t *msg, int time, const void *from, void *to, int number);
// What MSG_WriteEntity and the writers around it know of the snapshot being written (Store: 0x28 bytes).
struct SnapshotInfo_s
{
	ClientNum_t clientNum;
	const void *client;  // clientHeader_t
	int snapshotDeltaTime;
	bool fromBaseline;
	bool archived;
	bool packetIsDelta;
	bool entJustUnlinked;
	bool entNeverChanges;
	bool demoSnapshot;
	int packetEntityType;
	bool packetEntityTypeArchived;
};
static_assert(sizeof(SnapshotInfo_s) == 0x28, "SnapshotInfo_s (Store)");
static_assert(__builtin_offsetof(SnapshotInfo_s, fromBaseline) == 0x14, "SnapshotInfo_s.fromBaseline (Store)");  // 1405EB965

enum DeltaFlags
{
	DELTA_FLAGS_NONE = 1,
	DELTA_FLAGS_FORCE = 0,
};

struct entityState_s;
int MSG_ReadDeltaClient(msg_t *msg, int time, const clientState_s *from, clientState_s *to, int number);
void MSG_WriteDeltaClient(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const clientState_s *from, const clientState_s *to,
                          int force);
int MSG_ReadDeltaActor(msg_t *msg, int time, const actorState_s *from, actorState_s *to, int number);
void MSG_WriteDeltaActor(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const actorState_s *from, const actorState_s *to,
                         int force);
void MSG_WriteEntityRemoval(SnapshotInfo_s *snapInfo, msg_t *msg, unsigned char *from, int indexBits, bool changeBit);
int MSG_WriteEntity(SnapshotInfo_s *snapInfo, msg_t *msg, int timeDeltaFrom, int timeDeltaTo, int time,
                    const entityState_s *from, const entityState_s *to, DeltaFlags flags);
void MSG_WriteEntityIndex(const SnapshotInfo_s *snapInfo, msg_t *msg, int index, int indexBits);
struct hudelem_s;
void MSG_ReadDeltaHudElems(msg_t *msg, int time, const hudelem_s *const from, hudelem_s *const to);  // 31 elements
struct playerState_s;
void MSG_ReadDeltaPlayerstate(LocalClientNum_t localClientNum, msg_t *msg, int time, const playerState_s *from,
                              playerState_s *to, bool predictedFieldsIgnoreXor, ClientNum_t clientNum);
#endif

enum clientplatform_t
{
	CLIENT_PLATFORM_PC = 0,
	CLIENT_PLATFORM_PS3 = 1,
	CLIENT_PLATFORM_XENON = 2,
	CLIENT_PLATFORM_WIIU = 3,
	MAX_CLIENT_PLATFORMS = 4,
};

enum LastInput_t
{
	LAST_INPUT_GAMEPAD = 0,
	LAST_INPUT_MOUSEMOVE = 1,
	LAST_INPUT_MOUSECLICK = 2,
	LAST_INPUT_KEYBOARD = 3,
};

struct ClientGameState
{
	int flags;
	LocalClientNum_t localClientNum;
	ControllerIndex_t controllerIndex;
	UIContextIndex_t uiContextIndex;
	netsrc_t networkID;
	LastInput_t lastInput;
};
static_assert(sizeof(ClientGameState) == 0x18, "ClientGameState");

extern ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
extern LocalClientNum_t primaryLocalClient;

#ifdef T6_STORE
netsrc_t Com_LocalClient_GetNetworkID(LocalClientNum_t localClientNum);
bool Com_LocalClient_IsPrimary(LocalClientNum_t localClientNum);
bool Com_LocalClients_NoneBeingUsed();
ControllerIndex_t Com_ControllerIndexes_GetPrimary();
#endif
LocalClientNum_t Com_LocalClients_GetPrimary();
LocalClientNum_t Com_ControllerIndex_GetLocalClientNum(ControllerIndex_t controllerIndex);
ControllerIndex_t Com_LocalClient_GetControllerIndex(LocalClientNum_t localClientNum);
netsrc_t Com_ControllerIndex_GetNetworkID(ControllerIndex_t controllerIndex);

// cmd.cpp: the command buffer
void Cbuf_AddText(LocalClientNum_t localClientNum, const char *text);
void Cbuf_Execute(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex);

// common.cpp: startup
void Com_ExecStartupConfigs(LocalClientNum_t localClientNum, const char *configFile);
UIContextIndex_t Com_LocalClient_GetUIContextIndex(LocalClientNum_t localClientNum);

// com_sessionmodes.cpp: which kinds of session are on (a bit per mode)
enum eSessionModes
{
	SESSIONMODE_OFFLINE = 0,
	SESSIONMODE_SYSTEMLINK = 1,
	SESSIONMODE_ONLINE = 2,
	SESSIONMODE_PRIVATE = 3,
	SESSIONMODE_ZOMBIES = 4,
	SESSIONMODE_MAX = 5,
	INVALID_SESSIONMODE = 6,
};
bool Com_SessionMode_IsMode(eSessionModes mode);
bool Com_SessionMode_CanPauseZombiesGame();
void Com_LocalClient_LastInput_Set(LocalClientNum_t localClientNum, LastInput_t lastInput);
LastInput_t Com_LocalClient_LastInput_Get(LocalClientNum_t localClientNum);

// common.cpp
extern int com_frameTime;
void Com_Error(errorParm_t code, const char *fmt, ...);

// The dedicated server's build has no local client: code that needs one fails there unconditionally (its
// CG_GetEntity 00404450 calls Com_Error with no test). The Store build tests the dedicated dvar (1400A9960).
#ifdef T6_STORE
bool Com_IsDedicatedServer();
#else
inline bool Com_IsDedicatedServer()
{
	return true;
}
#endif

// common.cpp: slow motion (0x38 bytes in both builds)
struct SlowMotionCommon
{
	bool enable;
	int type;
	int delayMsec;
	float startTimescale;
	float endTimescale;
	int startMsec;
	int endMsec;
	float viewTimescale;
	bool viewEnable;
	int viewType;
	float viewStartTimescale;
	float viewEndTimescale;
	int viewStartMsec;
	int viewEndMsec;
};
static_assert(sizeof(SlowMotionCommon) == 0x38, "SlowMotionCommon");

extern SlowMotionCommon g_slowmoCommon;
float Com_ViewScaleMsec(float sec);
void Com_Printf(int channel, const char *fmt, ...);
void Com_DPrintf(int channel, const char *fmt, ...);
void Com_PrintWarning(int channel, const char *fmt, ...);
void Com_PrintError(int channel, const char *fmt, ...);

// sv_main_pc_mp.cpp (the dedicated server's answer)
bool Com_IsClientConsole();
clientplatform_t Com_GetClientPlatform();

// common.cpp
bool Com_UseRawUDP();

// cmd.cpp
const char *Cmd_Argv(int argIndex);

// A console command: the registered list is a chain of these, each a static of the code that adds it.
struct cmd_function_s
{
	cmd_function_s *next;
	const char *name;
	const char *autoCompleteDir;
	const char *autoCompleteExt;
	void (*function)();
};
static_assert(sizeof(cmd_function_s) == 5 * sizeof(void *), "cmd_function_s");

cmd_function_s *Cmd_FindCommand(const char *cmdName);
void Cmd_AddCommandInternal(const char *cmdName, void (*function)(), cmd_function_s *allocedCmd);
// The original's macro: one static command record per call site, named after the function.
#define Cmd_AddCommand(cmdName, function)                                     \
	do                                                                        \
	{                                                                         \
		T6_STATIC cmd_function_s function##_VAR T6_AT(T6_CMD_SCOPE, #function "_VAR"); \
		Cmd_AddCommandInternal(cmdName, function, &function##_VAR);           \
	} while (0)
struct itemDef_s;

struct CmdArgs
{
	int nesting;
	LocalClientNum_t localClientNum[8];
	ControllerIndex_t controllerIndex[8];
	itemDef_s *itemDef[8];
	int argshift[8];
	int argc[8];
	const char **argv[8];
	char textPool[8192];
	const char *argvPool[512];
	int usedTextPool[8];
	int totalUsedArgvPool;
	int totalUsedTextPool;
};

#ifdef T6_STORE
// t6mp_msstore: the tokenizer Cmd_TokenizeStringKernel 1403923A0 is passed 0x200 - totalUsedArgvPool ([args + 0x3128]),
// and its inlined end reads argc at [args + 0xA8 + 4 * nesting] (1401AD860)
static_assert(__builtin_offsetof(CmdArgs, argc) == 0xA8 && __builtin_offsetof(CmdArgs, argv) == 0xC8, "CmdArgs (Store)");
static_assert(__builtin_offsetof(CmdArgs, totalUsedArgvPool) == 0x3128, "CmdArgs (Store)");
#else
static_assert(__builtin_offsetof(CmdArgs, argc) == 0x84 && __builtin_offsetof(CmdArgs, totalUsedArgvPool) == 0x28E4,
              "CmdArgs");
#endif

extern CmdArgs g_cmd_args[2];
int Cmd_Argc();
void Cmd_TokenizeStringNoEval(const char *text_in);
void Cmd_EndTokenizedString();
void Cmd_ForEach(void (*callback)(const char *));

// collision (cm_trace): per-thread trace state, defined in q_shared.cpp
struct cbrush_t;
struct cmodel_t;
struct PhysGeomList;

struct TraceCheckCount
{
	unsigned short global;
	unsigned short *partitions;
	unsigned short *brushes;
};

struct TraceThreadInfo
{
	TraceCheckCount checkcount;
	cbrush_t *box_brush;
	cmodel_t *box_model;
	PhysGeomList **geoms;
};
