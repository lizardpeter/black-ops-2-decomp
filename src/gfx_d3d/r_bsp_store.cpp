// gfx_d3d/r_bsp.cpp, Store build (t6mp_msstore; ZM shares the source)
#define T6_SOURCE "gfx_d3d/r_bsp.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140739790  gfx_d3d/r_bsp.cpp:276 (CoDMPServer_PC 00A31AE0)
// Original Store MP 140739790, ZM 140737340. R_LoadWorld (MP 140739810) calls it once per map start. The server
// asserts rgp.world and that the add-on's models hold the world's (r_bsp.cpp:282, 283); the Store has neither check.
void R_SetWorldPtr_FastFile(const char *name)
{
    rgp.world=static_cast<GfxWorld *>(DB_FindXAssetHeader(17,name,true,-1));  // ASSET_TYPE_GFXWORLD
    const AddonMapEnts *addon=g_addonMapEnts;
    if(addon!=nullptr && addon->numSubModels!=0){
        // a map pack's brush models: its array has room at the start for the world's, which are copied there
        memcpy(addon->models,rgp.world->models,static_cast<size_t>(rgp.world->modelCount)*sizeof(GfxBrushModel));
        rgp.world->models=addon->models;
        rgp.world->modelCount=static_cast<int>(addon->numSubModels);
    }
    rgp.needSortMaterials=true;
}
#endif
