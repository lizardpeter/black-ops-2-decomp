# The enhanced build in the game

The enhanced Store build loads into the original Store 1.1.8.0 executables. Multiplayer uses
`t6_enhanced.dll`, Zombies uses `t6_enhanced_zm.dll` and the campaign uses `t6_enhanced_sp.dll`. All three use the same
`XINPUT1_4.dll` loader.

## Shared Store UI enhancement (P0017)

The enhanced loader changes the inlined `ui_drawBuildNumber` registration default from true to false, before game initialization. It checks the supported PE identity and all 19 original instruction bytes before applying the single-byte change in memory. The underlying dvar and drawing behavior are retained, so setting it to 1 still enables the overlay. Internal build/protocol metadata is unchanged. This is an interim enhanced-only patch, not a complete reconstruction of `UI_Refresh` or UI dvar registration.

## Renderers: one DLL, chosen in the menu (P0191)

Use `python3 tools/build_runtime.py --build t6mp_msstore --all-renderers` for Multiplayer.
Use `t6zm_msstore` for Zombies or `t6sp_msstore` for Campaign. The package in `build/<build>/runtime-all/`
includes DX11, Vulkan and DX12. Settings > Graphics > Renderer saves `r_renderer` for the next start.
The values are 0 for DX11, 1 for Vulkan and 2 for DX12. Each mode has its own config file.

- **No cost while playing.** The enhanced code is compiled once per renderer, and `tools/link_renderers.py` links the
  copies into one DLL with each renderer's name on its symbols, so they can't reach each other. The loader reads the
  setting and writes that renderer's redirects before the game runs. Nothing asks which renderer it is afterwards, and
  the others' code is never entered.
- **What is checked:** each renderer's own DLL as before (no trap reachable, unwind tables, no exe address in code),
  then that the one DLL's redirects are the same functions, byte for byte the same places in the exe.
- **A renderer that doesn't start.** The loader writes `t6_enhanced.starting`, which goes after 30 frames. If it is
  still there at the next start, another renderer is used and the setting follows to it (`t6_enhanced.log` says so).
- Multiplayer and Zombies default to DX11. Campaign defaults to Vulkan. A single-renderer package hides the selector.

## Multiplayer enhancements

**In Zombies too:** everything in this section, in `t6_enhanced_zm.dll` (the Vulkan renderer's build too, P0028 and
P0029: docs/vulkan-renderer.md): the
offline services (P0010), input (P0002 to P0004), presentation and frame pacing (P0005 to P0009, P0011), the menu and
loading frame rates (P0021), the settings menu's rows (P0024), the console (P0026), the security fixes (P0027, P0032),
the offline name and player card (P0025, P0033), the memory size, display modes, refresh rate and DPI awareness
(P0030, P0031, P0034). Zombies keeps its settings in `t6_enhanced_zm.cfg` and its frame timing in
`t6_frame_timing_zm.log`, next to its DLL, so the two modes never share a file; it presents flip model as multiplayer
does.

