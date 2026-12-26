# The Direct3D 12 renderer

The third renderer of the enhanced build, beside Direct3D 11 and Vulkan: picked in Settings > Graphics > Renderer
(docs/enhanced-build.md, "Renderers"). `tools/build_recon.py --enhanced --d3d12` builds it alone;
`tools/build_runtime.py --all-renderers` puts it in the one DLL with the others.

## What is shared

- The game's side of the renderer is the Vulkan renderer's: the `r_*` and `rb_*` files of `enhanced/gfx_vk/`, compiled
  again (`T6_EXPLICIT` is set for both, `T6_VULKAN` and `T6_D3D12` for one). So are the stores of textures, targets,
  buffers, shaders, queries and state objects, the memory allocator, and what a context has bound (`vk_bindings.cpp`).
- `enhanced/gfx_dx12/` has the rest, under the same names as the `vk_*` files' (each `vk_*.h` of an API's own part
  includes its `dx_*.h` in this build): device and swap chain, resources and uploads, command contexts, pipelines, passes and
  draws, the late latch.

Everything is chosen when compiling. No code asks which renderer it is.

## How it differs from the Vulkan renderer

- **Shaders** are the game's own bytecode, unchanged. `tests/d3d12/shader_probe.cpp` has Microsoft's runtime make a
  pipeline of every one in the test zones.
- **Bindings:** b0-b3 are root constant buffers. Each texture and sampler register is a table of one descriptor that
  points at the texture's own, so a draw sets only what changed and copies no descriptors.
- **Workers' lists** run between the render thread's: executing one closes the render thread's list and opens another, and
  the frame is submitted as all of them in order.
- **The late latch** turns the camera's matrices in the constant buffers, not in the shaders: a draw whose camera may
  still turn gives its vertex shader a copy, and the copies are written as the frame is submitted (`dx_latch.h`). There is
  no GPU mode.
- **Presentation** is DXGI's: flip model, tearing when v-sync is off, at most one frame waiting, real exclusive fullscreen.
- **GenerateMips** (the automatic exposure's) is a shader here (`tools/shaders/mips.hlsl`), as Direct3D 12 has none.

## Checked

- In the game under Wine with vkd3d-proton on Mesa's software Vulkan: the menus, exclusive fullscreen, and a multiplayer
  match, beside the Vulkan renderer's picture of the same.
- Microsoft's runtime (WARP): every shader of the multiplayer and Tranzit zones.

## Batches of static models, and pipelines that go (P0195)

Vulkan draws a run of the same model as one instanced draw, with a variant of the vertex shader that it makes itself. The shaders
here are the game's own and read one model's constants (cb3), so a batch is one binding of everything, then for each model
its constants' address and its draw: two calls, with nothing looked up or compared between them. In a match on Aftermath about 270
batches a frame cover 1,240 models.

A pipeline is known by its shaders' and layout's ids, which are never given out twice, and not by handles or addresses, which
are. When a map unloads, the pipelines of its shaders are destroyed in one sweep of the table, once the GPU has finished every
frame that could have used them (`CollectReleasedPipelines`, B0410; Vulkan too). Leaving Aftermath destroys 175 of 311.

## Still to do

- A real graphics card, and Microsoft's debug layer over whole frames.
- Reflex, Anti-Lag 2 and XeLL on the vendors' real drivers (docs/low-latency.md; checked against stand-ins).
