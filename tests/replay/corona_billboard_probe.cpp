#include "gfx_d3d/r_store_local.h"

GfxVertex *RB_SetTessQuad(unsigned int);
materialCommands_t tess;
GfxCmdBufSourceState gfxCmdBufSourceState;
extern "C" {
int store_uiRefresh_hiresActive;
float store_uiRefresh_hiresX,store_uiRefresh_hiresY;
}

#define MS __attribute__((ms_abi))
extern "C" int CompareBillboards(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Quad=GfxVertex *(MS *)(unsigned);
    using Billboard=void (MS *)(Corona *,unsigned,float,int);
    auto &original=*reinterpret_cast<materialCommands_t *>(image+rvas[2]);
    auto &source=*reinterpret_cast<GfxCmdBufSourceState *>(image+rvas[3]);
    auto *hires=image+rvas[4];
    unsigned random=seed;
    auto sample=[&](){
        random=1664525u*random+1013904223u;
        return static_cast<int>(random)/134217728.0f;
    };
    GfxViewParms view={};
    GfxLightCorona light={};
    Corona corona={};
    corona.info=&light;
    for(int i=0;i<3;++i){
        light.origin[i]=sample();
        view.origin[i]=sample();
    }
    for(auto &row:view.viewProjectionMatrix.m) for(float &value:row) value=sample();
    if(seed%3==0){
        const float edge[]={0.0f,0.00099f,0.001f,-0.001f,1.0f,-1.0f,0.0001f};
        for(int i=0;i<3;++i) view.viewProjectionMatrix.m[i][3]=0.0f;
        view.viewProjectionMatrix.m[3][3]=edge[seed%7];
    }
    source.viewParms3D=gfxCmdBufSourceState.viewParms3D=&view;
    source.renderTargetWidth=gfxCmdBufSourceState.renderTargetWidth=seed%19?1920:0;
    source.renderTargetHeight=gfxCmdBufSourceState.renderTargetHeight=1080;
    *reinterpret_cast<int *>(hires)=store_uiRefresh_hiresActive=seed&1;
    *reinterpret_cast<float *>(hires+4)=store_uiRefresh_hiresX=sample();
    *reinterpret_cast<float *>(hires+8)=store_uiRefresh_hiresY=sample();
    const unsigned color=random;
    const int index=8+seed%101,base=4+seed%151;
    original.indexCount=tess.indexCount=index;
    original.vertexCount=tess.vertexCount=base;
    memset(original.verts+base-1,0x62,10*sizeof(GfxVertex));
    memset(tess.verts+base-1,0x62,10*sizeof(GfxVertex));
    memset(original.indices+index-1,0x32,14*sizeof(unsigned short));
    memset(tess.indices+index-1,0x32,14*sizeof(unsigned short));
    auto equal=[&](){
        return original.indexCount==tess.indexCount&&original.vertexCount==tess.vertexCount&&
               !memcmp(original.indices+index-1,tess.indices+index-1,14*sizeof(unsigned short))&&
               !memcmp(original.verts+base-1,tess.verts+base-1,10*sizeof(GfxVertex));
    };
    GfxVertex *ref=reinterpret_cast<Quad>(image+rvas[0])(color);
    GfxVertex *ours=RB_SetTessQuad(color);
    if(ref-original.verts!=ours-tess.verts||!equal()) return 1;
    const int query=seed&2;
    const float radius=sample();
    reinterpret_cast<Billboard>(image+rvas[1])(&corona,color,radius,query);
    RB_TessCoronaBillboard(&corona,color,radius,query);
    return equal()?0:2;
}
