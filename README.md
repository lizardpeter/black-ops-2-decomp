<p align="center">
  <img src="docs/t6-header.svg" width="100%" alt="Black Ops II · T6 PC decompilation · Microsoft Store x64">
</p>

<p align="center">
  <a href="#enhanced-build"><b>Enhancements</b></a> ·
  <a href="#simd-and-vulkan"><b>SIMD &amp; Vulkan</b></a> ·
  <a href="#patch-catalog"><b>All patches</b></a> ·
  <a href="#security"><b>Security</b></a> ·
  <a href="#performance"><b>Performance</b></a> ·
  <a href="#roadmap"><b>Roadmap</b></a> ·
  <a href="#build-and-test"><b>Build</b></a> ·
  <a href="STATUS.md"><b>Progress</b></a>
</p>

We're reconstructing **Call of Duty: Black Ops II** in C++ and using that work to improve how it plays on modern PCs.
The project targets the **[Microsoft Store 1.1.8.0 release](docs/store-build.md)**. Multiplayer, Zombies and the campaign run
with the enhanced DLLs today. Campaign defaults to Vulkan. Its new DX11 and DX12 paths still need Windows gameplay validation.

| Build | What it does |
| --- | --- |
| [**Faithful**](src/) | Reproduces the original game, quirks included. We run the same inputs through the original and reconstructed functions to check that they agree. |
| [**Enhanced**](enhanced/) | Replaces selected functions with fixes and new features. See each [patch record](records/patches.tsv) and its [tests](tests/enhanced/). |

Both builds still rely on the original executable for functions we haven't reconstructed. You'll need your own game files.

> [!WARNING]
> **Play locally with people you trust and avoid untrusted Theater files.** The [security review](docs/security.md) and
> [issue log](records/bugs.tsv) still list open problems in snapshot and replay handling.

