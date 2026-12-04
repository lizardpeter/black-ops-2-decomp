#pragma once
#ifdef T6_STORE
#include <stddef.h>
#include "gfx_d3d/r_buffer_store.h"
// The Store's (x64) command-buffer state. Field names and order are the server PDB's (types.h GfxCmdBufState,
// GfxCmdBufPrimState, GfxCmdBufSourceState, GfxCmdBufInput, GfxViewParms, GfxTextureOverride); offsets are the
// Store's, measured from the code. Only the fields reconstructed code reads are named; the rest is padding, so these
// are not claims that the complete structures are known.
struct GfxImage;
struct Material;
struct MaterialTechnique;
struct MaterialPass;
struct MaterialPixelShader;
struct MaterialVertexShader;
struct ID3D11DeviceContext;
struct ID3D11InputLayout;
struct ID3D11BlendState;
struct ID3D11DepthStencilState;
struct ID3D11RasterizerState;
struct ID3D11ShaderResourceView;

// The server's depth-range types. The engine draws with reversed depth: "near" is the larger viewport depth.
enum GfxDepthRangeType : int {
    GFX_DEPTH_RANGE_SCENE = 0,
    GFX_DEPTH_RANGE_VIEWMODEL = 0x40000000,
    GFX_DEPTH_RANGE_FULL = -1
};

enum GfxViewMode : int {
    VIEW_MODE_NONE = 0,
    VIEW_MODE_3D = 1,
    VIEW_MODE_2D = 2,
    VIEW_MODE_IDENTITY = 3
};

enum GfxViewportBehavior : unsigned char {
    GFX_USE_VIEWPORT_FOR_VIEW = 0,
    GFX_USE_VIEWPORT_FULL = 1
};

enum MaterialUpdateFrequency : int {
    MTL_UPDATE_PER_PRIM = 0,
    MTL_UPDATE_PER_OBJECT = 1,
    MTL_UPDATE_RARELY = 2,
    MTL_UPDATE_CUSTOM = 3
};

struct GfxViewport {int x,y,width,height;};
static_assert(sizeof(GfxViewport)==0x10,"Store GfxViewport");

struct GfxMatrix {
    float m[4][4];
};
static_assert(sizeof(GfxMatrix)==0x40,"Store GfxMatrix");

struct GfxCodeMatrices {
    GfxMatrix matrix[32];
};
static_assert(sizeof(GfxCodeMatrices)==0x800,"Store GfxCodeMatrices");

struct GfxPlacement {
    float quat[4];
    float origin[3];
};
struct GfxScaledPlacement {
    GfxPlacement base;
    float scale;
};
static_assert(sizeof(GfxScaledPlacement)==0x20,"Store GfxScaledPlacement");

struct GfxSceneDef {
    int time;
    float floatTime;
    float viewOffset[3];
};
static_assert(sizeof(GfxSceneDef)==0x14,"Store GfxSceneDef");

struct GfxViewParms {
    GfxMatrix viewMatrix;
    GfxMatrix projectionMatrix;
    GfxMatrix viewProjectionMatrix;
    GfxMatrix inverseViewProjectionMatrix;
    float origin[4];
    float axis[3][3];
    float depthHackNearClip;
    float zNear;
    float zFar;
    int bspCellIndex;
    unsigned char pad[0xc];
};
static_assert(offsetof(GfxViewParms,origin)==0x100,"Store GfxViewParms origin");
static_assert(offsetof(GfxViewParms,depthHackNearClip)==0x134,"Store GfxViewParms depthHackNearClip");
static_assert(sizeof(GfxViewParms)==0x150,"Store GfxViewParms");

// GfxIndexBufferState (server: 0x10 bytes; Store: 0x18). GfxVertexBufferState is in r_buffer_store.h.
struct GfxIndexBufferState {int used,total;ID3D11Buffer *buffer;unsigned short *indices;};
static_assert(sizeof(GfxIndexBufferState)==24,"Store GfxIndexBufferState");

// GfxTextureOverride (server: 0x20 bytes; Store: 0x28).
struct GfxTextureOverride {
    short prev;
    unsigned char type;
    unsigned char pad;
    unsigned int dobjModelMask;
    const Material *mat;
    union {
        struct {
            const GfxImage *img1;
            const GfxImage *img2;
        } image;
        struct {
            const Material *mat1;
            const Material *mat2;
        } material;
        struct {
            unsigned int constIdx;
            float value[4];
        } shaderConst;
    };
};
static_assert(sizeof(GfxTextureOverride)==0x28,"Store GfxTextureOverride");

enum LightHasShadowMap : int {
    LIGHT_HAS_SHADOWMAP = 0,
    LIGHT_HAS_NO_SHADOWMAP = 1
};

struct GfxEntity {
    unsigned int renderFxFlags;
    float materialTime;
    float destructibleBurnAmount;
    int textureOverrideIndex;
};
static_assert(offsetof(GfxEntity,textureOverrideIndex)==0xc && sizeof(GfxEntity)==0x10,"Store GfxEntity");

struct GfxLightDef;
struct GfxLight {
    unsigned char type;
    unsigned char canUseShadowMap;
    unsigned char shadowmapVolume;
    unsigned char pad0;
    short cullDist;
    unsigned char pad1[2];
    float color[3];
    float dir[3];
    float origin[3];
    float radius;
    float cosHalfFovOuter;
    float cosHalfFovInner;
    int exponent;
    unsigned int spotShadowIndex;
    unsigned char pad2[0x110];
    GfxLightDef *def;
    unsigned char pad3[8];
};
static_assert(offsetof(GfxLight,spotShadowIndex)==0x3c,"Store GfxLight spotShadowIndex");
static_assert(offsetof(GfxLight,def)==0x150,"Store GfxLight def");
static_assert(sizeof(GfxLight)==0x160,"Store GfxLight");

struct GfxSunShadow {
    GfxMatrix lookupMatrix;
};
static_assert(offsetof(GfxSunShadow,lookupMatrix)==0x0,"Store GfxSunShadow lookupMatrix");

