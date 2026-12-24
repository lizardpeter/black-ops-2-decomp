// database/db_load.cpp, Store build: an asset's pointer read from a zone's stream, the asset itself made room for and
// loaded, and the asset added to the registry (or the one already there taken instead). The server's code for each type
// is generated, in a *_load_db.h beside the type; the Store compiled it as one file and inlined database/db_registry.cpp's
// Load_XAsset functions into it. Every function here keeps the server's `atStreamStart`, which the Store lost: a pointer
// is never at the stream's start.
// Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "database/db_load.cpp"
#ifdef T6_STORE
#include "database/db_load_store.h"

#include <stdlib.h>
#include <windows.h>

#include "bgame/bg_weapons_attachment_store.h"
#include "qcommon/keyvaluepairs_store.h"
#include "qcommon/qcommon.h"
#include "sound/snd_public_async_store.h"
#include "ui/ui_shared.h"
#include "universal/com_stringtable_store.h"
#include "universal/win_common.h"

struct AddonMapEnts;
struct ComWorld;
struct DestructibleDef;
struct EmblemSet;
struct FontIcon;
struct FootstepFXTableDef;
struct FxEffectDef;
struct FxImpactTable;
struct GfxImage;
struct GfxLightDef;
struct GfxWorld;
struct Glasses;
struct LeaderboardDef;
struct MapEnts;
struct Material;
struct MaterialTechniqueSet;
struct MenuList;
struct PhysConstraints;
struct PhysPreset;
struct Qdb;
struct ScriptParseTree;
struct Slug;
struct SndBank;
struct SndDriverGlobals;
struct SndPatch;
struct TracerDef;
struct VehicleDef;
struct WeaponAttachmentUnique;
struct WeaponCamo;
struct WeaponVariantDef;
struct XAnimParts;
struct XGlobals;
struct XModel;
struct ZBarrierDef;
struct clipMap_t;
struct ddlRoot_t;

struct FootstepTableDef
{
	const char *name;
	unsigned int sndAliasTable[32][7];
};
struct SkinnedVertsDef
{
	const char *name;
	unsigned int maxSkinnedVerts;
};
struct LocalizeEntry
{
	const char *value;
	const char *name;
};
struct MemoryBlock
{
	const char *name;
	bool mainMem;
	bool videoMem;
	bool streamMem;
	unsigned int size;
	unsigned int alignment;
	unsigned char *data;
};
struct pathnode_t;
struct pathbasenode_t;
struct pathnode_tree_t;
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
struct GameWorldSp
{
	const char *name;
	PathData path;
};
struct GameWorldMp
{
	const char *name;
	PathData path;
};
static_assert(sizeof(FootstepTableDef) == 0x388 && sizeof(SkinnedVertsDef) == 0x10 && sizeof(LocalizeEntry) == 0x10,
              "assets with a name");
static_assert(sizeof(MemoryBlock) == 0x20 && __builtin_offsetof(MemoryBlock, data) == 0x18, "MemoryBlock");
static_assert(sizeof(PathData) == 0x48 && sizeof(GameWorldSp) == 0x50 && sizeof(GameWorldMp) == 0x50, "PathData");
static_assert(sizeof(WeaponAttachment) == 0x128, "WeaponAttachment");

