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

// GfxBackEndData accessors at their Store offsets, in the style of r_rendercmds.h (the type isn't reconstructed whole yet).
struct GfxBackEndData;
inline GfxIndexBufferState *GfxBackEndData_dynamicIndexBuffer(const GfxBackEndData *data)
{return *reinterpret_cast<GfxIndexBufferState *const *>(reinterpret_cast<const char *>(data)+0x4be9d0);}
inline GfxVertexBufferState *GfxBackEndData_dynamicVertexBuffer(const GfxBackEndData *data)
{return *reinterpret_cast<GfxVertexBufferState *const *>(reinterpret_cast<const char *>(data)+0x4be9d8);}
inline int GfxBackEndData_hideMatureContent(const GfxBackEndData *data)
{return *reinterpret_cast<const int *>(reinterpret_cast<const char *>(data)+0x4c005c);}
inline const GfxTextureOverride *GfxBackEndData_textureOverrides(const GfxBackEndData *data)
{return reinterpret_cast<const GfxTextureOverride *>(reinterpret_cast<const char *>(data)+0x4ab9b0);}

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
void R_TextureOverride(const GfxBackEndData *__restrict data,const StoreCmdBufContext *context,unsigned int modelIndex,int textureOverride);
struct GfxDrawConsts {
    float outdoorLookupMatrix[4][4];
    GfxScaledPlacement identityPlacement;
};
static_assert(sizeof(GfxDrawConsts)==0x60,"Store GfxDrawConsts");

struct GfxCmdBuf {
    ID3D11DeviceContext *device;
    void **commandList;
    unsigned short viewIndex;
    unsigned short deviceIndex;
    unsigned int pad;
};
static_assert(offsetof(GfxCmdBuf,device)==0x0,"Store GfxCmdBuf device");

struct GfxViewInfo {
    GfxViewParms viewParms;
    GfxViewport sceneViewport;
    GfxViewport displayViewport;
    GfxViewport scissorViewport;
    GfxSceneDef sceneDef;
};
static_assert(offsetof(GfxViewInfo,sceneDef)==0x180,"Store GfxViewInfo sceneDef");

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
#endif
