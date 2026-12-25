// database/db_load.cpp, Store build: what the renderer's world points to. The server has these in
// gfx_d3d/r_bsp_load_db.h, r_staticmodel_load_db.h and r_reflection_probe_load_db.h, compiled into the same file.
// db_load_assets_store.cpp says how the loaders work. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "database/db_load.cpp"
#ifdef T6_STORE
#include "database/db_load_assets_store.h"

struct GfxReflectionProbeVolumeData
{
	float volumePlanes[6][4];
};
struct SSkinVert
{
	unsigned char unknown0[0x10];
};
struct SSkinModel
{
	int numVerts;
	int numTris;
	SSkinVert *verts;
	unsigned short *tris;
};
struct SSkinShaders
{
	char *pixelShaderAlign;  // the pixel shader, twice: at an address the GPU can use, and as it is
	char *pixelShader;
	char *vertexShader;
	int pixelShaderSize;
	int vertexShaderSize;
};
struct SSkinAnim
{
	int bones;
	int width;
	int frames;
	float *data;
};
struct alignas(16) SSkinInstance
{
	float disk_mat[16];
	SSkinShaders *shaders;
	SSkinModel *model;
	SSkinAnim *anim;
	SSkinVert *instVerts;
	float frame;
};
static_assert(sizeof(SSkinModel) == 0x18 && sizeof(SSkinShaders) == 0x20 && sizeof(SSkinAnim) == 0x18 &&
              sizeof(SSkinInstance) == 0x70, "SSkinInstance");
struct GfxAabbTree
{
	float mins[3];
	float maxs[3];
	unsigned short childCount;
	unsigned short surfaceCount;
	unsigned short startSurfIndex;
	unsigned short smodelIndexCount;
	unsigned short *smodelIndexes;
	int childrenOffset;
};
struct GfxCell;
struct GfxPortal
{
	unsigned char unknown0[0x30];  // writable, plane
	GfxCell *cell;
	vec3_t *vertices;
	unsigned char vertexCount;
	float hullAxis[2][3];
	float bounds[2][3];
};
struct GfxCell
{
	float mins[3];
	float maxs[3];
	int aabbTreeCount;
	GfxAabbTree *aabbTree;
	int portalCount;
	GfxPortal *portals;
	unsigned char reflectionProbeCount;
	unsigned char *reflectionProbes;
};
static_assert(sizeof(GfxAabbTree) == 0x30 && sizeof(GfxPortal) == 0x78 && sizeof(GfxCell) == 0x48, "GfxCell");
struct GfxLightGridEntry
{
	unsigned char unknown0[4];
};
struct GfxCompressedLightGridColors
{
	unsigned char unknown0[0xA8];
};
struct GfxCompressedLightGridCoeffs
{
	unsigned short coeffs[9][3];
};
struct GfxSkyGridVolume
{
	unsigned char unknown0[0x28];
};
struct GfxLightGrid
{
	unsigned int sunPrimaryLightIndex;
	unsigned short mins[3];
	unsigned short maxs[3];
	float offset;
	unsigned int rowAxis;
	unsigned int colAxis;
	unsigned short *rowDataStart;
	unsigned int rawRowDataSize;
	unsigned char *rawRowData;
	unsigned int entryCount;
	GfxLightGridEntry *entries;
	unsigned int colorCount;
	GfxCompressedLightGridColors *colors;
	unsigned int coeffCount;
	GfxCompressedLightGridCoeffs *coeffs;
	unsigned int skyGridVolumeCount;
	GfxSkyGridVolume *skyGridVolumes;
};
static_assert(sizeof(GfxCompressedLightGridCoeffs) == 0x36 && sizeof(GfxLightGrid) == 0x78, "GfxLightGrid");
struct GfxStreamingAabbTree
{
	unsigned char unknown0[0x30];
};
struct GfxWorldStreamInfo
{
	int aabbTreeCount;
	GfxStreamingAabbTree *aabbTrees;
	int leafRefCount;
	int *leafRefs;
};
struct GfxShadowGeometry
{
	unsigned short surfaceCount;
	unsigned short smodelCount;
	unsigned short *sortedSurfIndex;
	unsigned short *smodelIndex;
};
struct GfxLightRegionAxis
{
	float dir[3];
	float midPoint;
	float halfSize;
};
struct GfxLightRegionHull
{
	float kdopMidPoint[9];
	float kdopHalfSize[9];
	unsigned int axisCount;
	GfxLightRegionAxis *axis;
};
struct GfxLightRegion
{
	unsigned int hullCount;
	GfxLightRegionHull *hulls;
};
struct GfxWorldDpvsDynamic
{
	unsigned int dynEntClientWordCount[2];
	unsigned int dynEntClientCount[2];
	unsigned int *dynEntCellBits[2];
	unsigned char *dynEntVisData[2][3];
	int usageCount;
};
struct GfxWorldDpvsPlanes
{
	int cellCount;
	cplane_s *planes;
	unsigned short *nodes;
	unsigned int *sceneEntCellBits;
};
static_assert(sizeof(GfxWorldStreamInfo) == 0x20 && sizeof(GfxShadowGeometry) == 0x18 && sizeof(GfxLightRegionAxis) == 0x14 &&
              sizeof(GfxLightRegionHull) == 0x58 && sizeof(GfxLightRegion) == 0x10, "GfxWorld parts");
