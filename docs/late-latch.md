# Late latch: the newest mouse movement in the frame being drawn

**P0165**, in the Vulkan build. A frame reads the mouse when it starts, then takes a few milliseconds to be built, recorded
and queued before the GPU draws the scene. The late latch turns the frame's camera by what the mouse did in the meantime.
`r_lateLatch` (Settings, Graphics, "Late Latch"; kept in `t6_enhanced.cfg`):

| `r_lateLatch` | When the camera is turned |
|---|---|
| 0, Off | not at all: the camera is the frame's own |
| 1, CPU | by the render thread, as it submits the frame |
| 2, GPU (default) | by the GPU, when it reaches the frame's scene: also what the mouse did while the frame waited in the queue and while its shadow maps were drawn |

It changes what is drawn, never what is played. The mouse counts are read without being taken: the game's next frame takes
them in `CL_MouseMove` as always, turns the player's view by them and sends them in its command. A shot goes where the
command says, which is where the next frame looks.

## The arithmetic

The camera turns about the eye, so a point's new clip-space position is its old one times one matrix, whichever world or
view-projection matrix the old one came from. `enhanced/include/enhanced/camera_latch.h` makes that matrix, and its inverse, from the
two angles (yaw about the world's up, pitch about the view's right, stopped at the game's 85 degrees), the world's up in
view space and the projection's two scales.

The shaders themselves aren't told. The game's constant buffers have one layout for every shader, so the matrices that
end in clip space are always in the same places: `projectionMatrix` (cb0 rows 32-35), `viewProjectionMatrix` (36-39),
`worldViewProjectionMatrix` (cb1 rows 4-7), and `inverseViewProjectionMatrix` (cb0 44-47), which starts from it. The
shader compiler (`dxbc_spirv.cpp`, `CameraRowTurned`) multiplies each row it reads from those places by a small uniform block, binding 20 of
set 0. Each draw binds either the frame's turn or the identity there, so recorded draws needn't change when the turn is
decided. Texture coordinates made from the same matrices (the resolved scene, the scene's depth) turn with them.

## What is turned

`R_BeginView` notes whether the view is the scene's own; `R_VkSetDrawCamera` decides at each draw (`enhanced/gfx_vk/r_state.cpp`).

- **Turned:** everything drawn through the scene's camera: world, models, players, effects, the sky; and the sun's and lights' coronas
  with their occlusion queries, which the CPU places in clip space.
- **Not turned, because it moves with the camera:** the gun and its muzzle flash (drawn at the same place on the screen in the turned view
  as in the frame's), the HUD.
- **Not turned, because it doesn't look through the camera:** shadow maps, the sonar and 3D-UI textures, extra cameras, post-processing.
- **A frame late:** names over players' heads and objective markers, which the game places on the main thread as 2D
  pictures. They are where they are without the latch.

## Culling

What the camera may turn to must not have been culled. `R_SetupVisibilityEarly` (140707E50, reconstructed for this) gives
the culling a view wide enough for the most the latch may turn: 1.5 degrees plus twice what the view turned this frame, at most 12. The
latch stops there. The sun's shadow maps are fitted to the frame's own view, so they don't change with the mouse's speed.

## When it keeps its hands off

`CL_MouseMove` says each frame whether the mouse alone turns the view: not when the player is frozen, linked, in a
turret or vehicle that limits the turn, when the view is locked, while a menu or the console has the mouse, or in Theater. `CameraLatch_BeginScene`
(`enhanced/client/camera_latch.cpp`) also wants the scene to be seen within 12 degrees of where the player looks (not a
killcam or a spectated player), the game's plain projection, and no high-resolution screenshot under way. Otherwise the
scene is drawn as if `r_lateLatch` were 0.

## CPU and GPU

Both write the same 128 bytes (`enhanced/gfx_vk/vk_latch.cpp`).

- **CPU:** `FinishLatch`, the last thing before `vkQueueSubmit`, reads the mouse's totals and writes the frame's block.
- **GPU:** `BeginLatch` records a one-invocation compute shader (`tools/shaders/camera_latch.comp`, compiled into
  `camera_latch_spv.h`) between the shadow maps and the scene, behind a barrier for everything before it. It reads the
  mouse's totals from memory the raw input thread writes at every report, also after the frame was submitted. The record is one
  16-byte store with a checksum; if the GPU ever reads half of one it uses the counts the CPU had at the submission. The barrier costs
  the overlap between the shadow maps' end and the scene's start.

On a queue without compute, GPU falls back to CPU.

## The view path (server names, Store MP addresses)

| Step | Function |
|---|---|
| The view: angles to axis | `CG_CalcViewValues` 14016C510 |
| The frame's cgame draw | `CG_DrawActiveFrame` 14016F770 |
| View parms from the refdef: view, projection, their product and its inverse | `R_SetViewParmsForScene` 14070CD10, `R_SetupViewProjectionMatrices` 140701FA0 |
| Culling: planes, portal walk, surface jobs, sun shadow | `R_SetupVisibilityEarly` 140707E50 |
| Scene | `CL_RenderScene` 1400D6740 → `R_RenderScene` 14070DA80 → `R_GenerateSortedDrawSurfs` 140708320 |
| Hand-off | `R_ToggleSmpFrameCmd` 14071B880 |
| Render thread | `RB_Draw3D` 140736120 → `RB_StandardDrawCommands` 140718370 |
| View parms into the draw state | `R_BeginView` 1407650C0, `R_DrawCall` 1407671A0 |

## How it is checked

- `tests/vulkan/test_latch_scene.py`: the DLL in emulation. For random views, sensitivities and movements, the scene's matrix turned by the
  latch is the matrix the game itself makes when the same counts are in the frame (to 3e-7), every corner of the
  turned view is inside the culled one, and each case above where the latch must keep off does.
- `tests/vulkan/test_shaders.py`: every shader of the test zones, compiled with the block and given a random turn, against
  the bytecode run on constants with the turn already in them; and that no shader has anything else in those places.
- `tests/vulkan/test_device.py`: the compute shader against the CPU's arithmetic (2e-6), a report made after the submission, a torn
  record, and draws in each mode, under the validation layers.
- In a match under Wine on lavapipe (docs/vulkan-renderer.md): one 140-count nudge shows in the scene a frame before it
  shows in the compass with the latch on, and in the same frame with it off.
