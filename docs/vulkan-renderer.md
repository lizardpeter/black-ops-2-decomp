# The Vulkan renderer

The enhanced build's renderer, written against Vulkan in place of Direct3D 11. It is a port of the engine's renderer
back end, done where the engine itself talks to the graphics API: the engine's own functions are reimplemented for
Vulkan, and no Direct3D device, Direct3D call or call-level translation exists anywhere in it (no DXVK, no wrapper
that implements `ID3D11Device`). `src/` keeps the faithful Direct3D 11 reconstruction of every function, as for any
other enhanced change.

Status: the surface is measured, the shader path is built and verified; no engine function draws through Vulkan yet.
"Milestones" has what is done and what is next.

## The surface: where the engine uses Direct3D

The Store build is LTCG, so there is no D3D wrapper layer left to swap out: each engine function calls the COM
vtables itself. `tools/inventory/store_d3d_calls.py` finds every such call in the exe and classifies it by where its
receiver came from (`dx.device`, `dx.context`, `dx.swapChain`, a command-buffer state's `prim.device`, the global
`gfxCmdBufState.prim.device`, an argument), and counts every Release in an asset type's remove handler
(`DB_RemoveXAssetHandler`) as a renderer object's. The result is generated into `analysis/t6mp_msstore/d3d/` (`calls.tsv`, `functions.tsv`, `methods.tsv`).

Measured on `t6mp_msstore`:

- **654 call sites in 152 functions.** 151 of the functions are reconstructed in `src/` and verified against the
  original. The last five found (`R_PreCreateWindow`, `DB_UnbindRenderState`, `XModelReleaseResources`,
  `Material_ReleaseMaterialResources`, `R_DrawBspDrawSurfsLit`) were missed by earlier versions of the tool, which
  only knew a context it was handed and took every read through rbp for a frame slot (code without a frame pointer
  keeps ordinary values there, `R_DrawBspDrawSurfsLit`'s context included); the Vulkan build reached all five in a
  match. The one left is NVIDIA's `TxaaResolveDX` (status `located`): third-party library code linked into the
  exe, not the engine's, so it is not reconstructed; the Vulkan renderer has no TXAA (below).
- 126 sites have a receiver the tool can't classify by itself (a view or resource fetched through a local): they are
  listed with `slot<n>` for review, not guessed. Nearly all are in reconstructed functions, whose source names the call.
- Outside the renderer's own object files (`140710000`-`140780000`) the callers are: the livestream's frame grab at
  `1404B0E60`-`1404B15B0` (`src/webm/webm_capture_pc_store.cpp`, reconstructed: its own shaders, layout and a full
  state save and restore, WebM_Capture_Frame called from RB_SwapBuffers, a capture thread that converts to YUV 4:2:0
  for the encoder); the movie player that replaced Bink at `1404869E0`-`1404879E0`
  (`src/webm/vp8dec_webm_store.cpp`, reconstructed: WebM_Frame uploads each due VP8 frame's Y, U and V planes into
  the playback's image through a dynamic A8 texture, WebM_Clear fills one with a colour, WebM_FrameAllAutoFrames runs
  from RB_SwapBuffers); Url_Load_Jpeg `1404828B0` (`src/webm/url_load_store.cpp`, reconstructed: the Lua UI's
  picture download, which makes the target image a CPU-writable A8 texture); WebM_camera_Enable `140490A30`
  (`src/webm/webm_camera_pc_store.cpp`, reconstructed: the PC camera's DirectShow graph and its RGBA image);
  the Atari 2600 emulator's VCS_Start `140479140` and VCS_Frame `1404797C0` (`src/vcs/vcs_hooks_store.cpp`,
  reconstructed: its RGBA framebuffer image and the per-frame copy of the emulator picture into it);
  Url_Load_Work `140482C20` (the same file: the download worker, which decodes each JPEG to Y, U and V planes and
  copies them into the request's A8 texture); UI_GeneratePlaylistPopulationTextureInternal `140405380`
  (`src/ui_mp/ui_main_mp_store.cpp`, reconstructed: the playlist population map drawn into an RGBA texture);
  `14049F960` (fullscreen state), `1405CD260`, `1405DF940`. Those are not identified yet.
- NVIDIA's TXAA library (`TxaaOpenDX`, `1400022B0`...) makes its own D3D calls. It is a Direct3D-only binary library:
  the Vulkan renderer has no TXAA (FXAA and MSAA are the engine's own and stay).

The engine's own boundary is small, because the renderer was written as a back end from the start:

| What | Engine functions (Store MP) | Direct3D today | Vulkan |
|---|---|---|---|
| Device, window | R_InitHardware `1407203B0`, R_CreateDeviceInternal `14071FEA0`, R_SetupSwapChainDesc, R_ReleaseDxResources, R_CheckAndApplyVidRestart, R_SetFullscreenOutput, R_GetMonitorDimensions | device, immediate context, swap chain | instance, device, queues, swapchain |
| Present | RB_SwapBuffers `140735BC0`, RB_RenderThread `140736CD0` | `Present`, `ResizeBuffers` | acquire / present; recreate on resize |
| Command buffers | R_InitCmdBufState, the worker callbacks (r_draw_lit_static_modelCallback, r_draw_depthCallback, R_DrawLitCmd, R_DrawLitBspCmd: `FinishCommandList`), RB_DrawLitCommandBuffer / RB_DrawMiscCommandBuffer / `140718370` (`ExecuteCommandList`), `1407203B0` (`CreateDeferredContext`) | 4 x 33 deferred contexts and command lists (`dx.cmdBuf`) | one command context per engine worker, recorded on the engine's own threads, executed in the engine's order |
| Shaders | Load_CreateMaterialVertexShader `140719D10`, Load_CreateMaterialPixelShader `140719C70`, Material_ReleaseTechniqueSetResources | `CreateVertexShader` / `CreatePixelShader` on the zone's bytecode | a shader module per asset, made at the same point (see "Shaders") |
| Vertex formats | Material_BuildVertexDecl `140719DA0`, R_UpdateVertexDecl | input layouts | vertex attribute tables (part of the pipeline) |
| Render state | Load_CreateStateBits, R_HW_CreateBlendState, R_HW_CreateDepthStencilState, R_HW_SetDepthStencilState, R_SetState, Store_ReleaseStateObjects | state objects in trees keyed by state bits | no objects: the state bits are the pipeline key |
| Samplers | R_HW_ForceSamplerState, R_ForceDefaultSamplers | sampler states by sampler-state bits | samplers by the same bits |
| Static geometry | Load_VertexBuffer, Load_IndexBuffer | immutable buffers | device-local buffers, uploaded at load |
| Dynamic geometry | R_InitDynamicMesh, R_InitDynamicVertexBufferState, RB_UploadDynamicBuffers, R_SetVertexData, R_SetIndexDataIndexCount, R_SetQuadMeshData, R_UploadModelLighting | `Map(WRITE_DISCARD)` | persistently mapped rings |
| Textures | Image_Create2DTexture_PC, Image_Create3DTexture_PC, Image_CreateCubeTexture_PC, Store_ImageUploadData, Store_ImageUploadVolume, Image_Release, Image_ReleaseStreamed, RB_PCCopyImageGenMIPCmd | textures and shader resource views | images and views, uploaded at load and by the streamer |
| Render targets | R_InitRenderTargets, R_AllocateTempRenderTarget, R_ShareRenderTargetMip, Store_ImageSetupRenderTarget, R_InitSizedRenderTargetImage, Store_InitSizedTargetWithDepth, R_CreateDepthReadImage, the shutdown functions | textures with target and depth views (`store_renderTargets[72]`) | images with attachment views |
| Binding and drawing | R_SetRenderTarget, Store_ClearScreen, R_ChangeDepthRange, R_SetupPass, R_SetupPassPerObjectArgs, R_SetPassShaderStableArguments, R_SetReflectionProbe, R_TextureOverride, R_SetStreamSource, R_ClearAllStreamSources, R_DrawIndexedPrimitive, the R_Tess* and R_Draw* functions, RB_EndTessSurface | context calls | the same functions recording Vulkan |
| Resolves, copies | R_Resolve, R_ResolveFloatZ, RB_FilterImage, R_GetBackBufferData | `ResolveSubresource`, `CopyResource` | resolves and copies |
| Queries | RB_AllocSunFlareQueries, RB_SampleSunFlareQueries, RB_HW_ReadOcclusionQuery, RB_DrawOcclusionQuerySprite `140740270`; the fence pool (`dx.fencePool`, `dx.flushGpuQuery`) | occlusion and event queries | an occlusion query pool; fences on the queue's timeline |
| Video | BinkMoviePlayer::MakeBinkTexturePC and the R_Cinematic lock / unlock functions | dynamic textures mapped for Bink to decode into | mapped staging memory, copied to images |
| Gamma, video memory | RB_SetGammaRamp, R_GetDirectDrawAvailableVidMem / TotalVidMem | DXGI output gamma, DirectDraw | a present-time curve; the memory budget extension |

## How it is built

**One place per engine object.** The engine's structures keep their layout; a field that held a Direct3D object
holds the renderer's own object of the same role. Nothing outside the functions above ever looked inside those
fields, and every one of those functions is replaced.

| Engine field | Holds |
|---|---|
| `GfxImage`'s texture | an image: `VkImage`, its view, its memory |
| vertex and index buffer pointers (`XSurface`, the world's vertex data, the dynamic buffers) | a buffer: `VkBuffer`, its memory, the mapping for dynamic ones |
| `MaterialVertexShader` / `MaterialPixelShader` program | a shader: the module and its interface (inputs, outputs, constant buffers, textures) |
| `MaterialVertexDeclaration`'s per-type declarations | attribute tables |
| `GfxCmdBufPrimState.device`, `GfxCmdBuf.device`, `dx.cmdBuf[].context` | a command context: the command buffer the engine thread is recording, the bound-state shadow, its constant ring |
| `store_renderTargets[]` colour and depth views | attachment views |
| `GfxCmdBufState.blendState` / `depthStencilState` / `rasterizerState` | unused: `R_SetState` keeps the state bits, which select the pipeline |

**Pipelines are made when materials load, not when drawing.** A pipeline is (vertex shader, pixel shader, vertex
declaration type, the pass's two state-bit words and stencil mask, the target's formats and sample count). A
material's techniques, passes and `stateBitsTable` are all known when its zone loads (docs/assets/rendering.md), and
the render targets' formats are fixed at init, so the pipelines a material can use are created then, on the loader's
threads, with a pipeline cache kept in the game folder. Drawing looks a pipeline up in the pass's own table. Viewport,
scissor, stencil reference and depth bias are dynamic state, as the engine changes them per draw.

**Constants.** The engine keeps four constant buffers (0x990, 0x410, 0x200 and 0xC0 bytes, the same four for both
stages) and re-uploads a dirty one whole before a draw (R_DrawIndexedPrimitive). Each command context owns a
persistently mapped ring: a dirty buffer is copied into the ring and bound by offset. The late latch (P0165,
docs/late-latch.md) has a block of its own, which every vertex shader reads its camera matrices through.

**Textures and samplers.** The engine already filters redundant binds (`samplerTexture[16]`, `samplerState[16]` in
`GfxCmdBufState`); what changes is pushed as descriptors (`VK_KHR_push_descriptor`, core since Vulkan 1.4), image by
texture register and sampler by sampler register.

**Threads.** The engine records draws on worker threads into deferred contexts and plays the lists back on the render
thread in a fixed order. Each worker's context records a secondary command buffer directly; the render thread
executes them in the engine's order inside the pass. Nothing is captured and replayed.

**Coordinates.** Clip-space depth is 0 to 1 in both APIs and the engine already uses reversed depth (near 1, far 0).
Vulkan's y points down: viewports get a negative height, which reproduces Direct3D's mapping exactly, so front faces
stay clockwise and pixel positions stay top-left based. No shader changes for either.

**Memory.** Static buffers and textures go to device-local memory at load; with Resizable BAR the upload writes
straight into it. The engine's streaming budgets and image pools stay the engine's.

**Presentation.** Immediate presentation without v-sync, FIFO with it; real exclusive fullscreen for `r_fullscreen 1`
("Decided" below); one frame queued, with the frame's input read
after the wait as today (P0007, P0009). The low latency modes (P0166: Reflex, Anti-Lag 2, built-in) make that wait:
docs/low-latency.md. HDR comes after the port (docs/roadmap.md).

**Where the code goes.** `enhanced/gfx_vk/` holds the renderer: the device layer and the Vulkan implementation of each
engine function, in files named after the original source file. It is compiled by
`tools/build_recon.py --build t6mp_msstore --enhanced --vulkan` (`T6_VULKAN`) into its own output directory. While the
port is incomplete this is a second build and the enhanced build people run stays Direct3D 11; a renderer can't be
half one API and half the other, so there is no per-function switch. When the Vulkan build draws the whole game it
becomes the enhanced build and the Direct3D-only enhancements (`enhanced/gfx_d3d/`, P0005, P0007, P0011) are retired.
There is no fallback to Direct3D afterwards.

**Zombies.** The same code builds for the Store Zombies exe: `tools/build_recon.py --build t6zm_msstore --enhanced
--vulkan`, packaged by `tools/build_runtime.py --build t6zm_msstore --vulkan`. Zombies' renderer is multiplayer's:
`tools/inventory/store_d3d_calls.py --build t6zm_msstore` (from its `.pdata`, since it has no Ghidra analysis; on MP
that gives Ghidra's functions exactly) finds the same Direct3D-calling functions, the build replaces the same exe
functions as multiplayer's, and the 9 it leaves are the same 9 (TXAA, the Bink player WebM replaced, DirectDraw's
memory queries). Its zones' shaders (`tools/shaders/extract.py --build t6zm_msstore`: the code zones, common, UI, the
patches and Tranzit) are 3637, 1825 of them not in multiplayer's test zones; they use two things multiplayer's don't (a
16-float4 cb2, relative indexing into cb1), and all compile and agree with the reference interpreter
(`tests/vulkan/test_shaders.py`), seven hash-noise vertex shaders undecided as multiplayer's are
(`tests/vulkan/undecided.txt`). Under Wine on lavapipe (zombies' zones as under "Running under Wine", with
`so_zclassic_zm_transit.ff` and `zm_transit_patch.ff`), the Zombies Vulkan build reaches the main menu and, through
`--custom-games`, a Green Run (Tranzit) match: the bus depot, zombies, the HUD, no fault; the Direct3D build's frame
of the same match shows the same scene.

**A function the census missed stops the game** (B0237, P0164). An exe function that uses a graphics object and has no
Vulkan version calls the renderer's object as a Direct3D one. Two did: R_UpdateFrontEndDvarOptions `14071D4D0`, which
makes the shadow maps again when the shadow quality changes, and WebMRTEnc_DisableAsync `14048FD20`, which ends a
rendered film's capture. The census didn't know the globals they release from; it now takes the render targets and the
capture's objects as graphics objects (`OBJECT_GLOBALS`), and what it lists without a Vulkan version is TXAA and
DirectDraw's memory queries. Both functions are the faithful source compiled with the renderer's own release. In Wine
runs of the multiplayer build the shadow quality was changed four times at the menu, then Theater rendered two videos
in a row.

## Shaders

The zones hold compiled Direct3D shaders (DXBC, shader model 4). The game hands those bytes to the driver when a
zone loads; the Vulkan renderer compiles them to SPIR-V at the same point, with our own compiler
(`enhanced/gfx_vk/dxbc_spirv.cpp`), and keeps the result in a cache in the game folder keyed by the shader's hash.
This is an asset conversion at load, like decoding a texture format: it involves no Direct3D, and nothing is converted
while drawing. As shaders are decompiled, the reconstructed source replaces the converted module one shader at a time,
verified by the same test.

**What the shaders use** (`tools/shaders/dxbc_census.py` → `analysis/t6mp_msstore/shaders/census.tsv`; measured on the
3,923 distinct shaders of eight multiplayer zones: front end, common, one map, the post-processing code zone, patches):

- `ps_4_0` (3,673) and `vs_4_0` (250) only: no geometry, hull, domain or compute shaders;
- 65 instructions: float arithmetic, comparisons, a little integer code, `sample` in all its forms including
  comparison, `ld` / `ld2dms`, `if` / `else`, two shaders with a loop, `discard`, derivatives;
- 2D, cube, 3D and (four shaders) multisampled 2D textures, all float; default and comparison samplers;
- constant buffers `cb0`-`cb3` (at most 150, 65, 23 and 12 `float4`), always indexed by a constant; three shaders
  with an immediate constant buffer, four with indexable temps;
- the only system value is the position (vertex output, pixel input).

**The compiler** handles exactly that set and reports anything else as an error naming the instruction; it never
approximates. It keeps Direct3D's defined behaviour where SPIR-V's default differs: `min` / `max` / saturate with a
NaN, `ftoi` saturation, shift counts, unordered `ne`, `discard` that keeps derivatives valid (demote to helper), the
pixel position's `w`. Vertex shader arithmetic is not contracted and the position is invariant, so the depth prepass,
lit and shadow passes, which draw the same geometry with different shaders, agree on depth. Registers are untyped in
shader model 4; temps are kept as integers and read through bit casts, so no bit pattern ever passes through a float.

**Verification** (`tests/vulkan/test_shaders.py`, in CI on Mesa lavapipe):

1. every shader compiles and `spirv-val` accepts the module for Vulkan 1.3;
2. every shader runs on a Vulkan device with random constants, inputs and texture colours (four runs each, over
   signed and positive ranges), and `tools/shaders/sm4.py`, a reference interpreter written from the Direct3D
   specification independently of the compiler, runs the bytecode on the same values. Pixel shaders are drawn and
   their targets read back for a 2x2 quad (so derivatives exist); vertex shaders are captured with transform feedback.
   Every output component a shader writes must agree.

How close "agree" is depends on the shader, so the test measures it: no device rounds `log`, `exp`, `rsq`, `sqrt`,
`sin` and `cos` exactly, and the game's specular code raises to powers up to 8192, which multiplies a logarithm's
last-bit error by 8192. The reference runs three times, exactly and with those functions' results pushed up and down
by 1e-5 (and `mad`, dot products and `div` by 3e-7); the device must be inside the span of the three, with a margin.
Integer results and masks must match bit for bit. A component whose reference value is undefined in Direct3D (the
logarithm of a negative random colour) or swings by more than 2% under that push is skipped for that run, and every
written component has to be compared in at least one run.

Result on the 3,923 shaders: all compile and validate; 15,692 runs, 227,495 components compared, none disagrees.
29,533 components were skipped in some run. 24 shaders have a component skipped in every run and are listed with the
reason in `tests/vulkan/undecided.txt`: 20 contain a hash-noise generator (`frac(dot(x, (81.24, 17.35, 37.35, 59.39)))`
chained, or `frac(sin(x) * 42178) < k`), whose value changes completely with the last bit of a dot product on any
device, and 4 write a component that is a NaN on every random input. A shader outside that list that can't be decided
fails the test.

Two things the tests found and fixed in the compiler: image types have to be shared between texture registers
(SPIR-V forbids duplicates), and a computed index into an immediate constant buffer or indexable temp can be outside
the array at run time, which Direct3D defines (zero) and SPIR-V does not, so the compiled read clamps the index and
selects zero.

What the test does not cover: texture coordinates, filtering, mip selection and sample offsets (textures are one
colour), interpolation across a triangle (inputs are constant), and the 221 other Store and Season Pass zones (the
extraction and the test take any zone list; `tools/shaders/extract.py`). Those are exercised when frames are compared.

## Milestones

1. **Surface and shaders (done).** The call census; the shader compiler, reference interpreter and differential test,
   on eight multiplayer zones. Still to do here: run the shader test over every zone.
2. **Reconstruct the remaining functions** in `src/` (faithful, verified against the original). Done so far:
   - R_InitHardware `1407203B0`: device creation's caller (the deferred contexts, the initial state, the window
     list).
   - R_CreateForInitOrReset `14071EA30`: what is created with the device (render targets, the streaming scratch
     images, the model-lighting image and its staging textures, the dynamic buffers, the fences, the queries).
   - Its callees R_CreateParticleCloudBuffer `140738DA0`, RB_InitOcclusionQueries `1407405B0`,
     RB_AllocOcclusionQuery `140740BE0` and RB_ResetCoronas `140724F40`.
   - R_CheckAndApplyVidRestart `140721060`: the render thread applying latched r_fullscreen, r_aaSamples, r_mode
     and r_monitor (SetFullscreenState, ResizeTarget, the window's style). This is what the Vulkan swapchain's
     exclusive-fullscreen switch replaces. Its callee R_UpdateWindowStyle `1407206E0` sets the window's frame and
     place per r_fullscreen.
   - RB_DrawOcclusionQuerySprite `140740270` (rb_query.cpp, named from the Xbox 360 client's MAP).
   - RB_CreateVisionLut `14075BE80` (rb_postfx.cpp): the frame's colour lookup table rendered into target 45, and
     the soft-clip constants.
   - RB_DepthOfFieldHQ `140760FA0` (rb_postfx.cpp, PC only): the circle of confusion into target 29, four
     halvings, the final blur into target 35.
   - RB_SSAO `14075D000` (rb_postfx.cpp, PC only): depth rebuilt into target 47, five smaller copies, the
     occlusion estimate, a two-pass blur, applied to the scene's target.
   - RB_DepthOfFieldFX `140760950` (rb_postfx.cpp): the standard depth of field, with its helper RB_DofBiasPow
     `1407608C0`.
   - R_InitRenderTargets `140752AA0` (r_rendertarget.cpp): every render target the frame uses, from the back
     buffer's view and depth buffer to the post-process chains.
   - RB_ResolveTXAA `14075D840` (PC only): the bound state saved, NVIDIA's TXAA resolve, the result copied to
     the feedback image and the resolved scene, the state put back. The Vulkan renderer has no TXAA; this is
     reconstructed for the faithful build only.
   - RB_BloomLDR `14075DF60` and RB_SetBloomRemapConstants `14075CD30`: the end of the scene. The antialiasing
     resolve, the bloom chain (downsample, two convolutions, blurs, combine; three more passes with
     r_bloomHiQuality), the final pass into the frame buffer with the lookup table, FXAA and zombie darkness.
   - RB_AdditionalPostFX `14075C240`: the passes after bloom. The composite effects by the view's bits (water
     sheeting and anaglyph inlined; flame, electrified, transported, poison, revive and the generic filter are calls
     not reconstructed yet), the post-blur list, superflares, the sun's flare and blind, waypoints, the scene blur
     and the saved-screen blends.
   - R_ShutdownInternal `140721860` (was called R_UnloadWorldResources): the renderer's shutdown on the render
     thread, and with R_Shutdown's destroyWindow the device, windows, NVIDIA contexts and VirtualAlloc'd buffers.
   - R_DrawSurfsDepthOnly `140737520`: the depth prepass and shadow map draw, by surface type (world triangles,
     static models, brush models, rigid and skinned models), with the depth prepass material for opaque surfaces.
   - R_InitScene `14070C5A0`: the 50 draw surface stages and their lists (the server PDB's GfxScene, now named in
     the Store header).

   Looked at and not done yet:
   - `14071E6E0` is the rest of the Xbox 360 client's R_InitHardware inlined into one function. R_InitImages: the
     eight `$white` .. `$blacktransparent` images. Material_Init: a table of 100 name and slot pairs at `1409186F0`
     registered through `14071A4E0`, with "Could not find material '%s'" when one is missing. R_InitLightDefs:
     `light_dynamic` through `140725760`. R_ClearFogs: four 0x1E4-byte fogs at store_clientFogs. R_InitWind: the
     block at `144449100`. The slots it fills are the server PDB's `rgp` (`r_global_permanent_t`), now laid out
     for the Store in `r_store_local.h` with every built-in material on the field of its name; rb_postfx.cpp uses
     it, and the older `store_*` slot names in the other files are still to be moved onto it. It
     makes no Direct3D call itself.
   - The passes next to RB_CreateVisionLut, up to `140760FA0`: the same file's (rb_postfx.obj in the Xbox 360
     client's MAP).
   - RB_StandardDrawCommands `140718370`: one view of the scene, pass by pass; a pass a worker thread recorded on a
     deferred context is waited for and its command list executed, any other is drawn on the immediate context.

   Then the callers outside the renderer's
   files (`1404xxxxx`, `1405xxxxx`), whose modules are not identified yet.
3. **Device layer** (`enhanced/gfx_vk/`): loader, instance, device, swapchain on the game's window, memory, images,
   buffers, command contexts, the pipeline cache. Tested on lavapipe, built for Windows by CI. Done so far:
   - `vk_device.cpp`: the instance, the best physical device that can present to the window (discrete, then
     integrated, then anything else; Vulkan 1.3 with dynamic rendering and synchronization2, `VK_KHR_swapchain`
     and `VK_KHR_push_descriptor` required), the logical device, the swapchain (8-bit UNORM in the surface's channel
     order, immediate or FIFO, replaced in place on a resize) and the frame loop: two frame slots, acquire, record,
     submit, present, with out-of-date and lost-fullscreen reported to the caller. Every Vulkan function is found
     through the loader's entry point and called through two tables; nothing is linked against a Vulkan library.
   - Exclusive fullscreen's plumbing: the fullscreen request is chained to the surface queries
     (`vkGetPhysicalDeviceSurfaceCapabilities2KHR`, `vkGetPhysicalDeviceSurfacePresentModes2EXT`) and to the
     swapchain, and `AcquireFullScreenExclusive` / `ReleaseFullScreenExclusive` take and give back the display.
   - `vk_win32.cpp`: the game's host: `vulkan-1.dll` through LoadLibraryA, the Win32 surface, and the request for
     a monitor (application-controlled for `r_fullscreen 1`, disallowed otherwise).
   - `vk_memory.cpp`: device memory shared between resources: blocks per memory type (64 MiB, less where the
     heaps are small), a first-fit free list per block that joins freed neighbours, a block of its own for a
     request over half a block, host-visible blocks mapped for life, empty blocks handed back, a spinlock for the
     loader's threads.
   - `tests/vulkan/test_device.py` runs the layer on lavapipe with a headless surface: four swapchains (640x360,
     1280x720 with v-sync, 320x200, and 800x600 after a full teardown), 19 frames cleared through dynamic rendering
     and read back pixel for pixel, then everything destroyed; and the same again under the Khronos validation
     layers, which must report nothing (after proving they are awake on a deliberate mistake). The allocator gets
     6000 random allocations and frees of real buffers (each filled with its own pattern and checked when freed,
     no two overlapping, nothing left with the device at the end), then four threads at once.
   - `vk_resources.cpp`: images and buffers. The engine's DXGI formats are turned into Vulkan formats in one table:
     every format the zones' textures use (R16G16B16A16_FLOAT, R8G8B8A8, A8 as R8 behind a (0, 0, 0, R) view, BC1,
     BC2, BC3, BC5) and every one R_InitRenderTargets uses, the three depth families (19/20/21, 39/40, 44/45/46)
     as depth formats whichever member names them, D24S8 replaced by D32S8 on devices without it (AMD's). Images are
     2D, cube or 3D, with every mip, multisampled targets, a sampled view (depth only for depth-stencil) and an
     attachment view. Buffers come in four kinds: static (device-local, written in queue order through staging, as
     UpdateSubresource is), dynamic (host-visible, device-local too where Resizable BAR allows), staging and
     readback. Uploads take a whole subresource with the caller's row and slice pitches, as UpdateSubresource does,
     into a staging buffer, recorded into one batch submitted by FlushUploads; a subresource bigger than what is left
     goes up in pieces down to one row of blocks, and the images written are left ready to sample. BC texture
     compression is now a requirement of the device, anisotropic filtering enabled where there is one.
   - The test adds: 16 texture formats at odd sizes with every mip uploaded from padded rows and read back byte for
     byte, a cube's six faces, a volume's slices, a 64 KB mip through 4 KB of staging, a static buffer in pieces, a
     dynamic one written directly, the render targets R_InitRenderTargets makes (colour, the three depth families,
     4x multisampled), refusals (unknown formats, a BC1 target, a row bigger than the staging buffer), and every
     byte of memory given back.
   - `vk_sampler.cpp`: the engine's 8-bit sampler states (filter in bits 0-2, mip filter in bit 4, wrap or clamp
     per axis in bits 5-7) through R_HW_ForceSamplerState's own D3D11 filter table, for each r_texFilterQuality,
     made once at start-up so drawing threads only read: point, bilinear, trilinear, anisotropic (1 << quality,
     limited to the device) and the shadow maps' comparison (GREATER, the depth being reversed). The 768
     state-quality pairs share 56 samplers. Unlike the Direct3D build, a change of r_texFilterQuality takes effect.
     The test checks the table against the faithful source's (`r_store_local.h`) as well as the decoding.
   - `vk_context.cpp`: command contexts. The immediate one records primary command buffers, a deferred one (a
     worker thread's) secondary ones, inside a pass (inheriting its attachments' formats) or outside one; each has a
     command pool and a persistently mapped constant ring per frame slot, aligned to the device's uniform offset
     alignment, moving on to a buffer twice as large when it fills and keeping it for the slot's later frames.
   - The test adds: the sampler decoding and sharing; four threads recording at once with their constants copied
     where each asked; four secondaries clearing narrowing columns inside one pass, which comes out right only in
     the engine's order; a ring growing and being reused; every ring buffer given back.
   - `vk_pipeline.cpp`: the pipeline layout, the state bits and the pipelines. Measured over all 3923 shaders of
     the multiplayer zones, vertex shaders declare cb0-cb3 only and pixel shaders cb0-cb3, t0-t15 and s0-s15:
     36 bindings, more than the 32 push descriptors devices guarantee. So set 0 is pushed (the constant buffers at
     bindings 0-3, the textures at 4-19, which change per draw, and the late latch's camera block at 20) and set 1 holds the samplers (0-15) as descriptor
     sets made once per combination and kept (a hashed cache, safe for the workers); the shader compiler is given
     the same layout. A GfxStateBits' two words become the rasterizer, blend and depth-stencil state exactly as
     Load_CreateStateBits, R_HW_CreateBlendState and R_HW_CreateDepthStencilState build theirs, through the same
     tables (the test checks them against `r_store_local.h`) and with their quirks: stencil only when the front
     face asks, a one-sided stencil copied to the back face, a blend with no valid D3D11 value leaving the default
     state as a failed CreateBlendState does. Viewport (flipped, Direct3D's y down), scissor, depth bias (the
     shadow maps' from sm_polygonOffsetBias/Scale), stencil reference and write mask are dynamic. Pipelines go
     through a VkPipelineCache whose data is saved and given back next time; data the driver doesn't recognise is
     ignored, or the cache starts empty. Wireframe (state bit 31) needs fillModeNonSolid, enabled where present.
   - The test adds: the state decoding (culling, wireframe, write masks, blending and its invalid cases, polygon
     offsets, one- and two-sided stencil), the layout and the sampler-set cache, then real draws with GLSL shaders
     bound as the game's are: a textured quad that comes out with Direct3D's orientation (the texture's top-left
     at the target's, clockwise triangles front-facing; with Vulkan's default winding it fails), front-face
     culling, alpha blending, and reversed depth with GREATER keeping the nearer of three quads; and the pipeline
     cache saved, reloaded and fed garbage (lavapipe's cache data is a 32-byte header: the reload is exercised,
     the caching itself is only measured on a real driver). 90 checks, then 93 under the validation layers, which
     report nothing.

   Not done yet: the engine's own objects on top of this: GfxImage's texture, the vertex and index buffers, the
   vertex declarations as VertexLayouts, a material's pipelines made when its zone loads, and the cache file in the
   game folder. That is the first frame's work (step 4). The Windows host and the exclusive fullscreen calls compile for Windows but
   have not run: no test machine here has a display, so they are first exercised with the first frame (step 4).

   The Khronos headers are the build machine's (`libvulkan-dev`, or a Vulkan SDK named by `VULKAN_SDK`), reached
   through a directory that holds only them; they are not copied into this repo.
4. **First frame:** device and swapchain from R_CreateDeviceInternal, clears and present, then the 2D path
   (RB_DrawStretchPic and the UI quads): the menus. Every function that calls Direct3D on the way from start-up to
   the menus needs its Vulkan version first, since the Vulkan build has no Direct3D device to fall back on. Done so
   far:
   - `vk_renderer.h`: the renderer's one instance (device, memory, uploads, samplers, pipeline layout and cache,
     textures) that the engine-facing functions work through.
   - Textures (`vk_texture.cpp`, and `enhanced/gfx_vk/r_image.cpp` for the engine's functions):
     Image_Create2DTexture_PC, Image_Create3DTexture_PC, Image_CreateCubeTexture_PC, Store_ImageUploadData,
     Store_ImageUploadVolume and Image_Release. A GfxImage's texture field holds the renderer's image; each
     function keeps the faithful one's bookkeeping (the size and type fields, the memory counters) and replaces only
     the Direct3D work. Descriptions follow Store_DescribeImage2D/3D/Cube (the depth families, flag 0x20000 for
     targets, 0x40000 for multisampling at r_aaSamples, 0 mips for the full chain); initial data is read as
     D3D11_SUBRESOURCE_DATA, faces outer and mips inner; uploads take the formats the engine uploads and skip the
     rest as it does, but at each format's real size (the original's tables are wrong for formats 10 and 11 and for
     a volume's slices: bugs.tsv B0118, B0119). A released image is destroyed once the frame it was released in has
     finished. The build's symbol table shows these replacing the faithful functions at their addresses. The test
     adds 15 checks on lavapipe.
   - Shaders and vertex declarations (`vk_shader.cpp`, and `enhanced/gfx_vk/r_material.cpp`):
     Load_CreateMaterialVertexShader and Load_CreateMaterialPixelShader compile the zone's bytecode to SPIR-V where
     the Direct3D build calls CreateVertexShader / CreatePixelShader, into a module held where the shader object was
     (a shader that won't compile is reported with what stopped it, and left null). Material_BuildVertexDecl keeps the
     faithful element table and matches it against the vertex shader's input signature (its ISGN chunk) by semantic
     and index, without case, as CreateInputLayout does: an element's attribute goes to its register's location,
     elements the shader doesn't read are left out, and a shader input no element supplies fails the declaration.
     Vertex strides became dynamic pipeline state, since an input layout has none. Material_ReleaseTechniqueSetResources
     gives shaders and layouts back, Load_CreateStateBits makes no state objects (the bits select the pipeline), and
     Material_WarmAllShaders keeps only its bookkeeping (the Vulkan renderer compiles at load, so there is nothing to
     warm). The test assembles its own small vs_4_0 / ps_4_0 programs with an input signature (the game's shaders
     are not in the repository), compiles them through the store, builds a declaration from out-of-order elements over
     two buffers with one the shader doesn't read, and draws with it: every pixel's colour is its own texture
     coordinate. 9 more checks.
   - Vertex and index buffers (`vk_buffer.cpp`, and `enhanced/gfx_vk/r_buffers.cpp`): Load_VertexBuffer and
     Load_IndexBuffer make device-local buffers filled through staging; R_InitDynamicVertexBufferState and
     R_InitDynamicMesh make dynamic ones, R_ShutdownSkinnedVertexBuffers releases the skinned pool's. A dynamic
     buffer is eight copies in one persistently mapped buffer: a WRITE_DISCARD map moves to the next copy (Direct3D
     renames the buffer instead), WRITE_NO_OVERWRITE stays, and a draw binds at the current copy's offset. A copy is
     taken again only two frames after it was last taken, once BeginFrame has waited for that frame; a frame that
     discards one buffer more often than the copies allow gets no memory rather than memory the GPU may be reading,
     and the store counts it. The engine functions that map these buffers (R_SetVertexData,
     R_SetIndexDataIndexCount, RB_UploadDynamicBuffers) bind them on a command context, so they come with the
     drawing. The test (10 more checks) found a bug of this layer's own before it was committed: a copy's frame was
     stored plus one, with 0 for "never taken", so copies taken in frame 0xFFFFFFFF looked free in the next.
   - The device (`vk_renderer.cpp`, and `enhanced/gfx_vk/r_init.cpp`): CreateRenderer makes everything from one
     description (device, swapchain, memory, uploads, samplers, layout, pipeline cache, the texture, shader and buffer
     stores, the render thread's context and 4x33 worker contexts) and undoes it all when any part fails;
     DestroyRenderer waits for the GPU and tears it down in reverse. R_CreateDeviceInternal makes the renderer for the
     game's window (in memory from VirtualAlloc, with the shader compiler's 16 MiB arena) at the swap chain
     description's size, v-sync from r_vsync, and with the fullscreen request for r_monitor's monitor when the window
     parms ask for fullscreen; it keeps the faithful bookkeeping (OutputWindow, r_shaderWarming registered but off,
     the fullscreen and native sizes), puts the render thread's context in dx.context and leaves dx.device and
     dx.swapChain null. R_SetFullscreenOutput takes the display and sets r_currentMonitor; when exclusive fullscreen
     can't be had the renderer says so and the window is minimised, as the Direct3D build does when
     SetFullscreenState fails. R_InitHardware is the faithful one with the worker contexts in dx.cmdBuf where it
     creates deferred contexts (and no topology call: that is pipeline state). Error text goes through Com_Printf,
     which the enhanced build restores (the Store exe compiled Com_PrintError out). P0005's Direct3D device creation
     (`enhanced/gfx_d3d/r_init.cpp`) is left out of the Vulkan build. The test makes the renderer twice with every
     worker context (watched by the validation layers for its whole life), records on the last worker, and checks
     a machine without a surface is refused with nothing left behind: 13 more checks. Not yet run on Windows; the
     next functions on the way to the menus are R_CreateForInitOrReset's render targets, R_SetRenderTarget, the
     present (RB_SwapBuffers) and the window's activation handling, which still call the null swap chain.
   - Render targets (`vk_target.cpp`, views in `vk_texture.cpp`, and `enhanced/gfx_vk/r_rendertarget.cpp`):
     Store_ImageSetupRenderTarget, Store_InitSizedTargetWithDepth, R_InitSizedRenderTargetImage, R_ShareRenderTargetMip,
     R_CreateDepthReadImage, R_AllocateTempRenderTarget, R_InitRenderTargets, R_ShutdownRenderTargets and
     R_ShutdownExtraCamRenderTargets. A StoreRenderTarget's colorView and depthView hold TargetViews: one mip of an
     image as an attachment, in the view description's format; the back buffer's is whichever swapchain image the
     frame acquired. Direct3D's other shader resource views are views of an image too (a mip of $ssao_csz and of the
     depth of field chain, the scene read as sRGB, a depth buffer read as its depth), held in the GfxImage like any
     texture. Images and views are counted as COM objects are: the engine's AddRef and Release become Retain and
     Release one for one, a view holds its image as a Direct3D view holds its resource, and an object goes once its
     last reference is released and that frame has finished. A release with no reference left is counted and frees
     nothing. Format rules follow Direct3D's: another format only of a typeless (mutable) image, depth views only of
     depth images, targets only of images made as targets. The test (8 more checks) clears two mips through their own
     views and reads both back, checks the sRGB and depth views, the refusals, the back buffer's count, and that an
     image outlives its own reference while views hold it.
   - The rest of what a device holds (`vk_query.cpp`, staging volumes in `vk_texture.cpp`; R_CreateForInitOrReset and
     R_ReleaseDxResources in `enhanced/gfx_vk/r_init.cpp`, R_FreeRenderBuffers in `r_rendercmds.cpp`,
     RB_AllocSunFlareQueries and RB_FreeSunFlareQueries in `rb_sky.cpp`, R_CreateParticleCloudBuffer in
     `r_buffers.cpp`). Queries: an event query (the fences, dx.flushGpuQuery) is done once the frame it was ended in
     has finished on the GPU; an occlusion query has a ring of three slots in one query pool, each reset by the CPU
     once the frame that last used it has finished (Vulkan 1.2's host query reset, now required), so it can be begun
     again while the last result is on its way; GetData never waits, as D3D11's doesn't. A begin that finds every
     slot in flight is dropped and counted, and the last result stands. Counts are exact where the device has
     occlusionQueryPrecise (enabled when present). The model lighting's staging volumes are CPU-written buffers with
     D3D11's tight pitches. The particle cloud's geometry moved to `include/gfx_d3d/r_particle_cloud.h` so both builds
     make it from the same code (the faithful test still passes). The release functions also release what the
     faithful ones never do, which every device reset leaked (bugs.tsv B0123). The test (8 more checks) runs real
     frames: queries not ready while their frame is recorded and ready after, a dropped begin, deferred release; the
     occlusion count is checked only for an empty frame (0) until the draw path can draw into one.
   - Frames, targets and clears (`vk_pass.cpp`, the frame in `vk_renderer.cpp`; R_SetRenderTarget and Store_ClearScreen
     in `enhanced/gfx_vk/r_state.cpp`, RB_SwapBuffers and RB_UploadDynamicBuffers in `rb_backend.cpp`). A frame begins
     with the first thing the render thread records after a present (the swapchain image is acquired then, and what
     was released in frames that have since finished is destroyed) and ends with RB_SwapBuffers; its commands are
     submitted between the image's acquisition and its hand-over to presentation. A context's PassState keeps what the
     engine binds (targets, the pixel shader's textures, the viewport) across frames, as Direct3D does, and opens a
     dynamic-rendering pass only when something is drawn or cleared: a clear of a bound target before its pass opens
     becomes the pass's clear load operation, a clear of a view that isn't bound is a pass of its own, and a target's
     mips move between attachment and shader-read layouts outside any pass (an open pass ends and reopens over what it
     drew). A texture that is also a bound target is unbound, as Direct3D unbinds it. A v-sync change (r_vsync, or
     r_loadingScreen, which asks for v-sync) or a swapchain gone out of date remakes the swapchain before the next
     frame; the window's resize (RB_RenderThread's RB_ResizeBuffers) remakes it at the new size. RB_RenderThread is the
     enhanced build's own loop (P0008, P0009), shared: the three renderer-specific pieces it calls (the frame's
     uploads, the resize, whether there is a swapchain) are defined per renderer. The test (14 more checks) clears
     targets through all of these paths in real frames and reads them back, presents through the renderer, remakes the
     swapchain for v-sync and checks a released texture goes once its frame has finished; the validation layers check
     every layout change. Not yet: workers' contexts binding targets (their passes are the draw path's), the copy of
     the back buffer for a high-resolution screenshot (the screenshot's thread is released without one) and the WebM
     capture.
   - Drawing (`vk_draw.cpp`, `vk_state.cpp`, the pipeline table in `vk_pipeline.cpp`; R_SetState and
     R_HW_ForceSamplerState in `enhanced/gfx_vk/rb_backend.cpp`, R_DrawIndexedPrimitive, R_ChangeDepthRange,
     R_ClearAllStreamSources, R_HW_SetDepthStencilState, R_ForceDefaultSamplers and R_SetReflectionProbe in `r_state.cpp`,
     R_SetupPass, R_UpdateVertexDecl, R_SetIndexDataIndexCount and R_SetVertexData in `r_shade.cpp`, R_SetStreamSource
     in `rb_shade.cpp`, Load_CreateStateBits in `r_material.cpp`). A draw opens the pass if it isn't, finds its
     pipeline in a table shared by every drawing thread (keyed by shaders, vertex declaration, the two state words and
     the pass's formats; made the first time it is needed until materials make theirs at load), sets the dynamic state
     (viewport flipped, scissor, depth bias, stencil reference and write mask), pushes the constant buffers and the 16
     textures in one push (an unbound register reads zeros: null descriptors, so VK_EXT_robustness2 is now required),
     binds the sampler set, the vertex streams at each buffer's current copy and the 16-bit index buffer, and draws.
     The engine's blend, depth-stencil and rasterizer state objects are now the renderer's, one per distinct part of the
     state bits (as Direct3D shares identical descriptions), so the engine's pointer comparisons work as before
     (including B0037's stale cache) and binding them puts the two words back together; the rasterizer keeps the depth
     bias it was made with (the shadow maps' from the dvars at load, negated). Constant buffers keep Direct3D's
     persistence: the engine's own copy is uploaded again in a frame that draws with contents set in an earlier one.
     The test (9 more checks) draws through the bound state with the engine's stream numbering, base vertex and first
     index, reads a target back through a texture register into another, checks an unbound register's zeros under a
     scissor, a skipped draw with no stream, the constants' upload into later frames (made to fail without it) and the
     state objects. Then the functions that bind a material's textures (R_SetPassShaderStableArguments and
     R_SetupPassPerObjectArgs, with the inlined R_SetSampler they share, in `r_shade.cpp`; R_TextureOverride in
     `r_state.cpp`), R_InitCmdBufState and R_ShutdownCmdBufState (`r_state_utils.cpp`) and RB_EndTessSurface, the 2D
     path's draw with its viewport and scissor (`rb_shade.cpp`). The draw-list functions that set viewports inline
     (Store_FlushViewportToHardware) and the workers' contexts are the world's (step 5). Of the 147 functions that
     call Direct3D, 58 had their Vulkan versions at that point; analysis/t6mp_msstore/d3d/functions.tsv against the
     Vulkan build's symbol table gives the rest.
   - The frame's commands and the front end's pieces (`rb_backend_store.cpp`, `r_ui3d.cpp`, `r_image_store.cpp`,
     R_GetMonitorDimensions in `r_init.cpp`): RB_CallExecuteRenderCommands (its end-of-frame fence an event query),
     RB_SetUIStencilState, RB_UI3D_RenderToTexture and R_UI3D_Shutdown (the front end's 3D windows),
     Image_ReleaseStreamed (the fallback texture shared with a reference of its own, as the faithful AddRef),
     Store_ReleaseStateObjects (nothing to release: samplers exist for every quality and state objects live with the
     renderer) and R_GetMonitorDimensions (r_monitor in EnumDisplayMonitors' order). RB_SetGammaRamp applies the
     faithful brightness curve only while exclusive fullscreen is held, as DXGI's gamma control does, through the
     display's GDI ramp (Vulkan has none), and the display's own ramp is put back when exclusive fullscreen goes
     (RB_SwapBuffers); whether Windows accepts the darkest settings' ramps (it refuses ramps far from the identity) is
     to be seen on Windows. 66 of the 147 now have Vulkan versions. R_GetDirectDrawAvailableVidMem and
     R_GetDirectDrawTotalVidMem call DirectDraw, not Direct3D 11, and work unchanged without a Direct3D device.
   - Videos (`r_cinematic_bink.cpp`, CopyStagingToImage in `vk_pass.cpp`): Bink decodes each frame's planes into
     staging textures, mapped for their whole life, so the lock hands out their memory and pitch and the unlock has
     nothing to unmap; the frame shown is copied into the draw planes (sampled R8 images) on the render thread's
     context, outside any pass, as the Direct3D build's CopyResource. A plane's texture pointer and its draw image's
     view, two objects in Direct3D, are one image here with one reference. A plane being copied in a frame still on
     the GPU is not waited for when Bink writes it again; Bink writes its frames in turn, and BeginFrame has waited for
     all but the last two frames, so this holds as long as Bink buffers at least three frames (to be checked on
     Windows). Like Direct3D's immediate context, the render thread's is used from the cinematic code under
     s_criticalSectionDxDevice. 71 of the 147 now have Vulkan versions. The test adds a staging copy read back
     (2 more checks).
   - Exclusive fullscreen and the window (`r_init.cpp`, `win_wndproc.cpp`, display modes in `vk_win32.cpp`):
     R_SetFullscreenOutput, R_CheckAndApplyVidRestart and MainWndProc. Entering exclusive fullscreen sets the
     monitor's display mode to the buffers' size (ChangeDisplaySettingsEx, what DXGI's SetFullscreenState does),
     makes the swapchain with the request for that monitor (one made for a window disallows it) and takes the display;
     leaving gives the display back with its own mode and gamma ramp and makes the next swapchain for a window. A
     swapchain made again while the display was held takes it again. Vulkan's swapchain is not thread-safe the way
     SetFullscreenState is, so these changes are made only on the render thread: from the window procedure (WM_SIZE
     taking the display back, WM_ACTIVATE letting it go) they are asked for and made before the render thread's next
     frame. ResizeTarget becomes the display's mode in exclusive fullscreen and the window's client size otherwise.
     MainWndProc's WM_ACTIVATE no longer reaches a null swap chain (B0110). 74 of the 147 now have Vulkan versions.
   - R_SetQuadMeshData (`r_meshdata.cpp`) and R_ShutdownInternal (`r_init.cpp`): at shutdown the display gets its own
     mode and gamma ramp back, then the renderer is destroyed and its memory freed. The two buffers the
     shutdown releases (store_worldVb0, store_worldVb1) are the loaded world's vertex buffers, so this runs at every
     map's unload. 76 of the 147 now have Vulkan versions.
5. **World** (in progress): static and dynamic geometry, the lit, depth and shadow passes on the worker contexts,
   post-processing, resolves, queries.
   - Workers (`vk_pass.cpp` FinishCommandList and ExecuteCommandList; the worker commands in `r_workercmds.cpp` and
     `r_draw_lit.cpp`, the views in `rb_draw3d.cpp`). Each of the 4 x 33 worker contexts has its own pass state, begun
     for the frame the first time the worker uses it. A worker records into a secondary command buffer with passes of
     its own; since it records before, and in no fixed order with, what the render thread does to the same images, it
     keeps its own view of each target mip's layout: the layout its commands first want and where they leave it. The
     render thread executes a worker's list outside any pass, first bringing each mip from wherever it then is to the
     layout the list starts from, and then takes the list's last layout as the mip's. Finishing a list returns the
     worker's bound state to its defaults, as FinishCommandList(FALSE) does; executing one leaves the render thread's
     bound state as it was, as ExecuteCommandList(RestoreContextState TRUE) does. The worker commands lose their
     constant buffer and topology binds (constants are bound per draw, topology is pipeline state). Ported:
     r_draw_lit_static_modelCallback, r_draw_depthCallback, R_DrawLitCmd, R_DrawLitBspCmd, RB_SonarRenderToTexture,
     RB_DrawLitCommandBuffer, RB_DrawMiscCommandBuffer and RB_StandardDrawCommands (the frame's fence an event query).
     The test (3 more checks) records a worker's draw of a target the render thread cleared in the same frame, checks
     the images' own layouts are untouched while it records and set from its list once executed, and reads the result
     back; without the execute-time layout changes the validation layers report the wrong layouts. 83 of the 147 now
     have Vulkan versions.
   - Drawing and passes (`rb_tess.cpp`, `r_draw_xmodel.cpp`, `r_draw_bsp.cpp`, `r_draw_staticmodel.cpp`, the
     surface lists in `rb_backend_store.cpp`, the scene targets in `rb_draw3d.cpp`, `rb_postfx.cpp`, `rb_spotshadow.cpp`,
     `r_draw_sunshadow.cpp`, `rb_imagefilter.cpp`, the queries in `rb_corona.cpp`, `rb_sky.cpp` and `rb_query.cpp`).
     These functions differ from the faithful ones only in the calls they make on the Direct3D context and in
     r_store_local.h's helpers that wrap such calls: each call is the renderer's function of the same name in
     `engine_objects.h` (`Vk_IASetIndexBuffer`, `Vk_PSSetShaderResources`, `Vk_RSSetViewports`, `Vk_RSSetScissorRects`,
     `Vk_ClearRenderTargetView`, `Vk_ClearDepthStencilView`, `Vk_Begin` / `Vk_End` / `Vk_GetData` for queries,
     `Vk_Map` / `Vk_Unmap`, `Vk_FlushViewportToHardware` and so on), with its arguments unchanged, so the code above
     each call is the faithful code. A file whose other functions need no change declares them rather than repeating
     them. Ported: RB_EndTessSurface's callers in tess (12), the xmodel, BSP and static model draws (6), R_DrawSurfs,
     R_DrawSurfsBsp, R_DrawSurfsStaticModel, R_DrawSurfsDepthOnly, R_ResolveFloatZ, R_SetAndClearSceneTarget,
     RB_CompositeSceneGroup, RB_HW_ReadOcclusionQuery, RB_SampleSunFlareQueries, RB_DrawOcclusionQuerySprite,
     RB_CreateVisionLut, RB_SSAO, RB_BloomLDR, RB_DepthOfFieldFX, RB_DepthOfFieldHQ, the spot and sun shadow map
     callbacks and RB_FilterImage. 119 of the 147 now have Vulkan versions.
   - Copies, resolves and mips (CopyImage, CopyFirstMip, ResolveImage, GenerateMips, CopyBackBuffer and
     CopyStagingToImage in `vk_pass.cpp`): each is recorded outside any pass. A target's mips are moved through the
     passes' own layout tracking and left in the transfer layouts for the next pass to move; any other image goes back
     to its resting layout. GetResource is the view's owner, so the copies are of whole images as in Direct3D.
     GenerateMips is a chain of linear blits. The back buffer is read by a blit from the frame's swapchain image (which
     also puts BGRA into an RGBA image) and handed back as an attachment; a surface that can't be read from is not
     copied. R_Resolve (resolve when the target is multisampled, copy otherwise, the back buffer from the swapchain),
     RB_PCCopyImageGenMIPCmd (the image made again as a 256 x 256 target with every mip under the faithful test),
     R_UploadModelLighting (the staging volume mapped for its life, copied with both slices; the volumes take turns,
     which is safe as long as it runs once a frame) and RB_AdditionalPostFX. RB_AdditionalPostFX's NVIDIA SLI bracket
     around saving the screen is not kept: it is taken only when the Direct3D device was made through NvAPI, which this
     build never does. 123 of the 147 now have Vulkan versions. The test (10 more checks) reads back each copy; without
     the swapchain image's return to an attachment the validation layers report it, and without the source mip's move
     the mip chain is wrong.
   - R_HW_CreateBlendState and R_HW_CreateDepthStencilState (`r_state.cpp`) hand out the renderer's state objects for
     the bits, and Load_CreateStateBits, R_HW_SetDepthStencilState and RB_SetUIStencilState call them as the faithful
     functions do. 125 of the 147.
   - Screenshots (`r_screenshot.cpp`, `jpeg_screenshot.cpp`, `demo_playback.cpp`, the swap in `rb_backend.cpp`). A
     frame can end without presenting (EndFrame's `present`): its commands are submitted, the swapchain image stays
     ours, and the next frame draws on into it, as the Direct3D build skips Present while a high-resolution screenshot
     is taken. Readback staging textures (CPU-readable, mapped for their life) take copies of images. Each tile of a
     high-resolution screenshot is copied from the back buffer into the tile image and its staging copy, the frame
     ended unpresented and waited for, and only then is the screenshot's thread released, where the Direct3D build's
     map of the staging copy waits for the copy instead. The screenshot command runs on the main thread, where the
     Direct3D build copies the back buffer through the immediate context under its lock; the Vulkan frame belongs to
     the render thread, so the main thread asks for the copy and the render thread makes it at the end of its next
     frame, waits for it and hands it over (R_VkReadBackBuffer; no frame within two seconds is no picture).
     Staging textures are now given back once their frame has finished instead of waiting for the whole device, which
     no thread but the render thread may do while it submits. 128 of the 147. The test (5 more checks) reads back a
     copy from a frame that was not presented, then checks the next frame keeps and presents the same image with what
     it held; waiting on the acquire semaphore for a kept image hangs the frame.
   - Not ported, with reasons:
     - TXAA (RB_ResolveTXAA, TxaaResolveDX): NVIDIA's TXAA library, linked into the exe, draws with Direct3D 11
       itself. The Direct3D build turns it on (r_txaaSupported) only when the device was made through NvAPI and the
       library opened on it; the Vulkan build never does, so r_txaa is turned off as on any other card, and the
       faithful RB_BloomLDR never calls RB_ResolveTXAA. A temporal resolve of the renderer's own is a later
       enhancement.
     - RB_RenderThread is the enhanced build's shared loop (`enhanced/gfx_d3d/rb_backend.cpp`), which calls the
       renderer's own frame, resize and swapchain functions and makes no Direct3D call in the Vulkan build.
     - R_GetDirectDrawAvailableVidMem and R_GetDirectDrawTotalVidMem query DirectDraw, not Direct3D 11, and work
       without a Direct3D device.
   - Textures the CPU writes (CreateDynamicTexture, MapDynamicTexture in `vk_texture.cpp`; RecordDynamicUploads in
     `vk_pass.cpp`): the image the GPU samples and up to six staging copies. Map(WRITE_DISCARD) hands out a copy no
     frame still on the GPU may read (one copied in a frame whose slot has been waited for since), Unmap leaves it
     waiting, and the render thread copies what waits into the images before the next thing it records, so draws
     recorded after an Unmap see the new contents as in Direct3D. Writing again before the copy is made replaces what
     waits. Map is safe from any thread (the URL loader's, the main thread's), as the immediate context is under
     s_criticalSectionDxDevice in the Direct3D build. A Map that finds no copy free fails; where the faithful code
     doesn't check its Map (B0089, B0104, B0105), the Vulkan version then skips the write instead of writing through
     a null pointer. Ported: WebM_UpdateImageTexture, WebM_Frame, WebM_FrameAllAutoFrames (the camera picture),
     WebM_Clear, WebM_camera_Enable, Url_Load_Jpeg, Url_Load_Work, VCS_Start, VCS_Frame and
     UI_GeneratePlaylistPopulationTextureInternal (its inlined texture editor). 138 of the 147.
   - The WebM livestream capture (`webm_capture_pc.cpp`): the exe's capture shaders compiled like the zones', the quad
     as a static vertex buffer, its layout matched against the vertex shader, and its D3D11 state descriptions as the
     renderer's state objects for the same states. The draw is a non-indexed triangle strip (Draw in `vk_draw.cpp`), on
     the render thread's pass state, read out first and set back after (SaveBindings / RestoreBindings, where the
     faithful code makes the OM/RS/IA/VS/PS Get and Set calls; it puts the shaders back as they were bound). The
     Direct3D build tells the capture thread to read the copy it has just asked for and lets that thread's Map wait
     for it; a Vulkan frame can only be waited for once it is submitted, so the thread is told about the previous
     copy once its frame has finished, and three copies take turns where the Direct3D build has two, which keeps the
     next frame's copy off the one the thread may still be reading. 142 of the 147: everything but the four
     functions not ported with reasons above and RB_RenderThread. With the four the census found later (see "The
     surface"), 147 of 152.
   - The test (9 more checks) writes a dynamic texture before and during frames and reads each frame's contents back,
     and draws the quad as a non-indexed strip with bindings set back after.
6. **Switch over:** the Vulkan build becomes the enhanced build; Direct3D-only enhancements retired; then HDR. (The late
   latch and Reflex came first: P0165, P0166.)

Each step is checked against frames from the Direct3D 11 build on the same scene, and against the validation layers.

## Optimisation

The Vulkan build is compiled with `-O2 -fno-strict-aliasing` (`tools/build_recon.py`: always with `--vulkan`, and
with `--optimize` for any build); every other build stays at `-O0`. Until December 2026 the Vulkan build was `-O0`
too, so every draw went through unoptimised code: on an Intel Arc laptop it ran at about 70 FPS with the GPU mostly
idle, against about 180 FPS for the original Direct3D game. The emulated tests (tests/enhanced, tests/differential)
run the `-O0` Direct3D build; run against an `--optimize` build, four of them can't find statics or imports that
optimisation removed or inlined (P0009's timing log state, P0014/P0022's SRW lock), which is the harness's reliance
on the unoptimised layout, not a change in behaviour.

### Draw submission and profiling (P0068)

The sampler table keeps a byte index per quality and state. The draw path compares the sixteen indices against
the last successful set 1 bind. A repeated key skips the shared lookup and descriptor bind. A matching pipeline
description also skips the shared table. Each recording tracks its own dynamic state, vertex buffers and index
buffer, including offsets into renamed buffers. A new recording epoch or execution of a secondary command buffer
invalidates the bindings. Set 0 still pushes the current constants and texture views on every draw.

Set `com_frameTiming 1` to collect one-second reports in `t6_frame_timing.log` or `t6_frame_timing_zm.log`.
Use `com_frameTiming 0` to stop. Compare the same camera path and frame cap after warming up the pipelines.
`vk present` measures end-of-frame submission and presentation. `vk lighting` covers model-lighting volume updates.
Both are CPU times included in render time. The maxima are per call. The final fields average counts per present
across the immediate context and executed workers. Compare `attempts` with `pipelines` and `samplers` to see how
often draws require table lookups. `dynamic`, `vertex` and `index` count emitted state commands. Check the existing
render time and main-thread waits to determine whether lower command counts improve frame time.

## Start-up log

The Vulkan build writes `t6_vulkan.log` next to `t6_enhanced.dll` (Zombies: `t6_vulkan_zm.log` next to
`t6_enhanced_zm.dll`; made anew each run): every monitor's modes (how
many were kept, the largest, the native size, the desktop's size and rate), the `r_mode` and refresh rate chosen, each
attempt to make the renderer (size, `r_fullscreen`, samples) with the reason it failed, and each change of exclusive
fullscreen. R_Init retries a failed renderer at fewer samples and then smaller modes before the game's "DirectX
encountered an unrecoverable error" box, which says nothing; the log says which step failed. The GPU and driver are
logged too, and a swapchain that can't be made is logged with its VkResult and parameters.

The exe declares no DPI awareness, so on a scaled display Windows reported scaled sizes (B0132); the Vulkan build makes
the process per-monitor DPI aware before the window exists (P0029). A driver that has `VK_EXT_full_screen_exclusive`
but refuses an exclusive swapchain for the window is treated like one without the extension: a borderless window
covering the monitor, said in the log.

## Running under Wine

`python3 tools/build_runtime.py --build t6mp_msstore --vulkan` writes the Vulkan build's two DLLs to
`build/t6mp_msstore/runtime-vulkan/`, installed like the Direct3D build's (docs/enhanced-build.md). Both builds were run
under Wine 9.0 (Ubuntu's) on a virtual display with no GPU, from the R2 startup assets (`bo2/DUMP/`: the exe, XCurl,
Bink, `localization_en.txt`, `zone/all/base.ipak`, `zone/english/en_base.ipak` and the startup fastfiles, with
`patch_ui_mp.ff` and `frontend_patch.ff`), with `com_frameTiming 1`. The Direct3D build draws through Wine's wined3d
(OpenGL on llvmpipe), the Vulkan build through winevulkan on lavapipe: both are Mesa's software rasterizers on the same
two CPU cores, so the numbers say how the two builds compare there, not what a GPU does.

| Main menu, 1280 x 720, after the first minute (80 one-second samples) | Direct3D 11 (wined3d) | Vulkan (lavapipe) |
|---|---|---|
| Frames per second, mean (median) | 6.6 (6.3) | 7.3 (7.2) |
| Render thread per frame, ms | 168 | 137 |

The Vulkan build draws the same main menu. Under the validation layers it reports nothing of its own (Wine's
winevulkan reports one of its own). What the runs found, fixed:
- **B0124** (both builds): LUI's raw file reader never ends a chunk, so the enhanced settings menu script (P0024, Lua
  source) was compiled as its text repeated until the compiler gave up, and LUI stopped the game at startup with
  EXE_UI_ERROR 42180. The reader is reconstructed (`LUI_CoD_FFReader`, MP 1406B15F0, ZM 1406AECE0) and the enhanced
  one ends the served script after one pass.
- The allocator (1.5 MB) was zeroed through a stack temporary in the unoptimised build, past the end of the render
  thread's stack (Wine hung probing it).
- r_aaSamples 2 is not a count every Vulkan device takes (lavapipe takes 1 and 4): the count is now the most the
  device's targets take at or below it, in DX(multiSampleType) too, since the engine picks its resolve shaders by it.
- A pass over the back buffer now ends at the swapchain image's real size, and a swapchain that no longer fits its
  window's client area is made again (once per window size), as Windows sizes a swapchain by its window.
- r_fullscreen 1 with no exclusive fullscreen (winevulkan has none): see "Decided" (now a borderless window).
- Textures uploaded by the zones' loaders sat in the upload batch until it filled, so draws sampled them before they
  were uploaded (the menu's logo was missing): the batch is now submitted before each frame, and an image still in it
  is drawn in the layout it will have then.

Into a match (`--custom-games`, Start Match on Aftermath, Team Deathmatch): both builds load mp_la and spawn the
player, and the Vulkan build's frame at the spawn matches the Direct3D build's; under the validation layers it reports
nothing of its own there either. On the way, fixed:
- The upload batch and the queue raced between the loading threads and the render thread (lavapipe crashed in its
  queue thread): the renderer's resources and its queue now each have a lock.
- dx.device is the renderer's device while it lives (R_Init chooses a device reset or a new window by it).
- Five Direct3D functions the census had missed now have Vulkan versions (DB_UnbindRenderState,
  XModelReleaseResources, Material_ReleaseMaterialResources, R_PreCreateWindow, R_DrawBspDrawSurfsLit). The last is the
  lit world draw: the exe's own ran, and its reflection probe and lightmap binds went into the renderer's context, so
  t13 kept a 3D volume and the world's ground and walls drew black.
- Pixel shaders with discard use SPIR-V's demote to helper invocation, which is a Vulkan 1.3 feature the device must
  enable: it is now required and enabled.
- A reconstruction error, in the faithful code too: the mark-mesh and brush-model lists (R_TessMarkMeshList,
  R_TessBModel) bound the lightmap with the address of `samplerTexture[13]` where the exe passes the image itself
  (1407712D9, 1407736AA: `r9` is `lightmaps[i].secondary`). The Vulkan build then read an engine GfxImage as its own
  Image and, a minute or two into a match, faulted on the render thread. The differential test compared that argument
  only as "a pointer"; PSSetShaderResources' views are now compared by content, and both tests fail on the old code.
- Under Wine that fault did not stop the game: the unwinder faulted again on every frame of the render thread's stack
  until the stack ran out and the thread ended, and the main thread waited for it forever. The DLL had no unwind table
  at all: with -ffreestanding and -fno-exceptions, clang leaves out the .pdata/.xdata that x64 Windows needs for every
  function that moves the stack, so no exception could be dispatched through the DLL's frames, on Windows either.
  Every x64 build is now compiled with -fasynchronous-unwind-tables, and build_recon.py fails the link if a function
  compiled from src/ or enhanced/ moves the stack without an entry (hybrid.obj's one-jump thunks need none).

A match needs `zone/all/faction_fbi_mp.ff` and `faction_pmc_mp.ff` (and `zone/english/en_faction_*`), the factions'
fastfiles mp_la loads. Without them both builds stayed on the loading screen while the server played the match: the
zones' total stayed short and the loaded fraction never reached one.

| In the match, Choose Class over the world, 1280 x 720 (about 450 one-second samples each) | Direct3D 11 (wined3d) | Vulkan (lavapipe) |
|---|---|---|
| Frames per second | 0.8 | 1.0 |

The player walks, turns, fires and strafes in the Vulkan build, and the match runs on with nothing reported. Not compared yet: real GPUs, where the Direct3D build runs on the driver's own Direct3D 11.

## Decided

- **Exclusive fullscreen is real exclusive fullscreen.** `r_fullscreen 1` takes the display with
  `VK_EXT_full_screen_exclusive` in application-controlled mode: the swapchain is created with
  `VK_FULL_SCREEN_EXCLUSIVE_APPLICATION_CONTROLLED_EXT` for the monitor `r_monitor` names
  (`VkSurfaceFullScreenExclusiveWin32InfoEXT`), the display mode is set to `r_mode`'s, and
  `vkAcquireFullScreenExclusiveModeEXT` / `vkReleaseFullScreenExclusiveModeEXT` take and give back the display where
  the Direct3D build calls `SetFullscreenState` (R_SetFullscreenOutput, R_CheckAndApplyVidRestart, the window's
  activation handling at `14049F960`). Losing it (`VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT`, alt-tab) releases
  and re-acquires on activation, as the engine already minimises and restores. `r_fullscreen 0` is a window and
  `r_fullscreen 2` the borderless window it is today (R_InitHardware, R_UpdateWindowStyle), both with immediate
  presentation. A driver without the extension can't do mode 1: the renderer says so at start-up and does not
  quietly pass a borderless window off as exclusive: it reports it, and sets r_fullscreen to 2, the borderless window
  covering the monitor, which is the closest to what mode 1 asks for (an ordinary window, which it used before, sat
  offset by its title bar and border on a screen its size and lost as much at the right and bottom). What failing to
  take the display does in the Direct3D build (minimizing) would otherwise happen again every frame.

- **No DXGI at start-up either.** Two of the exe's start-up functions outside the 147 Direct3D 11 functions used
  DXGI, and one of them made a Direct3D device, and so did one of the enhanced Direct3D build's that the Vulkan build
  linked: `R_PreCreateWindow` (MP 14071F5A0, ZM 14071D150) creates a Direct3D 11 device
  on the first adapter that has an output (through NVAPI on NVIDIA's), lists every output's display modes into
  `dx.displayModes` for `r_mode`, `r_mode1` ... and `r_monitorCount`, and keeps the device in `dx.device` for
  R_CreateDeviceInternal, which releases it and makes its own (B0127); `Sys_FindInfo` (MP 14049AF90, ZM 14049BC00)
  names the video card from DXGI's first adapter; and the enhanced Direct3D build's flip-model swap chain description
  (`R_SetupSwapChainDesc`, P0005) asks a DXGI factory whether it may tear. The exe's two are reconstructed in `src/`
  (tested against both exes), and all three have Vulkan versions: `enhanced/gfx_vk/r_init.cpp` lists each
  monitor's modes from Windows (`EnumDisplaySettingsExA` on the monitor's display device, 32 bits per pixel, as
  `DXGI_MODE_DESC`s) in `EnumDisplayMonitors`' order, the order `r_monitor` already counts in this build, and makes
  no device (the whole list is read and sorted before the 512 that fit are chosen, every size keeping its highest
  rates, and `r_mode` defaults to the monitor's native size: P0028, B0129, B0130; exclusive fullscreen takes
  `r_refreshRate`'s rate, the highest at the size by default, B0131); `enhanced/gfx_vk/win_main.cpp` names the card from the primary display adapter
  (`EnumDisplayDevicesA`); the swap chain description is the original's, the present mode deciding tearing. Under
  Wine with relay tracing on dxgi and d3d11 the Vulkan build calls neither (the Direct3D build: four
  `CreateDXGIFactory1`, `D3D11CreateDevice`, `D3D11CreateDeviceAndSwapChain`). dxgi.dll and d3d11.dll are still
  loaded, because the exe imports them, and Wine's d3d11 loads wined3d with it; nothing calls into them.

## Open

- **D3D11's blend validation with blending off.** The pipelines treat a blend description the engine's tables make
  invalid (a 0 factor or operation) as CreateBlendState failing only when blending is on. Whether the D3D11 runtime
  also rejects such a description with blending off (which would leave those materials on the default state, every
  channel written, whatever their write mask) is to be checked on Windows before the switch-over.

- **r_monitor's numbering.** In the Direct3D build `r_monitor` N (and `r_modeN`'s modes) is the adapter's Nth DXGI
  output; the Vulkan build takes the Nth monitor EnumDisplayMonitors reports for both (0, or a number past the last:
  the monitor holding the window), so the two agree with each other there. That DXGI's order is the same is assumed;
  to be checked on a machine with several monitors.

- **Zombies and campaign.** Everything here is measured on multiplayer. Zombies and the campaign have the same renderer at
  other addresses and use the same code; the campaign has played part of one mission (P0173).

## Shared renderer SIMD (Store MP, Zombies and Campaign)

P0069 and P0070 run in the enhanced Direct3D and Vulkan builds. The faithful reconstruction stays separate.
All three packaged modes use AVX2 for the 56 exterior light samples and eight-plane visibility groups.
The loader checks CPU and OS support once. The baseline emulator build uses SSE2. Both clear the eight
interior texels. AVX2 writes each volume row directly and quantizes the 12 SH coefficients in groups of eight and four.
Four-plane box tests use 128-bit vectors. Fewer than four planes stay scalar.
The overrides use -O2 with floating-point contraction disabled for the multiply/add sequences.

Run `python tests/enhanced/run.py --build t6mp_msstore -k P0069` after an enhanced build for the native lighting
benchmark and executable comparisons. Use `-k P0070` for culling and repeat on `t6zm_msstore` for its executable.
The host benchmark checks 20,000 patches and prints times per patch. It excludes staging copies and GPU uploads.
Four-plane tests can cost more when the first plane alone rejects the box. Profile representative camera paths
before deciding whether to batch across objects in the caller.

## Static model instancing (P0071)

`r_vkModelInstancing` defaults to 1. Set it to 0 to draw each model separately. This applies to the Vulkan
static surface, lit and vertex-colour lightmap paths in multiplayer and Zombies. With `com_frameTiming 1`,
`model batches` counts instanced draws per present and `batched models` counts the models in those draws.
Subtract the former from the latter to get the number of submissions saved at the same camera position.
Compare render time after warming both paths. The first use of a variant can require pipeline creation.

Each list keeps its order. Split at 64, a reflection probe change when probes are used, or a different
LOD colour buffer when vertex lighting is used. Each run occupies up to 12 KiB of the recording context's
uniform ring. It stores all twelve float4 rows of cb3 per model. The vertex variant uses InstanceIndex to
select the record after the original indexing checks. The pixel shader reads the first record, so the draw
stays separate if the pixel shader reads any row that varies across the run. Relative reads are conservative.
The ordinary vertex module remains available. A failed allocation or missing variant leaves the original draws
in place. After a batch the engine's last model stays dirty for the next ordinary draw.

The device suite checks run boundaries and placement bytes, then reads back two differently positioned and
coloured instances followed by a non-instanced draw. The zone shader suite validates each eligible extra module
with spirv-val. The original shader comparisons continue to use the ordinary module.

## Shared skinning matrix path (P0072)

The active-bone loop in multiplayer calls a 536-byte scalar routine to combine an inverse base transform and
a pose before vertex skinning. The enhanced build checks the routine against the same fingerprint in all three Store modes.
Packaged builds use AVX2 for two rows at once. The baseline emulator build uses SSE2. The translation is evaluated as two pairwise sums.
The caller owns each fourth word and writes it after the call. Weighted vertex routines already use packed
math and remain unchanged. The executable comparisons in `tests/enhanced/test_skin_matrix.py` check the
returned bytes, including these untouched words and the buffer tail.

P0073 uses SSE2 for the forward and inverse quaternion conversions feeding the matrix composition. It preserves
the animation weight stored alongside the translation. The build checks both original instruction streams and
their referenced constants. Run `python tests/enhanced/run.py --build t6mp_msstore -k check_pose_conversions`
for the executable comparison and repeat with `t6zm_msstore`.
