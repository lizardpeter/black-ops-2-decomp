// gfx_d3d/r_image.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_image.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14073BBA0  gfx_d3d/r_image.cpp (not in the server under this name; file inferred: with the server's Image_Release (r_image.cpp:339))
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
                T6_COM_CALL(fallback->texture.basemap,1,unsigned int(WINAPI *)(void *));
            }
        }
    }
    __sync_fetch_and_add(&store_totalExternalBytes,trackedBytes); // lock xadd at 14073BC8B: added, not subtracted
}

// 14073C040  gfx_d3d/r_image.cpp:1351 (CoDMPServer_PC 00A614A0)
GfxImage *Image_Register_FastFile(const char *imageName,int imageTrack)
{
    (void)imageTrack;
    return static_cast<GfxImage *>(DB_FindXAssetHeader(8,imageName,true,-1));
}

// 14073C060  gfx_d3d/r_image.cpp:1358 (CoDMPServer_PC 00A614D0)
GfxImage *Image_Register(const char *imageName,int imageTrack)
{
    return Image_Register_FastFile(imageName,imageTrack);
}
#endif
