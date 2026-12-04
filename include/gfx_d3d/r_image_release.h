#pragma once
#ifdef T6_STORE
struct GfxImage;
struct StoreRenderTarget {
    GfxImage *image;
    void *colorView;
    void *depthView;
    unsigned short width, height;
    unsigned tail;
};
static_assert(sizeof(StoreRenderTarget)==32, "Store render target stride");
void Image_Release(GfxImage *image);
void R_ShutdownRenderTargets(); // name from IW3/IW4 (r_rendertarget.cpp), which does the same; the server has no counterpart
#endif
