// gfx_d3d/r_draw_staticmodel.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_draw_staticmodel.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140775820  gfx_d3d/r_draw_staticmodel.cpp:592 (CoDMPServer_PC 00AA4070)
// Original Store MP 140775820, ZM 140773360, SP 140616F80.
void R_DrawStaticModelLitNoPrepass(StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context)
{
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawStream->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    ID3D11DeviceContext *device=state->prim.device;
    if(state->prim.indexBuffer!=xsurf->ib){
        state->prim.indexBuffer=xsurf->ib;
        T6_COM_CALL(device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    xsurf->ib,0x39u,0u);
    }
    const unsigned int useProbe=drawStream->customSamplerFlags&1u;
    const GfxTexture *probeTextures=g_worldDraw->reflectionProbeTextures;
    float ref[3]={0.0f,0.0f,0.0f};
    if(drawStream->cullDist!=0.0f){
        ref[0]=drawStream->lightingOrigin[0];
        ref[1]=drawStream->lightingOrigin[1];
        ref[2]=drawStream->lightingOrigin[2];
    }
    const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
    for(unsigned i=0;i<drawStream->instCount;++i){
        const GfxStaticModelDrawInst &inst=insts[drawStream->instIndices[i]];
        if(useProbe!=0){
            const unsigned int probeIdx=inst.reflectionProbeIndex;
            const GfxTexture *probeTex=&probeTextures[probeIdx];
            if(drawStream->reflectionProbeTexture!=probeTex){
                drawStream->reflectionProbeTexture=probeTex;
                T6_COM_CALL(device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,const GfxTexture *),
                            15u,1u,probeTex);
                const GfxReflectionProbe &probe=g_worldDraw->reflectionProbes[probeIdx];
                memcpy(state->prim.constants[3]+0x80,&probe.lightingSH,0x30);
                state->prim.constantsDirty[3]=true;
            }
        }
        float sh[4][4];
        R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,sh[0],sh[1],sh[2],sh[3]);
        float (*dst)[4]=reinterpret_cast<float (*)[4]>(state->prim.constants[3]);
        memcpy(dst[4],sh,0x40);
        const float s=inst.scale;
        dst[0][0]=inst.axis[0][0]*s; dst[0][1]=inst.axis[1][0]*s; dst[0][2]=inst.axis[2][0]*s; dst[0][3]=inst.origin[0]-ref[0];
        dst[1][0]=inst.axis[0][1]*s; dst[1][1]=inst.axis[1][1]*s; dst[1][2]=inst.axis[2][1]*s; dst[1][3]=inst.origin[1]-ref[1];
        dst[2][0]=inst.axis[0][2]*s; dst[2][1]=inst.axis[1][2]*s; dst[2][2]=inst.axis[2][2]*s; dst[2][3]=inst.origin[2]-ref[2];
        dst[3][0]=0.0f; dst[3][1]=0.0f; dst[3][2]=0.0f; dst[3][3]=1.0f;
        state->prim.constantsDirty[3]=true;
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// 140775B20  gfx_d3d/r_draw_staticmodel.cpp:846 (CoDMPServer_PC 00AA43E0)
// Original Store MP 140775B20, ZM 140773660, SP 140617280.
void R_DrawStaticModelLitLightmapVCNoPrepass(StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context)
{
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawStream->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    ID3D11DeviceContext *device=state->prim.device;
    if(state->prim.indexBuffer!=xsurf->ib){
        state->prim.indexBuffer=xsurf->ib;
        T6_COM_CALL(device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    xsurf->ib,0x39u,0u);
    }
    const unsigned int useProbe=drawStream->customSamplerFlags&1u;
    const GfxTexture *probeTextures=g_worldDraw->reflectionProbeTextures;
    float ref[3]={0.0f,0.0f,0.0f};
    if(drawStream->cullDist!=0.0f){
        ref[0]=drawStream->lightingOrigin[0];
        ref[1]=drawStream->lightingOrigin[1];
        ref[2]=drawStream->lightingOrigin[2];
    }
    const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
    const unsigned char *lodData=GfxBackEndData_lodData(context->source->input.data,drawStream->viewInfoIndex);
    for(unsigned i=0;i<drawStream->instCount;++i){
        const unsigned short smodelIdx=drawStream->instIndices[i];
        const GfxStaticModelDrawInst &inst=insts[smodelIdx];
        const unsigned char lod=lodData[smodelIdx];
        if(useProbe!=0){
            const unsigned int probeIdx=inst.reflectionProbeIndex;
            const GfxTexture *probeTex=&probeTextures[probeIdx];
            if(drawStream->reflectionProbeTexture!=probeTex){
                drawStream->reflectionProbeTexture=probeTex;
                T6_COM_CALL(device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,const GfxTexture *),
                            15u,1u,probeTex);
                const GfxReflectionProbe &probe=g_worldDraw->reflectionProbes[probeIdx];
                memcpy(state->prim.constants[3]+0x80,&probe.lightingSH,0x30);
                state->prim.constantsDirty[3]=true;
            }
        }
        const unsigned int stride2=4u;
        const unsigned int offset2=static_cast<unsigned int>(drawStream->xsurf->baseVertIndex)<<2;
        ID3D11Buffer * const *vb2=&inst.lmapVertexInfo[lod].lmapVertexColorsVB;
        T6_COM_CALL(device,18,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer * const *,const unsigned *,const unsigned *),
                    2u,1u,vb2,&stride2,&offset2);
        float sh[4][4];
        R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,sh[0],sh[1],sh[2],sh[3]);
        float (*dst)[4]=reinterpret_cast<float (*)[4]>(state->prim.constants[3]);
        memcpy(dst[4],sh,0x40);
        const float s=inst.scale;
        dst[0][0]=inst.axis[0][0]*s; dst[0][1]=inst.axis[1][0]*s; dst[0][2]=inst.axis[2][0]*s; dst[0][3]=inst.origin[0]-ref[0];
        dst[1][0]=inst.axis[0][1]*s; dst[1][1]=inst.axis[1][1]*s; dst[1][2]=inst.axis[2][1]*s; dst[1][3]=inst.origin[1]-ref[1];
        dst[2][0]=inst.axis[0][2]*s; dst[2][1]=inst.axis[1][2]*s; dst[2][2]=inst.axis[2][2]*s; dst[2][3]=inst.origin[2]-ref[2];
        dst[3][0]=0.0f; dst[3][1]=0.0f; dst[3][2]=0.0f; dst[3][3]=1.0f;
        state->prim.constantsDirty[3]=true;
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    state->prim.streams.strides[2]=0;
    state->prim.streams.vbs[2]=nullptr;
    state->prim.streams.offsets[2]=0;
    T6_COM_CALL(device,18,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer * const *,const unsigned *,const unsigned *),
                2u,1u,&state->prim.streams.vbs[2],&state->prim.streams.strides[2],&state->prim.streams.offsets[2]);
}

