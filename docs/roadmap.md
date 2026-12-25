# Enhanced build roadmap

The enhanced build is the faithful reconstruction plus deliberate, documented changes (`enhanced/`,
`records/patches.tsv`). The goals match ghosts-decomp's and black-ops-3-decomp's. Each item says what has to be
decompiled first. Items marked **open** still need a decision. Fixes to original behaviour come from
`records/bugs.tsv`.

## Input

- **True raw input: done (P0002).** The mouse's raw input is read on a thread of its own: `WM_INPUT`, device
  counts, 64-bit counters. The game turns by the counts; menus keep the cursor. Absolute devices (tablets, remote
  desktop) are ignored.
- **No acceleration, no smoothing: done (P0002).** `cl_mouseAccel` and `m_filter` are removed from the enhanced
  `CL_MouseMove`, not defaulted off. Raw input bypasses Windows' pointer acceleration.
- **High polling rates and DPI: done for the mouse (P0002).** Each report is handled on the input thread, counts
  are never rounded, and a 0 ms frame no longer drops the frame's movement (B0017). The yaw is kept within ±180° so
  its precision doesn't wear down (B0018). Key timing: done (P0004). Key events are timed by the raw input thread on the
  game's clock (B0019, B0020), and Windows 11 no longer drops the 1 ms timer for a covered window. Mouse buttons
  keep their messages' times, moved onto the game's clock (to about 16 ms).
- **MW2019 sensitivity scale: done (P0003).** `m_sens`: degrees per count = MW2019's yaw (0.0066°) × `m_sens`,
  default 1.5, independent of FOV and ADS; angles kept in double precision. Same setup as Ghosts. Still possible: an
  option to scale ADS by the zoom (MW2019's "monitor distance" coefficient), if wanted.

The enhanced build reaches the game through `runtime/loader` (docs/enhanced-build.md).

## View

- **FOV unlocked** (`cg_fov` beyond the original's range) and **FOV scale unlocked** (`cg_fovScale`). Check
  Hor+ on wide and ultrawide aspect ratios, and how weapons, viewmodel and UI follow.

First: `cgame_mp/cg_view*.cpp` (`CG_CalcFov` and callers).

## Frame rate independence

Everything that runs per frame and uses frame time is a candidate: player movement (`Pmove` / `PmoveSingle`; in older games of this engine
family, frame-time rounding changed jump height and strafe speed at high FPS, to check in BO2), physics, animation and
effects timing, menus and HUD lerps, and command generation.
- **Simulation:** fixed steps, or exact accumulation of frame time.
- **Presentation:** interpolated from the simulation.
- **Behaviour players rely on:** records it in `records/bugs.tsv` with `keep`, so it stays.

**Uncapped frame rate.** What limits the Store build's frame rate today (docs/frame.md, "Frame-rate limits"):
1. `com_maxfps`: 0 to 1000 (0 = no cap); the cap waits in `Sleep(1)` steps, so caps between a few hundred and 1000
   are inexact.
2. A hard 1000 FPS ceiling even at 0: every frame lasts at least one whole millisecond (`msec` >= 1), because all
   frame time is whole milliseconds.
3. The server's cap: `sv_clientFpsLimit`, sent in the server's info, lowers `com_maxfps` for its clients.
4. Presentation: `Present(sync, 0)` with sync interval 1 when `r_vsync` (or, it seems, the loading screen) asks for
   it, and no tearing flag, so in a window or borderless fullscreen Windows shows at most one frame a refresh.

The plan, on the decoupled tick loop (commands at 5 ms whatever the frame rate):
- Render frames timed in microseconds (QueryPerformanceCounter), not whole milliseconds: no 1000 FPS ceiling.
  Simulation keeps whole-ms ticks, so nothing the server sees changes.
- The cap waits on a high-resolution waitable timer (`CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`), exact to well under a
  millisecond, instead of `Sleep(1)`; `com_maxfps` up to any value.
- Flip-model swap chain with `DXGI_PRESENT_ALLOW_TEARING` when v-sync is off, so borderless windows can go past the
  refresh rate with fullscreen-like latency; frame latency 1 (as Ghosts P0003/P0004).
- `sv_clientFpsLimit` stays honoured: it is the server's rule. With fixed 5 ms commands its reason (frame-rate
  physics) no longer applies, so it can be applied to rendering only, or left for server owners to drop.

## 100 ticks a second as the default (P0163; still to do)

The whole game runs on one 100 Hz tick when the host sets `sv_snapshotRate 100` ([tick-rate.md](tick-rate.md)). It is off
by default, 20, until these are done:

- [ ] **Play the newest main at 100.** The last build played at 100 is `df1947fd`. Online parties, accounts and
  eight-player Zombies were merged after it; Multiplayer and Zombies, on both renderers, have to be played with them.
- [ ] **Eight players in Zombies at 100:** the host's cost was measured with one player (1.4 ms of each 10 ms tick at
  round 20, on a slow test machine).
