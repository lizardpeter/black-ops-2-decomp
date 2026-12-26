// gfx_d3d/r_dpvs.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_dpvs.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dpvs_store.h"

// 00A01C70  gfx_d3d/r_dpvs.cpp:300 (1406F6170)
int DpvsCachedCell::Compare(const void *a,const void *b)
{
    const auto &first=*static_cast<const DpvsCachedCell *>(a);
    const auto &second=*static_cast<const DpvsCachedCell *>(b);
    if(first.cellIndex!=second.cellIndex) return first.cellIndex<second.cellIndex?-1:1;
    if(first.planeIndex!=second.planeIndex) return first.planeIndex<second.planeIndex?-1:1;
    // When indices tie, prefer the visit with more frustum planes.
    if(first.frustumPlaneCount!=second.frustumPlaneCount) return first.frustumPlaneCount>second.frustumPlaneCount?-1:1;
    return 0;
}
#endif
