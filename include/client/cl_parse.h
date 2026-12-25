// client/cl_parse.cpp: the client's network message parser (the Store's CL_ParseGamestate and its helpers).
#pragma once

#ifdef T6_STORE

#include "client/client.h"
#include "cgame_mp/cg_local_mp.h"
#include "demo/demo.h"
#include "live/live.h"
#include "physics/destructible.h"
#include "universal/dvar.h"

enum
{
	CS_GAME_VERSION = 0x2,
	CS_SERVERID = 0x3,
	CS_MESSAGE = 0x4,
	CS_SCORES1 = 0x5,
	CS_SCORES2 = 0x6,
	CS_CULLDIST = 0x7,
	CS_SUNLIGHT = 0x8,
	CS_SUNDIR = 0x9,
	CS_FOGVARS = 0xA,
	CS_MOTD = 0xB,
	CS_GAMEENDTIME = 0xC,
	CS_MAPCENTER = 0xD,
};

enum team_t : int
{
	TEAM_FREE = 0,
	TEAM_BAD = 0,
	TEAM_ALLIES = 1,
	TEAM_AXIS = 2,
	TEAM_THREE = 3,
	TEAM_FOUR = 4,
	TEAM_FIVE = 5,
	TEAM_SIX = 6,
	TEAM_SEVEN = 7,
	TEAM_EIGHT = 8,
	TEAM_NUM_PLAYING_TEAMS = 9,
	TEAM_SPECTATOR = 9,
	TEAM_NUM_TEAMS = 10,
	TEAM_LOCALPLAYERS = 11,
	TEAM_FIRST_PLAYING_TEAM = 1,
	TEAM_LAST_PLAYING_TEAM = 8,
};

// bgame/bg_faction.cpp's table (0x7C bytes): the ten team colors and the initialized flag.
struct FactionData
{
	vec3_t factionColor[10];
	bool initialized;
};
static_assert(sizeof(FactionData) == 0x7C, "FactionData");
static_assert(__builtin_offsetof(FactionData, initialized) == 0x78, "FactionData.initialized");

// physics/rope_gamestate.cpp's PhysConstraint at the Store's x64 layout (the fields Rope_ReadGameState inlines);
// the Store's array stride is 0xC8, so the rest is padded. clipMap_t's constraints fields are what the Store's
// inlined Rope_ReadGameState reads through `cm`.
struct PhysConstraint
{
	unsigned short targetname;
	int type;
	int attach_point_type1;
	int target_index1;
	unsigned char unknown10[0x20 - 0x10];  // target_ent1 .. attach_point_type2's preceding padding
	int attach_point_type2;
	int target_index2;
	unsigned char unknown28[0xB4 - 0x28];
	int centity_num[4];  // by local client: a light's entity, -1 for none
	unsigned char unknownC4[0xC8 - 0xC4];
};
static_assert(sizeof(PhysConstraint) == 0xC8, "PhysConstraint (Store)");
static_assert(__builtin_offsetof(PhysConstraint, type) == 0x4, "PhysConstraint.type");
static_assert(__builtin_offsetof(PhysConstraint, attach_point_type1) == 0x8, "PhysConstraint.attach_point_type1");
static_assert(__builtin_offsetof(PhysConstraint, target_index1) == 0xC, "PhysConstraint.target_index1");
static_assert(__builtin_offsetof(PhysConstraint, attach_point_type2) == 0x20, "PhysConstraint.attach_point_type2");
static_assert(__builtin_offsetof(PhysConstraint, target_index2) == 0x24, "PhysConstraint.target_index2");

// DynEntity/DynEntity_read.h: the Store's x64 layouts the inlined DynEnt_ReadGameState helpers use (the pose is
// written inline: quat at +0, origin at +0x10, radius at +0x1C), and the destroy event the server's "7" command
// runs (CG_DeployServerCommand 140155C50 reads the def's destroyFx +0x38, destroySound +0x40, destroyPieces +0x48,
// and clears bit 1 of the client's flags at +8): the server PDB's fields at their x64 offsets.
struct FxEffectDef;
struct XModel;
struct XModelPiece
{
	XModel *model;
	vec3_t offset;
};
static_assert(sizeof(XModelPiece) == 0x18 && __builtin_offsetof(XModelPiece, offset) == 8, "XModelPiece (x64)");
struct XModelPieces
{
	const char *name;
	int numpieces;
	XModelPiece *pieces;
};
static_assert(__builtin_offsetof(XModelPieces, numpieces) == 8 && __builtin_offsetof(XModelPieces, pieces) == 0x10,
              "XModelPieces (x64)");