**Highlights** · [High-FPS connection warning](#why-the-connection-warning-appeared-at-high-fps) ·
[Long Zombies sessions](#long-zombies-sessions) · [SIMD benchmark](#measured-cpu-cost-of-model-lighting) ·
[Reconstruction beyond gameplay](#beyond-gameplay)

## Enhanced build

| Feature | Stock | Enhanced |
| --- | --- | --- |
| Mouse input | Windows cursor movement, affected by pointer speed and screen edges | Dedicated raw-input thread, no smoothing or acceleration, and `m_sens` in MW2019 units |
| Frame limits | Max FPS menu stops at 120. Menus and loading screens have fixed limits. | Up to 1,000 or Unlimited in the menu, with separate menu and loading limits |
| Display | Windows can pick a lower refresh rate in fullscreen | Native resolution by default, selectable exclusive fullscreen refresh and per-monitor DPI handling |
| Rendering | Direct3D 11 | Direct3D 11 with flip presentation, or an experimental [native Vulkan renderer](docs/vulkan-renderer.md#running-under-wine) |
| View and settings | Restricted FOV controls | Persistent FOV and scale settings, extra menu controls and a developer console with history and autocomplete |
| Internet command sends | 33 ms minimum interval | 8 ms minimum interval, with protection for quick key taps |
| Host snapshots | 20 per second | Configurable from 20 to 125 per second. The default is 20. |

**Local play.** Open Multiplayer's Custom Games lobby with `--custom-games` or use the Zombies menu.
Each mode keeps its own settings. Your offline name appears in the lobby, on the player card and on the scoreboard.
The [local service](docs/enhanced-build.md#local-demonware-service) saves profile files under
`save\demonware\` across restarts. See the [runtime guide](docs/enhanced-build.md#installing) for installation and removal.

**Snapshot rate and simulation rate are separate.** At `sv_snapshotRate 125`, use `sv_network_fps 200` before the
host starts. The host can send extra updates between game frames. A map
started above 20 runs its whole game at 100 Hz. The [timing notes](docs/tick-rate.md) explain what the engine ties to a 50 ms frame.

## SIMD and Vulkan

**Enhanced Multiplayer, Zombies and Campaign · [Patch records](records/patches.tsv)**

The enhanced builds use SIMD for model lighting (P0069), visibility (P0070), skeletal animation (P0072–P0073)
and collision (P0074). Vulkan also reuses draw state (P0068) and batches compatible models (P0071).

### CPU vectorization

Packaged enhanced Multiplayer, Zombies and Campaign require AVX2 and OS support for YMM registers. The loader checks once at startup. The game uses compile-time SIMD selection.

| Hot path | What runs in parallel | What the tests check |
| --- | --- | --- |
| [Model lighting](enhanced/gfx_d3d/r_model_lighting_simd.cpp) | AVX2 writes eight light samples per group directly to pitched rows and quantizes the first eight spherical harmonic coefficients together. | [Output bytes, padding and all eight interior texels](tests/enhanced/test_model_lighting_simd.py) |
| [Visibility](enhanced/gfx_d3d/r_dpvs_static_simd.cpp) | AVX2 tests eight planes at once, with four-plane SSE2 groups and scalar remainders. | [Plane counts from 0 through 16, boundary decisions and unchanged inputs](tests/enhanced/test_dpvs_simd.py) |
| [WASAPI output](enhanced/sound/sound_queue.cpp) | AVX2 resamples six channels in parallel and mixes up to eight float or 16/24/32-bit PCM outputs. | [216 combinations of rate, channel count and sample format, including dropouts and queue wraparound](tests/enhanced/sound_queue_host.cpp) |
| [Cone visibility](enhanced/universal/com_cull_simd.cpp) | Each cone test processes X, Y and Z together. | [Box, conic section and sphere decisions](tests/enhanced/test_cone_cull.py) |
| [Swept collision bounds](enhanced/physics/phys_colgeom_visitor_simd.cpp) | One packed calculation covers all three axes of the sweep. | [Exact bounds, contents mask and geometry cache expansion](tests/enhanced/test_sweep_bounds.py) |
| [Bone matrices](enhanced/gfx_d3d/r_model_skin_simd.cpp) | AVX2 combines two rows per vector and writes three coordinates per row. | [Rounding and all 16 matrix entries, including the four the caller owns](tests/enhanced/test_skin_matrix.py) |
| [Pose conversion](enhanced/gfx_d3d/r_model_skin_simd.cpp) | SSE2 converts quaternions to forward and inverse transforms for mesh skinning. | [Signed zero, translation weights and inverse translations](tests/enhanced/test_skin_matrix.py) |
| [Brush collision](enhanced/qcommon/cm_trace_simd.cpp) | SSE2 sweeps along the three box axes together. AVX2 tests eight angled faces at once, then four more when available. Crossings stay in face order. | [Executable trace checks and 250,000 host traces, including face ties](tests/enhanced/test_brush_simd.py) |

### Measured CPU cost of model lighting

Before the direct-write optimization, packing one 4 × 4 × 4 light volume took **87.72 ns with SSE2** and **46.87 ns with AVX2** on the test host.
The [benchmark's reference implementation](tests/enhanced/renderer_host/lighting.cpp) took 221.03 ns.
All 20,000 randomized correctness cases passed on each run.

![Median conversion times per light volume. Reference 221.03 ns, SSE2 87.72 ns (2.52×), AVX2 46.87 ns (4.72×).](docs/lighting-simd.svg)

The speedups compare the conversion loop with the test reference. They exclude staging copies, GPU uploads and the rest of the
frame. See [Performance](#performance) for the full-game comparison plan.

<details>
<summary><b>Reproduce the lighting benchmark and inspect all 11 runs</b></summary>

On 20 December 2026, the Linux host reported an AMD EPYC 9V74. GCC 14.2 built the tested revision's
host test. Each run checks randomly generated volumes with varying alignments and row pitches, then times
200,000 conversions of a fixed input per implementation in the order shown. One warm-up run was excluded.
The chart uses the median of each column. Speedups divide the reference median by each SIMD median.

From a checkout of [the tested revision](https://github.com/lizardpeter/black-ops-2-decomp/tree/ae439548aafeb8a199ba9b02fab21fb9b2f5be4f), run

```sh
g++ -std=c++17 -O2 -ffp-contract=off -fno-strict-aliasing -DT6_STORE \
  -I. -Iinclude -Itests/enhanced/renderer_host \
  tests/enhanced/renderer_host/lighting.cpp -o /tmp/t6-lighting
# Pin to one available logical CPU. This host used CPU 0.
taskset -c 0 /tmp/t6-lighting
for run in $(seq 1 11); do taskset -c 0 /tmp/t6-lighting; done
```

| Run | Reference (ns) | SSE2 (ns) | AVX2 (ns) |
| ---: | ---: | ---: | ---: |
| 1 | 206.92 | 83.96 | 46.36 |
| 2 | 218.52 | 88.36 | 46.00 |
| 3 | 209.45 | 82.80 | 46.78 |
| 4 | 206.86 | 90.49 | 46.91 |
| 5 | 224.55 | 126.07 | 42.40 |
| 6 | 241.54 | 87.72 | 48.81 |
| 7 | 208.38 | 84.53 | 51.24 |
| 8 | 325.62 | 84.46 | 44.71 |
| 9 | 221.03 | 95.07 | 46.87 |
| 10 | 258.53 | 86.00 | 53.37 |
| 11 | 264.09 | 125.41 | 66.22 |
| **Median** | **221.03** | **87.72** | **46.87** |

Enhanced also has [comparisons against the Store executables](docs/vulkan-renderer.md#shared-renderer-simd-store-mp-and-zombies).
Those require the matching game files. Only the host lighting test was run for the measurements above.

</details>

### Vulkan draw submission

The [native Vulkan renderer](docs/vulkan-renderer.md#how-it-is-built) on `main` compiles the game's shader bytecode
to SPIR-V and manages its own pipelines, resources and swap chains. The [shader tests](docs/vulkan-renderer.md#shaders)
compiled and validated **3,923 Multiplayer shaders**. Of 227,495 output components compared, none disagreed with
the reference interpreter. The tests also document skipped comparisons, including 24 shaders with at least one
component they couldn't decide in any run. The Zombies test set covers **3,637 shaders**.

Enhanced provides three ways to reduce or measure CPU work per draw.

- **[State reuse](enhanced/gfx_vk/vk_draw.cpp)** carries sampler indices forward and skips repeated pipeline
  lookups, sampler lookups and redundant state commands during command recording.
- **[Static model instancing](docs/vulkan-renderer.md#static-model-instancing-p0071)** groups up to 64 compatible
  models into one draw. It preserves draw order and falls back to separate draws when shader inputs differ or a
  required resource is missing. Set `r_vkModelInstancing 0` to compare with individual draws.
- **[Frame diagnostics](enhanced/qcommon/frame_timing.cpp)** add CPU time for Vulkan presentation and lighting,
  lookup counts, state changes, model batches and batched models to `com_frameTiming 1`. Subtract model batches
  from batched models to count avoided draw submissions per present.

## Fixes

### Why the connection warning appeared at high FPS

The stock game looks back 127 commands to see whether the host acknowledged your input. At one command per frame,
that gives the host about two seconds at 60 FPS and just 127 ms at 1,000 FPS. A healthy connection can trigger the
warning simply because your frame rate went up.

![Stock acknowledgement windows at 60, 240 and 1,000 FPS are about 2,117, 529 and 127 ms. Enhanced uses 2,116 ms at all three rates.](docs/connection-window.svg)

[**P0036**](enhanced/cgame_mp/cg_draw_net_mp.cpp) uses elapsed time. The chart shows the thresholds calculated
from the code at steady frame rates. The [regression test](tests/enhanced/test_connection_interrupted.py) checks
the warning against the original across frame rates.

### Long Zombies sessions

The script engine already allocated space for **262,143 child variables**, but its 16-bit free list stopped
at **65,535**. [P0048](tests/enhanced/test_script_variables.py) connects the full pool with 32-bit indices.
The original allocator can now hand out every slot, free them all and reuse them. This fixes one cause of long
Zombies games ending early. The separate **1,022-entity limit** still applies.

## Patch catalog

The tables here and in [Security](#security) cover **P0001 through P0067** on `main`. Expand a subsystem and select a patch ID to open its test.
The [patch ledger](records/patches.tsv) lists the affected builds, functions and additional tests.

<details>
<summary><b>Input, movement and command delivery</b> · 8 patches</summary>

| Test | Area | What changed |
| --- | --- | --- |
| [P0002](tests/enhanced/test_mouse.py) | **Raw mouse input** | A dedicated thread accumulates 64-bit device counts. Windows pointer speed, smoothing, acceleration and screen edges no longer change a turn. Menus keep their cursor. |
| [P0003](tests/enhanced/test_mouse.py) | **Sensitivity** | `m_sens` defaults to 1.5. One count turns the camera by `m_sens × 0.0066°` at hip fire and while aiming down sights. Use this setting in place of the old mouse slider. |
| [P0004](tests/enhanced/test_keytime.py) | **Key timing** | Timestamp presses and releases on the game's clock to the millisecond. A partial frame of movement now counts on both edges of a key press. |
| [P0057](tests/enhanced/test_stance_release.py) | **Vehicle controls** | Releasing stance clears the held down input even if you left the vehicle before releasing the key. |
| [P0170](tests/enhanced/test_snapshot_send.py) | **Updates for online players** | Let the faster host updates reach the other players of an online lobby, not only the host and LAN players. Falls back to the original rate while the host struggles. |
| [P0058](tests/enhanced/test_command_rate.py) | **Packet cadence** | Reduce the minimum command send interval for internet hosts from 33 ms to 8 ms. Local and LAN sends already run each frame. |
| [P0059](tests/enhanced/test_command_rate.py) | **Short taps** | Keep sampling every frame. Replace a same-millisecond unsent command only when doing so preserves the earlier press. |
| [P0060](tests/enhanced/test_snapshot_round.py) | **Host updates** | Schedule additional snapshots and lag compensation samples between game frames without speeding up scripts or killcams. |
| [P0163](tests/enhanced/test_game_tick.py) | **One game tick** | Above 20 updates a second, run the whole game 100 times a second, scripts and triggers included, at the same speeds and timings. Start the map with `sv_snapshotRate 100`. |
| [P0171](tests/enhanced/test_snapshot_backup.py) | **Longer client memory** | Keep 1.3 s of the host's updates at 100 a second. The original's 8 updates were lost in one 80 ms hitch, and enough of those ended a Zombies match. |
| [P0036](tests/enhanced/test_connection_interrupted.py) | **Disconnect warning** | Keep the acknowledgement window at 2,116 ms across frame rates. |

</details>

<details>
<summary><b>Frame pacing, latency and CPU scheduling</b> · 7 patches</summary>

| Test | Area | What changed |
| --- | --- | --- |
| [P0005](tests/enhanced/test_flip.py) | **Presentation** | Use DXGI flip discard, allow tearing when supported and limit the device queue to one frame. Fall back if the driver refuses flip mode. |
| [P0006](tests/enhanced/test_framepace.py) | **Frame limiter** | Use high-resolution deadlines. A 144 FPS target gets a 6.94 ms interval instead of rounding down to 6 ms. |
| [P0007](tests/enhanced/test_latency.py) | **Input sampling** | Wait for space in the Direct3D presentation queue before reading new input when the swap chain supports it. |
| [P0008](tests/enhanced/test_renderthread.py) | **Idle CPU** | Block the render thread on work events for up to 1 ms at a time instead of repeatedly polling an idle queue. |
| [P0009](tests/enhanced/test_onecpu.py) | **Render overlap** | Default to one CPU frame in flight. Set `r_renderOverlap 1` to let the main thread prepare another frame while rendering finishes. This can raise CPU-limited FPS at the cost of up to one frame of latency. Log work and waits with `com_frameTiming 1`. |
| [P0021](tests/enhanced/test_scrn.py) | **Menu and loading limits** | Separate `com_menuMaxFps` and `com_loadingMaxFps` caps default to 240. Zero leaves only the global cap in effect. |
| [P0054](tests/enhanced/test_frontend_jobs_wait.py) | **Worker jobs** | While waiting for the renderer handoff, the main thread processes queued batches from the front end's 20 job groups. |

</details>

<details>
<summary><b>Local play, profile storage and services</b> · 12 patches</summary>

| Test | Area | What changed |
| --- | --- | --- |
| [P0010](tests/enhanced/test_offline.py) | **Offline startup** | Initialize local platform services and saves, suppress external crash reporting and keep ordinary engine UDP available. |
| [P0012](tests/enhanced/test_custom_games.py) | **Custom Games** | Open the native private lobby, initialize starter stats and keep the party together through the map preload. |
| [P0013](tests/enhanced/test_local_demonware.py) | **Local lobby** | Run a local Demonware service inside the game. It handles profile files, presence, publisher data and lobby requests without a separate server process. |
| [P0014](tests/enhanced/test_local_demonware_auth.py) | **Local profile** | Provide the offline profile response in process and supply a default for the Zombies map selector. |
| [P0015](tests/enhanced/test_net_start.py) | **Network startup** | Use loopback for the local service and turn off automatic UPnP discovery. |
| [P0016](tests/enhanced/test_xcurl_provider.py) | **XCurl** | Return the offline result before the provider probes Gaming Services. |
| [P0190](tests/enhanced/test_leaderboards.py) | **Leaderboards** | Write the player's rows after online matches and bring the Leaderboards page back to the Barracks: career, game modes, hardcore, all time, this month and this week. Not for the party games or Zombies yet. |
| [P0191](tests/loader/renderer_choice_test.c) | **Renderer choice** | One DLL with the Direct3D 11 and the Vulkan renderer, picked in the graphics settings; no cost while playing. |
| [P0193](docs/d3d12-renderer.md) | **Direct3D 12** | A native Direct3D 12 renderer that draws with the game's own shaders. New: not played on a real graphics card yet. |
| [P0195](docs/low-latency.md) | **Direct3D 12 catches up** | Batches of static models, NVIDIA Reflex, AMD Anti-Lag 2 and Intel XeLL. In Vulkan too, an unloaded map's pipelines are freed. New: the vendors' modes are checked against stand-ins, not real drivers. |
| [P0194](docs/hdr.md) | **HDR** | Highlights brighter than white on an HDR display, in every renderer. Off until turned on in Settings > Advanced. New: not seen on an HDR display yet. |
| [P0196, P0197](tests/enhanced/test_custom_games.py) | **One match after another** | An offline Custom Games match returns to its own lobby and the next one starts; it used to be disconnected or crash. |
| [P0192](tests/enhanced/test_dual_play_hud.py) | **Field of view scale** | Keep the scale and the grenade icons' sizes the player set; the original put them back to its own at every start. |
| [P0019](tests/enhanced/test_dlc.py) | **Installed content** | Recognize local map packs and personalization content from the game folder. |
| [P0022](tests/enhanced/test_local_demonware_auth.py) | **Offline menus** | Resolve communications and user-created content checks for the local player so the menus no longer report unavailable content by default. |
| [P0025](tests/enhanced/test_offline_name.py) | **Player name** | Save the offline name with the `name` setting, defaulting to `Player`. |
| [P0033](tests/enhanced/test_player_card.py) | **Player card** | Show the local player's name in the menu card even when offline. |
| [P0035](tests/enhanced/test_offline_gamertag.py) | **Lobby identity** | Show the same name in the Custom Games party list. |

</details>

<details>
<summary><b>Console, settings and user interface</b> · 6 patches</summary>

| Test | Area | What changed |
| --- | --- | --- |
| [P0017](tests/verify_store_ui_build_default.py) | **Build overlay** | Hide the build number by default. `ui_drawBuildNumber 1` restores it. |
| [P0018](tests/enhanced/test_dvar.py) | **Field of view** | Allow `cg_fov` and `cg_fovScale` to persist across map changes without requiring cheats. |
| [P0020](tests/enhanced/test_dvar.py) | **Defaults** | Start with VSync off and FOV scale at 1.6. Existing saved preferences take precedence. |
| [P0023](tests/enhanced/test_enhanced_config.py) | **Saved settings** | Save extra settings separately in `t6_enhanced.cfg` and `t6_enhanced_zm.cfg`. Write changes through a temporary file. |
| [P0024](tests/enhanced/test_lui_options.py) | **Options menu** | Expose higher FPS caps, menu and loading limits, FOV scale and exclusive fullscreen refresh rates. Stop the Lua reader from feeding the same script repeatedly. |
| [P0026](tests/enhanced/test_console.py) | **Developer console** | Press `~` for commands, history, autocomplete and setting hints. Use `Shift + ~` to toggle the output window. |

</details>

<details>
<summary><b>Display detection, startup and window handling</b> · 10 patches</summary>

| Test | Area | What changed |
| --- | --- | --- |
| [P0011](tests/enhanced/test_graphics_startup.py) | **NVIDIA fallback** | If NVAPI is unavailable, try standard Direct3D 11 with single-sample render targets. |
| [P0028](tests/enhanced/test_lui_options.py) | **Vulkan display modes** | Keep native resolution and high refresh rates available even on displays with more than 512 mode combinations. |
| [P0029](tests/vulkan/test_device.py) | **Vulkan startup** | Handle DPI scaling, log GPU and driver details, and fall back to borderless mode if the driver refuses exclusive fullscreen. |
| [P0030](tests/enhanced/test_system_info.py) | **Memory detection** | Report physical memory above 4 GB correctly. This changes the system information the engine sees, without resizing its fixed pools. |
| [P0031](tests/enhanced/test_display_modes.py) | **Direct3D adapter** | Use the device selected during enumeration. Preserve large display modes and choose the monitor's native size by default. |
| [P0034](tests/enhanced/test_refresh_rate.py) | **Direct3D refresh** | Apply per-monitor DPI awareness and request the selected exclusive refresh rate. Zero chooses the highest available rate at that resolution. |
| [P0037](tests/enhanced/test_device_steps.py) | **Device setup** | Check each DXGI setup step and handle windows that have no containing output. |
| [P0038](tests/enhanced/test_wndproc_swap_chain.py) | **Focus changes** | Avoid accessing a missing swap chain when the window loses focus during startup or shutdown. |
| [P0041](tests/enhanced/test_wndproc_fixes.py) | **Windows session lock** | Resume only a game the lock event paused. Check window-position settings and cursor state before using them. |
| [P0042](tests/enhanced/test_vid_restart_display.py) | **Video restart** | Restore the settings to the actual resolution and fullscreen state if the display refuses a switch. |

</details>

<details>
<summary><b>Textures, geometry, effects and screenshots</b> · 9 patches</summary>

| Test | Area | What changed |
| --- | --- | --- |
| [P0043](tests/enhanced/test_vertex_data.py) | **Vertex uploads** | Restart a full dynamic vertex buffer before the next batch runs past its end. |
| [P0044](tests/enhanced/test_material_lookup.py) | **Material lookup** | Stop when a shader constant or texture is absent from the material table. Refresh every affected row of a multi-row pixel constant. |
| [P0045](tests/enhanced/test_image_upload.py) | **Texture uploads** | Use the full eight-byte texel size for 16-bit RGBA formats and copy each 3D mip slice at the correct depth offset. |
| [P0046](tests/enhanced/test_resample.py) | **Screenshot scaling** | Resample all supplied channels and handle the last pixel without writing past the source. |
| [P0047](tests/enhanced/test_render_targets.py) | **Render targets** | Report the failing creation step and error code before a missing color or depth target can be used. |
| [P0049](tests/enhanced/test_xmodel_batches.py) | **Model textures** | Split batches when texture overrides or depth ranges differ so weapons and world models retain their own state. |
| [P0050](tests/enhanced/test_ui_quads_replace.py) | **UI images** | Separate adjacent UI quads when their replacement images differ. |
| [P0051](tests/enhanced/test_emissive_fx_source.py) | **Emissive effects** | Give the effects pass the resolved scene and depth textures on the state it actually draws with. |
| [P0052](tests/enhanced/test_triangle_normals.py) | **Geometry normals** | Pack each vertex's own X, Y and Z components into its normal. |

</details>

<details>
<summary><b>Voice, capture and scripting</b> · 12 patches</summary>

| Test | Area | What changed |
| --- | --- | --- |
| [P0001](tests/enhanced/test_voice.py) | **Windows microphone** | Leave system recording levels and mute settings untouched when voice chat starts or shuts down. |
| [P0055](tests/enhanced/test_mic_mute.py) | **In-game mute** | `winvoice_mic_mute` stops new audio at capture before it enters the voice queue or a WebM stream. |
| [P0056](tests/enhanced/test_mic_mute.py) | **Microphone gain** | Clamp amplified samples to the signed 16-bit range to prevent loud audio from wrapping into distortion. |
| [P0102](tests/enhanced/test_voice_path.py) | **Voice codec** | Opus at 48 kHz and 64 kbit/s instead of Speex, with a decoder for each player and lost packets made up for. |
| [P0103](tests/enhanced/test_voice_path.py) | **Voice delay** | Send each frame at once and buffer less: 86 ms from microphone to speaker in the test instead of 229, before the network. |
| [P0201](tests/enhanced/test_sound_output.py) | **Sound through WASAPI** | Give the game's mixed sound to `IAudioClient3` instead of XAudio2, with 11 ms waiting instead of up to 32, and follow device changes. |
| [P0200](tests/enhanced/test_voice_wasapi.py) | **Voice through WASAPI** | Play and record with `IAudioClient3`'s shortest buffer instead of DirectSound, on threads of its own. |
| [P0104](tests/enhanced/test_flac.py) | **Streamed sound** | Decode music and other streamed sounds with FLAC 1.5.0 instead of 1.2.1, sample for sample the same. |
| [P0141](tests/enhanced/test_vpx.py) | **Movies and video stream** | Play and encode VP8 with libvpx 1.17.0 instead of 1.1.0: the same pictures, and faster encoding. |
| [P0142](tests/enhanced/test_jpeg.py) | **JPEG pictures** | Read and write JPEG with libjpeg-turbo 3.2.2: progressive pictures load, and odd widths are no longer slanted. |
| [P0143](tests/enhanced/test_deflate.py) | **Compression** | Compress with zlib 1.4 instead of 1.2.3: the same format, the same size or smaller. |
| [P0140](tests/enhanced/test_ecc.py) | **Connecting to players** | Agree on session keys with libtomcrypt 1.18.2 instead of 1.17, and check another player's key more strictly. |
| [P0053](tests/enhanced/test_camera_enable.py) | **Camera capture** | Report success to the Lua interface when the WebM camera and its image are ready. |
| [P0048](tests/enhanced/test_script_variables.py) | **Script variables** | Make all 262,143 preallocated child variable slots usable in Multiplayer and Zombies. |

</details>

## Security

Enhanced checks incoming data before using it. The faithful build preserves the original behavior for comparison.
The [security review](docs/security.md) and [bug records](records/bugs.tsv) cover remaining risks, including
network snapshots and Theater playback.

| Test | Area | What changed |
| --- | --- | --- |
| [P0027](tests/enhanced/test_q_shared.py) | **Info strings** | Check space for the terminating byte and keep key removal inside the destination buffer. |
| [P0032](tests/enhanced/test_partyhost.py) | **Party joins** | Reject invalid party sizes and stop parsing truncated requests that could hang the host. |
| [P0039](tests/enhanced/test_url_load_bounds.py) | **Remote images** | Bound picture downloads to the 1 MB buffer and update textures only after a successful map. |
| [P0040](tests/enhanced/test_jpeg_bounds.py) | **High-resolution screenshots** | Encode JPEG output in bounded stages and retry when the destination is too small. |
| [P0061](tests/enhanced/test_msg_compress.py) | **Compressed messages** | Check the compressed input length and limit the decoded output. |
| [P0062](tests/enhanced/test_partymigrate.py) | **Host migration** | Discard truncated or oversized nominee lists before updating migration state. |
| [P0063](tests/enhanced/test_cl_parse_gamestate.py) | **Destructible objects** | Validate a complete list and its piece counts before committing the client's game state. |
| [P0064](tests/enhanced/test_destructible.py) | **Reference server** | Apply the corresponding destructible list checks to the PC reference server. |
| [P0065](tests/enhanced/test_voice_incoming.py) | **Voice data** | Validate the speaker index before accessing per-player audio buffers. |
| [P0066](tests/enhanced/test_dynentity_gamestate.py) | **Dynamic entities** | Check model and brush identifiers against the loaded map before applying state changes. |
| [P0067](tests/enhanced/test_live_stats.py) | **Stat updates** | Reject fields larger than the receiving buffer in Multiplayer and Zombies. |
| [P0189](tests/enhanced/test_party_senders.py) | **Lobby messages** | Take rejoin, profile, voice and local-join messages only from the lobby's host. |

## Performance

**Matched Windows hardware comparisons are pending.** We’ll compare all three builds in the same scene with matched
settings. A shorter packet interval alone can’t tell us how long a click takes to appear on screen.

| Metric | Stock D3D11 | Enhanced D3D11 | Enhanced Vulkan |
| --- | ---: | ---: | ---: |
| Average FPS ↑ | — | — | — |
| 1% low FPS ↑ | — | — | — |
| 99th percentile frame time ↓ (ms) | — | — | — |
| Click-to-photon latency ↓ (ms) | — | — | — |
| Game CPU usage ↓ (%) at a matched FPS cap | — | — | — |

<details>
<summary><b>Earlier Intel Arc observation · unoptimized Vulkan build</b></summary>

An [early laptop run](docs/vulkan-renderer.md#optimisation) reported roughly 70 FPS with Vulkan and 180 FPS
with the original Direct3D game. Vulkan was built with `-O0` at the time. It now uses `-O2`, while the default
Direct3D reconstruction still uses `-O0`. A new comparison needs to record compiler flags and separate
optimized builds from development builds. The table above reserves space for those matched runs.

</details>

<details>
<summary><b>Existing measurements · Wine 9.0 · software rendering only</b></summary>

Both **enhanced** renderers ran at 1280 × 720 on two CPU cores with no GPU. These runs check the rendering paths
under Wine. These figures don't predict performance on a Windows GPU.

| Scene | D3D11 via wined3d / llvmpipe | Vulkan via lavapipe |
| --- | ---: | ---: |
| Main menu · mean FPS | 6.6 | 7.3 |
| Main menu · render thread per frame | 168 ms | 137 ms |
| In match · Choose Class screen · FPS | 0.8 | 1.0 |

[See the test setup, sample counts and observations](docs/vulkan-renderer.md#running-under-wine)

</details>

<details>
<summary><b>How we'll compare builds on Windows</b></summary>

- Repeat the same offline map route, player count and camera path. Record the game version, commit, CPU, GPU,
  driver, Windows build, resolution, refresh rate, FOV, quality, VSync and render overlap.
- Warm up each build, then rotate the run order. Capture at least three 60-second runs per build with the same
  frame capture tool. Publish the median, range and raw captures with each result.
- Run uncapped for throughput. Compute average FPS from frames divided by elapsed seconds, and 1% low FPS from
  1,000 divided by the mean of the slowest 1% of frame times in milliseconds.
- Repeat at a cap all builds can sustain. Compare game process CPU time as a percentage of total logical CPU
  capacity. Record the achieved FPS alongside it.
- Measure click-to-photon latency separately with a hardware sensor or high-speed camera. Use the same input,
  display region and cap. Report the median across at least 30 trials and state the measurement resolution.

For additional diagnostics, enable `com_frameTiming 1` in Enhanced. Once a second, the game logs FPS, work and
wait times to `t6_frame_timing.log` or `t6_frame_timing_zm.log`. These summaries help locate stalls. Frame-time
percentiles require individual frame captures.

</details>

## Beyond gameplay

| Project | What works today |
| --- | --- |
| [Bink video](docs/dll-reconstruction.md) | Reconstructed keyframes, dependent frames, registered output buffers and playback state. The project records a 704-frame smoke test across the Store clips. |
| [XCurl](docs/dll-reconstruction.md) | The option dispatcher passed 1,088 comparisons across 68 selectors. Separate tests cover UTF-8 conversion, string ownership and handle lifetimes. Both original DLLs are still imported at startup. |
| [Map and model readers](docs/assets.md#done-since-by-kind) | Decode world geometry, static model placements, collision brushes, material channels, streamed textures, bone hierarchies and skin weights. The project checks Python readers against their Rust counterparts for the Forge importer. |
| [External libraries](docs/external-libraries.md) | Upstream source for the open-source libraries in the exes (libvpx, libpng, zlib, libjpeg, Speex, FLAC, LibTomCrypt, Xbox Live) at the versions the game links. The enhanced build runs current zlib, libpng, FLAC, LibTomCrypt, libvpx and libjpeg-turbo instead, and Opus in place of Speex. |
| [Function verification](docs/verification.md) | Compare reconstructed behavior against original code in an emulator and through native Store replay. [Generated status](STATUS.md) tracks each build separately. |

## Roadmap

These are development goals. The [full roadmap](docs/roadmap.md) separates planned changes from ideas under consideration.

| Stage | Work | Next milestone |
| --- | --- | --- |
| **Benchmarking** | [SIMD and draw submission](#simd-and-vulkan) | Measure representative scenes in both game modes. Include early rejection cases where scalar culling can win. |
| **In progress** | [Vulkan](docs/vulkan-renderer.md#milestones) | Check image quality, fullscreen behavior and frame pacing on Windows GPUs against Direct3D 11. |
| **In progress** | [Profiles](docs/roadmap.md#player-profile-in-progress) | Connect local storage to rank, XP, prestige, calling cards, emblems and clan tags. |
| **Planned** | [Security](docs/security.md) | Add validation and regression tests for the remaining snapshot and Theater readers. |
| **Planned** | [Input and timing](docs/roadmap.md#latency-and-presentation) | Sample mouse rotation closer to submission across the world, weapon and post-processing views. Check movement, physics and effects across frame rates. |
| **Planned** | [Audio](docs/roadmap.md#audio) | Exclusive playback as an option (shared low-latency WASAPI is in: P0200, P0201). |
| **Planned** | [CPU scheduling](docs/roadmap.md#threading) | Profile main-thread stalls and worker utilization before scaling worker counts with CPU cores. |
| **Long term** | [Networking](docs/tick-rate.md) | Evaluate a lower interpolation margin and a higher simulation rate while preserving script and replay timing. |
| **Long term** | [Game modules](docs/roadmap.md#one-executable-for-mp-zm-and-campaign-open) | Reconstruct Multiplayer, Zombies and Campaign behind one executable. Explore a [subsystem-by-subsystem Rust port](docs/roadmap.md#rust-rewrite) against the verified C++ implementation. |

**Under consideration** · HDR output, direct GPU-visible uploads on Resizable BAR hardware, ultrawide HUD scaling,
custom maps and scripts, offline unlocks, a higher Zombies entity limit and frame-rate-independent Theater playback.

## Build and test

On Linux, use **Python 3.12** and **LLVM 23** with Clang, LLD and LLVM tools on `PATH`, as in
[CI](.github/workflows/check.yml). From the repository root, place the matching executables in
`originals/t6mp_msstore.exe` and `originals/t6zm_msstore.exe` for the modes you want to build.
The tools check their SHA-256 hashes against [target.toml](target.toml).

```sh
python3 -m pip install -r tests/differential/requirements.txt
python3 tools/build_runtime.py --build t6mp_msstore
python3 tools/build_runtime.py --build t6zm_msstore
# every renderer in one DLL, picked in the settings menu (Graphics > Renderer)
python3 tools/build_runtime.py --build t6mp_msstore --all-renderers
```

Add `--vulkan` to either build command for the Vulkan build. The runtime goes to `build/<build>/runtime/` or
`build/<build>/runtime-vulkan/`. Follow the [installation guide](docs/enhanced-build.md#installing) to use
the loader and the DLL for your mode.

<details>
<summary><b>Build the faithful libraries and compare functions with the originals</b></summary>

The [2013 dedicated servers](docs/builds.md) supply symbols and the 2015 Steam executable helps identify
related code. The x64 Store executables are the targets. With access to the project's reference files, run

```sh
for b in CoDMPServer_PC t6mp t6mp_msstore t6zm_msstore; do
  python3 tools/fetch_originals.py "$b" originals --only exe
  python3 tools/build_recon.py --build "$b"
  python3 tests/differential/run.py --build "$b" --check-records
done
```

The differential tests run both functions under Unicorn. Native replay also compares Store functions side by side
on the host. A behavioral match covers the tested inputs. See [verification](docs/verification.md) for the
test boundaries and [matching](docs/matching.md) for how functions are identified across builds.

</details>

[Contributor guide](AGENTS.md) · [Ghidra workflow](.github/workflows/ghidra.yml) · [Generated status](STATUS.md)
