// gfx_d3d/rb_backend.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14072AF10  gfx_d3d/rb_backend.cpp:317 (CoDMPServer_PC 00A4FDB0)
// Original Store MP 14072AF10, ZM 140728AC0, SP 1405CBFE0: creates the sampler state on first use, then
// PSSetSamplers (slot 10).
void R_HW_ForceSamplerState(ID3D11DeviceContext *device,unsigned int samplerIndex,unsigned int samplerState) {
    ID3D11SamplerState **slot=&s_samplerStates[samplerState];
    if(*slot==nullptr) {
        const int quality=Dvar_GetInt(r_texFilterQuality);
        D3D11_SAMPLER_DESC desc={};
        // the filter field is not checked against the table (bugs.tsv B0117)
        desc.Filter=s_samplerFilterTable[((samplerState>>4)&1u)+((samplerState&7u)+static_cast<unsigned>(quality)*6u)*2u];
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

// 14072B3E0  gfx_d3d/rb_backend.cpp:361 (CoDMPServer_PC 00A50150)
// Original Store MP 14072B3E0, ZM 140728F90, SP 1405CC4B0 (server RB_SetIdentity 00A50150).
void RB_SetIdentity(){
    if(gfxCmdBufSourceState.viewMode==VIEW_MODE_IDENTITY)
        return;
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    gfxCmdBufSourceState.viewMode=VIEW_MODE_IDENTITY;
    memcpy(&gfxCmdBufSourceState.viewParms,&g_identityViewParms,sizeof(GfxViewParms));
    gfxCmdBufSourceState.eyeOffset[0]=0.0f;
    gfxCmdBufSourceState.eyeOffset[1]=0.0f;
    gfxCmdBufSourceState.eyeOffset[2]=0.0f;
    gfxCmdBufSourceState.eyeOffset[3]=1.0f;
    Store_ResetWorldMatrix(&gfxCmdBufSourceState);
}

// 14072B540  gfx_d3d/rb_backend.cpp:560 (CoDMPServer_PC 00A50220)
// Original Store MP 14072B540, ZM 1407290F0, SP 1405CC610 (server RB_DrawFullSceneTri 00A50220).
void RB_DrawFullSceneTri(const Material *material){
    RB_SetTessTechnique(material,2);
    Store_EnsureTessSpace(3,3);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    const int idx=tess.indexCount;
    tess.indices[idx+0]=base;
    tess.indices[idx+1]=static_cast<unsigned short>(base+1);
    tess.indices[idx+2]=static_cast<unsigned short>(base+2);

    GfxVertex *v0=&tess.verts[tess.vertexCount];
    v0->xyzw[0]=0.0f;
    v0->xyzw[1]=0.0f;
    v0->xyzw[2]=0.0f;
    v0->xyzw[3]=1.0f;
    v0->normal=0x3ffe7f7fu;
    v0->color=0xffffffffu;
    v0->texCoord[0]=0.0f;
    v0->texCoord[1]=0.0f;

    GfxVertex *v1=&tess.verts[tess.vertexCount+1];
    const float w2=static_cast<float>(store_renderTargets[8].width)+static_cast<float>(store_renderTargets[8].width);
    v1->xyzw[0]=w2;
    v1->xyzw[1]=0.0f;
    v1->xyzw[2]=0.0f;
    v1->xyzw[3]=1.0f;
    v1->normal=0x3ffe7f7fu;
    v1->color=0xffffffffu;
    v1->texCoord[0]=2.0f;
    v1->texCoord[1]=0.0f;

    GfxVertex *v2=&tess.verts[tess.vertexCount+2];
    const float h2=static_cast<float>(store_renderTargets[8].height)+static_cast<float>(store_renderTargets[8].height);
    v2->xyzw[0]=0.0f;
    v2->xyzw[1]=h2;
    v2->xyzw[2]=0.0f;
    v2->xyzw[3]=1.0f;
    v2->normal=0x3ffe7f7fu;
    v2->color=0xffffffffu;
    v2->texCoord[0]=0.0f;
    v2->texCoord[1]=2.0f;

    tess.indexCount+=3;
    tess.vertexCount+=3;
}

// 14072B6D0  gfx_d3d/rb_backend.cpp:730 (CoDMPServer_PC 00A50470)
// Original Store MP 14072B6D0, ZM 140729280, SP 1405CC7A0 (server RB_DrawSW4Quads 00A50470).
void RB_DrawSW4Quads(const Material *material,int quadCount){
    RB_SetTessTechnique(material,2);
    Store_EnsureTessSpace(quadCount*4,quadCount*6);
    for(int i=0;i<quadCount;++i){
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        const float fi=static_cast<float>(i);
        Store_EmitQuadIndices(base);
        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=fi; v0->xyzw[1]=0.0f; v0->xyzw[2]=0.0f; v0->xyzw[3]=1.0f;
        v0->normal=0x3ffe7f7fu; v0->color=0xffffffffu; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=fi; v1->xyzw[1]=0.0f; v1->xyzw[2]=0.0f; v1->xyzw[3]=1.0f;
        v1->normal=0x3ffe7f7fu; v1->color=0xffffffffu; v1->texCoord[0]=1.0f; v1->texCoord[1]=0.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=fi; v2->xyzw[1]=0.0f; v2->xyzw[2]=0.0f; v2->xyzw[3]=1.0f;
        v2->normal=0x3ffe7f7fu; v2->color=0xffffffffu; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=fi; v3->xyzw[1]=0.0f; v3->xyzw[2]=0.0f; v3->xyzw[3]=1.0f;
        v3->normal=0x3ffe7f7fu; v3->color=0xffffffffu; v3->texCoord[0]=0.0f; v3->texCoord[1]=1.0f;

        tess.vertexCount=vBase+4;
    }
    RB_EndTessSurface();
}

// 14072B8F0  gfx_d3d/rb_backend.cpp:752 (CoDMPServer_PC 00A50620)
// Original Store MP 14072B8F0, ZM 1407294A0, SP 1405CC9C0 (server RB_DrawStretchPic 00A50620).
void RB_DrawStretchPic(const Material *material,float x,float y,float w,float h,float s0,float t0,float s1,float t1,unsigned int color){
    RB_SetTessTechnique(material,2);
    if(tess.vertexCount+4>0xfffe || tess.indexCount+6>0x100000){
        RB_EndTessSurface();
        const Material *curMat=gfxCmdBufState.material;
        const unsigned char curTech=gfxCmdBufState.techType;
        tess.firstVertex=0;
        tess.lastVertex=0;
        gfxCmdBufState.prim.vertDeclType=0;
        gfxCmdBufState.technique=curMat->techniqueSet->techniques[curTech];
    }
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.indices[tess.indexCount]=static_cast<unsigned short>(base+3);
    tess.indices[tess.indexCount+1]=base;
    tess.indices[tess.indexCount+2]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+3]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+4]=base;
    tess.indices[tess.indexCount+5]=static_cast<unsigned short>(base+1);
    tess.indexCount+=6;
    const float x1=x+w;
    const float y1=y+h;
    GfxVertex *v0=&tess.verts[tess.vertexCount];
    v0->xyzw[0]=x;
    v0->xyzw[1]=y;
    v0->xyzw[2]=0.0f;
    v0->xyzw[3]=1.0f;
    v0->color=color;
    v0->texCoord[0]=s0;
    v0->texCoord[1]=t0;
    v0->normal=0x3ffe7f7fu;
    GfxVertex *v1=&tess.verts[tess.vertexCount+1];
    v1->xyzw[0]=x1;
    v1->xyzw[1]=y;
    v1->xyzw[2]=0.0f;
    v1->xyzw[3]=1.0f;
    v1->color=color;
    v1->texCoord[0]=s1;
    v1->texCoord[1]=t0;
    v1->normal=0x3ffe7f7fu;
    GfxVertex *v2=&tess.verts[tess.vertexCount+2];
    v2->xyzw[0]=x1;
    v2->xyzw[1]=y1;
    v2->xyzw[2]=0.0f;
    v2->xyzw[3]=1.0f;
    v2->color=color;
    v2->texCoord[0]=s1;
    v2->texCoord[1]=t1;
    v2->normal=0x3ffe7f7fu;
    GfxVertex *v3=&tess.verts[tess.vertexCount+3];
    v3->xyzw[0]=x;
    v3->xyzw[1]=y1;
    v3->xyzw[2]=0.0f;
    v3->xyzw[3]=1.0f;
    v3->color=color;
    v3->texCoord[0]=s0;
    v3->texCoord[1]=t1;
    v3->normal=0x3ffe7f7fu;
    tess.vertexCount+=4;
}

// 14072BB40  gfx_d3d/rb_backend.cpp:772 (CoDMPServer_PC 00A507F0)
// Original Store MP 14072BB40, ZM 1407296F0, SP 1405CCC10 (server RB_DrawStretchPicW 00A507F0).
void RB_DrawStretchPicW(const Material *material,float x,float y,float w0,float w,float h,float s0,float t0,float s1,float t1,unsigned int color){
    RB_SetTessTechnique(material,2);
    if(tess.vertexCount+4>0xfffe || tess.indexCount+6>0x100000){
        RB_EndTessSurface();
        const Material *curMat=gfxCmdBufState.material;
        const unsigned char curTech=gfxCmdBufState.techType;
        tess.firstVertex=0;
        tess.lastVertex=0;
        gfxCmdBufState.prim.vertDeclType=0;
        gfxCmdBufState.technique=curMat->techniqueSet->techniques[curTech];
    }
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.indices[tess.indexCount]=static_cast<unsigned short>(base+3);
    tess.indices[tess.indexCount+1]=base;
    tess.indices[tess.indexCount+2]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+3]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+4]=base;
    tess.indices[tess.indexCount+5]=static_cast<unsigned short>(base+1);
    tess.indexCount+=6;
    const float x1=x+w;
    const float y1=y+h;
    GfxVertex *v0=&tess.verts[tess.vertexCount];
    v0->xyzw[0]=x;
    v0->xyzw[1]=y;
    v0->xyzw[2]=0.0f;
    v0->xyzw[3]=w0;
    v0->color=color;
    v0->texCoord[0]=s0;
    v0->texCoord[1]=t0;
    v0->normal=0x3ffe7f7fu;
    GfxVertex *v1=&tess.verts[tess.vertexCount+1];
    v1->xyzw[0]=x1;
    v1->xyzw[1]=y;
    v1->xyzw[2]=0.0f;
    v1->xyzw[3]=w0;
    v1->color=color;
    v1->texCoord[0]=s1;
    v1->texCoord[1]=t0;
    v1->normal=0x3ffe7f7fu;
    GfxVertex *v2=&tess.verts[tess.vertexCount+2];
    v2->xyzw[0]=x1;
    v2->xyzw[1]=y1;
    v2->xyzw[2]=0.0f;
    v2->xyzw[3]=w0;
    v2->color=color;
    v2->texCoord[0]=s1;
    v2->texCoord[1]=t1;
    v2->normal=0x3ffe7f7fu;
    GfxVertex *v3=&tess.verts[tess.vertexCount+3];
    v3->xyzw[0]=x;
    v3->xyzw[1]=y1;
    v3->xyzw[2]=0.0f;
    v3->xyzw[3]=w0;
    v3->color=color;
    v3->texCoord[0]=s0;
    v3->texCoord[1]=t1;
    v3->normal=0x3ffe7f7fu;
    tess.vertexCount+=4;
}

