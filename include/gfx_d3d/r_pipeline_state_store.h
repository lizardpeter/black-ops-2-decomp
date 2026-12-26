#pragma once
#ifdef T6_STORE
#include "gfx_d3d/r_state_store.h"
#include "universal/com_workercmds.h"
#include "gfx_d3d/r_image_release.h"  // StoreRenderTarget
struct GfxImage;
struct ID3D11Buffer;
struct ID3D11DeviceContext;
struct ID3D11BlendState;
struct ID3D11DepthStencilState;
struct ID3D11RasterizerState;
struct ID3D11PixelShader;
struct ID3D11VertexShader;
struct ID3D11InputLayout;
struct ID3D11ShaderResourceView;
struct ID3D11Query;
struct ID3D11Texture2D;
struct GfxWindowParms;

struct GfxDrawPrimArgs {
    int vertexCount;
    int triCount;
    int baseIndex;
};
struct GfxPixelShaderLoadDef {
    const void *program;
    unsigned int programSize;
};
struct MaterialPixelShader {
    const char *name;
    ID3D11PixelShader *ps;
    GfxPixelShaderLoadDef loadDef;
};
struct GfxVertexShaderLoadDef {
    const void *program;
    unsigned int programSize;
};
struct MaterialVertexShader {
    const char *name;
    ID3D11VertexShader *vs;
    GfxVertexShaderLoadDef loadDef;
};
struct GfxStateBits {
    unsigned int loadBits[2];
    ID3D11BlendState *blendState;
    ID3D11DepthStencilState *depthStencilState;
    ID3D11RasterizerState *rasterizerState;
};
static_assert(sizeof(GfxStateBits)==32,"Store GfxStateBits layout");

// Store (x64) layouts of the material structures, with the server PDB's names. Only what reconstructed code reads is
// named; the rest is padding.
struct MaterialStreamRouting {
    unsigned char source;
    unsigned char dest;
};
static_assert(sizeof(MaterialStreamRouting)==2,"Store MaterialStreamRouting");

struct MaterialVertexStreamRouting {
    MaterialStreamRouting data[16];
    ID3D11InputLayout *decl[20];
};
static_assert(offsetof(MaterialVertexStreamRouting,decl)==0x20,"Store MaterialVertexStreamRouting");

struct MaterialVertexDeclaration {
    unsigned char streamCount;
    bool hasOptionalSource;
    bool isLoaded;
    unsigned char pad[5];
    MaterialVertexStreamRouting routing;
};
static_assert(offsetof(MaterialVertexDeclaration,routing.data)==0x8,"Store MaterialVertexDeclaration routing.data");
static_assert(offsetof(MaterialVertexDeclaration,routing.decl)==0x28,"Store MaterialVertexDeclaration routing.decl");

union MaterialArgumentLocation {
    unsigned short offset;
    struct {
        unsigned char textureIndex;
        unsigned char samplerIndex;
    };
};
struct MaterialArgumentCodeConst {
    unsigned short index;
    unsigned char firstRow;
    unsigned char rowCount;
};
union MaterialArgumentDef {
    const float *literalConst;
    MaterialArgumentCodeConst codeConst;
    unsigned int codeSampler;
    unsigned int nameHash;
    unsigned int rawBits;
};
struct MaterialShaderArgument {
    unsigned short type;
    MaterialArgumentLocation location;
    unsigned short size;
    unsigned short buffer;
    MaterialArgumentDef u;
};
static_assert(offsetof(MaterialShaderArgument,u)==0x8 && sizeof(MaterialShaderArgument)==0x10,"Store MaterialShaderArgument");

struct MaterialConstantDef {
    unsigned int nameHash;
    char name[12];
    float literal[4];
};
static_assert(sizeof(MaterialConstantDef)==0x20,"Store MaterialConstantDef");

struct MaterialTextureDef {
    unsigned int nameHash;
    char nameStart;
    char nameEnd;
    unsigned char samplerState;
    unsigned char semantic;
    unsigned char isMatureContent;
    unsigned char pad[7];
    GfxImage *image;
};
static_assert(offsetof(MaterialTextureDef,image)==0x10 && sizeof(MaterialTextureDef)==0x18,"Store MaterialTextureDef");

struct MaterialPass {
    MaterialVertexDeclaration *vertexDecl;
    MaterialVertexShader *vertexShader;
    MaterialPixelShader *pixelShader;
    unsigned char perPrimArgCount;
    unsigned char perObjArgCount;
    unsigned char stableArgCount;
    unsigned char customSamplerFlags;
    unsigned char precompiledIndex;
    unsigned char materialType;
    MaterialShaderArgument *args;
};
static_assert(offsetof(MaterialPass,args)==0x20 && sizeof(MaterialPass)==0x28,"Store MaterialPass");

struct MaterialTechnique {
    const char *name;
    unsigned short flags;
    unsigned short passCount;
    MaterialPass passArray[1];
};
static_assert(offsetof(MaterialTechnique,passArray)==0x10,"Store MaterialTechnique");

struct MaterialTechniqueSet {
    const char *name;
    unsigned char worldVertFormat;
    unsigned char pad[7];
    MaterialTechnique *techniques[36];
};
static_assert(offsetof(MaterialTechniqueSet,techniques)==0x10 && sizeof(MaterialTechniqueSet)==0x130,"Store MaterialTechniqueSet");

struct Material {
    const char *name;                     // MaterialInfo.name
    unsigned int gameFlags;               // MaterialInfo.gameFlags
    unsigned char padInfo0;
    unsigned char sortKey;                // MaterialInfo.sortKey
    unsigned char textureAtlasRowCount;
    unsigned char textureAtlasColumnCount;
    unsigned long long drawSurf;          // MaterialInfo.drawSurf
    union {
        // The PDB MaterialInfo fields at 0x18 and 0x1C. Keep the original
        // reconstruction's flat +0x1C alias used by the shader backends.
        struct {
            unsigned int surfaceTypeBits;
            unsigned int layeredSurfaceTypes;
        } info;
        struct {
            unsigned int padInfo1;
            unsigned int surfaceTypeBits;
        };
    };
    unsigned char infoTail[0x10];
    unsigned char stateBitsEntry[36];
    unsigned char textureCount;
    unsigned char constantCount;
    unsigned char stateBitsCount;
    unsigned char stateFlags;
    unsigned char cameraRegion;
    unsigned char probeMipBits;
    unsigned char pad[6];
    MaterialTechniqueSet *techniqueSet;
    MaterialTextureDef *textureTable;
    MaterialConstantDef *constantTable;
    GfxStateBits *stateBitsTable;
    Material *thermalMaterial;
};
static_assert(offsetof(Material, sortKey) == 0xD && offsetof(Material, info.surfaceTypeBits) == 0x18 &&
              offsetof(Material, info.layeredSurfaceTypes) == 0x1C, "Store Material mark filters");
static_assert(offsetof(Material,surfaceTypeBits)==0x1c,"Store Material surfaceTypeBits");
static_assert(offsetof(Material,stateBitsEntry)==0x30,"Store Material stateBitsEntry");
static_assert(offsetof(Material,textureCount)==0x54 && offsetof(Material,constantCount)==0x55,"Store Material counts");
static_assert(offsetof(Material,techniqueSet)==0x60,"Store Material techniqueSet");
static_assert(offsetof(Material,textureTable)==0x68,"Store Material textureTable");
static_assert(offsetof(Material,constantTable)==0x70,"Store Material constantTable");
static_assert(offsetof(Material,stateBitsTable)==0x78,"Store Material stateBitsTable");

union GfxTexture {
    ID3D11ShaderResourceView *basemap;
    struct GfxImageLoadDef *loadDef;
};
static_assert(sizeof(GfxTexture)==0x8,"Store GfxTexture");

struct GfxLightingSH {
    float V0[4];
    float V1[4];
    float V2[4];
};
#ifdef T6_DB_WORLD_LAYOUT
struct GfxReflectionProbeVolumeData;
#else
struct GfxReflectionProbeVolumeData {
    float volumePlanes[6][4];
};
static_assert(sizeof(GfxReflectionProbeVolumeData) == 0x60, "Store reflection probe volume");
#endif

struct GfxReflectionProbe {
    float origin[3];
    GfxLightingSH lightingSH;
    GfxImage *reflectionImage;
    GfxReflectionProbeVolumeData *probeVolumes;
    unsigned int probeVolumeCount;
    float mipLodBias;
};
static_assert(offsetof(GfxReflectionProbe, probeVolumes) == 0x48 &&
              offsetof(GfxReflectionProbe, probeVolumeCount) == 0x50, "Store probe volumes");
static_assert(offsetof(GfxReflectionProbe,lightingSH)==0xc && sizeof(GfxReflectionProbe)==0x58,"Store GfxReflectionProbe");

struct GfxWorldVertexData0 {
    unsigned char *data;
    ID3D11Buffer *vb;
};
struct GfxWorldVertexData1 {
    unsigned char *data;
    ID3D11Buffer *vb;
};
struct GfxLightmapArray {  // the server's type (types.h), 0x10 bytes in the Store build
    GfxImage *primary;
    GfxImage *secondary;
};
static_assert(sizeof(GfxLightmapArray)==0x10,"Store GfxLightmapArray");

struct GfxWorldDraw {
    unsigned int reflectionProbeCount;
    unsigned char pad0[4];
    GfxReflectionProbe *reflectionProbes;
    GfxTexture *reflectionProbeTextures;
    int lightmapCount;
    unsigned char pad1[4];
    GfxLightmapArray *lightmaps;
    GfxTexture *lightmapPrimaryTextures;
    GfxTexture *lightmapSecondaryTextures;
    unsigned int vertexCount;
    unsigned int vertexDataSize0;
    GfxWorldVertexData0 vd0;
    unsigned int vertexDataSize1;
    unsigned char pad2[4];
    GfxWorldVertexData1 vd1;
    int indexCount;
    unsigned char pad3[4];
    unsigned short *indices;
    ID3D11Buffer *indexBuffer;
};
static_assert(offsetof(GfxWorldDraw,reflectionProbes)==0x8,"Store GfxWorldDraw reflectionProbes");
static_assert(offsetof(GfxWorldDraw,reflectionProbeTextures)==0x10,"Store GfxWorldDraw reflectionProbeTextures");
static_assert(offsetof(GfxWorldDraw,lightmaps)==0x20 && offsetof(GfxWorldDraw,lightmapSecondaryTextures)==0x30,"Store GfxWorldDraw lightmaps");
static_assert(offsetof(GfxWorldDraw,vd0.vb)==0x48,"Store GfxWorldDraw vd0.vb");
static_assert(offsetof(GfxWorldDraw,vd1.vb)==0x60,"Store GfxWorldDraw vd1.vb");
static_assert(offsetof(GfxWorldDraw,indexBuffer)==0x78,"Store GfxWorldDraw indexBuffer");

struct srfTriangles_t {
    float mins[3];
    int vertexDataOffset0;
    float maxs[3];
    int vertexDataOffset1;
    int firstVertex;
    float himipRadiusInvSq;
    unsigned short vertexCount;
    unsigned short triCount;
    int baseIndex;
};
static_assert(offsetof(srfTriangles_t,vertexDataOffset0)==0xc && offsetof(srfTriangles_t,vertexDataOffset1)==0x1c && sizeof(srfTriangles_t)==0x30,"Store srfTriangles_t");

void Load_CreateMaterialPixelShader(GfxPixelShaderLoadDef *loadDef,MaterialPixelShader *mtlShader);
void Load_CreateMaterialVertexShader(GfxVertexShaderLoadDef *loadDef,MaterialVertexShader *mtlShader);
void Load_CreateStateBits();
ID3D11BlendState *R_HW_CreateBlendState(unsigned int stateBits0);
ID3D11DepthStencilState *R_HW_CreateDepthStencilState(unsigned int stateBits1,unsigned char stencilMask);
void R_ChangeDepthRange(GfxCmdBufState *state,GfxDepthRangeType depthRangeType);
void R_ClearAllStreamSources(GfxCmdBufPrimState *state);
void R_ShutdownCmdBufState(GfxCmdBufState *state);
void R_DrawIndexedPrimitive(const GfxCmdBufState *__restrict state,GfxCmdBufPrimState *primState,const GfxDrawPrimArgs *args);
void R_Resolve(const StoreCmdBufContext *context,GfxImage *image);
void R_SetState(GfxCmdBufState *state,const GfxStateBits *stateBits);
void R_SetStreamSource(GfxCmdBufPrimState *state,ID3D11Buffer *buffer,unsigned int vertexOffset,unsigned int stride);
void R_HW_ForceSamplerState(ID3D11DeviceContext *device,unsigned int samplerIndex,unsigned int samplerState);
int R_SetIndexDataIndexCount(GfxCmdBufState *state,const unsigned short *indices,int indexCount);
int R_SetVertexData(GfxCmdBufState *state,const void *data,int vertexCount);
void R_UpdateVertexDecl(GfxCmdBufState *state);
void R_SetupPass(const StoreCmdBufContext *context,unsigned int passIndex);
void R_SetVertexShaderConstantFromCode(const StoreCmdBufContext *context,const MaterialShaderArgument *routingData);
void R_SetupPassPerObjectArgs(const StoreCmdBufContext *context);
void R_SetPassPixelShaderStableArguments(const StoreCmdBufContext *context,unsigned int argCount,const MaterialShaderArgument *arg);
void R_SetPassShaderStableArguments(const StoreCmdBufContext *context,unsigned int argCount,const MaterialShaderArgument *arg);
void R_SetReflectionProbe(const StoreCmdBufContext *context,unsigned int reflectionProbeIndex);
void R_SetStreamsForBspSurface(GfxCmdBufPrimState *state,const srfTriangles_t *tris);
void R_InitCmdBufState(GfxCmdBufState *state,const GfxBackEndData *backEndData);
ID3D11InputLayout *Material_BuildVertexDecl(const MaterialStreamRouting *routingData,int streamCount,const unsigned char *sourceTable,const void *program,unsigned int programSize);
void Load_BuildVertexDecl(MaterialVertexDeclaration **mtlVertDecl,MaterialPass *pass);
void Material_ReleaseTechniqueSetResources(MaterialTechniqueSet *techniqueSet);

