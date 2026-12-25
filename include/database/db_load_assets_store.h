// database/db_load.cpp, Store build: the assets' structures (the server PDB's types laid out for x64) and the loaders'
// variables, shared by the files the loaders are in.
#pragma once
#ifdef T6_STORE
#include <d3d11.h>

#include "EffectsCore/fx_load_obj.h"
#include "database/db_load_store.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "qcommon/cm_types_store.h"
#include "qcommon/keyvaluepairs_store.h"
#include "universal/com_stringtable_store.h"

struct FxEffectDef;
struct GfxImageLoadDef;
struct WeaponCamoMaterial;
struct XModel;

struct SndPatch
{
	const char *name;
	unsigned int elementCount;
	unsigned int *elements;
};
struct TracerDef
{
	const char *name;
	int type;
	Material *material;
	unsigned char unknown18[0x90 - 0x18];
};
struct PhysPreset
{
	const char *name;
	int flags;
	float mass;
	float bounce;
	float friction;
	float bulletForceScale;
	float explosiveForceScale;
	const char *sndAliasPrefix;
	unsigned char unknown28[0x60 - 0x28];
};
struct ScriptParseTree
{
	const char *name;
	int len;
	unsigned char *buffer;
};
struct Qdb
{
	const char *name;
	int len;
	unsigned char *buffer;
};
struct Slug
{
	const char *name;
	int len;
	unsigned char *buffer;
};
struct ddlDef_t;
struct ddlRoot_t
{
	const char *name;
	ddlDef_t *ddlDef;
};
struct gump_info_t
{
	const char *name;
	int size;
};
struct overlay_info_t
{
	const char *name;
	int size;
};
struct XGlobals
{
	const char *name;
	int xanimStreamBufferSize;
	int cinematicMaxWidth;
	int cinematicMaxHeight;
	int extracamResolution;
	float screenClearColor[4];
	int bigestGumpSize;
	int gumpsCount;
	gump_info_t gumps[32];
	int bigestOverlaySize;
	int overlayCount;
	overlay_info_t overlays[32];
};
struct GfxLightImage
{
	GfxImage *image;
	unsigned char samplerState;
};
struct GfxLightDef
{
	const char *name;
	GfxLightImage attenuation;
	int lmapLookupStart;
};
struct ComPrimaryLight
{
	unsigned char unknown0[0xC0];
	const char *defName;
};
struct ComWorld
{
	const char *name;
	int isInUse;
	unsigned int primaryLightCount;
	ComPrimaryLight *primaryLights;
};
struct LbColumnDef
{
	const char *name;
	int colId;
	int dwColIndex;
	bool hidden;
	const char *statName;
	int type;
	int precision;
	int agg;
	const char *localization;
	int uiCalColX;
	int uiCalColY;
};
struct LeaderboardDef
{
	const char *name;
	unsigned int id;
	int columnCount;
	int dwColumnCount;
	int xpColId;
	int prestigeColId;
	LbColumnDef *columns;
	int updateType;
	int trackTypes;
};
struct GlassDef
{
	const char *name;
	int maxHealth;
	float thickness;
	float minShardSize;
	float maxShardSize;
	float shardLifeProbablility;
	int maxShards;
	Material *pristineMaterial;
	Material *crackedMaterial;
	Material *shardMaterial;
	const char *crackSound;
	const char *shatterShound;
	const char *autoShatterShound;
	const FxEffectDef *crackEffect;
	const FxEffectDef *shatterEffect;
};
struct Glass
{
	unsigned int numCellIndices;
	unsigned short cellIndices[6];
	GlassDef *glassDef;
	unsigned int index;
	unsigned int brushModel;
	vec3_t origin;
	vec3_t angles;
	vec3_t absmin;
	vec3_t absmax;
	bool isPlanar;
	unsigned char numOutlineVerts;
	unsigned char binormalSign;
	vec2_t *outline;
	vec3_t outlineAxis[3];
	vec3_t outlineOrigin;
	float uvScale;
	float thickness;
};
struct Glasses
{
	const char *name;
	unsigned int numGlasses;
	Glass *glasses;
	unsigned char unknown18[0x48 - 0x18];
};
struct FootstepFXTableDef
{
	const char *name;
	const FxEffectDef *footstepFX[32];
};
struct FxImpactEntry
{
	const FxEffectDef *nonflesh[32];
	const FxEffectDef *flesh[4];
};
struct FxImpactTable
{
	const char *name;
	FxImpactEntry *table;
};
struct DestructibleStage
{
	unsigned short showBone;  // a script string
	float breakHealth;
	float maxTime;
	unsigned int flags;
	const FxEffectDef *breakEffect;
	const char *breakSound;
	const char *breakNotify;
	const char *loopSound;
	XModel *spawnModel[3];
	PhysPreset *physPreset;
};
struct DestructiblePiece
{
	DestructibleStage stages[5];
	unsigned char unknown190[0x1B0 - 0x190];
	PhysConstraints *physConstraints;
	int health;
	const char *damageSound;
	const FxEffectDef *burnEffect;
	const char *burnSound;
	unsigned short enableLabel;  // a script string
	int hideBones[5];
};
struct DestructibleDef
{
	const char *name;
	XModel *model;
	XModel *pristineModel;
	int numPieces;
	DestructiblePiece *pieces;
	int clientOnly;
};
struct menuDef_t;
struct MenuList
{
	const char *name;
	int menuCount;
	menuDef_t **menus;
};
struct WeaponCamoSet
{
	GfxImage *solidCamoImage;
	GfxImage *patternCamoImage;
	float patternOffset[2];
	float patternScale;
};
struct WeaponCamoMaterialSet
{
	unsigned int numMaterials;
	WeaponCamoMaterial *materials;
};
struct WeaponCamo
{
	const char *name;
	GfxImage *solidBaseImage;
	GfxImage *patternBaseImage;
	WeaponCamoSet *camoSets;
	unsigned int numCamoSets;
	WeaponCamoMaterialSet *camoMaterials;
	unsigned int numCamoMaterials;
};
struct ScriptStringList
{
	int count;
	const char **strings;
};
static_assert(sizeof(SndPatch) == 0x18 && sizeof(TracerDef) == 0x90 && sizeof(PhysPreset) == 0x60, "sizes");
static_assert(__builtin_offsetof(PhysPreset, sndAliasPrefix) == 0x20 && sizeof(XGlobals) == 0x438, "sizes");
static_assert(__builtin_offsetof(XGlobals, gumps) == 0x30 && __builtin_offsetof(XGlobals, overlays) == 0x238, "XGlobals");
static_assert(sizeof(GfxLightDef) == 0x20 && sizeof(ComPrimaryLight) == 0xC8, "sizes");
static_assert(sizeof(ComWorld) == 0x18 && sizeof(LbColumnDef) == 0x40 && sizeof(LeaderboardDef) == 0x30, "sizes");
static_assert(sizeof(FootstepFXTableDef) == 0x108 && sizeof(FxImpactEntry) == 0x120 && sizeof(DestructibleDef) == 0x30, "sizes");
static_assert(sizeof(WeaponCamo) == 0x38 && sizeof(WeaponCamoSet) == 0x20 && sizeof(Glasses) == 0x48 && sizeof(GlassDef) == 0x60 &&
              sizeof(Glass) == 0x98 && sizeof(DestructibleStage) == 0x50 && sizeof(DestructiblePiece) == 0x1F0, "sizes");