- [ ] **A person playing on a real graphics card.** So far scripts and bots played, at a few frames a second.
- [ ] **An online match between two PCs,** both with P0171 (the client keeps 128 snapshots).
- [ ] **A fresh package** from that main.
- [ ] Then make 100 the default.

## The "connection interrupted" warning (B0001)

Found and recorded: the warning counts commands, not time. `CG_DrawDisconnect` shows it when the usercmd from 127
commands ago is newer than the last acknowledged one. With one command per frame the window is 127 frames: about
1 s at 125 FPS, 127 ms at 1000 FPS. That's why it plagues high frame rates.

Fix in two parts:
- **Measure the right thing:** done (P0036): nothing acknowledged from the last 2116 ms, the original's 127 commands
  at the 60 FPS `com_maxfps` defaults to in CoDMPServer_PC (the Store exes default to 0, uncapped). Whether
  `commandTime` really stops in a kill cam isn't checked; if it does, the warning there now takes 2.1 s at any frame
  rate.
- **Decouple command generation from frame rate:** a fixed command rate with input sampled at the latest moment
  (late latch). Then the 128-command buffer covers a fixed span of time, and the server doesn't receive one command
  per rendered frame.
- **Movement: done (P0095)**, commands in fixed 5 ms steps with a partial step for the picture. The view kick and the
  viewmodel's movement no longer depend on the frame rate either (P0097), nor do the weapons' delays (P0096).
