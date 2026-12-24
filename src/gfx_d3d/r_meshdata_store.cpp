// gfx_d3d/r_meshdata.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_meshdata.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14075A9D0  gfx_d3d/r_meshdata.cpp:132 (CoDMPServer_PC 00A84920)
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
    D3D11_MAPPED_SUBRESOURCE mapped{};
    do{
        T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),vb,0u,mapType,0u,&mapped);
    }while(alwaysfails!=0);
    mesh->vb.verts=static_cast<unsigned char *>(mapped.pData);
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
        EnterCriticalSection(&s_criticalSectionDxDevice);
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned int),mesh->vb.buffer,0u);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
        mesh->vb.verts=nullptr;
    }
    mesh->indexCount=6;
    mesh->vb.used=128;
}
#endif
