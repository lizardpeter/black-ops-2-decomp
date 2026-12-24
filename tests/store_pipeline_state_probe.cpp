#include <cstdarg>
#include <cstdio>
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/win_common.h"
#include "ui/ui.h"
#include <cstring>
#include <cstdlib>
#include <cstdint>

extern "C" { int alwaysfails; }
const dvar_t *store_imageCreateDvar;
const dvar_t *sm_polygonOffsetBias;
const dvar_t *sm_polygonOffsetScale;
const dvar_t *r_texFilterQuality;
GfxStateBits *varGfxStateBits;
GfxGlobals r_glob;
const dvar_t *r_swrk_override_characterDissolveColor;
GfxCmdBufSourceState gfxCmdBufSourceState;
GfxCmdBufState gfxCmdBufState;
materialCommands_t tess;
extern const StoreCmdBufContext gfxCmdBufContext={&gfxCmdBufSourceState,&gfxCmdBufState};
extern const GfxViewParms g_identityViewParms={};
extern const CustomCodeConstantMapping g_customVertexCodeConstMapping[37]={};
extern const CustomCodeConstantMapping g_customPixelCodeConstMapping[41]={};
extern unsigned int (*const rb_tessTable[16])(const GfxDrawSurfListArgs *)={};
extern "C" {Material *store_sortedMaterials[4352];}
ID3D11SamplerState *s_samplerStates[256];
extern "C" {
StoreRenderTarget store_renderTargets[72];
unsigned store_shaderImageSlotCount;
volatile int store_totalExternalBytes;
}

static void *devSlots[32],*ctxSlots[64],*viewSlots[16],*imgViewSlots[16],*srcResSlots[4],*dstResSlots[4];
static void **devObj=devSlots,**ctxObj=ctxSlots,**viewObj=viewSlots,**imgViewObj=imgViewSlots,**srcResObj=srcResSlots,**dstResObj=dstResSlots;
ID3D11Device *device=reinterpret_cast<ID3D11Device *>(&devObj);
ID3D11DeviceContext *context=reinterpret_cast<ID3D11DeviceContext *>(&ctxObj);
ID3D11Buffer *constBuffer[4]={
    reinterpret_cast<ID3D11Buffer *>(0xCB00),
    reinterpret_cast<ID3D11Buffer *>(0xCB01),
    reinterpret_cast<ID3D11Buffer *>(0xCB02),
    reinterpret_cast<ID3D11Buffer *>(0xCB03)
};

struct Event {unsigned id,words[12];};
struct Capture {
    unsigned n,bad;
    int externalBytes;
    uintptr_t ret;
    GfxStateBits stateBits;
    uintptr_t shaderOut;
    uintptr_t samplerSlot;
    int dynUsed,dynTotal;
    Event events[32];
    alignas(16) unsigned char state[0x5420];  // GfxCmdBufState is 16-byte aligned (its __m128 constants)
    unsigned char cbMapped[4][64];
    unsigned char dynMapped[128];
    unsigned char linkBlock[0x100];
    alignas(16) unsigned char stableOut[64];   // R_SetupPass: prim.constants[0] for its stable arguments
    unsigned long long stableTags[16];         // R_SetupPass: vertexConstState[0]
};
static Capture cap;
static int *retryPtr;
static unsigned repeatCount,leftCount,rtvDim,rtvFmt;
static unsigned char progData[64],cbSrc[4][0x990],mappedBuf[4][0x990],dynMappedBuf[512],fakeBackEnd[0x4be9e0];
static dvar_t dvarLoad,dvarBias,dvarScale,dvarTexQual;

static Event &ev(unsigned id){auto &e=cap.events[cap.n++];e.id=id;return e;}
static int WINAPI mockAtoi(const char *s){ev(1);return atoi(s);}
static double WINAPI mockAtof(const char *s){ev(2);return atof(s);}
bool Dvar_GetBool(const dvar_t *d){return d&&(d->type==1?d->current.enabled:mockAtoi(d->current.string)!=0);}
int Dvar_GetInt(const dvar_t *d){
    if(!d)return 0;
    if(d->type==6||d->type==7)return d->current.integer;
    if(d->type==1)return d->current.enabled;
    if(d->type==2)return static_cast<int>(d->current.value);
    return mockAtoi(d->current.string);
}
float Dvar_GetFloat(const dvar_t *d){
    if(!d)return 0.0f;
    if(d->type==2)return d->current.value;
    if(d->type==6)return static_cast<float>(d->current.integer);
    return static_cast<float>(mockAtof(d->current.string));
}

static void WINAPI mockEnterCrit(void *){ev(301);}
static void WINAPI mockLeaveCrit(void *){ev(302);}
void Sys_EnterCriticalSection(CriticalSection){ev(301);}
void Sys_LeaveCriticalSection(CriticalSection){ev(302);}

static void WINAPI mockComError(int code,const char *,int vtype,const char *vsName,const char *matName){
    auto &e=ev(303);
    e.words[0]=static_cast<unsigned>(code);
    e.words[1]=static_cast<unsigned>(vtype);
    e.words[2]=vsName?static_cast<unsigned>(vsName[0]):0;
    e.words[3]=matName?static_cast<unsigned>(matName[0]):0;
}
void Com_Error(errorParm_t code,const char *fmt,...){
    __builtin_va_list ap;
    __builtin_va_start(ap,fmt);
    int vtype=__builtin_va_arg(ap,int);
    const char *vsName=__builtin_va_arg(ap,const char *);
    const char *matName=__builtin_va_arg(ap,const char *);
    __builtin_va_end(ap);
    mockComError(code,fmt,vtype,vsName,matName);
}

// The original R_SetupPass's call to R_SetPassShaderStableArguments goes to the reconstruction too, so both sides
// run the same callee and the pass's stable arguments (three literal vertex constants) show in the capture.
static void WINAPI stableArgsBridge(const StoreCmdBufContext *ctx,unsigned count,const MaterialShaderArgument *arg){
    R_SetPassShaderStableArguments(ctx,count,arg);
}
static MaterialShaderArgument passArgs[6];
static float stableLiterals[3][4];

