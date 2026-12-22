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
light_grid {sun_primary_light, offset, row_axis, col_axis, mins, maxs, entry_count, color_count,
            points [{pos, origin, entry, coeffs, primary_light, visibility}], coeffs [[9][3]]},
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

A normal transform turns a layer's normal-map slopes into the base layer's tangent frame: the matrix whose columns are
the layer's u and v directions in the base's tangent and binormal. The four bytes T (each `b / 255 × 2 − 1`) hold its
diagonal and then its off-diagonal, in one of two forms, told apart by the determinant T.x·T.y − T.z·T.w:

- **+1, a plain layer** turned by θ: (cos θ, cos θ, sin θ, −sin θ). x' = T.x·n.x + T.z·n.y, y' = T.w·n.x + T.y·n.y.
- **−1, a layer mirrored** against the base, matrix ((a, b), (b, −a)): (−a, a, b, b), the diagonal negated.
  x' = −T.x·n.x + T.z·n.y, y' = T.w·n.x − T.y·n.y.

The layered pixel shaders read the bytes as the matrix's rows instead, x' = dot(n, T.xy), y' = dot(n, T.zw), which
turns an unrotated layer's slope (n.x, n.y) into (n.x + n.y, 0): records/bugs.tsv B0076. A faithful renderer reproduces
that; a remake applies the matrix, and the enhanced build rewrites the bytes to rows when a map loads (P0093).

Measured by tests/assets/test_normal_transforms.py against each triangle's UV directions (an error is the largest
difference of a matrix element; right means below 0.1):

| map | shader passes, all reading rows | triangle layers | right as stored | right converted | median error |
|---|---|---|---|---|---|
| mp_hijacked | 726 | 7188 | 0 | 88.9% | 1.016 → 0.004 |
| mp_raid | 704 | 9781 | 0 | 89.9% | 1.001 → 0.004 |
| zm_transit | 1562 | 53878 | 0 | 80.9% | 1.004 → 0.010 |

The determinant is never nearer 0 than ±0.989. The triangles left are the ones four bytes a vertex can't describe:
sheared layer UVs, and surfaces whose turn changes from vertex to vertex. That is the map data's limit, not the order.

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
  over their alpha and a direction, [materials](materials.md)). Its pixels are in the map's zone: an in-zone image,
  RGBA8, 512×3072, one mip ([images](images.md)).
- `reflection_probes`: origin and cube image per index (`GfxSurface.reflectionProbeIndex`). The cubes are in-zone BC3
  images, 128×128 with every mip (probe 0 is a 4×4 placeholder).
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

## Light grid

`GfxWorld.lightGrid` holds the probes that light what has no lightmap (models, characters, effects). Grid points
are 32 units apart in x and y and 64 in z: point (x, y, z) is at (32x − 131072, 32y − 131072, 64z − 131072 +
offset) (R_LightGridLookup, server 00A710B0, which also weights the eight corners trilinearly; R_ShowGridCorner
00A6F5F0; `offset` is the map's `lightgridoffset` key, clamped to ±64 by R_LoadLightGridHeader). Only points near
the playable space have an entry. They are stored by rows along `rowAxis` (`rowDataStart[row − mins[rowAxis]]`, ×4,
into `rawRowData`; 0xFFFF for an empty row). A row is `colStart`, `colCount`, `zStart`, `zCount` (u16), `firstEntry`
(u32), then blocks: a column count and an entries-per-column count, and when that is not 0 the block's first z
(one byte, two when the row's `zCount` is over 255). Entries are numbered in that order
(R_GetLightGridSampleEntryQuad 00A70B20; `points` lists them). On every map checked, the rows give each entry
exactly once, at distinct points inside `mins`/`maxs` (98,183 on mp_hijacked, 47,762 on mp_raid, 44,543 on
mp_carrier, 111,185 on mp_dockside).

An entry (`GfxLightGridEntry`) names its coefficients, its primary light and the sun's visibility there (0–255).
The Store maps store coefficients, not colours (`colorCount` 0, `coeffCount` 65,536): nine RGB terms as u16, each
decoded as u16 / 65535 × 32 − 16 (R_DecodeLightGridCoeffsWeighted 00A6EF30). The light arriving from direction
d = (x, y, z) is max(0, c0 + c1 x + c2 y + c3 z + c4 xz + c5 yz + c6 xy + c7 (3z² − 1) + c8 (x² − y²))
(R_CalculateLightGridColorFromCoeffs 00A6EE90); the game evaluates it along its basis directions to fill the
models' lighting volume. Evaluated straight up over mp_raid it gives sky-blue light outdoors, darker warm interiors
and pools under the lamps.

## Left

- The sky grid volumes (`skyGridVolumes`, none on the maps checked), the light region and hero lights, the sun and
  fog settings in full.
- The cell/portal visibility data (`cells`, `dpvsPlanes`), which a renderer with its own culling doesn't need.
