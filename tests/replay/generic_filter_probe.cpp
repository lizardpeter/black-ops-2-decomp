#include "gfx_d3d/r_store_local.h"

#define MS __attribute__((ms_abi))
void RB_GenericFilterFX(const GfxViewInfo *);
extern "C" {
StoreRenderTarget store_renderTargets[72];
unsigned char store_imageProgs[38*sizeof(GfxImage)];
}
GfxCmdBufSourceState gfxCmdBufSourceState;
GfxCmdBufState gfxCmdBufState;
const StoreCmdBufContext gfxCmdBufContext={&gfxCmdBufSourceState,&gfxCmdBufState};

// Give each shader stage a separate destination plus a shared slot to check copy order.
extern const CustomCodeConstantMapping g_customVertexCodeConstMapping[37]={
    {1,32,{8,0,1}},{3,16,{50,0,1}},{2,64,{17,0,1}}
};
extern const CustomCodeConstantMapping g_customPixelCodeConstMapping[41]={
    {2,0,{12,0,1}},{3,16,{109,0,1}},{1,64,{144,0,1}}
};
struct Draw {
    int target;
    const GfxImage *resolve;
    const Material *material;
    int quadCount;
    unsigned char flag;
    float constants[14][4];
    unsigned short versions[14];
};
struct Trace {
    int stage,count;
    const GfxUI3DBackend *ui;
    const GfxQRCodeBackend *qr;
    Draw draws[8];
    unsigned char constants[4][96];
    bool dirty[4];
};
static Trace trace;
static GfxCmdBufSourceState *source;
static GfxCmdBufState *state;

void RB_UI3D_SetShaderConstants(GfxCmdBufSourceState *s,const GfxUI3DBackend *ui)
{
    trace.stage=trace.stage==0&&s==source?1:-1;
    trace.ui=ui;
    s->input.consts[8][1]=3.5f;
}
void RB_QRCode_SetShaderConstants(GfxCmdBufSourceState *s,const GfxQRCodeBackend *qr)
{
    trace.stage=trace.stage==1&&s==source?2:-1;
    trace.qr=qr;
    s->input.consts[12][2]=-3.5f;
}
void R_SetRenderTarget(const StoreCmdBufContext *ctx,unsigned char target)
{
    trace.stage=trace.stage==2&&ctx->source==source&&ctx->state==state?3:-1;
    trace.draws[trace.count].target=target;
}
void R_Resolve(const StoreCmdBufContext *ctx,GfxImage *image)
{
    trace.stage=trace.stage==3&&ctx->source==source&&ctx->state==state?4:-1;
    trace.draws[trace.count].resolve=image;
}
void R_Set2D(GfxCmdBufSourceState *s){trace.stage=trace.stage==4&&s==source?5:-1;}
static void Record(const Material *m,int count,unsigned char flag)
{
    trace.stage=trace.stage==5?2:-1;
    Draw &d=trace.draws[trace.count++];
    d.material=m;
    d.quadCount=count;
    d.flag=flag;
    memcpy(d.constants,&source->input.consts[165],sizeof(d.constants));
    memcpy(d.versions,&source->constVersions[165],sizeof(d.versions));
}
void RB_DrawSW4Quads(const Material *m,int count){Record(m,count,0);}
void RB_FullScreenFilterWithFlag(const Material *m,unsigned char flag){Record(m,0,flag);}

extern "C" MS void UI(GfxCmdBufSourceState *s,const GfxUI3DBackend *ui){RB_UI3D_SetShaderConstants(s,ui);}
extern "C" MS void QR(GfxCmdBufSourceState *s,const GfxQRCodeBackend *qr){RB_QRCode_SetShaderConstants(s,qr);}
extern "C" MS void Target(const StoreCmdBufContext *ctx,unsigned char target){R_SetRenderTarget(ctx,target);}
extern "C" MS void Resolve(const StoreCmdBufContext *ctx,GfxImage *image){R_Resolve(ctx,image);}
extern "C" MS void Set2D(GfxCmdBufSourceState *s){R_Set2D(s);}
extern "C" MS void Quads(const Material *m,int count){RB_DrawSW4Quads(m,count);}
extern "C" MS void Screen(const Material *m,unsigned char flag){RB_FullScreenFilterWithFlag(m,flag);}

