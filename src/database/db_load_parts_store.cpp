// database/db_load.cpp, Store build: the parts of sounds, models, materials, effects, maps, weapons, fonts and glass that
// point to more. The server has these in each part's own <name>_load_db.h, compiled into the same file, most of them as
// one function for an array; the Store has one for an element and the loop in its caller.
// db_load_assets_store.cpp says how the loaders work. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "database/db_load.cpp"
#ifdef T6_STORE
#include "bgame/bg_weapons_store.h"
#include "clientscript/cscr_vm.h"
#include "database/db_load_assets_store.h"
#include "game/pathnode_store.h"
#include "xanim/xanim_store.h"

extern SndAlias *varSndAlias;
extern SndAliasList *varSndAliasList;
extern SndAssetBankEntry *varSndAssetBankEntry;
extern SndLoadedAssets *varSndLoadedAssets;
extern char *varSndChar2048;
extern XSurfaceCollisionTree *varXSurfaceCollisionTree;
extern XSurfaceCollisionNode *varXSurfaceCollisionNode;
extern XSurfaceCollisionLeaf *varXSurfaceCollisionLeaf;
extern XRigidVertList *varXRigidVertList;
extern XSurfaceVertexInfo *varXSurfaceVertexInfo;
extern unsigned short *varXBlendInfo;
extern float *varfloat;
extern XSurface *varXSurface;
extern GfxPackedVertex **varGfxPackedVertex0Union;
extern GfxPackedVertex *varGfxPackedVertex0;
extern ID3D11Buffer **varGfxVertexBuffer;
extern ID3D11Buffer **varGfxIndexBuffer;
extern unsigned short *varr_index16_t;
extern unsigned short *varUnsignedShort;
extern unsigned char *varbyte;
extern GfxVertexShaderLoadDef *varGfxVertexShaderLoadDef;
extern GfxPixelShaderLoadDef *varGfxPixelShaderLoadDef;
extern MaterialVertexShaderProgram *varMaterialVertexShaderProgram;
extern MaterialPixelShaderProgram *varMaterialPixelShaderProgram;
extern MaterialVertexShader **varMaterialVertexShaderPtr;
extern MaterialVertexShader *varMaterialVertexShader;
extern MaterialPixelShader **varMaterialPixelShaderPtr;
extern MaterialPixelShader *varMaterialPixelShader;
extern MaterialVertexDeclaration *varMaterialVertexDeclaration;
extern MaterialShaderArgument *varMaterialShaderArgument;
extern MaterialArgumentDef *varMaterialArgumentDef;
extern MaterialPass *varMaterialPass;
extern MaterialTechnique *varMaterialTechnique;
extern PhysConstraint *varPhysConstraint;
extern PhysConstraints *varPhysConstraints;
extern cbrushside_t *varcbrushside_t;
extern cplane_s *varcplane_t;
extern vec3_t *varshared_vec3_t;
extern BrushWrapper *varBrushWrapper;
extern PhysGeomInfo *varPhysGeomInfo;
extern PhysGeomList *varPhysGeomList;
extern XModelPieces *varXModelPieces;
extern XModelPieces **varXModelPiecesPtr;
extern XModelPiece *varXModelPiece;
extern pathnode_t *varpathnode_constant_t;  // of the server's pathnode_constant_t, a node's first member
extern pathlink_s *varpathlink_t;
extern pathnode_tree_nodes_t *varpathnode_tree_nodes_t;
extern pathnode_tree_info_t *varpathnode_tree_info_t;
extern pathnode_tree_t **varpathnode_tree_ptr;
extern pathnode_tree_t *varpathnode_tree_t;
extern unsigned short *varushort;
extern FxElemMarkVisuals *varFxElemMarkVisuals;
extern FxElemVisuals *varFxElemVisuals;
extern FxElemDefVisuals *varFxElemDefVisuals;
extern FxEffectDefRef *varFxEffectDefRef;
extern FxElemExtendedDefPtr *varFxElemExtendedDefPtr;
extern FxTrailDef *varFxTrailDef;
extern FxTrailVertex *varFxTrailVertex;
extern FxSpotLightDef *varFxSpotLightDef;
extern void *varvoid;
extern FxElemVelStateSample *varFxElemVelStateSample;
extern FxElemVisStateSample *varFxElemVisStateSample;
extern FxElemSpawnSound *varFxElemSpawnSound;
extern FxElemDef *varFxElemDef;
extern FxEffectDef *varFxEffectDef;
extern GfxLightDef **varGfxLightDefPtr;
extern PhysPreset **varPhysPresetPtr;
extern PhysConstraints **varPhysConstraintsPtr;
extern DynEntityDef *varDynEntityDef;
extern cNode_t *varcNode_t;
extern ClipMaterial *varClipMaterial;
extern cLeafBrushNode_s *varcLeafBrushNode_t;
extern cLeafBrushNodeData_t *varcLeafBrushNodeData_t;
extern cLeafBrushNodeLeaf_t *varcLeafBrushNodeLeaf_t;
extern unsigned short *varLeafBrush;
extern cbrush_t *varcbrush_array_t;
extern cbrush_t *varcbrush_t;
extern Bounds *varBoundsArray;
extern int *varint;
extern ClipInfo *varClipInfo;
extern cmodel_t *varcmodel_t;
extern cmodel_t *varcmodel2_t;
extern TriggerModel *varTriggerModel;
extern TriggerHull *varTriggerHull;
extern TriggerSlab *varTriggerSlab;
extern GfxBrushModel *varGfxBrushModel;
extern AddonMapEnts *varAddonMapEnts;
extern ZBarrierBoard *varZBarrierBoard;
extern ZBarrierDef *varZBarrierDef;
extern DestructibleStage *varDestructibleStage;
extern WeaponCamoMaterial *varWeaponCamoMaterial;
extern VehicleEngineSound *varVehicleEngineSound;
extern ddlMemberDef_t *varddlMemberDef_t;
extern ddlHash_t *varddlHash_t;
extern ddlStructDef_t *varddlStructDef_t;
extern ddlEnumDef_t *varddlEnumDef_t;
extern ddlDef_t *varddlDefNext;
extern Font_s *varFont;
extern Glyph *varGlyph;
extern KerningPairs *varKerningPairs;
extern FontIconEntry *varFontIconEntry;
extern FontIconName *varFontIconName;
extern FontIconAlias *varFontIconAlias;
extern FontIcon *varFontIcon;
extern GlassDef *varGlassDef;

extern XAnimParts *varXAnimParts;
extern XAnimNotifyInfo *varXAnimNotifyInfo;
extern XAnimDeltaPart *varXAnimDeltaPart;
extern XAnimIndices *varXAnimIndices;
extern SndDuck *varSndDuck;
extern float *varSndFloatAlign16;
extern SndRuntimeAssetBank *varSndRuntimeAssetBank;
extern SndIndexEntry *varSndIndexEntry;
extern SndRadverb *varSndRadverb;
extern SndDialogScriptIdLookup *varSndDialogScriptIdLookup;
extern SndBank *varSndBank;
extern SndVolumeGroup *varSndVolumeGroup;
extern SndCurve *varSndCurve;
extern SndPan *varSndPan;
extern SndDuckGroup *varSndDuckGroup;
extern SndContext *varSndContext;
extern SndMaster *varSndMaster;
extern SndSidechainDuck *varSndSidechainDuck;
extern SndFutz *varSndFutz;
extern SndDriverGlobals *varSndDriverGlobals;
struct MaterialInfo  // the start of Material
{
	const char *name;
	unsigned char unknown8[0x30 - 8];
};
extern Material *varMaterial;
extern MaterialInfo *varMaterialInfo;
extern MaterialTechniqueSet **varMaterialTechniqueSetPtr;
extern MaterialTextureDef *varMaterialTextureDef;
extern MaterialConstantDef *varMaterialConstantDef;
extern GfxStateBits *varGfxStateBitsTable;
extern GfxStateBits *varGfxStateBits;
extern PathData *varPathData;
extern pathnode_t *varpathnode_t;
extern pathbasenode_t *varpathbasenode_t;
extern flameTable *varflameTable;
extern EmblemSet *varEmblemSet;
extern EmblemLayer *varEmblemLayer;
extern EmblemCategory *varEmblemCategory;
extern EmblemIconType *varEmblemIconType;
extern EmblemBGCategory *varEmblemBGCategory;
extern EmblemIcon *varEmblemIcon;
extern EmblemBackground *varEmblemBackground;

void Load_MaterialTechniqueSetPtr(bool atStreamStart);
void Load_XAnimDeltaPart(bool atStreamStart);
struct XAnimPartTrans;
struct XAnimDeltaPartQuat2;
struct XAnimDeltaPartQuat;
struct XAnimDeltaPart
{
	XAnimPartTrans *trans;
	XAnimDeltaPartQuat2 *quat2;
	XAnimDeltaPartQuat *quat;
};
extern XAnimPartTrans *varXAnimPartTrans;
extern XAnimDeltaPartQuat2 *varXAnimDeltaPartQuat2;
extern XAnimDeltaPartQuat *varXAnimDeltaPartQuat;
void Load_XAnimPartTrans(bool atStreamStart);
void Load_XAnimDeltaPartQuat2(bool atStreamStart);
void Load_XAnimDeltaPartQuat(bool atStreamStart);
void Load_XAnimIndices(bool atStreamStart);
void Load_GfxLightDefPtr(bool atStreamStart);
void Load_PhysPresetPtr(bool atStreamStart);
void Load_PhysConstraintsPtr(bool atStreamStart);
// gfx_d3d/
void Load_VertexBuffer(ID3D11Buffer **vb, void *data, int size);
void Load_IndexBuffer(ID3D11Buffer **ib, void *data, int indexCount);

