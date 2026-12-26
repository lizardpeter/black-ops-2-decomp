#include "command_list_fixture.h"
#include "gfx_d3d/r_draw_commands_store.h"
#include <d3d11.h>
#include "gfx_d3d/r_pipeline_state_store.h"

Material *store_defaultMaterial;
extern "C" {
unsigned char store_colorBytePermute[16];
MS void *HostCopy(void *dst,const void *src,size_t bytes){return memcpy(dst,src,bytes);}
}

extern "C" int CompareDrawCommands(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Composite=void (MS *)(const GfxImage *,const GfxQuad *,int);
    using Picture=void (MS *)(float,float,float,float,float,float,float,float,float,const vec4_t &,Material *);
    using Rotate=void (MS *)(float,float,float,float,float,float,float,float,float,float,const vec4_t &,Material *);
    using Quad=void (MS *)(const vec2_t *,float,const vec4_t &,Material *);
    using UIQuads=void (MS *)(Material *,short,const vec3_t *,const vec2_t *,GfxColor *,int);
    using List=GfxQuadVertex *(MS *)(Material *,int);
    using Constants=void (MS *)(const ShaderConstantSet *);
    for(int i=0;i<16;++i) store_colorBytePermute[i]=4*((seed+i)%4);
    memcpy(image+rvas[11],store_colorBytePermute,16);
    Material fallback={},custom={};
    MaterialTechniqueSet sets[2]={};
    MaterialTextureDef textures[2]={};
    fallback.techniqueSet=sets;
    fallback.textureTable=textures;
    custom.techniqueSet=sets+1;
    custom.textureTable=textures+(seed&1);
    custom.stateFlags=seed&16;
    if(seed&2) sets[1].techniques[3+(seed%2)]=reinterpret_cast<MaterialTechnique *>(&fallback);
    Material *material=seed&4?&custom:nullptr;
    store_defaultMaterial=&fallback;
    *reinterpret_cast<Material **>(image+rvas[10])=store_defaultMaterial;
    const int edges[]={0,1,-1,255,-255,256,-256,1024,-1024,(-2147483647-1)};
    const int stencil=edges[seed%10];
    const short count=short(seed%9);
    GfxQuad quad;
    memset(&quad,seed&255,sizeof(quad));
    auto *texture=reinterpret_cast<GfxImage *>(&quad);
    vec3_t xyz[32];
    vec2_t st[32];
    GfxColor colors[8];
    memset(xyz,(seed*3)&255,sizeof(xyz));
    memset(st,(seed*7)&255,sizeof(st));
    memset(colors,(seed*13)&255,sizeof(colors));
    const vec4_t color={{float(seed%19)*0.1f,-0.1f,0.75f,1.0f}};
    const float w=float(seed)*0.0625f,angle=float(int(seed)-900)*7.5f;
    ShaderConstantSet constants;
    memset(&constants,seed&255,sizeof(constants));
    constants.used=seed;
    for(int i=0;i<7;++i) constants.constantSource[i]=i+13;
    const int sizes[]={104,56,64,56,24+84*count,24+80*count,124};
    for(int i=0;i<7;++i){
        const int margin=int((seed/11)%7)-2;
        CommandListFixture fixture(image,rvas+7,seed,sizes[i]+margin,false);
        auto *entry=image+rvas[i];
        switch(i){
        case 0:
            reinterpret_cast<Composite>(entry)(texture,&quad,stencil);
            R_AddCmdDrawStretchCompositeInternal(texture,quad,stencil);
            break;
        case 1:
            reinterpret_cast<Picture>(entry)(1,2,w,4,5,6,7,8,9,color,material);
            R_AddCmdDrawStretchPicWInternal(1,2,w,4,5,6,7,8,9,color,material);
            break;
        case 2:
            reinterpret_cast<Rotate>(entry)(1,2,w,4,5,6,7,8,9,angle,color,material);
            store_R_AddCmdDrawStretchPicRotateXYInternal(1,2,w,4,5,6,7,8,9,angle,color,material);
            break;
        case 3:
            reinterpret_cast<Quad>(entry)(st,w,color,material);
            R_AddCmdDrawQuadPicWInternal(st,w,color,material);
            break;
        case 4:
            reinterpret_cast<UIQuads>(entry)(material,count,xyz,st,colors,stencil);
            R_AddCmdDrawUIQuadsInternal(material,count,xyz,st,colors,stencil);
            break;
        case 5:{
            auto *a=reinterpret_cast<List>(entry)(material,count);
            auto *b=R_AddCmdDrawQuadList2DInternal(material,count);
            if(bool(a)!=bool(b)||(a&&reinterpret_cast<unsigned char *>(a)-fixture.original!=
                                      reinterpret_cast<unsigned char *>(b)-fixture.reconstructed)) return 6;
            break;
        }
        default:
            reinterpret_cast<Constants>(entry)(&constants);
            R_AddCmdSetShaderConstantSetInternal(&constants);
        }
        if(!fixture.equal()) return i+1;
    }
    return 0;
}
