// database/db_load.cpp, Store build: what an asset's structure points to, loaded after it out of the zone's stream; and the
// strings. db_load_store.cpp has the assets' own pointers and says where this code comes from in the server.
// Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "database/db_load.cpp"
#ifdef T6_STORE
#include "database/db_load_store.h"
#include <d3d11.h>

#include "gfx_d3d/r_pipeline_state_store.h"
#include "qcommon/keyvaluepairs_store.h"
#include "universal/com_stringtable_store.h"

struct FxEffectDef;
struct GfxImageLoadDef;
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
struct MapTriggers
{
	unsigned int count;
	struct TriggerModel *models;
	unsigned int hullCount;
	struct TriggerHull *hulls;
	unsigned int slabCount;
	struct TriggerSlab *slabs;
};
struct MapEnts
{
	const char *name;
	char *entityString;
	int numEntityChars;
	MapTriggers trigger;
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
struct Glass
{
	unsigned char unknown0[0x98];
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
struct DestructiblePiece
{
	unsigned char unknown0[0x1F0];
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
	struct WeaponCamoMaterial *materials;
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
static_assert(__builtin_offsetof(MapEnts, trigger) == 0x18, "MapEnts.trigger");
static_assert(sizeof(GfxLightDef) == 0x20 && sizeof(MapEnts) == 0x48 && sizeof(ComPrimaryLight) == 0xC8, "sizes");
static_assert(sizeof(ComWorld) == 0x18 && sizeof(LbColumnDef) == 0x40 && sizeof(LeaderboardDef) == 0x30, "sizes");
static_assert(sizeof(FootstepFXTableDef) == 0x108 && sizeof(FxImpactEntry) == 0x120 && sizeof(DestructibleDef) == 0x30, "sizes");
static_assert(sizeof(WeaponCamo) == 0x38 && sizeof(WeaponCamoSet) == 0x20 && sizeof(Glasses) == 0x48, "sizes");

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
static void Load_Here(Field *&field, T *&pointer, int alignment)
{
	field = reinterpret_cast<Field *>(DB_AllocStreamPos(alignment));
	pointer = field;
}
// The server's Load_XArray functions: `count` structures at once, then what each points to
template <typename T>
static void Load_Array(bool atStreamStart, T *&pointer, int count, void (*load)(bool))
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

// 00539920  database/db_primtypes_load.h:5875 (1401F8F30)
void Load_XString(bool)
{
	if (!Load_Stream(false, varXString, sizeof(*varXString)) || !*varXString)
		return;
	if (reinterpret_cast<unsigned long long>(*varXString) == DB_INLINE)
	{
		*varXString = reinterpret_cast<const char *>(DB_AllocStreamPos(0));
		Load_XStringCustom(varXString);
	}
	else
		DB_ConvertOffsetToPointer(varXString);
}

// one of 00539880  database/db_primtypes_load.h:5834 (1401F8E60), Load_TempStringCustom inlined: a string of the scripts',
// whose number takes its pointer's place, in the low half
void Load_TempString(bool)
{
	if (!Load_Stream(false, varTempString, sizeof(*varTempString)))
		return;
	const char **string = varTempString;
	if (!*string)
		return;
	if (reinterpret_cast<unsigned long long>(*string) == DB_INLINE)
	{
		*string = reinterpret_cast<const char *>(DB_AllocStreamPos(0));
		Load_XStringCustom(string);
		unsigned int id = 0;
		if (*string)
			id = SL_GetStringOfSize(*string, 4, static_cast<unsigned int>(__builtin_strlen(*string)) + 1);
		*reinterpret_cast<unsigned int *>(string) = id;
	}
	else
		DB_ConvertOffsetToPointer(string);
}

// 00539A20  database/db_primtypes_load.h:6017 (1401F8FB0)
void Load_ScriptStringList(bool)
{
	if (!Load_Stream(false, varScriptStringList, sizeof(*varScriptStringList)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	if (varScriptStringList->strings)
	{
		Load_Here(varScriptStringList->strings, varTempString, 3);
		Load_Array(true, varTempString, varScriptStringList->count, Load_TempString);
	}
	DB_PopStreamPos();
}

// The elements whose loaders the Store inlined too
static void Load_ComPrimaryLight(bool)
{
	if (Load_Stream(false, varComPrimaryLight, sizeof(ComPrimaryLight)))
		Load_Name(&varComPrimaryLight->defName);
}
static void Load_KeyValuePair(bool)
{
	if (Load_Stream(false, varKeyValuePair, sizeof(KeyValuePair)))
		Load_Name(&varKeyValuePair->value);
}
static void Load_StringTableCell(bool)
{
	if (Load_Stream(false, varStringTableCell, sizeof(StringTableCell)))
		Load_Name(&varStringTableCell->string);
}
static void Load_gump_info_t(bool)
{
	if (Load_Stream(false, vargump_info_t, sizeof(gump_info_t)))
		Load_Name(&vargump_info_t->name);
}
static void Load_overlay_info_t(bool)
{
	if (Load_Stream(false, varoverlay_info_t, sizeof(overlay_info_t)))
		Load_Name(&varoverlay_info_t->name);
}
static void Load_LbColumnDef(bool)
{
	if (!Load_Stream(false, varLbColumnDef, sizeof(LbColumnDef)))
		return;
	Load_Name(&varLbColumnDef->name);
	Load_Name(&varLbColumnDef->statName);
	Load_Name(&varLbColumnDef->localization);
}
static void Load_WeaponCamoSet(bool)
{
	if (!Load_Stream(false, varWeaponCamoSet, sizeof(WeaponCamoSet)))
		return;
	varGfxImagePtr = &varWeaponCamoSet->solidCamoImage;
	Load_GfxImagePtr(false);
	varGfxImagePtr = &varWeaponCamoSet->patternCamoImage;
	Load_GfxImagePtr(false);
}

// 0053AFF0  sound/snd_bank_load_db.h:666 (1401FA890)
void Load_SndPatch(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varSndPatch, sizeof(*varSndPatch)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varSndPatch->name);
	if (varSndPatch->elements)
	{
		Load_Here(varSndPatch->elements, varuint, 3);
		Load_Stream(true, varuint, varSndPatch->elementCount * sizeof(unsigned int));
	}
	DB_PopStreamPos();
}

// 00541B40  gfx_d3d/r_image_load_db.h:2196 (1401FAFC0)
void Load_GfxTextureLoad(bool)
{
	if (!Load_Stream(false, varGfxTextureLoad, sizeof(void *)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_TEMP);
	if (varGfxTextureLoad->loadDef)
	{
		const unsigned int kind = static_cast<unsigned int>(reinterpret_cast<unsigned long long>(varGfxTextureLoad->loadDef));
		if (kind == DB_INLINE || kind == DB_INSERT)
		{
			Load_Here(varGfxTextureLoad->loadDef, varGfxImageLoadDef, 3);
			const void **inserted = kind == DB_INSERT ? DB_InsertPointer() : nullptr;
			Load_GfxImageLoadDef(true);
			Load_Texture(&varGfxTextureLoad->loadDef, varGfxImage);
			if (inserted)
				*inserted = varGfxTextureLoad->loadDef;
		}
		else
			DB_ConvertOffsetToAlias(&varGfxTextureLoad->loadDef);
	}
	DB_PopStreamPos();
}

// 00541C00  gfx_d3d/r_image_load_db.h:2886 (1401FB1A0)
void Load_GfxImage(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varGfxImage, sizeof(*varGfxImage)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varGfxImage->name);
	varGfxTextureLoad = &varGfxImage->texture;
	Load_GfxTextureLoad(false);
	DB_PopStreamPos();
}

// 0053BBC0  gfx_d3d/r_material_load_db.h:10834 (1401FB9E0)
void Load_MaterialTechniqueSet(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varMaterialTechniqueSet, sizeof(*varMaterialTechniqueSet)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varMaterialTechniqueSet->name);
	varMaterialTechniquePtr = varMaterialTechniqueSet->techniques;
	Load_Array(false, varMaterialTechniquePtr, 36, Load_MaterialTechniquePtr);
	DB_PopStreamPos();
}

// 005420B0  gfx_d3d/r_light_load_db.h:774 (1401FC1C0)
void Load_GfxLightDef(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varGfxLightDef, sizeof(*varGfxLightDef)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varGfxLightDef->name);
	varGfxLightImage = &varGfxLightDef->attenuation;
	if (Load_Stream(false, varGfxLightImage, sizeof(GfxLightImage)))
	{
		varGfxImagePtr = &varGfxLightImage->image;
		Load_GfxImagePtr(false);
	}
	DB_PopStreamPos();
}

// 0053C010  physics/physpreset_load_db.h:308 (1401FC410)
void Load_PhysPreset(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varPhysPreset, sizeof(*varPhysPreset)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varPhysPreset->name);
	Load_Name(&varPhysPreset->sndAliasPrefix);
	DB_PopStreamPos();
}

// 0053D040  qcommon/cm_local_load_db.h:5299 (1401FFB10)
void Load_MapEnts(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varMapEnts, sizeof(*varMapEnts)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varMapEnts->name);
	if (varMapEnts->entityString)
	{
		Load_Here(varMapEnts->entityString, varchar, 0);
		Load_Stream(true, varchar, varMapEnts->numEntityChars);
	}
	varMapTriggers = &varMapEnts->trigger;
	Load_MapTriggers(false);
	DB_PopStreamPos();
}