static inline void Load_XModel(XModel **model)  // names made up: a field that is an asset's
{
	varXModelPtr = model;
	Load_XModelPtr(false);
}
static inline void Load_Effect(const FxEffectDef **effect)
{
	varFxEffectDefHandle = effect;
	Load_FxEffectDefHandle(false);
}
static inline void Load_Material(Material **material)
{
	varMaterialHandle = material;
	Load_MaterialHandle(false);
}

// ---- sounds

// one element of 0053A930 Load_SndAliasArray  sound/snd_alias_load_db.h:1019 (1401FA1F0)
void Load_SndAlias(bool)
{
	if (!Load_Stream(false, varSndAlias, sizeof(*varSndAlias)))
		return;
	Load_Name(&varSndAlias->name);
	Load_Name(&varSndAlias->subtitle);
	Load_Name(&varSndAlias->secondaryname);
	Load_Name(&varSndAlias->assetFileName);
}
// one element of 0053AB10 Load_SndAliasListArray  sound/snd_alias_load_db.h:1105 (1401FA270)
void Load_SndAliasList(bool)
{
	if (!Load_Stream(false, varSndAliasList, sizeof(*varSndAliasList)))
		return;
	Load_Name(&varSndAliasList->name);
	if (Load_Reference(varSndAliasList->head, varSndAlias, 3))
		Load_Array(true, varSndAlias, varSndAliasList->count, Load_SndAlias);
}
// 0053AC30  sound/snd_asset_bank_load_db.h:614 (1401FA360)
void Load_SndLoadedAssets(bool)
{
	if (!Load_Stream(false, varSndLoadedAssets, sizeof(*varSndLoadedAssets)))
		return;
	Load_Name(&varSndLoadedAssets->zone);
	Load_Name(&varSndLoadedAssets->language);
	if (varSndLoadedAssets->entries)
	{
		Load_Here(varSndLoadedAssets->entries, varSndAssetBankEntry, 3);
		Load_Stream(true, varSndAssetBankEntry, varSndLoadedAssets->entryCount * sizeof(SndAssetBankEntry));
	}
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	if (varSndLoadedAssets->data)
	{
		Load_Here(varSndLoadedAssets->data, varSndChar2048, 2047);
		Load_Stream(true, varSndChar2048, varSndLoadedAssets->dataSize);
	}
	DB_PopStreamPos();
}

// ---- models' surfaces

// 0053B160  gfx_d3d/r_xsurface_load_db.h:3137 (1401FAAC0)
void Load_XSurfaceCollisionTree(bool)
{
	if (!Load_Stream(true, varXSurfaceCollisionTree, sizeof(*varXSurfaceCollisionTree)))
		return;
	if (varXSurfaceCollisionTree->nodes)
	{
		Load_Here(varXSurfaceCollisionTree->nodes, varXSurfaceCollisionNode, 15);
		Load_Stream(true, varXSurfaceCollisionNode, varXSurfaceCollisionTree->nodeCount * sizeof(XSurfaceCollisionNode));
	}
	if (varXSurfaceCollisionTree->leafs)
	{
		Load_Here(varXSurfaceCollisionTree->leafs, varXSurfaceCollisionLeaf, 1);
		Load_Stream(true, varXSurfaceCollisionLeaf, varXSurfaceCollisionTree->leafCount * sizeof(XSurfaceCollisionLeaf));
	}
}
// one element of 0053B200 Load_XRigidVertListArray  gfx_d3d/r_xsurface_load_db.h:3290 (1401FAB60)
void Load_XRigidVertList(bool)
{
	if (Load_Stream(false, varXRigidVertList, sizeof(*varXRigidVertList)) &&
	    Load_Reference(varXRigidVertList->collisionTree, varXSurfaceCollisionTree, 3))
		Load_XSurfaceCollisionTree(true);
}
// 0053B2A0  gfx_d3d/r_xsurface_load_db.h:3651 (1401FABF0): a vertex has a pair of numbers for each bone but the first, which has one
void Load_XSurfaceVertexInfo(bool)
{
	if (!Load_Stream(false, varXSurfaceVertexInfo, sizeof(*varXSurfaceVertexInfo)))
		return;
	const short *vertCount = varXSurfaceVertexInfo->vertCount;
	if (Load_Reference(varXSurfaceVertexInfo->vertsBlend, varXBlendInfo, 1))
		Load_Stream(true, varXBlendInfo, (vertCount[3] * 7 + vertCount[2] * 5 + vertCount[1] * 3 + vertCount[0]) * 2);
	vertCount = varXSurfaceVertexInfo->vertCount;
	if (Load_Reference(varXSurfaceVertexInfo->tensionData, varfloat, 3))
		Load_Stream(true, varfloat, (vertCount[3] + vertCount[2] + vertCount[1] + vertCount[0]) * 4);
}
// name made up, part of 0053B3A0 Load_XSurfaceArray  gfx_d3d/r_xsurface_load_db.h:5298 (1401FAD40): the vertices of a
// surface that no bones move
void Load_GfxPackedVertex0Union(bool)
{
	if (!(varXSurface->flags & 1) && Load_Reference(*varGfxPackedVertex0Union, varGfxPackedVertex0, 15))
		Load_Stream(true, varGfxPackedVertex0, varXSurface->vertCount * sizeof(GfxPackedVertex));
}
// one element of 0053B3A0 Load_XSurfaceArray  gfx_d3d/r_xsurface_load_db.h:5298 (1401FADC0)
void Load_XSurface(bool)
{
	if (!Load_Stream(false, varXSurface, sizeof(*varXSurface)))
		return;
	varXSurfaceVertexInfo = &varXSurface->vertInfo;
	Load_XSurfaceVertexInfo(false);
	varGfxPackedVertex0Union = &varXSurface->verts0;
	Load_GfxPackedVertex0Union(false);
	varGfxVertexBuffer = &varXSurface->vb0;
	Load_Stream(false, varGfxVertexBuffer, sizeof(*varGfxVertexBuffer));
	Load_VertexBuffer(&varXSurface->vb0, varXSurface->verts0, varXSurface->vertCount * sizeof(GfxPackedVertex));
	if (Load_Reference(varXSurface->vertList, varXRigidVertList, 3))
		Load_Array(true, varXRigidVertList, varXSurface->vertListCount, Load_XRigidVertList);
	if (Load_Reference(varXSurface->triIndices, varr_index16_t, 15))
		Load_Stream(true, varr_index16_t, varXSurface->triCount * 6);
	varGfxIndexBuffer = &varXSurface->indexBuffer;
	Load_Stream(false, varGfxIndexBuffer, sizeof(*varGfxIndexBuffer));
	Load_IndexBuffer(&varXSurface->indexBuffer, varXSurface->triIndices, varXSurface->triCount * 3);
}

// ---- materials' shaders

