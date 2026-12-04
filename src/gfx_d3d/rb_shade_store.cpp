// gfx_d3d/rb_shade.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/rb_shade.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14073D610  gfx_d3d/rb_shade.cpp:371 (CoDMPServer_PC 00A65060)
// Original Store MP 14073D610, ZM 14073B140, SP 1405DFF80 (server RB_SetTessTechnique 00A65060 with RB_BeginSurface 00A64D20 inlined).
void RB_SetTessTechnique(const Material *material,unsigned char techType){
    if(gfxCmdBufState.material==material && gfxCmdBufState.techType==techType)
        return;
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    tess.primType=4;
    tess.firstVertex=0;
    tess.lastVertex=0;
    gfxCmdBufState.prim.vertDeclType=0;
    gfxCmdBufState.material=material;
    gfxCmdBufState.techType=techType;
    gfxCmdBufState.technique=material->techniqueSet->techniques[techType];
}

// 14073D680  gfx_d3d/rb_shade.cpp:643 (CoDMPServer_PC 00A64FD0)
// Original Store MP 14073D680, ZM 14073B1B0, SP 1405DFFF0 (server RB_EndTessSurface 00A64FD0 with RB_DrawTessSurface 00A64E80 and R_DrawTessTechnique 00A64AF0 inlined).
void RB_EndTessSurface(){
    if(gfxCmdBufSourceState.viewportIsDirty){
        Store_FlushViewportToHardware(&gfxCmdBufSourceState,&gfxCmdBufState);
        if(!gfxCmdBufSourceState.scissorEnabled){
            if(gfxCmdBufState.scissorEnabled!=0){
                const unsigned char rtId=gfxCmdBufState.renderTargetId;
                ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
                gfxCmdBufState.scissorEnabled=0;
                D3D11RectLocal r;
                r.left=0;
                r.top=0;
                r.right=store_renderTargets[rtId].width;
                r.bottom=store_renderTargets[rtId].height;
                T6_COM_CALL(dev,45,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,const D3D11RectLocal *),1u,&r);
            }
        } else {
            GfxViewport sc=gfxCmdBufSourceState.scissorViewport;
            if(sc.x<0){
                int w=sc.width+sc.x;
                sc.x=0;
                if(w<=0) w=0;
                sc.width=w;
            }
            if(sc.y<0){
                int h=sc.height+sc.y;
                sc.y=0;
                if(h<=0) h=0;
                sc.height=h;
            }
            const unsigned char rtId=gfxCmdBufState.renderTargetId;
            const int rtW=store_renderTargets[rtId].width;
            if(sc.x>rtW){
                sc.x=rtW;
                sc.width=0;
            }
            if(sc.x+sc.width>rtW)
                sc.width=rtW-sc.x;
            const int rtH=store_renderTargets[rtId].height;
            if(sc.y>rtH){
                sc.y=rtH;
                sc.height=0;
            }
            if(sc.y+sc.height>rtH)
                sc.height=rtH-sc.y;
            if(gfxCmdBufState.scissorEnabled==0 || sc.x!=gfxCmdBufState.scissor.x || sc.y!=gfxCmdBufState.scissor.y || sc.width!=gfxCmdBufState.scissor.width || sc.height!=gfxCmdBufState.scissor.height){
                gfxCmdBufState.scissor=sc;
                gfxCmdBufState.scissorEnabled=1;
                D3D11RectLocal r;
                r.left=sc.x;
                r.top=sc.y;
                r.right=sc.x+sc.width;
                r.bottom=sc.y+sc.height;
                ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
                T6_COM_CALL(dev,45,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,const D3D11RectLocal *),1u,&r);
            }
        }
    }
    GfxDrawPrimArgs args;
    args.vertexCount=tess.vertexCount;
    args.triCount=tess.indexCount/3;
    args.baseIndex=R_SetIndexDataIndexCount(&gfxCmdBufState,tess.indices,tess.indexCount);
    const StoreCmdBufContext ctx=gfxCmdBufContext;
    GfxCmdBufState *state=ctx.state;
    const MaterialTechnique *tech=state->technique;
    GfxVertexBufferState *vb=GfxBackEndData_dynamicVertexBuffer(state->backEndData);
    const int vertexOffset=Store_SetVertexData(state,tess.verts,tess.vertexCount);
    for(unsigned int passIndex=0;passIndex<tech->passCount;++passIndex){
        StoreCmdBufContext localCtx=ctx;
        R_SetupPass(&localCtx,passIndex);
        R_UpdateVertexDecl(state);
        const MaterialPass *pass=state->pass;
        if(pass->stableArgCount!=0){
            localCtx=ctx;
            R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
        }
        Store_SetStreamSource(&state->prim,vb->buffer,static_cast<unsigned int>(vertexOffset),0x20u);
        localCtx=ctx;
        R_SetupPassPerObjectArgs(&localCtx);
        localCtx=ctx;
        Store_SetPassPrimVertexShaderArgs(&localCtx);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    tess.indexCount=0;
    tess.vertexCount=0;
}

// 14073D540  gfx_d3d/rb_shade.cpp (not in the server under this name; file inferred: the server's R_SetStreamSource (00A646A0, rb_shade.cpp:1821))
// Original Store MP 14073D540, ZM 14073B070, SP 1405DFEB0: the server's R_SetStreamSource (00A646A0) for stream 0,
// clearing streams 1 and 2.
void Store_SetStreamSource(GfxCmdBufPrimState *state,ID3D11Buffer *buffer,unsigned int vertexOffset,unsigned int stride) {
    int first=-1,last=-1;
    if(state->streams.vbs[0]!=buffer || state->streams.offsets[0]!=vertexOffset || state->streams.strides[0]!=stride) {
        state->streams.vbs[0]=buffer;
        state->streams.offsets[0]=vertexOffset;
        state->streams.strides[0]=stride;
        first=last=0;
    }
    ClearStreams(state,1,first,last);
    FlushStreams(state,first,last);
}
#endif
