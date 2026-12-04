// gfx_d3d/r_drawsurf.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_drawsurf.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14073DFE0  gfx_d3d/r_drawsurf.cpp:284 (CoDMPServer_PC 00A66CA0)
void R_SortDrawSurfs(unsigned long long *drawSurfList,int surfCount)
{
    if(surfCount<2){
        return;
    }
    unsigned long long *loStack[30];
    unsigned long long *hiStack[30];
    int stackPos=0;
    unsigned long long *lo=drawSurfList;
    unsigned long long *hi=drawSurfList+(surfCount-1);
    for(;;){
        int size=static_cast<int>(hi-lo)+1;
        if(size<=8){
            while(hi>lo){
                unsigned long long maxVal=*lo;
                unsigned long long *maxPtr=lo;
                for(unsigned long long *p=lo+1;p<=hi;++p){
                    unsigned long long v=*p;
                    if(maxVal<v){
                        maxPtr=p;
                        maxVal=v;
                    }
                }
                unsigned long long tmp=*maxPtr;
                *maxPtr=*hi;
                *hi=tmp;
                --hi;
            }
        }else{
            int mid=size/2;
            unsigned long long pivot=lo[mid];
            lo[mid]=*lo;
            *lo=pivot;
            unsigned long long *i=lo;
            unsigned long long *j=hi+1;
            for(;;){
                do{
                    ++i;
                }while(i<=hi&&*i<=pivot);
                unsigned long long vJ;
                do{
                    vJ=*(j-1);
                    --j;
                }while(lo<j&&pivot<=vJ);
                if(j<i){
                    break;
                }
                unsigned long long tmp=*i;
                *i=vJ;
                *j=tmp;
            }
            unsigned long long tmp=*lo;
            *lo=*j;
            *j=tmp;
            long long leftBytes=((reinterpret_cast<char *>(j)-reinterpret_cast<char *>(lo))-8)&~7LL;
            long long rightBytes=(reinterpret_cast<char *>(hi)-reinterpret_cast<char *>(i))&~7LL;
            if(leftBytes>=rightBytes){
                if(lo<=j){
                    loStack[stackPos]=lo;
                    hiStack[stackPos]=j-1;
                    ++stackPos;
                }
                if(i<hi){
                    lo=i;
                    continue;
                }
            }else{
                if(i<hi){
                    loStack[stackPos]=i;
                    hiStack[stackPos]=hi;
                    ++stackPos;
                }
                hi=j-1;
                if(lo<hi){
                    continue;
                }
            }
        }
        --stackPos;
        if(stackPos<0){
            break;
        }
        lo=loStack[stackPos];
        hi=hiStack[stackPos];
    }
}

// 14073DAC0  gfx_d3d/r_drawsurf.cpp:477 (CoDMPServer_PC 00A65680)
// B0043: frontEndDataOut->codeMeshCount is not decremented if scene.drawSurfCount[region] overflows maxDrawSurfCount[region].
void R_AddCodeMeshDrawSurf(Material *material,unsigned short *indices,unsigned int indexCount,unsigned int argOffset,unsigned int argCount,const char *fxName,unsigned int region,bool enableDepthHack)
{
    (void)fxName;
    const MaterialTechniqueSet *techSet=material->techniqueSet;
    if(techSet->techniques[gfxDrawMethod.emissiveTechType]==nullptr){
        return;
    }
    if((material->gameFlags&2u)!=0){
        return;
    }
    GfxBackEndData *data=frontEndDataOut;
    int codeMeshIdx=__sync_fetch_and_add(GfxBackEndData_codeMeshCount(data),1);
    if(static_cast<unsigned int>(codeMeshIdx)>=0x800u){
        return;
    }
    FxCodeMeshData *codeMesh=&GfxBackEndData_codeMeshes(data)[codeMeshIdx];
    codeMesh->triCount=indexCount/3u;
    codeMesh->indices=indices;
    codeMesh->argCount=static_cast<unsigned short>(argCount);
    codeMesh->argOffset=static_cast<unsigned short>(argOffset);
    unsigned int finalRegion;
    if(enableDepthHack){
        finalRegion=(region==24u)?27u:region;
    }else{
        unsigned char sortKey=material->sortKey;
        finalRegion=region+(sortKey==24u?2u:0u)+(sortKey==48u?1u:0u);
    }
    int surfIdx=__sync_fetch_and_add(&scene.drawSurfCount[finalRegion],1);
    if(surfIdx>=scene.maxDrawSurfCount[finalRegion]){
        __sync_fetch_and_sub(&scene.drawSurfCount[finalRegion],1);
        return;
    }
    unsigned long long *drawSurf=&scene.drawSurfs[finalRegion][surfIdx];
    if(drawSurf==nullptr){
        return;
    }
    unsigned long long val=material->drawSurf;
    val=(val&~0xFFFFULL)|static_cast<unsigned short>(codeMeshIdx);
    val=(val&0xFFBFFFFFFE00FFFFULL)|((static_cast<unsigned long long>(enableDepthHack?1u:0u)|0xB000000000ULL)<<16);
    *drawSurf=val;
}

