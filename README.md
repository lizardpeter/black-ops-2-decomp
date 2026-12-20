<p align="center">
  <img src="docs/t6-header.svg" width="100%" alt="Black Ops II · T6 PC decompilation · Microsoft Store x64">
</p>

<p align="center">
  <a href="#enhanced-build"><b>Enhancements</b></a> ·
  <a href="#fixes"><b>Fixes</b></a> ·
  <a href="#security"><b>Security</b></a> ·
  <a href="#performance"><b>Performance</b></a> ·
  <a href="#roadmap"><b>Roadmap</b></a> ·
  <a href="#build-and-test"><b>Build</b></a> ·
  <a href="STATUS.md"><b>Progress</b></a>
</p>

We're reconstructing **Call of Duty: Black Ops II** in C++ and using that work to improve how it plays on modern PCs.
The project targets the **[Microsoft Store 1.1.8.0 release](docs/store-build.md)**. Multiplayer and Zombies can run
with the enhanced DLLs today. Campaign is a reconstruction target and has no enhanced runtime yet.

| Build | What it does |
| --- | --- |
| [**Faithful**](src/) | Reproduces the original game, quirks included. We run the same inputs through the original and reconstructed functions to check that they agree. |
| [**Enhanced**](enhanced/) | Replaces selected functions with fixes and new features. Each change has a [patch record](records/patches.tsv) and [tests](tests/enhanced/). |

Both builds still rely on the original executable for functions we haven't reconstructed. You'll need your own game files.

> [!WARNING]
> **Play locally with people you trust and avoid untrusted Theater files.** The [security review](docs/security.md) and
> [issue log](records/bugs.tsv) still list open problems in snapshot and replay handling.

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
See the [runtime guide](docs/enhanced-build.md#installing) for installation and removal.

**Snapshot rate and simulation rate are separate.** At `sv_snapshotRate 125`, use `sv_network_fps 200` before the
host starts. The host can send extra updates between game frames. Simulation, scripts and killcam recording still
advance at 20 Hz. The [timing notes](docs/tick-rate.md) explain what the engine ties to a 50 ms frame.

## Fixes

### Why the connection warning appeared at high FPS

The stock game looks back 127 commands to see whether the host acknowledged your input. At one command per frame,
that gives the host about two seconds at 60 FPS and just 127 ms at 1,000 FPS. A healthy connection can trigger the
warning simply because your frame rate went up.

![Stock acknowledgement windows at 60, 240 and 1,000 FPS are about 2,117, 529 and 127 ms. Enhanced uses 2,116 ms at all three rates.](docs/connection-window.svg)

[**P0036**](enhanced/cgame_mp/cg_draw_net_mp.cpp) uses elapsed time. The chart shows the thresholds calculated
from the code at steady frame rates. The [regression test](tests/enhanced/test_connection_interrupted.py) checks
the warning against the original across frame rates.

### Other fixes

| Area | What changed | Patch IDs |
| --- | --- | --- |
| CPU scheduling | The render thread stops polling when idle. The main thread helps finish queued rendering work while it waits. | P0008, P0054 |
| Frame pacing | A high-resolution timer avoids rounding a 144 FPS cap down to a 6 ms frame interval. Direct3D waits for display capacity before sampling input. | P0006–P0007 |
| Fullscreen | Losing focus during startup no longer assumes a swap chain exists. If a mode change fails, settings reflect the actual display mode. | P0038, P0042 |
| Graphics | Draw batches respect different model textures and UI images. Emissive effects read the correct scene buffers, and packed normals retain all three components. | P0049–P0052 |
| Voice | Voice chat leaves Windows recording levels alone. Mute works inside the game and loud samples clip instead of wrapping. | P0001, P0055–P0056 |
| Controls | Releasing the stance key after driving clears the held input. Rapid taps survive command merging at high FPS. | P0057, P0059 |

[Browse all patches and their tests](records/patches.tsv) · [Browse original bugs and remaining work](records/bugs.tsv)

## Security

The following checks run in **Enhanced**. The faithful reconstruction preserves the original behavior for comparison.

| Area | Protection | Patch IDs |
| --- | --- | --- |
| Lobby and migration | Reject oversized info strings, invalid party sizes and incomplete join or migration messages. | P0027, P0032, P0062 |
| Network messages and stats | Limit compressed message reads and writes. Reject stat fields that exceed the destination buffer. | P0061, P0067 |
| Game state and voice | Validate destructible object lists, dynamic entity IDs and voice participant indices. P0064 covers the reference server. | P0063–P0066 |
| Images and screenshots | Bound downloaded image data and JPEG output during high-resolution captures. | P0039–P0040 |

[Security review](docs/security.md) · [Enhanced tests](tests/enhanced/) · [Open findings](records/bugs.tsv)

## Performance

**Windows hardware comparisons are pending.** We’ll compare all three builds in the same scene with matched
settings. A shorter packet interval alone can’t tell us how long a click takes to appear on screen.

| Metric | Stock D3D11 | Enhanced D3D11 | Enhanced Vulkan |
| --- | ---: | ---: | ---: |
| Average FPS ↑ | — | — | — |
| 1% low FPS ↑ | — | — | — |
| 99th percentile frame time ↓ (ms) | — | — | — |
| Click-to-photon latency ↓ (ms) | — | — | — |
| Game CPU usage ↓ (%) at a matched FPS cap | — | — | — |

<details>
<summary><b>Existing measurements · Wine 9.0 · software rendering only</b></summary>

Both **enhanced** renderers ran at 1280 × 720 on two CPU cores with no GPU. These runs check the rendering paths
under Wine. Real GPU performance remains unmeasured.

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

## Roadmap

| Stage | Work |
| --- | --- |
| **In progress** | Continue the [Vulkan port](docs/vulkan-renderer.md#milestones) and verify rendering on Windows GPUs. Reconstruct [profile storage](docs/roadmap.md#player-profile-in-progress) for progression, emblems and calling cards. |
| **Experimental** | The [SIMD branch](https://github.com/lizardpeter/black-ops-2-decomp/tree/codex/bo2-render-simd) explores vectorized lighting, animation and collision work. Full-game benchmarks are pending. |
| **Planned** | Harden remaining snapshot and Theater readers. Test movement and physics across frame rates. Sample mouse rotation later in the render pipeline and add a low-latency WASAPI audio path. |
| **Long term** | Explore a higher simulation tick rate and a single executable for Multiplayer, Zombies and Campaign once the game modules can build from source. |

[Full roadmap](docs/roadmap.md) · [Frame breakdown](docs/frame.md) · [Reconstruction progress by build](STATUS.md)

## Build and test

On Linux, use **Python 3.12** and **LLVM 23** with Clang, LLD and LLVM tools on `PATH`, as in
[CI](.github/workflows/check.yml). From the repository root, place the matching executables in
`originals/t6mp_msstore.exe` and `originals/t6zm_msstore.exe` for the modes you want to build.
The tools check their SHA-256 hashes against [target.toml](target.toml).

```sh
python3 -m pip install -r tests/differential/requirements.txt
python3 tools/build_runtime.py --build t6mp_msstore
python3 tools/build_runtime.py --build t6zm_msstore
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
