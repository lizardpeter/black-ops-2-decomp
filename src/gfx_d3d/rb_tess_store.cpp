// gfx_d3d/rb_tess.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/rb_tess.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140770540  gfx_d3d/rb_tess.cpp:422 (CoDMPServer_PC 00A9F400)
// Original Store MP 140770540, ZM 14076E080, SP 140611D00.
unsigned int R_TessCodeMeshList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    unsigned long long drawSurf=drawSurfList[0];
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    const GfxBackEndData *data=source->input.data;
    const GfxMeshData *mesh=GfxBackEndData_codeMeshPtr(data);
    ID3D11Buffer *ib=mesh->ib;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,mesh->vb.buffer,0u,mesh->vertSize);
    GfxDrawPrimArgs args{0x6000,0,0};
    const unsigned long long targetKey=drawSurf&0xffffffffc1ff0000ULL;
    if((drawSurf&0x10000ULL)!=0){
        Store_SetDepthHackFlags(source,0x40000000u);
        R_ChangeDepthRange(state,GFX_DEPTH_RANGE_VIEWMODEL);
    } else {
        Store_SetDepthHackFlags(source,0u);
        R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    }
    const FxCodeMeshData *codeMeshes=GfxBackEndData_codeMeshes(data);
    const float (*codeMeshArgs)[4]=GfxBackEndData_codeMeshArgs(data);
    unsigned int prevArgCount=0;
    const unsigned short *indices=nullptr;
    unsigned int surfIdx=0;
    for(;;){
        const FxCodeMeshData &codeMesh=codeMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
        if(prevArgCount!=0 || codeMesh.argCount!=0 || indices+args.triCount*3!=codeMesh.indices){
            if(args.triCount!=0){
                args.baseIndex=static_cast<int>(indices-mesh->indices);
                R_DrawIndexedPrimitive(state,&state->prim,&args);
                args.triCount=0;
            }
            indices=codeMesh.indices;
            for(unsigned int i=0;i<codeMesh.argCount;++i){
                const unsigned int constIdx=67u+i;
                memcpy(source->input.consts[constIdx],codeMeshArgs[codeMesh.argOffset+i],16);
                ++source->constVersions[constIdx];
            }
            localCtx=listArgs->context;
            R_SetupPassPerObjectArgs(&localCtx);
            Store_SetPassPrimVertexShaderArgs(&localCtx);
        }
        args.triCount+=static_cast<int>(codeMesh.triCount);
        prevArgCount=codeMesh.argCount;
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&0xffffffffc1ff0000ULL)!=targetKey) break;
    }
    if(args.triCount!=0){
        args.baseIndex=static_cast<int>(indices-mesh->indices);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    return surfIdx;
}

// 140770980  gfx_d3d/rb_tess.cpp:552 (CoDMPServer_PC 00A9F6C0)
// Original Store MP 140770980, ZM 14076E4C0, SP 140612140.
unsigned int R_TessRopeMeshList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    unsigned long long drawSurf=drawSurfList[0];
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const GfxBackEndData *data=source->input.data;
    const GfxMeshData *mesh=GfxBackEndData_codeMeshPtr(data);
    ID3D11Buffer *ib=mesh->ib;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,mesh->vb.buffer,0u,mesh->vertSize);
    GfxDrawPrimArgs args{0x6000,0,0};
    const unsigned long long targetKey=drawSurf&0xffffffffc0000000ULL;
    const FxCodeMeshData *codeMeshes=GfxBackEndData_codeMeshes(data);
    const float (*codeMeshArgs)[4]=GfxBackEndData_codeMeshArgs(data);
    unsigned int prevArgCount=0;
    const unsigned short *indices=nullptr;
    unsigned int surfIdx=0;
    for(;;){
        const FxCodeMeshData &codeMesh=codeMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
        if(prevArgCount!=0 || codeMesh.argCount!=0 || indices+args.triCount*3!=codeMesh.indices){
            if(args.triCount!=0){
                args.baseIndex=static_cast<int>(indices-mesh->indices);
                R_DrawIndexedPrimitive(state,&state->prim,&args);
                args.triCount=0;
            }
            indices=codeMesh.indices;
            if(baseTechType==4){
                unsigned short lightHandle=0;
                memcpy(&lightHandle,&codeMeshArgs[codeMesh.argOffset][0],sizeof(lightHandle));
                R_SetModelLightingForSource(lightHandle,source);
                localCtx=listArgs->context;
                R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            }
            localCtx=listArgs->context;
            R_SetupPassPerObjectArgs(&localCtx);
            Store_SetPassPrimVertexShaderArgs(&localCtx);
        }
        args.triCount+=static_cast<int>(codeMesh.triCount);
        prevArgCount=codeMesh.argCount;
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&0xffffffffc0000000ULL)!=targetKey) break;
    }
    if(args.triCount!=0){
        args.baseIndex=static_cast<int>(indices-mesh->indices);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    return surfIdx;
}