extern SndPatch *varSndPatch;
extern unsigned int *varuint;
extern GfxImage *varGfxImage;
extern GfxImage **varGfxImagePtr;
extern GfxTexture *varGfxTextureLoad;
extern GfxImageLoadDef *varGfxImageLoadDef;
extern MaterialTechniqueSet *varMaterialTechniqueSet;
extern MaterialTechnique **varMaterialTechniquePtr;
extern Material **varMaterialHandle;
extern GfxLightDef *varGfxLightDef;
extern GfxLightImage *varGfxLightImage;
extern PhysPreset *varPhysPreset;
extern MapEnts *varMapEnts;
extern char *varchar;
extern MapTriggers *varMapTriggers;
extern ComWorld *varComWorld;
extern ComPrimaryLight *varComPrimaryLight;
extern MenuList *varMenuList;
extern menuDef_t **varmenuDef_ptr;
extern FxImpactTable *varFxImpactTable;
extern FxImpactEntry *varFxImpactEntry;
extern FootstepFXTableDef *varFootstepFXTableDef;
extern const FxEffectDef **varFxEffectDefHandle;
extern DestructibleDef *varDestructibleDef;
extern DestructiblePiece *varDestructiblePiece;
extern XModel **varXModelPtr;
extern TracerDef *varTracerDef;
extern WeaponCamo *varWeaponCamo;
extern WeaponCamoSet *varWeaponCamoSet;
extern WeaponCamoMaterialSet *varWeaponCamoMaterialSet;
extern MemoryBlock *varMemoryBlock;
extern unsigned char **varMemoryBlockData;
extern unsigned char *varMemoryBlockByte;
extern KeyValuePairs *varKeyValuePairs;
extern KeyValuePair *varKeyValuePair;
extern RawFile *varRawFile;
extern const char *varConstChar16;
extern XGlobals *varXGlobals;
extern gump_info_t *vargump_info_t;
extern overlay_info_t *varoverlay_info_t;
extern ScriptParseTree *varScriptParseTree;
extern Qdb *varQdb;
extern Slug *varSlug;
extern unsigned char *varbyte32;
extern StringTable *varStringTable;
extern StringTableCell *varStringTableCell;
extern short *varshort;
extern ddlRoot_t *varddlRoot_t;
extern ddlDef_t *varddlDef_t;
extern LeaderboardDef *varLeaderboardDef;
extern LbColumnDef *varLbColumnDef;
extern Glasses *varGlasses;
extern Glass *varGlass;
extern ScriptStringList *varScriptStringList;
extern const char **varTempString;

