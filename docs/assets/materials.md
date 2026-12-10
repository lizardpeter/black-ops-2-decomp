# Materials

What a `Material` holds, read as a neutral description an importer can map to its own shading:
`tools/assets/material.py` (the reference) and its Rust port `t6zone material` (`tools/assets/rust/t6zone/src/material.rs`),
identical in CI (`tests/assets/test_materials.py`). How the game feeds these values to the original shaders at draw
time (constant buffers, code constants, D3D11 state) is in [rendering](rendering.md); this page is what the data is.

Layouts are the Store's x64 ones (`Material` 0x88, `MaterialTextureDef` 0x18, `MaterialConstantDef` 0x20,
`GfxStateBits` 0x20, `MaterialTechniqueSet` 0x130), read by field name through `tools/assets/layout.py`.

## What the reader gives

```
name, game_flags, sort_key, atlas [rows, columns], surface_type_bits, surface_flags, contents, state_flags,
camera_region, technique_set,
textures:  [{name, hash, name_start, name_end, semantic, sampler {filter, mipmap, clamp [u, v, w]}, mature, image}]
constants: [{name, hash, value [x, y, z, w]}]
techniques: {technique type: {name, flags, passes: [{state, textures, code_textures, vertex_constants,
                                                      pixel_constants}]}}
```

A material whose name starts with `,` is a stub (`{"name", "stub": true}`): the game resolves it by name from
another zone (DB_LinkXAssetEntry, server 005504A0), as for images. A technique set whose name starts with `,` is a
stub in the same way; then `techniques` is null and the importer takes the techniques from the zone that has the set
(the camo sets, for example, are stubs in common_mp and common_patch_mp and complete in patch_mp).

Materials are found through every header the loaders linked, not only the zone's asset list: most materials are
loaded inside models and effects (mp_hijacked lists 2 material assets and links 796).

## Texture names

`MaterialTextureDef` keeps no name: only `nameHash`, the name's first and last characters (`nameStart`, `nameEnd`)
and a `semantic`. The shaders' sampler arguments (`MaterialShaderArgument` type 2) find the texture by the same hash
(R_SetPassShaderStableArguments, Store 140774090). The hash is R_HashString (server 00A2A710) with seed 0:

    hash = 0;  for each byte c: hash = (c | 0x20) ^ hash * 33      (32-bit)

so it ignores case. The names are the resource names in the techniques' compiled pixel and vertex shaders (the DXBC
`RDEF` chunk), with `Sampler` removed: `colorMapSampler` → `colorMap`, `normalMapSampler1` → `normalMap1`. Two names
no shader in the zones spells that way were found by hashing candidates against the stored characters:
`occlusionMap` (bound as `occMap`) and `colorMap2d` (bound as `baseLut2D`). The 98 names in `material.py`
`TEXTURE_NAMES` cover every texture of every material in common_mp, patch_mp, common_patch_mp, code_post_gfx_mp and
mp_hijacked, and the test checks each one's hash and both stored characters. Materials spell some names with
different case (`ColorMap` and `colorMap`, `Specular_Map` and `specular_map`); the reader gives one spelling and the
stored characters keep the material's own.

`semantic` is `MaterialTextureSemantic` (server `TS_*`): `2d`, `function`, `color_map`, `normal_map`,
`specular_map`, `occlusion_map`, `color0_map`…`color15_map`, `throw_map`. It is what the material compiler declared
the texture as, not what the shader does with each channel. A material's role for an importer comes from both: the
semantic for the common maps, the name for the rest (`Reveal_Map`, `Camo_Detail_Map`, `Layer2Map`…).

`image` is the image's name (resolved as for models: a linked header or the name of a stub); [images](images.md)
says where its pixels are. Images built by the converter from several sources carry the recipe in their name
(`~~-gweightstand_spc-rgb&~-rwe~4405911b`, a specular map packed with gloss); what each channel holds is decided by
the technique's pixel shader, which is the next step (below).

