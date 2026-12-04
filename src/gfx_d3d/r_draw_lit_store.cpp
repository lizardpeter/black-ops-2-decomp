// gfx_d3d/r_draw_lit.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_draw_lit.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140767270  gfx_d3d/r_draw_lit.cpp:52 (CoDMPServer_PC 00A92600)
// Store MP 140767270, ZM 140764DB0, SP 14060D090 (server R_DrawSonarCallback 00A92600).
void R_DrawSonarCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,0x39);
    localCtx=*context;
    R_DrawSurfs(&localCtx,&viewInfo->drawList[6]);
}

// 140768150..140768740  gfx_d3d/r_draw_lit.cpp:130 (CoDMPServer_PC 00A92B60..00A93250, the three templates' instantiations)
// Store MP 140768150..140768350 (server R_DrawLitCallback<ListType,Resolve,WorkerCount> 00A92B60..00A92DB0).
template <int ListType,int Resolve,int WorkerCount>
void R_DrawLitCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    if(Resolve){
        Store_ResolveSceneTargetIfNeeded(drawList[ListType].needResolve);
    }
    localCtx=*context;
    R_DrawSurfs(&localCtx,&drawList[ListType]);
}
template void R_DrawLitCallback<2,0,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitCallback<5,1,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitCallback<9,0,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitCallback<12,1,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitCallback<13,1,7>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);

// Store MP 1407683F0..140768540 (server R_DrawLitBspCallback<ListType,Resolve,WorkerCount> 00A92E60..00A93000).
template <int ListType,int Resolve,int WorkerCount>
void R_DrawLitBspCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    if(Resolve){
        Store_ResolveSceneTargetIfNeeded(drawList[ListType].needResolve);
    }
    localCtx=*context;
    R_DrawSurfsBsp(&localCtx,&drawList[ListType]);
}
template void R_DrawLitBspCallback<0,0,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitBspCallback<3,1,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitBspCallback<7,0,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitBspCallback<10,1,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);

// Store MP 1407685E0..140768740 (server R_DrawLitStaticModelCallback<ListType,Resolve,WorkerCount> 00A930B0..00A93250).
template <int ListType,int Resolve,int WorkerCount>
void R_DrawLitStaticModelCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    if(Resolve){
        Store_ResolveSceneTargetIfNeeded(drawList[ListType].needResolve);
    }
    localCtx=*context;
    R_DrawSurfsStaticModel(&localCtx,&drawList[ListType]);
}
template void R_DrawLitStaticModelCallback<1,0,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitStaticModelCallback<4,1,4>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitStaticModelCallback<8,0,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);
template void R_DrawLitStaticModelCallback<11,1,8>(const void *,const StoreCmdBufContext *,const GfxViewInfo *);

// 1407672C0  gfx_d3d/r_draw_lit.cpp:160 (CoDMPServer_PC 00A93300)
// Store MP 1407672C0, ZM 140764E00, SP 14060D0E0 (server R_DrawLit 00A93300).
void R_DrawLit(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    const GfxViewParms *viewParms=&viewInfo->viewParms;
    StoreDrawCallCallback callback=nullptr;
    switch(drawSurfType){
    case 2:
        callback=R_DrawLitCallback<2,0,4>;
        break;
    case 5:
        callback=R_DrawLitCallback<5,1,4>;
        break;
    case 9:
        callback=R_DrawLitCallback<9,0,8>;
        break;
    case 12:
        callback=R_DrawLitCallback<12,1,8>;
        break;
    case 13:
        callback=R_DrawLitCallback<13,1,7>;
        viewParms=&viewInfo->weaponViewParms;
        break;
    default:
        return;
    }
    R_DrawCall(callback,viewInfo,&source,viewInfo,viewParms,cmdBuf);
}