// part of 0053B700 Load_MaterialVertexShader  gfx_d3d/r_material_load_db.h:8689 (1401FB370), Load_GfxVertexShaderLoadDef
// 0053B640 inlined
void Load_MaterialVertexShaderProgram(bool)
{
	if (!Load_Stream(false, varMaterialVertexShaderProgram, sizeof(*varMaterialVertexShaderProgram)))
		return;
	varGfxVertexShaderLoadDef = &varMaterialVertexShaderProgram->loadDef;
	if (Load_Stream(false, varGfxVertexShaderLoadDef, sizeof(*varGfxVertexShaderLoadDef)) &&
	    varGfxVertexShaderLoadDef->program)
	{
		Load_Here(const_cast<unsigned char *&>(reinterpret_cast<const unsigned char *&>(varGfxVertexShaderLoadDef->program)), varbyte, 0);
		Load_Stream(true, varbyte, varGfxVertexShaderLoadDef->programSize);
	}
	Load_CreateMaterialVertexShader(&varMaterialVertexShaderProgram->loadDef, varMaterialVertexShader);
}
// part of 0053B780 Load_MaterialPixelShader  gfx_d3d/r_material_load_db.h:9070 (1401FB400), Load_GfxPixelShaderLoadDef inlined
void Load_MaterialPixelShaderProgram(bool)
{
	if (!Load_Stream(false, varMaterialPixelShaderProgram, sizeof(*varMaterialPixelShaderProgram)))
		return;
	varGfxPixelShaderLoadDef = &varMaterialPixelShaderProgram->loadDef;
	if (Load_Stream(false, varGfxPixelShaderLoadDef, sizeof(*varGfxPixelShaderLoadDef)) && varGfxPixelShaderLoadDef->program)
	{
		Load_Here(const_cast<unsigned char *&>(reinterpret_cast<const unsigned char *&>(varGfxPixelShaderLoadDef->program)), varbyte, 0);
		Load_Stream(true, varbyte, varGfxPixelShaderLoadDef->programSize);
	}
	Load_CreateMaterialPixelShader(&varMaterialPixelShaderProgram->loadDef, varMaterialPixelShader);
}
// name made up, part of 0053B8B0 Load_MaterialPassArray  gfx_d3d/r_material_load_db.h:10389 (1401FB490),
// Load_MaterialVertexShader 0053B700 inlined
void Load_MaterialVertexShaderPtr(bool)
{
	if (!Load_Stream(false, varMaterialVertexShaderPtr, sizeof(*varMaterialVertexShaderPtr)) ||
	    !Load_Reference(*varMaterialVertexShaderPtr, varMaterialVertexShader, 3) ||
	    !Load_Stream(true, varMaterialVertexShader, sizeof(*varMaterialVertexShader)))
		return;
	Load_Name(&varMaterialVertexShader->name);
	varMaterialVertexShaderProgram = reinterpret_cast<MaterialVertexShaderProgram *>(&varMaterialVertexShader->vs);
	Load_MaterialVertexShaderProgram(false);
}
// the same for a pixel shader (1401FB560)
void Load_MaterialPixelShaderPtr(bool)
{
	if (!Load_Stream(false, varMaterialPixelShaderPtr, sizeof(*varMaterialPixelShaderPtr)) ||
	    !Load_Reference(*varMaterialPixelShaderPtr, varMaterialPixelShader, 3) ||
	    !Load_Stream(true, varMaterialPixelShader, sizeof(*varMaterialPixelShader)))
		return;
	Load_Name(&varMaterialPixelShader->name);
	varMaterialPixelShaderProgram = reinterpret_cast<MaterialPixelShaderProgram *>(&varMaterialPixelShader->ps);
	Load_MaterialPixelShaderProgram(false);
}
// name made up, part of 0053B800 Load_MaterialShaderArgumentArray  gfx_d3d/r_material_load_db.h:9812 (1401FB630): the
// value of a constant written in the material
void Load_MaterialArgumentDef(bool)
{
	if ((varMaterialShaderArgument->type == 1 || varMaterialShaderArgument->type == 7) &&
	    Load_Reference(const_cast<float *&>(reinterpret_cast<const float *&>(varMaterialArgumentDef->literalConst)), varfloat, 3))
		Load_Stream(true, varfloat, 4 * sizeof(float));
}
static inline void Load_MaterialShaderArgument(bool)
{
	if (!Load_Stream(false, varMaterialShaderArgument, sizeof(*varMaterialShaderArgument)))
		return;
	varMaterialArgumentDef = &varMaterialShaderArgument->u;
	Load_MaterialArgumentDef(false);
}
// one element of 0053B8B0 Load_MaterialPassArray  gfx_d3d/r_material_load_db.h:10389 (1401FB6B0)
void Load_MaterialPass(bool)
{
	if (!Load_Stream(false, varMaterialPass, sizeof(*varMaterialPass)))
		return;
	varMaterialVertexShaderPtr = &varMaterialPass->vertexShader;
	Load_MaterialVertexShaderPtr(false);
	if (Load_Reference(varMaterialPass->vertexDecl, varMaterialVertexDeclaration, 3))
	{
		Load_Stream(true, varMaterialVertexDeclaration, sizeof(*varMaterialVertexDeclaration));
		Load_BuildVertexDecl(&varMaterialPass->vertexDecl, varMaterialPass);
	}
	varMaterialPixelShaderPtr = &varMaterialPass->pixelShader;
	Load_MaterialPixelShaderPtr(false);
	if (varMaterialPass->args)
	{
		Load_Here(varMaterialPass->args, varMaterialShaderArgument, 3);
		Load_Array(true, varMaterialShaderArgument,
		           varMaterialPass->perPrimArgCount + varMaterialPass->perObjArgCount + varMaterialPass->stableArgCount,
		           Load_MaterialShaderArgument);
	}
}
void Load_MaterialTechnique(bool atStreamStart);
// one element of 0053BB20 Load_MaterialTechniquePtrArray  gfx_d3d/r_material_load_db.h:10736 (1401FB950)
void Load_MaterialTechniquePtr(bool)
{
	if (Load_Stream(false, varMaterialTechniquePtr, sizeof(*varMaterialTechniquePtr)) &&
	    Load_Reference(*varMaterialTechniquePtr, varMaterialTechnique, 3))
		Load_MaterialTechnique(true);
}

// ---- physics

// one element of 00542300 Load_PhysConstraintArray  physics/physconstraints_load_db.h:940 (1401FC5E0)
void Load_PhysConstraint(bool)
{
	if (!Load_Stream(false, varPhysConstraint, sizeof(*varPhysConstraint)))
		return;
	Load_ScriptString(&varPhysConstraint->targetname);
	Load_ScriptString(&varPhysConstraint->target_ent1);
	Load_Name(&varPhysConstraint->target_bone1);
	Load_ScriptString(&varPhysConstraint->target_ent2);
	Load_Name(&varPhysConstraint->target_bone2);
	Load_Material(&varPhysConstraint->material);
}
// 005424D0  physics/physconstraints_load_db.h:981 (1401FC710)
void Load_PhysConstraints(bool)
{
	if (!Load_Stream(true, varPhysConstraints, sizeof(*varPhysConstraints)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varPhysConstraints->name);
	varPhysConstraint = varPhysConstraints->data;
	Load_Array(false, varPhysConstraint, 16, Load_PhysConstraint);
	DB_PopStreamPos();
}
// 0053C1C0  qcommon/cm_brush_related_load_db.h:215 (1401FCA60)
void Load_cbrushside_t(bool atStreamStart)
{
	if (Load_Stream(atStreamStart, varcbrushside_t, sizeof(*varcbrushside_t)) &&
	    Load_Reference(varcbrushside_t->plane, varcplane_t, 3))
		Load_Stream(true, varcplane_t, sizeof(*varcplane_t));
}
// 0053C360  xanim/xmodel_load_db.h:1814 (1401FCAF0)
void Load_BrushWrapper(bool)
{
	if (!Load_Stream(true, varBrushWrapper, sizeof(*varBrushWrapper)))
		return;
	if (varBrushWrapper->sides)
	{
		Load_Here(varBrushWrapper->sides, varcbrushside_t, 3);
		Load_Array(true, varcbrushside_t, varBrushWrapper->numsides, Load_cbrushside_t);
	}
	if (Load_Reference(varBrushWrapper->verts, varshared_vec3_t, 3))
		Load_Stream(true, varshared_vec3_t, varBrushWrapper->numverts * sizeof(vec3_t));
	if (Load_Reference(varBrushWrapper->planes, varcplane_t, 3))
		Load_Stream(true, varcplane_t, varBrushWrapper->numsides * sizeof(cplane_s));
}
// one element of 0053C470 Load_PhysGeomInfoArray  xanim/xmodel_load_db.h:1991 (1401FCC80)
void Load_PhysGeomInfo(bool)
{
	if (Load_Stream(false, varPhysGeomInfo, sizeof(*varPhysGeomInfo)) &&
	    Load_Reference(varPhysGeomInfo->brush, varBrushWrapper, 15))
		Load_BrushWrapper(true);
}
// name made up, part of 0053C510 Load_CollmapArray  xanim/xmodel_load_db.h:2129 (1401FCD10)
void Load_PhysGeomList(bool)
{
	if (!Load_Stream(true, varPhysGeomList, sizeof(*varPhysGeomList)) || !varPhysGeomList->geoms)
		return;
	Load_Here(varPhysGeomList->geoms, varPhysGeomInfo, 15);
	Load_Array(true, varPhysGeomInfo, varPhysGeomList->count, Load_PhysGeomInfo);
}

// one element of 00542B80 Load_XModelPieceArray  xanim/xmodel_load_db.h:2554, inlined
static inline void Load_XModelPiece(bool)
{
	if (Load_Stream(false, varXModelPiece, sizeof(*varXModelPiece)))
		Load_XModel(&varXModelPiece->model);
}
// 00542BF0  xanim/xmodel_load_db.h:2595 (1401FD520)
void Load_XModelPieces(bool)
{
	if (!Load_Stream(true, varXModelPieces, sizeof(*varXModelPieces)))
		return;
	Load_Name(&varXModelPieces->name);
	if (varXModelPieces->pieces)
	{
		Load_Here(varXModelPieces->pieces, varXModelPiece, 3);
		Load_Array(true, varXModelPiece, varXModelPieces->numpieces, Load_XModelPiece);
	}
}
// name made up, part of 00549A40 Load_DynEntityDefArray  DynEntity/dynentity_load_db.h:710 (1401FD610)
void Load_XModelPiecesPtr(bool)
{
	if (Load_Stream(false, varXModelPiecesPtr, sizeof(*varXModelPiecesPtr)) &&
	    Load_Reference(*varXModelPiecesPtr, varXModelPieces, 3))
		Load_XModelPieces(true);
}

// ---- the AI's nodes

// 0053C720  game/pathnode_load_db.h:885 (1401FD840): the part of a node that doesn't change
void Load_pathnode_constant_t(bool)
{
	if (!Load_Stream(false, varpathnode_constant_t, __builtin_offsetof(pathnode_t, pOwner)))
		return;
	Load_ScriptString(&varpathnode_constant_t->targetname);
	Load_ScriptString(&varpathnode_constant_t->script_linkName);
	Load_ScriptString(&varpathnode_constant_t->script_noteworthy);
	Load_ScriptString(&varpathnode_constant_t->target);
	Load_ScriptString(&varpathnode_constant_t->animscript);
	if (varpathnode_constant_t->Links)
	{
		Load_Here(varpathnode_constant_t->Links, varpathlink_t, 3);
		Load_Stream(true, varpathlink_t, varpathnode_constant_t->totalLinkCount * sizeof(pathlink_s));
	}
}
// 0053C8D0  game/pathnode_load_db.h:1138 (1401FD9F0)
void Load_pathnode_tree_nodes_t(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varpathnode_tree_nodes_t, sizeof(*varpathnode_tree_nodes_t)) ||
	    !varpathnode_tree_nodes_t->nodes)
		return;
	Load_Here(varpathnode_tree_nodes_t->nodes, varushort, 1);
	Load_Stream(true, varushort, varpathnode_tree_nodes_t->nodeCount * 2);
}
void Load_pathnode_tree_info_t(bool atStreamStart);
// one element of 00542C60 Load_pathnode_tree_ptrArray  game/pathnode_load_db.h:1237 (1401FDA50), Load_pathnode_tree_t 00542D00 inlined
void Load_pathnode_tree_ptr(bool)
{
	if (!Load_Stream(false, varpathnode_tree_ptr, sizeof(*varpathnode_tree_ptr)) ||
	    !Load_Reference(*varpathnode_tree_ptr, varpathnode_tree_t, 3) ||
	    !Load_Stream(true, varpathnode_tree_t, sizeof(*varpathnode_tree_t)))
		return;
	varpathnode_tree_info_t = &varpathnode_tree_t->u;
	Load_pathnode_tree_info_t(false);
}
// name made up, part of 00542D00 Load_pathnode_tree_t  game/pathnode_load_db.h:1352 (1401FDB00): two more, or a leaf's nodes
void Load_pathnode_tree_info_t(bool)
{
	if (varpathnode_tree_t->axis < 0)
	{
		varpathnode_tree_nodes_t = &varpathnode_tree_info_t->s;
		Load_pathnode_tree_nodes_t(false);
	}
	else
	{
		varpathnode_tree_ptr = varpathnode_tree_info_t->child;
		Load_Array(false, varpathnode_tree_ptr, 2, Load_pathnode_tree_ptr);
	}
}

