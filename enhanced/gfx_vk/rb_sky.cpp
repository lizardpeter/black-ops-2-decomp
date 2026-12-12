// enhanced/gfx_vk/rb_sky.cpp: gfx_d3d/rb_sky.cpp's sun flare queries for the Vulkan renderer: the occlusion queries are
// the renderer's (vk_query.h). The faithful versions are in src/gfx_d3d/rb_sky_store.cpp.
#define T6_SOURCE "gfx_d3d/rb_sky.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"

namespace {

ID3D11Query *MakeQuery()
{
	return reinterpret_cast<ID3D11Query *>(gfxvk::CreateQuery(&gfxvk::g_renderer->queries, gfxvk::QUERY_OCCLUSION));
}

void ReleaseQuery(ID3D11Query *query)
{
	gfxvk::ReleaseQuery(&gfxvk::g_renderer->queries, reinterpret_cast<gfxvk::Query *>(query), gfxvk::ReleaseFrame());
}

}  // namespace

// 140724FE0, Vulkan: five pairs of occlusion queries for a corona; one that can't be made is left null.
void RB_AllocSunFlareQueries(Corona *corona)
{
	for (int i = 0; i < 5; ++i)
	{
		corona->query[i] = MakeQuery();
		corona->queryMax[i] = MakeQuery();
	}
}

// 140725070, Vulkan.
void RB_FreeSunFlareQueries(Corona *corona)
{
	for (int i = 0; i < 5; ++i)
	{
		if (corona->queryMax[i] != nullptr)
		{
			ReleaseQuery(corona->queryMax[i]);
			corona->queryMax[i] = nullptr;
		}
		if (corona->query[i] != nullptr)
		{
			ReleaseQuery(corona->query[i]);
			corona->query[i] = nullptr;
		}
	}
}
#endif