extern XAnimParts **varXAnimPartsPtr;
extern XAnimParts *varXAnimParts;
extern GfxImage **varGfxImagePtr;
extern GfxImage *varGfxImage;
extern MaterialTechniqueSet **varMaterialTechniqueSetPtr;
extern MaterialTechniqueSet *varMaterialTechniqueSet;
extern Material **varMaterialHandle;
extern Material *varMaterial;
extern GfxLightDef **varGfxLightDefPtr;
extern GfxLightDef *varGfxLightDef;
extern PhysPreset **varPhysPresetPtr;
extern PhysPreset *varPhysPreset;
extern PhysConstraints **varPhysConstraintsPtr;
extern PhysConstraints *varPhysConstraints;
extern XModel **varXModelPtr;
extern XModel *varXModel;
extern const FxEffectDef **varFxEffectDefHandle;
extern FxEffectDef *varFxEffectDef;
extern MapEnts **varMapEntsPtr;
extern MapEnts *varMapEnts;
extern AddonMapEnts **varAddonMapEntsPtr;
extern AddonMapEnts *varAddonMapEnts;
extern clipMap_t **varclipMap_ptr;
extern clipMap_t *varclipMap_t;
extern ComWorld **varComWorldPtr;
extern ComWorld *varComWorld;
extern ZBarrierDef **varZBarrierDefPtr;
extern ZBarrierDef *varZBarrierDef;
extern MenuList **varMenuListPtr;
extern MenuList *varMenuList;
extern FxImpactTable **varFxImpactTablePtr;
extern FxImpactTable *varFxImpactTable;
extern FootstepFXTableDef **varFootstepFXTableDefPtr;
extern FootstepFXTableDef *varFootstepFXTableDef;
extern DestructibleDef **varDestructibleDefPtr;
extern DestructibleDef *varDestructibleDef;
extern TracerDef **varTracerDefPtr;
extern TracerDef *varTracerDef;
extern WeaponCamo **varWeaponCamoPtr;
extern WeaponCamo *varWeaponCamo;
extern WeaponAttachmentUnique **varWeaponAttachmentUniquePtr;
extern WeaponAttachmentUnique *varWeaponAttachmentUnique;
extern WeaponVariantDef **varWeaponVariantDefPtr;
extern WeaponVariantDef *varWeaponVariantDef;
extern EmblemSet **varEmblemSetPtr;
extern EmblemSet *varEmblemSet;
extern VehicleDef **varVehicleDefPtr;
extern VehicleDef *varVehicleDef;
extern RawFile **varRawFilePtr;
extern RawFile *varRawFile;
extern XGlobals **varXGlobalsPtr;
extern XGlobals *varXGlobals;
extern ScriptParseTree **varScriptParseTreePtr;
extern ScriptParseTree *varScriptParseTree;
extern Qdb **varQdbPtr;
extern Qdb *varQdb;
extern Slug **varSlugPtr;
extern Slug *varSlug;
extern ddlRoot_t **varddlRoot_ptr;
extern ddlRoot_t *varddlRoot_t;
extern LeaderboardDef **varLeaderboardDefPtr;
extern LeaderboardDef *varLeaderboardDef;
extern GfxWorld **varGfxWorldPtr;
extern GfxWorld *varGfxWorld;
extern Font_s **varFontHandle;
extern Font_s *varFont;
extern FontIcon **varFontIconHandle;
extern FontIcon *varFontIcon;
extern Glasses **varGlassesPtr;
extern Glasses *varGlasses;
extern KeyValuePairs **varKeyValuePairsPtr;
extern KeyValuePairs *varKeyValuePairs;
extern SndBank **varSndBankPtr;
extern SndBank *varSndBank;
extern SndDriverGlobals **varSndDriverGlobalsPtr;
extern SndDriverGlobals *varSndDriverGlobals;
extern SndPatch **varSndPatchPtr;
extern SndPatch *varSndPatch;
extern FootstepTableDef **varFootstepTableDefPtr;
extern FootstepTableDef *varFootstepTableDef;
extern SkinnedVertsDef **varSkinnedVertsDefPtr;
extern SkinnedVertsDef *varSkinnedVertsDef;
extern StringTable **varStringTablePtr;
extern StringTable *varStringTable;
extern menuDef_t **varmenuDef_ptr;
extern menuDef_t *varmenuDef_t;
extern GameWorldSp **varGameWorldSpPtr;
extern GameWorldSp *varGameWorldSp;
extern GameWorldMp **varGameWorldMpPtr;
extern GameWorldMp *varGameWorldMp;
extern LocalizeEntry **varLocalizeEntryPtr;
extern LocalizeEntry *varLocalizeEntry;
extern WeaponAttachment **varWeaponAttachmentPtr;
extern WeaponAttachment *varWeaponAttachment;
extern MemoryBlock **varMemoryBlockPtr;
extern MemoryBlock *varMemoryBlock;