struct DynEntityDef
{
	unsigned char unknown0[0x38];  // type, pose, xModel, destroyedxModel, brushModel, physicsBrushModel
	const FxEffectDef *destroyFx;
	unsigned int destroySound;
	XModelPieces *destroyPieces;
	void *physPreset;
	short physConstraints[4];  // indices of cm.constraints, 0x1FF for none
	unsigned char unknown60[0x6C - 0x60];  // health, flags, contents
	unsigned short targetname;             // script strings
	unsigned short target;
};
static_assert(sizeof(DynEntityDef) == 0x70, "DynEntityDef (Store)");
static_assert(__builtin_offsetof(DynEntityDef, physConstraints) == 0x58, "DynEntityDef.physConstraints (Store)");  // 14022EB20
static_assert(__builtin_offsetof(DynEntityDef, destroyFx) == 0x38, "DynEntityDef.destroyFx (Store)");
static_assert(__builtin_offsetof(DynEntityDef, destroySound) == 0x40, "DynEntityDef.destroySound (Store)");
static_assert(__builtin_offsetof(DynEntityDef, destroyPieces) == 0x48, "DynEntityDef.destroyPieces (Store)");
struct DynEntityClient
{
	void *physObjId;
	unsigned short flags;
	unsigned char unknownA[0x18 - 0xA];  // lightingHandle .. physicsStartTime
};
static_assert(sizeof(DynEntityClient) == 0x18, "DynEntityClient (Store)");
static_assert(__builtin_offsetof(DynEntityClient, flags) == 8, "DynEntityClient.flags (Store)");
struct DynEntityPose
{
	float quat[4];
	float origin[3];
	float radius;
};
static_assert(sizeof(DynEntityPose) == 0x20, "DynEntityPose (Store)");
static_assert(__builtin_offsetof(DynEntityPose, origin) == 0x10, "DynEntityPose.origin");
static_assert(__builtin_offsetof(DynEntityPose, radius) == 0x1C, "DynEntityPose.radius");

// The map's entities as text
struct MapEnts
{
	const char *name;
	const char *entityString;
	int numEntityChars;
};

struct clipMap_t
{
	const char *name;
	int isInUse;
	unsigned char unknownC[0x120 - 0xC];
	unsigned int numSubModels;  // CM_LoadAddonMapEnts_FastFile 140382F60
	struct cmodel_t *cmodels;
	unsigned char unknown130[0x148 - 0x130];
	MapEnts *mapEnts;
	unsigned char unknown150[0x1B0 - 0x150];
	unsigned short originalDynEntCount;
	unsigned short dynEntCount[4];
	unsigned char unknown1BA[0x1C0 - 0x1BA];
	DynEntityDef *dynEntDefList[2];
	DynEntityPose *dynEntPoseList[2];
	DynEntityClient *dynEntClientList[2];
	unsigned char unknown1F0[0x220 - 0x1F0];
	int num_constraints;
	PhysConstraint *constraints;
	int max_ropes;
	void *ropes;
	unsigned int checksum;
};
static_assert(__builtin_offsetof(clipMap_t, mapEnts) == 0x148, "clipMap_t.mapEnts (Store)");
static_assert(__builtin_offsetof(clipMap_t, originalDynEntCount) == 0x1B0, "clipMap_t.originalDynEntCount (Store)");
static_assert(__builtin_offsetof(clipMap_t, dynEntCount) == 0x1B2, "clipMap_t.dynEntCount (Store)");
static_assert(__builtin_offsetof(clipMap_t, dynEntDefList) == 0x1C0, "clipMap_t.dynEntDefList (Store)");
static_assert(__builtin_offsetof(clipMap_t, dynEntPoseList) == 0x1D0, "clipMap_t.dynEntPoseList (Store)");
static_assert(__builtin_offsetof(clipMap_t, dynEntClientList) == 0x1E0, "clipMap_t.dynEntClientList (Store)");
static_assert(__builtin_offsetof(clipMap_t, num_constraints) == 0x220, "clipMap_t.num_constraints (Store)");
static_assert(__builtin_offsetof(clipMap_t, constraints) == 0x228, "clipMap_t.constraints (Store)");
static_assert(__builtin_offsetof(clipMap_t, max_ropes) == 0x230, "clipMap_t.max_ropes (Store)");
static_assert(__builtin_offsetof(clipMap_t, ropes) == 0x238, "clipMap_t.ropes (Store)");

