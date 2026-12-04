# Rendering at runtime: what the original shaders are fed

How the Store renderer turns material and technique data into D3D11 state and shader inputs. Everything here comes
from reconstructed functions that pass the native replay on all three Store exes (`tests/verify_store_*.py`) or the
MP differential tests (`tests/differential/test_r_state.py`); the source is in `src/gfx_d3d/*_store.cpp`, one file per original source file, with the shared declarations in `include/gfx_d3d/r_store_local.h`
and `src/gfx_d3d/r_state_store.cpp`, the layouts `include/gfx_d3d/r_pipeline_state_store.h` and `r_state_store.h`.
Addresses are Store MP; the names are the server's.

## Material layout (x64)

`Material` (0x88): `info.name` 0x00, `info.surfaceTypeBits` 0x1C, `stateBitsEntry[36]` 0x30 (per technique type),
`textureCount` 0x54, `constantCount` 0x55, `stateBitsCount` 0x56, `techniqueSet` 0x60, `textureTable` 0x68,
`constantTable` 0x70, `stateBitsTable` 0x78. `MaterialTechniqueSet` (0x130): `techniques[36]` from 0x10.
`MaterialTechnique`: `passCount` 0x0A, `passArray` from 0x10, 0x28 bytes each. `MaterialPass`: `vertexDecl` 0x00,
`vertexShader` 0x08, `pixelShader` 0x10, `perPrimArgCount` 0x18, `perObjArgCount` 0x19, `stableArgCount` 0x1A,
`customSamplerFlags` 0x1B, `args` 0x20. `MaterialTextureDef` (0x18): `nameHash`, `samplerState` 0x06,
`isMatureContent` 0x08, `image` 0x10. `MaterialConstantDef` (0x20): `nameHash`, `name[12]`, `literal[4]` 0x10.

## Passes and arguments

`R_SetupPass` (140774620): the pass is `technique->passArray[passIndex]`; its state bits are
`material->stateBitsTable[passIndex + material->stateBitsEntry[techType]]`; then the pixel shader, then the stable
arguments. A pass's `args` hold the per-primitive arguments, then the per-object ones, then the stable ones.

`MaterialShaderArgument` (0x10): `type` u16, `location` u16 (a byte offset into the constant buffer, or texture index
and sampler index as two bytes), `size` u16, `buffer` u16 (constant buffer 0–3), then 8 bytes: a pointer to literal
floats, a code constant (`index` u16, `firstRow` u8, `rowCount` u8), a code sampler index, or a name hash.

| type | name | what the game does (function) |
|---:|---|---|
| 0 | `MTL_ARG_MATERIAL_VERTEX_CONST` | finds the `MaterialConstantDef` with the argument's name hash in `constantTable` and copies `size` bytes of its `literal` (R_SetPassShaderStableArguments 140774090) |
| 1 | `MTL_ARG_LITERAL_VERTEX_CONST` | copies `size` bytes from the argument's literal pointer (same) |
| 2 | `MTL_ARG_MATERIAL_PIXEL_SAMPLER` | finds the `MaterialTextureDef` by name hash in `textureTable`, binds its image and sampler state (same) |
| 3 | `MTL_ARG_CODE_VERTEX_CONST` | copies code constant `index` (a vector, or `rowCount` rows of a code matrix from `firstRow`) (R_SetVertexShaderConstantFromCode 140773B90) |
| 4 | `MTL_ARG_CODE_PIXEL_SAMPLER` | binds code texture `codeSampler` with its code sampler state; a missing one is a drop error (R_SetupPassPerObjectArgs 140773CF0) |
| 5 | `MTL_ARG_CODE_PIXEL_CONST` | copies code constant `index`, `rowCount` × 16 bytes (R_SetPassPixelShaderStableArguments 140773EA0) |
| 6 | `MTL_ARG_MATERIAL_PIXEL_CONST` | as type 0, for the pixel shader (same) |
| 7 | `MTL_ARG_LITERAL_PIXEL_CONST` | as type 1, for the pixel shader (same) |

Within each list the game handles the types in ascending order and stops at the first it doesn't expect, so the
importer must keep that order. The name-hash lookups have no end check (bugs.tsv B0032): a hash missing from the
table is a broken material, not something to search past.

**Mature content:** if a texture def has `isMatureContent`, the back end's `hideMatureContent` is set and the
material's `surfaceTypeBits & 0xE0000000` is above 0x20000000, the grey image is bound instead (140774090).

## Constant buffers

Four buffers, 0x990, 0x410, 0x200 and 0xC0 bytes; dirty ones are re-uploaded whole before each draw
(R_DrawIndexedPrimitive 1407664D0). Buffer 3 holds per-object data: the static-model instance matrix
(R_DrawStaticModelSurf 1407756A0) and the reflection probe's lighting at offset 0x80 (R_SetReflectionProbe 140766320).

## Code constants

