// database/db_load.cpp, Store build: the other half of the loaders. When zones change, the assets that stay in use are
// marked: each asset, and what it points to in turn; a script string is held for the database, too. The server has these in
// each asset's own <name>_load_db.h, compiled into the same file, some as one function for an array of what is an element
// with its loop here. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "database/db_load.cpp"
#ifdef T6_STORE
#include "bgame/bg_weapons_store.h"
#include "clientscript/cscr_internal_store.h"
#include "database/db_load_assets_store.h"
#include "game/pathnode_store.h"
#include "ui/ui_shared.h"
#include "xanim/xanim_store.h"

struct GameWorldSp  // as db_load_store.cpp has them
{
	const char *name;
	PathData path;
};
struct GameWorldMp
{
	const char *name;
	PathData path;
};
extern XAnimParts *varXAnimParts;
extern XAnimNotifyInfo *varXAnimNotifyInfo;
extern Material *varMaterial;
extern MaterialTechniqueSet **varMaterialTechniqueSetPtr;
extern MaterialTextureDef *varMaterialTextureDef;
extern GfxLightDef **varGfxLightDefPtr;
extern PhysPreset **varPhysPresetPtr;
extern PhysConstraint *varPhysConstraint;
extern PhysConstraints **varPhysConstraintsPtr;
extern PhysConstraints *varPhysConstraints;
extern XModel *varXModel;
extern XModelPieces **varXModelPiecesPtr;
extern XModelPieces *varXModelPieces;
extern XModelPiece *varXModelPiece;
extern pathnode_t *varpathnode_t;
extern pathnode_t *varpathnode_constant_t;
extern PathData *varPathData;
extern GameWorldSp **varGameWorldSpPtr;
extern GameWorldSp *varGameWorldSp;
extern GameWorldMp **varGameWorldMpPtr;
extern GameWorldMp *varGameWorldMp;
extern FxEffectDef *varFxEffectDef;
extern FxElemDef *varFxElemDef;
extern FxElemMarkVisuals *varFxElemMarkVisuals;
extern FxElemVisuals *varFxElemVisuals;
extern FxElemDefVisuals *varFxElemDefVisuals;
extern DynEntityDef *varDynEntityDef;
extern clipMap_t *varclipMap_t;
extern cStaticModel_s *varcStaticModel_t;
extern MapEnts **varMapEntsPtr;
extern ZBarrierDef *varZBarrierDef;
extern ZBarrierBoard *varZBarrierBoard;
extern listBoxDef_s **varlistBoxDef_ptr;
extern listBoxDef_s *varlistBoxDef_t;
extern focusItemDef_s **varfocusItemDef_ptr;
extern focusItemDef_s *varfocusItemDef_t;
extern focusDefData_t *varfocusDefData_t;
extern textDefData_t *vartextDefData_t;
extern textDef_s **vartextDef_ptr;
extern textDef_s *vartextDef_t;
extern itemDefData_t *varitemDefData_t;
extern itemDef_s **varitemDef_ptr;
extern itemDef_s *varitemDef_t;
extern windowDef_t *varWindow;
extern windowDef_t *varwindowDef_t;
extern menuDef_t *varmenuDef_t;
extern MenuList **varMenuListPtr;
extern FootstepFXTableDef **varFootstepFXTableDefPtr;
extern DestructibleStage *varDestructibleStage;
extern TracerDef **varTracerDefPtr;
extern WeaponCamoMaterial *varWeaponCamoMaterial;
extern flameTable *varflameTable;
extern EmblemSet *varEmblemSet;
extern EmblemIcon *varEmblemIcon;
extern EmblemBackground *varEmblemBackground;
extern Font_s **varFontHandle;
extern Font_s *varFont;
extern FontIcon *varFontIcon;
extern FontIconEntry *varFontIconEntry;
extern Glasses **varGlassesPtr;
extern GlassDef *varGlassDef;
struct MaterialMemory
{
	Material *material;
	int memory;
};
extern GfxWorld *varGfxWorld;
extern GfxLight *varGfxLight;
extern GfxWorldDraw *varGfxWorldDraw;
extern GfxReflectionProbe *varGfxReflectionProbe;
extern GfxLightmapArray *varGfxLightmapArray;
extern MaterialMemory *varMaterialMemory;
extern sunflare_t *varsunflare_t;
extern GfxWorldDpvsStatic *varGfxWorldDpvsStatic;
extern StoreBspSurfNode *varGfxSurface __asm__("?varGfxSurface@@3PEAUGfxSurface@@EA");  // the server's name for the type
extern GfxStaticModelDrawInst *varGfxStaticModelDrawInst;

