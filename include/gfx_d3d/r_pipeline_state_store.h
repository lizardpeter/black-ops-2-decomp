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
struct MaterialShaderArgument;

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
struct MaterialVertexDeclaration {
    unsigned char streamCount;
    bool hasOptionalSource;
    bool isLoaded;
    unsigned char routingData[0x25];      // MaterialVertexStreamRouting.data[16], from +4
    ID3D11InputLayout *decl[20];          // MaterialVertexStreamRouting.decl, indexed by MaterialVertexDeclType
};
static_assert(offsetof(MaterialVertexDeclaration,decl)==0x28,"Store MaterialVertexDeclaration");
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
struct Material {
    const char *name;                     // MaterialInfo.name
    unsigned char info[0x28];             // the rest of MaterialInfo
    unsigned char stateBitsEntry[36];
    unsigned char unknown[0x24];
    GfxStateBits *stateBitsTable;
};
static_assert(offsetof(Material,stateBitsEntry)==0x30 && offsetof(Material,stateBitsTable)==0x78,"Store Material");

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
void R_SetPassShaderStableArguments(const StoreCmdBufContext *context,unsigned int argCount,const MaterialShaderArgument *arg);
#endif
