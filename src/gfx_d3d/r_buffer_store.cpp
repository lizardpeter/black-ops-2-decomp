#define T6_SOURCE "gfx_d3d/r_buffers.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_buffer_store.h"
#include "universal/dvar.h"
#include <string.h>
extern "C" int alwaysfails;  // universal/assertive.cpp: always 0; the engine's D3D calls loop do { } while (alwaysfails)
extern const dvar_t *store_imageCreateDvar;
extern "C" {
extern GfxVertexBufferState store_skinnedVertexPool[2];
void *Store_SkinVirtualAlloc(int bytes);
[[noreturn]] void Store_SkinAllocFatal();
}
namespace {
void CreateBuffer(ID3D11Buffer **out,unsigned bytes,unsigned usage,unsigned bind,unsigned access,const void *data,bool initial) {
    const unsigned desc[6]={bytes,usage,bind,access,0,0};
    struct {const void *data;unsigned pitch,slice;} init={data,0,0};
    do {T6_COM_CALL(DX(device),3,HRESULT(WINAPI *)(ID3D11Device *,const unsigned *,const void *,ID3D11Buffer **),desc,initial?&init:nullptr,out);} while(alwaysfails);
}
}
void Load_IndexBuffer(ID3D11Buffer **out,void *data,int count) {
    if(Dvar_GetBool(store_imageCreateDvar)) CreateBuffer(out,static_cast<unsigned>(count)*2u,1,2,0,data,true);
}
void Load_VertexBuffer(ID3D11Buffer **out,void *data,int bytes) {
    if(Dvar_GetBool(store_imageCreateDvar)&&data) CreateBuffer(out,bytes,1,1,0,data,true);
    else *out=nullptr;
}
void R_InitDynamicVertexBufferState(GfxVertexBufferState *state,int bytes) {
    state->total=bytes;state->used=0;
    if(Dvar_GetBool(store_imageCreateDvar)) CreateBuffer(&state->buffer,bytes,2,1,0x10000,nullptr,false);
    state->verts=nullptr;
}
void R_InitSkinnedVertexBuffers(SkinnedVertsDef *def) {
    for(auto &state:store_skinnedVertexPool) {
        unsigned count;memcpy(&count,reinterpret_cast<const unsigned char *>(def)+8,4);
        R_InitDynamicVertexBufferState(&state,static_cast<int>(count<<5));
        auto *mem=static_cast<unsigned char *>(Store_SkinVirtualAlloc(static_cast<int>(state.total)));
        if(!mem) Store_SkinAllocFatal();
        state.verts=mem;
    }
}
void R_ShutdownSkinnedVertexBuffers() {
    for(auto &state:store_skinnedVertexPool) if(state.buffer) {
        do {IUnknown_Release(state.buffer);state.buffer=nullptr;} while(alwaysfails);
        VirtualFree(state.verts,0,0x8000);
        state.verts=nullptr;
    }
}
void R_InitDynamicMesh(GfxMeshData *mesh,unsigned indexCount,unsigned vertCount,unsigned vertSize) {
    mesh->thisPtr=mesh;
    if(Dvar_GetBool(store_imageCreateDvar)) CreateBuffer(&mesh->ib,indexCount*2u,2,2,0x10000,nullptr,false);
    mesh->indices=nullptr;
    auto *indices=static_cast<unsigned short *>(Store_SkinVirtualAlloc(static_cast<int>(indexCount*2u)));
    if(!indices) Store_SkinAllocFatal();
    mesh->indices=indices;
    mesh->totalIndexCount=indexCount;
    mesh->indexCount=0;
    mesh->vertSize=vertSize;
    R_InitDynamicVertexBufferState(&mesh->vb,static_cast<int>(vertCount*vertSize));
}
#endif
