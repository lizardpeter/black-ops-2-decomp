# The frame: what one Store frame does, in order

Work in progress: the map the decoupled tick loop, the render-queue fix and the late latch are built on
(docs/roadmap.md). Addresses are the Store build's (`t6mp_msstore`); "server" means `CoDMPServer_PC`, whose
`Com_Frame` is the dedicated server's (the client half is compiled out), so the Store's client half has no
reference build and is read from its own disassembly. Nothing here is verified by a test yet.

## Com_Frame_Try_Block_Function (1403A4010)

Found from `com_maxfps` (registered at 14039E43D, pointer 141F03820: its only reader is this function); the
matcher names its caller `Com_Frame` (1403A5960, method `caller`). The start matches the server's `Com_Frame_Try_Block_Function` (006BF540, qcommon/common.cpp:6460) step for step:

1. `minMsec` = 1000 / `com_maxfps`, at least 1 (no cap when `com_maxfps` is 0). A second cap, `[140E53B70]+0x1C54`,
   applies when it is positive and lower (not yet identified; the server has `com_timescaleValue < 1` here instead).
2. **The frame wait** ("progress time spin"): `Com_EventLoop` (14039BC20), then `Sys_Milliseconds`; while less than
   `minMsec` has passed since `com_frameTime` (141F04894), `Sleep(1)` and loop, at most 50 times. So the cap waits
   in 1 ms sleeps (with `timeBeginPeriod(1)`), and **keys are taken before the wait, not after it**.
3. `com_frameTime` = now; the frame's `msec` = the time since the last frame, 1 to 5000 (100 when a dvar at
   141F048F0 is set and not dedicated; not yet identified).
4. **Frame-time smoothing:** for frames up to 40 ms, `msec` is replaced by an average over the last three frames
   (`com_lastFrameTime[3]` at 143F81DE0, the float `com_lastFrameTime_base[3]` at 143F81E30, index
   `com_lastFrameIndex % 3` at 143F81DEC), as in the server. Longer frames reset the history. This is what the
   commands' and the client's frame times are made from.

Later in the same function (client half, Store only; to be read in full):

- the client's frame times: `cls.frametime` (142CB7DD0) = `msec`, `cls.frametime_base` (+4) = the smoothed seconds,
  `cls.realtime` (+8) += `msec`, `cls.realFrametime` (+0xC);
- `IN_Frame` (14049A0A0) when `cls.inputUpdatedPrevFrame` is clear (CL_Input sets it when it runs IN_Frame itself),
  and then **a second `Com_EventLoop`** (1403A470B), so keys pressed during the frame wait reach this frame there;
- the client frame and the screen update between 1403A4722 and 1403A47E7 (not yet identified);
- at the end, a second wait: `Sleep(1)` until `Sys_Milliseconds()` reaches the value at 1427F1B58, which is set from
  `com_lastFrameTime[index]` (1403A467C). It compares a time with a frame length, so it looks like it only waits in
  the first moments after start; to be confirmed.

## Frame-rate limits

- `com_maxfps` (141F03820, registered at 14039E43D): an int dvar, 0 to 1000; 0 is no cap.
- `[140E53B70]+0x1C54`, the second cap in step 1, is `sv_clientFpsLimit` from the server's info string (stored at
  140152095 with the other server settings): a server can lower its clients' frame rate.
- Even with no cap, `minMsec` is 1 and every frame is a whole number of milliseconds of at least 1: at most 1000
  frames a second.
