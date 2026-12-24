// qcommon/common.cpp's Com_ShutdownDynamicMemorySystems for the Vulkan renderer (Store MP 14039A070, ZM 14039A310, SP
// 140362620): what a map's end frees. The Store inlines GlassCl_FreeMemory with R_FreeGlassRenderBuffers into it (and
// the campaign R_UI3D_Shutdown too), so it releases the glass panes' vertex buffers itself, as COM objects. Here they
// are the renderer's buffers, and leaving a map with breakable glass jumped through whatever the buffer held (B0290).
// The glass meshes' index buffers, which the original forgot at every map's end, are released as well (B0123's leak).
#define T6_SOURCE "qcommon/common.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include <stddef.h>
#include <stdlib.h>
#include <windows.h>

#include "universal/dvar.h"

// The client's glass and its renderer, as far as they are freed here (the server's GlassesClient and ~GlassRenderer;
// member names from there where the order gives them)
struct GlassRenderer
{
	void *shardMemory[22];
	unsigned char unknown_b0[0x4070];
	void *allocated_4120;
	unsigned char unknown_4128[0x18];
	void *allocated_4140;
	unsigned char unknown_4148[0x20];
	void **allocators[4];  // each a block whose first member is its own allocation
	void *allocated_4188;
	void *allocated_4190;
};
static_assert(offsetof(GlassRenderer, allocated_4120) == 0x4120 && offsetof(GlassRenderer, allocated_4140) == 0x4140 &&
              offsetof(GlassRenderer, allocators) == 0x4168 && offsetof(GlassRenderer, allocated_4190) == 0x4190,
              "Store GlassRenderer");
struct GlassesClient
{
	void *glasses;
	void *unknown_8;
	GlassRenderer *renderer;
};

extern GlassesClient *clGlasses;
extern bool store_extraCamInitialized;
void CL_FlushGumps(int slot);
void PMem_Free(const char *name);
void R_FreeGlassRenderBuffers();
void R_UI3D_Shutdown();
void R_ShutdownExtraCamRenderTargets();
#ifndef T6_STORE_SP
extern bool store_1425A330D;             // theater is reading a recording ahead
extern const dvar_t *store_141F04868;    // its time scale
extern HANDLE store_webmStreamingEvent;
extern void *store_142653900;            // the recording's snapshot buffer
bool store_14048FD20();                  // stops the reading; false while it is still busy
#endif

namespace
{
void GlassCl_FreeMemory()
{
	GlassesClient *client = clGlasses;
	if (!client)
		return;
	free(client->glasses);
	if (GlassRenderer *renderer = client->renderer)
	{
		for (void **allocator : renderer->allocators)
		{
			free(*allocator);
			free(allocator);
		}
		free(renderer->allocated_4120);
		free(renderer->allocated_4188);
		free(renderer->allocated_4190);
		free(renderer->allocated_4140);
		for (void *memory : renderer->shardMemory)
			free(memory);
		R_FreeGlassRenderBuffers();
		free(renderer);
	}
	free(client);
	clGlasses = nullptr;
}
}  // namespace

void Com_ShutdownDynamicMemorySystems()
{
#ifdef T6_STORE_SP
	CL_FlushGumps(0);
#else
	for (int slot = 0; slot < 4; ++slot)
		CL_FlushGumps(slot);
	// Demo_DeallocatePlaybackMemory, inlined
	if (store_1425A330D)
	{
		Dvar_SetFloatFromSource(store_141F04868, 0.0f, DVAR_SOURCE_INTERNAL);
		while (!store_14048FD20())
		{
			SetEvent(store_webmStreamingEvent);
			Sleep(10);
		}
		store_1425A330D = false;
	}
	PMem_Free("SnapshotDemoExtraPlaybackBuffers");
	PMem_Free("SnapshotDemoPlaybackBuffer");
	if (store_142653900)
	{
		PMem_Free("SnapshotDemoPlaybackBuffer");
		store_142653900 = nullptr;
	}
#endif
	GlassCl_FreeMemory();
	R_UI3D_Shutdown();
	if (store_extraCamInitialized)
	{
		R_ShutdownExtraCamRenderTargets();
		PMem_Free("ExtraCamHeap");
		store_extraCamInitialized = false;
	}
}
#endif
