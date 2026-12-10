# Maps: collision (clipMap_t) and entities (MapEnts)

What a map's `clipMap_t` and its entity string hold, read as neutral data: `tools/assets/collision.py` (the
reference) and its Rust port `t6zone collision` (`tools/assets/rust/t6zone/src/collision.rs`), identical in CI
(`tests/assets/test_collision.py`). The render geometry is in [maps](maps.md).

Layouts are the Store's x64 ones (`clipMap_t` 0x248, `ClipInfo` 0x90, `cbrush_t` 0x70, `cbrushside_t` 0x10,
`cLeafBrushNode_s` 0x18, `CollisionAabbTree` 0x20, `cStaticModel_s` 0x60), read by field name.

## What the reader gives

```
name, materials [{name, surface_flags, contents}],
brushes [{bounds, contents, axial [6 × {contents, surface_flags}], sides [{normal, dist, contents, surface_flags}],
          verts}],
world_brushes [brush indices], submodels [{bounds, radius, brushes}],
triangles {verts, triangles [{indices, material, walkable [3]}]},
static_models [{model, contents, origin, axis, scale, bounds}],
entities [[[key, value], ...], ...]
```

## Brushes

A brush is the convex volume inside its bounds (the six axial sides, whose flags are `axial_cflags`/`axial_sflags`
[min x, min y, min z, max x, max y, max z]) and below each of its other sides' planes (n·p ≤ dist). That is what
traces test (CM_TestBoxInBrush, server 006A4880, loops `sides` after the bounds check). The sides' flags are the clip
material's (CMod_LoadBrushes 0069CDC0 copies `contentFlags`/`surfaceFlags` from the side's material).

`verts` are the brush's corners as the map compiler stored them; physics builds its convex shapes from them
(`create`, server 007DE7A0, `physics/phys_colgeom.cpp`), traces never read them. Every vertex lies inside the bounds and every side's
plane (within 0.1; checked). The two shapes are not always the same: the compiler drops a side whose face is
covered by other brushes, so for about a quarter of the brushes (1,542 of 6,764 on mp_hijacked, 2,086 of 7,826 on
mp_raid) the planes give a larger volume than the vertices. Sampling 4,924 points in that extra volume over 300 such
brushes on mp_hijacked found every one inside another brush (by its planes and its vertices), so the union of the
brushes is the same either way. A brush can have no vertices (one on mp_raid); traces still use it.

Which brushes belong where is in the leaf-brush node trees (CM_TestInLeafBrushNode_r, server 006A4C60): a node with
a positive `leafBrushCount` lists brush indices; a negative count means the next node is a subtree too; a node that
isn't a list splits on `axis` at `dist` into the nodes `childOffset[0]` and `childOffset[1]` after it.
`world_brushes` is the union over every `cLeaf_s.leafBrushNode`; each submodel's `brushes` come from its own leaf
(`cmodel_t.leaf`). Together they reach every brush (checked).

## Triangles

The triangle collision (terrain and other meshes) is `clipMap_t.verts` and `triIndices` (three 16-bit indices per
triangle). A triangle's clip material comes from the AABB tree: a node with `childCount` 0 is a leaf whose `u` is a
partition index, and the partition (`CollisionPartition`) holds `triCount` triangles from `firstTri`. Every
triangle is in exactly one partition and no partition is reached with two materials (measured). A few partitions
are reached by no tree leaf (43 of 4,802 on mp_hijacked, 156 triangles): traces can never hit them, and the reader
gives them no material. `walkable` is bit 3 × triangle + edge of `triEdgeIsWalkable` (CM_IsEdgeWalkable, server 0069F2A0,
`qcommon/cm_mesh.cpp`).

## Static models

The static models that collide (`staticModelList`): the model, contents, origin, and `invScaledAxis`, the inverse of
the placement: its rows are the axes' columns over the scale. The reader gives axis[r][c] = invScaledAxis[c][r] ×
scale with scale = 1 / |invScaledAxis[0]|. The collision shape is the model's own (its collision LODs), placed like
that. Checked against the render placements ([maps](maps.md)): every collision static model at the same origin as
a drawn one of the same model has the same axes and scale (1,476 of 1,492 on mp_hijacked; 2,226 of 2,229 on
mp_raid; the rest have no drawn twin).

## Entities

`clipMap_t.mapEnts` → `MapEnts.entityString`: `{ "key" "value" ... }` blocks, worldspawn first (checked). Each
entity is kept as its ordered key/value pairs. On mp_raid: 706 path nodes, 170 script structs, 64 multiple
triggers, 53 script models, 27 TDM and 27 DM spawns, and the rest; a brush entity names its submodel as `"model"
"*N"` (submodel N). The trigger volumes (`MapEnts.trigger`) are not read yet.

## Left

- The trigger volumes (`MapTriggers`), dynamic entities (`dynEntDefList`, poses), ropes and constraints.
- The collision shapes of static models (the XModel collision LODs).
- `ComWorld`'s primary lights and the GameWorld path data.