static void Setup(GfxCmdBufSourceState *s,GfxCmdBufState *cmd)
{
    source=s;
    state=cmd;
    memset(&trace,0,sizeof(trace));
    memset(state->prim.constantsDirty,0,sizeof(state->prim.constantsDirty));
    for(int i=0;i<4;++i) state->prim.constants[i]=trace.constants[i];
}
extern "C" int RunFilter(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    unsigned random=seed;
    auto next=[&](){return random=random*1664525u+1013904223u;};
    auto sample=[&](){return static_cast<int>(next())/1073741824.0f;};
    static Material materials[8][4];
    GfxPostFxInfo post={};
    GfxViewInfo view={};
    view.postFxInfo=&post;
    view.displayViewport.width=1366;
    view.displayViewport.height=768;
    for(int i=0;i<4;++i){
        view.viewParms.origin[i]=sample();
        for(int j=0;j<4;++j){
            view.viewParms.viewMatrix.m[i][j]=sample();
            view.viewParms.projectionMatrix.m[i][j]=sample();
        }
    }
    auto &filter=post.genericFilter;
    for(int i=0;i<8;++i){
        filter.bitFlag[i]=static_cast<int>(next());
        for(int j=0;j<4;++j){
            filter.passEnabled[i][j]=j!=0||((seed>>i)&1)!=0;
            if(seed%5!=0||next()%3!=0) filter.passMaterial[i][j]=&materials[i][j];
            filter.passQuads[i][j]=static_cast<int>(next()%9)-3;
            for(float &f:filter.passParam[i][j]) f=sample();
        }
    }
    static GfxImage images[5];
    store_renderTargets[2].width=1920;
    store_renderTargets[2].height=1080;
    store_renderTargets[7].image=&images[0];
    store_renderTargets[17].image=seed&1?&images[1]:nullptr;
    store_renderTargets[19].image=seed&2?&images[2]:nullptr;
    memcpy(image+rvas[1],store_renderTargets,sizeof(store_renderTargets));
    memcpy(image+rvas[2],g_customVertexCodeConstMapping,sizeof(g_customVertexCodeConstMapping));
    memcpy(image+rvas[3],g_customPixelCodeConstMapping,sizeof(g_customPixelCodeConstMapping));
    memset(&gfxCmdBufSourceState,0,sizeof(gfxCmdBufSourceState));
    for(auto &row:gfxCmdBufSourceState.input.consts) for(float &v:row) v=sample();
    gfxCmdBufSourceState.input.codeImages[33]=&images[3];
    gfxCmdBufSourceState.input.codeImages[34]=&images[4];
    auto *original=reinterpret_cast<GfxCmdBufSourceState *>(image+rvas[4]);
    memcpy(original,&gfxCmdBufSourceState,sizeof(*original));
    Setup(original,reinterpret_cast<GfxCmdBufState *>(image+rvas[5]));
    reinterpret_cast<void (MS *)(const GfxViewInfo *)>(image+rvas[0])(&view);
    memcpy(trace.dirty,state->prim.constantsDirty,sizeof(trace.dirty));
    Trace expected;
    memcpy(&expected,&trace,sizeof(expected));
    Setup(&gfxCmdBufSourceState,&gfxCmdBufState);
    RB_GenericFilterFX(&view);
    memcpy(trace.dirty,state->prim.constantsDirty,sizeof(trace.dirty));
    if(trace.stage!=2||memcmp(&expected,&trace,sizeof(trace))) return 1;
    for(int i=0;i<2;++i){
        const int index=35+2*i;
        if(original->input.codeImages[41+i]!=reinterpret_cast<GfxImage *>(image+rvas[6])+index) return 2;
        original->input.codeImages[41+i]=Image_GetProg(index);
    }
    if(memcmp(source,original,sizeof(*source))) return 3;
    return 0;
}