// The System Link challenge/response records (18 entries of 0x18 bytes at 14426E180; the response at +0x10).
struct LanChallengeResponse
{
	unsigned long long challenge;
	int sendTime;
	int unknownC;
	unsigned long long response;
};
static_assert(sizeof(LanChallengeResponse) == 0x18, "LanChallengeResponse");
static_assert(__builtin_offsetof(LanChallengeResponse, response) == 0x10, "LanChallengeResponse.response");

struct GlassesClient;

// The globals CL_ParseGamestate and its inlined helpers read (Store addresses recorded in records/names.tsv).
extern "C" unsigned int store_sessionModeFlags;  // 143ED9A14, "store_sessionModeFlags"/sSessionModeState
extern "C" unsigned int store_143ED8224;         // 143ED8224, session mode flags word
extern const dvar_t *cl_splitscreenGamestateHack;  // 140E62688
extern const dvar_t *cl_bspmismatchFatal;          // 140E62680
extern const dvar_t *cl_paused;                    // 141F04888
extern const dvar_t *sv_running;                   // 141F048F0
extern const dvar_t *lui_checksum_enabled;         // 141F037A8
extern const dvar_t *lanChallengeResponse;         // 142581728
extern unsigned int s_luiChecksum;                 // 1443C5628
extern int com_frameNumber;                        // 141F04864
extern "C" const void *configStringTable;          // 144129C70
extern "C" int configStringTableChecksum;          // 144129C68
extern FactionData s_factionData;                  // 143BFAD80
extern destructible_gamestate s_destructible_gamestates[1][32];  // 142215670
extern int s_num_destructible_gamestates[1];       // 1421ED620
extern clipMap_t cm;                               // 141EF8680
extern LanChallengeResponse s_lanChallengeResponses[18];  // 14426E180
extern GlassesClient *clGlasses;                   // 1425A31B0
extern "C" short clientObjMap[];                   // 143FCD390, qcommon/dobj_management.cpp: short[18 * 0x701]
extern "C" unsigned char objBuf[];                 // 143F85390, qcommon/dobj_management.cpp: DObj objects, stride 0x90

// client/cl_parse.cpp and its callees (the prototypes are the server PDB's where the Store keeps the same form).
void Con_Close(LocalClientNum_t localClientNum);
void R_BeginRemoteScreenUpdate();
void R_EndRemoteScreenUpdate();
void Sys_SyncDatabase();
void Sys_GumpLoaded();
void CL_SystemInfoChanged();  // Store: no local-client argument (1401B9BE0)
void CL_DownloadsComplete(LocalClientNum_t localClientNum);
void DynEnt_ReadGameState(msg_t &msg, LocalClientNum_t localClientNum);
void CreateRopes(LocalClientNum_t localClientNum);
char *MSG_ReadString(msg_t *msg, char *string, unsigned int maxChars);
int MSG_ReadBits(msg_t *msg, int bits);
int MSG_ReadDeltaEntity(msg_t *msg, int baselineEntity, const void *from, void *to, int baseline);
void CL_ParseConfigStrings_Internal(LocalClientNum_t localClientNum, msg_t *msg,
                                    void (*storeHandler)(int index, const char *s));
bool Com_GametypeSettings_Read(msg_t *msg);
void CCS_LoadConstantConfigStrings(const char *mapName);  // Store: one argument (14043B320)
int CCS_GetChecksum();
void CL_AddReliableCommand(LocalClientNum_t localClientNum, const char *text);
void CL_WritePacket(LocalClientNum_t localClientNum);
const char *BG_GetFactionForTeam(team_t team, const char *mapName);
bool BG_GetFactionColor(const char *factionName, vec4_t &color);
void GlassesClient_ParseSnapshot(int oldReadcount, LocalClientNum_t localClientNum, msg_t *msg, bool flag);

void CL_ParseGamestate(LocalClientNum_t localClientNum, msg_t *msg);

#endif
