// gfx_d3d/r_fog.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_fog.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140738740  gfx_d3d/r_fog.cpp:31 (CoDMPServer_PC 00A5C260)
void R_SetFogFromServer(int localClientNum,float start,float r,float g,float b,float density,float heightDensity,float baseHeight,float fogColorScale,float sunFogColorR,float sunFogColorG,float sunFogColorB,float sunFogDirX,float sunFogDirY,float sunFogDirZ,float sunFogStartAng,float sunFogEndAng,float fogMaxOpacity)
{
    GfxFog *fog=&store_clientFogs[localClientNum].settings[1];
    fog->heightDensity=heightDensity;
    fog->baseHeight=baseHeight;
    fog->fogStart=start;
    fog->density=density;
    fog->color[0]=r;
    fog->color[1]=g;
    fog->color[2]=b;
    fog->color[3]=fogColorScale;
    fog->sunFogColor[0]=sunFogColorR;
    fog->sunFogColor[1]=sunFogColorG;
    fog->sunFogColor[2]=sunFogColorB;
    fog->sunFogColor[3]=fogMaxOpacity;
    fog->sunFogDir[0]=sunFogDirX;
    fog->sunFogDir[1]=sunFogDirY;
    fog->sunFogDir[2]=sunFogDirZ;
    fog->sunFogEndAng=sunFogEndAng;
    fog->sunFogStartAng=sunFogStartAng;
    fog->maxDensity=density*100.0f;
}

// 140738860  gfx_d3d/r_fog.cpp:90 (CoDMPServer_PC 00A5C460)
void R_SwitchFog(int localClientNum,int fogvar,int startTime,int transitionTime)
{
    GfxClientFog *clientFog=&store_clientFogs[localClientNum];
    clientFog->index=fogvar;
    if(clientFog->settings[2].density!=0.0f){
        clientFog->settings[3]=clientFog->settings[2];
    }else{
        transitionTime=0;
        clientFog->settings[3]=clientFog->settings[fogvar];
    }
    clientFog->settings[4]=clientFog->settings[fogvar];
    if(transitionTime!=0){
        clientFog->settings[4].startTime=startTime;
        clientFog->settings[4].finishTime=startTime+transitionTime;
    }else{
        clientFog->settings[4].startTime=0;
        clientFog->settings[4].finishTime=0;
    }
}
#endif
