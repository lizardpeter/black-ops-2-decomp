# Assets

Goal: decode every T6 asset format completely, from the code that reads and uses it, so `lizardpeter/Rust-test`
(Forge) can import maps, weapons, characters, animations, materials, sound and effects exactly. The same setup as
modern-warfare-2019-decomp's docs/assets.md.

Rules:

- Every rule in `docs/assets/<kind>.md` names the function it comes from (Store MP address, and the server name and
  address where there is one) or says "measured on <file>"; anything else is *unverified*. Layouts already known from
  community tools (the importer's generated readers) are leads to check against the code, never a source on their own.
- The reference readers in `tools/assets/` are plain Python, checked against the Store files and, as they grow, against
  the Store's own loaders run on the same data (native replay, as `tests/replay/`).
- The Forge importer ports these readers. T6-specific code stays inside its importer.

## Where the data is

- **Store install** (`bo2/DUMP/` in R2): 510 fastfiles in the package layout (`zone/all`, `zone/english` and four other
  languages; only `all` and `english` are uploaded, 218 files), plus `base.ipak` and the sound banks.
- **Season Pass** (`bo2/Other_Store/CODBO2 Season Pass/Content/`): the DLC zones, same format (11 MP maps uploaded so far).
- **Steam** (`bo2/zone/all`): the same zones in the signed, encrypted `TAff0100` container and the x86 layout.
- **Dedicated servers** ([server-files](assets/server-files.md)): the server zones, and Treyarch's original playlists,
  leagues, COD TV menus and messages of the day (`tools/fetch_server_files.py`, `tools/assets/wad.py`).

## What is decoded

- **Containers** ([zones](assets/zones.md)): the Store's `TAffu100` container, from the server's `DB_LoadXFile` /
  `ValidateFileHeader` / `AdvanceRead` / `DB_DecompressIOStream` and the Store's `DB_LoadXFile` (1401F7D00):
  `tools/assets/fastfile.py` reads all 229 uploaded Store and Season Pass zones (14.8 GB of zone data), every block
  inflated and every XFile size matching.
- **Zone header and asset list**: `tools/assets/zone.py` reads the XAssetList, script strings and asset entries of all
  229 zones. **The Store zones use the x64 layout** (8-byte pointers, larger headers: the table below), so the
  importer's generated readers, which are x86 (the Steam and server zones), cannot read them as they are; the Store's
  own loaders, translated, can (docs/assets/loader-translation.md).
- **Menu scripts** ([LUI](assets/lui.md)): the `.lua` raw files are Havok Script 5.1 bytecode; `tools/assets/hks.py`
  lists their functions, instructions and constants (the format as the Store build writes it), enough to read how
  the menus build their rows.
- **Rendering at runtime** ([rendering](assets/rendering.md)): what the renderer feeds the original shaders (constant
  buffers, code constants, code textures), how material state bits and sampler states become D3D11 state, the vertex
  formats, depth ranges, reflection probes and static-model instancing, from the reconstructed renderer.

## Asset types

`g_assetNames` (Store 1408E7DE0, server 00D98B98) gives the 64 names; `DB_GetXAssetSizeHandler` (Store 1408E7A20,
server 00D98E78) the header sizes; `Load_XAssetHeader` (Store 14020FC10, server 0054D5C0) the loader of each type.
Counts are measured with `tools/assets/zone.py` on the 229 uploaded zones (assets listed in a zone's XAssetList;
assets reached only through another asset's pointers, such as attachment uniques and map entities, aren't counted).
Types with no Store loader can't occur in a Store zone.

| # | type | struct | x86 / x64 header | Store loader | in Store zones | importer reader (x86) | meaning documented |
|---:|---|---|---|---|---|---|---|
| 0 | `xmodelpieces` | — | 0xc / 0x18 | none (not loadable) | none | — | |
| 1 | `physpreset` | `PhysPreset` | 0x54 / 0x60 | 1401FC470 | 204 in 51 zones | yes | |
| 2 | `physconstraints` | `PhysConstraints` | 0xa88 / 0xc90 | 1401FC7D0 | 5 in 5 zones | yes | |
| 3 | `destructibledef` | `DestructibleDef` | 0x18 / 0x30 | 140204160 | 176 in 42 zones | yes | |
| 4 | `xanim` | `XAnimParts` | 0x68 / 0x98 | 1401F9B40 | 51448 in 110 zones | yes | bones, key frames, notetracks, root motion ([animations](assets/animations.md)) |
| 5 | `xmodel` | `XModel` | 0xf8 / 0x140 | 1401FD3B0 | 32672 in 133 zones | yes | mesh, bones, skinning ([models](assets/models.md)) |
| 6 | `material` | `Material` | 0x70 / 0x88 | 1401FBEE0 | 10255 in 101 zones | yes | textures, constants, techniques, state ([materials](assets/materials.md)) |
| 7 | `techset` | `MaterialTechniqueSet` | 0x98 / 0x130 | 1401FBA80 | 15371 in 142 zones | yes | passes, arguments ([materials](assets/materials.md), [rendering](assets/rendering.md)) |
| 8 | `image` | `GfxImage` | 0x50 / 0x68 | 1401FB200 | 786 in 93 zones | yes | sources, ipak, IWI ([images](assets/images.md)) |
| 9 | `sound` | `SndBank` | 0x1294 / 0x12e0 | 1401FA700 | 137 in 131 zones | yes | aliases, every column, asset bank files and audio ([sound](assets/sound.md)) |
| 10 | `sound_patch` | `SndPatch` | 0xc / 0x18 | 1401FA920 | 2 in 2 zones | yes | |
| 11 | `col_map_sp` | `clipMap_t` | 0x14c / 0x248 | 140200BD0 | 20 in 20 zones | yes | |
| 12 | `col_map_mp` | `clipMap_t` | 0x14c / 0x248 | 140200BD0 | 27 in 27 zones | yes | brushes, triangles, submodels, static models ([collision](assets/collision.md)) |
| 13 | `com_map` | `ComWorld` | 0x10 / 0x18 | 140200F70 | 47 in 47 zones | yes | |
| 14 | `game_map_sp` | `GameWorldSp` | 0x2c / 0x50 | 1401FDEC0 | 20 in 20 zones | yes | |
| 15 | `game_map_mp` | `GameWorldMp` | 0x2c / 0x50 | 1401FE080 | 27 in 27 zones | yes | |
| 16 | `map_ents` | `MapEnts` | 0x24 / 0x48 | 1401FFBA0 | none | yes | entity string ([collision](assets/collision.md)) |
| 17 | `gfx_map` | `GfxWorld` | 0x404 / 0x5f0 | 14020E940 | 47 in 47 zones | yes | surfaces, vertices, static models ([maps](assets/maps.md)) |
| 18 | `lightdef` | `GfxLightDef` | 0x10 / 0x20 | 1401FC240 | 157 in 55 zones | yes | |
| 19 | `ui_map` | — | — | none (not loadable) | none | — | |
| 20 | `font` | `Font_s` | 0x24 / 0x38 | 14020F070 | 54 in 10 zones | yes | |
| 21 | `fonticon` | `FontIcon` | 0x14 / 0x20 | 14020F460 | 10 in 4 zones | yes | |
| 22 | `menufile` | `MenuList` | 0xc / 0x18 | 140202F60 | 78 in 28 zones | yes | |
| 23 | `menu` | `menuDef_t` | 0x190 / 0x1c8 | 140202CD0 | none | yes | |
| 24 | `localize` | `LocalizeEntry` | 0x8 / 0x10 | 140203400 | 44618 in 37 zones | yes | |
| 25 | `weapon` | `WeaponVariantDef` | 0x2cc / 0x328 | 140207B50 | 1640 in 63 zones | yes | |
| 26 | `weapondef` | — | — | none (not loadable) | none | — | |
| 27 | `weaponvariant` | — | — | none (not loadable) | none | — | |
| 28 | `weaponfull` | — | — | none (not loadable) | none | — | |
| 29 | `attachment` | `WeaponAttachment` | 0x11c / 0x128 | 140204FB0 | 543 in 28 zones | yes | |
| 30 | `attachmentunique` | `WeaponAttachmentUnique` | 0x1a8 / 0x250 | 1402056A0 | none | yes | |
| 31 | `weaponcamo` | `WeaponCamo` | 0x1c / 0x38 | 140204C90 | 635 in 49 zones | yes | |
| 32 | `snddriverglobals` | `SndDriverGlobals` | 0x44 / 0x88 | 1401FA050 | 3 in 3 zones | yes | |
| 33 | `fx` | `FxEffectDef` | 0x4c / 0x58 | 1401FE340 | 14285 in 109 zones | yes | |
| 34 | `impactfx` | `FxImpactTable` | 0x8 / 0x10 | 140203770 | 28 in 28 zones | yes | |
| 35 | `aitype` | — | — | none (not loadable) | none | — | |
| 36 | `mptype` | — | — | none (not loadable) | none | — | |
| 37 | `mpbody` | — | — | none (not loadable) | none | — | |
| 38 | `mphead` | — | — | none (not loadable) | none | — | |
| 39 | `character` | — | — | none (not loadable) | none | — | |
| 40 | `xmodelalias` | — | — | none (not loadable) | none | — | |
| 41 | `rawfile` | `RawFile` | 0xc / 0x18 | 14020AEA0 | 3394 in 156 zones | yes | |
| 42 | `stringtable` | `StringTable` | 0x14 / 0x20 | 14020BA00 | 180 in 44 zones | yes | |
| 43 | `leaderboarddef` | `LeaderboardDef` | 0x24 / 0x30 | 14020C260 | 160 in 3 zones | yes | |
| 44 | `xGlobals` | `XGlobals` | 0x234 / 0x438 | 14020B150 | 25 in 25 zones | yes | |
| 45 | `ddl` | `ddlRoot_t` | 0x8 / 0x10 | 14020BFD0 | 35 in 6 zones | yes | |
| 46 | `glasses` | `Glasses` | 0x38 / 0x48 | 14020F900 | 29 in 29 zones | yes | |
| 47 | `emblemset` | `EmblemSet` | 0x3c / 0x70 | 140209480 | none | yes | |
| 48 | `scriptparsetree` | `ScriptParseTree` | 0xc / 0x18 | 14020B350 | 5146 in 95 zones | yes | |
| 49 | `keyvaluepairs` | `KeyValuePairs` | 0xc / 0x18 | 14020AC80 | 139 in 139 zones | yes | |
| 50 | `vehicle` | `VehicleDef` | 0xa2c / 0xdd8 | 14020A0A0 | 292 in 41 zones | yes | |
| 51 | `memoryblock` | `MemoryBlock` | 0x14 / 0x20 | 14020A9C0 | none | yes | |
| 52 | `addon_map_ents` | `AddonMapEnts` | 0x34 / 0x68 | 1401FFEC0 | 11 in 11 zones | yes | |
| 53 | `tracer` | `TracerDef` | 0x80 / 0x90 | 1402045C0 | 441 in 55 zones | yes | |
| 54 | `skinnedverts` | `SkinnedVertsDef` | 0x8 / 0x10 | 140204790 | 46 in 46 zones | yes | |
| 55 | `qdb` | `Qdb` | 0xc / 0x18 | 14020B550 | none | yes | |
| 56 | `slug` | `Slug` | 0xc / 0x18 | 14020B750 | 3 in 3 zones | yes | |
| 57 | `footsteptable` | `FootstepTableDef` | 0x384 / 0x388 | 1402039D0 | 408 in 65 zones | yes | |
| 58 | `footstepfxtable` | `FootstepFXTableDef` | 0x84 / 0x108 | 140203C10 | 34 in 28 zones | yes | |
| 59 | `zbarrier` | `ZBarrierDef` | 0x230 / 0x2f8 | 140201350 | 5 in 1 zones | yes | |

## Missing, in priority order

1. **x64 readers for the Store zones: loading and named views are done** (`tools/assets/loaders/load.py`,
   `tools/assets/view.py`, docs/assets/loader-translation.md). The Store exe's own loaders, decompiled and run as
   Python, load real zones end to end, and every asset reads as JSON with the server's field names and the
   loaders' own counts; `tests/assets/test_loaders.py` checks four zones covering 30 types, including a whole map.
   The Store's layout differences are measured and explained from its loaders (`tools/assets/layout.py`), and
   every type's header has named fields (EmblemSet was the last: it is the server loader's own PDB variant,
   docs/assets/loader-translation.md). The same loaders are generated as Python and as Rust
   (`analysis/t6mp_msstore/assets/loaders_gen.{py,rs}`, with the crate `tools/assets/rust/t6zone` around the Rust),
   and CI requires all three engines to leave identical memory. The named views are in Rust too (`t6zone view`,
   identical to view.py on every asset in CI), so the importer reads fields by name. Left: the per-kind readers
   (models, animations, materials, images, maps) on top.
