// enhanced/gfx_vk/r_model_lighting.cpp: gfx_d3d/r_model_lighting.cpp's upload of the model lighting volume for the
// Vulkan renderer: the faithful file (src/gfx_d3d/r_model_lighting_store.cpp) with the staging volume's map and its
// copy into the image the renderer's. Its original functions that need no change are declared, not repeated.
#define T6_SOURCE "gfx_d3d/r_model_lighting.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"
#include "enhanced/frame_timing.h"

// 140755480: the faithful function
void R_EncodeLightingSH(const GfxLightingSH &lightingSH,GfxLightingSHQuantized *encodedLightingSH);

// 1407556B0: the faithful function
void R_SetStaticModelLightingConsts(unsigned short lightingHandle,unsigned char visibility,const GfxLightingSHQuantized *lightingSH,float *outLookup,float *outSh0,float *outSh1,float *outSh2);

// 140755DE0: the faithful function
void R_ResetModelLighting();

// 140755EC0: the faithful function
void R_SetModelLightingForSource(unsigned short handle,GfxCmdBufSourceState *source);

// 140755B70  gfx_d3d/r_model_lighting.cpp (not in the server under this name; file inferred: model lighting)
// Vulkan.
void R_UploadModelLighting(const GfxModelLightingPatch *patchList,unsigned int patchCount)
{
    if(patchCount==0){
        return;
    }
    const long long start = FrameTiming_Now();
    int curImg=static_cast<int>(modelLightGlob.currentImage);
    int idx=curImg&1;
    modelLightGlob.currentImage=static_cast<unsigned int>(curImg+1);
    // Vulkan: the staging volume is mapped for its whole life, so the Map (D3D11_MAP_WRITE) hands out its memory and
    // pitches. Map would also wait for a copy from it still on the GPU; there is none as long as this runs once a frame
    // (the two volumes take turns, and BeginFrame has waited for all but the last two frames).
    auto *stagingImg=static_cast<gfxvk::StagingTexture *>(modelLightGlob.stagingImages[idx]);
    EnterCriticalSection(&s_criticalSectionDxDevice);
    modelLightGlob.lockedBox.pData=stagingImg->buffer.memory.mapped;
    modelLightGlob.lockedBox.RowPitch=stagingImg->rowPitch;
    modelLightGlob.lockedBox.DepthPitch=stagingImg->depthPitch;
    if(modelLightGlob.buffer==nullptr){
        size_t bufBytes=static_cast<size_t>(modelLightGlob.lockedBox.DepthPitch)*4u;
        modelLightGlob.buffer=static_cast<unsigned char *>(::operator new[](bufBytes));
        memset(modelLightGlob.buffer,0,static_cast<size_t>(modelLightGlob.lockedBox.DepthPitch)*4u);
    }
    unsigned int depthPitch=modelLightGlob.lockedBox.DepthPitch;
    unsigned int rowPitch=modelLightGlob.lockedBox.RowPitch;
    unsigned int outIdx=0;
    unsigned int zBase=8;
    for(int z=0;z<4;++z){
        unsigned int yOff=zBase;
        for(int y=0;y<4;++y){
            s_modelLightingSampleOffset[outIdx+0]=yOff-8;
            s_modelLightingSampleOffset[outIdx+1]=yOff-4;
            s_modelLightingSampleOffset[outIdx+2]=yOff;
            s_modelLightingSampleOffset[outIdx+3]=yOff+4;
            yOff+=rowPitch;
            outIdx+=4;
        }
        zBase+=depthPitch;
    }
    s_modelLightingRowPitch=rowPitch;
    s_modelLightingDepthDelta=depthPitch-rowPitch*3u;
    for(unsigned int i=0;i<patchCount;++i){
        const GfxModelLightingPatch *patch=&patchList[i];
        unsigned int handle=patch->modelLightingIndex;
        unsigned int xOff=(handle&0x7Fu)<<4;
        unsigned int yRow=((handle>>5)&0x7FFFFFCu)*s_modelLightingRowPitch;
        unsigned char *dst=modelLightGlob.buffer+yRow+xOff;
        R_ConvertModelLightingSample(&patch->colors,dst);
    }
    memcpy(modelLightGlob.lockedBox.pData,modelLightGlob.buffer,static_cast<size_t>(modelLightGlob.lockedBox.DepthPitch)*4u);
    modelLightGlob.lockedBox.pData=nullptr;  // Unmap: nothing to unmap
    // CopyResource into the model lighting image (GetResource: the image a view sees)
    if(gfxvk::PassState *pass=Vk_Pass(DX(context)))
        gfxvk::CopyStagingToImage(pass,stagingImg,gfxvk::TextureOf(modelLightGlob.image));
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    FrameTiming_Add(FRAME_TIMING_VK_LIGHTING, start);
}
#endif