struct GfxSpotShadow {
    GfxViewParms shadowViewParms;
    GfxMatrix lookupMatrix;
    unsigned char shadowableLightIndex;
    unsigned char flags;
    unsigned char pad0[6];
    const GfxLight *light;
    float fade;
    unsigned char pad1[4];
    void *spotShadowRenderTarget;
    unsigned char renderTargetId;
    unsigned char pad1b[3];
    GfxViewport viewport;
    unsigned char pad1c[4];
    GfxImage *image;
    float pixelAdjust[4];
    int clearScreen;
    unsigned char pad2[0xc];
};
static_assert(offsetof(GfxSpotShadow,lookupMatrix)==0x150,"Store GfxSpotShadow lookupMatrix");
static_assert(offsetof(GfxSpotShadow,fade)==0x1a0,"Store GfxSpotShadow fade");
static_assert(offsetof(GfxSpotShadow,image)==0x1c8,"Store GfxSpotShadow image");
static_assert(offsetof(GfxSpotShadow,pixelAdjust)==0x1d0,"Store GfxSpotShadow pixelAdjust");
static_assert(sizeof(GfxSpotShadow)==0x1f0,"Store GfxSpotShadow");

struct GfxLightingInfo {
    unsigned char primaryLightIndex;
    unsigned char reflectionProbeIndex;
    unsigned short lightingHandle;
};
static_assert(sizeof(GfxLightingInfo)==0x4,"Store GfxLightingInfo");

struct FxCodeMeshData {
    unsigned int triCount;
    unsigned int pad0;
    unsigned short *indices;
    unsigned short argOffset;
    unsigned short argCount;
    GfxLightingInfo lightingInfo;
};
static_assert(offsetof(FxCodeMeshData,indices)==0x8,"Store FxCodeMeshData indices");
static_assert(offsetof(FxCodeMeshData,argOffset)==0x10,"Store FxCodeMeshData argOffset");
static_assert(offsetof(FxCodeMeshData,argCount)==0x12,"Store FxCodeMeshData argCount");
static_assert(offsetof(FxCodeMeshData,lightingInfo)==0x14,"Store FxCodeMeshData lightingInfo");
static_assert(sizeof(FxCodeMeshData)==0x18,"Store FxCodeMeshData");


struct FxMarkMeshData {
    unsigned int triCount;
    unsigned int pad0;
    unsigned short *indices;
    unsigned short modelIndex;
    unsigned char modelTypeAndSurf;
    unsigned char pad1[5];
};
static_assert(offsetof(FxMarkMeshData,indices)==0x8,"Store FxMarkMeshData indices");
static_assert(offsetof(FxMarkMeshData,modelIndex)==0x10,"Store FxMarkMeshData modelIndex");
static_assert(offsetof(FxMarkMeshData,modelTypeAndSurf)==0x12,"Store FxMarkMeshData modelTypeAndSurf");
static_assert(sizeof(FxMarkMeshData)==0x18,"Store FxMarkMeshData");

struct GfxParticleCloud {
    GfxScaledPlacement placement;
    float velDirWorld[3];
    unsigned char color[4];
    float radius[2];
    unsigned short count;
    unsigned short offset;
    unsigned char gaussian;
    unsigned char pad[3];
};
static_assert(offsetof(GfxParticleCloud,velDirWorld)==0x20,"Store GfxParticleCloud velDirWorld");
static_assert(offsetof(GfxParticleCloud,color)==0x2c,"Store GfxParticleCloud color");
static_assert(offsetof(GfxParticleCloud,radius)==0x30,"Store GfxParticleCloud radius");
static_assert(offsetof(GfxParticleCloud,count)==0x38,"Store GfxParticleCloud count");
static_assert(offsetof(GfxParticleCloud,offset)==0x3a,"Store GfxParticleCloud offset");
static_assert(offsetof(GfxParticleCloud,gaussian)==0x3c,"Store GfxParticleCloud gaussian");
static_assert(sizeof(GfxParticleCloud)==0x40,"Store GfxParticleCloud");

// GfxBackEndData accessors at their Store offsets, in the style of r_rendercmds.h (the type isn't reconstructed whole yet).
struct GfxBackEndData;
inline const FxCodeMeshData *GfxBackEndData_codeMeshes(const GfxBackEndData *data)
{return reinterpret_cast<const FxCodeMeshData *>(reinterpret_cast<const char *>(data)+0x40000);}
inline const unsigned int *GfxBackEndData_primDrawSurfsBuf(const GfxBackEndData *data)
{return reinterpret_cast<const unsigned int *>(reinterpret_cast<const char *>(data)+0x4c000);}
inline const float (*GfxBackEndData_codeMeshArgs(const GfxBackEndData *data))[4]
{return reinterpret_cast<const float (*)[4]>(reinterpret_cast<const char *>(data)+0xddc00);}
inline const GfxParticleCloud *GfxBackEndData_clouds(const GfxBackEndData *data)
{return reinterpret_cast<const GfxParticleCloud *>(reinterpret_cast<const char *>(data)+0xdec00);}
inline const GfxMeshData *GfxBackEndData_codeMeshPtr(const GfxBackEndData *data)
{return *reinterpret_cast<const GfxMeshData *const *>(reinterpret_cast<const char *>(data)+0x122c00);}
inline const GfxMeshData *GfxBackEndData_markMesh(const GfxBackEndData *data)
{return reinterpret_cast<const GfxMeshData *>(reinterpret_cast<const char *>(data)+0x122c10);}
inline const FxMarkMeshData *GfxBackEndData_markMeshes(const GfxBackEndData *data)
{return reinterpret_cast<const FxMarkMeshData *>(reinterpret_cast<const char *>(data)+0x4b59c0);}
inline GfxVertexBufferState *GfxBackEndData_skinnedCacheVb(const GfxBackEndData *data)
{return *reinterpret_cast<GfxVertexBufferState *const *>(reinterpret_cast<const char *>(data)+0x4be9c0);}
inline GfxIndexBufferState *GfxBackEndData_dynamicIndexBuffer(const GfxBackEndData *data)
{return *reinterpret_cast<GfxIndexBufferState *const *>(reinterpret_cast<const char *>(data)+0x4be9d0);}
inline GfxVertexBufferState *GfxBackEndData_dynamicVertexBuffer(const GfxBackEndData *data)
{return *reinterpret_cast<GfxVertexBufferState *const *>(reinterpret_cast<const char *>(data)+0x4be9d8);}
inline int GfxBackEndData_hideMatureContent(const GfxBackEndData *data)
{return *reinterpret_cast<const int *>(reinterpret_cast<const char *>(data)+0x4c005c);}
inline const GfxTextureOverride *GfxBackEndData_textureOverrides(const GfxBackEndData *data)
{return reinterpret_cast<const GfxTextureOverride *>(reinterpret_cast<const char *>(data)+0x4ab9b0);}
inline const unsigned char *GfxBackEndData_lodData(const GfxBackEndData *data,unsigned int viewInfoIndex)
{return reinterpret_cast<const unsigned char *>(data)+0xcc000+static_cast<size_t>(viewInfoIndex)*0x4000;}
inline unsigned char GfxBackEndData_primaryLightTechType(const GfxBackEndData *data,unsigned int surfType,unsigned int primaryLightIndex)
{return *(reinterpret_cast<const unsigned char *>(data)+0xdcc00+(static_cast<size_t>(surfType)<<8)+primaryLightIndex);}
inline const unsigned char *GfxBackEndData_shadowableLightHasShadowMap(const GfxBackEndData *data)
{return reinterpret_cast<const unsigned char *>(data)+0x4a6c98;}
inline const GfxEntity *GfxBackEndData_gfxEnts(const GfxBackEndData *data)
{return reinterpret_cast<const GfxEntity *>(reinterpret_cast<const char *>(data)+0x4a6da8);}
inline const GfxLight *GfxBackEndData_shadowableLights(const GfxBackEndData *data)
{return reinterpret_cast<const GfxLight *>(reinterpret_cast<const char *>(data)+0x4c0070);}
inline const GfxSunShadow *GfxBackEndData_sunShadow(const GfxBackEndData *data)
{return reinterpret_cast<const GfxSunShadow *>(reinterpret_cast<const char *>(data)+0x4d6090);}
inline const GfxSpotShadow *GfxBackEndData_spotShadows(const GfxBackEndData *data)
{return reinterpret_cast<const GfxSpotShadow *>(reinterpret_cast<const char *>(data)+0x4d6510);}

