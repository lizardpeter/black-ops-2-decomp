// gfx_d3d/r_add_staticmodel.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_add_staticmodel.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140739BA0  gfx_d3d/r_add_staticmodel.cpp:262 (CoDMPServer_PC 00A5F1B0)
void R_StaticModelCameraDistSort(unsigned short *list,float *dists,unsigned int count)
{
    if(count==0){
        return;
    }
    for(unsigned int i=0;i<count;++i){
        for(unsigned int j=i+1;j<count;++j){
            if(dists[j]>dists[i]){
                unsigned short tmpIdx=list[i];
                list[i]=list[j];
                list[j]=tmpIdx;
                float tmpDist=dists[i];
                dists[i]=dists[j];
                dists[j]=tmpDist;
            }
        }
    }
}

// 14073A210  gfx_d3d/r_add_staticmodel.cpp:635 (CoDMPServer_PC 00A5DC10)
GfxStaticModelId R_GetStaticModelId(int smodelIndex,int lod)
{
    GfxStaticModelId id{};
    id.surfType=3;
    id.objectId=static_cast<unsigned short>(smodelIndex);
    const GfxStaticModelDrawInst *smodelDrawInsts=GfxWorld_smodelDrawInsts(store_world);
    const XModel *model=smodelDrawInsts[smodelIndex].model;
    if(model->numsurfs>0){
        unsigned short surfIndex=model->lodInfo[lod].surfIndex;
        unsigned short numsurfs=model->lodInfo[lod].numsurfs;
        const StoreXSurface *surfaces=&model->surfs[surfIndex];
        for(unsigned int i=0;i<numsurfs;++i){
            if((surfaces[i].flags&0x80u)!=0){
                id.surfType=4;
                break;
            }
        }
    }
    return id;
}

// 14073ABB0  gfx_d3d/r_add_staticmodel.cpp:1329 (CoDMPServer_PC 00A5E420)
void R_SortAllStaticModelSurfacesCamera()
{
    if(Dvar_GetBool(r_sortDrawSurfsStaticModel)){
        R_SortDrawSurfs(scene.drawSurfs[1],scene.drawSurfCount[1]);
        R_SortDrawSurfs(scene.drawSurfs[4],scene.drawSurfCount[4]);
        R_SortDrawSurfs(scene.drawSurfs[17],scene.drawSurfCount[17]);
    }
    R_SortDrawSurfs(scene.drawSurfs[10],scene.drawSurfCount[10]);
    R_SortDrawSurfs(scene.drawSurfs[8],scene.drawSurfCount[8]);
    R_SortDrawSurfs(scene.drawSurfs[20],scene.drawSurfCount[20]);
    R_SortDrawSurfs(scene.drawSurfs[22],scene.drawSurfCount[22]);
}

// 14073B630  gfx_d3d/r_add_staticmodel.cpp:1850 (CoDMPServer_PC 00A5EF40)
void R_FixupSmodelCullOutDists()
{
    GfxWorld *world=store_world;
    if(world==nullptr){
        return;
    }
    unsigned int count=GfxWorld_smodelCount(world);
    for(unsigned int i=0;i<count;++i){
        GfxStaticModelDrawInst *inst=&GfxWorld_smodelDrawInsts(store_world)[i];
        float scale=inst->scale;
        if(scale<=1.0f){
            scale=1.0f;
        }
        float dist=XModelGetLodOutDist(inst->model);
        inst->cullDist=dist*scale;
    }
}
#endif
