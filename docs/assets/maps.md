# Maps: render geometry (GfxWorld)

What a map's `GfxWorld` holds, read as neutral data: `tools/assets/world.py` (the reference) and its Rust port
`t6zone world` (`tools/assets/rust/t6zone/src/world.rs`), identical in CI (`tests/assets/test_world.py`). How the game
draws it is in [rendering](rendering.md); the surfaces' materials are in [materials](materials.md). Collision
and the entities are in [collision](collision.md); the primary lights (`ComWorld`) are read here.

Layouts are the Store's x64 ones (`GfxWorld` 0x5f0, `GfxWorldDraw` 0x80, `GfxSurface` 0x60, `srfTriangles_t` 0x30,
`GfxStaticModelDrawInst` 0xd0), read by field name through `tools/assets/layout.py`.

## What the reader gives

```
name, base_name, sky, bounds, sun {name, dir, color}, lightmaps [{primary, secondary}],
reflection_probes [{origin, image}], brush_models [{bounds, surface_count, first_surface}],
static_models [{model, origin, axis [3][3], scale, cull_dist, flags, reflection_probe, primary_light}],
primary_lights [{type, color, dir, origin, radius, cos_half_fov_outer, cos_half_fov_inner, exponent, def, ...}],
surfaces [{material, lightmap, reflection_probe, primary_light, flags, bounds, world_vert_format,
           vertex_offsets [vd0, vd1], vertex_count, triangles [[a, b, c]], vertices [...]}]
```

`python3 tools/assets/world.py <exe> <map.ff> --obj out.obj` writes the surfaces as an OBJ to look at.

## Surfaces and their triangles

The surfaces are `GfxWorldDpvsStatic.surfaces` (`GfxWorld.surfaceCount` of them). A surface's triangles are
`srfTriangles_t.triCount` triangles of 16-bit indices from `GfxWorldDraw.indices` at `baseIndex`. The indices count
vertices from the surface's own `vertexDataOffset0` (a byte offset into `vd0`) and `vertexDataOffset1` (into `vd1`):
the game binds the streams at those offsets and draws without a base vertex (R_SetStreamsForBspSurface 140776890,
R_DrawBspDrawSurfsLit in `rb_tess_store.cpp`). Two fields don't mean what their names say in the Store zones:

- `srfTriangles_t.vertexCount` is 0 for almost every surface (2,348 of 2,366 in mp_hijacked) and D3D11 doesn't need
  it; the reader counts a surface's vertices as its largest index plus one.
- `srfTriangles_t.mins`/`maxs` are zero; `GfxSurface.bounds` holds the surface's bounds.

Surfaces can share one vertex range (one batch split by material state), so `vertex_offsets` repeat; each
surface's bounds contain the vertices its own triangles use (checked).

## Vertices

World surfaces draw with vertex declaration `4 + techniqueSet.worldVertFormat` when the technique's flags have bit 3
(R_DrawBspDrawSurfsLit): `VERTDECL_PACKED_WORLD` and the layered `..._T<n>N<m>` variants ([rendering](rendering.md)
lists their source tables, Store 1409182F0). Stream 0 (`vd0`) is the same 36 bytes for every format:

| offset | data | how the vertex shader reads it |
|---|---|---|
| 0 | position x, y, z, then the binormal sign | float4; the sign is ±1 |
| 16 | colour | RGBA8; green and blue are the layer weights ([materials](materials.md)) |
| 20 | UV | half2 |
| 24 | normal | R10G10B10A2_UNORM, each channel v → v < 0.5 ? 2v : 2v − 2, then normalised |
| 28 | tangent | as the normal; binormal = sign × cross(normal, tangent) |
| 32 | lightmap UV | R16G16_UNORM |

Stream 1 (`vd1`) carries the extra layers, by `worldVertFormat`:

| format | stride | fields |
|---|---|---|
| 0 | — | none |
| 1 | 4 | `uv1` half2 |
| 2 | 8 | `uv1` half2, `normal_transform1` RGBA8 |
| 3 | 8 | `uv12` half4 (layers 1 and 2) |
| 4 | 12 | `uv12`, `normal_transform1` |
| 5 | 16 | `uv12`, `normal_transform1`, `normal_transform2` |
| 6 | 12 | `uv12`, `uv3` half2 |
| 7 | 16 | `uv12`, `uv3`, `normal_transform1` |
| 8 | 20 | `uv12`, `uv3`, `normal_transform1`, `normal_transform2` |
| 9 | 16 | `uv12`, `uv34` half4 |
| 10 | 20 | `uv12`, `uv34`, `normal_transform1` |
| 11 | 24 | `uv12`, `uv34`, `normal_transform1`, `normal_transform2` |

A normal transform turns a layer's normal-map slopes into the base layer's tangent frame. Measured against the
UVs (each triangle's base-to-layer UV rotation θ), the four bytes T (each `b / 255 × 2 − 1`) hold
(cos θ, cos θ, sin θ, −sin θ) for unreflected triangles, so the slope rotation is x' = T.x·n.x + T.z·n.y,
y' = T.w·n.x + T.y·n.y. The layered pixel shaders apply it as x' = dot(n, T.xy), y' = dot(n, T.zw) instead, which
turns an unrotated layer's slope (n.x, n.y) into (n.x + n.y, 0): records/bugs.tsv B0076. A faithful renderer reproduces
the shaders; a remake applies the rotation.

Checked on every vertex (tests/assets/test_world.py on mp_hijacked; also run on mp_raid, mp_carrier and
mp_dockside): normals decode to unit length within 0.02 and tangents are perpendicular to them, binormal signs are
±1, lightmap UVs are in [0, 1], each surface's stream fits its buffer, and every vertex in `vd0` belongs to a surface.

## Static models

`GfxWorldDpvsStatic.smodelDrawInsts` (`smodelCount` of them): the model, and its placement (`GfxPackedPlacement`)
origin, three axis rows and a uniform scale. A model-space point p is at origin + scale × (p.x axis[0] + p.y axis[1]
+ p.z axis[2]) (the game draws them with the axes scaled, transposed, as the instance matrix:
R_DrawStaticModelSurf 1407756A0). The axes are orthonormal (checked). `cull_dist`, `reflection_probe` and
`primary_light` are as the draw uses them.

## The rest

- `lightmaps`: `GfxWorldDraw.lightmaps`, the primary and secondary images per lightmap index (`GfxSurface.lightmapIndex`).
  The Store maps give only a secondary (`*lightmap0_secondary`); the world shaders read three rows of it (two colours
  over their alpha and a direction, [materials](materials.md)). Where its pixels are is [images](images.md)' open
  question about `*` images.
- `reflection_probes`: origin and cube image per index (`GfxSurface.reflectionProbeIndex`).
- `brush_models`: `GfxWorld.models`, the surface range and bounds of each brush model (0 is the world; the others are
  entities' brush models, moved by `R_SetBModelPlacement`).
- `sun`: `GfxWorld.sunLight`'s direction and colour, and the sun settings' name.
- `sky`: the sky box model's name.
- `primary_lights`: `ComWorld.primaryLights` (the zone's `com_map` asset), the lights the surfaces' and static
  models' `primary_light` index: every `ComPrimaryLight` field as stored, with the type named (`GfxLightType`:
  `none`, `dir`, `spot`, `spot_square`, `spot_round`, `omni` and their shadow-map versions). Light 0 is the empty
  `none` slot and the sun is the `dir` one (its `dir` points toward the sun, as `sun.dir` does); a spot's cone is
  `cos_half_fov_outer` < `cos_half_fov_inner` (CG_PrimaryLight, server 00445280, asserts it); `def` names
  the light definition (attenuation and cookie images). mp_hijacked has 22 (20 spots), mp_raid 6.

## Left

- The light grid (`GfxLightGrid`: the models' ambient lighting), the sun and fog settings in full.
- Where the `*` images' pixels (lightmaps, reflection probes) come from.
- The cell/portal visibility data (`cells`, `dpvsPlanes`), which a renderer with its own culling doesn't need.