// 0053D3B0  qcommon/com_bsp_load_db.h:761 (140200E70)
void Load_ComWorld(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varComWorld, sizeof(*varComWorld)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varComWorld->name);
	if (varComWorld->primaryLights)
	{
		Load_Here(varComWorld->primaryLights, varComPrimaryLight, 3);
		Load_Array(true, varComPrimaryLight, varComWorld->primaryLightCount, Load_ComPrimaryLight);
	}
	DB_PopStreamPos();
}

// 005455C0  ui/ui_shared_load_db.h:9245 (140202E90)
void Load_MenuList(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varMenuList, sizeof(*varMenuList)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varMenuList->name);
	if (varMenuList->menus)
	{
		Load_Here(varMenuList->menus, varmenuDef_ptr, 3);
		Load_Array(true, varmenuDef_ptr, varMenuList->menuCount, Load_menuDef_ptr);
	}
	DB_PopStreamPos();
}

// 0054A8E0  cgame/cg_effects_load_db.h:231 (1402036A0)
void Load_FxImpactTable(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varFxImpactTable, sizeof(*varFxImpactTable)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varFxImpactTable->name);
	if (varFxImpactTable->table)
	{
		Load_Here(varFxImpactTable->table, varFxImpactEntry, 3);
		Load_Array(true, varFxImpactEntry, 21, Load_FxImpactEntry);
	}
	DB_PopStreamPos();
}