2. **Weapons and movement: started** (docs/assets/weapons.md): how a weapon value selects its defs and
   attachments, the four rules attachments combine by (with every getter), damage by range and hit location,
   spread, recoil, the movement scales, and the movement and weapon dvar defaults compared between server and Store
   (`tools/assets/dvars.py`: 229 the same). Left: confirming the rules on the Store's own functions, fire timing
   beyond the fire time, melee and penetration.
3. **Animations: done** ([animations](assets/animations.md)): every bone's rotation and translation parts, their key
   frames in all three index layouts, notetracks and root motion, read as XAnimCalcParts reads them and checked on
   7,143 animations; what the values mean (local rotation, translation offset over the model's). Left: how the game
   chooses and blends them (animtrees), additives, left-hand grip IK.
4. **Sound: done** ([sound](assets/sound.md)): every alias column decoded from the server's own parse table, the
   hashes, the `.sabl` / `.sabs` files (header, entries, MD5s, PCM and FLAC audio) and which file holds each alias's
   audio. Left: how the game mixes (curves, panning, occlusion, ducks), SndPatch, the language banks.
5. **Effects:** what effect elements do at runtime.
6. **Collision and surfaces:** clip map meaning, surface types, penetration.
7. **Scripts:** GSC bytecode (`scriptparsetree`).
8. **Images: done** ([images](assets/images.md)): every source, image packs (base.ipak) and the IWI files in them,
   all 4,363 parts four zones use decoded and checked, and the in-zone pixels (built-in images, and a map's
   lightmaps and reflection probes) kept from the load defs the texture creator would otherwise lose. Left: confirming the pack chunk layout from the Store's own reading code (it is confirmed by the data).

## Done since, by kind

- **Maps, collision and entities** ([collision](assets/collision.md)): clip materials, every brush (bounds, axial and
  other sides, the compiler's corner vertices), the brush trees for the world and each submodel, the triangle
  collision with its materials and walkable edges, the colliding static models' placements and the entity string;
  `tools/assets/collision.py` and `t6zone collision`, identical in CI. Found on the way: the compiler drops brush
  sides covered by other brushes (planes and vertices differ for a quarter of the brushes; the union is the same),
  and a colliding static model stores the inverse of its placement (axes transposed, over the scale). Left: trigger volumes, dynamic entities, static model collision
  LODs.

- **Maps, render geometry** ([maps](assets/maps.md)): GfxWorld surfaces with their triangles and every vertex decoded
  as the world vertex shaders read it (both streams, all 12 layer formats), static model placements, lightmaps,
  reflection probes, brush models and the sun; `tools/assets/world.py` and `t6zone world`, identical in CI, with every
  vertex checked (unit normals, perpendicular tangents, inside its surface's bounds). Found on the way: the layered
  shaders apply the layer normal transform with the wrong components (bugs.tsv B0076; the enhanced build fixes the
  vertices at load, P0093). Left: collision, entities,
  lights, the light grid, the `*` images' pixels.

- **Materials** ([materials](assets/materials.md)): textures by name (the 98 names behind the hashes, recovered from
  the shaders' resource names and checked against the stored characters), semantic, image and sampler state;
  constants; per technique type the passes' decoded state bits and the textures and constants each reads;
  `tools/assets/material.py` and `t6zone material`, identical in CI. The lit sets' names give each layer's blend
  and maps, and what every channel means (gamma 2, two-slope normals, gloss in specular or colour alpha) and the
  shading formulas are read from the shaders; `tools/shaders/channels.py` traces each channel through the code and
  `tests/assets/test_material_channels.py` checks the name rules on every layered material in CI. Constant names past
  12 characters, occlusion channels and the world layer weights (vertex colour) are done too. Left: the effect, UI
  and water sets, which don't name layers.

- **Images** ([images](assets/images.md)): where each image's pixels are (stubs resolved across zones, streamed parts
  by key), base.ipak's index and chunks (LZO1X), the IWI layout from the Store's loader; `image.py`, `ipak.py`,
  `iwi.py`, `lzo.py` and their Rust ports, identical in CI.
- **Models** ([models](assets/models.md)): bones (hierarchy, local values, base pose rebuilt as the game does and
  checked against the stored one), levels of detail, vertices, triangles and skin weights (rigid and weighted), with
  every rule from the server's renderer and model code; `tools/assets/xmodel.py` and `t6zone model`, identical in CI.
