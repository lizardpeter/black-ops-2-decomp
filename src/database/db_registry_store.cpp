// database/db_registry.cpp, Store build (t6mp_msstore; ZM shares the source).
#define T6_SOURCE "database/db_registry.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "qcommon/threads.h"

void R_BeginRemoteScreenUpdate();  // MP 14071E160, ZM 14071BD10 (gfx_d3d/r_rendercmds.cpp)
void R_EndRemoteScreenUpdate();    // MP 14071E200, ZM 14071BDB0
void R_SyncRenderThread();

// MP 140216470, ZM 140217F60 (name made up: the server has this code inline in DB_ShutdownXAssets,
// database/db_registry.cpp:7223, and DB_LoadXAssets, :5984, the Store's two callers, 140216140 and 140213D70). Before
// the zones' shaders and vertex declarations go: the main thread stops drawing the screen for the render thread
// (R_PopRemoteScreenUpdate, inlined) and waits for the render thread to be idle, the vertex streams are cleared while
// there is a device (R_ShutdownStreams), the render thread's state lets go of its pixel shader, vertex shader and
// input layout (RB_ClearPixelShader, RB_ClearVertexShader, RB_ClearVertexDecl, all inlined; the server's last asserts
// the context), and the main thread takes the screen updates back as many times as it had them
// (R_PushRemoteScreenUpdate).
void DB_UnbindRenderState()
{
	int remoteScreenUpdateNesting = 0;
	if (Sys_IsMainThread())
	{
		remoteScreenUpdateNesting = r_glob.remoteScreenUpdateNesting;
		while (r_glob.remoteScreenUpdateNesting)
			R_EndRemoteScreenUpdate();
	}
	R_SyncRenderThread();
	if (DX(device))
		R_ClearAllStreamSources(&gfxCmdBufState.prim);
	if (gfxCmdBufState.pixelShader)  // PSSetShader (slot 9)
		T6_COM_CALL(gfxCmdBufState.prim.device, 9, void(WINAPI *)(void *, void *, void *const *, unsigned int), nullptr,
		            nullptr, 0u);
	gfxCmdBufState.pixelShader = nullptr;
	if (gfxCmdBufState.vertexShader)  // VSSetShader (slot 11)
		T6_COM_CALL(gfxCmdBufState.prim.device, 11, void(WINAPI *)(void *, void *, void *const *, unsigned int),
		            nullptr, nullptr, 0u);
	gfxCmdBufState.vertexShader = nullptr;
	if (gfxCmdBufState.prim.vertexDecl)
	{
		T6_COM_CALL(gfxCmdBufState.prim.device, 17, void(WINAPI *)(void *, void *), nullptr);  // IASetInputLayout
		gfxCmdBufState.prim.vertexDecl = nullptr;
	}
	if (Sys_IsMainThread())
	{
		while (remoteScreenUpdateNesting--)
			R_BeginRemoteScreenUpdate();
	}
}

// as in database/db_registry.h, which can't be included beside r_store_local.h (each declares DB_FindXAssetHeader)
union XAssetHeader
{
	GfxWorld *gfxWorld;
	void *data;
};
[[noreturn]] void Sys_Error(const char *error, ...);

// MP 140211210, ZM 140212DB0 (CoDMPServer_PC 0054E580, database/db_registry.cpp:1373; the asset type's release handler,
// 1408E8AA8), with R_UnloadWorld (gfx_d3d/r_init.cpp:4375) inlined. It releases nothing: every buffer the loader made
// for the world stays allocated after its zone is gone (bugs.tsv B0186).
void DB_RemoveGfxWorld(XAssetHeader)
{
	if (rgp.world)
		Sys_Error("Cannot unload bsp while it is in use");
	rgp.pad_9c01[0] = 0;  // MP 142838201: the server has no such byte; the client sets it at 14019CAAA
}
#endif