static void stepRetry(){
    *retryPtr=--leftCount?1:0;
    if(!leftCount)leftCount=repeatCount;
}
static HRESULT WINAPI mockCreateVS(void *self,const void *bc,__SIZE_TYPE__ sz,void *link,void **out){
    if(self!=&devObj||link!=nullptr)++cap.bad;
    auto &e=ev(12);e.words[0]=bc==progData?1:0;e.words[1]=static_cast<unsigned>(sz);
    *out=reinterpret_cast<void *>(0x55AA12);
    stepRetry();
    return 0;
}
static HRESULT WINAPI mockCreatePS(void *self,const void *bc,__SIZE_TYPE__ sz,void *link,void **out){
    if(self!=&devObj||link!=nullptr)++cap.bad;
    auto &e=ev(15);e.words[0]=bc==progData?1:0;e.words[1]=static_cast<unsigned>(sz);
    *out=reinterpret_cast<void *>(0x55AA15);
    return 0;
}
static HRESULT WINAPI mockCreateBlend(void *self,const void *desc,void **out){
    if(self!=&devObj)++cap.bad;
    auto &e=ev(20);memcpy(e.words,desc,40);
    const auto *b=static_cast<const unsigned char *>(desc);
    for(unsigned i=40;i<0x108;++i)if(b[i])++cap.bad;
    *out=reinterpret_cast<void *>(0xB1E0D0);
    stepRetry();
    return 0;
}
static HRESULT WINAPI mockCreateDS(void *self,const void *desc,void **out){
    if(self!=&devObj)++cap.bad;
    auto &e=ev(21);memcpy(e.words,desc,48);e.words[11]^=static_cast<const unsigned *>(desc)[12];
    *out=reinterpret_cast<void *>(0xDE57E0);
    stepRetry();
    return 0;
}
static HRESULT WINAPI mockCreateRast(void *self,const void *desc,void **out){
    if(self!=&devObj)++cap.bad;
    auto &e=ev(22);memcpy(e.words,desc,40);
    *out=reinterpret_cast<void *>(0x8A57E0);
    stepRetry();
    return 0;
}
static HRESULT WINAPI mockCreateSampler(void *self,const unsigned *desc,void **out){
    if(self!=&devObj)++cap.bad;
    auto &e=ev(23);
    for(unsigned i=0;i<7;++i)e.words[i]=desc[i];
    e.words[7]=desc[11];
    e.words[8]=desc[12];
    *out=reinterpret_cast<void *>(0x5A3F10);
    stepRetry();
    return 0;
}
static void WINAPI mockPSSetSRV(void *self,unsigned slot,unsigned count,void *const *views){
    if(self!=&ctxObj||count!=1)++cap.bad;
    auto &e=ev(108);e.words[0]=slot;
    uintptr_t v=reinterpret_cast<uintptr_t>(views);
    e.words[1]=(v<0x100000)?static_cast<unsigned>(v):(*views?static_cast<unsigned>(reinterpret_cast<uintptr_t>(*views)&0xffffu):0u);
}
static void WINAPI mockPSSetShader(void *self,void *ps,void *inst,unsigned count){
    if(self!=&ctxObj||inst!=nullptr||count!=0)++cap.bad;
    auto &e=ev(109);e.words[0]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(ps));
}
static void WINAPI mockPSSetSamplers(void *self,unsigned slot,unsigned count,void *const *samplers){
    if(self!=&ctxObj||count!=1)++cap.bad;
    auto &e=ev(110);e.words[0]=slot;e.words[1]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(*samplers));
}
static void WINAPI mockVSSetShader(void *self,void *vs,void *inst,unsigned count){
    if(self!=&ctxObj||inst!=nullptr||count!=0)++cap.bad;
    auto &e=ev(111);e.words[0]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(vs));
}
static void WINAPI mockDrawIndexed(void *self,unsigned indexCount,unsigned startIndex,int baseVert){
    if(self!=&ctxObj)++cap.bad;
    auto &e=ev(112);e.words[0]=indexCount;e.words[1]=startIndex;e.words[2]=static_cast<unsigned>(baseVert);
}
static HRESULT WINAPI mockMap(void *self,void *res,unsigned sub,unsigned type,unsigned flags,void *mapped){
    if(self!=&ctxObj)++cap.bad;
    uintptr_t r=reinterpret_cast<uintptr_t>(res);
    if(r==0xD100||r==0xD200){
        auto &e=ev(114);e.words[0]=static_cast<unsigned>(r);e.words[1]=sub;e.words[2]=type;e.words[3]=flags;
        struct {void *pData;unsigned rp,dp;} m={dynMappedBuf,0,0};
        memcpy(mapped,&m,sizeof(m));
        stepRetry();
        return 0;
    }
    unsigned idx=static_cast<unsigned>(r-0xCB00);
    if(idx>=4)++cap.bad;
    auto &e=ev(114);e.words[0]=idx;e.words[1]=sub;e.words[2]=type;e.words[3]=flags;
    struct {void *pData;unsigned rp,dp;} m={mappedBuf[idx&3],0,0};
    memcpy(mapped,&m,sizeof(m));
    return 0;
}
static void WINAPI mockUnmap(void *self,void *res,unsigned sub){
    if(self!=&ctxObj)++cap.bad;
    uintptr_t r=reinterpret_cast<uintptr_t>(res);
    auto &e=ev(115);
    e.words[0]=(r==0xD100||r==0xD200)?static_cast<unsigned>(r):static_cast<unsigned>(r-0xCB00);
    e.words[1]=sub;
}
static void WINAPI mockIASetLayout(void *self,void *layout){
    if(self!=&ctxObj)++cap.bad;
    auto &e=ev(117);e.words[0]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(layout));
}
static void WINAPI mockIASetVB(void *self,unsigned first,unsigned count,void *const *bufs,const unsigned *strides,const unsigned *offs){
    if(self!=&ctxObj||count==0||first+count>3)++cap.bad;
    auto &e=ev(118);e.words[0]=first;e.words[1]=count;
    for(unsigned i=0;i<count;++i){
        e.words[2+i*3]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(bufs[i]));
        e.words[3+i*3]=strides[i];
        e.words[4+i*3]=offs[i];
    }
}
static void WINAPI mockIASetIB(void *self,void *ib,unsigned fmt,unsigned off){
    if(self!=&ctxObj)++cap.bad;
    auto &e=ev(119);e.words[0]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(ib));e.words[1]=fmt;e.words[2]=off;
}
static void WINAPI mockOMSetBlend(void *self,void *bs,const float *factor,unsigned mask){
    if(self!=&ctxObj||factor!=nullptr)++cap.bad;
    auto &e=ev(135);e.words[0]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(bs));e.words[1]=mask;
}
static void WINAPI mockOMSetDS(void *self,void *ds,unsigned ref){
    if(self!=&ctxObj)++cap.bad;
    auto &e=ev(136);e.words[0]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(ds));e.words[1]=ref;
}
static void WINAPI mockRSSetState(void *self,void *rs){
    if(self!=&ctxObj)++cap.bad;
    auto &e=ev(143);e.words[0]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(rs));
}
static void WINAPI mockRSSetVP(void *self,unsigned count,const float *vp){
    if(self!=&ctxObj)++cap.bad;
    auto &e=ev(144);e.words[0]=count;memcpy(e.words+1,vp,24);
}
static void WINAPI mockCopyResource(void *self,void *dst,void *src){
    if(self!=&ctxObj||dst!=&dstResObj||src!=&srcResObj)++cap.bad;
    ev(147);
}
static void WINAPI mockResolveSubresource(void *self,void *dst,unsigned dstSub,void *src,unsigned srcSub,unsigned fmt){
    if(self!=&ctxObj||dst!=&dstResObj||src!=&srcResObj)++cap.bad;
    auto &e=ev(157);e.words[0]=dstSub;e.words[1]=srcSub;e.words[2]=fmt;
}
static void WINAPI mockViewGetRes(void *self,void **out){
    auto &e=ev(207);
    if(self==&viewObj){e.words[0]=1;*out=&srcResObj;}
    else if(self==&imgViewObj){e.words[0]=2;*out=&dstResObj;}
    else ++cap.bad;
}
static void WINAPI mockViewGetDesc(void *self,unsigned *desc){
    if(self!=&viewObj)++cap.bad;
    ev(208);
    memset(desc,0,24);
    desc[0]=rtvFmt;
    desc[1]=rtvDim;
}
static unsigned WINAPI mockReleaseRes(void *self){
    auto &e=ev(202);
    if(self==&dstResObj)e.words[0]=2;
    else if(self==&srcResObj)e.words[0]=1;
    else ++cap.bad;
    return 0;
}
static void *WINAPI mockMemset(void *dst,int c,__SIZE_TYPE__ n){return memset(dst,c,n);}
static void *WINAPI mockMemcpy(void *dst,const void *src,__SIZE_TYPE__ n){return memcpy(dst,src,n);}

// Globals and mocks for the second renderer batch
GfxWorldDraw *g_worldDraw;
struct AddonMapEnts; AddonMapEnts *g_addonMapEnts;
extern "C" {
const char *store_codeImageNames[55];
GfxImage *store_grayImage;
}
struct GfxWorld;
GfxWorld *store_world;
float store_modelLightInvImageHeight;
void R_WarnOncePerFrame(int,...){}