// ---- effects

// 00557280  database/db_registry.cpp:1663 (inlined)
static inline void Load_FxEffectDefFromName(const char **name)
{
	if (*name)
		*name = static_cast<const char *>(DB_FindXAssetHeader(ASSET_TYPE_FX, *name, true, -1).data);
}
static inline void Load_EffectRef(FxEffectDefRef *effect)  // name made up
{
	varFxEffectDefRef = effect;
	Load_Name(&varFxEffectDefRef->name);
	Load_FxEffectDefFromName(&varFxEffectDefRef->name);
}
// one element of 00543170 Load_FxElemMarkVisualsArray  EffectsCore/fx_effect_load_db.h:3372 (1401FE4B0)
void Load_FxElemMarkVisuals(bool)
{
	if (!Load_Stream(false, varFxElemMarkVisuals, sizeof(*varFxElemMarkVisuals)))
		return;
	varMaterialHandle = varFxElemMarkVisuals->materials;
	Load_Array(false, varMaterialHandle, 2, Load_MaterialHandle);
}
// 005431E0  EffectsCore/fx_effect_load_db.h:3413 (1401FE530): what the element's type says it shows
void Load_FxElemVisuals(bool)
{
	switch (varFxElemDef->elemType)
	{
	case FX_ELEM_TYPE_MODEL:
		Load_XModel(&varFxElemVisuals->model);
		break;
	case FX_ELEM_TYPE_RUNNER:
		Load_EffectRef(reinterpret_cast<FxEffectDefRef *>(&varFxElemVisuals->effectDef));
		break;
	case FX_ELEM_TYPE_SOUND:
		Load_Name(&varFxElemVisuals->soundName);
		break;
	case FX_ELEM_TYPE_SPOT_LIGHT:
		varGfxLightDefPtr = &varFxElemVisuals->lightDef;
		Load_GfxLightDefPtr(false);
		break;
	case FX_ELEM_TYPE_OMNI_LIGHT:
		break;
	default:
		Load_Material(&varFxElemVisuals->material);
	}
}
// 00543360  EffectsCore/fx_effect_load_db.h:4234 (1401FE610): one, or an array when there are more to choose from
void Load_FxElemDefVisuals(bool)
{
	if (varFxElemDef->elemType == FX_ELEM_TYPE_DECAL)
	{
		if (varFxElemDefVisuals->markArray)
		{
			Load_Here(varFxElemDefVisuals->markArray, varFxElemMarkVisuals, 3);
			Load_Array(true, varFxElemMarkVisuals, varFxElemDef->visualCount, Load_FxElemMarkVisuals);
		}
	}
	else if (varFxElemDef->visualCount < 2)
	{
		varFxElemVisuals = &varFxElemDefVisuals->instance;
		Load_FxElemVisuals(false);
	}
	else if (varFxElemDefVisuals->array)
	{
		Load_Here(varFxElemDefVisuals->array, varFxElemVisuals, 3);
		Load_Array(true, varFxElemVisuals, varFxElemDef->visualCount, Load_FxElemVisuals);
	}
}
// 0053CA70  EffectsCore/fx_effect_load_db.h:4390 (1401FE760)
void Load_FxTrailDef(bool)
{
	if (!Load_Stream(true, varFxTrailDef, sizeof(*varFxTrailDef)))
		return;
	if (varFxTrailDef->verts)
	{
		Load_Here(varFxTrailDef->verts, varFxTrailVertex, 3);
		Load_Stream(true, varFxTrailVertex, varFxTrailDef->vertCount * sizeof(FxTrailVertex));
	}
	if (varFxTrailDef->inds)
	{
		Load_Here(varFxTrailDef->inds, varushort, 1);
		Load_Stream(true, varushort, varFxTrailDef->indCount * 2);
	}
}
// 0053CB10  EffectsCore/fx_effect_load_db.h:4625 (1401FE810): what the element's type says it has beside
void Load_FxElemExtendedDefPtr(bool)
{
	if (varFxElemDef->elemType == FX_ELEM_TYPE_TRAIL)
	{
		if (varFxElemExtendedDefPtr->trailDef)
		{
			Load_Here(varFxElemExtendedDefPtr->trailDef, varFxTrailDef, 3);
			Load_FxTrailDef(true);
		}
	}
	else if (varFxElemDef->elemType == FX_ELEM_TYPE_SPOT_LIGHT)
	{
		if (varFxElemExtendedDefPtr->spotLightDef)
		{
			Load_Here(varFxElemExtendedDefPtr->spotLightDef, varFxSpotLightDef, 3);
			Load_Stream(true, varFxSpotLightDef, sizeof(*varFxSpotLightDef));
		}
	}
	else if (varFxElemExtendedDefPtr->unknownDef)
	{
		Load_Here(varFxElemExtendedDefPtr->unknownDef, varvoid, 0);
		Load_Stream(true, varvoid, 1);
	}
}
// one element of 00543410 Load_FxElemDefArray  EffectsCore/fx_effect_load_db.h:5026 (1401FE8D0)
void Load_FxElemDef(bool)
{
	if (!Load_Stream(false, varFxElemDef, sizeof(*varFxElemDef)))
		return;
	if (varFxElemDef->velSamples)
	{
		Load_Here(varFxElemDef->velSamples, varFxElemVelStateSample, 3);
		Load_Stream(true, varFxElemVelStateSample, (varFxElemDef->velIntervalCount + 1) * sizeof(FxElemVelStateSample));
	}
	if (varFxElemDef->visSamples)
	{
		Load_Here(varFxElemDef->visSamples, varFxElemVisStateSample, 3);
		Load_Stream(true, varFxElemVisStateSample, (varFxElemDef->visStateIntervalCount + 1) * sizeof(FxElemVisStateSample));
	}
	varFxElemDefVisuals = &varFxElemDef->visuals;
	Load_FxElemDefVisuals(false);
	Load_EffectRef(&varFxElemDef->effectOnImpact);
	Load_EffectRef(&varFxElemDef->effectOnDeath);
	Load_EffectRef(&varFxElemDef->effectEmitted);
	Load_EffectRef(&varFxElemDef->effectAttached);
	varFxElemExtendedDefPtr = &varFxElemDef->extended;
	Load_FxElemExtendedDefPtr(false);
	varFxElemSpawnSound = &varFxElemDef->spawnSound;
	if (Load_Stream(false, varFxElemSpawnSound, sizeof(*varFxElemSpawnSound)))
		Load_Name(&varFxElemSpawnSound->spawnSound);
}
// 00543740  EffectsCore/fx_effect_load_db.h:5067 (1401FEB20)
void Load_FxEffectDef(bool)
{
	if (!Load_Stream(true, varFxEffectDef, sizeof(*varFxEffectDef)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varFxEffectDef->name);
	if (varFxEffectDef->elemDefs)
	{
		Load_Here(varFxEffectDef->elemDefs, varFxElemDef, 3);
		Load_Array(true, varFxElemDef,
		           varFxEffectDef->elemDefCountEmission + varFxEffectDef->elemDefCountOneShot + varFxEffectDef->elemDefCountLooping,
		           Load_FxElemDef);
	}
	DB_PopStreamPos();
}

// ---- the clip map

// one element of 00549A40 Load_DynEntityDefArray  DynEntity/dynentity_load_db.h:710 (1401FEE90)
void Load_DynEntityDef(bool)
{
	if (!Load_Stream(false, varDynEntityDef, sizeof(*varDynEntityDef)))
		return;
	Load_XModel(&varDynEntityDef->xModel);
	Load_XModel(&varDynEntityDef->destroyedxModel);
	Load_Effect(&varDynEntityDef->destroyFx);
	varXModelPiecesPtr = &varDynEntityDef->destroyPieces;
	Load_XModelPiecesPtr(false);
	varPhysPresetPtr = &varDynEntityDef->physPreset;
	Load_PhysPresetPtr(false);
	Load_ScriptString(&varDynEntityDef->targetname);
	Load_ScriptString(&varDynEntityDef->target);
}
// one element of 0053CDC0 Load_cNode_tArray  qcommon/cm_local_load_db.h:3425 (1401FF140)
void Load_cNode_t(bool)
{
	if (Load_Stream(false, varcNode_t, sizeof(*varcNode_t)) && Load_Reference(varcNode_t->plane, varcplane_t, 3))
		Load_Stream(true, varcplane_t, sizeof(*varcplane_t));
}
// 00543A50  qcommon/cm_local_load_db.h:3563 (1401FF1D0)
void Load_cLeafBrushNodeLeaf_t(bool)
{
	if (Load_Stream(false, varcLeafBrushNodeLeaf_t, sizeof(*varcLeafBrushNodeLeaf_t)) &&
	    Load_Reference(varcLeafBrushNodeLeaf_t->brushes, varLeafBrush, 1))
		Load_Stream(true, varLeafBrush, varcLeafBrushNode_t->leafBrushCount * 2);
}
void Load_cbrush_t(bool atStreamStart);
static inline void Load_ClipMaterial(bool)  // names made up: one element each, inlined below
{
	if (Load_Stream(false, varClipMaterial, sizeof(*varClipMaterial)))
		Load_Name(&varClipMaterial->name);
}
static inline void Load_cLeafBrushNode(bool)
{
	if (!Load_Stream(false, varcLeafBrushNode_t, sizeof(*varcLeafBrushNode_t)))
		return;
	varcLeafBrushNodeData_t = &varcLeafBrushNode_t->data;
	if (varcLeafBrushNode_t->leafBrushCount > 0)
	{
		varcLeafBrushNodeLeaf_t = &varcLeafBrushNodeData_t->leaf;
		Load_cLeafBrushNodeLeaf_t(false);
	}
}
static inline void Load_cbrush(bool)
{
	if (!Load_Stream(false, varcbrush_array_t, sizeof(*varcbrush_array_t)))
		return;
	varcbrush_t = varcbrush_array_t;
	Load_cbrush_t(false);
}
// 00543BB0  qcommon/cm_local_load_db.h:4356 (1401FF270)
void Load_ClipInfo(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varClipInfo, sizeof(*varClipInfo)))
		return;
	if (Load_Reference(varClipInfo->planes, varcplane_t, 3))
		Load_Stream(true, varcplane_t, varClipInfo->planeCount * sizeof(cplane_s));
	if (Load_Reference(varClipInfo->materials, varClipMaterial, 3))
		Load_Array(true, varClipMaterial, varClipInfo->numMaterials, Load_ClipMaterial);
	if (Load_Reference(varClipInfo->brushsides, varcbrushside_t, 3))
		Load_Array(true, varcbrushside_t, varClipInfo->numBrushSides, Load_cbrushside_t);
	if (Load_Reference(varClipInfo->leafbrushNodes, varcLeafBrushNode_t, 3))
		Load_Array(true, varcLeafBrushNode_t, varClipInfo->leafbrushNodesCount, Load_cLeafBrushNode);
	if (Load_Reference(varClipInfo->leafbrushes, varLeafBrush, 1))
		Load_Stream(true, varLeafBrush, varClipInfo->numLeafBrushes * 2);
	if (varClipInfo->brushVerts)
	{
		Load_Here(varClipInfo->brushVerts, varshared_vec3_t, 3);
		Load_Stream(true, varshared_vec3_t, varClipInfo->numBrushVerts * sizeof(vec3_t));
	}
	if (varClipInfo->uinds)
	{
		Load_Here(varClipInfo->uinds, varUnsignedShort, 1);
		Load_Stream(true, varUnsignedShort, varClipInfo->nuinds * 2);
	}
	if (Load_Reference(varClipInfo->brushes, varcbrush_array_t, 127))
		Load_Array(true, varcbrush_array_t, varClipInfo->numBrushes, Load_cbrush);
	if (Load_Reference(varClipInfo->brushBounds, varBoundsArray, 127))
		Load_Stream(true, varBoundsArray, varClipInfo->numBrushes * sizeof(Bounds));
	if (Load_Reference(varClipInfo->brushContents, varint, 3))
		Load_Stream(true, varint, varClipInfo->numBrushes * 4);
}
// one element of 00543F90 Load_cmodel_tArray  qcommon/cm_local_load_db.h:4639 (1401FF7F0): its clip info may be another's
void Load_cmodel_t(bool)
{
	if (!Load_Stream(false, varcmodel_t, sizeof(*varcmodel_t)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_TEMP);
	if (varcmodel_t->info)
	{
		const unsigned int offset = static_cast<unsigned int>(reinterpret_cast<unsigned long long>(varcmodel_t->info));
		if (offset == DB_INLINE || offset == DB_INSERT)
		{
			Load_Here(varcmodel_t->info, varClipInfo, 3);
			const void **slot = nullptr;
			if (offset == DB_INSERT)
				slot = DB_InsertPointer();
			Load_ClipInfo(true);
			if (slot)
				*slot = varcmodel_t->info;
		}
		else
			DB_ConvertOffsetToAlias(&varcmodel_t->info);
	}
	DB_PopStreamPos();
}
// one element of 00544090 Load_cmodel2_tArray  qcommon/cm_local_load_db.h:4730 (1401FF900)
void Load_cmodel2_t(bool)
{
	if (Load_Stream(false, varcmodel2_t, sizeof(*varcmodel2_t)) && Load_Reference(varcmodel2_t->info, varClipInfo, 3))
		Load_ClipInfo(true);
}
// 0053CF20  qcommon/cm_local_load_db.h:5064 (1401FF990)
void Load_MapTriggers(bool)
{
	if (!Load_Stream(false, varMapTriggers, sizeof(*varMapTriggers)))
		return;
	if (Load_Reference(varMapTriggers->models, varTriggerModel, 3))
		Load_Stream(true, varTriggerModel, varMapTriggers->count * sizeof(TriggerModel));
	if (Load_Reference(varMapTriggers->hulls, varTriggerHull, 3))
		Load_Stream(true, varTriggerHull, varMapTriggers->hullCount * sizeof(TriggerHull));
	if (Load_Reference(varMapTriggers->slabs, varTriggerSlab, 3))
		Load_Stream(true, varTriggerSlab, varMapTriggers->slabCount * sizeof(TriggerSlab));
}
// 00544130  qcommon/cm_local_load_db.h:5463 (1401FFD10)
void Load_AddonMapEnts(bool)
{
	if (!Load_Stream(true, varAddonMapEnts, sizeof(*varAddonMapEnts)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varAddonMapEnts->name);
	if (varAddonMapEnts->entityString)
	{
		Load_Here(varAddonMapEnts->entityString, varchar, 0);
		Load_Stream(true, varchar, varAddonMapEnts->numEntityChars);
	}
	varMapTriggers = &varAddonMapEnts->trigger;
	Load_MapTriggers(false);
	if (Load_Reference(varAddonMapEnts->info, varClipInfo, 3))
		Load_ClipInfo(true);
	if (varAddonMapEnts->cmodels)
	{
		Load_Here(varAddonMapEnts->cmodels, varcmodel2_t, 3);
		Load_Array(true, varcmodel2_t, varAddonMapEnts->numSubModels, Load_cmodel2_t);
	}
	if (varAddonMapEnts->models)
	{
		Load_Here(varAddonMapEnts->models, varGfxBrushModel, 15);
		Load_Stream(true, varGfxBrushModel, varAddonMapEnts->numSubModels * sizeof(GfxBrushModel));
	}
	DB_PopStreamPos();
}
// 0053D180  qcommon/cm_local_load_db.h:5784 (140200030): with room for one side and one vertex
void Load_cbrush_t(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varcbrush_t, sizeof(*varcbrush_t)))
		return;
	if (Load_Reference(varcbrush_t->sides, varcbrushside_t, 3))
		Load_cbrushside_t(true);
	if (Load_Reference(varcbrush_t->verts, varshared_vec3_t, 3))
		Load_Stream(true, varshared_vec3_t, sizeof(*varshared_vec3_t));
}