struct StoreBspSurface {
    srfTriangles_t tris;
    const Material *material;
    ID3D11Buffer *vb;
    unsigned int flags;
    unsigned int pad;
    ID3D11Buffer *ib;
};
static_assert(offsetof(StoreBspSurface,vb)==0x38,"Store StoreBspSurface vb");
static_assert(offsetof(StoreBspSurface,ib)==0x48,"Store StoreBspSurface ib");

struct StoreBspTriRange {
    unsigned char pad[0x20];
    unsigned short baseIndex;
    unsigned short vertexCount;
    unsigned short triCount;
};
static_assert(offsetof(StoreBspTriRange,baseIndex)==0x20,"Store StoreBspTriRange baseIndex");

struct XRigidVertList;
struct StoreXSurface {
    unsigned char tileMode;
    unsigned char vertListCount;
    unsigned short flags;
    unsigned short vertexCount;
    unsigned short triCount;
    unsigned short baseVertIndex;
    unsigned char pad1[6];
    const unsigned short *indices;
    unsigned char pad2[0x18];
    const void *verts;
    ID3D11Buffer *vb0;
    XRigidVertList *vertList;
    ID3D11Buffer *ib;
    unsigned char pad4[0x20];
};
static_assert(offsetof(StoreXSurface,flags)==0x2 && sizeof(StoreXSurface)==0x70,"Store StoreXSurface flags/size");
static_assert(offsetof(StoreXSurface,vertexCount)==0x4,"Store StoreXSurface vertexCount");
static_assert(offsetof(StoreXSurface,baseVertIndex)==0x8,"Store StoreXSurface baseVertIndex");
static_assert(offsetof(StoreXSurface,indices)==0x10,"Store StoreXSurface indices");
static_assert(offsetof(StoreXSurface,verts)==0x30,"Store StoreXSurface verts");
static_assert(offsetof(StoreXSurface,vb0)==0x38,"Store StoreXSurface vb0");
static_assert(offsetof(StoreXSurface,vertList)==0x40,"Store StoreXSurface vertList");
static_assert(offsetof(StoreXSurface,ib)==0x48,"Store StoreXSurface ib");

struct GfxLightingSHQuantized {
    unsigned short V0[4];
    unsigned short V1[4];
    unsigned short V2[4];
};
static_assert(sizeof(GfxLightingSHQuantized)==0x18,"Store GfxLightingSHQuantized");

struct GfxLightingSHAndVis {
    GfxLightingSH sh;
    float vis;
};
static_assert(offsetof(GfxLightingSHAndVis,vis)==0x30 && sizeof(GfxLightingSHAndVis)==0x34,"Store GfxLightingSHAndVis");

struct GfxModelLightGlob {
    float invImageHeight;
    unsigned int baseIndex;
    unsigned int totalEntryLimit;
    unsigned int entryBitsY;
    unsigned int imageHeight;
    unsigned int pad0;
    const GfxEntity *entities;
    unsigned int modFrameCount;
    unsigned int pad1;
    GfxImage *image;
    unsigned int xmodelEntryLimit;
    unsigned int pad2;
    GfxLightingInfo *lightingInfo;
    float (*lightingOrigins)[3];
    GfxLightingSHAndVis *lightingSHAndVis;
    int allocModelFail;
    unsigned int pad3;
    unsigned int *pixelFreeBits[4];
    unsigned int *prevPrevPixelFreeBits;
    unsigned int *prevPixelFreeBits;
    unsigned int *currPixelFreeBits;
    unsigned int pixelFreeBitsSize;
    unsigned int pixelFreeBitsWordCount;
    unsigned int pixelFreeRover;
    unsigned char *buffer;
    unsigned int currentImage;
    unsigned int pad4;
    void *stagingImages[2];
    D3D11_MAPPED_SUBRESOURCE lockedBox;
};
static_assert(offsetof(GfxModelLightGlob, lightingInfo) == 0x38 && offsetof(GfxModelLightGlob, allocModelFail) == 0x50 &&
              offsetof(GfxModelLightGlob, prevPrevPixelFreeBits) == 0x78 && offsetof(GfxModelLightGlob, prevPixelFreeBits) == 0x80 &&
              offsetof(GfxModelLightGlob, currPixelFreeBits) == 0x88 && offsetof(GfxModelLightGlob, pixelFreeBitsWordCount) == 0x94 &&
              offsetof(GfxModelLightGlob, pixelFreeRover) == 0x98, "Store GfxModelLightGlob allocator");
static_assert(offsetof(GfxModelLightGlob,baseIndex)==0x4,"Store GfxModelLightGlob baseIndex");
static_assert(offsetof(GfxModelLightGlob,xmodelEntryLimit)==0x30,"Store GfxModelLightGlob xmodelEntryLimit");
static_assert(offsetof(GfxModelLightGlob,lightingOrigins)==0x40,"Store GfxModelLightGlob lightingOrigins");
static_assert(offsetof(GfxModelLightGlob,lightingSHAndVis)==0x48,"Store GfxModelLightGlob lightingSHAndVis");
static_assert(offsetof(GfxModelLightGlob,pixelFreeBits)==0x58,"Store GfxModelLightGlob pixelFreeBits");
static_assert(offsetof(GfxModelLightGlob,pixelFreeBitsSize)==0x90,"Store GfxModelLightGlob pixelFreeBitsSize");
static_assert(offsetof(GfxModelLightGlob,buffer)==0xa0 && offsetof(GfxModelLightGlob,currentImage)==0xa8 && offsetof(GfxModelLightGlob,stagingImages)==0xb0 && offsetof(GfxModelLightGlob,lockedBox)==0xc0 && sizeof(GfxModelLightGlob)==0xd0,"Store GfxModelLightGlob staging/lockedBox");

struct GfxSmodelLightGlob {
    unsigned short freeableHandles[7680];
    unsigned int lightingBits[512];
    struct {
        unsigned short smodelIndex[7680];
        unsigned int usedFrameCount[7680];
        unsigned int entryLimit;
        unsigned int assignedCount;
        unsigned int freeableCount;
        unsigned int frameCount;
        int anyNewLighting;
        unsigned int pad[27];
    } local;
};
static_assert(offsetof(GfxSmodelLightGlob,lightingBits)==0x3c00,"Store GfxSmodelLightGlob lightingBits");
static_assert(offsetof(GfxSmodelLightGlob,local.smodelIndex)==0x4400,"Store GfxSmodelLightGlob local.smodelIndex");
static_assert(offsetof(GfxSmodelLightGlob,local.entryLimit)==0xf800,"Store GfxSmodelLightGlob local.entryLimit");
static_assert(offsetof(GfxSmodelLightGlob,local.assignedCount)==0xf804,"Store GfxSmodelLightGlob local.assignedCount");
static_assert(sizeof(GfxSmodelLightGlob)==0xf880,"Store GfxSmodelLightGlob");

struct GfxModelSurfaceInfo {
    const void *baseMat;
    unsigned char boneIndex;
    unsigned char boneCount;
    unsigned short gfxEntIndex;
    unsigned short lightingHandle;
    unsigned char dobjModelIndex;
    unsigned char pad;
};
static_assert(offsetof(GfxModelSurfaceInfo,gfxEntIndex)==0xa,"Store GfxModelSurfaceInfo gfxEntIndex");
static_assert(offsetof(GfxModelSurfaceInfo,lightingHandle)==0xc,"Store GfxModelSurfaceInfo lightingHandle");
static_assert(offsetof(GfxModelSurfaceInfo,dobjModelIndex)==0xe,"Store GfxModelSurfaceInfo dobjModelIndex");
static_assert(sizeof(GfxModelSurfaceInfo)==0x10,"Store GfxModelSurfaceInfo");

struct GfxModelSkinnedSurface {
    int skinnedCachedOffset;
    unsigned int pad;
    const StoreBspSurface *xsurf;
    GfxModelSurfaceInfo info;
    void *skinnedVert;
};
static_assert(offsetof(GfxModelSkinnedSurface,xsurf)==0x8,"Store GfxModelSkinnedSurface xsurf");
static_assert(offsetof(GfxModelSkinnedSurface,info.gfxEntIndex)==0x1a,"Store GfxModelSkinnedSurface gfxEntIndex");
static_assert(offsetof(GfxModelSkinnedSurface,info.lightingHandle)==0x1c,"Store GfxModelSkinnedSurface lightingHandle");
static_assert(offsetof(GfxModelSkinnedSurface,info.dobjModelIndex)==0x1e,"Store GfxModelSkinnedSurface dobjModelIndex");
static_assert(sizeof(GfxModelSkinnedSurface)==0x28,"Store GfxModelSkinnedSurface");

struct GfxModelRigidSurfacePiece {
    GfxScaledPlacement placement;
    unsigned short baseIndex;
    unsigned short vertCount;
    unsigned short triCount;
    unsigned short firstVertex;
};
static_assert(offsetof(GfxModelRigidSurfacePiece,baseIndex)==0x20 && sizeof(GfxModelRigidSurfacePiece)==0x28,"Store GfxModelRigidSurfacePiece");

struct GfxModelRigidSurface {
    GfxModelSkinnedSurface surf;
    GfxModelRigidSurfacePiece pieces[1];
};
static_assert(offsetof(GfxModelRigidSurface,pieces)==0x28,"Store GfxModelRigidSurface pieces");

struct GfxStaticModelLmapVertexInfo {
    unsigned int *lmapVertexColors;
    ID3D11Buffer *lmapVertexColorsVB;
    unsigned short numLmapVertexColors;
    unsigned char pad[6];
};
static_assert(offsetof(GfxStaticModelLmapVertexInfo,lmapVertexColorsVB)==0x8 && sizeof(GfxStaticModelLmapVertexInfo)==0x18,"Store GfxStaticModelLmapVertexInfo");

struct XModel;
struct GfxStaticModelDrawInst {
    float cullDist;
    float origin[3];
    float axis[3][3];
    float scale;
    XModel *model;
    int flags;
    float invScaleSq;
    unsigned short lightingHandle;
    unsigned short colorsIndex;
    GfxLightingSHQuantized lightingSH;
    unsigned char primaryLightIndex;
    unsigned char visibility;
    unsigned char reflectionProbeIndex;
    unsigned char pad1[1];
    unsigned int smid;
    GfxStaticModelLmapVertexInfo lmapVertexInfo[4];
};
static_assert(offsetof(GfxStaticModelDrawInst,origin)==0x4,"Store GfxStaticModelDrawInst origin");
static_assert(offsetof(GfxStaticModelDrawInst,axis)==0x10,"Store GfxStaticModelDrawInst axis");
static_assert(offsetof(GfxStaticModelDrawInst,scale)==0x34,"Store GfxStaticModelDrawInst scale");
static_assert(offsetof(GfxStaticModelDrawInst,lightingHandle)==0x48,"Store GfxStaticModelDrawInst lightingHandle");
static_assert(offsetof(GfxStaticModelDrawInst,lightingSH)==0x4c,"Store GfxStaticModelDrawInst lightingSH");
static_assert(offsetof(GfxStaticModelDrawInst,visibility)==0x65,"Store GfxStaticModelDrawInst visibility");
static_assert(offsetof(GfxStaticModelDrawInst,reflectionProbeIndex)==0x66,"Store GfxStaticModelDrawInst reflectionProbeIndex");
static_assert(offsetof(GfxStaticModelDrawInst,lmapVertexInfo)==0x70,"Store GfxStaticModelDrawInst lmapVertexInfo");
static_assert(sizeof(GfxStaticModelDrawInst)==0xd0,"Store GfxStaticModelDrawInst");

struct StoreStaticModelDrawSurf {
    unsigned int precompiledIndex;
    unsigned int pad0;
    const unsigned int *primDrawSurfPos;
    unsigned int instCount;
    unsigned int pad1;
    const unsigned short *instIndices;
    const GfxTexture *reflectionProbeTexture;
    unsigned int customSamplerFlags;
    float lightingOrigin[3];
    float cullDist;
    unsigned int viewInfoIndex;
    const StoreXSurface *xsurf;
};
static_assert(offsetof(StoreStaticModelDrawSurf,primDrawSurfPos)==0x8,"Store StoreStaticModelDrawSurf primDrawSurfPos");
static_assert(offsetof(StoreStaticModelDrawSurf,instCount)==0x10,"Store StoreStaticModelDrawSurf instCount");
static_assert(offsetof(StoreStaticModelDrawSurf,instIndices)==0x18,"Store StoreStaticModelDrawSurf instIndices");
static_assert(offsetof(StoreStaticModelDrawSurf,reflectionProbeTexture)==0x20,"Store StoreStaticModelDrawSurf reflectionProbeTexture");
static_assert(offsetof(StoreStaticModelDrawSurf,customSamplerFlags)==0x28,"Store StoreStaticModelDrawSurf customSamplerFlags");
static_assert(offsetof(StoreStaticModelDrawSurf,lightingOrigin)==0x2c,"Store StoreStaticModelDrawSurf lightingOrigin");
static_assert(offsetof(StoreStaticModelDrawSurf,cullDist)==0x38,"Store StoreStaticModelDrawSurf cullDist");
static_assert(offsetof(StoreStaticModelDrawSurf,viewInfoIndex)==0x3c,"Store StoreStaticModelDrawSurf viewInfoIndex");
static_assert(offsetof(StoreStaticModelDrawSurf,xsurf)==0x40,"Store StoreStaticModelDrawSurf xsurf");
static_assert(sizeof(StoreStaticModelDrawSurf)==0x48,"Store StoreStaticModelDrawSurf");

