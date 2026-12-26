// gfx_d3d/rb_backend.cpp, Store build, enhanced (both renderers): debug triangles' normals, UI quads with a replacement
// image; for Direct3D, the depth prepass that gets past a surface of no known type, and samplers from inside their table.
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407309A0  gfx_d3d/rb_backend.cpp:3572 (CoDMPServer_PC 00A55290)
// Original Store MP 1407309A0, ZM 14072E550, SP 1405D1780 (server RB_DrawTriangles_Internal 00A55290).
// Enhanced: P0052, the normal packed from all three components.
void RB_DrawTriangles_Internal(const Material *material,unsigned char techType,short indexCount,const unsigned short *indices,short vertexCount,const float (*xyzw)[4],const float (*normal)[3],const unsigned int *color,const float (*st)[2]){
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    Store_Set3DView(&gfxCmdBufSourceState);
    RB_SetTessTechnique(material,techType);
    Store_EnsureTessSpace(vertexCount,indexCount);

    for(int i=0;i<indexCount;++i){
        tess.indices[tess.indexCount+i]=static_cast<unsigned short>(indices[i]+static_cast<unsigned short>(tess.vertexCount));
    }

    static const float s_packScale[3]={511.0f,523264.0f,535822336.0f};
    static const unsigned int s_packMask[3]={0x3ffu,0xffc00u,0x3ff00000u};
    for(int i=0;i<vertexCount;++i){
        GfxVertex *v=&tess.verts[tess.vertexCount+i];
        v->xyzw[0]=xyzw[i][0];
        v->xyzw[1]=xyzw[i][1];
        v->xyzw[2]=xyzw[i][2];
        v->xyzw[3]=xyzw[i][3];

        // P0052 (B0040): the normal's own x, y and z, as the server packs them; the original's shuffle chain put x in
        // the z lane and its mask cleared the other two
        const float vec[3]={normal[i][0],normal[i][1],normal[i][2]};
        unsigned int packedNormal=0;
        for(int k=0;k<3;++k){
            float n=vec[k];
            if(n<-1.0f) n=-1.0f;
            if(n>1.0f) n=1.0f;
            const float scaled=n*s_packScale[k];
            int q=0;
            __asm__("cvtss2si %1, %0" : "=r"(q) : "x"(scaled));
            packedNormal|=static_cast<unsigned int>(q)&s_packMask[k];
        }
        v->normal=packedNormal;
        v->color=color[i];
        v->texCoord[0]=st[i][0];
        v->texCoord[1]=st[i][1];
    }

    tess.indexCount+=indexCount;
    tess.vertexCount+=vertexCount;
    RB_EndTessSurface();
}