void Load_GfxImagePtr(bool atStreamStart);
void Load_XModelPtr(bool atStreamStart);
void Load_MaterialHandle(bool atStreamStart);
void Load_FxEffectDefHandle(bool atStreamStart);
void Load_menuDef_ptr(bool atStreamStart);
void Load_GfxImageLoadDef(bool atStreamStart);
void Load_Texture(GfxImageLoadDef **loadDef, GfxImage *image);
void Load_MapTriggers(bool atStreamStart);
void Load_ddlDef_t(bool atStreamStart);
// one element's, inlined in the server's functions for an array of them
void Load_MaterialTechniquePtr(bool atStreamStart);
void Load_FxImpactEntry(bool atStreamStart);
void Load_DestructiblePiece(bool atStreamStart);
void Load_WeaponCamoMaterialSet(bool atStreamStart);
void Load_Glass(bool atStreamStart);
unsigned int SL_GetStringOfSize(const char *str, unsigned int user, unsigned int len);

// name made up: what follows in the stream belongs where `field` points: `pointer` and the field are set to it
template <typename Field, typename T>
inline void Load_Here(Field *&field, T *&pointer, int alignment)
{
	field = reinterpret_cast<Field *>(DB_AllocStreamPos(alignment));
	pointer = field;
}
// The server's Load_XArray functions: `count` structures at once, then what each points to
template <typename T>
inline void Load_Array(bool atStreamStart, T *&pointer, int count, void (*load)(bool))
{
	if (!Load_Stream(atStreamStart, pointer, count * sizeof(T)))
		return;
	T *element = pointer;
	for (int i = 0; i < count; ++i)
	{
		pointer = element++;
		load(false);
	}
}
// ---- what the assets above don't need: the parts of models, effects, maps and weapons that point on
struct SndAlias
{
	const char *name;
	unsigned int id;
	const char *subtitle;
	const char *secondaryname;
	unsigned int assetId;
	const char *assetFileName;
	unsigned char unknown30[0x78 - 0x30];  // flags0 .. duckGroup
};
struct SndAliasList
{
	const char *name;
	unsigned int id;
	SndAlias *head;
	int count;
	int sequence;
};
struct SndAssetBankEntry
{
	unsigned int id;
	unsigned int size;
	unsigned int offset;
	unsigned int frameCount;
	unsigned char frameRateIndex;
	unsigned char channelCount;
	unsigned char looping;
	unsigned char format;
};
#pragma pack(push, 4)
struct SndLoadedAssets
{
	const char *zone;
	const char *language;
	unsigned int loadedCount;
	unsigned int entryCount;
	SndAssetBankEntry *entries;
	unsigned int dataSize;
	char *data;
};
#pragma pack(pop)
static_assert(sizeof(SndAlias) == 0x78 && sizeof(SndAliasList) == 0x20 && sizeof(SndAssetBankEntry) == 0x14, "sounds");
static_assert(sizeof(SndLoadedAssets) == 0x2C && __builtin_offsetof(SndLoadedAssets, data) == 0x24, "SndLoadedAssets");