struct StoreBspSurfNode {
    srfTriangles_t tris;
    const Material *material;
    unsigned char lightmapIndex;
    unsigned char reflectionProbeIndex;
    unsigned char primaryLightIndex;
    unsigned char flags;
    float bounds[2][3];
    unsigned char pad[0xc];
};
static_assert(offsetof(StoreBspSurfNode,lightmapIndex)==0x38 && offsetof(StoreBspSurfNode,reflectionProbeIndex)==0x39 && offsetof(StoreBspSurfNode,bounds)==0x3C && sizeof(StoreBspSurfNode)==0x60,"Store StoreBspSurfNode");

struct BModelSurface {
    const GfxScaledPlacement *placement;
    const StoreBspSurfNode *surf;
    const ShaderConstantSet *shaderConstSet;
};
static_assert(offsetof(BModelSurface,surf)==0x8 && offsetof(BModelSurface,shaderConstSet)==0x10 && sizeof(BModelSurface)==0x18,"Store BModelSurface");

// GfxWorld's static surfaces and static-model instances (server GfxWorld.dpvs.surfaces and smodelDrawInsts), at their
// Store offsets, in the accessor style of r_rendercmds.h (GfxWorld isn't reconstructed yet).
struct GfxWorld;

struct StoreStaticModelDrawSurfList {
    unsigned int instCount;
    unsigned int pad;
    const StoreXSurface *xsurf;
    unsigned short instIndices[1];
};

void R_DrawTriangles(const StoreCmdBufContext *context,const StoreBspSurface *surface,const StoreBspTriRange *range);
void R_DrawStaticModelSurf(const StoreStaticModelDrawSurf *drawSurf,const StoreCmdBufContext *context);
void Store_SetStaticModelWorldMatrix(const GfxStaticModelDrawInst *smodelDrawInst,GfxCmdBufSourceState *source);

struct GfxTrianglesDrawStream {
    const unsigned int *primDrawSurfPos;
    unsigned int surfCount;
    unsigned int pad0;
    const unsigned short *surfList;
    const GfxTexture *reflectionProbeTexture;
    const GfxTexture *lightmapSecondaryTexture;
    unsigned int customSamplerFlags;
    unsigned int pad1;
    GfxTexture *whiteTexture;
    GfxCmdBufSourceState *sourceState;
    const StoreBspSurfNode *surfaces;
};
static_assert(offsetof(GfxTrianglesDrawStream,surfCount)==0x8,"Store GfxTrianglesDrawStream surfCount");
static_assert(offsetof(GfxTrianglesDrawStream,surfList)==0x10,"Store GfxTrianglesDrawStream surfList");
static_assert(offsetof(GfxTrianglesDrawStream,reflectionProbeTexture)==0x18,"Store GfxTrianglesDrawStream reflectionProbeTexture");
static_assert(offsetof(GfxTrianglesDrawStream,lightmapSecondaryTexture)==0x20,"Store GfxTrianglesDrawStream lightmapSecondaryTexture");
static_assert(offsetof(GfxTrianglesDrawStream,customSamplerFlags)==0x28,"Store GfxTrianglesDrawStream customSamplerFlags");
static_assert(offsetof(GfxTrianglesDrawStream,surfaces)==0x40,"Store GfxTrianglesDrawStream surfaces");

void R_DrawStaticModelDrawSurfNonOptimized(const StoreStaticModelDrawSurfList *list,const StoreCmdBufContext *context);
void R_SetStaticModelLightingConsts(unsigned short lightingHandle,unsigned char visibility,const GfxLightingSHQuantized *lightingSH,float *outLookup,float *outSh0,float *outSh1,float *outSh2);
void R_DrawStaticModelLitNoPrepass(StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context);
void R_DrawStaticModelLitLightmapVCNoPrepass(StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context);
void R_DrawStaticModelsLit(const StoreStaticModelDrawSurfList *primDrawSurfPos,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info);
void R_DrawStaticModels(const StoreStaticModelDrawSurfList *primDrawSurfPos,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info);
void R_DrawStaticModelsSkinnedDrawSurfLighting(const StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context);
void R_DrawStaticModelsSkinnedDrawSurf(const StoreStaticModelDrawSurfList *primDrawSurfPos,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info);
void R_DrawBspDrawSurfsLit(GfxTrianglesDrawStream *drawStream,GfxCmdBufState *state);
void R_DrawBspDrawSurfs(GfxTrianglesDrawStream *drawStream,GfxCmdBufState *state);
void R_EncodeLightingSH(const GfxLightingSH &lightingSH,GfxLightingSHQuantized *encodedLightingSH);
void R_SetModelLightingForSource(unsigned short handle,GfxCmdBufSourceState *source);
void R_ResetModelLighting();
unsigned int R_DrawXModelSurfLitInternal(const unsigned long long *__restrict drawSurfList,unsigned int drawSurfCount,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *__restrict info);
unsigned int R_DrawXModelSurfCameraInternal(const unsigned long long *__restrict drawSurfList,unsigned int drawSurfCount,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *__restrict info);
unsigned int R_DrawXModelSurfInternal(const unsigned long long *__restrict drawSurfList,unsigned int drawSurfCount,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *__restrict info);
void R_DrawXModelSkinnedUncached(const StoreCmdBufContext *context,const StoreXSurface *xsurf,const void *skinnedVert,int baseIndex,int triCount,int vertexCount);
void R_DrawXModelSkinnedModelSurf(const StoreCmdBufContext *context,const GfxModelSkinnedSurface *__restrict modelSurf);
unsigned int R_TessXModelSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessXModelRigidSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessCodeMeshList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessRopeMeshList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessGlassMeshList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessMarkMeshList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessParticleCloudList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessBModel(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessStaticModelRigidList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessStaticModelSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessTrianglesList(const GfxDrawSurfListArgs *listArgs);
unsigned int R_TessXModelRigidDrawSurfList(const GfxDrawSurfListArgs *listArgs);
void R_WarnOncePerFrame(int warningType,...);
struct CustomCodeConstantMapping {
    unsigned short cbuffer;
    unsigned short dest;
    MaterialArgumentCodeConst codeConst;
};
static_assert(offsetof(CustomCodeConstantMapping,dest)==0x2 && offsetof(CustomCodeConstantMapping,codeConst)==0x4 && sizeof(CustomCodeConstantMapping)==0x8,"Store CustomCodeConstantMapping");

void RB_SetIdentity();
void RB_SetTessTechnique(const Material *material,unsigned char techType);
void RB_EndTessSurface();
void TessQuad(unsigned short v0,unsigned short v1,unsigned short v2,unsigned short v3);
void RB_DrawStretchPic(const Material *material,float x,float y,float w,float h,float s0,float t0,float s1,float t1,unsigned int color);
void RB_DrawStretchPicW(const Material *material,float x,float y,float w0,float w,float h,float s0,float t0,float s1,float t1,unsigned int color);
void RB_DrawStretchPicFlipST(const Material *material,float x,float y,float w,float h,float s0,float t0,float s1,float t1,unsigned int color);
void RB_DrawFullScreenColoredQuad(const Material *material,float s0,float t0,float s1,float t1,unsigned int color);
void RB_FullScreenColoredFilter(const Material *material,unsigned int color);
void RB_FullScreenFilterWithFlag(const Material *material,unsigned char flag);
void RB_StretchPicCmd(GfxRenderCommandExecState *execState);
void RB_StretchPicCmdFlipST(GfxRenderCommandExecState *execState);
void RB_DrawFullScreenColoredQuadCmd(GfxRenderCommandExecState *execState);
void RB_ConstantSetCmd(GfxRenderCommandExecState *execState);
void RB_ClearScreenCmd(GfxRenderCommandExecState *execState);
void RB_SaveScreenCmd(GfxRenderCommandExecState *execState);
void RB_SetCustomConstantCmd(GfxRenderCommandExecState *execState);
void RB_SetMaterialColorCmd(GfxRenderCommandExecState *execState);
void RB_BeginViewCmd(GfxRenderCommandExecState *execState);
void RB_SetViewportCmd(GfxRenderCommandExecState *execState);
void RB_SetScissorCmd(GfxRenderCommandExecState *execState);
void RB_ResolveCompositeCmd(GfxRenderCommandExecState *execState);
void RB_ProjectionSetCmd(GfxRenderCommandExecState *execState);
unsigned int R_RenderDrawSurfBspListMaterial(const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info,unsigned int firstDrawSurfIndex);
unsigned int R_RenderDrawSurfListMaterial(const GfxDrawSurfListArgs *listArgs);
void R_DrawSurfs(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info);
void R_DrawSurfsBsp(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info);
void R_DrawSurfsStaticModel(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info);
void R_HW_SetDepthStencilState(GfxCmdBufState *state,unsigned int stateBits1,unsigned char stencilRef,unsigned char stencilMask);
void RB_DrawFullSceneTri(const Material *material);
void RB_DrawSW4Quads(const Material *material,int quadCount);
void RB_DrawStretchPicRotate(const Material *material,float x,float y,float w0,float width,float height,float s0,float t0,float s1,float t1,float sinAngle,float cosAngle,unsigned int color);
void RB_Filter(const Material *material,const GfxViewInfo *viewInfo);
void RB_SplitScreenFilter(const Material *material,const GfxViewInfo *viewInfo);
void R_ResolveFloatZ(const StoreCmdBufContext *context);
void RB_StretchPicRotateXYCmd(GfxRenderCommandExecState *execState);
void RB_StretchPicRotateSTCmd(GfxRenderCommandExecState *execState);
void RB_DrawQuadPicCmd(GfxRenderCommandExecState *execState);
void RB_DrawQuadList2DCmd(GfxRenderCommandExecState *execState);
void RB_SetUIStencilState(bool stencilWrite,unsigned char stencilIndex,unsigned int *origStateBits);
void RB_DrawUIQuadsInternal(bool stencilWrite,unsigned char stencilIndex,bool isUI3D,int quadCount,const float (*xyz)[3],const float (*st)[2],const unsigned int *color);
void RB_DrawEmblemLayer(GfxRenderCommandExecState *execState);
void RB_StretchCompositeCmd(GfxRenderCommandExecState *execState);
void RB_DrawFramedCmd(GfxRenderCommandExecState *execState);
void RB_DrawPoints2D(const GfxCmdDrawPoints *cmd);
void RB_DrawPoints3D(const GfxCmdDrawPoints *cmd);
void RB_DrawPointsCmd(GfxRenderCommandExecState *execState);
void RB_DrawLines2D(int count,int width,const GfxPointVertex *verts);
void RB_DrawLines3D(int count,int width,const GfxPointVertex *verts,bool depthTest);
void RB_DrawLinesCmd(GfxRenderCommandExecState *execState);
void RB_DrawTriangles_Internal(const Material *material,unsigned char techType,short indexCount,const unsigned short *indices,short vertexCount,const float (*xyzw)[4],const float (*normal)[3],const unsigned int *color,const float (*st)[2]);
void RB_DrawUIQuadsCmd(GfxRenderCommandExecState *execState);
void RB_DrawUIQuadsReplaceImageCmd(GfxRenderCommandExecState *execState);
void RB_DrawUITrianglesCmd(GfxRenderCommandExecState *execState);
void RB_DrawTrianglesCmd(GfxRenderCommandExecState *execState);

struct StoreStateTreeNode {
    StoreStateTreeNode *left;
    StoreStateTreeNode *parent;
    StoreStateTreeNode *right;
    char color;
    char isNil;
    unsigned char pad[6];
    unsigned long long key;
    void *value;
};
static_assert(offsetof(StoreStateTreeNode,isNil)==0x19 && offsetof(StoreStateTreeNode,key)==0x20 && offsetof(StoreStateTreeNode,value)==0x28 && sizeof(StoreStateTreeNode)==0x30,"Store StoreStateTreeNode");

struct StoreStateTree {
    void *head;
    __SIZE_TYPE__ size;
};
static_assert(sizeof(StoreStateTree)==0x10,"Store StoreStateTree");

struct Picmip {
    unsigned char platform[2];
};
static_assert(sizeof(Picmip)==0x2,"Store Picmip");

struct CardMemory {
    int platform[2];
};
static_assert(sizeof(CardMemory)==0x8,"Store CardMemory");

struct GfxImage {
    GfxTexture texture;
    unsigned char mapType;
    unsigned char semantic;
    unsigned char category;
    bool delayLoadPixels;
    Picmip picmip;
    bool noPicmip;
    unsigned char track;
    CardMemory cardMemory;
    unsigned short width;
    unsigned short height;
    unsigned short depth;
    unsigned char levelCount;
    unsigned char streaming;
    unsigned int baseSize;
    unsigned int pad0;
    unsigned char *pixels;
    unsigned char streamedParts[0x18];
    unsigned char streamedPartCount;
    unsigned char pad1[3];
    unsigned int loadedSize;
    unsigned char skippedMipLevels;
    unsigned char pad2[7];
    const char *name;
    unsigned int hash;
    unsigned int pad3;
};
static_assert(offsetof(GfxImage,mapType)==0x8 && offsetof(GfxImage,semantic)==0x9 && offsetof(GfxImage,delayLoadPixels)==0xb && offsetof(GfxImage,picmip)==0xc && offsetof(GfxImage,noPicmip)==0xe && offsetof(GfxImage,cardMemory)==0x10 && offsetof(GfxImage,width)==0x18 && offsetof(GfxImage,depth)==0x1c && offsetof(GfxImage,name)==0x58 && sizeof(GfxImage)==0x68,"Store GfxImage");

struct GfxShaderConstantBlock {
    unsigned int count;
    unsigned short dest[32];
    unsigned int pad;
    const float *value[32];
};
static_assert(offsetof(GfxShaderConstantBlock,dest)==0x4 && offsetof(GfxShaderConstantBlock,value)==0x48 && sizeof(GfxShaderConstantBlock)==0x148,"Store GfxShaderConstantBlock");

struct GfxWorkerData {
    int cmdBufValid[33];
    unsigned int pad;
    GfxCmdBuf cmdBuf[33];
    jqBatchGroup cmdBufBatchGroup[33];
};
static_assert(offsetof(GfxWorkerData,cmdBuf)==0x88 && offsetof(GfxWorkerData,cmdBufBatchGroup)==0x3a0 && sizeof(GfxWorkerData)==0x4a8,"Store GfxWorkerData");

struct DrawLitWorkerCmd {
    const GfxBackEndData *data;
    GfxWorkerData *workerData;
    GfxViewInfo *viewInfo;
    const GfxDrawSurfListInfo *drawList;
    unsigned char cmdBufPartitionIndex;
    unsigned char cmdBufPartitionCount;
    unsigned char cmdBufType;
    unsigned char drawListType;
    unsigned int pad;
};
static_assert(offsetof(DrawLitWorkerCmd,workerData)==0x8 && offsetof(DrawLitWorkerCmd,viewInfo)==0x10 && offsetof(DrawLitWorkerCmd,cmdBufPartitionIndex)==0x20 && offsetof(DrawLitWorkerCmd,drawListType)==0x23 && sizeof(DrawLitWorkerCmd)==0x28,"Store DrawLitWorkerCmd");

void Store_StateTreeErase(void *tree,void *headRef,StoreStateTreeNode *rootNode);
void Store_ReleaseStateObjects();
void R_DrawSonarCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawLit(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType);
void R_DrawLitBsp(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType);
void R_DrawLitStaticModel(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType);
void R_DrawSonar(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf);
void R_DrawLitQuasiOpaqueCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawLitQuasiOpaque(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf);
void R_DrawTransCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawTransInternal(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int afterPostFX);
void R_DrawTrans(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf);
void R_DrawTransPostFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf);
void R_DrawViewModelTransCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawViewModelTrans(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf);
void R_PostBlurCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawPostBlur(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,unsigned char renderTargetId);
void R_DrawLitCmd(DrawLitWorkerCmd *cmd);
void R_DrawLitBspCmd(DrawLitWorkerCmd *cmd);
template <int ListType,int Resolve,int WorkerCount>
void R_DrawLitCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
template <int ListType,int Resolve,int WorkerCount>
void R_DrawLitBspCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
template <int ListType,int Resolve,int WorkerCount>
void R_DrawLitStaticModelCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawEmissiveOpaqueCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawEmissiveOpaque(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf);
void R_DrawEmissiveFXCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawEmissiveFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType,int workerCount,unsigned char renderTargetId);
void R_DrawEmissiveFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf);
void R_DrawViewmodelFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf);
void Image_GetPicmip(const GfxImage *image,Picmip *picmip);
void R_GetPixelLiteralConsts(const Material *mtl,const MaterialPass *pass,GfxShaderConstantBlock *pixelLiteralConsts);
int R_ComparePixelConsts(const Material *const *mtl,const MaterialPass *const *pass);
unsigned int R_DrawSurfStandardPrepassSortKey(const Material *material);
int Material_CompareBySortKeyAndTechnique(const Material *mtl0,const Material *mtl1,const MaterialTechniqueSet **techSet,const MaterialTechnique **techniqueLit,const MaterialTechnique **techniqueEmissive);
bool Material_Compare(const Material *mtl0,const Material *mtl1);