`sampler` is the texture's sampler state byte (server `SAMPLER_*`; R_HW_ForceSamplerState 14072AF10): filter bits
0–2 (`nearest`, `linear`, `aniso2x`, `aniso4x`, `compare`), mip filter bits 3–4 (`disabled`, `nearest`, `linear`),
clamp (else wrap) for U, V, W in bits 5, 6, 7. `mature` is `isMatureContent` (the game binds a grey image instead
when mature content is hidden: [rendering](rendering.md)).

## Constants

`MaterialConstantDef` has `nameHash`, the name in 12 bytes and the four floats `literal`. The stored name is cut at
12 characters with no terminator (`occlusionAmo` for a name the hash says is longer); for names under 12 characters
the hash of the stored name equals `nameHash` (checked). Passes find constants by `nameHash` (argument types 0 and
6), so the hash, not the name, is the key.

## Techniques and passes

`techniques` is keyed by `MaterialTechniqueType` (server `TECHNIQUE_*`, the index into
`MaterialTechniqueSet.techniques`): `depth_prepass`, `build_shadowmap_depth`, `unlit`, `emissive`, `lit` and its
light variants, `light_spot`, `light_omni`, `fakelight_*`, `case_texture`, `wireframe_*`, `debug_*`. Types the set has
no technique for are left out. For a model in a lit scene the importer wants `lit` (or `emissive`/`unlit` for
materials that have no lit technique, such as effects and UI).

Each pass gives:

- `state`: `stateBitsTable[stateBitsEntry[type] + pass]` (R_SetupPass, Store 140774620) decoded with the server's
  `GFXS0_*`/`GFXS1_*` fields: `blend_rgb` and `blend_alpha` as [source, destination, operation] (`GFXS_BLEND_*`,
  `GFXS_BLENDOP_*`; `disabled` operation means no blending), `alpha_test` (`gt_0`, `ge_128`, or null),
  `cull` (bits 14–15; `back`, `front`, `none`), `color_write` [RGB, alpha], `wireframe`, `depth_write`,
  `depth_test` (null when disabled; the game draws with reversed depth, and the D3D11 compare it builds is in
  [rendering](rendering.md)), `polygon_offset` (0–3), `stencil` (null when bits 6–7 are clear; `back_ops` holds the
  bits as stored, which the game replaces with the front ones when bit 7 is clear), and the raw `load_bits`.
- `textures`: the material textures the pass's shaders sample, in argument order, with the shader's texture and
  sampler slot.
- `code_textures`: the engine textures it samples (`TEXTURE_SRC_CODE_*` index; [rendering](rendering.md)).
- `vertex_constants`, `pixel_constants`: the hashes of the material constants it reads.

`check()` requires every pass to have state bits and every texture and constant a pass reads to be in the material's
tables: the game's lookups have no end check (bugs.tsv B0032), so a miss would be a broken material. It holds for
every material in the CI zones and in common_mp and patch_mp.

## Measured (CI zones)

| zone | materials | stubs | textures | techniques |
|---|---:|---:|---:|---:|
| code_post_gfx_mp | 1035 | 32 | 1072 | 204 |
| common_patch_mp | 21 | 392 | 90 | 0 (its sets are stubs) |
| mp_hijacked | 722 | 74 | 2137 | 15403 |

## Left

- **Channel use per technique**: which channels of each texture the lit pixel shader reads and how (specular and
  gloss packing, alpha as a mask or as gloss, detail and reveal maps), read from the shaders with the reference
  interpreter (`tools/shaders/sm4.py`), so an importer can map a material to a metallic-roughness or
  specular-gloss model without guessing.
- **Full constant names** past 12 characters, from the shaders' constant-buffer variable names (RDEF), as for
  textures.
- **Technique set names**: the sets are named by feature (`mc_lit_sm_r0c0n0s0_…`, `mlv_…`, `effect_…`); what each
  token means is not decoded and nothing here depends on it.
