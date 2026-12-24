// gfx_d3d/r_rendercmds.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_rendercmds.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14071B300  gfx_d3d/r_rendercmds.cpp (not in the server under this name; file inferred: with the server's R_InitGlassRenderBuffers (r_rendercmds.cpp:629) and s_backEndData)
void R_InitRenderBuffers()
{
    for(int i=0;i<2;++i){
        R_InitDynamicMesh(&g_codeMesh[i],0xF000,0x6000,0x20);
        void *verts=Store_SkinVirtualAlloc(0xC0000);
        if(verts==nullptr){
            Store_SkinAllocFatal();
        }
        g_codeMesh[i].vb.verts=static_cast<unsigned char *>(verts);
    }
    for(int i=0;i<2;++i){
        GfxBackEndData *data=&s_backEndData[i];
        data->codeMeshPtr=&g_codeMesh[i];
        GfxMeshData *markMesh=&data->markMesh;
        R_InitDynamicMesh(markMesh,0x2400,0x1800,0x2C);
        void *verts0=Store_SkinVirtualAlloc(0x42000);
        if(verts0==nullptr){
            Store_SkinAllocFatal();
        }
        // Bug B0044: original allocates 0x42000 bytes twice and assigns both pointers to markMesh->vb.verts.
        markMesh->vb.verts=static_cast<unsigned char *>(verts0);
        void *verts1=Store_SkinVirtualAlloc(0x42000);
        if(verts1==nullptr){
            Store_SkinAllocFatal();
        }
        markMesh->vb.verts=static_cast<unsigned char *>(verts1);
        for(unsigned short viewIdx=0;viewIdx<4;++viewIdx){
            for(unsigned short devIdx=0;devIdx<33;++devIdx){
                GfxCmdBuf *cb=&data->workerData[viewIdx].cmdBuf[devIdx];
                cb->device=DX(cmdBuf)[viewIdx].context[devIdx];
                cb->commandList=&DX(cmdBuf)[viewIdx].list[devIdx];
                cb->viewIndex=viewIdx;
                cb->deviceIndex=devIdx;
            }
        }
    }
    for(int i=0;i<4;++i){
        GfxQuadMeshData *quad=&gfxMeshGlob.fullSceneViewMesh[i];
        R_InitDynamicMesh(&quad->meshData,6,4,32);
        float h=static_cast<float>(static_cast<int>(vidConfig.displayHeight));
        float w=static_cast<float>(static_cast<int>(vidConfig.displayWidth));
        quad->x=0.0f;
        quad->y=0.0f;
        quad->width=w;
        quad->height=h;
#ifdef T6_STORE_SP
        R_SetQuadMeshData(quad,0.0f,0.0f,w,h);
#else
        R_SetQuadMeshData(&quad->meshData,0.0f,0.0f,w,h);
#endif
    }
    for(int i=0;i<2;++i){
        GfxMeshData *glassMesh=&(&s_backEndData[i])->glassMesh;
        if(glassMesh->vertSize!=0){
            R_InitDynamicVertexBufferState(&glassMesh->vb,glassMesh->vb.total);
        }
    }
    for(int i=0;i<2;++i){
        for(int j=0;j<4;++j){
            s_viewInfo[i][j].postFxInfo=&s_postFxInfo[i][j];
            s_viewInfo[i][j].drawList=s_drawLists[i][j];
            s_viewInfo[i][j].input=&s_cmdBufInput[i][j];
        }
    }
}

// 14071B610  gfx_d3d/r_rendercmds.cpp (not in the server under this name; file inferred: with the server's R_FreeGlassRenderBuffers (r_rendercmds.cpp:641))
// Only the meshes' vertex buffers are released; their index buffers (R_InitDynamicMesh) leak (bugs.tsv B0123).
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
    }
}
#endif
