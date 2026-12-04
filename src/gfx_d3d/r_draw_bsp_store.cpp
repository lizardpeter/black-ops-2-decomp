// gfx_d3d/r_draw_bsp.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_draw_bsp.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140776890  gfx_d3d/r_draw_bsp.cpp:346 (CoDMPServer_PC 00AA6190)
// Original Store MP 140776890, ZM 1407743D0, SP 140617FF0 (R_SetDoubleStreamSource inlined).
void R_SetStreamsForBspSurface(GfxCmdBufPrimState *state,const srfTriangles_t *tris) {
    const int declType=state->vertDeclType;
    const unsigned stride1=s_vertexDataStride1[declType];
    const unsigned stride0=s_vertexDataStride0[declType];
    const unsigned offset0=static_cast<unsigned>(tris->vertexDataOffset0);
    if(stride1==0) {
        Store_SetStreamSource(state,g_worldDraw->vd0.vb,offset0,stride0);
        return;
    }
    const unsigned offset1=static_cast<unsigned>(tris->vertexDataOffset1);
    ID3D11Buffer *vb0=g_worldDraw->vd0.vb;
    ID3D11Buffer *vb1=g_worldDraw->vd1.vb;
    int first=-1,last=-1;
    if(state->streams.vbs[0]!=vb0 || state->streams.offsets[0]!=offset0 || state->streams.strides[0]!=stride0) {
        state->streams.vbs[0]=vb0;
        state->streams.offsets[0]=offset0;
        state->streams.strides[0]=stride0;
        first=last=0;
    }
    if(state->streams.vbs[1]!=vb1 || state->streams.offsets[1]!=offset1 || state->streams.strides[1]!=stride1) {
        state->streams.vbs[1]=vb1;
        state->streams.offsets[1]=offset1;
        state->streams.strides[1]=stride1;
        if(first<0) first=1;
        last=1;
    }
    ClearStreams(state,2,first,last);
    FlushStreams(state,first,last);
}

// 1407751B0  gfx_d3d/r_draw_bsp.cpp:851 (CoDMPServer_PC 00AA6750)
// Original Store MP 1407751B0, ZM 140772CF0, SP 140616910.
void R_DrawTriangles(const StoreCmdBufContext *context,const StoreBspSurface *surface,const StoreBspTriRange *range) {
    GfxCmdBufState *state=context->state;
    GfxDrawPrimArgs args{range->vertexCount,range->triCount,range->baseIndex};
    if(state->prim.indexBuffer!=surface->ib) {  // IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=surface->ib;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                    surface->ib,0x39u,0u);
    }
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    Store_SetStreamSource(&state->prim,surface->vb,0u,0x20u);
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

// 1407769C0  gfx_d3d/r_draw_bsp.cpp:950 (CoDMPServer_PC 00AA69A0)
// Original Store MP 1407769C0, ZM 140774500, SP 140618120.
void R_DrawBspDrawSurfsLit(GfxTrianglesDrawStream *drawStream,GfxCmdBufState *state)
{
    const unsigned int useProbe=drawStream->customSamplerFlags&1u;
    const unsigned int useLmap=drawStream->customSamplerFlags&2u;
    const GfxTexture *curProbeTex=drawStream->reflectionProbeTexture;
    const GfxTexture *curLmapTex=drawStream->lightmapSecondaryTexture;
    const GfxTexture *probeTextures=g_worldDraw->reflectionProbeTextures;
    ID3D11DeviceContext *device=state->prim.device;
    const StoreBspSurfNode *prevSurf=nullptr;
    unsigned int curBaseIndex=0;
    unsigned int mergedTriCount=0;
    unsigned short curVertexCount=0;
    unsigned int curVbOffset0=0xffffffffu;
    unsigned int curProbeIdx=0xffu;
    unsigned int curLmapIdx=0x1fu;
    for(;;){
        const unsigned int *pos=drawStream->primDrawSurfPos;
        const unsigned int count=*pos;
        const unsigned short *list=reinterpret_cast<const unsigned short *>(pos+2);
        drawStream->surfCount=count;
        drawStream->primDrawSurfPos=reinterpret_cast<const unsigned int *>(list);
        if(count==0) break;
        drawStream->surfList=list;
        drawStream->primDrawSurfPos=reinterpret_cast<const unsigned int *>(list)+((count+1u)>>1)*2u;
        for(unsigned i=0;i<count;++i){
            const StoreBspSurfNode *surf=&drawStream->surfaces[list[i]];
            const unsigned int probeDiff=curProbeIdx-surf->reflectionProbeIndex;
            const unsigned int lmapDiff=curLmapIdx-surf->lightmapIndex;
            const unsigned int vbDiff=static_cast<unsigned int>(surf->tris.vertexDataOffset0)-curVbOffset0;
            const unsigned int idxDiff=static_cast<unsigned int>(surf->tris.baseIndex)-(curBaseIndex+mergedTriCount*3u);
            if((probeDiff|lmapDiff|vbDiff|idxDiff)!=0){
                if(prevSurf!=nullptr){
                    GfxDrawPrimArgs args{curVertexCount,static_cast<int>(mergedTriCount),static_cast<int>(curBaseIndex)};
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                }
                curBaseIndex=static_cast<unsigned int>(surf->tris.baseIndex);
                curVertexCount=surf->tris.vertexCount;
                mergedTriCount=0;
                prevSurf=surf;
                if(vbDiff!=0){
                    curVbOffset0=static_cast<unsigned int>(surf->tris.vertexDataOffset0);
                    unsigned int declType=4;
                    if((state->technique->flags&8)!=0)
                        declType=static_cast<unsigned int>(state->material->techniqueSet->worldVertFormat)+4u;
                    state->prim.vertDeclType=static_cast<int>(declType);
                    R_UpdateVertexDecl(state);
                    R_SetStreamsForBspSurface(&state->prim,&surf->tris);
                }
            }
            if((probeDiff|lmapDiff)!=0){
                if(useProbe!=0){
                    curProbeIdx=surf->reflectionProbeIndex;
                    const GfxTexture *probeTex=&probeTextures[curProbeIdx];
                    if(curProbeTex!=probeTex){
                        curProbeTex=probeTex;
                        T6_COM_CALL(device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,const GfxTexture *),
                                    15u,1u,probeTex);
                        const GfxReflectionProbe &probe=g_worldDraw->reflectionProbes[curProbeIdx];
                        memcpy(state->prim.constants[3]+0x80,&probe.lightingSH,0x30);
                        state->prim.constantsDirty[3]=true;
                    }
                }
                curLmapIdx=surf->lightmapIndex;
                if(curLmapIdx!=0x1fu && useLmap!=0){
                    const GfxTexture *lmapTex=&g_worldDraw->lightmapSecondaryTextures[curLmapIdx];
                    if(curLmapTex!=lmapTex){
                        curLmapTex=lmapTex;
                        T6_COM_CALL(device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,const GfxTexture *),
                                    13u,1u,lmapTex);
                    }
                }
            }
            mergedTriCount+=surf->tris.triCount;
        }
    }
    if(prevSurf!=nullptr){
        GfxDrawPrimArgs args{curVertexCount,static_cast<int>(mergedTriCount),static_cast<int>(curBaseIndex)};
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    drawStream->reflectionProbeTexture=curProbeTex;
    drawStream->lightmapSecondaryTexture=curLmapTex;
}

