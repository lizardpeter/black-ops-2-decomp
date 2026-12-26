#include "gfx_d3d/r_store_local.h"
#include <stdlib.h>

#define MS __attribute__((ms_abi))

void RB_FlameFX(const GfxViewInfo *);
void RB_ElectrifiedFX(const GfxViewInfo *);
void RB_TransportedFX(const GfxViewInfo *);
void RB_PoisonFX(const GfxViewInfo *);

extern "C" {
StoreRenderTarget store_renderTargets[72];
r_global_permanent_t rgp;
const dvar_t *store_r_flameScaler;
const dvar_t *store_r_poisonFX_pulse;
const dvar_t *store_r_poisonFX_dvisionX;
MS double HostAtof(const char *s){return atof(s);}
MS float HostSin(float x){return sinf(x);}
MS float HostCos(float x){return cosf(x);}
}

GfxCmdBufSourceState gfxCmdBufSourceState;
GfxCmdBufState gfxCmdBufState;
const StoreCmdBufContext gfxCmdBufContext={&gfxCmdBufSourceState,&gfxCmdBufState};

struct Trace {
    GfxCmdBufSourceState atTarget;
    GfxCmdBufSourceState atFilter;
    const Material *material;
    const GfxViewInfo *view;
    int phase;
    int target;
};
static Trace trace;
static GfxCmdBufSourceState *source;
static GfxCmdBufState *state;

void R_SetRenderTarget(const StoreCmdBufContext *ctx,unsigned char target)
{
    trace.phase=trace.phase==0&&ctx->source==source&&ctx->state==state?1:-1;
    trace.target=target;
    memcpy(&trace.atTarget,source,sizeof(*source));
}

void RB_Filter(const Material *material,const GfxViewInfo *view)
{
    trace.phase=trace.phase==1?2:-1;
    trace.material=material;
    trace.view=view;
    memcpy(&trace.atFilter,source,sizeof(*source));
}

extern "C" MS void SetTarget(const StoreCmdBufContext *ctx,unsigned char target){R_SetRenderTarget(ctx,target);}
extern "C" MS void Filter(const Material *material,const GfxViewInfo *view){RB_Filter(material,view);}

extern "C" int RunComposite(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Original=void (MS *)(const GfxViewInfo *);
    using Native=void (*)(const GfxViewInfo *);
    const Native functions[]={RB_FlameFX,RB_ElectrifiedFX,RB_TransportedFX,RB_PoisonFX};
    unsigned random=seed;
    auto next=[&](){return random=1664525u*random+1013904223u;};
    auto sample=[&](){return static_cast<int>(next())/1073741824.0f;};
    GfxPostFxInfo post={};
    GfxQuadMeshData mesh={};
    GfxViewInfo view={};
    mesh.width=seed%31==0?0.0f:static_cast<float>(320+next()%3456);
    view.postFxInfo=&post;
    view.fullSceneViewMesh=&mesh;
    view.sceneDef.floatTime=sample()*1000.0f;
    post.poisonFx.curAmount=sample();
    auto setup=[&](GfxCompositeFx &fx){
        fx.distortionScale[0]=sample();
        fx.distortionScale[1]=seed%4==0?0.0f:sample();
        fx.distortionMagnitude=sample();
        fx.frameRate=sample()*60.0f;
        fx.startMSec=seed%17==0?static_cast<int>(next()):1000;
        fx.currentTime=next()%3001;
        fx.duration=seed%5==0?0:static_cast<int>(next()%2000);
    };
    setup(post.flameFx);
    setup(post.electrifiedFx);
    setup(post.transportedFx);
    Material materials[4]={};
    for(auto &material:materials){
        material.textureAtlasRowCount=next()>>24;
        material.textureAtlasColumnCount=next()>>24;
    }
    rgp.permapAssets.flameThrowerFXMaterial=&materials[0];
    rgp.permapAssets.electrifiedFXMaterial=&materials[1];
    rgp.permapAssets.transportedFXMaterial=&materials[2];
    rgp.poisonFXMaterial=&materials[3];
    memcpy(image+rvas[4],&rgp,sizeof(rgp));
    GfxImage scene={};
    store_renderTargets[7].image=&scene;
    store_renderTargets[2].width=1920;
    store_renderTargets[2].height=1080;
    store_renderTargets[4].width=1280;
    store_renderTargets[4].height=720;
    memcpy(image+rvas[5],store_renderTargets,sizeof(store_renderTargets));

    dvar_t vars[3]={};
    const dvar_t **slots[]={&store_r_flameScaler,&store_r_poisonFX_pulse,&store_r_poisonFX_dvisionX};
    for(unsigned i=0;i<3;++i){
        dvar_t &v=vars[i];
        v.type=DVAR_TYPE_FLOAT;
        v.current.value=i==1?1.0f+fabsf(sample())*0.5f:sample();
        switch((seed+i)%9){
            case 1: v.current.value=1.0f;break;
            case 2: v.type=DVAR_TYPE_INT;v.current.integer=2;break;
            case 3: v.type=DVAR_TYPE_STRING;v.current.string="0.625";break;
            case 4: v.current.value=NAN;break;
        }
        *slots[i]=(seed+i)%9==0?nullptr:&v;
        memcpy(image+rvas[8+i],slots[i],sizeof(*slots[i]));
    }
    auto *original=reinterpret_cast<GfxCmdBufSourceState *>(image+rvas[6]);
    auto *originalState=reinterpret_cast<GfxCmdBufState *>(image+rvas[7]);
    memset(&gfxCmdBufSourceState,0,sizeof(gfxCmdBufSourceState));
    if(seed%3==0)
        memset(gfxCmdBufSourceState.constVersions,0xff,sizeof(gfxCmdBufSourceState.constVersions));
    if(seed%7==0)
        memset(gfxCmdBufSourceState.input.consts,0xff,sizeof(gfxCmdBufSourceState.input.consts));
    memcpy(original,&gfxCmdBufSourceState,sizeof(*original));

    for(int i=0;i<4;++i){
        // A second pass over the same values checks the version counters for unchanged constants.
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
            functions[i](&view);
            if(trace.phase!=2||memcmp(&trace,&expected,sizeof(trace))||memcmp(original,source,sizeof(*source)))
                return i+1;
        }
    }
    return 0;
}