void DB_GetXAsset(XAssetType type, XAssetHeader header);
void Mark_Material();
void Mark_MaterialHandle();
void Mark_XModel();
void Mark_FxEffectDef();

// names made up: an asset's pointer, inlined wherever a structure has one. True if it is there
template <typename T>
static inline bool Mark_Asset(XAssetType type, T *asset, T *&variable)
{
	if (!asset)
		return false;
	variable = asset;
	XAssetHeader header;
	header.data = asset;
	DB_GetXAsset(type, header);
	return true;
}
static inline void Mark_MaterialHandle_Inline(Material **material)
{
	varMaterialHandle = material;
	if (Mark_Asset(ASSET_TYPE_MATERIAL, *varMaterialHandle, varMaterial))
		Mark_Material();
}
static inline void Mark_GfxImagePtr(GfxImage **image)
{
	varGfxImagePtr = image;
	Mark_Asset(ASSET_TYPE_IMAGE, *varGfxImagePtr, varGfxImage);
}
static inline void Mark_XModelPtr(XModel **model)
{
	varXModelPtr = model;
	if (Mark_Asset(ASSET_TYPE_XMODEL, *varXModelPtr, varXModel))
		Mark_XModel();
}
static inline void Mark_FxEffectDefHandle_Inline(const FxEffectDef **effect)
{
	varFxEffectDefHandle = effect;
	if (Mark_Asset(ASSET_TYPE_FX, const_cast<FxEffectDef *>(*varFxEffectDefHandle), varFxEffectDef))
		Mark_FxEffectDef();
}
static inline void Mark_PhysPresetPtr(PhysPreset **preset)
{
	varPhysPresetPtr = preset;
	Mark_Asset(ASSET_TYPE_PHYSPRESET, *varPhysPresetPtr, varPhysPreset);
}
static inline void Mark_ScriptString(unsigned short *string)  // with 005579F0 Mark_ScriptStringCustom
{
	varScriptString = string;
	if (*varScriptString)
		SL_AddUserInternal(reinterpret_cast<RefString *>(scrMemTreePub.mt_buffer + 24 * *varScriptString), 4);
}

// 0053A4B0  xanim/xanim_load_db.h:3686 (1401F9CB0)
void Mark_XAnimParts()
{
	if (unsigned short *name = varXAnimParts->names)
	{
		varScriptString = name;
		for (int count = varXAnimParts->boneCount[9]; count; --count)
			Mark_ScriptString(name++);
	}
	if (XAnimNotifyInfo *notify = varXAnimParts->notify)
	{
		varXAnimNotifyInfo = notify;
		for (int count = varXAnimParts->notifyCount; count; --count)
		{
			varXAnimNotifyInfo = notify++;
			Mark_ScriptString(&varXAnimNotifyInfo->name);
		}
	}
}

// 0053BDD0  gfx_d3d/r_material_load_db.h:13838 (1401FC050)
void Mark_Material()
{
	varMaterialTechniqueSetPtr = &varMaterial->techniqueSet;
	Mark_Asset(ASSET_TYPE_TECHNIQUE_SET, *varMaterialTechniqueSetPtr, varMaterialTechniqueSet);
	if (MaterialTextureDef *texture = varMaterial->textureTable)
	{
		varMaterialTextureDef = texture;
		for (int count = varMaterial->textureCount; count; --count)
		{
			varMaterialTextureDef = texture++;
			Mark_GfxImagePtr(&varMaterialTextureDef->image);
		}
	}
	Material **handle = varMaterialHandle;
	varMaterialHandle = &varMaterial->thermalMaterial;
	Mark_MaterialHandle();
	varMaterialHandle = handle;
}
// 0053BE50  gfx_d3d/r_material_load_db.h:13940 (1401FC120)
void Mark_MaterialHandle()
{
	Mark_MaterialHandle_Inline(varMaterialHandle);
}
// 0053BE70  gfx_d3d/r_material_load_db.h:13953 (1401FC160)
void Mark_MaterialHandleArray(int count)
{
	Material **handle = varMaterialHandle;
	for (; count > 0; --count)
		Mark_MaterialHandle_Inline(handle++);
}
// 0053BEB0  gfx_d3d/r_light_load_db.h:1212 (1401FC3B0)
void Mark_GfxLightDefPtr()
{
	if (!Mark_Asset(ASSET_TYPE_LIGHT_DEF, *varGfxLightDefPtr, varGfxLightDef))
		return;
	varGfxLightImage = &varGfxLightDef->attenuation;
	Mark_GfxImagePtr(&varGfxLightImage->image);
}