static float codeMatRows[8]={1.0f,2.0f,3.0f,4.0f,5.0f,6.0f,7.0f,8.0f};
static const float *WINAPI mockGetCodeMatrix(GfxCmdBufSourceState *,unsigned idx,unsigned row){
    auto &e=ev(305);e.words[0]=idx;e.words[1]=row;
    return codeMatRows;
}
// The reconstruction's own R_GetCodeMatrix (r_state_store.cpp) is linked in; the replay builds with
// --wrap so r_shade's call comes here instead, the boundary the original's hooked call also stops at.
extern "C" const float *__wrap__Z15R_GetCodeMatrixP20GfxCmdBufSourceStatejj(GfxCmdBufSourceState *s,unsigned int idx,unsigned int row){
    return mockGetCodeMatrix(s,idx,row);
}
static HRESULT WINAPI mockCreateInputLayout(void *self,const D3D11_INPUT_ELEMENT_DESC *elems,unsigned count,const void *bc,__SIZE_TYPE__ sz,void **out){
    if(self!=&devObj)++cap.bad;
    auto &e=ev(11);e.words[0]=count;e.words[1]=bc==progData?1:0;e.words[2]=static_cast<unsigned>(sz);
    for(unsigned i=0;i<count&&i<4;++i){
        e.words[3+i*2]=(elems[i].SemanticIndex<<16)|(elems[i].Format<<8)|elems[i].InputSlot;
        e.words[4+i*2]=elems[i].AlignedByteOffset;
    }
    *out=reinterpret_cast<void *>(0x1A7000+count);
    stepRetry();
    return 0;
}
static void WINAPI mockRSSetScissor(void *self,unsigned count,const D3D11_RECT *r){
    if(self!=&ctxObj||count!=1)++cap.bad;
    auto &e=ev(145);memcpy(e.words,r,16);
}
static unsigned WINAPI mockReleaseShader(void *self){
    auto &e=ev(203);e.words[0]=static_cast<unsigned>(reinterpret_cast<uintptr_t>(self)&0xffffu);
    stepRetry();
    return 0;
}

extern "C" void *MockPipeline(unsigned i){
    devSlots[11]=(void*)mockCreateInputLayout;
    devSlots[12]=(void*)mockCreateVS;
    devSlots[15]=(void*)mockCreatePS;
    devSlots[20]=(void*)mockCreateBlend;
    devSlots[21]=(void*)mockCreateDS;
    devSlots[22]=(void*)mockCreateRast;
    devSlots[23]=(void*)mockCreateSampler;
    ctxSlots[8]=(void*)mockPSSetSRV;
    ctxSlots[9]=(void*)mockPSSetShader;
    ctxSlots[10]=(void*)mockPSSetSamplers;
    ctxSlots[11]=(void*)mockVSSetShader;
    ctxSlots[12]=(void*)mockDrawIndexed;
    ctxSlots[14]=(void*)mockMap;
    ctxSlots[15]=(void*)mockUnmap;
    ctxSlots[17]=(void*)mockIASetLayout;
    ctxSlots[18]=(void*)mockIASetVB;
    ctxSlots[19]=(void*)mockIASetIB;
    ctxSlots[35]=(void*)mockOMSetBlend;
    ctxSlots[36]=(void*)mockOMSetDS;
    ctxSlots[43]=(void*)mockRSSetState;
    ctxSlots[44]=(void*)mockRSSetVP;
    ctxSlots[45]=(void*)mockRSSetScissor;
    ctxSlots[47]=(void*)mockCopyResource;
    ctxSlots[57]=(void*)mockResolveSubresource;
    viewSlots[7]=(void*)mockViewGetRes;
    viewSlots[8]=(void*)mockViewGetDesc;
    imgViewSlots[7]=(void*)mockViewGetRes;
    srcResSlots[2]=(void*)mockReleaseRes;
    dstResSlots[2]=(void*)mockReleaseRes;
    switch(i){
        case 0:return &devObj;
        case 1:return (void*)mockAtoi;
        case 2:return (void*)mockAtof;
        case 3:return (void*)mockMemset;
        case 4:return (void*)mockMemcpy;
        case 5:return &ctxObj;
        case 6:return (void*)mockEnterCrit;
        case 7:return (void*)mockLeaveCrit;
        case 8:return (void*)mockComError;
        case 9:return (void*)stableArgsBridge;
        case 10:return (void*)mockGetCodeMatrix;
        default:return (void*)mockReleaseShader;
    }
}

template<class T>static void put(void *p,unsigned off,T v){memcpy(static_cast<unsigned char *>(p)+off,&v,sizeof(v));}
template<class T>static T get(const void *p,unsigned off){T v;memcpy(&v,static_cast<const unsigned char *>(p)+off,sizeof(v));return v;}

