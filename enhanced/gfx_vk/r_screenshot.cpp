// enhanced/gfx_vk/r_screenshot.cpp: gfx_d3d/r_screenshot.cpp's read of the back buffer for the Vulkan renderer: the
// faithful file (src/gfx_d3d/r_screenshot_store.cpp) with the copy into a staging texture made by the render thread.
// Its original functions that need no change are declared, not repeated.
#define T6_SOURCE "gfx_d3d/r_screenshot.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_pipeline_state_store.h"  // GfxImage, for engine_objects.h
#include "enhanced/gfx_vk/vk_renderer.h"
#include "enhanced/gfx_vk/engine_objects.h"

// 14073CC00  gfx_d3d/r_screenshot.cpp:650 (CoDMPServer_PC 00A641A0)
// Vulkan.
bool R_GetBackBufferData(int x,int y,int width,int height,int bytesPerPixel,unsigned char *buffer)
{
    (void)x;
    (void)y;
    (void)bytesPerPixel;
    // Vulkan: the back buffer copied by the render thread at the end of its next frame into a staging texture (the
    // swapchain is never multisampled, so there is no resolve), which stays mapped (R_VkReadBackBuffer)
    gfxvk::StagingTexture *stagingTex=R_VkReadBackBuffer();
    if(stagingTex==nullptr){
        return false;
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    mapped.pData=stagingTex->buffer.memory.mapped;
    mapped.RowPitch=stagingTex->rowPitch;
    mapped.DepthPitch=stagingTex->depthPitch;
    // the copy is the swapchain's size; one smaller than the picture asked for (a resize under way) would be read
    // past its end, so there is no picture
    if(width>static_cast<int>(stagingTex->width)||height>static_cast<int>(stagingTex->height)){
        gfxvk::ReleaseStagingTexture(&gfxvk::g_renderer->textures,stagingTex,gfxvk::ReleaseFrame());
        return false;
    }
    const auto *srcBytes=static_cast<const unsigned char *>(mapped.pData);
    unsigned char *dstBytes=buffer;
    if(height>0){
        ptrdiff_t rowStep=static_cast<int>(mapped.RowPitch)-width*4;
        for(int row=0;row<height;++row){
            for(int col=0;col<width;++col){
                dstBytes[0]=srcBytes[2];
                dstBytes[1]=srcBytes[1];
                dstBytes[2]=srcBytes[0];
                srcBytes+=4;
                dstBytes+=3;
            }
            srcBytes+=rowStep;
        }
    }
    gfxvk::ReleaseStagingTexture(&gfxvk::g_renderer->textures,stagingTex,gfxvk::ReleaseFrame());
    return true;
}

// 14073C5F0: the faithful function
void R_ResampleImageDown1D(int oldSize,int newSize,int stride,int bytesPerPixel,const unsigned char *src,unsigned char *dst);

// 14073C7F0: the faithful function
void R_UpsampleImage1D(int oldSize,int newSize,int stride,int bytesPerPixel,unsigned char *src,unsigned char *dst);

// 14073CA60: the faithful function
void R_ResampleImage(int oldWidth,int oldHeight,int newWidth,int newHeight,int bytesPerPixel,unsigned char *data);

// 14073CEB0: the faithful function
unsigned char *R_TakeResampledScreenshot(int width,int height,int bytesPerPixel,int headerSize);
#endif