// 14073DC30  gfx_d3d/r_drawsurf.cpp:581 (CoDMPServer_PC 00A659E0)
// B0043: frontEndDataOut->codeMeshCount is not decremented if scene.drawSurfCount[region] overflows maxDrawSurfCount[region].
void R_AddCodeMeshDrawSurf_UseIndices(Material *material,unsigned short *indices,unsigned int indexCount,unsigned int argOffset,unsigned int argCount,const char *fxName,unsigned int region,bool enableDepthHack,bool superflare)
{
    (void)argOffset;
    (void)argCount;
    (void)fxName;
    (void)region;
    const MaterialTechniqueSet *techSet=material->techniqueSet;
    if(techSet->techniques[gfxDrawMethod.emissiveTechType]==nullptr){
        return;
    }
    if((material->gameFlags&2u)!=0){
        return;
    }
    GfxBackEndData *data=frontEndDataOut;
    int codeMeshIdx=__sync_fetch_and_add(GfxBackEndData_codeMeshCount(data),1);
    if(static_cast<unsigned int>(codeMeshIdx)>=0x800u){
        return;
    }
    FxCodeMeshData *codeMesh=&GfxBackEndData_codeMeshes(data)[codeMeshIdx];
    codeMesh->indices=indices;
    codeMesh->triCount=indexCount/3u;
    codeMesh->argOffset=0;
    codeMesh->argCount=0;
    unsigned int finalRegion;
    if(enableDepthHack){
        finalRegion=27u;
    }else if(superflare&&Dvar_GetInt(r_superflare_drawlist)!=0){
        finalRegion=28u;
    }else{
        unsigned char sortKey=material->sortKey;
        finalRegion=(sortKey==24u?26u:24u)+(sortKey==48u?1u:0u);
    }
    int surfIdx=__sync_fetch_and_add(&scene.drawSurfCount[finalRegion],1);
    if(surfIdx>=scene.maxDrawSurfCount[finalRegion]){
        __sync_fetch_and_sub(&scene.drawSurfCount[finalRegion],1);
        return;
    }
    unsigned long long *drawSurf=&scene.drawSurfs[finalRegion][surfIdx];
    if(drawSurf==nullptr){
        return;
    }
    unsigned long long val=material->drawSurf;
    val=(val&~0xFFFFULL)|static_cast<unsigned short>(codeMeshIdx);
    val=(val&0xFFBFFFFFFE00FFFFULL)|((static_cast<unsigned long long>(enableDepthHack?1u:0u)|0xB000000000ULL)<<16);
    *drawSurf=val;
}

// 14073DDE0  gfx_d3d/r_drawsurf.cpp:771 (CoDMPServer_PC 00A66010)
// B0043: frontEndDataOut->codeMeshCount is not decremented if scene.drawSurfCount[15] overflows maxDrawSurfCount[15].
FxCodeMeshData *R_AddGlassDrawSurf(Material *material,unsigned short *indices,unsigned int indexCount,unsigned long long **retDrawSurf)
{
    GfxBackEndData *data=frontEndDataOut;
    int codeMeshIdx=__sync_fetch_and_add(GfxBackEndData_codeMeshCount(data),1);
    if(static_cast<unsigned int>(codeMeshIdx)>=0x800u){
        *retDrawSurf=nullptr;
        return nullptr;
    }
    FxCodeMeshData *codeMesh=&GfxBackEndData_codeMeshes(data)[codeMeshIdx];
    codeMesh->indices=indices;
    codeMesh->triCount=indexCount/3u;
    int surfIdx=__sync_fetch_and_add(&scene.drawSurfCount[15],1);
    if(surfIdx>=scene.maxDrawSurfCount[15]){
        __sync_fetch_and_sub(&scene.drawSurfCount[15],1);
        codeMesh->argOffset=0;
        codeMesh->argCount=0;
        codeMesh->lightingInfo.lightingHandle=0;
        *retDrawSurf=nullptr;
        return nullptr;
    }
    codeMesh->argOffset=0;
    codeMesh->argCount=0;
    codeMesh->lightingInfo.lightingHandle=0;
    unsigned long long *drawSurf=&scene.drawSurfs[15][surfIdx];
    if(drawSurf==nullptr){
        *retDrawSurf=nullptr;
        return nullptr;
    }
    unsigned long long val=material->drawSurf;
    val=(val&~0xFFFFULL)|static_cast<unsigned short>(codeMeshIdx);
    val=(val&0xFEFFFFFFFFFFFFFFULL)|0x02FFF0003E000000ULL;
    *drawSurf=val;
    *retDrawSurf=drawSurf;
    return codeMesh;
}

// 14073DEE0  gfx_d3d/r_drawsurf.cpp:920 (CoDMPServer_PC 00A664F0)
bool R_AddParticleCloudDrawSurf(unsigned int cloudIndex,Material *material)
{
    const MaterialTechniqueSet *techSet=material->techniqueSet;
    if(techSet->techniques[gfxDrawMethod.emissiveTechType]==nullptr){
        return false;
    }
    unsigned char sortKey=material->sortKey;
    unsigned int region=(sortKey==24u?26u:24u)+(sortKey==48u?1u:0u);
    int surfIdx=__sync_fetch_and_add(&scene.drawSurfCount[region],1);
    if(surfIdx>=scene.maxDrawSurfCount[region]){
        __sync_fetch_and_sub(&scene.drawSurfCount[region],1);
        return false;
    }
    unsigned long long *drawSurf=&scene.drawSurfs[region][surfIdx];
    if(drawSurf==nullptr){
        return false;
    }
    unsigned long long val=material->drawSurf;
    val=(val&~0xFFFFULL)|static_cast<unsigned short>(cloudIndex);
    val=(val&0xFFDFFFFFFFFFFFFFULL)|0x00D0000000000000ULL;
    *drawSurf=val;
    return true;
}
#endif