// 140775EE0  gfx_d3d/r_draw_staticmodel.cpp:1155 (CoDMPServer_PC 00AA4850)
// Original Store MP 140775EE0, ZM 140773A20, SP 140617640.
void R_DrawStaticModelsLit(const StoreStaticModelDrawSurfList *primDrawSurfPos,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info)
{
    GfxCmdBufState *state=context->state;
    state->vertexConstState[3][16]=0;
    state->vertexConstState[3][0]=0;
    state->vertexConstState[3][4]=0;
    state->vertexConstState[3][8]=0;
    state->vertexConstState[3][12]=0;
    GfxImage *savedProbeTex=state->samplerTexture[15];
    StoreStaticModelDrawSurf stream{};
    stream.precompiledIndex=state->pass->precompiledIndex;
    stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(savedProbeTex);
    stream.customSamplerFlags=state->pass->customSamplerFlags;
    memcpy(stream.lightingOrigin,info->viewOrigin,16);
    stream.viewInfoIndex=static_cast<unsigned int>(info->viewInfo->viewInfoIndex);
    while(primDrawSurfPos->instCount!=0){
        stream.instCount=primDrawSurfPos->instCount;
        stream.instIndices=primDrawSurfPos->instIndices;
        stream.xsurf=primDrawSurfPos->xsurf;
        state->prim.vertDeclType=(state->pass->materialType==3)?2:1;
        R_UpdateVertexDecl(state);
        Store_SetStreamSource(&state->prim,stream.xsurf->vb0,0u,0x20u);
        const StoreCmdBufContext localCtx=*context;
        if(stream.precompiledIndex==2)
            R_DrawStaticModelLitLightmapVCNoPrepass(&stream,&localCtx);
        else if(stream.precompiledIndex==1)
            R_DrawStaticModelLitNoPrepass(&stream,&localCtx);
        else if(stream.precompiledIndex==3)
            R_DrawStaticModelSurf(&stream,&localCtx);
        else
            R_WarnOncePerFrame(0x27,state->material->name);
        primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
            reinterpret_cast<const char *>(primDrawSurfPos->instIndices)+((primDrawSurfPos->instCount+1u)>>1)*4u);
    }
    state->samplerTexture[15]=const_cast<GfxImage *>(reinterpret_cast<const GfxImage *>(stream.reflectionProbeTexture));
}

