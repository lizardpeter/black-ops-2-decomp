// gfx_d3d/r_image_load_common.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_image_load_common.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140777600  gfx_d3d/r_image_load_common.cpp:1817 (CoDMPServer_PC 00AA89E0)
// Store MP 140777600, ZM 140775140, SP 14061CEF0 (server Image_GetPicmip 00AA89E0 + Image_PicmipForSemantic 00A60DB0).
void Image_GetPicmip(const GfxImage *image,Picmip *picmip){
    const auto *raw=reinterpret_cast<const unsigned char *>(image);
    if(raw[0xe]==0){
        const unsigned char semantic=raw[0x9];
        int picmipUsed=0;
        bool usePicmip=false;
        if(semantic<=28){
            if(semantic==2||semantic==10||(semantic>=12&&semantic<=28)){
                picmipUsed=store_imagePicmip;
                usePicmip=true;
            }else if(semantic==5){
                picmipUsed=store_imagePicmipBump;
                usePicmip=true;
            }else if(semantic==8){
                picmipUsed=store_imagePicmipSpec;
                usePicmip=true;
            }
        }
        if(usePicmip){
            picmip->platform[1]=2;
            if(picmipUsed<0){
                picmip->platform[0]=0;
            }else{
                picmip->platform[0]=static_cast<unsigned char>(picmipUsed>3?3:picmipUsed);
            }
            return;
        }
    }
    picmip->platform[0]=0;
    picmip->platform[1]=0;
}
#endif
