// enhanced/gfx_vk/r_meshdata.cpp: gfx_d3d/r_meshdata.cpp's quad mesh for the Vulkan renderer: the faithful function
// (src/gfx_d3d/r_meshdata_store.cpp) with its Map and Unmap the renderer's (vk_buffer.h). R_InitRenderBuffers fills each
// full-scene quad once, into a new buffer (WRITE_DISCARD); a later call would map WRITE_NO_OVERWRITE and write the same
// four vertices at the start again (used stays 128), as the faithful function does.
#define T6_SOURCE "gfx_d3d/r_meshdata.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"

// 14075A9D0, Vulkan: mapType 4 is WRITE_DISCARD (the next copy), 5 WRITE_NO_OVERWRITE (the current one).
#ifdef T6_STORE_SP
void R_SetQuadMeshData(GfxQuadMeshData *quad,float x,float y,float w,float h)
{
    quad->x=x;
    quad->y=y;
    quad->width=w;
    quad->height=h;
    GfxMeshData *const mesh=&quad->meshData;
#else
void R_SetQuadMeshData(GfxMeshData *mesh,float x,float y,float w,float h)
{
#endif
    unsigned int mapType=(mesh->vb.used!=0)?5u:4u;
    ID3D11Buffer *vb=mesh->vb.buffer;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    gfxvk::Renderer *renderer=gfxvk::g_renderer;
    mesh->vb.verts=static_cast<unsigned char *>(gfxvk::MapEngineBuffer(&renderer->buffers,reinterpret_cast<gfxvk::EngineBuffer *>(vb),
        mapType==4u,renderer->device.frameNumber));
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    unsigned int *idxWords=reinterpret_cast<unsigned int *>(mesh->indices);
    idxWords[0]=0x00000003u;
    idxWords[1]=0x00020002u;
    idxWords[2]=0x00010000u;
    auto *verts=reinterpret_cast<GfxVertex *>(mesh->vb.verts);
    float x1=x+w;
    float y1=y+h;
    verts[0].xyzw[0]=x;
    verts[0].xyzw[1]=y;
    verts[0].xyzw[2]=0.0f;
    verts[0].xyzw[3]=1.0f;
    verts[0].color=0xFFFFFFFFu;
    verts[0].texCoord[0]=0.0f;
    verts[0].texCoord[1]=0.0f;
    verts[0].normal=0x3FFE7F7Fu;

    verts[1].xyzw[0]=x1;
    verts[1].xyzw[1]=y;
    verts[1].xyzw[2]=0.0f;
    verts[1].xyzw[3]=1.0f;
    verts[1].color=0xFFFFFFFFu;
    verts[1].texCoord[0]=1.0f;
    verts[1].texCoord[1]=0.0f;
    verts[1].normal=0x3FFE7F7Fu;

    verts[2].xyzw[0]=x1;
    verts[2].xyzw[1]=y1;
    verts[2].xyzw[2]=0.0f;
    verts[2].xyzw[3]=1.0f;
    verts[2].color=0xFFFFFFFFu;
    verts[2].texCoord[0]=1.0f;
    verts[2].texCoord[1]=1.0f;
    verts[2].normal=0x3FFE7F7Fu;

    verts[3].xyzw[0]=x;
    verts[3].xyzw[1]=y1;
    verts[3].xyzw[2]=0.0f;
    verts[3].xyzw[3]=1.0f;
    verts[3].color=0xFFFFFFFFu;
    verts[3].texCoord[0]=0.0f;
    verts[3].texCoord[1]=1.0f;
    verts[3].normal=0x3FFE7F7Fu;

    if(mesh->vb.verts!=nullptr){
        mesh->vb.verts=nullptr;  // Unmap: nothing to do, the buffer stays mapped
    }
    mesh->indexCount=6;
    mesh->vb.used=128;
}
#endif