// 0053C120  physics/physconstraints_load_db.h:1333 (1401FC940)
void Mark_PhysConstraintArray(int count)
{
	PhysConstraint *constraint = varPhysConstraint;
	for (; count > 0; --count)
	{
		varPhysConstraint = constraint++;
		Mark_ScriptString(&varPhysConstraint->targetname);
		Mark_ScriptString(&varPhysConstraint->target_ent1);
		Mark_ScriptString(&varPhysConstraint->target_ent2);
		Mark_MaterialHandle_Inline(&varPhysConstraint->material);
	}
}
static inline void Mark_PhysConstraintsPtr(PhysConstraints **constraints)  // name made up
{
	varPhysConstraintsPtr = constraints;
	if (!Mark_Asset(ASSET_TYPE_PHYSCONSTRAINTS, *varPhysConstraintsPtr, varPhysConstraints))
		return;
	varPhysConstraint = varPhysConstraints->data;
	Mark_PhysConstraintArray(16);
}

// 0053C5F0  xanim/xmodel_load_db.h:3142 (1401FD6A0)
void Mark_XModel()
{
	if (unsigned short *name = varXModel->boneNames)
	{
		varScriptString = name;
		for (int count = varXModel->numBones; count; --count)
			Mark_ScriptString(name++);
	}
	if (varXModel->materialHandles)
	{
		varMaterialHandle = varXModel->materialHandles;
		Mark_MaterialHandleArray(varXModel->numsurfs);
	}
	Mark_PhysPresetPtr(&varXModel->physPreset);
	Mark_PhysConstraintsPtr(&varXModel->physConstraints);
}
// name made up, part of 00543890 Mark_DynEntityDefArray  DynEntity/dynentity_load_db.h:1109 (1401FD7B0): Mark_XModelPieceArray 0053C6D0 inlined
void Mark_XModelPiecesPtr()
{
	if (!*varXModelPiecesPtr)
		return;
	varXModelPieces = *varXModelPiecesPtr;
	XModelPiece *piece = varXModelPieces->pieces;
	if (!piece)
		return;
	varXModelPiece = piece;
	for (int count = varXModelPieces->numpieces; count > 0; --count)
	{
		varXModelPiece = piece++;
		Mark_XModelPtr(&varXModelPiece->model);
	}
}

// name made up, part of 0053C930 Mark_pathnode_tArray  game/pathnode_load_db.h:1610 (1401FDB90)
void Mark_pathnode_constant_t()
{
	Mark_ScriptString(&varpathnode_constant_t->targetname);
	Mark_ScriptString(&varpathnode_constant_t->script_linkName);
	Mark_ScriptString(&varpathnode_constant_t->script_noteworthy);
	Mark_ScriptString(&varpathnode_constant_t->target);
	Mark_ScriptString(&varpathnode_constant_t->animscript);
}
static inline void Mark_PathData(PathData *path)  // name made up: the nodes, and room for 128 more
{
	varPathData = path;
	pathnode_t *node = varPathData->nodes;
	if (!node)
		return;
	varpathnode_t = node;
	for (int count = varPathData->nodeCount + 128; count > 0; --count)
	{
		varpathnode_t = node++;
		varpathnode_constant_t = varpathnode_t;
		Mark_pathnode_constant_t();
	}
}
// 0053C9D0  game/g_bsp_load_db.h:920 (1401FE240)
void Mark_GameWorldSpPtr()
{
	if (Mark_Asset(ASSET_TYPE_GAMEWORLD_SP, *varGameWorldSpPtr, varGameWorldSp))
		Mark_PathData(&varGameWorldSp->path);
}
// 0053CA20  game/g_bsp_load_db.h:953 (1401FE2C0)
void Mark_GameWorldMpPtr()
{
	if (Mark_Asset(ASSET_TYPE_GAMEWORLD_MP, *varGameWorldMpPtr, varGameWorldMp))
		Mark_PathData(&varGameWorldMp->path);
}

// ---- effects