// 140770CB0  gfx_d3d/rb_tess.cpp:694 (CoDMPServer_PC 00A9F9F0)
// Original Store MP 140770CB0, ZM 14076E7F0, SP 140612470.
unsigned int R_TessGlassMeshList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    unsigned long long drawSurf=drawSurfList[0];
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const GfxBackEndData *data=source->input.data;
    const GfxMeshData *mesh=GfxBackEndData_codeMeshPtr(data);
    ID3D11Buffer *ib=mesh->ib;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,mesh->vb.buffer,0u,mesh->vertSize);
    GfxDrawPrimArgs args{0x6000,0,0};
    const unsigned long long targetKey=drawSurf&0xffffffffc0000000ULL;
    const FxCodeMeshData *codeMeshes=GfxBackEndData_codeMeshes(data);
    const unsigned short *indices=nullptr;
    unsigned short curHandle=0;
    unsigned char curProbe=0xff;
    unsigned int surfIdx=0;
    for(;;){
        const FxCodeMeshData &codeMesh=codeMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
        const unsigned short handle=codeMesh.lightingInfo.lightingHandle;
        if(handle!=0){
            if(indices+args.triCount*3!=codeMesh.indices || curHandle!=handle || curProbe!=codeMesh.lightingInfo.reflectionProbeIndex){
                if(args.triCount!=0){
                    args.baseIndex=static_cast<int>(indices-mesh->indices);
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                    args.triCount=0;
                }
                indices=codeMesh.indices;
                curProbe=codeMesh.lightingInfo.reflectionProbeIndex;
                curHandle=handle;
                R_SetModelLightingForSource(curHandle,source);
                localCtx=listArgs->context;
                R_SetReflectionProbe(&localCtx,curProbe);
                R_SetupPassPerObjectArgs(&localCtx);
                Store_SetPassPrimVertexShaderArgs(&localCtx);
            }
            args.triCount+=static_cast<int>(codeMesh.triCount);
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&0xffffffffc0000000ULL)!=targetKey) break;
    }
    if(args.triCount!=0){
        args.baseIndex=static_cast<int>(indices-mesh->indices);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    return surfIdx;
}