static_assert(sizeof(GfxWorldDpvsDynamic) == 0x58 && sizeof(GfxWorldDpvsPlanes) == 0x20, "GfxWorldDpvs");

extern GfxWorld *varGfxWorld;
extern GfxStaticModelLmapVertexInfo *varGfxStaticModelLmapVertexInfo;
extern unsigned int *varuint32_t;
extern ID3D11Buffer **varGfxVertexBuffer;
extern ID3D11Buffer **varGfxIndexBuffer;
extern GfxStaticModelDrawInst *varGfxStaticModelDrawInst;
extern GfxReflectionProbe *varGfxReflectionProbe;
extern GfxReflectionProbeVolumeData *varGfxReflectionProbeVolumeData;
extern SSkinVert *varSSkinVert;
extern unsigned short *varuint16_t;
extern SSkinModel *varSSkinModel;
extern char *varchar_align128;
extern char *varchar_align4;
extern SSkinShaders *varSSkinShaders;
extern SSkinAnim *varSSkinAnim;
extern float *varfloat_align128;
extern SSkinInstance *varSSkinInstance;
extern GfxAabbTree *varGfxAabbTree;
extern unsigned short *varStaticModelIndex;
extern GfxCell *varGfxCell;
extern GfxPortal *varGfxPortal;
extern vec3_t *varvec3_t;
extern unsigned char *varbyte;
extern GfxWorldVertexData0 *varGfxWorldVertexData0;
extern GfxWorldVertexData1 *varGfxWorldVertexData1;
extern unsigned char *varbyte128;
extern GfxLightGrid *varGfxLightGrid;
extern unsigned char *varaligned_byte_pointer;
extern GfxLightGridEntry *varGfxLightGridEntry;
extern GfxCompressedLightGridColors *varGfxCompressedLightGridColors;
extern GfxCompressedLightGridCoeffs *varGfxCompressedLightGridCoeffs;
extern GfxSkyGridVolume *varGfxSkyGridVolume;
extern GfxWorldStreamInfo *varGfxWorldStreamInfo;
extern GfxStreamingAabbTree *varGfxStreamingAabbTree;
extern int *varint;
extern GfxShadowGeometry *varGfxShadowGeometry;
extern unsigned short *varushort;
extern GfxLightRegion *varGfxLightRegion;
extern GfxLightRegionHull *varGfxLightRegionHull;
extern GfxLightRegionAxis *varGfxLightRegionAxis;
extern GfxWorldDpvsDynamic *varGfxWorldDpvsDynamic;
extern unsigned int *varraw_uint;
extern unsigned char *varraw_byte16;
extern GfxWorldDpvsPlanes *varGfxWorldDpvsPlanes;
extern cplane_s *varcplane_t;
extern GfxWorldDraw *varGfxWorldDraw;
extern GfxTexture *varGfxRawTexture;
extern GfxLightmapArray *varGfxLightmapArray;
extern unsigned short *varr_index_t;

void Load_VertexBuffer(ID3D11Buffer **vb, void *data, int size);
void Load_IndexBuffer(ID3D11Buffer **ib, void *data, int indexCount);