// 140731140  gfx_d3d/rb_backend.cpp:3788 (CoDMPServer_PC 00A55940)
// Original Store MP 140731140, ZM 14072ECF0, SP 1405D1F20 (server RB_DrawUIQuadsReplaceImageCmd 00A55940).
// Enhanced: P0050, the batch check below.
void RB_DrawUIQuadsReplaceImageCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawUIQuadsReplaceImage *>(execState->cmd);
    execState->cmd=static_cast<const unsigned char *>(execState->cmd)+cmd->header.byteCount;
    bool isUI3D=false;
    if((cmd->header.ui3d&0x80u)!=0 && (cmd->header.ui3d&0x7fu)<6u){
        isUI3D=true;
        if((cmd->bits&1u)!=0){
            return;
        }
    }
    const int quadCount0=cmd->quadCount;
    const auto *baseBytes=reinterpret_cast<const unsigned char *>(cmd);
    const auto *xyz=reinterpret_cast<const float (*)[3]>(baseBytes+0x20);
    const int stOffset0=0x20+quadCount0*48;
    const int colOffset0=stOffset0+quadCount0*32;
    const auto *st=reinterpret_cast<const float (*)[2]>(baseBytes+stOffset0);
    const auto *color=reinterpret_cast<const unsigned int *>(baseBytes+colOffset0);

    RB_SetTessTechnique(cmd->material,2);
    gfxCmdBufSourceState.input.codeImages[28]=cmd->replacement->textureTable[0].image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[28]=0x62;
    const StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetupPass(&localCtx,0);
    const bool stencilWrite=(cmd->bits&1u)!=0;
    const unsigned char stencilVal=cmd->stencilValue;
    if(isUI3D){
        RB_DrawUIQuadsInternal(stencilWrite,stencilVal,true,quadCount0,xyz,st,color);
        return;
    }

    unsigned int origStateBits[2]={0,0};
    RB_SetUIStencilState(stencilWrite,stencilVal,origStateBits);
    const auto *nextCmd=static_cast<const GfxCmdDrawUIQuadsReplaceImage *>(execState->cmd);
    for(;;){
        const int qc=cmd->quadCount;
        Store_EnsureTessSpace(qc*4,qc*6);
        unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        for(int q=0;q<qc;++q){
            Store_EmitQuadIndices(base);
            GfxVertex *v=&tess.verts[base];
            const unsigned int col=*color;
            v[0].xyzw[0]=xyz[0][0]; v[0].xyzw[1]=xyz[0][1]; v[0].xyzw[2]=xyz[0][2]; v[0].xyzw[3]=1.0f;
            v[0].normal=0x3ffe7f7fu; v[0].color=col; v[0].texCoord[0]=st[0][0]; v[0].texCoord[1]=st[0][1];

            v[1].xyzw[0]=xyz[1][0]; v[1].xyzw[1]=xyz[1][1]; v[1].xyzw[2]=xyz[1][2]; v[1].xyzw[3]=1.0f;
            v[1].normal=0x3ffe7f7fu; v[1].color=col; v[1].texCoord[0]=st[1][0]; v[1].texCoord[1]=st[1][1];

            v[2].xyzw[0]=xyz[3][0]; v[2].xyzw[1]=xyz[3][1]; v[2].xyzw[2]=xyz[3][2]; v[2].xyzw[3]=1.0f;
            v[2].normal=0x3ffe7f7fu; v[2].color=col; v[2].texCoord[0]=st[3][0]; v[2].texCoord[1]=st[3][1];

            v[3].xyzw[0]=xyz[2][0]; v[3].xyzw[1]=xyz[2][1]; v[3].xyzw[2]=xyz[2][2]; v[3].xyzw[3]=1.0f;
            v[3].normal=0x3ffe7f7fu; v[3].color=col; v[3].texCoord[0]=st[2][0]; v[3].texCoord[1]=st[2][1];

            base=static_cast<unsigned short>(base+4);
            xyz+=4;
            st+=4;
            ++color;
        }
        tess.vertexCount=base;
        if(nextCmd->header.id!=cmd->header.id ||
           nextCmd->header.ui3d!=cmd->header.ui3d ||
           nextCmd->material!=cmd->material ||
           ((nextCmd->bits^cmd->bits)&1u)!=0 ||
           nextCmd->stencilValue!=cmd->stencilValue ||
           // P0050 (B0039): a quad with another replacement image starts a new batch; the original drew it with the
           // first command's image (read only once the header has shown the next command is one of these)
           nextCmd->replacement->textureTable[0].image!=cmd->replacement->textureTable[0].image){
            break;
        }
        cmd=nextCmd;
        const int nextQc=cmd->quadCount;
        const auto *nb=reinterpret_cast<const unsigned char *>(cmd);
        xyz=reinterpret_cast<const float (*)[3]>(nb+0x20);
        const int stOff=0x20+nextQc*48;
        const int colOff=stOff+nextQc*32;
        st=reinterpret_cast<const float (*)[2]>(nb+stOff);
        color=reinterpret_cast<const unsigned int *>(nb+colOff);
        const auto *cur=static_cast<const unsigned char *>(execState->cmd);
        nextCmd=reinterpret_cast<const GfxCmdDrawUIQuadsReplaceImage *>(cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount);
        execState->cmd=nextCmd;
    }
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    if((cmd->bits&1u)!=0 || cmd->stencilValue!=0){
        gfxCmdBufState.blendState=nullptr;
        gfxCmdBufState.depthStencilState=nullptr;
        gfxCmdBufState.rasterizerState=nullptr;
    }
}


#ifndef T6_EXPLICIT  // the Vulkan renderer's is in enhanced/gfx_vk/rb_backend_store.cpp
void PIXSetMarker(unsigned int color,const char *format,...);  // 1400AE060: empty in the retail build