void Load_XAnimParts(bool atStreamStart);
void Load_GfxImage(bool atStreamStart);
void Load_MaterialTechniqueSet(bool atStreamStart);
void Load_Material(bool atStreamStart);
void Load_GfxLightDef(bool atStreamStart);
void Load_PhysPreset(bool atStreamStart);
void Load_PhysConstraints(bool atStreamStart);
void Load_XModel(bool atStreamStart);
void Load_FxEffectDef(bool atStreamStart);
void Load_MapEnts(bool atStreamStart);
void Load_AddonMapEnts(bool atStreamStart);
void Load_clipMap_t(bool atStreamStart);
void Load_ComWorld(bool atStreamStart);
void Load_ZBarrierDef(bool atStreamStart);
void Load_MenuList(bool atStreamStart);
void Load_FxImpactTable(bool atStreamStart);
void Load_FootstepFXTableDef(bool atStreamStart);
void Load_DestructibleDef(bool atStreamStart);
void Load_TracerDef(bool atStreamStart);
void Load_WeaponCamo(bool atStreamStart);
void Load_WeaponAttachmentUnique(bool atStreamStart);
void Load_WeaponVariantDef(bool atStreamStart);
void Load_EmblemSet(bool atStreamStart);
void Load_VehicleDef(bool atStreamStart);
void Load_RawFile(bool atStreamStart);
void Load_XGlobals(bool atStreamStart);
void Load_ScriptParseTree(bool atStreamStart);
void Load_Qdb(bool atStreamStart);
void Load_Slug(bool atStreamStart);
void Load_ddlRoot_t(bool atStreamStart);
void Load_LeaderboardDef(bool atStreamStart);
void Load_GfxWorld(bool atStreamStart);
void Load_Font(bool atStreamStart);
void Load_FontIcon(bool atStreamStart);
void Load_Glasses(bool atStreamStart);
void Load_KeyValuePairs(bool atStreamStart);
void Load_SndBank(bool atStreamStart);
void Load_SndDriverGlobals(bool atStreamStart);
void Load_SndPatch(bool atStreamStart);
void Load_StringTable(bool atStreamStart);
void Load_menuDef_t(bool atStreamStart);

void Load_PathData(bool atStreamStart);
void Load_MemoryBlockData(bool atStreamStart);
extern PathData *varPathData;
extern unsigned char **varMemoryBlockData;

extern unsigned int g_zoneIndex __asm__("t6s@database/db_registry.cpp@@g_zoneIndex");
extern volatile bool g_isRecoveringLostDevice __asm__("t6s@database/db_registry.cpp@@g_isRecoveringLostDevice");

// 005501B0  database/db_registry.cpp:4709 (inlined)
static void DB_SyncLostDevice()
{
	while (g_isRecoveringLostDevice)
		Sleep(25);
}

