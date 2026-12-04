#pragma once
#ifdef T6_STORE
#include "gfx_d3d/r_state_store.h"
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
    unsigned int padInfo1;
    unsigned int surfaceTypeBits;         // MaterialInfo.surfaceTypeBits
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
static_assert(offsetof(Material,surfaceTypeBits)==0x1c,"Store Material surfaceTypeBits");
static_assert(offsetof(Material,stateBitsEntry)==0x30,"Store Material stateBitsEntry");
static_assert(offsetof(Material,techniqueSet)==0x60,"Store Material techniqueSet");
static_assert(offsetof(Material,textureTable)==0x68,"Store Material textureTable");
static_assert(offsetof(Material,constantTable)==0x70,"Store Material constantTable");
static_assert(offsetof(Material,stateBitsTable)==0x78,"Store Material stateBitsTable");

union GfxTexture {
    ID3D11ShaderResourceView *basemap;
    void *loadDef;
};
static_assert(sizeof(GfxTexture)==0x8,"Store GfxTexture");

struct GfxLightingSH {
    float V0[4];
    float V1[4];
    float V2[4];
};
struct GfxReflectionProbe {
    float origin[3];
    GfxLightingSH lightingSH;
    GfxImage *reflectionImage;
    void *probeVolumes;
    unsigned int probeVolumeCount;
    float mipLodBias;
};
static_assert(offsetof(GfxReflectionProbe,lightingSH)==0xc && sizeof(GfxReflectionProbe)==0x58,"Store GfxReflectionProbe");

struct GfxWorldVertexData0 {
    unsigned char *data;
    ID3D11Buffer *vb;
};
struct GfxWorldVertexData1 {
    unsigned char *data;
    ID3D11Buffer *vb;
};
struct GfxWorldDraw {
    unsigned int reflectionProbeCount;
    unsigned char pad0[4];
    GfxReflectionProbe *reflectionProbes;
    GfxTexture *reflectionProbeTextures;
    int lightmapCount;
    unsigned char pad1[4];
    void *lightmaps;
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
void Store_CreateStateBits();
ID3D11BlendState *R_HW_CreateBlendState(unsigned int stateBits0);
ID3D11DepthStencilState *R_HW_CreateDepthStencilState(unsigned int stateBits1,unsigned char stencilMask);
void R_ChangeDepthRange(GfxCmdBufState *state,GfxDepthRangeType depthRangeType);
void R_ClearAllStreamSources(GfxCmdBufPrimState *state);
void R_ShutdownCmdBufState(GfxCmdBufState *state);
void R_DrawIndexedPrimitive(const GfxCmdBufState *__restrict state,GfxCmdBufPrimState *primState,const GfxDrawPrimArgs *args);
void R_Resolve(const StoreCmdBufContext *context,GfxImage *image);
void Store_SetState(GfxCmdBufState *state,const GfxStateBits *stateBits);
void Store_SetStreamSource(GfxCmdBufPrimState *state,ID3D11Buffer *buffer,unsigned int vertexOffset,unsigned int stride);
void R_HW_ForceSamplerState(ID3D11DeviceContext *device,unsigned int samplerIndex,unsigned int samplerState);
int R_SetIndexDataIndexCount(GfxCmdBufState *state,const unsigned short *indices,int indexCount);
int Store_SetVertexData(GfxCmdBufState *state,const void *data,int vertexCount);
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
    unsigned char pad3[8];
    ID3D11Buffer *ib;
    unsigned char pad4[0x20];
};
static_assert(offsetof(StoreXSurface,flags)==0x2 && sizeof(StoreXSurface)==0x70,"Store StoreXSurface flags/size");
static_assert(offsetof(StoreXSurface,vertexCount)==0x4,"Store StoreXSurface vertexCount");
static_assert(offsetof(StoreXSurface,baseVertIndex)==0x8,"Store StoreXSurface baseVertIndex");
static_assert(offsetof(StoreXSurface,indices)==0x10,"Store StoreXSurface indices");
static_assert(offsetof(StoreXSurface,verts)==0x30,"Store StoreXSurface verts");
static_assert(offsetof(StoreXSurface,vb0)==0x38,"Store StoreXSurface vb0");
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
    void *lightingInfo;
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
static_assert(offsetof(StoreBspSurfNode,lightmapIndex)==0x38 && offsetof(StoreBspSurfNode,reflectionProbeIndex)==0x39 && sizeof(StoreBspSurfNode)==0x60,"Store StoreBspSurfNode");