// one element of 00540390 Load_GfxStaticModelLmapVertexInfoArray  gfx_d3d/r_staticmodel_load_db.h:361 (14020C3D0)
void Load_GfxStaticModelLmapVertexInfo(bool)
{
	if (!Load_Stream(false, varGfxStaticModelLmapVertexInfo, sizeof(*varGfxStaticModelLmapVertexInfo)))
		return;
	Load_Raw(varGfxStaticModelLmapVertexInfo->lmapVertexColors, varuint32_t, 3,
	         varGfxStaticModelLmapVertexInfo->numLmapVertexColors * 4);
	varGfxVertexBuffer = &varGfxStaticModelLmapVertexInfo->lmapVertexColorsVB;
	Load_Stream(false, varGfxVertexBuffer, sizeof(*varGfxVertexBuffer));
	Load_VertexBuffer(&varGfxStaticModelLmapVertexInfo->lmapVertexColorsVB, varGfxStaticModelLmapVertexInfo->lmapVertexColors,
	                  varGfxStaticModelLmapVertexInfo->numLmapVertexColors * 4);
}
// one element of 00547940 Load_GfxStaticModelDrawInstArray  gfx_d3d/r_staticmodel_load_db.h:463 (14020C470)
void Load_GfxStaticModelDrawInst(bool)
{
	if (!Load_Stream(false, varGfxStaticModelDrawInst, sizeof(*varGfxStaticModelDrawInst)))
		return;
	varXModelPtr = &varGfxStaticModelDrawInst->model;
	Load_XModelPtr(false);
	varGfxStaticModelLmapVertexInfo = varGfxStaticModelDrawInst->lmapVertexInfo;
	Load_Array(false, varGfxStaticModelLmapVertexInfo, 4, Load_GfxStaticModelLmapVertexInfo);
}
// one element of 005479D0 Load_GfxReflectionProbeArray  gfx_d3d/r_reflection_probe_load_db.h:487 (14020C510)
void Load_GfxReflectionProbe(bool)
{
	if (!Load_Stream(false, varGfxReflectionProbe, sizeof(*varGfxReflectionProbe)))
		return;
	varGfxImagePtr = &varGfxReflectionProbe->reflectionImage;
	Load_GfxImagePtr(false);
	Load_Raw(reinterpret_cast<GfxReflectionProbeVolumeData *&>(varGfxReflectionProbe->probeVolumes), varGfxReflectionProbeVolumeData, 3,
	         varGfxReflectionProbe->probeVolumeCount * sizeof(GfxReflectionProbeVolumeData));
}

// 00540520  gfx_d3d/r_bsp_load_db.h:7852 (14020C590)
void Load_SSkinModel(bool)
{
	if (!Load_Stream(true, varSSkinModel, sizeof(*varSSkinModel)))
		return;
	Load_Raw(varSSkinModel->verts, varSSkinVert, 3, varSSkinModel->numVerts * sizeof(SSkinVert));
	Load_Raw(varSSkinModel->tris, varuint16_t, 1, varSSkinModel->numTris * 6);
}
// 00540620  gfx_d3d/r_bsp_load_db.h:8198 (14020C640)
void Load_SSkinShaders(bool)
{
	if (!Load_Stream(true, varSSkinShaders, sizeof(*varSSkinShaders)))
		return;
	Load_Raw(varSSkinShaders->pixelShaderAlign, varchar_align128, 127, varSSkinShaders->pixelShaderSize);
	Load_Raw(varSSkinShaders->pixelShader, varchar_align4, 3, varSSkinShaders->pixelShaderSize);
	Load_Raw(varSSkinShaders->vertexShader, varchar_align4, 3, varSSkinShaders->vertexShaderSize);
}
// one element of 005406F0 Load_SSkinInstanceArray  gfx_d3d/r_bsp_load_db.h:8361 (14020C720), Load_SSkinAnim 005405C0 inlined
void Load_SSkinInstance(bool)
{
	if (!Load_Stream(false, varSSkinInstance, sizeof(*varSSkinInstance)))
		return;
	if (Load_Reference(varSSkinInstance->shaders, varSSkinShaders, 3))
		Load_SSkinShaders(true);
	if (Load_Reference(varSSkinInstance->model, varSSkinModel, 3))
		Load_SSkinModel(true);
	if (Load_Reference(varSSkinInstance->anim, varSSkinAnim, 3) && Load_Stream(true, varSSkinAnim, sizeof(*varSSkinAnim)))
		Load_Raw(varSSkinAnim->data, varfloat_align128, 127, varSSkinAnim->frames * varSSkinAnim->width * 16);
	if (varSSkinInstance->instVerts)
	{
		Load_Here(varSSkinInstance->instVerts, varSSkinVert, 3);
		Load_Stream(true, varSSkinVert, varSSkinInstance->model->numVerts * sizeof(SSkinVert));
	}
}