// 005437D0  EffectsCore/fx_effect_load_db.h:5429 (1401FEC00)
void Mark_FxEffectDefHandle()
{
	Mark_FxEffectDefHandle_Inline(varFxEffectDefHandle);
}
// 0053CC40  EffectsCore/fx_effect_load_db.h:5520 (1401FEC40)
void Mark_FxElemVisuals()
{
	switch (varFxElemDef->elemType)
	{
	case FX_ELEM_TYPE_MODEL:
		Mark_XModelPtr(&varFxElemVisuals->model);
		break;
	case FX_ELEM_TYPE_RUNNER:
	case FX_ELEM_TYPE_SOUND:
	case FX_ELEM_TYPE_OMNI_LIGHT:
		break;
	case FX_ELEM_TYPE_SPOT_LIGHT:
		varGfxLightDefPtr = &varFxElemVisuals->lightDef;
		Mark_GfxLightDefPtr();
		break;
	default:
		Mark_MaterialHandle_Inline(&varFxElemVisuals->material);
	}
}
// name made up, part of 0053CD30 Mark_FxElemDefArray  EffectsCore/fx_effect_load_db.h:6521 (1401FECF0)
void Mark_FxElemDefVisuals()
{
	if (varFxElemDef->elemType == FX_ELEM_TYPE_DECAL)
	{
		FxElemMarkVisuals *mark = varFxElemDefVisuals->markArray;
		if (!mark)
			return;
		varFxElemMarkVisuals = mark;
		for (int count = varFxElemDef->visualCount; count; --count)
		{
			varFxElemMarkVisuals = mark++;
			Material **material = varFxElemMarkVisuals->materials;
			for (int i = 0; i < 2; ++i)
				Mark_MaterialHandle_Inline(material++);
		}
	}
	else if (varFxElemDef->visualCount < 2)
	{
		varFxElemVisuals = &varFxElemDefVisuals->instance;
		Mark_FxElemVisuals();
	}
	else if (FxElemVisuals *visuals = varFxElemDefVisuals->array)
	{
		for (int count = varFxElemDef->visualCount; count; --count)
		{
			varFxElemVisuals = visuals++;
			Mark_FxElemVisuals();
		}
	}
}
// name made up, part of 005437D0 Mark_FxEffectDefHandle  EffectsCore/fx_effect_load_db.h:5429 (1401FEE10), Mark_FxElemDefArray
// 0053CD30 inlined
void Mark_FxEffectDef()
{
	FxElemDef *elem = varFxEffectDef->elemDefs;
	if (!elem)
		return;
	varFxElemDef = elem;
	int count = varFxEffectDef->elemDefCountEmission + varFxEffectDef->elemDefCountOneShot + varFxEffectDef->elemDefCountLooping;
	for (; count > 0; --count)
	{
		varFxElemDef = elem++;
		varFxElemDefVisuals = &varFxElemDef->visuals;
		Mark_FxElemDefVisuals();
	}
}

// ---- the map

// 00543890  DynEntity/dynentity_load_db.h:1109 (1401FEFB0)
void Mark_DynEntityDefArray(int count)
{
	DynEntityDef *def = varDynEntityDef;
	for (; count > 0; --count)
	{
		varDynEntityDef = def++;
		Mark_XModelPtr(&varDynEntityDef->xModel);
		Mark_XModelPtr(&varDynEntityDef->destroyedxModel);
		Mark_FxEffectDefHandle_Inline(&varDynEntityDef->destroyFx);
		varXModelPiecesPtr = &varDynEntityDef->destroyPieces;
		Mark_XModelPiecesPtr();
		Mark_PhysPresetPtr(&varDynEntityDef->physPreset);
		Mark_ScriptString(&varDynEntityDef->targetname);
		Mark_ScriptString(&varDynEntityDef->target);
	}
}
// 00544330  qcommon/cm_local_load_db.h:8023 (140200D40)
void Mark_clipMap_t()
{
	if (cStaticModel_s *model = varclipMap_t->staticModelList)
	{
		varcStaticModel_t = model;
		for (int count = varclipMap_t->numStaticModels; count > 0; --count)
		{
			varcStaticModel_t = model++;
			Mark_XModelPtr(&varcStaticModel_t->xmodel);
		}
	}
	varMapEntsPtr = &varclipMap_t->mapEnts;
	Mark_Asset(ASSET_TYPE_MAP_ENTS, *varMapEntsPtr, varMapEnts);
	if (varclipMap_t->dynEntDefList[0])
	{
		varDynEntityDef = varclipMap_t->dynEntDefList[0];
		Mark_DynEntityDefArray(varclipMap_t->dynEntCount[0]);
	}
	if (varclipMap_t->dynEntDefList[1])
	{
		varDynEntityDef = varclipMap_t->dynEntDefList[1];
		Mark_DynEntityDefArray(varclipMap_t->dynEntCount[1]);
	}
	if (varclipMap_t->constraints)
	{
		varPhysConstraint = varclipMap_t->constraints;
		Mark_PhysConstraintArray(varclipMap_t->num_constraints);
	}
}
// 00544420  qcommon/zbarrier_load_db.h:1181 (1402014C0): its only caller has six
void Mark_ZBarrierBoardArray(int)
{
	ZBarrierBoard *board = varZBarrierBoard;
	for (int i = 0; i < 6; ++i)
	{
		varZBarrierBoard = board++;
		Mark_XModelPtr(&varZBarrierBoard->pBoardModel);
		Mark_XModelPtr(&varZBarrierBoard->pAlternateBoardModel);
		Mark_XModelPtr(&varZBarrierBoard->pUpgradedBoardModel);
		Mark_FxEffectDefHandle_Inline(&varZBarrierBoard->repairEffect1);
		Mark_FxEffectDefHandle_Inline(&varZBarrierBoard->repairEffect2);
		Mark_ScriptString(&varZBarrierBoard->zombieBoardTearStateName);
		Mark_ScriptString(&varZBarrierBoard->zombieBoardTearSubStateName);
	}
}
// name made up, part of 00544590 Mark_ZBarrierDefPtr  qcommon/zbarrier_load_db.h:1335 (140201660)
void Mark_ZBarrierDef()
{
	Mark_ScriptString(&varZBarrierDef->zombieTauntAnimState);
	Mark_ScriptString(&varZBarrierDef->zombieReachThroughAnimState);
	varZBarrierBoard = varZBarrierDef->boards;
	Mark_ZBarrierBoardArray(6);
}

