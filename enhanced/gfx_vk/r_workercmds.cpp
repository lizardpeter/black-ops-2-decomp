// enhanced/gfx_vk/r_workercmds.cpp: gfx_d3d/r_workercmds.cpp's worker commands for the Vulkan renderer: the faithful
// functions (src/gfx_d3d/r_workercmds_store.cpp) without their constant buffer and topology binds (the renderer binds
// constants per draw and topology is pipeline state), finishing their command lists as the renderer's (vk_pass.h).
#define T6_SOURCE "gfx_d3d/r_workercmds.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 14073EA00, Vulkan.
int r_draw_lit_static_modelCallback(jqBatch *batch,DrawLitWorkerCmd *inData)
{
    (void)batch;
    DrawLitWorkerCmd *cmd=inData;
    unsigned char drawListType=cmd->drawListType;
    va("%s %u/%u",s_drawListNames[drawListType],static_cast<unsigned int>(cmd->cmdBufPartitionIndex)+1u,static_cast<unsigned int>(cmd->cmdBufPartitionCount));
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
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
    if(drawListType==1||drawListType==4||drawListType==8||drawListType==11){
        R_DrawLitStaticModel(viewInfo,cmdBuf,drawListType);
    }
    Vk_FinishDeferredCmdBuf(cmdBuf);
    return 0;
}

// 14073EBE0, Vulkan.
int r_draw_depthCallback(jqBatch *batch)
{
    const jqWorkerCmd *workerCmd=nullptr;
    memcpy(&workerCmd,&batch->ParamData[0],sizeof(workerCmd));
    DrawDepthWorkerCmd *cmd=(workerCmd->dataSize>0xd0u)?static_cast<DrawDepthWorkerCmd *>(batch->Input):reinterpret_cast<DrawDepthWorkerCmd *>(&batch->ParamData[3]);
    unsigned int cmdBufType=cmd->cmdBufType;
    const GfxViewInfo *viewInfo=cmd->viewInfo;
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmdBufType];
    // (the constant buffers and topology: the renderer binds its constants per draw, topology is pipeline state)
    switch(cmdBufType){
    case 26u:
    case 27u:
        R_DrawSunShadowMap(viewInfo,cmdBufType-26u,cmdBuf);
        break;
    case 28u:
    case 29u:
    case 30u:
    case 31u:
        R_DrawSpotShadowMap(viewInfo,cmdBufType-28u,cmdBuf);
        break;
    case 32u:
        R_DepthPrepass(viewInfo,cmdBuf);
        break;
    default:
        break;
    }
    Vk_FinishDeferredCmdBuf(cmdBuf);
    const jqWorkerCmd *workerCmdAfter=nullptr;
    memcpy(&workerCmdAfter,&batch->ParamData[0],sizeof(workerCmdAfter));
    if(workerCmdAfter->dataSize>0xd0u){
        jqFreeBatchData(batch->Input);
    }
    return 0;
}
#endif