struct ShaderConstantSet {
    float value[7][4];
    unsigned char constantSource[7];
    unsigned char used;
};
static_assert(offsetof(ShaderConstantSet,constantSource)==0x70 && offsetof(ShaderConstantSet,used)==0x77 && sizeof(ShaderConstantSet)==0x78,"Store ShaderConstantSet");
inline const ShaderConstantSet *GfxBackEndData_shaderConstantSets(const GfxBackEndData *data)
{return reinterpret_cast<const ShaderConstantSet *>(reinterpret_cast<const char *>(data)+0x4a7dac);}

struct GfxCmdBufInput {
    float consts[211][4];
    GfxImage *codeImages[55];
    unsigned char codeImageSamplerStates[55];
    unsigned char pad[1];
    const GfxBackEndData *data;
    unsigned char padTail[8];
};
static_assert(offsetof(GfxCmdBufInput,codeImages)==0xd30,"Store GfxCmdBufInput codeImages");
static_assert(offsetof(GfxCmdBufInput,codeImageSamplerStates)==0xee8,"Store GfxCmdBufInput codeImageSamplerStates");
static_assert(offsetof(GfxCmdBufInput,data)==0xf20,"Store GfxCmdBufInput data");
static_assert(sizeof(GfxCmdBufInput)==0xf30,"Store GfxCmdBufInput");

struct GfxCmdBufSourceState {
    GfxCodeMatrices matrices;
    GfxCmdBufInput input;
    GfxViewParms viewParms;
    GfxMatrix shadowLookupMatrix;
    unsigned short constVersions[243];
    unsigned short matrixVersions[8];
    unsigned char pad0[0xa];
    float eyeOffset[4];
    unsigned int shadowableLightForShadowLookupMatrix;
    unsigned char pad1[4];
    const GfxScaledPlacement *objectPlacement;
    const GfxViewParms *viewParms3D;
    unsigned int depthHackFlags;
    GfxScaledPlacement skinnedPlacement;
    int cameraView;
    GfxViewMode viewMode;
    GfxSceneDef sceneDef;
    GfxViewport sceneViewport;
    GfxViewport scissorViewport;
    float materialTime;
    float destructibleBurnAmount;
    unsigned char viewportBehavior;
    unsigned char pad2[3];
    int renderTargetWidth;
    int renderTargetHeight;
    bool viewportIsDirty;
    bool scissorEnabled;
    unsigned char pad3[2];
    unsigned int shadowableLightIndex;
    unsigned char pad4[0xc];
};
static_assert(offsetof(GfxCmdBufSourceState,input)==0x800,"Store source input");
static_assert(offsetof(GfxCmdBufSourceState,viewParms)==0x1730,"Store source viewParms");
static_assert(offsetof(GfxCmdBufSourceState,shadowLookupMatrix)==0x1880,"Store source shadowLookupMatrix");
static_assert(offsetof(GfxCmdBufSourceState,constVersions)==0x18c0,"Store source constVersions");
static_assert(offsetof(GfxCmdBufSourceState,matrixVersions)==0x1aa6,"Store source matrixVersions");
static_assert(offsetof(GfxCmdBufSourceState,eyeOffset)==0x1ac0,"Store source eyeOffset");
static_assert(offsetof(GfxCmdBufSourceState,viewParms3D)==0x1ae0,"Store source viewParms3D");
static_assert(offsetof(GfxCmdBufSourceState,depthHackFlags)==0x1ae8,"Store source depthHackFlags");
static_assert(offsetof(GfxCmdBufSourceState,skinnedPlacement)==0x1aec,"Store source skinnedPlacement");
static_assert(offsetof(GfxCmdBufSourceState,cameraView)==0x1b0c,"Store source cameraView");
static_assert(offsetof(GfxCmdBufSourceState,viewMode)==0x1b10,"Store source viewMode");
static_assert(offsetof(GfxCmdBufSourceState,sceneDef)==0x1b14,"Store source sceneDef");
static_assert(offsetof(GfxCmdBufSourceState,sceneViewport)==0x1b28,"Store source sceneViewport");
static_assert(offsetof(GfxCmdBufSourceState,materialTime)==0x1b48,"Store source materialTime");
static_assert(offsetof(GfxCmdBufSourceState,viewportBehavior)==0x1b50,"Store source viewportBehavior");
static_assert(offsetof(GfxCmdBufSourceState,renderTargetWidth)==0x1b54,"Store source renderTargetWidth");
static_assert(offsetof(GfxCmdBufSourceState,renderTargetHeight)==0x1b58,"Store source renderTargetHeight");
static_assert(offsetof(GfxCmdBufSourceState,viewportIsDirty)==0x1b5c,"Store source viewportIsDirty");
static_assert(sizeof(GfxCmdBufSourceState)==0x1b70,"Store GfxCmdBufSourceState");

