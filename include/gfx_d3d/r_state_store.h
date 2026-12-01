#pragma once
#ifdef T6_STORE
#include <stddef.h>
#include "gfx_d3d/r_buffer_store.h"
// The Store's (x64) command-buffer state. Field names and order are the server PDB's (types.h GfxCmdBufState,
// GfxCmdBufPrimState); offsets are the Store's, measured from the code. Only the fields reconstructed code reads are
// named; the rest is padding, so these are not claims that the complete structures are known.
struct GfxCmdBufSourceState;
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

// The server's depth-range types. The engine draws with reversed depth: "near" is the larger viewport depth.
enum GfxDepthRangeType : int {
    GFX_DEPTH_RANGE_SCENE = 0,
    GFX_DEPTH_RANGE_VIEWMODEL = 0x40000000,
    GFX_DEPTH_RANGE_FULL = -1
};

struct GfxViewport {int x,y,width,height;};

// GfxIndexBufferState (server: 0x10 bytes; Store: 0x18). GfxVertexBufferState is in r_buffer_store.h.
struct GfxIndexBufferState {int used,total;ID3D11Buffer *buffer;unsigned short *indices;};
static_assert(sizeof(GfxIndexBufferState)==24,"Store GfxIndexBufferState");

// GfxBackEndData's two dynamic buffers (server +0x5FAB8 and +0x5FABC), at their Store offsets, in the accessor style
// of r_rendercmds.h (the type isn't reconstructed whole yet).
struct GfxBackEndData;
inline GfxIndexBufferState *GfxBackEndData_dynamicIndexBuffer(const GfxBackEndData *data)
{return *reinterpret_cast<GfxIndexBufferState *const *>(reinterpret_cast<const char *>(data)+0x4be9d0);}
inline GfxVertexBufferState *GfxBackEndData_dynamicVertexBuffer(const GfxBackEndData *data)
{return *reinterpret_cast<GfxVertexBufferState *const *>(reinterpret_cast<const char *>(data)+0x4be9d8);}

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
    unsigned char shaderConstState[0x41c8];  // vertex and pixel shader constant state, alphaRef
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
};
static_assert(offsetof(GfxCmdBufState,prim)==0xd0,"Store state prim");
static_assert(offsetof(GfxCmdBufState,material)==0x11c0,"Store state material");
static_assert(offsetof(GfxCmdBufState,pass)==0x11d8,"Store state pass");
static_assert(offsetof(GfxCmdBufState,depthRangeType)==0x11e4,"Store state depthRangeType");
static_assert(offsetof(GfxCmdBufState,depthRangeFar)==0x11ec,"Store state depthRangeFar");
static_assert(offsetof(GfxCmdBufState,blendState)==0x53b8,"Store state blendState");
static_assert(offsetof(GfxCmdBufState,vertexShader)==0x53d8,"Store state vertexShader");
static_assert(offsetof(GfxCmdBufState,viewport)==0x53e0,"Store state viewport");
static_assert(offsetof(GfxCmdBufState,renderTargetId)==0x5404,"Store state renderTargetId");
static_assert(offsetof(GfxCmdBufState,backEndData)==0x5410,"Store state backEndData");

struct StoreCmdBufContext {GfxCmdBufSourceState *source; GfxCmdBufState *state;};
void Store_ResetWorldMatrix(GfxCmdBufSourceState *source);
void Store_Set3DView(GfxCmdBufSourceState *source);
void R_SetRenderTarget(const StoreCmdBufContext *context,unsigned char target);
void Store_ClearScreen(GfxCmdBufState *state,unsigned char mask,const float *color,float depth,unsigned char stencil);
#endif
