// enhanced/gfx_vk/r_image_store.cpp: the Store's streamed-image release (gfx_d3d/r_image.cpp) for the Vulkan
// renderer: the faithful function (src/gfx_d3d/r_image_store.cpp) with the fallback texture's AddRef the renderer's
// reference.
#define T6_SOURCE "gfx_d3d/r_image.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"

// 14073BBA0, Vulkan: a streamed image that lost its pixels shares the fallback's texture, with a reference of its own
// (the faithful function AddRefs the fallback's view).
void Image_ReleaseStreamed(GfxImage *image)
{
    if(!image->delayLoadPixels){
        return;
    }
    image->delayLoadPixels=false;
    int trackedBytes=image->cardMemory.platform[0];
    image->cardMemory.platform[0]=0;
    image->cardMemory.platform[1]=0;
    if(Dvar_GetBool(store_imageCreateDvar)){
        while(true){
            if(s_streamLock==0){
                if(__sync_add_and_fetch(&s_streamLockCount,1)==1){
                    if(s_streamLock==0){
                        break;
                    }
                }
                __sync_sub_and_fetch(&s_streamLockCount,1);
            }
            Sleep(0);
        }
        bool kept=Image_ReleaseStreamedResources(image);
        __sync_sub_and_fetch(&s_streamLockCount,1);
        if(!kept&&image->mapType==3){
            GfxImage *fallback=store_whiteImage;
            if(image->semantic==5){
                fallback=store_identityNormalMapImage;
            }else if(image->semantic==8){
                fallback=store_blackImage;
            }
            if(fallback!=nullptr&&fallback->texture.basemap!=nullptr){
                image->texture.basemap=fallback->texture.basemap;
                gfxvk::RetainEngineTexture(&gfxvk::g_renderer->textures,gfxvk::TextureOf(fallback));
            }
        }
    }
    __sync_fetch_and_add(&store_totalExternalBytes,trackedBytes); // lock xadd at 14073BC8B: added, not subtracted
}
#endif