**P0021, menu and loading screen frame rates** (`enhanced/client_mp/cl_scrn_mp.cpp`). The original updates the screen
outside a game at most every 16 ms in the menus (62.5 fps) and every 33 ms while loading, whatever `com_maxfps` says
(B0049): the main loop kept running at hundreds of frames a second while drawing about 62. Here each is a setting, timed
on the performance counter like the gameplay cap: `com_menuMaxFps` and `com_loadingMaxFps`, both 240 by default (the
original's 62.5 and 30), 0 to 1000; 0 is no cap of its own (`com_maxfps` only). In a game nothing changes.

**P0192, the field of view scale stays** (`enhanced/cgame_mp/cg_dual_play.cpp`). The original put `cg_fovScale` back to 1,
and the grenade icons' sizes to their defaults, every time the client game started (B0409), so the scale set in the menu
was lost and the enhanced default (P0018) never seen. Now only the two-players-on-one-screen picture changes them, while
it is on.

**P0025, the player's name** (`enhanced/live/live_offline_name.cpp`). The Store takes the name from the signed-in Xbox
user's gamertag, which the enhanced build doesn't have, so the name was blank. It's now the `name` setting, "Player"
until you set it: add `seta name "YourName"` to `t6_enhanced.cfg` (Zombies: `t6_enhanced_zm.cfg`) with the game closed,
and the menus, scoreboard and lobby show it. At most 31 characters (15 where the game asks the GDK for a gamertag).
The offline player counts as signed in, so its record's name follows the setting while it is empty or still the one
P0025 wrote; a real Xbox user's gamertag stays. P0035 makes the offline player's gamertag the same setting
(`GdkUserGetGamertag`, XUserGetGamertag's dispatch, answers it when there is no Xbox user): the custom games lobby,
which copies the gamertag into the party, listed no name before (B0136).
The menus' player card (top right) showed no name all the same: its expression, GetSelfGamertag, gave a name only to a
player connected to Xbox Live. P0033 has it give the record's name whenever there is one (B0135).

**P0037 to P0040, crashes and overruns from the bug ledger.** Device creation checks each DXGI step and doesn't
describe an output a window isn't on (P0037, B0022). Losing focus in exclusive fullscreen leaves fullscreen only
through a swap chain that exists (P0038, B0110). A downloaded picture is read at most to the loader's 1 MB buffer,
and a texture is written only through a Map that succeeded (P0039, B0106, B0105). The high-resolution screenshot's
JPEG never runs past its buffer: each piece is encoded into scratch memory sized past the format's worst case and
copied in only when it fits (P0040, B0115). The window procedure, the picture loader and the screenshot are each one
file for both renderers (`enhanced/win32/win_wndproc.cpp`, `enhanced/webm/url_load.cpp`,
`enhanced/demo/demo_playback.cpp`), the Vulkan build's differences under `T6_VULKAN`.

**P0041 to P0044, more of the ledger.** The window procedure's session lock pauses only a game that isn't paused and
ends only its own pause; WM_MOVE and the cursor caches are checked (P0041, B0111 to B0113). After a video restart the
settings match what the display did: a refused switch into or out of exclusive fullscreen, or a refused mode, puts
r_fullscreen or r_mode back (P0042, B0060). Immediate-mode vertices that don't fit what is left of the frame's buffer
start it over instead of running past it (P0043, B0030). A shader argument's material constant or texture is looked up
within the material's table, and a multi-row pixel constant's rows all go stale (P0044, B0032, B0033). B0021 (the
device on the default adapter) was already fixed by P0031.

**P0045 to P0047, textures and targets.** Half-float and 16-bit RGBA textures are uploaded with their full row pitch,
and a volume texture's mip is mapped once, as the one subresource it is, with each depth slice copied at its own
offset (P0045, B0118, B0119). The screenshot resamplers use every channel of the pixel size they're given and no
longer write a pixel past the source (P0046, B0042). Every device call that makes the frame's own targets is
checked: a failure names the step and its HRESULT on the console and stops the renderer, instead of going on with a
null or stale pointer (P0047, B0073). Each HRESULT is held in a local before its object is checked, because as two
arguments of one call the x64 ABI evaluates them right to left and would read the object before the call made it.

**P0048, four times the script variables** (`enhanced/clientscript/cscr_variable_store.cpp`). Long Zombies games
end with "exceeded maximum number of child server script variables" (B0140). The Store build had already widened
the script VM's child variables to 32-bit indices and allocated 262143 of them, but Scr_InitVariables still linked
the free list with 16-bit values, so the list ended at entry 65535 and three quarters of the pool was never used.
The enhanced function links all of it; nothing else changes. The check runs natively beside the mapped exe: the
pools are the original's byte for byte apart from those links, and the original's own allocation and free code
hands out every one of the 262143 children, takes them back and hands them out again
(`tests/enhanced/test_script_variables.py`). No child-pool indexing in either exe takes a 16-bit value.

**P0049, model draw batches.** Consecutive surfaces of one model are drawn as a batch until an entity needs
different state. The original compared only the lowest bit of the entities' texture override indices, so an
entity with no override could share a batch with one using override 1, 3 and so on, and be drawn with its textures
(B0034). The camera pass also compared entities against depth-hack flags of 0 rather than the batch's own, so a
world surface after a view-model one was drawn in the view-model's depth range (B0035). One check now serves the
rigid camera pass and the skinned list, in both renderers (`enhanced/include/enhanced/xmodel_break.h`,
`tests/enhanced/test_xmodel_batches.py`).

**P0050, UI quads with replacement images.** Consecutive UI quad commands were merged into one batch without
comparing their replacement images, so a run of quads that should each show a different image all showed the
first one (B0039). The batch now also breaks when the image changes (`tests/enhanced/test_ui_quads_replace.py`).

**P0051 and P0052, emissive effects and triangle normals.** The emissive effects pass set the resolved scene and
float-Z images on the global source state instead of the one it was drawing with, so its shaders never saw them
(B0041); they now go to the active source (`tests/enhanced/test_emissive_fx_source.py`). The immediate triangle
drawer packed each normal's x into the z field and cleared x and y (B0040); it now packs x, y and z as the server
does (`tests/enhanced/test_triangle_normals.py`).

**P0053, the camera reports success.** WebM_camera_Enable returned false on every path, so the UI always
reported that the camera failed to start (B0098). It now returns true once the camera is running and its image is
set up (`tests/enhanced/test_camera_enable.py`).

**P0054, the main thread helps the front end's jobs.** Before handing a frame to the render thread, the main thread
waited for the front end's 20 job groups by polling them with Sleep(0), idle while batches sat in the queue (B0028).
It now runs those groups' queued batches itself, one at a time, and yields only when the last ones are executing on
workers. It deliberately helps only those groups: the engine's general assist-and-wait also runs any other batch in
the queue, and on the main thread that hung loading a Zombies match, while the restricted version loads and plays one
(`tests/enhanced/test_frontend_jobs_wait.py`).

**P0055, the microphone mute works.** winvoice_mic_mute only ever muted the Windows recording devices, which P0001
stopped the game from touching, so in the Store build it muted nothing (B0029). The Store records with DirectSound
and hands each captured block to Record_QueueAudioDataForEncoding (now reconstructed, `src/groupvoice/record_store.cpp`),
which scales it, feeds a running WebM stream, and encodes it into voice packets while the talk key is held.
Muted, the enhanced version encodes and queues nothing (packets already queued still go), feeds no stream, and
reports a level of 0 (`tests/enhanced/test_mic_mute.py`). The talking indicator still follows the talk key alone.

**P0056, the microphone gain clips.** winvoice_mic_scaler (copied into the capture gain, clamped to 0.5-1.5) multiplies
each sample, and the original converted the product back to 16 bits by truncation, so above a gain of 1 a loud sample
wrapped to the opposite sign: a full-scale crackle (B0012). The enhanced callback clips to -32768..32767 instead.

**P0057, stance after driving.** Driving, the stance key moves the vehicle down by holding KB_DOWN, but its release
let go of KB_VEHICLEMOVEDOWN, so KB_DOWN stayed held (B0014): the vehicle kept descending, and on foot every stance
change was ignored until +movedown was pressed and released. The enhanced IN_Stance_Up releases the KB_DOWN the key
holds, in the vehicle or after leaving it (`tests/enhanced/test_stance_release.py`).

**P0058, packets every 8 ms.** The Store sent a packet to an internet host at most every 33 ms, 30 a second, with at
most 32 commands in it and one command made a frame (B0137), so above about 970 FPS each packet lost its oldest
commands and with them quick key presses, and an input waited about 17 ms for its packet. The enhanced build sends
every 8 ms, 125 packets a second at any frame rate: an input waits about 4 ms, the host runs it sooner, and a
packet's commands fit the cap at any frame rate (with P0059's one command a millisecond; without it, its own up to
about 4000 FPS). Hosts need no change: the packets stay within the
cap they check, and they accept packets at any rate (`tests/enhanced/test_command_rate.py`).

**P0059, one command a millisecond.** The server runs a command only if its time, in whole milliseconds, is later than
the last one's, so above 1000 FPS the original's extra commands in a millisecond were sent and thrown away: the server
ran the first input of each millisecond (B0141). The enhanced build still makes a command every frame, but one in the
same millisecond as the last command replaces it while it is unsent, so the server runs the newest input of each
millisecond and packets hold one command a millisecond at any frame rate. A key tapped and released within the
millisecond keeps its own command, as in the original. Prediction runs one command a millisecond too, so the view
between snapshots is as in the original, and fresher when a snapshot arrives (`tests/enhanced/test_command_rate.py`).

**P0105 to P0110, what is left of the crashes and hangs.** Mostly things that can't be made: a texture, its mapping, an
allocation. The original goes on with what it doesn't have; now the movie leaves that frame out, the Atari emulator doesn't
start, the screenshot gives no picture. One was open to whoever answers for the online service: the playlist population's
points ran past their buffer (B0201). And the movie player no longer stands still for four seconds after falling behind.

**P0111 and P0112, the online service's answers.** Two holes for whoever answers as the online service. A player count was
stored by a group ID nobody checked, so it could be written almost anywhere (B0159). And every reply's result count was
the server's word: the library read no more results than there was room for, but the game's callbacks looped up to the
count itself, past their arrays (B0202). The count is now held to what was asked for in the one place all replies pass.

After these, every row of records/bugs.tsv marked `security`, `crash` or `hang` is fixed, except the console typewriter's
(B0084), which no Store exe has, and the two marked `keep` (B0094, B0121).

**P0113 to P0115, the renderer's device, Lua file names, samplers.** What the renderer makes with its device is checked when
it is made and released when it goes: a restart of the renderer used to leave behind its lighting volumes and index buffers
(B0123), and to reset the brightness (B0056). A Lua file name can't run past its buffer (B0052), nor a sampler's filter
past its table (B0117).

**P0120, sharp text (B0206).** The game ships its fonts for a 720-line screen only and stretches them. The enhanced build
makes the font texture again when the fonts load and when the resolution changes:

- **The letters** are drawn from the typeface's own outlines (P0121). It is Agency FB Bold: with
  each letter put where the game's is, the median difference is 6% of full coverage, and 40% or more for another face.
  `assets/fonts/AGENCYB.TTF` goes in every package, next to the enhanced DLL. If it isn't there, Windows' fonts and the
  user's own are looked in (Microsoft Office installs it). It is used only if its letters match the game's.
- **Without that file** they are drawn from outlines recovered from the game's own largest font. All its fonts but the console's are
  that typeface, the italics slanted by 20 degrees (measured: each size matches the large one's shapes), so small text has
  the large letters' detail.
- **The size** is twice the screen's, with mips. The second mip is the screen's own size, one texel a pixel for text at its
  normal size; larger text has the first to draw from.
- **The layout** doesn't change: every letter keeps its place in the texture, its size and its spacing.
- It takes about a second of processor time, on eight threads, once.

**P0122, HUD pictures from shapes (B0207).** The HUD's art was made for 720 lines too. `art/hud/` holds our own drawings
of the plain shapes, one SVG for each of the game's images, named after it and with its size as the viewBox:

- **So far (160 images):**
  - Multiplayer HUD: the ammo and score digits, the line and slash between them, the frames in the bottom corners and what is
    behind them, the scorestreak display, the weapon name's plate, the fire mode labels, the objective markers and
    arrows, and the hit marker.
  - Minimap: your arrow, teammates' and enemies' arrows, shots heard, and the outlines of drones, aircraft, turrets and
    care packages. Also the speaker signs, the grenade pointer and the flag to pick up.
  - Menus: arrows, rating and host stars, connection bars, page and step pips, Create a Class's cards and brackets,
    playback buttons, warning, like, views and join signs.
  - Zombies: the chalk round marks, the revive marker, the host's cross, the flamethrower's sight and arrows.
- **Not redrawn:** painted art: emblems, medals, camouflage, weapons, perks, Zombies' ranks, buildable parts and the blood behind
  the ammo. The hit markers with a vest or a mask (`damage_feedback_flak`, `_tac`) have such art in them and stay too.
- **The chalk marks'** places and leans are measured from the game's; their rough edges and grain are our own.
- **What is written in the game's typeface** is `<text>` in Agency FB and is drawn from `AGENCYB.TTF`, as
  the text is (P0121): the digits, the slash, the fire modes, and A, B and C in the round markers. For the digits and the slash a
  hidden path after the text is drawn where there is no such file, and tells whether the file is the right one. The
  labels and round markers then stay the game's pictures.
- **The words over the triangles** (CAPTURE, DEFEND, TARGET...) are another, rounder face, which we haven't identified.
  Their letters are our own.
- **To change one:** edit the SVG in any editor and run `python3 tools/art/pack.py`, which says what of SVG it understands
  and refuses the rest. It writes `enhanced/gfx_d3d/hud_art_data.cpp`; the test fails if that is out of date.
- **In the game:** when one of these images loads it is drawn at about twice the size it has on the screen, with mips.
  The texture coordinates stay, so nothing that places it changes. A change of resolution counts from the next start.
- **How close:** the typeface's digits differ from the game's pictures by 1.5 to 2.6% of full brightness (root mean square, at
  the original's size), another face's by 14% or more. The honeycomb's fade is by eye.
- The eleven `hud_mp_num_big_*_white` pictures of digits and the slash are empty in the game's files, and stay so.

**P0123, equipment icons (B0207).** Thirteen grenades and pieces of equipment, the menus' padlock and the purchase
token have a small picture and the same one at 128x128. The small images now use the large pictures. The large ones came without mips and are shown at a third of
their size, which made them jagged, so they get mips. The scorestreaks' `ks_menu_*_64` and `_256` are different
pictures (grey and coloured) and stay as they are.

**Keys between players (P0140).** The exe's `ecc_key` is 0x28 bytes; libtomcrypt 1.18.2's has a pointer to the curve more.
The first version of P0140 (22 December 2026) wrote the longer one over the game's, 8 bytes past its end, and the game
crashed as it started. `ecc_t6.c` now turns one form into the other, and the test watches the bytes after the key.

**Registers the exe keeps across calls.** The Store exes are built with link-time code generation, which keeps values in
volatile registers across a call when it knows the callee leaves them alone. The replacements for R_CullBoxLeaf (P0070)
and the pose conversions (P0073) used those registers, and every match crashed as it started from 19 to 22 December
2026. The loader now enters the three through a small function that saves the registers, and the runtime build stops if
any other replaced function has such a caller (tools/recon/call_registers.py).

**P0124, steady bloom (B0205).** The glow round bright things starts by shrinking the frame to 360 lines with taps made for
720. At 1080 and 2160 lines 56% of the pixels were never read, so a small light's glow flickered as it moved.

- Above 720 lines the frame is averaged down to 720 first, in one more pass, and the bloom goes on from there exactly as it
  does at 720.
- The averaging has to come first: the game's own first pass also squares and remaps what it averages.
- Every pixel counts up to 2880 lines. Above that some are missed again, fewer than before.

**P0125, draw lists (B0036, B0043).** Two small faults in how a frame is put together:

- Drawing static models left the shader clock on the scene's time but the record of it on the last entity's. The next entity
  with that same time then animated its materials on the wrong clock.
- An effect that found its draw list full still used up one of the frame's 2048 mesh slots, which other effects then missed.

**P0116 to P0119, bloom, console, HUD messages, window.** The bloom draws one full-screen pass a frame less for the
same picture, and its high-quality sampling is even. In the console, a line starting with `rcon` is run while
connected, Delete counts as an edit, and the match count after `set` leaves the commands out. A HUD message too long for
its buffer is cut instead of showing leftover memory. The windowed game has a minimise button, and exclusive
fullscreen moved to another monitor always gets new buffers.

**P0097, kick and gun sway (B0199).** The original moves the view's kick and the gun in the hands by the frame's time, so
at 1000 FPS a shot kicked the view 6 to 13% less than at 60 or 200, and the gun was up to a degree away.

- **The view's kick** runs in steps of 1 ms, whatever the frames. They add up to the original's 5 ms steps, so the kick is
  the one of a 60 or 200 FPS game, within 1%.
- **The gun** (its lag behind the view, its kick, its shift with movement, the breathing) moves in the player's own 5 ms
  steps, as the host moves it, plus one more up to the frame's time for the picture. Nothing is shown late.
- **What is left** is what changes within a frame: at 50 FPS the gun takes the speed and the aim of the frame's end for all of
  it, under a tenth of a degree.

**P0096, the fire rate a weapon says it has (B0189, B0198).** The original counts a weapon's delay down by the step's
time and drops what is left when it runs out, so a delay always ends with a step: 63 ms was 64 or 65 between shots. A perk's
faster time was rounded every step too (Rapid Fire was 5% too fast in 5 ms steps, and did nothing in 1 ms ones). Now the
rest of the step comes off the next delay and the perk's time is rounded once: a shot is still fired by a step, but always
the step its exact time falls in, so the average is the weapon's own at any step length. The same goes for reloading,
switching and melee.

The host fires the shots and the client predicts them, so both must count alike. The host says it can in a spare bit of the
player's state, the client answers with a spare button in its commands (enhanced/exact_weapon_time.h), and each command is
counted as it says. It works alone, on your own host, and between two players with this build. On a stock host you get the
original's timing, as that host does. tests/enhanced/test_exact_weapon_time.py holds the trigger with the exe's own movement
and weapon code running.

**P0095, movement in fixed steps (B0027).** The original moves the player once a frame, by that frame's time (averaged
over three frames), so jumps, strafing and fire rates come out differently at 60 and at 1000 FPS. With `cl_fixedMovement`
1, the default, movement is always made of 5 ms steps, 200 a second:

- **Steps** are commands at whole multiples of 5 ms of the server's time. Only they are sent, each with the frame that
  made it. The host runs exactly the steps the client predicted; it needs no change, enhanced or not.
- **What is drawn** adds a partial step from the last step to the frame's own time, with the keys and the view of that
  frame. It is thrown away and made anew the next frame. Nothing is interpolated, so nothing is shown late.
- **The mouse** turns the view every frame, also in frames less than a millisecond apart.
- **Presses** between two steps count in the next one, however short. A shot looks where the view was when the trigger was
  pulled, and is shown in that frame, its spread seeded as the host will seed it.
- **Hitches** run the steps they missed, up to 24; past 120 ms the first covers the rest.

Things to know: an action reaches the host at the end of its step, up to 5 ms after the press; automatic fire is aimed at
each step's end. An internet host gets up to 200 small
packets a second instead of 125. `cl_fixedMovement 0` is the original's step a frame (with P0058 and P0059), to compare.
tests/enhanced/test_fixed_movement.py plays stretches at 30 to 1000 FPS with a stand-in for the player's physics: the same
keys give the very same path. The game's own Pmove gets the same steps, but was not run there, and this has not been
played yet.

**P0094, a map's memory is given back (B0186).** When a map unloads the original releases its two vertex streams but not
its index buffer or its static models' baked colours, so those stay for every map played until the game is closed. The
enhanced build releases them where the game already releases the models' (`DB_RemoveGfxWorld`), with the render thread
idle and nothing bound. With the streams, a map's buffers are 6 MB in 450 for Hijacked, 10 MB in 1050 for Raid, 24 MB
in 3 for TranZit (what the zones hold, not measured on a running game; tests/enhanced/test_world_release.py). The
Vulkan build's shutdown releases the two streams too; it dropped them before.

**P0093, bumps on layered surfaces (B0076).** Where a map blends several materials on one surface (dirt over concrete,
snow over rock), each extra layer's normal map has to be turned into the base layer's frame. The map files hold that
matrix in one order and the shaders read it in another, so the extra layers' bumps were lit from the wrong direction,
flattened to one axis on an unrotated layer. When a map loads, the enhanced build rewrites those four bytes per vertex
to what the shaders expect (`R_SetWorldPtr_FastFile`, `enhanced/gfx_d3d/r_bsp.cpp`) and uploads the result in place of
the original buffer: no shader changes and no cost per frame, in the Direct3D and the Vulkan build. Mirrored layers,
which the map compiler also gave a wrong sign, are put right too. Measured on three maps in
[maps](assets/maps.md); tests/enhanced/test_r_bsp.py, tests/assets/test_normal_transforms.py. Not yet looked at in the
running game.

**P0089, entity-overflow diagnostic (B0139).** On long Zombies games (the Origins and Buried complaint) a leaking
map script fills the 1022-entity table and G_Spawn ends the game with ERR_DROP "no free entities". The dedicated
server lists every entity first so the leak can be found; the Store builds print nothing. The enhanced G_Spawn
prints a per-entityState-type tally of the live entities before the error. It does not raise the cap — the entity
number is 10 bits wide across snapshots, cgame and the client's tables, so a larger table waits until that code is
reconstructed (B0139) — it only restores the diagnostic. Verified on both Store builds
(tests/enhanced/test_g_utils_mp.py).

**P0088, stale melee-charge entity (B0016).** CL_MouseMove builds an AimOutput and sends its meleeChargeEnt/
meleeChargeDist to the server, but AimAssist_UpdateMouseInput fills those only via AimAssist_ApplyAutoMelee, which it
skips when aim assist isn't initialised or the weapon is low-ready/crawling (weaponstate 0x38-0x3A) — so a skipped
update sends whatever was on the stack as the melee-charge entity, which the server accepts once its charge check
passes. The enhanced AimAssist_UpdateMouseInput writes the "no charge" default (meleeChargeEnt 0x3FF, meleeChargeDist
0) before the skip, exactly what ApplyAutoMelee writes when it runs, so the client never sends a stale charge.
Verified on both Store builds (tests/enhanced/test_aim_assist.py).

**P0087, the server-command dispatcher (B0174-B0177).** Every reliable command a server sends a client runs through
`CG_DeployServerCommand`, and the host's script chooses what it sends, so the dynent id and draw type (`7`), the
client-system index (`0`), the weapon index (`\`) and the team (`i`) each come from the network with the server's
range asserts built out. The enhanced dispatcher bounds the draw type to {0, 1} and the dynent id below
`cm.dynEntCount[drawType]`, the client-system index so its config string is in range, the weapon index to one that
names a loaded weapon (so the inlined `BG_GetWeaponDef` never dereferences a null), and the team to [0, 10). A
command that breaks a bound is dropped; the rest of the dispatcher is the faithful one. The whole function is
reconstructed for both Store builds with a differential test over every command and branch
(`tests/differential/test_cg_servercmds_mp.py`); Store MP and ZM (`docs/security.md`,
`tests/enhanced/test_cg_servercmds_mp.py`).

**P0100, zlib (B0190).** Decompression (zones, messages, downloads) runs zlib 1.4 instead of the exe's 1.2.3 from 2005.
Nothing visible changes. [How it fits behind the exe's callers](external-libraries.md#current-releases-in-the-enhanced-build).

**P0101, downloaded thumbnails (B0191 to B0193).** Thumbnails are decoded by libpng 1.6.59. A damaged one shows as a
failed thumbnail, where the original jumped into a stack frame that had already returned, and one cut off no longer reads
past the download. PNG formats the original drew wrongly (RGB, grey, palette, 16-bit) come out right.

**P0102, voice chat is Opus (B0194).** 48 kHz from microphone to speaker at 64 kbit/s (`sv_voiceQuality` 3, the default;
0 to 9 is 40 to 88), where the original recorded 16 kHz and ran Speex at about 15 kbit/s. Every player has a decoder of
their own: the original shared one, so two players talking at once garbled each other. Lost packets are made up for.
Everyone in the match needs this build to hear each other. Sending costs up to about 90 kbit/s for each listener the
game sends to directly, headers included.

**P0103, voice arrives sooner (B0195 to B0197).** 86 ms from microphone to speaker in the test, plus the network, instead
of 229: frames are sent as they are made instead of ten at a time, and playback starts with 80 ms waiting instead of 187.
The old sound the original repeated for a moment when a voice ran out is gone.

**P0200, voice goes through WASAPI.** The original plays and records voice with DirectSound, which Windows has passed on
to WASAPI since Vista with a buffer of its own in between. The enhanced build opens the devices itself, with
`IAudioClient3` and the shortest period the driver has (often 2.67 ms), or `IAudioClient`'s usual 10 ms where there is
none. Playback and the microphone have a thread each, so a slow frame no longer interrupts a voice. Changing the default
device, unplugging one and plugging in a microphone later all work without restarting the sound. The 80 ms that wait
before a voice starts (P0103) are there for the network and stay.

**P0201, the game's sound goes through WASAPI (all three games).** The game mixes its own sound, in 5.1 at 48 kHz, and
used XAudio2 only to carry the result to Windows. The enhanced build opens the device itself, as for voice.

- **Less delay.** Up to six blocks of 5.3 ms waited for XAudio2, 32 ms; now two do, 10.7 ms, and the device's own buffer
  is two of its shortest periods. If the mixer turns out too slow for that on some PC, it is given one more block at a
  time, up to the original's six.
- **Devices.** With the default device chosen, the sound follows Windows' default as it changes. A chosen device that is
  unplugged is replaced by the default until it is back. The game can start with no device and plays once there is one.
  The options list devices plugged in since the start after the sound restarts.
- **The same sound.** 48 kHz devices with six channels get the mixer's samples untouched. On stereo and other speakers the
  channels are shared out as XAudio2 did it (its own table), so the balance and loudness should stay as they were.

`sd_xa2_device_guid` and `sd_xa2_device_name` keep their names and meaning, so a config's chosen device still counts.

**P0104, streamed sounds.** Music and other streamed sounds are decoded by FLAC 1.5.0 instead of 1.2.1 from 2007. They
sound exactly the same: FLAC is lossless. [Details](external-libraries.md#current-releases-in-the-enhanced-build).

**P0140, the key exchange between players.** Two games that connect agree on a key, starting from one the other player
sends. That code is now libtomcrypt 1.18.2's, not 2007's, and it refuses a key that isn't written exactly right. It still
works with players on the original game. Until December 2026 a key with an impossible length could make the enhanced game
read through memory and crash; the original game refuses such a key, and so does the enhanced one now.

**P0141, movies and the video stream.** The `.webm` movies are decoded by libvpx 1.17.0 instead of 1.1.0 from 2012. The
pictures are exactly the same. The encoder behind the game's video stream is the new one too, and takes 12 to
32 percent less time per frame. [Details](external-libraries.md#current-releases-in-the-enhanced-build).

**P0142, JPEG pictures.** The pictures the menus download, and the small screenshots, go through libjpeg-turbo 3.2.2
instead of decoders from 1998 and about 2010. Screenshots are the same files, byte for byte. Downloaded pictures can now
be progressive JPEGs, and one whose width isn't a multiple of 16 pixels is no longer slanted (B0204).
[Details](external-libraries.md#current-releases-in-the-enhanced-build).

**P0143, compression.** What the game compresses, it now compresses with zlib 1.4 instead of 1.2.3 from 2005. The result
is the same size or smaller, and players on the original game can read it.
[Details](external-libraries.md#current-releases-in-the-enhanced-build).

**P0083-P0086, theater films (B0167-B0171).** The rest of a film's loading path now checks what it reads: each
block's sizes against the film and the 64 KB buffers (`Demo_Load`), the footer's size, block and counts, and the
header's player count against the 18 player slots (`Demo_ReadFooter`), and the client and actor numbers in each
frame (`Demo_ReadPacketClients`, `Demo_ReadPacketActors`). A film that breaks one is dropped as invalid, or the frame
ends, as a message that runs out does. Store MP and ZM (`docs/security.md`, `tests/enhanced/test_demo_*.py`).

**P0082, theater snapshots (B0149, B0165).** The theater snapshot reader (`Demo_ParseSnapshot`) copied a length
from the film into its 16384-byte spawn debug buffer unchecked, and looped forever on a film cut short inside its
network profile data. The enhanced reader drops a film with a bad length and ends those lists at the end of the
message. Store MP and ZM (`docs/security.md`, `tests/enhanced/test_demo_parse_snapshot.py`).

**P0081, theater entity numbers (B0150).** The theater entity reader (`Demo_ReadPacketEntities`) let a crafted
film's entity numbers run past the 1024-entry arrays it fills. The enhanced reader stops such a frame. Store MP and
ZM (`docs/security.md`, `tests/enhanced/test_demo_read_packet_entities.py`).

**P0080, snapshot entity count (B0164).** A snapshot without a delta base could carry more entities than the
client's 1024-entry buffer for them, or entity numbers past 0x3FF, writing past the buffer
(`CL_ParsePacketEntities`). The enhanced merger rejects such a snapshot. Store MP and ZM (`docs/security.md`,
`tests/enhanced/test_cl_parse_packet_entities.py`).

**P0079, player-state delta indices (B0162).** The reader of the local player's state in each snapshot
(`MSG_ReadDeltaPlayerstate`) let the host's field and ammo indices run past their arrays, flip bits on the client's
stack, or hang the client with a truncated snapshot. The enhanced reader rejects them as a bad snapshot. Store MP and
ZM (`docs/security.md`, `tests/enhanced/test_msg_read_delta_playerstate.py`).

**P0078, HUD element delta indices (B0163).** The HUD element reader in each player state (`MSG_ReadDeltaHudElems`)
let the host's field indices run past the HUD element field list. The enhanced reader rejects them as a bad
snapshot. Store MP and ZM (`docs/security.md`, `tests/enhanced/test_msg_read_delta_hudelems.py`).

**P0077, state-delta indices (B0161).** The reader for the match, client, actor and player states in each snapshot
(`MSG_ReadDeltaFields`) let the host's field indices run past the end of the field list. The enhanced reader rejects
them as a bad snapshot. Store MP and ZM (`docs/security.md`, `tests/enhanced/test_msg_read_delta_fields.py`).

**P0076, entity-delta indices (B0160).** The client's entity-delta reader (`MSG_ReadDeltaEntity`) took the changed
fields' indices and the baseline row from the host's snapshot unchecked, so a host could flip bits in the client's
stack or hang it with a truncated snapshot. The enhanced reader rejects an out-of-range index, a negative entity type
or a snapshot that runs out mid-entity as a bad snapshot, which the client already drops. Store MP and ZM
(`docs/security.md`, `tests/enhanced/test_msg_read_delta_entity.py`).

**P0067, stat-sync overflow (B0148).** The host-to-client stat-update reader (`LiveStats_SetStatChangedInternal`)
copied a one-byte field size into a 61-byte stack buffer, bounding it only against the bytes left in the message. A
peer's stat message with an over-long field overran the host's stack. The enhanced reader rejects a field larger than
the buffer as corruption, as the original already does for a field larger than the message. Store MP and ZM
(`docs/security.md`, `tests/enhanced/test_live_stats.py`).

**P0060, snapshots up to 125 a second.** The host sent a snapshot once per 50 ms game frame, 20 a second, though
players move on every command (B0142). With `sv_snapshotRate` raised (20 to 125, default 20; with
`sv_network_fps 200` above 100) the host's network loop also sends snapshot rounds between frames, at their own server
times, so others' positions reach clients up to 42 ms sooner and antilag rewinds through positions 8 ms apart. Game
frames, scripts and killcams stay on the 50 ms frame. Clients need no change (they measure the snapshot interval).
Store MP and ZM (`docs/tick-rate.md`, `tests/enhanced/test_snapshot_round.py`, `test_snapshot_rate.py`).

**P0163, one tick for the whole game.** With P0060's faster snapshots, everything but players still moved only in the
50 ms game frames, so on clients it stood still and jumped (B0247). On a map started with `sv_snapshotRate` above 20, the
whole frame runs every 10 ms: zombies, dogs, vehicles, missiles, triggers and scripts. Speeds and script times are the same;
100 is the rate that fits. The default rate is unchanged. Store MP and ZM (`docs/tick-rate.md`,
`tests/enhanced/test_game_tick.py`).

**P0171, the client keeps more snapshots** (`enhanced/client/snapshot_backup.cpp`). It kept the last 8 of a local game and
16 of another's: 0.4 and 0.8 s at 20 a second, but 80 and 160 ms at 100. One late frame lost those between, and in Zombies
each such gap could leave the map's client scripts with a second set of their entities, until there was no room and the
match ended (B0289). Now 128, 1.3 s at 100, for 9 MB (`tests/enhanced/test_snapshot_backup.py`).

**P0036, "Connection interrupted"** (`enhanced/cgame_mp/cg_draw_net_mp.cpp`). The original shows the warning when
the server has acknowledged none of the last 127 commands, and the game makes one command per frame. At the 60 FPS the
game was tuned for that is 2.1 s; the Store exe ships uncapped, and at 1000 FPS it is 127 ms, shorter than a healthy
round trip, so the warning flickered on good connections (B0001). The enhanced build asks the same question of time:
nothing acknowledged from the last 2116 ms (127 frames at 60 FPS). At 60 FPS it is unchanged; at any other frame rate
it shows only after the same 2.1 s. Everything else (when it is never shown, what it draws) is the original's.

**P0170, faster snapshots for online players** (`enhanced/server_mp/sv_snapshot_send.cpp`). P0060's extra snapshots
reached only the host and LAN players: the original keeps everyone else in an online lobby to 10 or 20 a second
(B0248). With `sv_snapshotRate` above 20 they get them too, except while the host's frames run late or most players'
pings are bad. The host's upload grows with the rate. Store MP and ZM (`docs/tick-rate.md`,
`tests/enhanced/test_snapshot_send.py`).

**P0190, leaderboards** (`enhanced/live/live_leaderboard_dw.cpp`). The Store left the game's leaderboard code out: nothing
was written after a match, and the page was gone from the Barracks (B0234). The boards are still in the zones, with what
each column holds, so after an online match the enhanced build works out the player's rows from the stats as they were
before and after it, and the Barracks have Leaderboards again: career, each game mode with its hardcore boards, all time,
this month and this week, everyone, friends or the lobby. Like the original, it leaves out matches with bots (Combat
Training) and custom games. The rows are kept with the rest of the player's data, and with an online server everyone's
are shown (`docs/online-server.md`). A new week starts on Monday and a new month on the 1st, at midnight UTC. Store
Multiplayer. Not there: the party games' boards (B0291) and Zombies' (`tests/enhanced/test_leaderboards.py`).

**P0024, the enhanced build's options in the settings menu** (`enhanced/lui/lui_cod_fileio.cpp`). LUI's menus are
compiled Lua in the fastfiles, loaded through `LUI_CoD_GetRawFile`. After the menus, `LUI_CoD_Init` requires
Treyarch's "fastfile of the day" script (`ui_mp/t6/ffotdmp.lua`); for that name the enhanced build hands LUI a file of
Lua source instead (the Store's LUI compiles source as well as bytecode), which runs the game's own FFOTD script first
and then adds to Options > Settings. LUI's reader (`LUI_CoD_FFReader`) hands a raw file's whole buffer over every time
it is asked and never ends the chunk, which only bytecode survives; the enhanced reader ends the served script after one
pass (B0124; without it LUI failed at startup with EXE_UI_ERROR 42180):
- **Advanced > Max FPS** offers Unlimited and 30 to 1000 (the original stopped at 120), and keeps showing a value set in
  the console or a config.
- **Advanced > Menu FPS Limit** and **Loading Screen FPS Limit** (`com_menuMaxFps`, `com_loadingMaxFps`, P0021);
  "Same as Max FPS" is 0, no limit of its own.
- **Graphics > Field of View Scale** (`cg_fovScale`, P0018), a slider from 0.2 to 2 that multiplies the view's field of
  view. The Field of View slider (`cg_fov_default`, 65 to 90, kept in the hardware profile) is the original's.
- **Graphics > Refresh Rate** (`r_refreshRate`; P0028 in the Vulkan renderer, P0034 in Direct3D), right below Resolution: Highest, labelled
  with the rate it gives, and every rate the monitor lists at the resolution, in exclusive fullscreen; in a window or
  borderless the row shows the desktop's rate and is disabled (Windows sets that rate). Unlike the other new rows a
  change waits for the menu's Apply, which restarts the renderer as a resolution change does.

The new rows change their settings at once and are kept in `t6_enhanced.cfg` (P0023); Max FPS stays in the hardware
profile, applied with the menu's Apply as before. Multiplayer only for now.

**P0028, display modes and refresh rate** (Vulkan renderer: `enhanced/gfx_vk/r_init.cpp`, `vk_win32.cpp`,
`enhanced/include/enhanced/gfx_vk/vk_display_modes.h`):
- **Every resolution is listed.** The original keeps only the first 512 modes DXGI lists (each size at each rate and
  scaling, smallest first) before sorting them, so a high-refresh monitor with many sizes lost its largest ones, the
  native resolution included; players deleted modes with CRU to get it back (B0129). The whole list is read now, and
  when more than 512 modes remain every size keeps its highest rates first.
- **Native resolution by default.** `r_mode` starts at the monitor's native size (its EDID's preferred mode, through
  QueryDisplayConfig; else the desktop's size), not the first, smallest mode, usually 800x600 (B0130). The same goes
  for `r_mode1` ... A resolution already chosen in the hardware profile is kept.
- **Refresh rate.** Exclusive fullscreen asks for `r_refreshRate`: 0 (the default) is the highest rate the monitor
  lists at the resolution, another value a rate it lists there (one it doesn't is taken as 0). `r_displayRefreshRate`
  holds the rate the monitor is running at after every mode change, and `r_refreshRates` the rates at `r_mode`'s
  size (B0131). The settings menu shows and sets it (P0024's Refresh Rate row).

**P0023, settings that stay set** (`enhanced/qcommon/enhanced_config.cpp`). The Store build saves only what its two
profiles hold: the graphics options in the hardware profile (`hardwareprofiles\hardware_mp.chp`, the 34 dvars
`ddl/profile_hardware.ddl` lists, such as `r_vsync`, `com_maxfps` and `cg_fov_default`) and the gamer profile's own
fields. Every other archived setting went back to its default each time the game started (B0051), the enhanced
build's own included. Now they're kept in `t6_enhanced.cfg` next to `t6_enhanced.dll` (Zombies: `t6_enhanced_zm.cfg`
next to `t6_enhanced_zm.dll`):
- At startup the file runs as config text once, with the game's other startup configs (`Com_ExecStartupConfigs`),
  before the hardware profile is applied; any command works there, as in any config.
- When an archived setting changes, the next frame writes the file again (whole, through `t6_enhanced.cfg.tmp`) if its
  text changed: a `seta name "value"` line for each archived setting that isn't at its default, sorted by name. The
  hardware profile's settings are left to it, and a setting at its default isn't written, so a later change of default
  isn't pinned by an old copy. Lines you add by hand are replaced at the next save; set them in game or in the console
  instead, or keep commands in a config of your own.
- Multiplayer only for now.

**Dvar registration** (`enhanced/universal/dvar.cpp`). Every dvar is registered through `Dvar_RegisterNew` (the
first time) or `Dvar_Reregister` (again on each map load, or after a config file made it first); the typed
`Dvar_Register*` functions and the registrations the Store inlines into their callers (r_vsync's) call one of the two.
The enhanced overrides are the faithful functions (`src/universal/dvar.cpp`, verified natively against the Store MP
and ZM exes by `tests/replay/verify_dvar_register_new.py` and `verify_dvar_reregister.py`) with the registration's
flags and default adjusted first, by name (without case, as the game's lookup does) and type:

- **P0018, settings without the cheat flag.** `cg_fov` and `cg_fovScale` lose `DVAR_CHEAT` (0x80) on every
  registration, so they can be set without `sv_cheats` and aren't put back to their default while cheats are off, and
  gain `DVAR_ARCHIVE` (1), so they're kept in `t6_enhanced.cfg` (P0023).
- **P0020, different defaults.** `r_vsync` defaults to off (the original's default on held the frame rate to the
  display's refresh rate, with no in-game option to change it) and `cg_fovScale` to 1.6 (original 1; `cg_fov` keeps
  its 65). A default is the dvar's reset value and its value until something sets it: a value the gamer profile or a
  config file sets still wins.
- **P0169, waiting for a slow host.** `cl_connectionAttempts` defaults to 40 (original 10). A host answers nobody while
  it loads the map; the client asks every three seconds and after ten times took the host for gone, became one itself
  and played alone, so a host that took over half a minute to load lost everyone (B0256).

Every other dvar registers exactly as in the original (`tests/enhanced/test_dvar.py` compares every byte both
functions write, and every call they make, for both builds).

**P0002, mouse input** (`records/patches.tsv`):
- **Raw input.** The view turns by the mouse's own counts, read on a thread of their own from Windows' raw input.
  The original turned by how far the Windows cursor moved, so Windows' pointer speed and "Enhance pointer
  precision" acceleration applied, and a fast flick could be cut short at the screen's edge (B0015).
- **Menus keep the cursor.** A menu takes the mouse whenever the cursor or the raw counts moved. Raw reports come
  less often than frames when the game runs faster than the mouse's polling rate, so deciding by the counts alone
  handed most frames of a moving mouse to the game, which recentred the cursor: the menu cursor stuck to the middle
  of the window (measured on Windows: about 400 reports a second against 1,000 frames).
- **No acceleration, no smoothing.** `cl_mouseAccel` and `m_filter` do nothing.
- **High DPI and polling rates.** Counts are added up in 64-bit counters, never rounded, and each report is handled
  on the input thread, not the game's, so an 8 kHz mouse costs the game nothing. Nothing is lost between frames.
- **High frame rates.** A frame the engine counts as 0 ms keeps the mouse's movement for the next frame; the original
  dropped it (B0017).
- **Long sessions.** The yaw is kept within ±180°, so small movements stay exact however much you've turned
  (B0018).

**P0003, MW2019 sensitivity:**
- **`m_sens`, in MW2019's units.** One count turns the view by `m_sens` × 0.0066 degrees: the same number gives the
  same cm/360 as in Modern Warfare (2019). The default is 1.5 (about 29 cm per 360° at 3200 DPI); the range is 0.01
  to 100, and it's kept in `t6_enhanced.cfg` like any archived setting (P0023: `seta m_sens 1.5`, or `/m_sens 1.5` in the
  console).
- **The same at any field of view.** Hip fire and aiming down sights turn alike; the FOV and ADS scales don't apply.
  The menu's mouse sensitivity slider no longer does anything; set `m_sens` instead.
- **Inverted look** follows the menu's option (`m_pitch`'s sign), as before.
- **Exact over many frames.** The view angles are kept in double precision between frames, so a movement split over
  more frames (higher polling and frame rates) ends at the same angle.
- The moves the mouse still makes (with +strafe, or with free look off) and the commands' mouse fields use the counts
  scaled as the original's would be at `m_sens` × 0.3 profile sensitivity.

**P0004, key timing:**
- **Keys on the game's clock.** The original timed key presses by the Windows message, on a clock counting from
  when the PC booted, and measured them against the frame's clock counting from when the game started. So a
  movement key's press frame counted for nothing and its release frame counted in full (B0019). Now each key
  event carries the time the raw input thread saw the key change, on the game's own clock, to the millisecond
  (Windows' message times only move in 15.6 ms steps, B0020). Key bindings, typing and menus work as before: the
  keys still reach the game through its window; only their times change.
- **Precise timer kept.** The game asks Windows for a 1 ms timer; Windows 11 drops that for windows that are
  minimized or covered unless the game opts out. It does now.

**P0005, presentation:**
- **Flip model.** The swap chain is `DXGI_SWAP_EFFECT_FLIP_DISCARD` instead of the original's blit model: in
  fullscreen, and in a borderless window covering the monitor, Windows hands the game's frames straight to the
  display (independent flip) instead of copying them through the desktop compositor.
- **At most one frame queued.** The original let the game run up to three frames ahead of the display (DXGI's
  default queue) plus the one on the render thread. Now Present waits once one frame is queued
  (`IDXGIDevice1::SetMaximumFrameLatency(1)`), so input reaches the screen sooner when the GPU is the limit.
- **Tearing without v-sync.** With `r_vsync 0`, a windowed game presents with tearing allowed (where Windows supports
  it), so the frame rate isn't held to the display's and variable refresh rate works in a window too. Exclusive
  fullscreen already tears without v-sync.
- **Resizing keeps working.** The render thread resizes the buffers with the swap chain's own flags (B0025).
- A system that can't create the flip-model swap chain gets the original one.

**P0031, start-up on one device:**
- **One device, on the adapter the modes come from.** The original made a Direct3D device to choose the adapter, threw
  it away and made a second one, on Windows' default adapter whichever one it had chosen (B0127). Now the device it
  chose the adapter with is the renderer's, and only the swap chain is made afterwards, on that device.
- **Every size a monitor has.** DXGI lists each size once per refresh rate and scaling, so a high-refresh monitor
  easily lists more than the 512 modes the game keeps; the original kept the first 512, smallest sizes first, and
  lost the largest, often the native one (B0129). Now all are read and, when they don't fit, every size keeps its
  highest refresh rates first (as the Vulkan renderer's P0028).
- **The native size by default.** `r_mode` defaults to the game monitor's native size (Windows' preferred mode for the
  display), else its desktop size, else its largest; the original defaulted to the smallest, usually 800 x 600
  (B0130). Each monitor's `r_mode1`, `r_mode2`, ... defaults to its own.
- **Up to 512 screen sizes.** With several monitors, more than 512 different sizes between them overflowed `r_mode`'s
  list and the stack (B0126). `r_mode` now lists the first 512, and says in the console how many more the other
  monitors have; each monitor's `r_mode1`, `r_mode2`, ... still lists all of its own.
- **No leaks.** Each monitor's mode list and a device NVAPI turns down are freed (B0127).
- **A clear error without DXGI.** Where DXGI is unavailable the game used to crash on the unregistered `r_mode`
  (B0128); now it shows the renderer's error box, with the reason in the console (multiplayer).

**P0034, refresh rate and DPI awareness (Direct3D):** the same as the Vulkan renderer's P0028 and P0029.
- **Refresh rate.** Exclusive fullscreen asks for `r_refreshRate`: 0 (the default) is the highest rate the game's
  monitor lists at the resolution, another value a rate it lists there (one it doesn't is taken as 0). The original
  asked for no rate and got Windows' default, often 60 Hz on a 144 Hz monitor (B0131). `r_refreshRates` lists the
  rates at `r_mode`'s size, and `r_displayRefreshRate` the rate the monitor runs at; the settings menu shows the
  Refresh Rate row in this build too. A window or borderless keeps the desktop's rate.
- **Sharp on a scaled desktop.** The game is per-monitor DPI aware before it asks Windows for any size, so at 125% or
  150% scaling the sizes and the window are the monitor's real pixels, not scaled ones (B0132).

**P0030, memory size:** the game records the machine's memory size without the original's 4 GB cap (`sys_sysMB`,
B0125), so a 16 GB machine reads 16384 instead of 4096.

**P0165, late latch (Vulkan build):** the camera is turned by the newest mouse movement after the frame was built, by the CPU as
the frame is submitted or by the GPU as it starts on the scene (`r_lateLatch`, docs/late-latch.md).

**P0166, low latency modes (Vulkan build, B0251):** NVIDIA Reflex, AMD Radeon Anti-Lag 2, and a built-in mode for any GPU hold the frame back
before it reads input, so it doesn't wait in the GPU's queue (`r_lowLatency`, docs/low-latency.md).

**P0009, one frame on the CPU:**
- **Input read after the render thread is done.** The original lets the main thread read input and build the next
  frame while the render thread is still submitting the last one: two frames on the CPU, and when the render thread
  is the slower of the two, input read up to a frame earlier than needed. Now each frame waits for the render
  thread before it reads input, so a frame's input, simulation and submission run back to back, and only the GPU
  overlaps them.
- **`r_renderOverlap 1`** brings back the original's overlap: a higher frame-rate ceiling when the CPU is the limit,
  at up to a frame more input latency. It's kept in `t6_enhanced.cfg` (P0023).
- **`com_frameTiming 1`** measures where each frame's time goes and writes it once a second to
  `t6_frame_timing.log` next to `t6_enhanced.dll` (the Store build has no console output): frames per second, and the
  average and maximum in milliseconds of the main thread's own work, its waits (for the render thread, the display
  and the worker jobs), and the render thread's frame (upload, back end, present) and idle time. `com_frameTiming 0`
  stops it. The setting is temporary. The log includes CPU frame interval percentiles and the most recent observed
  transition from loading to active play. That transition includes time spent waiting for the server.

### Reading a map load trace

Enable `com_frameTiming 1` before starting the map. Capture the same map, mode, API and configuration on each build.
Keep the first load separate from repeat loads. Include the report after play starts since the main thread may have
been blocked for longer than a second. Compare the loading-to-active durations and CPU interval p50, p95, p99 and
p99.9. These CPU measurements cannot establish input-to-display latency.

| Logged total | Coverage | Interpretation |
| --- | --- | --- |
| inflate | Enhanced zlib calls across streams | Elapsed ms, calls and output KiB include non-zone work. |
| asset retry | Zombies lookup entering the retry path | Includes event checks, yields and Gump handling through exit from the retry loop, even on an immediate exit. |
| pipeline creation | Vulkan and DX12 pipeline table misses | Includes failed creation attempts. Cache hits and DX11 are outside this counter. |

Worker times overlap. Sum each counter separately across the capture, allowing for events split across adjacent
reports. Empty counters are omitted. The Store stream reader in `src/database/db_stream_store.cpp` routes temporary,
virtual and physical data to native `DB_LoadXFileData`. Runtime blocks are initialized separately and delayed blocks
are queued. None of these counters measures raw disk read time or asset linking directly. Subtracting the worker
totals from wall time would misattribute the remainder.

### Weapon switch allocation audit

In the Store hand update (`src/cgame/cg_weapons_store.cpp`), the two allocator arguments to `XModelPrecache` both
point to `Hunk_AllocXModelPrecache`. The FastFile implementation in `src/xanim/xmodel_query_store.cpp` uses only
the model name and looks it up in the asset database. The hand update checks 15 held weapon slots plus the offhand.
It requests a DObj change when the hand pointer or held model index differs from the cached value.

A host test alternated two held weapons one million times with a fixed offhand, changed hands every 1000 iterations
and repeated each update once. The database returned stable model pointers and the DObj stand-in updated the cached
pointer and model index. The reconstructed functions made 2,000,000 lookups, 3000 rebuild requests and zero calls
to the supplied Hunk allocator. This isolates the callback path. The native rebuild, asset database and actual
inventory transitions were outside the test.

With `com_frameTiming 1` in Zombies, `PMem low/high KiB` reports the two occupied ends of the physical pool
once per report. These are point samples, so compare them at the same point in each rotation. The accompanying
`snapshot weapon changes` counts observed nonzero weapon index changes for the primary client. It skips holster
zeros, resets the baseline on invalid snapshots or leaving play, and can miss switches between snapshots.
The first weapon establishes a baseline. A change can also come from a pickup or a respawn.

For a native retention test, warm both weapons first. Compare idle, alternating those weapons, and changing hands
on the same map. Record live client DObjs, animation trees and Hunk positions at each batch boundary and after map
teardown. Check model replacement and disconnect cleanup separately. The FastFile animation lookup also ignores
its allocator, but animation creation can copy a debug name into the script debug Hunk. Attribute that growth to
a call site before changing ownership. The Zombies physical memory pool and process working set alone cannot
identify a Hunk leak.

**P0008, an idle render thread:**
- Between frames the render thread waits for its next piece of work instead of spinning on a core with `Sleep(0)`
  (B0024), leaving that CPU time to the main and worker threads that build the next frame. Work still starts within
  a millisecond of when the original would have started it.

**P0007, input read when the display has room:**
- The frame waits on the swap chain's frame-latency object (maximum latency 1) after the server frame and before the
  client reads its keys (the second event loop) and mouse (at draw time). So when the GPU or the display is the
  limit, the frame's input is read just before it can be shown, instead of up to a frame or more early while the
  previous frames queue. The render thread counts its presents and the main thread waits once per present; frames
  that aren't presented aren't waited for, and a wait that times out (two refresh periods, 50 ms to 1 s) is
  recovered from on the next frame.
- With v-sync off and no frame cap, the GPU's own pace now decides the frame rate instead of a queue of frames.
- Not in exclusive fullscreen (`r_fullscreen 1`), which keeps the original's swap chain: Direct3D 11 can't make a
  swap chain with a frame-latency object fullscreen, so DXGI refused the switch and the game kept minimizing its window
  (it minimizes whenever `r_fullscreen` is 1 and the swap chain isn't fullscreen); and a flip-model swap chain in
  exclusive fullscreen was shown unscaled in a corner of the new display mode, where the original's blit model
  stretches it. Changing `r_fullscreen` restarts the renderer, so each swap chain is made for one of the two. P0005's
  latency of one frame still applies there; windowed and borderless keep the flip model and the wait.

**P0006, frame rate cap:**
- **Exact caps.** The original capped the frame rate in whole milliseconds (1000 / `com_maxfps`, rounded down): 144
  ran at 166 fps, 165 at 166, 240 at 250, 360 at 333 (B0026). Now frames start exactly 1 / `com_maxfps` seconds
  apart on the performance counter, so the cap is the number you set. A server's `sv_clientFpsLimit` still caps it.
- **Precise, cheap waiting.** The wait sleeps on a high-resolution timer and spins only the last half millisecond, so
  a frame starts within microseconds of its time; the original polled with `Sleep(1)` and woke up to a millisecond or
  more late.
- **No catch-up bursts.** A frame that runs more than a frame late starts the cadence again from now.
- **Experimental extra frames.** Set `com_submillisecondFrames 1` and `com_maxfps 0` or a cap above 1000.
  Leave `r_renderOverlap 0` for late input. With `com_busyWait 0` the limiter uses the hybrid wait when capped.
  Uncapped there is no deadline to sleep or spin towards. The renderer and display waits still apply.
  By default the game waits for a whole millisecond to pass. The opt-in path can draw again within that
  millisecond without advancing the server or inserting a zero into the frame history. MP and Zombies require
  active play with fixed movement outside migration and demo playback. Campaign requires an active local game
  with a ready renderer outside remote updates. It calls the native client with zero elapsed time.
  A simulated clock verified call ordering and cadence. Native campaign input, gameplay and presentation above
  1000 FPS still need a Windows run.

Menus keep the normal cursor. Turn limits in vehicles and on turrets, aim assist's melee lunge and everything else
are the original's.

Limits:
- Absolute-position devices (pen tablets, and mice inside remote desktop or some virtual machines) send positions,
  not movement, and are ignored.
- If Windows refuses raw input (it practically never does), the game stops at its first mouse read with an error that
  names the Windows error code. There is no fallback to the cursor: remove the two DLLs to play without raw input.

## The campaign

P0173 uses `t6_enhanced_sp.dll`. Campaign shares the AVX2 requirement and startup check with Multiplayer and Zombies.
The new DX11 and DX12 paths need Windows gameplay validation. Campaign retains the Vulkan renderer and its
display modes, raw mouse input with `m_sens` (P0002, P0003), the precise frame cap and the input latency work (P0006, P0007,
P0009), the settings menu's rows (P0024) with the late latch (P0165) and low latency modes (P0166). Its settings are in
`t6_enhanced_sp.cfg`, its logs `t6_enhanced_sp.log`, `t6_frame_timing_sp.log` and either `t6_vulkan_sp.log` or `t6_d3d12_sp.log` for the explicit renderers.

- **How it is built.** The files are the ones multiplayer uses. A replacement goes in when the campaign's function is the same
  code as multiplayer's, or when it was read against the campaign's (`reviewed` in `enhanced/t6sp_msstore.tsv`); the build
  stops at any other. `enhanced/campaign/` has the functions whose campaign version is its own: the frame, the screen, the
  mouse and dvar registration. `skip` lists the files left out, and why.
- **Field of view.** Field of View Scale starts at 1, not 1.6: the missions' scenes are framed for the original view. Late latch
  turns only the player's own view, so it is off in cutscenes.
- **Not in it:** the developer console, and the weapon view and movement changes.

## Voice chat leaves your microphone alone (P0001)

The original sets every Windows recording device's level to `winvoice_mic_reclevel` (100% by default) and its mute
to `winvoice_mic_mute` when voice starts, re-applies the level when the dvar changes, and puts the old settings back
only on a clean shutdown: after a crash the microphone stays at 100%. The enhanced build never touches the devices.
In the Store build the device code is inlined into its callers, which only act on the lines
`Mixer_InitWaveInLineInfo` (`14049F270`) saved, so the patch is that function saving none. Consequence:
`winvoice_mic_mute` mutes nothing there for now; the mute moves into the game's own voice capture once that is
reconstructed (`records/bugs.tsv` B0029).

## Installing

1. Build: `python3 tools/build_runtime.py` (needs the pinned `t6mp_msstore` exe, like the tests). It writes
   `build/t6mp_msstore/runtime/XINPUT1_4.dll`, `t6_enhanced.dll` and `AGENCYB.TTF`. CI builds the same three files as the
   `enhanced-runtime` artifact.
2. Copy all three into a complete Store 1.1.8.0 installation, next to `t6mp.exe`. The English multiplayer menu
   uses `localization_en.txt`, the startup fastfiles, `zone/all/base.ipak` for the artwork, and
   `zone/english/en_base.ipak` for the menu text.
3. Start multiplayer as usual. `t6_enhanced.log` appears next to the DLLs and should end with
   `enhanced build active`.

For the Campaign package with the selector, build with `python3 tools/build_runtime.py --build t6sp_msstore --all-renderers`.
Copy the DLLs, font and XeLL license from `build/t6sp_msstore/runtime-all/` next to `t6sp.exe`.
For DX12 alone use `--d3d12` and `runtime-d3d12/`. Omitting renderer flags builds DX11 in `runtime/`.

`python3 tools/build_runtime.py --build t6sp_msstore --vulkan` writes `XINPUT1_4.dll`, `t6_enhanced_sp.dll` and
`AGENCYB.TTF` to `build/t6sp_msstore/runtime-vulkan/`. Copy them next to `t6sp.exe`; its log is `t6_enhanced_sp.log`. The
loader is the same file for all three modes, so keep the newest.

To remove it, delete `XINPUT1_4.dll`, `t6_enhanced.dll` and `AGENCYB.TTF` (and the log, and `t6_enhanced.cfg` if you don't want its
settings back later).

## Opening Custom Games locally

The `--custom-games` shortcut applies to multiplayer. Zombies uses the native menu with the local
Demonware service described below (both always use it).

With the two DLLs in a complete Store multiplayer installation, launch from the game folder:

```powershell
.\t6mp.exe --custom-games
```

The DLL opens the game's **Custom Games** lobby and creates a local private party for the first controller.
Use the lobby's **Setup Game** and **Start Match** controls. After a match the game comes back to this lobby and
the next one can be started (P0196, P0197). The game initializes its default stats for a new
offline profile so the class selection screen can read weapon and loadout data.

## How it gets in

- **The loader** (`runtime/loader`) is `XINPUT1_4.dll`. Both executables import XInput by ordinal (2, 3, 4), and Windows
  looks in the game folder first. The loader passes every XInput call to the system's `xinput1_4.dll`, so
  controllers work as before.
- **Executable detection.** The loader uses the PE timestamp and image size to select the matching enhanced DLL
  and read its `t6_redirects` table. An unsupported executable named `t6mp.exe` or `t6zm.exe` stops during loading.
  In `t6sp.exe` without `t6_enhanced_sp.dll` beside it, and in other applications, the loader only forwards XInput to the
  system, so installing just the multiplayer and Zombies files leaves the campaign as it was.
- **Startup checks.** The loader checks the table's executable identity, length, and every function's original bytes
  before writing the 14-byte jumps. MP and Zombies exit with a DLL initialization error if the enhanced DLL is
  missing, incompatible, or any jump fails to install. Details go to the debugger and, when available,
  `t6_enhanced.log` or `t6_enhanced_zm.log` next to the DLLs. Install the updated proxy with its matching enhanced DLL.
- **The DLL calls the exe's own code** (`tools/runtime_link.py`). A function the Store build identifies runs the
  exe's copy, not the reconstruction's. The DLL's own code is only the replacements and what the Store build
  inlines into the functions they replace, which is verified through those functions.

Checks before anything ships (the build fails otherwise):
- **Patch sites:** each replaced function is at least 14 bytes long (`.pdata`), and no branch in the exe lands in
  its first 14 bytes.
- **No traps:** nothing reachable from a replacement is something the Store build doesn't identify yet. That would
  crash in the game rather than fail a test. This follows calls, jumps, and references to functions such as the
  input thread's window procedure. A function that reaches a thread-local the build doesn't identify counts as a trap too:
  such an access has no stand-in that fails (it reads or writes the TLS block at whatever offset the stand-in got),
  and it once let the Zombies Vulkan build write past its TLS block from WebM_FrameAllAutoFrames.
- **The package:** `tools/build_runtime.py` checks the pinned executable, the loader's XInput ordinals, and each
  table entry's address, bytes and target.
- **Behaviour:** `tests/enhanced/test_mouse.py` covers each change against the original Store functions, and runs
  the exe's own patched entry points in the emulator.

What isn't covered: the loader and the input thread's Windows calls (thread, message window, raw input
registration) run only on Windows. Their logic around those calls (the window procedure, the counters) is tested
in the emulator.

## Offline service patches

The pinned Store multiplayer build applies the offline patches through the regular function redirect table.
The faithful implementations in `src/` run against the original in
`tests/differential/test_vendor_services.py` and `tests/differential/test_vendor_transport.py`.
The matching overrides in `enhanced/` run when the two DLLs are installed.

| Store address | Function | Enhanced behavior |
|---|---|---|
| `140787868` | `GdkLoadRuntime` | Resolves the GDK loader entry points from `t6_enhanced.dll`. The local exports return unavailable for Xbox service interfaces and discard GDK error reports. |
| `140788004` | `GdkSavePath` | Uses `save` in the game's folder (beside the exe), so nothing is written outside it. Local GDK initialization creates the directory and publishes it before the filesystem starts. |
| `1407D0990` | `BdGetHostByName` | Resolves only the Demonware auth and lobby hosts, to loopback, starting the local Demonware service, and the first STUN host to the online server when there is one (P0168); every other name gets no address. |
| `1407D0DA0` | `BdSendTo` | Returns the original wrapper's network-failure result for Demonware datagrams, unless an online server is set (P0167): then they go to the other players. Ordinary engine UDP calls still go to Winsock. |
| `14049BD40` | `Sys_ReportUnhandledException` | Keeps the local fatal error and omits the call to Windows `ReportFault`. |
| `1404740C0` | `Sys_ProbeTimeServer` | Returns an unsuccessful time probe before opening a socket. |
| `140871040` | `BdConnectStream` | Opens only the loopback lobby stream (to the local service's own port); anything else gets the network-failure result. |
| `140491220` | `WinInetOpenConnection` | Returns no connection without reserving a request slot. |
| `140874870` | `BdBeginWinHttpRequest` | Completes the Demonware HTTP request with the standard connection-failure result. |
| `14088A0D0` | `XCurlAddRequest` | Maps the curl error and releases the incoming request. |
| `14088C600` | `WinHttpInitializeRequest` | Returns the standard connection-failure result before opening the request. |

The loader applies the redirects at the function entries above. The process keeps its original import table.
The differential tests model OS and library calls. XCurl's exceptional unwind paths still need verification.

The enhanced renderer uses standard Direct3D 11 and single-sample render targets if an adapter reports
NVIDIA but its NVAPI library or entry point is unavailable. A Wine smoke test with the startup assets from
R2 `bo2/DUMP/` displayed the multiplayer main menu and opened Options via keyboard with outbound connections
restricted. Omitting the English image archive left the menu labels invisible even when the background
artwork was present. Selecting Online still opens the game's online-service connection screen.

## Faithful service reconstruction

The Store client now has faithful source for GDK initialization, interface lookup and shutdown, XUser
add/result/duplicate/close and account-ID lookup, plus XThreading queue creation, dispatch, submission and close. The XUser and
XThreading wrappers preserve the shipped interface IDs, vtable slots, result propagation, and interface
release calls. That provides the contracts a local provider will need to implement.

Demonware's HTTP send and response completion paths preserve request handles, timeout and header setup,
body byte counts, status transitions, completion signals and reference release. The XCurl queue callback
preserves cancellation and propagation of transport failure to active requests. The first remote-task
reply path now covers byte-buffer reads, transaction IDs, reply attachment, pending queue removal and
reference ownership. The lobby service connect entry now covers the cached authentication record,
connection replacement and the ownership transfers into the connection constructor.
`tests/differential/test_service_lifecycle.py` compares those behaviors against the
pinned executable using modeled system calls and interface objects.

These functions are tracked as faithful reconstructions in `records/functions.tsv`. The standalone
service uses the Store client's native auth response parser and lobby connection.

## Calls between the exe and the DLL (B0178, B0180)

The exe is built with link-time code generation, so its functions rely on more than the x64 calling convention where
they know both sides of a call. The build covers the two cases that ended the game in a match:

- **Registers a caller keeps.** A caller may leave a value in a volatile register across a call to a function that
  doesn't touch it. `tools/recon/call_registers.py` finds each replacement with such a caller, and its redirect goes to
  an entry that saves those registers. The build stops when a new one appears.
- **Narrow arguments.** The exe's functions use the whole 32-bit register of a bool, char or short. The DLL's thunks into
  the exe widen them, on the stack too (`narrow_arguments` and `widen_asm` in tools/runtime_link.py).

## Unlock everything (P0134)

`/unlockall` in the console (multiplayer, once Online has loaded your stats) unlocks everything that is earned: top
prestige and level, every weapon, perk and scorestreak, all attachments with the weapons at their top level, every
camo, reticle, emblem and calling card, and all ten classes. Nothing in the game is unlocked by a flag: each lock
compares a stat with a table. So the command raises the stats to what the game's own rank, gun level and challenge
tables ask, through the game's own DDL calls, spends prestige tokens 1 to 5 on the extra class slots, and has the game
save the profile. It only raises stats, but it can't be undone: copy `save\demonware\mpstatsCompressed` first to keep
the old profile. The Personalization Pack's camos, cards and class sets don't need it (Store items, below).

## DLC from the game folder

**P0019.** The Store build enables a DLC pack only when the Store says the Season Pass is owned
(XStoreQueryAssociatedProductsAsync) and installed (XPackageEnumeratePackages); its content start-up
(Store MP 1406F5800) asks both before it sets up any pack. The enhanced build answers both from the game's folder,
through the game's own callbacks: the Season Pass when `zone\all\seasonpass.ipak` is there, the Personalization Pack
always (it has no files of its own; its items are in the base game).

To install the Season Pass, copy its `Content\zone\` and `Content\sound\` into the game's folder (where its package
layout puts them). Leave the top of its `Content\` (`MicrosoftGame.config`, `appxmanifest.xml`, `resources.pri`, the
logos, `gamelaunchhelper.exe`) alone: those are the DLC package's own identity. The game's loaders look in a mounted
DLC folder first and fall back to the game's own folders, so the merged files are found without a mount.

## The unreleased Zombies maps

**P0150 to P0158.** The enhanced Zombies build offers the nine maps of the never released fifth map pack when the player
has put their files in the game's folder. The repo has no map files. All nine have been played in the real
game under Wine, by a test script compiled into scratch copies of the maps: every door opened, the power on, each perk
machine used, three draws from the box, a weapon through the Pack-a-Punch where there is one, every weapon of the map
and its upgrade given, then the rounds (to between 6 and 18), with each map's own enemies: hellhounds, nova crawlers,
the Pentagon thief, space monkeys, the shrieker and napalm zombies, the astronaut. Moon's teleporter was taken. Five from
Custom Games and Shangri-La from Solo Play were started in the menus. Town, an official map, plays as before.

The files come from the community PC port ("Zombies Declassified", Beta 2), converted once:

    python tools/assets/zombies_dlc5.py <game folder> <port folder> [zm_prototype ...]

- **The pack.** The game's own start-up loads `<pack>_load_zm` for every pack the player owns. The exe still has DLC 5
  in that list, with its flag (0x100) and name, but never registers it. P0150 registers it when
  `zone\all\dlc5_load_zm.ff` is there. That file is the port's `mod_load.ff`: the map table with all nine maps, their
  start locations, names, loading screens and map pictures. The converter gives its list of image files the zone's
  new name, since the game looks the list up by that. The game loads the packs only once the map menu has been opened,
  after it has made its list of maps, so P0150 has this one loaded and the maps listed as soon as the menus are there.
- **What Steam has elsewhere.** The maps expect a few assets in the zones that are always loaded. On Steam `common_zm`
  has them; the Store's has them in TranZit's zones. Without them every light ray, flare and zombie's eye was plain
  white. The converter copies them from the player's `zm_transit.ff` and `so_zclassic_zm_transit.ff` into the pack
  (tools/assets/store_assets.py): one set of effect shaders, two images, three materials and an effect.
- **Which file counts.** `patch_zm` (rank 0x41) is above a pack's zone (0x36) and a map (0x39) when both have something
  of the same name (B0208), so the menus would go on showing its tables. P0152 puts this pack's zone, and a map of the
  nine while it is loaded, above it. Where the pack has a script that `patch_zm` has too, the converter keeps
  `patch_zm`'s in the pack, so official maps run on their own scripts, and puts the port's in the nine maps.
- **Missing weapons.** Each map lacks one to four of the second weapons its attachments name, and the original ends
  the game over one (B0209). P0153 leaves such an attachment without its second weapon.
- **Memory.** The game has 512 MB for all of a map's data (B0210), and Shi No Numa, Shangri-La and Moon need more.
  P0154 makes it 1 GB.
- **Start locations.** The game has room for 16 and its own table fills them (B0212); with the nine maps there are 20.
  It also reads the tables before the packs are loaded (B0213). P0151 has the menus read the table itself.
- **Solo Play and Public Match.** The local service's playlists have the nine maps in both, shown only with the pack
  (`dlc 7`), and P0156 tells the game which pack they need (B0216). Each list has its own entry for a start location,
  37 in all, and the original has room for 32 (B0215). P0158 makes it 64: when the game opens the playlist file, the
  maps' array moves into the start of the rules' text behind it, and the start locations go on where it was. A Public Match on
  one of the nine looks for others for 45 seconds and then starts, with one player too: without an online server
  (P0167) there are no other sessions to find. In the Wine run one on Shi No Numa searched, started and was played.
- **The scoreboard** shows each map's own picture, from the pack (P0155, B0214).
- **A hang.** Starting a map in the second between the menus' start and the pack's could stop the game for good, with
  the render thread waiting for an asset that was never coming and the main thread for the render thread (B0211).
  P0157 ends that wait.
- **The maps.** A map the exe's built-in list (140911060) does not have counts as one of the base game's, so nothing
  refuses to start it (1401B5DC0). Zones a map does not come with (`so_zclassic_<map>`, `faction_<name>_zm`) are
  skipped, as the game does for any that is not there.
- **The port's scripts.** 72 loose scripts fix and add to the maps, and Plutonium compiles and starts them for the
  port. Here they are compiled beforehand (docs/assets/gsc.md) and put into each map's zone, with one more script that
  starts them, which the map's own script includes. The game finds, links and runs them as it does its own. Where they
  replace a function of `patch_zm` (`_zm_weapons`, on two maps), the map has a changed copy of that script,
  which with P0152 is used while the map is loaded and at no other time. One difference: a
  script's `main` runs after the map's here, before it in the port. Theirs replace functions, which is already done by
  then, and set a dvar.
- **Sound.** The banks' checksums are those the zones ask for. Recordings of all nine were matched against the banks:
  each loading screen's song plays, and the maps' own music, ambience and voices.
- **Known gaps, the port's own:** the scope of the Colt on Nacht der Untoten and Five, and effects a few scripts ask for
  that no zone has.
- **Not tested:** the maps' Easter eggs, most traps, and more than one player beyond a match's first rounds.
- **Not used:** the port's two loose menu scripts (`mainlobby.lua`, `scoreboard.lua`). The port's own map
  selection script is not used either: `patch_ui_zm`, where the original is, outranks a pack's zone, and P0151 does
  what it changed.

## More than four in Zombies

**P0185 to P0188.** In Public Match each map has a second entry, "TranZit, 8 Players" and so on: one team of up to
eight. The normal entries stay at four. Mob of the Dead and Origins have no such entry; their scripts count to four in
more places and have not been checked. Everyone needs a build with these patches and the online server (P0167): a
search only finds players on the same playlist and the same version of the playlist file, so older builds never end up
in such a match.

- **What limited it.** Not the exe: Grief is eight players, and the server, the snapshots and the lobby have room for 18
  in both games. `party_maxplayers` comes from the playlist. A script every map runs (`_zm.gsc`) ends the match when a fifth
  player spawns; P0185 makes its 4 the number the match has room for, in the compiled script as the game looks it up,
  and 4 again for the next match of four (B0405).
- **Starting places.** The maps have four. The fifth player and the others would start inside the first; P0186 puts a player
  who starts where another stands on the nearest free floor around (B0406).
- **Scores.** The HUD's list had four rows, and stopped changing with a fifth score. It has eight now, and the
  scoreboard's rows the same eight colors (P0187, B0407).
- **Kino der Toten, Der Riese and Ascension** put everyone on one of four places in their teleporters and in the lander
  the players arrive in. A fifth player stopped those scripts, on Kino with everyone held in the teleporter. P0188 gives the
  maps four more places next to their own, and the scripts count to eight (B0408).
- **What follows by itself:** the zombies of a round grow with each player as from one to four (the game's own formula), but never
  more than 24 are alive at a time. Characters go round, so each appears twice.
- **Tested** under Wine: Shi No Numa in Public Match through the online server, with three real clients behind
  routers of their own and five of the game's own test clients (which stand still): eight started in eight places, all
  eight scores were on every client, two of the clients fought into round 2, and when one left (its process was stopped) the others
  played on with seven. With two real clients and six test clients: downs, deaths, Game Over, and back to the lobby
  together. With one client and seven test clients in a match started from the console: all eight came down in Ascension's lander, and went
  through Der Riese's teleporter and through Kino's, by way of the projection room, back to the theater, each to a place of
  their own (a test script started the teleporters).
- **Not tested:** more than three real players, late rounds, the official maps with more than four (TranZit's bus and
  buildables above all), Easter eggs, the box and perks with eight.

## Local Demonware service

The enhanced build runs Demonware itself, inside `t6_enhanced.dll` (`t6_enhanced_zm.dll` for Zombies): there is no
launch option and no separate program. The first lookup of a Demonware host starts it.

- **The account** (`enhanced/demonware/local_account.cpp`) is the player's identity on the service: its user ID is
  the auth ticket's and the XUID the client names its files by. The service makes it the first time, with a user ID
  shaped like an Xbox online XUID (`0x0009` and 48 random bits, so anything that checks a XUID's kind takes it for an
  ordinary online user), and keeps it in `<save folder>\demonware-account` ("T6AC", version 1, the user ID), beside
  the profile's folder where no file name the client gives can reach. The name is not part of it: it is the `name`
  setting (P0025), read from controller 0's live user record. There is never an Xbox user, so the enhanced runtime
  initialisation (InitializeApiImpl, once the save path is known) sets the client's XUID, `s_gdkUserXuid`, from the
  account (P0135; the Store stores it only in its Xbox sign-in completion, B0172). The account loads before the game
  has started Winsock, so the service's setup (its lock, CNG, the folders) comes apart from the lobby, which still
  starts on the first lookup. An online server takes this account as it is and binds it to a key (P0180,
  [online-server.md](online-server.md), "Accounts").
- **Auth** is answered in process. The native auth pump gets a WinHTTP response object as before, filled with the
  service's Store auth reply: a client ticket the original parser reads (title, the account's user ID, the player's
  name, a fresh session key) and a server ticket the lobby accepts once, within a minute, for that title.
- **The lobby** listens on a loopback TCP port the system picks (so nothing else using 3074, such as Xbox
  networking, can get in the way); the game still connects to 3074 and `BdConnectStream` sends it to the service. One
  thread per connection: the protocol's hello and
  ticket frame, then Triple DES CBC task frames (CNG, with the client's own Tiger-based IV,
  `bdCryptoUtils::calculateInitialVector`) checked with a truncated HMAC-SHA1, one reply per task, in order. The
  connection stays open through map loads; an empty frame is a keepalive.
- **Tasks:** local time, synthetic region data, rich presence for the one local profile, empty league teams and
  members, the startup console report (acknowledged and discarded), `BD_SERVICE_NOT_AVAILABLE` for the bandwidth test
  and anything else, `BD_NO_FILE` for missing files.
- **The profile's files** (user storage upload and get) are saved in the game's folder, under `save\demonware\`,
  one file each, written whole through a temporary file, so the profile survives a restart. Up to 128 files a session.
  After an upload's blob the client writes either a typed owner or its closing zero byte and the cipher padding (up to
  eight bytes in all); the service once took at most seven, and rejected every upload whose padding was seven bytes
  (`mpClassSets`, 932 bytes, was one: the class sets were never saved, and the game logged `WRITE FAIL:mpClassSets`
  through the event log). The client reads its own files with owner 0 (its file
  operations set `m_ownerID` to 0; only another player's files are read by user ID), so the service serves the
  player's files to owner 0 and to the account's user ID, and to no other. While it refused 0, all the startup reads
  answered `BD_NO_FILE`: the game made a fresh profile and wrote it over the saved one at every start.
- **Fileshare** (Theater's films, screenshots, custom games, emblems): the client lists a player's files with content
  streaming (0x32/0E listFilesByOwners, through LiveFileshare_UpdateSlots, and only for a non-zero XUID), its votes
  with bdVoteRank getVoteHistory (0x37/03), and the MOTD's images with listAllPublisherFiles (0x32/03). The menus
  built on them (Theater's Select Film, COD TV, a player's
  channel, the emblem and custom game browsers) find their folders in the COD TV tree: `codtv-mp.json` /
  `codtv-zm.json` in the online WAD (`enhanced/demonware/local_codtv.cpp`, parsed by 1403EDE00), and without it
  `Engine.GetCodtvRoot` found nothing and every one closed with "An error occured while accessing the File Manager".
  The tree is version 7, items of `ref`, `name`, `type` (folder, dwfolder, videofolder, custombutton) and by type
  `content`, `filters` or `action`; a dwfolder's filters say where the files are (user, pooled), what they are
  (films, clips, screenshots, customgames, emblems), whose (all, self, otherplayer, friends) and an order. The
  generated tree has a root for each ref the menus open (recents, community, playerchannel, customgames, emblems,
  combatrecord, leagueidentity), each a folder of user-storage dwfolders. The recents tree starts with the pooled
  films the local player was in (Recent Games), then My Films and My Clips.
  The local player's own files are kept (`enhanced/demonware/local_fileshare.cpp`), under `save\demonware\fileshare\`:
  an `index` of up to 128 records (slot, name, category, size, times, the client's metadata blob up to 512 bytes,
  up to 60 tag pairs, the summary's size) and `file<slot>` / `summary<slot>`. A file's ID is `0x5436460000000000`
  plus its slot. Saving goes preUpload (0x32/05: name, slot, size, category, a 32-byte hash, a string), which answers
  the URL to put the file to; the PUT; then postUpload (0x32/06: name, slot, the URL's server type and index, size,
  category, metadata, tags, a string), which records it and answers its ID. listFilesByOwners lists the local
  player's files (anyone else has none), filtered by category (0 is any) with its offset and count;
  getFileMetaDataByID, preDownload (0x32/09) and preDownloadSummary (0x32/13) answer a file's metadata and its URL;
  preDelete (0x32/08) the URL to delete it; preUploadSummary and postUploadSummary (0x32/11, 0x32/12) a film's
  summary. An unknown file is `BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE` (2000), a full index
  `BD_CONTENTSTREAMING_NUM_FILES_EXCEEDED` (2002). The publisher's files are the message of the day's image
  (below); votes are still none.
  The files themselves move over HTTPS to those URLs (`https://fileshare.demonware.local/put/<slot>`, `get/`,
  `delete/`, `summary-put/`, `summary-get/`, and `publisher/<n>` for the publisher's), and the Store client's HTTP never reached the network: its WinHTTP
  worker (140877550) first asks XNetworkingQuerySecurityInformationForUrlUtf16Async about the URL and only starts the
  request (140874870) in that query's callback, which without GDK networking never comes. P0130 replaces
  bdHTTPRequest::start (`BdStartHttpRequest`, `enhanced/demonware/bd_http_request.cpp`): it builds the same response
  object and answers the service's URLs in process (a PUT of the size preUpload was told, 200; a GET, the file; a
  DELETE, the record and its files gone; anything else of ours 404), and fails the rest as a connection error, as
  before. The client lists a player's files only for a non-zero XUID, which the Store has only from an Xbox sign-in;
  with the GDK blocked it stayed 0 and every listing was skipped (B0172); P0135 sets it from the account. In the Wine run Custom Games' Save said "The custom
  game was saved successfully", its slots showed 1 / 5, the File Manager listed and deleted it, and Change Game
  Mode > Saved loaded it back with its rules. Author and Saved by
  show the player's name: the game replaced the name saved in the file with an Xbox Live lookup's empty answer (B0233,
  P0136).
- **Rendered videos** (Theater's Render Video, P0138 and P0139). The client plays the film once as it loads, then again
  at a fixed step of 1/30 s a frame while its own encoder makes a 1280 x 720 VP8 WebM (`webm_render_*`, 3 Mbit/s) with
  16 kHz mono sound. It streams that to one of the fileshare's three video slots (category 0x8000, 0x8001 in Zombies),
  then has bdYouTube publish it (0x21/04 uploadVideo). Here publishing moves it to `save\videos\` as
  `<title> <date> <time>.webm` and frees the slot, and the message at the end names the folder (`t6_videosFolder`). The
  game's file says nowhere how long it is, so a Duration is added. The menu offers Render Video when the player's
  `uploadBandWidth` stat is high enough; that stat came from a test against Demonware's servers, so the menu script
  offers it always. The longest video is `demoRenderDuration` (121 s, about 50 MB). While it renders the screen keeps
  the loading picture: the frames go to the encoder only. The capture runs on its own thread (P0138, B0235); as a job
  it hung the game on a PC with one or two processors. A stretch of a clip that was recorded with the film paused plays
  one recorded frame for each rendered one, so its length follows the frame rate it was recorded at, as in the original.
- **Films of matches** (pooled storage, 0x3A bdPooledStorage; the same file): Theater's Recent Games. A ranked match
  is recorded as it is played. preUpload (0x3A/05: name, category, tags, a cluster) answers a URL (`pool-put/<n>`) as
  the match starts; the film goes to it through the client's upload callback, piece by piece, until the match ends;
  then postUpload (0x3A/06: file ID, server type and index, size) and the summary with the film's metadata and tags
  (0x3A/11, 0x3A/12). They are kept beside the player's files (`film<n>`, `filmsummary<n>`, `filmindex`; IDs
  `0x5436464600000000` plus the number), the newest 50 of them. A film the client gives up is not kept. `StreamUpload`
  and `StreamDownload` (`local_service_win32.cpp`) stand in for the client's HTTP worker on a thread of their own; the
  downloads take the `Range` header, since Theater reads a film in parts as it plays it.
  - *Finding them:* bdTags search (0x34/05: 1 for user storage or 2 for pooled, an offset, a count, newest first, tag
    pairs) answers file IDs. A player's ID is asked for under three tags (winner 4, loser 8, player 9), of which one is
    enough; every other tag has to match.
  - Emblems: *Create* in the emblem browser is the way into the editor (a `custombutton` of the COD TV tree, action
    `newemblem`). *Save and Apply to Playercard* uploads the emblem as a file and into the public profile; *Apply*,
    *Create a Copy* and *Delete* work on the saved ones.
  - *Save* (Recent Games to My Films) copies on the server: preCopy (0x32/0F: file ID, slot) answers, for the film and
    for its summary, a bdURL to copy from, the URL to copy to and the size; the client sends an HTTP COPY with a
    `Destination` header for each, then postCopy (0x32/10: name, slot, server type and index, size, category, the
    summary's size, metadata, tags, whether it came from another file and which).
  - *Upload Edited Film* (clips, a highlight reel) goes to a slot of the player's through 0x32/05 with size 0, streamed
    the same way. The slot's file before stays until the new one is whole.
  - *Checked in the Wine run:* a Combat Training match was recorded and listed with its map, mode, date and length,
    played with every control, and saved to My Films; a clip of it was recorded, saved, listed in My Clips and played;
    Create Highlight Reel found the match's kill and made a clip of it; a screenshot was taken (2560x1440, P0133) and
    saved. In Zombies the TranZit matches played were listed under Recent Games and one played to its end.
- **Probation:** leaving matches early locks a player out of public and league matches for a time
  (`probation_public_enabled`, `probation_league_enabled`). The playlist files' `settings` block turns both off: every
  match is the player's own.
- **Publisher files:** generated English bundles for multiplayer and Zombies (`online_tu17_mp_english.wad`,
  `online_tu17_zm_english.wad`: the playlists and synthetic league data). A folder named `publisher` beside
  the exe replaces them: its files are served by name (plain file names only, each fitting one lobby frame). The
  English Store client asked for `ffotd_tu17_mp_147.ff.00`, `online_tu17_mp_english.wad` and `largeheatmap.raw`
  during startup.
- **Player counts** (the menus' players online, per playlist and category) are Demonware groups: the client puts the
  player in numbered groups (LiveGroups: `online`, `live`, one per playlist, the local players and more, under 1024)
  and sends them with bdGroup setGroups (0x1C/1); the menus read getGroupCounts (0x1C/4), which the client only asks
  for after a setGroups has gone through, every `groupDownloadInterval`. Both are a typed uint32 array (tag 108,
  element type 8, size in bytes, count, the IDs). The service keeps the local player's groups and counts 1 for each
  of them, 0 for the rest. With an online server both go to it, and it counts everyone (P0183).
- **With an online server** (P0181) this service still answers for the player, from the save folder, and sends the
  server a copy of each file that changes. The server answers for others: public profiles, presence and the
  leaderboards.
- **Store items** (the Personalization Pack: 25 weapon packs with their camos and reticles, 5 calling card packs and
  the extra class sets, `mtx_storage`; mp/mtxitems.csv): the game marks all 31 owned from the pack's flag (P0019), but
  uses none while `tu8_mtx_enabled` is 0, its default. That dvar is one of the online settings (flag 0x20000), which
  the game refuses to change outside the playlist file's parse, so the generated playlist files begin with a `settings`
  block, `setdvar tu8_mtx_enabled 1`. In the Wine run Create a Class then had ten class sets of
  ten and the second DLC camo tab. Other online settings can be set the same way.
- **Playlists** (Public Match's list): the multiplayer bundle carries `enhanced/demonware/local_playlists.cpp`, in
  the grammar Playlist_ParsePlaylists reads (the Store's 14040B140, called only from LiveStorage_ProcessOnlineWAD):
  nine Standard and five Hardcore playlists of the base modes (Hardcore is `rule scr_hardcore 1`) and four Party
  ones (Gun Game, One in the Chamber, Sticks and Stones, Sharpshooter), each on the 14 launch maps and the 17 of the
  Season Pass and Nuketown 2025 (below). Two things the
  parser doesn't check decide whether the menu shows them: ui_mp/t6/menus/playlistselectionpopup.lua lists only the
  categories whose `filter` names the kind of match (`playermatch` for Public Match; the profile also keeps
  `playlist_leaguematch`, `playlist_wagermatch` and `playlist_solomatch`), and names and descriptions are shown as
  written (marked localized), so they are English text, not localize keys. The Combat Training category has five
  playlists against bots (Team Deathmatch, Domination, Kill Confirmed, Hardpoint, Free-For-All) that one player can
  start: `rule party_minplayers 1`, and `bot_friends`, `bot_enemies` and `bot_difficulty`, which the game's own scripts
  read for a ranked bot match (is_bot_ranked_match). In the Wine run a Team Deathmatch started alone, filled with bots
  and kept its stats.
  **Zombies** (`playlistsZm` in the same file) has Green Run, the launch map: TranZit at the Bus Depot, Survival at the
  Bus Depot, Farm and Town, Grief at the Farm and Town, and TranZit and Survival again for Solo. Here a
  supercategory is a map, a category a start location on it, and an entry has the location as a fourth column; the solo
  playlists set `rule party_minplayers 1`, without which their lobby waits at "Creating lobby..." for a second player.
  The menus show nothing usable without the file: Solo Play stopped at "UI Error 26466". In the Wine run Solo
  TranZit started, was played and ended with its scoreboard; Public Match searched, then waited for more players.
  **The Season Pass's maps** need the packs in the game folder (DLC from the game folder, above). In multiplayer they
  are in the same map list: the game passes over a map whose pack any player in the lobby lacks. In Zombies, Nuketown,
  Die Rise, Mob of the Dead, Buried and Origins (Solo too), Grief at the Cell Block and the Borough and Turned at the
  Diner and the Borough are on the globe when their pack is there and left out when it isn't (`dlc N`, N as in the last
  rows of zm/gametypestable.csv, and `hideifmissingdlc`). In the Wine run a Combat Training match was played on
  Nuketown 2025, and with no pack a list of Aftermath and Nuketown offered Aftermath only; the Zombies maps were tried as far as Mob of the
  Dead's lobby counting down (its files aren't in the test install).
  Choosing a playlist starts matchmaking (below).
- **Message of the day**: the bundles also carry `motd-mp-english.json` / `motd-zm-english.json`
  (`enhanced/demonware/local_motd.cpp`), which LiveStorage_ProcessOnlineWAD hands to MOTD_Parse (14040A860, the
  server's ui/ui_motd.cpp handlers): five header pairs (version 3, motdVersion, singleView, expiration, imageCategory),
  then `data`, each entry `vis` (a global Lua function the menus define, called with the controller:
  `MOTD_ShowDefaultMsg` or `MOTD_ShowTrialDLC1Msg`) and `motd` (title, message, image, action...), then optional
  `elite`. Numbers go through atoi, strings are taken as written, and an unknown key fails the file. ShouldShowMOTD
  shows it on entering Online while its motdVersion is above the profile's `motdVersionViewed` (single view) and
  before expiration; Accept records the version, so raise motdVersion when the text changes (ShouldShowMOTD,
  1406C91A0, compares the two; the popup opens as soon as the title screen is passed). The message's `image` is a
  publisher file's name: the menu (ui_mp/t6/menus/motd.lua) runs `motdGetImageDescriptors`, which lists the
  publisher files of the MOTD's imageCategory (listAllPublisherFiles, 0x32/03), looks the name up among them
  (Engine.GetMOTDImageFileID, 1406C9EE0, over the 0xA28-byte bdFileMetaData records at 142FF6FD8) and runs
  `addThumbnail <type> <file ID> 1`, whose download asks preDownloadPublisherFile (0x32/0A: the file ID and its
  128 KB buffer) for the URL and fetches it over HTTP. The thumbnail viewer decodes it with libpng and reads the
  rows as 8-bit RGBA without converting them (an RGB file came out sheared), into a square. The service's image,
  `motd_local`, is made in code (with an online server the message and its image are the server's, P0220:
  [online-server.md](online-server.md)) (`enhanced/demonware/local_motd_image.cpp`: a 256 x 256 RGBA PNG, about 37 KB, a
  wireframe globe in the menus' orange), or read from `motd_local.png` in the publisher folder. In the Wine run the
  popup showed it beside the message. A message with no image, or one the descriptors don't have, used to keep a
  loading spinner for good (B0166); its place now stays empty (P0162). In Zombies loading any such picture ended the game: the first one freed the default image's
  texture (B0231, P0137). The original's Zombies also showed a checkerboard in its place until the first match of a
  session: the material it is drawn with is in a zone the menus don't load (B0232). A copy of `ui_cursor`, the same
  material but for its picture, stands in now (P0160).
- **Matchmaking** (bdMatchMaking, 0x15): Find Match searches with findSessions (5), twice; the service finds no
  sessions, so the client hosts its own with createSession (1), whose reply is the session's 8-byte ID (a typed blob),
  then keeps it current with updateSession (2) and updateSessionPlayers (12) and searches again every few seconds;
  deleteSession (3) ends it. All but createSession are acknowledged. In the Wine run, Find Match opened a hosted
  Standard / Team Deathmatch lobby with its map vote and countdown, which stopped at "Waiting for 1 more player": the
  game's own minimum for the mode. With an online server (P0167, [online-server.md](online-server.md)) these tasks go
  to it instead, and players find and join each other's lobbies.
- **The globe** in the Online menu (UI_DrawPlaylistPopulation) is drawn only once `largeheatmap.raw` has arrived; with
  no file the client asked again after 2, 4, 8, 16 then every 30 seconds and the globe never showed. The service
  generates it: a zlib stream of a point count and 5-byte points (latitude and longitude in hundredths of a degree, a
  player count), which UI_GeneratePlaylistPopulationTextureInternal (`140405380`) bins onto the 1024 x 1024
  `playlistpop` image, shading each cell by its count's distance from the mean. The players online here are the local
  player, at the middle of the country Windows' region setting names (GetUserGeoID, GetGeoInfoW): one point between
  two empty ones, since the client never draws the first point after sorting and drops the one that comes with the end
  of the stream (B0108). `tests/demonware/test_local_service.py` checks the file against the client's drawing steps,
  and the exe's own function, run on it in the emulator, lights the one cell. A `largeheatmap.raw` in the `publisher`
  folder replaces it, like the other publisher files.

- **The upload speed** (P0161). The client runs Demonware's bandwidth test at sign-in (bdBandwidthTestClient) and, when
  it fails, takes its speed as -1. That is room to host two players, and ten updates a second to the others in a match
  it hosts. The service used to refuse the test (B0236). Packets sent to it would only time the loopback, so its answer
  asks for none and states 1.46 Mbit/s: enough to send 18 players twenty updates a second, and just under what turns on
  livestreaming, which has no service to stream to. The playlist files' settings switch the twenty updates on
  (`sv_rateBoostingEnabled`, off by default). The game goes back to ten while its frames run late or the players' data
  nears the speed. The host's own player gets every update either way. In a Wine match, with the host's player held to
  the others' rate (`sv_onlineHostSnapshotRateThrottled`) and the late-frame limit raised, the faster rate ran with
  this speed and stopped with -1.

If the lobby can't listen, the debugger output says so and the game's lobby connection fails as it would offline.

### What the client asks for

A loopback Wine run of the multiplayer client at the main menu, the services named from the server's
`bdRemoteTaskManager::initTaskBuffer` calls (service/task):

| Task | Function | Answer |
|---|---|---|
| 26/04 | anti-cheat console report | acknowledged |
| 12/01 | bandwidth test | no packets to send, then a stated speed, 1.46 Mbit/s |
| 0A/07 | bdStorage getPublisherFile (FFOTD, online WAD, heatmap) | the generated files; no FFOTD |
| 0A/06 | bdStorage listAllPublisherFiles (the online WAD's timestamp) | the file's entry, its time a checksum of its contents |
| 0F/02 | bdKeyArchive read (the player's best league) | none |
| 0A/03, 0A/01 | bdStorage getFile, uploadFile (`mpstatsCompressed`, `mpClassSets`, `mpdatabk0000`) | the profile's files |
| 51/02, 51/06, 51/08 | bdLeague team IDs, infos, members | none |
| 51/01 | bdLeague getTeamID (the player's solo team) | not available: the client keeps 0, no team |
| 0C/06 | bdTitleUtilities getServerTime | the time |
| 1B/03 | bdDML getUserHierarchicalData | "Local" |
| 1C/01, 1C/04 | bdGroup setGroups, getGroupCounts (the player counts) | the local player's groups, counted |
| 17/02, 17/01 | bdCounter getCounterTotals, incrementCounters | the totals, kept |
| 44/01 | bdRichPresence set | kept |
| 08/01, 08/03 | bdProfiles getPublicInfos, setPublicInfo (the player card: rank, kills, wins, emblem, Combat Record background) | the local player's; `BD_NO_PROFILE_INFO_EXISTS` until it is set, which makes the client start one |
| 21/02, 21/06 | bdYouTube isRegistered (every 10 to 20 s), getUserToken | yes, and a token that is only text |
| 21/04 | bdYouTube uploadVideo (Theater's Render Video, once the film is in its slot) | the video moves to `save\videos` |
| 1F/03 | bdTwitch isLinked (every 10 to 20 s) | no |
| 43/05 | bdEventLog recordEventsMixed | acknowledged |
| 04/01, 04/03, 04/04 | bdStats writeStats, readStatsByEntityID, readStatsByRank (board 60000) | the rows, kept; the boards' own (P0190) and the emblems' (60000) |
| 15/05 | bdMatchMaking findSessions (Find Match) | no sessions |
| 32/0E, 32/01 | bdContentStreaming listFilesByOwners, getFileMetaDataByID | the local player's files |
| 32/05, 32/06 | bdContentStreaming preUpload, postUpload (Custom Games' Save) | a URL, then the file's ID |
| 32/09, 32/08 | bdContentStreaming preDownload, preDelete | the file and its URL |
| 32/0F, 32/14, 32/10 | bdContentStreaming preCopy (of a match's film, of one of the player's files), postCopy (Theater's Save, an emblem's Create a Copy) | the URLs to copy from and to, then the file's ID |
| 3A/05, 3A/06 | bdPooledStorage preUpload, postUpload (a match's film) | a URL, then the film's ID |
| 3A/11, 3A/12 | bdPooledStorage preUploadSummary, postUploadSummary | a URL, then acknowledged |
| 3A/01, 3A/09, 3A/13 | bdPooledStorage getPooledMetaDataByID, preDownload, preDownloadSummary | the film or its summary, and its URL |
| 34/05 | bdTags searchByTags (Recent Games) | the matching films' IDs |
| 04/0B | bdStats readStatsByLeaderboardIDsAndEntityIDs (a file's likes and views) | the file's votes; no views |
| 32/03, 32/0A | bdContentStreaming listAllPublisherFiles, preDownloadPublisherFile (the MOTD's image) | the image and its URL |
| 37/01, 37/02, 37/03 | bdVoteRank submitRating, submitCategorizedRating, getVoteHistory (likes and dislikes) | the votes, kept |
| 15/01 | bdMatchMaking createSession (hosting) | a new session ID |
| 15/02, 15/0C, 15/03 | bdMatchMaking updateSession, updateSessionPlayers, deleteSession | acknowledged |

The public profile is what the player card in the Barracks' corner and the Combat Record show; multiplayer and Zombies
share one, kept as `publicprofile` with the fileshare's files, beside `leaderboards`, `votes` and `counters`.

### Startup timing

The Store build always waited 10 seconds before anything online (B0158): LiveStorage_ProcessOnlineWAD holds the online
WAD until content discovery is done (`tu11_waitOnContent`), for up to `tu11_waitOnContentTimeout` (10000 ms), and the
Store's Content_Init never marks discovery done. The stats read waits for the WAD, and the Online menu's "Connecting to
online services" for the stats. P0075 marks discovery done when the content enumeration ends (P0019's
XPackageEnumeratePackages, as the 360 client's Content_SetDiscovered): in the Wine run the first stats read came 1.5 s
after start instead of 11.4 s, and the Online menu opened as soon as it was selected.

The game's own multiplayer networking uses a loopback public address (the native address override) with UPnP off. With
an online server (P0167) the address is the one that server sees, and when the server answers over UDP too the game's
networking finds it out itself, with its NAT type, and connects to players behind routers (P0168).

`tests/demonware/test_local_service.py` builds the service's protocol core (`enhanced/demonware/local_service.cpp`)
for the host and replays `tests/demonware/parity_vectors.json`: 11 auth frames and 216 lobby frames on one
connection (`tests/demonware/vectors.py` makes them, deterministically) and the core's replies, byte for byte; plus
the checks of tickets, the publisher folder and the globe's heatmap. The core is the reference: after a deliberate
change to the protocol, `--write` records its new replies (review the diff). The file is the protocol's contract, for
any other implementation of the service to replay as well (the online server, which is to be written in Rust; the Go
service that came before this one was removed).

In a loopback-only Wine run, the multiplayer client authenticated the lobby, accepted the server-time
and region replies, and requested and uploaded local profile files. The generated publisher
bundle set the playlist and league readiness flags. The client reported `0x1BFF`, which includes
the required `0x1BEE`, then opened the native **Online** menu and entered **Custom Games**.
**Start Match** loaded Aftermath in Team Deathmatch, reached class selection, and spawned the
player while the original authenticated lobby connection stayed open. The match clock started,
and keyboard input moved the player after the countdown.

In the same test environment, the Zombies client authenticated the loopback lobby, uploaded new
profile files, and reached the native **Online** menu. **Custom Games** opened the map, mode,
and difficulty selectors with a default for the publisher's newest-leaderboards setting. With
Wine and DXVK, **Start Match** loaded Green Run's Town Survival, spawned the player in Round 1,
and accepted movement and fire input while the original loopback lobby connection stayed open.
Green Run requires its mode and map-section fastfiles from the Store installation. Town Survival
uses `so_zsurvival_zm_transit.ff`, which contains the four player character scripts.

The Store build uses Demonware service `0x44`, task 1 for rich presence updates and task 2 for
queries. Task 1 serializes a zero user-ID field followed by a presence blob. Task 2 sends the
requested user IDs and attaches a result array. An online server gets both (P0181), and fills the friends list, which
the original got from Xbox's social service and which was always empty here (P0182, `enhanced/live/live_friends.cpp`).
Xbox presence also has a separate `XblPresenceSetPresenceAsync` path at `14082E7D0`.
