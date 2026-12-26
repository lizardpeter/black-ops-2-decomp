// gfx_d3d/rb_postfx.cpp, Store MP and Zombies
#define T6_SOURCE "gfx_d3d/rb_postfx.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "gfx_d3d/rb_postfx_local.h"

// 14075F9C0  Xbox 360 MAP: RB_GenericFilterFX 82CD29F8
void RB_GenericFilterFX(const GfxViewInfo *viewInfo)
{
    const GfxGenericFilter &filter=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo)->genericFilter;
    const GfxMatrix &view=viewInfo->viewParms.viewMatrix;
    const GfxMatrix &projection=viewInfo->viewParms.projectionMatrix;
    GfxMatrix viewProjection;
    for(int row=0;row<4;++row){
        const float *const v=view.m[row];
        for(int col=0;col<4;++col){
            viewProjection.m[row][col]=(v[3]*projection.m[3][col]+v[1]*projection.m[1][col])+
                                        (v[2]*projection.m[2][col]+v[0]*projection.m[0][col]);
        }
    }
    GfxCmdBufSourceState &source=gfxCmdBufSourceState;
    if(store_renderTargets[19].image) source.input.codeImages[34]=store_renderTargets[19].image;
    source.input.codeImages[41]=Image_GetProg(35);
    source.input.codeImages[42]=Image_GetProg(37);
    if(store_renderTargets[17].image) source.input.codeImages[33]=store_renderTargets[17].image;
    RB_UI3D_SetShaderConstants(&source,&viewInfo->rbUI3D);
    RB_QRCode_SetShaderConstants(&source,&viewInfo->rbQRCode);
    Store_CopyCustomCodeConstants(&gfxCmdBufContext);

    auto set=[&](int index,float x,float y,float z,float w){
        float *const value=source.input.consts[index];
        value[0]=x;
        value[1]=y;
        value[2]=z;
        value[3]=w;
        ++source.constVersions[index];
    };
    // B0496: only pass zero runs for each enabled filter, always on the same target.
    for(int i=0;i<8;++i){
        if(!filter.passEnabled[i][0]||!filter.passMaterial[i][0]) continue;
        Store_SetPassTarget(2);
        StoreCmdBufContext context=gfxCmdBufContext;
        R_Resolve(&context,store_renderTargets[7].image);
        for(int j=0;j<3;++j) set(167-j,view.m[0][j],view.m[1][j],view.m[2][j],0.0f);
        set(17,store_renderTargets[2].width,store_renderTargets[2].height,0.0f,0.0f);
        set(18,static_cast<float>(viewInfo->displayViewport.width),static_cast<float>(viewInfo->displayViewport.height),0.0f,0.0f);
        const float *const params=filter.passParam[i][0];
        for(int row=0;row<4;++row){
            memcpy(source.input.consts[169+row],params+4*row,16);
            ++source.constVersions[169+row];
            memcpy(source.input.consts[173+row],viewProjection.m[row],16);
            ++source.constVersions[173+row];
        }
        const float *const origin=viewInfo->viewParms.origin;
        set(177,origin[0],origin[1],origin[2],0.0f);
        R_Set2D(&source);
        if(filter.passQuads[i][0]>0){
            set(178,params[4],params[4],params[4],params[4]);
            RB_DrawSW4Quads(filter.passMaterial[i][0],filter.passQuads[i][0]);
        }else{
            RB_FullScreenFilterWithFlag(filter.passMaterial[i][0],static_cast<unsigned char>(filter.bitFlag[i]));
        }
    }
}
#endif
