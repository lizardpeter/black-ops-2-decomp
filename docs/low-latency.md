# Low latency modes: NVIDIA Reflex, AMD Anti-Lag 2, Intel XeLL, and one for every GPU

**P0166** in the Vulkan renderer, **P0195** in the Direct3D 12 one. When the GPU is the limit, frames built as fast as the CPU can wait in line for it, with input
that gets older as they wait. A low latency mode holds the game back at the start of a frame, before it reads the mouse and
keys, just long enough that the frame doesn't wait. `r_lowLatency` (Settings, Graphics, "Low Latency Mode"; kept in
`t6_enhanced.cfg`):

| `r_lowLatency` | Mode | Needs in Vulkan | Needs in Direct3D 12 |
|---|---|---|---|
| -1 (default) | Automatic: Reflex, Anti-Lag 2 or XeLL where the GPU has it, else built-in | | |
| 0 | Off | | |
| 1 | Built-in | any GPU | any GPU |
| 2, 3 | NVIDIA Reflex; Reflex + Boost, which also keeps the GPU's clocks up when the CPU is the limit | `VK_NV_low_latency2` | the driver's `nvapi64.dll` |
| 4 | AMD Radeon Anti-Lag 2 | `VK_AMD_anti_lag` | the driver's `amdxc64.dll` |
| 5 | Intel Xe Low Latency | can't be had | an Intel GPU, and `libxell.dll` next to the game |

The menu lists the modes the GPU has (`r_lowLatencyModes`, written by the renderer). A mode the GPU lacks counts as automatic.
`t6_vulkan.log` or `t6_d3d12.log` says which extensions were found and each mode as it is put into use. It works together with the late latch
(docs/late-latch.md): the mode makes the queue short, the latch covers what is left.

**Intel Xe Low Latency is in the Direct3D 12 renderer only.** Intel makes XeLL for Direct3D 12 alone (its SDK has one interface,
`xell_d3d12.h`), and there is no Vulkan extension for it: in Vulkan, automatic on an Intel GPU is the built-in mode, which has the
same aim. In Vulkan the modes are chosen by the extensions a driver has, never by its vendor. In Direct3D 12 XeLL is offered on Intel
GPUs only, because on others Intel allows it only together with its frame generation. `libxell.dll` is Intel's own file, fetched
from Intel's repository and checked by hash (`tools/fetch_xell.py`); its licence lets it be passed on with the licence beside it.

## In the frame

| Moment | Thread | What happens |
|---|---|---|
| `R_VkFrameStart` (`Com_Frame_Try_Block_Function`, after the frame cap and the wait for the render thread) | main | the wait; the frame gets its number |
| `Com_FrameClient` | main | input, prediction, drawing |
| `R_VkFrameHandedOver` (`R_ToggleSmpFrameCmd`) | main | the number goes to the render thread |
| `R_VkFrameDrawn` (`RB_RenderThreadDrawFrame`) | render | taken with the frame |
| `EndFrame` | render | submission and present, with the number |

- **Reflex:** `vkLatencySleepNV` and a wait on its timeline semaphore (a tenth of a second at most), markers for simulation,
  input, submission and present, the number chained to the submission and as the present id. The swapchain is made for
  it, and a new one is put in the mode again.
- **Anti-Lag 2:** `vkAntiLagUpdateAMD` before the input and before the present with the same number; off once when another mode is chosen.
- **In Direct3D 12** (`enhanced/gfx_dx12/dx_latency.cpp`) the calls are the vendors' own, at the same places. Reflex: `NvAPI_D3D_Sleep`
  and the markers `NvAPI_D3D_SetLatencyMarker`. Anti-Lag 2: the driver's `UpdateAntiLagState`, once before the input. XeLL:
  `xellSleep`, which starts a frame, and the same markers; its mode changes only with the GPU idle. They belong to the device, so a
  new swap chain changes nothing.
- **Built-in** (`enhanced/include/enhanced/frame_pacer.h`, `enhanced/gfx_vk/r_latency.cpp`): each submission signals a timeline semaphore; a thread waits for them and
  notes when each frame finished. From that the pacer knows how long a frame takes on the GPU, how long on the CPU, and when
  the GPU will be done with what it has, and starts the next frame so that it arrives as the GPU runs dry, less a margin that
  grows with how much the times vary.

## What a frame waits for on the CPU (B0251)

The render thread keeps the renderer's lock through its present call, and the main thread needs that lock to hand a frame
over: a present that blocks (v-sync's full queue, a software rasterizer) held the *next* frame's hand-off, after that frame had read
its input. The pacer counts those waits apart from the work, or a frame that queued would look like one that is slow to
make and be started early to queue again, and moves them ahead of the input: it starts a frame so that the hand-off comes as the
present returns. In the menu under Wine on lavapipe, where a present takes the whole 150 ms frame, the main thread waited
160 ms with its input already read; with the built-in mode that wait comes first, at the same frame rate.
`com_frameTiming 1` shows both: "wait renderer" is after the input, "wait display" before it.

## How it is checked

- `tests/vulkan/camera_latch_runner.cpp`: the pacer against a simulation of the frame above, for loads from CPU-bound to GPU-bound, steady
  and uneven, with a present that returns, waits for the frame or waits for the display: never more latency, never more
  than 4 % of the frame rate, and at least 15 % less latency when the GPU is the limit (22.8 ms to 10.2 ms with 2 ms on the CPU
  and 8 ms on the GPU).
- `tests/vulkan/test_device.py`: a driver that has the vendors' extensions, played by the test: what is enabled, every call in
  order with its frame number, a new swapchain, a frame drawn twice, a driver that never answers.
- `tests/d3d12/test_latency.py`: the Direct3D 12 calls, their order and their structures, against stand-ins for the three libraries,
  on Windows. A match in the real game with the Reflex stand-in: each frame sleep, simulation, input, submission, present.
- Not checked: the vendors' real drivers. The machine this was built on has no GPU.
