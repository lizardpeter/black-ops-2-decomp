#define T6_SOURCE "gfx_d3d/r_state.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/win_common.h"
#include <string.h>

extern int store_142155DFC;
extern const dvar_t *store_imageCreateDvar;
extern const dvar_t *sm_polygonOffsetBias;
extern const dvar_t *sm_polygonOffsetScale;
extern const dvar_t *r_texFilterQuality;
extern GfxStateBits *varGfxStateBits;
extern ID3D11SamplerState *s_samplerStates[256];
extern GfxWorldDraw *g_worldDraw;
extern "C" {
extern StoreRenderTarget store_renderTargets[72];
extern unsigned store_shaderImageSlotCount;
extern volatile int store_totalExternalBytes;
extern const char *store_codeImageNames[55];
extern GfxImage *store_grayImage;
extern GfxWorld *store_world;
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
#endif
