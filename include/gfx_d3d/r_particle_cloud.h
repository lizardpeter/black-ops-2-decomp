// include/gfx_d3d/r_particle_cloud.h: R_CreateParticleCloudBuffer's geometry (src/gfx_d3d/r_buffer_store.cpp), shared
// with the Vulkan renderer's version of the function (enhanced/gfx_vk/r_buffers.cpp), which makes the same two
// buffers from it. Original code: the comments in r_buffer_store.cpp describe it.
#ifndef T6_GFX_D3D_R_PARTICLE_CLOUD_H
#define T6_GFX_D3D_R_PARTICLE_CLOUD_H
#include <math.h>
#include <stdlib.h>

struct ParticleCloudVertex {short xyz[3];short corner;};

// Fills both halves of the vertex buffer and both index lists, drawing on rand() in the original's order.
inline void R_BuildParticleCloud(ParticleCloudVertex verts[2][1024*4],unsigned short indices[2][1024*6]) {
    unsigned short shift=0x1ff;
    unsigned slot=0;
    int particle=0;
    unsigned short *index0=indices[0],*index1=indices[1];
    ParticleCloudVertex *ordered=verts[1];
    for(int x=0;x<8;++x) {
        const float baseX=static_cast<float>(x)*0.25f;
        for(int y=0;y<8;++y) {
            const float baseY=static_cast<float>(y)*0.25f;
            for(int z=0;z<16;++z) {
                ParticleCloudVertex *const shuffled=&verts[0][slot*4];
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
}
#endif
