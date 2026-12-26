// qcommon/, xanim/, DynEntity/: what a map's clip map is made of, Store build: the server PDB's types laid out for x64
// (tools/pdb/layout64.py). The loaders (database/db_load.cpp), the ropes and the client's game state share them.
#pragma once
#ifdef T6_STORE
#include "universal/q_shared.h"

struct FxEffectDef;
struct Material;
struct PhysPreset;
struct XModel;
struct DynEntityClient;
struct DynEntityPose;

// Each piece of a model that breaks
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

struct PhysConstraint
{
	unsigned short targetname;
	int type;
	int attach_point_type1;
	int target_index1;
	unsigned short target_ent1;
	const char *target_bone1;
	int attach_point_type2;
	int target_index2;
	unsigned short target_ent2;
	const char *target_bone2;
	unsigned char unknown38[0xA0 - 0x38];  // offset, pos .. maxAngle
	Material *material;
	int constraintHandle;
	int rope_index;
	unsigned char unknownB0[4];
	int centity_num[4];  // by local client: a light's entity, -1 for none
	unsigned char unknownC4[0xC8 - 0xC4];
};
static_assert(sizeof(PhysConstraint) == 0xC8, "PhysConstraint (Store)");
static_assert(__builtin_offsetof(PhysConstraint, type) == 0x4, "PhysConstraint.type");
static_assert(__builtin_offsetof(PhysConstraint, attach_point_type1) == 0x8, "PhysConstraint.attach_point_type1");
static_assert(__builtin_offsetof(PhysConstraint, target_index1) == 0xC, "PhysConstraint.target_index1");
static_assert(__builtin_offsetof(PhysConstraint, attach_point_type2) == 0x20, "PhysConstraint.attach_point_type2");
static_assert(__builtin_offsetof(PhysConstraint, target_index2) == 0x24, "PhysConstraint.target_index2");
static_assert(__builtin_offsetof(PhysConstraint, centity_num) == 0xB4, "PhysConstraint.centity_num");
struct PhysConstraints
{
	const char *name;
	unsigned int count;
	PhysConstraint data[16];
};
static_assert(sizeof(PhysConstraints) == 0xC90 && __builtin_offsetof(PhysConstraints, data) == 0x10, "PhysConstraints");

struct DynEntityDef
{
	unsigned char unknown0[0x20];  // type, pose
	XModel *xModel;
	XModel *destroyedxModel;
	unsigned short brushModel;
	unsigned short physicsBrushModel;
	const FxEffectDef *destroyFx;
	unsigned int destroySound;
	XModelPieces *destroyPieces;
	PhysPreset *physPreset;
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

struct TriggerModel
{
	int contents;
	unsigned short hullCount;
	unsigned short firstHull;
};
struct TriggerHull
{
	vec3_t mid;
	vec3_t half;
	int contents;
	unsigned short slabCount;
	unsigned short firstSlab;
};
struct TriggerSlab
{
	vec3_t dir;
	float midPoint;
	float halfSize;
};
static_assert(sizeof(TriggerModel) == 8 && sizeof(TriggerHull) == 0x20 && sizeof(TriggerSlab) == 0x14, "triggers");
struct MapTriggers
{
	unsigned int count;
	TriggerModel *models;
	unsigned int hullCount;
	TriggerHull *hulls;
	unsigned int slabCount;
	TriggerSlab *slabs;
};
// The map's entities as text, and its triggers
struct MapEnts
{
	const char *name;
	char *entityString;
	int numEntityChars;
	MapTriggers trigger;
};
static_assert(sizeof(MapEnts) == 0x48 && __builtin_offsetof(MapEnts, trigger) == 0x18, "MapEnts");

struct cStaticModel_s
{
	unsigned char unknown0[8];  // writable
	XModel *xmodel;
	unsigned char unknown10[0x60 - 0x10];
};
static_assert(sizeof(cStaticModel_s) == 0x60, "cStaticModel_s");

struct clipMap_t
{
	const char *name;
	int isInUse;
	unsigned char unknownC[0xA8 - 0xC];
	unsigned int numStaticModels;
	cStaticModel_s *staticModelList;
	unsigned char unknownB8[0x120 - 0xB8];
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
static_assert(__builtin_offsetof(clipMap_t, numSubModels) == 0x120 && __builtin_offsetof(clipMap_t, mapEnts) == 0x148,
              "clipMap_t.numSubModels (Store)");
static_assert(__builtin_offsetof(clipMap_t, staticModelList) == 0xB0, "clipMap_t.staticModelList (Store)");
#endif