extern "C" void RunPipeline(void *entry,void *globals,unsigned kind,unsigned bits0,unsigned bits1,unsigned cfg,unsigned repeats,unsigned extra,Capture *out){
    cap={};
    auto *g=static_cast<unsigned char *>(globals);
    retryPtr=entry?reinterpret_cast<int *>(g+0x20):&alwaysfails;
    *retryPtr=0;repeatCount=leftCount=repeats;
    store_totalExternalBytes=12345;
    if(entry)put(g,0x18,12345);

    dvarLoad={};dvarLoad.type=cfg<3?1:8;
    if(cfg<3)dvarLoad.current.enabled=cfg==2;
    else dvarLoad.current.string=cfg==3?"0":"1";
    store_imageCreateDvar=cfg?&dvarLoad:nullptr;

    dvarBias={};dvarBias.type=(extra%4)==0?6:(extra%4)==1?1:(extra%4)==2?2:8;
    if(dvarBias.type==6)dvarBias.current.integer=static_cast<int>(bits0&0xff)-64;
    else if(dvarBias.type==1)dvarBias.current.enabled=(bits0&1)!=0;
    else if(dvarBias.type==2)dvarBias.current.value=12.75f;
    else dvarBias.current.string="-48";
    sm_polygonOffsetBias=(extra&4)?&dvarBias:nullptr;

    dvarScale={};dvarScale.type=(extra%3)==0?2:(extra%3)==1?6:8;
    if(dvarScale.type==2)dvarScale.current.value=2.5f;
    else if(dvarScale.type==6)dvarScale.current.integer=static_cast<int>(bits1&0xf)-4;
    else dvarScale.current.string="1.25";
    sm_polygonOffsetScale=(extra&8)?&dvarScale:nullptr;

    dvarTexQual={};dvarTexQual.type=(cfg%3)==0?6:(cfg%3)==1?1:8;
    const int qVal=static_cast<int>(extra%3);
    if(dvarTexQual.type==6)dvarTexQual.current.integer=qVal;
    else if(dvarTexQual.type==1)dvarTexQual.current.enabled=qVal!=0;
    else dvarTexQual.current.string=qVal==0?"0":qVal==1?"1":"2";
    r_texFilterQuality=(cfg==0)?nullptr:&dvarTexQual;

    cap.stateBits={bits0,bits1,reinterpret_cast<ID3D11BlendState *>(0x111),reinterpret_cast<ID3D11DepthStencilState *>(0x222),reinterpret_cast<ID3D11RasterizerState *>(0x333)};
    varGfxStateBits=&cap.stateBits;
    store_shaderImageSlotCount=extra%9;

    const unsigned sampIdx=bits0&0xfu;
    const unsigned sampState=((bits1&0xe0u)|((bits1&1u)<<4)|(bits1%6u))&0xffu;
    auto **sampTable=entry?reinterpret_cast<ID3D11SamplerState **>(g+0xc00):s_samplerStates;
    memset(sampTable,0,256*sizeof(void *));
    if(extra&1)sampTable[sampState]=reinterpret_cast<ID3D11SamplerState *>(0x778899);

    if(entry){
        put(g,0x00,store_imageCreateDvar);
        put(g,0x28,varGfxStateBits);
        put(g,0x30,sm_polygonOffsetBias);
        put(g,0x38,sm_polygonOffsetScale);
        put(g,0x70,store_shaderImageSlotCount);
        for(unsigned i=0;i<4;++i)put(g,0x80+8*i,constBuffer[i]);
        put(g,0xb0,r_texFilterQuality);
    }

    auto *targets=entry?reinterpret_cast<StoreRenderTarget *>(g+0x100):store_renderTargets;
    for(unsigned i=0;i<72;++i)targets[i]={nullptr,&viewObj,nullptr,640,480,0};
    rtvDim=(extra&1)?6u:4u;
    rtvFmt=28u+(extra&7u);

    put(cap.state,0xd0,&ctxObj);
    put(cap.state,0xd8,(extra&1)?reinterpret_cast<void *>(0xD100):nullptr);
    for(int i=0;i<3;++i){
        const bool dirty=(extra&(1u<<i))!=0;
        put(cap.state,0xd0+0x28+8*i,dirty?reinterpret_cast<void *>(uintptr_t(0x1000+i)):nullptr);
        put(cap.state,0xd0+0x40+4*i,dirty?unsigned(16+i):0u);
        put(cap.state,0xd0+0x18+4*i,dirty?unsigned(32+i):0u);
    }
    for(unsigned i=0;i<16;++i)put(cap.state,0x50+8*i,reinterpret_cast<void *>(uintptr_t(0x2000+i)));
    memset(cap.linkBlock,0x77,sizeof(cap.linkBlock));
    put(cap.state,0x11a8,cap.linkBlock+0);
    put(cap.state,0x11e4,static_cast<int>((extra%3)-1));
    put(cap.state,0x11e8,0.5f);
    put(cap.state,0x11ec,0.25f);
    put(cap.state,0x53b8,(extra&1)?reinterpret_cast<ID3D11BlendState *>(0x111):reinterpret_cast<ID3D11BlendState *>(0x911));
    put(cap.state,0x53c0,(extra&2)?reinterpret_cast<ID3D11DepthStencilState *>(0x222):reinterpret_cast<ID3D11DepthStencilState *>(0x922));
    put(cap.state,0x53c8,(extra&4)?reinterpret_cast<ID3D11RasterizerState *>(0x333):reinterpret_cast<ID3D11RasterizerState *>(0x933));
    put(cap.state,0x53e0,10);
    put(cap.state,0x53e4,20);
    put(cap.state,0x53e8,1920);
    put(cap.state,0x53ec,1080);
    put(cap.state,0x5404,static_cast<unsigned char>(extra%12));
    for(unsigned i=0;i<4;++i){
        for(unsigned j=0;j<0x990;++j)cbSrc[i][j]=static_cast<unsigned char>((i*37+j+bits0)&0xff);
        memset(mappedBuf[i],0,sizeof(mappedBuf[i]));
        put(cap.state,0xd0+0x10c0+8*i,cbSrc[i]+0);
        put(cap.state,0xd0+0x10e0+i,static_cast<unsigned char>((extra>>i)&1u));
    }

    // Setup for R_UpdateVertexDecl, R_SetupPass, R_SetIndexDataIndexCount, R_SetVertexData
    unsigned char vdecl[0x80]={};
    const int vType=static_cast<int>(cfg%4);
    put(cap.state,0xe0,vType);
    void *layoutPtr=(extra&2)?nullptr:reinterpret_cast<void *>(uintptr_t(0x4400+vType));
    put(vdecl,0x28+8*vType,layoutPtr);
    put(cap.state,0x120,(extra&1)?layoutPtr:reinterpret_cast<void *>(0x9999));

    GfxPixelShaderLoadDef psDef{progData,bits0&0xffffu};
    MaterialPixelShader mtlPs{"psName",reinterpret_cast<ID3D11PixelShader *>(0x7777),psDef};
    GfxVertexShaderLoadDef vsDef{progData,bits0&0xffffu};
    MaterialVertexShader mtlVs{"vsName",reinterpret_cast<ID3D11VertexShader *>(0x8888),vsDef};
    put(cap.state,0x53d0,(extra&1)?&mtlPs:nullptr);
    put(cap.state,0x53d8,(extra&4)?&mtlVs:nullptr);

    unsigned char tech[0x100]={};
    const unsigned passIdx=cfg%2;
    unsigned char *passPtr=tech+(passIdx*5u+2u)*8u;
    put(passPtr,0x00,vdecl+0);
    put(passPtr,0x08,&mtlVs);
    put(passPtr,0x10,(extra&2)?static_cast<MaterialPixelShader *>(nullptr):&mtlPs);
    passPtr[0x18]=1;
    passPtr[0x19]=2;
    passPtr[0x1a]=(extra&4)?3:0;
    for(unsigned i=0;i<6;++i){passArgs[i]={};passArgs[i].type=0xff;}
    for(unsigned i=0;i<3;++i){
        MaterialShaderArgument &a=passArgs[3+i];   // after the pass's 1 per-prim and 2 per-object arguments
        a.type=1;a.location.offset=static_cast<unsigned short>(16*i);a.size=16;a.buffer=0;a.u.literalConst=stableLiterals[i];
        for(unsigned j=0;j<4;++j)stableLiterals[i][j]=static_cast<float>((i*4+j+bits0)&0xff);
    }
    put(passPtr,0x20,passArgs+0);
    if(kind==14){
        put(cap.state,0x32b0,cap.stableTags+0);
        put(cap.state,0xd0+0x10c0,cap.stableOut+0);
    }
    put(cap.state,0x11d0,tech+0);
    put(cap.state,0x11d8,passPtr);

    GfxStateBits matStates[4]={
        {0,0,reinterpret_cast<ID3D11BlendState *>(0x111),reinterpret_cast<ID3D11DepthStencilState *>(0x222),reinterpret_cast<ID3D11RasterizerState *>(0x333)},
        {0,0,reinterpret_cast<ID3D11BlendState *>(0x112),reinterpret_cast<ID3D11DepthStencilState *>(0x223),reinterpret_cast<ID3D11RasterizerState *>(0x334)},
        {0,0,reinterpret_cast<ID3D11BlendState *>(0x113),reinterpret_cast<ID3D11DepthStencilState *>(0x224),reinterpret_cast<ID3D11RasterizerState *>(0x335)},
        {0,0,reinterpret_cast<ID3D11BlendState *>(0x114),reinterpret_cast<ID3D11DepthStencilState *>(0x225),reinterpret_cast<ID3D11RasterizerState *>(0x336)}
    };
    unsigned char mat[0x90]={};
    const char *matName="matName";
    put(mat,0x00,matName);
    mat[0x30]=0;mat[0x31]=1;
    put(mat,0x78,matStates+0);
    put(cap.state,0x11c0,mat+0);
    put<unsigned char>(cap.state,0x11c8,static_cast<unsigned char>(extra&1));

    unsigned char dynStream[24]={};
    const int initUsed=(cfg==0)?0:(cfg==1)?8:60;
    const int initTotal=64;
    put(dynStream,0,initUsed);
    put(dynStream,4,initTotal);
    put(dynStream,8,reinterpret_cast<void *>((kind==15)?0xD100:0xD200));
    memset(dynMappedBuf,0,sizeof(dynMappedBuf));
    put(fakeBackEnd,0x4be9d0,dynStream+0);
    put(fakeBackEnd,0x4be9d8,dynStream+0);
    put(cap.state,0x5410,fakeBackEnd+0);
    unsigned short srcIndices[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    unsigned char srcVerts[128];
    for(unsigned i=0;i<128;++i)srcVerts[i]=static_cast<unsigned char>(i^0x5a);

    GfxDrawPrimArgs drawArgs{static_cast<int>(bits0&0xfff),static_cast<int>(bits1&0xfff),static_cast<int>(extra)};
    void *imgRecord[2]={&imgViewObj,nullptr};
    auto *st=reinterpret_cast<GfxCmdBufState *>(cap.state);
    auto *prim=reinterpret_cast<GfxCmdBufPrimState *>(cap.state+0xd0);
    StoreCmdBufContext ctx{nullptr,st};
    const GfxDepthRangeType drType=(cfg%3)==0?GFX_DEPTH_RANGE_SCENE:(cfg%3)==1?GFX_DEPTH_RANGE_VIEWMODEL:GFX_DEPTH_RANGE_FULL;
    ID3D11Buffer *vbArg=(cfg&1)?reinterpret_cast<ID3D11Buffer *>(0x1000):reinterpret_cast<ID3D11Buffer *>(0x2000);
    const unsigned vbOff=(cfg&2)?16u:32u;
    const unsigned vbStride=(cfg&4)?32u:64u;

    if(entry){
        switch(kind){
            case 0:reinterpret_cast<void(WINAPI *)(GfxPixelShaderLoadDef *,MaterialPixelShader *)>(entry)(&psDef,&mtlPs);cap.shaderOut=reinterpret_cast<uintptr_t>(mtlPs.ps);break;
            case 1:reinterpret_cast<void(WINAPI *)(GfxVertexShaderLoadDef *,MaterialVertexShader *)>(entry)(&vsDef,&mtlVs);cap.shaderOut=reinterpret_cast<uintptr_t>(mtlVs.vs);break;
            case 2:reinterpret_cast<void(WINAPI *)()>(entry)();break;
            case 3:cap.ret=reinterpret_cast<uintptr_t>(reinterpret_cast<ID3D11BlendState *(WINAPI *)(unsigned)>(entry)(bits0));break;
            case 4:cap.ret=reinterpret_cast<uintptr_t>(reinterpret_cast<ID3D11DepthStencilState *(WINAPI *)(unsigned,unsigned char)>(entry)(bits1,static_cast<unsigned char>(extra)));break;
            case 5:reinterpret_cast<void(WINAPI *)(GfxCmdBufState *,GfxDepthRangeType)>(entry)(st,drType);break;
            case 6:reinterpret_cast<void(WINAPI *)(GfxCmdBufPrimState *)>(entry)(prim);break;
            case 7:reinterpret_cast<void(WINAPI *)(GfxCmdBufState *)>(entry)(st);break;
            case 8:reinterpret_cast<void(WINAPI *)(const GfxCmdBufState *,GfxCmdBufPrimState *,const GfxDrawPrimArgs *)>(entry)(st,prim,&drawArgs);break;
            case 9:reinterpret_cast<void(WINAPI *)(const StoreCmdBufContext *,GfxImage *)>(entry)(&ctx,reinterpret_cast<GfxImage *>(imgRecord));break;
            case 10:reinterpret_cast<void(WINAPI *)(GfxCmdBufState *,const GfxStateBits *)>(entry)(st,&cap.stateBits);break;
            case 11:reinterpret_cast<void(WINAPI *)(GfxCmdBufPrimState *,ID3D11Buffer *,unsigned,unsigned)>(entry)(prim,vbArg,vbOff,vbStride);break;
            case 12:reinterpret_cast<void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned)>(entry)(context,sampIdx,sampState);break;
            case 13:reinterpret_cast<void(WINAPI *)(GfxCmdBufState *)>(entry)(st);break;
            case 14:reinterpret_cast<void(WINAPI *)(const StoreCmdBufContext *,unsigned)>(entry)(&ctx,passIdx);break;
            case 15:cap.ret=static_cast<uintptr_t>(reinterpret_cast<int(WINAPI *)(GfxCmdBufState *,const unsigned short *,int)>(entry)(st,srcIndices,12));break;
            default:cap.ret=static_cast<uintptr_t>(reinterpret_cast<int(WINAPI *)(GfxCmdBufState *,const void *,int)>(entry)(st,srcVerts,2));break;
        }
    } else {
        switch(kind){
            case 0:Load_CreateMaterialPixelShader(&psDef,&mtlPs);cap.shaderOut=reinterpret_cast<uintptr_t>(mtlPs.ps);break;
            case 1:Load_CreateMaterialVertexShader(&vsDef,&mtlVs);cap.shaderOut=reinterpret_cast<uintptr_t>(mtlVs.vs);break;
            case 2:Load_CreateStateBits();break;
            case 3:cap.ret=reinterpret_cast<uintptr_t>(R_HW_CreateBlendState(bits0));break;
            case 4:cap.ret=reinterpret_cast<uintptr_t>(R_HW_CreateDepthStencilState(bits1,static_cast<unsigned char>(extra)));break;
            case 5:R_ChangeDepthRange(st,drType);break;
            case 6:R_ClearAllStreamSources(prim);break;
            case 7:R_ShutdownCmdBufState(st);break;
            case 8:R_DrawIndexedPrimitive(st,prim,&drawArgs);break;
            case 9:R_Resolve(&ctx,reinterpret_cast<GfxImage *>(imgRecord));break;
            case 10:R_SetState(st,&cap.stateBits);break;
            case 11:R_SetStreamSource(prim,vbArg,vbOff,vbStride);break;
            case 12:R_HW_ForceSamplerState(context,sampIdx,sampState);break;
            case 13:R_UpdateVertexDecl(st);break;
            case 14:R_SetupPass(&ctx,passIdx);break;
            case 15:cap.ret=static_cast<uintptr_t>(R_SetIndexDataIndexCount(st,srcIndices,12));break;
            default:cap.ret=static_cast<uintptr_t>(R_SetVertexData(st,srcVerts,2));break;
        }
    }
    cap.externalBytes=entry?*reinterpret_cast<int *>(g+0x18):store_totalExternalBytes;
    cap.samplerSlot=reinterpret_cast<uintptr_t>(sampTable[sampState]);
    cap.dynUsed=get<int>(dynStream,0);
    cap.dynTotal=get<int>(dynStream,4);
    memcpy(cap.dynMapped,dynMappedBuf,128);
    for(unsigned i=0;i<4;++i)memcpy(cap.cbMapped[i],mappedBuf[i],64);
    put(cap.state,0x11a8,0ull);
    put(cap.state,0x11c0,0ull);
    put(cap.state,0x11d0,0ull);
    put(cap.state,0x11d8,0ull);
    put(cap.state,0x53d0,get<void *>(cap.state,0x53d0)?1ull:0ull);
    put(cap.state,0x53d8,get<void *>(cap.state,0x53d8)?1ull:0ull);
    put(cap.state,0x5410,0ull);
    *out=cap;
}
extern "C" unsigned PipelineCaptureSize(){return sizeof(Capture);}