struct BModelSurface {
    const GfxScaledPlacement *placement;
    const StoreBspSurfNode *surf;
    const ShaderConstantSet *shaderConstSet;
};
static_assert(offsetof(BModelSurface,surf)==0x8 && offsetof(BModelSurface,shaderConstSet)==0x10 && sizeof(BModelSurface)==0x18,"Store BModelSurface");

// GfxWorld's static surfaces and static-model instances (server GfxWorld.dpvs.surfaces and smodelDrawInsts), at their
// Store offsets, in the accessor style of r_rendercmds.h (GfxWorld isn't reconstructed yet).
struct GfxWorld;
inline const StoreBspSurfNode *GfxWorld_surfaces(const GfxWorld *world)
{return *reinterpret_cast<const StoreBspSurfNode *const *>(reinterpret_cast<const char *>(world)+0x4d8);}
inline GfxStaticModelDrawInst *GfxWorld_smodelDrawInsts(GfxWorld *world)
{return *reinterpret_cast<GfxStaticModelDrawInst *const *>(reinterpret_cast<const char *>(world)+0x4e0);}
inline const GfxStaticModelDrawInst *GfxWorld_smodelDrawInsts(const GfxWorld *world)
{return *reinterpret_cast<const GfxStaticModelDrawInst *const *>(reinterpret_cast<const char *>(world)+0x4e0);}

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

struct jqBatchGroup {
    unsigned long long opaque;
};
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
void R_DrawEmissiveFXInternal(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType,int workerCount,unsigned char renderTargetId);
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

struct XModelLodInfo {
    float dist;
    unsigned short numsurfs;
    unsigned short surfIndex;
    int partBits[5];
};
static_assert(offsetof(XModelLodInfo,numsurfs)==0x4 && offsetof(XModelLodInfo,surfIndex)==0x6 && sizeof(XModelLodInfo)==0x1c,"Store XModelLodInfo");

struct XModel {
    const char *name;
    unsigned char numBones;
    unsigned char numRootBones;
    unsigned char numsurfs;
    unsigned char lodRampType;
    unsigned char pad0[4];
    unsigned short *boneNames;
    unsigned char *parentList;
    short *quats;
    float *trans;
    unsigned char *partClassification;
    void *baseMat;
    StoreXSurface *surfs;
    Material **materialHandles;
    XModelLodInfo lodInfo[4];
};
static_assert(offsetof(XModel,numsurfs)==0xa && offsetof(XModel,surfs)==0x40 && offsetof(XModel,lodInfo)==0x50,"Store XModel");



struct GfxScene {
    unsigned char drawSurfPools[0xdfd10];
    int maxDrawSurfCount[50];
    volatile int drawSurfCount[50];
    unsigned long long *drawSurfs[50];
};
static_assert(offsetof(GfxScene,maxDrawSurfCount)==0xdfd10 && offsetof(GfxScene,drawSurfCount)==0xdfdd8 && offsetof(GfxScene,drawSurfs)==0xdfea0,"Store GfxScene");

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

inline const sunflare_t *GfxWorld_sun(const GfxWorld *world)
{return reinterpret_cast<const sunflare_t *>(reinterpret_cast<const char *>(world)+0x350);}
inline unsigned int GfxWorld_smodelCount(const GfxWorld *world)
{return *reinterpret_cast<const unsigned int *>(reinterpret_cast<const char *>(world)+0x458);}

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

inline FxCodeMeshData *GfxBackEndData_codeMeshes(GfxBackEndData *data)
{return reinterpret_cast<FxCodeMeshData *>(reinterpret_cast<char *>(data)+0x40000);}
inline volatile int *GfxBackEndData_codeMeshCount(GfxBackEndData *data)
{return reinterpret_cast<volatile int *>(reinterpret_cast<char *>(data)+0x4b59b4);}
inline const GfxWorkerData *GfxBackEndData_workerData(const GfxBackEndData *data)
{return reinterpret_cast<const GfxWorkerData *>(reinterpret_cast<const char *>(data)+0x4bea60);}
inline const GfxSunShadowPartition *GfxBackEndData_sunShadowPartitions(const GfxBackEndData *data)
{return reinterpret_cast<const GfxSunShadowPartition *>(reinterpret_cast<const char *>(data)+0x4d6140);}


void R_DrawPostBlur_Target(const GfxViewInfo *viewInfo,unsigned char renderTarget);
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

struct Ui3dStatus {
    bool isInitialized;
    bool isAllocated;
    bool usePingPongBuffer;
    unsigned char pad;
    int renderTargetLocation;
};
static_assert(offsetof(Ui3dStatus,renderTargetLocation)==0x4 && sizeof(Ui3dStatus)==0x8,"Store Ui3dStatus");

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

