// gfx_d3d/rb_corona.cpp, Store builds
#define T6_SOURCE "gfx_d3d/rb_corona.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
extern "C" {
extern int store_uiRefresh_hiresActive;
extern float store_uiRefresh_hiresX,store_uiRefresh_hiresY;
}

// 00A41A00  gfx_d3d/rb_corona.cpp:99 (140724330)
GfxVertex *RB_SetTessQuad(unsigned int color)
{
    // B0661: assumes room for four vertices and six indices.
    const unsigned short base=static_cast<unsigned short>(tess.vertexCount);
    Store_EmitQuadIndices(base);
    GfxVertex *verts=tess.verts+base;
    for(int i=0;i<4;++i){
        verts[i].color=color;
        verts[i].texCoord[0]=i==1||i==2?1.0f:0.0f;
        verts[i].texCoord[1]=i>=2?1.0f:0.0f;
        verts[i].normal=0x3ffe7f7f;
    }
    tess.vertexCount+=4;
    return verts;
}

// 00A41AD0  gfx_d3d/rb_corona.cpp:135 (140724430)
void RB_TessCoronaBillboard(Corona *corona,unsigned int color,float radius,int query)
{
    const auto *view=gfxCmdBufSourceState.viewParms3D;
    const auto &m=view->viewProjectionMatrix.m;
    const float *p=corona->info->origin;
    float clip[4];
    for(int i=0;i<4;++i){
        clip[i]=(p[1]*m[1][i]+p[0]*m[0][i])+(p[2]*m[2][i]+m[3][i]);
    }
    // B0662: projection divides by W and render target width before the small-W test.
    const float w=clip[3];
    float halfHeight=radius/w;
    float halfWidth=(float(gfxCmdBufSourceState.renderTargetHeight)*halfHeight)/float(gfxCmdBufSourceState.renderTargetWidth);
    if(store_uiRefresh_hiresActive){
        halfWidth*=store_uiRefresh_hiresX;
        halfHeight*=store_uiRefresh_hiresY;
    }
    GfxVertex *verts=RB_SetTessQuad(color);
    halfWidth*=w;
    halfHeight*=w;
    const float bias=w*-0.00005f;
    float distance=1.0f;
    if(!query){
        const float x=p[0]-view->origin[0],y=p[1]-view->origin[1],z=p[2]-view->origin[2];
        distance=sqrtf(y*y+x*x+z*z);
    }
    for(int i=0;i<4;++i){
        float *v=verts[i].xyzw;
        if(fabsf(w)<=0.001){
            v[0]=v[1]=v[2]=0.0f;
        }else{
            const float invW=1.0f/w;
            v[0]=(i<2?clip[0]+halfWidth:clip[0]-halfWidth)*invW;
            v[1]=(i==1||i==2?clip[1]-halfHeight:clip[1]+halfHeight)*invW;
            v[2]=(clip[2]+bias)*invW;
        }
        v[3]=distance;
    }
}
#endif
