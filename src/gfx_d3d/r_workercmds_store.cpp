// gfx_d3d/r_workercmds.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_workercmds.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14073EA00  gfx_d3d/r_workercmds.cpp:429 (CoDMPServer_PC 00A685B0)
int r_draw_lit_static_modelCallback(jqBatch *batch,DrawLitWorkerCmd *inData)
{
    (void)batch;
    DrawLitWorkerCmd *cmd=inData;
    unsigned char drawListType=cmd->drawListType;
    va("%s %u/%u",s_drawListNames[drawListType],static_cast<unsigned int>(cmd->cmdBufPartitionIndex)+1u,static_cast<unsigned int>(cmd->cmdBufPartitionCount));
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
    GfxViewInfo *viewInfo=cmd->viewInfo;
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(ID3D11DeviceContext *,unsigned int),4u);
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
    Store_FinishDeferredCmdBuf(cmdBuf);
    return 0;
}

// 14073EBE0  gfx_d3d/r_workercmds.cpp:445 (CoDMPServer_PC 00A685F0)
int r_draw_depthCallback(jqBatch *batch)
{
    const jqWorkerCmd *workerCmd=nullptr;
    memcpy(&workerCmd,&batch->ParamData[0],sizeof(workerCmd));
    DrawDepthWorkerCmd *cmd=(workerCmd->dataSize>0xd0u)?static_cast<DrawDepthWorkerCmd *>(batch->Input):reinterpret_cast<DrawDepthWorkerCmd *>(&batch->ParamData[3]);
    unsigned int cmdBufType=cmd->cmdBufType;
    const GfxViewInfo *viewInfo=cmd->viewInfo;
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmdBufType];
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(void *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(void *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(void *,unsigned int),4u);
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
    ID3D11DeviceContext *ctx=DX(cmdBuf)[cmdBuf->viewIndex].context[cmdBuf->deviceIndex];
    void **listSlot=&DX(cmdBuf)[cmdBuf->viewIndex].list[cmdBuf->deviceIndex];
    T6_COM_CALL(ctx,114,int(WINAPI *)(void *,int,void **),0,listSlot);
    const jqWorkerCmd *workerCmdAfter=nullptr;
    memcpy(&workerCmdAfter,&batch->ParamData[0],sizeof(workerCmdAfter));
    if(workerCmdAfter->dataSize>0xd0u){
        jqFreeBatchData(batch->Input);
    }
    return 0;
}
#endif