struct GfxPostFxInfo {
    unsigned char bytes[0xe98];
};
static_assert(sizeof(GfxPostFxInfo)==0xe98,"Store GfxPostFxInfo");

struct GfxBackEndData {
    unsigned char bytes[0x4d6e00];
};
static_assert(sizeof(GfxBackEndData)==0x4d6e00,"Store GfxBackEndData");

inline GfxMeshData *&GfxBackEndData_codeMeshPtr(GfxBackEndData *data)
{return *reinterpret_cast<GfxMeshData **>(reinterpret_cast<char *>(data)+0x122c00);}
inline GfxMeshData *GfxBackEndData_markMesh(GfxBackEndData *data)
{return reinterpret_cast<GfxMeshData *>(reinterpret_cast<char *>(data)+0x122c10);}
inline GfxMeshData *GfxBackEndData_glassMesh(GfxBackEndData *data)
{return reinterpret_cast<GfxMeshData *>(reinterpret_cast<char *>(data)+0x122c50);}
inline void *&GfxBackEndData_tempSkinBuf(GfxBackEndData *data)
{return *reinterpret_cast<void **>(reinterpret_cast<char *>(data)+0x4be9e0);}
inline ID3D11Query *&GfxBackEndData_endFence(GfxBackEndData *data)
{return *reinterpret_cast<ID3D11Query **>(reinterpret_cast<char *>(data)+0x4be9e8);}
inline unsigned int &GfxBackEndData_viewInfoCount(GfxBackEndData *data)
{return *reinterpret_cast<unsigned int *>(reinterpret_cast<char *>(data)+0x4bea54);}
inline const unsigned int &GfxBackEndData_viewInfoCount(const GfxBackEndData *data)
{return *reinterpret_cast<const unsigned int *>(reinterpret_cast<const char *>(data)+0x4bea54);}
inline GfxViewInfo *&GfxBackEndData_viewInfo(GfxBackEndData *data)
{return *reinterpret_cast<GfxViewInfo **>(reinterpret_cast<char *>(data)+0x4bea58);}
inline GfxWorkerData *GfxBackEndData_workerData(GfxBackEndData *data)
{return reinterpret_cast<GfxWorkerData *>(reinterpret_cast<char *>(data)+0x4bea60);}
inline const GfxUI3DBackend *GfxBackEndData_rbUI3D(const GfxBackEndData *data)
{return reinterpret_cast<const GfxUI3DBackend *>(reinterpret_cast<const char *>(data)+0x4bfd00);}
inline const GfxQRCodeBackend *GfxBackEndData_rbQRCode(const GfxBackEndData *data)
{return reinterpret_cast<const GfxQRCodeBackend *>(reinterpret_cast<const char *>(data)+0x4bfdfc);}
inline const void *&GfxBackEndData_cmds(GfxBackEndData *data)
{return *reinterpret_cast<const void **>(reinterpret_cast<char *>(data)+0x4bfec0);}
inline const void *&GfxBackEndData_compositingCmds(GfxBackEndData *data)
{return *reinterpret_cast<const void **>(reinterpret_cast<char *>(data)+0x4bfec8);}
inline unsigned int &GfxBackEndData_drawType(GfxBackEndData *data)
{return *reinterpret_cast<unsigned int *>(reinterpret_cast<char *>(data)+0x4c0054);}

struct TempRenderTargetSlot {
    GfxImage *image;
    int pad;
    int inUse;
};
static_assert(offsetof(TempRenderTargetSlot,inUse)==0xc && sizeof(TempRenderTargetSlot)==0x10,"Store TempRenderTargetSlot");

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
    unsigned char tail[0x84];
};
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
void R_SetQuadMeshData(GfxMeshData *mesh,float x,float y,float w,float h);
void R_ForceDefaultSamplers();
void BinkMoviePlayer_ReleaseImages(CinematicTextureSet *textureSet);
int BinkMoviePlayer_MakeBinkTexturePC(unsigned int width,unsigned int height,int sysMem,DXGI_FORMAT format,unsigned int bytesPerPixel,ID3D11Texture2D **texture,void **ptr,unsigned int *pitch,unsigned int *outSize);
void BinkMoviePlayer_MakeBinkDrawTextures();
void BinkMoviePlayer_UnlockTextures();
void BinkMoviePlayer_LockTextures();
unsigned int R_GetDirectDrawAvailableVidMem(GUID *guid);
unsigned int R_GetDirectDrawTotalVidMem(GUID *guid);
#endif