// ---- cells

// one element of 00540870 Load_GfxAabbTreeArray  gfx_d3d/r_bsp_load_db.h:8730 (14020C910)
void Load_GfxAabbTree(bool)
{
	if (Load_Stream(false, varGfxAabbTree, sizeof(*varGfxAabbTree)) &&
	    Load_Reference(varGfxAabbTree->smodelIndexes, varStaticModelIndex, 1))
		Load_Stream(true, varStaticModelIndex, varGfxAabbTree->smodelIndexCount * 2);
}
void Load_GfxPortal(bool atStreamStart);
// 00547A80  gfx_d3d/r_bsp_load_db.h:8771 (14020C9A0)
void Load_GfxCell(bool atStreamStart)
{
	if (!Load_Stream(atStreamStart, varGfxCell, sizeof(*varGfxCell)))
		return;
	if (varGfxCell->aabbTree)
	{
		Load_Here(varGfxCell->aabbTree, varGfxAabbTree, 3);
		Load_Array(true, varGfxAabbTree, varGfxCell->aabbTreeCount, Load_GfxAabbTree);
	}
	if (varGfxCell->portals)
	{
		Load_Here(varGfxCell->portals, varGfxPortal, 3);
		Load_Array(true, varGfxPortal, varGfxCell->portalCount, Load_GfxPortal);
	}
	Load_Raw(varGfxCell->reflectionProbes, varbyte, 0, varGfxCell->reflectionProbeCount);
}
// one element of 00540920 Load_GfxPortalArray  gfx_d3d/r_bsp_load_db.h:8931 (14020CAE0): the cell behind it comes with it, if it is the first to want it
void Load_GfxPortal(bool)
{
	if (!Load_Stream(false, varGfxPortal, sizeof(*varGfxPortal)))
		return;
	if (Load_Reference(varGfxPortal->cell, varGfxCell, 3))
		Load_GfxCell(true);
	Load_Raw(varGfxPortal->vertices, varvec3_t, 3, varGfxPortal->vertexCount * 12);
}

// ---- the world's own structures

