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
    unsigned char info[0x14];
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
    unsigned char pad0[4];
    unsigned short vertexCount;
    unsigned short triCount;
    unsigned char pad1[8];
    const unsigned short *indices;
    unsigned char pad2[0x18];
    const void *verts;
    unsigned char pad3[0x10];
    ID3D11Buffer *ib;
};
static_assert(offsetof(StoreXSurface,vertexCount)==0x4,"Store StoreXSurface vertexCount");
static_assert(offsetof(StoreXSurface,indices)==0x10,"Store StoreXSurface indices");
static_assert(offsetof(StoreXSurface,verts)==0x30,"Store StoreXSurface verts");
static_assert(offsetof(StoreXSurface,ib)==0x48,"Store StoreXSurface ib");

struct GfxStaticModelDrawInst {
    float cullDist;
    float origin[3];
    float axis[3][3];
    float scale;
    unsigned char pad[0x98];
};
static_assert(offsetof(GfxStaticModelDrawInst,origin)==0x4,"Store GfxStaticModelDrawInst origin");
static_assert(offsetof(GfxStaticModelDrawInst,axis)==0x10,"Store GfxStaticModelDrawInst axis");
static_assert(offsetof(GfxStaticModelDrawInst,scale)==0x34,"Store GfxStaticModelDrawInst scale");
static_assert(sizeof(GfxStaticModelDrawInst)==0xd0,"Store GfxStaticModelDrawInst");

struct StoreStaticModelDrawSurf {
    unsigned char pad0[0x10];
    unsigned int instCount;
    unsigned int pad1;
    const unsigned short *instIndices;
    unsigned char pad2[0xc];
    float lightingOrigin[3];
    float cullDist;
    unsigned int pad3;
    const StoreXSurface *xsurf;
};
static_assert(offsetof(StoreStaticModelDrawSurf,instCount)==0x10,"Store StoreStaticModelDrawSurf instCount");
static_assert(offsetof(StoreStaticModelDrawSurf,instIndices)==0x18,"Store StoreStaticModelDrawSurf instIndices");
static_assert(offsetof(StoreStaticModelDrawSurf,lightingOrigin)==0x2c,"Store StoreStaticModelDrawSurf lightingOrigin");
static_assert(offsetof(StoreStaticModelDrawSurf,cullDist)==0x38,"Store StoreStaticModelDrawSurf cullDist");
static_assert(offsetof(StoreStaticModelDrawSurf,xsurf)==0x40,"Store StoreStaticModelDrawSurf xsurf");

// GfxWorld's static-model instances (server GfxWorld.dpvs.smodelDrawInsts), at the Store offset, in the accessor style
// of r_rendercmds.h (GfxWorld isn't reconstructed yet).
struct GfxWorld;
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
void R_DrawStaticModelDrawSurfNonOptimized(const StoreStaticModelDrawSurfList *list,const StoreCmdBufContext *context);
#endif