// 140771000  gfx_d3d/rb_tess.cpp:869 (CoDMPServer_PC 00A9FC80)
// Original Store MP 140771000, ZM 14076EB40, SP 1406127C0.
unsigned int R_TessMarkMeshList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    unsigned long long drawSurf=drawSurfList[0];
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_SetDepthHackFlags(source,0u);
    const GfxBackEndData *data=source->input.data;
    const FxMarkMeshData *markMeshes=GfxBackEndData_markMeshes(data);
    const unsigned char firstType=markMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)].modelTypeAndSurf&0xc0u;
    int declType=(firstType==0x40u || firstType==0xc0u)?1:3;
    state->prim.vertDeclType=declType;
    R_UpdateVertexDecl(state);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const GfxMeshData *markMesh=GfxBackEndData_markMesh(data);
    ID3D11Buffer *ib=markMesh->ib;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,markMesh->vb.buffer,0u,markMesh->vertSize);
    GfxDrawPrimArgs args{0x6000,0,0};
    unsigned long long subMask=0xffffffffffff0000ULL;
    if(baseTechType!=4){
        subMask=0xffffffffc0000000ULL;
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
    }
    const GfxStaticModelDrawInst *smodelDrawInsts=GfxWorld_smodelDrawInsts(store_world);
    const unsigned long long drawSurfKey=drawSurf&0xffffffffc0000000ULL;
    const unsigned short *indices=nullptr;
    unsigned int surfIdx=0;
    for(;;){
        if(baseTechType==4){
            if(args.triCount!=0){
                localCtx=listArgs->context;
                Store_SetPassPrimVertexShaderArgs(&localCtx);
                args.baseIndex=static_cast<int>(indices-markMesh->indices);
                R_DrawIndexedPrimitive(state,&state->prim,&args);
                indices=nullptr;
                args.triCount=0;
            }
            const FxMarkMeshData &mm=markMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
            const unsigned char markType=mm.modelTypeAndSurf&0xc0u;
            if(markType==0x40u){
                const GfxStaticModelDrawInst &inst=smodelDrawInsts[mm.modelIndex];
                if(inst.lightingHandle==0){
                    const unsigned long long skipKey=drawSurf&subMask;
                    do{
                        ++surfIdx;
                        if(surfIdx==drawSurfCount) break;
                        drawSurf=drawSurfList[surfIdx];
                    }while((drawSurf&subMask)==skipKey);
                    if(surfIdx<drawSurfCount && (drawSurf&0xffffffffc0000000ULL)==drawSurfKey)
                        continue;
                } else {
                    R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,
                        source->input.consts[69],source->input.consts[70],source->input.consts[71],source->input.consts[72]);
                    ++source->constVersions[69];
                    ++source->constVersions[70];
                    ++source->constVersions[71];
                    ++source->constVersions[72];
                }
            } else if(markType==0xc0u){
                R_SetModelLightingForSource(mm.modelIndex,source);
            } else {
                const unsigned int lmapIndex=static_cast<unsigned int>((drawSurf>>16)&0x1ffULL);
                if(lmapIndex!=0x1fu && (state->pass->customSamplerFlags&2)!=0){
                    GfxImage *lmapImg=reinterpret_cast<GfxImage *>(g_worldDraw->lightmapSecondaryTextures[lmapIndex*2u+1u].basemap);
                    if(state->samplerTexture[13]!=lmapImg){
                        state->samplerTexture[13]=lmapImg;
                        T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,GfxImage *const *),
                                    13u,1u,&state->samplerTexture[13]);
                    }
                    if(state->refSamplerState[13]!=0x62){
                        state->refSamplerState[13]=0x62;
                        if(state->samplerState[13]!=0x62){
                            R_HW_ForceSamplerState(state->prim.device,13u,0x62u);
                            state->samplerState[13]=0x62;
                        }
                    }
                }
            }
            localCtx=listArgs->context;
            R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            R_SetupPassPerObjectArgs(&localCtx);
        }
        const unsigned long long subKey=drawSurf&subMask;
        do{
            const FxMarkMeshData &mm=markMeshes[static_cast<unsigned int>(drawSurf&0xffffULL)];
            const unsigned char markType=mm.modelTypeAndSurf&0xc0u;
            const int newDeclType=(markType==0x40u || markType==0xc0u)?1:3;
            if(indices+args.triCount*3!=mm.indices || declType!=newDeclType){
                if(args.triCount!=0){
                    localCtx=listArgs->context;
                    Store_SetPassPrimVertexShaderArgs(&localCtx);
                    args.baseIndex=static_cast<int>(indices-markMesh->indices);
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                    args.triCount=0;
                }
                if(declType!=newDeclType){
                    declType=newDeclType;
                    state->prim.vertDeclType=newDeclType;
                    R_UpdateVertexDecl(state);
                }
                indices=mm.indices;
            }
            args.triCount+=static_cast<int>(mm.triCount);
            ++surfIdx;
            if(surfIdx==drawSurfCount) break;
            drawSurf=drawSurfList[surfIdx];
        }while((drawSurf&subMask)==subKey);
        if(surfIdx==drawSurfCount || (drawSurf&0xffffffffc0000000ULL)!=drawSurfKey)
            break;
    }
    if(args.triCount!=0){
        localCtx=listArgs->context;
        Store_SetPassPrimVertexShaderArgs(&localCtx);
        args.baseIndex=static_cast<int>(indices-markMesh->indices);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    return surfIdx;
}

// 140771940  gfx_d3d/rb_tess.cpp:1247 (CoDMPServer_PC 00AA08E0)
// Original Store MP 140771940, ZM 14076F480, SP 140613100.
unsigned int R_TessParticleCloudList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned long long drawSurf=info->drawSurfs[listArgs->firstDrawSurfIndex];
    const GfxBackEndData *data=source->input.data;
    const GfxParticleCloud &cloud=GfxBackEndData_clouds(data)[static_cast<unsigned int>(drawSurf&0xffffULL)];
    const bool shaderUsesVelDirWorld=((state->technique->flags>>8)&1u)!=0;
    R_SetParticleCloudConstants(source,&cloud,shaderUsesVelDirWorld);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    Store_SetDepthHackFlags(source,0u);
    state->prim.vertDeclType=17;
    R_UpdateVertexDecl(state);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const unsigned int count=cloud.count;
    const unsigned int offset=cloud.offset+(cloud.gaussian!=0?0x400u:0u);
    ID3D11Buffer *ib=store_particleCloudIndexBuffer;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    Store_SetStreamSource(&state->prim,store_particleCloudVertexBuffer,0u,8u);
    R_SetObjectPlacement(source,&cloud.placement);
    localCtx=listArgs->context;
    R_SetupPassPerObjectArgs(&localCtx);
    Store_SetPassPrimVertexShaderArgs(&localCtx);
    GfxDrawPrimArgs args{static_cast<int>(count*4u),static_cast<int>(count*2u),static_cast<int>(offset*6u)};
    R_DrawIndexedPrimitive(state,&state->prim,&args);
    return 1;
}