struct GfxCmdBufPrimState {
    ID3D11DeviceContext *device;
    ID3D11Buffer *indexBuffer;
    int vertDeclType;                 // MaterialVertexDeclType
    struct {                          // the server's streams, as three parallel arrays (IASetVertexBuffers takes them so)
        unsigned strides[3];
        unsigned pad;
        ID3D11Buffer *vbs[3];
        unsigned offsets[3];
    } streams;
    ID3D11InputLayout *vertexDecl;
    alignas(16) unsigned char constantsBuffer[0x1060];   // __m128[262] on the server
    unsigned char *constants[4];
    bool constantsDirty[4];
    unsigned char frameStats[0xc];           // GfxFrameStats
};
static_assert(offsetof(GfxCmdBufPrimState,streams.strides)==0x18,"Store prim strides");
static_assert(offsetof(GfxCmdBufPrimState,streams.vbs)==0x28,"Store prim vbs");
static_assert(offsetof(GfxCmdBufPrimState,streams.offsets)==0x40,"Store prim offsets");
static_assert(offsetof(GfxCmdBufPrimState,vertexDecl)==0x50,"Store prim vertexDecl");
static_assert(offsetof(GfxCmdBufPrimState,constants)==0x10c0,"Store prim constants");
static_assert(offsetof(GfxCmdBufPrimState,constantsDirty)==0x10e0,"Store prim constantsDirty");
static_assert(sizeof(GfxCmdBufPrimState)==0x10f0,"Store GfxCmdBufPrimState");

struct GfxCmdBufState {
    unsigned char refSamplerState[16];
    unsigned samplerState[16];
    GfxImage *samplerTexture[16];     // the server's const GfxTexture *; the Store compares them with GfxImage pointers
    GfxCmdBufPrimState prim;
    const Material *material;
    unsigned char techType;
    const MaterialTechnique *technique;
    const MaterialPass *pass;
    unsigned passIndex;
    GfxDepthRangeType depthRangeType;
    float depthRangeNear;
    float depthRangeFar;
    alignas(16) unsigned char vertexConstBuffer[0x20c0];
    unsigned long long *vertexConstState[4];
    alignas(16) unsigned char pixelConstBuffer[0x20c0];
    unsigned long long *pixelConstState[4];
    unsigned char alphaRef[8];
    ID3D11BlendState *blendState;
    ID3D11DepthStencilState *depthStencilState;
    ID3D11RasterizerState *rasterizerState;
    const MaterialPixelShader *pixelShader;
    const MaterialVertexShader *vertexShader;
    GfxViewport viewport;
    GfxViewport scissor;
    int scissorEnabled;
    unsigned char renderTargetId;
    int stateOverride;
    const GfxBackEndData *backEndData;
    unsigned long long padTail;
};
static_assert(offsetof(GfxCmdBufState,prim)==0xd0,"Store state prim");
static_assert(offsetof(GfxCmdBufState,material)==0x11c0,"Store state material");
static_assert(offsetof(GfxCmdBufState,pass)==0x11d8,"Store state pass");
static_assert(offsetof(GfxCmdBufState,depthRangeType)==0x11e4,"Store state depthRangeType");
static_assert(offsetof(GfxCmdBufState,depthRangeFar)==0x11ec,"Store state depthRangeFar");
static_assert(offsetof(GfxCmdBufState,vertexConstBuffer)==0x11f0,"Store state vertexConstBuffer");
static_assert(offsetof(GfxCmdBufState,vertexConstState)==0x32b0,"Store state vertexConstState");
static_assert(offsetof(GfxCmdBufState,pixelConstBuffer)==0x32d0,"Store state pixelConstBuffer");
static_assert(offsetof(GfxCmdBufState,pixelConstState)==0x5390,"Store state pixelConstState");
static_assert(offsetof(GfxCmdBufState,blendState)==0x53b8,"Store state blendState");
static_assert(offsetof(GfxCmdBufState,vertexShader)==0x53d8,"Store state vertexShader");
static_assert(offsetof(GfxCmdBufState,viewport)==0x53e0,"Store state viewport");
static_assert(offsetof(GfxCmdBufState,renderTargetId)==0x5404,"Store state renderTargetId");
static_assert(offsetof(GfxCmdBufState,backEndData)==0x5410,"Store state backEndData");
static_assert(sizeof(GfxCmdBufState)==0x5420,"Store GfxCmdBufState");

struct StoreCmdBufContext {GfxCmdBufSourceState *source; GfxCmdBufState *state;};
void Store_ResetWorldMatrix(GfxCmdBufSourceState *source);
void Store_Set3DView(GfxCmdBufSourceState *source);
void R_SetRenderTarget(const StoreCmdBufContext *context,unsigned char target);
void Store_ClearScreen(GfxCmdBufState *state,unsigned char mask,const float *color,float depth,unsigned char stencil);
void R_InitCmdBufSourceState(GfxCmdBufSourceState *source,const GfxCmdBufInput *input,int cameraView);
void R_SetDebugShaderFeatures(GfxCmdBufSourceState *source);
void R_GetViewport(const GfxCmdBufSourceState *source,GfxViewport *outViewport);
void R_UpdateViewport(GfxCmdBufSourceState *source,GfxViewport *viewport);
void R_Set2D(GfxCmdBufSourceState *source);
int R_UpdateCodeConstantFromVec4(GfxCmdBufSourceState *source,unsigned int constant,const float *value);
void RB_SaveCurrentShaderConstantSetValues(ShaderConstantSet *destSet,const GfxCmdBufSourceState *gfxSourceState,const ShaderConstantSet *srcSet);
void R_TextureOverride(const GfxBackEndData *__restrict data,const StoreCmdBufContext *context,unsigned int modelIndex,int textureOverride);
struct GfxDrawConsts {
    float outdoorLookupMatrix[4][4];
    GfxScaledPlacement identityPlacement;
};
static_assert(offsetof(GfxDrawConsts,identityPlacement)==0x40 && sizeof(GfxDrawConsts)==0x60,"Store GfxDrawConsts");