struct XSurfaceCollisionNode
{
	unsigned char unknown0[0x10];
};
struct XSurfaceCollisionLeaf
{
	unsigned short triangleBeginIndex;
};
struct XSurfaceCollisionTree
{
	vec3_t trans;
	vec3_t scale;
	unsigned int nodeCount;
	XSurfaceCollisionNode *nodes;
	unsigned int leafCount;
	XSurfaceCollisionLeaf *leafs;
};
struct XRigidVertList
{
	unsigned short boneOffset;
	unsigned short vertCount;
	unsigned short triOffset;
	unsigned short triCount;
	XSurfaceCollisionTree *collisionTree;
};
struct XSurfaceVertexInfo
{
	short vertCount[4];  // by how many bones move them
	unsigned short *vertsBlend;
	float *tensionData;
};
struct GfxPackedVertex
{
	unsigned char unknown0[0x20];
};
struct alignas(16) XSurface
{
	unsigned char tileMode;
	unsigned char vertListCount;
	unsigned short flags;
	unsigned short vertCount;
	unsigned short triCount;
	unsigned short baseVertIndex;
	unsigned short *triIndices;
	XSurfaceVertexInfo vertInfo;
	GfxPackedVertex *verts0;
	ID3D11Buffer *vb0;
	XRigidVertList *vertList;
	ID3D11Buffer *indexBuffer;
	int partBits[5];
};
static_assert(sizeof(XSurfaceCollisionTree) == 0x38 && sizeof(XRigidVertList) == 0x10 && sizeof(XSurfaceVertexInfo) == 0x18 &&
              sizeof(XSurface) == 0x70, "surfaces");

// a shader as r_pipeline_state_store.h has it, from its second field on
struct MaterialVertexShaderProgram
{
	ID3D11VertexShader *vs;
	GfxVertexShaderLoadDef loadDef;
};
struct MaterialPixelShaderProgram
{
	ID3D11PixelShader *ps;
	GfxPixelShaderLoadDef loadDef;
};
struct cplane_s
{
	vec3_t normal;
	float dist;
	unsigned char type;
	unsigned char signbits;
	unsigned char pad[2];
};
struct cbrushside_t
{
	cplane_s *plane;
	int cflags;
	int sflags;
};
struct alignas(16) cbrush_t
{
	vec3_t mins;
	int contents;
	vec3_t maxs;
	unsigned int numsides;
	cbrushside_t *sides;
	int axial_cflags[2][3];
	int axial_sflags[2][3];
	unsigned int numverts;
	vec3_t *verts;
};
struct BrushWrapper
{
	vec3_t mins;
	int contents;
	vec3_t maxs;
	unsigned int numsides;
	cbrushside_t *sides;
	int axial_cflags[2][3];
	int axial_sflags[2][3];
	unsigned int numverts;
	vec3_t *verts;
	cplane_s *planes;
};
struct PhysGeomInfo
{
	BrushWrapper *brush;
	int type;
	vec3_t orientation[3];
	vec3_t offset;
	vec3_t halfLengths;
};
struct PhysGeomList
{
	unsigned int count;
	PhysGeomInfo *geoms;
	int contents;
};
static_assert(sizeof(cplane_s) == 0x14 && sizeof(cbrushside_t) == 0x10 && sizeof(cbrush_t) == 0x70 &&
              sizeof(BrushWrapper) == 0x70 && sizeof(PhysGeomInfo) == 0x48 && sizeof(PhysGeomList) == 0x18, "brushes");