// What database/db_registry.cpp's Load_XAsset functions (00553B00 and on) all do; for most types it is all they do
template <XAssetType type, typename T>
static void Load_Asset(T **asset)
{
	XAsset newAsset;
	newAsset.type = type;
	newAsset.header.data = const_cast<void *>(static_cast<const void *>(*asset));
	Sys_EnterCriticalSection(CRITSECT_DBHASH);
	XAssetEntry *entry = DB_LinkXAssetEntry(&newAsset, 0);
	Sys_LeaveCriticalSection(CRITSECT_DBHASH);
	DB_SyncLostDevice();
	*asset = static_cast<T *>(entry->asset.header.data);
}
// 00554C10  database/db_registry.cpp:1911 (inlined)
static void Load_KeyValuePairsAsset(KeyValuePairs **keyValuePairs)
{
	Load_Asset<ASSET_TYPE_KEYVALUEPAIRS>(keyValuePairs);
	KeyValuePairs_Add(*keyValuePairs, g_zoneIndex);
}
// 00553E50  database/db_registry.cpp:1139 (inlined)
static void Load_SndBankAsset(SndBank **sound)
{
	Load_Asset<ASSET_TYPE_SOUND>(sound);
	SND_AddBank(*sound);
}
// 00553F30  database/db_registry.cpp:1188 (inlined)
static void Load_SndPatchAsset(SndPatch **soundPatch)
{
	Load_Asset<ASSET_TYPE_SOUND_PATCH>(soundPatch);
	SND_AddPatch(*soundPatch);
}
// 00553EC0  database/db_registry.cpp:1163 (inlined)
static void Load_SndDriverGlobalsAsset(SndDriverGlobals **sndDriverGlobals)
{
	Load_Asset<ASSET_TYPE_SNDDRIVER_GLOBALS>(sndDriverGlobals);
	SND_AddGlobals(*sndDriverGlobals);
}
// 00554890  database/db_registry.cpp:1721 (inlined)
static void Load_StringTableAsset(StringTable **stringTable)
{
	Load_Asset<ASSET_TYPE_STRINGTABLE>(stringTable);
	StringTable_ResortHashTable(*stringTable);
}
// 00554470  database/db_registry.cpp:1464 (inlined): the items are the menu's that was loaded, whichever menu is kept
static void Load_MenuAsset(menuDef_t **menu)
{
	menuDef_t *loaded = *menu;
	Load_Asset<ASSET_TYPE_MENU>(menu);
	for (int i = 0; i < loaded->itemCount; ++i)
		loaded->items[i]->parent = *menu;
}

// A named asset's structure: its name, then whatever else it has
static void Load_Name(const char **name)  // name made up
{
	varXString = name;
	Load_XString(false);
}
// 0053E0D0  cgame/cg_footsteptable_load_db.h:224 (inlined)
static void Load_FootstepTableDef(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varFootstepTableDef, sizeof(FootstepTableDef)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varFootstepTableDef->name);
	DB_PopStreamPos();
}
// 0053E240  gfx_d3d/r_skinnedverts_load_db.h:342 (inlined)
static void Load_SkinnedVertsDef(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varSkinnedVertsDef, sizeof(SkinnedVertsDef)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varSkinnedVertsDef->name);
	DB_PopStreamPos();
}
// 00542F50  game/g_bsp_load_db.h:463 (inlined)
static void Load_GameWorldSp(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varGameWorldSp, sizeof(GameWorldSp)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varGameWorldSp->name);
	varPathData = &varGameWorldSp->path;
	Load_PathData(false);
	DB_PopStreamPos();
}
// 00542FB0  game/g_bsp_load_db.h:534 (inlined)
static void Load_GameWorldMp(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varGameWorldMp, sizeof(GameWorldMp)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varGameWorldMp->name);
	varPathData = &varGameWorldMp->path;
	Load_PathData(false);
	DB_PopStreamPos();
}
// 0053DFA0  stringed/stringed_load_db.h:113 (inlined)
static void Load_LocalizeEntry(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varLocalizeEntry, sizeof(LocalizeEntry)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varLocalizeEntry->value);
	Load_Name(&varLocalizeEntry->name);
	DB_PopStreamPos();
}
// 0053E570  bgame/bg_attachment_load_db.h:1390 (inlined)
static void Load_WeaponAttachment(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varWeaponAttachment, sizeof(WeaponAttachment)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varWeaponAttachment->szInternalName);
	Load_Name(&varWeaponAttachment->szDisplayName);
	DB_PopStreamPos();
}
// 0053EFD0  qcommon/memory_block_load_db.h:398 (inlined)
static void Load_MemoryBlock(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varMemoryBlock, sizeof(MemoryBlock)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varMemoryBlock->name);
	varMemoryBlockData = &varMemoryBlock->data;
	Load_MemoryBlockData(false);
	DB_PopStreamPos();
}