- **Tick length: 5 ms (200 Hz), decided.** As in Ghosts (its docs/fps.md, 6.1): with gravity 800, 5 ms is a step at
  which gravity changes speed by a whole number per step, so jumps come out at the designed height; 128 commands cover
  640 ms. One constant (`CMD_MSEC`), used by everything stepped per tick (commands, prediction, view kick, the
  viewmodel's movement), so it can be changed in one place. To confirm with BO2's own Pmove (slide, dolphin dive,
  mantle) once it runs in the emulator.

Checked in the server's `CL_WritePacket` (004FCB30): it resends only the commands since the packet `cl_packetdup`
back, so a wrapped ring costs no resends. Its 32-command cap per packet does lose input above about 960 FPS with the
default 30 packets a second (B0137); the fixed command rate above removes that too.

First: `cgame_mp/cg_draw_net_mp.cpp`, `client/cl_input.cpp`, `client_mp/cl_input_mp.cpp`.

## Audio

- **WASAPI, low latency.** The game mixes through XAudio2 (`XAudio2_9.dll`), which runs on WASAPI in shared mode
  with the system's default buffer (typically 10 ms). Output through our own WASAPI path instead:
  `IAudioClient3` low-latency shared mode (the smallest period the driver allows, often about 3 ms), with exclusive
  mode as an option. Voice chat capture and playback (DirectSound and WINMM in the original) move to WASAPI too.
- **Leave the system microphone alone (B0002): done, P0001.** The original sets every Windows recording device's level
  to 100% and its mute state when voice starts, and only restores them on a clean exit. The enhanced build never
  touches device settings; `winvoice_mic_mute` mutes the game's own capture. Still to do: map
  `winvoice_mic_reclevel` onto the capture gain once `groupvoice/record.cpp` is reconstructed.

First: the sound back end (`snd_*`, XAudio2 driver layer).

## Threading

BO2 already has threads: render back end, render and FX workers, database (fast file) loading, streaming, and a
server thread. The game simulation, client, UI and most of the front end run on the main thread, and workers sync
with waits each frame (`R_WaitWorkerCmds`, `FX_WaitFor*`).
- Profile first (where the main thread spends a frame, where workers wait).
- Then a job system sized to the CPU's cores, replacing fixed worker counts, and moving independent work off the main
  thread (scene culling, animation, physics, sound updates, asset streaming).
- Data races in the original become ledger rows as they're found.

## Memory: 64-bit and limits

The Store build is 64-bit and already large-address aware, so there's no 4 GB process limit like the 32-bit Steam
build (which only gets 4 GB at all because it's large-address aware on 64-bit Windows). What still limits it are the
engine's own fixed pools: the fast file memory, the image and streaming pools, and 32-bit sizes and offsets inside
its data structures. Those get measured and raised as `limit` rows in the ledger, which also covers higher texture
streaming budgets.

## Latency and presentation

- **Hardware independent flip:** done in P0005 (`FLIP_DISCARD`, tearing allowed, at most one frame queued) and P0007
  (the frame-latency waitable object, waited on before the frame's input is read). P0008 stops the render
  thread's busy wait (B0024). Still to do: the main thread's job-queue spin before the hand-off (B0028, docs/frame.md step 8).
- **Late latch of the view's rotation:** done in P0165 for the Vulkan build, by the CPU at the submission or by the GPU as it
  reaches the scene (docs/late-latch.md). The Direct3D build doesn't have it. Still to do: names over heads and
  objective markers, which the main thread places as 2D pictures and so come a frame later. Position only if it
  turns out very easy: a key pressed ~2 ms before submit has moved the camera ~0.003 units by then (acceleration
  ~1700 units/s²), while latching it means re-running movement prediction and its traces on the render thread every
  frame, a copy of the prediction state, and a visibility re-check when the camera crosses into another area.
- **NVIDIA Reflex, AMD Anti-Lag 2, and a built-in mode for any GPU:** done in P0166 for the Vulkan build
  (docs/low-latency.md). To try on real NVIDIA and AMD drivers. Intel's XeLL has no Vulkan interface.
- **Frames in flight (open):** BO2 pipelines frames across threads. The main thread builds frame N+1 while the render
  thread submits frame N (`R_ToggleSmpFrame`, `Sys_WakeRenderer` / `Sys_WaitRenderer`), and the GPU may queue
  more. Options:
  1. Keep the two-thread pipeline and cap the GPU queue at 1 (waitable swap chain, maximum frame latency 1).
     Late latch removes most of the pipeline's input delay, because the newest angles reach the frame at submit.
  2. Reflex: it sleeps the CPU so the queue stays empty without losing GPU throughput (P0166).
  3. Run the back end on the main thread: lowest latency, highest frame time.

  Decided direction: one frame on the CPU at a time, as in Forge (Rust-test). Done in P0009: the main thread
  waits for the render thread before reading input (the hand-off wait moved to the frame's start; on by default,
  the original overlap as an option), with stage timing (main frame, render submit, hand-off waits) printed by a
  dvar to measure it. The threads stay (the window, the loading screen and the device context belong to the render
  thread); taking turns costs a wake-up per hand-off, not a frame. The late latch and Reflex (above) followed.
  Earlier recommendation, superseded: 1 + 2 by default, with 3 as an option to measure. Pace the pipeline like Forge (Rust-test
  `docs/PERFORMANCE_TELEMETRY.md`, "Frame overlap"): start the main thread's frame just in time to be ready when
  the render thread and GPU free up (their expected finish less the main thread's recent frame time), instead of
  letting it run ahead, so a finished frame never waits at the handoff and its input is no older. Still to discuss
  when we get there.
- **Fixed-rate simulation must not stall frames.** When simulation moves to a fixed tick (frame rate independence,
  above), the tick runs on its own schedule with rendering interpolating between ticks, not inside one render frame
  every tick: CS2's 64 Hz client tick on the main thread makes a periodic frame-time spike (Blur Busters analysis,
  Sept 2026).
- **Refresh rates above 240 Hz** and uncapped frame rates without frame-rate coupling (see above).

## Rendering

- **Native Vulkan: in progress** ([the Vulkan renderer](vulkan-renderer.md)). A port of the engine's renderer back
  end at the engine's own functions, with no Direct3D device and no translation layer (no DXVK). Done: the census of
  every Direct3D call in the exe (627 sites in 147 engine functions, 146 of them reconstructed; the last is NVIDIA's TXAA library), and the
  shader path: the zones' shader model 4 bytecode compiled to SPIR-V by our own compiler when a zone loads, verified
  on every shader of the test zones against a reference interpreter. Exclusive fullscreen stays real exclusive fullscreen (`VK_EXT_full_screen_exclusive`). Next: the 31 functions still to reconstruct,
  the device layer, then the first frame. Decompiled shaders replace the compiled ones one at a time.
- **Resizable BAR:** a hardware and driver feature, not something the game turns on. Under D3D11 the driver decides
  (NVIDIA only enables it for games in its profile list). Under our Vulkan renderer we can use it directly: upload
  dynamic buffers and streamed textures straight into memory that is both device-local and CPU-visible, instead of
  copying through staging buffers.
- **HDR:** scRGB or HDR10 swap chain, tone mapping in post, and UI composited at a set paper white.
- **Optimisations** from profiling and the bug ledger's `performance` rows.

## Platform, services and external DLLs

- **Official servers cut,** as for Ghosts and BO3: no Demonware, Xbox Live or Store traffic. The engine's own UDP
  networking stays, for peer/LAN play and our own server later.
- **Our own online server, in Rust** (`server/`, [online-server.md](online-server.md)): it has matchmaking, so players
  meet in Public Match (P0167), introduces players behind routers to each other (P0168), and has accounts with stats,
  public profiles, presence, the friends list and player counts (P0180 to P0183), and carries invitations and requests to
  join between players (P0184). Next: friend requests, blocking. It is to replay `tests/demonware/parity_vectors.json`, the protocol's contract
  recorded from the in-game C++ service (`enhanced/demonware/local_service.cpp`), so the two stay in step.
- **External DLLs:** replace or reimplement them natively where they tie the game to vendors.
  - `XCurl.dll`: **true source-level reconstruction** of the used entry points and their transitive internal graph, from the pinned Store DLL; explicitly remove any unnecessary vendor-service callers.
  - `xgameruntime.dll` (GDK): offline implementation, as BO3.
  - `binkw64.dll`: **true source-level reconstruction**, including proprietary Bink video/audio decoding and threaded playback, from the pinned Store DLL — no FFmpeg/third-party decoder wrapper. See [DLL reconstruction](dll-reconstruction.md).
  - XAudio2, XInput and D3D11 are Windows components.
- **Our own message of the day (planned):** the menu's MOTD comes from Treyarch's online file
  `motd-mp-<language>.json` (`motd-zm-...` for Zombies), unpacked with the other online files and parsed by MOTD_Parse
  (`src/ui/ui_motd.cpp`, verified against the Store build): a header (format version 3, the message's own version,
  show-once, expiry, image category), a `data` list of messages each shown only when its `vis` Lua function says so,
  and Elite images. The profile remembers the last version seen (`motdVersionViewed`, `motdViewTime`), so a message
  pops up once per new version. With the official servers cut, the enhanced build feeds MOTD_Parse a file of ours
  (from the game folder first, our server later), in the same format so the versioning keeps working. Still to
  reconstruct for that: the Lua side (`GetMOTD`, `ShouldShowMOTD`, `GetMOTDImageFileID`), the image descriptors
  (`motdGetImageDescriptors`, a publisher-file listing), and the online-file unpacker that calls MOTD_Parse.
- **Discord integration:** rich presence over Discord's local IPC pipe (`\\.\pipe\discord-ipc-0`, JSON frames),
  implemented natively, with no Discord SDK DLL.
- **COD Elite-style class editing (open):** loadouts are player stats (DDL-defined). With our own server storing
  stats, a web or companion API can read and edit classes outside the game, as Elite did. That needs the server and
  the stats/DDL code first.

## Security

Fix the known remote code execution and crash bugs the community clients patch, confirmed against our
reconstruction and written up in `docs/security.md`. Harden every network and file parser (security-critical
functions make good early decomp targets).

## Enhanced build for the campaign (runs; what is left)

`t6sp_msstore` builds and runs with `--vulkan` (P0173, [enhanced-build.md](enhanced-build.md#the-campaign)).

- **Not in it yet:** the developer console, the weapon view and movement changes, and the Direct3D enhanced build. `enhanced/t6sp_msstore.tsv` lists every
  file left out and why.
- **To play through:** only Pyrrhic Victory's first part has been played. The other missions use features multiplayer doesn't
  (the campaign's own post effects, Strike Force's overhead view, picture-in-picture, drones), and movies between them.

## One DLL with every renderer, Direct3D 12 and HDR (P0174 onwards; started)

Decided: one enhanced DLL holds the Direct3D 11, Vulkan and Direct3D 12 renderers, the graphics menu picks one, and the
choice takes effect when the game starts again. The loader reads the saved choice before the game runs and writes only
that renderer's redirects, so nothing asks which renderer it is while drawing.

- [x] **One DLL** (P0191: Direct3D 11 and Vulkan so far; multiplayer and Zombies). Each renderer's build of `enhanced/` is linked into one DLL with its symbols kept apart; one
  redirect table per renderer. A renderer that fails to start falls back to one that works.
- [x] **The menu setting** (Graphics > Renderer). Still to add: a button that restarts the game.
- [ ] **Direct3D 12.** The engine side of `enhanced/gfx_vk/` is shared; the counterpart of the `vk_*` files is new:
  device, swap chain, descriptors, root signature, pipelines, barriers, uploads, queries.
  - Shaders go in as the game ships them (shader model 4 DXBC), with b0-b3 as root constant buffer views and tables for
    t0-t15 and s0-s15. Checked on Microsoft's runtime by `tests/d3d12/shader_probe.cpp`
    (`.github/workflows/d3d12-renderer.yml`) and on vkd3d-proton.
  - Still to settle: the GPU late latch, which the Vulkan renderer adds while translating shaders. Direct3D 12 needs
    either a DXBC patch or constants the GPU writes before the frame reads them.
  - Intel XeLL, Reflex and Anti-Lag 2 have Direct3D 12 versions. No higher frame rate than Vulkan is expected.
- [ ] **HDR** in every renderer (see "HDR" above): the bright detail kept, a final brightness step for the display's
  peak, and the HUD and menus at a set brightness. How it looks has to be judged on a real HDR display.

## One executable for MP, ZM and campaign (open)

Feasible after a full source-level decomp; not by merging the shipped binaries.
- **What's shared:** the three exes share the engine (renderer, sound, file system, network, script VM).
- **What differs:** they compile the game code differently. Zombies is the multiplayer code base with zombies
  defines; the campaign is a different game module (`game/`, actors, save games). Shared structures (entities,
  player state) have mode-specific layouts.
- **How:** build each mode's game code as its own module behind one interface, chosen at startup or from the main
  menu, as BO3 ships MP/ZM/CP in one exe. It costs the most while decompiling (three game modules to reconstruct
  and verify). It's natural in the Rust rewrite, where the module boundary can be designed in.
- **Order:** finish MP, then ZM (closest to MP), then campaign.

## Player profile (in progress)

Level, prestige, calling card, emblem, clan tag and name, reconstructed bottom up, since each layer reads the one
below (server reference sizes):

1. **DDL** (`ddl/`, about 100 functions): the schema-described binary format every profile field lives in; all reads
   and writes go through DDL_Lookup_MoveTo and the ddl_api getters and setters.
2. **Stats storage** (`live/live_storage.cpp`, 171 functions): the per-controller stats buffers, their download,
   checksums and versions; then the profile fields in **`live/live_stats.cpp`** (227): rank XP, prestige, the
   MOTD's viewed version and time, clan tag and the rest.
3. **Rank** (`client_mp/cl_rank.cpp`, 15): mp/rankTable.csv, XP to level, prestige limits, rank icons.
4. **Emblem and calling card** (`bgame/bg_emblems.cpp`, 44; `ui/ui_emblem.cpp`, 82): the emblem's layers and its
   backing (BO2's calling card), as stored and as drawn.
5. **Name**: the gamertag from the Store's Xbox user (GDK), as the menus and the scoreboard get it.

With the official servers cut, the enhanced build keeps the profile locally (or on our server later) in the same DDL
format, so everything above works unchanged.

## Developer console (P0026)

Done in the enhanced Store build (P0026, records/patches.tsv; tests/enhanced/test_console.py): `~` toggles the
console, Shift+`~` its output window; keys reach Console_Key; the output window and input line draw again; the con_*
dvars are registered with the server's defaults; Com_Printf prints to the console. CI built and packaged it
(run 48916158651, the enhanced-runtime artifact). Paused here, to come back to.

What was done:
- Faithful, matched on the server: the whole of client/cl_console.cpp; Com_EventLoop; CL_DrawScreen (and its Store
  form); CG_DrawChangelistMismatch; Party_ShouldDisplayChangelistWarning; Field_Draw, Field_DrawTextOverride,
  Field_Clear; CL_DrawTextWithCursor; SCR_DrawSmallStringExt; R_TextHeight, R_NormalizedTextScale;
  Dvar_DomainToString_Internal, Dvar_VectorDomainToString, Dvar_GetVariantString; Cmd_GetAutoCompleteFileList,
  FS_ListFiles, Sys_FreeFileList, Hunk_UserDestroy; CL_AllLocalClientsDisconnected;
  Com_LocalClients_GetPrimaryDefault.
- Identified in the Store (records/names.tsv): CL_KeyEvent, the text (R_AddCmdDrawTextWithCursorInternal), console
  text and rotating stretch-pic commands, CL_LookupColor, Dvar_Sort, Dvar_CompareNames, FS_ListFilteredFiles,
  fs_searchpaths, g_HunkUserAllocationSchemeMap, CL_ConsolePrint_AddLine (store_), Con_OneTimeInit, UI_KeyEvent,
  sv_disableClientConsole and the rest the hooks call. The Store's console critical section is
  s_criticalSection[0x11].
- Enhanced (P0026): Com_EventLoop and CL_DrawScreen replaced; Con_DrawSolidConsole whole; the con_* dvars, colors,
  history and completion state; Com_Printf to the console; sprintf, vsnprintf and ceil on the Store's CRT;
  UI_IsFullscreen 0.

What remains:
- The check in the game: ~ and Shift+~ in the menus and in a match, a command with Enter, Tab completion and the dvar
  hints, history (up/down), backspace, the output window's scrolling (Page Up/Down, the mouse wheel), and that chat
  and the LUI menus still type as before.
- Not decided: the con_* dvars are registered on the console's first use rather than at start (a config's values are
  kept either way), with no flags (the server's 0x84000 isn't mapped to the Store's flag bits yet).
- Not done: the mini console (con_minicon; the Store has none of it), the zombies and campaign Store builds (P0026
  is multiplayer), the CPU budget of drawing the output every frame (as the server does), and store_1400D05C0 (the
  frame-rate draw in CL_DrawScreen, not matched to a server function).

What follows is how it was found and put back.

The Store build has the console compiled out: the `~` key still checks `sv_disableClientConsole` (CL_KeyEvent,
1401A70B0), but without Shift it does nothing and with Shift it flips a flag nothing reads, and when the console would
have the keyboard the handler returns. Gone: Con_ToggleConsole, Console_Key, the text field (Field_*), the input box,
output window and scrollbar (Con_DrawInput, Con_DrawOuputWindow), autocomplete, and their dvars (`con_inputBoxColor`,
`con_outputWindowColor`, `con_minicon`, ...). Still there: the command system, chat and message windows, printing.

Bring it back in `enhanced/` from the server's `client/cl_console.cpp` and `cl_keys.cpp` (about 95 functions in
cl_console.cpp, part of them chat code the Store keeps), hooked into the `~` branch of CL_KeyEvent, with a setting to
keep it off.

Progress:
- Every function in the server's `client/cl_console.cpp` and the console's part of `cl_keys.cpp` is reconstructed and
  matches the dedicated server (`tests/differential/test_cl_console.py`, `test_cl_keys.py`).
- The Store keeps the console's state: `con` (143C133F0) holds the console window, its 1024 lines and 32 KB of text
  as on the server, and the HUD's game and error windows, but no mini console (`MessageBuffer` is 0x1CC0 bytes
  smaller; `include/client/cl_console.h` asserts the Store offsets). The game window dvars, their name buffers and
  defaults and `con_typewriterColorBase` are mapped (`records/names.tsv`).
- The Store compiled its console prints out. FUN_14039AEB0, the one print-like function with a channel, is
  Com_Error (it longjmps; its callers pass ERR_DROP with "%s doesn't have a spawn function" and the like), and of the
  server's 731 distinct Com_Printf messages only three appear in the Store, all as Com_Error. Dvar_SetVariant
  14046B5xx still formats "%s is read only.\n" with va and drops it. So the restored console shows what reaches
  CL_ConsolePrint directly (chat, obituaries, game messages) and what the console draws itself (the completion
  hints, which show a dvar's value, domain and description), but not the engine's own prints. The enhanced build
  supplies a Com_Printf that prints to the console, for the reconstructed code that calls it; restoring prints in
  the Store's own code (the reply to querying a dvar, "Unknown command") means overriding those functions.
- The Store kept more of the console than its key handling shows. Con_Init (14019FF30) still sets up
  g_consoleField, the 32 history lines and the completion state, and links clear and con_echo; CL_InitRenderer
  (1401AEB00) still loads the console material and consoleFont; the character events (inlined into Com_EventLoop
  14039BC20) still type into g_consoleField while the console's key catcher is on, and backspace still resets the
  completion. What is gone: Con_ToggleConsole is empty (CL_KeyEvent 1401A70B0's `~` branch toggles only the output
  window, with shift), CL_KeyEvent returns where the server calls Console_Key, and SCR_DrawScreenField
  draws no console: CL_DrawScreen (1401BC660, the server's 00510050) inlines Con_DrawConsole as Con_CheckResize
  (14019F7D0) and, with the console's key catcher on, only the first part of Con_DrawSolidConsole (finishing a line
  still being printed, under the console's critical section, which is s_criticalSection[0x11] in the Store, 0xE on
  the server); the output window and the input line are gone. The console's own dvars (con_inputBoxColor and the
  rest) are not registered.
- Where the hooks go. Keys: an enhanced Com_EventLoop (the server's is reconstructed and matched, 006BDA20; the
  Store's inlines CL_CharEvent, whose backspace only cancels a completion and never reaches the line) calls the
  Store's CL_KeyEvent, then, where that reached its `~` branch (a first press, down, and not stopped by
  sv_disableClientConsole: the Store toggled the output window there, so that is undone first), the server's
  toggle; and where it reached the point it returns instead of calling Console_Key (down, the console's catcher on,
  not `~` or Escape, no location selection, and not a key the scoreboard takes), Console_Key. Drawing: an enhanced
  CL_DrawScreen (1401BC660) with the full Con_DrawSolidConsole. CL_DrawScreen also inlines
  CG_DrawChangelistMismatch (server 00430A40; G_ExitAfterConnectPaths 140297EB0, CG_GetCornerDebugPrintScale_X
  1400D0050, Party_ShouldDisplayChangelistWarning 1401CBFE0 for the lobby and inlined for the party, va,
  CG_CornerDebugPrint 1400D00C0, no corner offset dvar) and calls 1400D05C0 after it; its viewport and 2D
  projection are R_AddCmdSetViewportValuesInternal (14071D340) and R_AddCmdProjectionSet2DInternal (14071DFB0). So
  CL_DrawScreen is reconstructed for the Store first (faithful, tested), then replaced. Con_CheckResize can't be the
  hook: Con_Init and CL_InitRenderer call it too.
- Drawing's first pass (an enhanced CL_DrawScreen with the whole Con_DrawSolidConsole) builds; runtime_link then
  reports what the drawing reaches that the Store doesn't identify: the renderer's text, console text and stretch-pic
  commands and R_TextHeight; Field_Draw and Field_DrawTextOverride; the con_* dvars and color statics; Dvar_Sort,
  Dvar_GetVariantString, Dvar_DomainToString_Internal, Sys_FreeFileList, Cmd_GetAutoCompleteFileList,
  CL_LookupColor, vec4_origin; con_matchPrefixOnly, con_ignoreMatchPrefixOnly, con_inputMaxMatchesShown; sprintf
  and ceil.
- Then: the con_* dvars registered; adapters from the server's draw calls to the Store's
  (R_AddCmdDrawTextInternal is 14071C880 with the width argument the server fills with 1.0 and no cursor;
  Field_Draw 1401A43A0 takes four arguments); and the remaining helpers (about 40, listed by tools/runtime_link.py
  once the hooks exist).

## Rust rewrite

Last, from the verified C++ reconstruction: one subsystem at a time behind the same interfaces, each tested
differentially against the C++ version. Same approach as Ghosts.

## Also worth doing (suggestions)

- **Server tick and snapshot rates:** measured in docs/tick-rate.md: a hard-coded 50 ms game frame and one snapshot a
  frame (20 Hz), with 172 engine functions holding frame-time constants. First step: snapshots (and the frames
  antilag rewinds from) at a host-set rate up to 125 Hz between game frames: done (P0060, `sv_snapshotRate`, MP and
  ZM); then a lower client interpolation margin, and a real tick rate after it.
- **Mod support:** custom GSC and maps, loaded from the game folder, as Plutonium does.
- **Raised asset and engine limits** (fastfile, entity and string table caps), recorded as `limit` rows. The two
  long-Zombies-game crashes are B0139 (1022 entities, "G_Spawn: no free entities") and B0140 ("exceeded maximum
  number of child script variables"). B0140 is fixed (P0048): the Store already had 32-bit child indices and a
  262143-entry pool, and only its free list stopped at 65535. B0139 is not one constant: entity numbers are 10 bits
  on the wire (MSG_WriteEntityIndex) and in the client's tables. A larger entity table can stay local to a Zombies
  host whose clients are all enhanced (solo is the simple case), but ENTITYNUM_WORLD and ENTITYNUM_NONE are
  immediates in 138 and 673 Store ZM functions, so it waits until most of the game, server and cgame code is
  reconstructed. Needs first: G_Spawn (done), G_FreeEntity, the snapshot entity writers and readers, and every
  function holding those constants.
- **Ultrawide and UI scaling:** HUD anchoring, safe areas, menus at any aspect ratio.
- **Theater and demos** recorded and played back at any frame rate.
- **Offline progression:** stats and unlocks kept locally (or on our server) without Demonware.
- **Stutter fixes:** shader and asset streaming hitches measured and fixed.

## The unreleased Zombies maps ("DLC 5")

Goal: load the nine maps when the player has put their files in the game folder. The repo holds only code: no map
files, and nothing extracted from them.

What the Store Zombies exe (`t6zm_msstore`) has:
- 1406F2B90 registers a map pack by flag and still handles `MENU_DLC5_MAPS` (0x100). The start-up code registers DLC 4
  (0x80, 1406F3233) and goes on to 0x1000, so 0x100 is never registered.
- The map table (140911378) ends at `zm_tomb`; the maps need entries, and the menus and playlists too.

Order:
1. **Read the files: done** (docs/assets/zones.md, section 5).
2. **Convert x86 zones to the Store's x64 layout: done** (docs/assets/x86-to-store.md), compiled scripts included. All
   nine maps convert and the Store's loaders read them. Still to do: a converter of its own that needs no exe.
3. **Register the pack: done** (docs/enhanced-build.md, "The unreleased Zombies maps"), only when the files are there.
   All nine maps have been played in the game (under Wine).
4. **The port's loose GSC and CSC scripts: done** (docs/assets/gsc.md), compiled into the maps' zones.
