// enhanced/gfx_vk/rb_sky.cpp: gfx_d3d/rb_sky.cpp's sun flare queries for the Vulkan renderer: the occlusion queries are
// the renderer's (vk_query.h). The faithful versions are in src/gfx_d3d/rb_sky_store.cpp.
#define T6_SOURCE "gfx_d3d/rb_sky.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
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

// 140724890  gfx_d3d/rb_sky.cpp (not in the server under this name; file inferred: sun flare queries, with sunFlareArray (rb_sky.cpp))
// Vulkan.
void RB_SampleSunFlareQueries(Corona *corona)
{
    if(s_hiResShot.active!=0){
        return;
    }
    int slot=r_glob.backEndFrameCount%(DX(gpuCount)+1);
    if(corona->query[slot]==nullptr||corona->queryMax[slot]==nullptr){
        corona->targetVisibility=0.0f;
        return;
    }
    if(corona->queryIssued[slot]){
        unsigned int occludedCount=RB_HW_ReadOcclusionQuery(corona->query[slot]);
        unsigned int maxCount=RB_HW_ReadOcclusionQuery(corona->queryMax[slot]);
        bool error=(occludedCount==0xFFFFFFFFu||maxCount==0xFFFFFFFFu||occludedCount>maxCount);
        float vis=0.0f;
        if(maxCount!=0){
            float ratio=static_cast<float>(occludedCount)/static_cast<float>(maxCount);
            if(ratio>=1.0f){
                vis=1.0f;
            }else if(ratio>0.0f){
                vis=ratio;
            }
        }
        if(!error){
            corona->targetVisibility=vis;
        }
    }
    ID3D11Query *q0=corona->query[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    Vk_Begin(DX(context),q0);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    RB_SetTessTechnique(store_additiveMaterial,2);
    RB_SetIdentity();
    RB_TessCoronaBillboard(corona,0xFF000000u,3.5f,1);
    RB_EndTessSurface();
    q0=corona->query[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    Vk_End(DX(context),q0);
    LeaveCriticalSection(&s_criticalSectionDxDevice);

    ID3D11Query *q1=corona->queryMax[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    Vk_Begin(DX(context),q1);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    RB_SetTessTechnique(store_additiveMaterialNoDepth,2);
    RB_SetIdentity();
    RB_TessCoronaBillboard(corona,0xFF000000u,3.5f,1);
    RB_EndTessSurface();
    q1=corona->queryMax[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    Vk_End(DX(context),q1);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    corona->queryIssued[slot]=true;
}
#endif