// R_SetGameTime, inlined: the game time's fraction, its sine and cosine, and the time itself in code constant 25
static void Store_SetGameTimeConst(GfxCmdBufSourceState *source,float gameTime)
{
    // floorf, inlined: the value itself when it does not fit an int (or is NaN)
    float whole=gameTime;
    const int truncated=static_cast<int>(gameTime);
    if(static_cast<unsigned int>(truncated)!=0x80000000u&&static_cast<float>(truncated)!=gameTime){
        unsigned int bits;
        __builtin_memcpy(&bits,&gameTime,sizeof(bits));
        whole=static_cast<float>(truncated-static_cast<int>(bits>>31));
    }
    const float frac=gameTime-whole;
    const float angle=frac*6.2831855f;
    float sinA,cosA;
    __asm__ volatile(
        "movss %2, %%xmm0\n\t"
        "callq *%3\n\t"
        "movss %%xmm0, %0\n\t"
        "shufps $1, %%xmm0, %%xmm0\n\t"
        "movss %%xmm0, %1"
        : "=m"(sinA), "=m"(cosA)
        : "m"(angle), "r"(&__libm_sse2_sincosf_)
        : "rax", "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory"
    );
    source->input.consts[25][0]=sinA;
    source->input.consts[25][1]=cosA;
    source->input.consts[25][2]=frac;
    source->input.consts[25][3]=gameTime;
    ++source->constVersions[25];
}

// The entity's material time against the source's: a change sets the game time back by it and the pass's stable
// vertex constants again. The Store's compare treats NaN as equal (je after ucomiss).
static void Store_UpdateEntityMaterialTime(const StoreCmdBufContext *context,float materialTime)
{
    GfxCmdBufSourceState *source=context->source;
    if(materialTime<source->materialTime||materialTime>source->materialTime){
        source->materialTime=materialTime;
        Store_SetGameTimeConst(source,source->sceneDef.floatTime-materialTime);
        Store_SetPassVertexShaderStableArgs(context);
    }
}

static void Store_SetPassPixelShaderStableArgs(const StoreCmdBufContext *context)
{
    const MaterialPass *pass=context->state->pass;
    if(pass->stableArgCount!=0){
        StoreCmdBufContext localCtx=*context;
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
}

static void Store_SetWorldIndexBuffer(GfxCmdBufState *state)
{
    ID3D11Buffer *worldIb=g_worldDraw->indexBuffer;
    if(state->prim.indexBuffer!=worldIb){
        state->prim.indexBuffer=worldIb;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned int,unsigned int),worldIb,57u,0u);  // IASetIndexBuffer
    }
}

