// gfx_d3d/r_rendercmds.cpp, enhanced, Direct3D (P0113, B0123; Store MP and ZM): the meshes' index buffers are released
// with their vertex buffers. The original releases only the vertex buffers. Everything else is
// src/gfx_d3d/r_rendercmds_store.cpp; the Vulkan renderer's is in enhanced/gfx_vk/r_rendercmds.cpp.
#if defined(T6_STORE) && !defined(T6_EXPLICIT)
#define T6_SOURCE "gfx_d3d/r_rendercmds.cpp"
#include "gfx_d3d/r_store_local.h"

// src: Store MP 14071B610, ZM 1407191C0
void R_FreeRenderBuffers()
{
    for(int i=0;i<2;++i){
        VirtualFree(g_codeMesh[i].indices,0,0x8000);
        g_codeMesh[i].indices=nullptr;
        if(g_codeMesh[i].vb.buffer!=nullptr){
            do{
                IUnknown_Release(g_codeMesh[i].vb.buffer);
                bool retry=alwaysfails!=0;
                g_codeMesh[i].vb.buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
        if(g_codeMesh[i].ib!=nullptr){
            IUnknown_Release(g_codeMesh[i].ib);
            g_codeMesh[i].ib=nullptr;
        }
        VirtualFree(g_codeMesh[i].vb.verts,0,0x8000);
        g_codeMesh[i].vb.verts=nullptr;
    }
    for(int i=0;i<2;++i){
        GfxBackEndData *data=&s_backEndData[i];
        GfxMeshData *markMesh=&data->markMesh;
        data->endFence=nullptr;
        VirtualFree(markMesh->vb.verts,0,0x8000);
        markMesh->vb.verts=nullptr;
        VirtualFree(markMesh->indices,0,0x8000);
        markMesh->indices=nullptr;
        if(markMesh->vb.buffer!=nullptr){
            do{
                IUnknown_Release(markMesh->vb.buffer);
                bool retry=alwaysfails!=0;
                markMesh->vb.buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
        if(markMesh->ib!=nullptr){
            IUnknown_Release(markMesh->ib);
            markMesh->ib=nullptr;
        }
    }
    for(int i=0;i<4;++i){
        GfxMeshData *mesh=&gfxMeshGlob.fullSceneViewMesh[i].meshData;
        VirtualFree(mesh->indices,0,0x8000);
        mesh->indices=nullptr;
        if(mesh->vb.buffer!=nullptr){
            do{
                IUnknown_Release(mesh->vb.buffer);
                bool retry=alwaysfails!=0;
                mesh->vb.buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
        if(mesh->ib!=nullptr){
            IUnknown_Release(mesh->ib);
            mesh->ib=nullptr;
        }
    }
    for(int i=0;i<2;++i){
        GfxMeshData *glassMesh=&(&s_backEndData[i])->glassMesh;
        VirtualFree(glassMesh->vb.verts,0,0x8000);
        glassMesh->vb.verts=nullptr;
        VirtualFree(glassMesh->indices,0,0x8000);
        glassMesh->indices=nullptr;
        if(glassMesh->vb.buffer!=nullptr){
            do{
                IUnknown_Release(glassMesh->vb.buffer);
                bool retry=alwaysfails!=0;
                glassMesh->vb.buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
        if(glassMesh->ib!=nullptr){
            IUnknown_Release(glassMesh->ib);
            glassMesh->ib=nullptr;
        }
    }
}
#endif