// 0054AA10  cgame/cg_footstepfxtable_load_db.h:113 (140203B70)
void Load_FootstepFXTableDef(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varFootstepFXTableDef, sizeof(*varFootstepFXTableDef)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varFootstepFXTableDef->name);
	varFxEffectDefHandle = varFootstepFXTableDef->footstepFX;
	Load_Array(false, varFxEffectDefHandle, 32, Load_FxEffectDefHandle);
	DB_PopStreamPos();
}

// 0054AEC0  physics/destructibledef_load_db.h:875 (140204060)
void Load_DestructibleDef(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varDestructibleDef, sizeof(*varDestructibleDef)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varDestructibleDef->name);
	varXModelPtr = &varDestructibleDef->model;
	Load_XModelPtr(false);
	varXModelPtr = &varDestructibleDef->pristineModel;
	Load_XModelPtr(false);
	if (varDestructibleDef->pieces)
	{
		Load_Here(varDestructibleDef->pieces, varDestructiblePiece, 3);
		Load_Array(true, varDestructiblePiece, varDestructibleDef->numPieces, Load_DestructiblePiece);
	}
	DB_PopStreamPos();
}

// 00545A00  tracers/tracer_load_db.h:369 (140204560)
void Load_TracerDef(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varTracerDef, sizeof(*varTracerDef)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varTracerDef->name);
	varMaterialHandle = &varTracerDef->material;
	Load_MaterialHandle(false);
	DB_PopStreamPos();
}

// 00545CF0  bgame/bg_common_load_db.h:1266 (140204AF0)
void Load_WeaponCamo(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varWeaponCamo, sizeof(*varWeaponCamo)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varWeaponCamo->name);
	varGfxImagePtr = &varWeaponCamo->solidBaseImage;
	Load_GfxImagePtr(false);
	varGfxImagePtr = &varWeaponCamo->patternBaseImage;
	Load_GfxImagePtr(false);
	if (varWeaponCamo->camoSets)
	{
		Load_Here(varWeaponCamo->camoSets, varWeaponCamoSet, 3);
		Load_Array(true, varWeaponCamoSet, varWeaponCamo->numCamoSets, Load_WeaponCamoSet);
	}
	if (varWeaponCamo->camoMaterials)
	{
		Load_Here(varWeaponCamo->camoMaterials, varWeaponCamoMaterialSet, 3);
		Load_Array(true, varWeaponCamoMaterialSet, varWeaponCamo->numCamoMaterials, Load_WeaponCamoMaterialSet);
	}
	DB_PopStreamPos();
}

// 0053EF50  qcommon/memory_block_load_db.h:305 (14020A930)
void Load_MemoryBlockData(bool)
{
	unsigned int block;
	if (varMemoryBlock->mainMem)
		block = XFILE_BLOCK_RUNTIME_VIRTUAL;
	else if (varMemoryBlock->videoMem)
		block = XFILE_BLOCK_RUNTIME_PHYSICAL;
	else if (varMemoryBlock->streamMem)
		block = XFILE_BLOCK_STREAMER_RESERVE;
	else
		return;
	DB_PushStreamPos(block);
	if (*varMemoryBlockData)
	{
		Load_Here(*varMemoryBlockData, varMemoryBlockByte, varMemoryBlock->alignment - 1);
		Load_Stream(true, varMemoryBlockByte, varMemoryBlock->size);
	}
	DB_PopStreamPos();
}

