// gfx_d3d/rb_corona.cpp, Store builds
#define T6_SOURCE "gfx_d3d/rb_corona.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "t6_static.h"

extern int coronaTimeLastUpdated;
static_assert(offsetof(r_global_permanent_t,lightCoronaMaterial)==0x9d60,"Store corona material");

// 00A42310  gfx_d3d/rb_corona.cpp (140724AC0)
void RB_DrawCorona(Corona *corona,int frameTime,const Material *coronaMat)
{
    if(!corona->inUse) return;
    corona->timeSinceSpawned+=frameTime;
    const float target=corona->targetVisibility;
    float visibility=corona->currentVisibility;
    if(!frameTime) visibility=target;
    else if(visibility<target){
        visibility+=frameTime*0.01f;
        if(visibility>target) visibility=target;
    }else if(visibility>target){
        visibility+=frameTime*-0.01f;
        if(visibility<target) visibility=target;
    }
    corona->currentVisibility=visibility;
    if(target>0.0f) corona->wasEverVisible=true;
    RB_SetIdentity();
    RB_SampleSunFlareQueries(corona);
    const GfxLightCorona &light=*corona->info;
    const float intensity=light.intensity*corona->currentVisibility*255.0f;
    const float radius=light.radius;
    unsigned color=0xff000000u;
    // B0663: the three rounded channels wrap to bytes instead of saturating.
    for(int i=0;i<3;++i){
        const int channel=static_cast<int>(floorf(intensity*light.color[i]+0.5f));
        color|=(unsigned(channel)&255)<<(8*i);
    }
    RB_SetTessTechnique(coronaMat,2);
    RB_SetIdentity();
    RB_TessCoronaBillboard(corona,color,radius,0);
    RB_EndTessSurface();
    if(tess.indexCount) RB_EndTessSurface();
}

static GfxLightCorona *RB_FindBestCoronaToSpawn(const CoronaState &state,const GfxWorld &world)
{
    T6_STATIC unsigned id T6_AT("RB_FindBestCoronaToSpawn","id");
    if(++id>=world.coronaCount) id=0;
    GfxLightCorona *info=world.coronas?world.coronas+id:nullptr;
    for(const Corona &c:state.active) if(c.inUse&&c.info==info) return nullptr;
    for(const Corona &c:state.pending) if(c.inUse&&c.info==info) return nullptr;
    return info;
}

static void RB_SpawnCorona(Corona &dest,GfxLightCorona *info)
{
    dest.inUse=true;
    dest.info=info;
    dest.timeSinceSpawned=0;
    dest.currentVisibility=0.0f;
    dest.targetVisibility=0.0f;
    dest.hitNum=0;
    dest.wasEverVisible=false;
    for(bool &issued:dest.queryIssued) issued=false;
}

static void RB_PromoteCorona(CoronaState &state,Corona &pending)
{
    if(pending.wasEverVisible){
        for(Corona &active:state.active){
            if(active.inUse) continue;
            RB_SpawnCorona(active,pending.info);
            active.timeSinceSpawned=pending.timeSinceSpawned;
            active.currentVisibility=pending.currentVisibility;
            active.targetVisibility=pending.targetVisibility;
            active.hitNum=pending.hitNum;
            active.wasEverVisible=pending.wasEverVisible;
            pending.inUse=false;
            break;
        }
        // B0664: counters advance even if an inconsistent active list has no free slot.
        ++state.numActive;
    }else pending.inUse=false;
    --state.numPending;
}

// 00A424D0  gfx_d3d/rb_corona.cpp (140724C80)
void RB_DrawCoronas(int localClientNum)
{
    if(DX(nvStereoActivated)) return;
    CoronaState &state=coronaState[localClientNum];
    const int now=gfxCmdBufSourceState.sceneDef.time;
    const int frameTime=(!coronaTimeLastUpdated||now<coronaTimeLastUpdated)?10:now-coronaTimeLastUpdated;
    coronaTimeLastUpdated=now;
    if(tess.indexCount) RB_EndTessSurface();
    const GfxWorld &world=*rgp.world;
    if(state.numPending<16){
        for(Corona &slot:state.pending){
            if(slot.inUse) continue;
            GfxLightCorona *info=RB_FindBestCoronaToSpawn(state,world);
            if(info){
                ++state.numPending;
                RB_SpawnCorona(slot,info);
            }
        }
    }
    const Material *material=world.coronaMaterial?world.coronaMaterial:rgp.lightCoronaMaterial;
    for(Corona &active:state.active) RB_DrawCorona(&active,frameTime,material);
    for(Corona &pending:state.pending) RB_DrawCorona(&pending,frameTime,material);
    if(state.numActive==16){
        for(Corona &active:state.active){
            if(active.inUse&&active.targetVisibility<=0.0f){
                active.inUse=false;
                --state.numActive;
                break;
            }
        }
    }
    for(Corona &pending:state.pending){
        if(pending.inUse&&pending.timeSinceSpawned>200&&state.numActive<16)
            RB_PromoteCorona(state,pending);
    }
}
#endif