struct GfxCmdBuf {
    ID3D11DeviceContext *device;
    void **commandList;
    unsigned short viewIndex;
    unsigned short deviceIndex;
    unsigned int pad;
};
static_assert(offsetof(GfxCmdBuf,device)==0x0,"Store GfxCmdBuf device");


struct GfxUI3DBackend {
    GfxViewport viewport[6];
    float uvSetup[6][4];
    int renderCmdCount[6];
    int renderCmdThatDrawsSomethingCount[6];
    int totalRenderCmds;
    int totalRenderCmdsThatDrawsSomething;
    float blurRadius;
};
static_assert(offsetof(GfxUI3DBackend,uvSetup)==0x60 && sizeof(GfxUI3DBackend)==0xfc,"Store GfxUI3DBackend");

struct GfxQRCodeBackend {
    float scale[12][4];
};
static_assert(sizeof(GfxQRCodeBackend)==0xc0,"Store GfxQRCodeBackend");

struct GfxViewRenderControl {
    unsigned char mainSceneMSAA;
    unsigned char mainScene;
    unsigned char mainSceneFinal;
    unsigned char mainSceneSaved;
    unsigned char extraCamSamplerRenderTarget;
    unsigned char ui3d;
    unsigned char pad[2];
    unsigned int renderingMode;
    unsigned int additionalPostFX;
};
static_assert(sizeof(GfxViewRenderControl)==0x10,"Store GfxViewRenderControl");

struct GfxDrawSurfListInfo;
struct GfxViewInfo {
    GfxViewParms viewParms;
    GfxViewport sceneViewport;
    GfxViewport displayViewport;
    GfxViewport scissorViewport;
    GfxSceneDef sceneDef;
    int dynamicShadowType;
    int localClientNum;
    int viewInfoIndex;
    int isRenderingFullScreen;
    int playerTeleported;
    unsigned char pad0[8];
    GfxLight visibleLights[4];
    int visibleLightCount;
    float frustumPlanes[4][4];
    float charPrimaryLightScale[2];
    unsigned char pad1[4];
    void *postFxInfo;
    const void *cmds;
    float sunVisibility;
    float adsZScale;
    void *fullSceneViewMesh;
    GfxDrawSurfListInfo *drawList;
    GfxCmdBufInput *input;
    unsigned char hdrRenderingMode;
    unsigned char pad2[3];
    GfxViewRenderControl sceneComposition;
    GfxUI3DBackend rbUI3D;
    GfxQRCodeBackend rbQRCode;
    bool isExtraCamera;
    unsigned char pad3[3];
    int noLodCullOut;
    float lodScaleRigid;
    float lodScaleSkinned;
    float postEmissiveBrightening;
    unsigned char pad4[0xc];
    GfxViewParms weaponViewParms;
    bool sonarRenderTargetInUse;
    unsigned char pad5[3];
    float sonarBlur;
    unsigned char pad6[8];
    GfxViewParms sonarViewParms;
    bool sonarUseThermalMaterial;
    bool sonarOverrideBlend;
    bool drawInfrared;
    bool drawPostBlur;
    bool drawWaypointsPostBloom;
    unsigned char pad7[3];
    int splitscreenBlurEdges;
    bool needResolveOpaque;
    unsigned char pad8;
    short lutScriptIndex;
    unsigned char pad9[0x10];
};
static_assert(offsetof(GfxViewInfo,sceneDef)==0x180,"Store GfxViewInfo sceneDef");
static_assert(offsetof(GfxViewInfo,viewInfoIndex)==0x19c,"Store GfxViewInfo viewInfoIndex");
static_assert(offsetof(GfxViewInfo,isRenderingFullScreen)==0x1a0,"Store GfxViewInfo isRenderingFullScreen");
static_assert(offsetof(GfxViewInfo,drawList)==0x7a0,"Store GfxViewInfo drawList");
static_assert(offsetof(GfxViewInfo,input)==0x7a8,"Store GfxViewInfo input");
static_assert(offsetof(GfxViewInfo,sceneComposition)==0x7b4,"Store GfxViewInfo sceneComposition");
static_assert(offsetof(GfxViewInfo,rbUI3D)==0x7c4,"Store GfxViewInfo rbUI3D");
static_assert(offsetof(GfxViewInfo,rbQRCode)==0x8c0,"Store GfxViewInfo rbQRCode");
static_assert(offsetof(GfxViewInfo,isExtraCamera)==0x980,"Store GfxViewInfo isExtraCamera");
static_assert(offsetof(GfxViewInfo,weaponViewParms)==0x9a0,"Store GfxViewInfo weaponViewParms");
static_assert(offsetof(GfxViewInfo,sonarRenderTargetInUse)==0xaf0,"Store GfxViewInfo sonarRenderTargetInUse");
static_assert(offsetof(GfxViewInfo,sonarBlur)==0xaf4,"Store GfxViewInfo sonarBlur");
static_assert(offsetof(GfxViewInfo,sonarViewParms)==0xb00,"Store GfxViewInfo sonarViewParms");
static_assert(sizeof(GfxViewInfo)==0xc70,"Store GfxViewInfo");

