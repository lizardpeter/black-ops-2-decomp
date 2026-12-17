// gfx_d3d/rb_backend.cpp, Store build, enhanced (both renderers): drawing UI quads with a replacement image.
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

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

#endif