union __m128 { float m128_f32[4]; unsigned int m128_u32[4]; };
extern const __m128 g_keepXYZ = {{0.0f, 0.0f, 0.0f, 0.0f}};
GfxScaledPlacement s_manualObjectPlacement{};
GfxModelLightGlob modelLightGlob{};
GfxSmodelLightGlob smodelLightGlob{};
extern "C" {
GfxDrawConsts gfxDrawConsts{};
ID3D11Buffer *store_particleCloudVertexBuffer=nullptr;
ID3D11Buffer *store_particleCloudIndexBuffer=nullptr;
}
DxCmdBuf cmdBuf[4]{};
unsigned int multiSampleType = 1;
CRITICAL_SECTION s_criticalSectionDxDevice{};
StoreStateTree s_blendStates{};
StoreStateTree s_depthStencilStates{};
extern "C" {
unsigned char store_imageProgs[0x2000]{};
int store_imagePicmip = 0;
int store_imagePicmipBump = 0;
int store_imagePicmipSpec = 0;
Material *store_resolveFloatZ1 = nullptr;
Material *store_resolveFloatZ2 = nullptr;
Material *store_resolveFloatZ4 = nullptr;
Material *store_resolveFloatZ8 = nullptr;
Material *store_resolveFloatZ16 = nullptr;
Material *store_compositeResult = nullptr;
Material *store_whiteMaterial = nullptr;
Material *store_pointMaterial = nullptr;
Material *store_lineMaterialNoDepth = nullptr;
void *XCurlInsertNode(void *,const void *,void *node) { return node; }
[[noreturn]] void HttpThrowTreeSize() { while (1) {} }
__m128 __libm_sse2_sincosf_(float) { __m128 r{}; return r; }
}



int gpuCount = 1;
bool nvStereoActivated = false;
unsigned short sunShadowPartition = 1024;
unsigned short spotShadowPartition = 512;
vidConfig_t vidConfig{};
GfxBackEndData *backEndData = nullptr;
const dvar_t *r_superflare_drawlist = nullptr;
const dvar_t *r_superFlareDraw = nullptr;
const dvar_t *r_sortDrawSurfsStaticModel = nullptr;
const dvar_t *r_fullPrepass = nullptr;
int s_rbWaypointCount[4]{};
extern "C" {
GfxClientFog store_clientFogs[4]{};
GfxLodParms store_lodParms{};
Material *store_symmetricFilterMaterial[8]{};
}
float gQRCodeScaleFactors[12]{};
struct GfxDrawMethod {
    int drawScene;
    unsigned char baseTechType;
    unsigned char emissiveTechType;
    unsigned char litTechType[16][32];
} gfxDrawMethod{};
GfxScene scene{};
// r_scene_store.cpp's R_SetupVisibilityEarly, linked but not run here (r_dpvs_store.h's own
// declarations clash with this file's stand-ins)
alignas(16) unsigned char dpvsGlob[0x10000];
float store_rg_sunShadowmapScale=0.0f;
struct DpvsCachedCell {static int Compare(const void *a,const void *b);};
int DpvsCachedCell::Compare(const void *,const void *){std::abort();}
void R_SetupWorldSurfacesDpvs(const GfxViewParms *,unsigned int){std::abort();}
void R_AddWorldSurfacesPortalWalk(int){std::abort();}
void R_StartCachedDpvsBatches(unsigned int,unsigned int){std::abort();}
void R_SetupSunShadowGlobals(){std::abort();}
void R_SetupSunShadowMaps(const GfxViewParms *,GfxSunShadow *){std::abort();}
void R_AddSunShadowSurfacesFrustumOnly(unsigned int){std::abort();}
void R_FinishSunShadowMaps(int){std::abort();}
extern const int partialPrepassDrawLists[5] = {0, 1, 2, 17, 16};
extern const int prepassDrawLists[8] = {0, 1, 2, 7, 8, 9, 17, 16};
void Sys_AssistAndWaitWorkerCmdInternal(jqBatchGroup *) {}
void RB_GaussianFilter(float,float,unsigned char,unsigned char,unsigned char) {}
int RB_GenerateGaussianFilterChain(float,float,int,int,int,int,int,GfxImageFilterPass *) { return 0; }
void RB_DrawWaypoints_Client(int,const GfxViewInfo *) {}
float XModelGetLodOutDist(const XModel *) { return 0.0f; }
void *DB_FindXAssetHeader(int,const char *,bool,int) { return nullptr; }
void Sys_Error(const char *,...) { __builtin_trap(); }
void jqFreeBatchData(void *) {}