// ---- menus

// 0053DBA0  ui/ui_shared_load_db.h:10710 (1402030D0)
void Mark_listBoxDef_t()
{
	Mark_MaterialHandle_Inline(&varlistBoxDef_t->selectIcon);
	Mark_MaterialHandle_Inline(&varlistBoxDef_t->backgroundItemListbox);
	Mark_MaterialHandle_Inline(&varlistBoxDef_t->highlightTexture);
}
static inline bool Mark_focusItemDef_ptr(focusItemDef_s **item)  // name made up: true if it is there
{
	varfocusItemDef_ptr = item;
	if (!*varfocusItemDef_ptr)
		return false;
	varfocusItemDef_t = *varfocusItemDef_ptr;
	varfocusDefData_t = &varfocusItemDef_t->focusTypeData;
	return true;
}
// 0053DC60  ui/ui_shared_load_db.h:11115 (140203180): of all the kinds of focus data, only a list has assets
void Mark_textDefData_t()
{
	switch (varitemDef_t->type)
	{
	case 3:
	case ITEM_TYPE_LISTBOX:
	case 5:
	case 7:
	case 8:
	case 9:
	case ITEM_TYPE_MULTI:
	case ITEM_TYPE_DVARENUM:
	case 0xC:
	case 0xD:
	case 0xE:
	case 0x10:
	case 0x14:
	case ITEM_TYPE_BLANK_BUTTON:
	case ITEM_TYPE_PROFILE_MULTI:
	case 0x1E:
		if (!Mark_focusItemDef_ptr(&vartextDefData_t->focusItemDef) || varitemDef_t->type != ITEM_TYPE_LISTBOX)
			return;
		varlistBoxDef_ptr = &varfocusDefData_t->listBox;
		if (*varlistBoxDef_ptr)
		{
			varlistBoxDef_t = *varlistBoxDef_ptr;
			Mark_listBoxDef_t();
		}
	}
}
// 0053DD00  ui/ui_shared_load_db.h:11485 (1402031F0)
void Mark_itemDefData_t()
{
	switch (varitemDef_t->type)
	{
	case 1:
	case 3:
	case ITEM_TYPE_LISTBOX:
	case 5:
	case 7:
	case 8:
	case 9:
	case ITEM_TYPE_MULTI:
	case ITEM_TYPE_DVARENUM:
	case 0xC:
	case 0xD:
	case 0xE:
	case ITEM_TYPE_GAME_MESSAGE_WINDOW:
	case 0x10:
	case 0x12:
	case 0x14:
	case ITEM_TYPE_PROFILE_MULTI:
		vartextDef_ptr = &varitemDefData_t->textDef;
		if (*vartextDef_ptr)
		{
			vartextDef_t = *vartextDef_ptr;
			vartextDefData_t = &vartextDef_t->textTypeData;
			Mark_textDefData_t();
		}
		break;
	case 0x13:
	case ITEM_TYPE_BLANK_BUTTON:
		Mark_focusItemDef_ptr(&varitemDefData_t->blankButtonDef);
		break;
	}
}
static inline void Mark_Window(windowDef_t *window)  // name made up
{
	varWindow = window;
	varwindowDef_t = varWindow;
	Mark_MaterialHandle_Inline(&varwindowDef_t->background);
}
// 0053DE30  ui/ui_shared_load_db.h:11737 (140203270)
void Mark_menuDef_t()
{
	Mark_Window(&varmenuDef_t->window);
	itemDef_s **item = varmenuDef_t->items;
	if (!item)
		return;
	varitemDef_ptr = item;
	for (int count = varmenuDef_t->itemCount; count > 0; --count)
	{
		varitemDef_ptr = item++;
		if (!*varitemDef_ptr)
			continue;
		varitemDef_t = *varitemDef_ptr;
		Mark_Window(&varitemDef_t->window);
		varitemDefData_t = &varitemDef_t->typeData;
		Mark_itemDefData_t();
	}
}
// 0053DF60  ui/ui_shared_load_db.h:12025 (140203370)
void Mark_MenuListPtr()
{
	if (!Mark_Asset(ASSET_TYPE_MENULIST, *varMenuListPtr, varMenuList))
		return;
	menuDef_t **menu = varMenuList->menus;
	if (!menu)
		return;
	varmenuDef_ptr = menu;
	for (int count = varMenuList->menuCount; count > 0; --count)
	{
		varmenuDef_ptr = menu++;
		if (Mark_Asset(ASSET_TYPE_MENU, *varmenuDef_ptr, varmenuDef_t))
			Mark_menuDef_t();
	}
}

