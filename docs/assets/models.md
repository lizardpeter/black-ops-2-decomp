# Models (`xmodel`, `XModel`)

What a Store model holds and how to read it as a mesh: bones, levels of detail, and per surface the vertices,
triangles and skin weights. The reference reader is `tools/assets/xmodel.py` (`Model.read()`); the Rust one, for the
Forge importer, is `tools/assets/rust/t6zone/src/xmodel.rs` (`t6zone model <exe> <zone.ff>`). Offsets are the Store's
x64 ones, from tools/assets/layout.py, checked against the loaders (docs/assets/loader-translation.md). Server
addresses are CoDMPServer_PC's, whose renderer and model code have full symbols.

## Bones

`XModel`: `numBones` (+0x08), `numRootBones` (+0x09), then per bone `localBoneNames` (script string ids, u16),
and per non-root bone (`numBones - numRootBones` of them) `localParentList` (u8), `localQuats` (int16[4]),
`localTrans` (float[3]); and per bone `baseMat` (DObjAnimMat: quat float[4], trans float[3], transWeight).

- The roots come first. A non-root bone `i` (entry `k = i - numRootBones`) has parent `i - localParentList[k]`
  (XModelCalcBasePose 007BBF80: `pfVar1 + *parentList * -8`, one DObjAnimMat being 8 floats back per step), so a
  parent always comes before its child (measured on every model of the zones below).
- `localQuats` are int16 over 32767 (`* 3.051851e-05`, the same function), x y z w.
- `localTrans` holds a float[3] per non-root bone, packed: XModelCalcBasePose steps 3 floats per bone and the
  values agree with baseMat only so. The loaders allocate 16 bytes per bone (Store 1401FCDC0 and server Load_XModel:
  `(numBones - numRootBones) * 0x10`); the last quarter is zero in every model measured (249 in `common_mp` and
  `mp_hijacked`).
- `baseMat` is the base pose in model space. XModelCalcBasePose computes it from the locals: roots get quat
  (0, 0, 0, 1), trans 0, transWeight 2; every other bone the parent's quat times its own (that function's formula,
  `Model.base_pose`), transWeight `2 / |quat|^2` (quat w set to 1 and weight 2 when `|quat|^2 <= 0.001`), and trans
  its local translation transformed by the parent (MatrixTransformVectorQuatTrans 00480D30: the vector rotated by the
  quat scaled by transWeight, plus the parent's trans). **Measured: rebuilt this way, every model's base pose equals
  its stored baseMat** (2,640 models in `common_mp`, `mp_hijacked`, `common_patch_mp`, `code_post_gfx_mp`), with one
  exception in the data itself: `viewmodel_hands_no_model` (`common_mp`, no surfaces) stores all-zero local
  translations next to a real baseMat. The vertices are in baseMat's space, so the importer uses baseMat as the
  bind pose.
- Bone names are script strings: the zone's script string list by the id (`ZoneLoad.script_strings`).

## Levels of detail and surfaces

`numsurfs` (+0x0A) surfaces in `surfs` (XSurface, 0x50 bytes on x64), with `materialHandles[i]` the material of
surface `i`. `numLods` (+0xC4) entries of `lodInfo` (XModelLodInfo: `dist`, `numsurfs`, `surfIndex`): level `n`
draws surfaces `surfIndex .. surfIndex + numsurfs` from distance `dist`.

`XSurface`: `vertCount`, `triCount`, `triIndices` (`triCount * 3` u16, indices into the surface's own vertices),
`verts0` (`vertCount` GfxPackedVertex), `vertListCount` and `vertList` (rigid binding), `vertInfo` (weighted
binding).

## Vertices (GfxPackedVertex, 32 bytes)

The layout `VERTDECL_PACKED` declares (docs/assets/rendering.md, "Vertex formats"):

| offset | field | format |
|---:|---|---|
| 0x00 | `xyz` | float[3]: position in model space, in the base pose |
| 0x0C | `binormalSign` | float: the sign that rebuilds the binormal from normal and tangent |
| 0x10 | `color` | R8G8B8A8_UNORM |
| 0x14 | `texCoord` | R16G16_FLOAT (two halves) |
| 0x18 | `normal` | packed unit vector |
| 0x1C | `tangent` | packed unit vector |

A packed unit vector holds three signed 10-bit fields, x in bits 0-9, y in 10-19, z in 20-29, each over 511: the
skinning code decodes them with DirectXMath's constants (R_SkinXSurfaceWeightSse 00AAA170: AND sse_DecN4Mask
`{3FF, FFC00, 3FF00000}`, XOR g_XMXorDec4 `{200, 80000, 20000000}` (00B8F5B0), convert, ADD sse_DecN4Add `{-512,
-524288, -536870912}`, MUL sse_DecN4Mul `{1/511, 1/(511·1024), 1/(511·1024²)}`), so a component is
`((field ^ 0x200) - 512) / 511`. Measured: every normal decodes to unit length within 0.02.

## Skin weights

A surface binds its vertices one of two ways.

- **Rigid** (`vertListCount` > 0): each XRigidVertList binds its `vertCount` vertices, in order, to one bone;
  `boneOffset` is a byte offset into the 64-byte DObjSkelMats, so the bone is `boneOffset / 64` (R_SkinXSurfaceRigid
  00AA9650 adds it to the bone matrices).
- **Weighted** (no vertex lists): `vertInfo.vertCount[4]` counts the vertices with one, two, three and four bones,
  stored in that order, and `vertInfo.vertsBlend` holds u16 records for them in the same order:
  `[b0]`, `[b0, b1, w1]`, `[b0, b1, w1, b2, w2]`, `[b0, b1, w1, b2, w2, b3, w3]` (Load_XSurfaceVertexInfo 0053B2A0
  loads `vertCount[0] + 3·[1] + 5·[2] + 7·[3]` of them; R_SkinXSurfaceWeight 00AAB460 skins the four groups in
  order; the two- and three-bone kernels 00AAA170 and 00AAA850 read the bones as offsets and the weights at the
  positions above). Bones are byte offsets into the DObjSkelMats (`/ 64`); weights are u16 times sse_weightScale
  `1/65536` (00D2D5F0), and b0 gets `1 - w1 - w2 - w3`.

Measured: every vertex gets exactly one weight list, every bone falls inside the model, b0's share is never negative
(2,640 models; 70 weighted and 3,963 rigid surfaces, 1.85 million vertices).

## Checks

`tests/assets/test_xmodels.py` (CI) checks all of the above on every model of the CI zones (`xmodel.check`), and
that `t6zone model` reads every model value for value as xmodel.py does (also checked by hand on `common_mp`:
481 models, 57 surfaces with several bones per vertex).

## Not yet

Collision (`collSurfs`, `collmaps`), `partClassification` and the hit locations, physics presets and constraints,
and how the attachment of models to each other (DObj) composes skeletons.