// What every function below does: reads the pointer; for an asset that follows in the stream makes room for it, loads
// it and adds it to the registry, which may answer with one already there; for one loaded before takes the pointer kept
// for it.
template <typename Pointer, typename T>
static void Load_AssetPtr(Pointer **&pointer, T *&asset, int alignment, void (*load)(bool), void (*add)(Pointer **))
{
	if (!Load_Stream(false, pointer, sizeof(void *)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_TEMP);
	if (*pointer)
	{
		const unsigned int kind = static_cast<unsigned int>(reinterpret_cast<unsigned long long>(*pointer));
		if (kind == DB_INLINE || kind == DB_INSERT)
		{
			asset = reinterpret_cast<T *>(DB_AllocStreamPos(alignment));
			*pointer = asset;
			const void **inserted = kind == DB_INSERT ? DB_InsertPointer() : nullptr;
			load(true);
			add(pointer);
			if (inserted)
				*inserted = *pointer;
		}
		else
			DB_ConvertOffsetToAlias(pointer);
	}
	DB_PopStreamPos();
}

// 00541A90  xanim/xanim_load_db.h:2928 (1401F9B40)
void Load_XAnimPartsPtr(bool)
{
	Load_AssetPtr(varXAnimPartsPtr, varXAnimParts, 3, Load_XAnimParts, Load_Asset<ASSET_TYPE_XANIMPARTS>);
}

// 00541C60  gfx_d3d/r_image_load_db.h:3070 (1401FB200)
void Load_GfxImagePtr(bool)
{
	Load_AssetPtr(varGfxImagePtr, varGfxImage, 3, Load_GfxImage, Load_Asset<ASSET_TYPE_IMAGE>);
}

// 0053BC20  gfx_d3d/r_material_load_db.h:10915 (1401FBA80)
void Load_MaterialTechniqueSetPtr(bool)
{
	Load_AssetPtr(varMaterialTechniqueSetPtr, varMaterialTechniqueSet, 3, Load_MaterialTechniqueSet, Load_Asset<ASSET_TYPE_TECHNIQUE_SET>);
}

// 00541F10  gfx_d3d/r_material_load_db.h:11215 (1401FBEE0)
void Load_MaterialHandle(bool)
{
	Load_AssetPtr(varMaterialHandle, varMaterial, 3, Load_Material, Load_Asset<ASSET_TYPE_MATERIAL>);
}

// 00542120  gfx_d3d/r_light_load_db.h:850 (1401FC240)
void Load_GfxLightDefPtr(bool)
{
	Load_AssetPtr(varGfxLightDefPtr, varGfxLightDef, 3, Load_GfxLightDef, Load_Asset<ASSET_TYPE_LIGHT_DEF>);
}

// 0053C070  physics/physpreset_load_db.h:444 (1401FC470)
void Load_PhysPresetPtr(bool)
{
	Load_AssetPtr(varPhysPresetPtr, varPhysPreset, 3, Load_PhysPreset, Load_Asset<ASSET_TYPE_PHYSPRESET>);
}

// 00542530  physics/physconstraints_load_db.h:1057 (1401FC7D0)
void Load_PhysConstraintsPtr(bool)
{
	Load_AssetPtr(varPhysConstraintsPtr, varPhysConstraints, 3, Load_PhysConstraints, Load_Asset<ASSET_TYPE_PHYSCONSTRAINTS>);
}

// 005429E0  xanim/xmodel_load_db.h:2447 (1401FD3B0)
void Load_XModelPtr(bool)
{
	Load_AssetPtr(varXModelPtr, varXModel, 3, Load_XModel, Load_Asset<ASSET_TYPE_XMODEL>);
}

// 005498A0  EffectsCore/fx_effect_load_db.h:3212 (1401FE340)
void Load_FxEffectDefHandle(bool)
{
	Load_AssetPtr(varFxEffectDefHandle, varFxEffectDef, 3, Load_FxEffectDef, Load_Asset<ASSET_TYPE_FX>);
}

// 0053D0D0  qcommon/cm_local_load_db.h:5382 (1401FFBA0)
void Load_MapEntsPtr(bool)
{
	Load_AssetPtr(varMapEntsPtr, varMapEnts, 3, Load_MapEnts, Load_Asset<ASSET_TYPE_MAP_ENTS>);
}

// 00544280  qcommon/cm_local_load_db.h:5579 (1401FFEC0)
void Load_AddonMapEntsPtr(bool)
{
	Load_AssetPtr(varAddonMapEntsPtr, varAddonMapEnts, 3, Load_AddonMapEnts, Load_Asset<ASSET_TYPE_ADDON_MAP_ENTS>);
}

// 0054A450  qcommon/cm_local_load_db.h:6427 (140200BD0)
void Load_clipMap_ptr(bool)
{
	Load_AssetPtr(varclipMap_ptr, varclipMap_t, 3, Load_clipMap_t, Load_Asset<ASSET_TYPE_CLIPMAP_PVS>);
}

// 0053D430  qcommon/com_bsp_load_db.h:844 (140200F70)
void Load_ComWorldPtr(bool)
{
	Load_AssetPtr(varComWorldPtr, varComWorld, 3, Load_ComWorld, Load_Asset<ASSET_TYPE_COMWORLD>);
}

// 0054A7A0  qcommon/zbarrier_load_db.h:1015 (140201350)
void Load_ZBarrierDefPtr(bool)
{
	Load_AssetPtr(varZBarrierDefPtr, varZBarrierDef, 3, Load_ZBarrierDef, Load_Asset<ASSET_TYPE_ZBARRIER>);
}

// 00545640  ui/ui_shared_load_db.h:9323 (140202F60)
void Load_MenuListPtr(bool)
{
	Load_AssetPtr(varMenuListPtr, varMenuList, 3, Load_MenuList, Load_Asset<ASSET_TYPE_MENULIST>);
}

// 0054A960  cgame/cg_effects_load_db.h:304 (140203770)
void Load_FxImpactTablePtr(bool)
{
	Load_AssetPtr(varFxImpactTablePtr, varFxImpactTable, 3, Load_FxImpactTable, Load_Asset<ASSET_TYPE_IMPACT_FX>);
}

// 0054AA70  cgame/cg_footstepfxtable_load_db.h:184 (140203C10)
void Load_FootstepFXTableDefPtr(bool)
{
	Load_AssetPtr(varFootstepFXTableDefPtr, varFootstepFXTableDef, 3, Load_FootstepFXTableDef, Load_Asset<ASSET_TYPE_FOOTSTEPFX_TABLE>);
}

// 0054AF70  physics/destructibledef_load_db.h:1041 (140204160)
void Load_DestructibleDefPtr(bool)
{
	Load_AssetPtr(varDestructibleDefPtr, varDestructibleDef, 3, Load_DestructibleDef, Load_Asset<ASSET_TYPE_DESTRUCTIBLEDEF>);
}

// 00545A60  tracers/tracer_load_db.h:495 (1402045C0)
void Load_TracerDefPtr(bool)
{
	Load_AssetPtr(varTracerDefPtr, varTracerDef, 3, Load_TracerDef, Load_Asset<ASSET_TYPE_TRACER>);
}

// 00545DD0  bgame/bg_common_load_db.h:1366 (140204C90)
void Load_WeaponCamoPtr(bool)
{
	Load_AssetPtr(varWeaponCamoPtr, varWeaponCamo, 3, Load_WeaponCamo, Load_Asset<ASSET_TYPE_WEAPON_CAMO>);
}

// 0054B420  bgame/bg_attachment_unique_load_db.h:1527 (1402056A0)
void Load_WeaponAttachmentUniquePtr(bool)
{
	Load_AssetPtr(varWeaponAttachmentUniquePtr, varWeaponAttachmentUnique, 3, Load_WeaponAttachmentUnique, Load_Asset<ASSET_TYPE_ATTACHMENT_UNIQUE>);
}

// 0054CBF0  bgame/bg_weapons_load_db.h:18458 (140207B50)
void Load_WeaponVariantDefPtr(bool)
{
	Load_AssetPtr(varWeaponVariantDefPtr, varWeaponVariantDef, 3, Load_WeaponVariantDef, Load_Asset<ASSET_TYPE_WEAPON>);
}

// 00547270  bgame/bg_emblems_load_db.h:1463 (140209480)
void Load_EmblemSetPtr(bool)
{
	Load_AssetPtr(varEmblemSetPtr, varEmblemSet, 3, Load_EmblemSet, Load_Asset<ASSET_TYPE_EMBLEMSET>);
}

// 0054D1F0  bgame/bg_vehicleinfo_load_db.h:6732 (14020A0A0)
void Load_VehicleDefPtr(bool)
{
	Load_AssetPtr(varVehicleDefPtr, varVehicleDef, 3, Load_VehicleDef, Load_Asset<ASSET_TYPE_VEHICLEDEF>);
}

// 0053F390  qcommon/rawfile_load_db.h:284 (14020AEA0)
void Load_RawFilePtr(bool)
{
	Load_AssetPtr(varRawFilePtr, varRawFile, 3, Load_RawFile, Load_Asset<ASSET_TYPE_RAWFILE>);
}

// 0053F660  qcommon/xglobals_load_db.h:646 (14020B150)
void Load_XGlobalsPtr(bool)
{
	Load_AssetPtr(varXGlobalsPtr, varXGlobals, 3, Load_XGlobals, Load_Asset<ASSET_TYPE_XGLOBALS>);
}

// 0053F7B0  qcommon/scriptparsetree_load_db.h:193 (14020B350)
void Load_ScriptParseTreePtr(bool)
{
	Load_AssetPtr(varScriptParseTreePtr, varScriptParseTree, 3, Load_ScriptParseTree, Load_Asset<ASSET_TYPE_SCRIPTPARSETREE>);
}

// 0053F900  qcommon/qdb_load_db.h:193 (14020B550)
void Load_QdbPtr(bool)
{
	Load_AssetPtr(varQdbPtr, varQdb, 3, Load_Qdb, Load_Asset<ASSET_TYPE_QDB>);
}

// 0053FA50  qcommon/slug_load_db.h:193 (14020B750)
void Load_SlugPtr(bool)
{
	Load_AssetPtr(varSlugPtr, varSlug, 3, Load_Slug, Load_Asset<ASSET_TYPE_SLUG>);
}

// 00547890  ddl/ddl_load_db.h:1268 (14020BFD0)
void Load_ddlRoot_ptr(bool)
{
	Load_AssetPtr(varddlRoot_ptr, varddlRoot_t, 3, Load_ddlRoot_t, Load_Asset<ASSET_TYPE_DDL>);
}

// 005402C0  leaderboard/leaderboard_load_db.h:891 (14020C260)
void Load_LeaderboardDefPtr(bool)
{
	Load_AssetPtr(varLeaderboardDefPtr, varLeaderboardDef, 3, Load_LeaderboardDef, Load_Asset<ASSET_TYPE_LEADERBOARD>);
}

// 00548DB0  gfx_d3d/r_bsp_load_db.h:13012 (14020E940)
void Load_GfxWorldPtr(bool)
{
	Load_AssetPtr(varGfxWorldPtr, varGfxWorld, 3, Load_GfxWorld, Load_Asset<ASSET_TYPE_GFXWORLD>);
}

// 00548F80  gfx_d3d/r_font_load_db.h:506 (14020F070)
void Load_FontHandle(bool)
{
	Load_AssetPtr(varFontHandle, varFont, 3, Load_Font, Load_Asset<ASSET_TYPE_FONT>);
}

// 005491C0  gfx_d3d/r_fonticon_load_db.h:783 (14020F460)
void Load_FontIconHandle(bool)
{
	Load_AssetPtr(varFontIconHandle, varFontIcon, 3, Load_FontIcon, Load_Asset<ASSET_TYPE_FONTICON>);
}

// 0054D510  glass/glass_load_db.h:1189 (14020F900)
void Load_GlassesPtr(bool)
{
	Load_AssetPtr(varGlassesPtr, varGlasses, 3, Load_Glasses, Load_Asset<ASSET_TYPE_GLASSES>);
}

// 0053F240  qcommon/keyvaluepairs_load_db.h:344 (14020AC80)
void Load_KeyValuePairsPtr(bool)
{
	Load_AssetPtr(varKeyValuePairsPtr, varKeyValuePairs, 3, Load_KeyValuePairs, Load_KeyValuePairsAsset);
}

// 0053AF40  sound/snd_bank_load_db.h:585 (1401FA700)
void Load_SndBankPtr(bool)
{
	Load_AssetPtr(varSndBankPtr, varSndBank, 3, Load_SndBank, Load_SndBankAsset);
}

// 0053A860  sound/snd_load_db.h:4368 (1401FA050)
void Load_SndDriverGlobalsPtr(bool)
{
	Load_AssetPtr(varSndDriverGlobalsPtr, varSndDriverGlobals, 3, Load_SndDriverGlobals, Load_SndDriverGlobalsAsset);
}

// 0053B070  sound/snd_bank_load_db.h:744 (1401FA920)
void Load_SndPatchPtr(bool)
{
	Load_AssetPtr(varSndPatchPtr, varSndPatch, 3, Load_SndPatch, Load_SndPatchAsset);
}

// 0053E120  cgame/cg_footsteptable_load_db.h:295 (1402039D0)
void Load_FootstepTableDefPtr(bool)
{
	Load_AssetPtr(varFootstepTableDefPtr, varFootstepTableDef, 3, Load_FootstepTableDef, Load_Asset<ASSET_TYPE_FOOTSTEP_TABLE>);
}

// 0053E280  gfx_d3d/r_skinnedverts_load_db.h:507 (140204790)
void Load_SkinnedVertsDefPtr(bool)
{
	Load_AssetPtr(varSkinnedVertsDefPtr, varSkinnedVertsDef, 3, Load_SkinnedVertsDef, Load_Asset<ASSET_TYPE_SKINNEDVERTS>);
}

// 0053FCA0  universal/com_stringtable_load_db.h:361 (14020BA00)
void Load_StringTablePtr(bool)
{
	Load_AssetPtr(varStringTablePtr, varStringTable, 3, Load_StringTable, Load_StringTableAsset);
}

// 00545420  ui/ui_shared_load_db.h:9164 (140202CD0)
void Load_menuDef_ptr(bool)
{
	Load_AssetPtr(varmenuDef_ptr, varmenuDef_t, 7, Load_menuDef_t, Load_MenuAsset);
}

// 00543010  game/g_bsp_load_db.h:605 (1401FDEC0)
void Load_GameWorldSpPtr(bool)
{
	Load_AssetPtr(varGameWorldSpPtr, varGameWorldSp, 3, Load_GameWorldSp, Load_Asset<ASSET_TYPE_GAMEWORLD_SP>);
}

// 005430C0  game/g_bsp_load_db.h:686 (1401FE080)
void Load_GameWorldMpPtr(bool)
{
	Load_AssetPtr(varGameWorldMpPtr, varGameWorldMp, 3, Load_GameWorldMp, Load_Asset<ASSET_TYPE_GAMEWORLD_MP>);
}

// 0053E000  stringed/stringed_load_db.h:184 (140203400)
void Load_LocalizeEntryPtr(bool)
{
	Load_AssetPtr(varLocalizeEntryPtr, varLocalizeEntry, 3, Load_LocalizeEntry, Load_Asset<ASSET_TYPE_LOCALIZE_ENTRY>);
}

// 0053E5D0  bgame/bg_attachment_load_db.h:1826 (140204FB0)
void Load_WeaponAttachmentPtr(bool)
{
	Load_AssetPtr(varWeaponAttachmentPtr, varWeaponAttachment, 3, Load_WeaponAttachment, Load_Asset<ASSET_TYPE_ATTACHMENT>);
}

// 0053F030  qcommon/memory_block_load_db.h:484 (14020A9C0)
void Load_MemoryBlockPtr(bool)
{
	Load_AssetPtr(varMemoryBlockPtr, varMemoryBlock, 3, Load_MemoryBlock, Load_Asset<ASSET_TYPE_MEMORYBLOCK>);
}

#endif