struct GfxFog {
    int startTime;
    int finishTime;
    float color[4];
    float fogStart;
    float density;
    float heightDensity;
    float baseHeight;
    float sunFogColor[4];
    float sunFogDir[3];
    float sunFogStartAng;
    float sunFogEndAng;
    float maxDensity;
};
static_assert(offsetof(GfxFog,color)==0x8 && offsetof(GfxFog,density)==0x1c && offsetof(GfxFog,maxDensity)==0x4c && sizeof(GfxFog)==0x50,"Store GfxFog");

struct GfxClientFog {
    GfxFog settings[6];
    int index;
};
static_assert(offsetof(GfxClientFog,index)==0x1e0 && sizeof(GfxClientFog)==0x1e4,"Store GfxClientFog");

struct GfxLodRamp {
    float scale;
    float bias;
    float appliedInvScale;
};
static_assert(sizeof(GfxLodRamp)==0xc,"Store GfxLodRamp");

struct ExtraCamLodInfo {
    float pos[4][3];
    unsigned int posValidBits;
};
static_assert(offsetof(ExtraCamLodInfo,posValidBits)==0x30 && sizeof(ExtraCamLodInfo)==0x34,"Store ExtraCamLodInfo");

struct GfxLodParms {
    float origin[3];
    GfxLodRamp ramp[2];
    GfxLodRamp rampExtracam[2];
    ExtraCamLodInfo extracamLod;
};
static_assert(offsetof(GfxLodParms,extracamLod)==0x3c && sizeof(GfxLodParms)==0x70,"Store GfxLodParms");

struct GfxStaticModelId {
    unsigned short surfType;
    unsigned short objectId;
};
static_assert(sizeof(GfxStaticModelId)==0x4,"Store GfxStaticModelId");

#include "xanim/xmodel_store.h"

// The server PDB's GfxScene up to the draw surface lists (the same offsets on x64: a GfxDrawSurf is 8 bytes), then
// the three lists that follow drawSurfs, 200 bytes later than on the server for the 50 wider pointers.
struct GfxBrushModel;
union GfxEntCellRefInfo {
    float radius;
    GfxBrushModel *bmodel;
};
struct GfxSceneDpvs {
    int localClientNum;
    unsigned char *entVisData[7];
    unsigned short *sceneXModelIndex;
    unsigned short *sceneDObjIndex;
    GfxEntCellRefInfo *entInfo[4];
};
static_assert(offsetof(GfxSceneDpvs, entVisData) == 8 && offsetof(GfxSceneDpvs, sceneXModelIndex) == 0x40 &&
              offsetof(GfxSceneDpvs, sceneDObjIndex) == 0x48 && offsetof(GfxSceneDpvs, entInfo) == 0x50,
              "Store GfxSceneDpvs");

struct GfxScene {
    unsigned long long bspDrawSurfs[4608];
    unsigned long long smodelDrawSurfsLight[4608];
    unsigned long long entDrawSurfsLight[4608];
    unsigned long long smodelDrawSurfsLightMapOpaque[3584];
    unsigned long long bspDrawSurfsLightMap[3584];
    unsigned long long entDrawSurfsLightMapOpaque[3584];
    unsigned long long depthHackCameraDrawSurfs[512];
    unsigned long long codemeshDrawSurfsLight[1024];
    unsigned long long entDrawSurfsSonar[512];
    unsigned long long bspDrawSurfsLitTrans[512];
    unsigned long long smodelDrawSurfsLitTrans[512];
    unsigned long long entDrawSurfsLitTrans[1024];
    unsigned long long smodelDrawSurfsLitQuasiOpaque[2048];
    unsigned long long entDrawSurfsLitQuasiOpaque[512];
    unsigned long long bspDrawSurfsEmissiveOpaque[1024];
    unsigned long long smodelDrawSurfsEmissiveOpaque[1024];
    unsigned long long entDrawSurfsEmissiveOpaque[1024];
    unsigned long long bspDrawSurfsEmissiveTrans[1024];
    unsigned long long smodelDrawSurfsEmissiveTrans[1024];
    unsigned long long entDrawSurfsEmissiveTrans[1024];
    unsigned long long fxDrawSurfsEmissive[8192];
    unsigned long long fxDrawSurfsEmissiveAuto[8192];
    unsigned long long fxDrawSurfsEmissiveDecal[8192];
    unsigned long long fxDrawSurfsEmissiveViewmodel[512];
    unsigned long long fxDrawSurfsEmissiveSuperflare[64];
    unsigned long long smodelDrawSurfsEmissiveFX[512];
    unsigned long long entDrawSurfsEmissiveFX[512];
    unsigned long long bspSunShadowDrawSurfs0[4096];
    unsigned long long smodelSunShadowDrawSurfs0[4096];
    unsigned long long entSunShadowDrawSurfs0[4096];
    unsigned long long codemeshSunShadowDrawSurfs0[512];
    unsigned long long bspSunShadowDrawSurfs1[8192];
    unsigned long long smodelSunShadowDrawSurfs1[8192];
    unsigned long long entSunShadowDrawSurfs1[8192];
    unsigned long long codemeshSunShadowDrawSurfs1[512];
    unsigned long long bspSpotShadowDrawSurfs0[1024];
    unsigned long long smodelSpotShadowDrawSurfs0[1024];
    unsigned long long entSpotShadowDrawSurfs0[1024];
    unsigned long long bspSpotShadowDrawSurfs1[1024];
    unsigned long long smodelSpotShadowDrawSurfs1[1024];
    unsigned long long entSpotShadowDrawSurfs1[1024];
    unsigned long long bspSpotShadowDrawSurfs2[1024];
    unsigned long long smodelSpotShadowDrawSurfs2[1024];
    unsigned long long entSpotShadowDrawSurfs2[1024];
    unsigned long long bspSpotShadowDrawSurfs3[1024];
    unsigned long long smodelSpotShadowDrawSurfs3[1024];
    unsigned long long entSpotShadowDrawSurfs3[1024];
    unsigned char shadowableLightIsUsed[255];
    unsigned char pad_de2ff;
    unsigned char cachedShadowableLightIsUsed[4][255];
    bool invalidateShadowableLightCache;
    unsigned char pad_de6fd[3];
    unsigned char cachedVisibleLights[4][4][0x160];  // GfxLight (16-byte aligned there)
    int cachedVisibleLightCounts[4];
    int maxDrawSurfCount[50];
    volatile int drawSurfCount[50];
    unsigned long long *drawSurfs[50];
    unsigned long long fxDrawSurfsLight[8192];
    unsigned long long fxDrawSurfsLightAuto[8192];
    unsigned long long fxDrawSurfsLightDecal[8192];
    unsigned char pad110030[0x14];
    volatile int addedLightCount;
    unsigned char pad110048[8];
    GfxLight addedLight[32];
    bool isAddedLightCulled[32];
    float dynamicSpotLightNearPlaneOffset;
    float dynamicSpotLightPlanes[6][4];
    unsigned char pad112CD4[0x179548-0x112CD4];
    GfxSceneDpvs dpvs;
};
static_assert(offsetof(GfxScene, addedLightCount) == 0x110044 && offsetof(GfxScene, addedLight) == 0x110050 &&
              offsetof(GfxScene, isAddedLightCulled) == 0x112C50 &&
              offsetof(GfxScene, dynamicSpotLightNearPlaneOffset) == 0x112C70, "Store scene added lights");
static_assert(offsetof(GfxScene, shadowableLightIsUsed) == 0xDE200 &&
              offsetof(GfxScene, dynamicSpotLightPlanes) == 0x112C74, "Store scene light visibility");
static_assert(offsetof(GfxScene, dpvs) == 0x179548, "Store GfxScene dpvs");
static_assert(offsetof(GfxScene,maxDrawSurfCount)==0xdfd10 && offsetof(GfxScene,drawSurfCount)==0xdfdd8 && offsetof(GfxScene,drawSurfs)==0xdfea0,"Store GfxScene");
static_assert(offsetof(GfxScene,bspSunShadowDrawSurfs0)==0x7c200 && offsetof(GfxScene,invalidateShadowableLightCache)==0xde6fc && offsetof(GfxScene,fxDrawSurfsLight)==0xe0030 && offsetof(GfxScene,fxDrawSurfsLightDecal)==0x100030,"Store GfxScene lists");

struct DpvsPlane {
    float coeffs[4];
    unsigned char side[3];
    unsigned char pad;
};
static_assert(sizeof(DpvsPlane)==0x14,"Store DpvsPlane");

struct DpvsClipPlanes {
    DpvsPlane planes[16];
    unsigned int count;
};
static_assert(offsetof(DpvsClipPlanes,count)==0x140 && sizeof(DpvsClipPlanes)==0x144,"Store DpvsClipPlanes");

static_assert(offsetof(GfxSpotShadow,renderTargetId)==0x1b0 && offsetof(GfxSpotShadow,viewport)==0x1b4 && offsetof(GfxSpotShadow,clearScreen)==0x1e0 && sizeof(GfxSpotShadow)==0x1f0,"Store GfxSpotShadow");

struct GfxSunShadowPartition {
    GfxViewParms shadowViewParms;
    int partitionIndex;
    GfxViewport viewport;
    unsigned char boundingPoly[0x7c];
};
static_assert(offsetof(GfxSunShadowPartition,partitionIndex)==0x150 && offsetof(GfxSunShadowPartition,viewport)==0x154 && sizeof(GfxSunShadowPartition)==0x1e0,"Store GfxSunShadowPartition");
struct GfxSunShadow {
    GfxMatrix lookupMatrix;
    GfxSunShadowProjection sunProj;
    int sunShadowCount;
    unsigned char pad_a4[0xc];
    GfxSunShadowPartition partition[2];
};
static_assert(offsetof(GfxSunShadow,sunProj)==0x40 && offsetof(GfxSunShadow,sunShadowCount)==0xa0 && offsetof(GfxSunShadow,partition)==0xb0 && sizeof(GfxSunShadow)==0x470,"Store GfxSunShadow");