// 140771B60  gfx_d3d/rb_tess.cpp:1492 (CoDMPServer_PC 00AA0CA0)
// Original Store MP 140771B60, ZM 14076F6A0, SP 140613320.
void R_DrawXModelSkinnedUncached(const StoreCmdBufContext *context,const StoreXSurface *xsurf,const void *skinnedVert,int baseIndex,int triCount,int vertexCount)
{
    GfxCmdBufState *state=context->state;
    GfxVertexBufferState *dynVb=GfxBackEndData_dynamicVertexBuffer(state->backEndData);
    GfxDrawPrimArgs args{vertexCount,triCount,0};
    ID3D11Buffer *ib=xsurf->ib;
    if(ib!=nullptr){
        if(state->prim.indexBuffer!=ib){
            state->prim.indexBuffer=ib;
            T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                        ib,0x39u,0u);
        }
        args.baseIndex=baseIndex;
    } else {
        args.baseIndex=R_SetIndexDataIndexCount(state,xsurf->indices,static_cast<int>(xsurf->triCount)*3)+baseIndex;
    }
    if(dynVb->used+(vertexCount<<5)<=dynVb->total){
        const int vertOffset=Store_SetVertexData(state,skinnedVert,vertexCount);
        Store_SetStreamSource(&state->prim,dynVb->buffer,static_cast<unsigned int>(vertOffset),0x20u);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// 140771C60  gfx_d3d/rb_tess.cpp:1540 (CoDMPServer_PC 00AA0E50)
// Original Store MP 140771C60, ZM 14076F7A0, SP 140613420.
void R_DrawXModelSkinnedModelSurf(const StoreCmdBufContext *context,const GfxModelSkinnedSurface *__restrict modelSurf)
{
    const StoreXSurface *xsurf=reinterpret_cast<const StoreXSurface *>(modelSurf->xsurf);
    if(modelSurf->skinnedCachedOffset>=0){
        GfxCmdBufState *state=context->state;
        GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
        ID3D11Buffer *ib=xsurf->ib;
        if(state->prim.indexBuffer!=ib){
            state->prim.indexBuffer=ib;
            T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                        ib,0x39u,0u);
        }
        state->prim.vertDeclType=1;
        R_UpdateVertexDecl(state);
        GfxVertexBufferState *skinnedVb=GfxBackEndData_skinnedCacheVb(context->source->input.data);
        Store_SetStreamSource(&state->prim,skinnedVb->buffer,static_cast<unsigned int>(modelSurf->skinnedCachedOffset),0x20u);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
        return;
    }
    const StoreCmdBufContext localCtx=*context;
    R_DrawXModelSkinnedUncached(&localCtx,xsurf,modelSurf->skinnedVert,0,xsurf->triCount,xsurf->vertexCount);
}

// 140771D60  gfx_d3d/rb_tess.cpp:1558 (CoDMPServer_PC 00AA0EE0)
// Original Store MP 140771D60, ZM 14076F8A0, SP 140613520.
unsigned int R_TessXModelSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    unsigned long long drawSurf=drawSurfList[0];
    const GfxBackEndData *data=source->input.data;
    R_SetObjectPlacement(source,&source->skinnedPlacement);
    unsigned long long mask=0xffffffffc1ff0000ULL;
    const GfxModelSkinnedSurface *modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
        reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
    const unsigned short firstGfxEntIndex=modelSurf->info.gfxEntIndex;
    unsigned int depthHackFlags=0;
    float materialTime=0.0f;
    float burnAmount=0.0f;
    int currTextureOverride=-1;
    int updatedBurn=0;
    if(info->cameraView!=0){
        if(firstGfxEntIndex!=0){
            const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[firstGfxEntIndex];
            depthHackFlags=ent.renderFxFlags&0x40000000u;
            materialTime=ent.materialTime;
            burnAmount=ent.destructibleBurnAmount;
            currTextureOverride=ent.textureOverrideIndex;
            if(currTextureOverride!=-1){
                localCtx=listArgs->context;
                R_TextureOverride(data,&localCtx,modelSurf->info.dobjModelIndex,currTextureOverride);
            }
        }
        const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfULL);
        if(surfType-6u>4u || ((drawSurf>>18)&0x7fULL)==0){
            const float burnVec[4]={burnAmount,0.0f,0.0f,0.0f};
            updatedBurn=R_UpdateCodeConstantFromVec4(source,106u,burnVec);
        }
    } else {
        if(firstGfxEntIndex!=0)
            materialTime=GfxBackEndData_gfxEnts(data)[firstGfxEntIndex].materialTime;
    }
    const int updatedTime=R_UpdateMaterialTime(source,materialTime,burnAmount);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        localCtx=listArgs->context;
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    if((updatedTime|updatedBurn)!=0)
        Store_SetPassVertexShaderStableArgs(&localCtx);
    Store_SetDepthHackFlags(source,depthHackFlags);
    if(info->cameraView!=0){
        R_ChangeDepthRange(state,static_cast<GfxDepthRangeType>(depthHackFlags));
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
        if(baseTechType!=4)
            Store_SetPassPrimVertexShaderArgs(&localCtx);
    } else {
        R_ChangeDepthRange(state,GFX_DEPTH_RANGE_FULL);
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
        Store_SetPassPrimVertexShaderArgs(&localCtx);
        mask=0xffffffffc0000000ULL;
    }
    const unsigned int firstMaterialTimeBits=Store_FloatBits(materialTime);
    const unsigned int firstBurnBits=Store_FloatBits(burnAmount);
    const unsigned long long targetKey=drawSurf&mask;
    unsigned int surfIdx=0;
    for(;;){
        if(baseTechType==4){
            R_SetModelLightingForSource(modelSurf->info.lightingHandle,source);
            localCtx=listArgs->context;
            R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            Store_SetPassPrimVertexShaderArgs(&localCtx);
        }
        localCtx=listArgs->context;
        R_DrawXModelSkinnedModelSurf(&localCtx,modelSurf);
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&mask)!=targetKey) break;
        modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        if(info->cameraView!=0){
            const unsigned short nextGfxEntIndex=modelSurf->info.gfxEntIndex;
            if(nextGfxEntIndex!=firstGfxEntIndex){
                // B0034: inlined R_DrawXModelSurfCheckBreak gates textureOverrideIndex comparison with bitwise & 1
                // (TEXTURE_OVERRIDE = 1), checking only parity bit 0.
                unsigned int diff;
                if(nextGfxEntIndex!=0){
                    const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[nextGfxEntIndex];
                    diff=((static_cast<unsigned int>(currTextureOverride)^static_cast<unsigned int>(ent.textureOverrideIndex))&1u)
                        |((ent.renderFxFlags&0x40000000u)^depthHackFlags)
                        |(firstBurnBits^Store_FloatBits(ent.destructibleBurnAmount))
                        |(firstMaterialTimeBits^Store_FloatBits(ent.materialTime));
                } else {
                    diff=((~static_cast<unsigned int>(currTextureOverride))&1u)|firstBurnBits|firstMaterialTimeBits|depthHackFlags;
                }
                if(diff!=0) break;
            }
        }
    }
    return surfIdx;
}

