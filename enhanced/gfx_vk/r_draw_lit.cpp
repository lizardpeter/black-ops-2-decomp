// enhanced/gfx_vk/r_draw_lit.cpp: gfx_d3d/r_draw_lit.cpp's worker commands for the Vulkan renderer, as
// r_workercmds.cpp's: the faithful functions (src/gfx_d3d/r_draw_lit_store.cpp) without their constant buffer and
// topology binds, finishing their command lists as the renderer's.
#define T6_SOURCE "gfx_d3d/r_draw_lit.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 140767D00, Vulkan.
void R_DrawLitCmd(DrawLitWorkerCmd *cmd){
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
    const unsigned char drawListType=cmd->drawListType;
    GfxViewInfo *viewInfo=cmd->viewInfo;
    // (the constant buffers and topology: the renderer binds its constants per draw, topology is pipeline state)
    GfxViewInfo localViewInfo;
    GfxDrawSurfListInfo localDrawLists[29];
    if(cmd->cmdBufPartitionCount>1){
        memcpy(&localViewInfo,viewInfo,sizeof(GfxViewInfo));
        localViewInfo.drawList=localDrawLists;
        memcpy(localDrawLists,viewInfo->drawList,sizeof(localDrawLists));
        Store_AdjustDrawSurfListToPartition(&localDrawLists[drawListType],cmd->cmdBufPartitionIndex,cmd->cmdBufPartitionCount);
        viewInfo=&localViewInfo;
    }
    switch(drawListType){
    case 2:
    case 5:
    case 9:
    case 12:
    case 13:
        R_DrawLit(viewInfo,cmdBuf,drawListType);
        break;
    case 6:
        R_DrawSonar(viewInfo,cmdBuf);
        break;
    case 14:
        R_DrawTrans(viewInfo,cmdBuf);
        break;
    case 15:
        R_DrawTransPostFX(viewInfo,cmdBuf);
        break;
    case 16:
        R_DrawLitQuasiOpaque(viewInfo,cmdBuf);
        break;
    case 17:
        R_DrawEmissiveOpaque(viewInfo,cmdBuf);
        break;
    case 18:
        R_DrawEmissiveFX(viewInfo,cmdBuf);
        break;
    case 20:
        R_DrawViewmodelFX(viewInfo,cmdBuf);
        break;
    case 21:
        R_DrawViewModelTrans(viewInfo,cmdBuf);
        break;
    default:
        break;
    }
    Vk_FinishDeferredCmdBuf(cmdBuf);
}

// 140767FA0, Vulkan.
void R_DrawLitBspCmd(DrawLitWorkerCmd *cmd){
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
    const unsigned char drawListType=cmd->drawListType;
    GfxViewInfo *viewInfo=cmd->viewInfo;
    // (the constant buffers and topology: the renderer binds its constants per draw, topology is pipeline state)
    GfxViewInfo localViewInfo;
    GfxDrawSurfListInfo localDrawLists[29];
    if(cmd->cmdBufPartitionCount>1){
        memcpy(&localViewInfo,viewInfo,sizeof(GfxViewInfo));
        localViewInfo.drawList=localDrawLists;
        memcpy(localDrawLists,viewInfo->drawList,sizeof(localDrawLists));
        Store_AdjustDrawSurfListToPartition(&localDrawLists[drawListType],cmd->cmdBufPartitionIndex,cmd->cmdBufPartitionCount);
        viewInfo=&localViewInfo;
    }
    if(drawListType==0||drawListType==3||drawListType==7||drawListType==10){
        R_DrawLitBsp(viewInfo,cmdBuf,drawListType);
    }
    Vk_FinishDeferredCmdBuf(cmdBuf);
}
#endif
