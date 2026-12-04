#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_state_store.h"
#include "gfx_d3d/r_image_release.h"
#include "universal/dvar.h"
#include <cstring>
#include <cstdlib>
#include <cstdint>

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
GfxCmdBufInput gfxCmdBufInput;
GfxDrawConsts gfxDrawConsts;
GfxImage *store_shadowmapSun;
GfxImage *store_shadowmapSpot;
Material *store_sortedMaterials[4096];
Material *store_depthPrepassMaterial;
ScriptableConstant g_scriptableConstantArray[23];
extern const CodeConstantSource s_codeConsts[1]={{nullptr,0,{},nullptr,0,0}};
bool g_scriptableConstantArrayBuilt;
extern "C" {StoreRenderTarget store_renderTargets[72];unsigned store_shaderImageSlotCount;}
// Link stand-ins for what r_state_store.cpp's state-object, stream and depth-range functions reach (the pipeline
// replay tests those; this one doesn't call them), and the command-buffer state set-up in r_state_utils_store.cpp.
#include "gfx_d3d/r_pipeline_state_store.h"
extern "C" {
int store_142155DFC;
}
ID3D11Buffer *constBuffer[4];
ID3D11Device *device;
extern "C" {
GfxWorldDraw *g_worldDraw;
GfxCmdBufState gfxCmdBufState;
StoreStateTree s_blendStates{};
StoreStateTree s_depthStencilStates{};
ID3D11SamplerState *s_samplerStates[256];
GfxImage *store_whiteImage;
}
extern "C" [[noreturn]] void HttpThrowTreeSize() { while (1) {} }
extern "C" void *XCurlInsertNode(void *,const void *,void *node) { return node; }
void R_HW_ForceSamplerState(ID3D11DeviceContext *,unsigned int,unsigned int) {}
void R_InitCmdBufState(GfxCmdBufState *,const GfxBackEndData *) {}
void R_ShutdownCmdBufState(GfxCmdBufState *) {}

#define MS __attribute__((ms_abi))
struct Event {unsigned id, data[8];};
struct Capture {
    unsigned n,bad;
    int ret;
    GfxViewport vpOut;
    Event events[32];
    alignas(16) unsigned char source[0x1b70];
    alignas(16) unsigned char state[0x5420];
};
static Capture cap;
static void *slots[54],**dev=slots;
static unsigned char input[0x150];
static float color[4];
static StoreRenderTarget *table;
static dvar_t dvarDbg,dvarCol,dvarAlp,dvarNrm,dvarSpc,dvarGls,dvarOcc,dvarScl;
static GfxCmdBufInput localInput;
static unsigned char fakeBackEnd[0x4ac000];

static Event &ev(unsigned n,void *self){if(self!=&dev)++cap.bad;auto &e=cap.events[cap.n++];e.id=n;return e;}
static int MS mockAtoi(const char *s){auto &e=cap.events[cap.n++];e.id=1;return atoi(s);}
static double MS mockAtof(const char *s){auto &e=cap.events[cap.n++];e.id=2;return atof(s);}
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

static void MS unbind(void *self,unsigned i,unsigned count,void *const *p){
    auto &e=ev(8,self);e.data[0]=i;e.data[1]=count;
    uintptr_t addr=reinterpret_cast<uintptr_t>(p);
    if(addr<0x10000) e.data[2]=static_cast<unsigned>(addr);
    else if(*p) ++cap.bad;
}
static void MS bind(void *self,unsigned n,void *const *p,void *d){auto &e=ev(33,self);e.data[0]=n;e.data[1]=reinterpret_cast<uintptr_t>(*p);e.data[2]=reinterpret_cast<uintptr_t>(d);}
static void MS viewport(void *self,unsigned n,const float *v){auto &e=ev(44,self);e.data[0]=n;memcpy(e.data+1,v,24);}
static void MS clearColor(void *self,void *v,const float *c){auto &e=ev(50,self);e.data[0]=reinterpret_cast<uintptr_t>(v);memcpy(e.data+1,c,16);}
static void MS clearDepth(void *self,void *v,unsigned flags,float depth,unsigned char stencil){auto &e=ev(53,self);e.data[0]=reinterpret_cast<uintptr_t>(v);e.data[1]=flags;memcpy(e.data+2,&depth,4);e.data[3]=stencil;}
static void *MS mockMemset(void *dst,int c,__SIZE_TYPE__ n){return memset(dst,c,n);}
static void *MS mockMemcpy(void *dst,const void *src,__SIZE_TYPE__ n){return memcpy(dst,src,n);}

template<class T>static void put(void *p,unsigned off,T v){memcpy(static_cast<unsigned char *>(p)+off,&v,sizeof(v));}

extern "C" void *MockState(unsigned i){
    switch(i){
        case 0:return (void*)mockAtoi;
        case 1:return (void*)mockAtof;
        case 2:return (void*)mockMemset;
        default:return (void*)mockMemcpy;
    }
}