struct sunflare_t {
    bool hasValidData;
    unsigned char pad0[7];
    Material *spriteMaterial;
    Material *flareMaterial;
    float spriteSize;
    float flareMinSize;
    float flareMinDot;
    float flareMaxSize;
    float flareMaxDot;
    float flareMaxAlpha;
    int flareFadeInTime;
    int flareFadeOutTime;
    float blindMinDot;
    float blindMaxDot;
    float blindMaxDarken;
    int blindFadeInTime;
    int blindFadeOutTime;
    float glareMinDot;
    float glareMaxDot;
    float glareMaxLighten;
    int glareFadeInTime;
    int glareFadeOutTime;
    float sunFxPosition[3];
};
static_assert(offsetof(sunflare_t,flareMaterial)==0x10 && offsetof(sunflare_t,flareMinSize)==0x1c && offsetof(sunflare_t,blindMinDot)==0x38 && offsetof(sunflare_t,glareMinDot)==0x4c && offsetof(sunflare_t,sunFxPosition)==0x60,"Store sunflare_t");
// The server's GfxWorld in the Store's x64 layout (tools/assets/layout.py, which loads whole Store maps with it)
struct GfxBrushModel;
struct GfxAabbTree;
struct GfxPortal;
#ifdef T6_DB_WORLD_LAYOUT
struct GfxCell;
#else
struct GfxCell {
    float mins[3];
    float maxs[3];
    int aabbTreeCount;
    GfxAabbTree *aabbTree;
    int portalCount;
    GfxPortal *portals;
    unsigned char reflectionProbeCount;
    unsigned char *reflectionProbes;
};
static_assert(offsetof(GfxCell, aabbTree) == 0x20 && offsetof(GfxCell, portalCount) == 0x28 && offsetof(GfxCell, portals) == 0x30 &&
              offsetof(GfxCell, reflectionProbeCount) == 0x38 && offsetof(GfxCell, reflectionProbes) == 0x40 &&
              sizeof(GfxCell) == 0x48, "Store GfxCell");

struct cplane_s {
    float normal[3];
    float dist;
    unsigned char type;
    unsigned char signbits;
    unsigned char pad[2];
};
static_assert(offsetof(cplane_s, dist) == 0xC && sizeof(cplane_s) == 0x14, "Store cplane_s");

// Store prefix distinguishes the full layout from DynEntity's local cellCount-only view.
struct StoreGfxWorldDpvsPlanes {
    int cellCount;
    cplane_s *planes;
    unsigned short *nodes;
    unsigned int *sceneEntCellBits;
};
static_assert(offsetof(StoreGfxWorldDpvsPlanes, cellCount) == 0 &&
              offsetof(StoreGfxWorldDpvsPlanes, planes) == 8 && offsetof(StoreGfxWorldDpvsPlanes, nodes) == 0x10 &&
              sizeof(StoreGfxWorldDpvsPlanes) == 0x20, "StoreGfxWorldDpvsPlanes");
#endif
struct BModelDrawInfo
{
    unsigned short surfId;
};
struct GfxDrawSurf
{
    unsigned long long packed;
};
static_assert(sizeof(GfxDrawSurf) == 8, "Store GfxDrawSurf");
struct GfxExposureVolume;
struct GfxHeroLight;
struct GfxHeroLightTree;
struct GfxImage;
struct GfxLight;
struct GfxLightCorona;
struct GfxLightRegion;
struct GfxLutVolume;
struct GfxOutdoorBounds;
struct GfxSceneDynBrush;
struct GfxSceneDynModel;
#ifdef T6_DB_WORLD_LAYOUT
struct GfxShadowGeometry;
#else
struct GfxShadowGeometry {
    unsigned short surfaceCount;
    unsigned short smodelCount;
    unsigned short *sortedSurfIndex;
    unsigned short *smodelIndex;
};
static_assert(offsetof(GfxShadowGeometry, sortedSurfIndex) == 8 && offsetof(GfxShadowGeometry, smodelIndex) == 0x10 &&
              sizeof(GfxShadowGeometry) == 0x18, "Store GfxShadowGeometry");
#endif
struct GfxShadowMapVolume;
struct GfxStaticModelDrawInst;
struct GfxStaticModelInst;
struct GfxSurface;
struct GfxVolumePlane;
struct GfxWorldFogModifierVolume;
struct GfxWorldFogVolume;
struct Material;
struct MaterialMemory;
struct Occluder;
struct SSkinInstance;
struct GfxWorldDpvsStatic {
    unsigned int smodelCount;
    unsigned int staticSurfaceCount;
    unsigned int litSurfsBegin;
    unsigned int litSurfsEnd;
    unsigned int litTransSurfsBegin;
    unsigned int litTransSurfsEnd;
    unsigned int emissiveOpaqueSurfsBegin;
    unsigned int emissiveOpaqueSurfsEnd;
    unsigned int emissiveTransSurfsBegin;
    unsigned int emissiveTransSurfsEnd;
    unsigned int smodelVisDataCount;
    unsigned int surfaceVisDataCount;
    unsigned char *smodelVisData[3];
    unsigned char *surfaceVisData[3];
    unsigned char *smodelVisDataCameraSaved;
    unsigned char *surfaceVisDataCameraSaved;
    unsigned short *sortedSurfIndex;
    GfxStaticModelInst *smodelInsts;
    StoreBspSurfNode *surfaces;  // GfxSurface (StoreBspSurfNode is the reconstruction's name for it)
    GfxStaticModelDrawInst *smodelDrawInsts;
    GfxDrawSurf *surfaceMaterials;
    unsigned char *surfaceCastsSunShadow;
    unsigned char *surfaceCastsShadow;
    unsigned char *smodelCastsShadow;
    int usageCount;
    unsigned char pad_b4[0x4];
};
static_assert(offsetof(GfxWorldDpvsStatic,smodelCount)==0x0 && offsetof(GfxWorldDpvsStatic,staticSurfaceCount)==0x4 && offsetof(GfxWorldDpvsStatic,litSurfsBegin)==0x8 && offsetof(GfxWorldDpvsStatic,litSurfsEnd)==0xc,"Store GfxWorldDpvsStatic");
static_assert(offsetof(GfxWorldDpvsStatic,litTransSurfsBegin)==0x10 && offsetof(GfxWorldDpvsStatic,litTransSurfsEnd)==0x14 && offsetof(GfxWorldDpvsStatic,emissiveOpaqueSurfsBegin)==0x18 && offsetof(GfxWorldDpvsStatic,emissiveOpaqueSurfsEnd)==0x1c,"Store GfxWorldDpvsStatic");
static_assert(offsetof(GfxWorldDpvsStatic,emissiveTransSurfsBegin)==0x20 && offsetof(GfxWorldDpvsStatic,emissiveTransSurfsEnd)==0x24 && offsetof(GfxWorldDpvsStatic,smodelVisDataCount)==0x28 && offsetof(GfxWorldDpvsStatic,surfaceVisDataCount)==0x2c,"Store GfxWorldDpvsStatic");
static_assert(offsetof(GfxWorldDpvsStatic,smodelVisData)==0x30 && offsetof(GfxWorldDpvsStatic,surfaceVisData)==0x48 && offsetof(GfxWorldDpvsStatic,smodelVisDataCameraSaved)==0x60 && offsetof(GfxWorldDpvsStatic,surfaceVisDataCameraSaved)==0x68,"Store GfxWorldDpvsStatic");
static_assert(offsetof(GfxWorldDpvsStatic,sortedSurfIndex)==0x70 && offsetof(GfxWorldDpvsStatic,smodelInsts)==0x78 && offsetof(GfxWorldDpvsStatic,surfaces)==0x80 && offsetof(GfxWorldDpvsStatic,smodelDrawInsts)==0x88,"Store GfxWorldDpvsStatic");
static_assert(offsetof(GfxWorldDpvsStatic,surfaceMaterials)==0x90 && offsetof(GfxWorldDpvsStatic,surfaceCastsSunShadow)==0x98 && offsetof(GfxWorldDpvsStatic,surfaceCastsShadow)==0xa0 && offsetof(GfxWorldDpvsStatic,smodelCastsShadow)==0xa8,"Store GfxWorldDpvsStatic");
static_assert(offsetof(GfxWorldDpvsStatic,usageCount)==0xb0,"Store GfxWorldDpvsStatic");
static_assert(sizeof(GfxWorldDpvsStatic)==0xb8,"Store GfxWorldDpvsStatic");
struct GfxBrushModelWritable {
    float mins[3];
    float padding1;
    float maxs[3];
    float padding2;
};
struct GfxBrushModel {
    GfxBrushModelWritable writable;
    float bounds[2][3];
    unsigned int surfaceCount;
    unsigned int startSurfIndex;
};
static_assert(offsetof(GfxBrushModel,surfaceCount)==0x38 && sizeof(GfxBrushModel)==0x40,"Store GfxBrushModel");
#ifndef T6_DB_WORLD_LAYOUT
struct GfxLightGridEntry {
    unsigned short colorsIndex;
    unsigned char primaryLightIndex;
    unsigned char visibility;
};
static_assert(sizeof(GfxLightGridEntry) == 4, "Store GfxLightGridEntry");
struct GfxCompressedLightGridColors {
    unsigned char rgb[56][3];
};
struct GfxCompressedLightGridCoeffs {
    unsigned short coeffs[9][3];
};
static_assert(sizeof(GfxCompressedLightGridColors) == 0xA8 && sizeof(GfxCompressedLightGridCoeffs) == 0x36,
              "Store compressed light grid samples");
struct GfxSkyGridVolume {
    float mins[3];
    float maxs[3];
    float lightingOrigin[3];
    unsigned short colorsIndex;
    unsigned char primaryLightIndex;
    unsigned char visibility;
};
static_assert(offsetof(GfxSkyGridVolume, colorsIndex) == 0x24 && sizeof(GfxSkyGridVolume) == 0x28,
              "Store GfxSkyGridVolume");
