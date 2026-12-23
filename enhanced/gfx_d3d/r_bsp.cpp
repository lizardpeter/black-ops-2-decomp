// enhanced/gfx_d3d/r_bsp.cpp: the world's layered surfaces get the normal transforms their shaders expect (P0093,
// records/bugs.tsv B0076). The faithful file is src/gfx_d3d/r_bsp_store.cpp.
//
// A layered surface's vertices carry, per extra layer with a normal map, the matrix that turns the layer's normal-map
// slope into the base layer's tangent frame: four bytes at the end of the vertex in stream 1 (vd1). Every layered
// pixel shader reads them as the rows of that matrix, x' = dot(n, T.xy), y' = dot(n, T.zw). The map compiler wrote
// them in another order: the diagonal first, then the off-diagonal, so an unrotated layer's bumps come out as
// (x + y, 0). For a layer whose UVs are mirrored against the base's it also negated the diagonal. The two are told
// apart by the determinant, +1 or -1 (never nearer 0 than 0.98 on the maps measured, docs/assets/maps.md).
//
// The maps and their shaders are the game's own files, so the vertices are put right when a world is set: vd1 is
// copied, each transform rewritten, and the copy uploaded in place of the loader's buffer. The zone's own data stays
// as loaded. The formats are only known here: the loader uploads vd1 before it reads the surfaces.
//
// Also here: the release of a world's buffers when its zone goes (P0094), called by DB_RemoveGfxWorld.
#define T6_SOURCE "gfx_d3d/r_bsp.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_buffer_store.h"
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/engine_objects.h"
#endif