// 14072BD90  gfx_d3d/rb_backend.cpp:814 (CoDMPServer_PC 00A50B90)
// Original Store MP 14072BD90, ZM 140729940, SP 1405CCE60 (server RB_DrawStretchPicFlipST 00A50B90).
void RB_DrawStretchPicFlipST(const Material *material,float x,float y,float w,float h,float s0,float t0,float s1,float t1,unsigned int color){
    RB_SetTessTechnique(material,2);
    if(tess.vertexCount+4>0xfffe || tess.indexCount+6>0x100000){
        RB_EndTessSurface();
        const Material *curMat=gfxCmdBufState.material;
        const unsigned char curTech=gfxCmdBufState.techType;
        tess.firstVertex=0;
        tess.lastVertex=0;
        gfxCmdBufState.prim.vertDeclType=0;
        gfxCmdBufState.technique=curMat->techniqueSet->techniques[curTech];
    }
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.indices[tess.indexCount]=static_cast<unsigned short>(base+3);
    tess.indices[tess.indexCount+1]=base;
    tess.indices[tess.indexCount+2]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+3]=static_cast<unsigned short>(base+2);
    tess.indices[tess.indexCount+4]=base;
    tess.indices[tess.indexCount+5]=static_cast<unsigned short>(base+1);
    tess.indexCount+=6;
    const float x1=x+w;
    const float y1=y+h;
    GfxVertex *v0=&tess.verts[tess.vertexCount];
    v0->xyzw[0]=x;
    v0->xyzw[1]=y;
    v0->xyzw[2]=0.0f;
    v0->xyzw[3]=1.0f;
    v0->color=color;
    v0->texCoord[0]=s0;
    v0->texCoord[1]=t0;
    v0->normal=0x3ffe7f7fu;
    GfxVertex *v1=&tess.verts[tess.vertexCount+1];
    v1->xyzw[0]=x1;
    v1->xyzw[1]=y;
    v1->xyzw[2]=0.0f;
    v1->xyzw[3]=1.0f;
    v1->color=color;
    v1->texCoord[0]=s0;
    v1->texCoord[1]=t1;
    v1->normal=0x3ffe7f7fu;
    GfxVertex *v2=&tess.verts[tess.vertexCount+2];
    v2->xyzw[0]=x1;
    v2->xyzw[1]=y1;
    v2->xyzw[2]=0.0f;
    v2->xyzw[3]=1.0f;
    v2->color=color;
    v2->texCoord[0]=s1;
    v2->texCoord[1]=t1;
    v2->normal=0x3ffe7f7fu;
    GfxVertex *v3=&tess.verts[tess.vertexCount+3];
    v3->xyzw[0]=x;
    v3->xyzw[1]=y1;
    v3->xyzw[2]=0.0f;
    v3->xyzw[3]=1.0f;
    v3->color=color;
    v3->texCoord[0]=s1;
    v3->texCoord[1]=t0;
    v3->normal=0x3ffe7f7fu;
    tess.vertexCount+=4;
}

// 14072BFE0  gfx_d3d/rb_backend.cpp:834 (CoDMPServer_PC 00A50D60)
// Original Store MP 14072BFE0, ZM 140729B90, SP 1405CD0B0 (server RB_DrawStretchPicRotate 00A50D60).
void RB_DrawStretchPicRotate(const Material *material,float x,float y,float w0,float width,float height,float s0,float t0,float s1,float t1,float sinAngle,float cosAngle,unsigned int color){
    RB_SetTessTechnique(material,2);
    Store_EnsureTessSpace(4,6);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    const float x1=x+width*cosAngle;
    const float y1=y+width*sinAngle;
    const float stepYx=-(height*sinAngle);
    const float stepYy=height*cosAngle;
    Store_EmitQuadIndices(base);
    tess.vertexCount+=4;

    GfxVertex *v=&tess.verts[base];
    v[0].xyzw[0]=x; v[0].xyzw[1]=y; v[0].xyzw[2]=0.0f; v[0].xyzw[3]=w0;
    v[0].normal=0x3ffe7f7fu; v[0].color=color; v[0].texCoord[0]=s0; v[0].texCoord[1]=t0;

    v[1].xyzw[0]=x1; v[1].xyzw[1]=y1; v[1].xyzw[2]=0.0f; v[1].xyzw[3]=w0;
    v[1].normal=0x3ffe7f7fu; v[1].color=color; v[1].texCoord[0]=s1; v[1].texCoord[1]=t0;

    v[2].xyzw[0]=x1+stepYx; v[2].xyzw[1]=y1+stepYy; v[2].xyzw[2]=0.0f; v[2].xyzw[3]=w0;
    v[2].normal=0x3ffe7f7fu; v[2].color=color; v[2].texCoord[0]=s1; v[2].texCoord[1]=t1;

    v[3].xyzw[0]=x+stepYx; v[3].xyzw[1]=y+stepYy; v[3].xyzw[2]=0.0f; v[3].xyzw[3]=w0;
    v[3].normal=0x3ffe7f7fu; v[3].color=color; v[3].texCoord[0]=s0; v[3].texCoord[1]=t1;
}

// 14072C290  gfx_d3d/rb_backend.cpp:916 (CoDMPServer_PC 00A50FD0)
// Original Store MP 14072C290, ZM 140729E40, SP 1405CD360 (server RB_DrawFullScreenColoredQuad 00A50FD0).
void RB_DrawFullScreenColoredQuad(const Material *material,float s0,float t0,float s1,float t1,unsigned int color){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    R_Set2D(&gfxCmdBufSourceState);
    RB_DrawStretchPic(material,0.0f,0.0f,static_cast<float>(gfxCmdBufSourceState.renderTargetWidth),static_cast<float>(gfxCmdBufSourceState.renderTargetHeight),s0,t0,s1,t1,color);
    RB_EndTessSurface();
}

// 14072C350  gfx_d3d/rb_backend.cpp:932 (CoDMPServer_PC 00A51070)
// Original Store MP 14072C350, ZM 140729F00, SP 1405CD420 (server RB_FullScreenColoredFilter 00A51070).
void RB_FullScreenColoredFilter(const Material *material,unsigned int color){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    R_Set2D(&gfxCmdBufSourceState);
    RB_DrawStretchPic(material,0.0f,0.0f,static_cast<float>(gfxCmdBufSourceState.renderTargetWidth),static_cast<float>(gfxCmdBufSourceState.renderTargetHeight),0.0f,0.0f,1.0f,1.0f,color);
    RB_EndTessSurface();
}

// 14072C3E0  gfx_d3d/rb_backend.cpp:938 (CoDMPServer_PC 00A51100)
// Original Store MP 14072C3E0, ZM 140729F90, SP 1405CD4B0 (server RB_FullScreenFilterWithFlag 00A51100).
void RB_FullScreenFilterWithFlag(const Material *material,unsigned char flag){
    float *c=gfxCmdBufSourceState.input.consts[85];
    if(c[0]!=0.0f || c[1]!=0.0f || c[2]!=1.0f || c[3]!=1.0f){
        c[0]=0.0f;
        c[1]=0.0f;
        c[2]=1.0f;
        c[3]=1.0f;
        ++gfxCmdBufSourceState.constVersions[85];
    }
    if((flag&4)!=0)
        RB_DrawFullScreenColoredQuad(material,0.0f,0.0f,1.0f,1.0f,0xffffffffu);
    else
        RB_FullScreenColoredFilter(material,0xffffffffu);
}

// 14072C470  gfx_d3d/rb_backend.cpp:974 (CoDMPServer_PC 00A5BF80)
// Original Store MP 14072C470, ZM 14072A020, SP 1405CD540 (server RB_Filter 00A5BF80).
void RB_Filter(const Material *material,const GfxViewInfo *viewInfo){
    if((viewInfo->sceneComposition.renderingMode&7u)!=0 || viewInfo->isRenderingFullScreen!=0){
        float *c=gfxCmdBufSourceState.input.consts[85];
        if(c[0]!=0.0f || c[1]!=0.0f || c[2]!=1.0f || c[3]!=1.0f){
            ++gfxCmdBufSourceState.constVersions[85];
            c[0]=0.0f;
            c[1]=0.0f;
            c[2]=1.0f;
            c[3]=1.0f;
        }
        RB_FullScreenColoredFilter(material,0xffffffffu);
    }else{
        RB_SplitScreenFilter(material,viewInfo);
    }
}

// 14072C4F0  gfx_d3d/rb_backend.cpp:1028 (CoDMPServer_PC 00A51340)
// Original Store MP 14072C4F0, ZM 14072A0A0, SP 1405CD5B0 (server RB_SplitScreenFilter 00A51340).
void RB_SplitScreenFilter(const Material *material,const GfxViewInfo *viewInfo){
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    R_Set2D(&gfxCmdBufSourceState);
    const float invW=1.0f/static_cast<float>(gfxCmdBufSourceState.renderTargetWidth);
    const float invH=1.0f/static_cast<float>(gfxCmdBufSourceState.renderTargetHeight);
    const float s0=static_cast<float>(viewInfo->displayViewport.x)*invW;
    const float t0=static_cast<float>(viewInfo->displayViewport.y)*invH;
    const float w=static_cast<float>(viewInfo->displayViewport.width);
    const float h=static_cast<float>(viewInfo->displayViewport.height);
    const float ds=invW*w;
    const float dt=invH*h;
    const float s1=s0+ds;
    const float t1=t0+dt;
    const float invDs=1.0f/ds;
    const float invDt=1.0f/dt;
    float *c=gfxCmdBufSourceState.input.consts[85];
    if(c[0]!=s0 || c[1]!=t0 || c[2]!=invDs || c[3]!=invDt){
        ++gfxCmdBufSourceState.constVersions[85];
        c[0]=s0;
        c[1]=t0;
        c[2]=invDs;
        c[3]=invDt;
    }
    RB_DrawStretchPic(material,0.0f,0.0f,w,h,s0,t0,s1,t1,0xffffffffu);
    RB_EndTessSurface();
}

// 14072C680  gfx_d3d/rb_backend.cpp:1444 (CoDMPServer_PC 00A514A0)
// Original Store MP 14072C680, ZM 14072A230, SP 1405CD740: resolves a multisampled target into the image, or copies
// a single-sampled one.
void R_Resolve(const StoreCmdBufContext *context,GfxImage *image) {
    void *srcResource=nullptr,*dstResource=nullptr;
    void *colorView=store_renderTargets[context->state->renderTargetId].colorView;
    T6_COM_CALL(colorView,7,void(WINAPI *)(void *,void **),&srcResource);   // ID3D11View::GetResource
    void *imageView=*reinterpret_cast<void **>(image);                      // the image's first field, its view
    T6_COM_CALL(imageView,7,void(WINAPI *)(void *,void **),&dstResource);
    colorView=store_renderTargets[context->state->renderTargetId].colorView;
    RenderTargetViewDesc desc={};
    T6_COM_CALL(colorView,8,void(WINAPI *)(void *,RenderTargetViewDesc *),&desc);  // ID3D11RenderTargetView::GetDesc
    ID3D11DeviceContext *device=context->state->prim.device;
    if(desc.ViewDimension==D3D11_RTV_DIMENSION_TEXTURE2DMS) {  // ResolveSubresource (slot 57)
        T6_COM_CALL(device,57,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned,void *,unsigned,unsigned),
                    dstResource,0,srcResource,0,desc.Format);
    } else {  // CopyResource (slot 47)
        T6_COM_CALL(device,47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dstResource,srcResource);
    }
    IUnknown_Release(dstResource);
    IUnknown_Release(srcResource);
}

// 14072C760  gfx_d3d/rb_backend.cpp:1574 (CoDMPServer_PC 00A516D0)
// Original Store MP 14072C760, ZM 14072A310, SP 1405CD820 (server R_ResolveFloatZ 00A516D0).
void R_ResolveFloatZ(const StoreCmdBufContext *context){
    GfxCmdBufSourceState *source=context->source;
    const StoreCmdBufContext localCtx=*context;
    source->viewportBehavior=1;
    source->renderTargetWidth=store_renderTargets[8].width;
    source->renderTargetHeight=store_renderTargets[8].height;
    R_SetRenderTarget(&localCtx,8);
    source->sceneViewport.x=0;
    source->sceneViewport.y=0;
    source->sceneViewport.width=source->renderTargetWidth;
    source->sceneViewport.height=source->renderTargetHeight;
    source->viewMode=VIEW_MODE_NONE;
    source->viewportIsDirty=true;
    R_Set2D(source);
    source->input.codeImages[18]=Image_GetProg(11);
    source->input.codeImageSamplerStates[18]=0x61;
    const unsigned int msType=DX(multiSampleType);
    if(msType==1){
        RB_DrawFullSceneTri(store_resolveFloatZ1);
    }else if(msType==2){
        RB_DrawFullSceneTri(store_resolveFloatZ2);
    }else if(msType==4){
        RB_DrawFullSceneTri(store_resolveFloatZ4);
    }else if(msType==8){
        RB_DrawFullSceneTri(store_resolveFloatZ8);
    }else if(msType==16){
        RB_DrawFullSceneTri(store_resolveFloatZ16);
    }
    RB_EndTessSurface();
    if(store_shaderImageSlotCount>0){
        GfxCmdBufState *state=context->state;
        for(unsigned int i=0;i<store_shaderImageSlotCount;++i){
            void *nullView=nullptr;
            state->samplerTexture[i]=nullptr;
            T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,void *const *),i,1,&nullView);
        }
    }
    source->input.codeImages[18]=store_renderTargets[8].image;
}

