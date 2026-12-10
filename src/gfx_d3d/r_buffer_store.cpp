#define T6_SOURCE "gfx_d3d/r_buffers.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_buffer_store.h"
#include "universal/dvar.h"
#include <string.h>
#include <math.h>
#include <stdlib.h>
extern "C" int alwaysfails;  // universal/assertive.cpp: always 0; the engine's D3D calls loop do { } while (alwaysfails)
extern const dvar_t *store_imageCreateDvar;
extern "C" {
extern GfxVertexBufferState store_skinnedVertexPool[2];
extern ID3D11Buffer *store_particleCloudVertexBuffer;
extern ID3D11Buffer *store_particleCloudIndexBuffer;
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
// 140738DA0  gfx_d3d/r_buffers.cpp (the Xbox 360 client's R_CreateParticleCloudBuffer, by its place in
// R_CreateForInitOrReset and the two buffers it fills)
// The particle cloud's geometry (rain, snow): 1024 particles as quads, built once. The vertex buffer's first half
// has each particle's position in a jittered 8 x 8 x 16 grid, stored in a shuffled order (a 10-bit shift register);
// its second half has a random velocity per particle (two Gaussian pairs, the fourth value unused), in order. Every
// vertex carries its corner number in the fourth component. The index buffer draws both halves.
void R_CreateParticleCloudBuffer() {
    struct CloudVertex {short xyz[3];short corner;};
    unsigned short indices[2][1024*6];
    CloudVertex verts[2][1024*4];
    static_assert(sizeof(indices)==0x6000&&sizeof(verts)==0x10000,"particle cloud buffers");
    unsigned short shift=0x1ff;
    unsigned slot=0;
    int particle=0;
    unsigned short *index0=indices[0],*index1=indices[1];
    CloudVertex *ordered=verts[1];
    for(int x=0;x<8;++x) {
        const float baseX=static_cast<float>(x)*0.25f;
        for(int y=0;y<8;++y) {
            const float baseY=static_cast<float>(y)*0.25f;
            for(int z=0;z<16;++z) {
                CloudVertex *const shuffled=&verts[0][slot*4];
                shift=static_cast<unsigned short>((shift>>1)^(-(shift&1)&0x240));
                slot=shift&0x3ffu;
                float value[6];
                value[0]=static_cast<float>(rand())*0x1.0002p-17f+baseX-1.0f;
                value[1]=static_cast<float>(rand())*0x1.0002p-17f+baseY-1.0f;
                const int depth=rand();
                value[2]=static_cast<float>(depth)*0x1.0002p-18f+static_cast<float>(z)*0.125f-1.0f;
                // two points in the unit disc, the polar Box-Muller way; a point at the centre divides by zero and
                // comes out as -1 below (bugs.tsv B0059)
                float a,b,lengthSq;
                do {
                    a=static_cast<float>(rand())*0x1p-15f;a=a+a-1.0f;
                    b=static_cast<float>(rand())*0x1p-15f;b=b+b-1.0f;
                    lengthSq=b*b+a*a;
                } while(lengthSq>1.0f);
                const float scale=sqrtf(logf(lengthSq)*-2.0f/lengthSq);
                float second=scale*b,first=scale*a;
                float c,d,lengthSq2;
                do {
                    c=static_cast<float>(rand())*0x1p-15f;c=c+c-1.0f;
                    d=static_cast<float>(rand())*0x1p-15f;d=d+d-1.0f;
                    lengthSq2=d*d+c*c;
                } while(lengthSq2>1.0f);
                float third=sqrtf(logf(lengthSq2)*-2.0f/lengthSq2)*c;
                // a quarter of each, clamped to -1..1 (a NaN becomes -1)
                first*=0.25f;
                if(!(first>=1.0f)) {if(!(first>-1.0f)) first=-1.0f;} else first=1.0f;
                second*=0.25f;
                if(!(second>=1.0f)) {if(!(second>-1.0f)) second=-1.0f;} else second=1.0f;
                third*=0.25f;
                if(!(third>=1.0f)) {if(!(third>-1.0f)) third=-1.0f;} else third=1.0f;
                value[3]=first;value[4]=second;value[5]=third;
                short packed[6];
                for(int i=0;i<6;++i) packed[i]=static_cast<short>(static_cast<int>(value[i]*32767.0f));
                for(int corner=0;corner<4;++corner) {
                    const short cornerBits=static_cast<short>(corner*0x2000);
                    shuffled[corner].xyz[0]=packed[0];shuffled[corner].xyz[1]=packed[1];shuffled[corner].xyz[2]=packed[2];
                    shuffled[corner].corner=cornerBits;
                    ordered[corner].xyz[0]=packed[3];ordered[corner].xyz[1]=packed[4];ordered[corner].xyz[2]=packed[5];
                    ordered[corner].corner=cornerBits;
                }
                ordered+=4;
                const unsigned short base0=static_cast<unsigned short>(particle<<2);
                const unsigned short base1=static_cast<unsigned short>((particle+0x400)<<2);
                index0[0]=base0;index0[1]=static_cast<unsigned short>(base0+1);index0[2]=static_cast<unsigned short>(base0+2);
                index0[3]=static_cast<unsigned short>(base0+2);index0[4]=static_cast<unsigned short>(base0+1);index0[5]=static_cast<unsigned short>(base0+3);
                index1[0]=base1;index1[1]=static_cast<unsigned short>(base1+1);index1[2]=static_cast<unsigned short>(base1+2);
                index1[3]=static_cast<unsigned short>(base1+2);index1[4]=static_cast<unsigned short>(base1+1);index1[5]=static_cast<unsigned short>(base1+3);
                index0+=6;index1+=6;
                ++particle;
            }
        }
    }
    CreateBuffer(&store_particleCloudVertexBuffer,0x10000,1,1,0,verts,true);
    CreateBuffer(&store_particleCloudIndexBuffer,0x6000,1,2,0,indices,true);
}
#endif