// 00540A10  gfx_d3d/r_bsp_load_db.h:9670 (14020CBC0)
void Load_GfxWorldVertexData0(bool)
{
	if (!Load_Stream(false, varGfxWorldVertexData0, sizeof(*varGfxWorldVertexData0)))
		return;
	Load_Raw(varGfxWorldVertexData0->data, varbyte128, 127, varGfxWorldDraw->vertexDataSize0);
	varGfxVertexBuffer = &varGfxWorldVertexData0->vb;
	Load_Stream(false, varGfxVertexBuffer, sizeof(*varGfxVertexBuffer));
	Load_VertexBuffer(&varGfxWorldVertexData0->vb, varGfxWorldDraw->vd0.data, varGfxWorldDraw->vertexDataSize0);
}
// 00540AA0  gfx_d3d/r_bsp_load_db.h:9755 (14020CC60)
void Load_GfxWorldVertexData1(bool)
{
	if (!Load_Stream(false, varGfxWorldVertexData1, sizeof(*varGfxWorldVertexData1)))
		return;
	Load_Raw(varGfxWorldVertexData1->data, varbyte128, 127, varGfxWorldDraw->vertexDataSize1);
	varGfxVertexBuffer = &varGfxWorldVertexData1->vb;
	Load_Stream(false, varGfxVertexBuffer, sizeof(*varGfxVertexBuffer));
	Load_VertexBuffer(&varGfxWorldVertexData1->vb, varGfxWorldDraw->vd1.data, varGfxWorldDraw->vertexDataSize1);
}
// 00540B30  gfx_d3d/r_bsp_load_db.h:9962 (14020CD00)
void Load_GfxLightGrid(bool)
{
	if (!Load_Stream(false, varGfxLightGrid, sizeof(*varGfxLightGrid)))
		return;
	const unsigned int rowAxis = varGfxLightGrid->rowAxis;
	Load_Raw(varGfxLightGrid->rowDataStart, varushort, 1,
	         (varGfxLightGrid->maxs[rowAxis] - varGfxLightGrid->mins[rowAxis]) * 2 + 2);
	Load_Raw(varGfxLightGrid->rawRowData, varaligned_byte_pointer, 3, varGfxLightGrid->rawRowDataSize);
	Load_Raw(varGfxLightGrid->entries, varGfxLightGridEntry, 3, varGfxLightGrid->entryCount * sizeof(GfxLightGridEntry));
	Load_Raw(varGfxLightGrid->colors, varGfxCompressedLightGridColors, 3,
	         varGfxLightGrid->colorCount * sizeof(GfxCompressedLightGridColors));
	Load_Raw(varGfxLightGrid->coeffs, varGfxCompressedLightGridCoeffs, 3,
	         varGfxLightGrid->coeffCount * sizeof(GfxCompressedLightGridCoeffs));
	Load_Raw(varGfxLightGrid->skyGridVolumes, varGfxSkyGridVolume, 3,
	         varGfxLightGrid->skyGridVolumeCount * sizeof(GfxSkyGridVolume));
}
// 00540CD0  gfx_d3d/r_bsp_load_db.h:10218 (14020CEB0)
void Load_GfxWorldStreamInfo(bool)
{
	if (!Load_Stream(false, varGfxWorldStreamInfo, sizeof(*varGfxWorldStreamInfo)))
		return;
	Load_Raw(varGfxWorldStreamInfo->aabbTrees, varGfxStreamingAabbTree, 15,
	         varGfxWorldStreamInfo->aabbTreeCount * sizeof(GfxStreamingAabbTree));
	Load_Raw(varGfxWorldStreamInfo->leafRefs, varint, 3, varGfxWorldStreamInfo->leafRefCount * 4);
}
// one element of 00540D70 Load_GfxShadowGeometryArray  gfx_d3d/r_bsp_load_db.h:10510 (14020CF60)
void Load_GfxShadowGeometry(bool)
{
	if (!Load_Stream(false, varGfxShadowGeometry, sizeof(*varGfxShadowGeometry)))
		return;
	Load_Raw(varGfxShadowGeometry->sortedSurfIndex, varushort, 1, varGfxShadowGeometry->surfaceCount * 2);
	Load_Raw(varGfxShadowGeometry->smodelIndex, varushort, 1, varGfxShadowGeometry->smodelCount * 2);
}
// one element of 00540EE0 Load_GfxLightRegionHullArray  gfx_d3d/r_bsp_load_db.h:11396, inlined
static inline void Load_GfxLightRegionHull(bool)
{
	if (Load_Stream(false, varGfxLightRegionHull, sizeof(*varGfxLightRegionHull)))
		Load_Raw(varGfxLightRegionHull->axis, varGfxLightRegionAxis, 3,
		         varGfxLightRegionHull->axisCount * sizeof(GfxLightRegionAxis));
}
// one element of 00540F70 Load_GfxLightRegionArray  gfx_d3d/r_bsp_load_db.h:11465 (14020D000)
void Load_GfxLightRegion(bool)
{
	if (!Load_Stream(false, varGfxLightRegion, sizeof(*varGfxLightRegion)) || !varGfxLightRegion->hulls)
		return;
	Load_Here(varGfxLightRegion->hulls, varGfxLightRegionHull, 3);
	Load_Array(true, varGfxLightRegionHull, varGfxLightRegion->hullCount, Load_GfxLightRegionHull);
}
// 00541000  gfx_d3d/r_bsp_load_db.h:11506 (14020D100)
void Load_GfxWorldDpvsDynamic(bool)
{
	if (!Load_Stream(false, varGfxWorldDpvsDynamic, sizeof(*varGfxWorldDpvsDynamic)))
		return;
	for (int i = 0; i < 2; ++i)
		Load_Runtime(varGfxWorldDpvsDynamic->dynEntCellBits[i], varraw_uint, 3,
		             reinterpret_cast<GfxWorldDpvsPlanes *>(varGfxWorld->dpvsPlanes)->cellCount *
		                 varGfxWorldDpvsDynamic->dynEntClientWordCount[i] * 4);
	for (int view = 0; view < 3; ++view)
	{
		for (int i = 0; i < 2; ++i)
			Load_Runtime(varGfxWorldDpvsDynamic->dynEntVisData[i][view], varraw_byte16, 15,
			             varGfxWorldDpvsDynamic->dynEntClientWordCount[i] * 32);
	}
}
// 00541290  gfx_d3d/r_bsp_load_db.h:12007 (14020D8F0)
void Load_GfxWorldDpvsPlanes(bool)
{
	if (!Load_Stream(false, varGfxWorldDpvsPlanes, sizeof(*varGfxWorldDpvsPlanes)))
		return;
	if (Load_Reference(varGfxWorldDpvsPlanes->planes, varcplane_t, 3))
		Load_Stream(true, varcplane_t, varGfxWorld->planeCount * sizeof(cplane_s));
	Load_Raw(varGfxWorldDpvsPlanes->nodes, varushort, 1, varGfxWorld->nodeCount * 2);
	Load_Runtime(varGfxWorldDpvsPlanes->sceneEntCellBits, varraw_uint, 3, varGfxWorldDpvsPlanes->cellCount << 11);
}
// one element of 00542280 Load_GfxLightmapArrayArray  gfx_d3d/r_surface_load_db.h:720, inlined
static inline void Load_GfxLightmapArray(bool)
{
	if (!Load_Stream(false, varGfxLightmapArray, sizeof(*varGfxLightmapArray)))
		return;
	varGfxImagePtr = &varGfxLightmapArray->primary;
	Load_GfxImagePtr(false);
	varGfxImagePtr = &varGfxLightmapArray->secondary;
	Load_GfxImagePtr(false);
}
// 00548130  gfx_d3d/r_bsp_load_db.h:12340 (14020DA20)
void Load_GfxWorldDraw(bool)
{
	if (!Load_Stream(false, varGfxWorldDraw, sizeof(*varGfxWorldDraw)))
		return;
	if (varGfxWorldDraw->reflectionProbes)
	{
		Load_Here(varGfxWorldDraw->reflectionProbes, varGfxReflectionProbe, 3);
		Load_Array(true, varGfxReflectionProbe, varGfxWorldDraw->reflectionProbeCount, Load_GfxReflectionProbe);
	}
	Load_Runtime(varGfxWorldDraw->reflectionProbeTextures, varGfxRawTexture, 3,
	             varGfxWorldDraw->reflectionProbeCount * sizeof(GfxTexture));
	if (varGfxWorldDraw->lightmaps)
	{
		Load_Here(varGfxWorldDraw->lightmaps, varGfxLightmapArray, 3);
		Load_Array(true, varGfxLightmapArray, varGfxWorldDraw->lightmapCount, Load_GfxLightmapArray);
	}
	Load_Runtime(varGfxWorldDraw->lightmapPrimaryTextures, varGfxRawTexture, 3,
	             varGfxWorldDraw->lightmapCount * sizeof(GfxTexture));
	Load_Runtime(varGfxWorldDraw->lightmapSecondaryTextures, varGfxRawTexture, 3,
	             varGfxWorldDraw->lightmapCount * sizeof(GfxTexture));
	varGfxWorldVertexData0 = &varGfxWorldDraw->vd0;
	Load_GfxWorldVertexData0(false);
	varGfxWorldVertexData1 = &varGfxWorldDraw->vd1;
	Load_GfxWorldVertexData1(false);
	Load_Raw(varGfxWorldDraw->indices, varr_index_t, 1, varGfxWorldDraw->indexCount * 2);
	varGfxIndexBuffer = &varGfxWorldDraw->indexBuffer;
	Load_Stream(false, varGfxIndexBuffer, sizeof(*varGfxIndexBuffer));
	Load_IndexBuffer(&varGfxWorldDraw->indexBuffer, varGfxWorldDraw->indices, varGfxWorldDraw->indexCount);
}
#endif
