// gfx_d3d/r_drawsurf.cpp, enhanced, both renderers (P0125, B0043): an effect's mesh or a glass pane whose draw list is
// full takes none of the frame's 2048 mesh slots. The original took the slot first and kept it, so a full list also ate
// the slots of what other lists had room for. A slot can't be given back, since another thread may have the next one by
// then, so the list is looked at first; a list that fills up between the look and the add costs a slot as before.
// The rest is src/gfx_d3d/r_drawsurf_store.cpp.
#define T6_SOURCE "gfx_d3d/r_drawsurf.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

static bool RoomFor(unsigned int region)
{
    return __atomic_load_n(&scene.drawSurfCount[region],__ATOMIC_RELAXED)<scene.maxDrawSurfCount[region];
}

// 14073DAC0  gfx_d3d/r_drawsurf.cpp:477 (CoDMPServer_PC 00A65680)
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
    unsigned int finalRegion;
    if(enableDepthHack){
        finalRegion=(region==24u)?27u:region;
    }else{
        unsigned char sortKey=material->sortKey;
        finalRegion=region+(sortKey==24u?2u:0u)+(sortKey==48u?1u:0u);
    }
    if(!RoomFor(finalRegion)){
        return;
    }
    GfxBackEndData *data=frontEndDataOut;
    int codeMeshIdx=__sync_fetch_and_add(&data->codeMeshCount,1);
    if(static_cast<unsigned int>(codeMeshIdx)>=0x800u){
        return;
    }
    FxCodeMeshData *codeMesh=&data->codeMeshes[codeMeshIdx];
    codeMesh->triCount=indexCount/3u;
    codeMesh->indices=indices;
    codeMesh->argCount=static_cast<unsigned short>(argCount);
    codeMesh->argOffset=static_cast<unsigned short>(argOffset);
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
    unsigned int finalRegion;
    if(enableDepthHack){
        finalRegion=27u;
    }else if(superflare&&Dvar_GetInt(r_superflare_drawlist)!=0){
        finalRegion=28u;
    }else{
        unsigned char sortKey=material->sortKey;
        finalRegion=(sortKey==24u?26u:24u)+(sortKey==48u?1u:0u);
    }
    if(!RoomFor(finalRegion)){
        return;
    }
    GfxBackEndData *data=frontEndDataOut;
    int codeMeshIdx=__sync_fetch_and_add(&data->codeMeshCount,1);
    if(static_cast<unsigned int>(codeMeshIdx)>=0x800u){
        return;
    }
    FxCodeMeshData *codeMesh=&data->codeMeshes[codeMeshIdx];
    codeMesh->indices=indices;
    codeMesh->triCount=indexCount/3u;
    codeMesh->argOffset=0;
    codeMesh->argCount=0;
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
FxCodeMeshData *R_AddGlassDrawSurf(Material *material,unsigned short *indices,unsigned int indexCount,unsigned long long **retDrawSurf)
{
    if(!RoomFor(15)){
        *retDrawSurf=nullptr;
        return nullptr;
    }
    GfxBackEndData *data=frontEndDataOut;
    int codeMeshIdx=__sync_fetch_and_add(&data->codeMeshCount,1);
    if(static_cast<unsigned int>(codeMeshIdx)>=0x800u){
        *retDrawSurf=nullptr;
        return nullptr;
    }
    FxCodeMeshData *codeMesh=&data->codeMeshes[codeMeshIdx];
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
#endif