211 vector constants (`CONST_SRC_CODE_*`, numbered as in the server's `MaterialConstantSource`), then 32 matrices from
211 in groups of four: the matrix, its inverse, its transpose, its inverse transpose (world, view, projection,
world-view, view-projection, world-view-projection, shadow lookup, world outdoor lookup), each derived on demand from
the others (R_GetCodeMatrix 1407660F0). Verified values:

| constant | value | function |
|---|---|---|
| 17 `RENDER_TARGET_SIZE` | width, height, 1/width, 1/height | R_UpdateViewport 140766DD0 |
| 25 `GAMETIME` | sin(2πf), cos(2πf), f, t, where t is the scene's float time and f its fractional part | R_BeginView 1407650C0 |
| 62 `VIEWPORT_DIMENSIONS` | vw/rtw/2, −vh/rth/2, 0, 1 | R_UpdateViewport |
| 63 `VIEWPORT_BIAS` | vx/rtw + vw/rtw/2, vy/rth + vh/rth/2, 0, 0 | R_UpdateViewport |
| 44, 45, 205–210 | debug overrides from `r_debugShader`, `r_colorMap`, `r_alphaMap`, `r_normalMap`, `r_specularMap`, `r_glossMap`, `r_occlusionMap` (zero by default) | R_InitCmdBufSourceState 1407645E0, R_SetDebugShaderFeatures 1407647D0 |
| view matrix | the view matrix with the eye offset applied to its last row | R_DeriveCodeMatrix 140765F10 |
| projection | the projection; with the depth hack (`depthHackFlags` 0x40000000) row 3 column 2 is `depthHackNearClip`; divided by m[2][3] unless that is 0 or 1 | R_DeriveProjectionMatrix 1407653C0 |
| world outdoor lookup | world × `gfxDrawConsts.outdoorLookupMatrix`, plus that matrix applied to (0, 0, −`r_outdoorAwayBias`) in world space with `r_outdoorDownBias` added to z | R_GenerateWorldOutdoorLookupMatrix 140765B50 |

World positions are drawn relative to the eye (`eyeOffset`, Store_Set3DView 140764FC0).

## Code textures

55 code texture slots (`TEXTURE_SRC_CODE_*`). Each view binds the sun shadow map in slot 33 and the spot shadow map in
slot 34 (R_DrawCall 1407671A0). Reflection probes go to texture slot 15 with sampler state 0x72 when the pass's
`customSamplerFlags & 1` is set (R_SetReflectionProbe).

## State bits to D3D11 state

`GfxStateBits.loadBits[0]` (R_HW_CreateBlendState 1407665C0, Store_CreateStateBits 140719AB0):

- blend enabled if bits 8–10 are non-zero; source factor bits 0–3, destination 4–7, operation 8–10; alpha source
  16–19, destination 20–23, operation 24–26; factors map through {0,1,2,3,4,5,6,7,8,9,10,0,1,1,3,2}, operations
  through {1,1,2,3,4,5,0,0} (D3D11 enum values);
- colour writes (RGB) if bit 27, alpha writes if bit 28;
- cull mode bits 14–15 through {1,1,3,2} (none, none, back, front); bit 31 set is wireframe, clear is solid fill.

`loadBits[1]` (R_HW_CreateDepthStencilState 1407666D0):

- depth test enabled unless bit 1; depth write bit 0; depth function bits 2–3 through {8,5,3,7};
- polygon offset bits 4–5: 0–2 is a depth bias of value × 256 and a slope of value; 3 is the shadow-map offset from
  `sm_polygonOffsetBias` and `sm_polygonOffsetScale` (both negated);
- stencil enabled by bit 6, with a read mask of 0xFF; front ops at bits 8 (pass), 11 (fail), 14 (depth fail),
  function at 17, through {1..8} (D3D11 values); bit 7 makes it two-sided with the back ops from bit 20 (pass), 23,
  26 and function 29; without bit 7 the back face copies the front.

## Sampler states

A sampler state byte (R_HW_ForceSamplerState 14072AF10): filter bits 0–2, mip filter bit 4, clamp (else wrap) for U,
V, W in bits 5, 6, 7. The D3D11 filter comes from a table indexed by `r_texFilterQuality` (0–2), the filter and the
mip bit; maximum anisotropy is 2 to the power of the quality; LOD range is unlimited.

## Depth

The engine draws with reversed depth: the world in [0, 0.984375] and the first-person view model (and the "full"
range) in [0.984375, 1] (R_ChangeDepthRange 14072B110).

## Vertex formats

Each pass's vertex declaration is built for all 20 `MaterialVertexDeclType`s from the shader's stream routing
(Load_BuildVertexDecl 140719F20, Material_BuildVertexDecl 140719DA0). The source table (Store 1409182F0, checked
byte for byte) gives each source's stream, byte offset and DXGI format. World surfaces read stream 0 from the world's
`vd0` and stream 1 from `vd1` with the strides in the last column (Store 14091D598 and 14091C5D8;
R_SetStreamsForBspSurface 140776890).

| type | source → stream:offset format | world strides (vd0 / vd1) |
|---|---|---|
| 0 `VERTDECL_GENERIC` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R32G32_FLOAT; NORMAL → 0:28 R10G10B10A2_UNORM | 0 / 0 |
| 1 `VERTDECL_PACKED` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM | 0 / 0 |
| 2 `VERTDECL_PACKED_LMAP_VC` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 2:0 R8G8B8A8_UNORM | 0 / 0 |
| 3 `VERTDECL_WORLD` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R32G32_FLOAT; NORMAL → 0:28 R10G10B10A2_UNORM; TANGENT → 0:32 R10G10B10A2_UNORM; TEXCOORD_1 → 0:36 R32G32_FLOAT | 44 / 0 |
| 4 `VERTDECL_PACKED_WORLD` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM | 36 / 0 |
| 5 `VERTDECL_PACKED_WORLD_T1N0` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16_FLOAT | 36 / 4 |
| 6 `VERTDECL_PACKED_WORLD_T1N1` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16_FLOAT; NORMAL_TRANSFORM_0 → 1:4 R8G8B8A8_UNORM | 36 / 8 |
| 7 `VERTDECL_PACKED_WORLD_T2N0` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16B16A16_FLOAT | 36 / 8 |
| 8 `VERTDECL_PACKED_WORLD_T2N1` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16B16A16_FLOAT; NORMAL_TRANSFORM_0 → 1:8 R8G8B8A8_UNORM | 36 / 12 |
| 9 `VERTDECL_PACKED_WORLD_T2N2` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16B16A16_FLOAT; NORMAL_TRANSFORM_0 → 1:8 R8G8B8A8_UNORM; NORMAL_TRANSFORM_1 → 1:12 R8G8B8A8_UNORM | 36 / 16 |
| 10 `VERTDECL_PACKED_WORLD_T3N0` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16B16A16_FLOAT; TEXCOORD_3 → 1:8 R16G16_FLOAT | 36 / 12 |
| 11 `VERTDECL_PACKED_WORLD_T3N1` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16B16A16_FLOAT; TEXCOORD_3 → 1:8 R16G16_FLOAT; NORMAL_TRANSFORM_0 → 1:12 R8G8B8A8_UNORM | 36 / 16 |
| 12 `VERTDECL_PACKED_WORLD_T3N2` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16B16A16_FLOAT; TEXCOORD_3 → 1:8 R16G16_FLOAT; NORMAL_TRANSFORM_0 → 1:12 R8G8B8A8_UNORM; NORMAL_TRANSFORM_1 → 1:16 R8G8B8A8_UNORM | 36 / 20 |
| 13 `VERTDECL_PACKED_WORLD_T4N0` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16B16A16_FLOAT; TEXCOORD_3 → 1:8 R16G16B16A16_FLOAT | 36 / 16 |
| 14 `VERTDECL_PACKED_WORLD_T4N1` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16B16A16_FLOAT; TEXCOORD_3 → 1:8 R16G16B16A16_FLOAT; NORMAL_TRANSFORM_0 → 1:16 R8G8B8A8_UNORM | 36 / 20 |
| 15 `VERTDECL_PACKED_WORLD_T4N2` | POSITION → 0:0 R32G32B32A32_FLOAT; COLOR → 0:16 R8G8B8A8_UNORM; TEXCOORD_0 → 0:20 R16G16_FLOAT; NORMAL → 0:24 R10G10B10A2_UNORM; TANGENT → 0:28 R10G10B10A2_UNORM; TEXCOORD_1 → 0:32 R16G16_UNORM; TEXCOORD_2 → 1:0 R16G16B16A16_FLOAT; TEXCOORD_3 → 1:8 R16G16B16A16_FLOAT; NORMAL_TRANSFORM_0 → 1:16 R8G8B8A8_UNORM; NORMAL_TRANSFORM_1 → 1:20 R8G8B8A8_UNORM | 36 / 24 |
| 16 `VERTDECL_POS_TEX` | POSITION → 0:0 R32G32B32A32_FLOAT; TEXCOORD_0 → 0:12 R32G32_FLOAT | 0 / 0 |
| 17 `VERTDECL_PARTICLECLOUD` | POSITION → 0:0 R16G16B16A16_SNORM | 0 / 0 |
| 18 `VERTDECL_POS_COLOR` | POSITION → 0:0 R32G32B32_FLOAT; COLOR → 0:12 R8G8B8A8_UNORM | 0 / 0 |
| 19 `VERTDECL_POS_FP16TEX` | POSITION → 0:0 R32G32B32_FLOAT; TEXCOORD_0 → 0:12 R16G16_FLOAT | 0 / 0 |

Static models are drawn once per instance with the instance matrix in constant buffer 3: the axes scaled by the
instance scale, transposed, with the origin minus the lighting origin when the surface has a cull distance
(R_DrawStaticModelSurf 1407756A0).