GfxBackEndData *frontEndDataOut=nullptr;

unsigned int multiSampleQuality = 0;
bool adapterNativeIsValid = false;
int adapterNativeWidth = 1920;
int adapterNativeHeight = 1080;
int adapterFullscreenWidth = 1920;
int adapterFullscreenHeight = 1080;
bool nvInitialized = false;
void *nvStereoHandle = nullptr;
TxaaCtxDX txaaCtx{};
bool vidRestart = false;
int lastMaterialWarmed = 0;
const char *resolutionNameTable[513]{};
// R_PreCreateWindow's display-mode tables (in r_init_store.cpp, not replayed here)
unsigned long vendorId = 0;
int adapterIndex = 0;
unsigned int monitorCount = 0;
unsigned int displayModeCount[8]{};
DXGI_MODE_DESC displayModes[8][512]{};
char modeText[10240]{};
const char *monitorResolutionNameTable[8][513]{};
char monitorModeText[81920]{};
extern "C" {
extern const IID IID_IDXGIFactory1;
const IID IID_IDXGIFactory1{0x770AAE78u,0xF26F,0x4DBA,{0xA8,0x29,0x25,0x3C,0x83,0xD1,0xB3,0x87}};
const dvar_t *store_r_monitorCount = nullptr;
}
// what the start-up functions of r_init_store.cpp (R_PreCreateWindow) and db_registry_store.cpp's asset-pool locks
// call, none of them replayed here
extern "C" {
HRESULT WINAPI CreateDXGIFactory1(const IID *, void **) { return -1; }
HRESULT WINAPI D3D11CreateDevice(IDXGIAdapter1 *, D3D_DRIVER_TYPE, void *, UINT, const D3D_FEATURE_LEVEL *, UINT, UINT,
                                 ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **) { return -1; }
BOOL WINAPI EnumDisplaySettingsA(const char *, unsigned int, DEVMODEA *) { return FALSE; }
int __cdecl NvAPI_Initialize() { return -1; }
int __cdecl NvAPI_D3D11_CreateDevice(IDXGIAdapter1 *, D3D_DRIVER_TYPE, void *, UINT, const D3D_FEATURE_LEVEL *, UINT, UINT,
                                     ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **, int *) { return -1; }
}
[[noreturn]] void R_FatalInitError() { __builtin_trap(); }
const dvar_t *_Dvar_RegisterEnum(const char *, const char **, int, unsigned int) { return nullptr; }
dvar_t *Dvar_FindMalleableVar(const char *) { return nullptr; }
bool Sys_IsMainThread() { return true; }
void R_BeginRemoteScreenUpdate() {}
void R_EndRemoteScreenUpdate() {}
// r_material_store.cpp's Material_LoadForRenderer reads it (not replayed here)
const dvar_t *store_r_loadForRenderer = nullptr;
ID3D11Query *fencePool[8]{};
unsigned int nextFence = 0;
int targetWindowIndex = 0;
int windowCount = 1;
GfxWindowTarget windows[1]{};
IDXGISwapChain *swapChain = nullptr;
ID3D11Texture2D *backBuffer = nullptr;
ID3D11Query *flushGpuQuery = nullptr;

const dvar_t *r_clearColor = nullptr;
const dvar_t *r_clearColor2 = nullptr;
const dvar_t *r_viewportBackingColor = nullptr;
const dvar_t *r_shaderWarmingPerFrame = nullptr;
const dvar_t *r_warmShaders = nullptr;
const dvar_t *r_aspectRatio = nullptr;
const dvar_t *r_aspectRatioWindow = nullptr;
const dvar_t *com_wideScreen = nullptr;
const dvar_t *r_monitor = nullptr;
const dvar_t *r_currentMonitor = nullptr;
const dvar_t *r_mode = nullptr;
const dvar_t *r_defaultMode = nullptr;
const dvar_t *r_fullscreen = nullptr;
const dvar_t *r_aaSamples = nullptr;
const dvar_t *r_brightness = nullptr;
const dvar_t *r_ignorehwgamma = nullptr;
GfxCmdBufInput gfxCmdBufInput{};
GfxMeshData g_codeMesh[2]{};
GfxBackEndData s_backEndData[2]{};
GfxMeshGlobals gfxMeshGlob{};
GfxViewInfo s_viewInfo[2][4]{};
GfxPostFxInfo s_postFxInfo[2][4]{};
GfxDrawSurfListInfo s_drawLists[2][4][29]{};
GfxCmdBufInput s_cmdBufInput[2][4]{};
bool g_allocateMinimalResources = false;
SunFlareDynamic sunFlareArray[4]{};
CRITICAL_SECTION s_criticalSectionOcclusionQuery{};
OcclusionQuery s_occlusionQueries[40]{};
bool s_occlusionQueriesInited = false;
// rb_postfx.cpp (RB_CreateVisionLut is in the file, not replayed here)
const dvar_t *store_vc_LUT = nullptr;
const dvar_t *store_exp_softclip = nullptr;
void RB_SetVisionSetColorCorrection(const GfxViewInfo *) {}
const dvar_t *store_r_txaa = nullptr;
void RB_GetSceneDepthOfFieldEquation(float, float, float, float, float *, float) {}
// rgp: only rb_postfx.cpp reads it here, and its functions are not replayed
alignas(8) unsigned char rgp[0xA0C8]{};  // r_global_permanent_t (r_store_local.h), as storage
// R_ShutdownInternal (in r_init_store.cpp, not replayed here)
void R_SyncRenderThread() {}
void TxaaCloseDX(TxaaCtxDX *) {}
void store_140727FA0(int, bool) {}
int NvAPI_Stereo_DestroyHandle(void *) { return 0; }
void store_140216140() {}
void R_UnregisterCmds() {}
void store_140728410(bool) {}
void *store_1427E6A50[7]{};
int store_shutdownDestroyWindow = 0;
int store_14283DFC0 = 0;
void *store_1427E6A90 = nullptr;
void *store_1427E6A98[4]{};
bool store_rendererInitialized = false;
HANDLE store_144070008 = nullptr;
int store_worldVertexDataSize0 = 0;
void *store_worldVb1 = nullptr;
void *store_1427E6A88 = nullptr;
void *store_14266ADE0[4]{};
void *store_worldVb0 = nullptr;
CinematicTextureSet store_cinematicTextures{};
int store_rendererRegistered = 0;
bool store_streamThreadsStarted = false;
int store_worldVertexDataSize1 = 0;
void *store_142C402E0 = nullptr;
void *store_14283DFD8 = nullptr;
void *store_142C3E760 = nullptr;
// R_DrawSurfsDepthOnly (in rb_backend_store.cpp, not replayed here)
void PIXSetMarker(unsigned int, const char *, ...) {}
// RB_StandardDrawCommands (in rb_draw3d_store.cpp, not replayed here)
void RB_DrawCoronas(int) {}
const dvar_t *store_developer = nullptr;
// vcs/vcs_hooks.cpp (vcs_hooks_store.cpp, not replayed here)
#include "vcs/vcs_store.h"
#include "client/client.h"
ROMInfo s_game;
LocalClientNum_t s_localClientNum;
GfxImage *s_framebuffer;
Machine *s_machine;
unsigned char *s_pixels;
int s_width;
int s_height;
unsigned int s_machineTime;
Machine machine;
bool (*g_sd_vcsCallback)(float *,unsigned int,unsigned int,bool *);
volatile unsigned int g_sd_buffersSubmitted;
volatile int g_sd_threadExit;
bool VCS_AudioCallback(float *,unsigned int,unsigned int,bool *) { return false; }
unsigned char ReadByte(Machine *,unsigned short) { return 0; }
bool VCS_RunFrame(Machine *) { return false; }
float CL_GamepadAxisValue(LocalClientNum_t,int) { return 0.0f; }
PlayerKeyState playerKeys[2];
int I_stricmp(const char *,const char *) { return 0; }