- Presentation (140735BC0, the Store's `RB_SwapBuffers`): `IDXGISwapChain::Present(sync, 0)`, sync 1 when `r_vsync`
  (1427E70C8) or the dvar at 1427E6FB8 (registered next to `r_loadingScreen`) is set, else 0. No
  `DXGI_PRESENT_ALLOW_TEARING`. The device and swap chain come from `D3D11CreateDeviceAndSwapChain` (140720192), or
  NVAPI on NVIDIA hardware (vendor 0x10DE, 14072002D); the swap chain description comes from the caller (not yet read).

## The call chain to the draw and the present

From the matcher's candidates (analysis/t6mp_msstore/match/functions.tsv; not yet in records/names.tsv) and the
Store's call graph:

- `Com_Frame` 1403A5960 → `Com_Frame_Try_Block_Function` 1403A4010 → **1401BE780**, which the server's callers of
  `SCR_UpdateScreen` (00511320) point to: it is also called from `CL_DownloadsComplete` (1401AA200), as on the
  server. → **1401BDA90** (`SCR_UpdateFrame`'s place) → 1401BC300 → `CG_DrawActiveFrame` 14016F770.
- **Commands are built during the draw:** `CG_DrawActiveFrame` calls `CL_Input` (1401974A0, verified), which runs
  `IN_Frame` (the mouse) and `CL_CreateNewCommands`. So the mouse is read after the frame wait and the second
  `Com_EventLoop`, at draw time, as in BO3. (On the server `CL_SendCmd` is called from `CG_PredictPlayerState`; the
  Store's 140124580 is that function.)
- **Present:** `RB_SwapBuffers` 140735BC0 is reached from 14071BAC0, which `SCR_UpdateFrame`'s place 1401BDA90 calls.
- **Two ways to the present.** The game starts a render thread at 1403A1715: entry 140736CD0, through the thread
  helper 1403C2BD0 (its handles at 14406FC48 and 144070008, events created just before). On that thread 140736950
  runs the back end and calls `RB_SwapBuffers`: the server's `RB_RenderThread` / `RB_ExecuteRenderCommandsLoop`
  shape. 14071BAC0 (called from the frame update; the server's `R_EndFrame` / `R_IssueRenderCommands` place) can
  also run the back end in line when the flag at 1427E7338 is set: `RB_BeginFrame` (140735910), `RB_Draw3D`
  (140736120), 1407366F0, then `RB_SwapBuffers` under the critical section at 1441FB970. The flag at 1427E7338 is set only
  while the render thread itself runs the screen update (1401BE780) in a loop, as long as 1427E7340 is set
  (1407370A0): the loading-screen mode. **A normal frame takes the render thread.**
- **The render thread's loop** (`RB_RenderThread` 140736CD0, rebuilt): an error-recovery point (`_setjmp` 140870ACC
  on the thread's jump buffer, `Sys_GetValue(2)`), then every pass it sets `rendererRunningEvent` and polls, with
  zero timeouts, `backendEvent[1]` (14406FC58: a frame), 144070008 and 144070048, then `dx.doResizeBuffers`; with
  nothing to do it calls `Sleep(0)` and polls again, so it spins on a core between frames (B0024; P0008 waits on the three events instead, a millisecond at a time). While
  `r_glob.remoteScreenUpdateNesting` is set it runs `SCR_UpdateScreen` itself (the loading screen). A frame arrives as a pointer swapped out of 14406FAF0 (`XCHG`); under the
  critical section 1441FB970 it uploads the frame's dynamic vertex data (Map/Unmap on the device context 1427F1D90,
  in the engine's do { } while (alwaysfails) loop, which runs once) and uploads three meshes (140736BA0 with the
  frame's markMesh, codeMeshPtr and glassMesh), then runs the back end and presents (140736950). 
- **The hand-off** (`R_ToggleSmpFrameCmd` 14071B880, the server's 00A2F110; rebuilt in
  `src/gfx_d3d/r_rendercmds.cpp`, `tests/differential/test_threads.py`), called from the end-of-frame 14071BAC0:
  1. `Sys_WaitRenderer` (1403C2C50; the dedicated server's is `return 0`): on a client's main thread,
     `WaitForSingleObject(renderCompletedEvent 14406FBE0, 1)` until it returns 0, i.e. until the render thread is done
     with the previous frame. Each wait returns as soon as the event is set, so the 1 ms timeouts cost wake-ups, not
     latency.
  2. `R_FinishedFrontendWorkerCmds` (inlined): `jqPoll` on the front end's 20 job groups (fx_spawn ... r_add_draw_calls,
     the server's order); while any is busy, `Sleep(0)` and poll them again (not step 1 again). That is a busy wait on
     the main thread (B0028).
  3. `R_UpdateSkinCacheUsage` (inlined), then under `CRITSECT_DXCONTEXT`: read `frontEndDataOut` (1427E7320),
     `R_ToggleSmpFrame` (14071BFA0), and `Sys_WakeRenderer` (inlined): `ResetEvent(renderCompletedEvent)`, `smpData` =
     the frame, `SetEvent(backendEvent[1])` (work for the render thread), `SetEvent(backendEvent[0])`.
- **The render thread signals done before it presents** (140736950): `SetEvent(14406FBE0)` and `SetEvent(14406FC50)`
  at 140736AC5, then `RB_SwapBuffers` (`Present`) at 140736AEB. So the main thread builds frame N+1 while the render
  thread presents frame N, and the render thread blocks in `Present` when DXGI's queue is full (by default up to 3
  frames). **The frame queue is therefore one frame on the render thread plus DXGI's queue:** the main thread can run
  up to about four frames ahead of the screen when the GPU is the bottleneck. This is what the latency work changes:
  a frame-latency waitable object on a flip-model swap chain with maximum latency 1, waited on by the main thread
  before it reads input and builds the frame (Ghosts P0004 waits at the same point, its `R_SyncGpu`).

## The swap chain

Built by 14071E360 for the device creation 14071FEA0 (called from the renderer's init 1407203B0):

| `DXGI_SWAP_CHAIN_DESC` field | Value |
|---|---|
| `BufferDesc.Width`, `Height` | the window's size (from the caller's parameters) |
| `BufferDesc.RefreshRate` | 0/0 (no refresh rate asked for) |
| `BufferDesc.Format` | 0x1C, `DXGI_FORMAT_R8G8B8A8_UNORM` |
| `SampleDesc` | 1, 0 (multisampling is done on its own targets: `r_aaSamples`-style value kept at 14282E538) |
| `BufferUsage` | 0x20, `DXGI_USAGE_RENDER_TARGET_OUTPUT` |
| `BufferCount` | 2 |
| `Windowed` | TRUE: exclusive fullscreen is entered afterwards with `SetFullscreenState` (vtable +0x50, 140720EB0 and others) |
| `SwapEffect` | 0, `DXGI_SWAP_EFFECT_DISCARD`: the old blt model |
| `Flags` | 2, `DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH` |

`r_fullscreen` 2 (1407204D3) is the borderless window: 1407206E0 restyles the window (`SetWindowLongA`,
`AdjustWindowRectEx`, `SetWindowPos`). With the blt model, a borderless window goes through the desktop compositor:
an extra frame of latency and no tearing, so it never shows more than one frame a refresh. Exclusive fullscreen avoids
the compositor but has slow alt-tab and mode switches. The enhanced build's flip model
(`DXGI_SWAP_EFFECT_FLIP_DISCARD`, `ALLOW_TEARING`, `FRAME_LATENCY_WAITABLE_OBJECT`, at least 2 buffers) makes the
borderless window as fast as exclusive fullscreen; Windows' independent flip takes over when the window covers the
screen.

## What the enhanced build changes, and what has to be rebuilt first

Steps 1 to 5 are done. P0007 adds the waitable object and the wait between the server frame and the client
(`Com_FrameClient`, before the second event loop), with ghosts-decomp's pairing of waits and presents. P0005 (`enhanced/gfx_d3d/r_init.cpp`, `rb_backend.cpp`) makes the swap chain flip model with
tearing allowed and at most one frame queued, keeps the render targets bound across the present, and resizes with
the swap chain's flags.

The order the work goes in (each step rebuilt and verified faithful first, then changed in `enhanced/`):

1. **The swap chain description** (14071E360, no server counterpart: the server's renderer has no device code).
   Enhanced: `DXGI_SWAP_EFFECT_FLIP_DISCARD`, `DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING` when supported,
   `DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT`. One description serves both device paths (D3D11 and NVAPI).
2. **Device creation** (`R_CreateDeviceInternal` 14071FEA0, called by 1407203B0 with the window, the description
   and the window parms): after creation, `SetMaximumFrameLatency(1)` and the swap chain's waitable object
   (IDXGISwapChain2); falling back to the original swap chain where the system refuses the flip model, as Ghosts
   P0003 does. Rebuilt and verified (`src/gfx_d3d/r_init.cpp`, `tests/differential/test_r_init.py`). It creates
   the device and swap chain in one call: NVAPI's `NvAPI_D3D11_CreateDeviceAndSwapChain` on NVIDIA (which also opens
   stereo and TXAA), `D3D11CreateDeviceAndSwapChain` otherwise, both on the default adapter (B0021) with feature
   levels 11_0, 10_1, 10_0; then `MakeWindowAssociation(hwnd, 7)` (DXGI handles neither Alt+Enter nor the window),
   the native resolution from the swap chain's output, exclusive fullscreen through `R_SetFullscreenOutput`
   (140720E00) when asked, and four constant buffers. The enhanced swap chain has to come out of both creation
   paths.
3. **The resize and fullscreen paths.** The only `ResizeBuffers` is the render thread's (14073704A, in
   `RB_RenderThread`, when `dx.doResizeBuffers` is set), with the flags fixed at `ALLOW_MODE_SWITCH` (B0025): the
   enhanced swap chain's flags must be passed instead, or the resize fails. (The +0x68 calls at 14072F5A7, 1407EDEBB
   and 1407F4B9B listed here before are `IDXGIOutput::GetGammaControlCapabilities` in the gamma ramp and DemonWare
   code.) `SetFullscreenState` is called by `R_SetFullscreenOutput` (140720EB0), 140721060 (three calls) and the
   window procedure's place 14049F960. `RB_RenderThread` is rebuilt and verified (`src/gfx_d3d/rb_backend.cpp`).
4. **`RB_SwapBuffers`** (140735BC0): `DXGI_PRESENT_ALLOW_TEARING` when v-sync is off in a window; the flip model
   unbinds the back buffer at `Present`, so it is bound again after it. Rebuilt and verified on both builds
   (`src/gfx_d3d/rb_backend.cpp`, `tests/differential/test_rb_backend.py`: every COM call, message, cursor step and
   event compared). The Store revision adds a capture path before the present: while `store_1427F1B60` is set the
   back buffer is resolved and copied into two textures under `CRITSECT_DXCONTEXT` and an event is set, and the
   frame is not presented; it also stamps `g_wv.sysMsgTime` from each message it pumps.
5. **`Com_Frame_Try_Block_Function`** (1403A4010): the central rebuild, done for the Store's client frame
   (`src/qcommon/common.cpp`, `tests/differential/test_com_frame.py`: every callee faked and observed, the clock
   scripted; the dedicated server's body is different and not rebuilt). Its frame cap is whole milliseconds (B0026)
   and its msec a three-frame average (B0027; the player's movement no longer depends on it, P0095). P0006 replaces only the wait (`Com_FrameWait`, split out of the
   faithful function for that): the cap to the microsecond on a cadence, a high-resolution waitable timer. The frame-latency wait goes right before the
   second `Com_EventLoop` (1403A470B), so keys (that event loop) and the mouse (`CL_Input`, at draw time) are both
   taken after it, by the original's own code in its own order (BO3's P0020 arrangement; no mid-frame filter needed).
   The same rebuild gives the microsecond frame clock, the waitable-timer cap, and later the 5 ms tick loop.
6. **The render thread's idle wait** (B0024): done in P0008. With nothing to do it blocks in `WaitForMultipleObjects`
   on `backendEvent[1]`, 144070008 and 144070048 (1 ms timeout, since the resize and the remote screen updates are
   flags it polls); a frame signal taken by the wait is drawn on the next pass.
7. **One frame on the CPU** (P0009): the frame waits for the render thread (`Sys_WaitRenderer`) right before the
   display wait (P0007), so input is read only once the render thread has finished the last frame; `r_renderOverlap
   1` keeps the original's overlap. Measured with `com_frameTiming 1` (`t6_frame_timing.log`).
8. **The hand-off's job wait** (B0028): `R_ToggleSmpFrameCmd` polls the front end's job groups with `Sleep(0)` in
   between; block on the job queue instead (or help run its jobs, as the server's `R_WaitFrontendWorkerCmds` does with
   `jqFlush`). The renderer wait before it (1 ms timeouts) needs no change: it returns as soon as its event is set.

## Still to map

- The client frame, `SCR_UpdateScreen` (server 00511320) and `CG_DrawActiveFrame` (server 004C7550) on the Store.
- Where the commands are built and sent (`CL_SendCmd`, server 004EC0A0) relative to the draw.
- `R_EndFrame` / `R_IssueRenderCommands` (server 00A2E4A0, 00A2F1E0), the render thread; the swap chain's creation (`D3D11CreateDeviceAndSwapChain` and
  `CreateDXGIFactory1` are imported: 1408A8450, 1408A8460).