// 140737520  gfx_d3d/rb_backend.cpp (CoDMPServer_PC R_DrawSurfsDepthOnly 00A5B740)
// The depth prepass and shadow map draw: every surface with the depth prepass material (opaque) or its own (alpha
// tested), the first pass of the info's technique type, by surface type. The Store inlines R_SetCustomCodeConstants,
// R_ChangeDepthHackNearClip, R_SetGameTime, R_SetPixelShader and R_DrawXModelSurfCheckBreak, keeps the drawSurf
// compare mask in one 64-bit value. Enhanced: P0108, a surface type above 10 is skipped.
void R_DrawSurfsDepthOnly(const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info)
{
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Store_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    RB_UI3D_SetShaderConstants(source,info->viewInfo!=nullptr?&info->viewInfo->rbUI3D:nullptr);
    const GfxDepthRangeType depthRange=source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL;
    Store_ResetDepthHackNearClip(source);
    GfxCmdBufState *const state=context->state;
    R_ChangeDepthRange(state,depthRange);
    source->materialTime=0.0f;  // P0125 (B0036): the time set next is the scene's, not the last entity's
    Store_SetGameTimeConst(source,source->sceneDef.floatTime);
    const unsigned long long *const drawSurfs=info->drawSurfs;
    unsigned int index=0;
    while(index!=info->drawSurfCount){
        unsigned long long drawSurf=drawSurfs[index];
        const unsigned int sortType=static_cast<unsigned int>(drawSurf>>56)&3u;
        if(sortType==2){
            ++index;
            continue;
        }
        unsigned long long mask=0x03f0000000000000ULL;
        const Material *material;
        const char *mode;
        if(sortType!=0){
            mask=0x03f00fff00000000ULL;
            material=rgp.sortedMaterials[(drawSurf>>32)&0xfffu];
            mode="ALPHA";
        }else{
            material=rgp.depthPrepassMaterial;
            mode="STD";
        }
        const unsigned char techType=info->baseTechType;
        const MaterialTechnique *technique=material->techniqueSet->techniques[techType];
        if(technique==nullptr){
            ++index;
            continue;
        }
        R_SetState(state,&material->stateBitsTable[material->stateBitsEntry[techType]]);
        const MaterialPass *pass=&technique->passArray[0];
        const MaterialPixelShader *pixelShader=pass->pixelShader;
        if(state->pixelShader!=pixelShader){  // PSSetShader (slot 9)
            T6_COM_CALL(state->prim.device,9,void(WINAPI *)(ID3D11DeviceContext *,ID3D11PixelShader *,void *,unsigned),
                        pixelShader?pixelShader->ps:nullptr,nullptr,0u);
            state->pixelShader=pixelShader;
        }
        state->material=material;
        state->technique=technique;
        state->pass=pass;
        R_SetPassShaderStableArguments(context,pass->stableArgCount,pass->args+pass->perObjArgCount+pass->perPrimArgCount);
        source=context->source;
        const GfxBackEndData *const data=source->input.data;
        StoreCmdBufContext localCtx;
        switch(static_cast<unsigned int>(drawSurf>>52)&0xfu){
        case 0:
        case 1:{
            PIXSetMarker(0xffffffffu,"SF_TRIANGLES - %s",mode);
            R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
            Store_SetWorldIndexBuffer(context->state);
            localCtx=*context;
            R_SetupPassPerObjectArgs(&localCtx);
            const unsigned long long key=drawSurf&mask;
            GfxCmdBufState *const drawState=context->state;
            for(;;){
                Store_SetPassPrimVertexShaderArgs(context);
                GfxTrianglesDrawStream stream;
                stream.primDrawSurfPos=&data->primDrawSurfsBuf[static_cast<unsigned int>(drawSurf&0xffffULL)*2u];
                localCtx=*context;
                stream.whiteTexture=reinterpret_cast<GfxTexture *>(localCtx.source);
                stream.sourceState=reinterpret_cast<GfxCmdBufSourceState *>(localCtx.state);
                stream.surfaces=store_world->dpvs.surfaces;
                R_DrawBspDrawSurfs(&stream,drawState);
                ++index;
                drawSurf=drawSurfs[index];
                if(index==info->drawSurfCount||(drawSurf&mask)!=key)
                    break;
            }
            break;
        }
        case 2:
        case 3:{
            PIXSetMarker(0xffffffffu,"SF_STATICMODEL_RIGID - %s",mode);
            Store_SetPassVertexShaderStableArgs(context);
            source=context->source;
            source->objectPlacement=&s_manualObjectPlacement;
            localCtx=*context;
            R_SetupPassPerObjectArgs(&localCtx);
            const unsigned long long key=drawSurf&mask;
            for(;;){
                localCtx=*context;
                R_DrawStaticModels(reinterpret_cast<const StoreStaticModelDrawSurfList *>(
                    &data->primDrawSurfsBuf[static_cast<unsigned int>(drawSurf&0xffffULL)*2u]),&localCtx,info);
                ++index;
                drawSurf=drawSurfs[index];
                if(index==info->drawSurfCount||(drawSurf&mask)!=key)
                    break;
            }
            break;
        }
        case 4:
            PIXSetMarker(0xffffffffu,"SF_STATICMODEL_RIGID - %s",mode);
            Store_SetPassPixelShaderStableArgs(context);
            source->objectPlacement=&s_manualObjectPlacement;
            localCtx=*context;
            R_DrawStaticModelDrawSurfNonOptimized(reinterpret_cast<const StoreStaticModelDrawSurfList *>(
                &data->primDrawSurfsBuf[static_cast<unsigned int>(drawSurf&0xffffULL)*2u]),&localCtx);
            ++index;
            break;
        case 5:{
            PIXSetMarker(0xffffffffu,"SF_BMODEL - %s",mode);
            Store_SetPassPixelShaderStableArgs(context);
            GfxCmdBufState *const drawState=context->state;
            Store_SetWorldIndexBuffer(drawState);
            localCtx=*context;
            R_SetupPassPerObjectArgs(&localCtx);
            const unsigned long long key=drawSurf&mask;
            for(;;){
                const BModelSurface *bSurf=reinterpret_cast<const BModelSurface *>(
                    &data->surfsBuffer[static_cast<unsigned int>(drawSurf&0xffffULL)*4u]);
                const StoreBspSurfNode *surface=bSurf->surf;
                localCtx=*context;
                // (the Store passes whatever rdx holds as the surface: R_SetBModelPlacement does not read it)
                R_SetBModelPlacement(&localCtx,surface,bSurf->placement);
                int worldDecl=4;
                if((drawState->technique->flags&8)!=0)
                    worldDecl=drawState->material->techniqueSet->worldVertFormat+4;
                drawState->prim.vertDeclType=worldDecl;
                R_UpdateVertexDecl(drawState);
                R_SetStreamsForBspSurface(&drawState->prim,&surface->tris);
                Store_SetPassPrimVertexShaderArgs(context);
                GfxDrawPrimArgs args;
                args.vertexCount=surface->tris.vertexCount;
                args.triCount=surface->tris.triCount;
                args.baseIndex=surface->tris.baseIndex;
                R_DrawIndexedPrimitive(context->state,&drawState->prim,&args);
                ++index;
                drawSurf=drawSurfs[index];
                if(index==info->drawSurfCount||(drawSurf&mask)!=key)
                    break;
            }
            break;
        }
        case 6:
        case 7:{
            PIXSetMarker(0xffffffffu,"SF_XMODEL_RIGID - %s",mode);
            source->objectPlacement=&s_manualObjectPlacement;
            if(info->cameraView!=0){
                const GfxModelSkinnedSurface *modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
                    &data->surfsBuffer[static_cast<unsigned int>(drawSurf&0xffffULL)*4u]);
                const unsigned short entIndex=modelSurf->info.gfxEntIndex;
                Store_UpdateEntityMaterialTime(context,entIndex!=0?data->gfxEnts[entIndex].materialTime:0.0f);
            }
            Store_SetPassPixelShaderStableArgs(context);
            localCtx=*context;
            R_SetupPassPerObjectArgs(&localCtx);
            localCtx=*context;
            const unsigned int remaining=info->drawSurfCount-index;
            if(info->cameraView!=0)
                index+=R_DrawXModelSurfCameraInternal(&drawSurfs[index],remaining,&localCtx,info);
            else
                index+=R_DrawXModelSurfInternal(&drawSurfs[index],remaining,&localCtx,info);
            break;
        }
        case 8:{
            const unsigned long long key=drawSurf&mask;
            context->state->prim.vertDeclType=1;
            R_UpdateVertexDecl(context->state);
            for(;;){
                const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
                    &data->surfsBuffer[static_cast<unsigned int>(drawSurf&0xffffULL)*4u]);
                if(info->cameraView!=0){
                    const unsigned short entIndex=modelSurf->surf.info.gfxEntIndex;
                    Store_UpdateEntityMaterialTime(context,entIndex!=0?data->gfxEnts[entIndex].materialTime:0.0f);
                    if((drawSurf&0x0300000000000000ULL)!=0)
                        mask|=0x1ff0000u;
                }
                Store_SetPassPixelShaderStableArgs(context);
                const int pieceCount=modelSurf->surf.skinnedCachedOffset>-16?1:-16-modelSurf->surf.skinnedCachedOffset;
                for(int piece=0;piece<pieceCount;++piece){
                    R_SetObjectPlacement(source,&modelSurf->pieces[piece].placement);
                    localCtx=*context;
                    R_SetupPassPerObjectArgs(&localCtx);
                    Store_SetPassPrimVertexShaderArgs(context);
                    source=context->source;
                    const StoreXSurface *xsurf=reinterpret_cast<const StoreXSurface *>(modelSurf->surf.xsurf);
                    localCtx=*context;
                    R_DrawXModelSkinnedUncached(&localCtx,xsurf,xsurf->verts,modelSurf->pieces[piece].baseIndex,
                        modelSurf->pieces[piece].triCount,modelSurf->pieces[piece].vertCount);
                }
                ++index;
                drawSurf=drawSurfs[index];
                if(index==info->drawSurfCount||(drawSurf&mask)!=key)
                    break;
            }
            break;
        }
        case 9:
        case 10:{
            PIXSetMarker(0xffffffffu,"SF_XMODEL_SKINNED - %s",mode);
            R_SetObjectPlacement(source,&source->skinnedPlacement);
            const GfxBackEndData *skinData=source->input.data;
            const GfxModelSkinnedSurface *modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
                &skinData->surfsBuffer[static_cast<unsigned int>(drawSurf&0xffffULL)*4u]);
            const unsigned short firstEntIndex=modelSurf->info.gfxEntIndex;
            float materialTime=0.0f;
            unsigned long long drawMask=mask;
            if(info->cameraView!=0){
                if(firstEntIndex!=0)
                    materialTime=skinData->gfxEnts[firstEntIndex].materialTime;
                Store_UpdateEntityMaterialTime(context,materialTime);
                if(sortType!=0)
                    drawMask|=0x1ff0000u;
            }
            Store_SetPassPixelShaderStableArgs(context);
            unsigned int materialTimeBits;
            __builtin_memcpy(&materialTimeBits,&materialTime,sizeof(materialTimeBits));
            const unsigned long long key=drawMask&drawSurf;
            for(;;){
                Store_SetPassPrimVertexShaderArgs(context);
                localCtx=*context;
                R_SetupPassPerObjectArgs(&localCtx);
                localCtx=*context;
                R_DrawXModelSkinnedModelSurf(&localCtx,modelSurf);
                ++index;
                if(index==info->drawSurfCount)
                    break;
                const unsigned long long next=drawSurfs[index];
                if((drawMask&next)!=key)
                    break;
                if(info->cameraView!=0){
                    // R_DrawXModelSurfCheckBreak, inlined: the surface just drawn's entity, not the next one's
                    const unsigned short entIndex=modelSurf->info.gfxEntIndex;
                    if(entIndex!=firstEntIndex){
                        unsigned int changed;
                        if(entIndex!=0){
                            const GfxEntity *ent=&data->gfxEnts[entIndex];
                            unsigned int entTimeBits;
                            __builtin_memcpy(&entTimeBits,&ent->materialTime,sizeof(entTimeBits));
                            unsigned int burnBits;
                            __builtin_memcpy(&burnBits,&ent->destructibleBurnAmount,sizeof(burnBits));
                            changed=(ent->renderFxFlags&0x40000000u)|(materialTimeBits^entTimeBits)|burnBits;
                        }else{
                            changed=materialTimeBits;
                        }
                        if(changed!=0)
                            break;
                    }
                }
                modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
                    &context->source->input.data->surfsBuffer[static_cast<unsigned int>(next&0xffffULL)*4u]);
            }
            break;
        }
        default:  // P0108 (B0085): no such surface type; the original never got past it
            ++index;
            break;
        }
    }
}