// 1407760C0  gfx_d3d/r_draw_staticmodel.cpp:1210 (CoDMPServer_PC 00AA4950)
// Original Store MP 1407760C0, ZM 140773C00, SP 140617820.
void R_DrawStaticModels(const StoreStaticModelDrawSurfList *primDrawSurfPos,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info)
{
    GfxCmdBufState *state=context->state;
    state->vertexConstState[3][0]=0;
    state->vertexConstState[3][4]=0;
    state->vertexConstState[3][8]=0;
    state->vertexConstState[3][12]=0;
    StoreStaticModelDrawSurf stream{};
    stream.precompiledIndex=state->pass->precompiledIndex;
    stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(state->samplerTexture[15]);
    stream.customSamplerFlags=state->pass->customSamplerFlags;
    memcpy(stream.lightingOrigin,info->viewOrigin,16);
    stream.viewInfoIndex=static_cast<unsigned int>(info->viewInfo->viewInfoIndex);
    while(primDrawSurfPos->instCount!=0){
        stream.instCount=primDrawSurfPos->instCount;
        stream.instIndices=primDrawSurfPos->instIndices;
        stream.xsurf=primDrawSurfPos->xsurf;
        state->prim.vertDeclType=1;
        R_UpdateVertexDecl(state);
        Store_SetStreamSource(&state->prim,stream.xsurf->vb0,0u,0x20u);
        const StoreCmdBufContext localCtx=*context;
        if(stream.precompiledIndex!=0)
            R_DrawStaticModelSurf(&stream,&localCtx);
        else
            R_WarnOncePerFrame(0x27,state->material->name);
        primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
            reinterpret_cast<const char *>(primDrawSurfPos->instIndices)+((primDrawSurfPos->instCount+1u)>>1)*4u);
    }
}

