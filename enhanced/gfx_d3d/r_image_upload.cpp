// Enhanced gfx_d3d/r_image.cpp's uploads (Direct3D; the faithful ones are src/gfx_d3d/r_image_upload_native.cpp, the
// Vulkan renderer's enhanced/gfx_vk/r_image.cpp):
// - Store_ImageUploadData: the 8-byte formats' rows are 8 bytes a texel (P0045, B0118);
// - Store_ImageUploadVolume: a mip of a 3D texture is one subresource holding every depth slice, so it is mapped once
//   and each slice copied at its depth pitch, with each format's real slice size (P0045, B0119).
#define T6_SOURCE "gfx_d3d/r_image.cpp"
#if defined(T6_STORE) && !defined(T6_EXPLICIT)
#include "gfx_d3d/r_dx.h"
#include "universal/win_common.h"
#include <string.h>

struct GfxImage;
namespace {
const unsigned char *Bytes(const GfxImage *image) { return reinterpret_cast<const unsigned char *>(image); }
unsigned Read16(const GfxImage *image, unsigned offset) {
    const auto *p=Bytes(image)+offset; return p[0] | (unsigned(p[1])<<8);
}
unsigned Mip(unsigned n,unsigned mip) { n >>= mip & 31; return n ? n : 1; }
ID3D11Resource *GetResource(GfxImage *image) {
    ID3D11View *view; memcpy(&view, image, sizeof(view));
    ID3D11Resource *res; ID3D11View_GetResource(view,&res); return res;
}
// A row of texels (step 1) or of 4x4 blocks (step 4) for the DXGI formats the original uploads; 0 for the others.
// B0118: R16G16B16A16_FLOAT (10) and R16G16B16A16_UNORM (11) are 8 bytes a texel, as the engine's own mip-size table
// (Image_GetCardMemoryAmountForMipLevel) and the Vulkan renderer have them; the original gave them 4.
unsigned RowBytes(unsigned fmt,unsigned w,unsigned &step) {
    step=1;
    switch(fmt) {
    case 10: case 11: return w*8;
    case 28: case 35: case 41: return w*4;
    case 65: return w;
    case 71: step=4; return ((w+3)>>2)*8;
    case 74: case 77: step=4; return ((w+3)>>2)*16;
    case 85: return w*2;
    default: return 0;
    }
}
}

// src: Store MP 1407770F0, ZM 140774C30 Store_ImageUploadVolume. B0119: the original mapped each slice z as
// subresource z * levels + mip (another mip, or none) with WRITE_DISCARD, unchecked, and stepped the source by a slice
// table without formats 10, 11 and 35. A 3D texture's mip is one subresource: mapped once (only if Map succeeds), each
// slice's rows copied at z * DepthPitch, the source stepped by the slice's rows.
extern "C" void Store_ImageUploadVolume(GfxImage *image,unsigned format,unsigned mip,const unsigned char *pixels)
{
    const unsigned w=Mip(Read16(image,0x18),mip), h=Mip(Read16(image,0x1a),mip), d=Mip(Read16(image,0x1c),mip);
    unsigned step; const unsigned row=RowBytes(format,w,step);
    if(!row) return;
    const unsigned rows=(h-1)/step+1;
    auto *resource=GetResource(image);
    Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
    D3D11_MAPPED_SUBRESOURCE mapped={};
    if(ID3D11DeviceContext_Map(DX(context),resource,mip,D3D11_MAP_WRITE_DISCARD,0,&mapped)>=0 && mapped.pData!=nullptr) {
        for(unsigned z=0;z<d;++z) {
            auto *dst=static_cast<unsigned char *>(mapped.pData)+static_cast<__SIZE_TYPE__>(z)*mapped.DepthPitch;
            for(unsigned y=0;y<rows;++y) {
                memcpy(dst,pixels,row); dst+=mapped.RowPitch; pixels+=row;
            }
        }
        ID3D11DeviceContext_Unmap(DX(context),resource,mip);
    }
    Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
    IUnknown_Release(resource);
}

// src: Store MP 140777440, ZM 140774F80 Store_ImageUploadData: the faithful upload with RowBytes above.
extern "C" void Store_ImageUploadData(GfxImage *image,unsigned format,int face,int mip,const unsigned char *pixels)
{
    if(Bytes(image)[8]==4) { Store_ImageUploadVolume(image,format,mip,pixels); return; }
    unsigned step; const unsigned row=RowBytes(format,Mip(Read16(image,0x18),mip),step);
    if(!row) return;
    auto *resource=GetResource(image);
    unsigned desc[11];
    T6_COM_CALL(resource,10,void(WINAPI *)(ID3D11Resource *,unsigned *),desc);
    const unsigned sub=static_cast<unsigned>(face)*desc[2]+static_cast<unsigned>(mip);
    Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
    T6_COM_CALL(DX(context),48,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Resource *,unsigned,const void *,const void *,unsigned,unsigned),resource,sub,nullptr,pixels,row,0);
    Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
    IUnknown_Release(resource);
}
#endif