// 140772340  gfx_d3d/rb_tess.cpp:1738 (CoDMPServer_PC 00AA1330)
// Original Store MP 140772340, ZM 14076FE80, SP 140613B00.
unsigned int R_TessXModelRigidDrawSurfList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long drawSurf=drawSurfList[0];
    const GfxBackEndData *data=source->input.data;
    source->objectPlacement=&s_manualObjectPlacement;
    if(info->cameraView!=0){
        const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        const unsigned short gfxEntIndex=modelSurf->surf.info.gfxEntIndex;
        unsigned int depthHackFlags=0;
        float materialTime=0.0f;
        float burnAmount=0.0f;
        if(gfxEntIndex!=0){
            const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[gfxEntIndex];
            depthHackFlags=ent.renderFxFlags&0x40000000u;
            materialTime=ent.materialTime;
            burnAmount=ent.destructibleBurnAmount;
            if(ent.textureOverrideIndex!=-1){
                localCtx=listArgs->context;
                R_TextureOverride(data,&localCtx,modelSurf->surf.info.dobjModelIndex,ent.textureOverrideIndex);
            }
        }
        int updatedBurn=0;
        const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfULL);
        if(surfType-6u>4u || ((drawSurf>>18)&0x7fULL)==0){
            const float burnVec[4]={burnAmount,0.0f,0.0f,0.0f};
            updatedBurn=R_UpdateCodeConstantFromVec4(source,106u,burnVec);
        }
        const int updatedTime=R_UpdateMaterialTime(source,materialTime,burnAmount);
        const MaterialPass *pass=state->pass;
        if(pass->stableArgCount!=0){
            localCtx=listArgs->context;
            R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
        }
        if((updatedTime|updatedBurn)!=0)
            Store_SetPassVertexShaderStableArgs(&localCtx);
        Store_SetDepthHackFlags(source,depthHackFlags);
        R_ChangeDepthRange(state,static_cast<GfxDepthRangeType>(depthHackFlags));
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
        if(info->baseTechType==4){
            if(state->samplerState[15]!=0x72){
                state->samplerState[15]=0x72;
                R_HW_ForceSamplerState(state->prim.device,15u,0x72u);
            }
            localCtx=listArgs->context;
            return R_DrawXModelSurfLitInternal(drawSurfList,drawSurfCount,&localCtx,info);
        }
        localCtx=listArgs->context;
        return R_DrawXModelSurfCameraInternal(drawSurfList,drawSurfCount,&localCtx,info);
    }
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        localCtx=listArgs->context;
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,GFX_DEPTH_RANGE_FULL);
    localCtx=listArgs->context;
    R_SetupPassPerObjectArgs(&localCtx);
    localCtx=listArgs->context;
    return R_DrawXModelSurfInternal(drawSurfList,drawSurfCount,&localCtx,info);
}