// 1407756A0  gfx_d3d/r_draw_staticmodel.cpp:1317 (CoDMPServer_PC 00AA52C0)
// Original Store MP 1407756A0, ZM 1407731E0, SP 140616E00.
void R_DrawStaticModelSurf(const StoreStaticModelDrawSurf *drawSurf,const StoreCmdBufContext *context) {
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawSurf->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    if(state->prim.indexBuffer!=xsurf->ib) {  // IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=xsurf->ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    xsurf->ib,0x39u,0u);
    }
    float ref[3]={0.0f,0.0f,0.0f};
    if(drawSurf->cullDist!=0.0f) {
        ref[0]=drawSurf->lightingOrigin[0];
        ref[1]=drawSurf->lightingOrigin[1];
        ref[2]=drawSurf->lightingOrigin[2];
    }
    const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
    for(unsigned i=0;i<drawSurf->instCount;++i) {
        const GfxStaticModelDrawInst &inst=insts[drawSurf->instIndices[i]];
        const float s=inst.scale;
        float (*dst)[4]=reinterpret_cast<float (*)[4]>(state->prim.constants[3]);
        dst[0][0]=inst.axis[0][0]*s; dst[0][1]=inst.axis[1][0]*s; dst[0][2]=inst.axis[2][0]*s; dst[0][3]=inst.origin[0]-ref[0];
        dst[1][0]=inst.axis[0][1]*s; dst[1][1]=inst.axis[1][1]*s; dst[1][2]=inst.axis[2][1]*s; dst[1][3]=inst.origin[1]-ref[1];
        dst[2][0]=inst.axis[0][2]*s; dst[2][1]=inst.axis[1][2]*s; dst[2][2]=inst.axis[2][2]*s; dst[2][3]=inst.origin[2]-ref[2];
        dst[3][0]=0.0f; dst[3][1]=0.0f; dst[3][2]=0.0f; dst[3][3]=1.0f;
        state->prim.constantsDirty[3]=true;
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// 1407766C0  gfx_d3d/r_draw_staticmodel.cpp:1473 (CoDMPServer_PC 00AA4C30)
// Original Store MP 1407766C0, ZM 140774200, SP 140617E20.
void R_DrawStaticModelDrawSurfNonOptimized(const StoreStaticModelDrawSurfList *list,const StoreCmdBufContext *context) {
    R_SetupPassPerObjectArgs(context);
    while(list->instCount!=0) {
        GfxCmdBufState *state=context->state;
        const StoreXSurface *xsurf=list->xsurf;
        GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
        state->prim.vertDeclType=1;
        R_UpdateVertexDecl(state);
        args.baseIndex=R_SetIndexDataIndexCount(state,xsurf->indices,xsurf->triCount*3);
        const int vertOffset=Store_SetVertexData(state,xsurf->verts,xsurf->vertexCount);
        Store_SetStreamSource(&state->prim,GfxBackEndData_dynamicVertexBuffer(state->backEndData)->buffer,static_cast<unsigned>(vertOffset),0x20u);
        const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
        for(unsigned i=0;i<list->instCount;++i) {
            Store_SetStaticModelWorldMatrix(&insts[list->instIndices[i]],context->source);
            const MaterialPass *pass=state->pass;
            if(pass->perPrimArgCount!=0) {
                const MaterialShaderArgument *arg=pass->args;
                unsigned count=pass->perPrimArgCount;
                while(arg->type==MTL_ARG_CODE_VERTEX_CONST) {
                    R_SetVertexShaderConstantFromCode(context,arg);
                    ++arg;
                    if(--count==0) break;
                }
            }
            R_DrawIndexedPrimitive(state,&state->prim,&args);
        }
        list=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
            reinterpret_cast<const char *>(list->instIndices)+((list->instCount+1u)>>1)*4u);
    }
}

// 1407763B0  gfx_d3d/r_draw_staticmodel.cpp:1615 (CoDMPServer_PC 00AA4D20)
// Original Store MP 1407763B0, ZM 140773EF0, SP 140617B10.
void R_DrawStaticModelsSkinnedDrawSurfLighting(const StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context)
{
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawStream->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    args.baseIndex=R_SetIndexDataIndexCount(state,xsurf->indices,xsurf->triCount*3);
    const int vertOffset=Store_SetVertexData(state,xsurf->verts,xsurf->vertexCount);
    Store_SetStreamSource(&state->prim,GfxBackEndData_dynamicVertexBuffer(state->backEndData)->buffer,static_cast<unsigned>(vertOffset),0x20u);
    const GfxStaticModelDrawInst *insts=GfxWorld_smodelDrawInsts(store_world);
    GfxCmdBufSourceState *source=context->source;
    for(unsigned i=0;i<drawStream->instCount;++i){
        const GfxStaticModelDrawInst &inst=insts[drawStream->instIndices[i]];
        const StoreCmdBufContext localCtx=*context;
        R_SetReflectionProbe(&localCtx,inst.reflectionProbeIndex);
        Store_SetStaticModelWorldMatrix(&inst,source);
        R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,
                                       source->input.consts[69],source->input.consts[70],
                                       source->input.consts[71],source->input.consts[72]);
        ++source->constVersions[69];
        ++source->constVersions[70];
        ++source->constVersions[71];
        ++source->constVersions[72];
        const MaterialPass *pass=state->pass;
        if(pass->perPrimArgCount!=0){
            const MaterialShaderArgument *arg=pass->args;
            unsigned count=pass->perPrimArgCount;
            while(arg->type==MTL_ARG_CODE_VERTEX_CONST){
                R_SetVertexShaderConstantFromCode(&localCtx,arg);
                ++arg;
                if(--count==0) break;
            }
        }
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// 1407765D0  gfx_d3d/r_draw_staticmodel.cpp:1653 (CoDMPServer_PC 00AA4EB0)
// Original Store MP 1407765D0, ZM 140774110, SP 140617D30.
void R_DrawStaticModelsSkinnedDrawSurf(const StoreStaticModelDrawSurfList *primDrawSurfPos,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info)
{
    StoreCmdBufContext localCtx=*context;
    R_SetupPassPerObjectArgs(&localCtx);
    GfxCmdBufState *state=context->state;
    GfxImage *savedProbeTex=state->samplerTexture[15];
    StoreStaticModelDrawSurf stream{};
    stream.precompiledIndex=state->pass->precompiledIndex;
    stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(savedProbeTex);
    stream.customSamplerFlags=state->pass->customSamplerFlags;
    memcpy(stream.lightingOrigin,info->viewOrigin,16);
    stream.viewInfoIndex=static_cast<unsigned int>(info->viewInfo->viewInfoIndex);
    while(primDrawSurfPos->instCount!=0){
        stream.instCount=primDrawSurfPos->instCount;
        stream.instIndices=primDrawSurfPos->instIndices;
        stream.xsurf=primDrawSurfPos->xsurf;
        localCtx=*context;
        R_DrawStaticModelsSkinnedDrawSurfLighting(&stream,&localCtx);
        primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
            reinterpret_cast<const char *>(primDrawSurfPos->instIndices)+((primDrawSurfPos->instCount+1u)>>1)*4u);
    }
    state->samplerTexture[15]=const_cast<GfxImage *>(reinterpret_cast<const GfxImage *>(stream.reflectionProbeTexture));
}

// 140776230  gfx_d3d/r_draw_staticmodel.cpp (not in the server under this name; file inferred: inlined in the server's R_DrawStaticModelDrawSurfNonOptimized)
// Original Store MP 140776230, ZM 140773D70, SP 140617990 (inlined on server in R_DrawStaticModelDrawSurfNonOptimized).
void Store_SetStaticModelWorldMatrix(const GfxStaticModelDrawInst *smodelDrawInst,GfxCmdBufSourceState *source) {
    ++source->matrixVersions[0];
    ++source->matrixVersions[3];
    ++source->matrixVersions[5];
    ++source->matrixVersions[7];
    source->constVersions[211]=source->matrixVersions[0];
    const float s=smodelDrawInst->scale;
    float (*m)[4]=source->matrices.matrix[0].m;
    m[0][0]=smodelDrawInst->axis[0][0]*s; m[0][1]=smodelDrawInst->axis[0][1]*s; m[0][2]=smodelDrawInst->axis[0][2]*s; m[0][3]=0.0f;
    m[1][0]=smodelDrawInst->axis[1][0]*s; m[1][1]=smodelDrawInst->axis[1][1]*s; m[1][2]=smodelDrawInst->axis[1][2]*s; m[1][3]=0.0f;
    m[2][0]=smodelDrawInst->axis[2][0]*s; m[2][1]=smodelDrawInst->axis[2][1]*s; m[2][2]=smodelDrawInst->axis[2][2]*s; m[2][3]=0.0f;
    m[3][0]=smodelDrawInst->origin[0]-source->eyeOffset[0];
    m[3][1]=smodelDrawInst->origin[1]-source->eyeOffset[1];
    m[3][2]=smodelDrawInst->origin[2]-source->eyeOffset[2];
    m[3][3]=1.0f;
}
#endif