// WebM/url_load.cpp's worker (url_load_store.cpp, not replayed here)
struct stbi_jpeg { alignas(8) unsigned char bytes[0x3798]; };  // the size of url_load_store.cpp's
stbi_jpeg stbi_jpegYuv;
FastCriticalSection url_loadLock;
bool url_loadDestroying;
thread_local void *stbi_allocFunc;
thread_local void *stbi_freeFunc;
thread_local void *stbi_memglob;
thread_local int stbi_memglobUsed;
thread_local int stbi_memglobSize;
unsigned char *load_jpeg_image_yuv(stbi_jpeg *,int *,int *,int *,int *) { return nullptr; }
extern "C" long long _time64(long long *) { return 0; }
struct WebM_Url { bool Open(const char *,bool); };
bool WebM_Url::Open(const char *,bool) { return false; }

// ui_mp/ui_main_mp.cpp (ui_main_mp_store.cpp, not replayed here)
struct z_stream_s;
extern "C" int inflate(z_stream_s *,int) { return -2; }
extern "C" int inflateReset(z_stream_s *) { return 0; }
unsigned char *zcalloc(unsigned char *,unsigned int,unsigned int) { return nullptr; }
void zcfree(unsigned char *,unsigned char *) {}
int CompareGeoPoint(const void *,const void *) { return 0; }
#include "universal/mem_largelocal.h"
LargeLocal::LargeLocal(int) {}
LargeLocal::~LargeLocal() {}
void *LargeLocal::GetBuf() { return nullptr; }

// WebM/WebM_camera_pc.cpp (webm_camera_pc_store.cpp, not replayed here)
struct VideoCaptureDevice;
extern "C" const unsigned long long PIN_CATEGORY_CAPTURE[2]{};
extern "C" const unsigned long long MEDIATYPE_Video[2]{};
extern "C" const unsigned long long FORMAT_VideoInfo[2]{};
extern const void *const store_videoCaptureCallbackHandlerVftable[1]{};
int webm_cameraWidth;
int webm_cameraHeight;
void VideoCaptureDevice_Free(VideoCaptureDevice *) {}

// WebM/url_load.cpp (url_load_store.cpp, not replayed here)
struct UrlLoadGlob;
UrlLoadGlob *url_loadGlob;
Material *Material_RegisterHandle(const char *,int,bool,int) { return nullptr; }

// WebM/vp8dec_webm.cpp (vp8dec_webm_store.cpp, not replayed here)
struct webmPlayback;
struct VideoCapture;
void *vp8HeapDec;
thread_local void *webm_threadHeap;
FastCriticalSection webm_playbacksLock;
webmPlayback *webm_playbacks;
VideoCapture *webm_cameraPC;
unsigned char *webm_cameraPixels;
GfxImage *webm_cameraImage;

// WebM/WebM_capture_pc.cpp (webm_capture_pc_store.cpp, not replayed here)
long long Sys_PerformanceCounter() { return 0; }
unsigned char *store_webmYPlane = nullptr;
int store_webmCaptureWidth = 0;
void *store_webmCaptureInputLayout = nullptr;
unsigned char *store_webmUPlane = nullptr;
HANDLE store_webmStreamingEvent = nullptr;
int store_webmCaptureFps = 0;
int store_webmCaptureHeight = 0;
bool store_webmCaptureUnpacedSeen = false;
int store_webmCaptureFrameCount = 0;
int store_webmCaptureFrame = 0;
void *store_webmCapturePixelShader = nullptr;
int store_webmCaptureSkip = 0;
float store_ticksPerMsec = 1.0f;
void *store_webmCaptureVertexShader = nullptr;
void *store_webmCaptureDepthState = nullptr;
bool store_webmCaptureStop = false;
int store_webmCaptureInterval = 0;
void *store_webmCaptureView = nullptr;
void *store_webmCaptureBlendState = nullptr;
void (*store_webmAddFrame)(unsigned char *, unsigned char *, unsigned char *, int, int, int) = nullptr;
void *store_webmCaptureStaging[2]{};
void *store_webmCaptureVertexBuffer = nullptr;
unsigned char *store_webmVPlane = nullptr;
extern const unsigned char store_webmCaptureVertexShaderCode[0x234]{};
extern const unsigned char store_webmCapturePixelShaderCode[0x40c]{};
void *store_webmCaptureRasterState = nullptr;
bool store_1421E2467 = false;
void *store_webmCaptureTexture = nullptr;
bool store_webmCaptureUnpaced = false;
// RB_BloomLDR (in rb_postfx.cpp, not replayed here)
void RB_ElectrifiedFX(const GfxViewInfo *) {}
void RB_FlameFX(const GfxViewInfo *) {}
void RB_PoisonFX(const GfxViewInfo *) {}
void RB_ReviveFX(const GfxViewInfo *) {}
void R_ConvertColorToBytes(const float *, unsigned char *) {}
void RB_TransportedFX(const GfxViewInfo *) {}
void RB_GenericFilterFX(const GfxViewInfo *) {}
const dvar_t *store_r_blur = nullptr;
const dvar_t *r_txaaSupported = nullptr;
const dvar_t *r_fxaa = nullptr;
const dvar_t *store_r_dofHDR = nullptr;
const dvar_t *store_r_bloomHiQuality = nullptr;
const dvar_t *store_r_zombieDarkness = nullptr;
void Dvar_SetVariant(dvar_t *, DvarValue, DvarSetSource) {}
// RB_ResolveTXAA (in rb_postfx.cpp, not replayed here)
const dvar_t *store_r_txaaDepth1 = nullptr;
const dvar_t *store_r_txaaDepth2 = nullptr;
const dvar_t *store_r_txaaMotion1 = nullptr;
const dvar_t *store_r_txaaMotion2 = nullptr;
float store_txaaPreviousViewProj[16] = {};
int TxaaResolveDX(TxaaCtxDX *, ID3D11DeviceContext *, void *, void *, void *, void *, unsigned int, float, float, float, float, float, float, const float *, const float *) { return 0; }
int NvAPI_D3D_GetObjectHandleForResource(ID3D11Device *, ID3D11Resource *, void **) { return 0; }
int NvAPI_D3D_BeginResourceRendering(ID3D11Device *, void *, unsigned int) { return 0; }
int NvAPI_D3D_EndResourceRendering(ID3D11Device *, void *, unsigned int) { return 0; }
// r_rendertarget.cpp (R_InitRenderTargets is in the file, not replayed here)
#include "gfx_d3d/r_extra_cam_targets.h"
StoreExtraCamSettings store_extraCamSettings{};
void R_InitExtraCamRenderTargets(unsigned,unsigned,unsigned,unsigned,int) {}
extern "C" void Store_ImageTrackMemory(void *,unsigned,unsigned,unsigned,unsigned,unsigned) {}
const dvar_t *store_sm_sunQuality = nullptr;
const dvar_t *store_sm_spotQuality = nullptr;
// r_rendercmds.cpp: R_UpdateFrontEndDvarOptions (r_front_end_dvars_store.cpp, not replayed here)
const dvar_t *store_r_lightTweakAmbient = nullptr;
const dvar_t *store_r_lightTweakSunLight = nullptr;
const dvar_t *store_r_lightTweakAmbientColor = nullptr;
const dvar_t *store_r_lightTweakSunColor = nullptr;
const dvar_t *store_r_lightTweakSunDiffuseColor = nullptr;
const dvar_t *store_r_lightTweakSunDirection = nullptr;
const dvar_t *store_r_sun_from_dvars = nullptr;
const dvar_t *store_r_highLodDist = nullptr;
const dvar_t *store_r_mediumLodDist = nullptr;
const dvar_t *store_r_lowLodDist = nullptr;
const dvar_t *store_r_lowestLodDist = nullptr;
const dvar_t *store_r_showMissingLightGrid = nullptr;
const dvar_t *store_r_fullbright = nullptr;
const dvar_t *store_r_debugPerformance = nullptr;
const dvar_t *store_r_outdoorFeather = nullptr;
const dvar_t *r_forceLod = nullptr;
void R_UpdateLightsFromDvars() {}
void R_SetSunFromDvars(sunflare_t *) {}
void R_SetDefaultLitTechTypes() {}
// WebM/WebM_stream.cpp (webm_stream_store.cpp, not replayed here)
int store_webmStreamState = 0;
int store_webmStreamRequest = 0;
dvar_t *webm_encStreamEnabled = nullptr;
void PMem_Free(const char *) {}
const dvar_t *store_r_dof_bias = nullptr;
const dvar_t *store_r_ssao = nullptr;
const dvar_t *store_r_ssaoBias = nullptr;
const dvar_t *store_r_ssaoRadius = nullptr;
const dvar_t *store_r_ssaoScale = nullptr;
const dvar_t *store_r_ssaoIntensity = nullptr;
// rb_query.cpp's sprite helper (not reconstructed; RB_DrawOcclusionQuerySprite is in the file, not replayed here)
void store_14073FD70(const float *, bool, int, int, unsigned int, float) {}
GfxConfiguration gfxCfg{};
CoronaState coronaState[4]{};
ID3D11Query *store_pixelCountQueries[4]{};
Ui3dStatus g_ui3dStatus{};
void *s_renderThreadBackEndData = nullptr;
bool s_gammaNeedUpdate = false;
volatile int s_streamLock = 0;
volatile int s_streamLockCount = 0;
const char *s_drawListNames[29]{};
TempRenderTargetSlot s_tempRenderTargets[32]{};
unsigned int s_modelLightingSampleOffset[64]{};
unsigned int s_modelLightingRowPitch = 0;
unsigned int s_modelLightingDepthDelta = 0;
CinematicGlob_Bink cinematicBinkGlob{};
HiResShot s_hiResShot{};