// 140776D00  gfx_d3d/r_draw_bsp.cpp:985 (CoDMPServer_PC 00AA6A40)
// Original Store MP 140776D00, ZM 140774840, SP 140618460.
void R_DrawBspDrawSurfs(GfxTrianglesDrawStream *drawStream,GfxCmdBufState *state)
{
    const StoreBspSurfNode *prevSurf=nullptr;
    unsigned int curBaseIndex=0;
    unsigned int mergedTriCount=0;
    unsigned short curVertexCount=0;
    unsigned int curVbOffset0=0xffffffffu;
    for(;;){
        const unsigned int *pos=drawStream->primDrawSurfPos;
        const unsigned int count=*pos;
        const unsigned short *list=reinterpret_cast<const unsigned short *>(pos+2);
        drawStream->surfCount=count;
        drawStream->primDrawSurfPos=reinterpret_cast<const unsigned int *>(list);
        if(count==0) break;
        drawStream->surfList=list;
        drawStream->primDrawSurfPos=reinterpret_cast<const unsigned int *>(list)+((count+1u)>>1)*2u;
        for(unsigned i=0;i<count;++i){
            const StoreBspSurfNode *surf=&drawStream->surfaces[list[i]];
            const unsigned int vbDiff=static_cast<unsigned int>(surf->tris.vertexDataOffset0)-curVbOffset0;
            const unsigned int idxDiff=static_cast<unsigned int>(surf->tris.baseIndex)-(curBaseIndex+mergedTriCount*3u);
            if((vbDiff|idxDiff)!=0){
                if(prevSurf!=nullptr){
                    GfxDrawPrimArgs args{curVertexCount,static_cast<int>(mergedTriCount),static_cast<int>(curBaseIndex)};
                    R_DrawIndexedPrimitive(state,&state->prim,&args);
                }
                curBaseIndex=static_cast<unsigned int>(surf->tris.baseIndex);
                curVertexCount=surf->tris.vertexCount;
                mergedTriCount=0;
                prevSurf=surf;
                if(vbDiff!=0){
                    curVbOffset0=static_cast<unsigned int>(surf->tris.vertexDataOffset0);
                    unsigned int declType=4;
                    if((state->technique->flags&8)!=0)
                        declType=static_cast<unsigned int>(state->material->techniqueSet->worldVertFormat)+4u;
                    state->prim.vertDeclType=static_cast<int>(declType);
                    R_UpdateVertexDecl(state);
                    R_SetStreamsForBspSurface(&state->prim,&surf->tris);
                }
            }
            mergedTriCount+=surf->tris.triCount;
        }
    }
    if(prevSurf!=nullptr){
        GfxDrawPrimArgs args{curVertexCount,static_cast<int>(mergedTriCount),static_cast<int>(curBaseIndex)};
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}
#endif