struct GfxLightGrid {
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
static_assert(offsetof(GfxLightGrid, rowDataStart) == 0x20 && offsetof(GfxLightGrid, rawRowData) == 0x30 &&
              offsetof(GfxLightGrid, entries) == 0x40 && offsetof(GfxLightGrid, colors) == 0x50 &&
              offsetof(GfxLightGrid, coeffs) == 0x60 && offsetof(GfxLightGrid, skyGridVolumes) == 0x70 &&
              sizeof(GfxLightGrid) == 0x78, "Store GfxLightGrid");
#endif
enum GfxModelLightExtrapolation {
    GFX_MODELLIGHT_EXTRAPOLATE = 0,
    GFX_MODELLIGHT_SHOW_MISSING = 1
};
struct GfxWorldSun {
    unsigned int control;
    float angles[3];
    float ambientColor[4];
    float sunCd[4];
    float sunCs[4];
    float skyColor[4];
    float exposure;
};
struct SunLightParseParams {
    char name[64];
    GfxWorldSun initWorldSun[1];
    float fogTransitionTime;
    unsigned char initWorldFog[0x40];  // GfxWorldFog[1]
};
static_assert(offsetof(GfxWorldSun, sunCd) == 0x20 && sizeof(GfxWorldSun) == 0x54 &&
              offsetof(SunLightParseParams, initWorldSun) == 0x40 && sizeof(SunLightParseParams) == 0xD8,
              "Store SunLightParseParams");
struct GfxWorld {
    char *name;
    char *baseName;
    int planeCount;
    int nodeCount;
    int surfaceCount;
    unsigned char pad_1c[0x4];
    unsigned char streamInfo[0x20];  // GfxWorldStreamInfo
    char *skyBoxModel;
    SunLightParseParams sunParse;
    GfxLight *sunLight;
    unsigned int sunPrimaryLightIndex;
    unsigned int primaryLightCount;
    unsigned int coronaCount;
    unsigned char pad_134[0x4];
    GfxLightCorona *coronas;
    unsigned int shadowMapVolumeCount;
    unsigned char pad_144[0x4];
    GfxShadowMapVolume *shadowMapVolumes;
    unsigned int shadowMapVolumePlaneCount;
    unsigned char pad_154[0x4];
    GfxVolumePlane *shadowMapVolumePlanes;
    unsigned int exposureVolumeCount;
    unsigned char pad_164[0x4];
    GfxExposureVolume *exposureVolumes;
    unsigned int exposureVolumePlaneCount;
    unsigned char pad_174[0x4];
    GfxVolumePlane *exposureVolumePlanes;
    unsigned int worldFogVolumeCount;
    unsigned char pad_184[0x4];
    GfxWorldFogVolume *worldFogVolumes;
    unsigned int worldFogVolumePlaneCount;
    unsigned char pad_194[0x4];
    GfxVolumePlane *worldFogVolumePlanes;
    unsigned int worldFogModifierVolumeCount;
    unsigned char pad_1a4[0x4];
    GfxWorldFogModifierVolume *worldFogModifierVolumes;
    unsigned int worldFogModifierVolumePlaneCount;
    unsigned char pad_1b4[0x4];
    GfxVolumePlane *worldFogModifierVolumePlanes;
    unsigned int lutVolumeCount;
    unsigned char pad_1c4[0x4];
    GfxLutVolume *lutVolumes;
    unsigned int lutVolumePlaneCount;
    unsigned char pad_1d4[0x4];
    GfxVolumePlane *lutVolumePlanes;
    unsigned char skyDynIntensity[0x10];  // GfxSkyDynamicIntensity
#ifdef T6_DB_WORLD_LAYOUT
    alignas(8) unsigned char dpvsPlanes[0x20];
#else
    StoreGfxWorldDpvsPlanes dpvsPlanes;
#endif
    int cellBitsCount;
    unsigned char pad_214[0x4];
    GfxCell *cells;
    GfxWorldDraw draw;
#ifdef T6_DB_WORLD_LAYOUT
    alignas(8) unsigned char lightGrid[0x78];
#else
    GfxLightGrid lightGrid;
#endif
    int modelCount;
    unsigned char pad_31c[0x4];
    GfxBrushModel *models;
    unsigned char mins[0xc];  // vec3_t
    unsigned char maxs[0xc];  // vec3_t
    unsigned int checksum;
    int materialMemoryCount;
    MaterialMemory *materialMemory;
    sunflare_t sun;
    unsigned char outdoorLookupMatrix[0x40];  // vec4_t
    GfxImage *outdoorImage;
    unsigned int *cellCasterBits;
    GfxSceneDynModel *sceneDynModel;
    GfxSceneDynBrush *sceneDynBrush;
    unsigned int *primaryLightEntityShadowVis;
    unsigned int *primaryLightDynEntShadowVis[2];
    unsigned int numSiegeSkinInsts;
    unsigned char pad_43c[0x4];
    SSkinInstance *siegeSkinInsts;
    GfxShadowGeometry *shadowGeom;
    GfxLightRegion *lightRegion;
    GfxWorldDpvsStatic dpvs;
    unsigned char dpvsDyn[0x58];  // GfxWorldDpvsDynamic
    float waterDirection;
    unsigned char pad_56c[0x4];
    unsigned char waterBuffers[0x20];  // GfxWaterBuffer
    Material *waterMaterial;
    Material *coronaMaterial;
    Material *ropeMaterial;
    Material *lutMaterial;
    unsigned int numOccluders;
    unsigned char pad_5b4[0x4];
    Occluder *occluders;
    unsigned int numOutdoorBounds;
    unsigned char pad_5c4[0x4];
    GfxOutdoorBounds *outdoorBounds;
    unsigned int heroLightCount;
    unsigned int heroLightTreeCount;
    GfxHeroLight *heroLights;
    GfxHeroLightTree *heroLightTree;
    unsigned int lightingFlags;
    int lightingQuality;
};
static_assert(offsetof(GfxWorld,name)==0x0 && offsetof(GfxWorld,baseName)==0x8 && offsetof(GfxWorld,planeCount)==0x10 && offsetof(GfxWorld,nodeCount)==0x14,"Store GfxWorld");
static_assert(offsetof(GfxWorld,surfaceCount)==0x18 && offsetof(GfxWorld,streamInfo)==0x20 && offsetof(GfxWorld,skyBoxModel)==0x40 && offsetof(GfxWorld,sunParse)==0x48,"Store GfxWorld");
static_assert(offsetof(GfxWorld,sunLight)==0x120 && offsetof(GfxWorld,sunPrimaryLightIndex)==0x128 && offsetof(GfxWorld,primaryLightCount)==0x12c && offsetof(GfxWorld,coronaCount)==0x130,"Store GfxWorld");
static_assert(offsetof(GfxWorld,coronas)==0x138 && offsetof(GfxWorld,shadowMapVolumeCount)==0x140 && offsetof(GfxWorld,shadowMapVolumes)==0x148 && offsetof(GfxWorld,shadowMapVolumePlaneCount)==0x150,"Store GfxWorld");
static_assert(offsetof(GfxWorld,shadowMapVolumePlanes)==0x158 && offsetof(GfxWorld,exposureVolumeCount)==0x160 && offsetof(GfxWorld,exposureVolumes)==0x168 && offsetof(GfxWorld,exposureVolumePlaneCount)==0x170,"Store GfxWorld");
static_assert(offsetof(GfxWorld,exposureVolumePlanes)==0x178 && offsetof(GfxWorld,worldFogVolumeCount)==0x180 && offsetof(GfxWorld,worldFogVolumes)==0x188 && offsetof(GfxWorld,worldFogVolumePlaneCount)==0x190,"Store GfxWorld");
static_assert(offsetof(GfxWorld,worldFogVolumePlanes)==0x198 && offsetof(GfxWorld,worldFogModifierVolumeCount)==0x1a0 && offsetof(GfxWorld,worldFogModifierVolumes)==0x1a8 && offsetof(GfxWorld,worldFogModifierVolumePlaneCount)==0x1b0,"Store GfxWorld");
static_assert(offsetof(GfxWorld,worldFogModifierVolumePlanes)==0x1b8 && offsetof(GfxWorld,lutVolumeCount)==0x1c0 && offsetof(GfxWorld,lutVolumes)==0x1c8 && offsetof(GfxWorld,lutVolumePlaneCount)==0x1d0,"Store GfxWorld");
static_assert(offsetof(GfxWorld,lutVolumePlanes)==0x1d8 && offsetof(GfxWorld,skyDynIntensity)==0x1e0 && offsetof(GfxWorld,dpvsPlanes)==0x1f0 && offsetof(GfxWorld,cellBitsCount)==0x210,"Store GfxWorld");
static_assert(offsetof(GfxWorld,cells)==0x218 && offsetof(GfxWorld,draw)==0x220 && offsetof(GfxWorld,lightGrid)==0x2a0 && offsetof(GfxWorld,modelCount)==0x318,"Store GfxWorld");
static_assert(offsetof(GfxWorld,models)==0x320 && offsetof(GfxWorld,mins)==0x328 && offsetof(GfxWorld,maxs)==0x334 && offsetof(GfxWorld,checksum)==0x340,"Store GfxWorld");
static_assert(offsetof(GfxWorld,materialMemoryCount)==0x344 && offsetof(GfxWorld,materialMemory)==0x348 && offsetof(GfxWorld,sun)==0x350 && offsetof(GfxWorld,outdoorLookupMatrix)==0x3c0,"Store GfxWorld");
static_assert(offsetof(GfxWorld,outdoorImage)==0x400 && offsetof(GfxWorld,cellCasterBits)==0x408 && offsetof(GfxWorld,sceneDynModel)==0x410 && offsetof(GfxWorld,sceneDynBrush)==0x418,"Store GfxWorld");
static_assert(offsetof(GfxWorld,primaryLightEntityShadowVis)==0x420 && offsetof(GfxWorld,primaryLightDynEntShadowVis)==0x428 && offsetof(GfxWorld,numSiegeSkinInsts)==0x438 && offsetof(GfxWorld,siegeSkinInsts)==0x440,"Store GfxWorld");
static_assert(offsetof(GfxWorld,shadowGeom)==0x448 && offsetof(GfxWorld,lightRegion)==0x450 && offsetof(GfxWorld,dpvs)==0x458 && offsetof(GfxWorld,dpvsDyn)==0x510,"Store GfxWorld");
static_assert(offsetof(GfxWorld,waterDirection)==0x568 && offsetof(GfxWorld,waterBuffers)==0x570 && offsetof(GfxWorld,waterMaterial)==0x590 && offsetof(GfxWorld,coronaMaterial)==0x598,"Store GfxWorld");
static_assert(offsetof(GfxWorld,ropeMaterial)==0x5a0 && offsetof(GfxWorld,lutMaterial)==0x5a8 && offsetof(GfxWorld,numOccluders)==0x5b0 && offsetof(GfxWorld,occluders)==0x5b8,"Store GfxWorld");
static_assert(offsetof(GfxWorld,numOutdoorBounds)==0x5c0 && offsetof(GfxWorld,outdoorBounds)==0x5c8 && offsetof(GfxWorld,heroLightCount)==0x5d0 && offsetof(GfxWorld,heroLightTreeCount)==0x5d4,"Store GfxWorld");
static_assert(offsetof(GfxWorld,heroLights)==0x5d8 && offsetof(GfxWorld,heroLightTree)==0x5e0 && offsetof(GfxWorld,lightingFlags)==0x5e8 && offsetof(GfxWorld,lightingQuality)==0x5ec,"Store GfxWorld");
static_assert(sizeof(GfxWorld)==0x5f0,"Store GfxWorld");



struct SunFlareDynamic {
    float flareIntensity;
    float sunVisibilityAdjust;
    float currentBlind;
    float currentGlare;
    int lastTime;
    float lastVisibility;
    float lastDot;
    unsigned short occlusionQueryHandle;
    unsigned short pad;
};
static_assert(offsetof(SunFlareDynamic,occlusionQueryHandle)==0x1c && sizeof(SunFlareDynamic)==0x20,"Store SunFlareDynamic");

struct GfxImageFilterPass {
    const Material *material;
    float srcWidth;
    float srcHeight;
    int dstWidth;
    int dstHeight;
    int tapHalfCount;
    float tapOffsetsAndWeights[8][4];
    unsigned char src;
    unsigned char dst;
    unsigned char pad1[2];
};
static_assert(offsetof(GfxImageFilterPass,srcWidth)==0x8 && offsetof(GfxImageFilterPass,dstWidth)==0x10 && offsetof(GfxImageFilterPass,tapHalfCount)==0x18 && offsetof(GfxImageFilterPass,tapOffsetsAndWeights)==0x1c && sizeof(GfxImageFilterPass)==0xa0,"Store GfxImageFilterPass");

struct GfxImageFilter {
    int passCount;
    unsigned char pad0[4];
    GfxImageFilterPass passes[32];
    GfxImage *sourceImage;
    unsigned char finalTarget;
    unsigned char pad1[7];
};
static_assert(offsetof(GfxImageFilter,passes)==0x8 && offsetof(GfxImageFilter,sourceImage)==0x1408 && offsetof(GfxImageFilter,finalTarget)==0x1410 && sizeof(GfxImageFilter)==0x1418,"Store GfxImageFilter");

struct jqWorkerCmd {
    void *module;
    unsigned int dataSize;
};
static_assert(offsetof(jqWorkerCmd,dataSize)==0x8,"Store jqWorkerCmd");

struct jqBatch {
    void *p3x_info;
    void *Input;
    void *Output;
    void *Module;
    void *GroupID;
    void *ConditionalAddress;
    unsigned int ConditionalValue;
    unsigned int ParamData[55];
};
static_assert(offsetof(jqBatch,Input)==0x8 && offsetof(jqBatch,ParamData)==0x34,"Store jqBatch");

struct DrawDepthWorkerCmd {
    const GfxBackEndData *data;
    GfxWorkerData *workerData;
    const GfxViewInfo *viewInfo;
    unsigned char cmdBufType;
    unsigned char pad[7];
};
static_assert(offsetof(DrawDepthWorkerCmd,workerData)==0x8 && offsetof(DrawDepthWorkerCmd,viewInfo)==0x10 && offsetof(DrawDepthWorkerCmd,cmdBufType)==0x18 && sizeof(DrawDepthWorkerCmd)==0x20,"Store DrawDepthWorkerCmd");



void R_DrawPostBlur(const GfxViewInfo *viewInfo,unsigned char renderTarget);
void R_DrawSuperflare(const GfxViewInfo *viewInfo,unsigned char renderTarget,int superflareDrawlistModes);
void RB_SonarRenderToTexture(const GfxBackEndData *data,const GfxViewInfo *viewInfo);
int RB_DrawLitCommandBuffer(const GfxBackEndData *data,const GfxViewInfo *viewInfo,unsigned char cmdBufType,unsigned int cmdBufCount,void (*drawFunction)(const GfxViewInfo *,GfxCmdBuf *,int),int phase,const char *label,unsigned int drawList,int timer);
void RB_DrawMiscCommandBuffer(const GfxBackEndData *data,const GfxViewInfo *viewInfo,unsigned char cmdBufType,void (*drawFunction)(const GfxViewInfo *,GfxCmdBuf *),const char *label,unsigned int drawList,int timer);
void RB_DrawWaypoints(const GfxViewInfo *viewInfo,unsigned char renderTarget);
void R_SetFogFromServer(int localClientNum,float start,float r,float g,float b,float density,float heightDensity,float baseHeight,float fogColorScale,float sunFogColorR,float sunFogColorG,float sunFogColorB,float sunFogDirX,float sunFogDirY,float sunFogDirZ,float sunFogStartAng,float sunFogEndAng,float fogMaxOpacity);
void R_SwitchFog(int localClientNum,int fogvar,int startTime,int transitionTime);
float R_GetBaseLodDist(const float *origin);
void R_StaticModelCameraDistSort(unsigned short *list,float *dists,unsigned int count);
GfxStaticModelId R_GetStaticModelId(int smodelIndex,int lod);
void R_SortAllStaticModelSurfacesCamera();
void R_FixupSmodelCullOutDists();
GfxImage *Image_Register_FastFile(const char *imageName,int imageTrack);
GfxImage *Image_Register(const char *imageName,int imageTrack);
void R_QRCode_SetupBackendData(GfxQRCodeBackend *qrcodeBackend);
void R_ResampleImageDown1D(int oldSize,int newSize,int stride,int bytesPerPixel,const unsigned char *src,unsigned char *dst);
void R_UpsampleImage1D(int oldSize,int newSize,int stride,int bytesPerPixel,unsigned char *src,unsigned char *dst);
void R_ResampleImage(int oldWidth,int oldHeight,int newWidth,int newHeight,int bytesPerPixel,unsigned char *data);
void R_AddCodeMeshDrawSurf(Material *material,unsigned short *indices,unsigned int indexCount,unsigned int argOffset,unsigned int argCount,const char *fxName,unsigned int region,bool enableDepthHack);
void R_AddCodeMeshDrawSurf_UseIndices(Material *material,unsigned short *indices,unsigned int indexCount,unsigned int argOffset,unsigned int argCount,const char *fxName,unsigned int region,bool enableDepthHack,bool superflare);
FxCodeMeshData *R_AddGlassDrawSurf(Material *material,unsigned short *indices,unsigned int indexCount,unsigned long long **retDrawSurf);
bool R_AddParticleCloudDrawSurf(unsigned int cloudIndex,Material *material);
void R_SortDrawSurfs(unsigned long long *drawSurfList,int surfCount);
int r_draw_depthCallback(jqBatch *batch);
int R_CullBoxLeaf(const float *mins,const float *maxs,const DpvsClipPlanes *clip);
void R_DrawSpotShadowMapCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawSpotShadowMap(const GfxViewInfo *viewInfo,unsigned int spotShadowIndex,GfxCmdBuf *cmdBuf);
SunFlareDynamic *SunFlareDynamic_ctor(SunFlareDynamic *self);
void RB_SunBillboard(float widthInClipSpace,float heightInClipSpace,unsigned int color);
void RB_DrawSunFlare(float *colorTint,SunFlareDynamic *sunFlare,int frameTime);
void RB_CalcSunBlind(SunFlareDynamic *sunFlare,int frameTime,float *blind,float *glare);
void R_DepthPrepassCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DepthPrepass(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf);
int RB_GaussianFilterPoints1D(float pixels,int srcRes,int dstRes,int tapLimit,float *tapOffsets,float *tapWeights);
void RB_GenerateGaussianFilter2D(float radius,int srcWidth,int srcHeight,int dstWidth,int dstHeight,GfxImageFilterPass *filterPass);
void RB_FilterImage(GfxImageFilter *filter);
void RB_GaussianFilterImage(float radius,unsigned char srcRenderTargetId,unsigned char dstRenderTargetId);
void R_DrawSunShadowMapCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);
void R_DrawSunShadowMap(const GfxViewInfo *viewInfo,unsigned int partitionIndex,GfxCmdBuf *cmdBuf);
char *va(const char *format,...);
int Com_sprintf(char *dest,int size,const char *fmt,...);