extern "C" void RunState(void *entry,void *globals,unsigned kind,unsigned seed,unsigned mode,unsigned mask,unsigned pattern,unsigned count,Capture *out){
    cap={};slots[8]=(void*)unbind;slots[33]=(void*)bind;slots[44]=(void*)viewport;slots[50]=(void*)clearColor;slots[53]=(void*)clearDepth;
    auto *g=static_cast<unsigned char *>(globals);
    table=entry?reinterpret_cast<StoreRenderTarget *>(g+0x100):store_renderTargets;
    store_shaderImageSlotCount=count;

    auto next=[&](){seed=seed*1664525u+1013904223u;return seed;};
    for(auto &b:cap.source)b=next()>>24;
    for(auto &b:cap.state)b=next()>>24;
    for(auto &b:input)b=next()>>24;
    for(unsigned i=0;i<72;++i)table[i]={reinterpret_cast<GfxImage *>(uintptr_t(1+i%5)),reinterpret_cast<void *>(uintptr_t((i%4)*16)),reinterpret_cast<void *>(uintptr_t((i%3)*32)),static_cast<unsigned short>(next()),static_cast<unsigned short>(next()),next()};
    unsigned char old=pattern%12,id=mode%12;
    put(cap.state,0x5404,old);put(cap.state,0xd0,&dev);
    for(unsigned i=0;i<16;++i)put(cap.state,0x50+8*i,reinterpret_cast<GfxImage *>(uintptr_t(next()%6)));
    if(pattern&16)table[id].image=nullptr;
    if(pattern&32)table[id].colorView=table[old].colorView;
    if(pattern&64)table[id].depthView=table[old].depthView;
    for(unsigned i=0;i<3;++i){put(cap.source,0x1ac0+i*4,static_cast<float>(int(next()%1000)-500)/8);put(input,0x100+i*4,static_cast<float>(int(next()%1000)-500)/8);}
    unsigned flags[]={0,0x80000000,0x3f800000,0xbf800000,0x7fc00000};
    put(input,0x10c,flags[pattern%5]);
    put(cap.source,0x1ae0,input+0);
    put(cap.source,0x1b10,mode%3);
    for(auto &v:color)v=static_cast<float>(next()%1024)/1024;
    float depth=static_cast<float>(next()%1024)/1024;

    // Setup for kinds 4..10
    dvarDbg={};dvarDbg.type=6;dvarDbg.current.integer=static_cast<int>(mode%7);r_debugShader=&dvarDbg;
    dvarCol={};dvarCol.type=6;dvarCol.current.integer=static_cast<int>(mode%5);r_colorMap=&dvarCol;
    dvarAlp={};dvarAlp.type=6;dvarAlp.current.integer=static_cast<int>(pattern%3);r_alphaMap=&dvarAlp;
    dvarNrm={};dvarNrm.type=2;dvarNrm.current.value=static_cast<float>(seed&7)*0.25f;r_normalMap=&dvarNrm;
    dvarSpc={};dvarSpc.type=6;dvarSpc.current.integer=static_cast<int>(mode%3);r_specularMap=&dvarSpc;
    dvarGls={};dvarGls.type=6;dvarGls.current.integer=static_cast<int>(pattern%7);r_glossMap=&dvarGls;
    dvarOcc={};dvarOcc.type=6;dvarOcc.current.integer=static_cast<int>(seed%4);r_occlusionMap=&dvarOcc;
    dvarScl={};dvarScl.type=2;dvarScl.current.value=(pattern&1)?1.0f:(0.25f+0.25f*static_cast<float>(mode%3));r_scaleViewport=&dvarScl;
    if(entry){
        put(g,0x00,count);
        put(g,0x08,r_debugShader);
        put(g,0x10,r_colorMap);
        put(g,0x18,r_alphaMap);
        put(g,0x20,r_normalMap);
        put(g,0x28,r_specularMap);
        put(g,0x30,r_glossMap);
        put(g,0x38,r_occlusionMap);
        put(g,0x40,r_scaleViewport);
    }
    auto *globalInp=entry?reinterpret_cast<GfxCmdBufInput *>(g+0xa00):&gfxCmdBufInput;
    auto *srcBytes=reinterpret_cast<unsigned char *>(&localInput);
    for(unsigned i=0;i<sizeof(GfxCmdBufInput);++i)srcBytes[i]=static_cast<unsigned char>((i*13+seed)&0xff);
    memcpy(globalInp,&localInput,sizeof(GfxCmdBufInput));
    const GfxCmdBufInput *argInp=(pattern&1)?globalInp:&localInput;

    auto *s=reinterpret_cast<GfxCmdBufSourceState *>(cap.source);
    auto *st=reinterpret_cast<GfxCmdBufState *>(cap.state);
    s->viewportBehavior=static_cast<unsigned char>(pattern&1);
    s->renderTargetWidth=640+static_cast<int>((mode%4)*320);
    s->renderTargetHeight=360+static_cast<int>((mode%4)*180);
    s->sceneViewport={static_cast<int>(seed%32),static_cast<int>((seed>>5)%32),s->renderTargetWidth,s->renderTargetHeight};
    cap.vpOut=s->sceneViewport;

    const unsigned constIdx=seed%200;
    float vecArg[4]={1.25f,-2.5f,3.75f,static_cast<float>(mode)};
    if(pattern&1)memcpy(s->input.consts[constIdx],vecArg,16);

    const Material *fakeMat=reinterpret_cast<const Material *>(0x77000);
    st->material=fakeMat;
    auto *ovrs=reinterpret_cast<GfxTextureOverride *>(fakeBackEnd+0x4ab9b0);
    ovrs[0].prev=-1;
    ovrs[0].type=(pattern&1)?0:2;
    ovrs[0].dobjModelMask=(pattern&2)?0xffffu:0u;
    ovrs[0].mat=(pattern&4)?nullptr:fakeMat;
    if(kind==10)for(unsigned i=0;i<16;++i)st->samplerTexture[i]=reinterpret_cast<GfxImage *>(uintptr_t(0x100+i));
    if(ovrs[0].type==0){
        ovrs[0].image.img1=reinterpret_cast<GfxImage *>(uintptr_t(0x102));
        ovrs[0].image.img2=reinterpret_cast<const GfxImage *>(0x999);
    } else {
        ovrs[0].shaderConst.constIdx=constIdx;
        memcpy(ovrs[0].shaderConst.value,vecArg,16);
    }
    const int ovrHead=(mode==0)?-1:0;

    StoreCmdBufContext ctx{s,st};
    if(entry){
        switch(kind){
            case 0:reinterpret_cast<void(MS *)(GfxCmdBufSourceState *)>(entry)(s);break;
            case 1:reinterpret_cast<void(MS *)(GfxCmdBufSourceState *)>(entry)(s);break;
            case 2:reinterpret_cast<void(MS *)(const StoreCmdBufContext *,unsigned char)>(entry)(&ctx,id);break;
            case 3:reinterpret_cast<void(MS *)(GfxCmdBufState *,unsigned char,const float *,float,unsigned char)>(entry)(st,mask,color,depth,pattern);break;
            case 4:reinterpret_cast<void(MS *)(GfxCmdBufSourceState *,const GfxCmdBufInput *,int)>(entry)(s,argInp,static_cast<int>(mode));break;
            case 5:reinterpret_cast<void(MS *)(GfxCmdBufSourceState *)>(entry)(s);break;
            case 6:reinterpret_cast<void(MS *)(const GfxCmdBufSourceState *,GfxViewport *)>(entry)(s,&cap.vpOut);break;
            case 7:reinterpret_cast<void(MS *)(GfxCmdBufSourceState *,GfxViewport *)>(entry)(s,&cap.vpOut);break;
            case 8:reinterpret_cast<void(MS *)(GfxCmdBufSourceState *)>(entry)(s);break;
            case 9:cap.ret=reinterpret_cast<int(MS *)(GfxCmdBufSourceState *,unsigned,const float *)>(entry)(s,constIdx,vecArg);break;
            default:reinterpret_cast<void(MS *)(const GfxBackEndData *,const StoreCmdBufContext *,unsigned,int)>(entry)(reinterpret_cast<const GfxBackEndData *>(fakeBackEnd),&ctx,seed&15,ovrHead);break;
        }
    } else {
        switch(kind){
            case 0:Store_ResetWorldMatrix(s);break;
            case 1:Store_Set3DView(s);break;
            case 2:R_SetRenderTarget(&ctx,id);break;
            case 3:Store_ClearScreen(st,mask,color,depth,pattern);break;
            case 4:R_InitCmdBufSourceState(s,argInp,static_cast<int>(mode));break;
            case 5:R_SetDebugShaderFeatures(s);break;
            case 6:R_GetViewport(s,&cap.vpOut);break;
            case 7:R_UpdateViewport(s,&cap.vpOut);break;
            case 8:R_Set2D(s);break;
            case 9:cap.ret=R_UpdateCodeConstantFromVec4(s,constIdx,vecArg);break;
            default:R_TextureOverride(reinterpret_cast<const GfxBackEndData *>(fakeBackEnd),&ctx,seed&15,ovrHead);break;
        }
    }
    put(cap.source,0x1ae0,0ull);
    *out=cap;
}
extern "C" unsigned StateCaptureSize(){return sizeof(Capture);}
void R_SetLightProperties(GfxCmdBufSourceState *,const GfxLight *,const GfxLightDef *,LightHasShadowMap,float){}
