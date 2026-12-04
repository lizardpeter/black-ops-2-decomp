#define T6_SOURCE "gfx_d3d/r_state.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/win_common.h"
#include <math.h>
#include <string.h>

extern int store_142155DFC;
extern const dvar_t *store_imageCreateDvar;
extern const dvar_t *sm_polygonOffsetBias;
extern const dvar_t *sm_polygonOffsetScale;
extern const dvar_t *r_texFilterQuality;
extern GfxStateBits *varGfxStateBits;
extern ID3D11SamplerState *s_samplerStates[256];
extern GfxWorldDraw *g_worldDraw;
union __m128 {
    float m128_f32[4];
    unsigned int m128_u32[4];
};
extern const __m128 g_keepXYZ;
extern GfxScaledPlacement s_manualObjectPlacement;
extern GfxModelLightGlob modelLightGlob;
extern GfxSmodelLightGlob smodelLightGlob;
extern "C" {
extern StoreRenderTarget store_renderTargets[72];
extern unsigned store_shaderImageSlotCount;
extern volatile int store_totalExternalBytes;
extern const char *store_codeImageNames[55];
extern GfxImage *store_grayImage;
extern GfxWorld *store_world;
extern GfxDrawConsts gfxDrawConsts;
extern ID3D11Buffer *store_particleCloudVertexBuffer;
extern ID3D11Buffer *store_particleCloudIndexBuffer;
extern Material *store_sortedMaterials[4352];
}
extern const dvar_t *r_swrk_override_characterDissolveColor;
extern GfxCmdBufSourceState gfxCmdBufSourceState;
extern GfxCmdBufState gfxCmdBufState;
extern materialCommands_t tess;
extern const StoreCmdBufContext gfxCmdBufContext;
extern const GfxViewParms g_identityViewParms;
extern const CustomCodeConstantMapping g_customVertexCodeConstMapping[37];
extern const CustomCodeConstantMapping g_customPixelCodeConstMapping[41];
extern unsigned int (*const rb_tessTable[16])(const GfxDrawSurfListArgs *);
extern StoreStateTree s_blendStates;
extern StoreStateTree s_depthStencilStates;
extern "C" {
extern unsigned char store_extraImageB[0x68];
extern Material *store_resolveFloatZ1;
extern Material *store_resolveFloatZ2;
extern Material *store_resolveFloatZ4;
extern Material *store_resolveFloatZ8;
extern Material *store_resolveFloatZ16;
extern Material *store_compositeResult;
extern Material *store_whiteMaterial;
extern Material *store_pointMaterial;
extern Material *store_lineMaterialNoDepth;

void *XCurlInsertNode(void *tree,const void *pos,void *node);
[[noreturn]] void HttpThrowTreeSize();
__m128 __libm_sse2_sincosf_(float angle);
}

namespace {
const unsigned s_cullTable[4]={1,1,3,2};
const unsigned s_blendTable[16]={0,1,2,3,4,5,6,7,8,9,10,0,1,1,3,2};
const unsigned s_blendOpTable[8]={1,1,2,3,4,5,0,0};
const unsigned s_depthTestTable[4]={8,5,3,7};
const unsigned s_stencilOpTable[8]={1,2,3,4,5,6,7,8};
const unsigned s_stencilFuncTable[8]={1,2,3,4,5,6,7,8};
const unsigned s_constantBufferSize[4]={0x990,0x410,0x200,0xc0};
// D3D11_FILTER per r_texFilterQuality (rows of 12), sampler filter (samplerState & 7) and mip filter (bit 4).
const unsigned s_samplerFilterTable[36]={
    0x00,0x01,0x00,0x01,0x14,0x14,0x14,0x14,0x14,0x14,0x95,0x95,
    0x00,0x01,0x00,0x01,0x14,0x15,0x55,0x55,0x55,0x55,0x95,0x95,
    0x00,0x01,0x00,0x01,0x15,0x15,0x55,0x55,0x55,0x55,0x95,0x95
};
const unsigned s_samplerAddressTable[2]={1,3};   // WRAP, CLAMP
const unsigned DXGI_FORMAT_R16_UINT=57;
const unsigned D3D11_RTV_DIMENSION_TEXTURE2DMS=6;

struct StreamDestInfo {
    const char *semanticName;
    unsigned char semanticIndex;
    unsigned char pad[7];
};
const StreamDestInfo s_streamDestInfo[16]={
    {"POSITION",0,{}},
    {"NORMAL",0,{}},
    {"COLOR",0,{}},
    {"COLOR",1,{}},
    {"DEPTH",0,{}},
    {"TEXCOORD",0,{}},
    {"TEXCOORD",1,{}},
    {"TEXCOORD",2,{}},
    {"TEXCOORD",3,{}},
    {"TEXCOORD",4,{}},
    {"TEXCOORD",5,{}},
    {"TEXCOORD",6,{}},
    {"TEXCOORD",7,{}},
    {"TEXCOORD",8,{}},
    {"TEXCOORD",9,{}},
    {"TEXCOORD",10,{}}
};

// 20 vertex declaration types x 11 source slots x 3 bytes (InputSlot, AlignedByteOffset, DXGI_FORMAT).
const unsigned char s_streamSourceInfo[20][33]={
    {0,0,2, 0,16,28, 0,20,16, 0,28,24, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 2,0,28,  255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,16, 0,28,24, 0,32,24, 0,36,16, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,34,  255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,34,  255,0,0, 1,4,28,  255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  255,0,0, 1,8,28,  255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  255,0,0, 1,8,28,  1,12,28, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,34,  255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,34,  1,12,28, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,34,  1,12,28, 1,16,28, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,10,  255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,10,  1,16,28, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,10,  1,16,28, 1,20,28, 255,0,0},
    {0,0,2, 255,0,0, 0,12,16, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,13,255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,6, 0,12,28, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,6, 255,0,0, 0,12,34, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0}
};
const unsigned char s_vertexDataStride0[20]={0,0,0,44,36,36,36,36,36,36,36,36,36,36,36,36,0,0,0,0};
const unsigned char s_vertexDataStride1[20]={0,0,0,0,0,4,8,8,12,16,12,16,20,16,20,24,0,0,0,0};

enum MaterialArgumentType : unsigned short {
    MTL_ARG_MATERIAL_VERTEX_CONST = 0,
    MTL_ARG_LITERAL_VERTEX_CONST = 1,
    MTL_ARG_MATERIAL_PIXEL_SAMPLER = 2,
    MTL_ARG_CODE_VERTEX_CONST = 3,
    MTL_ARG_CODE_PIXEL_SAMPLER = 4,
    MTL_ARG_CODE_PIXEL_CONST = 5,
    MTL_ARG_MATERIAL_PIXEL_CONST = 6,
    MTL_ARG_LITERAL_PIXEL_CONST = 7
};

const unsigned CONST_SRC_FIRST_CODE_MATRIX=211;
struct RenderTargetViewDesc {unsigned Format,ViewDimension,unused[4];};

// Map retried while the device reports it busy (store_142155DFC), as every Store Map and Create call is.
HRESULT MapRetried(ID3D11Buffer *buffer,unsigned mapType,D3D11_MAPPED_SUBRESOURCE *mapped) {
    HRESULT hr;
    do {
        hr=T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned,unsigned,unsigned,D3D11_MAPPED_SUBRESOURCE *),
                       buffer,0u,mapType,0u,mapped);
    } while(store_142155DFC);
    return hr;
}

// Inlined R_SetSampler: binds GfxImage* to PSSetShaderResources (slot 8) and updates sampler state via R_HW_ForceSamplerState.
void BindSampler(GfxCmdBufState *state,unsigned textureIndex,unsigned samplerIndex,unsigned char samplerState,GfxImage *image) {
    if(state->samplerTexture[textureIndex]!=image) {
        state->samplerTexture[textureIndex]=image;
        T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,GfxImage *),
                    textureIndex,1u,image);
    }
    if(state->refSamplerState[samplerIndex]!=samplerState) {
        state->refSamplerState[samplerIndex]=samplerState;
        const unsigned fullState=samplerState;
        if(state->samplerState[samplerIndex]!=fullState) {
            R_HW_ForceSamplerState(state->prim.device,samplerIndex,fullState);
            state->samplerState[samplerIndex]=fullState;
        }
    }
}

void TextureFromCodeError(const GfxCmdBufState *state,unsigned codeSampler) {
    const char *codeName=store_codeImageNames[codeSampler];
    Com_Error(ERR_DROP,"Code texture %u '%s' isn't valid. Material='%s', tech='%s', techType=%d\n",
              codeSampler,codeName?codeName:"noname",state->material->name,state->technique->name,
              static_cast<int>(state->techType));
}
}

// Original Store MP 140719DA0, ZM 140717950, SP 1405C0910: the inner loop of the server's Load_BuildVertexDecl
// (00A28E10), split out as a helper in the Store build.
ID3D11InputLayout *Material_BuildVertexDecl(const MaterialStreamRouting *routingData,int streamCount,const unsigned char *sourceTable,const void *program,unsigned int programSize) {
    D3D11_INPUT_ELEMENT_DESC elemTable[256];
    unsigned elemCount=0;
    for(int i=0;i<streamCount;++i) {
        const unsigned char src=routingData[i].source;
        const unsigned char *srcInfo=sourceTable+src*3u;
        const unsigned char streamIndex=srcInfo[0];
        if(streamIndex==0xff) return nullptr;
        if(streamIndex!=0xfe) {
            const unsigned char dest=routingData[i].dest;
            unsigned insertAt=elemCount;
            while(insertAt>0 && elemTable[insertAt-1].InputSlot>streamIndex) {
                elemTable[insertAt]=elemTable[insertAt-1];
                --insertAt;
            }
            D3D11_INPUT_ELEMENT_DESC &elem=elemTable[insertAt];
            elem.SemanticName=s_streamDestInfo[dest].semanticName;
            elem.SemanticIndex=s_streamDestInfo[dest].semanticIndex;
            elem.Format=srcInfo[2];
            elem.InputSlot=streamIndex;
            elem.AlignedByteOffset=srcInfo[1];
            elem.InputSlotClass=0;
            elem.InstanceDataStepRate=0;
            ++elemCount;
        }
    }
    ID3D11InputLayout *decl=nullptr;
    if(DX(device)!=nullptr) {
        do {  // ID3D11Device::CreateInputLayout (slot 11)
            T6_COM_CALL(DX(device),11,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_INPUT_ELEMENT_DESC *,unsigned,const void *,__SIZE_TYPE__,ID3D11InputLayout **),
                        elemTable,elemCount,program,programSize,&decl);
        } while(store_142155DFC);
    }
    return decl;
}

// Original Store MP 140719F20, ZM 140717AD0, SP 1405C0A90.
void Load_BuildVertexDecl(MaterialVertexDeclaration **mtlVertDecl,MaterialPass *pass) {
    MaterialStreamRouting data[16];
    memcpy(data,(*mtlVertDecl)->routing.data,sizeof(data));
    for(int vertDeclType=0;vertDeclType<20;++vertDeclType) {
        if(Dvar_GetBool(store_imageCreateDvar)) {
            MaterialVertexShader *vs=pass->vertexShader;
            ID3D11InputLayout *decl=Material_BuildVertexDecl(data,(*mtlVertDecl)->streamCount,
                                                             s_streamSourceInfo[vertDeclType],
                                                             vs->loadDef.program,vs->loadDef.programSize);
            (*mtlVertDecl)->routing.decl[vertDeclType]=decl;
        } else {
            (*mtlVertDecl)->routing.decl[vertDeclType]=nullptr;
        }
    }
    (*mtlVertDecl)->isLoaded=true;
}

// Original Store MP 14071A000, ZM 140717BB0, SP 1405C0B70.
// Each resource pointer is cleared to nullptr inside the store_142155DFC retry loop (records/bugs.tsv B0031).
void Material_ReleaseTechniqueSetResources(MaterialTechniqueSet *techniqueSet) {
    for(int techIndex=0;techIndex<36;++techIndex) {
        MaterialTechnique *technique=techniqueSet->techniques[techIndex];
        if(technique==nullptr) continue;
        for(int passIndex=0;passIndex<static_cast<int>(technique->passCount);++passIndex) {
            MaterialPass &pass=technique->passArray[passIndex];
            if(pass.pixelShader->ps!=nullptr) {
                do {
                    IUnknown_Release(pass.pixelShader->ps);
                    const bool retry=store_142155DFC!=0;
                    pass.pixelShader->ps=nullptr;
                    if(!retry) break;
                } while(true);
            }
            if(pass.vertexShader->vs!=nullptr) {
                do {
                    IUnknown_Release(pass.vertexShader->vs);
                    const bool retry=store_142155DFC!=0;
                    pass.vertexShader->vs=nullptr;
                    if(!retry) break;
                } while(true);
            }
            MaterialVertexDeclaration *decl=pass.vertexDecl;
            if(decl->isLoaded) {
                decl->isLoaded=false;
                for(int declIndex=0;declIndex<20;++declIndex) {
                    if(decl->routing.decl[declIndex]!=nullptr) {
                        do {
                            IUnknown_Release(decl->routing.decl[declIndex]);
                            const bool retry=store_142155DFC!=0;
                            decl->routing.decl[declIndex]=nullptr;
                            if(!retry) break;
                        } while(true);
                    }
                }
            }
        }
    }
}

// Original Store MP 140719C70, ZM 140717820, SP 1405C07E0.
void Load_CreateMaterialPixelShader(GfxPixelShaderLoadDef *loadDef,MaterialPixelShader *mtlShader) {
    if(!Dvar_GetBool(store_imageCreateDvar)) {
        mtlShader->ps=nullptr;
        return;
    }
    // ID3D11Device::CreatePixelShader (slot 15); the only Create call here not retried.
    T6_COM_CALL(DX(device),15,HRESULT(WINAPI *)(ID3D11Device *,const void *,__SIZE_TYPE__,void *,ID3D11PixelShader **),loadDef->program,loadDef->programSize,nullptr,&mtlShader->ps);
    __atomic_fetch_add(&store_totalExternalBytes,10000,__ATOMIC_SEQ_CST);
}

// Original Store MP 140719D10, ZM 1407178C0, SP 1405C0880.
void Load_CreateMaterialVertexShader(GfxVertexShaderLoadDef *loadDef,MaterialVertexShader *mtlShader) {
    if(!Dvar_GetBool(store_imageCreateDvar)) {
        mtlShader->vs=nullptr;
        return;
    }
    do {  // ID3D11Device::CreateVertexShader (slot 12)
        T6_COM_CALL(DX(device),12,HRESULT(WINAPI *)(ID3D11Device *,const void *,__SIZE_TYPE__,void *,ID3D11VertexShader **),loadDef->program,loadDef->programSize,nullptr,&mtlShader->vs);
    } while(store_142155DFC);
    __atomic_fetch_add(&store_totalExternalBytes,10000,__ATOMIC_SEQ_CST);
}

// Original Store MP 1407665C0, ZM 140764100, SP 14060C320.
ID3D11BlendState *R_HW_CreateBlendState(unsigned int stateBits0) {
    D3D11_BLEND_DESC desc;
    memset(&desc,0,sizeof(desc));
    D3D11_RENDER_TARGET_BLEND_DESC &rt=desc.RenderTarget[0];
    rt.BlendEnable=(stateBits0&0x700u)?1:0;
    rt.SrcBlend=s_blendTable[stateBits0&0xfu];
    rt.DestBlend=s_blendTable[(stateBits0>>4)&0xfu];
    rt.BlendOp=s_blendOpTable[(stateBits0>>8)&0x7u];
    rt.SrcBlendAlpha=s_blendTable[(stateBits0>>16)&0xfu];
    rt.DestBlendAlpha=s_blendTable[(stateBits0>>20)&0xfu];
    rt.BlendOpAlpha=s_blendOpTable[(stateBits0>>24)&0x7u];
    // Bit 27 writes RGB, bit 28 alpha.
    rt.RenderTargetWriteMask=static_cast<unsigned char>(((stateBits0&0x08000000u)?7u:0u)|((stateBits0>>25)&8u));
    ID3D11BlendState *state=nullptr;
    do {  // ID3D11Device::CreateBlendState (slot 20)
        T6_COM_CALL(DX(device),20,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_BLEND_DESC *,ID3D11BlendState **),&desc,&state);
    } while(store_142155DFC);
    return state;
}

// Original Store MP 1407666D0, ZM 140764210, SP 14060C430.
ID3D11DepthStencilState *R_HW_CreateDepthStencilState(unsigned int stateBits1,unsigned char stencilMask) {
    D3D11_DEPTH_STENCIL_DESC desc;
    memset(&desc,0,sizeof(desc));
    desc.DepthEnable=static_cast<int>((~(stateBits1>>1))&1u);
    desc.DepthWriteMask=stateBits1&1u;
    desc.DepthFunc=s_depthTestTable[(stateBits1>>2)&3u];
    if((stateBits1&0xc0u)!=0) {  // stencil front (0x40) or back (0x80) enabled
        const bool front=(stateBits1&0x40u)!=0;
        desc.StencilReadMask=0xff;
        desc.StencilWriteMask=stencilMask;
        desc.StencilEnable=front?1:0;
        unsigned bits=front?stateBits1:(stateBits1&0x7fu);
        if((bits&0x80u)==0) {  // not two-sided: the back face takes the front face's operations
            bits&=0xfffffu;
            bits|=(bits&0xffffff00u)<<12;
        }
        desc.FrontFace={s_stencilOpTable[(bits>>11)&7u],s_stencilOpTable[(bits>>14)&7u],s_stencilOpTable[(bits>>8)&7u],s_stencilFuncTable[(bits>>17)&7u]};
        desc.BackFace={s_stencilOpTable[(bits>>23)&7u],s_stencilOpTable[(bits>>26)&7u],s_stencilOpTable[(bits>>20)&7u],s_stencilFuncTable[(bits>>29)&7u]};
    }
    ID3D11DepthStencilState *state=nullptr;
    do {  // ID3D11Device::CreateDepthStencilState (slot 21)
        T6_COM_CALL(DX(device),21,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_DEPTH_STENCIL_DESC *,ID3D11DepthStencilState **),&desc,&state);
    } while(store_142155DFC);
    return state;
}

// Original Store MP 140719AB0, ZM 140717660, SP 1405C0620: the server's Load_CreateStateBits with
// R_HW_CreateRasterizerState inlined, reading varGfxStateBits itself.
void Store_CreateStateBits() {
    GfxStateBits *stateBits=varGfxStateBits;
    if(!Dvar_GetBool(store_imageCreateDvar)) {
        stateBits->rasterizerState=nullptr;
        stateBits->blendState=nullptr;
        stateBits->depthStencilState=nullptr;
        return;
    }
    D3D11_RASTERIZER_DESC desc;
    memset(&desc,0,sizeof(desc));
    const unsigned bits0=stateBits->loadBits[0];
    desc.FillMode=((~(bits0>>31))&1u)|2u;   // bit 31: wireframe (2), else solid (3)
    desc.CullMode=s_cullTable[(bits0>>14)&3u];
    desc.DepthClipEnable=1;
    desc.ScissorEnable=1;
    const unsigned polygonOffset=(stateBits->loadBits[1]>>4)&3u;
    if(polygonOffset==3u) {  // shadow-map offset, from the dvars
        desc.DepthBias=static_cast<int>(0u-static_cast<unsigned>(Dvar_GetInt(sm_polygonOffsetBias)));
        desc.SlopeScaledDepthBias=-Dvar_GetFloat(sm_polygonOffsetScale);
    } else {
        desc.DepthBias=static_cast<int>(polygonOffset<<8);
        desc.SlopeScaledDepthBias=static_cast<float>(polygonOffset);
    }
    ID3D11RasterizerState *rast=nullptr;
    do {  // ID3D11Device::CreateRasterizerState (slot 22)
        T6_COM_CALL(DX(device),22,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_RASTERIZER_DESC *,ID3D11RasterizerState **),&desc,&rast);
    } while(store_142155DFC);
    stateBits->rasterizerState=rast;
    stateBits->blendState=R_HW_CreateBlendState(stateBits->loadBits[0]);
    stateBits->depthStencilState=R_HW_CreateDepthStencilState(stateBits->loadBits[1],0xff);
}

// Original Store MP 14072B110, ZM 140728CC0, SP 1405CC1E0. Reversed depth: the scene draws in [0, 0.984375], the view
// model and the full range both in [0.984375, 1] (as on the server).
void R_ChangeDepthRange(GfxCmdBufState *state,GfxDepthRangeType depthRangeType) {
    if(state->depthRangeType==depthRangeType) return;
    state->depthRangeType=depthRangeType;
    if(depthRangeType==GFX_DEPTH_RANGE_SCENE) {
        state->depthRangeNear=0.984375f;
        state->depthRangeFar=0.0f;
    } else {
        state->depthRangeNear=1.0f;
        state->depthRangeFar=0.984375f;
    }
    const float viewport[6]={  // D3D11_VIEWPORT: TopLeftX, TopLeftY, Width, Height, MinDepth, MaxDepth
        static_cast<float>(state->viewport.x),
        static_cast<float>(state->viewport.y),
        static_cast<float>(state->viewport.width),
        static_cast<float>(state->viewport.height),
        state->depthRangeFar,
        state->depthRangeNear
    };
    // ID3D11DeviceContext::RSSetViewports (slot 44)
    T6_COM_CALL(state->prim.device,44,void(WINAPI *)(ID3D11DeviceContext *,unsigned,const float *),1,viewport);
}

namespace {
// Clears streams first..2 and returns the dirty interval, as R_ClearStreamSource does for each.
void ClearStreams(GfxCmdBufPrimState *state,int from,int &first,int &last) {
    for(int i=from;i<3;++i) {
        if(state->streams.vbs[i]!=nullptr || state->streams.offsets[i]!=0 || state->streams.strides[i]!=0) {
            state->streams.vbs[i]=nullptr;
            state->streams.offsets[i]=0;
            state->streams.strides[i]=0;
            if(first<0) first=i;
            last=i;
        }
    }
}
// R_FlushStreamSources: one IASetVertexBuffers (slot 18) for the dirty interval.
void FlushStreams(GfxCmdBufPrimState *state,int first,int last) {
    if(first<0) return;
    T6_COM_CALL(state->device,18,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *,const unsigned *,const unsigned *),
                static_cast<unsigned>(first),static_cast<unsigned>(last-first+1),
                &state->streams.vbs[first],&state->streams.strides[first],&state->streams.offsets[first]);
}
}

// Original Store MP 140766400, ZM 140763F40, SP 14060C160 (R_ClearStreamSource and R_FlushStreamSources inlined).
void R_ClearAllStreamSources(GfxCmdBufPrimState *state) {
    int first=-1,last=-1;
    ClearStreams(state,0,first,last);
    FlushStreams(state,first,last);
}

// Original Store MP 140764AC0, ZM 140762600, SP 14060A820.
void R_InitCmdBufState(GfxCmdBufState *state,const GfxBackEndData *backEndData) {
    ID3D11DeviceContext *dev=state->prim.device;
    // The original clears everything but prim.device (kept) and the pointers it sets below (prim.constants[2..3],
    // vertexConstState, pixelConstState, depthRange*): the memsets follow its ranges.
    memset(state,0,offsetof(GfxCmdBufState,prim));
    memset(&state->prim.indexBuffer,0,offsetof(GfxCmdBufPrimState,constants[2])-offsetof(GfxCmdBufPrimState,indexBuffer));
    memset(&state->prim.constantsDirty,0,offsetof(GfxCmdBufState,depthRangeType)-offsetof(GfxCmdBufState,prim.constantsDirty));
    memset(state->vertexConstBuffer,0,sizeof(state->vertexConstBuffer));
    memset(state->pixelConstBuffer,0,sizeof(state->pixelConstBuffer));
    memset(state->alphaRef,0,offsetof(GfxCmdBufState,renderTargetId)-offsetof(GfxCmdBufState,alphaRef));
    memset(&state->stateOverride,0,0xb);  // 11 bytes from stateOverride, as the original (backEndData is set below)
    state->padTail=0;
    state->prim.device=dev;
    state->vertexConstState[0]=reinterpret_cast<unsigned long long *>(state->vertexConstBuffer);
    state->pixelConstState[0]=reinterpret_cast<unsigned long long *>(state->pixelConstBuffer);
    state->prim.constants[0]=state->prim.constantsBuffer;
    state->vertexConstState[1]=reinterpret_cast<unsigned long long *>(state->vertexConstBuffer+0x1320);
    state->pixelConstState[1]=reinterpret_cast<unsigned long long *>(state->pixelConstBuffer+0x1320);
    state->prim.constants[1]=state->prim.constantsBuffer+0x990;
    state->vertexConstState[2]=reinterpret_cast<unsigned long long *>(state->vertexConstBuffer+0x1b40);
    state->pixelConstState[2]=reinterpret_cast<unsigned long long *>(state->pixelConstBuffer+0x1b40);
    state->prim.constants[2]=state->prim.constantsBuffer+0xda0;
    state->vertexConstState[3]=reinterpret_cast<unsigned long long *>(state->vertexConstBuffer+0x1f40);
    state->pixelConstState[3]=reinterpret_cast<unsigned long long *>(state->pixelConstBuffer+0x1f40);
    state->prim.constants[3]=state->prim.constantsBuffer+0xfa0;
    state->backEndData=backEndData;
    state->depthRangeType=GFX_DEPTH_RANGE_FULL;
    state->depthRangeNear=1.0f;
    state->depthRangeFar=0.0f;
    state->renderTargetId=0;
    const D3D11_RECT scissor={0,0,8192,8192};
    // RSSetScissorRects (slot 45), OMSetBlendState (slot 35), OMSetDepthStencilState (slot 36), RSSetState (slot 43)
    T6_COM_CALL(dev,45,void(WINAPI *)(ID3D11DeviceContext *,unsigned,const D3D11_RECT *),1u,&scissor);
    T6_COM_CALL(dev,35,void(WINAPI *)(ID3D11DeviceContext *,ID3D11BlendState *,const float *,unsigned),nullptr,nullptr,0xffffffffu);
    T6_COM_CALL(dev,36,void(WINAPI *)(ID3D11DeviceContext *,ID3D11DepthStencilState *,unsigned),nullptr,0u);
    T6_COM_CALL(dev,43,void(WINAPI *)(ID3D11DeviceContext *,ID3D11RasterizerState *),nullptr);
    for(unsigned i=0;i<16;++i) {
        R_HW_ForceSamplerState(state->prim.device,i,1u);
        state->refSamplerState[i]=1;
        state->samplerState[i]=1u;
    }
    state->prim.vertexDecl=reinterpret_cast<ID3D11InputLayout *>(0xffffffffull);
    state->pixelShader=reinterpret_cast<const MaterialPixelShader *>(0xffffffffull);
    state->stateOverride=0;
}

// Original Store MP 140717650, ZM 140715200, SP 1405BE240.
void R_ShutdownCmdBufState(GfxCmdBufState *state) {
    if(state->prim.indexBuffer!=nullptr) {  // R_ChangeIndices(&state->prim, nullptr): IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=nullptr;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),nullptr,DXGI_FORMAT_R16_UINT,0);
    }
    R_ClearAllStreamSources(&state->prim);
    for(unsigned i=0;i<store_shaderImageSlotCount;++i) {  // R_DisableSampler: PSSetShaderResources (slot 8)
        void *nullView=nullptr;
        state->samplerTexture[i]=nullptr;
        T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,void *const *),i,1,&nullView);
    }
    memset(state->prim.constants[3]+0xb0,0,8);
    state->prim.constantsDirty[3]=true;
}

// Original Store MP 1407664D0, ZM 140764010, SP 14060C230: uploads the dirty constant buffers, then DrawIndexed.
void R_DrawIndexedPrimitive(const GfxCmdBufState *__restrict,GfxCmdBufPrimState *primState,const GfxDrawPrimArgs *args) {
    const int triCount=args->triCount;
    ID3D11DeviceContext *device=primState->device;
    for(unsigned i=0;i<4;++i) {
        if(!primState->constantsDirty[i]) continue;
        D3D11_MAPPED_SUBRESOURCE mapped={};
        // Map (slot 14) with WRITE_DISCARD, Unmap (slot 15); not retried here.
        T6_COM_CALL(primState->device,14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned,unsigned,unsigned,D3D11_MAPPED_SUBRESOURCE *),
                    DX(constBuffer)[i],0,D3D11_MAP_WRITE_DISCARD,0,&mapped);
        memcpy(mapped.pData,primState->constants[i],s_constantBufferSize[i]);
        T6_COM_CALL(primState->device,15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned),DX(constBuffer)[i],0);
        primState->constantsDirty[i]=false;
    }
    // ID3D11DeviceContext::DrawIndexed (slot 12)
    T6_COM_CALL(device,12,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,int),
                static_cast<unsigned>(triCount*3),static_cast<unsigned>(args->baseIndex),0);
}

// Original Store MP 14072C680, ZM 14072A230, SP 1405CD740: resolves a multisampled target into the image, or copies
// a single-sampled one.
void R_Resolve(const StoreCmdBufContext *context,GfxImage *image) {
    void *srcResource=nullptr,*dstResource=nullptr;
    void *colorView=store_renderTargets[context->state->renderTargetId].colorView;
    T6_COM_CALL(colorView,7,void(WINAPI *)(void *,void **),&srcResource);   // ID3D11View::GetResource
    void *imageView=*reinterpret_cast<void **>(image);                      // the image's first field, its view
    T6_COM_CALL(imageView,7,void(WINAPI *)(void *,void **),&dstResource);
    colorView=store_renderTargets[context->state->renderTargetId].colorView;
    RenderTargetViewDesc desc={};
    T6_COM_CALL(colorView,8,void(WINAPI *)(void *,RenderTargetViewDesc *),&desc);  // ID3D11RenderTargetView::GetDesc
    ID3D11DeviceContext *device=context->state->prim.device;
    if(desc.ViewDimension==D3D11_RTV_DIMENSION_TEXTURE2DMS) {  // ResolveSubresource (slot 57)
        T6_COM_CALL(device,57,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned,void *,unsigned,unsigned),
                    dstResource,0,srcResource,0,desc.Format);
    } else {  // CopyResource (slot 47)
        T6_COM_CALL(device,47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dstResource,srcResource);
    }
    IUnknown_Release(dstResource);
    IUnknown_Release(srcResource);
}

// Original Store MP 14072B330, ZM 140728EE0, SP 1405CC400: the server's R_SetState (00A50000) for a pass's state bits.
void Store_SetState(GfxCmdBufState *state,const GfxStateBits *stateBits) {
    ID3D11DeviceContext *device=state->prim.device;
    if(state->blendState!=stateBits->blendState) {  // OMSetBlendState (slot 35)
        T6_COM_CALL(device,35,void(WINAPI *)(ID3D11DeviceContext *,ID3D11BlendState *,const float *,unsigned),stateBits->blendState,nullptr,0xffffffffu);
        state->blendState=stateBits->blendState;
    }
    if(state->depthStencilState!=stateBits->depthStencilState) {  // OMSetDepthStencilState (slot 36)
        T6_COM_CALL(device,36,void(WINAPI *)(ID3D11DeviceContext *,ID3D11DepthStencilState *,unsigned),stateBits->depthStencilState,0u);
        state->depthStencilState=stateBits->depthStencilState;
    }
    if(state->rasterizerState!=stateBits->rasterizerState) {  // RSSetState (slot 43)
        T6_COM_CALL(device,43,void(WINAPI *)(ID3D11DeviceContext *,ID3D11RasterizerState *),stateBits->rasterizerState);
        state->rasterizerState=stateBits->rasterizerState;
    }
}

// Original Store MP 14073D540, ZM 14073B070, SP 1405DFEB0: the server's R_SetStreamSource (00A646A0) for stream 0,
// clearing streams 1 and 2.
void Store_SetStreamSource(GfxCmdBufPrimState *state,ID3D11Buffer *buffer,unsigned int vertexOffset,unsigned int stride) {
    int first=-1,last=-1;
    if(state->streams.vbs[0]!=buffer || state->streams.offsets[0]!=vertexOffset || state->streams.strides[0]!=stride) {
        state->streams.vbs[0]=buffer;
        state->streams.offsets[0]=vertexOffset;
        state->streams.strides[0]=stride;
        first=last=0;
    }
    ClearStreams(state,1,first,last);
    FlushStreams(state,first,last);
}

// Original Store MP 140776890, ZM 1407743D0, SP 140617FF0 (R_SetDoubleStreamSource inlined).
void R_SetStreamsForBspSurface(GfxCmdBufPrimState *state,const srfTriangles_t *tris) {
    const int declType=state->vertDeclType;
    const unsigned stride1=s_vertexDataStride1[declType];
    const unsigned stride0=s_vertexDataStride0[declType];
    const unsigned offset0=static_cast<unsigned>(tris->vertexDataOffset0);
    if(stride1==0) {
        Store_SetStreamSource(state,g_worldDraw->vd0.vb,offset0,stride0);
        return;
    }
    const unsigned offset1=static_cast<unsigned>(tris->vertexDataOffset1);
    ID3D11Buffer *vb0=g_worldDraw->vd0.vb;
    ID3D11Buffer *vb1=g_worldDraw->vd1.vb;
    int first=-1,last=-1;
    if(state->streams.vbs[0]!=vb0 || state->streams.offsets[0]!=offset0 || state->streams.strides[0]!=stride0) {
        state->streams.vbs[0]=vb0;
        state->streams.offsets[0]=offset0;
        state->streams.strides[0]=stride0;
        first=last=0;
    }
    if(state->streams.vbs[1]!=vb1 || state->streams.offsets[1]!=offset1 || state->streams.strides[1]!=stride1) {
        state->streams.vbs[1]=vb1;
        state->streams.offsets[1]=offset1;
        state->streams.strides[1]=stride1;
        if(first<0) first=1;
        last=1;
    }
    ClearStreams(state,2,first,last);
    FlushStreams(state,first,last);
}

// Original Store MP 14072AF10, ZM 140728AC0, SP 1405CBFE0: creates the sampler state on first use, then
// PSSetSamplers (slot 10).
void R_HW_ForceSamplerState(ID3D11DeviceContext *device,unsigned int samplerIndex,unsigned int samplerState) {
    ID3D11SamplerState **slot=&s_samplerStates[samplerState];
    if(*slot==nullptr) {
        const int quality=Dvar_GetInt(r_texFilterQuality);
        D3D11_SAMPLER_DESC desc={};
        desc.Filter=s_samplerFilterTable[((samplerState>>4)&1u)+((samplerState&7u)+static_cast<unsigned>(quality)*6u)*2u];
        desc.AddressU=s_samplerAddressTable[(samplerState>>5)&1u];
        desc.AddressV=s_samplerAddressTable[(samplerState>>6)&1u];
        desc.AddressW=s_samplerAddressTable[(samplerState>>7)&1u];
        desc.MipLODBias=0.0f;
        desc.MaxAnisotropy=1u<<(static_cast<unsigned>(quality)&0x1fu);
        desc.ComparisonFunc=5;   // D3D11_COMPARISON_GREATER (unused without a comparison filter)
        desc.MinLOD=-3.402823466e+38f;
        desc.MaxLOD=3.402823466e+38f;
        do {  // ID3D11Device::CreateSamplerState (slot 23)
            T6_COM_CALL(DX(device),23,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_SAMPLER_DESC *,ID3D11SamplerState **),&desc,slot);
        } while(store_142155DFC);
    }
    T6_COM_CALL(device,10,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11SamplerState *const *),samplerIndex,1u,slot);
}

// Original Store MP 140766320, ZM 140763E60, SP 14060C080.
void R_SetReflectionProbe(const StoreCmdBufContext *context,unsigned int reflectionProbeIndex) {
    GfxCmdBufState *state=context->state;
    if((state->pass->customSamplerFlags&1u)==0) return;
    GfxTexture *probeTex=&g_worldDraw->reflectionProbeTextures[reflectionProbeIndex];
    if(reinterpret_cast<GfxTexture *>(state->samplerTexture[15])!=probeTex) {
        state->samplerTexture[15]=reinterpret_cast<GfxImage *>(probeTex);
        T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,GfxTexture *),
                    15u,1u,probeTex);
        if(state->samplerState[15]!=0x72u) {
            state->samplerState[15]=0x72u;
            R_HW_ForceSamplerState(state->prim.device,15u,0x72u);
        }
        const GfxReflectionProbe &probe=g_worldDraw->reflectionProbes[reflectionProbeIndex];
        memcpy(state->prim.constants[3]+0x80,&probe.lightingSH,sizeof(GfxLightingSH));
        state->prim.constantsDirty[3]=true;
    }
}

// Original Store MP 1407743E0, ZM 140771F20, SP 140615BA0: appends 16-bit indices to the frame's dynamic index buffer
// (starting over at the front when they don't fit) and binds it; returns the first index.
int R_SetIndexDataIndexCount(GfxCmdBufState *state,const unsigned short *indices,int indexCount) {
    // The original reads the buffer pointer once before taking the lock and once after; both reads see the same object.
    GfxIndexBufferState *ib=GfxBackEndData_dynamicIndexBuffer(state->backEndData);
    Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
    GfxIndexBufferState *locked=GfxBackEndData_dynamicIndexBuffer(state->backEndData);
    if(locked->used+indexCount>locked->total) locked->used=0;
    const int baseIndex=locked->used;
    const int used=ib->used;
    ID3D11Buffer *buffer=ib->buffer;
    D3D11_MAPPED_SUBRESOURCE mapped={};
    MapRetried(buffer,used!=0?D3D11_MAP_WRITE_NO_OVERWRITE:D3D11_MAP_WRITE_DISCARD,&mapped);
    auto *dest=static_cast<unsigned char *>(mapped.pData)+static_cast<long long>(used*2);
    if(dest!=nullptr) memcpy(dest,indices,static_cast<__SIZE_TYPE__>(indexCount*2));
    T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned),buffer,0u);
    if(state->prim.indexBuffer!=buffer) {  // R_ChangeIndices: IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=buffer;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),buffer,DXGI_FORMAT_R16_UINT,0u);
    }
    if(dest!=nullptr) ib->used+=indexCount;
    Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
    return baseIndex;
}

// Original Store MP 140774700, ZM 140772240, SP 140615E90: the server's R_SetVertexData (00AA3C40) for 32-byte
// vertices; returns the byte offset. The server's asserts that the data fits are gone and nothing starts the buffer
// over (records/bugs.tsv B0030).
int Store_SetVertexData(GfxCmdBufState *state,const void *data,int vertexCount) {
    Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
    const int bytes=vertexCount<<5;
    GfxVertexBufferState *vb=GfxBackEndData_dynamicVertexBuffer(state->backEndData);
    const int used=vb->used;
    ID3D11Buffer *buffer=vb->buffer;
    D3D11_MAPPED_SUBRESOURCE mapped={};
    MapRetried(buffer,used!=0?D3D11_MAP_WRITE_NO_OVERWRITE:D3D11_MAP_WRITE_DISCARD,&mapped);
    auto *dest=static_cast<unsigned char *>(mapped.pData)+static_cast<long long>(used);
    if(dest!=nullptr) memcpy(dest,data,static_cast<__SIZE_TYPE__>(bytes));
    T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned),buffer,0u);
    const int offset=vb->used;
    vb->used=offset+bytes;
    Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
    return offset;
}

// Original Store MP 140774530, ZM 140772070, SP 140615CC0 (R_SetVertexShader inlined).
void R_UpdateVertexDecl(GfxCmdBufState *state) {
    const MaterialPass *pass=state->pass;
    const MaterialVertexDeclaration *decl=pass->vertexDecl;
    const MaterialVertexShader *shader=pass->vertexShader;
    ID3D11InputLayout *layout=decl?decl->routing.decl[state->prim.vertDeclType]:nullptr;
    if(state->prim.vertexDecl!=layout) {  // IASetInputLayout (slot 17)
        T6_COM_CALL(state->prim.device,17,void(WINAPI *)(ID3D11DeviceContext *,ID3D11InputLayout *),layout);
        state->prim.vertexDecl=layout;
        decl=pass->vertexDecl;
    }
    if(decl->routing.decl[state->prim.vertDeclType]==nullptr) {
        Com_Error(ERR_FATAL,"Vertex type %i doesn't have the information used by shader %s in material %s\n",
                  state->prim.vertDeclType,shader->name,state->material->name);
    }
    if(state->vertexShader!=shader) {  // VSSetShader (slot 11)
        T6_COM_CALL(state->prim.device,11,void(WINAPI *)(ID3D11DeviceContext *,ID3D11VertexShader *,void *,unsigned),
                    shader?shader->vs:nullptr,nullptr,0u);
        state->vertexShader=shader;
    }
}

// Original Store MP 140773B90, ZM 1407716D0, SP 140615350.
void R_SetVertexShaderConstantFromCode(const StoreCmdBufContext *context,const MaterialShaderArgument *routingData) {
    GfxCmdBufSourceState *source=context->source;
    GfxCmdBufState *state=context->state;
    const unsigned buffer=routingData->buffer;
    const unsigned offset=routingData->location.offset;
    unsigned long long *slot=&state->vertexConstState[buffer][offset>>2];
    const unsigned index=routingData->u.codeConst.index;
    const unsigned rawBits=routingData->u.rawBits;
    const unsigned long long highBits=static_cast<unsigned long long>(rawBits)<<32;
    if(index>=CONST_SRC_FIRST_CODE_MATRIX) {
        const unsigned matrixGroup=(index-CONST_SRC_FIRST_CODE_MATRIX)>>2;
        const unsigned long long tag=highBits|source->matrixVersions[matrixGroup];
        if(*slot==tag) return;
        *slot=tag;
        const unsigned rowCount=rawBits>>24;
        for(unsigned r=1;r<rowCount;++r) slot[r]=~0ull;
        const float *matrixRows=R_GetCodeMatrix(source,index,routingData->u.codeConst.firstRow);
        memcpy(state->prim.constants[buffer]+offset,matrixRows,static_cast<__SIZE_TYPE__>(rowCount<<4));
        state->prim.constantsDirty[buffer]=true;
    } else {
        const unsigned long long tag=highBits|source->constVersions[index];
        if(*slot==tag) return;
        *slot=tag;
        memcpy(state->prim.constants[buffer]+offset,source->input.consts[index],16);
        state->prim.constantsDirty[buffer]=true;
    }
}

// Original Store MP 140773CF0, ZM 140771830, SP 1406154B0 (R_SetPassShaderObjectArguments inlined).
void R_SetupPassPerObjectArgs(const StoreCmdBufContext *context) {
    GfxCmdBufState *state=context->state;
    const MaterialPass *pass=state->pass;
    unsigned argCount=pass->perObjArgCount;
    if(argCount==0) return;
    const MaterialShaderArgument *arg=pass->args+pass->perPrimArgCount;
    while(arg->type==MTL_ARG_CODE_VERTEX_CONST) {
        R_SetVertexShaderConstantFromCode(context,arg);
        ++arg;
        if(--argCount==0) return;
    }
    if(arg->type!=MTL_ARG_CODE_PIXEL_SAMPLER) return;
    GfxCmdBufSourceState *source=context->source;
    GfxCmdBufState *samplerState=context->state;
    do {
        const unsigned codeSampler=arg->u.codeSampler;
        GfxImage *image=source->input.codeImages[codeSampler];
        const unsigned char sampState=source->input.codeImageSamplerStates[codeSampler];
        if(image==nullptr) TextureFromCodeError(state,codeSampler);
        BindSampler(samplerState,arg->location.textureIndex,arg->location.samplerIndex,sampState,image);
        ++arg;
        if(--argCount==0) return;
    } while(arg->type==MTL_ARG_CODE_PIXEL_SAMPLER);
}

// Original Store MP 140773EA0, ZM 1407719E0, SP 140615660.
// Like R_SetPassShaderStableArguments, the material->constantTable lookup has no bounds check in the Store build
// (records/bugs.tsv B0032), and MTL_ARG_CODE_PIXEL_CONST only invalidates the first cache slot even when rowCount > 1
// (records/bugs.tsv B0033).
void R_SetPassPixelShaderStableArguments(const StoreCmdBufContext *context,unsigned int argCount,const MaterialShaderArgument *arg) {
    const Material *material=context->state->material;
    while(arg->type<MTL_ARG_CODE_PIXEL_CONST) {
        ++arg;
        if(--argCount==0) return;
    }
    if(arg->type==MTL_ARG_CODE_PIXEL_CONST) {
        do {
            const unsigned rawBits=arg->u.rawBits;
            const unsigned index=arg->u.codeConst.index;
            const unsigned buffer=arg->buffer;
            const unsigned offset=arg->location.offset;
            const unsigned long long tag=(static_cast<unsigned long long>(context->source->constVersions[index])<<32)|rawBits;
            unsigned long long *slot=&context->state->pixelConstState[buffer][offset>>2];
            if(*slot!=tag) {
                *slot=tag;
                GfxCmdBufState *state=context->state;
                const unsigned bytes=(rawBits>>24)<<4;
                memcpy(state->prim.constants[buffer]+offset,context->source->input.consts[index],bytes);
                state->prim.constantsDirty[buffer]=true;
            }
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_CODE_PIXEL_CONST);
    }
    const MaterialConstantDef *constDef=material->constantTable;
    if(arg->type==MTL_ARG_MATERIAL_PIXEL_CONST) {
        do {
            while(constDef->nameHash!=arg->u.nameHash) ++constDef;
            GfxCmdBufState *state=context->state;
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->pixelConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,constDef->literal,arg->size);
            state->prim.constantsDirty[buffer]=true;
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_MATERIAL_PIXEL_CONST);
    }
    if(arg->type==MTL_ARG_LITERAL_PIXEL_CONST) {
        do {
            GfxCmdBufState *state=context->state;
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->pixelConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,arg->u.literalConst,arg->size);
            state->prim.constantsDirty[buffer]=true;
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_LITERAL_PIXEL_CONST);
    }
}

// Original Store MP 140774090, ZM 140771BD0, SP 140615850.
// The server's end-of-table asserts on material->constantTable and material->textureTable are compiled out in the
// Store build, leaving unbounded linear pointer scans if a hash is missing (records/bugs.tsv B0032).
void R_SetPassShaderStableArguments(const StoreCmdBufContext *context,unsigned int argCount,const MaterialShaderArgument *arg) {
    const Material *material=context->state->material;
    const MaterialConstantDef *constDef=material->constantTable;
    if(constDef!=nullptr && arg->type==MTL_ARG_MATERIAL_VERTEX_CONST) {
        do {
            while(constDef->nameHash!=arg->u.nameHash) ++constDef;
            GfxCmdBufState *state=context->state;
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->vertexConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,constDef->literal,arg->size);
            state->prim.constantsDirty[buffer]=true;
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_MATERIAL_VERTEX_CONST);
    }
    if(arg->type==MTL_ARG_LITERAL_VERTEX_CONST) {
        do {
            GfxCmdBufState *state=context->state;
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->vertexConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,arg->u.literalConst,arg->size);
            state->prim.constantsDirty[buffer]=true;
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_LITERAL_VERTEX_CONST);
    }
    const MaterialTextureDef *texDef=material->textureTable;
    if(arg->type==MTL_ARG_MATERIAL_PIXEL_SAMPLER) {
        do {
            const Material *curMat=context->state->material;
            while(texDef->nameHash!=arg->u.nameHash) ++texDef;
            GfxImage *image=texDef->image;
            const unsigned char sampState=texDef->samplerState;
            if(texDef->isMatureContent!=0 && GfxBackEndData_hideMatureContent(context->source->input.data)!=0) {
                if((curMat->surfaceTypeBits&0xe0000000u)>0x20000000u) image=store_grayImage;
            }
            BindSampler(context->state,arg->location.textureIndex,arg->location.samplerIndex,sampState,image);
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_MATERIAL_PIXEL_SAMPLER);
    }
    if(arg->type==MTL_ARG_CODE_VERTEX_CONST) {
        do {
            R_SetVertexShaderConstantFromCode(context,arg);
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_CODE_VERTEX_CONST);
    }
    if(arg->type==MTL_ARG_CODE_PIXEL_SAMPLER) {
        do {
            const unsigned codeSampler=arg->u.codeSampler;
            GfxCmdBufSourceState *source=context->source;
            GfxImage *image=source->input.codeImages[codeSampler];
            const unsigned char sampState=source->input.codeImageSamplerStates[codeSampler];
            if(image==nullptr) TextureFromCodeError(context->state,codeSampler);
            BindSampler(context->state,arg->location.textureIndex,arg->location.samplerIndex,sampState,image);
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_CODE_PIXEL_SAMPLER);
    }
}

// Original Store MP 140774620, ZM 140772160, SP 140615DB0 (R_SetPixelShader inlined).
void R_SetupPass(const StoreCmdBufContext *context,unsigned int passIndex) {
    GfxCmdBufState *state=context->state;
    const MaterialPass *pass=&state->technique->passArray[passIndex];
    state->pass=pass;
    state->passIndex=passIndex;
    const Material *material=state->material;
    Store_SetState(state,&material->stateBitsTable[passIndex+material->stateBitsEntry[state->techType]]);
    const MaterialPixelShader *pixelShader=pass->pixelShader;
    if(state->pixelShader!=pixelShader) {  // PSSetShader (slot 9)
        T6_COM_CALL(state->prim.device,9,void(WINAPI *)(ID3D11DeviceContext *,ID3D11PixelShader *,void *,unsigned),
                    pixelShader?pixelShader->ps:nullptr,nullptr,0u);
        state->pixelShader=pixelShader;
    }
    if(pass->stableArgCount!=0) {
        const MaterialShaderArgument *args=pass->args+pass->perPrimArgCount+pass->perObjArgCount;
        R_SetPassShaderStableArguments(context,pass->stableArgCount,args);
    }
}

// Original Store MP 1407751B0, ZM 140772CF0, SP 140616910.
void R_DrawTriangles(const StoreCmdBufContext *context,const StoreBspSurface *surface,const StoreBspTriRange *range) {
    GfxCmdBufState *state=context->state;
    GfxDrawPrimArgs args{range->vertexCount,range->triCount,range->baseIndex};
    if(state->prim.indexBuffer!=surface->ib) {  // IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=surface->ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    surface->ib,0x39u,0u);
    }
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    Store_SetStreamSource(&state->prim,surface->vb,0u,0x20u);
    const MaterialPass *pass=state->pass;
    if(pass->perPrimArgCount!=0) {
        const MaterialShaderArgument *arg=pass->args;
        unsigned count=pass->perPrimArgCount;
        while(arg->type==MTL_ARG_CODE_VERTEX_CONST) {
            R_SetVertexShaderConstantFromCode(context,arg);
            ++arg;
            if(--count==0) break;
        }
    }
    R_DrawIndexedPrimitive(state,&state->prim,&args);
}

// Original Store MP 1407756A0, ZM 1407731E0, SP 140616E00.
void R_DrawStaticModelSurf(const StoreStaticModelDrawSurf *drawSurf,const StoreCmdBufContext *context) {
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawSurf->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    if(state->prim.indexBuffer!=xsurf->ib) {  // IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=xsurf->ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    xsurf->ib,0x39u,0u);
    }
    float ref[3]={0.0f,0.0f,0.0f};
    if(drawSurf->cullDist!=0.0f) {
        ref[0]=drawSurf->lightingOrigin[0];
        ref[1]=drawSurf->lightingOrigin[1];
        ref[2]=drawSurf->lightingOrigin[2];
    }
    const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
    for(unsigned i=0;i<drawSurf->instCount;++i) {
        const GfxStaticModelDrawInst &inst=insts[drawSurf->instIndices[i]];
        const float s=inst.scale;
        float (*dst)[4]=reinterpret_cast<float (*)[4]>(state->prim.constants[3]);
        dst[0][0]=inst.axis[0][0]*s; dst[0][1]=inst.axis[1][0]*s; dst[0][2]=inst.axis[2][0]*s; dst[0][3]=inst.origin[0]-ref[0];
        dst[1][0]=inst.axis[0][1]*s; dst[1][1]=inst.axis[1][1]*s; dst[1][2]=inst.axis[2][1]*s; dst[1][3]=inst.origin[1]-ref[1];
        dst[2][0]=inst.axis[0][2]*s; dst[2][1]=inst.axis[1][2]*s; dst[2][2]=inst.axis[2][2]*s; dst[2][3]=inst.origin[2]-ref[2];
        dst[3][0]=0.0f; dst[3][1]=0.0f; dst[3][2]=0.0f; dst[3][3]=1.0f;
        state->prim.constantsDirty[3]=true;
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// Original Store MP 140776230, ZM 140773D70, SP 140617990 (inlined on server in R_DrawStaticModelDrawSurfNonOptimized).
void Store_SetStaticModelWorldMatrix(const GfxStaticModelDrawInst *smodelDrawInst,GfxCmdBufSourceState *source) {
    ++source->matrixVersions[0];
    ++source->matrixVersions[3];
    ++source->matrixVersions[5];
    ++source->matrixVersions[7];
    source->constVersions[211]=source->matrixVersions[0];
    const float s=smodelDrawInst->scale;
    float (*m)[4]=source->matrices.matrix[0].m;
    m[0][0]=smodelDrawInst->axis[0][0]*s; m[0][1]=smodelDrawInst->axis[0][1]*s; m[0][2]=smodelDrawInst->axis[0][2]*s; m[0][3]=0.0f;
    m[1][0]=smodelDrawInst->axis[1][0]*s; m[1][1]=smodelDrawInst->axis[1][1]*s; m[1][2]=smodelDrawInst->axis[1][2]*s; m[1][3]=0.0f;
    m[2][0]=smodelDrawInst->axis[2][0]*s; m[2][1]=smodelDrawInst->axis[2][1]*s; m[2][2]=smodelDrawInst->axis[2][2]*s; m[2][3]=0.0f;
    m[3][0]=smodelDrawInst->origin[0]-source->eyeOffset[0];
    m[3][1]=smodelDrawInst->origin[1]-source->eyeOffset[1];
    m[3][2]=smodelDrawInst->origin[2]-source->eyeOffset[2];
    m[3][3]=1.0f;
}

// Original Store MP 1407766C0, ZM 140774200, SP 140617E20.
void R_DrawStaticModelDrawSurfNonOptimized(const StoreStaticModelDrawSurfList *list,const StoreCmdBufContext *context) {
    R_SetupPassPerObjectArgs(context);
    while(list->instCount!=0) {
        GfxCmdBufState *state=context->state;
        const StoreXSurface *xsurf=list->xsurf;
        GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
        state->prim.vertDeclType=1;
        R_UpdateVertexDecl(state);
        args.baseIndex=R_SetIndexDataIndexCount(state,xsurf->indices,xsurf->triCount*3);
        const int vertOffset=Store_SetVertexData(state,xsurf->verts,xsurf->vertexCount);
        Store_SetStreamSource(&state->prim,GfxBackEndData_dynamicVertexBuffer(state->backEndData)->buffer,static_cast<unsigned>(vertOffset),0x20u);
        const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
        for(unsigned i=0;i<list->instCount;++i) {
            Store_SetStaticModelWorldMatrix(&insts[list->instIndices[i]],context->source);
            const MaterialPass *pass=state->pass;
            if(pass->perPrimArgCount!=0) {
                const MaterialShaderArgument *arg=pass->args;
                unsigned count=pass->perPrimArgCount;
                while(arg->type==MTL_ARG_CODE_VERTEX_CONST) {
                    R_SetVertexShaderConstantFromCode(context,arg);
                    ++arg;
                    if(--count==0) break;
                }
            }
            R_DrawIndexedPrimitive(state,&state->prim,&args);
        }
        list=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
            reinterpret_cast<const char *>(list->instIndices)+((list->instCount+1u)>>1)*4u);
    }
}

// Original Store MP 1407556B0, ZM 1407531F0, SP 1405F8360.
void R_SetStaticModelLightingConsts(unsigned short lightingHandle,unsigned char visibility,const GfxLightingSHQuantized *lightingSH,float *outLookup,float *outSh0,float *outSh1,float *outSh2)
{
    const unsigned int idx=static_cast<unsigned int>(lightingHandle)-1u;
    const unsigned int x=(idx&0x7fu)<<2;
    const unsigned int y=(idx>>5)&0x7fffffcu;
    outLookup[0]=static_cast<float>(x)*0.001953125f+0.00390625f;
    outLookup[1]=(static_cast<float>(y)+2.0f)*modelLightGlob.invImageHeight;
    outLookup[2]=0.5f;
    outLookup[3]=static_cast<float>(visibility)*0.003921568859368563f;
    auto decodeRow=[](const unsigned short v[4],float out[4]){
        for(int i=0;i<4;++i){
            const float norm=static_cast<float>(v[i])*1.5259021893143654e-05f;
            out[i]=norm*32.0f-16.0f;
        }
    };
    decodeRow(lightingSH->V0,outSh0);
    decodeRow(lightingSH->V1,outSh1);
    decodeRow(lightingSH->V2,outSh2);
}

// Original Store MP 140775820, ZM 140773360, SP 140616F80.
void R_DrawStaticModelLitNoPrepass(StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context)
{
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawStream->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    ID3D11DeviceContext *device=state->prim.device;
    if(state->prim.indexBuffer!=xsurf->ib){
        state->prim.indexBuffer=xsurf->ib;
        T6_COM_CALL(device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    xsurf->ib,0x39u,0u);
    }
    const unsigned int useProbe=drawStream->customSamplerFlags&1u;
    const GfxTexture *probeTextures=g_worldDraw->reflectionProbeTextures;
    float ref[3]={0.0f,0.0f,0.0f};
    if(drawStream->cullDist!=0.0f){
        ref[0]=drawStream->lightingOrigin[0];
        ref[1]=drawStream->lightingOrigin[1];
        ref[2]=drawStream->lightingOrigin[2];
    }
    const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
    for(unsigned i=0;i<drawStream->instCount;++i){
        const GfxStaticModelDrawInst &inst=insts[drawStream->instIndices[i]];
        if(useProbe!=0){
            const unsigned int probeIdx=inst.reflectionProbeIndex;
            const GfxTexture *probeTex=&probeTextures[probeIdx];
            if(drawStream->reflectionProbeTexture!=probeTex){
                drawStream->reflectionProbeTexture=probeTex;
                T6_COM_CALL(device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,const GfxTexture *),
                            15u,1u,probeTex);
                const GfxReflectionProbe &probe=g_worldDraw->reflectionProbes[probeIdx];
                memcpy(state->prim.constants[3]+0x80,&probe.lightingSH,0x30);
                state->prim.constantsDirty[3]=true;
            }
        }
        float sh[4][4];
        R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,sh[0],sh[1],sh[2],sh[3]);
        float (*dst)[4]=reinterpret_cast<float (*)[4]>(state->prim.constants[3]);
        memcpy(dst[4],sh,0x40);
        const float s=inst.scale;
        dst[0][0]=inst.axis[0][0]*s; dst[0][1]=inst.axis[1][0]*s; dst[0][2]=inst.axis[2][0]*s; dst[0][3]=inst.origin[0]-ref[0];
        dst[1][0]=inst.axis[0][1]*s; dst[1][1]=inst.axis[1][1]*s; dst[1][2]=inst.axis[2][1]*s; dst[1][3]=inst.origin[1]-ref[1];
        dst[2][0]=inst.axis[0][2]*s; dst[2][1]=inst.axis[1][2]*s; dst[2][2]=inst.axis[2][2]*s; dst[2][3]=inst.origin[2]-ref[2];
        dst[3][0]=0.0f; dst[3][1]=0.0f; dst[3][2]=0.0f; dst[3][3]=1.0f;
        state->prim.constantsDirty[3]=true;
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// Original Store MP 140775B20, ZM 140773660, SP 140617280.
void R_DrawStaticModelLitLightmapVCNoPrepass(StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context)
{
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawStream->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    ID3D11DeviceContext *device=state->prim.device;
    if(state->prim.indexBuffer!=xsurf->ib){
        state->prim.indexBuffer=xsurf->ib;
        T6_COM_CALL(device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    xsurf->ib,0x39u,0u);
    }
    const unsigned int useProbe=drawStream->customSamplerFlags&1u;
    const GfxTexture *probeTextures=g_worldDraw->reflectionProbeTextures;
    float ref[3]={0.0f,0.0f,0.0f};
    if(drawStream->cullDist!=0.0f){
        ref[0]=drawStream->lightingOrigin[0];
        ref[1]=drawStream->lightingOrigin[1];
        ref[2]=drawStream->lightingOrigin[2];
    }
    const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
    const unsigned char *lodData=GfxBackEndData_lodData(context->source->input.data,drawStream->viewInfoIndex);
    for(unsigned i=0;i<drawStream->instCount;++i){
        const unsigned short smodelIdx=drawStream->instIndices[i];
        const GfxStaticModelDrawInst &inst=insts[smodelIdx];
        const unsigned char lod=lodData[smodelIdx];
        if(useProbe!=0){
            const unsigned int probeIdx=inst.reflectionProbeIndex;
            const GfxTexture *probeTex=&probeTextures[probeIdx];
            if(drawStream->reflectionProbeTexture!=probeTex){
                drawStream->reflectionProbeTexture=probeTex;
                T6_COM_CALL(device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,const GfxTexture *),
                            15u,1u,probeTex);
                const GfxReflectionProbe &probe=g_worldDraw->reflectionProbes[probeIdx];
                memcpy(state->prim.constants[3]+0x80,&probe.lightingSH,0x30);
                state->prim.constantsDirty[3]=true;
            }
        }
        const unsigned int stride2=4u;
        const unsigned int offset2=static_cast<unsigned int>(drawStream->xsurf->baseVertIndex)<<2;
        ID3D11Buffer * const *vb2=&inst.lmapVertexInfo[lod].lmapVertexColorsVB;
        T6_COM_CALL(device,18,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer * const *,const unsigned *,const unsigned *),
                    2u,1u,vb2,&stride2,&offset2);
        float sh[4][4];
        R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,sh[0],sh[1],sh[2],sh[3]);
        float (*dst)[4]=reinterpret_cast<float (*)[4]>(state->prim.constants[3]);
        memcpy(dst[4],sh,0x40);
        const float s=inst.scale;
        dst[0][0]=inst.axis[0][0]*s; dst[0][1]=inst.axis[1][0]*s; dst[0][2]=inst.axis[2][0]*s; dst[0][3]=inst.origin[0]-ref[0];
        dst[1][0]=inst.axis[0][1]*s; dst[1][1]=inst.axis[1][1]*s; dst[1][2]=inst.axis[2][1]*s; dst[1][3]=inst.origin[1]-ref[1];
        dst[2][0]=inst.axis[0][2]*s; dst[2][1]=inst.axis[1][2]*s; dst[2][2]=inst.axis[2][2]*s; dst[2][3]=inst.origin[2]-ref[2];
        dst[3][0]=0.0f; dst[3][1]=0.0f; dst[3][2]=0.0f; dst[3][3]=1.0f;
        state->prim.constantsDirty[3]=true;
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    state->prim.streams.strides[2]=0;
    state->prim.streams.vbs[2]=nullptr;
    state->prim.streams.offsets[2]=0;
    T6_COM_CALL(device,18,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer * const *,const unsigned *,const unsigned *),
                2u,1u,&state->prim.streams.vbs[2],&state->prim.streams.strides[2],&state->prim.streams.offsets[2]);
}

// Original Store MP 140775EE0, ZM 140773A20, SP 140617640.
void R_DrawStaticModelsLit(const StoreStaticModelDrawSurfList *primDrawSurfPos,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info)
{
    GfxCmdBufState *state=context->state;
    state->vertexConstState[3][16]=0;
    state->vertexConstState[3][0]=0;
    state->vertexConstState[3][4]=0;
    state->vertexConstState[3][8]=0;
    state->vertexConstState[3][12]=0;
    GfxImage *savedProbeTex=state->samplerTexture[15];
    StoreStaticModelDrawSurf stream{};
    stream.precompiledIndex=state->pass->precompiledIndex;
    stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(savedProbeTex);
    stream.customSamplerFlags=state->pass->customSamplerFlags;
    memcpy(stream.lightingOrigin,info->viewOrigin,16);
    stream.viewInfoIndex=static_cast<unsigned int>(info->viewInfo->viewInfoIndex);
    while(primDrawSurfPos->instCount!=0){
        stream.instCount=primDrawSurfPos->instCount;
        stream.instIndices=primDrawSurfPos->instIndices;
        stream.xsurf=primDrawSurfPos->xsurf;
        state->prim.vertDeclType=(state->pass->materialType==3)?2:1;
        R_UpdateVertexDecl(state);
        Store_SetStreamSource(&state->prim,stream.xsurf->vb0,0u,0x20u);
        const StoreCmdBufContext localCtx=*context;
        if(stream.precompiledIndex==2)
            R_DrawStaticModelLitLightmapVCNoPrepass(&stream,&localCtx);
        else if(stream.precompiledIndex==1)
            R_DrawStaticModelLitNoPrepass(&stream,&localCtx);
        else if(stream.precompiledIndex==3)
            R_DrawStaticModelSurf(&stream,&localCtx);
        else
            R_WarnOncePerFrame(0x27,state->material->name);
        primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
            reinterpret_cast<const char *>(primDrawSurfPos->instIndices)+((primDrawSurfPos->instCount+1u)>>1)*4u);
    }
    state->samplerTexture[15]=const_cast<GfxImage *>(reinterpret_cast<const GfxImage *>(stream.reflectionProbeTexture));
}

// Original Store MP 1407760C0, ZM 140773C00, SP 140617820.
void R_DrawStaticModels(const StoreStaticModelDrawSurfList *primDrawSurfPos,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info)
{
    GfxCmdBufState *state=context->state;
    state->vertexConstState[3][0]=0;
    state->vertexConstState[3][4]=0;
    state->vertexConstState[3][8]=0;
    state->vertexConstState[3][12]=0;
    StoreStaticModelDrawSurf stream{};
    stream.precompiledIndex=state->pass->precompiledIndex;
    stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(state->samplerTexture[15]);
    stream.customSamplerFlags=state->pass->customSamplerFlags;
    memcpy(stream.lightingOrigin,info->viewOrigin,16);
    stream.viewInfoIndex=static_cast<unsigned int>(info->viewInfo->viewInfoIndex);
    while(primDrawSurfPos->instCount!=0){
        stream.instCount=primDrawSurfPos->instCount;
        stream.instIndices=primDrawSurfPos->instIndices;
        stream.xsurf=primDrawSurfPos->xsurf;
        state->prim.vertDeclType=1;
        R_UpdateVertexDecl(state);
        Store_SetStreamSource(&state->prim,stream.xsurf->vb0,0u,0x20u);
        const StoreCmdBufContext localCtx=*context;
        if(stream.precompiledIndex!=0)
            R_DrawStaticModelSurf(&stream,&localCtx);
        else
            R_WarnOncePerFrame(0x27,state->material->name);
        primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
            reinterpret_cast<const char *>(primDrawSurfPos->instIndices)+((primDrawSurfPos->instCount+1u)>>1)*4u);
    }
}

// Original Store MP 1407763B0, ZM 140773EF0, SP 140617B10.
void R_DrawStaticModelsSkinnedDrawSurfLighting(const StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context)
{
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawStream->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    args.baseIndex=R_SetIndexDataIndexCount(state,xsurf->indices,xsurf->triCount*3);
    const int vertOffset=Store_SetVertexData(state,xsurf->verts,xsurf->vertexCount);
    Store_SetStreamSource(&state->prim,GfxBackEndData_dynamicVertexBuffer(state->backEndData)->buffer,static_cast<unsigned>(vertOffset),0x20u);
    const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
    GfxCmdBufSourceState *source=context->source;
    for(unsigned i=0;i<drawStream->instCount;++i){
        const GfxStaticModelDrawInst &inst=insts[drawStream->instIndices[i]];
        const StoreCmdBufContext localCtx=*context;
        R_SetReflectionProbe(&localCtx,inst.reflectionProbeIndex);
        Store_SetStaticModelWorldMatrix(&inst,source);
        R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,
                                       source->input.consts[69],source->input.consts[70],
                                       source->input.consts[71],source->input.consts[72]);
        ++source->constVersions[69];
        ++source->constVersions[70];
        ++source->constVersions[71];
        ++source->constVersions[72];
        const MaterialPass *pass=state->pass;
        if(pass->perPrimArgCount!=0){
            const MaterialShaderArgument *arg=pass->args;
            unsigned count=pass->perPrimArgCount;
            while(arg->type==MTL_ARG_CODE_VERTEX_CONST){
                R_SetVertexShaderConstantFromCode(&localCtx,arg);
                ++arg;
                if(--count==0) break;
            }
        }
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// Original Store MP 1407765D0, ZM 140774110, SP 140617D30.
void R_DrawStaticModelsSkinnedDrawSurf(const StoreStaticModelDrawSurfList *primDrawSurfPos,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info)
{
    StoreCmdBufContext localCtx=*context;
    R_SetupPassPerObjectArgs(&localCtx);
    GfxCmdBufState *state=context->state;
    GfxImage *savedProbeTex=state->samplerTexture[15];
    StoreStaticModelDrawSurf stream{};
    stream.precompiledIndex=state->pass->precompiledIndex;
    stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(savedProbeTex);
    stream.customSamplerFlags=state->pass->customSamplerFlags;
    memcpy(stream.lightingOrigin,info->viewOrigin,16);
    stream.viewInfoIndex=static_cast<unsigned int>(info->viewInfo->viewInfoIndex);
    while(primDrawSurfPos->instCount!=0){
        stream.instCount=primDrawSurfPos->instCount;
        stream.instIndices=primDrawSurfPos->instIndices;
        stream.xsurf=primDrawSurfPos->xsurf;
        localCtx=*context;
        R_DrawStaticModelsSkinnedDrawSurfLighting(&stream,&localCtx);
        primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
            reinterpret_cast<const char *>(primDrawSurfPos->instIndices)+((primDrawSurfPos->instCount+1u)>>1)*4u);
    }
    state->samplerTexture[15]=const_cast<GfxImage *>(reinterpret_cast<const GfxImage *>(stream.reflectionProbeTexture));
}

// Original Store MP 1407769C0, ZM 140774500, SP 140618120.
void R_DrawBspDrawSurfsLit(GfxTrianglesDrawStream *drawStream,GfxCmdBufState *state)
{
    const unsigned int useProbe=drawStream->customSamplerFlags&1u;
    const unsigned int useLmap=drawStream->customSamplerFlags&2u;
    const GfxTexture *curProbeTex=drawStream->reflectionProbeTexture;
    const GfxTexture *curLmapTex=drawStream->lightmapSecondaryTexture;
    const GfxTexture *probeTextures=g_worldDraw->reflectionProbeTextures;
    ID3D11DeviceContext *device=state->prim.device;
    const StoreBspSurfNode *prevSurf=nullptr;
    unsigned int curBaseIndex=0;
    unsigned int mergedTriCount=0;
    unsigned short curVertexCount=0;
    unsigned int curVbOffset0=0xffffffffu;
    unsigned int curProbeIdx=0xffu;
    unsigned int curLmapIdx=0x1fu;
    for(;;){
        const unsigned int *pos=drawStream->primDrawSurfPos;
        const unsigned int count=*pos;
        const unsigned short *list=reinterpret_cast<const unsigned short *>(pos+2);
        drawStream->surfCount=count;
        drawStream->primDrawSurfPos=reinterpret_cast<const unsigned int *>(list);
        if(count==0) break;
        drawStream->surfList=list;
        drawStream->primDrawSurfPos=reinterpret_cast<const unsigned int *>(list)+((count+1u)>>1)*2u;
        for(unsigned i=0;i<count;++i){
            const StoreBspSurfNode *surf=&drawStream->surfaces[list[i]];
            const unsigned int probeDiff=curProbeIdx-surf->reflectionProbeIndex;
            const unsigned int lmapDiff=curLmapIdx-surf->lightmapIndex;
            const unsigned int vbDiff=static_cast<unsigned int>(surf->tris.vertexDataOffset0)-curVbOffset0;
            const unsigned int idxDiff=static_cast<unsigned int>(surf->tris.baseIndex)-(curBaseIndex+mergedTriCount*3u);
            if((probeDiff|lmapDiff|vbDiff|idxDiff)!=0){
                if(prevSurf!=nullptr){
                    GfxDrawPrimArgs args{curVertexCount,static_cast<int>(mergedTriCount),static_cast<int>(curBaseIndex)};
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                }
                curBaseIndex=static_cast<unsigned int>(surf->tris.baseIndex);
                curVertexCount=surf->tris.vertexCount;
                mergedTriCount=0;
                prevSurf=surf;
                if(vbDiff!=0){
                    curVbOffset0=static_cast<unsigned int>(surf->tris.vertexDataOffset0);
                    unsigned int declType=4;
                    if((state->technique->flags&8)!=0)
                        declType=static_cast<unsigned int>(state->material->techniqueSet->worldVertFormat)+4u;
                    state->prim.vertDeclType=static_cast<int>(declType);
                    R_UpdateVertexDecl(state);
                    R_SetStreamsForBspSurface(&state->prim,&surf->tris);
                }
            }
            if((probeDiff|lmapDiff)!=0){
                if(useProbe!=0){
                    curProbeIdx=surf->reflectionProbeIndex;
                    const GfxTexture *probeTex=&probeTextures[curProbeIdx];
                    if(curProbeTex!=probeTex){
                        curProbeTex=probeTex;
                        T6_COM_CALL(device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,const GfxTexture *),
                                    15u,1u,probeTex);
                        const GfxReflectionProbe &probe=g_worldDraw->reflectionProbes[curProbeIdx];
                        memcpy(state->prim.constants[3]+0x80,&probe.lightingSH,0x30);
                        state->prim.constantsDirty[3]=true;
                    }
                }
                curLmapIdx=surf->lightmapIndex;
                if(curLmapIdx!=0x1fu && useLmap!=0){
                    const GfxTexture *lmapTex=&g_worldDraw->lightmapSecondaryTextures[curLmapIdx];
                    if(curLmapTex!=lmapTex){
                        curLmapTex=lmapTex;
                        T6_COM_CALL(device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,const GfxTexture *),
                                    13u,1u,lmapTex);
                    }
                }
            }
            mergedTriCount+=surf->tris.triCount;
        }
    }
    if(prevSurf!=nullptr){
        GfxDrawPrimArgs args{curVertexCount,static_cast<int>(mergedTriCount),static_cast<int>(curBaseIndex)};
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    drawStream->reflectionProbeTexture=curProbeTex;
    drawStream->lightmapSecondaryTexture=curLmapTex;
}

// Original Store MP 140776D00, ZM 140774840, SP 140618460.
void R_DrawBspDrawSurfs(GfxTrianglesDrawStream *drawStream,GfxCmdBufState *state)
{
    const StoreBspSurfNode *prevSurf=nullptr;
    unsigned int curBaseIndex=0;
    unsigned int mergedTriCount=0;
    unsigned short curVertexCount=0;
    unsigned int curVbOffset0=0xffffffffu;
    for(;;){
        const unsigned int *pos=drawStream->primDrawSurfPos;
        const unsigned int count=*pos;
        const unsigned short *list=reinterpret_cast<const unsigned short *>(pos+2);
        drawStream->surfCount=count;
        drawStream->primDrawSurfPos=reinterpret_cast<const unsigned int *>(list);
        if(count==0) break;
        drawStream->surfList=list;
        drawStream->primDrawSurfPos=reinterpret_cast<const unsigned int *>(list)+((count+1u)>>1)*2u;
        for(unsigned i=0;i<count;++i){
            const StoreBspSurfNode *surf=&drawStream->surfaces[list[i]];
            const unsigned int vbDiff=static_cast<unsigned int>(surf->tris.vertexDataOffset0)-curVbOffset0;
            const unsigned int idxDiff=static_cast<unsigned int>(surf->tris.baseIndex)-(curBaseIndex+mergedTriCount*3u);
            if((vbDiff|idxDiff)!=0){
                if(prevSurf!=nullptr){
                    GfxDrawPrimArgs args{curVertexCount,static_cast<int>(mergedTriCount),static_cast<int>(curBaseIndex)};
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                }
                curBaseIndex=static_cast<unsigned int>(surf->tris.baseIndex);
                curVertexCount=surf->tris.vertexCount;
                mergedTriCount=0;
                prevSurf=surf;
                if(vbDiff!=0){
                    curVbOffset0=static_cast<unsigned int>(surf->tris.vertexDataOffset0);
                    unsigned int declType=4;
                    if((state->technique->flags&8)!=0)
                        declType=static_cast<unsigned int>(state->material->techniqueSet->worldVertFormat)+4u;
                    state->prim.vertDeclType=static_cast<int>(declType);
                    R_UpdateVertexDecl(state);
                    R_SetStreamsForBspSurface(&state->prim,&surf->tris);
                }
            }
            mergedTriCount+=surf->tris.triCount;
        }
    }
    if(prevSurf!=nullptr){
        GfxDrawPrimArgs args{curVertexCount,static_cast<int>(mergedTriCount),static_cast<int>(curBaseIndex)};
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// Original Store MP 140755480, ZM 140752FC0, SP 1405F8130.
void R_EncodeLightingSH(const GfxLightingSH &lightingSH,GfxLightingSHQuantized *encodedLightingSH)
{
    const float *inRows[3]={lightingSH.V0,lightingSH.V1,lightingSH.V2};
    unsigned short *outRows[3]={encodedLightingSH->V0,encodedLightingSH->V1,encodedLightingSH->V2};
    for(int c=0;c<4;++c){
        for(int r=0;r<3;++r){
            float v=inRows[r][c];
            if(v>=16.0f) v=16.0f;
            else if(v<=-16.0f) v=-16.0f;
            outRows[r][c]=static_cast<unsigned short>(static_cast<int>((v-(-16.0f))*2047.96875f+0.5f));
        }
    }
}

// Original Store MP 140755EC0, ZM 140753A00, SP 1405F8B70.
void R_SetModelLightingForSource(unsigned short handle,GfxCmdBufSourceState *source)
{
    const unsigned int idx=static_cast<unsigned int>(handle)-1u;
    const unsigned int y=(idx>>5)&0x7fffffcu;
    const unsigned int x=(idx&0x7fu)<<2;
    const GfxLightingSHAndVis &entry=modelLightGlob.lightingSHAndVis[idx-modelLightGlob.baseIndex];
    source->input.consts[69][0]=static_cast<float>(x)*0.001953125f+0.00390625f;
    source->input.consts[69][1]=(static_cast<float>(y)+2.0f)*modelLightGlob.invImageHeight;
    source->input.consts[69][2]=0.5f;
    source->input.consts[69][3]=entry.vis;
    memcpy(source->input.consts[70],&entry.sh,sizeof(GfxLightingSH));
    ++source->constVersions[69];
    ++source->constVersions[70];
    ++source->constVersions[71];
    ++source->constVersions[72];
}

namespace {
static unsigned int Store_FloatBits(float f)
{
    unsigned int bits;
    memcpy(&bits,&f,sizeof(bits));
    return bits;
}

static float Store_MaskFloat(float f,unsigned int mask)
{
    unsigned int bits=Store_FloatBits(f)&mask;
    float out;
    memcpy(&out,&bits,sizeof(out));
    return out;
}

static void Store_SetModelPieceWorldMatrix(const GfxScaledPlacement &placement,const float eyeOff[4],GfxCmdBufSourceState *source)
{
    const float x=placement.base.quat[0];
    const float y=placement.base.quat[1];
    const float z=placement.base.quat[2];
    const float w=placement.base.quat[3];
    const float x2=x+x;
    const float y2=y+y;
    const float z2=z+z;
    const float xx=x2*x;
    const float yy=y2*y;
    const float zz=z2*z;
    const float zx=z2*x;
    const float yx=y2*x;
    const float yz=y2*z;
    const float yw=y2*w;
    const float zw=z2*w;
    const float xw=x2*w;
    const float s=placement.scale;
    const float r0[4]={((1.0f-yy)-zz)*s,(zw+yx)*s,(zx-yw)*s,0.0f};
    const float r1[4]={(yx-zw)*s,((1.0f-xx)-zz)*s,(xw+yz)*s,0.0f};
    const float r2[4]={(yw+zx)*s,(yz-xw)*s,((1.0f-xx)-yy)*s,0.0f};
    const float r3[4]={
        Store_MaskFloat(placement.base.origin[0],g_keepXYZ.m128_u32[0])-eyeOff[0],
        Store_MaskFloat(placement.base.origin[1],g_keepXYZ.m128_u32[1])-eyeOff[1],
        Store_MaskFloat(placement.base.origin[2],g_keepXYZ.m128_u32[2])-eyeOff[2],
        Store_MaskFloat(placement.scale,g_keepXYZ.m128_u32[3])-eyeOff[3]
    };
    ++source->matrixVersions[0];
    ++source->matrixVersions[3];
    ++source->matrixVersions[5];
    ++source->matrixVersions[7];
    source->constVersions[211]=source->matrixVersions[0];
    for(unsigned row=0;row<4;++row){
        void *dst=reinterpret_cast<void *>(reinterpret_cast<size_t>(&source->matrices.matrix[0].m[row][0])&~static_cast<size_t>(0xfu));
        const float *src=(row==0)?r0:(row==1)?r1:(row==2)?r2:r3;
        memcpy(dst,src,16);
    }
}
}

// Original Store MP 1407747F0, ZM 140772330, SP 140615F50.
unsigned int R_DrawXModelSurfLitInternal(const unsigned long long *__restrict drawSurfList,unsigned int drawSurfCount,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *__restrict info)
{
    (void)info;
    GfxCmdBufSourceState *source=context->source;
    GfxCmdBufState *state=context->state;
    const GfxBackEndData *data=source->input.data;
    unsigned long long drawSurf=drawSurfList[0];
    const unsigned long long targetKey=drawSurf&0xffffffffc1ff0000ULL;
    const float eyeOff[4]={
        Store_MaskFloat(source->eyeOffset[0],g_keepXYZ.m128_u32[0]),
        Store_MaskFloat(source->eyeOffset[1],g_keepXYZ.m128_u32[1]),
        Store_MaskFloat(source->eyeOffset[2],g_keepXYZ.m128_u32[2]),
        Store_MaskFloat(source->eyeOffset[3],g_keepXYZ.m128_u32[3])-1.0f
    };
    const unsigned int firstDepthHackFlags=source->depthHackFlags;
    const unsigned int firstMaterialTimeBits=Store_FloatBits(source->materialTime);
    const unsigned int firstBurnBits=Store_FloatBits(source->destructibleBurnAmount);
    const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
        reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
    const unsigned short firstGfxEntIndex=modelSurf->surf.info.gfxEntIndex;
    unsigned int surfIdx=0;
    for(;;){
        const StoreBspSurface *xsurf=modelSurf->surf.xsurf;
        R_SetModelLightingForSource(modelSurf->surf.info.lightingHandle,source);
        StoreCmdBufContext localCtx=*context;
        R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
        const int pieceCount=-16-modelSurf->surf.skinnedCachedOffset;
        if(pieceCount>0){
            ID3D11Buffer *vb=xsurf->vb;
            ID3D11Buffer *ib=xsurf->ib;
            for(int p=0;p<pieceCount;++p){
                const GfxModelRigidSurfacePiece &piece=modelSurf->pieces[p];
                Store_SetModelPieceWorldMatrix(piece.placement,eyeOff,source);
                GfxDrawPrimArgs args{piece.vertCount,piece.triCount,piece.baseIndex};
                if(state->prim.indexBuffer!=ib){
                    state->prim.indexBuffer=ib;
                    T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                                ib,0x39u,0u);
                }
                state->prim.vertDeclType=(state->pass->materialType==3)?2:1;
                R_UpdateVertexDecl(state);
                Store_SetStreamSource(&state->prim,vb,0u,0x20u);
                const MaterialPass *pass=state->pass;
                if(pass->perPrimArgCount!=0){
                    const MaterialShaderArgument *arg=pass->args;
                    unsigned argCount=pass->perPrimArgCount;
                    while(arg->type==MTL_ARG_CODE_VERTEX_CONST){
                        localCtx=*context;
                        R_SetVertexShaderConstantFromCode(&localCtx,arg);
                        ++arg;
                        if(--argCount==0) break;
                    }
                }
                R_DrawIndexedPrimitive(state,&state->prim,&args);
            }
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&0xffffffffc1ff0000ULL)!=targetKey) break;
        modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        const unsigned short nextGfxEntIndex=modelSurf->surf.info.gfxEntIndex;
        if(nextGfxEntIndex!=firstGfxEntIndex){
            unsigned int diff;
            if(nextGfxEntIndex!=0){
                const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[nextGfxEntIndex];
                diff=(firstBurnBits^Store_FloatBits(ent.destructibleBurnAmount))
                    |(firstMaterialTimeBits^Store_FloatBits(ent.materialTime))
                    |((ent.renderFxFlags&0x40000000u)^firstDepthHackFlags);
            } else {
                diff=firstBurnBits|firstMaterialTimeBits|firstDepthHackFlags;
            }
            if(diff!=0) break;
        }
    }
    return surfIdx;
}

// Original Store MP 140774C00, ZM 140772740, SP 140616360.
unsigned int R_DrawXModelSurfCameraInternal(const unsigned long long *__restrict drawSurfList,unsigned int drawSurfCount,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *__restrict info)
{
    GfxCmdBufSourceState *source=context->source;
    const GfxBackEndData *data=source->input.data;
    unsigned long long drawSurf=drawSurfList[0];
    unsigned long long mask=0xffffffffc1ff0000ULL;
    if((drawSurf&0x0300000000000000ULL)==0 && info->baseTechType<=1)
        mask=0xfffff000c0000000ULL;
    const unsigned long long targetKey=drawSurf&mask;
    const float eyeOff[4]={
        Store_MaskFloat(source->eyeOffset[0],g_keepXYZ.m128_u32[0]),
        Store_MaskFloat(source->eyeOffset[1],g_keepXYZ.m128_u32[1]),
        Store_MaskFloat(source->eyeOffset[2],g_keepXYZ.m128_u32[2]),
        Store_MaskFloat(source->eyeOffset[3],g_keepXYZ.m128_u32[3])-1.0f
    };
    const unsigned int firstMaterialTimeBits=Store_FloatBits(source->materialTime);
    const unsigned int firstBurnBits=Store_FloatBits(source->destructibleBurnAmount);
    const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
        reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
    const unsigned short firstGfxEntIndex=modelSurf->surf.info.gfxEntIndex;
    const unsigned int firstTextureOverride=(firstGfxEntIndex!=0)
        ?static_cast<unsigned int>(GfxBackEndData_gfxEnts(data)[firstGfxEntIndex].textureOverrideIndex)
        :0xffffffffu;
    unsigned int surfIdx=0;
    for(;;){
        const StoreBspSurface *xsurf=modelSurf->surf.xsurf;
        const int pieceCount=-16-modelSurf->surf.skinnedCachedOffset;
        for(int p=0;p<pieceCount;++p){
            const GfxModelRigidSurfacePiece &piece=modelSurf->pieces[p];
            Store_SetModelPieceWorldMatrix(piece.placement,eyeOff,source);
            const StoreCmdBufContext localCtx=*context;
            R_DrawTriangles(&localCtx,xsurf,reinterpret_cast<const StoreBspTriRange *>(&piece));
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&mask)!=targetKey) break;
        modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        if((mask&0x00000fff00000000ULL)!=0){
            const unsigned short nextGfxEntIndex=modelSurf->surf.info.gfxEntIndex;
            if(nextGfxEntIndex!=firstGfxEntIndex){
                // B0034: inlined R_DrawXModelSurfCheckBreak gates textureOverrideIndex comparison with bitwise & 1
                // (TEXTURE_OVERRIDE = 1), checking only parity bit 0.
                // B0035: passes 0 instead of source->depthHackFlags for depthHackFlags.
                unsigned int diff;
                if(nextGfxEntIndex!=0){
                    const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[nextGfxEntIndex];
                    diff=((firstTextureOverride^static_cast<unsigned int>(ent.textureOverrideIndex))&1u)
                        |(firstBurnBits^Store_FloatBits(ent.destructibleBurnAmount))
                        |(firstMaterialTimeBits^Store_FloatBits(ent.materialTime))
                        |(ent.renderFxFlags&0x40000000u);
                } else {
                    diff=((~firstTextureOverride)&1u)|firstBurnBits|firstMaterialTimeBits;
                }
                if(diff!=0) break;
            }
        }
    }
    return surfIdx;
}

// Original Store MP 140774F50, ZM 140772A90, SP 1406166B0.
unsigned int R_DrawXModelSurfInternal(const unsigned long long *__restrict drawSurfList,unsigned int drawSurfCount,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *__restrict info)
{
    GfxCmdBufSourceState *source=context->source;
    const GfxBackEndData *data=source->input.data;
    unsigned long long drawSurf=drawSurfList[0];
    unsigned long long mask=0xffffffffc0000000ULL;
    if((drawSurf&0x0300000000000000ULL)==0 && info->baseTechType<=1)
        mask=0xfffff000c0000000ULL;
    const unsigned long long targetKey=drawSurf&mask;
    const float eyeOff[4]={
        Store_MaskFloat(source->eyeOffset[0],g_keepXYZ.m128_u32[0]),
        Store_MaskFloat(source->eyeOffset[1],g_keepXYZ.m128_u32[1]),
        Store_MaskFloat(source->eyeOffset[2],g_keepXYZ.m128_u32[2]),
        Store_MaskFloat(source->eyeOffset[3],g_keepXYZ.m128_u32[3])-1.0f
    };
    unsigned int surfIdx=0;
    for(;;){
        const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        const StoreBspSurface *xsurf=modelSurf->surf.xsurf;
        const int pieceCount=-16-modelSurf->surf.skinnedCachedOffset;
        for(int p=0;p<pieceCount;++p){
            const GfxModelRigidSurfacePiece &piece=modelSurf->pieces[p];
            Store_SetModelPieceWorldMatrix(piece.placement,eyeOff,source);
            const StoreCmdBufContext localCtx=*context;
            R_DrawTriangles(&localCtx,xsurf,reinterpret_cast<const StoreBspTriRange *>(&piece));
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&mask)!=targetKey) break;
    }
    return surfIdx;
}

namespace {
static void Store_SetPassVertexShaderStableArgs(const StoreCmdBufContext *context)
{
    const MaterialPass *pass=context->state->pass;
    if(pass->stableArgCount==0)
        return;
    unsigned int count=pass->stableArgCount;
    const MaterialShaderArgument *arg=pass->args+pass->perPrimArgCount+pass->perObjArgCount;
    while(arg->type<MTL_ARG_CODE_VERTEX_CONST){
        ++arg;
        if(--count==0) return;
    }
    while(arg->type==MTL_ARG_CODE_VERTEX_CONST){
        const StoreCmdBufContext localCtx=*context;
        R_SetVertexShaderConstantFromCode(&localCtx,arg);
        ++arg;
        if(--count==0) return;
    }
}

static void Store_SetPassPrimVertexShaderArgs(const StoreCmdBufContext *context)
{
    const MaterialPass *pass=context->state->pass;
    if(pass->perPrimArgCount==0)
        return;
    unsigned int count=pass->perPrimArgCount;
    const MaterialShaderArgument *arg=pass->args;
    while(arg->type==MTL_ARG_CODE_VERTEX_CONST){
        const StoreCmdBufContext localCtx=*context;
        R_SetVertexShaderConstantFromCode(&localCtx,arg);
        ++arg;
        if(--count==0) return;
    }
}

static void Store_SetDepthHackFlags(GfxCmdBufSourceState *source,unsigned int depthHackFlags)
{
    if(source->depthHackFlags==depthHackFlags)
        return;
    ++source->matrixVersions[2];
    ++source->matrixVersions[4];
    ++source->matrixVersions[5];
    source->input.consts[66][3]=-source->input.consts[66][3];
    ++source->constVersions[66];
    source->depthHackFlags=depthHackFlags;
}
}

// Original Store MP 140772C80, ZM 1407707C0, SP 140614440.
unsigned int R_TessStaticModelRigidList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    // B0036: inlined R_SetGameTime overwrites consts[25] (CONST_SRC_CODE_GAMETIME) with sceneDef.floatTime
    // and increments constVersions[25] without checking or resetting source->materialTime.
    const float t=source->sceneDef.floatTime;
    const float frac=t-floorf(t);
    const float angle=frac*6.2831854820251465f;
    source->input.consts[25][0]=sinf(angle);
    source->input.consts[25][1]=cosf(angle);
    source->input.consts[25][2]=frac;
    source->input.consts[25][3]=t;
    ++source->constVersions[25];
    Store_SetPassVertexShaderStableArgs(&localCtx);
    source->objectPlacement=&s_manualObjectPlacement;
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const unsigned long long drawSurf=info->drawSurfs[listArgs->firstDrawSurfIndex];
    const StoreStaticModelDrawSurfList *primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
        &GfxBackEndData_primDrawSurfsBuf(source->input.data)[static_cast<unsigned int>(drawSurf&0xffffULL)*2u]);
    localCtx=listArgs->context;
    R_SetupPassPerObjectArgs(&localCtx);
    if(baseTechType==4){
        if(state->samplerState[15]!=0x72){
            state->samplerState[15]=0x72;
            R_HW_ForceSamplerState(state->prim.device,15u,0x72u);
        }
        localCtx=listArgs->context;
        R_DrawStaticModelsLit(primDrawSurfPos,&localCtx,info);
    } else {
        localCtx=listArgs->context;
        R_DrawStaticModels(primDrawSurfPos,&localCtx,info);
    }
    return 1;
}

// Original Store MP 140772F40, ZM 140770A80, SP 140614700.
unsigned int R_TessStaticModelSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    const unsigned char baseTechType=info->baseTechType;
    source->objectPlacement=&s_manualObjectPlacement;
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const unsigned long long drawSurf=info->drawSurfs[listArgs->firstDrawSurfIndex];
    const StoreStaticModelDrawSurfList *primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
        &GfxBackEndData_primDrawSurfsBuf(source->input.data)[static_cast<unsigned int>(drawSurf&0xffffULL)*2u]);
    localCtx=listArgs->context;
    if(baseTechType==4)
        R_DrawStaticModelsSkinnedDrawSurf(primDrawSurfPos,&localCtx,info);
    else
        R_DrawStaticModelDrawSurfNonOptimized(primDrawSurfPos,&localCtx);
    return 1;
}

// Original Store MP 140773080, ZM 140770BC0, SP 140614840.
unsigned int R_TessTrianglesList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    ID3D11Buffer *ib=g_worldDraw->indexBuffer;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    const unsigned long long drawSurf=info->drawSurfs[listArgs->firstDrawSurfIndex];
    const unsigned int *primDrawSurfPos=&GfxBackEndData_primDrawSurfsBuf(source->input.data)[static_cast<unsigned int>(drawSurf&0xffffULL)*2u];
    localCtx=listArgs->context;
    R_SetupPassPerObjectArgs(&localCtx);
    Store_SetPassPrimVertexShaderArgs(&localCtx);
    if(baseTechType==4 || baseTechType==0x22){
        if(state->samplerState[13]!=0x62){
            state->samplerState[13]=0x62;
            R_HW_ForceSamplerState(state->prim.device,13u,0x62u);
        }
        if(state->samplerState[15]!=0x72){
            state->samplerState[15]=0x72;
            R_HW_ForceSamplerState(state->prim.device,15u,0x72u);
        }
        GfxTrianglesDrawStream stream{};
        stream.primDrawSurfPos=primDrawSurfPos;
        stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(state->samplerTexture[15]);
        stream.lightmapSecondaryTexture=reinterpret_cast<const GfxTexture *>(state->samplerTexture[13]);
        stream.customSamplerFlags=state->pass->customSamplerFlags;
        stream.whiteTexture=reinterpret_cast<GfxTexture *>(localCtx.source);
        stream.sourceState=reinterpret_cast<GfxCmdBufSourceState *>(localCtx.state);
        stream.surfaces=GfxWorld_surfaces(store_world);
        R_DrawBspDrawSurfsLit(&stream,state);
        state->samplerTexture[15]=const_cast<GfxImage *>(reinterpret_cast<const GfxImage *>(stream.reflectionProbeTexture));
        state->samplerTexture[13]=const_cast<GfxImage *>(reinterpret_cast<const GfxImage *>(stream.lightmapSecondaryTexture));
    } else {
        GfxTrianglesDrawStream stream{};
        stream.primDrawSurfPos=primDrawSurfPos;
        stream.whiteTexture=reinterpret_cast<GfxTexture *>(localCtx.source);
        stream.sourceState=reinterpret_cast<GfxCmdBufSourceState *>(localCtx.state);
        stream.surfaces=GfxWorld_surfaces(store_world);
        R_DrawBspDrawSurfs(&stream,state);
    }
    return 1;
}

// Original Store MP 140772340, ZM 14076FE80, SP 140613B00.
unsigned int R_TessXModelRigidDrawSurfList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long drawSurf=drawSurfList[0];
    const GfxBackEndData *data=source->input.data;
    source->objectPlacement=&s_manualObjectPlacement;
    if(info->cameraView!=0){
        const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        const unsigned short gfxEntIndex=modelSurf->surf.info.gfxEntIndex;
        unsigned int depthHackFlags=0;
        float materialTime=0.0f;
        float burnAmount=0.0f;
        if(gfxEntIndex!=0){
            const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[gfxEntIndex];
            depthHackFlags=ent.renderFxFlags&0x40000000u;
            materialTime=ent.materialTime;
            burnAmount=ent.destructibleBurnAmount;
            if(ent.textureOverrideIndex!=-1){
                localCtx=listArgs->context;
                R_TextureOverride(data,&localCtx,modelSurf->surf.info.dobjModelIndex,ent.textureOverrideIndex);
            }
        }
        int updatedBurn=0;
        const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfULL);
        if(surfType-6u>4u || ((drawSurf>>18)&0x7fULL)==0){
            const float burnVec[4]={burnAmount,0.0f,0.0f,0.0f};
            updatedBurn=R_UpdateCodeConstantFromVec4(source,106u,burnVec);
        }
        const int updatedTime=R_UpdateMaterialTime(source,materialTime,burnAmount);
        const MaterialPass *pass=state->pass;
        if(pass->stableArgCount!=0){
            localCtx=listArgs->context;
            R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
        }
        if((updatedTime|updatedBurn)!=0)
            Store_SetPassVertexShaderStableArgs(&localCtx);
        Store_SetDepthHackFlags(source,depthHackFlags);
        R_ChangeDepthRange(state,static_cast<GfxDepthRangeType>(depthHackFlags));
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
        if(info->baseTechType==4){
            if(state->samplerState[15]!=0x72){
                state->samplerState[15]=0x72;
                R_HW_ForceSamplerState(state->prim.device,15u,0x72u);
            }
            localCtx=listArgs->context;
            return R_DrawXModelSurfLitInternal(drawSurfList,drawSurfCount,&localCtx,info);
        }
        localCtx=listArgs->context;
        return R_DrawXModelSurfCameraInternal(drawSurfList,drawSurfCount,&localCtx,info);
    }
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        localCtx=listArgs->context;
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,GFX_DEPTH_RANGE_FULL);
    localCtx=listArgs->context;
    R_SetupPassPerObjectArgs(&localCtx);
    localCtx=listArgs->context;
    return R_DrawXModelSurfInternal(drawSurfList,drawSurfCount,&localCtx,info);
}

// Original Store MP 140755DE0, ZM 140753920, SP 1405F8A90.
void R_ResetModelLighting()
{
    for(unsigned i=0;i<4;++i)
        memset(modelLightGlob.pixelFreeBits[i],0xff,modelLightGlob.pixelFreeBitsSize);
    for(unsigned int i=0;i<modelLightGlob.xmodelEntryLimit;++i){
        modelLightGlob.lightingOrigins[i][0]=3.402823466e+38f;
        modelLightGlob.lightingOrigins[i][1]=3.402823466e+38f;
        modelLightGlob.lightingOrigins[i][2]=3.402823466e+38f;
    }
    if(smodelLightGlob.local.assignedCount>0){
        GfxStaticModelDrawInst *smodelDrawInsts=GfxWorld_smodelDrawInsts(store_world);
        for(unsigned int i=0;i<smodelLightGlob.local.assignedCount;++i){
            const unsigned short smodelIdx=smodelLightGlob.local.smodelIndex[i];
            smodelDrawInsts[smodelIdx].lightingHandle=0;
        }
    }
    smodelLightGlob.local.assignedCount=0;
}

// Original Store MP 140771B60, ZM 14076F6A0, SP 140613320.
void R_DrawXModelSkinnedUncached(const StoreCmdBufContext *context,const StoreXSurface *xsurf,const void *skinnedVert,int baseIndex,int triCount,int vertexCount)
{
    GfxCmdBufState *state=context->state;
    GfxVertexBufferState *dynVb=GfxBackEndData_dynamicVertexBuffer(state->backEndData);
    GfxDrawPrimArgs args{vertexCount,triCount,0};
    ID3D11Buffer *ib=xsurf->ib;
    if(ib!=nullptr){
        if(state->prim.indexBuffer!=ib){
            state->prim.indexBuffer=ib;
            T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                        ib,0x39u,0u);
        }
        args.baseIndex=baseIndex;
    } else {
        args.baseIndex=R_SetIndexDataIndexCount(state,xsurf->indices,static_cast<int>(xsurf->triCount)*3)+baseIndex;
    }
    if(dynVb->used+(vertexCount<<5)<=dynVb->total){
        const int vertOffset=Store_SetVertexData(state,skinnedVert,vertexCount);
        Store_SetStreamSource(&state->prim,dynVb->buffer,static_cast<unsigned int>(vertOffset),0x20u);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// Original Store MP 140771C60, ZM 14076F7A0, SP 140613420.
void R_DrawXModelSkinnedModelSurf(const StoreCmdBufContext *context,const GfxModelSkinnedSurface *__restrict modelSurf)
{
    const StoreXSurface *xsurf=reinterpret_cast<const StoreXSurface *>(modelSurf->xsurf);
    if(modelSurf->skinnedCachedOffset>=0){
        GfxCmdBufState *state=context->state;
        GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
        ID3D11Buffer *ib=xsurf->ib;
        if(state->prim.indexBuffer!=ib){
            state->prim.indexBuffer=ib;
            T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                        ib,0x39u,0u);
        }
        state->prim.vertDeclType=1;
        R_UpdateVertexDecl(state);
        GfxVertexBufferState *skinnedVb=GfxBackEndData_skinnedCacheVb(context->source->input.data);
        Store_SetStreamSource(&state->prim,skinnedVb->buffer,static_cast<unsigned int>(modelSurf->skinnedCachedOffset),0x20u);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
        return;
    }
    const StoreCmdBufContext localCtx=*context;
    R_DrawXModelSkinnedUncached(&localCtx,xsurf,modelSurf->skinnedVert,0,xsurf->triCount,xsurf->vertexCount);
}

// Original Store MP 140771D60, ZM 14076F8A0, SP 140613520.
unsigned int R_TessXModelSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    unsigned long long drawSurf=drawSurfList[0];
    const GfxBackEndData *data=source->input.data;
    R_SetObjectPlacement(source,&source->skinnedPlacement);
    unsigned long long mask=0xffffffffc1ff0000ULL;
    const GfxModelSkinnedSurface *modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
        reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
    const unsigned short firstGfxEntIndex=modelSurf->info.gfxEntIndex;
    unsigned int depthHackFlags=0;
    float materialTime=0.0f;
    float burnAmount=0.0f;
    int currTextureOverride=-1;
    int updatedBurn=0;
    if(info->cameraView!=0){
        if(firstGfxEntIndex!=0){
            const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[firstGfxEntIndex];
            depthHackFlags=ent.renderFxFlags&0x40000000u;
            materialTime=ent.materialTime;
            burnAmount=ent.destructibleBurnAmount;
            currTextureOverride=ent.textureOverrideIndex;
            if(currTextureOverride!=-1){
                localCtx=listArgs->context;
                R_TextureOverride(data,&localCtx,modelSurf->info.dobjModelIndex,currTextureOverride);
            }
        }
        const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfULL);
        if(surfType-6u>4u || ((drawSurf>>18)&0x7fULL)==0){
            const float burnVec[4]={burnAmount,0.0f,0.0f,0.0f};
            updatedBurn=R_UpdateCodeConstantFromVec4(source,106u,burnVec);
        }
    } else {
        if(firstGfxEntIndex!=0)
            materialTime=GfxBackEndData_gfxEnts(data)[firstGfxEntIndex].materialTime;
    }
    const int updatedTime=R_UpdateMaterialTime(source,materialTime,burnAmount);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        localCtx=listArgs->context;
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    if((updatedTime|updatedBurn)!=0)
        Store_SetPassVertexShaderStableArgs(&localCtx);
    Store_SetDepthHackFlags(source,depthHackFlags);
    if(info->cameraView!=0){
        R_ChangeDepthRange(state,static_cast<GfxDepthRangeType>(depthHackFlags));
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
        if(baseTechType!=4)
            Store_SetPassPrimVertexShaderArgs(&localCtx);
    } else {
        R_ChangeDepthRange(state,GFX_DEPTH_RANGE_FULL);
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
        Store_SetPassPrimVertexShaderArgs(&localCtx);
        mask=0xffffffffc0000000ULL;
    }
    const unsigned int firstMaterialTimeBits=Store_FloatBits(materialTime);
    const unsigned int firstBurnBits=Store_FloatBits(burnAmount);
    const unsigned long long targetKey=drawSurf&mask;
    unsigned int surfIdx=0;
    for(;;){
        if(baseTechType==4){
            R_SetModelLightingForSource(modelSurf->info.lightingHandle,source);
            localCtx=listArgs->context;
            R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            Store_SetPassPrimVertexShaderArgs(&localCtx);
        }
        localCtx=listArgs->context;
        R_DrawXModelSkinnedModelSurf(&localCtx,modelSurf);
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&mask)!=targetKey) break;
        modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        if(info->cameraView!=0){
            const unsigned short nextGfxEntIndex=modelSurf->info.gfxEntIndex;
            if(nextGfxEntIndex!=firstGfxEntIndex){
                // B0034: inlined R_DrawXModelSurfCheckBreak gates textureOverrideIndex comparison with bitwise & 1
                // (TEXTURE_OVERRIDE = 1), checking only parity bit 0.
                unsigned int diff;
                if(nextGfxEntIndex!=0){
                    const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[nextGfxEntIndex];
                    diff=((static_cast<unsigned int>(currTextureOverride)^static_cast<unsigned int>(ent.textureOverrideIndex))&1u)
                        |((ent.renderFxFlags&0x40000000u)^depthHackFlags)
                        |(firstBurnBits^Store_FloatBits(ent.destructibleBurnAmount))
                        |(firstMaterialTimeBits^Store_FloatBits(ent.materialTime));
                } else {
                    diff=((~static_cast<unsigned int>(currTextureOverride))&1u)|firstBurnBits|firstMaterialTimeBits|depthHackFlags;
                }
                if(diff!=0) break;
            }
        }
    }
    return surfIdx;
}

// Original Store MP 140772790, ZM 1407702D0, SP 140613F50.
unsigned int R_TessXModelRigidSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    const GfxBackEndData *data=source->input.data;
    if(info->cameraView==0){
        const MaterialPass *pass=state->pass;
        if(pass->stableArgCount!=0){
            R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
        }
        Store_SetDepthHackFlags(source,0u);
        R_ChangeDepthRange(state,GFX_DEPTH_RANGE_FULL);
    }
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    const unsigned long long subMask=(baseTechType==4)?0xffffffffffff0000ULL:0xffffffffc0000000ULL;
    unsigned long long drawSurf=drawSurfList[0];
    const unsigned long long drawSurfKey=drawSurf&0xffffffffc0000000ULL;
    unsigned long long drawSurfSubKey=drawSurf&subMask;
    int firstIter=1;
    unsigned int surfIdx=0;
    for(;;){
        const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        if(info->cameraView!=0){
            const unsigned short gfxEntIndex=modelSurf->surf.info.gfxEntIndex;
            unsigned int depthHackFlags=0;
            float materialTime=0.0f;
            if(gfxEntIndex!=0){
                const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[gfxEntIndex];
                depthHackFlags=ent.renderFxFlags&0x40000000u;
                materialTime=ent.materialTime;
            }
            const int updatedTime=R_UpdateMaterialTime(source,materialTime,0.0f);
            if((updatedTime|firstIter)!=0){
                const MaterialPass *pass=state->pass;
                if(pass->stableArgCount!=0){
                    localCtx=listArgs->context;
                    R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
                }
            }
            if(updatedTime!=0)
                Store_SetPassVertexShaderStableArgs(&localCtx);
            Store_SetDepthHackFlags(source,depthHackFlags);
            if(baseTechType==4){
                R_SetModelLightingForSource(modelSurf->surf.info.lightingHandle,source);
                localCtx=listArgs->context;
                R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            }
            R_ChangeDepthRange(state,static_cast<GfxDepthRangeType>(depthHackFlags));
            firstIter=0;
        }
        const int pieceCount=(modelSurf->surf.skinnedCachedOffset<=-16)?(-16-modelSurf->surf.skinnedCachedOffset):1;
        for(int p=0;p<pieceCount;++p){
            const GfxModelRigidSurfacePiece &piece=modelSurf->pieces[p];
            R_SetObjectPlacement(source,&piece.placement);
            localCtx=listArgs->context;
            R_SetupPassPerObjectArgs(&localCtx);
            Store_SetPassPrimVertexShaderArgs(&localCtx);
            const StoreXSurface *xsurf=reinterpret_cast<const StoreXSurface *>(modelSurf->surf.xsurf);
            R_DrawXModelSkinnedUncached(&localCtx,xsurf,xsurf->verts,piece.baseIndex,piece.triCount,piece.vertCount);
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&subMask)==drawSurfSubKey)
            continue;
        if((drawSurf&0xffffffffc0000000ULL)!=drawSurfKey)
            break;
        drawSurfSubKey=drawSurf&subMask;
    }
    return surfIdx;
}

// Original Store MP 140770540, ZM 14076E080, SP 140611D00.
unsigned int R_TessCodeMeshList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    unsigned long long drawSurf=drawSurfList[0];
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    const GfxBackEndData *data=source->input.data;
    const GfxMeshData *mesh=GfxBackEndData_codeMeshPtr(data);
    ID3D11Buffer *ib=mesh->ib;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,mesh->vb.buffer,0u,mesh->vertSize);
    GfxDrawPrimArgs args{0x6000,0,0};
    const unsigned long long targetKey=drawSurf&0xffffffffc1ff0000ULL;
    if((drawSurf&0x10000ULL)!=0){
        Store_SetDepthHackFlags(source,0x40000000u);
        R_ChangeDepthRange(state,GFX_DEPTH_RANGE_VIEWMODEL);
    } else {
        Store_SetDepthHackFlags(source,0u);
        R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    }
    const FxCodeMeshData *codeMeshes=GfxBackEndData_codeMeshes(data);
    const float (*codeMeshArgs)[4]=GfxBackEndData_codeMeshArgs(data);
    unsigned int prevArgCount=0;
    const unsigned short *indices=nullptr;
    unsigned int surfIdx=0;
    for(;;){
        const FxCodeMeshData &codeMesh=codeMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
        if(prevArgCount!=0 || codeMesh.argCount!=0 || indices+args.triCount*3!=codeMesh.indices){
            if(args.triCount!=0){
                args.baseIndex=static_cast<int>(indices-mesh->indices);
                R_DrawIndexedPrimitive(state,&state->prim,&args);
                args.triCount=0;
            }
            indices=codeMesh.indices;
            for(unsigned int i=0;i<codeMesh.argCount;++i){
                const unsigned int constIdx=67u+i;
                memcpy(source->input.consts[constIdx],codeMeshArgs[codeMesh.argOffset+i],16);
                ++source->constVersions[constIdx];
            }
            localCtx=listArgs->context;
            R_SetupPassPerObjectArgs(&localCtx);
            Store_SetPassPrimVertexShaderArgs(&localCtx);
        }
        args.triCount+=static_cast<int>(codeMesh.triCount);
        prevArgCount=codeMesh.argCount;
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&0xffffffffc1ff0000ULL)!=targetKey) break;
    }
    if(args.triCount!=0){
        args.baseIndex=static_cast<int>(indices-mesh->indices);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    return surfIdx;
}

// Original Store MP 140770980, ZM 14076E4C0, SP 140612140.
unsigned int R_TessRopeMeshList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    unsigned long long drawSurf=drawSurfList[0];
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const GfxBackEndData *data=source->input.data;
    const GfxMeshData *mesh=GfxBackEndData_codeMeshPtr(data);
    ID3D11Buffer *ib=mesh->ib;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,mesh->vb.buffer,0u,mesh->vertSize);
    GfxDrawPrimArgs args{0x6000,0,0};
    const unsigned long long targetKey=drawSurf&0xffffffffc0000000ULL;
    const FxCodeMeshData *codeMeshes=GfxBackEndData_codeMeshes(data);
    const float (*codeMeshArgs)[4]=GfxBackEndData_codeMeshArgs(data);
    unsigned int prevArgCount=0;
    const unsigned short *indices=nullptr;
    unsigned int surfIdx=0;
    for(;;){
        const FxCodeMeshData &codeMesh=codeMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
        if(prevArgCount!=0 || codeMesh.argCount!=0 || indices+args.triCount*3!=codeMesh.indices){
            if(args.triCount!=0){
                args.baseIndex=static_cast<int>(indices-mesh->indices);
                R_DrawIndexedPrimitive(state,&state->prim,&args);
                args.triCount=0;
            }
            indices=codeMesh.indices;
            if(baseTechType==4){
                unsigned short lightHandle=0;
                memcpy(&lightHandle,&codeMeshArgs[codeMesh.argOffset][0],sizeof(lightHandle));
                R_SetModelLightingForSource(lightHandle,source);
                localCtx=listArgs->context;
                R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            }
            localCtx=listArgs->context;
            R_SetupPassPerObjectArgs(&localCtx);
            Store_SetPassPrimVertexShaderArgs(&localCtx);
        }
        args.triCount+=static_cast<int>(codeMesh.triCount);
        prevArgCount=codeMesh.argCount;
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&0xffffffffc0000000ULL)!=targetKey) break;
    }
    if(args.triCount!=0){
        args.baseIndex=static_cast<int>(indices-mesh->indices);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    return surfIdx;
}

// Original Store MP 140770CB0, ZM 14076E7F0, SP 140612470.
unsigned int R_TessGlassMeshList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    unsigned long long drawSurf=drawSurfList[0];
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const GfxBackEndData *data=source->input.data;
    const GfxMeshData *mesh=GfxBackEndData_codeMeshPtr(data);
    ID3D11Buffer *ib=mesh->ib;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,mesh->vb.buffer,0u,mesh->vertSize);
    GfxDrawPrimArgs args{0x6000,0,0};
    const unsigned long long targetKey=drawSurf&0xffffffffc0000000ULL;
    const FxCodeMeshData *codeMeshes=GfxBackEndData_codeMeshes(data);
    const unsigned short *indices=nullptr;
    unsigned short curHandle=0;
    unsigned char curProbe=0xff;
    unsigned int surfIdx=0;
    for(;;){
        const FxCodeMeshData &codeMesh=codeMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
        const unsigned short handle=codeMesh.lightingInfo.lightingHandle;
        if(handle!=0){
            if(indices+args.triCount*3!=codeMesh.indices || curHandle!=handle || curProbe!=codeMesh.lightingInfo.reflectionProbeIndex){
                if(args.triCount!=0){
                    args.baseIndex=static_cast<int>(indices-mesh->indices);
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                    args.triCount=0;
                }
                indices=codeMesh.indices;
                curProbe=codeMesh.lightingInfo.reflectionProbeIndex;
                curHandle=handle;
                R_SetModelLightingForSource(curHandle,source);
                localCtx=listArgs->context;
                R_SetReflectionProbe(&localCtx,curProbe);
                R_SetupPassPerObjectArgs(&localCtx);
                Store_SetPassPrimVertexShaderArgs(&localCtx);
            }
            args.triCount+=static_cast<int>(codeMesh.triCount);
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&0xffffffffc0000000ULL)!=targetKey) break;
    }
    if(args.triCount!=0){
        args.baseIndex=static_cast<int>(indices-mesh->indices);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    return surfIdx;
}

// Original Store MP 140771940, ZM 14076F480, SP 140613100.
unsigned int R_TessParticleCloudList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned long long drawSurf=info->drawSurfs[listArgs->firstDrawSurfIndex];
    const GfxBackEndData *data=source->input.data;
    const GfxParticleCloud &cloud=GfxBackEndData_clouds(data)[static_cast<unsigned int>(drawSurf&0xffffULL)];
    const bool shaderUsesVelDirWorld=((state->technique->flags>>8)&1u)!=0;
    R_SetParticleCloudConstants(source,&cloud,shaderUsesVelDirWorld);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    Store_SetDepthHackFlags(source,0u);
    state->prim.vertDeclType=17;
    R_UpdateVertexDecl(state);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const unsigned int count=cloud.count;
    const unsigned int offset=cloud.offset+(cloud.gaussian!=0?0x400u:0u);
    ID3D11Buffer *ib=store_particleCloudIndexBuffer;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,store_particleCloudVertexBuffer,0u,8u);
    R_SetObjectPlacement(source,&cloud.placement);
    localCtx=listArgs->context;
    R_SetupPassPerObjectArgs(&localCtx);
    Store_SetPassPrimVertexShaderArgs(&localCtx);
    GfxDrawPrimArgs args{static_cast<int>(count*4u),static_cast<int>(count*2u),static_cast<int>(offset*6u)};
    R_DrawIndexedPrimitive(state,&state->prim,&args);
    return 1;
}

// Original Store MP 140771000, ZM 14076EB40, SP 1406127C0.
unsigned int R_TessMarkMeshList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    unsigned long long drawSurf=drawSurfList[0];
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_SetDepthHackFlags(source,0u);
    const GfxBackEndData *data=source->input.data;
    const FxMarkMeshData *markMeshes=GfxBackEndData_markMeshes(data);
    const unsigned char firstType=markMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)].modelTypeAndSurf&0xc0u;
    int declType=(firstType==0x40u || firstType==0xc0u)?1:3;
    state->prim.vertDeclType=declType;
    R_UpdateVertexDecl(state);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const GfxMeshData *markMesh=GfxBackEndData_markMesh(data);
    ID3D11Buffer *ib=markMesh->ib;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,markMesh->vb.buffer,0u,markMesh->vertSize);
    GfxDrawPrimArgs args{0x6000,0,0};
    unsigned long long subMask=0xffffffffffff0000ULL;
    if(baseTechType!=4){
        subMask=0xffffffffc0000000ULL;
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
    }
    const GfxStaticModelDrawInst *smodelDrawInsts=GfxWorld_smodelDrawInsts(store_world);
    const unsigned long long drawSurfKey=drawSurf&0xffffffffc0000000ULL;
    const unsigned short *indices=nullptr;
    unsigned int surfIdx=0;
    for(;;){
        if(baseTechType==4){
            if(args.triCount!=0){
                localCtx=listArgs->context;
                Store_SetPassPrimVertexShaderArgs(&localCtx);
                args.baseIndex=static_cast<int>(indices-markMesh->indices);
                R_DrawIndexedPrimitive(state,&state->prim,&args);
                indices=nullptr;
                args.triCount=0;
            }
            const FxMarkMeshData &mm=markMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
            const unsigned char markType=mm.modelTypeAndSurf&0xc0u;
            if(markType==0x40u){
                const GfxStaticModelDrawInst &inst=smodelDrawInsts[mm.modelIndex];
                if(inst.lightingHandle==0){
                    const unsigned long long skipKey=drawSurf&subMask;
                    do{
                        ++surfIdx;
                        if(surfIdx==drawSurfCount) break;
                        drawSurf=drawSurfList[surfIdx];
                    }while((drawSurf&subMask)==skipKey);
                    if(surfIdx<drawSurfCount && (drawSurf&0xffffffffc0000000ULL)==drawSurfKey)
                        continue;
                } else {
                    R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,
                        source->input.consts[69],source->input.consts[70],source->input.consts[71],source->input.consts[72]);
                    ++source->constVersions[69];
                    ++source->constVersions[70];
                    ++source->constVersions[71];
                    ++source->constVersions[72];
                }
            } else if(markType==0xc0u){
                R_SetModelLightingForSource(mm.modelIndex,source);
            } else {
                const unsigned int lmapIndex=static_cast<unsigned int>((drawSurf>>16)&0x1ffULL);
                if(lmapIndex!=0x1fu && (state->pass->customSamplerFlags&2)!=0){
                    GfxImage *lmapImg=reinterpret_cast<GfxImage *>(g_worldDraw->lightmapSecondaryTextures[lmapIndex*2u+1u].basemap);
                    if(state->samplerTexture[13]!=lmapImg){
                        state->samplerTexture[13]=lmapImg;
                        T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,GfxImage *const *),
                                    13u,1u,&state->samplerTexture[13]);
                    }
                    if(state->refSamplerState[13]!=0x62){
                        state->refSamplerState[13]=0x62;
                        if(state->samplerState[13]!=0x62){
                            R_HW_ForceSamplerState(state->prim.device,13u,0x62u);
                            state->samplerState[13]=0x62;
                        }
                    }
                }
            }
            localCtx=listArgs->context;
            R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            R_SetupPassPerObjectArgs(&localCtx);
        }
        const unsigned long long subKey=drawSurf&subMask;
        do{
            const FxMarkMeshData &mm=markMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
            const unsigned char markType=mm.modelTypeAndSurf&0xc0u;
            const int newDeclType=(markType==0x40u || markType==0xc0u)?1:3;
            if(indices+args.triCount*3!=mm.indices || declType!=newDeclType){
                if(args.triCount!=0){
                    localCtx=listArgs->context;
                    Store_SetPassPrimVertexShaderArgs(&localCtx);
                    args.baseIndex=static_cast<int>(indices-markMesh->indices);
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                    args.triCount=0;
                }
                if(declType!=newDeclType){
                    declType=newDeclType;
                    state->prim.vertDeclType=newDeclType;
                    R_UpdateVertexDecl(state);
                }
                indices=mm.indices;
            }
            args.triCount+=static_cast<int>(mm.triCount);
            ++surfIdx;
            if(surfIdx==drawSurfCount) break;
            drawSurf=drawSurfList[surfIdx];
        }while((drawSurf&subMask)==subKey);
        if(surfIdx==drawSurfCount || (drawSurf&0xffffffffc0000000ULL)!=drawSurfKey)
            break;
    }
    if(args.triCount!=0){
        localCtx=listArgs->context;
        Store_SetPassPrimVertexShaderArgs(&localCtx);
        args.baseIndex=static_cast<int>(indices-markMesh->indices);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    return surfIdx;
}

// Original Store MP 1407734C0, ZM 140771000, SP 140614C80.
unsigned int R_TessBModel(const GfxDrawSurfListArgs *listArgs)
{
    ShaderConstantSet savedConstantSet{};
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    const GfxBackEndData *data=source->input.data;
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    ID3D11Buffer *ib=g_worldDraw->indexBuffer;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    unsigned long long drawSurf=drawSurfList[0];
    unsigned long long subMask=0xffffffffffff0000ULL;
    if(baseTechType!=4){
        subMask=0xffffffffc0000000ULL;
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
    }
    const unsigned long long drawSurfKey=drawSurf&0xffffffffc0000000ULL;
    unsigned int surfIdx=0;
    for(;;){
        if(baseTechType==4){
            const unsigned int lmapIndex=static_cast<unsigned int>((drawSurf>>16)&0x1ffULL);
            if(lmapIndex!=0x1fu && (state->pass->customSamplerFlags&2)!=0){
                GfxImage *lmapImg=reinterpret_cast<GfxImage *>(g_worldDraw->lightmapSecondaryTextures[lmapIndex*2u+1u].basemap);
                if(state->samplerTexture[13]!=lmapImg){
                    state->samplerTexture[13]=lmapImg;
                    T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,GfxImage *const *),
                                13u,1u,&state->samplerTexture[13]);
                }
                if(state->refSamplerState[13]!=0x62){
                    state->refSamplerState[13]=0x62;
                    if(state->samplerState[13]!=0x62){
                        R_HW_ForceSamplerState(state->prim.device,13u,0x62u);
                        state->samplerState[13]=0x62;
                    }
                }
            }
            localCtx=listArgs->context;
            R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            R_SetupPassPerObjectArgs(&localCtx);
        }
        const unsigned long long subKey=drawSurf&subMask;
        GfxDrawPrimArgs args{0,0,-1};
        int curVertDataOffset0=-1;
        const ShaderConstantSet *curConstSet=nullptr;
        for(;;){
            const BModelSurface *bSurf=reinterpret_cast<const BModelSurface *>(
                reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
            const StoreBspSurfNode *surface=bSurf->surf;
            const GfxScaledPlacement *remotePlacement=bSurf->placement;
            const ShaderConstantSet *srcSet=bSurf->shaderConstSet;
            const int ptrDiff=static_cast<int>((reinterpret_cast<long long>(source->objectPlacement)-reinterpret_cast<long long>(remotePlacement))>>5);
            const int scsDiff=static_cast<int>(reinterpret_cast<long long>(srcSet)-reinterpret_cast<long long>(curConstSet));
            if(((args.triCount*3-surface->tris.baseIndex+args.baseIndex)|ptrDiff|(curVertDataOffset0-surface->tris.vertexDataOffset0)|scsDiff)!=0){
                if(args.triCount>0)
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                args.vertexCount=0;
                args.triCount=0;
                args.baseIndex=surface->tris.baseIndex;
                curVertDataOffset0=surface->tris.vertexDataOffset0;
                if(savedConstantSet.used!=0){
                    for(unsigned i=0;i<7;++i){
                        if((savedConstantSet.used&(1u<<i))!=0)
                            R_UpdateCodeConstantFromVec4(source,savedConstantSet.constantSource[i],savedConstantSet.value[i]);
                    }
                }
                savedConstantSet.used=0;
                int updatedConstant=0;
                if(srcSet!=nullptr && srcSet->used!=0){
                    memcpy(savedConstantSet.constantSource,srcSet->constantSource,7);
                    savedConstantSet.used=srcSet->used;
                    for(unsigned i=0;i<7;++i){
                        if((savedConstantSet.used&(1u<<i))!=0)
                            memcpy(savedConstantSet.value[i],source->input.consts[savedConstantSet.constantSource[i]],16);
                    }
                    for(unsigned i=0;i<7;++i){
                        if((srcSet->used&(1u<<i))!=0)
                            updatedConstant|=R_UpdateCodeConstantFromVec4(source,srcSet->constantSource[i],srcSet->value[i]);
                    }
                }
                curConstSet=srcSet;
                const MaterialPass *curPass=state->pass;
                if(curPass->stableArgCount!=0){
                    localCtx=listArgs->context;
                    R_SetPassPixelShaderStableArguments(&localCtx,curPass->stableArgCount,curPass->args+curPass->perPrimArgCount+curPass->perObjArgCount);
                }
                if(updatedConstant!=0)
                    Store_SetPassVertexShaderStableArgs(&localCtx);
                localCtx=listArgs->context;
                R_SetBModelPlacement(&localCtx,surface,remotePlacement);
                int worldDecl=4;
                if((state->technique->flags&8)!=0)
                    worldDecl+=state->material->techniqueSet->worldVertFormat;
                state->prim.vertDeclType=worldDecl;
                R_UpdateVertexDecl(state);
                R_SetStreamsForBspSurface(&state->prim,&surface->tris);
                Store_SetPassPrimVertexShaderArgs(&localCtx);
            }
            args.triCount+=surface->tris.triCount;
            if(args.vertexCount<surface->tris.vertexCount)
                args.vertexCount=surface->tris.vertexCount;
            ++surfIdx;
            if(surfIdx==drawSurfCount) break;
            drawSurf=drawSurfList[surfIdx];
            if((drawSurf&subMask)!=subKey) break;
        }
        if(args.triCount>0)
            R_DrawIndexedPrimitive(state,&state->prim,&args);
        if(surfIdx==drawSurfCount || (drawSurf&0xffffffffc0000000ULL)!=drawSurfKey)
            break;
    }
    if(savedConstantSet.used!=0){
        for(unsigned i=0;i<7;++i){
            if((savedConstantSet.used&(1u<<i))!=0)
                R_UpdateCodeConstantFromVec4(source,savedConstantSet.constantSource[i],savedConstantSet.value[i]);
        }
    }
    return surfIdx;
}

namespace {
const unsigned char s_renderTargetBehavior[72]={
    1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1
};

struct D3D11ViewportLocal {
    float TopLeftX;
    float TopLeftY;
    float Width;
    float Height;
    float MinDepth;
    float MaxDepth;
};

struct D3D11RectLocal {
    int left;
    int top;
    int right;
    int bottom;
};

void Store_FlushViewportToHardware(GfxCmdBufSourceState *source,GfxCmdBufState *state){
    GfxViewport viewport;
    R_GetViewport(source,&viewport);
    if(viewport.x!=state->viewport.x || viewport.y!=state->viewport.y || viewport.width!=state->viewport.width || viewport.height!=state->viewport.height){
        state->viewport=viewport;
        D3D11ViewportLocal vp;
        vp.TopLeftX=static_cast<float>(viewport.x);
        vp.TopLeftY=static_cast<float>(viewport.y);
        vp.Width=static_cast<float>(viewport.width);
        vp.Height=static_cast<float>(viewport.height);
        vp.MinDepth=state->depthRangeFar;
        vp.MaxDepth=state->depthRangeNear;
        ID3D11DeviceContext *dev=state->prim.device;
        T6_COM_CALL(dev,44,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,const D3D11ViewportLocal *),1u,&vp);
    }
    R_UpdateViewport(source,&viewport);
}

void Store_CopyCustomCodeConstants(const StoreCmdBufContext *context){
    GfxCmdBufSourceState *source=context->source;
    GfxCmdBufState *state=context->state;
    for(unsigned i=0;i<37;++i){
        const unsigned short cb=g_customVertexCodeConstMapping[i].cbuffer;
        const unsigned short dst=g_customVertexCodeConstMapping[i].dest;
        const unsigned short idx=g_customVertexCodeConstMapping[i].codeConst.index;
        memcpy(state->prim.constants[cb]+dst,source->input.consts[idx],16);
        state->prim.constantsDirty[cb]=true;
    }
    for(unsigned i=0;i<41;++i){
        const unsigned short cb=g_customPixelCodeConstMapping[i].cbuffer;
        const unsigned short dst=g_customPixelCodeConstMapping[i].dest;
        const unsigned short idx=g_customPixelCodeConstMapping[i].codeConst.index;
        memcpy(state->prim.constants[cb]+dst,source->input.consts[idx],16);
        state->prim.constantsDirty[cb]=true;
    }
}

void Store_ResetDepthHackNearClip(GfxCmdBufSourceState *source){
    if(source->depthHackFlags!=0){
        ++source->matrixVersions[2];
        ++source->matrixVersions[4];
        ++source->matrixVersions[5];
        source->input.consts[66][3]=-source->input.consts[66][3];
        ++source->constVersions[66];
        source->depthHackFlags=0;
    }
}
}

// Original Store MP 14072B3E0, ZM 140728F90, SP 1405CC4B0 (server RB_SetIdentity 00A50150).
void RB_SetIdentity(){
    if(gfxCmdBufSourceState.viewMode==VIEW_MODE_IDENTITY)
        return;
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    gfxCmdBufSourceState.viewMode=VIEW_MODE_IDENTITY;
    memcpy(&gfxCmdBufSourceState.viewParms,&g_identityViewParms,sizeof(GfxViewParms));
    gfxCmdBufSourceState.eyeOffset[0]=0.0f;
    gfxCmdBufSourceState.eyeOffset[1]=0.0f;
    gfxCmdBufSourceState.eyeOffset[2]=0.0f;
    gfxCmdBufSourceState.eyeOffset[3]=1.0f;
    Store_ResetWorldMatrix(&gfxCmdBufSourceState);
}

// Original Store MP 14073D610, ZM 14073B140, SP 1405DFF80 (server RB_SetTessTechnique 00A65060 with RB_BeginSurface 00A64D20 inlined).
void RB_SetTessTechnique(const Material *material,unsigned char techType){
    if(gfxCmdBufState.material==material && gfxCmdBufState.techType==techType)
        return;
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    tess.primType=4;
    tess.firstVertex=0;
    tess.lastVertex=0;
    gfxCmdBufState.prim.vertDeclType=0;
    gfxCmdBufState.material=material;
    gfxCmdBufState.techType=techType;
    gfxCmdBufState.technique=material->techniqueSet->techniques[techType];
}

// Original Store MP 14073D680, ZM 14073B1B0, SP 1405DFFF0 (server RB_EndTessSurface 00A64FD0 with RB_DrawTessSurface 00A64E80 and R_DrawTessTechnique 00A64AF0 inlined).
void RB_EndTessSurface(){
    if(gfxCmdBufSourceState.viewportIsDirty){
        Store_FlushViewportToHardware(&gfxCmdBufSourceState,&gfxCmdBufState);
        if(!gfxCmdBufSourceState.scissorEnabled){
            if(gfxCmdBufState.scissorEnabled!=0){
                const unsigned char rtId=gfxCmdBufState.renderTargetId;
                ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
                gfxCmdBufState.scissorEnabled=0;
                D3D11RectLocal r;
                r.left=0;
                r.top=0;
                r.right=store_renderTargets[rtId].width;
                r.bottom=store_renderTargets[rtId].height;
                T6_COM_CALL(dev,45,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,const D3D11RectLocal *),1u,&r);
            }
        } else {
            GfxViewport sc=gfxCmdBufSourceState.scissorViewport;
            if(sc.x<0){
                int w=sc.width+sc.x;
                sc.x=0;
                if(w<=0) w=0;
                sc.width=w;
            }
            if(sc.y<0){
                int h=sc.height+sc.y;
                sc.y=0;
                if(h<=0) h=0;
                sc.height=h;
            }
            const unsigned char rtId=gfxCmdBufState.renderTargetId;
            const int rtW=store_renderTargets[rtId].width;
            if(sc.x>rtW){
                sc.x=rtW;
                sc.width=0;
            }
            if(sc.x+sc.width>rtW)
                sc.width=rtW-sc.x;
            const int rtH=store_renderTargets[rtId].height;
            if(sc.y>rtH){
                sc.y=rtH;
                sc.height=0;
            }
            if(sc.y+sc.height>rtH)
                sc.height=rtH-sc.y;
            if(gfxCmdBufState.scissorEnabled==0 || sc.x!=gfxCmdBufState.scissor.x || sc.y!=gfxCmdBufState.scissor.y || sc.width!=gfxCmdBufState.scissor.width || sc.height!=gfxCmdBufState.scissor.height){
                gfxCmdBufState.scissor=sc;
                gfxCmdBufState.scissorEnabled=1;
                D3D11RectLocal r;
                r.left=sc.x;
                r.top=sc.y;
                r.right=sc.x+sc.width;
                r.bottom=sc.y+sc.height;
                ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
                T6_COM_CALL(dev,45,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,const D3D11RectLocal *),1u,&r);
            }
        }
    }
    GfxDrawPrimArgs args;
    args.vertexCount=tess.vertexCount;
    args.triCount=tess.indexCount/3;
    args.baseIndex=R_SetIndexDataIndexCount(&gfxCmdBufState,tess.indices,tess.indexCount);
    const StoreCmdBufContext ctx=gfxCmdBufContext;
    GfxCmdBufState *state=ctx.state;
    const MaterialTechnique *tech=state->technique;
    GfxVertexBufferState *vb=GfxBackEndData_dynamicVertexBuffer(state->backEndData);
    const int vertexOffset=Store_SetVertexData(state,tess.verts,tess.vertexCount);
    for(unsigned int passIndex=0;passIndex<tech->passCount;++passIndex){
        StoreCmdBufContext localCtx=ctx;
        R_SetupPass(&localCtx,passIndex);
        R_UpdateVertexDecl(state);
        const MaterialPass *pass=state->pass;
        if(pass->stableArgCount!=0){
            localCtx=ctx;
            R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
        }
        Store_SetStreamSource(&state->prim,vb->buffer,static_cast<unsigned int>(vertexOffset),0x20u);
        localCtx=ctx;
        R_SetupPassPerObjectArgs(&localCtx);
        localCtx=ctx;
        Store_SetPassPrimVertexShaderArgs(&localCtx);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    tess.indexCount=0;
    tess.vertexCount=0;
}

// Original Store MP 14072DD20, ZM 14072B8D0, SP 1405CEDE0 (server TessQuad 00A52B50).
void TessQuad(unsigned short v0,unsigned short v1,unsigned short v2,unsigned short v3){
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.indices[tess.indexCount]=static_cast<unsigned short>(v0+base);
    tess.indices[tess.indexCount+1]=static_cast<unsigned short>(v1+base);
    tess.indices[tess.indexCount+2]=static_cast<unsigned short>(v2+base);
    tess.indices[tess.indexCount+3]=static_cast<unsigned short>(v0+base);
    tess.indices[tess.indexCount+4]=static_cast<unsigned short>(v2+base);
    tess.indices[tess.indexCount+5]=static_cast<unsigned short>(v3+base);
    tess.indexCount+=6;
}

// Original Store MP 14072B8F0, ZM 1407294A0, SP 1405CC9C0 (server RB_DrawStretchPic 00A50620).
void RB_DrawStretchPic(const Material *material,float x,float y,float w,float h,float s0,float t0,float s1,float t1,unsigned int color){
    RB_SetTessTechnique(material,2);
    if(tess.vertexCount+4>0xfffe || tess.indexCount+6>0x100000){
        RB_EndTessSurface();
        const Material *curMat=gfxCmdBufState.material;
        const unsigned char curTech=gfxCmdBufState.techType;
        tess.firstVertex=0;
        tess.lastVertex=0;
        gfxCmdBufState.prim.vertDeclType=0;
        gfxCmdBufState.technique=curMat->techniqueSet->techniques[curTech];
    }
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.indices[tess.indexCount]=static_cast<unsigned short>(base+3);
    tess.indices[tess.indexCount+1]=base;
    tess.indices[tess.indexCount+2]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+3]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+4]=base;
    tess.indices[tess.indexCount+5]=static_cast<unsigned short>(base+1);
    tess.indexCount+=6;
    const float x1=x+w;
    const float y1=y+h;
    GfxVertex *v0=&tess.verts[tess.vertexCount];
    v0->xyzw[0]=x;
    v0->xyzw[1]=y;
    v0->xyzw[2]=0.0f;
    v0->xyzw[3]=1.0f;
    v0->color=color;
    v0->texCoord[0]=s0;
    v0->texCoord[1]=t0;
    v0->normal=0x3ffe7f7fu;
    GfxVertex *v1=&tess.verts[tess.vertexCount+1];
    v1->xyzw[0]=x1;
    v1->xyzw[1]=y;
    v1->xyzw[2]=0.0f;
    v1->xyzw[3]=1.0f;
    v1->color=color;
    v1->texCoord[0]=s1;
    v1->texCoord[1]=t0;
    v1->normal=0x3ffe7f7fu;
    GfxVertex *v2=&tess.verts[tess.vertexCount+2];
    v2->xyzw[0]=x1;
    v2->xyzw[1]=y1;
    v2->xyzw[2]=0.0f;
    v2->xyzw[3]=1.0f;
    v2->color=color;
    v2->texCoord[0]=s1;
    v2->texCoord[1]=t1;
    v2->normal=0x3ffe7f7fu;
    GfxVertex *v3=&tess.verts[tess.vertexCount+3];
    v3->xyzw[0]=x;
    v3->xyzw[1]=y1;
    v3->xyzw[2]=0.0f;
    v3->xyzw[3]=1.0f;
    v3->color=color;
    v3->texCoord[0]=s0;
    v3->texCoord[1]=t1;
    v3->normal=0x3ffe7f7fu;
    tess.vertexCount+=4;
}

// Original Store MP 14072BB40, ZM 1407296F0, SP 1405CCC10 (server RB_DrawStretchPicW 00A507F0).
void RB_DrawStretchPicW(const Material *material,float x,float y,float w0,float w,float h,float s0,float t0,float s1,float t1,unsigned int color){
    RB_SetTessTechnique(material,2);
    if(tess.vertexCount+4>0xfffe || tess.indexCount+6>0x100000){
        RB_EndTessSurface();
        const Material *curMat=gfxCmdBufState.material;
        const unsigned char curTech=gfxCmdBufState.techType;
        tess.firstVertex=0;
        tess.lastVertex=0;
        gfxCmdBufState.prim.vertDeclType=0;
        gfxCmdBufState.technique=curMat->techniqueSet->techniques[curTech];
    }
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.indices[tess.indexCount]=static_cast<unsigned short>(base+3);
    tess.indices[tess.indexCount+1]=base;
    tess.indices[tess.indexCount+2]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+3]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+4]=base;
    tess.indices[tess.indexCount+5]=static_cast<unsigned short>(base+1);
    tess.indexCount+=6;
    const float x1=x+w;
    const float y1=y+h;
    GfxVertex *v0=&tess.verts[tess.vertexCount];
    v0->xyzw[0]=x;
    v0->xyzw[1]=y;
    v0->xyzw[2]=0.0f;
    v0->xyzw[3]=w0;
    v0->color=color;
    v0->texCoord[0]=s0;
    v0->texCoord[1]=t0;
    v0->normal=0x3ffe7f7fu;
    GfxVertex *v1=&tess.verts[tess.vertexCount+1];
    v1->xyzw[0]=x1;
    v1->xyzw[1]=y;
    v1->xyzw[2]=0.0f;
    v1->xyzw[3]=w0;
    v1->color=color;
    v1->texCoord[0]=s1;
    v1->texCoord[1]=t0;
    v1->normal=0x3ffe7f7fu;
    GfxVertex *v2=&tess.verts[tess.vertexCount+2];
    v2->xyzw[0]=x1;
    v2->xyzw[1]=y1;
    v2->xyzw[2]=0.0f;
    v2->xyzw[3]=w0;
    v2->color=color;
    v2->texCoord[0]=s1;
    v2->texCoord[1]=t1;
    v2->normal=0x3ffe7f7fu;
    GfxVertex *v3=&tess.verts[tess.vertexCount+3];
    v3->xyzw[0]=x;
    v3->xyzw[1]=y1;
    v3->xyzw[2]=0.0f;
    v3->xyzw[3]=w0;
    v3->color=color;
    v3->texCoord[0]=s0;
    v3->texCoord[1]=t1;
    v3->normal=0x3ffe7f7fu;
    tess.vertexCount+=4;
}

// Original Store MP 14072BD90, ZM 140729940, SP 1405CCE60 (server RB_DrawStretchPicFlipST 00A50B90).
void RB_DrawStretchPicFlipST(const Material *material,float x,float y,float w,float h,float s0,float t0,float s1,float t1,unsigned int color){
    RB_SetTessTechnique(material,2);
    if(tess.vertexCount+4>0xfffe || tess.indexCount+6>0x100000){
        RB_EndTessSurface();
        const Material *curMat=gfxCmdBufState.material;
        const unsigned char curTech=gfxCmdBufState.techType;
        tess.firstVertex=0;
        tess.lastVertex=0;
        gfxCmdBufState.prim.vertDeclType=0;
        gfxCmdBufState.technique=curMat->techniqueSet->techniques[curTech];
    }
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.indices[tess.indexCount]=static_cast<unsigned short>(base+3);
    tess.indices[tess.indexCount+1]=base;
    tess.indices[tess.indexCount+2]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+3]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+4]=base;
    tess.indices[tess.indexCount+5]=static_cast<unsigned short>(base+1);
    tess.indexCount+=6;
    const float x1=x+w;
    const float y1=y+h;
    GfxVertex *v0=&tess.verts[tess.vertexCount];
    v0->xyzw[0]=x;
    v0->xyzw[1]=y;
    v0->xyzw[2]=0.0f;
    v0->xyzw[3]=1.0f;
    v0->color=color;
    v0->texCoord[0]=s0;
    v0->texCoord[1]=t0;
    v0->normal=0x3ffe7f7fu;
    GfxVertex *v1=&tess.verts[tess.vertexCount+1];
    v1->xyzw[0]=x1;
    v1->xyzw[1]=y;
    v1->xyzw[2]=0.0f;
    v1->xyzw[3]=1.0f;
    v1->color=color;
    v1->texCoord[0]=s0;
    v1->texCoord[1]=t1;
    v1->normal=0x3ffe7f7fu;
    GfxVertex *v2=&tess.verts[tess.vertexCount+2];
    v2->xyzw[0]=x1;
    v2->xyzw[1]=y1;
    v2->xyzw[2]=0.0f;
    v2->xyzw[3]=1.0f;
    v2->color=color;
    v2->texCoord[0]=s1;
    v2->texCoord[1]=t1;
    v2->normal=0x3ffe7f7fu;
    GfxVertex *v3=&tess.verts[tess.vertexCount+3];
    v3->xyzw[0]=x;
    v3->xyzw[1]=y1;
    v3->xyzw[2]=0.0f;
    v3->xyzw[3]=1.0f;
    v3->color=color;
    v3->texCoord[0]=s1;
    v3->texCoord[1]=t0;
    v3->normal=0x3ffe7f7fu;
    tess.vertexCount+=4;
}

// Original Store MP 14072C290, ZM 140729E40, SP 1405CD360 (server RB_DrawFullScreenColoredQuad 00A50FD0).
void RB_DrawFullScreenColoredQuad(const Material *material,float s0,float t0,float s1,float t1,unsigned int color){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    R_Set2D(&gfxCmdBufSourceState);
    RB_DrawStretchPic(material,0.0f,0.0f,static_cast<float>(gfxCmdBufSourceState.renderTargetWidth),static_cast<float>(gfxCmdBufSourceState.renderTargetHeight),s0,t0,s1,t1,color);
    RB_EndTessSurface();
}

// Original Store MP 14072C350, ZM 140729F00, SP 1405CD420 (server RB_FullScreenColoredFilter 00A51070).
void RB_FullScreenColoredFilter(const Material *material,unsigned int color){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    R_Set2D(&gfxCmdBufSourceState);
    RB_DrawStretchPic(material,0.0f,0.0f,static_cast<float>(gfxCmdBufSourceState.renderTargetWidth),static_cast<float>(gfxCmdBufSourceState.renderTargetHeight),0.0f,0.0f,1.0f,1.0f,color);
    RB_EndTessSurface();
}

// Original Store MP 14072C3E0, ZM 140729F90, SP 1405CD4B0 (server RB_FullScreenFilterWithFlag 00A51100).
void RB_FullScreenFilterWithFlag(const Material *material,unsigned char flag){
    float *c=gfxCmdBufSourceState.input.consts[85];
    if(c[0]!=0.0f || c[1]!=0.0f || c[2]!=1.0f || c[3]!=1.0f){
        c[0]=0.0f;
        c[1]=0.0f;
        c[2]=1.0f;
        c[3]=1.0f;
        ++gfxCmdBufSourceState.constVersions[85];
    }
    if((flag&4)!=0)
        RB_DrawFullScreenColoredQuad(material,0.0f,0.0f,1.0f,1.0f,0xffffffffu);
    else
        RB_FullScreenColoredFilter(material,0xffffffffu);
}

// Original Store MP 14072C8D0, ZM 14072A480, SP 1405CD990 (server RB_StretchPicCmd 00A51880).
void RB_StretchPicCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchPic *>(execState->cmd);
    RB_DrawStretchPicW(cmd->material,cmd->x,cmd->y,cmd->w0,cmd->w,cmd->h,cmd->s0,cmd->t0,cmd->s1,cmd->t1,cmd->color);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 14072C950, ZM 14072A500, SP 1405CDA10 (server RB_StretchPicCmdFlipST 00A51940).
void RB_StretchPicCmdFlipST(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchPic *>(execState->cmd);
    RB_DrawStretchPicFlipST(cmd->material,cmd->x,cmd->y,cmd->w,cmd->h,cmd->s0,cmd->t0,cmd->s1,cmd->t1,cmd->color);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 14072DCD0, ZM 14072B880, SP 1405CED90 (server RB_DrawFullScreenColoredQuadCmd 00A52A70).
void RB_DrawFullScreenColoredQuadCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawFullScreenColoredQuad *>(execState->cmd);
    RB_DrawFullScreenColoredQuad(cmd->material,cmd->s0,cmd->t0,cmd->s1,cmd->t1,cmd->color);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 14072E4C0, ZM 14072C070, SP 1405CF580 (server RB_ConstantSetCmd 00A53030 with RB_ApplyShaderConstantSet 00A3FA70 inlined).
void RB_ConstantSetCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdConstantSet *>(execState->cmd);
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const ShaderConstantSet *scs=&cmd->scs;
    if(scs!=nullptr && scs->used!=0){
        for(unsigned i=0;i<7;++i){
            if((scs->used&(1u<<i))!=0)
                R_UpdateCodeConstantFromVec4(&gfxCmdBufSourceState,scs->constantSource[i],scs->value[i]);
        }
    }
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 14072F520, ZM 14072D0D0, SP 1405D0300 (server RB_ClearScreenCmd 00A53FA0).
void RB_ClearScreenCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdClearScreen *>(execState->cmd);
    Store_ClearScreen(&gfxCmdBufState,cmd->whichToClear,cmd->color,cmd->depth,cmd->stencil);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 14072F810, ZM 14072D3C0, SP 1405D05F0 (server RB_SaveScreenCmd 00A54210).
void RB_SaveScreenCmd(GfxRenderCommandExecState *execState){
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 1407319A0, ZM 14072F550, SP 1405D2780 (server RB_SetCustomConstantCmd 00A56130).
void RB_SetCustomConstantCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdSetCustomConstant *>(execState->cmd);
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const unsigned int type=cmd->type;
    gfxCmdBufSourceState.input.consts[type][0]=cmd->vec[0];
    gfxCmdBufSourceState.input.consts[type][1]=cmd->vec[1];
    gfxCmdBufSourceState.input.consts[type][2]=cmd->vec[2];
    gfxCmdBufSourceState.input.consts[type][3]=cmd->vec[3];
    ++gfxCmdBufSourceState.constVersions[type];
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 140731A20, ZM 14072F5D0, SP 1405D2800 (server RB_SetMaterialColorCmd 00A56170).
void RB_SetMaterialColorCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdSetMaterialColor *>(execState->cmd);
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    gfxCmdBufSourceState.input.consts[0x2e][0]=cmd->color[0];
    gfxCmdBufSourceState.input.consts[0x2e][1]=cmd->color[1];
    gfxCmdBufSourceState.input.consts[0x2e][2]=cmd->color[2];
    gfxCmdBufSourceState.input.consts[0x2e][3]=cmd->color[3];
    ++gfxCmdBufSourceState.constVersions[0x2e];
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 140731A90, ZM 14072F640, SP 1405D2870 (server RB_BeginViewCmd 00A561D0).
void RB_BeginViewCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdBeginView *>(execState->cmd);
    R_BeginView(&gfxCmdBufSourceState,&cmd->sceneDef,cmd->viewParms);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 140731AD0, ZM 14072F680, SP 1405D28B0 (server RB_SetViewportCmd 00A56210 with R_SetViewportStruct 00A8EC00 inlined).
void RB_SetViewportCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdSetViewport *>(execState->cmd);
    gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
    gfxCmdBufSourceState.viewportIsDirty=true;
    gfxCmdBufSourceState.sceneViewport=cmd->viewport;
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 140731B20, ZM 14072F6D0, SP 1405D2900 (server RB_SetScissorCmd 00A56250 with R_SetScissorStruct / R_ClearScissorStruct inlined).
void RB_SetScissorCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdSetScissor *>(execState->cmd);
    if(cmd->enabled!=0){
        gfxCmdBufSourceState.viewportIsDirty=true;
        gfxCmdBufSourceState.scissorEnabled=true;
        gfxCmdBufSourceState.scissorViewport=cmd->scissor;
        gfxCmdBufSourceState.scissorViewport.x+=gfxCmdBufSourceState.sceneViewport.x;
        gfxCmdBufSourceState.scissorViewport.y+=gfxCmdBufSourceState.sceneViewport.y;
    } else {
        gfxCmdBufSourceState.viewportIsDirty=true;
        gfxCmdBufSourceState.scissorEnabled=false;
    }
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 140731BA0, ZM 14072F750, SP 1405D2980 (server RB_ResolveCompositeCmd 00A562B0).
void RB_ResolveCompositeCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdResolveComposite *>(execState->cmd);

    const unsigned char fb=r_glob.frameBuffer;
    gfxCmdBufSourceState.viewportBehavior=s_renderTargetBehavior[fb];
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[fb].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[fb].height;
    StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetRenderTarget(&localCtx,fb);
    cmd->callback(store_renderTargets[0x19].image);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 140735890, ZM 140733440, SP 1405D6790 (server RB_ProjectionSetCmd 00A5A470).
void RB_ProjectionSetCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdProjectionSet *>(execState->cmd);
    if(cmd->projection==0){
        if(tess.indexCount!=0)
            RB_EndTessSurface();
        R_Set2D(&gfxCmdBufSourceState);
    } else if(cmd->projection==1){
        if(tess.indexCount!=0)
            RB_EndTessSurface();
        Store_Set3DView(&gfxCmdBufSourceState);
    }
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// Original Store MP 14072E550, ZM 14072C100, SP 1405CF610 (server R_RenderDrawSurfBspListMaterial 00A532B0).
unsigned int R_RenderDrawSurfBspListMaterial(const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info,unsigned int firstDrawSurfIndex){
    const unsigned int subListCount=info->drawSurfCount-firstDrawSurfIndex;
    const unsigned long long drawSurf=info->drawSurfs[firstDrawSurfIndex];
    StoreCmdBufContext localCtx=*context;
    const unsigned char techType=R_GetTechType(&localCtx,info,info->baseTechType,drawSurf);
    R_SetShadowableLight(context->source,static_cast<unsigned int>((drawSurf>>44)&0xffu));
    const Material *mat=store_sortedMaterials[(drawSurf>>32)&0xfffu];
    const MaterialTechnique *tech=mat->techniqueSet->techniques[techType];
    GfxCmdBufState *state=context->state;
    state->material=mat;
    state->technique=tech;
    if(tech==nullptr){
        const unsigned long long key=drawSurf&0xffffffffc0000000ULL;
        unsigned int count=0;
        while(count<subListCount){
            if((info->drawSurfs[firstDrawSurfIndex+count]&0xffffffffc0000000ULL)!=key)
                break;
            ++count;
        }
        return count;
    }
    state->techType=techType;
    localCtx=*context;
    R_SetupPass(&localCtx,0);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        localCtx=*context;
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    localCtx=*context;
    R_SetupPassPerObjectArgs(&localCtx);
    localCtx=*context;
    Store_SetPassPrimVertexShaderArgs(&localCtx);
    ID3D11Buffer *savedVb0=state->prim.streams.vbs[0];
    ID3D11Buffer *savedVb1=state->prim.streams.vbs[1];
    GfxTrianglesDrawStream stream;
    memset(&stream,0,sizeof(stream));
    stream.primDrawSurfPos=GfxBackEndData_primDrawSurfsBuf(context->source->input.data)+(drawSurf&0xffffu)*2u;
    stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(savedVb1);
    stream.lightmapSecondaryTexture=reinterpret_cast<const GfxTexture *>(savedVb0);
    stream.customSamplerFlags=pass->customSamplerFlags;
    stream.whiteTexture=reinterpret_cast<GfxTexture *>(context->source);
    stream.sourceState=reinterpret_cast<GfxCmdBufSourceState *>(state);
    stream.surfaces=GfxWorld_surfaces(store_world);
    R_DrawBspDrawSurfsLit(&stream,state);
    state->prim.streams.vbs[1]=savedVb1;
    state->prim.streams.vbs[0]=savedVb0;
    return 1;
}

// Original Store MP 14072E7C0, ZM 14072C370, SP 1405CF880 (server R_RenderDrawSurfListMaterial 00A534D0).
unsigned int R_RenderDrawSurfListMaterial(const GfxDrawSurfListArgs *listArgs){
    GfxDrawSurfListInfo *info=const_cast<GfxDrawSurfListInfo *>(listArgs->info);
    const unsigned int firstDrawSurfIndex=listArgs->firstDrawSurfIndex;
    const unsigned int subListCount=info->drawSurfCount-firstDrawSurfIndex;
    const unsigned long long drawSurf=info->drawSurfs[firstDrawSurfIndex];
    const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfu);
    GfxCmdBufSourceState *source=listArgs->context.source;
    ShaderConstantSet savedScs;
    savedScs.used=0;
    if(surfType-6u<=4u){
        const unsigned int scsIndex=static_cast<unsigned int>((drawSurf>>18)&0x7fu);
        if(scsIndex!=0){
            const ShaderConstantSet *srcScs=&GfxBackEndData_shaderConstantSets(source->input.data)[scsIndex];
            if(srcScs!=nullptr){
                RB_SaveCurrentShaderConstantSetValues(&savedScs,source,srcScs);
                info=const_cast<GfxDrawSurfListInfo *>(listArgs->info);
            }
        }
    }
    const unsigned char origBaseTechType=info->baseTechType;
    if(origBaseTechType==0xffu){
        const Material *mat=store_sortedMaterials[(drawSurf>>32)&0xfffu];
        const MaterialTechniqueSet *ts=mat->techniqueSet;
        if(ts->techniques[4]!=nullptr)
            info->baseTechType=4;
        else if(ts->techniques[3]!=nullptr)
            info->baseTechType=3;
    }
    StoreCmdBufContext localCtx=listArgs->context;
    unsigned int count=0;
    if(R_SetMaterial(&localCtx,listArgs->info,drawSurf)==0){
        const unsigned long long *drawSurfs=listArgs->info->drawSurfs;
        const unsigned long long key=drawSurfs[firstDrawSurfIndex]&0xffffffffc0000000ULL;
        while(count<subListCount){
            if((drawSurfs[firstDrawSurfIndex+count]&0xffffffffc0000000ULL)!=key)
                break;
            ++count;
        }
    } else {
        const unsigned int passCount=listArgs->context.state->technique->passCount;
        for(unsigned int passIndex=0;passIndex<passCount;++passIndex){
            R_UpdateMaterialTime(listArgs->context.source,0.0f,0.0f);
            localCtx=listArgs->context;
            R_SetupPass(&localCtx,passIndex);
            count=rb_tessTable[surfType](listArgs);
        }
    }
    const_cast<GfxDrawSurfListInfo *>(listArgs->info)->baseTechType=origBaseTechType;
    if(savedScs.used!=0){
        for(unsigned i=0;i<7;++i){
            if((savedScs.used&(1u<<i))!=0)
                R_UpdateCodeConstantFromVec4(source,savedScs.constantSource[i],savedScs.value[i]);
        }
    }
    return count;
}

// Original Store MP 14072E9F0, ZM 14072C5A0, SP 1405CFB60 (server R_DrawSurfs 00A538F0).
void R_DrawSurfs(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info){
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Store_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    source->input.consts[0x6a][0]=0.0f;
    source->input.consts[0x6a][1]=0.0f;
    source->input.consts[0x6a][2]=0.0f;
    source->input.consts[0x6a][3]=0.0f;
    ++source->constVersions[0x6a];
    source->input.consts[0xa4][0]=0.0f;
    source->input.consts[0xa4][1]=0.0f;
    source->input.consts[0xa4][2]=0.0f;
    source->input.consts[0xa4][3]=0.0f;
    ++source->constVersions[0xa4];
    float dissolve[4]={0.0f,0.0f,0.0f,0.0f};
    if(r_swrk_override_characterDissolveColor!=nullptr){
        const float *vec=&r_swrk_override_characterDissolveColor->current.value;
        dissolve[0]=vec[0];
        dissolve[1]=vec[1];
        dissolve[2]=vec[2];
        dissolve[3]=vec[3];
    }
    source->input.consts[0xa4][0]=dissolve[0];
    source->input.consts[0xa4][1]=dissolve[1];
    source->input.consts[0xa4][2]=dissolve[2];
    source->input.consts[0xa4][3]=dissolve[3];
    ++source->constVersions[0xa4];
    RB_UI3D_SetShaderConstants(source,info->viewInfo!=nullptr?&info->viewInfo->rbUI3D:nullptr);
    RB_QRCode_SetShaderConstants(source,info->viewInfo!=nullptr?&info->viewInfo->rbQRCode:nullptr);
    GfxDrawSurfListArgs listArgs;
    listArgs.context=*context;
    listArgs.firstDrawSurfIndex=0;
    listArgs.pad=0;
    listArgs.info=info;
    const unsigned int drawSurfCount=info->drawSurfCount;
    while(listArgs.firstDrawSurfIndex!=drawSurfCount)
        listArgs.firstDrawSurfIndex+=R_RenderDrawSurfListMaterial(&listArgs);
    context->source->objectPlacement=nullptr;
    Store_ResetDepthHackNearClip(context->source);
    R_ChangeDepthRange(context->state,context->source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
}

// Original Store MP 14072ED10, ZM 14072C8C0, SP 1405CFD60 (server R_DrawSurfsBsp 00A53B60).
void R_DrawSurfsBsp(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info){
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Store_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    R_UpdateMaterialTime(source,0.0f,0.0f);
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_ResetDepthHackNearClip(source);
    GfxCmdBufState *state=context->state;
    R_ChangeDepthRange(state,source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    if(state->samplerState[0xd]!=0x62u){
        state->samplerState[0xd]=0x62u;
        R_HW_ForceSamplerState(state->prim.device,0xdu,0x62u);
    }
    if(state->samplerState[0xf]!=0x72u){
        state->samplerState[0xf]=0x72u;
        R_HW_ForceSamplerState(state->prim.device,0xfu,0x72u);
    }
    ID3D11Buffer *worldIb=g_worldDraw->indexBuffer;
    if(state->prim.indexBuffer!=worldIb){
        state->prim.indexBuffer=worldIb;
        ID3D11DeviceContext *dev=state->prim.device;
        T6_COM_CALL(dev,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned int,unsigned int),worldIb,57u,0u);
    }
    unsigned int idx=0;
    const unsigned int drawSurfCount=info->drawSurfCount;
    while(idx!=drawSurfCount){
        StoreCmdBufContext localCtx=*context;
        idx+=R_RenderDrawSurfBspListMaterial(&localCtx,info,idx);
    }
    context->source->objectPlacement=nullptr;
    Store_ResetDepthHackNearClip(context->source);
    R_ChangeDepthRange(context->state,context->source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
}

// Original Store MP 14072F070, ZM 14072CC20, SP 1405CFF80 (server R_DrawSurfsStaticModel 00A53DB0 with R_RenderDrawSurfStaticModelListMaterial 00A53070 inlined).
void R_DrawSurfsStaticModel(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info){
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Store_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    R_UpdateMaterialTime(source,0.0f,0.0f);
    Store_ResetDepthHackNearClip(source);
    GfxCmdBufState *state=context->state;
    R_ChangeDepthRange(state,source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    source->objectPlacement=&s_manualObjectPlacement;
    if(state->samplerState[0xf]!=0x72u){
        state->samplerState[0xf]=0x72u;
        R_HW_ForceSamplerState(state->prim.device,0xfu,0x72u);
    }
    unsigned int idx=0;
    const unsigned int drawSurfCount=info->drawSurfCount;
    while(idx!=drawSurfCount){
        const unsigned int subListCount=info->drawSurfCount-idx;
        const unsigned long long drawSurf=info->drawSurfs[idx];
        StoreCmdBufContext localCtx=*context;
        const unsigned char techType=R_GetTechType(&localCtx,info,info->baseTechType,drawSurf);
        R_SetShadowableLight(context->source,static_cast<unsigned int>((drawSurf>>44)&0xffu));
        const Material *mat=store_sortedMaterials[(drawSurf>>32)&0xfffu];
        const MaterialTechnique *tech=mat->techniqueSet->techniques[techType];
        state->material=mat;
        state->technique=tech;
        unsigned int step=0;
        if(tech==nullptr){
            const unsigned long long key=drawSurf&0xffffffffc0000000ULL;
            while(step<subListCount){
                if((info->drawSurfs[idx+step]&0xffffffffc0000000ULL)!=key)
                    break;
                ++step;
            }
        } else {
            state->techType=techType;
            localCtx=*context;
            R_SetupPass(&localCtx,0);
            const MaterialPass *pass=state->pass;
            if(pass->stableArgCount!=0){
                localCtx=*context;
                R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
            }
            const auto *primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(GfxBackEndData_primDrawSurfsBuf(context->source->input.data)+(drawSurf&0xffffu)*2u);
            const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfu);
            if(surfType==4u){
                localCtx=*context;
                R_DrawStaticModelsSkinnedDrawSurf(primDrawSurfPos,&localCtx,info);
            } else {
                localCtx=*context;
                R_SetupPassPerObjectArgs(&localCtx);
                localCtx=*context;
                R_DrawStaticModelsLit(primDrawSurfPos,&localCtx,info);
            }
            step=1;
        }
        idx+=step;
    }
    context->source->objectPlacement=nullptr;
    Store_ResetDepthHackNearClip(context->source);
    R_ChangeDepthRange(context->state,context->source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
}

namespace {
struct StoreBlendStateNode {
    StoreBlendStateNode *left;
    StoreBlendStateNode *parent;
    StoreBlendStateNode *right;
    unsigned char color;
    unsigned char nil;
    unsigned char pad0[6];
    unsigned int key;
    unsigned int pad1;
    ID3D11BlendState *value;
};
static_assert(sizeof(StoreBlendStateNode)==0x30 && offsetof(StoreBlendStateNode,color)==0x18 && offsetof(StoreBlendStateNode,nil)==0x19 && offsetof(StoreBlendStateNode,key)==0x20 && offsetof(StoreBlendStateNode,value)==0x28,"Store StoreBlendStateNode");

struct StoreDepthStencilStateNode {
    StoreDepthStencilStateNode *left;
    StoreDepthStencilStateNode *parent;
    StoreDepthStencilStateNode *right;
    unsigned char color;
    unsigned char nil;
    unsigned char pad0[6];
    unsigned long long key;
    ID3D11DepthStencilState *value;
};
static_assert(sizeof(StoreDepthStencilStateNode)==0x30 && offsetof(StoreDepthStencilStateNode,color)==0x18 && offsetof(StoreDepthStencilStateNode,nil)==0x19 && offsetof(StoreDepthStencilStateNode,key)==0x20 && offsetof(StoreDepthStencilStateNode,value)==0x28,"Store StoreDepthStencilStateNode");

struct alignas(16) StoreTreeInsertPos {
    void *parent;
    unsigned int addLeft;
    unsigned int pad;
};
static_assert(sizeof(StoreTreeInsertPos)==0x10,"Store StoreTreeInsertPos");

void Store_EnsureTessSpace(int addVerts,int addIndices){
    if(tess.vertexCount+addVerts>0xfffe || tess.indexCount+addIndices>0x100000){
        RB_EndTessSurface();
        const Material *mat=gfxCmdBufState.material;
        const unsigned char tech=gfxCmdBufState.techType;
        tess.firstVertex=0;
        tess.lastVertex=0;
        gfxCmdBufState.prim.vertDeclType=0;
        gfxCmdBufState.technique=mat->techniqueSet->techniques[tech];
    }
}

void Store_EmitQuadIndices(unsigned short base){
    const int idx=tess.indexCount;
    tess.indices[idx+0]=static_cast<unsigned short>(base+3);
    tess.indices[idx+1]=base;
    tess.indices[idx+2]=static_cast<unsigned short>(base+2);
    tess.indices[idx+3]=static_cast<unsigned short>(base+2);
    tess.indices[idx+4]=base;
    tess.indices[idx+5]=static_cast<unsigned short>(base+1);
    tess.indexCount=idx+6;
}

void Store_EmitQuadIndices102(unsigned short base){
    const int idx=tess.indexCount;
    tess.indices[idx+0]=static_cast<unsigned short>(base+1);
    tess.indices[idx+1]=base;
    tess.indices[idx+2]=static_cast<unsigned short>(base+2);
    tess.indices[idx+3]=static_cast<unsigned short>(base+2);
    tess.indices[idx+4]=base;
    tess.indices[idx+5]=static_cast<unsigned short>(base+3);
    tess.indexCount=idx+6;
}

void Store_EmitFramedQuadInline(unsigned short o0,unsigned short o1,unsigned short o2,unsigned short o3){
    const unsigned short v=static_cast<unsigned short>(tess.vertexCount);
    const int idx=tess.indexCount;
    tess.indices[idx+0]=static_cast<unsigned short>(v+o0);
    tess.indices[idx+1]=static_cast<unsigned short>(v+o1);
    tess.indices[idx+2]=static_cast<unsigned short>(v+o2);
    tess.indices[idx+3]=static_cast<unsigned short>(v+o0);
    tess.indices[idx+4]=static_cast<unsigned short>(v+o2);
    tess.indices[idx+5]=static_cast<unsigned short>(v+o3);
    tess.indexCount=idx+6;
}
}

// Original Store MP 140766860, ZM 1407643A0, SP 14060C5C0 (server R_HW_SetDepthStencilState 00A91090 with R_HW_FindDepthStencilState 00A90FE0 inlined).
void R_HW_SetDepthStencilState(GfxCmdBufState *state,unsigned int stateBits1,unsigned char stencilRef,unsigned char stencilMask){
    ID3D11DeviceContext *device=state->prim.device;
    const unsigned long long key=static_cast<unsigned long long>(stateBits1)|(static_cast<unsigned long long>(stencilMask)<<32);
    auto *head=static_cast<StoreDepthStencilStateNode *>(s_depthStencilStates.head);
    StoreDepthStencilStateNode *cand=head;
    for(StoreDepthStencilStateNode *cur=head->parent;!cur->nil;){
        if(cur->key>=key){
            cand=cur;
            cur=cur->left;
        }else{
            cur=cur->right;
        }
    }
    ID3D11DepthStencilState *dss=nullptr;
    if(!cand->nil && key>=cand->key && cand!=head){
        dss=cand->value;
    }else{
        dss=R_HW_CreateDepthStencilState(stateBits1,stencilMask);
        auto *insHead=static_cast<StoreDepthStencilStateNode *>(s_depthStencilStates.head);
        StoreDepthStencilStateNode *match=insHead;
        StoreTreeInsertPos pos={insHead->parent,0,0};
        for(StoreDepthStencilStateNode *cur=insHead->parent;!cur->nil;){
            pos.parent=cur;
            if(cur->key>=key){
                match=cur;
                pos.addLeft=1;
                cur=cur->left;
            }else{
                pos.addLeft=0;
                cur=cur->right;
            }
        }
        StoreDepthStencilStateNode *target=match;
        if(match->nil || key<match->key){
            if(s_depthStencilStates.size==0x555555555555555ull){
                HttpThrowTreeSize();
            }
            auto *node=static_cast<StoreDepthStencilStateNode *>(::operator new(sizeof(StoreDepthStencilStateNode)));
            node->key=key;
            node->value=nullptr;
            node->left=insHead;
            node->parent=insHead;
            node->right=insHead;
            node->color=0;
            node->nil=0;
            target=static_cast<StoreDepthStencilStateNode *>(XCurlInsertNode(&s_depthStencilStates,&pos,node));
        }
        target->value=dss;
    }
    // Note: original compares state->depthStencilState with dss and calls OMSetDepthStencilState without updating state->depthStencilState (B0037).
    if(state->depthStencilState!=dss){
        T6_COM_CALL(device,36,void(WINAPI *)(ID3D11DeviceContext *,ID3D11DepthStencilState *,unsigned int),dss,static_cast<unsigned int>(stencilRef));
    }
}

// Original Store MP 14072B540, ZM 1407290F0, SP 1405CC610 (server RB_DrawFullSceneTri 00A50220).
void RB_DrawFullSceneTri(const Material *material){
    RB_SetTessTechnique(material,2);
    Store_EnsureTessSpace(3,3);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    const int idx=tess.indexCount;
    tess.indices[idx+0]=base;
    tess.indices[idx+1]=static_cast<unsigned short>(base+1);
    tess.indices[idx+2]=static_cast<unsigned short>(base+2);

    GfxVertex *v0=&tess.verts[tess.vertexCount];
    v0->xyzw[0]=0.0f;
    v0->xyzw[1]=0.0f;
    v0->xyzw[2]=0.0f;
    v0->xyzw[3]=1.0f;
    v0->normal=0x3ffe7f7fu;
    v0->color=0xffffffffu;
    v0->texCoord[0]=0.0f;
    v0->texCoord[1]=0.0f;

    GfxVertex *v1=&tess.verts[tess.vertexCount+1];
    const float w2=static_cast<float>(store_renderTargets[8].width)+static_cast<float>(store_renderTargets[8].width);
    v1->xyzw[0]=w2;
    v1->xyzw[1]=0.0f;
    v1->xyzw[2]=0.0f;
    v1->xyzw[3]=1.0f;
    v1->normal=0x3ffe7f7fu;
    v1->color=0xffffffffu;
    v1->texCoord[0]=2.0f;
    v1->texCoord[1]=0.0f;

    GfxVertex *v2=&tess.verts[tess.vertexCount+2];
    const float h2=static_cast<float>(store_renderTargets[8].height)+static_cast<float>(store_renderTargets[8].height);
    v2->xyzw[0]=0.0f;
    v2->xyzw[1]=h2;
    v2->xyzw[2]=0.0f;
    v2->xyzw[3]=1.0f;
    v2->normal=0x3ffe7f7fu;
    v2->color=0xffffffffu;
    v2->texCoord[0]=0.0f;
    v2->texCoord[1]=2.0f;

    tess.indexCount+=3;
    tess.vertexCount+=3;
}

// Original Store MP 14072B6D0, ZM 140729280, SP 1405CC7A0 (server RB_DrawSW4Quads 00A50470).
void RB_DrawSW4Quads(const Material *material,int quadCount){
    RB_SetTessTechnique(material,2);
    Store_EnsureTessSpace(quadCount*4,quadCount*6);
    for(int i=0;i<quadCount;++i){
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        const float fi=static_cast<float>(i);
        Store_EmitQuadIndices(base);
        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=fi; v0->xyzw[1]=0.0f; v0->xyzw[2]=0.0f; v0->xyzw[3]=1.0f;
        v0->normal=0x3ffe7f7fu; v0->color=0xffffffffu; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=fi; v1->xyzw[1]=0.0f; v1->xyzw[2]=0.0f; v1->xyzw[3]=1.0f;
        v1->normal=0x3ffe7f7fu; v1->color=0xffffffffu; v1->texCoord[0]=1.0f; v1->texCoord[1]=0.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=fi; v2->xyzw[1]=0.0f; v2->xyzw[2]=0.0f; v2->xyzw[3]=1.0f;
        v2->normal=0x3ffe7f7fu; v2->color=0xffffffffu; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=fi; v3->xyzw[1]=0.0f; v3->xyzw[2]=0.0f; v3->xyzw[3]=1.0f;
        v3->normal=0x3ffe7f7fu; v3->color=0xffffffffu; v3->texCoord[0]=0.0f; v3->texCoord[1]=1.0f;

        tess.vertexCount=vBase+4;
    }
    RB_EndTessSurface();
}

// Original Store MP 14072BFE0, ZM 140729B90, SP 1405CD0B0 (server RB_DrawStretchPicRotate 00A50D60).
void RB_DrawStretchPicRotate(const Material *material,float x,float y,float w0,float width,float height,float s0,float t0,float s1,float t1,float sinAngle,float cosAngle,unsigned int color){
    RB_SetTessTechnique(material,2);
    Store_EnsureTessSpace(4,6);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    const float x1=x+width*cosAngle;
    const float y1=y+width*sinAngle;
    const float stepYx=-(height*sinAngle);
    const float stepYy=height*cosAngle;
    Store_EmitQuadIndices(base);
    tess.vertexCount+=4;

    GfxVertex *v=&tess.verts[base];
    v[0].xyzw[0]=x; v[0].xyzw[1]=y; v[0].xyzw[2]=0.0f; v[0].xyzw[3]=w0;
    v[0].normal=0x3ffe7f7fu; v[0].color=color; v[0].texCoord[0]=s0; v[0].texCoord[1]=t0;

    v[1].xyzw[0]=x1; v[1].xyzw[1]=y1; v[1].xyzw[2]=0.0f; v[1].xyzw[3]=w0;
    v[1].normal=0x3ffe7f7fu; v[1].color=color; v[1].texCoord[0]=s1; v[1].texCoord[1]=t0;

    v[2].xyzw[0]=x1+stepYx; v[2].xyzw[1]=y1+stepYy; v[2].xyzw[2]=0.0f; v[2].xyzw[3]=w0;
    v[2].normal=0x3ffe7f7fu; v[2].color=color; v[2].texCoord[0]=s1; v[2].texCoord[1]=t1;

    v[3].xyzw[0]=x+stepYx; v[3].xyzw[1]=y+stepYy; v[3].xyzw[2]=0.0f; v[3].xyzw[3]=w0;
    v[3].normal=0x3ffe7f7fu; v[3].color=color; v[3].texCoord[0]=s0; v[3].texCoord[1]=t1;
}

// Original Store MP 14072C4F0, ZM 14072A0A0, SP 1405CD5B0 (server RB_SplitScreenFilter 00A51340).
void RB_SplitScreenFilter(const Material *material,const GfxViewInfo *viewInfo){
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    R_Set2D(&gfxCmdBufSourceState);
    const float invW=1.0f/static_cast<float>(gfxCmdBufSourceState.renderTargetWidth);
    const float invH=1.0f/static_cast<float>(gfxCmdBufSourceState.renderTargetHeight);
    const float s0=static_cast<float>(viewInfo->displayViewport.x)*invW;
    const float t0=static_cast<float>(viewInfo->displayViewport.y)*invH;
    const float w=static_cast<float>(viewInfo->displayViewport.width);
    const float h=static_cast<float>(viewInfo->displayViewport.height);
    const float ds=invW*w;
    const float dt=invH*h;
    const float s1=s0+ds;
    const float t1=t0+dt;
    const float invDs=1.0f/ds;
    const float invDt=1.0f/dt;
    float *c=gfxCmdBufSourceState.input.consts[85];
    if(c[0]!=s0 || c[1]!=t0 || c[2]!=invDs || c[3]!=invDt){
        ++gfxCmdBufSourceState.constVersions[85];
        c[0]=s0;
        c[1]=t0;
        c[2]=invDs;
        c[3]=invDt;
    }
    RB_DrawStretchPic(material,0.0f,0.0f,w,h,s0,t0,s1,t1,0xffffffffu);
    RB_EndTessSurface();
}

// Original Store MP 14072C470, ZM 14072A020, SP 1405CD540 (server RB_Filter 00A5BF80).
void RB_Filter(const Material *material,const GfxViewInfo *viewInfo){
    if((viewInfo->sceneComposition.renderingMode&7u)!=0 || viewInfo->isRenderingFullScreen!=0){
        float *c=gfxCmdBufSourceState.input.consts[85];
        if(c[0]!=0.0f || c[1]!=0.0f || c[2]!=1.0f || c[3]!=1.0f){
            ++gfxCmdBufSourceState.constVersions[85];
            c[0]=0.0f;
            c[1]=0.0f;
            c[2]=1.0f;
            c[3]=1.0f;
        }
        RB_FullScreenColoredFilter(material,0xffffffffu);
    }else{
        RB_SplitScreenFilter(material,viewInfo);
    }
}

// Original Store MP 14072C760, ZM 14072A310, SP 1405CD820 (server R_ResolveFloatZ 00A516D0).
void R_ResolveFloatZ(const StoreCmdBufContext *context){
    GfxCmdBufSourceState *source=context->source;
    const StoreCmdBufContext localCtx=*context;
    source->viewportBehavior=1;
    source->renderTargetWidth=store_renderTargets[8].width;
    source->renderTargetHeight=store_renderTargets[8].height;
    R_SetRenderTarget(&localCtx,8);
    source->sceneViewport.x=0;
    source->sceneViewport.y=0;
    source->sceneViewport.width=source->renderTargetWidth;
    source->sceneViewport.height=source->renderTargetHeight;
    source->viewMode=VIEW_MODE_NONE;
    source->viewportIsDirty=true;
    R_Set2D(source);
    source->input.codeImages[18]=reinterpret_cast<GfxImage *>(store_extraImageB);
    source->input.codeImageSamplerStates[18]=0x61;
    const unsigned int msType=DX(multiSampleType);
    if(msType==1){
        RB_DrawFullSceneTri(store_resolveFloatZ1);
    }else if(msType==2){
        RB_DrawFullSceneTri(store_resolveFloatZ2);
    }else if(msType==4){
        RB_DrawFullSceneTri(store_resolveFloatZ4);
    }else if(msType==8){
        RB_DrawFullSceneTri(store_resolveFloatZ8);
    }else if(msType==16){
        RB_DrawFullSceneTri(store_resolveFloatZ16);
    }
    RB_EndTessSurface();
    if(store_shaderImageSlotCount>0){
        GfxCmdBufState *state=context->state;
        for(unsigned int i=0;i<store_shaderImageSlotCount;++i){
            void *nullView=nullptr;
            state->samplerTexture[i]=nullptr;
            T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,void *const *),i,1,&nullView);
        }
    }
    source->input.codeImages[18]=store_renderTargets[8].image;
}

// Original Store MP 14072C9D0, ZM 14072A580, SP 1405CDA90 (server RB_StretchPicRotateXYCmd 00A519D0).
void RB_StretchPicRotateXYCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchPicRotateXY *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    Store_EnsureTessSpace(4,6);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    Store_EmitQuadIndices(base);
    tess.vertexCount+=4;

    const float angle=cmd->rotation*0.017453292f;
    const float w=cmd->w;
    const float h=cmd->h;
    const float centerX=cmd->x+w*0.5f;
    const float centerY=cmd->y+h*0.5f;
    float sinA=0.0f,cosA=0.0f;
    __asm__ volatile(
        "movss %2, %%xmm0\n\t"
        "callq *%3\n\t"
        "movss %%xmm0, %0\n\t"
        "shufps $1, %%xmm0, %%xmm0\n\t"
        "movss %%xmm0, %1"
        : "=m"(sinA), "=m"(cosA)
        : "m"(angle), "r"(&__libm_sse2_sincosf_)
        : "rax", "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory"
    );
    const float s0=cmd->s0;
    const float t0=cmd->t0;
    const float s1=cmd->s1;
    const float t1=cmd->t1;
    const float w0=cmd->w0;
    const unsigned int color=cmd->color;

    const float halfWSin=(w*sinA)*0.5f;
    const float halfWCos=(w*cosA)*0.5f;
    const float halfHNegSin=(h*sinA)*-0.5f;
    const float halfHCos=(h*cosA)*0.5f;

    const float leftX=centerX-halfWCos;
    const float leftY=centerY-halfWSin;
    const float rightX=centerX+halfWCos;
    const float rightY=centerY+halfWSin;

    GfxVertex *v=&tess.verts[base];
    v[0].xyzw[0]=leftX-halfHNegSin;
    v[0].xyzw[1]=leftY-halfHCos;
    v[0].xyzw[2]=0.0f;
    v[0].xyzw[3]=w0;
    v[0].normal=0x3ffe7f7fu;
    v[0].color=color;
    v[0].texCoord[0]=s0;
    v[0].texCoord[1]=t0;

    v[1].xyzw[0]=rightX-halfHNegSin;
    v[1].xyzw[1]=rightY-halfHCos;
    v[1].xyzw[2]=0.0f;
    v[1].xyzw[3]=w0;
    v[1].normal=0x3ffe7f7fu;
    v[1].color=color;
    v[1].texCoord[0]=s1;
    v[1].texCoord[1]=t0;

    v[2].xyzw[0]=rightX+halfHNegSin;
    v[2].xyzw[1]=rightY+halfHCos;
    v[2].xyzw[2]=0.0f;
    v[2].xyzw[3]=w0;
    v[2].normal=0x3ffe7f7fu;
    v[2].color=color;
    v[2].texCoord[0]=s1;
    v[2].texCoord[1]=t1;

    v[3].xyzw[0]=leftX+halfHNegSin;
    v[3].xyzw[1]=leftY+halfHCos;
    v[3].xyzw[2]=0.0f;
    v[3].xyzw[3]=w0;
    v[3].normal=0x3ffe7f7fu;
    v[3].color=color;
    v[3].texCoord[0]=s0;
    v[3].texCoord[1]=t1;

    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// Original Store MP 14072CD30, ZM 14072A8E0, SP 1405CDDF0 (server RB_StretchPicRotateSTCmd 00A51D30).
void RB_StretchPicRotateSTCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchPicRotateST *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    Store_EnsureTessSpace(4,6);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    Store_EmitQuadIndices(base);
    tess.vertexCount+=4;

    const float angle=cmd->rotation*0.017453292f;
    float sinA=0.0f,cosA=0.0f;
    __asm__ volatile(
        "movss %2, %%xmm0\n\t"
        "callq *%3\n\t"
        "movss %%xmm0, %0\n\t"
        "shufps $1, %%xmm0, %%xmm0\n\t"
        "movss %%xmm0, %1"
        : "=m"(sinA), "=m"(cosA)
        : "m"(angle), "r"(&__libm_sse2_sincosf_)
        : "rax", "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory"
    );
    const float rSin=sinA*cmd->radiusST;
    const float rCos=cosA*cmd->radiusST;
    const float centerS=cmd->centerS;
    const float centerT=cmd->centerT;
    const float scaleS=cmd->scaleFinalS;
    const float scaleT=cmd->scaleFinalT;

    const float stepXS=rCos*scaleS;
    const float stepXT=scaleT*rSin;
    const float stepYS=scaleS*rSin;
    const float stepYT=rCos*scaleT;

    const float sLeft=centerS-stepXS;
    const float sRight=centerS+stepXS;
    const float tLeft=centerT-stepXT;
    const float tRight=centerT+stepXT;

    const unsigned int color=cmd->color;
    GfxVertex *v=&tess.verts[base];

    v[0].xyzw[0]=cmd->x;
    v[0].xyzw[1]=cmd->y;
    v[0].xyzw[2]=0.0f;
    v[0].xyzw[3]=1.0f;
    v[0].normal=0x3ffe7f7fu;
    v[0].color=color;
    v[0].texCoord[0]=sLeft+stepYS;
    v[0].texCoord[1]=tLeft-stepYT;

    v[1].xyzw[0]=cmd->x+cmd->w;
    v[1].xyzw[1]=cmd->y;
    v[1].xyzw[2]=0.0f;
    v[1].xyzw[3]=1.0f;
    v[1].normal=0x3ffe7f7fu;
    v[1].color=color;
    v[1].texCoord[0]=sRight+stepYS;
    v[1].texCoord[1]=tRight-stepYT;

    v[2].xyzw[0]=cmd->x+cmd->w;
    v[2].xyzw[1]=cmd->h+cmd->y;
    v[2].xyzw[2]=0.0f;
    v[2].xyzw[3]=1.0f;
    v[2].normal=0x3ffe7f7fu;
    v[2].color=color;
    v[2].texCoord[0]=sRight-stepYS;
    v[2].texCoord[1]=tRight+stepYT;

    v[3].xyzw[0]=cmd->x;
    v[3].xyzw[1]=cmd->h+cmd->y;
    v[3].xyzw[2]=0.0f;
    v[3].xyzw[3]=1.0f;
    v[3].normal=0x3ffe7f7fu;
    v[3].color=color;
    v[3].texCoord[0]=sLeft-stepYS;
    v[3].texCoord[1]=tLeft+stepYT;

    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// Original Store MP 14072D080, ZM 14072AC30, SP 1405CE140 (server RB_DrawQuadPicCmd 00A52050).
void RB_DrawQuadPicCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawQuadPic *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    Store_EnsureTessSpace(4,6);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    Store_EmitQuadIndices(base);
    tess.vertexCount+=4;

    const float w=cmd->w;
    static const float s_quadST[4][2]={{0.0f,0.0f},{1.0f,0.0f},{1.0f,1.0f},{0.0f,1.0f}};
    GfxVertex *v=&tess.verts[base];
    for(int i=0;i<4;++i){
        v[i].xyzw[0]=cmd->verts[i][0];
        v[i].xyzw[1]=cmd->verts[i][1];
        v[i].xyzw[2]=0.0f;
        v[i].xyzw[3]=w;
        v[i].normal=0x3ffe7f7fu;
        v[i].color=cmd->color;
        v[i].texCoord[0]=s_quadST[i][0];
        v[i].texCoord[1]=s_quadST[i][1];
    }

    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// Original Store MP 14072D2B0, ZM 14072AE60, SP 1405CE370 (server RB_DrawQuadList2DCmd 00A52260).
void RB_DrawQuadList2DCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawQuadList2D *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    const int quadCount=cmd->quadCount;
    Store_EnsureTessSpace(quadCount*4,quadCount*6);
    unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.vertexCount+=quadCount*4;
    const auto *src=reinterpret_cast<const GfxQuadVertex *>(cmd+1);
    for(int q=0;q<quadCount;++q){
        Store_EmitQuadIndices(base);
        GfxVertex *v=&tess.verts[base];
        for(int i=0;i<4;++i){
            v[i].xyzw[0]=src[i].xy[0];
            v[i].xyzw[1]=src[i].xy[1];
            v[i].xyzw[2]=0.0f;
            v[i].xyzw[3]=1.0f;
            v[i].normal=0x3ffe7f7fu;
            v[i].color=src[i].color;
            v[i].texCoord[0]=src[i].st[0];
            v[i].texCoord[1]=src[i].st[1];
        }
        src+=4;
        base=static_cast<unsigned short>(base+4);
    }
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// Original Store MP 14072D570, ZM 14072B120, SP 1405CE630 (server RB_SetUIStencilState 00A524D0 with R_HW_SetBlendState 00A90F40 inlined).
void RB_SetUIStencilState(bool stencilWrite,unsigned char stencilIndex,unsigned int *origStateBits){
    const Material *mat=gfxCmdBufState.material;
    const unsigned char stateMapIdx=mat->stateBitsEntry[gfxCmdBufState.techType];
    const GfxStateBits *sb=&mat->stateBitsTable[stateMapIdx];
    unsigned int bits0=sb->loadBits[0];
    unsigned int bits1=sb->loadBits[1];
    origStateBits[0]=bits0;
    origStateBits[1]=bits1;
    if(stencilWrite){
        bits1=(bits1&0x3fu)|0xe92e92c0u;
        bits0&=0xe7ffffffu;
        origStateBits[1]=bits1;
        origStateBits[0]=bits0;

        ID3D11DeviceContext *device=gfxCmdBufState.prim.device;
        auto *head=static_cast<StoreBlendStateNode *>(s_blendStates.head);
        StoreBlendStateNode *cand=head;
        for(StoreBlendStateNode *cur=head->parent;!cur->nil;){
            if(cur->key>=bits0){
                cand=cur;
                cur=cur->left;
            }else{
                cur=cur->right;
            }
        }
        ID3D11BlendState *bs=nullptr;
        if(!cand->nil && bits0>=cand->key && cand!=head){
            bs=cand->value;
        }else{
            bs=R_HW_CreateBlendState(bits0);
            auto *insHead=static_cast<StoreBlendStateNode *>(s_blendStates.head);
            StoreBlendStateNode *match=insHead;
            StoreTreeInsertPos pos={insHead->parent,0,0};
            for(StoreBlendStateNode *cur=insHead->parent;!cur->nil;){
                pos.parent=cur;
                if(cur->key>=bits0){
                    match=cur;
                    pos.addLeft=1;
                    cur=cur->left;
                }else{
                    pos.addLeft=0;
                    cur=cur->right;
                }
            }
            StoreBlendStateNode *target=match;
            if(match->nil || bits0<match->key){
                if(s_blendStates.size==0x555555555555555ull){
                    HttpThrowTreeSize();
                }
                auto *node=static_cast<StoreBlendStateNode *>(::operator new(sizeof(StoreBlendStateNode)));
                node->key=bits0;
                node->value=nullptr;
                node->left=insHead;
                node->parent=insHead;
                node->right=insHead;
                node->color=0;
                node->nil=0;
                target=static_cast<StoreBlendStateNode *>(XCurlInsertNode(&s_blendStates,&pos,node));
            }
            target->value=bs;
        }
        // Note: original compares gfxCmdBufState.blendState with bs and calls OMSetBlendState without updating gfxCmdBufState.blendState (B0037).
        if(gfxCmdBufState.blendState!=bs){
            T6_COM_CALL(device,35,void(WINAPI *)(ID3D11DeviceContext *,ID3D11BlendState *,const float *,unsigned int),bs,nullptr,0xffffffffu);
        }
        R_HW_SetDepthStencilState(&gfxCmdBufState,origStateBits[1],stencilIndex,0xff);
    }else if(stencilIndex!=0){
        bits1=(bits1&0x3fu)|0x600600c0u;
        origStateBits[1]=bits1;
        R_HW_SetDepthStencilState(&gfxCmdBufState,bits1,stencilIndex,0);
    }
}

// Original Store MP 14072D770, ZM 14072B320, SP 1405CE830 (server RB_DrawUIQuadsInternal 00A52570).
void RB_DrawUIQuadsInternal(bool stencilWrite,unsigned char stencilIndex,bool isUI3D,int quadCount,const float (*xyz)[3],const float (*st)[2],const unsigned int *color){
    unsigned int origStateBits[2]={0,0};
    if(!isUI3D){
        RB_SetUIStencilState(stencilWrite,stencilIndex,origStateBits);
    }
    int remaining=quadCount;
    while(remaining!=0){
        const int batch=(remaining<=0x3fff)?remaining:0x3fff;
        remaining-=batch;
        Store_EnsureTessSpace(batch*4,batch*6);
        unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        for(int q=0;q<batch;++q){
            Store_EmitQuadIndices(base);
            GfxVertex *v=&tess.verts[base];
            const unsigned int col=*color;
            v[0].xyzw[0]=xyz[0][0]; v[0].xyzw[1]=xyz[0][1]; v[0].xyzw[2]=xyz[0][2]; v[0].xyzw[3]=1.0f;
            v[0].normal=0x3ffe7f7fu; v[0].color=col; v[0].texCoord[0]=st[0][0]; v[0].texCoord[1]=st[0][1];

            v[1].xyzw[0]=xyz[1][0]; v[1].xyzw[1]=xyz[1][1]; v[1].xyzw[2]=xyz[1][2]; v[1].xyzw[3]=1.0f;
            v[1].normal=0x3ffe7f7fu; v[1].color=col; v[1].texCoord[0]=st[1][0]; v[1].texCoord[1]=st[1][1];

            v[2].xyzw[0]=xyz[3][0]; v[2].xyzw[1]=xyz[3][1]; v[2].xyzw[2]=xyz[3][2]; v[2].xyzw[3]=1.0f;
            v[2].normal=0x3ffe7f7fu; v[2].color=col; v[2].texCoord[0]=st[3][0]; v[2].texCoord[1]=st[3][1];

            v[3].xyzw[0]=xyz[2][0]; v[3].xyzw[1]=xyz[2][1]; v[3].xyzw[2]=xyz[2][2]; v[3].xyzw[3]=1.0f;
            v[3].normal=0x3ffe7f7fu; v[3].color=col; v[3].texCoord[0]=st[2][0]; v[3].texCoord[1]=st[2][1];

            base=static_cast<unsigned short>(base+4);
            xyz+=4;
            st+=4;
            ++color;
        }
        tess.vertexCount=base;
    }
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    if(!isUI3D && (stencilWrite || stencilIndex!=0)){
        gfxCmdBufState.blendState=nullptr;
        gfxCmdBufState.depthStencilState=nullptr;
        gfxCmdBufState.rasterizerState=nullptr;
    }
}

// Original Store MP 14072DB00, ZM 14072B6B0, SP 1405CEBC0 (server RB_DrawEmblemLayer 00A52860).
void RB_DrawEmblemLayer(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawEmblemLayer *>(execState->cmd);
    execState->cmd=static_cast<const unsigned char *>(execState->cmd)+cmd->header.byteCount;
    bool isUI3D=false;
    if((cmd->header.ui3d&0x80u)!=0 && (cmd->header.ui3d&0x7fu)<6u){
        isUI3D=true;
        if((cmd->bits&1u)!=0){
            return;
        }
    }
    RB_SetTessTechnique(cmd->material,2);
    gfxCmdBufSourceState.input.codeImages[28]=cmd->image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[28]=0x62;
    const float outline=cmd->outlineSize;
    const float smooth=cmd->smoothSize;
    float *c=gfxCmdBufSourceState.input.consts[204];
    if(c[0]!=0.0f || c[1]!=smooth || c[2]!=outline || c[3]!=0.0f){
        ++gfxCmdBufSourceState.constVersions[204];
        c[1]=smooth;
        c[2]=outline;
        c[0]=0.0f;
        c[3]=0.0f;
    }
    const StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetupPass(&localCtx,0);
    RB_DrawUIQuadsInternal((cmd->bits&1u)!=0,cmd->stencilValue,isUI3D,1,cmd->quad.xyz,cmd->quad.st,&cmd->quad.color);
}

// Original Store MP 14072DC20, ZM 14072B7D0, SP 1405CECE0 (server RB_StretchCompositeCmd 00A52980).
void RB_StretchCompositeCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchComposite *>(execState->cmd);
    execState->cmd=static_cast<const unsigned char *>(execState->cmd)+cmd->header.byteCount;
    bool isUI3D=false;
    if((cmd->header.ui3d&0x80u)!=0 && (cmd->header.ui3d&0x7fu)<6u){
        isUI3D=true;
        if((cmd->bits&1u)!=0){
            return;
        }
    }
    gfxCmdBufSourceState.input.codeImages[39]=cmd->image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[39]=0x72;
    RB_SetTessTechnique(store_compositeResult,2);
    const StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetupPass(&localCtx,0);
    RB_DrawUIQuadsInternal((cmd->bits&1u)!=0,cmd->stencilValue,isUI3D,1,cmd->quad.xyz,cmd->quad.st,&cmd->quad.color);
}

// Original Store MP 14072DE00, ZM 14072B9B0, SP 1405CEEC0 (server RB_DrawFramedCmd 00A52BF0).
void RB_DrawFramedCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawFramed2D *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    Store_EnsureTessSpace(16,54);

    const float x0=cmd->x;
    const int sides=cmd->sides;
    unsigned short vIdx=static_cast<unsigned short>(tess.vertexCount);
    const float x3=x0+cmd->w;
    const float x1=(sides&1)?(x0+cmd->thicknessW):x0;
    const float x2=(sides&2)?(x3-cmd->thicknessW):x3;

    const float y0=cmd->y;
    const float y3=y0+cmd->h;
    const float y1=(sides&4)?(y0+cmd->thicknessH):y0;
    const float y2=(sides&8)?(y3-cmd->thicknessH):y3;

    const float t1=cmd->thicknessTex;
    const float t2=1.0f-t1;
    const float ys[4]={y0,y1,y2,y3};
    const float ts[4]={0.0f,t1,t2,1.0f};
    const float xs[4]={x0,x1,x2,x3};
    const float ss[4]={0.0f,t1,t2,1.0f};

    for(int row=0;row<4;++row){
        for(int col=0;col<4;++col){
            GfxVertex *v=&tess.verts[vIdx+col];
            v->xyzw[0]=xs[col];
            v->xyzw[1]=ys[row];
            v->xyzw[2]=0.0f;
            v->xyzw[3]=1.0f;
            v->normal=0x3ffe7f7fu;
            v->color=cmd->color;
            v->texCoord[0]=ss[col];
            v->texCoord[1]=ts[row];
        }
        vIdx=static_cast<unsigned short>(vIdx+4);
    }

    if((sides&4)!=0){
        if((sides&1)!=0){
            TessQuad(0,1,5,4);
        }
        Store_EmitFramedQuadInline(1,2,6,5);
        if((sides&2)!=0){
            TessQuad(2,3,7,6);
        }
    }
    if((sides&1)!=0){
        Store_EmitFramedQuadInline(4,5,9,8);
    }
    Store_EmitFramedQuadInline(5,6,10,9);
    if((sides&2)!=0){
        Store_EmitFramedQuadInline(6,7,11,10);
    }
    if((sides&8)!=0){
        if((sides&1)!=0){
            TessQuad(8,9,13,12);
        }
        Store_EmitFramedQuadInline(9,10,14,13);
        if((sides&2)!=0){
            TessQuad(10,11,15,14);
        }
    }

    tess.vertexCount=vIdx;
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// Original Store MP 14072F820, ZM 14072D3D0, SP 1405D0600 (server RB_DrawPoints2D 00A54230).
void RB_DrawPoints2D(const GfxCmdDrawPoints *cmd){
    RB_SetTessTechnique(store_whiteMaterial,2);
    const float halfSize=static_cast<float>(cmd->size)*0.5f;
    for(int i=0;i<cmd->pointCount;++i){
        Store_EnsureTessSpace(4,6);
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        Store_EmitQuadIndices(base);

        const GfxPointVertex &pt=cmd->verts[i];
        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=pt.xyz[0]-halfSize; v0->xyzw[1]=pt.xyz[1]-halfSize; v0->xyzw[2]=pt.xyz[2]; v0->xyzw[3]=1.0f;
        v0->normal=0x3ffe7f7fu; v0->color=pt.color; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=pt.xyz[0]+halfSize; v1->xyzw[1]=pt.xyz[1]-halfSize; v1->xyzw[2]=pt.xyz[2]; v1->xyzw[3]=1.0f;
        v1->normal=0x3ffe7f7fu; v1->color=pt.color; v1->texCoord[0]=1.0f; v1->texCoord[1]=0.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=pt.xyz[0]+halfSize; v2->xyzw[1]=pt.xyz[1]+halfSize; v2->xyzw[2]=pt.xyz[2]; v2->xyzw[3]=1.0f;
        v2->normal=0x3ffe7f7fu; v2->color=pt.color; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=pt.xyz[0]-halfSize; v3->xyzw[1]=pt.xyz[1]+halfSize; v3->xyzw[2]=pt.xyz[2]; v3->xyzw[3]=1.0f;
        v3->normal=0x3ffe7f7fu; v3->color=pt.color; v3->texCoord[0]=0.0f; v3->texCoord[1]=1.0f;

        tess.vertexCount=vBase+4;
    }
}

// Original Store MP 14072FAF0, ZM 14072D6A0, SP 1405D08D0 (server RB_DrawPoints3D 00A544E0).
void RB_DrawPoints3D(const GfxCmdDrawPoints *cmd){
    RB_SetTessTechnique(store_pointMaterial,2);
    RB_SetIdentity();
    const float size=static_cast<float>(cmd->size);
    const float scaleX=size/static_cast<float>(gfxCmdBufSourceState.renderTargetWidth);
    const float scaleY=size/static_cast<float>(gfxCmdBufSourceState.renderTargetHeight);
    const GfxViewParms *vp=gfxCmdBufSourceState.viewParms3D;
    for(int i=0;i<cmd->pointCount;++i){
        const GfxPointVertex &pt=cmd->verts[i];
        const float px=pt.xyz[0];
        const float py=pt.xyz[1];
        const float pz=pt.xyz[2];

        const float cx=py*vp->viewProjectionMatrix.m[1][0]+px*vp->viewProjectionMatrix.m[0][0]+(pz*vp->viewProjectionMatrix.m[2][0]+vp->viewProjectionMatrix.m[3][0]);
        const float cy=px*vp->viewProjectionMatrix.m[0][1]+py*vp->viewProjectionMatrix.m[1][1]+(pz*vp->viewProjectionMatrix.m[2][1]+vp->viewProjectionMatrix.m[3][1]);
        const float cw=px*vp->viewProjectionMatrix.m[0][3]+py*vp->viewProjectionMatrix.m[1][3]+(pz*vp->viewProjectionMatrix.m[2][3]+vp->viewProjectionMatrix.m[3][3]);
        const float cz=(pz*vp->viewProjectionMatrix.m[2][2]+vp->viewProjectionMatrix.m[3][2])+px*vp->viewProjectionMatrix.m[0][2]+(py*vp->viewProjectionMatrix.m[1][2]+cw*0.001f);

        const float dx=scaleX*cw;
        const float dy=scaleY*cw;

        Store_EnsureTessSpace(4,6);
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        const float x0=cx-dx;
        const float x1=cx+dx;
        const float y0=cy-dy;
        const float y1=cy+dy;
        Store_EmitQuadIndices(base);

        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=x0; v0->xyzw[1]=y0; v0->xyzw[2]=cz; v0->xyzw[3]=cw;
        v0->normal=0x3ffe7f7fu; v0->color=pt.color; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=x0; v1->xyzw[1]=y1; v1->xyzw[2]=cz; v1->xyzw[3]=cw;
        v1->normal=0x3ffe7f7fu; v1->color=pt.color; v1->texCoord[0]=0.0f; v1->texCoord[1]=1.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=x1; v2->xyzw[1]=y1; v2->xyzw[2]=cz; v2->xyzw[3]=cw;
        v2->normal=0x3ffe7f7fu; v2->color=pt.color; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=x1; v3->xyzw[1]=y0; v3->xyzw[2]=cz; v3->xyzw[3]=cw;
        v3->normal=0x3ffe7f7fu; v3->color=pt.color; v3->texCoord[0]=1.0f; v3->texCoord[1]=0.0f;

        tess.vertexCount=vBase+4;
    }
    RB_EndTessSurface();
}

// Original Store MP 14072FF30, ZM 14072DAE0, SP 1405D0D10 (server RB_DrawPointsCmd 00A54890).
void RB_DrawPointsCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawPoints *>(execState->cmd);
    if(cmd->dimensions==2){
        RB_DrawPoints2D(cmd);
    }else{
        RB_DrawPoints3D(cmd);
    }
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// Original Store MP 14072FF70, ZM 14072DB20, SP 1405D0D50 (server RB_DrawLines2D 00A54900).
void RB_DrawLines2D(int count,int width,const GfxPointVertex *verts){
    (void)width;
    RB_SetTessTechnique(store_whiteMaterial,2);
    for(int i=0;i<count;++i){
        const GfxPointVertex &p0=verts[i*2+0];
        const GfxPointVertex &p1=verts[i*2+1];
        const float dy=p1.xyz[1]-p0.xyz[1];
        const float nx=p0.xyz[0]-p1.xyz[0];
        float len=sqrtf(nx*nx+dy*dy);
        if(!(len>-0.0f)){
            len=1.0f;
        }
        const float invLen=1.0f/len;
        const float offY=(invLen*nx)*0.5f;
        const float offX=(invLen*dy)*0.5f;

        Store_EnsureTessSpace(4,6);
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        Store_EmitQuadIndices102(base);

        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=p0.xyz[0]-offX; v0->xyzw[1]=p0.xyz[1]-offY; v0->xyzw[2]=p0.xyz[2]; v0->xyzw[3]=1.0f;
        v0->normal=0x3ffe7f7fu; v0->color=p0.color; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=p1.xyz[0]-offX; v1->xyzw[1]=p1.xyz[1]-offY; v1->xyzw[2]=p1.xyz[2]; v1->xyzw[3]=1.0f;
        v1->normal=0x3ffe7f7fu; v1->color=p1.color; v1->texCoord[0]=0.0f; v1->texCoord[1]=1.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=offX+p1.xyz[0]; v2->xyzw[1]=offY+p1.xyz[1]; v2->xyzw[2]=p1.xyz[2]; v2->xyzw[3]=1.0f;
        v2->normal=0x3ffe7f7fu; v2->color=p1.color; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=offX+p0.xyz[0]; v3->xyzw[1]=offY+p0.xyz[1]; v3->xyzw[2]=p0.xyz[2]; v3->xyzw[3]=1.0f;
        v3->normal=0x3ffe7f7fu; v3->color=p0.color; v3->texCoord[0]=1.0f; v3->texCoord[1]=0.0f;

        tess.vertexCount=vBase+4;
    }
}

// Original Store MP 1407302E0, ZM 14072DE90, SP 1405D10C0 (server RB_DrawLines3D 00A54C60).
void RB_DrawLines3D(int count,int width,const GfxPointVertex *verts,bool depthTest){
    // Note: Store ignores depthTest and always binds store_lineMaterialNoDepth (B0038).
    (void)depthTest;
    RB_SetTessTechnique(store_lineMaterialNoDepth,2);
    RB_SetIdentity();
    const float fWidth=static_cast<float>(width);
    const float scaleX=fWidth/static_cast<float>(gfxCmdBufSourceState.renderTargetWidth);
    const float scaleY=fWidth/static_cast<float>(gfxCmdBufSourceState.renderTargetHeight);
    const GfxViewParms *vp=gfxCmdBufSourceState.viewParms3D;
    for(int i=0;i<count;++i){
        const GfxPointVertex &p0=verts[i*2+0];
        const GfxPointVertex &p1=verts[i*2+1];

        const float x0=p0.xyz[0]*vp->viewProjectionMatrix.m[0][0]+p0.xyz[1]*vp->viewProjectionMatrix.m[1][0]+(p0.xyz[2]*vp->viewProjectionMatrix.m[2][0]+vp->viewProjectionMatrix.m[3][0]);
        const float y0=p0.xyz[1]*vp->viewProjectionMatrix.m[1][1]+p0.xyz[0]*vp->viewProjectionMatrix.m[0][1]+(p0.xyz[2]*vp->viewProjectionMatrix.m[2][1]+vp->viewProjectionMatrix.m[3][1]);
        const float z0=p0.xyz[0]*vp->viewProjectionMatrix.m[0][2]+p0.xyz[1]*vp->viewProjectionMatrix.m[1][2]+(p0.xyz[2]*vp->viewProjectionMatrix.m[2][2]+vp->viewProjectionMatrix.m[3][2]);
        const float w0=p0.xyz[0]*vp->viewProjectionMatrix.m[0][3]+p0.xyz[1]*vp->viewProjectionMatrix.m[1][3]+(p0.xyz[2]*vp->viewProjectionMatrix.m[2][3]+vp->viewProjectionMatrix.m[3][3]);

        const float x1=p1.xyz[0]*vp->viewProjectionMatrix.m[0][0]+p1.xyz[1]*vp->viewProjectionMatrix.m[1][0]+(p1.xyz[2]*vp->viewProjectionMatrix.m[2][0]+vp->viewProjectionMatrix.m[3][0]);
        const float y1=p1.xyz[0]*vp->viewProjectionMatrix.m[0][1]+p1.xyz[1]*vp->viewProjectionMatrix.m[1][1]+(p1.xyz[2]*vp->viewProjectionMatrix.m[2][1]+vp->viewProjectionMatrix.m[3][1]);
        const float z1=p1.xyz[0]*vp->viewProjectionMatrix.m[0][2]+p1.xyz[1]*vp->viewProjectionMatrix.m[1][2]+(p1.xyz[2]*vp->viewProjectionMatrix.m[2][2]+vp->viewProjectionMatrix.m[3][2]);
        const float w1=p1.xyz[0]*vp->viewProjectionMatrix.m[0][3]+p1.xyz[1]*vp->viewProjectionMatrix.m[1][3]+(p1.xyz[2]*vp->viewProjectionMatrix.m[2][3]+vp->viewProjectionMatrix.m[3][3]);

        float dirX=w0*y1-y0*w1;
        float dirY=x0*w1-x1*w0;
        float len=sqrtf(dirY*dirY+dirX*dirX);
        if(!(len>-0.0f)){
            len=1.0f;
        }
        const float invLen=1.0f/len;
        dirX=(dirX*invLen)*scaleX;
        dirY=(dirY*invLen)*scaleY;

        const float offX0=w0*dirX;
        const float offX1=dirX*w1;
        const float offY0=w0*dirY;
        const float offY1=w1*dirY;

        Store_EnsureTessSpace(4,6);
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        Store_EmitQuadIndices(base);

        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=x0-offX0; v0->xyzw[1]=y0-offY0; v0->xyzw[2]=z0; v0->xyzw[3]=w0;
        v0->normal=0x3ffe7f7fu; v0->color=p0.color; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=x1-offX1; v1->xyzw[1]=y1-offY1; v1->xyzw[2]=z1; v1->xyzw[3]=w1;
        v1->normal=0x3ffe7f7fu; v1->color=p1.color; v1->texCoord[0]=0.0f; v1->texCoord[1]=1.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=x1+offX1; v2->xyzw[1]=y1+offY1; v2->xyzw[2]=z1; v2->xyzw[3]=w1;
        v2->normal=0x3ffe7f7fu; v2->color=p1.color; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=offX0+x0; v3->xyzw[1]=y0+offY0; v3->xyzw[2]=z0; v3->xyzw[3]=w0;
        v3->normal=0x3ffe7f7fu; v3->color=p0.color; v3->texCoord[0]=1.0f; v3->texCoord[1]=0.0f;

        tess.vertexCount=vBase+4;
    }
    RB_EndTessSurface();
}

// Original Store MP 140730950, ZM 14072E500, SP 1405D1730 (server RB_DrawLinesCmd 00A55200).
void RB_DrawLinesCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawLines *>(execState->cmd);
    if(cmd->dimensions==2){
        RB_DrawLines2D(cmd->lineCount,cmd->width,cmd->verts);
    }else{
        RB_DrawLines3D(cmd->lineCount,cmd->width,cmd->verts,true);
    }
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// Original Store MP 1407309A0, ZM 14072E550, SP 1405D1780 (server RB_DrawTriangles_Internal 00A55290).
void RB_DrawTriangles_Internal(const Material *material,unsigned char techType,short indexCount,const unsigned short *indices,short vertexCount,const float (*xyzw)[4],const float (*normal)[3],const unsigned int *color,const float (*st)[2]){
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    Store_Set3DView(&gfxCmdBufSourceState);
    RB_SetTessTechnique(material,techType);
    Store_EnsureTessSpace(vertexCount,indexCount);

    for(int i=0;i<indexCount;++i){
        tess.indices[tess.indexCount+i]=static_cast<unsigned short>(indices[i]+static_cast<unsigned short>(tess.vertexCount));
    }

    static const float s_packScale[3]={511.0f,523264.0f,535822336.0f};
    static const unsigned int s_packMask[3]={0x3ffu,0xffc00u,0x3ff00000u};
    for(int i=0;i<vertexCount;++i){
        GfxVertex *v=&tess.verts[tess.vertexCount+i];
        v->xyzw[0]=xyzw[i][0];
        v->xyzw[1]=xyzw[i][1];
        v->xyzw[2]=xyzw[i][2];
        v->xyzw[3]=xyzw[i][3];

        // Note: original SSE shuffle sequence (movss xmm6, xmm3; shufps 0xe1; movss xmm6, xmm4; shufps 0xc6; movss xmm6, xmm5; shufps 0xc9) leaves lane 2 = normal.x and zero-masks lanes 0 and 1 via g_keepXYZ[0]==0 at runtime (B0040).
        const float n0=normal[i][0];
        const unsigned int keep0=g_keepXYZ.m128_u32[0];
        const unsigned int keep1=g_keepXYZ.m128_u32[1];
        const unsigned int keep2=g_keepXYZ.m128_u32[2];
        const float vec[3]={
            Store_MaskFloat(n0,keep0),
            Store_MaskFloat(normal[i][1],keep1),
            Store_MaskFloat(n0,keep2)
        };
        unsigned int packedNormal=0;
        for(int k=0;k<3;++k){
            float n=vec[k];
            if(n<-1.0f) n=-1.0f;
            if(n>1.0f) n=1.0f;
            const float scaled=n*s_packScale[k];
            int q=0;
            __asm__("cvtss2si %1, %0" : "=r"(q) : "x"(scaled));
            packedNormal|=static_cast<unsigned int>(q)&s_packMask[k];
        }
        v->normal=packedNormal;
        v->color=color[i];
        v->texCoord[0]=st[i][0];
        v->texCoord[1]=st[i][1];
    }

    tess.indexCount+=indexCount;
    tess.vertexCount+=vertexCount;
    RB_EndTessSurface();
}

// Original Store MP 140730CA0, ZM 14072E850, SP 1405D1A80 (server RB_DrawUIQuadsCmd 00A55440).
void RB_DrawUIQuadsCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawUIQuads *>(execState->cmd);
    execState->cmd=static_cast<const unsigned char *>(execState->cmd)+cmd->header.byteCount;
    bool isUI3D=false;
    if((cmd->header.ui3d&0x80u)!=0 && (cmd->header.ui3d&0x7fu)<6u){
        isUI3D=true;
        if((cmd->bits&1u)!=0){
            return;
        }
    }
    const int quadCount0=cmd->quadCount;
    const auto *baseBytes=reinterpret_cast<const unsigned char *>(cmd);
    const auto *xyz=reinterpret_cast<const float (*)[3]>(baseBytes+0x18);
    const int stOffset0=0x18+quadCount0*48;
    const int colOffset0=stOffset0+quadCount0*32;
    const auto *st=reinterpret_cast<const float (*)[2]>(baseBytes+stOffset0);
    const auto *color=reinterpret_cast<const unsigned int *>(baseBytes+colOffset0);

    RB_SetTessTechnique(cmd->material,2);
    const StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetupPass(&localCtx,0);
    const bool stencilWrite=(cmd->bits&1u)!=0;
    const unsigned char stencilVal=cmd->stencilValue;
    if(isUI3D){
        RB_DrawUIQuadsInternal(stencilWrite,stencilVal,true,quadCount0,xyz,st,color);
        return;
    }

    unsigned int origStateBits[2]={0,0};
    RB_SetUIStencilState(stencilWrite,stencilVal,origStateBits);
    const auto *nextCmd=static_cast<const GfxCmdDrawUIQuads *>(execState->cmd);
    for(;;){
        int remaining=cmd->quadCount;
        while(remaining!=0){
            const int batch=(remaining<=0x3fff)?remaining:0x3fff;
            remaining-=batch;
            Store_EnsureTessSpace(batch*4,batch*6);
            unsigned short base=static_cast<unsigned short>(tess.vertexCount);
            for(int q=0;q<batch;++q){
                Store_EmitQuadIndices(base);
                GfxVertex *v=&tess.verts[base];
                const unsigned int col=*color;
                v[0].xyzw[0]=xyz[0][0]; v[0].xyzw[1]=xyz[0][1]; v[0].xyzw[2]=xyz[0][2]; v[0].xyzw[3]=1.0f;
                v[0].normal=0x3ffe7f7fu; v[0].color=col; v[0].texCoord[0]=st[0][0]; v[0].texCoord[1]=st[0][1];

                v[1].xyzw[0]=xyz[1][0]; v[1].xyzw[1]=xyz[1][1]; v[1].xyzw[2]=xyz[1][2]; v[1].xyzw[3]=1.0f;
                v[1].normal=0x3ffe7f7fu; v[1].color=col; v[1].texCoord[0]=st[1][0]; v[1].texCoord[1]=st[1][1];

                v[2].xyzw[0]=xyz[3][0]; v[2].xyzw[1]=xyz[3][1]; v[2].xyzw[2]=xyz[3][2]; v[2].xyzw[3]=1.0f;
                v[2].normal=0x3ffe7f7fu; v[2].color=col; v[2].texCoord[0]=st[3][0]; v[2].texCoord[1]=st[3][1];

                v[3].xyzw[0]=xyz[2][0]; v[3].xyzw[1]=xyz[2][1]; v[3].xyzw[2]=xyz[2][2]; v[3].xyzw[3]=1.0f;
                v[3].normal=0x3ffe7f7fu; v[3].color=col; v[3].texCoord[0]=st[2][0]; v[3].texCoord[1]=st[2][1];

                base=static_cast<unsigned short>(base+4);
                xyz+=4;
                st+=4;
                ++color;
            }
            tess.vertexCount=base;
        }
        if(nextCmd->header.id!=cmd->header.id ||
           nextCmd->header.ui3d!=cmd->header.ui3d ||
           nextCmd->material!=cmd->material ||
           ((nextCmd->bits^cmd->bits)&1u)!=0 ||
           nextCmd->stencilValue!=cmd->stencilValue){
            break;
        }
        cmd=nextCmd;
        const int qc=cmd->quadCount;
        const auto *nb=reinterpret_cast<const unsigned char *>(cmd);
        xyz=reinterpret_cast<const float (*)[3]>(nb+0x18);
        const int stOff=0x18+qc*48;
        const int colOff=stOff+qc*32;
        st=reinterpret_cast<const float (*)[2]>(nb+stOff);
        color=reinterpret_cast<const unsigned int *>(nb+colOff);
        const auto *cur=static_cast<const unsigned char *>(execState->cmd);
        nextCmd=reinterpret_cast<const GfxCmdDrawUIQuads *>(cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount);
        execState->cmd=nextCmd;
    }
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    if((cmd->bits&1u)!=0 || cmd->stencilValue!=0){
        gfxCmdBufState.blendState=nullptr;
        gfxCmdBufState.depthStencilState=nullptr;
        gfxCmdBufState.rasterizerState=nullptr;
    }
}

// Original Store MP 140731140, ZM 14072ECF0, SP 1405D1F20 (server RB_DrawUIQuadsReplaceImageCmd 00A55940).
void RB_DrawUIQuadsReplaceImageCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawUIQuadsReplaceImage *>(execState->cmd);
    execState->cmd=static_cast<const unsigned char *>(execState->cmd)+cmd->header.byteCount;
    bool isUI3D=false;
    if((cmd->header.ui3d&0x80u)!=0 && (cmd->header.ui3d&0x7fu)<6u){
        isUI3D=true;
        if((cmd->bits&1u)!=0){
            return;
        }
    }
    const int quadCount0=cmd->quadCount;
    const auto *baseBytes=reinterpret_cast<const unsigned char *>(cmd);
    const auto *xyz=reinterpret_cast<const float (*)[3]>(baseBytes+0x20);
    const int stOffset0=0x20+quadCount0*48;
    const int colOffset0=stOffset0+quadCount0*32;
    const auto *st=reinterpret_cast<const float (*)[2]>(baseBytes+stOffset0);
    const auto *color=reinterpret_cast<const unsigned int *>(baseBytes+colOffset0);

    RB_SetTessTechnique(cmd->material,2);
    gfxCmdBufSourceState.input.codeImages[28]=cmd->replacement->textureTable[0].image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[28]=0x62;
    const StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetupPass(&localCtx,0);
    const bool stencilWrite=(cmd->bits&1u)!=0;
    const unsigned char stencilVal=cmd->stencilValue;
    if(isUI3D){
        RB_DrawUIQuadsInternal(stencilWrite,stencilVal,true,quadCount0,xyz,st,color);
        return;
    }

    unsigned int origStateBits[2]={0,0};
    RB_SetUIStencilState(stencilWrite,stencilVal,origStateBits);
    const auto *nextCmd=static_cast<const GfxCmdDrawUIQuadsReplaceImage *>(execState->cmd);
    for(;;){
        const int qc=cmd->quadCount;
        Store_EnsureTessSpace(qc*4,qc*6);
        unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        for(int q=0;q<qc;++q){
            Store_EmitQuadIndices(base);
            GfxVertex *v=&tess.verts[base];
            const unsigned int col=*color;
            v[0].xyzw[0]=xyz[0][0]; v[0].xyzw[1]=xyz[0][1]; v[0].xyzw[2]=xyz[0][2]; v[0].xyzw[3]=1.0f;
            v[0].normal=0x3ffe7f7fu; v[0].color=col; v[0].texCoord[0]=st[0][0]; v[0].texCoord[1]=st[0][1];

            v[1].xyzw[0]=xyz[1][0]; v[1].xyzw[1]=xyz[1][1]; v[1].xyzw[2]=xyz[1][2]; v[1].xyzw[3]=1.0f;
            v[1].normal=0x3ffe7f7fu; v[1].color=col; v[1].texCoord[0]=st[1][0]; v[1].texCoord[1]=st[1][1];

            v[2].xyzw[0]=xyz[3][0]; v[2].xyzw[1]=xyz[3][1]; v[2].xyzw[2]=xyz[3][2]; v[2].xyzw[3]=1.0f;
            v[2].normal=0x3ffe7f7fu; v[2].color=col; v[2].texCoord[0]=st[3][0]; v[2].texCoord[1]=st[3][1];

            v[3].xyzw[0]=xyz[2][0]; v[3].xyzw[1]=xyz[2][1]; v[3].xyzw[2]=xyz[2][2]; v[3].xyzw[3]=1.0f;
            v[3].normal=0x3ffe7f7fu; v[3].color=col; v[3].texCoord[0]=st[2][0]; v[3].texCoord[1]=st[2][1];

            base=static_cast<unsigned short>(base+4);
            xyz+=4;
            st+=4;
            ++color;
        }
        tess.vertexCount=base;
        // Note: original coalescing check compares header.id, header.ui3d, material, bits&1, and stencilValue, but omits comparing replacement (B0039).
        if(nextCmd->header.id!=cmd->header.id ||
           nextCmd->header.ui3d!=cmd->header.ui3d ||
           nextCmd->material!=cmd->material ||
           ((nextCmd->bits^cmd->bits)&1u)!=0 ||
           nextCmd->stencilValue!=cmd->stencilValue){
            break;
        }
        cmd=nextCmd;
        const int nextQc=cmd->quadCount;
        const auto *nb=reinterpret_cast<const unsigned char *>(cmd);
        xyz=reinterpret_cast<const float (*)[3]>(nb+0x20);
        const int stOff=0x20+nextQc*48;
        const int colOff=stOff+nextQc*32;
        st=reinterpret_cast<const float (*)[2]>(nb+stOff);
        color=reinterpret_cast<const unsigned int *>(nb+colOff);
        const auto *cur=static_cast<const unsigned char *>(execState->cmd);
        nextCmd=reinterpret_cast<const GfxCmdDrawUIQuadsReplaceImage *>(cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount);
        execState->cmd=nextCmd;
    }
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    if((cmd->bits&1u)!=0 || cmd->stencilValue!=0){
        gfxCmdBufState.blendState=nullptr;
        gfxCmdBufState.depthStencilState=nullptr;
        gfxCmdBufState.rasterizerState=nullptr;
    }
}

// Original Store MP 1407315C0, ZM 14072F170, SP 1405D23A0 (server RB_DrawUITrianglesCmd 00A55D80).
void RB_DrawUITrianglesCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawUITriangles *>(execState->cmd);
    execState->cmd=static_cast<const unsigned char *>(execState->cmd)+cmd->header.byteCount;
    bool isUI3D=false;
    if((cmd->header.ui3d&0x80u)!=0 && (cmd->header.ui3d&0x7fu)<6u){
        isUI3D=true;
        if((cmd->bits&1u)!=0){
            return;
        }
    }
    const int triCount=cmd->triCount;
    const auto *baseBytes=reinterpret_cast<const unsigned char *>(cmd);
    const auto *xyz=reinterpret_cast<const float (*)[3]>(baseBytes+0x18);
    const int stOffset=0x18+triCount*36;
    const int colOffset=stOffset+triCount*24;
    const auto *st=reinterpret_cast<const float (*)[2]>(baseBytes+stOffset);
    const auto *color=reinterpret_cast<const unsigned int *>(baseBytes+colOffset);

    RB_SetTessTechnique(cmd->material,2);
    const StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetupPass(&localCtx,0);
    unsigned int origStateBits[2]={0,0};
    if(!isUI3D){
        RB_SetUIStencilState((cmd->bits&1u)!=0,cmd->stencilValue,origStateBits);
    }

    int remaining=cmd->triCount;
    while(remaining!=0){
        const int batch=(remaining<=0x5554)?remaining:0x5554;
        remaining-=batch;
        Store_EnsureTessSpace(batch*3,batch*3);
        unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        for(int t=0;t<batch;++t){
            const int idx=tess.indexCount;
            tess.indices[idx+0]=base;
            tess.indices[idx+1]=static_cast<unsigned short>(base+1);
            tess.indices[idx+2]=static_cast<unsigned short>(base+2);
            tess.indexCount=idx+3;

            GfxVertex *v=&tess.verts[base];
            const unsigned int col=*color;
            v[0].xyzw[0]=xyz[0][0]; v[0].xyzw[1]=xyz[0][1]; v[0].xyzw[2]=xyz[0][2]; v[0].xyzw[3]=1.0f;
            v[0].normal=0x3ffe7f7fu; v[0].color=col; v[0].texCoord[0]=st[0][0]; v[0].texCoord[1]=st[0][1];

            v[1].xyzw[0]=xyz[1][0]; v[1].xyzw[1]=xyz[1][1]; v[1].xyzw[2]=xyz[1][2]; v[1].xyzw[3]=1.0f;
            v[1].normal=0x3ffe7f7fu; v[1].color=col; v[1].texCoord[0]=st[1][0]; v[1].texCoord[1]=st[1][1];

            v[2].xyzw[0]=xyz[2][0]; v[2].xyzw[1]=xyz[2][1]; v[2].xyzw[2]=xyz[2][2]; v[2].xyzw[3]=1.0f;
            v[2].normal=0x3ffe7f7fu; v[2].color=col; v[2].texCoord[0]=st[2][0]; v[2].texCoord[1]=st[2][1];

            base=static_cast<unsigned short>(base+3);
            xyz+=3;
            st+=3;
            ++color;
        }
        tess.vertexCount=base;
    }
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    if(!isUI3D && ((cmd->bits&1u)!=0 || cmd->stencilValue!=0)){
        gfxCmdBufState.blendState=nullptr;
        gfxCmdBufState.depthStencilState=nullptr;
        gfxCmdBufState.rasterizerState=nullptr;
    }
}

// Original Store MP 140731910, ZM 14072F4C0, SP 1405D26F0 (server RB_DrawTrianglesCmd 00A560C0).
void RB_DrawTrianglesCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawTriangles *>(execState->cmd);
    const int vc=cmd->vertexCount;
    const auto *baseBytes=reinterpret_cast<const unsigned char *>(cmd);
    const int xyzwOff=0x18;
    const int normOff=0x18+vc*16;
    const int colOff=normOff+vc*12;
    const int stOff=colOff+vc*4;
    const int idxOff=stOff+vc*8;
    RB_DrawTriangles_Internal(
        cmd->material,
        cmd->techType,
        cmd->indexCount,
        reinterpret_cast<const unsigned short *>(baseBytes+idxOff),
        cmd->vertexCount,
        reinterpret_cast<const float (*)[4]>(baseBytes+xyzwOff),
        reinterpret_cast<const float (*)[3]>(baseBytes+normOff),
        reinterpret_cast<const unsigned int *>(baseBytes+colOff),
        reinterpret_cast<const float (*)[2]>(baseBytes+stOff));
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

void operator delete(void *ptr,__SIZE_TYPE__ size) noexcept;
extern CRITICAL_SECTION s_criticalSectionDxDevice;
extern "C" {
extern unsigned char store_imageProgs[];
extern unsigned char store_extraImageC[0x68];
extern int store_imagePicmip;
extern int store_imagePicmipBump;
extern int store_imagePicmipSpec;
}

namespace {
const unsigned char s_viewportBehaviorForRenderTarget[72]={
    1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1
};

inline void Store_SetupSourceForRenderTarget(GfxCmdBufSourceState *source,const GfxViewInfo *viewInfo,unsigned char rtId){
    source->viewMode=VIEW_MODE_NONE;
    source->viewportBehavior=static_cast<GfxViewportBehavior>(s_viewportBehaviorForRenderTarget[rtId]);
    source->sceneViewport=viewInfo->sceneViewport;
    source->renderTargetWidth=store_renderTargets[rtId].width;
    source->renderTargetHeight=store_renderTargets[rtId].height;
    source->viewportIsDirty=true;
}

inline void Store_ResolveSceneTargetIfNeeded(int needResolve){
    if(needResolve!=0){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        StoreCmdBufContext resolveCtx=gfxCmdBufContext;
        R_Resolve(&resolveCtx,store_renderTargets[7].image);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
}

inline void Store_SetSonarCodeImagesIfNeeded(const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    if(viewInfo->sonarRenderTargetInUse){
        context->source->input.codeImages[41]=reinterpret_cast<GfxImage *>(store_imageProgs+35*0x68);
        context->source->input.codeImages[42]=reinterpret_cast<GfxImage *>(store_extraImageC);
    }
}

inline void Store_AdjustDrawSurfListToPartition(GfxDrawSurfListInfo *list,unsigned char partIndex,unsigned char partCount){
    const unsigned int total=list->drawSurfCount;
    const unsigned int perPart=total/partCount;
    const unsigned int start=perPart*partIndex;
    list->drawSurfs+=start;
    if(partIndex==static_cast<unsigned char>(partCount-1)){
        list->drawSurfCount=total-start;
    }else{
        list->drawSurfCount=perPart;
    }
}

inline void Store_FinishDeferredCmdBuf(GfxCmdBuf *cmdBuf){
    const unsigned int viewIdx=cmdBuf->viewIndex;
    const unsigned int devIdx=cmdBuf->deviceIndex;
    ID3D11DeviceContext *ctx=DX(cmdBuf)[viewIdx].context[devIdx];
    void **listSlot=&DX(cmdBuf)[viewIdx].list[devIdx];
    T6_COM_CALL(ctx,114,long(WINAPI *)(ID3D11DeviceContext *,int,void **),0,listSlot);
}
}

// Store MP 1404660A0, ZM 140466D90, SP 140326A60 (server std::_Tree::_Erase 00A90040).
void Store_StateTreeErase(void *tree,void *headRef,StoreStateTreeNode *rootNode){
    StoreStateTreeNode *node=rootNode;
    while(!node->isNil){
        Store_StateTreeErase(tree,headRef,node->right);
        StoreStateTreeNode *next=node->left;
        ::operator delete(node,sizeof(StoreStateTreeNode));
        node=next;
    }
}

// Store MP 1407669E0, ZM 140764520, SP 14060C740 (server R_DX11_ReleaseSamplerStates 00A8E080).
void Store_ReleaseStateObjects(){
    for(int i=0;i<256;++i){
        if(s_samplerStates[i]!=nullptr){
            T6_COM_CALL(s_samplerStates[i],2,unsigned long(WINAPI *)(void *));
            s_samplerStates[i]=nullptr;
        }
    }
    auto *blendHead=static_cast<StoreStateTreeNode *>(s_blendStates.head);
    for(StoreStateTreeNode *curr=blendHead->left;curr!=blendHead;){
        T6_COM_CALL(curr->value,2,unsigned long(WINAPI *)(void *));
        StoreStateTreeNode *right=curr->right;
        if(!right->isNil){
            curr=right;
            while(!curr->left->isNil){
                curr=curr->left;
            }
        }else{
            StoreStateTreeNode *parent=curr->parent;
            while(!parent->isNil&&curr==parent->right){
                curr=parent;
                parent=parent->parent;
            }
            curr=parent;
        }
        blendHead=static_cast<StoreStateTreeNode *>(s_blendStates.head);
    }
    for(StoreStateTreeNode *node=blendHead->parent;!node->isNil;){
        Store_StateTreeErase(&s_blendStates,&s_blendStates,node->right);
        StoreStateTreeNode *next=node->left;
        ::operator delete(node,sizeof(StoreStateTreeNode));
        node=next;
    }
    blendHead->parent=blendHead;
    blendHead->left=blendHead;
    blendHead->right=blendHead;
    s_blendStates.size=0;

    auto *dsHead=static_cast<StoreStateTreeNode *>(s_depthStencilStates.head);
    for(StoreStateTreeNode *curr=dsHead->left;curr!=dsHead;){
        T6_COM_CALL(curr->value,2,unsigned long(WINAPI *)(void *));
        StoreStateTreeNode *right=curr->right;
        if(!right->isNil){
            curr=right;
            while(!curr->left->isNil){
                curr=curr->left;
            }
        }else{
            StoreStateTreeNode *parent=curr->parent;
            while(!parent->isNil&&curr==parent->right){
                curr=parent;
                parent=parent->parent;
            }
            curr=parent;
        }
        dsHead=static_cast<StoreStateTreeNode *>(s_depthStencilStates.head);
    }
    for(StoreStateTreeNode *node=dsHead->parent;!node->isNil;){
        Store_StateTreeErase(&s_depthStencilStates,&s_depthStencilStates,node->right);
        StoreStateTreeNode *next=node->left;
        ::operator delete(node,sizeof(StoreStateTreeNode));
        node=next;
    }
    dsHead->parent=dsHead;
    dsHead->left=dsHead;
    dsHead->right=dsHead;
    s_depthStencilStates.size=0;
}

// Store MP 140767270, ZM 140764DB0, SP 14060D090 (server R_DrawSonarCallback 00A92600).
void R_DrawSonarCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,0x39);
    localCtx=*context;
    R_DrawSurfs(&localCtx,&viewInfo->drawList[6]);
}

// Store MP 140768150..140768350 (server R_DrawLitCallback<ListType,Resolve,WorkerCount> 00A92B60..00A92DB0).
template <int ListType,int Resolve,int WorkerCount>
void R_DrawLitCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    if(Resolve){
        Store_ResolveSceneTargetIfNeeded(drawList[ListType].needResolve);
    }
    localCtx=*context;
    R_DrawSurfs(&localCtx,&drawList[ListType]);
}
template void R_DrawLitCallback<2,0,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitCallback<5,1,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitCallback<9,0,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitCallback<12,1,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitCallback<13,1,7>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);

// Store MP 1407683F0..140768540 (server R_DrawLitBspCallback<ListType,Resolve,WorkerCount> 00A92E60..00A93000).
template <int ListType,int Resolve,int WorkerCount>
void R_DrawLitBspCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    if(Resolve){
        Store_ResolveSceneTargetIfNeeded(drawList[ListType].needResolve);
    }
    localCtx=*context;
    R_DrawSurfsBsp(&localCtx,&drawList[ListType]);
}
template void R_DrawLitBspCallback<0,0,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitBspCallback<3,1,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitBspCallback<7,0,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitBspCallback<10,1,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);

// Store MP 1407685E0..140768740 (server R_DrawLitStaticModelCallback<ListType,Resolve,WorkerCount> 00A930B0..00A93250).
template <int ListType,int Resolve,int WorkerCount>
void R_DrawLitStaticModelCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    if(Resolve){
        Store_ResolveSceneTargetIfNeeded(drawList[ListType].needResolve);
    }
    localCtx=*context;
    R_DrawSurfsStaticModel(&localCtx,&drawList[ListType]);
}
template void R_DrawLitStaticModelCallback<1,0,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitStaticModelCallback<4,1,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitStaticModelCallback<8,0,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitStaticModelCallback<11,1,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);

// Store MP 1407672C0, ZM 140764E00, SP 14060D0E0 (server R_DrawLit 00A93300).
void R_DrawLit(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    const GfxViewParms *viewParms=&viewInfo->viewParms;
    StoreDrawCallCallback callback=nullptr;
    switch(drawSurfType){
    case 2:
        callback=R_DrawLitCallback<2,0,4>;
        break;
    case 5:
        callback=R_DrawLitCallback<5,1,4>;
        break;
    case 9:
        callback=R_DrawLitCallback<9,0,8>;
        break;
    case 12:
        callback=R_DrawLitCallback<12,1,8>;
        break;
    case 13:
        callback=R_DrawLitCallback<13,1,7>;
        viewParms=&viewInfo->weaponViewParms;
        break;
    default:
        return;
    }
    R_DrawCall(callback,viewInfo,&source,viewInfo,viewParms,cmdBuf);
}

// Store MP 1407673F0, ZM 140764F30, SP 14060D210 (server R_DrawLitBsp 00A93450).
void R_DrawLitBsp(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    StoreDrawCallCallback callback=nullptr;
    switch(drawSurfType){
    case 0:
        callback=R_DrawLitBspCallback<0,0,4>;
        break;
    case 3:
        callback=R_DrawLitBspCallback<3,1,4>;
        break;
    case 7:
        callback=R_DrawLitBspCallback<7,0,8>;
        break;
    case 10:
        callback=R_DrawLitBspCallback<10,1,8>;
        break;
    default:
        return;
    }
    R_DrawCall(callback,viewInfo,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// Store MP 140767500, ZM 140765040, SP 14060D320 (server R_DrawLitStaticModel 00A93580).
void R_DrawLitStaticModel(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    StoreDrawCallCallback callback=nullptr;
    switch(drawSurfType){
    case 1:
        callback=R_DrawLitStaticModelCallback<1,0,4>;
        break;
    case 4:
        callback=R_DrawLitStaticModelCallback<4,1,4>;
        break;
    case 8:
        callback=R_DrawLitStaticModelCallback<8,0,8>;
        break;
    case 11:
        callback=R_DrawLitStaticModelCallback<11,1,8>;
        break;
    default:
        return;
    }
    R_DrawCall(callback,viewInfo,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// Store MP 140767610, ZM 140765150, SP 14060D430 (server R_DrawSonar 00A92660).
void R_DrawSonar(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    source.renderTargetWidth=store_renderTargets[0x39].width;
    source.renderTargetHeight=store_renderTargets[0x39].height;
    source.viewportBehavior=GFX_USE_VIEWPORT_FULL;
    source.sceneViewport=viewInfo->sceneViewport;
    source.viewMode=VIEW_MODE_NONE;
    source.viewportIsDirty=true;
    R_DrawCall(R_DrawSonarCallback,nullptr,&source,viewInfo,&viewInfo->sonarViewParms,cmdBuf);
}

// Store MP 1407676D0, ZM 140765210, SP 14060D4F0 (server R_DrawLitQuasiOpaqueCallback 00A92730).
void R_DrawLitQuasiOpaqueCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    Store_ResolveSceneTargetIfNeeded(drawList[16].needResolve);
    localCtx=*context;
    R_DrawSurfs(&localCtx,&drawList[16]);
}

// Store MP 140767770, ZM 1407652B0, SP 14060D590 (server R_DrawLitQuasiOpaque 00A92800).
void R_DrawLitQuasiOpaque(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    R_DrawCall(R_DrawLitQuasiOpaqueCallback,nullptr,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// Store MP 140767840, ZM 140765380, SP 14060D660 (server R_DrawTransCallback 00A928D0).
void R_DrawTransCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    const int listIndex=(*static_cast<const int *>(userData)!=0)?15:14;
    GfxDrawSurfListInfo *list=&viewInfo->drawList[listIndex];
    Store_ResolveSceneTargetIfNeeded(list->needResolve);
    localCtx=*context;
    R_DrawSurfs(&localCtx,list);
}

// Store MP 140767900, ZM 140765440, SP 14060D720 (server R_DrawTransInternal 00A929A0).
void R_DrawTransInternal(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int afterPostFX){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    R_DrawCall(R_DrawTransCallback,&afterPostFX,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// Store MP 1407679E0, ZM 140765520, SP 14060D800 (server R_DrawTrans 00A92A60).
void R_DrawTrans(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    R_DrawTransInternal(viewInfo,cmdBuf,0);
}

// Store MP 1407679F0, ZM 140765530, SP 14060D810 (server R_DrawTransPostFX 00A92A80).
void R_DrawTransPostFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    R_DrawTransInternal(viewInfo,cmdBuf,1);
}

// Store MP 140767A00, ZM 140765540, SP 14060D820 (server R_DrawViewModelTransCallback 00A936C0).
void R_DrawViewModelTransCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    Store_SetSonarCodeImagesIfNeeded(context,viewInfo);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    Store_ResolveSceneTargetIfNeeded(drawList[21].needResolve);
    localCtx=*context;
    R_DrawSurfs(&localCtx,&drawList[21]);
}

// Store MP 140767AD0, ZM 140765610, SP 14060D8F0 (server R_DrawViewModelTrans 00A93770).
void R_DrawViewModelTrans(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    R_DrawCall(R_DrawViewModelTransCallback,nullptr,&source,viewInfo,&viewInfo->weaponViewParms,cmdBuf);
}

// Store MP 140767BB0, ZM 1407656F0, SP 14060D9D0 (server R_PostBlurCallback 00A93820).
void R_PostBlurCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,*static_cast<const unsigned char *>(userData));
    Store_SetSonarCodeImagesIfNeeded(context,viewInfo);
    localCtx=*context;
    R_DrawSurfs(&localCtx,&viewInfo->drawList[22]);
}

// Store MP 140767C30, ZM 140765770, SP 14060DA50 (server R_DrawPostBlur 00A938C0).
void R_DrawPostBlur(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,unsigned char renderTargetId){
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,viewInfo->input,1);
    R_SetDebugShaderFeatures(&gfxCmdBufSourceState);
    Store_SetupSourceForRenderTarget(&gfxCmdBufSourceState,viewInfo,renderTargetId);
    R_DrawCall(R_PostBlurCallback,&renderTargetId,&gfxCmdBufSourceState,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// Store MP 140717720, ZM 1407152D0, SP 1405BE3E0 (server R_DrawEmissiveOpaqueCallback 00A262C0).
void R_DrawEmissiveOpaqueCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxCmdBufSourceState *source=context->source;
    Store_SetSonarCodeImagesIfNeeded(context,viewInfo);
    source->input.codeImages[35]=store_renderTargets[21].image;
    source->input.codeImages[36]=store_renderTargets[22].image;
    source->input.codeImages[37]=store_renderTargets[23].image;
    source->input.codeImages[38]=store_renderTargets[24].image;
    localCtx=*context;
    R_DrawSurfs(&localCtx,&viewInfo->drawList[17]);
}

// Store MP 1407177E0, ZM 140715390, SP 1405BE4A0 (server R_DrawEmissiveOpaque 00A26450).
void R_DrawEmissiveOpaque(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    R_DrawCall(R_DrawEmissiveOpaqueCallback,nullptr,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// Store MP 1407178B0, ZM 140715460, SP 1405BE570 (server R_DrawEmissiveFXCallback 00A26520).
void R_DrawEmissiveFXCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    struct EmissiveFXCallbackData {
        unsigned char renderTargetId;
        unsigned char pad[3];
        int drawSurfType;
    };
    const auto *cbData=static_cast<const EmissiveFXCallbackData *>(userData);
    const unsigned char rtId=cbData->renderTargetId;
    const int drawSurfType=cbData->drawSurfType;
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,rtId);
    if(!viewInfo->isExtraCamera&&viewInfo->drawList[drawSurfType].needResolve!=0){
        localCtx=*context;
        R_Resolve(&localCtx,store_renderTargets[6].image);
    }
    // B0041: R_DrawEmissiveFXCallback writes codeImages[4] and codeImages[12] to the global gfxCmdBufSourceState
    // instead of context->source, while updating code constants 86 and 107 on context->source.
    gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[6].image;
    gfxCmdBufSourceState.input.codeImages[18]=reinterpret_cast<GfxImage *>(store_extraImageB);
    GfxCmdBufSourceState *source=context->source;
    float *c86=source->input.consts[86];
    if(c86[0]!=0.0f||c86[1]!=0.0f||c86[2]!=1.0f||c86[3]!=1.0f){
        c86[0]=0.0f;
        c86[1]=0.0f;
        c86[2]=1.0f;
        c86[3]=1.0f;
        source->constVersions[86]+=1;
    }
    const float c107X=(rtId==viewInfo->sceneComposition.mainSceneMSAA)?0.0f:1.0f;
    float *c107=source->input.consts[107];
    if(c107[0]!=c107X||c107[1]!=0.0f||c107[2]!=0.0f||c107[3]!=0.0f){
        c107[0]=c107X;
        c107[1]=0.0f;
        c107[2]=0.0f;
        c107[3]=0.0f;
        source->constVersions[107]+=1;
    }
    localCtx=*context;
    R_DrawSurfs(&localCtx,&viewInfo->drawList[drawSurfType]);
}

// Store MP 140717A30, ZM 1407155E0, SP 1405BE6F0 (server R_DrawEmissiveFX 00A26690).
void R_DrawEmissiveFXInternal(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType,int,unsigned char renderTargetId){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    struct {
        unsigned char renderTargetId;
        unsigned char pad[3];
        int drawSurfType;
    } cbData={renderTargetId,{0,0,0},drawSurfType};
    R_DrawCall(R_DrawEmissiveFXCallback,&cbData,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// Store MP 140717B30, ZM 1407156E0, SP 1405BE7F0 (server R_DrawEmissiveFX 00A26770).
void R_DrawEmissiveFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    R_DrawEmissiveFXInternal(viewInfo,cmdBuf,18,2,viewInfo->sceneComposition.mainSceneMSAA);
}

// Store MP 140717B50, ZM 140715700, SP 1405BE810 (server R_DrawViewmodelFX 00A267A0).
void R_DrawViewmodelFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    R_DrawEmissiveFXInternal(viewInfo,cmdBuf,20,2,viewInfo->sceneComposition.mainSceneMSAA);
}

// Store MP 140767D00, ZM 140765840, SP 14060DB20 (server R_DrawLitCmd 00A93940).
void R_DrawLitCmd(DrawLitWorkerCmd *cmd){
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
    const unsigned char drawListType=cmd->drawListType;
    GfxViewInfo *viewInfo=cmd->viewInfo;
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *),0,4,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *),0,4,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(ID3D11DeviceContext *,unsigned),4);
    GfxViewInfo localViewInfo;
    GfxDrawSurfListInfo localDrawLists[29];
    if(cmd->cmdBufPartitionCount>1){
        memcpy(&localViewInfo,viewInfo,sizeof(GfxViewInfo));
        localViewInfo.drawList=localDrawLists;
        memcpy(localDrawLists,viewInfo->drawList,sizeof(localDrawLists));
        Store_AdjustDrawSurfListToPartition(&localDrawLists[drawListType],cmd->cmdBufPartitionIndex,cmd->cmdBufPartitionCount);
        viewInfo=&localViewInfo;
    }
    switch(drawListType){
    case 2:
    case 5:
    case 9:
    case 12:
    case 13:
        R_DrawLit(viewInfo,cmdBuf,drawListType);
        break;
    case 6:
        R_DrawSonar(viewInfo,cmdBuf);
        break;
    case 14:
        R_DrawTrans(viewInfo,cmdBuf);
        break;
    case 15:
        R_DrawTransPostFX(viewInfo,cmdBuf);
        break;
    case 16:
        R_DrawLitQuasiOpaque(viewInfo,cmdBuf);
        break;
    case 17:
        R_DrawEmissiveOpaque(viewInfo,cmdBuf);
        break;
    case 18:
        R_DrawEmissiveFX(viewInfo,cmdBuf);
        break;
    case 20:
        R_DrawViewmodelFX(viewInfo,cmdBuf);
        break;
    case 21:
        R_DrawViewModelTrans(viewInfo,cmdBuf);
        break;
    default:
        break;
    }
    Store_FinishDeferredCmdBuf(cmdBuf);
}

// Store MP 140767FA0, ZM 140765AE0, SP 14060DDC0 (server R_DrawLitBspCmd 00A93C20).
void R_DrawLitBspCmd(DrawLitWorkerCmd *cmd){
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
    const unsigned char drawListType=cmd->drawListType;
    GfxViewInfo *viewInfo=cmd->viewInfo;
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *),0,4,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *),0,4,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(ID3D11DeviceContext *,unsigned),4);
    GfxViewInfo localViewInfo;
    GfxDrawSurfListInfo localDrawLists[29];
    if(cmd->cmdBufPartitionCount>1){
        memcpy(&localViewInfo,viewInfo,sizeof(GfxViewInfo));
        localViewInfo.drawList=localDrawLists;
        memcpy(localDrawLists,viewInfo->drawList,sizeof(localDrawLists));
        Store_AdjustDrawSurfListToPartition(&localDrawLists[drawListType],cmd->cmdBufPartitionIndex,cmd->cmdBufPartitionCount);
        viewInfo=&localViewInfo;
    }
    if(drawListType==0||drawListType==3||drawListType==7||drawListType==10){
        R_DrawLitBsp(viewInfo,cmdBuf,drawListType);
    }
    Store_FinishDeferredCmdBuf(cmdBuf);
}

// Store MP 140777600, ZM 140775140, SP 14061CEF0 (server Image_GetPicmip 00AA89E0 + Image_PicmipForSemantic 00A60DB0).
void Image_GetPicmip(const GfxImage *image,Picmip *picmip){
    const auto *raw=reinterpret_cast<const unsigned char *>(image);
    if(raw[0xe]==0){
        const unsigned char semantic=raw[0x9];
        int picmipUsed=0;
        bool usePicmip=false;
        if(semantic<=28){
            if(semantic==2||semantic==10||(semantic>=12&&semantic<=28)){
                picmipUsed=store_imagePicmip;
                usePicmip=true;
            }else if(semantic==5){
                picmipUsed=store_imagePicmipBump;
                usePicmip=true;
            }else if(semantic==8){
                picmipUsed=store_imagePicmipSpec;
                usePicmip=true;
            }
        }
        if(usePicmip){
            picmip->platform[1]=2;
            if(picmipUsed<0){
                picmip->platform[0]=0;
            }else{
                picmip->platform[0]=static_cast<unsigned char>(picmipUsed>3?3:picmipUsed);
            }
            return;
        }
    }
    picmip->platform[0]=0;
    picmip->platform[1]=0;
}

// Store MP 1407701D0, ZM 14076DD10, SP 14061D2B0 (server R_GetPixelLiteralConsts 00A9EBA0).
void R_GetPixelLiteralConsts(const Material *mtl,const MaterialPass *pass,GfxShaderConstantBlock *pixelLiteralConsts){
    pixelLiteralConsts->count=0;
    unsigned int remaining=pass->stableArgCount;
    if(remaining==0){
        return;
    }
    const MaterialShaderArgument *arg=pass->args+pass->perPrimArgCount+pass->perObjArgCount;
    while(arg->type<MTL_ARG_MATERIAL_PIXEL_CONST){
        ++arg;
        if(--remaining==0){
            return;
        }
    }
    const MaterialConstantDef *constDef=mtl->constantTable;
    while(arg->type==MTL_ARG_MATERIAL_PIXEL_CONST){
        while(constDef->nameHash!=arg->u.nameHash){
            ++constDef;
        }
        const unsigned int encodedDest=((static_cast<unsigned int>(arg->buffer)*0x990u)+static_cast<unsigned int>(arg->location.offset))>>2;
        unsigned int idx=pixelLiteralConsts->count;
        while(idx>0&&pixelLiteralConsts->dest[idx-1]>encodedDest){
            pixelLiteralConsts->dest[idx]=pixelLiteralConsts->dest[idx-1];
            pixelLiteralConsts->value[idx]=pixelLiteralConsts->value[idx-1];
            --idx;
        }
        pixelLiteralConsts->dest[idx]=static_cast<unsigned short>(encodedDest);
        pixelLiteralConsts->value[idx]=constDef->literal;
        pixelLiteralConsts->count+=1;
        ++arg;
        if(--remaining==0){
            return;
        }
    }
    while(arg->type==MTL_ARG_LITERAL_PIXEL_CONST){
        const unsigned int encodedDest=((static_cast<unsigned int>(arg->buffer)*0x990u)+static_cast<unsigned int>(arg->location.offset))>>2;
        unsigned int idx=pixelLiteralConsts->count;
        while(idx>0&&pixelLiteralConsts->dest[idx-1]>encodedDest){
            pixelLiteralConsts->dest[idx]=pixelLiteralConsts->dest[idx-1];
            pixelLiteralConsts->value[idx]=pixelLiteralConsts->value[idx-1];
            --idx;
        }
        pixelLiteralConsts->dest[idx]=static_cast<unsigned short>(encodedDest);
        pixelLiteralConsts->value[idx]=arg->u.literalConst;
        pixelLiteralConsts->count+=1;
        ++arg;
        if(--remaining==0){
            return;
        }
    }
}

// Store MP 140770360, ZM 14076DEA0, SP 14061D440 (server R_ComparePixelConsts 00A9ECC0).
int R_ComparePixelConsts(const Material *const *mtl,const MaterialPass *const *pass){
    unsigned int codeConstCount[2]={0,0};
    unsigned short codeConsts[2][256];
    GfxShaderConstantBlock pixelLiteralConsts[2];
    for(int i=0;i<2;++i){
        codeConstCount[i]=0;
        pixelLiteralConsts[i].count=0;
        const MaterialPass *p=pass[i];
        unsigned int remaining=p->stableArgCount;
        const MaterialShaderArgument *arg=p->args+p->perPrimArgCount+p->perObjArgCount;
        if(remaining==0){
            continue;
        }
        while(arg->type<MTL_ARG_CODE_PIXEL_CONST){
            ++arg;
            if(--remaining==0){
                break;
            }
        }
        if(remaining==0){
            continue;
        }
        while(arg->type==MTL_ARG_CODE_PIXEL_CONST){
            codeConsts[i][codeConstCount[i]++]=arg->u.codeConst.index;
            ++arg;
            if(--remaining==0){
                break;
            }
        }
        if(remaining!=0){
            R_GetPixelLiteralConsts(mtl[i],p,&pixelLiteralConsts[i]);
        }
    }
    if(codeConstCount[0]!=codeConstCount[1]){
        return static_cast<int>(codeConstCount[0]-codeConstCount[1]);
    }
    for(unsigned int j=0;j<codeConstCount[0];++j){
        if(codeConsts[0][j]!=codeConsts[1][j]){
            return static_cast<int>(codeConsts[0][j])-static_cast<int>(codeConsts[1][j]);
        }
    }
    if(pixelLiteralConsts[0].count!=pixelLiteralConsts[1].count){
        return static_cast<int>(pixelLiteralConsts[0].count-pixelLiteralConsts[1].count);
    }
    for(unsigned int j=0;j<pixelLiteralConsts[0].count;++j){
        if(pixelLiteralConsts[0].dest[j]!=pixelLiteralConsts[1].dest[j]){
            return static_cast<int>(pixelLiteralConsts[0].dest[j])-static_cast<int>(pixelLiteralConsts[1].dest[j]);
        }
        const float *v0=pixelLiteralConsts[0].value[j];
        const float *v1=pixelLiteralConsts[1].value[j];
        for(int k=0;k<4;++k){
            if(v0[k]<v1[k]){
                return -1;
            }
            if(v0[k]>v1[k]){
                return 1;
            }
        }
    }
    return 0;
}

// Store MP 14072A800, ZM 1407283B0, SP 1405E0AE0 (server R_DrawSurfStandardPrepassSortKey 00A46A60).
unsigned int R_DrawSurfStandardPrepassSortKey(const Material *material){
    const MaterialTechniqueSet *techSet=material->techniqueSet;
    const MaterialTechnique *prepassTech=techSet->techniques[0];
    if(prepassTech==nullptr){
        return (techSet->techniques[1]!=nullptr)?3u:2u;
    }
    if((prepassTech->flags&0x400u)!=0){
        return 3u;
    }
    if((material->stateFlags&4u)!=0){
        return 2u;
    }
    if(strstr(techSet->name,"flag_")==nullptr&&(prepassTech->flags&4u)!=0&&(material->stateFlags&1u)!=0){
        return 0u;
    }
    return 1u;
}

// Store MP 14072A8A0, ZM 140728450, SP 1405E0B80 (server Material_CompareBySortKeyAndTechnique 00A4EB30).
int Material_CompareBySortKeyAndTechnique(
    const Material *mtl0,
    const Material *mtl1,
    const MaterialTechniqueSet **techSet,
    const MaterialTechnique **techniqueLit,
    const MaterialTechnique **techniqueEmissive)
{
    const MaterialTechniqueSet *ts0=mtl0->techniqueSet;
    const MaterialTechniqueSet *ts1=mtl1->techniqueSet;
    const MaterialTechnique *lit0=ts0->techniques[4];
    const MaterialTechnique *lit1=ts1->techniques[4];
    const MaterialTechnique *emissive0=ts0->techniques[3];
    const MaterialTechnique *emissive1=ts1->techniques[3];
    techniqueLit[0]=lit0;
    techniqueLit[1]=lit1;
    techniqueEmissive[0]=emissive0;
    techniqueEmissive[1]=emissive1;
    techSet[0]=ts0;
    techSet[1]=ts1;

    const unsigned int gf0=mtl0->gameFlags;
    const unsigned int gf1=mtl1->gameFlags;
    int diff=static_cast<int>((gf0>>3)&1u)-static_cast<int>((gf1>>3)&1u);
    if(diff!=0){
        return diff;
    }
    diff=static_cast<int>(lit1!=nullptr)-static_cast<int>(lit0!=nullptr);
    if(diff!=0){
        return diff;
    }
    diff=static_cast<int>(emissive1!=nullptr)-static_cast<int>(emissive0!=nullptr);
    if(diff!=0){
        return diff;
    }
    const int hasPrepass0=(ts0->techniques[0]!=nullptr)?1:0;
    const int hasPrepass1=(ts1->techniques[0]!=nullptr)?1:0;
    diff=static_cast<int>((mtl0->stateFlags>>2)&1u)-static_cast<int>((mtl1->stateFlags>>2)&1u);
    if(diff!=0){
        return diff;
    }
    diff=static_cast<int>(mtl0->sortKey)-static_cast<int>(mtl1->sortKey);
    if(diff!=0){
        return diff;
    }
    const int bit1_0=static_cast<int>((gf0>>1)&1u);
    const int bit1_1=static_cast<int>((gf1>>1)&1u);
    const int bit8_0=static_cast<int>((gf0>>8)&1u);
    const int bit8_1=static_cast<int>((gf1>>8)&1u);
    if(lit0!=nullptr){
        diff=bit1_1-bit1_0;
        if(diff!=0){
            return diff;
        }
        diff=hasPrepass0-hasPrepass1;
        if(diff!=0){
            return diff;
        }
        return 0;
    }
    return bit8_0-bit8_1;
}

// Store MP 14072A9F0, ZM 1407285A0, SP 1405E0CD0 (server Material_Compare 00A4EE40).
bool Material_Compare(const Material *mtl0,const Material *mtl1){
    const MaterialTechniqueSet *techSet[2];
    const MaterialTechnique *techniqueLit[2];
    const MaterialTechnique *techniqueEmissive[2];
    int cmp=Material_CompareBySortKeyAndTechnique(mtl0,mtl1,techSet,techniqueLit,techniqueEmissive);
    if(cmp!=0){
        return cmp<0;
    }
    const unsigned int key0=R_DrawSurfStandardPrepassSortKey(mtl0);
    const unsigned int key1=R_DrawSurfStandardPrepassSortKey(mtl1);
    if(key0!=key1){
        return static_cast<int>(key0-key1)<0;
    }
    const int stateBit3_0=static_cast<int>((mtl0->stateFlags>>3)&1u);
    const int stateBit3_1=static_cast<int>((mtl1->stateFlags>>3)&1u);
    if(stateBit3_1!=stateBit3_0){
        return (stateBit3_1-stateBit3_0)<0;
    }
    auto copyVsName=[](char (&dst)[128],const char *src){
        if(src==nullptr){
            dst[0]=0;
            return;
        }
        for(int i=0;i<128;++i){
            dst[i]=src[i];
            if(src[i]==0){
                return;
            }
        }
        dst[127]=0;
    };
    if(techniqueLit[0]!=nullptr){
        cmp=strcmp(techniqueLit[0]->passArray[0].pixelShader->name,techniqueLit[1]->passArray[0].pixelShader->name);
        if(cmp!=0){
            return cmp<0;
        }
        if(stateBit3_0!=0){
            const Material *mtls[2]={mtl0,mtl1};
            const MaterialPass *passes[2]={&techniqueLit[0]->passArray[0],&techniqueLit[1]->passArray[0]};
            cmp=R_ComparePixelConsts(mtls,passes);
            if(cmp!=0){
                return cmp<0;
            }
        }
        char vs0[128],vs1[128];
        copyVsName(vs0,techniqueLit[0]->passArray[0].vertexShader->name);
        copyVsName(vs1,techniqueLit[1]->passArray[0].vertexShader->name);
        cmp=strcmp(vs0,vs1);
        if(cmp!=0){
            return cmp<0;
        }
    }else if(techniqueEmissive[0]!=nullptr){
        cmp=strcmp(techniqueEmissive[0]->passArray[0].pixelShader->name,techniqueEmissive[1]->passArray[0].pixelShader->name);
        if(cmp!=0){
            return cmp<0;
        }
        const Material *mtls[2]={mtl0,mtl1};
        const MaterialPass *passes[2]={&techniqueEmissive[0]->passArray[0],&techniqueEmissive[1]->passArray[0]};
        cmp=R_ComparePixelConsts(mtls,passes);
        if(cmp!=0){
            return cmp<0;
        }
        char vs0[128],vs1[128];
        copyVsName(vs0,techniqueEmissive[0]->passArray[0].vertexShader->name);
        copyVsName(vs1,techniqueEmissive[1]->passArray[0].vertexShader->name);
        cmp=strcmp(vs0,vs1);
        if(cmp!=0){
            return cmp<0;
        }
    }
    if(techSet[0]!=nullptr&&techSet[1]!=nullptr){
        cmp=strcmp(techSet[0]->name,techSet[1]->name);
        if(cmp!=0){
            return cmp<0;
        }
    }
    return strcmp(mtl0->name,mtl1->name)<0;
}

extern GfxBackEndData *backEndData;
extern const dvar_t *r_superflare_drawlist;
extern const dvar_t *r_superFlareDraw;
extern const dvar_t *r_sortDrawSurfsStaticModel;
extern const dvar_t *r_fullPrepass;
extern int s_rbWaypointCount[4];
extern "C" {
extern GfxClientFog store_clientFogs[4];
extern GfxLodParms store_lodParms;
extern Material *store_symmetricFilterMaterial[8];
}
extern float gQRCodeScaleFactors[12];
struct GfxDrawMethod {
    int drawScene;
    unsigned char baseTechType;
    unsigned char emissiveTechType;
    unsigned char litTechType[16][32];
};
extern GfxDrawMethod gfxDrawMethod;
extern GfxScene scene;
extern const int partialPrepassDrawLists[5];
extern const int prepassDrawLists[8];

void Sys_AssistAndWaitWorkerCmdInternal(jqBatchGroup *group);
void RB_GaussianFilter(float radiusX,float radiusY,unsigned char srcRenderTargetId,unsigned char dstRenderTargetId,unsigned char tmpRenderTargetId);
int RB_GenerateGaussianFilterChain(float radiusX,float radiusY,int srcWidth,int srcHeight,int dstWidth,int dstHeight,int passLimit,GfxImageFilterPass *filterPass);
void RB_DrawWaypoints_Client(int localClientNum,const GfxViewInfo *viewInfo);
float XModelGetLodOutDist(const XModel *model);
void *DB_FindXAssetHeader(int type,const char *name,bool errorIfMissing,int waitTime);
void jqFreeBatchData(void *data);
void R_DrawSurfsDepthOnly(const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info);

static inline int Store_FloorToInt(float x)
{
    int trunc=static_cast<int>(x);
    if(static_cast<unsigned int>(trunc)!=0x80000000u&&static_cast<float>(trunc)!=x){
        unsigned int bits;
        __builtin_memcpy(&bits,&x,sizeof(bits));
        trunc-=static_cast<int>(bits>>31);
        x=static_cast<float>(trunc);
    }
    return static_cast<int>(x);
}

static inline void Store_ExecuteAndReleaseDeferredCmdList(void **commandListSlot)
{
    void *cmdList=*commandListSlot;
    T6_COM_CALL(DX(context),58,void(WINAPI *)(void *,void *,int),cmdList,1);
    T6_COM_CALL(cmdList,2,unsigned int(WINAPI *)(void *));
    *commandListSlot=nullptr;
}

void R_DrawPostBlur_Target(const GfxViewInfo *viewInfo,unsigned char renderTarget)
{
    if(viewInfo->drawList[22].drawSurfCount==0){
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    GfxCmdBuf cmdBuf{};
    cmdBuf.device=DX(context);
    R_DrawPostBlur(viewInfo,&cmdBuf,renderTarget);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,renderTarget);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

void R_DrawSuperflare(const GfxViewInfo *viewInfo,unsigned char renderTarget,int superflareDrawlistModes)
{
    if(viewInfo->drawList[19].drawSurfCount==0){
        return;
    }
    if(Dvar_GetInt(r_superflare_drawlist)!=superflareDrawlistModes){
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    GfxCmdBuf cmdBuf{};
    cmdBuf.device=DX(context);
    if(Dvar_GetBool(r_superFlareDraw)){
        R_DrawEmissiveFXInternal(viewInfo,&cmdBuf,19,0,renderTarget);
    }
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,renderTarget);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

void RB_SonarRenderToTexture(const GfxBackEndData *data,const GfxViewInfo *viewInfo)
{
    if(!viewInfo->sonarRenderTargetInUse&&viewInfo->drawList[6].drawSurfCount==0){
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,viewInfo->input,0);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[0x39].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[0x39].height;
    gfxCmdBufSourceState.viewportBehavior=1;
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,0x39);
    ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
    unsigned char rtId=gfxCmdBufState.renderTargetId;
    if(store_renderTargets[rtId].colorView!=nullptr){
        static const float colorBlackBlank[4]={0.0f,0.0f,0.0f,0.0f};
        T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[rtId].colorView,colorBlackBlank);
        rtId=gfxCmdBufState.renderTargetId;
    }
    T6_COM_CALL(dev,53,void(WINAPI *)(void *,void *,unsigned int,float,unsigned char),store_renderTargets[rtId].depthView,3u,0.0f,0);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    if(viewInfo->drawList[6].drawSurfCount!=0){
        GfxWorkerData *workerData=const_cast<GfxWorkerData *>(&GfxBackEndData_workerData(data)[viewInfo->viewInfoIndex]);
        if(workerData->cmdBufValid[6]!=0){
            Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[6]);
            EnterCriticalSection(&s_criticalSectionDxDevice);
            Store_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[6].commandList);
            LeaveCriticalSection(&s_criticalSectionDxDevice);
        }else{
            EnterCriticalSection(&s_criticalSectionDxDevice);
            GfxCmdBuf cmdBuf{};
            cmdBuf.device=DX(context);
            R_DrawSonar(viewInfo,&cmdBuf);
            LeaveCriticalSection(&s_criticalSectionDxDevice);
        }
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    float blur=viewInfo->sonarBlur;
    if(blur>0.0f){
        RB_GaussianFilter(blur,blur,0x39,0x39,0x3a);
    }
    R_ShutdownCmdBufState(&gfxCmdBufState);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

int RB_DrawLitCommandBuffer(const GfxBackEndData *data,const GfxViewInfo *viewInfo,unsigned char cmdBufType,unsigned int cmdBufCount,void (*drawFunction)(const GfxViewInfo *,GfxCmdBuf *,int),int phase,const char *label,unsigned int drawList,int timer)
{
    (void)timer;
    if(viewInfo->drawList[drawList].drawSurfCount==0){
        return 0;
    }
    GfxWorkerData *workerData=const_cast<GfxWorkerData *>(&GfxBackEndData_workerData(data)[viewInfo->viewInfoIndex]);
    if(workerData->cmdBufValid[cmdBufType]!=0){
        for(unsigned int i=0;i<cmdBufCount;++i){
            va("wait %s",label);
            unsigned char idx=static_cast<unsigned char>(cmdBufType+i);
            Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[idx]);
            EnterCriticalSection(&s_criticalSectionDxDevice);
            Store_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[idx].commandList);
            LeaveCriticalSection(&s_criticalSectionDxDevice);
        }
    }else{
        EnterCriticalSection(&s_criticalSectionDxDevice);
        GfxCmdBuf cmdBuf{};
        cmdBuf.device=DX(context);
        drawFunction(viewInfo,&cmdBuf,phase);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    return static_cast<int>(viewInfo->drawList[drawList].drawSurfCount);
}

void RB_DrawMiscCommandBuffer(const GfxBackEndData *data,const GfxViewInfo *viewInfo,unsigned char cmdBufType,void (*drawFunction)(const GfxViewInfo *,GfxCmdBuf *),const char *label,unsigned int drawList,int timer)
{
    (void)timer;
    if(viewInfo->drawList[drawList].drawSurfCount==0){
        return;
    }
    GfxWorkerData *workerData=const_cast<GfxWorkerData *>(&GfxBackEndData_workerData(data)[viewInfo->viewInfoIndex]);
    if(workerData->cmdBufValid[cmdBufType]!=0){
        va("wait %s",label);
        Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[cmdBufType]);
        EnterCriticalSection(&s_criticalSectionDxDevice);
        Store_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[cmdBufType].commandList);
    }else{
        EnterCriticalSection(&s_criticalSectionDxDevice);
        GfxCmdBuf cmdBuf{};
        cmdBuf.device=DX(context);
        drawFunction(viewInfo,&cmdBuf);
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

void RB_DrawWaypoints(const GfxViewInfo *viewInfo,unsigned char renderTarget)
{
    if(viewInfo->isExtraCamera){
        return;
    }
    if(s_rbWaypointCount[viewInfo->localClientNum]<=0){
        return;
    }
    if(viewInfo->drawWaypointsPostBloom){
        RB_DrawWaypoints_Client(viewInfo->localClientNum,viewInfo);
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,viewInfo->input,0);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[renderTarget];
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[renderTarget].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[renderTarget].height;
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,renderTarget);
    R_BeginView(&gfxCmdBufSourceState,&viewInfo->sceneDef,&viewInfo->viewParms);
    gfxCmdBufSourceState.viewportIsDirty=true;
    gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
    gfxCmdBufSourceState.sceneViewport=viewInfo->sceneViewport;
    RB_DrawWaypoints_Client(viewInfo->localClientNum,viewInfo);
    R_ShutdownCmdBufState(&gfxCmdBufState);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

void R_SetFogFromServer(int localClientNum,float start,float r,float g,float b,float density,float heightDensity,float baseHeight,float fogColorScale,float sunFogColorR,float sunFogColorG,float sunFogColorB,float sunFogDirX,float sunFogDirY,float sunFogDirZ,float sunFogStartAng,float sunFogEndAng,float fogMaxOpacity)
{
    GfxFog *fog=&store_clientFogs[localClientNum].settings[1];
    fog->heightDensity=heightDensity;
    fog->baseHeight=baseHeight;
    fog->fogStart=start;
    fog->density=density;
    fog->color[0]=r;
    fog->color[1]=g;
    fog->color[2]=b;
    fog->color[3]=fogColorScale;
    fog->sunFogColor[0]=sunFogColorR;
    fog->sunFogColor[1]=sunFogColorG;
    fog->sunFogColor[2]=sunFogColorB;
    fog->sunFogColor[3]=fogMaxOpacity;
    fog->sunFogDir[0]=sunFogDirX;
    fog->sunFogDir[1]=sunFogDirY;
    fog->sunFogDir[2]=sunFogDirZ;
    fog->sunFogEndAng=sunFogEndAng;
    fog->sunFogStartAng=sunFogStartAng;
    fog->maxDensity=density*100.0f;
}

void R_SwitchFog(int localClientNum,int fogvar,int startTime,int transitionTime)
{
    GfxClientFog *clientFog=&store_clientFogs[localClientNum];
    clientFog->index=fogvar;
    if(clientFog->settings[2].density!=0.0f){
        clientFog->settings[3]=clientFog->settings[2];
    }else{
        transitionTime=0;
        clientFog->settings[3]=clientFog->settings[fogvar];
    }
    clientFog->settings[4]=clientFog->settings[fogvar];
    if(transitionTime!=0){
        clientFog->settings[4].startTime=startTime;
        clientFog->settings[4].finishTime=startTime+transitionTime;
    }else{
        clientFog->settings[4].startTime=0;
        clientFog->settings[4].finishTime=0;
    }
}

float R_GetBaseLodDist(const float *origin)
{
    float dx0=store_lodParms.origin[0]-origin[0];
    float dy0=store_lodParms.origin[1]-origin[1];
    float dz0=store_lodParms.origin[2]-origin[2];
    float minDist=sqrtf(dx0*dx0+dy0*dy0+dz0*dz0);
    unsigned int bits=store_lodParms.extracamLod.posValidBits;
    unsigned int idx=0;
    while(bits!=0){
        if((bits&1u)!=0){
            const float *pos=store_lodParms.extracamLod.pos[idx];
            float dx=pos[0]-origin[0];
            float dy=pos[1]-origin[1];
            float dz=pos[2]-origin[2];
            float dist=sqrtf(dy*dy+dx*dx+dz*dz);
            if(minDist-dist>=0.0f){
                minDist=dist;
            }
        }
        ++idx;
        bits>>=1;
    }
    return minDist;
}

void R_StaticModelCameraDistSort(unsigned short *list,float *dists,unsigned int count)
{
    if(count==0){
        return;
    }
    for(unsigned int i=0;i<count;++i){
        for(unsigned int j=i+1;j<count;++j){
            if(dists[j]>dists[i]){
                unsigned short tmpIdx=list[i];
                list[i]=list[j];
                list[j]=tmpIdx;
                float tmpDist=dists[i];
                dists[i]=dists[j];
                dists[j]=tmpDist;
            }
        }
    }
}

GfxStaticModelId R_GetStaticModelId(int smodelIndex,int lod)
{
    GfxStaticModelId id{};
    id.surfType=3;
    id.objectId=static_cast<unsigned short>(smodelIndex);
    const GfxStaticModelDrawInst *smodelDrawInsts=GfxWorld_smodelDrawInsts(store_world);
    const XModel *model=smodelDrawInsts[smodelIndex].model;
    if(model->numsurfs>0){
        unsigned short surfIndex=model->lodInfo[lod].surfIndex;
        unsigned short numsurfs=model->lodInfo[lod].numsurfs;
        const StoreXSurface *surfaces=&model->surfs[surfIndex];
        for(unsigned int i=0;i<numsurfs;++i){
            if((surfaces[i].flags&0x80u)!=0){
                id.surfType=4;
                break;
            }
        }
    }
    return id;
}

void R_SortAllStaticModelSurfacesCamera()
{
    if(Dvar_GetBool(r_sortDrawSurfsStaticModel)){
        R_SortDrawSurfs(scene.drawSurfs[1],scene.drawSurfCount[1]);
        R_SortDrawSurfs(scene.drawSurfs[4],scene.drawSurfCount[4]);
        R_SortDrawSurfs(scene.drawSurfs[17],scene.drawSurfCount[17]);
    }
    R_SortDrawSurfs(scene.drawSurfs[10],scene.drawSurfCount[10]);
    R_SortDrawSurfs(scene.drawSurfs[8],scene.drawSurfCount[8]);
    R_SortDrawSurfs(scene.drawSurfs[20],scene.drawSurfCount[20]);
    R_SortDrawSurfs(scene.drawSurfs[22],scene.drawSurfCount[22]);
}

void R_FixupSmodelCullOutDists()
{
    GfxWorld *world=store_world;
    if(world==nullptr){
        return;
    }
    unsigned int count=GfxWorld_smodelCount(world);
    for(unsigned int i=0;i<count;++i){
        GfxStaticModelDrawInst *inst=&GfxWorld_smodelDrawInsts(store_world)[i];
        float scale=inst->scale;
        if(scale<=1.0f){
            scale=1.0f;
        }
        float dist=XModelGetLodOutDist(inst->model);
        inst->cullDist=dist*scale;
    }
}

GfxImage *Image_Register_FastFile(const char *imageName,int imageTrack)
{
    (void)imageTrack;
    return static_cast<GfxImage *>(DB_FindXAssetHeader(8,imageName,true,-1));
}

GfxImage *Image_Register(const char *imageName,int imageTrack)
{
    return Image_Register_FastFile(imageName,imageTrack);
}

void R_QRCode_SetupBackendData(GfxQRCodeBackend *qrcodeBackend)
{
    for(int i=0;i<12;++i){
        float s=gQRCodeScaleFactors[i];
        qrcodeBackend->scale[i][0]=s;
        qrcodeBackend->scale[i][1]=s;
        qrcodeBackend->scale[i][2]=0.0f;
        qrcodeBackend->scale[i][3]=0.0f;
    }
}

// B0042: bytesPerPixel is ignored and 3-byte RGB stride (stride * 3) is hardcoded.
void R_ResampleImageDown1D(int oldSize,int newSize,int stride,int bytesPerPixel,const unsigned char *src,unsigned char *dst)
{
    (void)bytesPerPixel;
    if(newSize<=0){
        return;
    }
    float invOldSize=1.0f/static_cast<float>(oldSize);
    int step=stride*3;
    int accumWeight=newSize;
    for(int i=0;i<newSize;++i){
        int r=src[0]*accumWeight;
        int g=src[1]*accumWeight;
        int b=src[2]*accumWeight;
        src+=step;
        int rem=accumWeight-oldSize+newSize;
        while(rem<=0){
            r+=src[0]*newSize;
            g+=src[1]*newSize;
            b+=src[2]*newSize;
            src+=step;
            accumWeight+=newSize;
            rem+=newSize;
        }
        accumWeight+=newSize-oldSize;
        int lastWeight=newSize-accumWeight;
        r+=src[0]*lastWeight;
        g+=src[1]*lastWeight;
        b+=src[2]*lastWeight;
        dst[0]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(r)*invOldSize+0.5f));
        dst[1]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(g)*invOldSize+0.5f));
        dst[2]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(b)*invOldSize+0.5f));
        dst+=step;
    }
}

// B0042: bytesPerPixel is ignored (hardcodes 3-byte RGB stride), and duplicates the last source pixel into
// src[oldSize * stride * 3] (one stride past the end of the source row/column) before running the backward loop.
void R_UpsampleImage1D(int oldSize,int newSize,int stride,int bytesPerPixel,unsigned char *src,unsigned char *dst)
{
    (void)bytesPerPixel;
    float halfInvNewSize=0.5f/static_cast<float>(newSize);
    int step=stride*3;
    unsigned char *srcCur=src+static_cast<long long>((oldSize-1)*stride)*3;
    unsigned char *dstCur=dst+static_cast<long long>((newSize-1)*stride)*3;
    srcCur[step+0]=srcCur[0];
    srcCur[step+1]=srcCur[1];
    srcCur[step+2]=srcCur[2];
    int weight1=newSize-oldSize;
    int weight0=oldSize+newSize;
    int stepWeight=oldSize*2;
    for(int i=newSize-1;i>=0;--i){
        int r,g,b;
        if(srcCur>=src){
            r=srcCur[step+0]*weight1+srcCur[0]*weight0;
            g=srcCur[step+1]*weight1+srcCur[1]*weight0;
            b=srcCur[step+2]*weight1+srcCur[2]*weight0;
        }else{
            int wSum=weight0+weight1;
            r=src[0]*wSum;
            g=src[1]*wSum;
            b=src[2]*wSum;
        }
        dstCur[0]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(r)*halfInvNewSize+0.5f));
        dstCur[1]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(g)*halfInvNewSize+0.5f));
        dstCur[2]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(b)*halfInvNewSize+0.5f));
        dstCur-=step;
        weight0+=stepWeight;
        weight1-=stepWeight;
        if(weight1<0){
            weight0-=newSize*2;
            weight1+=newSize*2;
            srcCur-=step;
        }
    }
}

void R_ResampleImage(int oldWidth,int oldHeight,int newWidth,int newHeight,int bytesPerPixel,unsigned char *data)
{
    (void)bytesPerPixel;
    if(oldWidth>newWidth){
        unsigned char *src=data;
        unsigned char *dst=data;
        for(int y=0;y<oldHeight;++y){
            R_ResampleImageDown1D(oldWidth,newWidth,1,3,src,dst);
            src+=static_cast<long long>(oldWidth)*3;
            dst+=static_cast<long long>(newWidth)*3;
        }
    }else if(oldWidth<newWidth){
        unsigned char *src=data+static_cast<long long>((oldHeight-1)*oldWidth)*3;
        unsigned char *dst=data+static_cast<long long>((oldHeight-1)*newWidth)*3;
        for(int y=oldHeight-1;y>=0;--y){
            R_UpsampleImage1D(oldWidth,newWidth,1,3,src,dst);
            src-=static_cast<long long>(oldWidth)*3;
            dst-=static_cast<long long>(newWidth)*3;
        }
    }
    if(oldHeight>newHeight){
        unsigned char *col=data;
        for(int x=0;x<newWidth;++x){
            R_ResampleImageDown1D(oldHeight,newHeight,newWidth,3,col,col);
            col+=3;
        }
    }else if(oldHeight<newHeight){
        unsigned char *col=data+static_cast<long long>(newWidth-1)*3;
        for(int x=newWidth-1;x>=0;--x){
            R_UpsampleImage1D(oldHeight,newHeight,newWidth,3,col,col);
            col-=3;
        }
    }
}

// B0043: frontEndDataOut->codeMeshCount is not decremented if scene.drawSurfCount[region] overflows maxDrawSurfCount[region].
void R_AddCodeMeshDrawSurf(Material *material,unsigned short *indices,unsigned int indexCount,unsigned int argOffset,unsigned int argCount,const char *fxName,unsigned int region,bool enableDepthHack)
{
    (void)fxName;
    const MaterialTechniqueSet *techSet=material->techniqueSet;
    if(techSet->techniques[gfxDrawMethod.emissiveTechType]==nullptr){
        return;
    }
    if((material->gameFlags&2u)!=0){
        return;
    }
    GfxBackEndData *data=frontEndDataOut;
    int codeMeshIdx=__sync_fetch_and_add(GfxBackEndData_codeMeshCount(data),1);
    if(static_cast<unsigned int>(codeMeshIdx)>=0x800u){
        return;
    }
    FxCodeMeshData *codeMesh=&GfxBackEndData_codeMeshes(data)[codeMeshIdx];
    codeMesh->triCount=indexCount/3u;
    codeMesh->indices=indices;
    codeMesh->argCount=static_cast<unsigned short>(argCount);
    codeMesh->argOffset=static_cast<unsigned short>(argOffset);
    unsigned int finalRegion;
    if(enableDepthHack){
        finalRegion=(region==24u)?27u:region;
    }else{
        unsigned char sortKey=material->sortKey;
        finalRegion=region+(sortKey==24u?2u:0u)+(sortKey==48u?1u:0u);
    }
    int surfIdx=__sync_fetch_and_add(&scene.drawSurfCount[finalRegion],1);
    if(surfIdx>=scene.maxDrawSurfCount[finalRegion]){
        __sync_fetch_and_sub(&scene.drawSurfCount[finalRegion],1);
        return;
    }
    unsigned long long *drawSurf=&scene.drawSurfs[finalRegion][surfIdx];
    if(drawSurf==nullptr){
        return;
    }
    unsigned long long val=material->drawSurf;
    val=(val&~0xFFFFULL)|static_cast<unsigned short>(codeMeshIdx);
    val=(val&0xFFBFFFFFFE00FFFFULL)|((static_cast<unsigned long long>(enableDepthHack?1u:0u)|0xB000000000ULL)<<16);
    *drawSurf=val;
}

// B0043: frontEndDataOut->codeMeshCount is not decremented if scene.drawSurfCount[region] overflows maxDrawSurfCount[region].
void R_AddCodeMeshDrawSurf_UseIndices(Material *material,unsigned short *indices,unsigned int indexCount,unsigned int argOffset,unsigned int argCount,const char *fxName,unsigned int region,bool enableDepthHack,bool superflare)
{
    (void)argOffset;
    (void)argCount;
    (void)fxName;
    (void)region;
    const MaterialTechniqueSet *techSet=material->techniqueSet;
    if(techSet->techniques[gfxDrawMethod.emissiveTechType]==nullptr){
        return;
    }
    if((material->gameFlags&2u)!=0){
        return;
    }
    GfxBackEndData *data=frontEndDataOut;
    int codeMeshIdx=__sync_fetch_and_add(GfxBackEndData_codeMeshCount(data),1);
    if(static_cast<unsigned int>(codeMeshIdx)>=0x800u){
        return;
    }
    FxCodeMeshData *codeMesh=&GfxBackEndData_codeMeshes(data)[codeMeshIdx];
    codeMesh->indices=indices;
    codeMesh->triCount=indexCount/3u;
    codeMesh->argOffset=0;
    codeMesh->argCount=0;
    unsigned int finalRegion;
    if(enableDepthHack){
        finalRegion=27u;
    }else if(superflare&&Dvar_GetInt(r_superflare_drawlist)!=0){
        finalRegion=28u;
    }else{
        unsigned char sortKey=material->sortKey;
        finalRegion=(sortKey==24u?26u:24u)+(sortKey==48u?1u:0u);
    }
    int surfIdx=__sync_fetch_and_add(&scene.drawSurfCount[finalRegion],1);
    if(surfIdx>=scene.maxDrawSurfCount[finalRegion]){
        __sync_fetch_and_sub(&scene.drawSurfCount[finalRegion],1);
        return;
    }
    unsigned long long *drawSurf=&scene.drawSurfs[finalRegion][surfIdx];
    if(drawSurf==nullptr){
        return;
    }
    unsigned long long val=material->drawSurf;
    val=(val&~0xFFFFULL)|static_cast<unsigned short>(codeMeshIdx);
    val=(val&0xFFBFFFFFFE00FFFFULL)|((static_cast<unsigned long long>(enableDepthHack?1u:0u)|0xB000000000ULL)<<16);
    *drawSurf=val;
}

// B0043: frontEndDataOut->codeMeshCount is not decremented if scene.drawSurfCount[15] overflows maxDrawSurfCount[15].
FxCodeMeshData *R_AddGlassDrawSurf(Material *material,unsigned short *indices,unsigned int indexCount,unsigned long long **retDrawSurf)
{
    GfxBackEndData *data=frontEndDataOut;
    int codeMeshIdx=__sync_fetch_and_add(GfxBackEndData_codeMeshCount(data),1);
    if(static_cast<unsigned int>(codeMeshIdx)>=0x800u){
        *retDrawSurf=nullptr;
        return nullptr;
    }
    FxCodeMeshData *codeMesh=&GfxBackEndData_codeMeshes(data)[codeMeshIdx];
    codeMesh->indices=indices;
    codeMesh->triCount=indexCount/3u;
    int surfIdx=__sync_fetch_and_add(&scene.drawSurfCount[15],1);
    if(surfIdx>=scene.maxDrawSurfCount[15]){
        __sync_fetch_and_sub(&scene.drawSurfCount[15],1);
        codeMesh->argOffset=0;
        codeMesh->argCount=0;
        codeMesh->lightingInfo.lightingHandle=0;
        *retDrawSurf=nullptr;
        return nullptr;
    }
    codeMesh->argOffset=0;
    codeMesh->argCount=0;
    codeMesh->lightingInfo.lightingHandle=0;
    unsigned long long *drawSurf=&scene.drawSurfs[15][surfIdx];
    if(drawSurf==nullptr){
        *retDrawSurf=nullptr;
        return nullptr;
    }
    unsigned long long val=material->drawSurf;
    val=(val&~0xFFFFULL)|static_cast<unsigned short>(codeMeshIdx);
    val=(val&0xFEFFFFFFFFFFFFFFULL)|0x02FFF0003E000000ULL;
    *drawSurf=val;
    *retDrawSurf=drawSurf;
    return codeMesh;
}

bool R_AddParticleCloudDrawSurf(unsigned int cloudIndex,Material *material)
{
    const MaterialTechniqueSet *techSet=material->techniqueSet;
    if(techSet->techniques[gfxDrawMethod.emissiveTechType]==nullptr){
        return false;
    }
    unsigned char sortKey=material->sortKey;
    unsigned int region=(sortKey==24u?26u:24u)+(sortKey==48u?1u:0u);
    int surfIdx=__sync_fetch_and_add(&scene.drawSurfCount[region],1);
    if(surfIdx>=scene.maxDrawSurfCount[region]){
        __sync_fetch_and_sub(&scene.drawSurfCount[region],1);
        return false;
    }
    unsigned long long *drawSurf=&scene.drawSurfs[region][surfIdx];
    if(drawSurf==nullptr){
        return false;
    }
    unsigned long long val=material->drawSurf;
    val=(val&~0xFFFFULL)|static_cast<unsigned short>(cloudIndex);
    val=(val&0xFFDFFFFFFFFFFFFFULL)|0x00D0000000000000ULL;
    *drawSurf=val;
    return true;
}

void R_SortDrawSurfs(unsigned long long *drawSurfList,int surfCount)
{
    if(surfCount<2){
        return;
    }
    unsigned long long *loStack[30];
    unsigned long long *hiStack[30];
    int stackPos=0;
    unsigned long long *lo=drawSurfList;
    unsigned long long *hi=drawSurfList+(surfCount-1);
    for(;;){
        int size=static_cast<int>(hi-lo)+1;
        if(size<=8){
            while(hi>lo){
                unsigned long long maxVal=*lo;
                unsigned long long *maxPtr=lo;
                for(unsigned long long *p=lo+1;p<=hi;++p){
                    unsigned long long v=*p;
                    if(maxVal<v){
                        maxPtr=p;
                        maxVal=v;
                    }
                }
                unsigned long long tmp=*maxPtr;
                *maxPtr=*hi;
                *hi=tmp;
                --hi;
            }
        }else{
            int mid=size/2;
            unsigned long long pivot=lo[mid];
            lo[mid]=*lo;
            *lo=pivot;
            unsigned long long *i=lo;
            unsigned long long *j=hi+1;
            for(;;){
                do{
                    ++i;
                }while(i<=hi&&*i<=pivot);
                unsigned long long vJ;
                do{
                    vJ=*(j-1);
                    --j;
                }while(lo<j&&pivot<=vJ);
                if(j<i){
                    break;
                }
                unsigned long long tmp=*i;
                *i=vJ;
                *j=tmp;
            }
            unsigned long long tmp=*lo;
            *lo=*j;
            *j=tmp;
            long long leftBytes=((reinterpret_cast<char *>(j)-reinterpret_cast<char *>(lo))-8)&~7LL;
            long long rightBytes=(reinterpret_cast<char *>(hi)-reinterpret_cast<char *>(i))&~7LL;
            if(leftBytes>=rightBytes){
                if(lo<=j){
                    loStack[stackPos]=lo;
                    hiStack[stackPos]=j-1;
                    ++stackPos;
                }
                if(i<hi){
                    lo=i;
                    continue;
                }
            }else{
                if(i<hi){
                    loStack[stackPos]=i;
                    hiStack[stackPos]=hi;
                    ++stackPos;
                }
                hi=j-1;
                if(lo<hi){
                    continue;
                }
            }
        }
        --stackPos;
        if(stackPos<0){
            break;
        }
        lo=loStack[stackPos];
        hi=hiStack[stackPos];
    }
}

int r_draw_depthCallback(jqBatch *batch)
{
    const jqWorkerCmd *workerCmd=nullptr;
    memcpy(&workerCmd,&batch->ParamData[0],sizeof(workerCmd));
    DrawDepthWorkerCmd *cmd=(workerCmd->dataSize>0xd0u)?static_cast<DrawDepthWorkerCmd *>(batch->Input):reinterpret_cast<DrawDepthWorkerCmd *>(&batch->ParamData[3]);
    unsigned int cmdBufType=cmd->cmdBufType;
    const GfxViewInfo *viewInfo=cmd->viewInfo;
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmdBufType];
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(void *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(void *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(void *,unsigned int),4u);
    switch(cmdBufType){
    case 26u:
    case 27u:
        R_DrawSunShadowMap(viewInfo,cmdBufType-26u,cmdBuf);
        break;
    case 28u:
    case 29u:
    case 30u:
    case 31u:
        R_DrawSpotShadowMap(viewInfo,cmdBufType-28u,cmdBuf);
        break;
    case 32u:
        R_DepthPrepass(viewInfo,cmdBuf);
        break;
    default:
        break;
    }
    ID3D11DeviceContext *ctx=DX(cmdBuf)[cmdBuf->viewIndex].context[cmdBuf->deviceIndex];
    void **listSlot=&DX(cmdBuf)[cmdBuf->viewIndex].list[cmdBuf->deviceIndex];
    T6_COM_CALL(ctx,114,int(WINAPI *)(void *,int,void **),0,listSlot);
    const jqWorkerCmd *workerCmdAfter=nullptr;
    memcpy(&workerCmdAfter,&batch->ParamData[0],sizeof(workerCmdAfter));
    if(workerCmdAfter->dataSize>0xd0u){
        jqFreeBatchData(batch->Input);
    }
    return 0;
}

int R_CullBoxLeaf(const float *mins,const float *maxs,const DpvsClipPlanes *clip)
{
    unsigned int count=clip->count;
    for(unsigned int i=0;i<count;++i){
        const float *c=clip->planes[i].coeffs;
        float x=(c[0]<0.0f)?mins[0]:maxs[0];
        float y=(c[1]<0.0f)?mins[1]:maxs[1];
        float z=(c[2]<0.0f)?mins[2]:maxs[2];
        if(c[3]+c[0]*x+c[1]*y+c[2]*z<=0.0f){
            return 1;
        }
    }
    return 0;
}

struct SpotShadowDrawData {
    const GfxSpotShadow *spotShadow;
    const GfxDrawSurfListInfo *drawList;
};

void R_DrawSpotShadowMapCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo)
{
    (void)viewInfo;
    const SpotShadowDrawData *data=static_cast<const SpotShadowDrawData *>(userData);
    StoreCmdBufContext ctx=*context;
    R_SetRenderTarget(&ctx,data->spotShadow->renderTargetId);
    if(data->spotShadow->clearScreen!=0){
        GfxCmdBufState *state=context->state;
        unsigned char rtId=state->renderTargetId;
        ID3D11DeviceContext *dev=state->prim.device;
        if(store_renderTargets[rtId].colorView!=nullptr){
            static const float shadowmapClearColor[4]={0.0f,0.0f,0.0f,0.0f};
            T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[rtId].colorView,shadowmapClearColor);
            rtId=state->renderTargetId;
        }
        T6_COM_CALL(dev,53,void(WINAPI *)(void *,void *,unsigned int,float,unsigned char),store_renderTargets[rtId].depthView,1u,0.0f,0);
    }
    StoreCmdBufContext drawCtx=*context;
    R_DrawSurfsDepthOnly(&drawCtx,data->drawList);
}

void R_DrawSpotShadowMap(const GfxViewInfo *viewInfo,unsigned int spotShadowIndex,GfxCmdBuf *cmdBuf)
{
    GfxCmdBufSourceState source{};
    R_InitCmdBufSourceState(&source,viewInfo->input,0);
    const GfxBackEndData *data=viewInfo->input->data;
    const GfxSpotShadow *spotShadow=&GfxBackEndData_spotShadows(data)[spotShadowIndex];
    const GfxDrawSurfListInfo *drawList=&viewInfo->drawList[spotShadowIndex+25u];
    unsigned char rtId=spotShadow->renderTargetId;
    source.viewportBehavior=s_viewportBehaviorForRenderTarget[rtId];
    source.renderTargetWidth=store_renderTargets[rtId].width;
    source.renderTargetHeight=store_renderTargets[rtId].height;
    float scale=Dvar_GetFloat(sm_polygonOffsetScale);
    int bias=Dvar_GetInt(sm_polygonOffsetBias);
    float biasVal=static_cast<float>(bias)*0.25f;
    if(source.input.consts[16][0]!=biasVal||source.input.consts[16][1]!=scale||source.input.consts[16][2]!=0.0f||source.input.consts[16][3]!=0.0f){
        ++source.constVersions[16];
        source.input.consts[16][0]=biasVal;
        source.input.consts[16][1]=scale;
        source.input.consts[16][2]=0.0f;
        source.input.consts[16][3]=0.0f;
    }
    source.sceneViewport.x=spotShadow->viewport.x;
    source.sceneViewport.y=spotShadow->viewport.y;
    source.sceneViewport.width=spotShadow->viewport.width;
    source.sceneViewport.height=spotShadow->viewport.height;
    source.viewMode=VIEW_MODE_NONE;
    source.viewportIsDirty=true;
    SpotShadowDrawData cbData{spotShadow,drawList};
    R_DrawCall(R_DrawSpotShadowMapCallback,&cbData,&source,viewInfo,&spotShadow->shadowViewParms,cmdBuf);
}

SunFlareDynamic *SunFlareDynamic_ctor(SunFlareDynamic *self)
{
    self->flareIntensity=0.0f;
    self->sunVisibilityAdjust=0.0f;
    self->currentBlind=0.0f;
    self->currentGlare=0.0f;
    self->lastTime=0;
    self->lastVisibility=0.0f;
    self->lastDot=0.0f;
    self->occlusionQueryHandle=0xFFFFu;
    return self;
}

void RB_SunBillboard(float widthInClipSpace,float heightInClipSpace,unsigned int color)
{
    unsigned short baseVert=static_cast<unsigned short>(tess.vertexCount);
    const GfxViewParms *vp=gfxCmdBufSourceState.viewParms3D;
    const sunflare_t *sun=GfxWorld_sun(store_world);
    float sx=sun->sunFxPosition[0];
    float sy=sun->sunFxPosition[1];
    float sz=sun->sunFxPosition[2];
    float cx=sy*vp->viewProjectionMatrix.m[1][0]+sx*vp->viewProjectionMatrix.m[0][0]+sz*vp->viewProjectionMatrix.m[2][0];
    float cy=sx*vp->viewProjectionMatrix.m[0][1]+sy*vp->viewProjectionMatrix.m[1][1]+sz*vp->viewProjectionMatrix.m[2][1];
    float cz=sx*vp->viewProjectionMatrix.m[0][2]+sy*vp->viewProjectionMatrix.m[1][2]+sz*vp->viewProjectionMatrix.m[2][2];
    float cw=sx*vp->viewProjectionMatrix.m[0][3]+sy*vp->viewProjectionMatrix.m[1][3]+sz*vp->viewProjectionMatrix.m[2][3];
    int idx=tess.indexCount;
    tess.indices[idx+0]=static_cast<unsigned short>(baseVert+3u);
    tess.indices[idx+1]=baseVert;
    tess.indices[idx+2]=static_cast<unsigned short>(baseVert+2u);
    tess.indices[idx+3]=static_cast<unsigned short>(baseVert+2u);
    tess.indices[idx+4]=baseVert;
    tess.indices[idx+5]=static_cast<unsigned short>(baseVert+1u);
    tess.indexCount+=6;
    GfxVertex *v=&tess.verts[baseVert];
    v[0].normal=0x3FFE7F7Fu;
    v[0].texCoord[0]=0.0f;
    v[0].texCoord[1]=0.0f;
    v[0].color=color;
    v[1].normal=0x3FFE7F7Fu;
    v[1].texCoord[0]=1.0f;
    v[1].texCoord[1]=0.0f;
    v[1].color=color;
    v[2].normal=0x3FFE7F7Fu;
    v[2].texCoord[0]=1.0f;
    v[2].texCoord[1]=1.0f;
    v[2].color=color;
    v[3].normal=0x3FFE7F7Fu;
    v[3].texCoord[0]=0.0f;
    v[3].texCoord[1]=1.0f;
    v[3].color=color;
    tess.vertexCount+=4;
    float dz=cw*0.00050000002f;
    float dx=cw*widthInClipSpace;
    float dy=cw*heightInClipSpace;
    for(int i=0;i<4;++i){
        v[i].xyzw[0]=cx;
        v[i].xyzw[1]=cy;
        v[i].xyzw[2]=cz;
        v[i].xyzw[3]=cw;
    }
    v[0].xyzw[0]+=dx;
    v[0].xyzw[1]+=dy;
    v[0].xyzw[2]+=dz;
    v[1].xyzw[0]+=dx;
    v[1].xyzw[1]-=dy;
    v[1].xyzw[2]+=dz;
    v[2].xyzw[0]-=dx;
    v[2].xyzw[1]-=dy;
    v[2].xyzw[2]+=dz;
    v[3].xyzw[0]-=dx;
    v[3].xyzw[1]+=dy;
    v[3].xyzw[2]+=dz;
}

static inline float Store_UpdateOverTime(float current,float goal,int fadeInTime,int fadeOutTime,int frameTime)
{
    if(frameTime==0){
        return goal;
    }
    if(current<goal){
        if(fadeInTime<=0){
            return goal;
        }
        current+=static_cast<float>(frameTime)/static_cast<float>(fadeInTime);
        if(current<=goal){
            return current;
        }
        return goal;
    }
    if(current>goal){
        if(fadeOutTime<=0){
            return goal;
        }
        current-=static_cast<float>(frameTime)/static_cast<float>(fadeOutTime);
        if(current>=goal){
            return current;
        }
    }
    return goal;
}

void RB_DrawSunFlare(float *colorTint,SunFlareDynamic *sunFlare,int frameTime)
{
    if(colorTint[0]==0.0f&&colorTint[1]==0.0f&&colorTint[2]==0.0f){
        colorTint[0]=1.0f;
        colorTint[1]=1.0f;
        colorTint[2]=1.0f;
    }
    if(DX(nvStereoActivated)){
        return;
    }
    const sunflare_t *sun=GfxWorld_sun(store_world);
    if(sun->flareMaterial==nullptr){
        return;
    }
    float dot=sunFlare->lastDot;
    float minDot=sun->flareMinDot;
    if(dot<=minDot){
        return;
    }
    float maxDot=sun->flareMaxDot;
    float lerp=(dot>=maxDot)?1.0f:((dot-minDot)/(maxDot-minDot));
    float size=lerp*sun->flareMaxSize+sun->flareMinSize;
    float maxAlpha=lerp*sun->flareMaxAlpha;
    float intensity=Store_UpdateOverTime(sunFlare->flareIntensity,sunFlare->lastVisibility,sun->flareFadeInTime,sun->flareFadeOutTime,frameTime);
    sunFlare->flareIntensity=intensity;
    float alpha=intensity*maxAlpha*sunFlare->sunVisibilityAdjust;
    RB_SetTessTechnique(GfxWorld_sun(store_world)->flareMaterial,2);
    unsigned int b=static_cast<unsigned char>(Store_FloorToInt(alpha*colorTint[2]*255.0f+0.5f));
    unsigned int g=static_cast<unsigned char>(Store_FloorToInt(alpha*colorTint[1]*255.0f+0.5f));
    unsigned int r=static_cast<unsigned char>(Store_FloorToInt(alpha*colorTint[0]*255.0f+0.5f));
    unsigned int color=0xFF000000u|(b<<16)|(g<<8)|r;
    RB_SetIdentity();
    RB_SunBillboard(size*0.0015625f,size*0.0020833334f,color);
}

void RB_CalcSunBlind(SunFlareDynamic *sunFlare,int frameTime,float *blind,float *glare)
{
    const sunflare_t *sun=GfxWorld_sun(store_world);
    const GfxViewParms *vp=gfxCmdBufSourceState.viewParms3D;
    float dot=sun->sunFxPosition[1]*vp->axis[0][1]+sun->sunFxPosition[0]*vp->axis[0][0]+sun->sunFxPosition[2]*vp->axis[0][2];
    float blindVal=0.0f;
    if(sun->blindMaxDarken>0.0f){
        float lerp=0.0f;
        if(dot>sun->blindMinDot){
            lerp=(dot>=sun->blindMaxDot)?1.0f:((dot-sun->blindMinDot)/(sun->blindMaxDot-sun->blindMinDot));
        }
        float goal=lerp*(sunFlare->lastVisibility*sunFlare->sunVisibilityAdjust);
        float cur=Store_UpdateOverTime(sunFlare->currentBlind,goal,sun->blindFadeInTime,sun->blindFadeOutTime,frameTime);
        sunFlare->currentBlind=cur;
        blindVal=cur*GfxWorld_sun(store_world)->blindMaxDarken;
    }
    *blind=blindVal;
    sun=GfxWorld_sun(store_world);
    float glareVal=0.0f;
    if(sun->glareMaxLighten>0.0f){
        float lerp=0.0f;
        if(dot>sun->glareMinDot){
            lerp=(dot>=sun->glareMaxDot)?1.0f:((dot-sun->glareMinDot)/(sun->glareMaxDot-sun->glareMinDot));
        }
        float goal=lerp*(sunFlare->lastVisibility*sunFlare->sunVisibilityAdjust);
        float cur=Store_UpdateOverTime(sunFlare->currentGlare,goal,sun->glareFadeInTime,sun->glareFadeOutTime,frameTime);
        sunFlare->currentGlare=cur;
        glareVal=cur*GfxWorld_sun(store_world)->glareMaxLighten;
    }
    *glare=glareVal;
}

void R_DepthPrepassCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo)
{
    (void)userData;
    bool full=Dvar_GetBool(r_fullPrepass);
    StoreCmdBufContext rtCtx=*context;
    R_SetRenderTarget(&rtCtx,5);
    const int *lists=full?prepassDrawLists:partialPrepassDrawLists;
    int count=full?8:5;
    for(int i=0;i<count;++i){
        GfxDrawSurfListInfo info=viewInfo->drawList[lists[i]];
        if(info.drawSurfCount!=0){
            info.baseTechType=0;
            if(info.occlusionReportsMode==2){
                info.occlusionReportsMode=1;
            }
            StoreCmdBufContext drawCtx=*context;
            R_DrawSurfsDepthOnly(&drawCtx,&info);
        }
    }
}

void R_DepthPrepass(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf)
{
    GfxCmdBufSourceState source{};
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    unsigned char rtId=viewInfo->sceneComposition.mainSceneMSAA;
    source.viewportBehavior=s_viewportBehaviorForRenderTarget[rtId];
    source.renderTargetWidth=store_renderTargets[rtId].width;
    source.renderTargetHeight=store_renderTargets[rtId].height;
    source.sceneViewport=viewInfo->sceneViewport;
    source.viewMode=VIEW_MODE_NONE;
    source.viewportIsDirty=true;
    R_DrawCall(R_DepthPrepassCallback,nullptr,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

int RB_GaussianFilterPoints1D(float pixels,int srcRes,int dstRes,int tapLimit,float *tapOffsets,float *tapWeights)
{
    float srcResF=static_cast<float>(srcRes);
    int scaleRatio=Store_FloorToInt(srcResF/static_cast<float>(dstRes)+0.5f);
    float baseOffset=((scaleRatio&1)!=0)?0.0f:0.5f;
    float gaussianExp=-0.5f/(pixels*pixels);
    float totalWeight=0.0f;
    if(tapLimit>0){
        for(int i=0;i<tapLimit;++i){
            float off0=static_cast<float>(i*2)+baseOffset;
            float off1=static_cast<float>(i*2+1)+baseOffset;
            float w0=expf(off0*gaussianExp*off0);
            float w1=expf(off1*gaussianExp*off1);
            if(i==0&&baseOffset==0.0f){
                w0*=0.5f;
            }
            float wSum=w1+w0;
            tapWeights[i]=wSum;
            if(wSum==0.0f){
                tapOffsets[i]=((off1+off0)*0.5f)/srcResF;
            }else{
                tapOffsets[i]=(w1*off1+w0*off0)/(wSum*srcResF);
            }
            totalWeight+=tapWeights[i];
        }
        if(totalWeight>0.00100000005f){
            float scale=0.5f/totalWeight;
            int activeTaps=tapLimit;
            for(int i=tapLimit-1;i>=0;--i){
                float w=scale*tapWeights[i];
                tapWeights[i]=w;
                if(w<0.00999999978f){
                    activeTaps=i+1;
                }
            }
            return activeTaps;
        }
    }
    tapWeights[0]=0.5f;
    return 1;
}

void RB_GenerateGaussianFilter2D(float radius,int srcWidth,int srcHeight,int dstWidth,int dstHeight,GfxImageFilterPass *filterPass)
{
    float tapOffsetsX[2];
    float tapWeightsX[2];
    float tapOffsetsY[2];
    float tapWeightsY[2];
    RB_GaussianFilterPoints1D(radius,srcWidth,dstWidth,2,tapOffsetsX,tapWeightsX);
    RB_GaussianFilterPoints1D(radius,srcHeight,dstHeight,2,tapOffsetsY,tapWeightsY);
    float ox0=tapOffsetsX[0];
    float ox1=tapOffsetsX[1];
    float wx0=tapWeightsX[0];
    float wx1=tapWeightsX[1];
    for(int j=0;j<2;++j){
        float oy=tapOffsetsY[j];
        float wy=tapWeightsY[j];
        int base=j*4;
        filterPass->tapOffsetsAndWeights[base+0][0]=-ox0;
        filterPass->tapOffsetsAndWeights[base+0][1]=oy;
        filterPass->tapOffsetsAndWeights[base+0][2]=0.0f;
        filterPass->tapOffsetsAndWeights[base+0][3]=wy*wx0;
        filterPass->tapOffsetsAndWeights[base+1][0]=ox0;
        filterPass->tapOffsetsAndWeights[base+1][1]=oy;
        filterPass->tapOffsetsAndWeights[base+1][2]=0.0f;
        filterPass->tapOffsetsAndWeights[base+1][3]=wy*wx0;
        filterPass->tapOffsetsAndWeights[base+2][0]=-ox1;
        filterPass->tapOffsetsAndWeights[base+2][1]=oy;
        filterPass->tapOffsetsAndWeights[base+2][2]=0.0f;
        filterPass->tapOffsetsAndWeights[base+2][3]=wy*wx1;
        filterPass->tapOffsetsAndWeights[base+3][0]=ox1;
        filterPass->tapOffsetsAndWeights[base+3][1]=oy;
        filterPass->tapOffsetsAndWeights[base+3][2]=0.0f;
        filterPass->tapOffsetsAndWeights[base+3][3]=wy*wx1;
    }
    filterPass->material=store_symmetricFilterMaterial[7];
    filterPass->srcWidth=1.0f;
    filterPass->srcHeight=1.0f;
    filterPass->dstWidth=dstWidth;
    filterPass->dstHeight=dstHeight;
    filterPass->tapHalfCount=8;
}

void RB_FilterImage(GfxImageFilter *filter)
{
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    for(int passIdx=0;passIdx<filter->passCount;++passIdx){
        if(passIdx==0){
            gfxCmdBufSourceState.input.codeImages[8]=filter->sourceImage;
        }else{
            gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[10-(passIdx&1)].image;
        }
        unsigned char dstTarget=(passIdx==filter->passCount-1)?filter->finalTarget:static_cast<unsigned char>(9+(passIdx&1));
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[dstTarget];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[dstTarget].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[dstTarget].height;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,dstTarget);
        if(DX(gpuCount)>=2&&(*reinterpret_cast<unsigned char *>(&store_renderTargets[dstTarget].tail)==0)){
            float zeroColor[4]={0.0f,0.0f,0.0f,0.0f};
            ID3D11DeviceContext *dev=gfxCmdBufContext.state->prim.device;
            T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[dstTarget].colorView,zeroColor);
            (*reinterpret_cast<unsigned char *>(&store_renderTargets[dstTarget].tail)=1);
        }
        const GfxImageFilterPass *pass=&filter->passes[passIdx];
        for(int k=0;k<8;++k){
            int constIdx=26+k;
            gfxCmdBufSourceState.input.consts[constIdx][0]=pass->tapOffsetsAndWeights[k][0];
            gfxCmdBufSourceState.input.consts[constIdx][1]=pass->tapOffsetsAndWeights[k][1];
            gfxCmdBufSourceState.input.consts[constIdx][2]=pass->tapOffsetsAndWeights[k][2];
            gfxCmdBufSourceState.input.consts[constIdx][3]=pass->tapOffsetsAndWeights[k][3];
            ++gfxCmdBufSourceState.constVersions[constIdx];
        }
        float w=static_cast<float>(pass->dstWidth);
        float h=static_cast<float>(pass->dstHeight);
        R_Set2D(&gfxCmdBufSourceState);
        RB_DrawStretchPic(pass->material,0.0f,0.0f,w,h,0.0f,0.0f,pass->srcWidth,pass->srcHeight,0xFFFFFFFFu);
        RB_EndTessSurface();
    }
}

void RB_GaussianFilterImage(float radius,unsigned char srcRenderTargetId,unsigned char dstRenderTargetId)
{
    (void)dstRenderTargetId;
    GfxImageFilter filter{};
    filter.finalTarget=13;
    float radiusY=static_cast<float>(static_cast<int>(vidConfig.sceneHeight))*radius*0.0020833334f;
    float radiusX=radiusY*vidConfig.aspectRatioScenePixel;
    int dstWidth=store_renderTargets[13].width;
    int dstHeight=store_renderTargets[13].height;
    int srcWidth=store_renderTargets[srcRenderTargetId].width;
    int srcHeight=store_renderTargets[srcRenderTargetId].height;
    filter.sourceImage=store_renderTargets[srcRenderTargetId].image;
    filter.passCount=RB_GenerateGaussianFilterChain(radiusX,radiusY,srcWidth,srcHeight,dstWidth,dstHeight,32,filter.passes);
    if(filter.passCount!=0){
        RB_FilterImage(&filter);
    }
}

struct SunShadowDrawData {
    const GfxSunShadowPartition *partition;
    const GfxDrawSurfListInfo *drawList;
};

void R_DrawSunShadowMapCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo)
{
    (void)viewInfo;
    const SunShadowDrawData *data=static_cast<const SunShadowDrawData *>(userData);
    StoreCmdBufContext rtCtx=*context;
    R_SetRenderTarget(&rtCtx,15);
    GfxCmdBufState *state=context->state;
    if(data->partition->partitionIndex==0){
        unsigned char rtId=state->renderTargetId;
        ID3D11DeviceContext *dev=state->prim.device;
        if(store_renderTargets[rtId].colorView!=nullptr){
            static const float shadowmapClearColor[4]={0.0f,0.0f,0.0f,0.0f};
            T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[rtId].colorView,shadowmapClearColor);
            rtId=state->renderTargetId;
        }
        T6_COM_CALL(dev,53,void(WINAPI *)(void *,void *,unsigned int,float,unsigned char),store_renderTargets[rtId].depthView,1u,0.0f,0);
    }
    state->scissorEnabled=1;
    int left=data->partition->viewport.x;
    int top=static_cast<int>(DX(sunShadowPartition))*data->partition->partitionIndex+data->partition->viewport.y;
    D3D11_RECT rect{left,top,left+data->partition->viewport.width,top+data->partition->viewport.height};
    T6_COM_CALL(state->prim.device,45,void(WINAPI *)(void *,unsigned int,const D3D11_RECT *),1u,&rect);
    StoreCmdBufContext drawCtx=*context;
    R_DrawSurfsDepthOnly(&drawCtx,data->drawList);
    state->scissorEnabled=0;
    D3D11_RECT fullRect{0,0,8192,8192};
    T6_COM_CALL(state->prim.device,45,void(WINAPI *)(void *,unsigned int,const D3D11_RECT *),1u,&fullRect);
}

void R_DrawSunShadowMap(const GfxViewInfo *viewInfo,unsigned int partitionIndex,GfxCmdBuf *cmdBuf)
{
    GfxCmdBufSourceState source{};
    R_InitCmdBufSourceState(&source,viewInfo->input,0);
    const GfxBackEndData *data=viewInfo->input->data;
    const GfxSunShadowPartition *partition=&GfxBackEndData_sunShadowPartitions(data)[partitionIndex];
    const GfxDrawSurfListInfo *drawList=&viewInfo->drawList[partitionIndex+23u];
    source.viewportBehavior=0;
    source.renderTargetWidth=store_renderTargets[15].width;
    source.renderTargetHeight=store_renderTargets[15].height;
    float proj22=partition->shadowViewParms.projectionMatrix.m[2][2];
    float scale=Dvar_GetFloat(sm_polygonOffsetScale);
    int bias=Dvar_GetInt(sm_polygonOffsetBias);
    float biasVal=static_cast<float>(bias)*0.25f*proj22;
    if(source.input.consts[16][0]!=biasVal||source.input.consts[16][1]!=scale||source.input.consts[16][2]!=0.0f||source.input.consts[16][3]!=0.0f){
        ++source.constVersions[16];
        source.input.consts[16][0]=biasVal;
        source.input.consts[16][1]=scale;
        source.input.consts[16][2]=0.0f;
        source.input.consts[16][3]=0.0f;
    }
    int partSize=DX(sunShadowPartition);
    source.sceneViewport.x=0;
    source.sceneViewport.y=partSize*static_cast<int>(partitionIndex);
    source.sceneViewport.width=partSize;
    source.sceneViewport.height=partSize;
    source.viewMode=VIEW_MODE_NONE;
    source.viewportIsDirty=true;
    SunShadowDrawData cbData{partition,drawList};
    R_DrawCall(R_DrawSunShadowMapCallback,&cbData,&source,viewInfo,&partition->shadowViewParms,cmdBuf);
}

#include <stdlib.h>
#include "gfx_d3d/r_image_prog.h"
#include "gfx_d3d/r_image_memory.h"
#include "gfx_d3d/r_render_target_create.h"
#include "ui/ui.h"
#include "win32/win_shared.h"
#ifdef _MSC_VER
#define T6_DLLIMPORT __declspec(dllimport)
#else
#define T6_DLLIMPORT
#endif

extern const dvar_t *r_clearColor;
extern const dvar_t *r_clearColor2;
extern const dvar_t *r_viewportBackingColor;
extern const dvar_t *r_shaderWarmingPerFrame;
extern const dvar_t *r_warmShaders;
extern const dvar_t *r_aspectRatio;
extern const dvar_t *r_aspectRatioWindow;
extern const dvar_t *com_wideScreen;
extern const dvar_t *r_monitor;
extern const dvar_t *r_currentMonitor;
extern const dvar_t *r_mode;
extern const dvar_t *r_defaultMode;
extern const dvar_t *r_fullscreen;
extern const dvar_t *r_aaSamples;
extern const dvar_t *r_brightness;
extern const dvar_t *r_ignorehwgamma;
extern GfxCmdBufInput gfxCmdBufInput;
extern GfxMeshData g_codeMesh[2];
extern GfxBackEndData s_backEndData[2];
extern GfxMeshGlobals gfxMeshGlob;
extern GfxViewInfo s_viewInfo[2][4];
extern GfxPostFxInfo s_postFxInfo[2][4];
extern GfxDrawSurfListInfo s_drawLists[2][4][29];
extern GfxCmdBufInput s_cmdBufInput[2][4];
extern bool g_allocateMinimalResources;
extern SunFlareDynamic sunFlareArray[4];
extern CRITICAL_SECTION s_criticalSectionOcclusionQuery;
extern OcclusionQuery s_occlusionQueries[40];
extern GfxConfiguration gfxCfg;
extern CoronaState coronaState[4];
extern ID3D11Buffer *s_constantBuffers[4];
extern Ui3dStatus g_ui3dStatus;
extern void *s_renderThreadBackEndData;
extern bool s_gammaNeedUpdate;
extern volatile int s_streamLock;
extern volatile int s_streamLockCount;
extern const char *s_drawListNames[29];
extern TempRenderTargetSlot s_tempRenderTargets[32];
extern unsigned int s_modelLightingSampleOffset[64];
extern unsigned int s_modelLightingRowPitch;
extern unsigned int s_modelLightingDepthDelta;
extern CinematicGlob_Bink cinematicBinkGlob;

extern "C" {
extern Material *store_feedbackReplaceMaterial;
extern Material *store_feedbackBlendMaterial;
extern Material *store_additiveMaterial;
extern Material *store_additiveMaterialNoDepth;
extern int store_materialCount;
extern int store_materialWarmPerFrame;
extern GfxVertexBufferState store_dynamicVertexBufferPool[2];
extern bool store_disableVidRestart;
extern GfxImage *store_whiteImage;
extern GfxImage *store_blackImage;
extern GfxImage *store_identityNormalMapImage;
extern GfxImage *store_ui3dArrowImage;
extern int store_renderFrameTime;
extern int store_swapFrameTime;
#if defined(T6_REPLAY) || !defined(_WIN32)
// native replay builds (ELF): the probe defines these, and '@' can't appear in an ELF symbol
extern HANDLE store_renderCompletedEvent;
extern HANDLE store_backendEvent;
#else
extern HANDLE store_renderCompletedEvent __asm__("t6s@qcommon/threads.cpp@@renderCompletedEvent");
extern HANDLE store_backendEvent __asm__("t6s@qcommon/threads.cpp@@backendEvent");
#endif
#ifndef T6_REPLAY
int _snprintf(char *dest, size_t count, const char *fmt, ...);
char *Store_UI_FormatVersion(const char *format, ...);
#define Com_sprintf _snprintf
#define va Store_UI_FormatVersion
#endif
extern unsigned int store_depthTextureFormat;
extern const IID IID_IDXGIDevice1;
extern const IID IID_IDXGIAdapter1;
extern const IID IID_ID3D11Texture2D;
extern const IID IID_IDirectDraw7;

void *Store_SkinVirtualAlloc(int bytes);
[[noreturn]] void Store_SkinAllocFatal();
[[noreturn]] void Store_ImageAllocFatal();
void Store_InitSizedTargetWithDepth(int index,int w,int h,unsigned,unsigned format,unsigned,StoreRenderTarget *target);
int NvAPI_Stereo_SetSurfaceCreationMode(void *stereoHandle,int creationMode);
T6_DLLIMPORT int WINAPI BinkGetRects(void *bink,unsigned int flags);
T6_DLLIMPORT HRESULT WINAPI DirectDrawCreateEx(GUID *lpGuid,void **lplpDD,const IID *iid,void *pUnkOuter);
}

void RB_ExecuteRenderCommandsLoop(const void *cmds,int *ui3dWindow);
void RB_TessCoronaBillboard(Corona *corona,unsigned int color,float radius,int query);
void RB_BeginFrame(const void *data);
void RB_Draw3D();
void RB_SwapBuffers();
void R_CheckAndApplyVidRestart();
bool Image_ReleaseStreamedResources(GfxImage *image);
void R_ConvertModelLightingSample(const GfxDecodedLightGridColors *colors,unsigned char *out);

static inline void Store_GetUnpackedColor(const dvar_t *dvar,float *outColor)
{
    unsigned char rgba[4]={};
    if(dvar->type==DVAR_TYPE_COLOR){
        unsigned int c=dvar->current.unsignedInt;
        rgba[0]=static_cast<unsigned char>(c&0xFFu);
        rgba[1]=static_cast<unsigned char>((c>>8)&0xFFu);
        rgba[2]=static_cast<unsigned char>((c>>16)&0xFFu);
        rgba[3]=static_cast<unsigned char>((c>>24)&0xFFu);
    }else{
        Dvar_StringToColor(dvar->current.string,rgba);
    }
    for(int i=0;i<4;++i){
        outColor[i]=static_cast<float>(rgba[i])*(1.0f/255.0f);
    }
}

void R_SetAndClearSceneTarget(const GfxViewInfo *viewInfo)
{
    float clearColor[4];
    if(viewInfo->isExtraCamera){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        unsigned char rtId=viewInfo->sceneComposition.mainSceneMSAA;
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[rtId];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[rtId].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[rtId].height;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,rtId);
        clearColor[0]=0.0f;
        clearColor[1]=0.0f;
        clearColor[2]=0.0f;
        clearColor[3]=1.0f;
    }else{
        EnterCriticalSection(&s_criticalSectionDxDevice);
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        unsigned char rtId=viewInfo->sceneComposition.mainSceneMSAA;
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[rtId];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[rtId].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[rtId].height;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,rtId);
        const dvar_t *colorDvar=((Sys_Milliseconds()&0x200)!=0)?r_clearColor2:r_clearColor;
        Store_GetUnpackedColor(colorDvar,clearColor);
    }
    unsigned char curRt=gfxCmdBufState.renderTargetId;
    ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
    if(store_renderTargets[curRt].colorView!=nullptr){
        T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[curRt].colorView,clearColor);
        curRt=gfxCmdBufState.renderTargetId;
    }
    T6_COM_CALL(dev,53,void(WINAPI *)(void *,void *,unsigned int,float,unsigned char),store_renderTargets[curRt].depthView,3u,0.0f,0);
    R_ShutdownCmdBufState(&gfxCmdBufState);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

void RB_CompositeSceneGroup()
{
    GfxBackEndData *data=backEndData;
    unsigned int count=GfxBackEndData_viewInfoCount(data);
    if(count==0){
        return;
    }
    if(count==1){
        GfxViewInfo *v0=GfxBackEndData_viewInfo(data);
        unsigned short rt3W=store_renderTargets[3].width;
        unsigned short rt3H=store_renderTargets[3].height;
        if(v0->displayViewport.x!=0||v0->displayViewport.width!=rt3W||v0->displayViewport.y!=0||v0->displayViewport.height!=rt3H){
            gfxCmdBufSourceState.renderTargetWidth=rt3W;
            gfxCmdBufSourceState.renderTargetHeight=rt3H;
            gfxCmdBufSourceState.viewportBehavior=1;
            StoreCmdBufContext ctx=gfxCmdBufContext;
            R_SetRenderTarget(&ctx,2);
            gfxCmdBufSourceState.sceneViewport.x=0;
            gfxCmdBufSourceState.sceneViewport.y=0;
            gfxCmdBufSourceState.sceneViewport.width=gfxCmdBufSourceState.renderTargetWidth;
            gfxCmdBufSourceState.sceneViewport.height=gfxCmdBufSourceState.renderTargetHeight;
            gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
            gfxCmdBufSourceState.viewportIsDirty=true;
            R_Set2D(&gfxCmdBufSourceState);
            ctx=gfxCmdBufContext;
            R_Resolve(&ctx,store_renderTargets[3].image);
            gfxCmdBufSourceState.input.codeImages[4]=store_renderTargets[3].image;
            float clearColor[4];
            Store_GetUnpackedColor(r_viewportBackingColor,clearColor);
            ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
            unsigned char curRt=gfxCmdBufState.renderTargetId;
            if(store_renderTargets[curRt].colorView!=nullptr){
                T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[curRt].colorView,clearColor);
            }
            RB_DrawStretchPic(
                store_feedbackReplaceMaterial,
                static_cast<float>(v0->displayViewport.x),
                static_cast<float>(v0->displayViewport.y),
                static_cast<float>(v0->displayViewport.width),
                static_cast<float>(v0->displayViewport.height),
                0.0f,0.0f,1.0f,1.0f,0xFFFFFFFFu);
            RB_EndTessSurface();
            count=GfxBackEndData_viewInfoCount(data);
        }
    }
    for(unsigned int i=0;i<count;++i){
        GfxViewInfo *viewInfo=&GfxBackEndData_viewInfo(data)[i];
        if(!viewInfo->isExtraCamera){
            viewInfo->input->data=backEndData;
            R_InitCmdBufSourceState(&gfxCmdBufSourceState,&gfxCmdBufInput,0);
            gfxCmdBufSourceState.input.data=backEndData;
            R_InitCmdBufState(&gfxCmdBufState,backEndData);
            gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[3].width;
            gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[3].height;
            gfxCmdBufSourceState.viewportBehavior=0;
            StoreCmdBufContext ctx=gfxCmdBufContext;
            R_SetRenderTarget(&ctx,3);
            if(viewInfo->sonarRenderTargetInUse){
                gfxCmdBufSourceState.input.codeImages[41]=reinterpret_cast<GfxImage *>(store_extraImageB);
                gfxCmdBufSourceState.input.codeImages[42]=reinterpret_cast<GfxImage *>(store_extraImageC);
            }
            R_BeginView(&gfxCmdBufSourceState,&viewInfo->sceneDef,&viewInfo->viewParms);
            ++gfxCmdBufSourceState.constVersions[155];
            ++gfxCmdBufSourceState.constVersions[156];
            gfxCmdBufSourceState.sceneViewport=viewInfo->displayViewport;
            gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
            gfxCmdBufSourceState.viewportIsDirty=true;
            for(int k=0;k<4;++k){
                gfxCmdBufSourceState.input.consts[155][k]=0.0f;
                gfxCmdBufSourceState.input.consts[156][k]=0.0f;
            }
            if(viewInfo->cmds!=nullptr){
                if(store_renderTargets[17].image!=nullptr){
                    gfxCmdBufSourceState.input.codeImages[33]=store_renderTargets[17].image;
                }
                RB_UI3D_SetShaderConstants(&gfxCmdBufSourceState,&viewInfo->rbUI3D);
                RB_QRCode_SetShaderConstants(&gfxCmdBufSourceState,&viewInfo->rbQRCode);
                if(store_renderTargets[19].image!=nullptr){
                    gfxCmdBufSourceState.input.codeImages[34]=store_renderTargets[19].image;
                }
                RB_ExecuteRenderCommandsLoop(viewInfo->cmds,nullptr);
            }
            R_ShutdownCmdBufState(&gfxCmdBufState);
        }
    }
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    GfxViewInfo *v0=GfxBackEndData_viewInfo(backEndData);
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,v0->input,0);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[2].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[2].height;
    gfxCmdBufSourceState.viewportBehavior=1;
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,2);
    R_BeginView(&gfxCmdBufSourceState,&v0->sceneDef,&v0->viewParms);
    gfxCmdBufSourceState.sceneViewport=v0->displayViewport;
    gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
    gfxCmdBufSourceState.viewportIsDirty=true;
    R_Set2D(&gfxCmdBufSourceState);
    R_ShutdownCmdBufState(&gfxCmdBufState);
}

void Material_WarmAllShaders()
{
    int step=Dvar_GetInt(r_shaderWarmingPerFrame);
    int perFrame=store_materialWarmPerFrame+step;
    if(perFrame>50){
        perFrame=50;
    }
    store_materialWarmPerFrame=perFrame;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    int start=DX(lastMaterialWarmed);
    int end=start+store_materialWarmPerFrame;
    if(end>store_materialCount){
        end=store_materialCount;
    }
    for(int m=start;m<end;++m){
        Material *mtl=store_sortedMaterials[m];
        MaterialTechniqueSet *techSet=mtl->techniqueSet;
        for(int t=0;t<36;++t){
            MaterialTechnique *tech=techSet->techniques[t];
            if(tech!=nullptr){
                for(int p=0;p<static_cast<int>(tech->passCount);++p){
                    MaterialPass *pass=&tech->passArray[p];
                    T6_COM_CALL(DX(context),9,void(WINAPI *)(ID3D11DeviceContext *,ID3D11PixelShader *,void *,unsigned int),pass->pixelShader->ps,nullptr,0u);
                    T6_COM_CALL(DX(context),12,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,int),0u,0u,0);
                    T6_COM_CALL(DX(context),9,void(WINAPI *)(ID3D11DeviceContext *,ID3D11PixelShader *,void *,unsigned int),nullptr,nullptr,0u);
                    gfxCmdBufState.pixelShader=nullptr;
                }
            }
        }
    }
    DX(lastMaterialWarmed)=end;
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    if(end==store_materialCount){
        store_materialWarmPerFrame=0;
        DX(lastMaterialWarmed)=0;
        Dvar_SetBoolFromSource(r_warmShaders,false,DVAR_SOURCE_INTERNAL);
    }
}

void R_InitRenderBuffers()
{
    for(int i=0;i<2;++i){
        R_InitDynamicMesh(&g_codeMesh[i],0xF000,0x6000,0x20);
        void *verts=Store_SkinVirtualAlloc(0xC0000);
        if(verts==nullptr){
            Store_SkinAllocFatal();
        }
        g_codeMesh[i].vb.verts=static_cast<unsigned char *>(verts);
    }
    for(int i=0;i<2;++i){
        GfxBackEndData *data=&s_backEndData[i];
        GfxBackEndData_codeMeshPtr(data)=&g_codeMesh[i];
        GfxMeshData *markMesh=GfxBackEndData_markMesh(data);
        R_InitDynamicMesh(markMesh,0x2400,0x1800,0x2C);
        void *verts0=Store_SkinVirtualAlloc(0x42000);
        if(verts0==nullptr){
            Store_SkinAllocFatal();
        }
        // Bug B0044: original allocates 0x42000 bytes twice and assigns both pointers to markMesh->vb.verts.
        markMesh->vb.verts=static_cast<unsigned char *>(verts0);
        void *verts1=Store_SkinVirtualAlloc(0x42000);
        if(verts1==nullptr){
            Store_SkinAllocFatal();
        }
        markMesh->vb.verts=static_cast<unsigned char *>(verts1);
        for(unsigned short viewIdx=0;viewIdx<4;++viewIdx){
            for(unsigned short devIdx=0;devIdx<33;++devIdx){
                GfxCmdBuf *cb=&GfxBackEndData_workerData(data)[viewIdx].cmdBuf[devIdx];
                cb->device=DX(cmdBuf)[viewIdx].context[devIdx];
                cb->commandList=&DX(cmdBuf)[viewIdx].list[devIdx];
                cb->viewIndex=viewIdx;
                cb->deviceIndex=devIdx;
            }
        }
    }
    for(int i=0;i<4;++i){
        GfxQuadMeshData *quad=&gfxMeshGlob.fullSceneViewMesh[i];
        R_InitDynamicMesh(&quad->meshData,6,4,32);
        float h=static_cast<float>(static_cast<int>(vidConfig.displayHeight));
        float w=static_cast<float>(static_cast<int>(vidConfig.displayWidth));
        quad->x=0.0f;
        quad->y=0.0f;
        quad->width=w;
        quad->height=h;
        R_SetQuadMeshData(&quad->meshData,0.0f,0.0f,w,h);
    }
    for(int i=0;i<2;++i){
        GfxMeshData *glassMesh=GfxBackEndData_glassMesh(&s_backEndData[i]);
        if(glassMesh->vertSize!=0){
            R_InitDynamicVertexBufferState(&glassMesh->vb,glassMesh->vb.total);
        }
    }
    for(int i=0;i<2;++i){
        for(int j=0;j<4;++j){
            s_viewInfo[i][j].postFxInfo=&s_postFxInfo[i][j];
            s_viewInfo[i][j].drawList=s_drawLists[i][j];
            s_viewInfo[i][j].input=&s_cmdBufInput[i][j];
        }
    }
}

void R_FreeRenderBuffers()
{
    for(int i=0;i<2;++i){
        VirtualFree(g_codeMesh[i].indices,0,0x8000);
        g_codeMesh[i].indices=nullptr;
        if(g_codeMesh[i].vb.buffer!=nullptr){
            do{
                IUnknown_Release(g_codeMesh[i].vb.buffer);
                bool retry=store_142155DFC!=0;
                g_codeMesh[i].vb.buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
        VirtualFree(g_codeMesh[i].vb.verts,0,0x8000);
        g_codeMesh[i].vb.verts=nullptr;
    }
    for(int i=0;i<2;++i){
        GfxBackEndData *data=&s_backEndData[i];
        GfxMeshData *markMesh=GfxBackEndData_markMesh(data);
        GfxBackEndData_tempSkinBuf(data)=nullptr;
        VirtualFree(markMesh->vb.verts,0,0x8000);
        markMesh->vb.verts=nullptr;
        VirtualFree(markMesh->indices,0,0x8000);
        markMesh->indices=nullptr;
        if(markMesh->vb.buffer!=nullptr){
            do{
                IUnknown_Release(markMesh->vb.buffer);
                bool retry=store_142155DFC!=0;
                markMesh->vb.buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
    for(int i=0;i<4;++i){
        GfxMeshData *mesh=&gfxMeshGlob.fullSceneViewMesh[i].meshData;
        VirtualFree(mesh->indices,0,0x8000);
        mesh->indices=nullptr;
        if(mesh->vb.buffer!=nullptr){
            do{
                IUnknown_Release(mesh->vb.buffer);
                bool retry=store_142155DFC!=0;
                mesh->vb.buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
    for(int i=0;i<2;++i){
        GfxMeshData *glassMesh=GfxBackEndData_glassMesh(&s_backEndData[i]);
        VirtualFree(glassMesh->vb.verts,0,0x8000);
        glassMesh->vb.verts=nullptr;
        VirtualFree(glassMesh->indices,0,0x8000);
        glassMesh->indices=nullptr;
        if(glassMesh->vb.buffer!=nullptr){
            do{
                IUnknown_Release(glassMesh->vb.buffer);
                bool retry=store_142155DFC!=0;
                glassMesh->vb.buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
}

void R_StoreWindowSettings(const GfxWindowParms *wndParms)
{
    vidConfig.sceneWidth=wndParms->sceneWidth;
    vidConfig.sceneHeight=wndParms->sceneHeight;
    vidConfig.displayFrequency=wndParms->hz;
    vidConfig.displayWidth=wndParms->displayWidth;
    vidConfig.displayHeight=wndParms->displayHeight;
    vidConfig.isFullscreen=wndParms->fullscreen;
    int aspectMode=Dvar_GetInt(r_aspectRatio);
    float aspect=vidConfig.aspectRatioWindow;
    if(aspectMode==0){
        int w=wndParms->displayWidth;
        int h=wndParms->displayHeight;
        if(wndParms->fullscreen&&DX(adapterNativeIsValid)){
            w=DX(adapterNativeWidth);
            h=DX(adapterNativeHeight);
        }
        int ratioClass=Store_FloorToInt((static_cast<float>(h)*16.0f)/static_cast<float>(w)+0.5f);
        if(ratioClass==10){
            aspect=1.6f;
        }else if(ratioClass<10){
            aspect=1.7777778f;
        }else{
            aspect=1.3333334f;
        }
        vidConfig.aspectRatioWindow=aspect;
    }else if(aspectMode==1){
        aspect=1.3333334f;
        vidConfig.aspectRatioWindow=aspect;
    }else if(aspectMode==2){
        aspect=1.6f;
        vidConfig.aspectRatioWindow=aspect;
    }else if(aspectMode==3){
        aspect=1.7777778f;
        vidConfig.aspectRatioWindow=aspect;
    }
    vidConfig.isWideScreen=1;
    vidConfig.isHiDef=(static_cast<unsigned int>(wndParms->displayWidth*wndParms->displayHeight)>=0x75300u)?1:0;
    if(aspect==1.3333334f){
        vidConfig.isWideScreen=0;
    }
    Dvar_SetFloatFromSource(r_aspectRatioWindow,aspect,DVAR_SOURCE_INTERNAL);
    bool wide=(vidConfig.aspectRatioWindow!=1.3333334f);
    Dvar_SetBoolFromSource(com_wideScreen,wide,DVAR_SOURCE_INTERNAL);
    vidConfig.isToolMode=false;
    vidConfig.aspectRatioScenePixel=(static_cast<float>(static_cast<int>(vidConfig.sceneHeight))*vidConfig.aspectRatioWindow)/static_cast<float>(static_cast<int>(vidConfig.sceneWidth));
    if(vidConfig.isFullscreen==0){
        vidConfig.aspectRatioDisplayPixel=1.0f;
    }else{
        vidConfig.aspectRatioDisplayPixel=(static_cast<float>(static_cast<int>(vidConfig.displayHeight))*vidConfig.aspectRatioWindow)/static_cast<float>(static_cast<int>(vidConfig.displayWidth));
    }
}

void R_ReleaseDxResources()
{
    if(DX(backBuffer)!=nullptr){
        IUnknown_Release(DX(backBuffer));
        DX(backBuffer)=nullptr;
    }
    for(int i=0;i<DX(windowCount);++i){
        do{
            IUnknown_Release(DX(windows)[i].view);
            bool retry=store_142155DFC!=0;
            DX(windows)[i].view=nullptr;
            if(!retry)break;
        }while(true);
    }
    sub_140753660();
    if(modelLightGlob.image!=nullptr){
        Image_Release(modelLightGlob.image);
        modelLightGlob.image=nullptr;
    }
    for(int i=0;i<2;++i){
        if(store_dynamicVertexBufferPool[i].buffer!=nullptr){
            do{
                IUnknown_Release(store_dynamicVertexBufferPool[i].buffer);
                bool retry=store_142155DFC!=0;
                store_dynamicVertexBufferPool[i].buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
    if(store_particleCloudVertexBuffer!=nullptr){
        do{
            IUnknown_Release(store_particleCloudVertexBuffer);
        }while(store_142155DFC!=0);
        store_particleCloudVertexBuffer=nullptr;
    }
    if(store_particleCloudIndexBuffer!=nullptr){
        do{
            IUnknown_Release(store_particleCloudIndexBuffer);
        }while(store_142155DFC!=0);
        store_particleCloudIndexBuffer=nullptr;
    }
    if(!g_allocateMinimalResources){
        R_FreeRenderBuffers();
    }
    if(DX(flushGpuQuery)!=nullptr){
        do{
            IUnknown_Release(DX(flushGpuQuery));
            bool retry=store_142155DFC!=0;
            DX(flushGpuQuery)=nullptr;
            if(!retry)break;
        }while(true);
    }
    for(int i=0;i<8;++i){
        if(DX(fencePool)[i]!=nullptr){
            do{
                IUnknown_Release(DX(fencePool)[i]);
                bool retry=store_142155DFC!=0;
                DX(fencePool)[i]=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
    for(int i=0;i<4;++i){
        unsigned short handle=sunFlareArray[i].occlusionQueryHandle;
        if(handle!=0xFFFFu){
            EnterCriticalSection(&s_criticalSectionOcclusionQuery);
            s_occlusionQueries[handle].enabled=false;
            LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
            sunFlareArray[i].occlusionQueryHandle=0xFFFFu;
        }
    }
    for(unsigned int client=0;client<gfxCfg.maxClientViews;++client){
        for(int i=0;i<16;++i){
            RB_FreeSunFlareQueries(&coronaState[client].active[i]);
        }
        for(int i=0;i<16;++i){
            RB_FreeSunFlareQueries(&coronaState[client].pending[i]);
        }
    }
    EnterCriticalSection(&s_criticalSectionOcclusionQuery);
    for(int i=0;i<40;++i){
        for(int j=0;j<2;++j){
            if(s_occlusionQueries[i].query[j]!=nullptr){
                do{
                    IUnknown_Release(s_occlusionQueries[i].query[j]);
                    bool retry=store_142155DFC!=0;
                    s_occlusionQueries[i].query[j]=nullptr;
                    if(!retry)break;
                }while(true);
            }
        }
    }
    LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
    for(int i=0;i<4;++i){
        if(s_constantBuffers[i]!=nullptr){
            do{
                IUnknown_Release(s_constantBuffers[i]);
                bool retry=store_142155DFC!=0;
                s_constantBuffers[i]=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
}

void R_GetMonitorDimensions(int *x,int *y,int *width,int *height)
{
    int monitorIdx=Dvar_GetInt(r_monitor);
    if(DX(device)==nullptr){
        *x=0;
        *y=0;
        *width=GetSystemMetrics(0);
        *height=GetSystemMetrics(1);
        return;
    }
    IDXGIDevice1 *dxgiDevice=nullptr;
    IDXGIAdapter1 *adapter=nullptr;
    IDXGIOutput *output=nullptr;
    T6_COM_CALL(DX(device),0,HRESULT(WINAPI *)(ID3D11Device *,const IID *,void **),&IID_IDXGIDevice1,reinterpret_cast<void **>(&dxgiDevice));
    T6_COM_CALL(dxgiDevice,6,HRESULT(WINAPI *)(IDXGIDevice1 *,const IID *,void **),&IID_IDXGIAdapter1,reinterpret_cast<void **>(&adapter));
    unsigned int outIdx=(monitorIdx-1>=0)?static_cast<unsigned int>(monitorIdx-1):0u;
    T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),outIdx,&output);
    if(output!=nullptr){
        DXGI_OUTPUT_DESC desc{};
        T6_COM_CALL(output,7,HRESULT(WINAPI *)(IDXGIOutput *,DXGI_OUTPUT_DESC *),&desc);
        IUnknown_Release(output);
        MONITORINFO mi{};
        mi.cbSize=sizeof(MONITORINFO);
        GetMonitorInfoA(desc.Monitor,&mi);
        *x=mi.rcMonitor.left;
        *y=mi.rcMonitor.top;
        *width=mi.rcMonitor.right-mi.rcMonitor.left;
        *height=mi.rcMonitor.bottom-mi.rcMonitor.top;
    }else{
        Dvar_SetIntFromSource(r_currentMonitor,0,DVAR_SOURCE_INTERNAL);
        *x=0;
        *y=0;
        *width=DX(adapterFullscreenWidth);
        *height=DX(adapterFullscreenHeight);
    }
    IUnknown_Release(adapter);
    IUnknown_Release(dxgiDevice);
}

void R_SetModeDvar(int width,int height,bool external)
{
    char modeStr[64];
    Com_sprintf(modeStr,sizeof(modeStr),"%ix%i",width,height);
    for(int i=0;DX(resolutionNameTable)[i]!=nullptr;++i){
        if(strcmp(modeStr,DX(resolutionNameTable)[i])==0){
            Dvar_SetIntFromSource(r_mode,i,external?DVAR_SOURCE_EXTERNAL:DVAR_SOURCE_INTERNAL);
            return;
        }
    }
}

void R_SetDefaultModeDvar()
{
    int x=0,y=0,w=0,h=0;
    R_GetMonitorDimensions(&x,&y,&w,&h);
    char modeStr[64];
    Com_sprintf(modeStr,sizeof(modeStr),"%ix%i",w,h);
    for(int i=0;DX(resolutionNameTable)[i]!=nullptr;++i){
        if(strcmp(modeStr,DX(resolutionNameTable)[i])==0){
            Dvar_SetIntFromSource(r_mode,i,DVAR_SOURCE_INTERNAL);
            return;
        }
    }
}

void R_ValidateModeDvar(bool external)
{
    const char *defStr="";
    if(r_defaultMode!=nullptr){
        if(r_defaultMode->type==DVAR_TYPE_ENUM){
            if(r_defaultMode->domain.enumeration.stringCount!=0){
                defStr=r_defaultMode->domain.enumeration.strings[r_defaultMode->current.integer];
            }
        }else{
            defStr=r_defaultMode->current.string;
        }
    }
    for(int i=0;DX(resolutionNameTable)[i]!=nullptr;++i){
        if(strcmp(defStr,DX(resolutionNameTable)[i])==0){
            Dvar_SetIntFromSource(r_mode,i,external?DVAR_SOURCE_EXTERNAL:DVAR_SOURCE_INTERNAL);
            return;
        }
    }
    R_SetModeDvar(DX(adapterFullscreenWidth),DX(adapterFullscreenHeight),external);
}

void R_SetFullscreenOutput()
{
    int monitorIdx=Dvar_GetInt(r_monitor);
    IDXGIDevice1 *dxgiDevice=nullptr;
    IDXGIAdapter1 *adapter=nullptr;
    IDXGIOutput *output=nullptr;
    T6_COM_CALL(DX(device),0,HRESULT(WINAPI *)(ID3D11Device *,const IID *,void **),&IID_IDXGIDevice1,reinterpret_cast<void **>(&dxgiDevice));
    T6_COM_CALL(dxgiDevice,6,HRESULT(WINAPI *)(IDXGIDevice1 *,const IID *,void **),&IID_IDXGIAdapter1,reinterpret_cast<void **>(&adapter));
    if(monitorIdx!=0){
        T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),static_cast<unsigned int>(monitorIdx-1),&output);
    }
    T6_COM_CALL(DX(swapChain),10,HRESULT(WINAPI *)(IDXGISwapChain *,BOOL,IDXGIOutput *),1,output);
    if(output==nullptr){
        IDXGIOutput *containingOutput=nullptr;
        T6_COM_CALL(DX(swapChain),15,HRESULT(WINAPI *)(IDXGISwapChain *,IDXGIOutput **),&containingOutput);
        monitorIdx=0;
        HRESULT hr=T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),0u,&output);
        while(hr!=static_cast<HRESULT>(0x887A0002u)){
            ++monitorIdx;
            if(output==containingOutput){
                break;
            }
            IUnknown_Release(output);
            hr=T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),static_cast<unsigned int>(monitorIdx),&output);
        }
        IUnknown_Release(containingOutput);
    }
    Dvar_SetIntFromSource(r_currentMonitor,monitorIdx,DVAR_SOURCE_INTERNAL);
    if(output!=nullptr){
        IUnknown_Release(output);
    }
    IUnknown_Release(adapter);
    IUnknown_Release(dxgiDevice);
    RB_SetGammaRamp();
}

void R_CheckVidRestartDvars()
{
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_mode->type),r_mode->current,r_mode->latched)||
       !Dvar_ValuesEqual(static_cast<dvarType_t>(r_fullscreen->type),r_fullscreen->current,r_fullscreen->latched)||
       !Dvar_ValuesEqual(static_cast<dvarType_t>(r_aaSamples->type),r_aaSamples->current,r_aaSamples->latched)||
       !Dvar_ValuesEqual(static_cast<dvarType_t>(r_monitor->type),r_monitor->current,r_monitor->latched)){
        if(s_hiResShot.active==0){
            if(!store_disableVidRestart){
                DX(vidRestart)=true;
            }
        }
    }
}

void R_UI3D_Shutdown()
{
    if(!g_ui3dStatus.isInitialized){
        return;
    }
    g_ui3dStatus.isInitialized=false;
    while(g_ui3dStatus.isAllocated){
        Sleep(1);
    }
    if(g_ui3dStatus.usePingPongBuffer){
        StoreRenderTarget &pp=store_renderTargets[18];
        if(pp.colorView!=nullptr){
            IUnknown_Release(pp.colorView);
        }
        if(pp.depthView!=nullptr){
            IUnknown_Release(pp.depthView);
        }
        if(pp.image!=nullptr){
            Image_Release(pp.image);
        }
        memset(&pp,0,sizeof(pp));
    }
    StoreRenderTarget &rt=store_renderTargets[17];
    if(rt.colorView!=nullptr){
        IUnknown_Release(rt.colorView);
    }
    if(rt.depthView!=nullptr){
        IUnknown_Release(rt.depthView);
    }
    if(rt.image!=nullptr){
        Image_Release(rt.image);
    }
    g_ui3dStatus.usePingPongBuffer=false;
    g_ui3dStatus.renderTargetLocation=0;
    g_ui3dStatus.isAllocated=false;
    memset(&rt,0,sizeof(rt));
}

void RB_UI3D_RenderToTexture(const void *cmds,const GfxUI3DBackend *rbUI3D,GfxCmdBufInput *input)
{
    if(rbUI3D->totalRenderCmds<1||rbUI3D->totalRenderCmdsThatDrawsSomething<1||cmds==nullptr){
        return;
    }
    int validWindows[6];
    int validCount=0;
    for(int i=0;i<6;++i){
        if(rbUI3D->renderCmdCount[i]>=1&&rbUI3D->renderCmdThatDrawsSomethingCount[i]>=1&&rbUI3D->viewport[i].height>0&&rbUI3D->viewport[i].width>0){
            validWindows[validCount++]=i;
        }
    }
    if(validCount==0){
        return;
    }
    bool wasAllocated=g_ui3dStatus.isAllocated;
    g_ui3dStatus.isAllocated=true;
    if(!wasAllocated){
        return;
    }
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,input,0);
    gfxCmdBufSourceState.input.data=backEndData;
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[17].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[17].height;
    gfxCmdBufSourceState.viewportBehavior=0;
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,17);
    unsigned char curRt=gfxCmdBufState.renderTargetId;
    if(store_renderTargets[curRt].colorView!=nullptr){
        float zeroColor[4]={0.0f,0.0f,0.0f,0.0f};
        T6_COM_CALL(gfxCmdBufState.prim.device,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[curRt].colorView,zeroColor);
    }
    for(int i=0;i<validCount;++i){
        int wIdx=validWindows[i];
        gfxCmdBufSourceState.input.codeImages[33]=(store_ui3dArrowImage!=nullptr)?store_ui3dArrowImage:store_whiteImage;
        gfxCmdBufState.scissorEnabled=1;
        const GfxViewport &vp=rbUI3D->viewport[wIdx];
        D3D11_RECT rect{vp.x,vp.y,vp.x+vp.width,vp.y+vp.height};
        T6_COM_CALL(gfxCmdBufState.prim.device,45,void(WINAPI *)(void *,unsigned int,const D3D11_RECT *),1u,&rect);
        gfxCmdBufSourceState.sceneViewport=vp;
        gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
        gfxCmdBufSourceState.viewportIsDirty=true;
        R_Set2D(&gfxCmdBufSourceState);
        int windowArg=wIdx;
        RB_ExecuteRenderCommandsLoop(cmds,&windowArg);
    }
    gfxCmdBufState.scissorEnabled=0;
    D3D11_RECT fullRect{0,0,8192,8192};
    T6_COM_CALL(gfxCmdBufState.prim.device,45,void(WINAPI *)(void *,unsigned int,const D3D11_RECT *),1u,&fullRect);
    R_ShutdownCmdBufState(&gfxCmdBufState);
    float blurRadius=rbUI3D->blurRadius;
    if(blurRadius>0.0f&&store_renderTargets[18].image!=nullptr&&
       store_renderTargets[17].width==store_renderTargets[18].width&&
       store_renderTargets[17].height==store_renderTargets[18].height){
        unsigned int color=0xFFFFFFFFu;
        if(blurRadius<1.0f){
            int alpha=Store_FloorToInt(blurRadius*255.0f+0.5f);
            blurRadius=1.0f;
            color=0x00FFFFFFu|(static_cast<unsigned int>(alpha&0xFF)<<24);
        }
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[11].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[11].height;
        gfxCmdBufSourceState.viewportBehavior=1;
        ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,11);
        R_Set2D(&gfxCmdBufSourceState);
        gfxCmdBufSourceState.input.codeImages[4]=store_renderTargets[17].image;
        float *c85=gfxCmdBufSourceState.input.consts[85];
        if(c85[0]!=0.0f||c85[1]!=0.0f||c85[2]!=1.0f||c85[3]!=1.0f){
            ++gfxCmdBufSourceState.constVersions[85];
            c85[0]=0.0f;
            c85[1]=0.0f;
            c85[2]=1.0f;
            c85[3]=1.0f;
        }
        RB_FullScreenColoredFilter(store_feedbackReplaceMaterial,0xFFFFFFFFu);
        RB_GaussianFilter(blurRadius,blurRadius,11,9,10);
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[17].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[17].height;
        gfxCmdBufSourceState.viewportBehavior=0;
        ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,17);
        gfxCmdBufSourceState.input.codeImages[4]=store_renderTargets[9].image;
        RB_FullScreenColoredFilter(store_feedbackBlendMaterial,color);
    }
    g_ui3dStatus.isAllocated=false;
}

unsigned int RB_HW_ReadOcclusionQuery(ID3D11Query *query)
{
    unsigned long long queryData=0;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    HRESULT hr=T6_COM_CALL(DX(context),29,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *,void *,unsigned int,unsigned int),query,&queryData,8u,0u);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    while(hr==1){
        Sleep(0);
        EnterCriticalSection(&s_criticalSectionDxDevice);
        hr=T6_COM_CALL(DX(context),29,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *,void *,unsigned int,unsigned int),query,&queryData,8u,0u);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    return (hr<0)?0xFFFFFFFFu:static_cast<unsigned int>(queryData);
}

void RB_SampleSunFlareQueries(Corona *corona)
{
    if(s_hiResShot.active!=0){
        return;
    }
    int slot=r_glob.backEndFrameCount%(DX(gpuCount)+1);
    if(corona->query[slot]==nullptr||corona->queryMax[slot]==nullptr){
        corona->targetVisibility=0.0f;
        return;
    }
    if(corona->queryIssued[slot]){
        unsigned int occludedCount=RB_HW_ReadOcclusionQuery(corona->query[slot]);
        unsigned int maxCount=RB_HW_ReadOcclusionQuery(corona->queryMax[slot]);
        bool error=(occludedCount==0xFFFFFFFFu||maxCount==0xFFFFFFFFu||occludedCount>maxCount);
        float vis=0.0f;
        if(maxCount!=0){
            float ratio=static_cast<float>(occludedCount)/static_cast<float>(maxCount);
            if(ratio>=1.0f){
                vis=1.0f;
            }else if(ratio>0.0f){
                vis=ratio;
            }
        }
        if(!error){
            corona->targetVisibility=vis;
        }
    }
    ID3D11Query *q0=corona->query[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),27,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),q0);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    RB_SetTessTechnique(store_additiveMaterial,2);
    RB_SetIdentity();
    RB_TessCoronaBillboard(corona,0xFF000000u,3.5f,1);
    RB_EndTessSurface();
    q0=corona->query[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),28,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),q0);
    LeaveCriticalSection(&s_criticalSectionDxDevice);

    ID3D11Query *q1=corona->queryMax[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),27,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),q1);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    RB_SetTessTechnique(store_additiveMaterialNoDepth,2);
    RB_SetIdentity();
    RB_TessCoronaBillboard(corona,0xFF000000u,3.5f,1);
    RB_EndTessSurface();
    q1=corona->queryMax[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),28,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),q1);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    corona->queryIssued[slot]=true;
}

void RB_AllocSunFlareQueries(Corona *corona)
{
    struct QueryDesc {
        unsigned int Query;
        unsigned int MiscFlags;
    };
    for(int i=0;i<5;++i){
        QueryDesc desc0{1u,0u};
        ID3D11Query *q0=nullptr;
        HRESULT hr0=T6_COM_CALL(DX(device),24,HRESULT(WINAPI *)(ID3D11Device *,const QueryDesc *,ID3D11Query **),&desc0,&q0);
        corona->query[i]=(hr0<0)?nullptr:q0;
        QueryDesc desc1{1u,0u};
        ID3D11Query *q1=nullptr;
        HRESULT hr1=T6_COM_CALL(DX(device),24,HRESULT(WINAPI *)(ID3D11Device *,const QueryDesc *,ID3D11Query **),&desc1,&q1);
        corona->queryMax[i]=(hr1<0)?nullptr:q1;
    }
}

void RB_FreeSunFlareQueries(Corona *corona)
{
    for(int i=0;i<5;++i){
        if(corona->queryMax[i]!=nullptr){
            do{
                IUnknown_Release(corona->queryMax[i]);
                bool retry=store_142155DFC!=0;
                corona->queryMax[i]=nullptr;
                if(!retry)break;
            }while(true);
        }
        if(corona->query[i]!=nullptr){
            do{
                IUnknown_Release(corona->query[i]);
                bool retry=store_142155DFC!=0;
                corona->query[i]=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
}

void RB_SetGammaRamp()
{
    struct DxgiGammaCaps {
        BOOL ScaleAndOffsetSupported;
        float MaxConvertedValue;
        float MinConvertedValue;
        unsigned int NumGammaControlPoints;
        float ControlPointPositions[1025];
    };
    struct DxgiRgb {
        float Red;
        float Green;
        float Blue;
    };
    struct DxgiGammaControl {
        DxgiRgb Scale;
        DxgiRgb Offset;
        DxgiRgb GammaCurve[1025];
    };
    IDXGIOutput *output=nullptr;
    T6_COM_CALL(DX(swapChain),15,HRESULT(WINAPI *)(IDXGISwapChain *,IDXGIOutput **),&output);
    DxgiGammaCaps caps{};
    HRESULT hr=T6_COM_CALL(output,13,HRESULT(WINAPI *)(IDXGIOutput *,DxgiGammaCaps *),&caps);
    if(hr<0){
        IUnknown_Release(output);
        return;
    }
    DxgiGammaControl gamma{};
    gamma.Scale={1.0f,1.0f,1.0f};
    gamma.Offset={0.0f,0.0f,0.0f};
    float brightness=Dvar_GetFloat(r_brightness);
    if(brightness>1.0f){
        brightness=1.0f;
    }
    if(brightness<0.0f){
        brightness=0.0f;
    }
    float bias=(brightness-1.0f)*0.2f;
    float step=1.0f/static_cast<float>(static_cast<int>(caps.NumGammaControlPoints));
    for(unsigned int i=0;i<caps.NumGammaControlPoints;++i){
        float v=static_cast<float>(static_cast<int>(i))*step+bias;
        if(v>1.0f){
            v=1.0f;
        }
        if(v<0.0f){
            v=0.0f;
        }
        float vSq=v*v;
        float out;
        if(vSq>0.00313080009f){
            out=powf(vSq,0.416666657f)*1.05499995f-0.0549999997f;
        }else{
            out=vSq*12.9200001f;
        }
        gamma.GammaCurve[i]={out,out,out};
    }
    T6_COM_CALL(output,14,HRESULT(WINAPI *)(IDXGIOutput *,const DxgiGammaControl *),&gamma);
    IUnknown_Release(output);
}

void RB_PCCopyImageGenMIPCmd(GfxRenderCommandExecState *execState)
{
    const auto *cmd=static_cast<const GfxCmdPCCopyImageGenMIP *>(execState->cmd);
    GfxImage *image=cmd->image;
    ID3D11Resource *res=nullptr;
    T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,ID3D11Resource **),&res);
    unsigned int texDesc[11]={};
    T6_COM_CALL(res,10,void(WINAPI *)(ID3D11Resource *,unsigned int *),texDesc);
    IUnknown_Release(res);
    if(texDesc[7]!=0||texDesc[0]!=256||texDesc[1]!=256){
        IUnknown_Release(image->texture.basemap);
        texDesc[0]=256;
        texDesc[1]=256;
        texDesc[2]=0;
        texDesc[3]=1;
        texDesc[4]=28;
        texDesc[5]=1;
        texDesc[6]=0;
        texDesc[7]=0;
        texDesc[8]=0x28;
        texDesc[9]=0;
        texDesc[10]=1;
        ID3D11Resource *newTex=nullptr;
        do{
            T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Resource **),texDesc,nullptr,&newTex);
        }while(store_142155DFC!=0);
        unsigned int srvDesc[6]={texDesc[4],4u,0u,0xFFFFFFFFu,0u,0u};
        do{
            T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),newTex,srvDesc,&image->texture.basemap);
        }while(store_142155DFC!=0);
        IUnknown_Release(newTex);
    }
    ID3D11Resource *dstRes=nullptr;
    T6_COM_CALL(cmd->image->texture.basemap,7,void(WINAPI *)(void *,ID3D11Resource **),&dstRes);
    ID3D11Resource *srcRes=nullptr;
    T6_COM_CALL(store_renderTargets[25].colorView,7,void(WINAPI *)(void *,ID3D11Resource **),&srcRes);
    T6_COM_CALL(DX(context),46,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Resource *,unsigned int,unsigned int,unsigned int,unsigned int,ID3D11Resource *,unsigned int,const void *),dstRes,0u,0u,0u,0u,srcRes,0u,nullptr);
    T6_COM_CALL(DX(context),54,void(WINAPI *)(ID3D11DeviceContext *,ID3D11ShaderResourceView *),cmd->image->texture.basemap);
    IUnknown_Release(dstRes);
    IUnknown_Release(srcRes);
    cmd->callback(cmd->job);
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

void RB_CallExecuteRenderCommands()
{
    GfxBackEndData *data=backEndData;
    if((GfxBackEndData_drawType(data)&0x12u)!=0){
        if(GfxBackEndData_viewInfoCount(data)!=0&&gfxDrawMethod.drawScene!=0){
            RB_CompositeSceneGroup();
            data=backEndData;
        }
        RB_UI3D_RenderToTexture(GfxBackEndData_cmds(data),GfxBackEndData_rbUI3D(data),&gfxCmdBufInput);
        R_InitCmdBufSourceState(&gfxCmdBufSourceState,&gfxCmdBufInput,0);
        gfxCmdBufSourceState.input.data=backEndData;
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        unsigned char fb=r_glob.frameBuffer;
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[fb];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[fb].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[fb].height;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,fb);
        ++gfxCmdBufSourceState.constVersions[155];
        ++gfxCmdBufSourceState.constVersions[156];
        gfxCmdBufSourceState.sceneViewport.x=0;
        gfxCmdBufSourceState.sceneViewport.y=0;
        gfxCmdBufSourceState.sceneViewport.width=vidConfig.displayWidth;
        gfxCmdBufSourceState.sceneViewport.height=vidConfig.displayHeight;
        for(int k=0;k<4;++k){
            gfxCmdBufSourceState.input.consts[155][k]=0.0f;
            gfxCmdBufSourceState.input.consts[156][k]=0.0f;
        }
        data=backEndData;
        GfxImage *ui3dImg=(store_ui3dArrowImage!=nullptr)?store_ui3dArrowImage:store_whiteImage;
        if(store_renderTargets[17].image!=nullptr){
            ui3dImg=store_renderTargets[17].image;
        }
        gfxCmdBufSourceState.input.codeImages[33]=ui3dImg;
        RB_UI3D_SetShaderConstants(&gfxCmdBufSourceState,GfxBackEndData_rbUI3D(data));
        RB_QRCode_SetShaderConstants(&gfxCmdBufSourceState,GfxBackEndData_rbQRCode(data));
        if(GfxBackEndData_cmds(data)!=nullptr){
            RB_ExecuteRenderCommandsLoop(GfxBackEndData_cmds(data),nullptr);
        }
        if(tess.indexCount!=0){
            RB_EndTessSurface();
        }
        R_ShutdownCmdBufState(&gfxCmdBufState);
        if(gfxCmdBufState.prim.indexBuffer!=nullptr){
            gfxCmdBufState.prim.indexBuffer=nullptr;
            T6_COM_CALL(gfxCmdBufState.prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned int,unsigned int),nullptr,57u,0u);
        }
        R_ClearAllStreamSources(&gfxCmdBufState.prim);
        data=backEndData;
    }
    unsigned int fenceIdx=DX(nextFence);
    GfxBackEndData_endFence(data)=DX(fencePool)[fenceIdx];
    DX(nextFence)=(fenceIdx+1u)&7u;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),28,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),GfxBackEndData_endFence(data));
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

void RB_RenderThreadFrame()
{
    int startTime=Sys_Milliseconds();
    RB_BeginFrame(s_renderThreadBackEndData);
    EnterCriticalSection(&s_criticalSectionDxDevice);
    const void *compCmds=GfxBackEndData_compositingCmds(backEndData);
    if(compCmds!=nullptr){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[25].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[25].height;
        gfxCmdBufSourceState.viewportBehavior=1;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,25);
        R_Set2D(&gfxCmdBufSourceState);
        RB_ExecuteRenderCommandsLoop(compCmds,nullptr);
        R_ShutdownCmdBufState(&gfxCmdBufState);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    RB_Draw3D();
    unsigned int drawType=GfxBackEndData_drawType(backEndData);
    EnterCriticalSection(&s_criticalSectionDxDevice);
    RB_CallExecuteRenderCommands();
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    store_renderFrameTime=Sys_Milliseconds()-startTime;
    backEndData=nullptr;
    SetEvent(store_renderCompletedEvent);
    SetEvent(store_backendEvent);
    EnterCriticalSection(&s_criticalSectionDxDevice);
    if((drawType&2u)!=0){
        RB_SwapBuffers();
        if(s_gammaNeedUpdate||(r_ignorehwgamma!=nullptr&&r_ignorehwgamma->modified)){
            s_gammaNeedUpdate=false;
            const_cast<dvar_t *>(r_ignorehwgamma)->modified=false;
            if(!Dvar_GetBool(r_ignorehwgamma)&&vidConfig.deviceSupportsGamma){
                RB_SetGammaRamp();
            }
        }
    }
    store_swapFrameTime=Sys_Milliseconds()-store_renderFrameTime-startTime;
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    R_CheckAndApplyVidRestart();
}

void Image_ReleaseStreamed(GfxImage *image)
{
    if(!image->delayLoadPixels){
        return;
    }
    image->delayLoadPixels=false;
    int trackedBytes=image->cardMemory.platform[0];
    image->cardMemory.platform[0]=0;
    image->cardMemory.platform[1]=0;
    if(Dvar_GetBool(store_imageCreateDvar)){
        while(true){
            if(s_streamLock==0){
                if(__sync_add_and_fetch(&s_streamLockCount,1)==1){
                    if(s_streamLock==0){
                        break;
                    }
                }
                __sync_sub_and_fetch(&s_streamLockCount,1);
            }
            Sleep(0);
        }
        bool kept=Image_ReleaseStreamedResources(image);
        __sync_sub_and_fetch(&s_streamLockCount,1);
        if(!kept&&image->mapType==3){
            GfxImage *fallback=store_whiteImage;
            if(image->semantic==5){
                fallback=store_identityNormalMapImage;
            }else if(image->semantic==8){
                fallback=store_blackImage;
            }
            if(fallback!=nullptr&&fallback->texture.basemap!=nullptr){
                image->texture.basemap=fallback->texture.basemap;
                T6_COM_CALL(fallback->texture.basemap,1,unsigned int(WINAPI *)(void *));
            }
        }
    }
    __sync_fetch_and_sub(&store_totalExternalBytes,trackedBytes);
}

bool R_GetBackBufferData(int x,int y,int width,int height,int bytesPerPixel,unsigned char *buffer)
{
    (void)x;
    (void)y;
    (void)bytesPerPixel;
    ID3D11Texture2D *backBuf=nullptr;
    HRESULT hr=T6_COM_CALL(DX(swapChain),9,HRESULT(WINAPI *)(IDXGISwapChain *,unsigned int,const IID *,void **),0u,&IID_ID3D11Texture2D,reinterpret_cast<void **>(&backBuf));
    if(hr<0){
        return false;
    }
    unsigned int desc[11]={};
    T6_COM_CALL(backBuf,10,void(WINAPI *)(ID3D11Texture2D *,unsigned int *),desc);
    ID3D11Device *backBufDev=nullptr;
    T6_COM_CALL(backBuf,7,void(WINAPI *)(ID3D11Texture2D *,ID3D11Device **),&backBufDev);
    ID3D11Texture2D *srcTex=backBuf;
    if(desc[5]>1u){
        unsigned int resolveDesc[11];
        memcpy(resolveDesc,desc,sizeof(resolveDesc));
        resolveDesc[5]=1u;
        resolveDesc[6]=0u;
        resolveDesc[7]=0u;
        resolveDesc[8]=0u;
        resolveDesc[9]=0u;
        ID3D11Texture2D *resolvedTex=nullptr;
        hr=T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Texture2D **),resolveDesc,nullptr,&resolvedTex);
        if(hr<0){
            IUnknown_Release(backBuf);
            return false;
        }
        EnterCriticalSection(&s_criticalSectionDxDevice);
        T6_COM_CALL(DX(context),57,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int,ID3D11Texture2D *,unsigned int,unsigned int),resolvedTex,0u,backBuf,0u,desc[4]);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
        srcTex=resolvedTex;
        T6_COM_CALL(srcTex,10,void(WINAPI *)(ID3D11Texture2D *,unsigned int *),desc);
        IUnknown_Release(backBuf);
    }
    desc[7]=3u;
    desc[8]=0u;
    desc[9]=0x20000u;
    ID3D11Texture2D *stagingTex=nullptr;
    hr=T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Texture2D **),desc,nullptr,&stagingTex);
    if(hr<0||stagingTex==nullptr){
        IUnknown_Release(srcTex);
        return false;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,ID3D11Texture2D *),stagingTex,srcTex);
    IUnknown_Release(srcTex);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    hr=T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),stagingTex,0u,1u,0u,&mapped);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    if(hr<0){
        do{
            IUnknown_Release(stagingTex);
            bool retry=store_142155DFC!=0;
            stagingTex=nullptr;
            if(!retry)break;
        }while(true);
        return false;
    }
    const auto *srcBytes=static_cast<const unsigned char *>(mapped.pData);
    unsigned char *dstBytes=buffer;
    if(height>0){
        ptrdiff_t rowStep=static_cast<int>(mapped.RowPitch)-width*4;
        for(int row=0;row<height;++row){
            for(int col=0;col<width;++col){
                dstBytes[0]=srcBytes[2];
                dstBytes[1]=srcBytes[1];
                dstBytes[2]=srcBytes[0];
                srcBytes+=4;
                dstBytes+=3;
            }
            srcBytes+=rowStep;
        }
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int),stagingTex,0u);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    IUnknown_Release(stagingTex);
    return true;
}

unsigned char *R_TakeResampledScreenshot(int width,int height,int bytesPerPixel,int headerSize)
{
    (void)bytesPerPixel;
    int dispW=vidConfig.displayWidth;
    int dispH=vidConfig.displayHeight;
    int maxW=(width>=dispW)?width:dispW;
    int maxH=(height>=dispH)?height:dispH;
    size_t allocSize=static_cast<size_t>(headerSize+maxW*maxH*3);
    auto *buf=static_cast<unsigned char *>(malloc(allocSize));
    if(buf==nullptr){
        Store_ImageAllocFatal();
    }
    memset(buf,0,allocSize);
    if(!R_GetBackBufferData(0,0,vidConfig.displayWidth,vidConfig.displayHeight,3,buf+headerSize)){
        free(buf);
        return nullptr;
    }
    R_ResampleImage(vidConfig.displayWidth,vidConfig.displayHeight,width,height,3,buf+headerSize);
    return buf;
}

int r_draw_lit_static_modelCallback(jqBatch *batch,DrawLitWorkerCmd *inData)
{
    (void)batch;
    DrawLitWorkerCmd *cmd=inData;
    unsigned char drawListType=cmd->drawListType;
    va("%s %u/%u",s_drawListNames[drawListType],static_cast<unsigned int>(cmd->cmdBufPartitionIndex)+1u,static_cast<unsigned int>(cmd->cmdBufPartitionCount));
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
    GfxViewInfo *viewInfo=cmd->viewInfo;
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(ID3D11DeviceContext *,unsigned int),4u);
    GfxViewInfo localViewInfo;
    GfxDrawSurfListInfo localDrawLists[29];
    if(cmd->cmdBufPartitionCount>1){
        memcpy(&localViewInfo,viewInfo,sizeof(GfxViewInfo));
        localViewInfo.drawList=localDrawLists;
        memcpy(localDrawLists,viewInfo->drawList,sizeof(localDrawLists));
        Store_AdjustDrawSurfListToPartition(&localDrawLists[drawListType],cmd->cmdBufPartitionIndex,cmd->cmdBufPartitionCount);
        viewInfo=&localViewInfo;
    }
    if(drawListType==1||drawListType==4||drawListType==8||drawListType==11){
        R_DrawLitStaticModel(viewInfo,cmdBuf,drawListType);
    }
    Store_FinishDeferredCmdBuf(cmdBuf);
    return 0;
}

GfxImage *R_AllocateTempRenderTarget(unsigned short width,unsigned short height,const void *initialData)
{
    int slot=-1;
    for(int i=0;i<32;++i){
        if(s_tempRenderTargets[i].inUse==0){
            slot=i;
            break;
        }
    }
    if(slot<0){
        return nullptr;
    }
    s_tempRenderTargets[slot].inUse=2;
    GfxImage *image=s_tempRenderTargets[slot].image;
    image->width=width;
    image->height=height;
    if(image->texture.basemap!=nullptr){
        IUnknown_Release(image->texture.basemap);
    }
    unsigned int texDesc[11]={
        static_cast<unsigned int>(image->width),
        static_cast<unsigned int>(image->height),
        1u,
        1u,
        28u,
        1u,
        0u,
        0u,
        8u,
        0u,
        0u
    };
    struct SubresourceData {
        const void *pSysMem;
        unsigned int SysMemPitch;
        unsigned int SysMemSlicePitch;
    };
    SubresourceData subData{initialData,static_cast<unsigned int>(width)*4u,0u};
    ID3D11Resource *tex=nullptr;
    do{
        T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const SubresourceData *,ID3D11Resource **),texDesc,&subData,&tex);
    }while(store_142155DFC!=0);
    unsigned int srvDesc[6]={texDesc[4],4u,0u,0xFFFFFFFFu,0u,0u};
    do{
        T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),tex,srvDesc,&image->texture.basemap);
    }while(store_142155DFC!=0);
    IUnknown_Release(tex);
    return image;
}

void R_ShareRenderTargetMip(int imageProgType,StoreRenderTarget *target,GfxImage *sourceImage,unsigned int format,unsigned int mipLevel)
{
    unsigned short w=static_cast<unsigned short>(sourceImage->width>>mipLevel);
    unsigned short h=static_cast<unsigned short>(sourceImage->height>>mipLevel);
    target->image=Image_AllocProg(imageProgType,5,0);
    target->width=w;
    target->height=h;
    ID3D11Resource *res=nullptr;
    T6_COM_CALL(sourceImage->texture.basemap,7,void(WINAPI *)(void *,ID3D11Resource **),&res);
    unsigned int rtvDesc[6]={format,4u,mipLevel,0u,0u,0u};
    T6_COM_CALL(DX(device),9,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,void **),res,rtvDesc,&target->colorView);
    unsigned int srvDesc[6]={format,4u,mipLevel,1u,0u,0u};
    do{
        T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),res,srvDesc,&target->image->texture.basemap);
    }while(store_142155DFC!=0);
    IUnknown_Release(res);
}

void R_InitSizedRenderTargetImage(int imageProgType,int fullscreen,int picmip,unsigned int format,int usage,StoreRenderTarget *target,bool allocateDepth)
{
    (void)fullscreen;
    (void)usage;
    int sceneW=static_cast<int>(vidConfig.sceneWidth);
    int sceneH=static_cast<int>(vidConfig.sceneHeight);
    int shiftedW=sceneW>>picmip;
    int shiftedH=sceneH>>picmip;
    unsigned short w=static_cast<unsigned short>(shiftedW<=1?1:shiftedW);
    unsigned short h=static_cast<unsigned short>(shiftedH<=1?1:shiftedH);
    Store_ImageSetupRenderTarget(imageProgType,w,h,format,1,target);
    if(allocateDepth){
        unsigned int msType=DX(multiSampleType);
        bool useMsaa=(imageProgType==9&&msType>1u);
        unsigned int depthFmt=store_depthTextureFormat;
        unsigned int texFmt=depthFmt;
        if(depthFmt==0x28u){
            texFmt=0x27u;
        }else if(depthFmt==0x2Du){
            texFmt=0x2Cu;
        }else if(depthFmt==0x14u){
            texFmt=0x13u;
        }
        unsigned int texDesc[11]={
            w,
            h,
            1u,
            1u,
            texFmt,
            useMsaa?msType:1u,
            useMsaa?DX(multiSampleQuality):0u,
            0u,
            0x48u,
            0u,
            0u
        };
        ID3D11Resource *depthTex=nullptr;
        T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Resource **),texDesc,nullptr,&depthTex);
        unsigned int dsvDesc[6]={store_depthTextureFormat,useMsaa?5u:3u,0u,0u,0u,0u};
        T6_COM_CALL(DX(device),10,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,void **),depthTex,dsvDesc,&target->depthView);
        IUnknown_Release(depthTex);
    }
    for(int platform=0;platform<2;++platform){
        unsigned int baseW=(platform==1)?640u:static_cast<unsigned int>(sceneW);
        unsigned int baseH=(platform==1)?480u:static_cast<unsigned int>(sceneH);
        unsigned int pw=baseW>>picmip;
        unsigned int ph=baseH>>picmip;
        unsigned short mw=static_cast<unsigned short>(pw<=1u?1u:pw);
        unsigned short mh=static_cast<unsigned short>(ph<=1u?1u:ph);
        target->image->cardMemory.platform[platform]=static_cast<int>(Store_ImageMipBytes(format,mw,mh,1u));
    }
}

GfxImage *R_CreateDepthReadImage(int imageProgType,StoreRenderTarget *target)
{
    GfxImage *image=Image_AllocProg(imageProgType,5,0);
    ID3D11Resource *res=nullptr;
    T6_COM_CALL(target->depthView,7,void(WINAPI *)(void *,ID3D11Resource **),&res);
    unsigned int dsvDesc[6]={};
    T6_COM_CALL(target->depthView,8,void(WINAPI *)(void *,unsigned int *),dsvDesc);
    unsigned int srvFmt=dsvDesc[0];
    if(srvFmt==0x28u){
        srvFmt=0x29u;
    }else if(srvFmt==0x2Du){
        srvFmt=0x2Eu;
    }else if(srvFmt==0x14u){
        srvFmt=0x15u;
    }
    unsigned int srvDim=0u;
    if(dsvDesc[1]==3u){
        srvDim=4u;
    }else if(dsvDesc[1]==5u){
        srvDim=6u;
    }
    unsigned int srvDesc[6]={srvFmt,srvDim,0u,0xFFFFFFFFu,0u,0u};
    do{
        T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),res,srvDesc,&image->texture.basemap);
    }while(store_142155DFC!=0);
    IUnknown_Release(res);
    image->width=target->width;
    image->height=target->height;
    image->depth=1;
    return image;
}

void R_InitUI3DRenderTarget(int width,int height,int location,bool allocatePingPongBuffer)
{
    (void)location;
    if(DX(nvStereoHandle)!=nullptr){
        NvAPI_Stereo_SetSurfaceCreationMode(DX(nvStereoHandle),2);
    }
    Store_InitSizedTargetWithDepth(27,width,height,0,28,0,&store_renderTargets[17]);
    if(allocatePingPongBuffer){
        Store_InitSizedTargetWithDepth(28,width,height,0,28,0,&store_renderTargets[18]);
    }
    if(DX(nvStereoHandle)!=nullptr){
        NvAPI_Stereo_SetSurfaceCreationMode(DX(nvStereoHandle),0);
    }
}

void R_UploadModelLighting(const GfxModelLightingPatch *patchList,unsigned int patchCount)
{
    if(patchCount==0){
        return;
    }
    int curImg=static_cast<int>(modelLightGlob.currentImage);
    int idx=curImg&1;
    modelLightGlob.currentImage=static_cast<unsigned int>(curImg+1);
    void *stagingImg=modelLightGlob.stagingImages[idx];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    do{
        T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),stagingImg,0u,2u,0u,&modelLightGlob.lockedBox);
    }while(store_142155DFC!=0);
    if(modelLightGlob.buffer==nullptr){
        size_t bufBytes=static_cast<size_t>(modelLightGlob.lockedBox.DepthPitch)*4u;
        modelLightGlob.buffer=static_cast<unsigned char *>(::operator new[](bufBytes));
        memset(modelLightGlob.buffer,0,static_cast<size_t>(modelLightGlob.lockedBox.DepthPitch)*4u);
    }
    unsigned int depthPitch=modelLightGlob.lockedBox.DepthPitch;
    unsigned int rowPitch=modelLightGlob.lockedBox.RowPitch;
    unsigned int outIdx=0;
    unsigned int zBase=8;
    for(int z=0;z<4;++z){
        unsigned int yOff=zBase;
        for(int y=0;y<4;++y){
            s_modelLightingSampleOffset[outIdx+0]=yOff-8;
            s_modelLightingSampleOffset[outIdx+1]=yOff-4;
            s_modelLightingSampleOffset[outIdx+2]=yOff;
            s_modelLightingSampleOffset[outIdx+3]=yOff+4;
            yOff+=rowPitch;
            outIdx+=4;
        }
        zBase+=depthPitch;
    }
    s_modelLightingRowPitch=rowPitch;
    s_modelLightingDepthDelta=depthPitch-rowPitch*3u;
    for(unsigned int i=0;i<patchCount;++i){
        const GfxModelLightingPatch *patch=&patchList[i];
        unsigned int handle=patch->modelLightingIndex;
        unsigned int xOff=(handle&0x7Fu)<<4;
        unsigned int yRow=((handle>>5)&0x7FFFFFCu)*s_modelLightingRowPitch;
        unsigned char *dst=modelLightGlob.buffer+yRow+xOff;
        R_ConvertModelLightingSample(&patch->colors,dst);
    }
    memcpy(modelLightGlob.lockedBox.pData,modelLightGlob.buffer,static_cast<size_t>(modelLightGlob.lockedBox.DepthPitch)*4u);
    T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),stagingImg,0u);
    modelLightGlob.lockedBox.pData=nullptr;
    ID3D11Resource *dstTex=nullptr;
    T6_COM_CALL(modelLightGlob.image->texture.basemap,7,void(WINAPI *)(void *,ID3D11Resource **),&dstTex);
    T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dstTex,stagingImg);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    IUnknown_Release(dstTex);
}

void R_SetQuadMeshData(GfxMeshData *mesh,float x,float y,float w,float h)
{
    unsigned int mapType=(mesh->vb.used!=0)?5u:4u;
    ID3D11Buffer *vb=mesh->vb.buffer;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    do{
        T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),vb,0u,mapType,0u,&mapped);
    }while(store_142155DFC!=0);
    mesh->vb.verts=static_cast<unsigned char *>(mapped.pData);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    unsigned int *idxWords=reinterpret_cast<unsigned int *>(mesh->indices);
    idxWords[0]=0x00000003u;
    idxWords[1]=0x00020002u;
    idxWords[2]=0x00010000u;
    auto *verts=reinterpret_cast<GfxVertex *>(mesh->vb.verts);
    float x1=x+w;
    float y1=y+h;
    verts[0].xyzw[0]=x;
    verts[0].xyzw[1]=y;
    verts[0].xyzw[2]=0.0f;
    verts[0].xyzw[3]=1.0f;
    verts[0].color=0xFFFFFFFFu;
    verts[0].texCoord[0]=0.0f;
    verts[0].texCoord[1]=0.0f;
    verts[0].normal=0x3FFE7F7Fu;

    verts[1].xyzw[0]=x1;
    verts[1].xyzw[1]=y;
    verts[1].xyzw[2]=0.0f;
    verts[1].xyzw[3]=1.0f;
    verts[1].color=0xFFFFFFFFu;
    verts[1].texCoord[0]=1.0f;
    verts[1].texCoord[1]=0.0f;
    verts[1].normal=0x3FFE7F7Fu;

    verts[2].xyzw[0]=x1;
    verts[2].xyzw[1]=y1;
    verts[2].xyzw[2]=0.0f;
    verts[2].xyzw[3]=1.0f;
    verts[2].color=0xFFFFFFFFu;
    verts[2].texCoord[0]=1.0f;
    verts[2].texCoord[1]=1.0f;
    verts[2].normal=0x3FFE7F7Fu;

    verts[3].xyzw[0]=x;
    verts[3].xyzw[1]=y1;
    verts[3].xyzw[2]=0.0f;
    verts[3].xyzw[3]=1.0f;
    verts[3].color=0xFFFFFFFFu;
    verts[3].texCoord[0]=0.0f;
    verts[3].texCoord[1]=1.0f;
    verts[3].normal=0x3FFE7F7Fu;

    if(mesh->vb.verts!=nullptr){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned int),mesh->vb.buffer,0u);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
        mesh->vb.verts=nullptr;
    }
    mesh->indexCount=6;
    mesh->vb.used=128;
}

void R_ForceDefaultSamplers()
{
    for(unsigned int i=0;i<16;++i){
        GfxImage *white=store_whiteImage;
        if(gfxCmdBufState.samplerTexture[i]!=white){
            gfxCmdBufState.samplerTexture[i]=white;
            T6_COM_CALL(gfxCmdBufState.prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,GfxImage *),i,1u,white);
        }
        if(gfxCmdBufState.refSamplerState[i]!=1){
            gfxCmdBufState.refSamplerState[i]=1;
            if(gfxCmdBufState.samplerState[i]!=1u){
                R_HW_ForceSamplerState(gfxCmdBufState.prim.device,i,1u);
                gfxCmdBufState.samplerState[i]=1u;
            }
        }
    }
}

void BinkMoviePlayer_ReleaseImages(CinematicTextureSet *textureSet)
{
    Image_Release(&textureSet->drawImageY);
    Image_Release(&textureSet->drawImageCr);
    Image_Release(&textureSet->drawImageCb);
    Image_Release(&textureSet->drawImageA);
    for(int i=0;i<cinematicBinkGlob.binkTextureSet.bink_buffers.TotalFrames;++i){
        BINKFRAMETEXTURES *tex=&cinematicBinkGlob.binkTextureSet.textures[i];
        if(tex->Ytexture!=nullptr){
            IUnknown_Release(tex->Ytexture);
        }
        if(tex->cRtexture!=nullptr){
            IUnknown_Release(tex->cRtexture);
        }
        if(tex->cBtexture!=nullptr){
            IUnknown_Release(tex->cBtexture);
        }
        if(tex->Atexture!=nullptr){
            IUnknown_Release(tex->Atexture);
        }
    }
}

int BinkMoviePlayer_MakeBinkTexturePC(unsigned int width,unsigned int height,int sysMem,DXGI_FORMAT format,unsigned int bytesPerPixel,ID3D11Texture2D **texture,void **ptr,unsigned int *pitch,unsigned int *outSize)
{
    // The server's (00A995F0) creates the texture in `format` and reports width*height*bytesPerPixel. The Store's was
    // specialised to what every caller passes, DXGI_FORMAT_R8_UNORM and 1: it still takes both, and reads neither.
    (void)format;
    (void)bytesPerPixel;
    unsigned int texDesc[11]={
        width,
        height,
        1u,
        1u,
        0x3Du,
        1u,
        0u,
        (sysMem!=0)?3u:2u,
        (sysMem!=0)?0u:8u,
        (sysMem!=0)?0x30000u:0x10000u,
        0u
    };
    ID3D11Texture2D *tex=nullptr;
    HRESULT hr=T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Texture2D **),texDesc,nullptr,&tex);
    if(hr<0){
        if(tex!=nullptr){
            IUnknown_Release(tex);
        }
        return 0;
    }
    *texture=tex;
    *outSize=width*height;
    if(ptr!=nullptr&&pitch!=nullptr){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex,0u,1u,0u,&mapped);
        *pitch=mapped.RowPitch;
        *ptr=mapped.pData;
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int),tex,0u);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    return 1;
}

void BinkMoviePlayer_MakeBinkDrawTextures()
{
    BINKFRAMEBUFFERS &bb=cinematicBinkGlob.binkTextureSet.bink_buffers;
    BINKFRAMETEXTURES &td=cinematicBinkGlob.binkTextureSet.tex_draw;
    CinematicTextureSet &ts=cinematicBinkGlob.textureSet;
    td.Atexture=nullptr;
    td.cRtexture=nullptr;
    td.cBtexture=nullptr;
    td.Ytexture=nullptr;
    ts.drawImageY.texture.basemap=nullptr;
    ts.drawImageCr.texture.basemap=nullptr;
    ts.drawImageCb.texture.basemap=nullptr;
    ts.drawImageA.texture.basemap=nullptr;
    unsigned int srvDesc[6]={0x3Du,4u,0u,1u,0u,0u};
    auto createDrawPlane=[&](int allocate,unsigned int w,unsigned int h,ID3D11Texture2D **outTex,unsigned int *outSize,GfxImage *img){
        if(allocate==0){
            return;
        }
        unsigned int texDesc[11]={w,h,1u,1u,0x3Du,1u,0u,2u,8u,0x10000u,0u};
        ID3D11Texture2D *tex=nullptr;
        HRESULT hr=T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Texture2D **),texDesc,nullptr,&tex);
        if(hr>=0){
            *outTex=tex;
            *outSize=w*h;
        }else if(tex!=nullptr){
            IUnknown_Release(tex);
        }
        img->width=static_cast<unsigned short>(w);
        img->height=static_cast<unsigned short>(h);
        img->depth=1;
        img->mapType=3;
        T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Texture2D *,const unsigned int *,ID3D11ShaderResourceView **),*outTex,srvDesc,&img->texture.basemap);
    };
    createDrawPlane(bb.Frames[0].YPlane.Allocate,bb.YABufferWidth,bb.YABufferHeight,&td.Ytexture,&td.Ysize,&ts.drawImageY);
    createDrawPlane(bb.Frames[0].cRPlane.Allocate,bb.cRcBBufferWidth,bb.cRcBBufferHeight,&td.cRtexture,&td.cRsize,&ts.drawImageCr);
    createDrawPlane(bb.Frames[0].cBPlane.Allocate,bb.cRcBBufferWidth,bb.cRcBBufferHeight,&td.cBtexture,&td.cBsize,&ts.drawImageCb);
    createDrawPlane(bb.Frames[0].APlane.Allocate,bb.YABufferWidth,bb.YABufferHeight,&td.Atexture,&td.Asize,&ts.drawImageA);
}

void BinkMoviePlayer_UnlockTextures()
{
    EnterCriticalSection(&s_criticalSectionDxDevice);
    for(int i=0;i<cinematicBinkGlob.binkTextureSet.bink_buffers.TotalFrames;++i){
        BINKFRAMETEXTURES *tex=&cinematicBinkGlob.binkTextureSet.textures[i];
        BINKFRAMEPLANESET *planes=&cinematicBinkGlob.binkTextureSet.bink_buffers.Frames[i];
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),tex->Ytexture,0u);
        planes->YPlane.Buffer=nullptr;
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),tex->cRtexture,0u);
        planes->cRPlane.Buffer=nullptr;
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),tex->cBtexture,0u);
        planes->cBPlane.Buffer=nullptr;
        if(tex->Atexture!=nullptr){
            T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),tex->Atexture,0u);
            planes->APlane.Buffer=nullptr;
        }
    }
    unsigned int frameNum=cinematicBinkGlob.binkTextureSet.bink_buffers.FrameNum;
    if(BinkGetRects(cinematicBinkGlob.current.bink,0u)>0){
        BINKFRAMETEXTURES *src=&cinematicBinkGlob.binkTextureSet.textures[frameNum];
        BINKFRAMETEXTURES *dst=&cinematicBinkGlob.binkTextureSet.tex_draw;
        T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dst->Ytexture,src->Ytexture);
        T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dst->cRtexture,src->cRtexture);
        T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dst->cBtexture,src->cBtexture);
        if(src->Atexture!=nullptr){
            T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dst->Atexture,src->Atexture);
        }
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

void BinkMoviePlayer_LockTextures()
{
    EnterCriticalSection(&s_criticalSectionDxDevice);
    for(int i=0;i<cinematicBinkGlob.binkTextureSet.bink_buffers.TotalFrames;++i){
        BINKFRAMETEXTURES *tex=&cinematicBinkGlob.binkTextureSet.textures[i];
        BINKFRAMEPLANESET *planes=&cinematicBinkGlob.binkTextureSet.bink_buffers.Frames[i];
        unsigned int mapType=(static_cast<unsigned int>(i)==cinematicBinkGlob.binkTextureSet.bink_buffers.FrameNum)?2u:1u;
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if(T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex->Ytexture,0u,mapType,0u,&mapped)>=0){
            planes->YPlane.Buffer=mapped.pData;
            planes->YPlane.BufferPitch=mapped.RowPitch;
        }
        if(T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex->cRtexture,0u,mapType,0u,&mapped)>=0){
            planes->cRPlane.Buffer=mapped.pData;
            planes->cRPlane.BufferPitch=mapped.RowPitch;
        }
        if(T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex->cBtexture,0u,mapType,0u,&mapped)>=0){
            planes->cBPlane.Buffer=mapped.pData;
            planes->cBPlane.BufferPitch=mapped.RowPitch;
        }
        if(tex->Atexture!=nullptr){
            if(T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex->Atexture,0u,mapType,0u,&mapped)>=0){
                planes->APlane.Buffer=mapped.pData;
                planes->APlane.BufferPitch=mapped.RowPitch;
            }
        }
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

unsigned int R_GetDirectDrawAvailableVidMem(GUID *guid)
{
    void *dd=nullptr;
    if(DirectDrawCreateEx(guid,&dd,&IID_IDirectDraw7,nullptr)<0){
        return 0;
    }
    unsigned int caps[4]={0x10000000u,0u,0u,0u};
    unsigned int totalMem=0;
    unsigned int freeMem=0;
    HRESULT hr=T6_COM_CALL(dd,23,HRESULT(WINAPI *)(void *,const unsigned int *,unsigned int *,unsigned int *),caps,&totalMem,&freeMem);
    IUnknown_Release(dd);
    return (hr<0)?0u:totalMem;
}

unsigned int R_GetDirectDrawTotalVidMem(GUID *guid)
{
    void *dd=nullptr;
    if(DirectDrawCreateEx(guid,&dd,&IID_IDirectDraw7,nullptr)<0){
        return 0;
    }
    HWND desktop=GetDesktopWindow();
    HWND hwnd=CreateWindowExA(0,"static","dummy",0,0,0,1,1,desktop,nullptr,nullptr,nullptr);
    if(hwnd==nullptr){
        IUnknown_Release(dd);
        return 0;
    }
    if(T6_COM_CALL(dd,20,HRESULT(WINAPI *)(void *,HWND,unsigned int),hwnd,0x11u)<0){
        DestroyWindow(hwnd);
        IUnknown_Release(dd);
        return 0;
    }
    unsigned int caps[4]={0x4000u,0u,0u,0u};
    unsigned int totalMem=0;
    unsigned int freeMem=0;
    HRESULT hr=T6_COM_CALL(dd,23,HRESULT(WINAPI *)(void *,const unsigned int *,unsigned int *,unsigned int *),caps,&totalMem,&freeMem);
    DestroyWindow(hwnd);
    IUnknown_Release(dd);
    return (hr<0)?0u:totalMem;
}
#endif