// 14072AF10, ZM 140728AC0  gfx_d3d/rb_backend.cpp. Enhanced: P0115.
void R_HW_ForceSamplerState(ID3D11DeviceContext *device,unsigned int samplerIndex,unsigned int samplerState) {
    ID3D11SamplerState **slot=&s_samplerStates[samplerState];
    if(*slot==nullptr) {
        // P0115 (B0117): the table has a row of 6 filters for each of the 3 qualities. The sampler state's filter has 8
        // values: past the last row there is only the stack, so the last entry stands for those, as in the Vulkan renderer
        int quality=Dvar_GetInt(r_texFilterQuality);
        if(quality<0||quality>2){
            quality=2;
        }
        unsigned int filter=((samplerState>>4)&1u)+((samplerState&7u)+static_cast<unsigned>(quality)*6u)*2u;
        if(filter>35u){
            filter=35u;
        }
        D3D11_SAMPLER_DESC desc={};
        desc.Filter=s_samplerFilterTable[filter];
        desc.AddressU=s_samplerAddressTable[(samplerState>>5)&1u];
        desc.AddressV=s_samplerAddressTable[(samplerState>>6)&1u];
        desc.AddressW=s_samplerAddressTable[(samplerState>>7)&1u];
        desc.MipLODBias=0.0f;
        desc.MaxAnisotropy=1u<<(static_cast<unsigned>(quality)&0x1fu);
        desc.ComparisonFunc=5;   // D3D11_COMPARISON_GREATER (unused without a comparison filter)
        desc.MinLOD=-3.402823466e+38f;
        desc.MaxLOD=3.402823466e+38f;
        do {  // ID3D11Device::CreateSamplerState (slot 23)
            T6_COM_CALL(DX(device),23,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_SAMPLER_DESC *,ID3D11SamplerState **),&desc,slot);
        } while(alwaysfails);
    }
    T6_COM_CALL(device,10,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11SamplerState *const *),samplerIndex,1u,slot);
}
#endif  // !T6_EXPLICIT
#endif
