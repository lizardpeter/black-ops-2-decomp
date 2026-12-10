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
camera_region, technique_set, layers,
textures:  [{name, hash, name_start, name_end, semantic, sampler {filter, mipmap, clamp [u, v, w]}, mature, image}]
constants: [{name, stored_name, hash, value [x, y, z, w]}]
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

`MaterialConstantDef` has `nameHash`, the name in 12 bytes and the four floats `literal`. Passes find constants by
`nameHash` (argument types 0 and 6), so the hash, not the name, is the key. The stored name (`stored_name`) is cut at
12 characters with no terminator. For a shorter name, `name` is the stored one and hashes to `nameHash` (checked).
For a cut one, the rest comes from `material.py` `CONSTANT_NAMES`: the 186 names of that length in the five zones,
taken from the shaders' constant-buffer variable names (RDEF) by hash, as for textures; `occlusionAmount1` and
`occlusionAmount2` (stored `occlusionAmo`) are declared by no shader there and were found by hashing candidates. The
reader keeps the material's own spelling for the first 12 characters (the hash can't tell `Reflection_A` from
`reflection_a`) and the table's after them; `check()` requires the result to hash to `nameHash`.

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

## Layers and what each channel means

The lit technique sets name what they do: `[prefix_]lit_sm_[flag_]<layer>[_<layer>...]_<hash>`, for example
`mc_lit_sm_r0c0n0s0_zqq1fze7` (models) or `lit_sm_r0c0n0x0_b1c1n1s1` (a world surface with two layers). A layer is a
blend letter and the layer's index, then a letter and the index for each map it has. `material.layers()` (and
`layers` in the reader's output) parses it; layer 0's textures are `colorMap`, `normalMap`, `specularMap`,
`detailMap`, `occlusionMap`, layer k's `colorMap<k>`, `normalMap<k>`...

| letter | meaning (read from the shaders) |
|---|---|
| `r` | layer 0 replaces: opaque, the colour map's alpha is not read (unless it holds gloss, `x`) |
| `b` | blend: layer 0's colour alpha is the output alpha (with `x`, the vertex colour's alpha is); layer k is mixed over the layers below by its colour alpha times its vertex weight (below) |
| `t` | alpha test: layer 0's colour alpha decides a discard; layer k as `b` (its shaders also branch on the weighted alpha) |
| `a` | add: layer k's colour times its alpha times its vertex weight is added to the colour below |
| `m` | multiply: the colour below is multiplied by mix(1, layer k's colour, vertex weight); its alpha is not read |
| `c` | colour map: RGB is the albedo; how its alpha is used is the blend letter's |
| `n` | normal map: only red and green (below) |
| `d` | detail normal map: as `n`, at the detail scale |
| `s` | specular map: RGB the specular colour (F0), alpha the gloss |
| `x` | no specular map: gloss is the colour map's alpha and F0 is 0.04 (the layered shaders' constant 0.2, squared) |
| `o` | occlusion map: green occludes the reflection, blue the ambient light, red is not read; on weapon camo materials red occludes the ambient light, green the reflection and blue shades the camo pattern (it is added to the pattern, less 0.5) |

A layer's vertex weight is the world vertex colour: green for layer 1, blue for layer 2 (the vertex shaders pass
`COLOR` through, and the pixel shaders multiply layer 1's colour alpha by its green and layer 2's by its blue; read
in the two- and three-layer sets of mp_hijacked).

Weapon camo materials also bind `colorDetailMap` (the camo pattern); then layer 0's colour alpha is the camo mask,
whatever the blend letter.

`tests/assets/test_material_channels.py` checks every row on the shaders themselves: for each material whose set
names its layers, `tools/shaders/channels.py` traces where each sampled channel of the `lit` pass's pixel shader goes
(colour, output alpha, discard, another sample's coordinates or mip), and the test requires it to match what the
name says. It holds for the 516 layered materials in the CI zones and the 343 in common_mp and patch_mp (115
distinct shaders).

### How the channels are decoded

Read from the `lit`, `lit_sun_shadow` and layered shaders (the same code in all of them):

- **Gamma 2, not sRGB.** Colour, specular and lighting-volume samples are squared on read, and the result is written
  through a square root (`sqrt o0.xyz`). So linear albedo = (colour.rgb × vertex colour.rgb)² and F0 = specular.rgb²
  (the layered shaders mix the layers before squaring).
- **Normals are two slopes, not a unit vector.** n = (tex.rg × 255 − 128) / 63.5 (the shaders' `× 4.01575 −
  2.01575`); N = normalize(N_vertex + n.x × T + n.y × B). Blue and alpha are never read. A layer's normal is first
  turned into the base layer's tangent frame by a per-vertex 2×2 matrix.
- **Gloss g** (specular alpha, or colour alpha with `x`) in [0, 1]:
  - reflection probe: sampled along R = reflect(V, N) at mip 4 − 4g, its RGB divided by its alpha (+1e-6);
  - environment BRDF (an analytic fit): f = 2^(−9.28 × sat(N·V)), a = 1.04167 g × min(f, 0.475 g) + 0.0182292 g −
    0.015625, and the reflected colour is probe × sat(F0 × (0.25 g + 0.75 − a) + a);
  - sun specular: power p = 2^(13 g), normalised Blinn-Phong D = (p / 8 + 1/4) × (N·H)^p, Fresnel F = F0 + (1 − F0) ×
    2^(−10 × L·H), and D × F × sat(N·L) / (1.01 − k (1 − (L·H)²)) with k = sat(g + 0.545), times the sun colour
    and shadow.
- **Diffuse**: albedo × (sun colour × shadow × sat(N·L) + ambient), then fog (mixed toward the fog colour by the
  vertex fog factor) and the exposure constant. For models the ambient is 32 × the lighting-volume sample² looked up
  by N; world surfaces read their lightmap instead (three rows of one texture: two colours stored over their alpha
  and a direction, weighted by N).

An importer with a metallic-roughness model has to convert; a specular-gloss model takes F0 and g directly
(roughness ≈ 1 − g is an approximation; the exact lobe is the one above).

## Measured (CI zones)

| zone | materials | stubs | textures | techniques |
|---|---:|---:|---:|---:|
| code_post_gfx_mp | 1035 | 32 | 1072 | 204 |
| common_patch_mp | 21 | 392 | 90 | 0 (its sets are stubs) |
| mp_hijacked | 722 | 74 | 2137 | 15403 |

## Left

- **The effect, UI and water sets**, which don't name layers: their channels are given per set by
  `tools/shaders/channels.py` over the set's shader, with no written rule yet.
- **The other name tokens**: the prefixes (`mc`, `mlv`, `wpc`, `wc`) and `flag`; nothing here depends on them.