// ---- effect tables, destructibles, weapons

// 005456F0  cgame/cg_effects_load_db.h:415 (1402038E0): a table has 21 entries
void Mark_FxImpactTable()
{
	FxImpactEntry *entry = varFxImpactTable->table;
	if (!entry)
		return;
	for (int i = 0; i < 21; ++i)
	{
		varFxImpactEntry = entry++;
		const FxEffectDef **effect = varFxImpactEntry->nonflesh;
		for (int j = 0; j < 32; ++j)
			Mark_FxEffectDefHandle_Inline(effect++);
		effect = varFxImpactEntry->flesh;
		for (int j = 0; j < 4; ++j)
			Mark_FxEffectDefHandle_Inline(effect++);
	}
}
// 00545770  cgame/cg_footstepfxtable_load_db.h:295 (140203D80)
void Mark_FootstepFXTableDefPtr()
{
	if (!Mark_Asset(ASSET_TYPE_FOOTSTEPFX_TABLE, *varFootstepFXTableDefPtr, varFootstepFXTableDef))
		return;
	const FxEffectDef **effect = varFootstepFXTableDef->footstepFX;
	for (int i = 0; i < 32; ++i)
		Mark_FxEffectDefHandle_Inline(effect++);
}
// one element of 00545890 Mark_DestructiblePieceArray  physics/destructibledef_load_db.h:1271 (1402042D0), Mark_DestructibleStageArray inlined
void Mark_DestructiblePiece()
{
	DestructibleStage *stage = varDestructiblePiece->stages;
	for (int i = 0; i < 5; ++i)
	{
		varDestructibleStage = stage++;
		Mark_ScriptString(&varDestructibleStage->showBone);
		Mark_FxEffectDefHandle_Inline(&varDestructibleStage->breakEffect);
		XModel **model = varDestructibleStage->spawnModel;
		for (int j = 0; j < 3; ++j)
			Mark_XModelPtr(model++);
		Mark_PhysPresetPtr(&varDestructibleStage->physPreset);
	}
	Mark_PhysConstraintsPtr(&varDestructiblePiece->physConstraints);
	Mark_FxEffectDefHandle_Inline(&varDestructiblePiece->burnEffect);
	Mark_ScriptString(&varDestructiblePiece->enableLabel);
}
// 00545980  physics/destructibledef_load_db.h:1291 (1402044A0)
void Mark_DestructibleDef()
{
	Mark_XModelPtr(&varDestructibleDef->model);
	Mark_XModelPtr(&varDestructibleDef->pristineModel);
	DestructiblePiece *piece = varDestructibleDef->pieces;
	if (!piece)
		return;
	varDestructiblePiece = piece;
	for (int count = varDestructibleDef->numPieces; count > 0; --count)
	{
		varDestructiblePiece = piece++;
		Mark_DestructiblePiece();
	}
}
// 0053E1F0  tracers/tracer_load_db.h:686 (140204730)
void Mark_TracerDefPtr()
{
	if (Mark_Asset(ASSET_TYPE_TRACER, *varTracerDefPtr, varTracerDef))
		Mark_MaterialHandle_Inline(&varTracerDef->material);
}
// 0053E4C0  bgame/bg_common_load_db.h:1754 (140204E00)
void Mark_WeaponCamo()
{
	Mark_GfxImagePtr(&varWeaponCamo->solidBaseImage);
	Mark_GfxImagePtr(&varWeaponCamo->patternBaseImage);
	if (WeaponCamoSet *set = varWeaponCamo->camoSets)
	{
		varWeaponCamoSet = set;
		for (int count = varWeaponCamo->numCamoSets; count > 0; --count)
		{
			varWeaponCamoSet = set++;
			Mark_GfxImagePtr(&varWeaponCamoSet->solidCamoImage);
			Mark_GfxImagePtr(&varWeaponCamoSet->patternCamoImage);
		}
	}
	WeaponCamoMaterialSet *set = varWeaponCamo->camoMaterials;
	if (!set)
		return;
	varWeaponCamoMaterialSet = set;
	for (int count = varWeaponCamo->numCamoMaterials; count > 0; --count)
	{
		varWeaponCamoMaterialSet = set++;
		WeaponCamoMaterial *material = varWeaponCamoMaterialSet->materials;
		if (!material)
			continue;
		varWeaponCamoMaterial = material;
		for (int left = varWeaponCamoMaterialSet->numMaterials; left > 0; --left)
		{
			varWeaponCamoMaterial = material++;
			if (varWeaponCamoMaterial->baseMaterials)
			{
				varMaterialHandle = varWeaponCamoMaterial->baseMaterials;
				Mark_MaterialHandleArray(varWeaponCamoMaterial->numBaseMaterials);
			}
			if (varWeaponCamoMaterial->camoMaterials)
			{
				varMaterialHandle = varWeaponCamoMaterial->camoMaterials;
				Mark_MaterialHandleArray(varWeaponCamoMaterial->numBaseMaterials);
			}
		}
	}
}
// 0053E790  bgame/bg_weapons_load_db.h:18960 (140207CC0)
void Mark_flameTable()
{
	Mark_MaterialHandle_Inline(&varflameTable->fire);
	Mark_MaterialHandle_Inline(&varflameTable->smoke);
	Mark_MaterialHandle_Inline(&varflameTable->heat);
	Mark_MaterialHandle_Inline(&varflameTable->drips);
	Mark_MaterialHandle_Inline(&varflameTable->streamFuel);
	Mark_MaterialHandle_Inline(&varflameTable->streamFuel2);
	Mark_MaterialHandle_Inline(&varflameTable->streamFlame);
	Mark_MaterialHandle_Inline(&varflameTable->streamFlame2);
}
// name made up, part of 0053ED10 Mark_EmblemSetPtr  bgame/bg_emblems_load_db.h:1934 (1402095F0)
void Mark_EmblemSet()
{
	if (EmblemIcon *icon = varEmblemSet->icons)
	{
		varEmblemIcon = icon;
		for (int count = varEmblemSet->iconCount; count > 0; --count)
		{
			varEmblemIcon = icon++;
			Mark_GfxImagePtr(&varEmblemIcon->image);
		}
	}
	EmblemBackground *background = varEmblemSet->backgrounds;
	if (!background)
		return;
	varEmblemBackground = background;
	for (int count = varEmblemSet->backgroundCount; count > 0; --count)
	{
		varEmblemBackground = background++;
		Mark_MaterialHandle_Inline(&varEmblemBackground->material);
	}
}