// 140772790  gfx_d3d/rb_tess.cpp:1875 (CoDMPServer_PC 00AA15E0)
// Original Store MP 140772790, ZM 1407702D0, SP 140613F50.
unsigned int R_TessXModelRigidSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    const GfxBackEndData *data=source->input.data;
    if(info->cameraView==0){
        const MaterialPass *pass=state->pass;
        if(pass->stableArgCount!=0){
            R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
        }
        Store_SetDepthHackFlags(source,0u);
        R_ChangeDepthRange(state,GFX_DEPTH_RANGE_FULL);
    }
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    const unsigned long long subMask=(baseTechType==4)?0xffffffffffff0000ULL:0xffffffffc0000000ULL;
    unsigned long long drawSurf=drawSurfList[0];
    const unsigned long long drawSurfKey=drawSurf&0xffffffffc0000000ULL;
    unsigned long long drawSurfSubKey=drawSurf&subMask;
    int firstIter=1;
    unsigned int surfIdx=0;
    for(;;){
        const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        if(info->cameraView!=0){
            const unsigned short gfxEntIndex=modelSurf->surf.info.gfxEntIndex;
            unsigned int depthHackFlags=0;
            float materialTime=0.0f;
            if(gfxEntIndex!=0){
                const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[gfxEntIndex];
                depthHackFlags=ent.renderFxFlags&0x40000000u;
                materialTime=ent.materialTime;
            }
            const int updatedTime=R_UpdateMaterialTime(source,materialTime,0.0f);
            if((updatedTime|firstIter)!=0){
                const MaterialPass *pass=state->pass;
                if(pass->stableArgCount!=0){
                    localCtx=listArgs->context;
                    R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
                }
            }
            if(updatedTime!=0)
                Store_SetPassVertexShaderStableArgs(&localCtx);
            Store_SetDepthHackFlags(source,depthHackFlags);
            if(baseTechType==4){
                R_SetModelLightingForSource(modelSurf->surf.info.lightingHandle,source);
                localCtx=listArgs->context;
                R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            }
            R_ChangeDepthRange(state,static_cast<GfxDepthRangeType>(depthHackFlags));
            firstIter=0;
        }
        const int pieceCount=(modelSurf->surf.skinnedCachedOffset<=-16)?(-16-modelSurf->surf.skinnedCachedOffset):1;
        for(int p=0;p<pieceCount;++p){
            const GfxModelRigidSurfacePiece &piece=modelSurf->pieces[p];
            R_SetObjectPlacement(source,&piece.placement);
            localCtx=listArgs->context;
            R_SetupPassPerObjectArgs(&localCtx);
            Store_SetPassPrimVertexShaderArgs(&localCtx);
            const StoreXSurface *xsurf=reinterpret_cast<const StoreXSurface *>(modelSurf->surf.xsurf);
            R_DrawXModelSkinnedUncached(&localCtx,xsurf,xsurf->verts,piece.baseIndex,piece.triCount,piece.vertCount);
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&subMask)==drawSurfSubKey)
            continue;
        if((drawSurf&0xffffffffc0000000ULL)!=drawSurfKey)
            break;
        drawSurfSubKey=drawSurf&subMask;
    }
    return surfIdx;
}

// 140772C80  gfx_d3d/rb_tess.cpp:2022 (CoDMPServer_PC 00AA1890)
// Original Store MP 140772C80, ZM 1407707C0, SP 140614440.
unsigned int R_TessStaticModelRigidList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    // B0036: inlined R_SetGameTime overwrites consts[25] (CONST_SRC_CODE_GAMETIME) with sceneDef.floatTime
    // and increments constVersions[25] without checking or resetting source->materialTime.
    const float t=source->sceneDef.floatTime;
    const float frac=t-floorf(t);
    const float angle=frac*6.2831854820251465f;
    source->input.consts[25][0]=sinf(angle);
    source->input.consts[25][1]=cosf(angle);
    source->input.consts[25][2]=frac;
    source->input.consts[25][3]=t;
    ++source->constVersions[25];
    Store_SetPassVertexShaderStableArgs(&localCtx);
    source->objectPlacement=&s_manualObjectPlacement;
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const unsigned long long drawSurf=info->drawSurfs[listArgs->firstDrawSurfIndex];
    const StoreStaticModelDrawSurfList *primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
        &GfxBackEndData_primDrawSurfsBuf(source->input.data)[static_cast<unsigned int>(drawSurf&0xffffULL)*2u]);
    localCtx=listArgs->context;
    R_SetupPassPerObjectArgs(&localCtx);
    if(baseTechType==4){
        if(state->samplerState[15]!=0x72){
            state->samplerState[15]=0x72;
            R_HW_ForceSamplerState(state->prim.device,15u,0x72u);
        }
        localCtx=listArgs->context;
        R_DrawStaticModelsLit(primDrawSurfPos,&localCtx,info);
    } else {
        localCtx=listArgs->context;
        R_DrawStaticModels(primDrawSurfPos,&localCtx,info);
    }
    return 1;
}

