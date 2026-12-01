#pragma once
#ifdef T6_STORE
#include "gfx_d3d/r_rendercmds.h"  // GfxVertexBufferState
struct ID3D11Buffer;
struct GfxMeshData {
    GfxMeshData *thisPtr;
    unsigned indexCount,totalIndexCount;
    ID3D11Buffer *ib;
    unsigned short *indices;
    GfxVertexBufferState vb;
    unsigned vertSize;
};
struct SkinnedVertsDef;
static_assert(sizeof(GfxVertexBufferState)==24,"Store vertex buffer state");
static_assert(sizeof(GfxMeshData)==64,"Store dynamic mesh data");
void Load_IndexBuffer(ID3D11Buffer **out,void *data,int count);
void Load_VertexBuffer(ID3D11Buffer **out,void *data,int bytes);
void R_InitDynamicVertexBufferState(GfxVertexBufferState *state,int bytes);
void R_InitSkinnedVertexBuffers(SkinnedVertsDef *def);
void R_ShutdownSkinnedVertexBuffers();
void R_InitDynamicMesh(GfxMeshData *mesh,unsigned indexCount,unsigned vertCount,unsigned vertSize);
#endif