// ---- fonts and glass

// 00541690  gfx_d3d/r_font_load_db.h:708 (14020F1E0)
void Mark_FontHandle()
{
	if (!Mark_Asset(ASSET_TYPE_FONT, *varFontHandle, varFont))
		return;
	Mark_MaterialHandle_Inline(&varFont->material);
	Mark_MaterialHandle_Inline(&varFont->glowMaterial);
}
// name made up, part of 00541710 Mark_FontIconHandle  gfx_d3d/r_fonticon_load_db.h:1041 (14020F5D0), Mark_FontIconEntryArray 005416B0 inlined
void Mark_FontIcon()
{
	FontIconEntry *entry = varFontIcon->fontIconEntry;
	if (!entry)
		return;
	varFontIconEntry = entry;
	for (int count = varFontIcon->numEntries; count > 0; --count)
	{
		varFontIconEntry = entry++;
		Mark_MaterialHandle_Inline(&varFontIconEntry->fontIconMaterialHandle);
	}
}
// 00549270  glass/glass_load_db.h:1266 (14020FA70)
void Mark_GlassDef()
{
	Mark_MaterialHandle_Inline(&varGlassDef->pristineMaterial);
	Mark_MaterialHandle_Inline(&varGlassDef->crackedMaterial);
	Mark_MaterialHandle_Inline(&varGlassDef->shardMaterial);
	Mark_FxEffectDefHandle_Inline(&varGlassDef->crackEffect);
	Mark_FxEffectDefHandle_Inline(&varGlassDef->shatterEffect);
}
// 005493D0  glass/glass_load_db.h:1582 (14020FB80), Mark_GlassArray inlined
void Mark_GlassesPtr()
{
	if (!Mark_Asset(ASSET_TYPE_GLASSES, *varGlassesPtr, varGlasses))
		return;
	Glass *glass = varGlasses->glasses;
	if (!glass)
		return;
	varGlass = glass;
	for (int count = varGlasses->numGlasses; count > 0; --count)
	{
		varGlass = glass++;
		if (varGlass->glassDef)
		{
			varGlassDef = varGlass->glassDef;
			Mark_GlassDef();
		}
	}
}