struct GfxQuadMeshData {
    float x;
    float y;
    float width;
    float height;
    GfxMeshData meshData;
};
static_assert(offsetof(GfxQuadMeshData,meshData)==0x10 && sizeof(GfxQuadMeshData)==0x50,"Store GfxQuadMeshData");

struct GfxMeshGlobals {
    GfxQuadMeshData fullSceneViewMesh[4];
};
static_assert(sizeof(GfxMeshGlobals)==0x140,"Store GfxMeshGlobals");

struct GfxConfiguration {
    unsigned int maxClientViews;
    unsigned int entCount;
    unsigned int entnumNone;
    unsigned int entnumOrdinaryEnd;
    int threadContextCount;
    int critSectCount;
};
static_assert(sizeof(GfxConfiguration)==0x18,"Store GfxConfiguration");

// The server's type (r_ui3d.cpp's g_ui3dStatus)
struct Ui3dStatus {
    bool initialized;
    bool rendering;
    int width;
    int height;
    int pmemLocation;
    bool hasPingPongBuffer;
    float blurRadius;
};
static_assert(offsetof(Ui3dStatus,width)==0x4 && offsetof(Ui3dStatus,pmemLocation)==0xc && offsetof(Ui3dStatus,hasPingPongBuffer)==0x10 && offsetof(Ui3dStatus,blurRadius)==0x14 && sizeof(Ui3dStatus)==0x18,"Store Ui3dStatus");

struct GfxLightCorona {
    float origin[3];
    float radius;
    float color[3];
    float intensity;
};
static_assert(sizeof(GfxLightCorona)==0x20,"Store GfxLightCorona");

struct Corona {
    bool inUse;
    unsigned char pad0[7];
    GfxLightCorona *info;
    int timeSinceSpawned;
    float currentVisibility;
    float targetVisibility;
    int hitNum;
    bool wasEverVisible;
    bool queryIssued[5];
    unsigned char pad1[2];
    ID3D11Query *query[5];
    ID3D11Query *queryMax[5];
};
static_assert(offsetof(Corona,targetVisibility)==0x18 && offsetof(Corona,queryIssued)==0x21 && offsetof(Corona,query)==0x28 && offsetof(Corona,queryMax)==0x50 && sizeof(Corona)==0x78,"Store Corona");

struct CoronaState {
    unsigned int numActive;
    unsigned int numPending;
    Corona active[16];
    Corona pending[16];
};
static_assert(offsetof(CoronaState,active)==0x8 && offsetof(CoronaState,pending)==0x788 && sizeof(CoronaState)==0xf08,"Store CoronaState");

struct OcclusionQuery {
    bool enabled;
    bool error;
    bool isWorldPos;
    bool isValidPos;
    float position[3];
    float depthBias;
    float lastVisibility;
    int localClientNum;
    int hitNum;
    bool issued[2];
    unsigned char pad[6];
    ID3D11Query *query[2];
};
static_assert(offsetof(OcclusionQuery,query)==0x28 && sizeof(OcclusionQuery)==0x38,"Store OcclusionQuery");

struct GfxCmdPCCopyImageGenMIP {
    GfxCmdHeader header;
    unsigned int pad;
    void (*callback)(void *);
    GfxImage *image;
    void *job;
};
static_assert(offsetof(GfxCmdPCCopyImageGenMIP,callback)==0x8 && offsetof(GfxCmdPCCopyImageGenMIP,image)==0x10 && offsetof(GfxCmdPCCopyImageGenMIP,job)==0x18 && sizeof(GfxCmdPCCopyImageGenMIP)==0x20,"Store GfxCmdPCCopyImageGenMIP");

// The server PDB's GfxBloom
struct GfxBloom {
    float visBloomLevelsRGBYInB[4];
    float visBloomLevelsRGBYInG[4];
    float visBloomLevelsRGBYInW[4];
    float visBloomLevelsRGBYOutB[4];
    float visBloomLevelsRGBYOutW[4];
    float visBloomRGBHi[4];
    float visBloomRGBLo[4];
    float visBloomYHi[4];
    float visBloomYLo[4];
};
static_assert(sizeof(GfxBloom)==0x90,"GfxBloom");

// The Store's GfxPostFxInfo follows the server PDB. Widening the 32 material pointers in
// GfxGenericFilter moves poisonFx and later fields by 0x80.
// The server PDB's GfxCompositeFx and the save-screen parameters
struct GfxCompositeFx {
    float distortionScale[2];
    float blurRadius;
    float distortionMagnitude;
    float frameRate;
    int lastUpdate;
    int frame;
    int startMSec;
    int currentTime;
    int duration;
    bool enabled;
    bool scriptEnabled;
};
static_assert(sizeof(GfxCompositeFx)==0x2c,"GfxCompositeFx");
struct GfxSaveScreenParam {
    float s0;
    float t0;
    float ds;
    float dt;
    int screenTimerId;
    unsigned char mode;
};
struct GfxBlendSaveScreenBlurredParam {
    int fadeMsec;
    float s0;
    float t0;
    float ds;
    float dt;
    int screenTimerId;
    unsigned char enabled;
};
struct GfxBlendSaveScreenFlashedParam {
    float intensityWhiteout;
    float intensityScreengrab;
    float s0;
    float t0;
    float ds;
    float dt;
    int screenTimerId;
    unsigned char enabled;
};
struct GfxSaveScreenFx {
    GfxSaveScreenParam saveScreenParam;
    GfxBlendSaveScreenBlurredParam blendBlurredParam;
    GfxBlendSaveScreenFlashedParam blendFlashedParam;
};
static_assert(sizeof(GfxSaveScreenFx)==0x54&&offsetof(GfxSaveScreenFx,blendBlurredParam)==0x18&&offsetof(GfxSaveScreenFx,blendFlashedParam)==0x34,"GfxSaveScreenFx");

struct GfxReviveFx {
    bool enabled;
    float reviveEdgeColorTemp;
    float reviveEdgeSaturation;
    float reviveEdgeScale[3];
    float reviveEdgeContrast[3];
    float reviveEdgeOffset[3];
    float reviveEdgeMaskAdjust;
    float reviveEdgeAmount;
};
static_assert(sizeof(GfxReviveFx)==0x38&&offsetof(GfxReviveFx,reviveEdgeMaskAdjust)==0x30,"Store GfxReviveFx");

struct GfxGenericFilter {
    bool passEnabled[8][4];
    Material *passMaterial[8][4];
    int passTarget[8][4];
    int passSampler0[8][4];
    int passSampler1[8][4];
    float passParam[8][4][16];
    int passQuads[8][4];
    int bitFlag[8];
};
static_assert(sizeof(GfxGenericFilter)==0xb40&&offsetof(GfxGenericFilter,passMaterial)==0x20&&offsetof(GfxGenericFilter,passParam)==0x2a0,"Store GfxGenericFilter");
static_assert(offsetof(GfxGenericFilter,passQuads)==0xaa0&&offsetof(GfxGenericFilter,bitFlag)==0xb20,"Store generic filter flags");

struct GfxPoison {
    float curAmountTarget;
    float curAmount;
};

struct GfxPostFxInfo {
    unsigned char dof[0x24];        // GfxDepthOfField
    // GfxFilm fields through sunFlareTint.
    bool filmEnabled;
    float visColorRangeS[4];
    float visColorRangeE[4];
    float visColorShadowMatrixR[4];
    float visColorShadowMatrixG[4];
    float visColorShadowMatrixB[4];
    float visColorMidtoneMatrixR[4];
    float visColorMidtoneMatrixG[4];
    float visColorMidtoneMatrixB[4];
    float visColorHilightMatrixR[4];
    float visColorHilightMatrixG[4];
    float visColorHilightMatrixB[4];
    float visColorFinalGamma[4];
    float visColorFinalSaturation[4];
    float visColorFinalBlend[4];
    short lutA;
    short lutB;
    short lutC;
    short lutD;
    float lutBlendWeights[4];
    float filmLut;
    float sunFlareTint[4];          // the end of GfxFilm
    GfxCompositeFx flameFx;
    GfxReviveFx reviveFx;
    GfxCompositeFx waterSheetingFx;
    unsigned char doubleVision[0x1c];
    GfxGenericFilter genericFilter;
    GfxPoison poisonFx;
    GfxCompositeFx electrifiedFx;
    GfxCompositeFx transportedFx;
    GfxSaveScreenFx saveScreenFx;
    GfxBloom bloom;
    float bloomExpansionXpos;
    float bloomExpansionYpos;
    float blurRadius;
    float exposureValue;
    float exposureRemap;
    bool useColorControl;
    float colorSaturation;
    float colorTemp;
    float colorHue;
    float colorScale[3];
};
static_assert(offsetof(GfxPostFxInfo,visColorRangeS)==0x28&&offsetof(GfxPostFxInfo,visColorShadowMatrixR)==0x48&&offsetof(GfxPostFxInfo,visColorHilightMatrixB)==0xc8,"Store vision matrices");
static_assert(offsetof(GfxPostFxInfo,visColorFinalGamma)==0xd8&&offsetof(GfxPostFxInfo,visColorFinalBlend)==0xf8,"Store vision blend");
static_assert(offsetof(GfxPostFxInfo,useColorControl)==0xe78&&offsetof(GfxPostFxInfo,colorScale)==0xe88,"Store colour control");
static_assert(offsetof(GfxPostFxInfo,flameFx)==0x134&&offsetof(GfxPostFxInfo,reviveFx)==0x160&&offsetof(GfxPostFxInfo,genericFilter)==0x1e0,"Store post effects");
static_assert(offsetof(GfxPostFxInfo,poisonFx)==0xd20&&offsetof(GfxPostFxInfo,electrifiedFx)==0xd28&&offsetof(GfxPostFxInfo,transportedFx)==0xd54,"Store composite effects");
static_assert(sizeof(GfxPostFxInfo)==0xe98&&offsetof(GfxPostFxInfo,lutA)==0x108&&offsetof(GfxPostFxInfo,lutBlendWeights)==0x110&&offsetof(GfxPostFxInfo,bloom)==0xdd4,"Store GfxPostFxInfo");
static_assert(offsetof(GfxPostFxInfo,sunFlareTint)==0x124&&offsetof(GfxPostFxInfo,waterSheetingFx)==0x198&&offsetof(GfxPostFxInfo,saveScreenFx)==0xd80&&offsetof(GfxPostFxInfo,blurRadius)==0xe6c,"Store GfxPostFxInfo");

struct GfxCmdArray;
// The server's GfxBackEndData (r_rendercmds.cpp) in the Store's x64 layout. The order and the member types are the
// server's; the array sizes are the Store's (its offsets, below, fix them), and the server's debugGlobals and
// frameStats and the temp skin buffer fields are gone. One Store-only block after glassMesh isn't identified yet.
struct GfxDecodedLightGridColors {
    float rgb[56][4];
};
static_assert(sizeof(GfxDecodedLightGridColors)==0x380,"Store GfxDecodedLightGridColors");

struct GfxModelLightingPatch {
    unsigned short modelLightingIndex;
    unsigned char pad[2];
    GfxDecodedLightGridColors colors;
};
static_assert(offsetof(GfxModelLightingPatch,colors)==0x4 && sizeof(GfxModelLightingPatch)==0x384,"Store GfxModelLightingPatch");

