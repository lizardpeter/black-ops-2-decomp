#include "gfx_d3d/r_dpvs_store.h"

GfxDrawMethod gfxDrawMethod;
void R_SetDefaultLitTechTypes();

#define MS __attribute__((ms_abi))
extern "C" MS void *HostSet(void *dest,int value,size_t bytes){return memset(dest,value,bytes);}

extern "C" int CompareDrawMethod(unsigned char *image,const unsigned *rvas)
{
    using Set=void (MS *)();
    using Compare=int (MS *)(const void *,const void *);
    auto *method=reinterpret_cast<GfxDrawMethod *>(image+rvas[2]);
    for(int fill=0;fill<256;fill+=17){
        memset(method,fill,sizeof(*method));
        memset(&gfxDrawMethod,fill,sizeof(gfxDrawMethod));
        reinterpret_cast<Set>(image+rvas[0])();
        R_SetDefaultLitTechTypes();
        if(memcmp(method,&gfxDrawMethod,sizeof(*method))) return 1;
    }
    unsigned random=123;
    auto next=[&](){return random=random*1664525u+1013904223u;};
    for(int i=0;i<65536;++i){
        DpvsCachedCell a,b;
        const unsigned x=next(),y=next();
        memcpy(&a,&x,4);
        memcpy(&b,&y,4);
        if(i&1) b.cellIndex=a.cellIndex;
        if(i&2) b.planeIndex=a.planeIndex;
        if(i&4) b.frustumPlaneCount=a.frustumPlaneCount;
        const int result=reinterpret_cast<Compare>(image+rvas[1])(&a,&b);
        if(DpvsCachedCell::Compare(&a,&b)!=result) return 2;
    }
    return 0;
}