// 0053F1C0  qcommon/keyvaluepairs_load_db.h:266 (14020AB80)
void Load_KeyValuePairs(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varKeyValuePairs, sizeof(*varKeyValuePairs)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varKeyValuePairs->name);
	if (varKeyValuePairs->keyValuePairs)
	{
		Load_Here(varKeyValuePairs->keyValuePairs, varKeyValuePair, 3);
		Load_Array(true, varKeyValuePair, varKeyValuePairs->numVariables, Load_KeyValuePair);
	}
	DB_PopStreamPos();
}

// 0053F310  qcommon/rawfile_load_db.h:206 (14020AE10)
void Load_RawFile(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varRawFile, sizeof(*varRawFile)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varRawFile->name);
	if (varRawFile->buffer)
	{
		Load_Here(varRawFile->buffer, varConstChar16, 15);
		Load_Stream(true, varConstChar16, varRawFile->len + 1);
	}
	DB_PopStreamPos();
}

// 0053F5E0  qcommon/xglobals_load_db.h:525 (14020B010)
void Load_XGlobals(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varXGlobals, sizeof(*varXGlobals)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varXGlobals->name);
	vargump_info_t = varXGlobals->gumps;
	Load_Array(false, vargump_info_t, varXGlobals->gumpsCount, Load_gump_info_t);
	varoverlay_info_t = varXGlobals->overlays;
	Load_Array(false, varoverlay_info_t, varXGlobals->overlayCount, Load_overlay_info_t);
	DB_PopStreamPos();
}

// 0053F730  qcommon/scriptparsetree_load_db.h:115 (14020B2C0)
void Load_ScriptParseTree(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varScriptParseTree, sizeof(*varScriptParseTree)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varScriptParseTree->name);
	if (varScriptParseTree->buffer)
	{
		Load_Here(varScriptParseTree->buffer, varbyte32, 31);
		Load_Stream(true, varbyte32, varScriptParseTree->len + 1);
	}
	DB_PopStreamPos();
}

// 0053F880  qcommon/qdb_load_db.h:115 (14020B4C0)
void Load_Qdb(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varQdb, sizeof(*varQdb)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varQdb->name);
	if (varQdb->buffer)
	{
		Load_Here(varQdb->buffer, varbyte32, 31);
		Load_Stream(true, varbyte32, varQdb->len + 1);
	}
	DB_PopStreamPos();
}

// 0053F9D0  qcommon/slug_load_db.h:115 (14020B6C0)
void Load_Slug(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varSlug, sizeof(*varSlug)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varSlug->name);
	if (varSlug->buffer)
	{
		Load_Here(varSlug->buffer, varbyte32, 31);
		Load_Stream(true, varbyte32, varSlug->len + 1);
	}
	DB_PopStreamPos();
}

// 0053FBE0  universal/com_stringtable_load_db.h:271 (14020B8C0)
void Load_StringTable(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varStringTable, sizeof(*varStringTable)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varStringTable->name);
	if (varStringTable->values)
	{
		Load_Here(varStringTable->values, varStringTableCell, 3);
		Load_Array(true, varStringTableCell, varStringTable->rowCount * varStringTable->columnCount, Load_StringTableCell);
	}
	if (varStringTable->cellIndex)
	{
		Load_Here(varStringTable->cellIndex, varshort, 1);
		Load_Stream(true, varshort, varStringTable->rowCount * varStringTable->columnCount * sizeof(short));
	}
	DB_PopStreamPos();
}

// 00547810  ddl/ddl_load_db.h:1195 (14020BF50)
void Load_ddlRoot_t(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varddlRoot_t, sizeof(*varddlRoot_t)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varddlRoot_t->name);
	if (varddlRoot_t->ddlDef)
	{
		Load_Here(varddlRoot_t->ddlDef, varddlDef_t, 3);
		Load_ddlDef_t(true);
	}
	DB_PopStreamPos();
}

// 00540240  leaderboard/leaderboard_load_db.h:783 (14020C140)
void Load_LeaderboardDef(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varLeaderboardDef, sizeof(*varLeaderboardDef)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varLeaderboardDef->name);
	if (varLeaderboardDef->columns)
	{
		Load_Here(varLeaderboardDef->columns, varLbColumnDef, 3);
		Load_Array(true, varLbColumnDef, varLeaderboardDef->columnCount, Load_LbColumnDef);
	}
	DB_PopStreamPos();
}

// 0054D490  glass/glass_load_db.h:1050 (14020F820)
void Load_Glasses(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varGlasses, sizeof(*varGlasses)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varGlasses->name);
	if (varGlasses->glasses)
	{
		Load_Here(varGlasses->glasses, varGlass, 3);
		Load_Array(true, varGlass, varGlasses->numGlasses, Load_Glass);
	}
	DB_PopStreamPos();
}
#endif
