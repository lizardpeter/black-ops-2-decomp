// gfx_d3d/r_qrcode.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_qrcode.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14073C4C0  gfx_d3d/r_qrcode.cpp:36 (CoDMPServer_PC 00A630C0)
void R_QRCode_SetupBackendData(GfxQRCodeBackend *qrcodeBackend)
{
    for(int i=0;i<12;++i){
        float s=gQRCodeScaleFactors[i];
        qrcodeBackend->scale[i][0]=s;
        qrcodeBackend->scale[i][1]=s;
        qrcodeBackend->scale[i][2]=0.0f;
        qrcodeBackend->scale[i][3]=0.0f;
    }
}
#endif