struct ClipMaterial
{
	const char *name;
	int surfaceFlags;
	int contentFlags;
};
struct cLeafBrushNodeLeaf_t
{
	unsigned short *brushes;
};
union cLeafBrushNodeData_t
{
	cLeafBrushNodeLeaf_t leaf;
	struct
	{
		float dist;
		float range;
		unsigned short childOffset[2];
	} children;
};
struct cLeafBrushNode_s
{
	unsigned char axis;
	short leafBrushCount;
	int contents;
	cLeafBrushNodeData_t data;
};
struct cNode_t
{
	cplane_s *plane;
	short children[2];
};
struct Bounds
{
	vec3_t midPoint;
	vec3_t halfSize;
};
struct ClipInfo
{
	int planeCount;
	cplane_s *planes;
	unsigned int numMaterials;
	ClipMaterial *materials;
	unsigned int numBrushSides;
	cbrushside_t *brushsides;
	unsigned int leafbrushNodesCount;
	cLeafBrushNode_s *leafbrushNodes;
	unsigned int numLeafBrushes;
	unsigned short *leafbrushes;
	unsigned int numBrushVerts;
	vec3_t *brushVerts;
	unsigned int nuinds;
	unsigned short *uinds;
	unsigned short numBrushes;
	cbrush_t *brushes;
	Bounds *brushBounds;
	int *brushContents;
};
struct cmodel_t
{
	vec3_t mins;
	vec3_t maxs;
	float radius;
	ClipInfo *info;
	unsigned char leaf[0x58 - 0x28];
};
struct AddonMapEnts
{
	const char *name;
	char *entityString;
	int numEntityChars;
	MapTriggers trigger;
	ClipInfo *info;
	unsigned int numSubModels;
	cmodel_t *cmodels;
	GfxBrushModel *models;
};
static_assert(sizeof(cLeafBrushNode_s) == 0x18 && sizeof(cNode_t) == 0x10 && sizeof(ClipInfo) == 0x90 &&
              sizeof(cmodel_t) == 0x58 && sizeof(AddonMapEnts) == 0x68, "clip map parts");

struct pathnode_tree_nodes_t
{
	int nodeCount;
	unsigned short *nodes;
};
struct pathnode_tree_t;
union pathnode_tree_info_t
{
	pathnode_tree_t *child[2];
	pathnode_tree_nodes_t s;
};
struct pathnode_tree_t
{
	int axis;  // negative: a leaf
	float dist;
	pathnode_tree_info_t u;
};
static_assert(sizeof(pathnode_tree_t) == 0x18, "pathnode_tree_t");