namespace {

const unsigned FIRST_WORLD_DECL=4;    // the vertex declaration of worldVertFormat 0 (R_DrawBspDrawSurfsLit)
const unsigned TRANSFORM_SIZE=4;      // R8G8B8A8_UNORM
// normal transforms per worldVertFormat (source table 1409182F0): always the vertex's last bytes
const unsigned char s_transformCount[12]={0,0,1,0,1,2,0,1,2,0,1,2};

void ReleaseBuffer(ID3D11Buffer *&buffer)
{
    if(buffer==nullptr)
        return;
#ifdef T6_VULKAN
    if(gfxvk::g_renderer!=nullptr)  // without one its buffers went with it
        gfxvk::ReleaseEngineBuffer(&gfxvk::g_renderer->buffers,reinterpret_cast<gfxvk::EngineBuffer *>(buffer),
                                   gfxvk::ReleaseFrame());
#else
    IUnknown_Release(buffer);
#endif
    buffer=nullptr;
}

// (diagonal, off-diagonal) as stored to the matrix's rows; a byte b holds b / 255 * 2 - 1, so 255 - b negates it
void ConvertTransform(const unsigned char *in,unsigned char *out)
{
    const int a=2*in[0]-255,b=2*in[1]-255,c=2*in[2]-255,d=2*in[3]-255;
    const bool mirrored=a*b-c*d<0;
    out[0]=static_cast<unsigned char>(mirrored ? 255-in[0] : in[0]);
    out[1]=in[2];
    out[2]=in[3];
    out[3]=static_cast<unsigned char>(mirrored ? 255-in[1] : in[1]);
}

// Rewrites the transforms of every vertex a layered surface uses, from the zone's vd1 into its copy: surfaces share
// vertices, and reading the original makes converting one twice harmless. The indices say which vertices those are
// (many surfaces' vertexCount is 0). Returns false when no surface has a transform.
bool ConvertNormalTransforms(const GfxWorld *world,unsigned char *copy)
{
    const GfxWorldDraw &draw=world->draw;
    const StoreBspSurfNode *surfaces=reinterpret_cast<const StoreBspSurfNode *>(world->dpvs.surfaces);  // GfxSurface
    bool any=false;
    for(int i=0;i<world->surfaceCount;++i){
        const srfTriangles_t &tris=surfaces[i].tris;
        const Material *material=surfaces[i].material;
        const unsigned format=material!=nullptr && material->techniqueSet!=nullptr
            ? material->techniqueSet->worldVertFormat : 0;
        if(format>=sizeof(s_transformCount) || s_transformCount[format]==0)
            continue;
        const unsigned indexCount=tris.triCount*3u;
        if(tris.baseIndex<0 || tris.vertexDataOffset1<0
            || static_cast<unsigned>(tris.baseIndex)+indexCount>static_cast<unsigned>(draw.indexCount))
            continue;
        const unsigned stride=s_vertexDataStride1[FIRST_WORLD_DECL+format];
        const unsigned transforms=s_transformCount[format];
        const unsigned short *indices=draw.indices+tris.baseIndex;
        for(unsigned k=0;k<indexCount;++k){
            const size_t end=static_cast<size_t>(tris.vertexDataOffset1)+(indices[k]+static_cast<size_t>(1))*stride;
            if(end>draw.vertexDataSize1)
                continue;
            for(unsigned t=1;t<=transforms;++t)
                ConvertTransform(draw.vd1.data+end-t*TRANSFORM_SIZE,copy+end-t*TRANSFORM_SIZE);
            any=true;
        }
    }
    return any;
}

void FixNormalTransforms(GfxWorld *world)
{
    GfxWorldDraw &draw=world->draw;
    // no buffer: nothing is drawn (the image-creation dvar is off)
    if(draw.vd1.vb==nullptr || draw.vd1.data==nullptr || draw.indices==nullptr || draw.vertexDataSize1==0)
        return;
    unsigned char *copy=static_cast<unsigned char *>(
        VirtualAlloc(nullptr,draw.vertexDataSize1,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(copy==nullptr)
        return;
    memcpy(copy,draw.vd1.data,draw.vertexDataSize1);
    if(ConvertNormalTransforms(world,copy)){
        ID3D11Buffer *converted=nullptr;
        Load_VertexBuffer(&converted,copy,static_cast<int>(draw.vertexDataSize1));
        if(converted!=nullptr){
            ReleaseBuffer(draw.vd1.vb);
            draw.vd1.vb=converted;  // released like the loader's, at the unload
        }
    }
    VirtualFree(copy,0,MEM_RELEASE);
}

}  // namespace

// Everything the loader (or the conversion above) created for a world, for its remove handler (P0094, bugs.tsv B0186):
// both vertex streams, the indices and each static model's baked vertex colours, one buffer per level of detail.
// On a normal unload R_ShutdownInternal has already released the two streams and cleared their pointers.
void R_ReleaseWorldBuffers(GfxWorld *world)
{
    ReleaseBuffer(world->draw.vd0.vb);
    ReleaseBuffer(world->draw.vd1.vb);
    ReleaseBuffer(world->draw.indexBuffer);
    if(world->dpvs.smodelDrawInsts==nullptr)
        return;
    for(unsigned i=0;i<world->dpvs.smodelCount;++i)
        for(GfxStaticModelLmapVertexInfo &info:world->dpvs.smodelDrawInsts[i].lmapVertexInfo)
            ReleaseBuffer(info.lmapVertexColorsVB);
}

// 140739790: as the faithful R_SetWorldPtr_FastFile, then the world's normal transforms. Unloading a world clears
// rgp.world, so one that is set again without an unload (a map restart) is known by the pointer: its buffer is the
// converted one already.
void R_SetWorldPtr_FastFile(const char *name)
{
    const GfxWorld *previous=rgp.world;
    rgp.world=static_cast<GfxWorld *>(DB_FindXAssetHeader(17,name,true,-1));  // ASSET_TYPE_GFXWORLD
    const AddonMapEnts *addon=g_addonMapEnts;
    if(addon!=nullptr && addon->numSubModels!=0){
        memcpy(addon->models,rgp.world->models,static_cast<size_t>(rgp.world->modelCount)*sizeof(GfxBrushModel));
        rgp.world->models=addon->models;
        rgp.world->modelCount=static_cast<int>(addon->numSubModels);
    }
    rgp.needSortMaterials=true;
    if(rgp.world!=previous)
        FixNormalTransforms(rgp.world);
}
#endif
