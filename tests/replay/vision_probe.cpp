// The post-processing passes share the original colour-matrix helpers (checked in verify_color_matrix.py).
#include "gfx_d3d/r_store_local.h"
#include "universal/com_math_color_store.h"

#define MS __attribute__((ms_abi))
void RB_SetVisionSetColorCorrection(const GfxViewInfo *);
void RB_ReviveFX(const GfxViewInfo *);

extern "C" {
StoreRenderTarget store_renderTargets[72];
r_global_permanent_t rgp;
int store_uiRefresh_hiresActive;
}
GfxCmdBufSourceState gfxCmdBufSourceState;
GfxCmdBufState gfxCmdBufState;
const StoreCmdBufContext gfxCmdBufContext={&gfxCmdBufSourceState,&gfxCmdBufState};

using Matrix=void (MS *)(vec4_t *,float);
static Matrix temperature,rotation;
void colorTempMatrix(vec4_t *const out,float temp){temperature(out,temp);}
void colorHueMatrix(vec4_t *const out,float hue){rotation(out,hue);}

struct Trace {
    int stage;
    float radius;
    unsigned char src;
    unsigned char target;
    const Material *material;
    const GfxViewInfo *view;
    GfxCmdBufSourceState atTarget;
    GfxCmdBufSourceState atDraw;
};
static Trace trace;
static GfxCmdBufSourceState *source;
static GfxCmdBufState *state;

void RB_GaussianFilterImage(float radius,unsigned char src,unsigned char)
{
    trace.stage=trace.stage==0?1:-1;
    trace.radius=radius;
    trace.src=src;
}
void R_SetRenderTarget(const StoreCmdBufContext *ctx,unsigned char target)
{
    trace.stage=trace.stage==1&&ctx->source==source&&ctx->state==state?2:-1;
    trace.target=target;
    memcpy(&trace.atTarget,source,sizeof(*source));
}
void RB_Filter(const Material *material,const GfxViewInfo *view)
{
    trace.stage=trace.stage==2?3:-1;
    trace.material=material;
    trace.view=view;
    memcpy(&trace.atDraw,source,sizeof(*source));
}

extern "C" MS void Blur(float radius,unsigned char src){RB_GaussianFilterImage(radius,src,13);}
extern "C" MS void Target(const StoreCmdBufContext *ctx,unsigned char target){R_SetRenderTarget(ctx,target);}
extern "C" MS void Draw(const Material *material,const GfxViewInfo *view){RB_Filter(material,view);}

extern "C" int RunVision(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Original=void (MS *)(const GfxViewInfo *);
    temperature=reinterpret_cast<Matrix>(image+rvas[2]);
    rotation=reinterpret_cast<Matrix>(image+rvas[3]);
    unsigned random=seed;
    auto sample=[&](){
        random=random*1664525u+1013904223u;
        return static_cast<int>(random)/1073741824.0f;
    };
    GfxPostFxInfo post={};
    float *colors[]={post.visColorRangeS,post.visColorRangeE,post.visColorShadowMatrixR,
        post.visColorShadowMatrixG,post.visColorShadowMatrixB,post.visColorMidtoneMatrixR,
        post.visColorMidtoneMatrixG,post.visColorMidtoneMatrixB,post.visColorHilightMatrixR,
        post.visColorHilightMatrixG,post.visColorHilightMatrixB,post.visColorFinalGamma,
        post.visColorFinalSaturation,post.visColorFinalBlend};
    if(seed!=0)
        for(auto v:colors)
            for(int i=0;i<4;++i) v[i]=sample();
    if(seed%5==0){
        post.visColorFinalSaturation[0]=1;
        post.visColorFinalSaturation[1]=-1;
        post.visColorFinalSaturation[2]=0;
    }
    if(seed%7==0) memcpy(post.visColorRangeS,post.visColorRangeE,sizeof(post.visColorRangeS));
    if(seed%11==0) post.visColorRangeS[0]=NAN;
    post.useColorControl=seed%3!=0;
    post.colorSaturation=sample();
    post.colorTemp=6500.0f+sample()*5000.0f;
    post.colorHue=sample()*180.0f;
    post.reviveFx.reviveEdgeColorTemp=6500.0f+sample()*5000.0f;
    post.reviveFx.reviveEdgeSaturation=sample();
    for(int i=0;i<3;++i){
        post.colorScale[i]=sample();
        post.reviveFx.reviveEdgeScale[i]=sample();
        post.reviveFx.reviveEdgeContrast[i]=sample();
        post.reviveFx.reviveEdgeOffset[i]=sample();
    }
    post.reviveFx.reviveEdgeMaskAdjust=sample();
    post.reviveFx.reviveEdgeAmount=sample();
    GfxViewInfo view={};
    view.postFxInfo=&post;
    Material material={};
    GfxImage scene={};
    rgp.reviveFXMaterial=&material;
    store_renderTargets[7].image=&scene;
    store_renderTargets[4].width=1280;
    store_renderTargets[4].height=720;
    store_uiRefresh_hiresActive=seed%13==0;
    memcpy(image+rvas[4],&rgp,sizeof(rgp));
    memcpy(image+rvas[5],store_renderTargets,sizeof(store_renderTargets));
    memcpy(image+rvas[6],&store_uiRefresh_hiresActive,sizeof(store_uiRefresh_hiresActive));
    auto *original=reinterpret_cast<GfxCmdBufSourceState *>(image+rvas[7]);
    auto *originalState=reinterpret_cast<GfxCmdBufState *>(image+rvas[8]);
    memset(&gfxCmdBufSourceState,0,sizeof(gfxCmdBufSourceState));
    if(seed%8==0) memset(gfxCmdBufSourceState.input.consts,0xff,sizeof(gfxCmdBufSourceState.input.consts));
    if(seed%4==0) memset(gfxCmdBufSourceState.constVersions,0xff,sizeof(gfxCmdBufSourceState.constVersions));
    memcpy(original,&gfxCmdBufSourceState,sizeof(*original));
    for(int i=0;i<2;++i){
        for(int pass=0;pass<2;++pass){
            source=original;
            state=originalState;
            memset(&trace,0,sizeof(trace));
            reinterpret_cast<Original>(image+rvas[i])(&view);
            Trace expected;
            memcpy(&expected,&trace,sizeof(trace));
            source=&gfxCmdBufSourceState;
            state=&gfxCmdBufState;
            memset(&trace,0,sizeof(trace));
            if(i==0) RB_SetVisionSetColorCorrection(&view);
            else RB_ReviveFX(&view);
            if(memcmp(source,original,sizeof(*source))){
                for(int c=0;c<211;++c)
                    if(memcmp(source->input.consts[c],original->input.consts[c],16)||
                       source->constVersions[c]!=original->constVersions[c]) return (i+1)*1000+c;
                return (i+1)*1000+998;
            }
            if(trace.stage<0||memcmp(&expected,&trace,sizeof(trace))) return (i+1)*1000+999;
        }
    }
    return 0;
}