struct GfxBackEndData {
    unsigned char surfsBuffer[0x40000];
    FxCodeMeshData codeMeshes[2048];
    unsigned int primDrawSurfsBuf[0x20000];
    unsigned char lodData[4][0x4000];
    GfxViewParms viewParms[9];
    unsigned char pad_0dcbd0[0x30];
    unsigned char primaryLightTechType[16][256];
    float codeMeshArgs[256][4];
    GfxParticleCloud clouds[256];
    unsigned long long drawSurfs[0x8000];       // GfxDrawSurf, a packed 64-bit sort key
    GfxMeshData *codeMeshPtr;
    unsigned char pad_122c08[8];
    GfxMeshData markMesh;
    GfxMeshData glassMesh;
    GfxModelLightingPatch modelLightingPatchList[4096]; // 140735B9F passes the array to R_UploadModelLighting
    volatile unsigned int modelLightingPatchCount;
    unsigned int prim;                          // GfxBackEndPrimitiveData (by the server's order; not checked)
    unsigned char shadowableLightHasShadowMap[255];
    unsigned char pad_4a6d97[1];
    unsigned int frameCount;
    int drawSurfCount;
    volatile int surfPos;
    volatile int gfxEntCount;
    GfxEntity gfxEnts[256];
    volatile int shaderConstantSetCount;
    ShaderConstantSet shaderConstantSets[128];
    volatile int textureOverrideCount;
    GfxTextureOverride textureOverrides[1024];
    volatile int cloudCount;
    volatile int codeMeshCount;
    volatile int codeMeshArgsCount;
    volatile int markMeshCount;
    FxMarkMeshData markMeshes[1536];
    GfxVertexBufferState *skinnedCacheVb;
    volatile int skinnedCacheVertsAllocated;
    unsigned char pad_4be9cc[4];
    GfxIndexBufferState *dynamicIndexBuffer;
    GfxVertexBufferState *dynamicVertexBuffer;
    ID3D11Query *endFence;                      // ended after the scene (140718370)
    ID3D11Query *endFrameFence;                 // ended with the frame (1407368FC)
    int viewParmCount;                          // counts viewParms (stride 0x150) at 14070DDD5
    GfxFog fogSettings;
    unsigned char pad_4bea44[4];
    GfxCmdArray *commands;
    unsigned int viewInfoIndex;
    unsigned int viewInfoCount;
    GfxViewInfo *viewInfo;
    GfxWorkerData workerData[4];
    GfxUI3DBackend rbUI3D;
    GfxQRCodeBackend rbQRCode;
    unsigned char pad_4bfebc[4];
    const void *cmds;
    const void *compositingCmds;
    GfxLight sunLight;
    int hasApproxSunDirChanged;
    // Store reserves 8-byte slots with a 64-bit XADD at 140725667.
    volatile unsigned long long primDrawSurfPos;
    unsigned int streamerExecedFrame;
    unsigned int frameLastTransferId;
    jqBatchGroup glassGenerateVertsBatchGroup;
    unsigned int dualPlaySplitScreenOn;
    unsigned int drawType;
    float eyeOffset;
    int hideMatureContent;
    int splitscreen;
    unsigned char pad_4c0064[0xc];
    GfxLight shadowableLights[255];
    unsigned int shadowableLightCount;
    unsigned int emissiveSpotLightIndex;
    unsigned char pad_4d5f18[8];
    GfxLight emissiveSpotLight;
    unsigned int emissiveSpotLightCount;
    int emissiveSpotLightShadowableLightIndex;
    unsigned char pad_4d6088[8];
    GfxSunShadow sunShadow;
    unsigned int spotShadowCount;
    unsigned char pad_4d6504[0xc];
    GfxSpotShadow spotShadows[4];
    unsigned char gfxWindState[0x110];          // WindState
    unsigned char unknown_4d6de0[0x20];         // the server's frameStats is gone; not identified
};
#define T6_BE_AT(field, off) static_assert(offsetof(GfxBackEndData, field) == (off), "Store GfxBackEndData " #field)
T6_BE_AT(modelLightingPatchList, 0x122c90); T6_BE_AT(modelLightingPatchCount, 0x4a6c90);
T6_BE_AT(codeMeshes, 0x40000); T6_BE_AT(primDrawSurfsBuf, 0x4c000); T6_BE_AT(lodData, 0xcc000);
T6_BE_AT(viewParms, 0xdc000); T6_BE_AT(primaryLightTechType, 0xdcc00); T6_BE_AT(codeMeshArgs, 0xddc00);
T6_BE_AT(clouds, 0xdec00); T6_BE_AT(drawSurfs, 0xe2c00); T6_BE_AT(codeMeshPtr, 0x122c00); T6_BE_AT(markMesh, 0x122c10);
T6_BE_AT(glassMesh, 0x122c50); T6_BE_AT(shadowableLightHasShadowMap, 0x4a6c98); T6_BE_AT(gfxEnts, 0x4a6da8);
T6_BE_AT(shaderConstantSets, 0x4a7dac); T6_BE_AT(textureOverrides, 0x4ab9b0); T6_BE_AT(codeMeshCount, 0x4b59b4);
T6_BE_AT(markMeshes, 0x4b59c0); T6_BE_AT(skinnedCacheVb, 0x4be9c0); T6_BE_AT(skinnedCacheVertsAllocated, 0x4be9c8);
T6_BE_AT(dynamicIndexBuffer, 0x4be9d0); T6_BE_AT(dynamicVertexBuffer, 0x4be9d8); T6_BE_AT(endFence, 0x4be9e0);
T6_BE_AT(endFrameFence, 0x4be9e8); T6_BE_AT(viewParmCount, 0x4be9f0); T6_BE_AT(viewInfoIndex, 0x4bea50);
T6_BE_AT(viewInfoCount, 0x4bea54); T6_BE_AT(viewInfo, 0x4bea58); T6_BE_AT(workerData, 0x4bea60); T6_BE_AT(rbUI3D, 0x4bfd00);
T6_BE_AT(rbQRCode, 0x4bfdfc); T6_BE_AT(cmds, 0x4bfec0); T6_BE_AT(compositingCmds, 0x4bfec8); T6_BE_AT(drawType, 0x4c0054);
T6_BE_AT(hasApproxSunDirChanged, 0x4c0030); T6_BE_AT(primDrawSurfPos, 0x4c0038);
T6_BE_AT(streamerExecedFrame, 0x4c0040); T6_BE_AT(glassGenerateVertsBatchGroup, 0x4c0048);
T6_BE_AT(hideMatureContent, 0x4c005c); T6_BE_AT(shadowableLights, 0x4c0070); T6_BE_AT(sunShadow, 0x4d6090);
T6_BE_AT(sunShadow.partition, 0x4d6140); T6_BE_AT(spotShadows, 0x4d6510);
#undef T6_BE_AT
static_assert(sizeof(GfxBackEndData)==0x4d6e00,"Store GfxBackEndData");


struct TempRenderTargetSlot {
    GfxImage *image;
    int pad;
    int inUse;
};
static_assert(offsetof(TempRenderTargetSlot,inUse)==0xc && sizeof(TempRenderTargetSlot)==0x10,"Store TempRenderTargetSlot");

struct BINK;
struct BINKPLANE {
    int Allocate;
    unsigned int pad0;
    void *Buffer;
    unsigned int BufferPitch;
    unsigned int pad1;
};
static_assert(offsetof(BINKPLANE,Buffer)==0x8 && offsetof(BINKPLANE,BufferPitch)==0x10 && sizeof(BINKPLANE)==0x18,"Store BINKPLANE");

struct BINKFRAMEPLANESET {
    BINKPLANE YPlane;
    BINKPLANE cRPlane;
    BINKPLANE cBPlane;
    BINKPLANE APlane;
};
static_assert(sizeof(BINKFRAMEPLANESET)==0x60,"Store BINKFRAMEPLANESET");

struct BINKFRAMEBUFFERS {
    int TotalFrames;
    unsigned int YABufferWidth;
    unsigned int YABufferHeight;
    unsigned int cRcBBufferWidth;
    unsigned int cRcBBufferHeight;
    unsigned int FrameNum;
    BINKFRAMEPLANESET Frames[2];
};
static_assert(offsetof(BINKFRAMEBUFFERS,Frames)==0x18 && sizeof(BINKFRAMEBUFFERS)==0xd8,"Store BINKFRAMEBUFFERS");

struct BINKFRAMETEXTURES {
    unsigned int Ysize;
    unsigned int cRsize;
    unsigned int cBsize;
    unsigned int Asize;
    ID3D11Texture2D *Ytexture;
    ID3D11Texture2D *cRtexture;
    ID3D11Texture2D *cBtexture;
    ID3D11Texture2D *Atexture;
};
static_assert(offsetof(BINKFRAMETEXTURES,Ytexture)==0x10 && sizeof(BINKFRAMETEXTURES)==0x30,"Store BINKFRAMETEXTURES");

struct BINKTEXTURESET {
    BINKFRAMEBUFFERS bink_buffers;
    BINKFRAMETEXTURES textures[2];
    BINKFRAMETEXTURES tex_draw;
    ID3D11Buffer *vert_buf;
    ID3D11Buffer *const_buf;
    ID3D11ShaderResourceView *Yview;
    ID3D11ShaderResourceView *cBview;
    ID3D11ShaderResourceView *cRview;
    ID3D11ShaderResourceView *Aview;
};
static_assert(offsetof(BINKTEXTURESET,textures)==0xd8 && offsetof(BINKTEXTURESET,tex_draw)==0x138 && sizeof(BINKTEXTURESET)==0x198,"Store BINKTEXTURESET");

struct CinematicTextureSet {
    GfxImage drawImageY;
    GfxImage drawImageCr;
    GfxImage drawImageCb;
    GfxImage drawImageA;
};
static_assert(offsetof(CinematicTextureSet,drawImageCr)==0x68 && offsetof(CinematicTextureSet,drawImageCb)==0xd0 && offsetof(CinematicTextureSet,drawImageA)==0x138 && sizeof(CinematicTextureSet)==0x1a0,"Store CinematicTextureSet");

struct MovieSpecificInfo {
    BINK *bink;
    unsigned int binkIOSize;
    unsigned int playbackFlags;
    float playbackVolume;
    bool started;
    bool paused;
    bool useAltBinkHunk;
    unsigned char pad;
};
static_assert(sizeof(MovieSpecificInfo)==0x18,"Store MovieSpecificInfo");

struct CinematicGlob_Bink {
    int readRequestId;
    unsigned int pad0;
    MovieSpecificInfo current;
    MovieSpecificInfo next;
    unsigned char pad1[8];
    BINKTEXTURESET binkTextureSet;
    CinematicTextureSet textureSet;
    int activeImageFrame;
    unsigned char pad37c[0x80];
    int asyncThreadIndex;
};
static_assert(offsetof(CinematicGlob_Bink, asyncThreadIndex) == 0x3fc &&
              offsetof(MovieSpecificInfo, started) == 0x14, "Store Bink asynchronous draw");
static_assert(offsetof(CinematicGlob_Bink,current)==0x8 && offsetof(CinematicGlob_Bink,next)==0x20 && offsetof(CinematicGlob_Bink,binkTextureSet)==0x40 && offsetof(CinematicGlob_Bink,textureSet)==0x1d8 && offsetof(CinematicGlob_Bink,activeImageFrame)==0x378,"Store CinematicGlob_Bink");

void R_SetAndClearSceneTarget(const GfxViewInfo *viewInfo);
void RB_CompositeSceneGroup();
void Material_WarmAllShaders();
void R_InitRenderBuffers();
void R_FreeRenderBuffers();
void R_StoreWindowSettings(const GfxWindowParms *wndParms);
void R_ReleaseDxResources();
void R_GetMonitorDimensions(int *x,int *y,int *width,int *height);
void R_SetModeDvar(int width,int height,bool external);
void R_SetDefaultModeDvar();
void R_ValidateModeDvar(bool external);
void R_SetFullscreenOutput();
void R_CheckVidRestartDvars();
void R_UI3D_Shutdown();
void RB_UI3D_RenderToTexture(const void *cmds,const GfxUI3DBackend *rbUI3D,GfxCmdBufInput *input);
unsigned int RB_HW_ReadOcclusionQuery(ID3D11Query *query);
void RB_SampleSunFlareQueries(Corona *corona);
void RB_AllocSunFlareQueries(Corona *corona);
void RB_FreeSunFlareQueries(Corona *corona);
void RB_SetGammaRamp();
void RB_PCCopyImageGenMIPCmd(GfxRenderCommandExecState *execState);
void RB_CallExecuteRenderCommands();
void RB_RenderThreadFrame();
void Image_ReleaseStreamed(GfxImage *image);
bool R_GetBackBufferData(int x,int y,int width,int height,int bytesPerPixel,unsigned char *buffer);
unsigned char *R_TakeResampledScreenshot(int width,int height,int bytesPerPixel,int headerSize);
int r_draw_lit_static_modelCallback(jqBatch *batch,DrawLitWorkerCmd *inData);
GfxImage *R_AllocateTempRenderTarget(unsigned short width,unsigned short height,const void *initialData);
void R_ShareRenderTargetMip(int imageProgType,StoreRenderTarget *target,GfxImage *sourceImage,unsigned int format,unsigned int mipLevel);
void R_InitSizedRenderTargetImage(int imageProgType,int fullscreen,int picmip,unsigned int format,int usage,StoreRenderTarget *target,bool allocateDepth);
GfxImage *R_CreateDepthReadImage(int imageProgType,StoreRenderTarget *target);
void R_InitUI3DRenderTarget(int width,int height,int location,bool allocatePingPongBuffer);
void R_UploadModelLighting(const GfxModelLightingPatch *patchList,unsigned int patchCount);
#ifdef T6_STORE_SP
void R_SetQuadMeshData(GfxQuadMeshData *quad,float x,float y,float w,float h);  // stores the rectangle too
#else
void R_SetQuadMeshData(GfxMeshData *mesh,float x,float y,float w,float h);
#endif
void R_ForceDefaultSamplers();
namespace BinkMoviePlayer {
void R_Cinematic_ReleaseImages(CinematicTextureSet *textureSet);
int MakeBinkTexturePC(unsigned int width,unsigned int height,int sysMem,DXGI_FORMAT format,unsigned int bytesPerPixel,ID3D11Texture2D **texture,void **ptr,unsigned int *pitch,unsigned int *outSize);
void R_Cinematic_MakeBinkDrawTextures();
void R_Cinematic_Unlock_textures();
void R_Cinematic_Lock_textures();
}
unsigned int R_GetDirectDrawAvailableVidMem(GUID *guid);
unsigned int R_GetDirectDrawTotalVidMem(GUID *guid);
#endif