// 14072C8D0  gfx_d3d/rb_backend.cpp:1618 (CoDMPServer_PC 00A51880)
// Original Store MP 14072C8D0, ZM 14072A480, SP 1405CD990 (server RB_StretchPicCmd 00A51880).
void RB_StretchPicCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchPic *>(execState->cmd);
    RB_DrawStretchPicW(cmd->material,cmd->x,cmd->y,cmd->w0,cmd->w,cmd->h,cmd->s0,cmd->t0,cmd->s1,cmd->t1,cmd->color);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 14072C950  gfx_d3d/rb_backend.cpp:1636 (CoDMPServer_PC 00A51940)
// Original Store MP 14072C950, ZM 14072A500, SP 1405CDA10 (server RB_StretchPicCmdFlipST 00A51940).
void RB_StretchPicCmdFlipST(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchPic *>(execState->cmd);
    RB_DrawStretchPicFlipST(cmd->material,cmd->x,cmd->y,cmd->w,cmd->h,cmd->s0,cmd->t0,cmd->s1,cmd->t1,cmd->color);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 14072C9D0  gfx_d3d/rb_backend.cpp:1651 (CoDMPServer_PC 00A519D0)
// Original Store MP 14072C9D0, ZM 14072A580, SP 1405CDA90 (server RB_StretchPicRotateXYCmd 00A519D0).
void RB_StretchPicRotateXYCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchPicRotateXY *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    Store_EnsureTessSpace(4,6);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    Store_EmitQuadIndices(base);
    tess.vertexCount+=4;

    const float angle=cmd->rotation*0.017453292f;
    const float w=cmd->w;
    const float h=cmd->h;
    const float centerX=cmd->x+w*0.5f;
    const float centerY=cmd->y+h*0.5f;
    float sinA=0.0f,cosA=0.0f;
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
    const float s0=cmd->s0;
    const float t0=cmd->t0;
    const float s1=cmd->s1;
    const float t1=cmd->t1;
    const float w0=cmd->w0;
    const unsigned int color=cmd->color;

    const float halfWSin=(w*sinA)*0.5f;
    const float halfWCos=(w*cosA)*0.5f;
    const float halfHNegSin=(h*sinA)*-0.5f;
    const float halfHCos=(h*cosA)*0.5f;

    const float leftX=centerX-halfWCos;
    const float leftY=centerY-halfWSin;
    const float rightX=centerX+halfWCos;
    const float rightY=centerY+halfWSin;

    GfxVertex *v=&tess.verts[base];
    v[0].xyzw[0]=leftX-halfHNegSin;
    v[0].xyzw[1]=leftY-halfHCos;
    v[0].xyzw[2]=0.0f;
    v[0].xyzw[3]=w0;
    v[0].normal=0x3ffe7f7fu;
    v[0].color=color;
    v[0].texCoord[0]=s0;
    v[0].texCoord[1]=t0;

    v[1].xyzw[0]=rightX-halfHNegSin;
    v[1].xyzw[1]=rightY-halfHCos;
    v[1].xyzw[2]=0.0f;
    v[1].xyzw[3]=w0;
    v[1].normal=0x3ffe7f7fu;
    v[1].color=color;
    v[1].texCoord[0]=s1;
    v[1].texCoord[1]=t0;

    v[2].xyzw[0]=rightX+halfHNegSin;
    v[2].xyzw[1]=rightY+halfHCos;
    v[2].xyzw[2]=0.0f;
    v[2].xyzw[3]=w0;
    v[2].normal=0x3ffe7f7fu;
    v[2].color=color;
    v[2].texCoord[0]=s1;
    v[2].texCoord[1]=t1;

    v[3].xyzw[0]=leftX+halfHNegSin;
    v[3].xyzw[1]=leftY+halfHCos;
    v[3].xyzw[2]=0.0f;
    v[3].xyzw[3]=w0;
    v[3].normal=0x3ffe7f7fu;
    v[3].color=color;
    v[3].texCoord[0]=s0;
    v[3].texCoord[1]=t1;

    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// 14072CD30  gfx_d3d/rb_backend.cpp:1712 (CoDMPServer_PC 00A51D30)
// Original Store MP 14072CD30, ZM 14072A8E0, SP 1405CDDF0 (server RB_StretchPicRotateSTCmd 00A51D30).
void RB_StretchPicRotateSTCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchPicRotateST *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    Store_EnsureTessSpace(4,6);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    Store_EmitQuadIndices(base);
    tess.vertexCount+=4;

    const float angle=cmd->rotation*0.017453292f;
    float sinA=0.0f,cosA=0.0f;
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
    const float rSin=sinA*cmd->radiusST;
    const float rCos=cosA*cmd->radiusST;
    const float centerS=cmd->centerS;
    const float centerT=cmd->centerT;
    const float scaleS=cmd->scaleFinalS;
    const float scaleT=cmd->scaleFinalT;

    const float stepXS=rCos*scaleS;
    const float stepXT=scaleT*rSin;
    const float stepYS=scaleS*rSin;
    const float stepYT=rCos*scaleT;

    const float sLeft=centerS-stepXS;
    const float sRight=centerS+stepXS;
    const float tLeft=centerT-stepXT;
    const float tRight=centerT+stepXT;

    const unsigned int color=cmd->color;
    GfxVertex *v=&tess.verts[base];

    v[0].xyzw[0]=cmd->x;
    v[0].xyzw[1]=cmd->y;
    v[0].xyzw[2]=0.0f;
    v[0].xyzw[3]=1.0f;
    v[0].normal=0x3ffe7f7fu;
    v[0].color=color;
    v[0].texCoord[0]=sLeft+stepYS;
    v[0].texCoord[1]=tLeft-stepYT;

    v[1].xyzw[0]=cmd->x+cmd->w;
    v[1].xyzw[1]=cmd->y;
    v[1].xyzw[2]=0.0f;
    v[1].xyzw[3]=1.0f;
    v[1].normal=0x3ffe7f7fu;
    v[1].color=color;
    v[1].texCoord[0]=sRight+stepYS;
    v[1].texCoord[1]=tRight-stepYT;

    v[2].xyzw[0]=cmd->x+cmd->w;
    v[2].xyzw[1]=cmd->h+cmd->y;
    v[2].xyzw[2]=0.0f;
    v[2].xyzw[3]=1.0f;
    v[2].normal=0x3ffe7f7fu;
    v[2].color=color;
    v[2].texCoord[0]=sRight-stepYS;
    v[2].texCoord[1]=tRight+stepYT;

    v[3].xyzw[0]=cmd->x;
    v[3].xyzw[1]=cmd->h+cmd->y;
    v[3].xyzw[2]=0.0f;
    v[3].xyzw[3]=1.0f;
    v[3].normal=0x3ffe7f7fu;
    v[3].color=color;
    v[3].texCoord[0]=sLeft-stepYS;
    v[3].texCoord[1]=tLeft+stepYT;

    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// 14072D080  gfx_d3d/rb_backend.cpp:1764 (CoDMPServer_PC 00A52050)
// Original Store MP 14072D080, ZM 14072AC30, SP 1405CE140 (server RB_DrawQuadPicCmd 00A52050).
void RB_DrawQuadPicCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawQuadPic *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    Store_EnsureTessSpace(4,6);
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    Store_EmitQuadIndices(base);
    tess.vertexCount+=4;

    const float w=cmd->w;
    static const float s_quadST[4][2]={{0.0f,0.0f},{1.0f,0.0f},{1.0f,1.0f},{0.0f,1.0f}};
    GfxVertex *v=&tess.verts[base];
    for(int i=0;i<4;++i){
        v[i].xyzw[0]=cmd->verts[i][0];
        v[i].xyzw[1]=cmd->verts[i][1];
        v[i].xyzw[2]=0.0f;
        v[i].xyzw[3]=w;
        v[i].normal=0x3ffe7f7fu;
        v[i].color=cmd->color;
        v[i].texCoord[0]=s_quadST[i][0];
        v[i].texCoord[1]=s_quadST[i][1];
    }

    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// 14072D2B0  gfx_d3d/rb_backend.cpp:1798 (CoDMPServer_PC 00A52260)
// Original Store MP 14072D2B0, ZM 14072AE60, SP 1405CE370 (server RB_DrawQuadList2DCmd 00A52260).
void RB_DrawQuadList2DCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawQuadList2D *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    const int quadCount=cmd->quadCount;
    Store_EnsureTessSpace(quadCount*4,quadCount*6);
    unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.vertexCount+=quadCount*4;
    const auto *src=reinterpret_cast<const GfxQuadVertex *>(cmd+1);
    for(int q=0;q<quadCount;++q){
        Store_EmitQuadIndices(base);
        GfxVertex *v=&tess.verts[base];
        for(int i=0;i<4;++i){
            v[i].xyzw[0]=src[i].xy[0];
            v[i].xyzw[1]=src[i].xy[1];
            v[i].xyzw[2]=0.0f;
            v[i].xyzw[3]=1.0f;
            v[i].normal=0x3ffe7f7fu;
            v[i].color=src[i].color;
            v[i].texCoord[0]=src[i].st[0];
            v[i].texCoord[1]=src[i].st[1];
        }
        src+=4;
        base=static_cast<unsigned short>(base+4);
    }
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// 14072D570  gfx_d3d/rb_backend.cpp:1836 (CoDMPServer_PC 00A524D0)
// Original Store MP 14072D570, ZM 14072B120, SP 1405CE630 (server RB_SetUIStencilState 00A524D0 with R_HW_SetBlendState 00A90F40 inlined).
void RB_SetUIStencilState(bool stencilWrite,unsigned char stencilIndex,unsigned int *origStateBits){
    const Material *mat=gfxCmdBufState.material;
    const unsigned char stateMapIdx=mat->stateBitsEntry[gfxCmdBufState.techType];
    const GfxStateBits *sb=&mat->stateBitsTable[stateMapIdx];
    unsigned int bits0=sb->loadBits[0];
    unsigned int bits1=sb->loadBits[1];
    origStateBits[0]=bits0;
    origStateBits[1]=bits1;
    if(stencilWrite){
        bits1=(bits1&0x3fu)|0xe92e92c0u;
        bits0&=0xe7ffffffu;
        origStateBits[1]=bits1;
        origStateBits[0]=bits0;

        ID3D11DeviceContext *device=gfxCmdBufState.prim.device;
        auto *head=static_cast<StoreBlendStateNode *>(s_blendStates.head);
        StoreBlendStateNode *cand=head;
        for(StoreBlendStateNode *cur=head->parent;!cur->nil;){
            if(cur->key>=bits0){
                cand=cur;
                cur=cur->left;
            }else{
                cur=cur->right;
            }
        }
        ID3D11BlendState *bs=nullptr;
        if(!cand->nil && bits0>=cand->key && cand!=head){
            bs=cand->value;
        }else{
            bs=R_HW_CreateBlendState(bits0);
            auto *insHead=static_cast<StoreBlendStateNode *>(s_blendStates.head);
            StoreBlendStateNode *match=insHead;
            StoreTreeInsertPos pos={insHead->parent,0,0};
            for(StoreBlendStateNode *cur=insHead->parent;!cur->nil;){
                pos.parent=cur;
                if(cur->key>=bits0){
                    match=cur;
                    pos.addLeft=1;
                    cur=cur->left;
                }else{
                    pos.addLeft=0;
                    cur=cur->right;
                }
            }
            StoreBlendStateNode *target=match;
            if(match->nil || bits0<match->key){
                if(s_blendStates.size==0x555555555555555ull){
                    HttpThrowTreeSize();
                }
                auto *node=static_cast<StoreBlendStateNode *>(::operator new(sizeof(StoreBlendStateNode)));
                node->key=bits0;
                node->value=nullptr;
                node->left=insHead;
                node->parent=insHead;
                node->right=insHead;
                node->color=0;
                node->nil=0;
                target=static_cast<StoreBlendStateNode *>(XCurlInsertNode(&s_blendStates,&pos,node));
            }
            target->value=bs;
        }
        // Note: original compares gfxCmdBufState.blendState with bs and calls OMSetBlendState without updating gfxCmdBufState.blendState (B0037).
        if(gfxCmdBufState.blendState!=bs){
            T6_COM_CALL(device,35,void(WINAPI *)(ID3D11DeviceContext *,ID3D11BlendState *,const float *,unsigned int),bs,nullptr,0xffffffffu);
        }
        R_HW_SetDepthStencilState(&gfxCmdBufState,origStateBits[1],stencilIndex,0xff);
    }else if(stencilIndex!=0){
        bits1=(bits1&0x3fu)|0x600600c0u;
        origStateBits[1]=bits1;
        R_HW_SetDepthStencilState(&gfxCmdBufState,bits1,stencilIndex,0);
    }
}

// 14072D770  gfx_d3d/rb_backend.cpp:1932 (CoDMPServer_PC 00A52570)
// Original Store MP 14072D770, ZM 14072B320, SP 1405CE830 (server RB_DrawUIQuadsInternal 00A52570).
void RB_DrawUIQuadsInternal(bool stencilWrite,unsigned char stencilIndex,bool isUI3D,int quadCount,const float (*xyz)[3],const float (*st)[2],const unsigned int *color){
    unsigned int origStateBits[2]={0,0};
    if(!isUI3D){
        RB_SetUIStencilState(stencilWrite,stencilIndex,origStateBits);
    }
    int remaining=quadCount;
    while(remaining!=0){
        const int batch=(remaining<=0x3fff)?remaining:0x3fff;
        remaining-=batch;
        Store_EnsureTessSpace(batch*4,batch*6);
        unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        for(int q=0;q<batch;++q){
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
    }
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    if(!isUI3D && (stencilWrite || stencilIndex!=0)){
        gfxCmdBufState.blendState=nullptr;
        gfxCmdBufState.depthStencilState=nullptr;
        gfxCmdBufState.rasterizerState=nullptr;
    }
}

// 14072DB00  gfx_d3d/rb_backend.cpp:1983 (CoDMPServer_PC 00A52860)
// Original Store MP 14072DB00, ZM 14072B6B0, SP 1405CEBC0 (server RB_DrawEmblemLayer 00A52860).
void RB_DrawEmblemLayer(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawEmblemLayer *>(execState->cmd);
    execState->cmd=static_cast<const unsigned char *>(execState->cmd)+cmd->header.byteCount;
    bool isUI3D=false;
    if((cmd->header.ui3d&0x80u)!=0 && (cmd->header.ui3d&0x7fu)<6u){
        isUI3D=true;
        if((cmd->bits&1u)!=0){
            return;
        }
    }
    RB_SetTessTechnique(cmd->material,2);
    gfxCmdBufSourceState.input.codeImages[28]=cmd->image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[28]=0x62;
    const float outline=cmd->outlineSize;
    const float smooth=cmd->smoothSize;
    float *c=gfxCmdBufSourceState.input.consts[204];
    if(c[0]!=0.0f || c[1]!=smooth || c[2]!=outline || c[3]!=0.0f){
        ++gfxCmdBufSourceState.constVersions[204];
        c[1]=smooth;
        c[2]=outline;
        c[0]=0.0f;
        c[3]=0.0f;
    }
    const StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetupPass(&localCtx,0);
    RB_DrawUIQuadsInternal((cmd->bits&1u)!=0,cmd->stencilValue,isUI3D,1,cmd->quad.xyz,cmd->quad.st,&cmd->quad.color);
}

// 14072DC20  gfx_d3d/rb_backend.cpp:2018 (CoDMPServer_PC 00A52980)
// Original Store MP 14072DC20, ZM 14072B7D0, SP 1405CECE0 (server RB_StretchCompositeCmd 00A52980).
void RB_StretchCompositeCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdStretchComposite *>(execState->cmd);
    execState->cmd=static_cast<const unsigned char *>(execState->cmd)+cmd->header.byteCount;
    bool isUI3D=false;
    if((cmd->header.ui3d&0x80u)!=0 && (cmd->header.ui3d&0x7fu)<6u){
        isUI3D=true;
        if((cmd->bits&1u)!=0){
            return;
        }
    }
    gfxCmdBufSourceState.input.codeImages[39]=cmd->image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[39]=0x72;
    RB_SetTessTechnique(store_compositeResult,2);
    const StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetupPass(&localCtx,0);
    RB_DrawUIQuadsInternal((cmd->bits&1u)!=0,cmd->stencilValue,isUI3D,1,cmd->quad.xyz,cmd->quad.st,&cmd->quad.color);
}

// 14072DCD0  gfx_d3d/rb_backend.cpp:2054 (CoDMPServer_PC 00A52A70)
// Original Store MP 14072DCD0, ZM 14072B880, SP 1405CED90 (server RB_DrawFullScreenColoredQuadCmd 00A52A70).
void RB_DrawFullScreenColoredQuadCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawFullScreenColoredQuad *>(execState->cmd);
    RB_DrawFullScreenColoredQuad(cmd->material,cmd->s0,cmd->t0,cmd->s1,cmd->t1,cmd->color);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 14072DD20  gfx_d3d/rb_backend.cpp:2071 (CoDMPServer_PC 00A52B50)
// Original Store MP 14072DD20, ZM 14072B8D0, SP 1405CEDE0 (server TessQuad 00A52B50).
void TessQuad(unsigned short v0,unsigned short v1,unsigned short v2,unsigned short v3){
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    tess.indices[tess.indexCount]=static_cast<unsigned short>(v0+base);
    tess.indices[tess.indexCount+1]=static_cast<unsigned short>(v1+base);
    tess.indices[tess.indexCount+2]=static_cast<unsigned short>(v2+base);
    tess.indices[tess.indexCount+3]=static_cast<unsigned short>(v0+base);
    tess.indices[tess.indexCount+4]=static_cast<unsigned short>(v2+base);
    tess.indices[tess.indexCount+5]=static_cast<unsigned short>(v3+base);
    tess.indexCount+=6;
}

// 14072DE00  gfx_d3d/rb_backend.cpp:2093 (CoDMPServer_PC 00A52BF0)
// Original Store MP 14072DE00, ZM 14072B9B0, SP 1405CEEC0 (server RB_DrawFramedCmd 00A52BF0).
void RB_DrawFramedCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawFramed2D *>(execState->cmd);
    RB_SetTessTechnique(cmd->material,2);
    Store_EnsureTessSpace(16,54);

    const float x0=cmd->x;
    const int sides=cmd->sides;
    unsigned short vIdx=static_cast<unsigned short>(tess.vertexCount);
    const float x3=x0+cmd->w;
    const float x1=(sides&1)?(x0+cmd->thicknessW):x0;
    const float x2=(sides&2)?(x3-cmd->thicknessW):x3;

    const float y0=cmd->y;
    const float y3=y0+cmd->h;
    const float y1=(sides&4)?(y0+cmd->thicknessH):y0;
    const float y2=(sides&8)?(y3-cmd->thicknessH):y3;

    const float t1=cmd->thicknessTex;
    const float t2=1.0f-t1;
    const float ys[4]={y0,y1,y2,y3};
    const float ts[4]={0.0f,t1,t2,1.0f};
    const float xs[4]={x0,x1,x2,x3};
    const float ss[4]={0.0f,t1,t2,1.0f};

    for(int row=0;row<4;++row){
        for(int col=0;col<4;++col){
            GfxVertex *v=&tess.verts[vIdx+col];
            v->xyzw[0]=xs[col];
            v->xyzw[1]=ys[row];
            v->xyzw[2]=0.0f;
            v->xyzw[3]=1.0f;
            v->normal=0x3ffe7f7fu;
            v->color=cmd->color;
            v->texCoord[0]=ss[col];
            v->texCoord[1]=ts[row];
        }
        vIdx=static_cast<unsigned short>(vIdx+4);
    }

    if((sides&4)!=0){
        if((sides&1)!=0){
            TessQuad(0,1,5,4);
        }
        Store_EmitFramedQuadInline(1,2,6,5);
        if((sides&2)!=0){
            TessQuad(2,3,7,6);
        }
    }
    if((sides&1)!=0){
        Store_EmitFramedQuadInline(4,5,9,8);
    }
    Store_EmitFramedQuadInline(5,6,10,9);
    if((sides&2)!=0){
        Store_EmitFramedQuadInline(6,7,11,10);
    }
    if((sides&8)!=0){
        if((sides&1)!=0){
            TessQuad(8,9,13,12);
        }
        Store_EmitFramedQuadInline(9,10,14,13);
        if((sides&2)!=0){
            TessQuad(10,11,15,14);
        }
    }

    tess.vertexCount=vIdx;
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// 14072E4C0  gfx_d3d/rb_backend.cpp:2193 (CoDMPServer_PC 00A53030)
// Original Store MP 14072E4C0, ZM 14072C070, SP 1405CF580 (server RB_ConstantSetCmd 00A53030 with RB_ApplyShaderConstantSet 00A3FA70 inlined).
void RB_ConstantSetCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdConstantSet *>(execState->cmd);
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const ShaderConstantSet *scs=&cmd->scs;
    if(scs!=nullptr && scs->used!=0){
        for(unsigned i=0;i<7;++i){
            if((scs->used&(1u<<i))!=0)
                R_UpdateCodeConstantFromVec4(&gfxCmdBufSourceState,scs->constantSource[i],scs->value[i]);
        }
    }
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 14072B330  gfx_d3d/rb_backend.cpp:2297 (CoDMPServer_PC 00A50000; the Store's copy has the last argument folded in)
// Original Store MP 14072B330, ZM 140728EE0, SP 1405CC400: the server's R_SetState (00A50000) for a pass's state bits.
void R_SetState(GfxCmdBufState *state,const GfxStateBits *stateBits) {
    ID3D11DeviceContext *device=state->prim.device;
    if(state->blendState!=stateBits->blendState) {  // OMSetBlendState (slot 35)
        T6_COM_CALL(device,35,void(WINAPI *)(ID3D11DeviceContext *,ID3D11BlendState *,const float *,unsigned),stateBits->blendState,nullptr,0xffffffffu);
        state->blendState=stateBits->blendState;
    }
    if(state->depthStencilState!=stateBits->depthStencilState) {  // OMSetDepthStencilState (slot 36)
        T6_COM_CALL(device,36,void(WINAPI *)(ID3D11DeviceContext *,ID3D11DepthStencilState *,unsigned),stateBits->depthStencilState,0u);
        state->depthStencilState=stateBits->depthStencilState;
    }
    if(state->rasterizerState!=stateBits->rasterizerState) {  // RSSetState (slot 43)
        T6_COM_CALL(device,43,void(WINAPI *)(ID3D11DeviceContext *,ID3D11RasterizerState *),stateBits->rasterizerState);
        state->rasterizerState=stateBits->rasterizerState;
    }
}

// 14072E550  gfx_d3d/rb_backend.cpp:2440 (CoDMPServer_PC 00A532B0)
// Original Store MP 14072E550, ZM 14072C100, SP 1405CF610 (server R_RenderDrawSurfBspListMaterial 00A532B0).
unsigned int R_RenderDrawSurfBspListMaterial(const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info,unsigned int firstDrawSurfIndex){
    const unsigned int subListCount=info->drawSurfCount-firstDrawSurfIndex;
    const unsigned long long drawSurf=info->drawSurfs[firstDrawSurfIndex];
    StoreCmdBufContext localCtx=*context;
    const unsigned char techType=R_GetTechType(&localCtx,info,info->baseTechType,drawSurf);
    R_SetShadowableLight(context->source,static_cast<unsigned int>((drawSurf>>44)&0xffu));
    const Material *mat=store_sortedMaterials[(drawSurf>>32)&0xfffu];
    const MaterialTechnique *tech=mat->techniqueSet->techniques[techType];
    GfxCmdBufState *state=context->state;
    state->material=mat;
    state->technique=tech;
    if(tech==nullptr){
        const unsigned long long key=drawSurf&0xffffffffc0000000ULL;
        unsigned int count=0;
        while(count<subListCount){
            if((info->drawSurfs[firstDrawSurfIndex+count]&0xffffffffc0000000ULL)!=key)
                break;
            ++count;
        }
        return count;
    }
    state->techType=techType;
    localCtx=*context;
    R_SetupPass(&localCtx,0);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        localCtx=*context;
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    localCtx=*context;
    R_SetupPassPerObjectArgs(&localCtx);
    localCtx=*context;
    Store_SetPassPrimVertexShaderArgs(&localCtx);
    ID3D11Buffer *savedVb0=state->prim.streams.vbs[0];
    ID3D11Buffer *savedVb1=state->prim.streams.vbs[1];
    GfxTrianglesDrawStream stream;
    memset(&stream,0,sizeof(stream));
    stream.primDrawSurfPos=context->source->input.data->primDrawSurfsBuf+(drawSurf&0xffffu)*2u;
    stream.reflectionProbeTexture=reinterpret_cast<const GfxTexture *>(savedVb1);
    stream.lightmapSecondaryTexture=reinterpret_cast<const GfxTexture *>(savedVb0);
    stream.customSamplerFlags=pass->customSamplerFlags;
    stream.whiteTexture=reinterpret_cast<GfxTexture *>(context->source);
    stream.sourceState=reinterpret_cast<GfxCmdBufSourceState *>(state);
    stream.surfaces=store_world->dpvs.surfaces;
    R_DrawBspDrawSurfsLit(&stream,state);
    state->prim.streams.vbs[1]=savedVb1;
    state->prim.streams.vbs[0]=savedVb0;
    return 1;
}

// 14072E7C0  gfx_d3d/rb_backend.cpp:2500 (CoDMPServer_PC 00A534D0)
// Original Store MP 14072E7C0, ZM 14072C370, SP 1405CF880 (server R_RenderDrawSurfListMaterial 00A534D0).
unsigned int R_RenderDrawSurfListMaterial(const GfxDrawSurfListArgs *listArgs){
    GfxDrawSurfListInfo *info=const_cast<GfxDrawSurfListInfo *>(listArgs->info);
    const unsigned int firstDrawSurfIndex=listArgs->firstDrawSurfIndex;
    const unsigned int subListCount=info->drawSurfCount-firstDrawSurfIndex;
    const unsigned long long drawSurf=info->drawSurfs[firstDrawSurfIndex];
    const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfu);
    GfxCmdBufSourceState *source=listArgs->context.source;
    ShaderConstantSet savedScs;
    savedScs.used=0;
    if(surfType-6u<=4u){
        const unsigned int scsIndex=static_cast<unsigned int>((drawSurf>>18)&0x7fu);
        if(scsIndex!=0){
            const ShaderConstantSet *srcScs=&source->input.data->shaderConstantSets[scsIndex];
            if(srcScs!=nullptr){
                RB_SaveCurrentShaderConstantSetValues(&savedScs,source,srcScs);
                info=const_cast<GfxDrawSurfListInfo *>(listArgs->info);
            }
        }
    }
    const unsigned char origBaseTechType=info->baseTechType;
    if(origBaseTechType==0xffu){
        const Material *mat=store_sortedMaterials[(drawSurf>>32)&0xfffu];
        const MaterialTechniqueSet *ts=mat->techniqueSet;
        if(ts->techniques[4]!=nullptr)
            info->baseTechType=4;
        else if(ts->techniques[3]!=nullptr)
            info->baseTechType=3;
    }
    StoreCmdBufContext localCtx=listArgs->context;
    unsigned int count=0;
    if(R_SetMaterial(&localCtx,listArgs->info,drawSurf)==0){
        const unsigned long long *drawSurfs=listArgs->info->drawSurfs;
        const unsigned long long key=drawSurfs[firstDrawSurfIndex]&0xffffffffc0000000ULL;
        while(count<subListCount){
            if((drawSurfs[firstDrawSurfIndex+count]&0xffffffffc0000000ULL)!=key)
                break;
            ++count;
        }
    } else {
        const unsigned int passCount=listArgs->context.state->technique->passCount;
        for(unsigned int passIndex=0;passIndex<passCount;++passIndex){
            R_UpdateMaterialTime(listArgs->context.source,0.0f,0.0f);
            localCtx=listArgs->context;
            R_SetupPass(&localCtx,passIndex);
            count=rb_tessTable[surfType](listArgs);
        }
    }
    const_cast<GfxDrawSurfListInfo *>(listArgs->info)->baseTechType=origBaseTechType;
    if(savedScs.used!=0){
        for(unsigned i=0;i<7;++i){
            if((savedScs.used&(1u<<i))!=0)
                R_UpdateCodeConstantFromVec4(source,savedScs.constantSource[i],savedScs.value[i]);
        }
    }
    return count;
}

// 14072E9F0  gfx_d3d/rb_backend.cpp:2633 (CoDMPServer_PC 00A538F0)
// Original Store MP 14072E9F0, ZM 14072C5A0, SP 1405CFB60 (server R_DrawSurfs 00A538F0).
void R_DrawSurfs(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info){
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Store_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    source->input.consts[0x6a][0]=0.0f;
    source->input.consts[0x6a][1]=0.0f;
    source->input.consts[0x6a][2]=0.0f;
    source->input.consts[0x6a][3]=0.0f;
    ++source->constVersions[0x6a];
    source->input.consts[0xa4][0]=0.0f;
    source->input.consts[0xa4][1]=0.0f;
    source->input.consts[0xa4][2]=0.0f;
    source->input.consts[0xa4][3]=0.0f;
    ++source->constVersions[0xa4];
    float dissolve[4]={0.0f,0.0f,0.0f,0.0f};
    if(r_swrk_override_characterDissolveColor!=nullptr){
        const float *vec=&r_swrk_override_characterDissolveColor->current.value;
        dissolve[0]=vec[0];
        dissolve[1]=vec[1];
        dissolve[2]=vec[2];
        dissolve[3]=vec[3];
    }
    source->input.consts[0xa4][0]=dissolve[0];
    source->input.consts[0xa4][1]=dissolve[1];
    source->input.consts[0xa4][2]=dissolve[2];
    source->input.consts[0xa4][3]=dissolve[3];
    ++source->constVersions[0xa4];
    RB_UI3D_SetShaderConstants(source,info->viewInfo!=nullptr?&info->viewInfo->rbUI3D:nullptr);
    RB_QRCode_SetShaderConstants(source,info->viewInfo!=nullptr?&info->viewInfo->rbQRCode:nullptr);
    GfxDrawSurfListArgs listArgs;
    listArgs.context=*context;
    listArgs.firstDrawSurfIndex=0;
    listArgs.pad=0;
    listArgs.info=info;
    const unsigned int drawSurfCount=info->drawSurfCount;
    while(listArgs.firstDrawSurfIndex!=drawSurfCount)
        listArgs.firstDrawSurfIndex+=R_RenderDrawSurfListMaterial(&listArgs);
    context->source->objectPlacement=nullptr;
    Store_ResetDepthHackNearClip(context->source);
    R_ChangeDepthRange(context->state,context->source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
}

// 14072ED10  gfx_d3d/rb_backend.cpp:2765 (CoDMPServer_PC 00A53B60)
// Original Store MP 14072ED10, ZM 14072C8C0, SP 1405CFD60 (server R_DrawSurfsBsp 00A53B60).
void R_DrawSurfsBsp(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info){
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Store_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    R_UpdateMaterialTime(source,0.0f,0.0f);
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_ResetDepthHackNearClip(source);
    GfxCmdBufState *state=context->state;
    R_ChangeDepthRange(state,source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    if(state->samplerState[0xd]!=0x62u){
        state->samplerState[0xd]=0x62u;
        R_HW_ForceSamplerState(state->prim.device,0xdu,0x62u);
    }
    if(state->samplerState[0xf]!=0x72u){
        state->samplerState[0xf]=0x72u;
        R_HW_ForceSamplerState(state->prim.device,0xfu,0x72u);
    }
    ID3D11Buffer *worldIb=g_worldDraw->indexBuffer;
    if(state->prim.indexBuffer!=worldIb){
        state->prim.indexBuffer=worldIb;
        ID3D11DeviceContext *dev=state->prim.device;
        T6_COM_CALL(dev,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned int,unsigned int),worldIb,57u,0u);
    }
    unsigned int idx=0;
    const unsigned int drawSurfCount=info->drawSurfCount;
    while(idx!=drawSurfCount){
        StoreCmdBufContext localCtx=*context;
        idx+=R_RenderDrawSurfBspListMaterial(&localCtx,info,idx);
    }
    context->source->objectPlacement=nullptr;
    Store_ResetDepthHackNearClip(context->source);
    R_ChangeDepthRange(context->state,context->source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
}

// 14072F070  gfx_d3d/rb_backend.cpp:2858 (CoDMPServer_PC 00A53DB0)
// Original Store MP 14072F070, ZM 14072CC20, SP 1405CFF80 (server R_DrawSurfsStaticModel 00A53DB0 with R_RenderDrawSurfStaticModelListMaterial 00A53070 inlined).
void R_DrawSurfsStaticModel(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info){
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Store_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    R_UpdateMaterialTime(source,0.0f,0.0f);
    Store_ResetDepthHackNearClip(source);
    GfxCmdBufState *state=context->state;
    R_ChangeDepthRange(state,source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    source->objectPlacement=&s_manualObjectPlacement;
    if(state->samplerState[0xf]!=0x72u){
        state->samplerState[0xf]=0x72u;
        R_HW_ForceSamplerState(state->prim.device,0xfu,0x72u);
    }
    unsigned int idx=0;
    const unsigned int drawSurfCount=info->drawSurfCount;
    while(idx!=drawSurfCount){
        const unsigned int subListCount=info->drawSurfCount-idx;
        const unsigned long long drawSurf=info->drawSurfs[idx];
        StoreCmdBufContext localCtx=*context;
        const unsigned char techType=R_GetTechType(&localCtx,info,info->baseTechType,drawSurf);
        R_SetShadowableLight(context->source,static_cast<unsigned int>((drawSurf>>44)&0xffu));
        const Material *mat=store_sortedMaterials[(drawSurf>>32)&0xfffu];
        const MaterialTechnique *tech=mat->techniqueSet->techniques[techType];
        state->material=mat;
        state->technique=tech;
        unsigned int step=0;
        if(tech==nullptr){
            const unsigned long long key=drawSurf&0xffffffffc0000000ULL;
            while(step<subListCount){
                if((info->drawSurfs[idx+step]&0xffffffffc0000000ULL)!=key)
                    break;
                ++step;
            }
        } else {
            state->techType=techType;
            localCtx=*context;
            R_SetupPass(&localCtx,0);
            const MaterialPass *pass=state->pass;
            if(pass->stableArgCount!=0){
                localCtx=*context;
                R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
            }
            const auto *primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(context->source->input.data->primDrawSurfsBuf+(drawSurf&0xffffu)*2u);
            const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfu);
            if(surfType==4u){
                localCtx=*context;
                R_DrawStaticModelsSkinnedDrawSurf(primDrawSurfPos,&localCtx,info);
            } else {
                localCtx=*context;
                R_SetupPassPerObjectArgs(&localCtx);
                localCtx=*context;
                R_DrawStaticModelsLit(primDrawSurfPos,&localCtx,info);
            }
            step=1;
        }
        idx+=step;
    }
    context->source->objectPlacement=nullptr;
    Store_ResetDepthHackNearClip(context->source);
    R_ChangeDepthRange(context->state,context->source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
}

// 14072F520  gfx_d3d/rb_backend.cpp:2947 (CoDMPServer_PC 00A53FA0)
// Original Store MP 14072F520, ZM 14072D0D0, SP 1405D0300 (server RB_ClearScreenCmd 00A53FA0).
void RB_ClearScreenCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdClearScreen *>(execState->cmd);
    Store_ClearScreen(&gfxCmdBufState,cmd->whichToClear,cmd->color,cmd->depth,cmd->stencil);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 14072F570  gfx_d3d/rb_backend.cpp:3015 (CoDMPServer_PC 00A53FF0)
void RB_SetGammaRamp()
{
    struct DxgiGammaCaps {
        BOOL ScaleAndOffsetSupported;
        float MaxConvertedValue;
        float MinConvertedValue;
        unsigned int NumGammaControlPoints;
        float ControlPointPositions[1025];
    };
    struct DxgiRgb {
        float Red;
        float Green;
        float Blue;
    };
    struct DxgiGammaControl {
        DxgiRgb Scale;
        DxgiRgb Offset;
        DxgiRgb GammaCurve[1025];
    };
    IDXGIOutput *output=nullptr;
    T6_COM_CALL(DX(swapChain),15,HRESULT(WINAPI *)(IDXGISwapChain *,IDXGIOutput **),&output);
    DxgiGammaCaps caps{};
    HRESULT hr=T6_COM_CALL(output,13,HRESULT(WINAPI *)(IDXGIOutput *,DxgiGammaCaps *),&caps);
    if(hr<0){
        IUnknown_Release(output);
        return;
    }
    DxgiGammaControl gamma{};
    gamma.Scale={1.0f,1.0f,1.0f};
    gamma.Offset={0.0f,0.0f,0.0f};
    float brightness=Dvar_GetFloat(r_brightness);
    if(brightness>1.0f){
        brightness=1.0f;
    }
    if(brightness<0.0f){
        brightness=0.0f;
    }
    float bias=(brightness-1.0f)*0.2f;
    float step=1.0f/static_cast<float>(static_cast<int>(caps.NumGammaControlPoints));
    for(unsigned int i=0;i<caps.NumGammaControlPoints;++i){
        float v=static_cast<float>(static_cast<int>(i))*step+bias;
        if(v>1.0f){
            v=1.0f;
        }
        if(v<0.0f){
            v=0.0f;
        }
        float vSq=v*v;
        float out;
        if(vSq>0.00313080009f){
            out=powf(vSq,0.416666657f)*1.05499995f-0.0549999997f;
        }else{
            out=vSq*12.9200001f;
        }
        gamma.GammaCurve[i]={out,out,out};
    }
    T6_COM_CALL(output,14,HRESULT(WINAPI *)(IDXGIOutput *,const DxgiGammaControl *),&gamma);
    IUnknown_Release(output);
}

// 14072F810  gfx_d3d/rb_backend.cpp (not in the server under this name; file inferred: beside the server's RB_SaveScreenSectionCmd (rb_backend.cpp:3106))
// Original Store MP 14072F810, ZM 14072D3C0, SP 1405D05F0 (server RB_SaveScreenCmd 00A54210).
void RB_SaveScreenCmd(GfxRenderCommandExecState *execState){
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 14072F820  gfx_d3d/rb_backend.cpp:3243 (CoDMPServer_PC 00A54230)
// Original Store MP 14072F820, ZM 14072D3D0, SP 1405D0600 (server RB_DrawPoints2D 00A54230).
void RB_DrawPoints2D(const GfxCmdDrawPoints *cmd){
    RB_SetTessTechnique(store_whiteMaterial,2);
    const float halfSize=static_cast<float>(cmd->size)*0.5f;
    for(int i=0;i<cmd->pointCount;++i){
        Store_EnsureTessSpace(4,6);
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        Store_EmitQuadIndices(base);

        const GfxPointVertex &pt=cmd->verts[i];
        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=pt.xyz[0]-halfSize; v0->xyzw[1]=pt.xyz[1]-halfSize; v0->xyzw[2]=pt.xyz[2]; v0->xyzw[3]=1.0f;
        v0->normal=0x3ffe7f7fu; v0->color=pt.color; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=pt.xyz[0]+halfSize; v1->xyzw[1]=pt.xyz[1]-halfSize; v1->xyzw[2]=pt.xyz[2]; v1->xyzw[3]=1.0f;
        v1->normal=0x3ffe7f7fu; v1->color=pt.color; v1->texCoord[0]=1.0f; v1->texCoord[1]=0.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=pt.xyz[0]+halfSize; v2->xyzw[1]=pt.xyz[1]+halfSize; v2->xyzw[2]=pt.xyz[2]; v2->xyzw[3]=1.0f;
        v2->normal=0x3ffe7f7fu; v2->color=pt.color; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=pt.xyz[0]-halfSize; v3->xyzw[1]=pt.xyz[1]+halfSize; v3->xyzw[2]=pt.xyz[2]; v3->xyzw[3]=1.0f;
        v3->normal=0x3ffe7f7fu; v3->color=pt.color; v3->texCoord[0]=0.0f; v3->texCoord[1]=1.0f;

        tess.vertexCount=vBase+4;
    }
}

// 14072FAF0  gfx_d3d/rb_backend.cpp:3271 (CoDMPServer_PC 00A544E0)
// Original Store MP 14072FAF0, ZM 14072D6A0, SP 1405D08D0 (server RB_DrawPoints3D 00A544E0).
void RB_DrawPoints3D(const GfxCmdDrawPoints *cmd){
    RB_SetTessTechnique(store_pointMaterial,2);
    RB_SetIdentity();
    const float size=static_cast<float>(cmd->size);
    const float scaleX=size/static_cast<float>(gfxCmdBufSourceState.renderTargetWidth);
    const float scaleY=size/static_cast<float>(gfxCmdBufSourceState.renderTargetHeight);
    const GfxViewParms *vp=gfxCmdBufSourceState.viewParms3D;
    for(int i=0;i<cmd->pointCount;++i){
        const GfxPointVertex &pt=cmd->verts[i];
        const float px=pt.xyz[0];
        const float py=pt.xyz[1];
        const float pz=pt.xyz[2];

        const float cx=py*vp->viewProjectionMatrix.m[1][0]+px*vp->viewProjectionMatrix.m[0][0]+(pz*vp->viewProjectionMatrix.m[2][0]+vp->viewProjectionMatrix.m[3][0]);
        const float cy=px*vp->viewProjectionMatrix.m[0][1]+py*vp->viewProjectionMatrix.m[1][1]+(pz*vp->viewProjectionMatrix.m[2][1]+vp->viewProjectionMatrix.m[3][1]);
        const float cw=px*vp->viewProjectionMatrix.m[0][3]+py*vp->viewProjectionMatrix.m[1][3]+(pz*vp->viewProjectionMatrix.m[2][3]+vp->viewProjectionMatrix.m[3][3]);
        const float cz=(pz*vp->viewProjectionMatrix.m[2][2]+vp->viewProjectionMatrix.m[3][2])+px*vp->viewProjectionMatrix.m[0][2]+(py*vp->viewProjectionMatrix.m[1][2]+cw*0.001f);

        const float dx=scaleX*cw;
        const float dy=scaleY*cw;

        Store_EnsureTessSpace(4,6);
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        const float x0=cx-dx;
        const float x1=cx+dx;
        const float y0=cy-dy;
        const float y1=cy+dy;
        Store_EmitQuadIndices(base);

        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=x0; v0->xyzw[1]=y0; v0->xyzw[2]=cz; v0->xyzw[3]=cw;
        v0->normal=0x3ffe7f7fu; v0->color=pt.color; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=x0; v1->xyzw[1]=y1; v1->xyzw[2]=cz; v1->xyzw[3]=cw;
        v1->normal=0x3ffe7f7fu; v1->color=pt.color; v1->texCoord[0]=0.0f; v1->texCoord[1]=1.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=x1; v2->xyzw[1]=y1; v2->xyzw[2]=cz; v2->xyzw[3]=cw;
        v2->normal=0x3ffe7f7fu; v2->color=pt.color; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=x1; v3->xyzw[1]=y0; v3->xyzw[2]=cz; v3->xyzw[3]=cw;
        v3->normal=0x3ffe7f7fu; v3->color=pt.color; v3->texCoord[0]=1.0f; v3->texCoord[1]=0.0f;

        tess.vertexCount=vBase+4;
    }
    RB_EndTessSurface();
}

// 14072FF30  gfx_d3d/rb_backend.cpp:3323 (CoDMPServer_PC 00A54890)
// Original Store MP 14072FF30, ZM 14072DAE0, SP 1405D0D10 (server RB_DrawPointsCmd 00A54890).
void RB_DrawPointsCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawPoints *>(execState->cmd);
    if(cmd->dimensions==2){
        RB_DrawPoints2D(cmd);
    }else{
        RB_DrawPoints3D(cmd);
    }
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// 14072FF70  gfx_d3d/rb_backend.cpp:3346 (CoDMPServer_PC 00A54900)
// Original Store MP 14072FF70, ZM 14072DB20, SP 1405D0D50 (server RB_DrawLines2D 00A54900).
void RB_DrawLines2D(int count,int width,const GfxPointVertex *verts){
    (void)width;
    RB_SetTessTechnique(store_whiteMaterial,2);
    for(int i=0;i<count;++i){
        const GfxPointVertex &p0=verts[i*2+0];
        const GfxPointVertex &p1=verts[i*2+1];
        const float dy=p1.xyz[1]-p0.xyz[1];
        const float nx=p0.xyz[0]-p1.xyz[0];
        float len=sqrtf(nx*nx+dy*dy);
        if(!(len>-0.0f)){
            len=1.0f;
        }
        const float invLen=1.0f/len;
        const float offY=(invLen*nx)*0.5f;
        const float offX=(invLen*dy)*0.5f;

        Store_EnsureTessSpace(4,6);
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        Store_EmitQuadIndices102(base);

        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=p0.xyz[0]-offX; v0->xyzw[1]=p0.xyz[1]-offY; v0->xyzw[2]=p0.xyz[2]; v0->xyzw[3]=1.0f;
        v0->normal=0x3ffe7f7fu; v0->color=p0.color; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=p1.xyz[0]-offX; v1->xyzw[1]=p1.xyz[1]-offY; v1->xyzw[2]=p1.xyz[2]; v1->xyzw[3]=1.0f;
        v1->normal=0x3ffe7f7fu; v1->color=p1.color; v1->texCoord[0]=0.0f; v1->texCoord[1]=1.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=offX+p1.xyz[0]; v2->xyzw[1]=offY+p1.xyz[1]; v2->xyzw[2]=p1.xyz[2]; v2->xyzw[3]=1.0f;
        v2->normal=0x3ffe7f7fu; v2->color=p1.color; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=offX+p0.xyz[0]; v3->xyzw[1]=offY+p0.xyz[1]; v3->xyzw[2]=p0.xyz[2]; v3->xyzw[3]=1.0f;
        v3->normal=0x3ffe7f7fu; v3->color=p0.color; v3->texCoord[0]=1.0f; v3->texCoord[1]=0.0f;

        tess.vertexCount=vBase+4;
    }
}

// 1407302E0  gfx_d3d/rb_backend.cpp:3389 (CoDMPServer_PC 00A54C60)
// Original Store MP 1407302E0, ZM 14072DE90, SP 1405D10C0 (server RB_DrawLines3D 00A54C60).
void RB_DrawLines3D(int count,int width,const GfxPointVertex *verts,bool depthTest){
    // Note: Store ignores depthTest and always binds store_lineMaterialNoDepth (B0038).
    (void)depthTest;
    RB_SetTessTechnique(store_lineMaterialNoDepth,2);
    RB_SetIdentity();
    const float fWidth=static_cast<float>(width);
    const float scaleX=fWidth/static_cast<float>(gfxCmdBufSourceState.renderTargetWidth);
    const float scaleY=fWidth/static_cast<float>(gfxCmdBufSourceState.renderTargetHeight);
    const GfxViewParms *vp=gfxCmdBufSourceState.viewParms3D;
    for(int i=0;i<count;++i){
        const GfxPointVertex &p0=verts[i*2+0];
        const GfxPointVertex &p1=verts[i*2+1];

        const float x0=p0.xyz[0]*vp->viewProjectionMatrix.m[0][0]+p0.xyz[1]*vp->viewProjectionMatrix.m[1][0]+(p0.xyz[2]*vp->viewProjectionMatrix.m[2][0]+vp->viewProjectionMatrix.m[3][0]);
        const float y0=p0.xyz[1]*vp->viewProjectionMatrix.m[1][1]+p0.xyz[0]*vp->viewProjectionMatrix.m[0][1]+(p0.xyz[2]*vp->viewProjectionMatrix.m[2][1]+vp->viewProjectionMatrix.m[3][1]);
        const float z0=p0.xyz[0]*vp->viewProjectionMatrix.m[0][2]+p0.xyz[1]*vp->viewProjectionMatrix.m[1][2]+(p0.xyz[2]*vp->viewProjectionMatrix.m[2][2]+vp->viewProjectionMatrix.m[3][2]);
        const float w0=p0.xyz[0]*vp->viewProjectionMatrix.m[0][3]+p0.xyz[1]*vp->viewProjectionMatrix.m[1][3]+(p0.xyz[2]*vp->viewProjectionMatrix.m[2][3]+vp->viewProjectionMatrix.m[3][3]);

        const float x1=p1.xyz[0]*vp->viewProjectionMatrix.m[0][0]+p1.xyz[1]*vp->viewProjectionMatrix.m[1][0]+(p1.xyz[2]*vp->viewProjectionMatrix.m[2][0]+vp->viewProjectionMatrix.m[3][0]);
        const float y1=p1.xyz[0]*vp->viewProjectionMatrix.m[0][1]+p1.xyz[1]*vp->viewProjectionMatrix.m[1][1]+(p1.xyz[2]*vp->viewProjectionMatrix.m[2][1]+vp->viewProjectionMatrix.m[3][1]);
        const float z1=p1.xyz[0]*vp->viewProjectionMatrix.m[0][2]+p1.xyz[1]*vp->viewProjectionMatrix.m[1][2]+(p1.xyz[2]*vp->viewProjectionMatrix.m[2][2]+vp->viewProjectionMatrix.m[3][2]);
        const float w1=p1.xyz[0]*vp->viewProjectionMatrix.m[0][3]+p1.xyz[1]*vp->viewProjectionMatrix.m[1][3]+(p1.xyz[2]*vp->viewProjectionMatrix.m[2][3]+vp->viewProjectionMatrix.m[3][3]);

        float dirX=w0*y1-y0*w1;
        float dirY=x0*w1-x1*w0;
        float len=sqrtf(dirY*dirY+dirX*dirX);
        if(!(len>-0.0f)){
            len=1.0f;
        }
        const float invLen=1.0f/len;
        dirX=(dirX*invLen)*scaleX;
        dirY=(dirY*invLen)*scaleY;

        const float offX0=w0*dirX;
        const float offX1=dirX*w1;
        const float offY0=w0*dirY;
        const float offY1=w1*dirY;

        Store_EnsureTessSpace(4,6);
        const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        Store_EmitQuadIndices(base);

        const int vBase=tess.vertexCount;
        GfxVertex *v0=&tess.verts[vBase+0];
        v0->xyzw[0]=x0-offX0; v0->xyzw[1]=y0-offY0; v0->xyzw[2]=z0; v0->xyzw[3]=w0;
        v0->normal=0x3ffe7f7fu; v0->color=p0.color; v0->texCoord[0]=0.0f; v0->texCoord[1]=0.0f;

        GfxVertex *v1=&tess.verts[vBase+1];
        v1->xyzw[0]=x1-offX1; v1->xyzw[1]=y1-offY1; v1->xyzw[2]=z1; v1->xyzw[3]=w1;
        v1->normal=0x3ffe7f7fu; v1->color=p1.color; v1->texCoord[0]=0.0f; v1->texCoord[1]=1.0f;

        GfxVertex *v2=&tess.verts[vBase+2];
        v2->xyzw[0]=x1+offX1; v2->xyzw[1]=y1+offY1; v2->xyzw[2]=z1; v2->xyzw[3]=w1;
        v2->normal=0x3ffe7f7fu; v2->color=p1.color; v2->texCoord[0]=1.0f; v2->texCoord[1]=1.0f;

        GfxVertex *v3=&tess.verts[vBase+3];
        v3->xyzw[0]=offX0+x0; v3->xyzw[1]=y0+offY0; v3->xyzw[2]=z0; v3->xyzw[3]=w0;
        v3->normal=0x3ffe7f7fu; v3->color=p0.color; v3->texCoord[0]=1.0f; v3->texCoord[1]=0.0f;

        tess.vertexCount=vBase+4;
    }
    RB_EndTessSurface();
}

// 140730950  gfx_d3d/rb_backend.cpp:3549 (CoDMPServer_PC 00A55200)
// Original Store MP 140730950, ZM 14072E500, SP 1405D1730 (server RB_DrawLinesCmd 00A55200).
void RB_DrawLinesCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawLines *>(execState->cmd);
    if(cmd->dimensions==2){
        RB_DrawLines2D(cmd->lineCount,cmd->width,cmd->verts);
    }else{
        RB_DrawLines3D(cmd->lineCount,cmd->width,cmd->verts,true);
    }
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// 1407309A0  gfx_d3d/rb_backend.cpp:3572 (CoDMPServer_PC 00A55290)
// Original Store MP 1407309A0, ZM 14072E550, SP 1405D1780 (server RB_DrawTriangles_Internal 00A55290).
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

        // Note: original SSE shuffle sequence (movss xmm6, xmm3; shufps 0xe1; movss xmm6, xmm4; shufps 0xc6; movss xmm6, xmm5; shufps 0xc9) leaves lane 2 = normal.x and zero-masks lanes 0 and 1 via g_keepXYZ[0]==0 at runtime (B0040).
        const float n0=normal[i][0];
        const unsigned int keep0=g_keepXYZ.m128_u32[0];
        const unsigned int keep1=g_keepXYZ.m128_u32[1];
        const unsigned int keep2=g_keepXYZ.m128_u32[2];
        const float vec[3]={
            Store_MaskFloat(n0,keep0),
            Store_MaskFloat(normal[i][1],keep1),
            Store_MaskFloat(n0,keep2)
        };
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

// 140730CA0  gfx_d3d/rb_backend.cpp:3657 (CoDMPServer_PC 00A55440)
// Original Store MP 140730CA0, ZM 14072E850, SP 1405D1A80 (server RB_DrawUIQuadsCmd 00A55440).
void RB_DrawUIQuadsCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawUIQuads *>(execState->cmd);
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
    const auto *xyz=reinterpret_cast<const float (*)[3]>(baseBytes+0x18);
    const int stOffset0=0x18+quadCount0*48;
    const int colOffset0=stOffset0+quadCount0*32;
    const auto *st=reinterpret_cast<const float (*)[2]>(baseBytes+stOffset0);
    const auto *color=reinterpret_cast<const unsigned int *>(baseBytes+colOffset0);

    RB_SetTessTechnique(cmd->material,2);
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
    const auto *nextCmd=static_cast<const GfxCmdDrawUIQuads *>(execState->cmd);
    for(;;){
        int remaining=cmd->quadCount;
        while(remaining!=0){
            const int batch=(remaining<=0x3fff)?remaining:0x3fff;
            remaining-=batch;
            Store_EnsureTessSpace(batch*4,batch*6);
            unsigned short base=static_cast<unsigned short>(tess.vertexCount);
            for(int q=0;q<batch;++q){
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
        }
        if(nextCmd->header.id!=cmd->header.id ||
           nextCmd->header.ui3d!=cmd->header.ui3d ||
           nextCmd->material!=cmd->material ||
           ((nextCmd->bits^cmd->bits)&1u)!=0 ||
           nextCmd->stencilValue!=cmd->stencilValue){
            break;
        }
        cmd=nextCmd;
        const int qc=cmd->quadCount;
        const auto *nb=reinterpret_cast<const unsigned char *>(cmd);
        xyz=reinterpret_cast<const float (*)[3]>(nb+0x18);
        const int stOff=0x18+qc*48;
        const int colOff=stOff+qc*32;
        st=reinterpret_cast<const float (*)[2]>(nb+stOff);
        color=reinterpret_cast<const unsigned int *>(nb+colOff);
        const auto *cur=static_cast<const unsigned char *>(execState->cmd);
        nextCmd=reinterpret_cast<const GfxCmdDrawUIQuads *>(cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount);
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

// 140731140  gfx_d3d/rb_backend.cpp:3788 (CoDMPServer_PC 00A55940)
// Original Store MP 140731140, ZM 14072ECF0, SP 1405D1F20 (server RB_DrawUIQuadsReplaceImageCmd 00A55940).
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
        // Note: original coalescing check compares header.id, header.ui3d, material, bits&1, and stencilValue, but omits comparing replacement (B0039).
        if(nextCmd->header.id!=cmd->header.id ||
           nextCmd->header.ui3d!=cmd->header.ui3d ||
           nextCmd->material!=cmd->material ||
           ((nextCmd->bits^cmd->bits)&1u)!=0 ||
           nextCmd->stencilValue!=cmd->stencilValue){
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

// 1407315C0  gfx_d3d/rb_backend.cpp:3915 (CoDMPServer_PC 00A55D80)
// Original Store MP 1407315C0, ZM 14072F170, SP 1405D23A0 (server RB_DrawUITrianglesCmd 00A55D80).
void RB_DrawUITrianglesCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawUITriangles *>(execState->cmd);
    execState->cmd=static_cast<const unsigned char *>(execState->cmd)+cmd->header.byteCount;
    bool isUI3D=false;
    if((cmd->header.ui3d&0x80u)!=0 && (cmd->header.ui3d&0x7fu)<6u){
        isUI3D=true;
        if((cmd->bits&1u)!=0){
            return;
        }
    }
    const int triCount=cmd->triCount;
    const auto *baseBytes=reinterpret_cast<const unsigned char *>(cmd);
    const auto *xyz=reinterpret_cast<const float (*)[3]>(baseBytes+0x18);
    const int stOffset=0x18+triCount*36;
    const int colOffset=stOffset+triCount*24;
    const auto *st=reinterpret_cast<const float (*)[2]>(baseBytes+stOffset);
    const auto *color=reinterpret_cast<const unsigned int *>(baseBytes+colOffset);

    RB_SetTessTechnique(cmd->material,2);
    const StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetupPass(&localCtx,0);
    unsigned int origStateBits[2]={0,0};
    if(!isUI3D){
        RB_SetUIStencilState((cmd->bits&1u)!=0,cmd->stencilValue,origStateBits);
    }

    int remaining=cmd->triCount;
    while(remaining!=0){
        const int batch=(remaining<=0x5554)?remaining:0x5554;
        remaining-=batch;
        Store_EnsureTessSpace(batch*3,batch*3);
        unsigned short base=static_cast<unsigned short>(tess.vertexCount);
        for(int t=0;t<batch;++t){
            const int idx=tess.indexCount;
            tess.indices[idx+0]=base;
            tess.indices[idx+1]=static_cast<unsigned short>(base+1);
            tess.indices[idx+2]=static_cast<unsigned short>(base+2);
            tess.indexCount=idx+3;

            GfxVertex *v=&tess.verts[base];
            const unsigned int col=*color;
            v[0].xyzw[0]=xyz[0][0]; v[0].xyzw[1]=xyz[0][1]; v[0].xyzw[2]=xyz[0][2]; v[0].xyzw[3]=1.0f;
            v[0].normal=0x3ffe7f7fu; v[0].color=col; v[0].texCoord[0]=st[0][0]; v[0].texCoord[1]=st[0][1];

            v[1].xyzw[0]=xyz[1][0]; v[1].xyzw[1]=xyz[1][1]; v[1].xyzw[2]=xyz[1][2]; v[1].xyzw[3]=1.0f;
            v[1].normal=0x3ffe7f7fu; v[1].color=col; v[1].texCoord[0]=st[1][0]; v[1].texCoord[1]=st[1][1];

            v[2].xyzw[0]=xyz[2][0]; v[2].xyzw[1]=xyz[2][1]; v[2].xyzw[2]=xyz[2][2]; v[2].xyzw[3]=1.0f;
            v[2].normal=0x3ffe7f7fu; v[2].color=col; v[2].texCoord[0]=st[2][0]; v[2].texCoord[1]=st[2][1];

            base=static_cast<unsigned short>(base+3);
            xyz+=3;
            st+=3;
            ++color;
        }
        tess.vertexCount=base;
    }
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    if(!isUI3D && ((cmd->bits&1u)!=0 || cmd->stencilValue!=0)){
        gfxCmdBufState.blendState=nullptr;
        gfxCmdBufState.depthStencilState=nullptr;
        gfxCmdBufState.rasterizerState=nullptr;
    }
}

// 140731910  gfx_d3d/rb_backend.cpp:4002 (CoDMPServer_PC 00A560C0)
// Original Store MP 140731910, ZM 14072F4C0, SP 1405D26F0 (server RB_DrawTrianglesCmd 00A560C0).
void RB_DrawTrianglesCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdDrawTriangles *>(execState->cmd);
    const int vc=cmd->vertexCount;
    const auto *baseBytes=reinterpret_cast<const unsigned char *>(cmd);
    const int xyzwOff=0x18;
    const int normOff=0x18+vc*16;
    const int colOff=normOff+vc*12;
    const int stOff=colOff+vc*4;
    const int idxOff=stOff+vc*8;
    RB_DrawTriangles_Internal(
        cmd->material,
        cmd->techType,
        cmd->indexCount,
        reinterpret_cast<const unsigned short *>(baseBytes+idxOff),
        cmd->vertexCount,
        reinterpret_cast<const float (*)[4]>(baseBytes+xyzwOff),
        reinterpret_cast<const float (*)[3]>(baseBytes+normOff),
        reinterpret_cast<const unsigned int *>(baseBytes+colOff),
        reinterpret_cast<const float (*)[2]>(baseBytes+stOff));
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// 1407319A0  gfx_d3d/rb_backend.cpp:4088 (CoDMPServer_PC 00A56130)
// Original Store MP 1407319A0, ZM 14072F550, SP 1405D2780 (server RB_SetCustomConstantCmd 00A56130).
void RB_SetCustomConstantCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdSetCustomConstant *>(execState->cmd);
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const unsigned int type=cmd->type;
    gfxCmdBufSourceState.input.consts[type][0]=cmd->vec[0];
    gfxCmdBufSourceState.input.consts[type][1]=cmd->vec[1];
    gfxCmdBufSourceState.input.consts[type][2]=cmd->vec[2];
    gfxCmdBufSourceState.input.consts[type][3]=cmd->vec[3];
    ++gfxCmdBufSourceState.constVersions[type];
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 140731A20  gfx_d3d/rb_backend.cpp:4104 (CoDMPServer_PC 00A56170)
// Original Store MP 140731A20, ZM 14072F5D0, SP 1405D2800 (server RB_SetMaterialColorCmd 00A56170).
void RB_SetMaterialColorCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdSetMaterialColor *>(execState->cmd);
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    gfxCmdBufSourceState.input.consts[0x2e][0]=cmd->color[0];
    gfxCmdBufSourceState.input.consts[0x2e][1]=cmd->color[1];
    gfxCmdBufSourceState.input.consts[0x2e][2]=cmd->color[2];
    gfxCmdBufSourceState.input.consts[0x2e][3]=cmd->color[3];
    ++gfxCmdBufSourceState.constVersions[0x2e];
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 140731A90  gfx_d3d/rb_backend.cpp:4138 (CoDMPServer_PC 00A561D0)
// Original Store MP 140731A90, ZM 14072F640, SP 1405D2870 (server RB_BeginViewCmd 00A561D0).
void RB_BeginViewCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdBeginView *>(execState->cmd);
    R_BeginView(&gfxCmdBufSourceState,&cmd->sceneDef,cmd->viewParms);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 140731AD0  gfx_d3d/rb_backend.cpp:4153 (CoDMPServer_PC 00A56210)
// Original Store MP 140731AD0, ZM 14072F680, SP 1405D28B0 (server RB_SetViewportCmd 00A56210 with R_SetViewportStruct 00A8EC00 inlined).
void RB_SetViewportCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdSetViewport *>(execState->cmd);
    gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
    gfxCmdBufSourceState.viewportIsDirty=true;
    gfxCmdBufSourceState.sceneViewport=cmd->viewport;
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 140731B20  gfx_d3d/rb_backend.cpp:4169 (CoDMPServer_PC 00A56250)
// Original Store MP 140731B20, ZM 14072F6D0, SP 1405D2900 (server RB_SetScissorCmd 00A56250 with R_SetScissorStruct / R_ClearScissorStruct inlined).
void RB_SetScissorCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdSetScissor *>(execState->cmd);
    if(cmd->enabled!=0){
        gfxCmdBufSourceState.viewportIsDirty=true;
        gfxCmdBufSourceState.scissorEnabled=true;
        gfxCmdBufSourceState.scissorViewport=cmd->scissor;
        gfxCmdBufSourceState.scissorViewport.x+=gfxCmdBufSourceState.sceneViewport.x;
        gfxCmdBufSourceState.scissorViewport.y+=gfxCmdBufSourceState.sceneViewport.y;
    } else {
        gfxCmdBufSourceState.viewportIsDirty=true;
        gfxCmdBufSourceState.scissorEnabled=false;
    }
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 140731BA0  gfx_d3d/rb_backend.cpp:4189 (CoDMPServer_PC 00A562B0)
// Original Store MP 140731BA0, ZM 14072F750, SP 1405D2980 (server RB_ResolveCompositeCmd 00A562B0).
void RB_ResolveCompositeCmd(GfxRenderCommandExecState *execState){
    if(tess.indexCount!=0)
        RB_EndTessSurface();
    const auto *cmd=static_cast<const GfxCmdResolveComposite *>(execState->cmd);

    const unsigned char fb=r_glob.frameBuffer;
    gfxCmdBufSourceState.viewportBehavior=s_renderTargetBehavior[fb];
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[fb].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[fb].height;
    StoreCmdBufContext localCtx=gfxCmdBufContext;
    R_SetRenderTarget(&localCtx,fb);
    cmd->callback(store_renderTargets[0x19].image);
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 140731C40  gfx_d3d/rb_backend.cpp:4209 (CoDMPServer_PC 00A56310)
void RB_PCCopyImageGenMIPCmd(GfxRenderCommandExecState *execState)
{
    const auto *cmd=static_cast<const GfxCmdPCCopyImageGenMIP *>(execState->cmd);
    GfxImage *image=cmd->image;
    ID3D11Resource *res=nullptr;
    T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,ID3D11Resource **),&res);
    unsigned int texDesc[11]={};
    T6_COM_CALL(res,10,void(WINAPI *)(ID3D11Resource *,unsigned int *),texDesc);
    IUnknown_Release(res);
    if(texDesc[7]!=0||texDesc[0]!=256||texDesc[1]!=256){
        IUnknown_Release(image->texture.basemap);
        texDesc[0]=256;
        texDesc[1]=256;
        texDesc[2]=0;
        texDesc[3]=1;
        texDesc[4]=28;
        texDesc[5]=1;
        texDesc[6]=0;
        texDesc[7]=0;
        texDesc[8]=0x28;
        texDesc[9]=0;
        texDesc[10]=1;
        ID3D11Resource *newTex=nullptr;
        do{
            T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Resource **),texDesc,nullptr,&newTex);
        }while(alwaysfails!=0);
        unsigned int srvDesc[6]={texDesc[4],4u,0u,0xFFFFFFFFu,0u,0u};
        do{
            T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),newTex,srvDesc,&image->texture.basemap);
        }while(alwaysfails!=0);
        IUnknown_Release(newTex);
    }
    ID3D11Resource *dstRes=nullptr;
    T6_COM_CALL(cmd->image->texture.basemap,7,void(WINAPI *)(void *,ID3D11Resource **),&dstRes);
    ID3D11Resource *srcRes=nullptr;
    T6_COM_CALL(store_renderTargets[25].colorView,7,void(WINAPI *)(void *,ID3D11Resource **),&srcRes);
    T6_COM_CALL(DX(context),46,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Resource *,unsigned int,unsigned int,unsigned int,unsigned int,ID3D11Resource *,unsigned int,const void *),dstRes,0u,0u,0u,0u,srcRes,0u,nullptr);
    T6_COM_CALL(DX(context),54,void(WINAPI *)(ID3D11DeviceContext *,ID3D11ShaderResourceView *),cmd->image->texture.basemap);
    IUnknown_Release(dstRes);
    IUnknown_Release(srcRes);
    cmd->callback(cmd->job);
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

// 140735890  gfx_d3d/rb_backend.cpp:6139 (CoDMPServer_PC 00A5A470)
// Original Store MP 140735890, ZM 140733440, SP 1405D6790 (server RB_ProjectionSetCmd 00A5A470).
void RB_ProjectionSetCmd(GfxRenderCommandExecState *execState){
    const auto *cmd=static_cast<const GfxCmdProjectionSet *>(execState->cmd);
    if(cmd->projection==0){
        if(tess.indexCount!=0)
            RB_EndTessSurface();
        R_Set2D(&gfxCmdBufSourceState);
    } else if(cmd->projection==1){
        if(tess.indexCount!=0)
            RB_EndTessSurface();
        Store_Set3DView(&gfxCmdBufSourceState);
    }
    execState->cmd=reinterpret_cast<const char *>(execState->cmd)+static_cast<const GfxCmdHeader *>(execState->cmd)->byteCount;
}

// 1407366F0  gfx_d3d/rb_backend.cpp:8352 (CoDMPServer_PC 00A5AB50)
void RB_CallExecuteRenderCommands()
{
    GfxBackEndData *data=backEndData;
    if((data->drawType&0x12u)!=0){
        if(data->viewInfoCount!=0&&gfxDrawMethod.drawScene!=0){
            RB_CompositeSceneGroup();
            data=backEndData;
        }
        RB_UI3D_RenderToTexture(data->cmds,&data->rbUI3D,&gfxCmdBufInput);
        R_InitCmdBufSourceState(&gfxCmdBufSourceState,&gfxCmdBufInput,0);
        gfxCmdBufSourceState.input.data=backEndData;
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        unsigned char fb=r_glob.frameBuffer;
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[fb];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[fb].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[fb].height;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,fb);
        ++gfxCmdBufSourceState.constVersions[155];
        ++gfxCmdBufSourceState.constVersions[156];
        gfxCmdBufSourceState.sceneViewport.x=0;
        gfxCmdBufSourceState.sceneViewport.y=0;
        gfxCmdBufSourceState.sceneViewport.width=vidConfig.displayWidth;
        gfxCmdBufSourceState.sceneViewport.height=vidConfig.displayHeight;
        for(int k=0;k<4;++k){
            gfxCmdBufSourceState.input.consts[155][k]=0.0f;
            gfxCmdBufSourceState.input.consts[156][k]=0.0f;
        }
        data=backEndData;
        // Store slots: 40 the arrow (142C47EB0), 33 the UI3D target when it exists (142C47E78, kept otherwise)
        gfxCmdBufSourceState.input.codeImages[40]=(store_ui3dArrowImage!=nullptr)?store_ui3dArrowImage:store_whiteImage;
        if(store_renderTargets[17].image!=nullptr){
            gfxCmdBufSourceState.input.codeImages[33]=store_renderTargets[17].image;
        }
        RB_UI3D_SetShaderConstants(&gfxCmdBufSourceState,&data->rbUI3D);
        RB_QRCode_SetShaderConstants(&gfxCmdBufSourceState,&data->rbQRCode);
        if(data->cmds!=nullptr){
            RB_ExecuteRenderCommandsLoop(data->cmds,nullptr);
        }
        if(tess.indexCount!=0){
            RB_EndTessSurface();
        }
        R_ShutdownCmdBufState(&gfxCmdBufState);
        if(gfxCmdBufState.prim.indexBuffer!=nullptr){
            gfxCmdBufState.prim.indexBuffer=nullptr;
            T6_COM_CALL(gfxCmdBufState.prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned int,unsigned int),nullptr,57u,0u);
        }
        R_ClearAllStreamSources(&gfxCmdBufState.prim);
        data=backEndData;
    }
    unsigned int fenceIdx=DX(nextFence);
    data->endFrameFence=DX(fencePool)[fenceIdx];
    DX(nextFence)=(fenceIdx+1u)&7u;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),28,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),data->endFrameFence);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 140736950  gfx_d3d/rb_backend.cpp (not in the server under this name; file inferred: the render thread, with the rest of rb_backend.cpp's Store-only code)
void RB_RenderThreadFrame()
{
    int startTime=Sys_Milliseconds();
    RB_BeginFrame(s_renderThreadBackEndData);
    EnterCriticalSection(&s_criticalSectionDxDevice);
    const void *compCmds=backEndData->compositingCmds;
    if(compCmds!=nullptr){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[25].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[25].height;
        gfxCmdBufSourceState.viewportBehavior=1;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,25);
        R_Set2D(&gfxCmdBufSourceState);
        RB_ExecuteRenderCommandsLoop(compCmds,nullptr);
        R_ShutdownCmdBufState(&gfxCmdBufState);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    RB_Draw3D();
    unsigned int drawType=backEndData->drawType;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    RB_CallExecuteRenderCommands();
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    store_renderFrameTime=Sys_Milliseconds()-startTime;
    backEndData=nullptr;
    SetEvent(store_renderCompletedEvent);
    SetEvent(store_backendEvent);
    EnterCriticalSection(&s_criticalSectionDxDevice);
    if((drawType&2u)!=0){
        RB_SwapBuffers();
        if(s_gammaNeedUpdate||(r_ignorehwgamma!=nullptr&&r_ignorehwgamma->modified)){
            s_gammaNeedUpdate=false;
            const_cast<dvar_t *>(r_ignorehwgamma)->modified=false;
            if(!Dvar_GetBool(r_ignorehwgamma)&&vidConfig.deviceSupportsGamma){
                RB_SetGammaRamp();
            }
        }
    }
    store_swapFrameTime=Sys_Milliseconds()-store_renderFrameTime-startTime;
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    R_CheckAndApplyVidRestart();
}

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
// compare mask in one 64-bit value, and draws a surface type above 10 never: the loop does not advance (bugs.tsv
// B0085).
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
        default:  // the index is not advanced: bugs.tsv B0085
            break;
        }
    }
}
#endif