extern "C" {
Material *store_feedbackReplaceMaterial = nullptr;
Material *store_feedbackBlendMaterial = nullptr;
Material *store_additiveMaterial = nullptr;
Material *store_additiveMaterialNoDepth = nullptr;
int store_materialCount = 0;
int store_materialWarmPerFrame = 0;
GfxVertexBufferState store_dynamicVertexBufferPool[2]{};
bool store_disableVidRestart = false;
GfxImage *store_whiteImage = nullptr;
GfxImage *store_blackImage = nullptr;
GfxImage *store_identityNormalMapImage = nullptr;
GfxImage *store_ui3dArrowImage = nullptr;
int store_renderFrameTime = 0;
int store_swapFrameTime = 0;
HANDLE store_renderCompletedEvent = nullptr;
HANDLE store_backendEvent = nullptr;
unsigned int store_depthTextureFormat = 0x28;
extern const IID IID_IDXGIDevice1 = {};
extern const IID IID_IDXGIAdapter1 = {};
extern const IID IID_ID3D11Texture2D = {};
extern const IID IID_IDirectDraw7 = {};

void *Store_SkinVirtualAlloc(int) { return nullptr; }
// The Store's va and _snprintf (the reconstruction's only callers format profiler labels and the mode string)
extern "C++" char *va(const char *format, ...) {
    static char buf[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    return buf;
}
int _snprintf(char *dest, size_t count, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(dest, count, fmt, args);
    va_end(args);
    return n;
}
[[noreturn]] void Store_SkinAllocFatal() { while (1) {} }
[[noreturn]] void Store_ImageAllocFatal() { while (1) {} }
void Store_InitSizedTargetWithDepth(int,int,int,unsigned,unsigned,unsigned,StoreRenderTarget *) {}
int NvAPI_Stereo_SetSurfaceCreationMode(void *,int) { return 0; }
int WINAPI BinkGetRects(void *,unsigned int) { return 0; }
HRESULT WINAPI DirectDrawCreateEx(GUID *,void **,const IID *,void *) { return -1; }
void Store_ImageSetupRenderTarget(int,unsigned,unsigned,unsigned,int,StoreRenderTarget *) {}
unsigned Store_ImageMipBytes(unsigned,unsigned,unsigned,unsigned) { return 0; }
}
// Globals and a callee r_state_store.cpp reaches (its state-object functions are tested here; these aren't)
const dvar_t *r_debugShader;
const dvar_t *r_colorMap;
const dvar_t *r_alphaMap;
const dvar_t *r_normalMap;
const dvar_t *r_specularMap;
const dvar_t *r_glossMap;
const dvar_t *r_occlusionMap;
const dvar_t *r_scaleViewport;
const dvar_t *store_r_outdoorAwayBias;
const dvar_t *store_r_outdoorDownBias;
GfxImage *store_shadowmapSun;
GfxImage *store_shadowmapSpot;
Material *store_depthPrepassMaterial;
ScriptableConstant g_scriptableConstantArray[23];
extern const CodeConstantSource s_codeConsts[1]={{nullptr,0,{},nullptr,0,0}};
bool g_scriptableConstantArrayBuilt;
void R_SetLightProperties(GfxCmdBufSourceState *,const GfxLight *,const GfxLightDef *,LightHasShadowMap,float) {}


void RB_ExecuteRenderCommandsLoop(const void *,int *) {}
void RB_TessCoronaBillboard(Corona *,unsigned int,float,int) {}
void RB_BeginFrame(const void *) {}
void RB_Draw3D() {}
void RB_SwapBuffers() {}
void R_CheckAndApplyVidRestart() {}
bool Image_ReleaseStreamedResources(GfxImage *) { return false; }
void R_ConvertModelLightingSample(const GfxDecodedLightGridColors *,unsigned char *) {}
int Sys_Milliseconds() { return 0; }
int Dvar_ValuesEqual(dvarType_t,DvarValue,DvarValue) { return 1; }
void Dvar_SetBoolFromSource(const dvar_t *,bool,DvarSetSource) {}
void Dvar_SetIntFromSource(const dvar_t *,int,DvarSetSource) {}
void Dvar_SetFloatFromSource(const dvar_t *,float,DvarSetSource) {}
void Dvar_StringToColor(const char *,unsigned char *) {}
void R_InitDynamicMesh(GfxMeshData *,unsigned,unsigned,unsigned) {}
void R_InitDynamicVertexBufferState(GfxVertexBufferState *,int) {}
void R_ShutdownRenderTargets() {}
void Image_Release(GfxImage *) {}
GfxImage *Image_AllocProg(int,unsigned char,unsigned char) { return nullptr; }
int Com_sprintf(char *,int,const char *,...) { return 0; }
int VirtualFree(void *,__SIZE_TYPE__,unsigned) { return 1; }
int GetSystemMetrics(int) { return 0; }
BOOL GetMonitorInfoA(HMONITOR,MONITORINFO *) { return 0; }
HWND GetDesktopWindow() { return nullptr; }
HWND CreateWindowExA(DWORD,const char *,const char *,DWORD,int,int,int,int,HWND,HANDLE,HINSTANCE,void *) { return nullptr; }
BOOL DestroyWindow(HWND) { return 1; }
BOOL ResetEvent(HANDLE) { return 1; }
HANDLE CreateEventA(void *,BOOL,BOOL,const char *) { return nullptr; }
BOOL IsWindow(HWND) { return 0; }
BOOL SetEvent(HANDLE) { return 1; }
DWORD WaitForSingleObject(HANDLE,DWORD) { return 0; }
void Sleep(DWORD) {}