struct FxElemVelStateSample
{
	unsigned char unknown0[0x60];
};
struct FxElemVisStateSample
{
	unsigned char unknown0[0x30];
};
struct FxTrailDef
{
	int scrollTimeMsec;
	int repeatDist;
	int splitDist;
	int vertCount;
	FxTrailVertex *verts;
	int indCount;
	unsigned short *inds;
};
struct FxSpotLightDef
{
	float fovInnerFraction;
	float startRadius;
	float endRadius;
};
union FxElemDefVisuals
{
	FxElemMarkVisuals *markArray;
	FxElemVisuals *array;
	FxElemVisuals instance;
};
union FxEffectDefRef
{
	const FxEffectDef *handle;
	const char *name;
};
union FxElemExtendedDefPtr
{
	FxTrailDef *trailDef;
	FxSpotLightDef *spotLightDef;
	void *unknownDef;
};
struct FxElemDef
{
	unsigned char unknown0[0xB8];  // flags .. windInfluence
	unsigned char elemType;
	unsigned char visualCount;
	unsigned char velIntervalCount;
	unsigned char visStateIntervalCount;
	FxElemVelStateSample *velSamples;
	FxElemVisStateSample *visSamples;
	FxElemDefVisuals visuals;
	vec3_t collMins;
	vec3_t collMaxs;
	FxEffectDefRef effectOnImpact;
	FxEffectDefRef effectOnDeath;
	FxEffectDefRef effectEmitted;
	unsigned char unknown108[0x118 - 0x108];  // emitDist, emitDistVariance
	FxEffectDefRef effectAttached;
	FxElemExtendedDefPtr extended;
	unsigned char unknown128[0x140 - 0x128];
	FxElemSpawnSound spawnSound;
	vec2_t billboardPivot;
};
struct FxEffectDef
{
	const char *name;
	unsigned short flags;
	unsigned char efPriority;
	short elemDefCountLooping;
	short elemDefCountOneShot;
	short elemDefCountEmission;
	int totalSize;
	int msecLoopingLife;
	int msecNonLoopingLife;
	FxElemDef *elemDefs;
	unsigned char unknown28[0x58 - 0x28];
};
static_assert(sizeof(FxTrailVertex) == 0x14 && sizeof(FxTrailDef) == 0x28 && sizeof(FxElemDef) == 0x150 &&
              sizeof(FxEffectDef) == 0x58 && __builtin_offsetof(FxElemDef, visuals) == 0xD0 &&
              __builtin_offsetof(FxElemDef, extended) == 0x120, "effects");

struct ZBarrierBoard
{
	XModel *pBoardModel;
	XModel *pAlternateBoardModel;
	XModel *pUpgradedBoardModel;
	const char *pTearAnim;
	const char *pBoardAnim;
	const FxEffectDef *repairEffect1;
	const FxEffectDef *repairEffect2;
	unsigned char unknown38[0x64 - 0x38];
	unsigned short zombieBoardTearStateName;  // script strings
	unsigned short zombieBoardTearSubStateName;
	unsigned int numRepsToPullProBoard;
};
struct ZBarrierDef
{
	const char *name;
	unsigned char unknown8[0x48 - 8];
	unsigned short zombieTauntAnimState;  // script strings
	unsigned short zombieReachThroughAnimState;
	int numAttackSlots;
	float attackSpotHorzOffset;
	ZBarrierBoard boards[6];
};
static_assert(sizeof(ZBarrierBoard) == 0x70 && sizeof(ZBarrierDef) == 0x2F8, "ZBarrierDef");

struct WeaponCamoMaterial
{
	unsigned short replaceFlags;
	unsigned short numBaseMaterials;
	Material **baseMaterials;
	Material **camoMaterials;
	float shaderConsts[8];
};
struct VehicleEngineSound
{
	const char *name;
	unsigned int alias;
	float params[5];
};
static_assert(sizeof(WeaponCamoMaterial) == 0x38 && sizeof(VehicleEngineSound) == 0x20, "WeaponCamoMaterial");

struct ddlHash_t
{
	int hash;
	int index;
};
struct ddlMemberDef_t
{
	const char *name;
	unsigned char unknown8[0x30 - 8];
};
struct ddlStructDef_t
{
	const char *name;
	int size;
	int memberCount;
	ddlMemberDef_t *members;
	ddlHash_t *hashTable;
};
struct ddlEnumDef_t
{
	const char *name;
	int memberCount;
	const char **members;
	ddlHash_t *hashTable;
};
struct ddlDef_t
{
	int version;
	int size;
	ddlStructDef_t *structList;
	int structCount;
	ddlEnumDef_t *enumList;
	int enumCount;
	ddlDef_t *next;
};
static_assert(sizeof(ddlMemberDef_t) == 0x30 && sizeof(ddlStructDef_t) == 0x20 && sizeof(ddlEnumDef_t) == 0x20 &&
              sizeof(ddlDef_t) == 0x30, "ddl");

