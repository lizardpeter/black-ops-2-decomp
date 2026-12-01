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
extern "C" {
extern StoreRenderTarget store_renderTargets[72];
extern unsigned store_shaderImageSlotCount;
extern volatile int store_totalExternalBytes;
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
const unsigned MATERIAL_SHADER_ARGUMENT_SIZE=16;  // sizeof(MaterialShaderArgument) on x64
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
    ID3D11InputLayout *layout=decl?decl->decl[state->prim.vertDeclType]:nullptr;
    if(state->prim.vertexDecl!=layout) {  // IASetInputLayout (slot 17)
        T6_COM_CALL(state->prim.device,17,void(WINAPI *)(ID3D11DeviceContext *,ID3D11InputLayout *),layout);
        state->prim.vertexDecl=layout;
        decl=pass->vertexDecl;
    }
    if(decl->decl[state->prim.vertDeclType]==nullptr) {
        Com_Error(ERR_FATAL,"Vertex type %i doesn't have the information used by shader %s in material %s\n",
                  state->prim.vertDeclType,shader->name,state->material->name);
    }
    if(state->vertexShader!=shader) {  // VSSetShader (slot 11)
        T6_COM_CALL(state->prim.device,11,void(WINAPI *)(ID3D11DeviceContext *,ID3D11VertexShader *,void *,unsigned),
                    shader?shader->vs:nullptr,nullptr,0u);
        state->vertexShader=shader;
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
        const auto *args=reinterpret_cast<const unsigned char *>(pass->args)+
                         static_cast<unsigned>(pass->perPrimArgCount+pass->perObjArgCount)*MATERIAL_SHADER_ARGUMENT_SIZE;
        R_SetPassShaderStableArguments(context,pass->stableArgCount,reinterpret_cast<const MaterialShaderArgument *>(args));
    }
}
#endif
