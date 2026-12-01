#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/win_common.h"
#include <cstring>
#include <cstdlib>
#include <cstdint>

int store_142155DFC;
const dvar_t *store_imageCreateDvar;
const dvar_t *sm_polygonOffsetBias;
const dvar_t *sm_polygonOffsetScale;
const dvar_t *r_texFilterQuality;
GfxStateBits *varGfxStateBits;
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
extern "C" {
const char *store_codeImageNames[55];
GfxImage *store_grayImage;
}
struct GfxWorld;
GfxWorld *store_world;

static float codeMatRows[8]={1.0f,2.0f,3.0f,4.0f,5.0f,6.0f,7.0f,8.0f};
static const float *WINAPI mockGetCodeMatrix(GfxCmdBufSourceState *,unsigned idx,unsigned row){
    auto &e=ev(305);e.words[0]=idx;e.words[1]=row;
    return codeMatRows;
}
const float *R_GetCodeMatrix(GfxCmdBufSourceState *s,unsigned int idx,unsigned int row){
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
    retryPtr=entry?reinterpret_cast<int *>(g+0x20):&store_142155DFC;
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

    // Setup for R_UpdateVertexDecl, R_SetupPass, R_SetIndexDataIndexCount, Store_SetVertexData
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
            case 2:Store_CreateStateBits();break;
            case 3:cap.ret=reinterpret_cast<uintptr_t>(R_HW_CreateBlendState(bits0));break;
            case 4:cap.ret=reinterpret_cast<uintptr_t>(R_HW_CreateDepthStencilState(bits1,static_cast<unsigned char>(extra)));break;
            case 5:R_ChangeDepthRange(st,drType);break;
            case 6:R_ClearAllStreamSources(prim);break;
            case 7:R_ShutdownCmdBufState(st);break;
            case 8:R_DrawIndexedPrimitive(st,prim,&drawArgs);break;
            case 9:R_Resolve(&ctx,reinterpret_cast<GfxImage *>(imgRecord));break;
            case 10:Store_SetState(st,&cap.stateBits);break;
            case 11:Store_SetStreamSource(prim,vbArg,vbOff,vbStride);break;
            case 12:R_HW_ForceSamplerState(context,sampIdx,sampState);break;
            case 13:R_UpdateVertexDecl(st);break;
            case 14:R_SetupPass(&ctx,passIdx);break;
            case 15:cap.ret=static_cast<uintptr_t>(R_SetIndexDataIndexCount(st,srcIndices,12));break;
            default:cap.ret=static_cast<uintptr_t>(Store_SetVertexData(st,srcVerts,2));break;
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