struct Glyph
{
	unsigned char unknown0[0x18];
};
struct KerningPairs
{
	unsigned short wFirst;
	unsigned short wSecond;
	int iKernAmount;
};
struct Font_s
{
	const char *fontName;
	int pixelHeight;
	int isScalingAllowed;
	int glyphCount;
	int kerningPairsCount;
	Material *material;
	Material *glowMaterial;
	Glyph *glyphs;
	KerningPairs *kerningPairs;
};
struct FontIconName
{
	const char *string;
	int hash;
};
struct FontIconEntry
{
	FontIconName fontIconName;
	Material *fontIconMaterialHandle;
	int fontIconSize;
	float xScale;
	float yScale;
};
struct FontIconAlias
{
	int aliasHash;
	int buttonHash;
};
struct FontIcon
{
	const char *name;
	int numEntries;
	int numAliasEntries;
	FontIconEntry *fontIconEntry;
	FontIconAlias *fontIconAlias;
};
static_assert(sizeof(Font_s) == 0x38 && sizeof(FontIconEntry) == 0x28 && sizeof(FontIcon) == 0x20, "fonts");

struct XAssetList
{
	ScriptStringList stringList;
	int dependCount;
	const char **depends;
	int assetCount;
	XAsset *assets;
};
static_assert(sizeof(XAssetList) == 0x30, "XAssetList");
extern XAssetList *varXAssetList;
extern unsigned short *varScriptString;

// 005579D0 Load_ScriptStringCustom  database/db_stringtable_load.cpp:11, inlined with its caller: a script's string,
// numbered in the zone's list until now
inline void Load_ScriptString(unsigned short *string)
{
	varScriptString = string;
	if (Load_Stream(false, varScriptString, sizeof(*varScriptString)))
		*varScriptString = static_cast<unsigned short>(
			reinterpret_cast<unsigned long long>(varXAssetList->stringList.strings[*varScriptString]));
}

// names made up from here on. A pointer's slot is loaded; true if a structure follows it
template <typename T>
inline bool Load_Pointer(T **pointer, T *&structure, int alignment = 3)
{
	if (!Load_Stream(false, pointer, sizeof(*pointer)) || !*pointer)
		return false;
	Load_Here(*pointer, structure, alignment);
	return true;
}
// a field that is null, says that what it points to follows, or is an offset to where that is already; true if it follows
template <typename Field, typename T>
inline bool Load_Reference(Field *&field, T *&pointer, int alignment)
{
	if (!field)
		return false;
	if (reinterpret_cast<unsigned long long>(field) == DB_INLINE)
	{
		Load_Here(field, pointer, alignment);
		return true;
	}
	DB_ConvertOffsetToPointer(&field);
	return false;
}
// names made up: what follows a field that isn't null, `size` bytes in one piece; and memory the game fills in itself
template <typename Field, typename T>
inline void Load_Raw(Field *&field, T *&pointer, int alignment, int size)
{
	if (!field)
		return;
	Load_Here(field, pointer, alignment);
	Load_Stream(true, pointer, size);
}
template <typename T>
inline void Load_Runtime(T *&field, T *&pointer, int alignment, int size)
{
	DB_PushStreamPos(XFILE_BLOCK_RUNTIME_VIRTUAL);
	Load_Raw(field, pointer, alignment, size);
	DB_PopStreamPos();
}