// 140772F40  gfx_d3d/rb_tess.cpp:2086 (CoDMPServer_PC 00AA19C0)
// Original Store MP 140772F40, ZM 140770A80, SP 140614700.
unsigned int R_TessStaticModelSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    const unsigned char baseTechType=info->baseTechType;
    source->objectPlacement=&s_manualObjectPlacement;
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const unsigned long long drawSurf=info->drawSurfs[listArgs->firstDrawSurfIndex];
    const StoreStaticModelDrawSurfList *primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
        &GfxBackEndData_primDrawSurfsBuf(source->input.data)[static_cast<unsigned int>(drawSurf&0xffffULL)*2u]);
    localCtx=listArgs->context;
    if(baseTechType==4)
        R_DrawStaticModelsSkinnedDrawSurf(primDrawSurfPos,&localCtx,info);
    else
        R_DrawStaticModelDrawSurfNonOptimized(primDrawSurfPos,&localCtx);
    return 1;
}

// 140773080  gfx_d3d/rb_tess.cpp:2129 (CoDMPServer_PC 00AA1A90)
// Original Store MP 140773080, ZM 140770BC0, SP 140614840.
unsigned int R_TessTrianglesList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    ID3D11Buffer *ib=g_worldDraw->indexBuffer;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    const unsigned long long drawSurf=info->drawSurfs[listArgs->firstDrawSurfIndex];
    const unsigned int *primDrawSurfPos=&GfxBackEndData_primDrawSurfsBuf(source->input.data)[static_cast<unsigned int>(drawSurf&0xffffULL)*2u];
    localCtx=listArgs->context;
    R_SetupPassPerObjectArgs(&localCtx);
    Store_SetPassPrimVertexShaderArgs(&localCtx);
    if(baseTechType==4 || baseTechType==0x22){
        if(state->samplerState[13]!=0x62){
            state->samplerState[13]=0x62;
            R_HW_ForceSamplerState(state->prim.device,13u,0x62u);
        }
        if(state->samplerState[15]!=0x72){
            state->samplerState[15]=0x72;
            R_HW_ForceSamplerState(state->prim.device,15u,0x72u);
        }
        GfxTrianglesDrawStream stream{};
        stream.primDrawSurfPos=primDrawSurfPos;
        stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(state->samplerTexture[15]);
        stream.lightmapSecondaryTexture=reinterpret_cast<const GfxTexture *>(state->samplerTexture[13]);
        stream.customSamplerFlags=state->pass->customSamplerFlags;
        stream.whiteTexture=reinterpret_cast<GfxTexture *>(localCtx.source);
        stream.sourceState=reinterpret_cast<GfxCmdBufSourceState *>(localCtx.state);
        stream.surfaces=GfxWorld_surfaces(store_world);
        R_DrawBspDrawSurfsLit(&stream,state);
        state->samplerTexture[15]=const_cast<GfxImage *>(reinterpret_cast<const GfxImage *>(stream.reflectionProbeTexture));
        state->samplerTexture[13]=const_cast<GfxImage *>(reinterpret_cast<const GfxImage *>(stream.lightmapSecondaryTexture));
    } else {
        GfxTrianglesDrawStream stream{};
        stream.primDrawSurfPos=primDrawSurfPos;
        stream.whiteTexture=reinterpret_cast<GfxTexture *>(localCtx.source);
        stream.sourceState=reinterpret_cast<GfxCmdBufSourceState *>(localCtx.state);
        stream.surfaces=GfxWorld_surfaces(store_world);
        R_DrawBspDrawSurfs(&stream,state);
    }
    return 1;
}

