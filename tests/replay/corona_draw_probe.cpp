// Replay spawning, visibility changes, query sampling and promotion while logging the
// renderer calls instead of requiring a live D3D11 device.
#include "gfx_d3d/r_store_local.h"

void RB_DrawCorona(Corona *,int,const Material *);
void RB_DrawCoronas(int);
DxGlobals dx;
CoronaState coronaState[4];
int coronaTimeLastUpdated;
unsigned id;
GfxCmdBufSourceState gfxCmdBufSourceState;
materialCommands_t tess;
extern "C" {
r_global_permanent_t rgp;
}

#define MS __attribute__((ms_abi))
namespace {
struct Event {
    unsigned kind,color;
    float radius;
    int flags;
    const void *object;
};
struct Calls {
    unsigned count;
    Event events[256];
};
Calls *logTarget;
materialCommands_t *commands;
void Record(unsigned kind,unsigned color=0,float radius=0.0f,int flags=0,const void *object=nullptr)
{
    if(logTarget->count<256)
        logTarget->events[logTarget->count++]={kind,color,radius,flags,object};
}
}
void RB_SetIdentity(){Record(1);}
void RB_SampleSunFlareQueries(Corona *corona)
{
    Record(2,corona->hitNum,corona->currentVisibility,corona->timeSinceSpawned,corona->info);
    if(corona->hitNum%3==1) corona->targetVisibility=0.0f;
    else if(corona->hitNum%3==2) corona->targetVisibility=1.0f;
}
void RB_SetTessTechnique(const Material *material,unsigned char type){Record(3,0,0.0f,type,material);}
void RB_TessCoronaBillboard(Corona *corona,unsigned color,float radius,int query)
{
    Record(4,color,radius,query,corona->info);
    commands->indexCount+=6;
}
void RB_EndTessSurface()
{
    Record(5,commands->indexCount);
    commands->indexCount=0;
}
extern "C" MS void IdentityHook(){RB_SetIdentity();}
extern "C" MS void QueriesHook(Corona *c){RB_SampleSunFlareQueries(c);}
extern "C" MS void TechniqueHook(const Material *m,unsigned char type){RB_SetTessTechnique(m,type);}
extern "C" MS void BillboardHook(Corona *c,unsigned color,float radius,int query){RB_TessCoronaBillboard(c,color,radius,query);}
extern "C" MS void EndHook(){RB_EndTessSurface();}

extern "C" int CompareCoronas(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Single=void (MS *)(Corona *,int,const Material *);
    using Frame=void (MS *)(int);
    auto &original=*reinterpret_cast<materialCommands_t *>(image+rvas[2]);
    auto &source=*reinterpret_cast<GfxCmdBufSourceState *>(image+rvas[3]);
    auto &permanent=*reinterpret_cast<r_global_permanent_t *>(image+rvas[4]);
    auto &last=*reinterpret_cast<int *>(image+rvas[5]);
    auto &cursor=*reinterpret_cast<unsigned *>(image+rvas[6]);
    const int client=seed%4;
    auto &states=reinterpret_cast<CoronaState *>(image+rvas[7])[client];
    auto &ours=coronaState[client];
    auto &device=*reinterpret_cast<DxGlobals *>(image+rvas[8]);
    unsigned random=seed;
    auto sample=[&](){
        random=1664525u*random+1013904223u;
        return static_cast<int>(random)/1073741824.0f;
    };
    static GfxWorld world;
    GfxLightCorona lights[40]={};
    Material materials[2]={};
    for(auto &light:lights){
        light.radius=sample()*50.0f;
        light.intensity=sample();
        for(float &v:light.color) v=sample();
    }
    world.coronaCount=seed%41;
    world.coronas=world.coronaCount?lights:nullptr;
    world.coronaMaterial=seed&4?materials:nullptr;
    permanent.world=rgp.world=&world;
    permanent.lightCoronaMaterial=rgp.lightCoronaMaterial=materials+1;
    device.nvStereoActivated.value=DX(nvStereoActivated)=seed%29==0;
    last=coronaTimeLastUpdated=seed%7?100:0;
    source.sceneDef.time=gfxCmdBufSourceState.sceneDef.time=seed%400;
    cursor=id=seed%40;
    memset(&states,0,sizeof(states));
    states.numActive=seed%17;
    states.numPending=(seed/3)%17;
    for(int i=0;i<32;++i){
        Corona &c=i<16?states.active[i]:states.pending[i-16];
        c.inUse=i<16?unsigned(i)<states.numActive:unsigned(i-16)<states.numPending;
        c.info=lights+i;
        c.timeSinceSpawned=(seed+i*23)%350;
        c.hitNum=i%6;
        c.currentVisibility=sample();
        c.targetVisibility=i%4?sample():0.0f;
        c.wasEverVisible=i%5==1;
        c.queryIssued[i%5]=true;
        c.query[i%5]=reinterpret_cast<ID3D11Query *>(lights+i);
    }
    memcpy(&ours,&states,sizeof(ours));
    for(int which=0;which<2;++which){
        Calls calls[2]={};
        original.indexCount=tess.indexCount=seed&1?6:0;
        const int delta=int(seed%112)-8;
        commands=&original;
        logTarget=calls;
        if(which) reinterpret_cast<Frame>(image+rvas[1])(client);
        else reinterpret_cast<Single>(image+rvas[0])(states.pending+5,delta,materials);
        commands=&tess;
        logTarget=calls+1;
        if(which) RB_DrawCoronas(client);
        else RB_DrawCorona(ours.pending+5,delta,materials);
        if(memcmp(calls,calls+1,sizeof(Calls))||memcmp(&states,&ours,sizeof(states))||
           last!=coronaTimeLastUpdated||cursor!=id||original.indexCount!=tess.indexCount) return which+1;
    }
    return 0;
}
