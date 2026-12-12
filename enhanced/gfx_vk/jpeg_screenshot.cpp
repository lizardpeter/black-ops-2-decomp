// enhanced/gfx_vk/jpeg_screenshot.cpp: gfx_d3d/jpeg_screenshot.cpp's tile conversion for the Vulkan renderer: the
// faithful file (src/gfx_d3d/jpeg_screenshot_store.cpp) with the staging copy's map the renderer's. Its original
// functions that need no change are declared, not repeated.
#define T6_SOURCE "gfx_d3d/jpeg_screenshot.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/jpeg_screenshot.h"
#include "gfx_d3d/r_pipeline_state_store.h"  // GfxImage, for engine_objects.h
#include "enhanced/gfx_vk/vk_renderer.h"
#include "enhanced/gfx_vk/engine_objects.h"

extern ID3D11Resource *store_143063C78;  // the staging copy of the tile (rb_backend.cpp)
extern HANDLE store_143063C80;           // set by RB_SwapBuffers once the copy is made
extern CRITICAL_SECTION s_criticalSectionDxDevice;

namespace {

unsigned char ClampToByte(float value)
{
    int v=static_cast<int>(value);
    if(v>=255)
        v=255;
    return v<=0?0:static_cast<unsigned char>(v);
}

// ITU-R BT.601 luma
float Luma(float r,float g,float b)
{
    return r*0.299f+g*0.587f+b*0.114f;
}

}  // namespace

// 1405CD260: waits for the tile's copy, maps it and converts the tile at (x, y) of the frame, clipped to the frame,
// two rows and two columns at a time: four luma samples, and one blue and one red difference from their average.
// Pixels are read as R, G, B bytes. A tile with an odd width or height reads one column or row past the clipped
// tile (inside the mapped texture as long as the tile is smaller than the render target; bugs.tsv B0114).
void HiResScreenshot_draw(int x,int y)
{
    WaitForSingleObject(store_143063C80,INFINITE);
    EnterCriticalSection(&s_criticalSectionDxDevice);
    // Vulkan: the staging copy is mapped for its whole life, and the render thread waited for the copy's frame
    // before setting the event, so the Map (D3D11_MAP_READ, which waits for the copy) hands out its memory and pitch
    const auto *const staging=reinterpret_cast<const gfxvk::StagingTexture *>(store_143063C78);
    D3D11_MAPPED_SUBRESOURCE mapped={};
    mapped.pData=staging->buffer.memory.mapped;
    mapped.RowPitch=staging->rowPitch;
    mapped.DepthPitch=staging->depthPitch;
    int cols=s_jpegTileWidth;
    if(s_jpegFrameWidth<s_jpegTileWidth+x)
        cols=s_jpegFrameWidth-x;
    int rows=s_jpegTileHeight;
    if(s_jpegFrameHeight<s_jpegTileHeight+y)
        rows=s_jpegFrameHeight-y;
    const int stride=s_jpegFrameWidth+16;
    const int halfStride=stride/2;
    const int paddedHeight=s_jpegFrameHeight+16;
    unsigned char *const yuv=s_jpegYuv;
    unsigned char *const yTile=yuv+static_cast<long long>(stride*y)+x;
    const long long chromaTile=static_cast<long long>(x/2)+static_cast<long long>((y/2)*halfStride)
        +static_cast<long long>(paddedHeight*stride);
    unsigned char *const uTile=yuv+chromaTile;
    unsigned char *const vTile=yuv+static_cast<long long>((paddedHeight/2)*halfStride)+chromaTile;
    const unsigned char *const src=static_cast<const unsigned char *>(mapped.pData);
    int yOffset=0;
    for(int row=0;row<rows;row+=2){
        unsigned char *y0=yTile+yOffset;
        unsigned char *y1=y0+stride;
        const long long uvOffset=static_cast<int>((static_cast<unsigned>(row)>>1)*halfStride);
        unsigned char *u=uTile+uvOffset;
        unsigned char *v=vTile+uvOffset;
        for(int col=0;col<cols;col+=2){
            const unsigned i0=mapped.RowPitch*row+col*4;
            const float r0=src[i0],g0=src[static_cast<unsigned long long>(i0)+1],b0=src[static_cast<unsigned long long>(i0)+2];
            y0[0]=ClampToByte(Luma(r0,g0,b0));
            const unsigned i1=mapped.RowPitch*row+4+col*4;
            const float r1=src[i1],g1=src[static_cast<unsigned long long>(i1)+1],b1=src[static_cast<unsigned long long>(i1)+2];
            y0[1]=ClampToByte(Luma(r1,g1,b1));
            const unsigned i2=(row+1)*mapped.RowPitch+col*4;
            const float r2=src[i2],g2=src[static_cast<unsigned long long>(i2)+1],b2=src[static_cast<unsigned long long>(i2)+2];
            y1[0]=ClampToByte(Luma(r2,g2,b2));
            const unsigned i3=col*4+4+(row+1)*mapped.RowPitch;
            const float r3=src[i3],g3=src[static_cast<unsigned long long>(i3)+1],b3=src[static_cast<unsigned long long>(i3)+2];
            y1[1]=ClampToByte(Luma(r3,g3,b3));
            // Cb = (128 - 0.168736 R - 0.331264 G + 0.5 B) over the four pixels, each term a quarter
            const float t0=(32.0f-r0*0.042184f)-g0*0.082816f;
            const float t1=(32.0f-r1*0.042184f)-g1*0.082816f;
            const float t2=(32.0f-r2*0.042184f)-g2*0.082816f;
            const float t3=(32.0f-r3*0.042184f)-g3*0.082816f;
            *u=ClampToByte((((b1+b0)+(b3+b2))*0.125f+t0)+t1+(t3+t2));
            ++u;
            // Cr = (128 + 0.5 R - 0.418688 G - 0.081312 B), the same way
            const float s0=((r0*0.125f+32.0f)-g0*0.104672f)-b0*0.020328f;
            const float s1=((r1*0.125f+32.0f)-g1*0.104672f)-b1*0.020328f;
            const float s2=((r2*0.125f+32.0f)-g2*0.104672f)-b2*0.020328f;
            const float s3=((r3*0.125f+32.0f)-g3*0.104672f)-b3*0.020328f;
            *v=ClampToByte(((s0+s1)+s2)+s3);
            ++v;
            y0+=2;
            y1+=2;
        }
        yOffset+=2*stride;
    }
    // Unmap: nothing to unmap
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}
#endif