struct GfxDrawSurfListInfo {
    const unsigned long long *drawSurfs;
    unsigned int drawSurfCount;
    unsigned char baseTechType;
    unsigned char pad0[3];
    const GfxViewInfo *viewInfo;
    float viewOrigin[4];
    int occlusionReportsMode;
    int cameraView;
    int disableAllShadowTech;
    int needResolve;
};
static_assert(offsetof(GfxDrawSurfListInfo,baseTechType)==0xc,"Store GfxDrawSurfListInfo baseTechType");
static_assert(offsetof(GfxDrawSurfListInfo,viewInfo)==0x10,"Store GfxDrawSurfListInfo viewInfo");
static_assert(offsetof(GfxDrawSurfListInfo,viewOrigin)==0x18,"Store GfxDrawSurfListInfo viewOrigin");
static_assert(offsetof(GfxDrawSurfListInfo,cameraView)==0x2c,"Store GfxDrawSurfListInfo cameraView");
static_assert(offsetof(GfxDrawSurfListInfo,disableAllShadowTech)==0x30,"Store GfxDrawSurfListInfo disableAllShadowTech");

struct GfxDrawSurfListArgs {
    StoreCmdBufContext context;
    unsigned int firstDrawSurfIndex;
    unsigned int pad;
    const GfxDrawSurfListInfo *info;
};
static_assert(offsetof(GfxDrawSurfListArgs,firstDrawSurfIndex)==0x10 && offsetof(GfxDrawSurfListArgs,info)==0x18 && sizeof(GfxDrawSurfListArgs)==0x20,"Store GfxDrawSurfListArgs");

using StoreDrawCallCallback = void(*)(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo);

const float *R_GetCodeMatrix(GfxCmdBufSourceState *source,unsigned int sourceIndex,unsigned int firstRow);
void R_BeginView(GfxCmdBufSourceState *source,const GfxSceneDef *sceneDef,const GfxViewParms *viewParms);
void R_DeriveWorldViewMatrix(GfxCmdBufSourceState *source);
void R_DeriveProjectionMatrix(GfxCmdBufSourceState *source);
void R_DeriveViewProjectionMatrix(GfxCmdBufSourceState *source);
void R_DeriveWorldViewProjectionMatrix(GfxCmdBufSourceState *source);
void R_GenerateWorldOutdoorLookupMatrix(GfxCmdBufSourceState *source,GfxMatrix *outMatrix);
void R_DeriveCodeMatrix(GfxCmdBufSourceState *source,unsigned int *activeMatrix,unsigned int baseIndex);
void R_DrawCall(StoreDrawCallCallback callback,const void *userData,GfxCmdBufSourceState *source,const GfxViewInfo *viewInfo,const GfxViewParms *viewParms,const GfxCmdBuf *cmdBuf);
int R_UpdateMaterialTime(GfxCmdBufSourceState *source,float materialTime,float burnAmount);
unsigned char R_GetTechType(const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info,unsigned char baseTechType,unsigned long long drawSurf);
int R_SetMaterial(const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info,unsigned long long drawSurf);
void R_SetShadowableLight(GfxCmdBufSourceState *source,unsigned int shadowableLightIndex);
void R_SetLightProperties(GfxCmdBufSourceState *source,const GfxLight *light,const GfxLightDef *def,LightHasShadowMap hasShadowMap,float spotShadowFade);
void UnitQuatToAxis(const float *quat,float (*axis)[3]);
void R_SetObjectPlacement(GfxCmdBufSourceState *source,const GfxScaledPlacement *__restrict placement);
void R_SetBModelPlacement(const StoreCmdBufContext *context,const void *__restrict surface,const GfxScaledPlacement *__restrict remotePlacement);
void R_SetParticleCloudConstants(GfxCmdBufSourceState *__restrict source,const GfxParticleCloud *__restrict cloud,bool shaderUsesVelDirWorld);

struct CodeConstantSource {
    const char *name;
    unsigned char source;
    unsigned char pad0[7];
    const CodeConstantSource *subtable;
    int arrayCount;
    int arrayStride;
};
static_assert(offsetof(CodeConstantSource,source)==0x8 && sizeof(CodeConstantSource)==0x20,"Store CodeConstantSource");

struct ScriptableConstant {
    unsigned char source;
    unsigned char pad0[7];
    const char *sourceName;
    unsigned int sourceNameHash;
    unsigned int pad1;
};
static_assert(offsetof(ScriptableConstant,sourceName)==0x8 && offsetof(ScriptableConstant,sourceNameHash)==0x10 && sizeof(ScriptableConstant)==0x18,"Store ScriptableConstant");


struct GfxVertex {
    float xyzw[4];
    unsigned int color;
    float texCoord[2];
    unsigned int normal;
};
static_assert(offsetof(GfxVertex,color)==0x10 && offsetof(GfxVertex,texCoord)==0x14 && offsetof(GfxVertex,normal)==0x1c && sizeof(GfxVertex)==0x20,"Store GfxVertex");

struct materialCommands_t {
    GfxVertex verts[65534];
    unsigned short indices[1048576];
    int vertDeclType;
    unsigned int vertexSize;
    int indexCount;
    int vertexCount;
    int firstVertex;
    int lastVertex;
    bool finishedFilling;
    unsigned char pad[3];
    int primType;
};
static_assert(offsetof(materialCommands_t,indices)==0x1fffc0,"Store materialCommands_t indices");
static_assert(offsetof(materialCommands_t,indexCount)==0x3fffc8,"Store materialCommands_t indexCount");
static_assert(offsetof(materialCommands_t,vertexCount)==0x3fffcc,"Store materialCommands_t vertexCount");
static_assert(offsetof(materialCommands_t,firstVertex)==0x3fffd0,"Store materialCommands_t firstVertex");
static_assert(offsetof(materialCommands_t,lastVertex)==0x3fffd4,"Store materialCommands_t lastVertex");
static_assert(offsetof(materialCommands_t,primType)==0x3fffdc,"Store materialCommands_t primType");

struct GfxCmdHeader {
    unsigned short byteCount;
    unsigned char id;
    unsigned char ui3d;
};
static_assert(sizeof(GfxCmdHeader)==0x4,"Store GfxCmdHeader");

struct GfxRenderCommandExecState {
    const void *cmd;
};
static_assert(sizeof(GfxRenderCommandExecState)==0x8,"Store GfxRenderCommandExecState");