// 1407734C0  gfx_d3d/rb_tess.cpp:2225 (CoDMPServer_PC 00AA1ED0)
// Original Store MP 1407734C0, ZM 140771000, SP 140614C80.
unsigned int R_TessBModel(const GfxDrawSurfListArgs *listArgs)
{
    ShaderConstantSet savedConstantSet{};
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    const GfxBackEndData *data=source->input.data;
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    ID3D11Buffer *ib=g_worldDraw->indexBuffer;
    if(state->prim.indexBuffer!=ib){
        state->prim.indexBuffer=ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    ib,0x39u,0u);
    }
    unsigned long long drawSurf=drawSurfList[0];
    unsigned long long subMask=0xffffffffffff0000ULL;
    if(baseTechType!=4){
        subMask=0xffffffffc0000000ULL;
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
    }
    const unsigned long long drawSurfKey=drawSurf&0xffffffffc0000000ULL;
    unsigned int surfIdx=0;
    for(;;){
        if(baseTechType==4){
            const unsigned int lmapIndex=static_cast<unsigned int>((drawSurf>>16)&0x1ffULL);
            if(lmapIndex!=0x1fu && (state->pass->customSamplerFlags&2)!=0){
                GfxImage *lmapImg=reinterpret_cast<GfxImage *>(g_worldDraw->lightmapSecondaryTextures[lmapIndex*2u+1u].basemap);
                if(state->samplerTexture[13]!=lmapImg){
                    state->samplerTexture[13]=lmapImg;
                    T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,GfxImage *const *),
                                13u,1u,&state->samplerTexture[13]);
                }
                if(state->refSamplerState[13]!=0x62){
                    state->refSamplerState[13]=0x62;
                    if(state->samplerState[13]!=0x62){
                        R_HW_ForceSamplerState(state->prim.device,13u,0x62u);
                        state->samplerState[13]=0x62;
                    }
                }
            }
            localCtx=listArgs->context;
            R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            R_SetupPassPerObjectArgs(&localCtx);
        }
        const unsigned long long subKey=drawSurf&subMask;
        GfxDrawPrimArgs args{0,0,-1};
        int curVertDataOffset0=-1;
        const ShaderConstantSet *curConstSet=nullptr;
        for(;;){
            const BModelSurface *bSurf=reinterpret_cast<const BModelSurface *>(
                reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
            const StoreBspSurfNode *surface=bSurf->surf;
            const GfxScaledPlacement *remotePlacement=bSurf->placement;
            const ShaderConstantSet *srcSet=bSurf->shaderConstSet;
            const int ptrDiff=static_cast<int>((reinterpret_cast<long long>(source->objectPlacement)-reinterpret_cast<long long>(remotePlacement))>>5);
            const int scsDiff=static_cast<int>(reinterpret_cast<long long>(srcSet)-reinterpret_cast<long long>(curConstSet));
            if(((args.triCount*3-surface->tris.baseIndex+args.baseIndex)|ptrDiff|(curVertDataOffset0-surface->tris.vertexDataOffset0)|scsDiff)!=0){
                if(args.triCount>0)
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                args.vertexCount=0;
                args.triCount=0;
                args.baseIndex=surface->tris.baseIndex;
                curVertDataOffset0=surface->tris.vertexDataOffset0;
                if(savedConstantSet.used!=0){
                    for(unsigned i=0;i<7;++i){
                        if((savedConstantSet.used&(1u<<i))!=0)
                            R_UpdateCodeConstantFromVec4(source,savedConstantSet.constantSource[i],savedConstantSet.value[i]);
                    }
                }
                savedConstantSet.used=0;
                int updatedConstant=0;
                if(srcSet!=nullptr && srcSet->used!=0){
                    memcpy(savedConstantSet.constantSource,srcSet->constantSource,7);
                    savedConstantSet.used=srcSet->used;
                    for(unsigned i=0;i<7;++i){
                        if((savedConstantSet.used&(1u<<i))!=0)
                            memcpy(savedConstantSet.value[i],source->input.consts[savedConstantSet.constantSource[i]],16);
                    }
                    for(unsigned i=0;i<7;++i){
                        if((srcSet->used&(1u<<i))!=0)
                            updatedConstant|=R_UpdateCodeConstantFromVec4(source,srcSet->constantSource[i],srcSet->value[i]);
                    }
                }
                curConstSet=srcSet;
                const MaterialPass *curPass=state->pass;
                if(curPass->stableArgCount!=0){
                    localCtx=listArgs->context;
                    R_SetPassPixelShaderStableArguments(&localCtx,curPass->stableArgCount,curPass->args+curPass->perPrimArgCount+curPass->perObjArgCount);
                }
                if(updatedConstant!=0)
                    Store_SetPassVertexShaderStableArgs(&localCtx);
                localCtx=listArgs->context;
                R_SetBModelPlacement(&localCtx,surface,remotePlacement);
                int worldDecl=4;
                if((state->technique->flags&8)!=0)
                    worldDecl+=state->material->techniqueSet->worldVertFormat;
                state->prim.vertDeclType=worldDecl;
                R_UpdateVertexDecl(state);
                R_SetStreamsForBspSurface(&state->prim,&surface->tris);
                Store_SetPassPrimVertexShaderArgs(&localCtx);
            }
            args.triCount+=surface->tris.triCount;
            if(args.vertexCount<surface->tris.vertexCount)
                args.vertexCount=surface->tris.vertexCount;
            ++surfIdx;
            if(surfIdx==drawSurfCount) break;
            drawSurf=drawSurfList[surfIdx];
            if((drawSurf&subMask)!=subKey) break;
        }
        if(args.triCount>0)
            R_DrawIndexedPrimitive(state,&state->prim,&args);
        if(surfIdx==drawSurfCount || (drawSurf&0xffffffffc0000000ULL)!=drawSurfKey)
            break;
    }
    if(savedConstantSet.used!=0){
        for(unsigned i=0;i<7;++i){
            if((savedConstantSet.used&(1u<<i))!=0)
                R_UpdateCodeConstantFromVec4(source,savedConstantSet.constantSource[i],savedConstantSet.value[i]);
        }
    }
    return surfIdx;
}
#endif