// ---- the renderer's world

// name made up, part of 005413F0 Mark_GfxWorld  gfx_d3d/r_bsp_load_db.h:16279 (14020EAB0)
void Mark_GfxWorldDpvsStatic()
{
	if (StoreBspSurfNode *surface = varGfxWorldDpvsStatic->surfaces)
	{
		varGfxSurface = surface;
		for (int count = varGfxWorld->surfaceCount; count > 0; --count)
		{
			varGfxSurface = surface++;
			Mark_MaterialHandle_Inline(const_cast<Material **>(&varGfxSurface->material));
		}
	}
	GfxStaticModelDrawInst *model = varGfxWorldDpvsStatic->smodelDrawInsts;
	if (!model)
		return;
	varGfxStaticModelDrawInst = model;
	for (int count = varGfxWorldDpvsStatic->smodelCount; count > 0; --count)
	{
		varGfxStaticModelDrawInst = model++;
		Mark_XModelPtr(&varGfxStaticModelDrawInst->model);
	}
}
// name made up, part of 005413F0 Mark_GfxWorld  gfx_d3d/r_bsp_load_db.h:16279 (14020EBA0)
void Mark_GfxWorldDraw()
{
	if (GfxReflectionProbe *probe = varGfxWorldDraw->reflectionProbes)
	{
		varGfxReflectionProbe = probe;
		for (int count = varGfxWorldDraw->reflectionProbeCount; count > 0; --count)
		{
			varGfxReflectionProbe = probe++;
			Mark_GfxImagePtr(&varGfxReflectionProbe->reflectionImage);
		}
	}
	GfxLightmapArray *lightmap = varGfxWorldDraw->lightmaps;
	if (!lightmap)
		return;
	varGfxLightmapArray = lightmap;
	for (int count = varGfxWorldDraw->lightmapCount; count > 0; --count)
	{
		varGfxLightmapArray = lightmap++;
		Mark_GfxImagePtr(&varGfxLightmapArray->primary);
		Mark_GfxImagePtr(&varGfxLightmapArray->secondary);
	}
}
// 005413F0  gfx_d3d/r_bsp_load_db.h:16279 (14020ECA0)
void Mark_GfxWorld()
{
	if (varGfxWorld->sunLight)
	{
		varGfxLight = varGfxWorld->sunLight;
		varGfxLightDefPtr = &varGfxLight->def;
		Mark_GfxLightDefPtr();
	}
	varGfxWorldDraw = &varGfxWorld->draw;
	Mark_GfxWorldDraw();
	if (MaterialMemory *memory = varGfxWorld->materialMemory)
	{
		varMaterialMemory = memory;
		for (int count = varGfxWorld->materialMemoryCount; count > 0; --count)
		{
			varMaterialMemory = memory++;
			Mark_MaterialHandle_Inline(&varMaterialMemory->material);
		}
	}
	varsunflare_t = &varGfxWorld->sun;
	Mark_MaterialHandle_Inline(&varsunflare_t->spriteMaterial);
	Mark_MaterialHandle_Inline(&varsunflare_t->flareMaterial);
	Mark_GfxImagePtr(&varGfxWorld->outdoorImage);
	varGfxWorldDpvsStatic = &varGfxWorld->dpvs;
	Mark_GfxWorldDpvsStatic();
	Mark_MaterialHandle_Inline(&varGfxWorld->waterMaterial);
	Mark_MaterialHandle_Inline(&varGfxWorld->coronaMaterial);
	Mark_MaterialHandle_Inline(&varGfxWorld->ropeMaterial);
	Mark_MaterialHandle_Inline(&varGfxWorld->lutMaterial);
}
#endif