struct GfxCmdClearScreen {
    GfxCmdHeader header;
    unsigned char whichToClear;
    unsigned char stencil;
    unsigned char pad[2];
    float depth;
    float color[4];
};
static_assert(offsetof(GfxCmdClearScreen,whichToClear)==0x4 && offsetof(GfxCmdClearScreen,stencil)==0x5 && offsetof(GfxCmdClearScreen,depth)==0x8 && offsetof(GfxCmdClearScreen,color)==0xc,"Store GfxCmdClearScreen");

struct GfxCmdSetCustomConstant {
    GfxCmdHeader header;
    unsigned int type;
    float vec[4];
};
static_assert(offsetof(GfxCmdSetCustomConstant,type)==0x4 && offsetof(GfxCmdSetCustomConstant,vec)==0x8,"Store GfxCmdSetCustomConstant");

struct GfxCmdSetMaterialColor {
    GfxCmdHeader header;
    float color[4];
};
static_assert(offsetof(GfxCmdSetMaterialColor,color)==0x4,"Store GfxCmdSetMaterialColor");

struct GfxCmdBeginView {
    GfxCmdHeader header;
    GfxSceneDef sceneDef;
    const GfxViewParms *viewParms;
};
static_assert(offsetof(GfxCmdBeginView,sceneDef)==0x4 && offsetof(GfxCmdBeginView,viewParms)==0x18,"Store GfxCmdBeginView");

struct GfxCmdSetViewport {
    GfxCmdHeader header;
    GfxViewport viewport;
};
static_assert(offsetof(GfxCmdSetViewport,viewport)==0x4,"Store GfxCmdSetViewport");

struct GfxCmdSetScissor {
    GfxCmdHeader header;
    int enabled;
    GfxViewport scissor;
};
static_assert(offsetof(GfxCmdSetScissor,enabled)==0x4 && offsetof(GfxCmdSetScissor,scissor)==0x8,"Store GfxCmdSetScissor");

struct GfxCmdProjectionSet {
    GfxCmdHeader header;
    int projection;
};
static_assert(offsetof(GfxCmdProjectionSet,projection)==0x4,"Store GfxCmdProjectionSet");

struct GfxCmdConstantSet {
    GfxCmdHeader header;
    ShaderConstantSet scs;
};
static_assert(offsetof(GfxCmdConstantSet,scs)==0x4,"Store GfxCmdConstantSet");

struct GfxCmdResolveComposite {
    GfxCmdHeader header;
    unsigned int pad;
    void (*callback)(GfxImage *);
};
static_assert(offsetof(GfxCmdResolveComposite,callback)==0x8,"Store GfxCmdResolveComposite");

struct GfxCmdStretchPic {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    float x;
    float y;
    float w0;
    float w;
    float h;
    float s0;
    float t0;
    float s1;
    float t1;
    unsigned int color;
};
static_assert(offsetof(GfxCmdStretchPic,material)==0x8 && offsetof(GfxCmdStretchPic,x)==0x10 && offsetof(GfxCmdStretchPic,color)==0x34,"Store GfxCmdStretchPic");

struct GfxCmdDrawFullScreenColoredQuad {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    float s0;
    float t0;
    float s1;
    float t1;
    unsigned int color;
};
static_assert(offsetof(GfxCmdDrawFullScreenColoredQuad,material)==0x8 && offsetof(GfxCmdDrawFullScreenColoredQuad,s0)==0x10 && offsetof(GfxCmdDrawFullScreenColoredQuad,color)==0x20,"Store GfxCmdDrawFullScreenColoredQuad");

struct GfxCmdStretchPicRotateXY {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    float x;
    float y;
    float w0;
    float w;
    float h;
    float s0;
    float t0;
    float s1;
    float t1;
    unsigned int color;
    float rotation;
};
static_assert(offsetof(GfxCmdStretchPicRotateXY,material)==0x8 && offsetof(GfxCmdStretchPicRotateXY,x)==0x10 && offsetof(GfxCmdStretchPicRotateXY,color)==0x34 && offsetof(GfxCmdStretchPicRotateXY,rotation)==0x38,"Store GfxCmdStretchPicRotateXY");

struct GfxCmdStretchPicRotateST {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    float x;
    float y;
    float w;
    float h;
    float centerS;
    float centerT;
    float radiusST;
    float scaleFinalS;
    float scaleFinalT;
    unsigned int color;
    float rotation;
};
static_assert(offsetof(GfxCmdStretchPicRotateST,material)==0x8 && offsetof(GfxCmdStretchPicRotateST,x)==0x10 && offsetof(GfxCmdStretchPicRotateST,centerS)==0x20 && offsetof(GfxCmdStretchPicRotateST,color)==0x34 && offsetof(GfxCmdStretchPicRotateST,rotation)==0x38,"Store GfxCmdStretchPicRotateST");

struct GfxCmdDrawQuadPic {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    float verts[4][2];
    float w;
    unsigned int color;
};
static_assert(offsetof(GfxCmdDrawQuadPic,material)==0x8 && offsetof(GfxCmdDrawQuadPic,verts)==0x10 && offsetof(GfxCmdDrawQuadPic,w)==0x30 && offsetof(GfxCmdDrawQuadPic,color)==0x34,"Store GfxCmdDrawQuadPic");

struct GfxQuadVertex {
    float xy[2];
    float st[2];
    unsigned int color;
};
static_assert(sizeof(GfxQuadVertex)==0x14 && offsetof(GfxQuadVertex,st)==0x8 && offsetof(GfxQuadVertex,color)==0x10,"Store GfxQuadVertex");

struct GfxCmdDrawQuadList2D {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    int quadCount;
    int pad1;
};
static_assert(offsetof(GfxCmdDrawQuadList2D,material)==0x8 && offsetof(GfxCmdDrawQuadList2D,quadCount)==0x10 && sizeof(GfxCmdDrawQuadList2D)==0x18,"Store GfxCmdDrawQuadList2D");

struct GfxQuad {
    float xyz[4][3];
    float st[4][2];
    unsigned int color;
};
static_assert(sizeof(GfxQuad)==0x54 && offsetof(GfxQuad,st)==0x30 && offsetof(GfxQuad,color)==0x50,"Store GfxQuad");

