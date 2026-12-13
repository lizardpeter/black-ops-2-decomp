// xanim/xmodel.cpp, Store build (t6mp_msstore; ZM shares the source).
#define T6_SOURCE "xanim/xmodel.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// MP 140210F70, ZM 140212B10 (CoDMPServer_PC 007B93F0, xanim/xmodel.cpp:83; the asset type's release handler,
// 1408E8A48), with XSurfaceReleaseResources (gfx_d3d/r_model.cpp:628) and R_FreeStaticVertexBuffer /
// R_FreeStaticIndexBuffer inlined: each surface's vertex and index buffers released and forgotten.
void XModelReleaseResources(XModel *model)
{
	for (unsigned int i = 0; i < model->numsurfs; ++i)
	{
		StoreXSurface *surf = &model->surfs[i];
		if (surf->vb0)
		{
			ID3D11Buffer *vb = surf->vb0;
			do
			{
				IUnknown_Release(vb);
				vb = nullptr;
			} while (alwaysfails);
			surf->vb0 = nullptr;
		}
		if (surf->ib)
		{
			ID3D11Buffer *ib = surf->ib;
			do
			{
				IUnknown_Release(ib);
				ib = nullptr;
			} while (alwaysfails);
			surf->ib = nullptr;
		}
	}
}
#endif
