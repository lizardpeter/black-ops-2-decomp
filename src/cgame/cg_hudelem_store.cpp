// cgame/cg_hudelem.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "cgame/cg_hudelem.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140718220  cgame/cg_hudelem.cpp:2743 (CoDMPServer_PC 0045A230)
void RB_DrawWaypoints(const GfxViewInfo *viewInfo,unsigned char renderTarget)
{
    if(viewInfo->isExtraCamera){
        return;
    }
    if(s_rbWaypointCount[viewInfo->localClientNum]<=0){
        return;
    }
    if(viewInfo->drawWaypointsPostBloom){
        RB_DrawWaypoints_Client(viewInfo->localClientNum,viewInfo);
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,viewInfo->input,0);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[renderTarget];
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[renderTarget].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[renderTarget].height;
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,renderTarget);
    R_BeginView(&gfxCmdBufSourceState,&viewInfo->sceneDef,&viewInfo->viewParms);
    gfxCmdBufSourceState.viewportIsDirty=true;
    gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
    gfxCmdBufSourceState.sceneViewport=viewInfo->sceneViewport;
    RB_DrawWaypoints_Client(viewInfo->localClientNum,viewInfo);
    R_ShutdownCmdBufState(&gfxCmdBufState);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}
#endif