// ---- barriers, destructibles and weapons

// one element of 0054A500 Load_ZBarrierBoardArray  qcommon/zbarrier_load_db.h:803 (1402010E0)
void Load_ZBarrierBoard(bool)
{
	if (!Load_Stream(false, varZBarrierBoard, sizeof(*varZBarrierBoard)))
		return;
	Load_XModel(&varZBarrierBoard->pBoardModel);
	Load_XModel(&varZBarrierBoard->pAlternateBoardModel);
	Load_XModel(&varZBarrierBoard->pUpgradedBoardModel);
	Load_Name(&varZBarrierBoard->pTearAnim);
	Load_Name(&varZBarrierBoard->pBoardAnim);
	Load_Effect(&varZBarrierBoard->repairEffect1);
	Load_Effect(&varZBarrierBoard->repairEffect2);
	Load_ScriptString(&varZBarrierBoard->zombieBoardTearStateName);
	Load_ScriptString(&varZBarrierBoard->zombieBoardTearSubStateName);
}
// 0054A6E0  qcommon/zbarrier_load_db.h:844 (140201220)
void Load_ZBarrierDef(bool)
{
	if (!Load_Stream(true, varZBarrierDef, sizeof(*varZBarrierDef)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varZBarrierDef->name);
	Load_ScriptString(&varZBarrierDef->zombieTauntAnimState);
	Load_ScriptString(&varZBarrierDef->zombieReachThroughAnimState);
	varZBarrierBoard = varZBarrierDef->boards;
	Load_Array(false, varZBarrierBoard, 6, Load_ZBarrierBoard);
	DB_PopStreamPos();
}
// one element of 0054A850 Load_FxImpactEntryArray  cgame/cg_effects_load_db.h:190 (1402035C0)
void Load_FxImpactEntry(bool)
{
	if (!Load_Stream(false, varFxImpactEntry, sizeof(*varFxImpactEntry)))
		return;
	varFxEffectDefHandle = varFxImpactEntry->nonflesh;
	Load_Array(false, varFxEffectDefHandle, 32, Load_FxEffectDefHandle);
	varFxEffectDefHandle = varFxImpactEntry->flesh;
	Load_Array(false, varFxEffectDefHandle, 4, Load_FxEffectDefHandle);
}
// one element of 0054AB20 Load_DestructibleStageArray  physics/destructibledef_load_db.h:702 (140203E00)
void Load_DestructibleStage(bool)
{
	if (!Load_Stream(false, varDestructibleStage, sizeof(*varDestructibleStage)))
		return;
	Load_ScriptString(&varDestructibleStage->showBone);
	Load_Effect(&varDestructibleStage->breakEffect);
	Load_Name(&varDestructibleStage->breakSound);
	Load_Name(&varDestructibleStage->breakNotify);
	Load_Name(&varDestructibleStage->loopSound);
	varXModelPtr = varDestructibleStage->spawnModel;
	Load_Array(false, varXModelPtr, 3, Load_XModelPtr);
	varPhysPresetPtr = &varDestructibleStage->physPreset;
	Load_PhysPresetPtr(false);
}
// one element of 0054AD10 Load_DestructiblePieceArray  physics/destructibledef_load_db.h:834 (140203F30)
void Load_DestructiblePiece(bool)
{
	if (!Load_Stream(false, varDestructiblePiece, sizeof(*varDestructiblePiece)))
		return;
	varDestructibleStage = varDestructiblePiece->stages;
	Load_Array(false, varDestructibleStage, 5, Load_DestructibleStage);
	varPhysConstraintsPtr = &varDestructiblePiece->physConstraints;
	Load_PhysConstraintsPtr(false);
	Load_Name(&varDestructiblePiece->damageSound);
	Load_Effect(&varDestructiblePiece->burnEffect);
	Load_Name(&varDestructiblePiece->burnSound);
	Load_ScriptString(&varDestructiblePiece->enableLabel);
}
// one element of 00545B90 Load_WeaponCamoMaterialArray  bgame/bg_common_load_db.h:1156 (140204930)
void Load_WeaponCamoMaterial(bool)
{
	if (!Load_Stream(false, varWeaponCamoMaterial, sizeof(*varWeaponCamoMaterial)))
		return;
	if (varWeaponCamoMaterial->baseMaterials)
	{
		Load_Here(varWeaponCamoMaterial->baseMaterials, varMaterialHandle, 3);
		Load_Array(true, varMaterialHandle, varWeaponCamoMaterial->numBaseMaterials, Load_MaterialHandle);
	}
	if (varWeaponCamoMaterial->camoMaterials)
	{
		Load_Here(varWeaponCamoMaterial->camoMaterials, varMaterialHandle, 3);
		Load_Array(true, varMaterialHandle, varWeaponCamoMaterial->numBaseMaterials, Load_MaterialHandle);
	}
}
// one element of 00545C60 Load_WeaponCamoMaterialSetArray  bgame/bg_common_load_db.h:1225 (140204A50)
void Load_WeaponCamoMaterialSet(bool)
{
	if (!Load_Stream(false, varWeaponCamoMaterialSet, sizeof(*varWeaponCamoMaterialSet)) ||
	    !varWeaponCamoMaterialSet->materials)
		return;
	Load_Here(varWeaponCamoMaterialSet->materials, varWeaponCamoMaterial, 3);
	Load_Array(true, varWeaponCamoMaterial, varWeaponCamoMaterialSet->numMaterials, Load_WeaponCamoMaterial);
}
static inline void Load_VehicleEngineSound(bool)  // name made up: one element
{
	if (Load_Stream(false, varVehicleEngineSound, sizeof(*varVehicleEngineSound)))
		Load_Name(&varVehicleEngineSound->name);
}
// 0053EE30  bgame/bg_vehicleinfo_load_db.h:5015 (1402096C0): both callers have five
void Load_VehicleEngineSoundArray(bool, int)
{
	Load_Array(false, varVehicleEngineSound, 5, Load_VehicleEngineSound);
}

// ---- ddl/

static inline void Load_ddlMemberDef(bool)  // name made up: one element
{
	if (Load_Stream(false, varddlMemberDef_t, sizeof(*varddlMemberDef_t)))
		Load_Name(&varddlMemberDef_t->name);
}
// one element of 0053FE20 Load_ddlStructDef_tArray  ddl/ddl_load_db.h:913 (14020BBA0)
void Load_ddlStructDef_t(bool)
{
	if (!Load_Stream(false, varddlStructDef_t, sizeof(*varddlStructDef_t)))
		return;
	Load_Name(&varddlStructDef_t->name);
	if (varddlStructDef_t->members)
	{
		Load_Here(varddlStructDef_t->members, varddlMemberDef_t, 3);
		Load_Array(true, varddlMemberDef_t, varddlStructDef_t->memberCount, Load_ddlMemberDef);
	}
	if (varddlStructDef_t->hashTable)
	{
		Load_Here(varddlStructDef_t->hashTable, varddlHash_t, 3);
		Load_Stream(true, varddlHash_t, varddlStructDef_t->memberCount * sizeof(ddlHash_t));
	}
}
// one element of 0053FF60 Load_ddlEnumDef_tArray  ddl/ddl_load_db.h:994 (14020BCD0)
void Load_ddlEnumDef_t(bool)
{
	if (!Load_Stream(false, varddlEnumDef_t, sizeof(*varddlEnumDef_t)))
		return;
	Load_Name(&varddlEnumDef_t->name);
	if (varddlEnumDef_t->members)
	{
		Load_Here(varddlEnumDef_t->members, varXString, 3);
		Load_Array(true, varXString, varddlEnumDef_t->memberCount, Load_XString);
	}
	if (varddlEnumDef_t->hashTable)
	{
		Load_Here(varddlEnumDef_t->hashTable, varddlHash_t, 3);
		Load_Stream(true, varddlHash_t, varddlEnumDef_t->memberCount * sizeof(ddlHash_t));
	}
}
// 00547720  ddl/ddl_load_db.h:1035 (14020BDD0)
void Load_ddlDef_t(bool atStreamStart)
{
	while (Load_Stream(atStreamStart, varddlDef_t, sizeof(*varddlDef_t)))
	{
		if (varddlDef_t->structList)
		{
			Load_Here(varddlDef_t->structList, varddlStructDef_t, 3);
			Load_Array(true, varddlStructDef_t, varddlDef_t->structCount, Load_ddlStructDef_t);
		}
		if (varddlDef_t->enumList)
		{
			Load_Here(varddlDef_t->enumList, varddlEnumDef_t, 3);
			Load_Array(true, varddlEnumDef_t, varddlDef_t->enumCount, Load_ddlEnumDef_t);
		}
		if (!varddlDef_t->next)
			return;
		Load_Here(varddlDef_t->next, varddlDefNext, 3);
		if (!Load_Stream(true, varddlDefNext, sizeof(*varddlDefNext)))
			return;
		varddlDef_t = varddlDefNext;
		atStreamStart = false;
	}
}

// ---- fonts and glass

// 00548E60  gfx_d3d/r_font_load_db.h:382 (14020EF00)
void Load_Font(bool)
{
	if (!Load_Stream(true, varFont, sizeof(*varFont)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varFont->fontName);
	Load_Material(&varFont->material);
	Load_Material(&varFont->glowMaterial);
	if (Load_Reference(varFont->glyphs, varGlyph, 3))
		Load_Stream(true, varGlyph, varFont->glyphCount * sizeof(Glyph));
	if (Load_Reference(varFont->kerningPairs, varKerningPairs, 3))
		Load_Stream(true, varKerningPairs, varFont->kerningPairsCount * sizeof(KerningPairs));
	DB_PopStreamPos();
}
// one element of 00549030 Load_FontIconEntryArray  gfx_d3d/r_fonticon_load_db.h:562, inlined
static inline void Load_FontIconEntry(bool)
{
	if (!Load_Stream(false, varFontIconEntry, sizeof(*varFontIconEntry)))
		return;
	varFontIconName = &varFontIconEntry->fontIconName;
	if (Load_Stream(false, varFontIconName, sizeof(*varFontIconName)))
		Load_Name(&varFontIconName->string);
	Load_Material(&varFontIconEntry->fontIconMaterialHandle);
}
// 005490D0  gfx_d3d/r_fonticon_load_db.h:679 (14020F270)
void Load_FontIcon(bool)
{
	if (!Load_Stream(true, varFontIcon, sizeof(*varFontIcon)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varFontIcon->name);
	if (Load_Reference(varFontIcon->fontIconEntry, varFontIconEntry, 3))
		Load_Array(true, varFontIconEntry, varFontIcon->numEntries, Load_FontIconEntry);
	if (Load_Reference(varFontIcon->fontIconAlias, varFontIconAlias, 3))
		Load_Stream(true, varFontIconAlias, varFontIcon->numAliasEntries * sizeof(FontIconAlias));
	DB_PopStreamPos();
}
// 0054D2A0  glass/glass_load_db.h:765 (14020F650)
void Load_GlassDef(bool)
{
	if (!Load_Stream(true, varGlassDef, sizeof(*varGlassDef)))
		return;
	Load_Name(&varGlassDef->name);
	Load_Material(&varGlassDef->pristineMaterial);
	Load_Material(&varGlassDef->crackedMaterial);
	Load_Material(&varGlassDef->shardMaterial);
	Load_Name(&varGlassDef->crackSound);
	Load_Name(&varGlassDef->shatterShound);
	Load_Name(&varGlassDef->autoShatterShound);
	Load_Effect(&varGlassDef->crackEffect);
	Load_Effect(&varGlassDef->shatterEffect);
}
extern vec2_t *varvec2_t;
// one element of 0054D390 Load_GlassArray  glass/glass_load_db.h:1009 (14020F750)
void Load_Glass(bool)
{
	if (!Load_Stream(false, varGlass, sizeof(*varGlass)))
		return;
	if (Load_Reference(varGlass->glassDef, varGlassDef, 3))
		Load_GlassDef(true);
	if (varGlass->outline)
	{
		Load_Here(varGlass->outline, varvec2_t, 3);
		Load_Stream(true, varvec2_t, varGlass->numOutlineVerts * sizeof(vec2_t));
	}
}

// ---- whole assets of the parts above

// 00539820  database/db_primtypes_load.h:5706 (1401F8DE0)
void Load_ScriptStringArray(bool atStreamStart, int count)
{
	if (!Load_Stream(atStreamStart, varScriptString, count * sizeof(*varScriptString)))
		return;
	unsigned short *string = varScriptString;
	for (int i = 0; i < count; ++i)
		Load_ScriptString(string++);
}
// one element of 0053A430 Load_XAnimNotifyInfoArray  xanim/xanim_load_db.h:2653, inlined
static inline void Load_XAnimNotifyInfo(bool)
{
	if (Load_Stream(false, varXAnimNotifyInfo, sizeof(*varXAnimNotifyInfo)))
		Load_ScriptString(&varXAnimNotifyInfo->name);
}
// 00541820  xanim/xanim_load_db.h:2694 (1401F9840)
void Load_XAnimParts(bool)
{
	if (!Load_Stream(true, varXAnimParts, sizeof(*varXAnimParts)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varXAnimParts->name);
	if (varXAnimParts->names)
	{
		Load_Here(varXAnimParts->names, varScriptString, 1);
		Load_ScriptStringArray(true, varXAnimParts->boneCount[9]);
	}
	if (varXAnimParts->notify)
	{
		Load_Here(varXAnimParts->notify, varXAnimNotifyInfo, 3);
		Load_Array(true, varXAnimNotifyInfo, varXAnimParts->notifyCount, Load_XAnimNotifyInfo);
	}
	if (varXAnimParts->deltaPart)
	{
		Load_Here(varXAnimParts->deltaPart, varXAnimDeltaPart, 3);
		Load_XAnimDeltaPart(true);
	}
	Load_Raw(varXAnimParts->dataByte, varbyte, 0, varXAnimParts->dataByteCount);
	Load_Raw(varXAnimParts->dataShort, varshort, 1, varXAnimParts->dataShortCount * 2);
	Load_Raw(varXAnimParts->dataInt, varint, 3, varXAnimParts->dataIntCount * 4);
	Load_Raw(varXAnimParts->randomDataShort, varshort, 1, varXAnimParts->randomDataShortCount * 2);
	Load_Raw(varXAnimParts->randomDataByte, varbyte, 0, varXAnimParts->randomDataByteCount);
	Load_Raw(varXAnimParts->randomDataInt, varint, 3, varXAnimParts->randomDataIntCount * 4);
	varXAnimIndices = &varXAnimParts->indices;
	Load_XAnimIndices(false);
	DB_PopStreamPos();
}
// 00541760  xanim/xanim_load_db.h:2064 (1401F9510)
void Load_XAnimDeltaPart(bool)
{
	if (!Load_Stream(true, varXAnimDeltaPart, sizeof(*varXAnimDeltaPart)))
		return;
	if (varXAnimDeltaPart->trans)
	{
		Load_Here(varXAnimDeltaPart->trans, varXAnimPartTrans, 3);
		Load_XAnimPartTrans(true);
	}
	if (varXAnimDeltaPart->quat2)
	{
		Load_Here(varXAnimDeltaPart->quat2, varXAnimDeltaPartQuat2, 3);
		Load_XAnimDeltaPartQuat2(true);
	}
	if (varXAnimDeltaPart->quat)
	{
		Load_Here(varXAnimDeltaPart->quat, varXAnimDeltaPartQuat, 3);
		Load_XAnimDeltaPartQuat(true);
	}
}
// 00539A90  xanim/xanim_load_db.h:1440 (1401F9070)
void Load_XAnimIndices(bool)
{
	if (varXAnimParts->numframes < 0x100)
		Load_Raw(varXAnimIndices->_1, varbyte, 0, varXAnimParts->indexCount);
	else
		Load_Raw(varXAnimIndices->_2, varushort, 1, varXAnimParts->indexCount * 2);
}

// one element of 0053A550 Load_SndDuckArray  sound/snd_load_db.h:3787 (1401F9D70)
void Load_SndDuck(bool)
{
	if (!Load_Stream(false, varSndDuck, sizeof(*varSndDuck)))
		return;
	Load_Raw(varSndDuck->attenuation, varSndFloatAlign16, 15, 32 * sizeof(float));
	Load_Raw(varSndDuck->filter, varSndFloatAlign16, 15, 32 * sizeof(float));
}
static inline void Load_SndRuntimeAssetBank(SndRuntimeAssetBank *bank)  // name made up
{
	varSndRuntimeAssetBank = bank;
	if (!Load_Stream(false, varSndRuntimeAssetBank, sizeof(*varSndRuntimeAssetBank)))
		return;
	Load_Name(&varSndRuntimeAssetBank->zone);
	Load_Name(&varSndRuntimeAssetBank->language);
}
// 0053A620  sound/snd_load_db.h:4206 (1401F9E10)
void Load_SndDriverGlobals(bool)
{
	if (!Load_Stream(true, varSndDriverGlobals, sizeof(*varSndDriverGlobals)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varSndDriverGlobals->name);
	Load_Raw(varSndDriverGlobals->groups, varSndVolumeGroup, 3, varSndDriverGlobals->groupCount * sizeof(SndVolumeGroup));
	Load_Raw(varSndDriverGlobals->curves, varSndCurve, 3, varSndDriverGlobals->curveCount * sizeof(SndCurve));
	Load_Raw(varSndDriverGlobals->pans, varSndPan, 3, varSndDriverGlobals->panCount * sizeof(SndPan));
	Load_Raw(varSndDriverGlobals->duckGroups, varSndDuckGroup, 3, varSndDriverGlobals->duckGroupCount * sizeof(SndDuckGroup));
	Load_Raw(varSndDriverGlobals->contexts, varSndContext, 3, varSndDriverGlobals->contextCount * sizeof(SndContext));
	Load_Raw(varSndDriverGlobals->masters, varSndMaster, 3, varSndDriverGlobals->masterCount * sizeof(SndMaster));
	Load_Raw(varSndDriverGlobals->voiceDucks, varSndSidechainDuck, 3,
	         varSndDriverGlobals->voiceDuckCount * sizeof(SndSidechainDuck));
	Load_Raw(varSndDriverGlobals->futzes, varSndFutz, 3, varSndDriverGlobals->futzCount * sizeof(SndFutz));
	DB_PopStreamPos();
}
// 0053AD10  sound/snd_bank_load_db.h:449 (1401FA450)
void Load_SndBank(bool)
{
	if (!Load_Stream(true, varSndBank, sizeof(*varSndBank)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Name(&varSndBank->name);
	if (varSndBank->alias)
	{
		Load_Here(varSndBank->alias, varSndAliasList, 3);
		Load_Array(true, varSndAliasList, varSndBank->aliasCount, Load_SndAliasList);
	}
	Load_Raw(varSndBank->aliasIndex, varSndIndexEntry, 3, varSndBank->aliasCount * sizeof(SndIndexEntry));
	Load_Raw(varSndBank->radverbs, varSndRadverb, 3, varSndBank->radverbCount * sizeof(SndRadverb));
	if (varSndBank->ducks)
	{
		Load_Here(varSndBank->ducks, varSndDuck, 3);
		Load_Array(true, varSndDuck, varSndBank->duckCount, Load_SndDuck);
	}
	Load_SndRuntimeAssetBank(&varSndBank->streamAssetBank);
	Load_SndRuntimeAssetBank(&varSndBank->loadAssetBank);
	varSndLoadedAssets = &varSndBank->loadedAssets;
	Load_SndLoadedAssets(false);
	Load_Raw(varSndBank->scriptIdLookups, varSndDialogScriptIdLookup, 3,
	         varSndBank->scriptIdLookupCount * sizeof(SndDialogScriptIdLookup));
	DB_PopStreamPos();
}

static inline void Load_MaterialTextureDef(bool)  // names made up: one element each
{
	if (!Load_Stream(false, varMaterialTextureDef, sizeof(*varMaterialTextureDef)))
		return;
	varGfxImagePtr = &varMaterialTextureDef->image;
	Load_GfxImagePtr(false);
}
static inline void Load_GfxStateBitsTable(bool)
{
	if (!Load_Stream(false, varGfxStateBitsTable, sizeof(*varGfxStateBitsTable)))
		return;
	varGfxStateBits = varGfxStateBitsTable;
	if (!Load_Stream(false, varGfxStateBits, sizeof(*varGfxStateBits)))
		return;
	varuint = varGfxStateBits->loadBits;
	Load_Stream(false, varuint, sizeof(varGfxStateBits->loadBits));
	Load_CreateStateBits();
}
// 00541D80  gfx_d3d/r_material_load_db.h:11058 (1401FBBF0)
void Load_Material(bool)
{
	if (!Load_Stream(true, varMaterial, sizeof(*varMaterial)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	varMaterialInfo = reinterpret_cast<MaterialInfo *>(varMaterial);
	if (Load_Stream(false, varMaterialInfo, sizeof(*varMaterialInfo)))
		Load_Name(&varMaterialInfo->name);
	varMaterialTechniqueSetPtr = &varMaterial->techniqueSet;
	Load_MaterialTechniqueSetPtr(false);
	if (Load_Reference(varMaterial->textureTable, varMaterialTextureDef, 3))
		Load_Array(true, varMaterialTextureDef, varMaterial->textureCount, Load_MaterialTextureDef);
	if (Load_Reference(varMaterial->constantTable, varMaterialConstantDef, 15))
		Load_Stream(true, varMaterialConstantDef, varMaterial->constantCount * sizeof(MaterialConstantDef));
	if (Load_Reference(varMaterial->stateBitsTable, varGfxStateBitsTable, 7))
		Load_Array(true, varGfxStateBitsTable, varMaterial->stateBitsCount, Load_GfxStateBitsTable);
	Material **handle = varMaterialHandle;
	varMaterialHandle = &varMaterial->thermalMaterial;
	Load_MaterialHandle(false);
	varMaterialHandle = handle;
	DB_PopStreamPos();
}

static inline void Load_pathnode(bool)  // names made up: one element each
{
	if (!Load_Stream(false, varpathnode_t, sizeof(*varpathnode_t)))
		return;
	varpathnode_constant_t = varpathnode_t;
	Load_pathnode_constant_t(false);
}
static inline void Load_pathnode_tree(bool)
{
	if (!Load_Stream(false, varpathnode_tree_t, sizeof(*varpathnode_tree_t)))
		return;
	varpathnode_tree_info_t = &varpathnode_tree_t->u;
	Load_pathnode_tree_info_t(false);
}
// 00542DF0  game/g_bsp_load_db.h:344 (1401FDCB0): there is room for 128 nodes more than the map has
void Load_PathData(bool)
{
	if (!Load_Stream(false, varPathData, sizeof(*varPathData)))
		return;
	if (varPathData->nodes)
	{
		Load_Here(varPathData->nodes, varpathnode_t, 3);
		Load_Array(true, varpathnode_t, varPathData->nodeCount + 128, Load_pathnode);
	}
	Load_Runtime(varPathData->basenodes, varpathbasenode_t, 15, (varPathData->nodeCount + 128) * sizeof(pathbasenode_t));
	Load_Raw(varPathData->pathVis, varbyte, 0, varPathData->visBytes);
	Load_Raw(varPathData->smoothCache, varbyte, 0, varPathData->smoothBytes);
	if (varPathData->nodeTree)
	{
		Load_Here(varPathData->nodeTree, varpathnode_tree_t, 3);
		Load_Array(true, varpathnode_tree_t, varPathData->nodeTreeCount, Load_pathnode_tree);
	}
}

// 00546150  bgame/bg_weapons_load_db.h:13624 (140205DB0)
void Load_flameTable(bool)
{
	if (!Load_Stream(true, varflameTable, sizeof(*varflameTable)))
		return;
	Load_Name(&varflameTable->name);
	Load_Material(&varflameTable->fire);
	Load_Material(&varflameTable->smoke);
	Load_Material(&varflameTable->heat);
	Load_Material(&varflameTable->drips);
	Load_Material(&varflameTable->streamFuel);
	Load_Material(&varflameTable->streamFuel2);
	Load_Material(&varflameTable->streamFlame);
	Load_Material(&varflameTable->streamFlame2);
	Load_Name(&varflameTable->flameOffLoopSound);
	Load_Name(&varflameTable->flameIgniteSound);
	Load_Name(&varflameTable->flameOnLoopSound);
	Load_Name(&varflameTable->flameCooldownSound);
}

template <typename T, T *&variable>
static inline void Load_EmblemText(bool)  // name made up: one category, icon type or background category
{
	if (!Load_Stream(false, variable, sizeof(*variable)))
		return;
	Load_Name(&variable->name);
	Load_Name(&variable->description);
}
static inline void Load_EmblemIcon(bool)  // names made up: one element each
{
	if (!Load_Stream(false, varEmblemIcon, sizeof(*varEmblemIcon)))
		return;
	varGfxImagePtr = &varEmblemIcon->image;
	Load_GfxImagePtr(false);
	Load_Name(&varEmblemIcon->description);
}
static inline void Load_EmblemBackground(bool)
{
	if (!Load_Stream(false, varEmblemBackground, sizeof(*varEmblemBackground)))
		return;
	Load_Material(&varEmblemBackground->material);
	Load_Name(&varEmblemBackground->description);
}
// 005470A0  bgame/bg_emblems_load_db.h:1313 (140209040)
void Load_EmblemSet(bool)
{
	if (!Load_Stream(true, varEmblemSet, sizeof(*varEmblemSet)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Raw(varEmblemSet->layers, varEmblemLayer, 3, varEmblemSet->layerCount * sizeof(EmblemLayer));
	if (varEmblemSet->categories)
	{
		Load_Here(varEmblemSet->categories, varEmblemCategory, 3);
		Load_Array(true, varEmblemCategory, varEmblemSet->categoryCount, Load_EmblemText<EmblemCategory, varEmblemCategory>);
	}
	if (varEmblemSet->iconTypes)
	{
		Load_Here(varEmblemSet->iconTypes, varEmblemIconType, 3);
		Load_Array(true, varEmblemIconType, varEmblemSet->iconTypeCount, Load_EmblemText<EmblemIconType, varEmblemIconType>);
	}
	if (varEmblemSet->bgCategories)
	{
		Load_Here(varEmblemSet->bgCategories, varEmblemBGCategory, 3);
		// as many as there are icon types, not bgCategoryCount: the server's too
		Load_Array(true, varEmblemBGCategory, varEmblemSet->iconTypeCount, Load_EmblemText<EmblemBGCategory, varEmblemBGCategory>);
	}
	if (varEmblemSet->icons)
	{
		Load_Here(varEmblemSet->icons, varEmblemIcon, 3);
		Load_Array(true, varEmblemIcon, varEmblemSet->iconCount, Load_EmblemIcon);
	}
	if (varEmblemSet->backgrounds)
	{
		Load_Here(varEmblemSet->backgrounds, varEmblemBackground, 3);
		Load_Array(true, varEmblemBackground, varEmblemSet->backgroundCount, Load_EmblemBackground);
	}
	Load_Raw(varEmblemSet->backgroundLookup, varshort, 1, varEmblemSet->backgroundLookupCount * 2);
	DB_PopStreamPos();
}
#endif