// 1407673F0  gfx_d3d/r_draw_lit.cpp:248 (CoDMPServer_PC 00A93450)
// Store MP 1407673F0, ZM 140764F30, SP 14060D210 (server R_DrawLitBsp 00A93450).
void R_DrawLitBsp(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    StoreDrawCallCallback callback=nullptr;
    switch(drawSurfType){
    case 0:
        callback=R_DrawLitBspCallback<0,0,4>;
        break;
    case 3:
        callback=R_DrawLitBspCallback<3,1,4>;
        break;
    case 7:
        callback=R_DrawLitBspCallback<7,0,8>;
        break;
    case 10:
        callback=R_DrawLitBspCallback<10,1,8>;
        break;
    default:
        return;
    }
    R_DrawCall(callback,viewInfo,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// 140767500  gfx_d3d/r_draw_lit.cpp:323 (CoDMPServer_PC 00A93580)
// Store MP 140767500, ZM 140765040, SP 14060D320 (server R_DrawLitStaticModel 00A93580).
void R_DrawLitStaticModel(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    StoreDrawCallCallback callback=nullptr;
    switch(drawSurfType){
    case 1:
        callback=R_DrawLitStaticModelCallback<1,0,4>;
        break;
    case 4:
        callback=R_DrawLitStaticModelCallback<4,1,4>;
        break;
    case 8:
        callback=R_DrawLitStaticModelCallback<8,0,8>;
        break;
    case 11:
        callback=R_DrawLitStaticModelCallback<11,1,8>;
        break;
    default:
        return;
    }
    R_DrawCall(callback,viewInfo,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// 140767610  gfx_d3d/r_draw_lit.cpp:368 (CoDMPServer_PC 00A92660)
// Store MP 140767610, ZM 140765150, SP 14060D430 (server R_DrawSonar 00A92660).
void R_DrawSonar(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    source.renderTargetWidth=store_renderTargets[0x39].width;
    source.renderTargetHeight=store_renderTargets[0x39].height;
    source.viewportBehavior=GFX_USE_VIEWPORT_FULL;
    source.sceneViewport=viewInfo->sceneViewport;
    source.viewMode=VIEW_MODE_NONE;
    source.viewportIsDirty=true;
    R_DrawCall(R_DrawSonarCallback,nullptr,&source,viewInfo,&viewInfo->sonarViewParms,cmdBuf);
}

// 1407676D0  gfx_d3d/r_draw_lit.cpp:392 (CoDMPServer_PC 00A92730)
// Store MP 1407676D0, ZM 140765210, SP 14060D4F0 (server R_DrawLitQuasiOpaqueCallback 00A92730).
void R_DrawLitQuasiOpaqueCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    Store_ResolveSceneTargetIfNeeded(drawList[16].needResolve);
    localCtx=*context;
    R_DrawSurfs(&localCtx,&drawList[16]);
}

// 140767770  gfx_d3d/r_draw_lit.cpp:414 (CoDMPServer_PC 00A92800)
// Store MP 140767770, ZM 1407652B0, SP 14060D590 (server R_DrawLitQuasiOpaque 00A92800).
void R_DrawLitQuasiOpaque(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    R_DrawCall(R_DrawLitQuasiOpaqueCallback,nullptr,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// 140767840  gfx_d3d/r_draw_lit.cpp:431 (CoDMPServer_PC 00A928D0)
// Store MP 140767840, ZM 140765380, SP 14060D660 (server R_DrawTransCallback 00A928D0).
void R_DrawTransCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    const int listIndex=(*static_cast<const int *>(userData)!=0)?15:14;
    GfxDrawSurfListInfo *list=&viewInfo->drawList[listIndex];
    Store_ResolveSceneTargetIfNeeded(list->needResolve);
    localCtx=*context;
    R_DrawSurfs(&localCtx,list);
}

// 140767900  gfx_d3d/r_draw_lit.cpp:470 (CoDMPServer_PC 00A929A0)
// Store MP 140767900, ZM 140765440, SP 14060D720 (server R_DrawTransInternal 00A929A0).
void R_DrawTransInternal(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int afterPostFX){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    R_DrawCall(R_DrawTransCallback,&afterPostFX,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// 1407679E0  gfx_d3d/r_draw_lit.cpp:484 (CoDMPServer_PC 00A92A60)
// Store MP 1407679E0, ZM 140765520, SP 14060D800 (server R_DrawTrans 00A92A60).
void R_DrawTrans(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    R_DrawTransInternal(viewInfo,cmdBuf,0);
}

// 1407679F0  gfx_d3d/r_draw_lit.cpp:489 (CoDMPServer_PC 00A92A80)
// Store MP 1407679F0, ZM 140765530, SP 14060D810 (server R_DrawTransPostFX 00A92A80).
void R_DrawTransPostFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    R_DrawTransInternal(viewInfo,cmdBuf,1);
}

// 140767A00  gfx_d3d/r_draw_lit.cpp:566 (CoDMPServer_PC 00A936C0)
// Store MP 140767A00, ZM 140765540, SP 14060D820 (server R_DrawViewModelTransCallback 00A936C0).
void R_DrawViewModelTransCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    Store_SetSonarCodeImagesIfNeeded(context,viewInfo);
    GfxDrawSurfListInfo *drawList=viewInfo->drawList;
    Store_ResolveSceneTargetIfNeeded(drawList[21].needResolve);
    localCtx=*context;
    R_DrawSurfs(&localCtx,&drawList[21]);
}

// 140767AD0  gfx_d3d/r_draw_lit.cpp:590 (CoDMPServer_PC 00A93770)
// Store MP 140767AD0, ZM 140765610, SP 14060D8F0 (server R_DrawViewModelTrans 00A93770).
void R_DrawViewModelTrans(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    R_DrawCall(R_DrawViewModelTransCallback,nullptr,&source,viewInfo,&viewInfo->weaponViewParms,cmdBuf);
}

// 140767BB0  gfx_d3d/r_draw_lit.cpp:614 (CoDMPServer_PC 00A93820)
// Store MP 140767BB0, ZM 1407656F0, SP 14060D9D0 (server R_PostBlurCallback 00A93820).
void R_PostBlurCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,*static_cast<const unsigned char *>(userData));
    Store_SetSonarCodeImagesIfNeeded(context,viewInfo);
    localCtx=*context;
    R_DrawSurfs(&localCtx,&viewInfo->drawList[22]);
}

// 140717B70  gfx_d3d/r_draw_lit.cpp (not in the server under this name; file inferred: beside the server's R_DrawPostBlur (r_draw_lit.cpp:656))
void R_DrawPostBlur_Target(const GfxViewInfo *viewInfo,unsigned char renderTarget)
{
    if(viewInfo->drawList[22].drawSurfCount==0){
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    GfxCmdBuf cmdBuf{};
    cmdBuf.device=DX(context);
    R_DrawPostBlur(viewInfo,&cmdBuf,renderTarget);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,renderTarget);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 140767D00  gfx_d3d/r_draw_lit.cpp:852 (CoDMPServer_PC 00A93940)
// Store MP 140767D00, ZM 140765840, SP 14060DB20 (server R_DrawLitCmd 00A93940).
void R_DrawLitCmd(DrawLitWorkerCmd *cmd){
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
    const unsigned char drawListType=cmd->drawListType;
    GfxViewInfo *viewInfo=cmd->viewInfo;
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *),0,4,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *),0,4,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(ID3D11DeviceContext *,unsigned),4);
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
    Store_FinishDeferredCmdBuf(cmdBuf);
}

// 140767FA0  gfx_d3d/r_draw_lit.cpp:995 (CoDMPServer_PC 00A93C20)
// Store MP 140767FA0, ZM 140765AE0, SP 14060DDC0 (server R_DrawLitBspCmd 00A93C20).
void R_DrawLitBspCmd(DrawLitWorkerCmd *cmd){
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
    const unsigned char drawListType=cmd->drawListType;
    GfxViewInfo *viewInfo=cmd->viewInfo;
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *),0,4,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *),0,4,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(ID3D11DeviceContext *,unsigned),4);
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
    Store_FinishDeferredCmdBuf(cmdBuf);
}
#endif