struct SndIndexEntry
{
	unsigned short value;
	unsigned short next;
};
struct SndRadverb
{
	unsigned char unknown0[0x64];
};
struct SndDuck
{
	char name[32];
	unsigned char unknown20[0x40 - 0x20];
	float *attenuation;  // 32 each
	float *filter;
	int updateWhilePaused;
};
struct SndDialogScriptIdLookup
{
	unsigned int scriptId;
	unsigned int aliasId;
};
#pragma pack(push, 1)
struct SndRuntimeAssetBank
{
	const char *zone;
	const char *language;
	unsigned char unknown10[0x92A - 0x10];
};
#pragma pack(pop)
struct SndBank
{
	const char *name;
	unsigned int aliasCount;
	SndAliasList *alias;
	SndIndexEntry *aliasIndex;
	unsigned int radverbCount;
	SndRadverb *radverbs;
	unsigned int duckCount;
	SndDuck *ducks;
	SndRuntimeAssetBank streamAssetBank;
	SndRuntimeAssetBank loadAssetBank;
	SndLoadedAssets loadedAssets;
	unsigned int scriptIdLookupCount;
	SndDialogScriptIdLookup *scriptIdLookups;
	unsigned char unknown12D0[0x12E0 - 0x12D0];
};
static_assert(sizeof(SndDuck) == 0x58 && sizeof(SndRuntimeAssetBank) == 0x92A && sizeof(SndBank) == 0x12E0 &&
              __builtin_offsetof(SndBank, loadedAssets) == 0x1294, "SndBank");
template <int Size>
struct SndEntry  // name made up: a table's entry, copied whole
{
	unsigned char unknown0[Size];
};
struct SndVolumeGroup : SndEntry<0x50> {};
struct SndCurve : SndEntry<0x64> {};
struct SndPan : SndEntry<0x3C> {};
struct SndDuckGroup : SndEntry<0x24> {};
struct SndContext : SndEntry<0x24> {};
struct SndMaster : SndEntry<0xF0> {};
struct SndSidechainDuck : SndEntry<0x3C> {};
struct SndFutz : SndEntry<0x64> {};
struct SndDriverGlobals
{
	const char *name;
	unsigned int groupCount;
	SndVolumeGroup *groups;
	unsigned int curveCount;
	SndCurve *curves;
	unsigned int panCount;
	SndPan *pans;
	unsigned int duckGroupCount;
	SndDuckGroup *duckGroups;
	unsigned int contextCount;
	SndContext *contexts;
	unsigned int masterCount;
	SndMaster *masters;
	unsigned int voiceDuckCount;
	SndSidechainDuck *voiceDucks;
	unsigned int futzCount;
	SndFutz *futzes;
};
static_assert(sizeof(SndDriverGlobals) == 0x88 && sizeof(SndMaster) == 0xF0, "SndDriverGlobals");

struct pathnode_t;
struct pathbasenode_t
{
	vec3_t vOrigin;
	unsigned int type;
};
struct PathData
{
	unsigned int nodeCount;
	unsigned int originalNodeCount;
	pathnode_t *nodes;
	pathbasenode_t *basenodes;
	int visBytes;
	unsigned char *pathVis;
	int smoothBytes;
	unsigned char *smoothCache;
	int nodeTreeCount;
	pathnode_tree_t *nodeTree;
};
static_assert(sizeof(PathData) == 0x48, "PathData");

// The zone's emblems: the runtime set of the same name (bg_unlockables_store.h) has fixed arrays
struct EmblemLayer
{
	int cost;
	int unlockLevel;
	int unlockPLevel;
};
struct EmblemCategory
{
	const char *name;
	const char *description;
};
struct EmblemIconType
{
	const char *name;
	const char *description;
};
struct EmblemBGCategory
{
	const char *name;
	const char *description;
};
struct EmblemIcon
{
	GfxImage *image;
	const char *description;
	unsigned char unknown10[0x30 - 0x10];
};
struct EmblemBackground
{
	Material *material;
	const char *description;
	unsigned char unknown10[0x28 - 0x10];
};
struct EmblemSet
{
	int colorCount;
	int layerCount;
	EmblemLayer *layers;
	int categoryCount;
	EmblemCategory *categories;
	int iconTypeCount;
	EmblemIconType *iconTypes;
	int bgCategoryCount;
	EmblemBGCategory *bgCategories;
	int iconCount;
	EmblemIcon *icons;
	int backgroundCount;
	EmblemBackground *backgrounds;
	int backgroundLookupCount;
	short *backgroundLookup;
};
static_assert(sizeof(EmblemIcon) == 0x30 && sizeof(EmblemBackground) == 0x28 && sizeof(EmblemSet) == 0x70, "EmblemSet (zone)");
#endif
