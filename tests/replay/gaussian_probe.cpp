// Replay the complete pass array and the alternating-target draw stream.
#include "gfx_d3d/r_store_local.h"

#define MS __attribute__((ms_abi))
extern "C" {
StoreRenderTarget store_renderTargets[72];
Material *store_symmetricFilterMaterial[8];
MS float HostExp(float x){return expf(x);}
}
GfxCmdBufSourceState gfxCmdBufSourceState;
GfxCmdBufState gfxCmdBufState;
const StoreCmdBufContext gfxCmdBufContext={&gfxCmdBufSourceState,&gfxCmdBufState};
static GfxCmdBufSourceState *source;
static GfxCmdBufState *state;

struct Draw {
    int target,width,height,behavior;
    const GfxImage *previous,*input;
    const Material *material;
    float taps[8][4];
    unsigned short versions[8];
    float args[8];
    unsigned color;
};
struct Trace {
    Draw draws[32];
    int count,stage;
    const GfxImage *resolved;
};
static Trace trace;

void R_SetRenderTarget(const StoreCmdBufContext *ctx,unsigned char target)
{
    trace.stage=trace.stage==0&&ctx->source==source&&ctx->state==state?1:-1;
    Draw &draw=trace.draws[trace.count];
    draw.target=target;
    draw.width=source->renderTargetWidth;
    draw.height=source->renderTargetHeight;
    draw.behavior=source->viewportBehavior;
    draw.previous=source->input.codeImages[8];
    memcpy(draw.taps,&source->input.consts[26],sizeof(draw.taps));
    memcpy(draw.versions,&source->constVersions[26],sizeof(draw.versions));
}
void R_Set2D(GfxCmdBufSourceState *s){trace.stage=trace.stage==1&&s==source?2:-1;}
void RB_DrawStretchPic(const Material *m,float x,float y,float w,float h,float s0,float t0,float s1,float t1,unsigned color)
{
    trace.stage=trace.stage==2?3:-1;
    Draw &draw=trace.draws[trace.count];
    draw.material=m;
    draw.color=color;
    draw.input=source->input.codeImages[8];
    const float args[]={x,y,w,h,s0,t0,s1,t1};
    memcpy(draw.args,args,sizeof(args));
}
void RB_EndTessSurface()
{
    trace.stage=trace.stage==3?0:-1;
    ++trace.count;
}
void R_Resolve(const StoreCmdBufContext *ctx,GfxImage *image)
{
    trace.stage=trace.stage==0&&ctx->source==source&&ctx->state==state?4:-1;
    trace.resolved=image;
}

extern "C" MS void Target(const StoreCmdBufContext *ctx,unsigned char target){R_SetRenderTarget(ctx,target);}
extern "C" MS void Set2D(GfxCmdBufSourceState *s){R_Set2D(s);}
extern "C" MS void DrawPic(const Material *m,float x,float y,float w,float h,float s0,float t0,float s1,float t1,unsigned c)
{
    RB_DrawStretchPic(m,x,y,w,h,s0,t0,s1,t1,c);
}
extern "C" MS void End(){RB_EndTessSurface();}
extern "C" MS void Resolve(const StoreCmdBufContext *ctx,GfxImage *image){R_Resolve(ctx,image);}

extern "C" int RunGaussian(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Chain=int (MS *)(float,float,int,int,int,int,int,GfxImageFilterPass *);
    using Filter=void (MS *)(float,float,unsigned char,unsigned char,unsigned char);
    static GfxImage images[72];
    static Material materials[8];
    for(int i=0;i<8;++i) store_symmetricFilterMaterial[i]=&materials[i];
    memcpy(image+rvas[2],store_symmetricFilterMaterial,sizeof(store_symmetricFilterMaterial));
    for(int i=0;i<72;++i){
        store_renderTargets[i].image=&images[i];
        store_renderTargets[i].width=960;
        store_renderTargets[i].height=540;
    }
    const unsigned char src=7,dst=seed%3==0?7:13,tmp=seed%5==0?15:9;
    if(seed%4==0) store_renderTargets[src].width=1920;
    if(seed%4==1) store_renderTargets[src].height=1080;
    if(seed%4==2) store_renderTargets[src].width=640;
    store_renderTargets[tmp].width=987;
    store_renderTargets[tmp].height=456;
    memcpy(image+rvas[3],store_renderTargets,sizeof(store_renderTargets));
    const float boundary[]={0.01f,0.3295051f,0.32950512f,0.5f,1.3895605f,1.389561f,4.0f,
                            6.4977503f,6.497751f,10.0f,36.0f,50.0f};
    float rx=boundary[seed%12],ry=boundary[(seed/12)%12];
    if(seed>143){
        rx=(seed*1664525u+1013904223u)/214748364.0f;
        ry=(seed*2654435761u)/214748364.0f;
        if(seed%7==0) ry=rx;
    }
    const int sw=store_renderTargets[src].width,sh=store_renderTargets[src].height;
    const int dw=store_renderTargets[dst].width,dh=store_renderTargets[dst].height;
    const int limit=seed%33;
    GfxImageFilterPass a[33],b[33];
    memset(a,0xa5,sizeof(a));
    memset(b,0xa5,sizeof(b));
    const int expected=reinterpret_cast<Chain>(image+rvas[0])(rx,ry,sw,sh,dw,dh,limit,a);
    const int count=RB_GenerateGaussianFilterChain(rx,ry,sw,sh,dw,dh,limit,b);
    if(expected!=count||count>32) return 1;
    if(memcmp(a,b,sizeof(a))){
        for(int i=0;i<33;++i) if(memcmp(&a[i],&b[i],sizeof(a[i]))) return 100+i;
    }

    auto *original=reinterpret_cast<GfxCmdBufSourceState *>(image+rvas[4]);
    memset(original,0xa5,sizeof(*original));
    memset(&gfxCmdBufSourceState,0xa5,sizeof(gfxCmdBufSourceState));
    if(seed%2==0){
        memset(original->constVersions,0xff,sizeof(original->constVersions));
        memset(gfxCmdBufSourceState.constVersions,0xff,sizeof(gfxCmdBufSourceState.constVersions));
    }
    source=original;
    state=reinterpret_cast<GfxCmdBufState *>(image+rvas[5]);
    memset(&trace,0,sizeof(trace));
    reinterpret_cast<Filter>(image+rvas[1])(rx,ry,src,dst,tmp);
    Trace reference;
    memcpy(&reference,&trace,sizeof(trace));
    source=&gfxCmdBufSourceState;
    state=&gfxCmdBufState;
    memset(&trace,0,sizeof(trace));
    RB_GaussianFilter(rx,ry,src,dst,tmp);
    if(trace.stage<0||trace.count!=count||memcmp(&trace,&reference,sizeof(trace))) return 2;
    if(memcmp(original,source,sizeof(*source))) return 3;
    return 0;
}