struct GfxCmdDrawEmblemLayer {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    GfxImage *image;
    float outlineSize;
    float smoothSize;
    unsigned char stencilValue;
    unsigned char bits;
    unsigned char pad1[2];
    GfxQuad quad;
};
static_assert(offsetof(GfxCmdDrawEmblemLayer,material)==0x8 && offsetof(GfxCmdDrawEmblemLayer,image)==0x10 && offsetof(GfxCmdDrawEmblemLayer,outlineSize)==0x18 && offsetof(GfxCmdDrawEmblemLayer,stencilValue)==0x20 && offsetof(GfxCmdDrawEmblemLayer,bits)==0x21 && offsetof(GfxCmdDrawEmblemLayer,quad)==0x24,"Store GfxCmdDrawEmblemLayer");

struct GfxCmdStretchComposite {
    GfxCmdHeader header;
    unsigned int pad0;
    GfxImage *image;
    GfxQuad quad;
    unsigned char stencilValue;
    unsigned char bits;
    unsigned char pad1[2];
};
static_assert(offsetof(GfxCmdStretchComposite,image)==0x8 && offsetof(GfxCmdStretchComposite,quad)==0x10 && offsetof(GfxCmdStretchComposite,stencilValue)==0x64 && offsetof(GfxCmdStretchComposite,bits)==0x65,"Store GfxCmdStretchComposite");

struct GfxCmdDrawFramed2D {
    GfxCmdHeader header;
    float x;
    float y;
    float w;
    float h;
    float thicknessW;
    float thicknessH;
    float thicknessTex;
    int sides;
    unsigned int color;
    const Material *material;
};
static_assert(offsetof(GfxCmdDrawFramed2D,x)==0x4 && offsetof(GfxCmdDrawFramed2D,sides)==0x20 && offsetof(GfxCmdDrawFramed2D,color)==0x24 && offsetof(GfxCmdDrawFramed2D,material)==0x28,"Store GfxCmdDrawFramed2D");

struct GfxPointVertex {
    float xyz[3];
    unsigned int color;
};
static_assert(sizeof(GfxPointVertex)==0x10 && offsetof(GfxPointVertex,color)==0xc,"Store GfxPointVertex");

struct GfxCmdDrawPoints {
    GfxCmdHeader header;
    short pointCount;
    unsigned char size;
    unsigned char dimensions;
    GfxPointVertex verts[1];
};
static_assert(offsetof(GfxCmdDrawPoints,pointCount)==0x4 && offsetof(GfxCmdDrawPoints,size)==0x6 && offsetof(GfxCmdDrawPoints,dimensions)==0x7 && offsetof(GfxCmdDrawPoints,verts)==0x8,"Store GfxCmdDrawPoints");

struct GfxCmdDrawLines {
    GfxCmdHeader header;
    short lineCount;
    unsigned char width;
    unsigned char dimensions;
    GfxPointVertex verts[2];
};
static_assert(offsetof(GfxCmdDrawLines,lineCount)==0x4 && offsetof(GfxCmdDrawLines,width)==0x6 && offsetof(GfxCmdDrawLines,dimensions)==0x7 && offsetof(GfxCmdDrawLines,verts)==0x8,"Store GfxCmdDrawLines");

struct GfxCmdDrawUIQuads {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    short quadCount;
    unsigned char stencilValue;
    unsigned char bits;
    unsigned int pad1;
};
static_assert(offsetof(GfxCmdDrawUIQuads,material)==0x8 && offsetof(GfxCmdDrawUIQuads,quadCount)==0x10 && offsetof(GfxCmdDrawUIQuads,stencilValue)==0x12 && offsetof(GfxCmdDrawUIQuads,bits)==0x13 && sizeof(GfxCmdDrawUIQuads)==0x18,"Store GfxCmdDrawUIQuads");

struct GfxCmdDrawUIQuadsReplaceImage {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    const Material *replacement;
    short quadCount;
    unsigned char stencilValue;
    unsigned char bits;
    unsigned int pad1;
};
static_assert(offsetof(GfxCmdDrawUIQuadsReplaceImage,material)==0x8 && offsetof(GfxCmdDrawUIQuadsReplaceImage,replacement)==0x10 && offsetof(GfxCmdDrawUIQuadsReplaceImage,quadCount)==0x18 && offsetof(GfxCmdDrawUIQuadsReplaceImage,stencilValue)==0x1a && offsetof(GfxCmdDrawUIQuadsReplaceImage,bits)==0x1b && sizeof(GfxCmdDrawUIQuadsReplaceImage)==0x20,"Store GfxCmdDrawUIQuadsReplaceImage");

struct GfxCmdDrawUITriangles {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    short triCount;
    unsigned char stencilValue;
    unsigned char bits;
    unsigned int pad1;
};
static_assert(offsetof(GfxCmdDrawUITriangles,material)==0x8 && offsetof(GfxCmdDrawUITriangles,triCount)==0x10 && offsetof(GfxCmdDrawUITriangles,stencilValue)==0x12 && offsetof(GfxCmdDrawUITriangles,bits)==0x13 && sizeof(GfxCmdDrawUITriangles)==0x18,"Store GfxCmdDrawUITriangles");

struct GfxCmdDrawTriangles {
    GfxCmdHeader header;
    unsigned int pad0;
    const Material *material;
    unsigned char techType;
    unsigned char pad1;
    short indexCount;
    short vertexCount;
    short pad2;
};
static_assert(offsetof(GfxCmdDrawTriangles,material)==0x8 && offsetof(GfxCmdDrawTriangles,techType)==0x10 && offsetof(GfxCmdDrawTriangles,indexCount)==0x12 && offsetof(GfxCmdDrawTriangles,vertexCount)==0x14 && sizeof(GfxCmdDrawTriangles)==0x18,"Store GfxCmdDrawTriangles");

void R_InitScriptableConstantSources();
bool R_MapShaderConstantSet(ShaderConstantSet *scs,int index,const char *constantName);
int R_GetConstantIndex(const ShaderConstantSet *scs,const char *constantName);
void RB_UI3D_SetShaderConstants(GfxCmdBufSourceState *source,const GfxUI3DBackend *rbUI3D);
void RB_QRCode_SetShaderConstants(GfxCmdBufSourceState *source,const GfxQRCodeBackend *rbQRCode);
#endif
