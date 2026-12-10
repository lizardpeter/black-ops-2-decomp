# Animations (`xanim`, `XAnimParts`)

What an animation holds and how to read it as key frames per bone. The reference reader is
`tools/assets/xanim.py` (`Anim.read()`, `sample()`); the Rust one, for the Forge importer, is
`tools/assets/rust/t6zone/src/xanim.rs` (`t6zone anim <exe> <zone.ff>`), checked identical in CI
(`tests/assets/test_xanims.py`, on every animation of `common_patch_mp`, `mp_hijacked` and `common_mp`: 7,143
animations, 3.3 million keys). Addresses are t6mp_msstore's; server ones are CoDMPServer_PC's, whose animation code
(`xanim/xanim_calc.cpp`, `xanim/dobj_skel.cpp`) has full symbols.

## Bones and parts

`names` lists the animation's bones (script string ids, u16, `boneCount[9]` of them). Every bone has one rotation
part and one translation part, each of a part type (PART_TYPE_* in the server's types); `boneCount[0..8]` counts the
parts of each type. Rotation parts follow `names` in order: the first `boneCount[0]` bones' rotations are of type 0,
the next `boneCount[1]` of type 1, and so on to type 4. Translation parts name their bone (an index into `names`, a
byte from `dataByte`) and come in type order 5 to 8. Measured: the rotation and the translation counts each add up
to the bone count, and every bone gets exactly one of each.

| type | name | value | stored in |
|---|---|---|---|
| 0 | `no_quat` | identity rotation (XAnimCalcParts adds the weight to w) | nothing |
| 1 | `half_quat` | (0, 0, z, w), key frames | z, w int16 per key in `randomDataShort` |
| 2 | `full_quat` | (x, y, z, w), key frames | int16[4] per key in `randomDataShort` |
| 3 | `half_quat_no_size` | (0, 0, z, w), constant | int16[2] in `dataShort` |
| 4 | `full_quat_no_size` | (x, y, z, w), constant | int16[4] in `dataShort` |
| 5 | `small_trans` | translation, key frames | `mins` float[3] and `size` float[3] in `dataInt`; u8[3] per key in `randomDataByte` |
| 6 | `trans` | translation, key frames | `mins`, `size` in `dataInt`; u16[3] per key in `randomDataShort` |
| 7 | `trans_no_size` | translation, constant | float[3] in `dataInt` |
| 8 | `no_trans` | zero translation offset | nothing |

Quaternion components are `int16 * 3.051851e-05` (1/32767), not normalised: XAnimCalcParts (server 007B3070 and
007B3E90) lerps them component by component between the two key frames around the time, with each anim's sign
flipped to the accumulated rotation's hemisphere, and XAnimNormalizeRotScaleTransArray (007B2850) normalises after
blending. A translation key is `mins + value * size` per axis, the integer value as XMLoadUByte4 / XMLoadUShort4
give it (so `size` is the step per unit, not the range).

### What the values mean

The rotation is the bone's whole local rotation (relative to its parent); the translation is an **offset added to
the model's own local translation**: CalcSkelNonRootBones (server 007A5FB0) adds `model->localTrans[bone]` to the
animated translation, then transforms it by the parent (MatrixTransformVectorQuatTransEquals). So a `no_trans`
bone keeps the model's bone length, which is why most body bones are `no_trans` (measured on `common_mp`: 82,257
`no_trans` parts; the `trans_no_size` values of the elbows and wrists are offsets of a few tenths of a unit).
Bones the animation does not list keep the model's base local values (DObjCalcBaseAnim 007A5E10). Checked by
posing `c_usa_mp_seal6_assault_fb` (faction_seals_mp) with `common_mp`'s body animations this way: standing, crouch,
prone and sprint poses come out as their names say.

## Key frames

A part with key frames starts with `tableSize` (u16 in `dataShort`): the number of keys less one. Its key frame
numbers (0 to `numframes`, ascending; `numframes` is the index of the last frame) are stored by the animation's
length, as XAnimCalcParts<unsigned_char> and <unsigned_short> and XAnimCalcNonLoopEnd (007B1BD0) read them:

- `numframes` up to 255: `tableSize + 1` bytes in `dataByte` (for a translation part, after its bone index).
- above 255, `tableSize` under 64: `tableSize + 1` u16 in `dataShort`, after `tableSize`.
- above 255, `tableSize` 64 or more: `dataShort` holds a coarse table of `((tableSize - 1) >> 8) + 2` u16 (every
  256th frame number and the last: XAnim_GetTimeIndex<unsigned_short> 007B0FF0 searches it first, then the 256 keys
  it points at), and the frame numbers themselves are `tableSize + 1` u16 in `indices`. Measured: every coarse table
  equals the frame numbers at 0, 256, ... and the last.

The streams are shared by all the parts, each read from the front in the order above (rotations, then
translations); the reader requires every stream to be used exactly, which holds on every animation measured.
`sample()` gives a part's value at any frame as XAnimCalcParts does: the frame is `numframes * time`, the keys around
it are lerped, and a rotation is then normalised.

## Notetracks

`notify` (`notifyCount` of them): {name (script string), time (0 to 1, a fraction of the animation)}. The engine
fires them as playback passes their time; `jumpcut` also makes XAnimCalcParts snap to the frame before it instead of
lerping across the cut.

## Root motion (`deltaPart`)

### Frames

`XAnimParts.numframes` (x64 +0x12; the Store loaders read it there, 1401F9670 and 1401F9300) is the index of the last
frame: the key-frame indices below run from 0 to `numframes` inclusive (measured on `common_mp`: every frame-indexed
delta part, 493 of them, ends on `numframes`).

### Delta parts (`trans`, `quat2`, `quat`)

Each part is variable-length: the loader reads its header, then the union `u` in place right after it, chosen by
the header's `size`, then, for the frames form, the indices in place after the frames struct. The header is read by
an inlined Load_Stream (the call to 140218530 is folded into each loader), so these sizes come from the loaders, not
from an allocation.

| part | loader | `size` 0 | otherwise |
|---|---|---|---|
| `XAnimPartTrans` (x64: `size` u16 +0, `smallTrans` u8 +2, `u` +8) | 1401F9770 (server Load_XAnimPartTrans 0053A380) | `frame0`: one vec3 (12 bytes) | `XAnimPartTransFrames` (1401F9670, server 0053A2D0): `mins` vec3 +0, `size` vec3 +0xC, `frames` pointer +0x18, indices in place at +0x20 |
| `XAnimDeltaPartQuat` (`size` +0, `u` +8) | 1401F9440 (server 0053A010) | `frame0`: int16[4] | frames struct (server 00539F30): `frames` pointer +0, indices in place at +8 |
| `XAnimDeltaPartQuat2` (`size` +0, `u` +8) | server 00539D40 | `frame0`: int16[2] | frames struct (server 00539C60): `frames` pointer +0, indices at +8 |

For the frames form, with `n = size + 1` key frames:

- **indices**: `n` frame numbers, ascending; uint16 when `numframes > 255`, else bytes (Load_XAnimDynamicIndicesTrans
  0053A0C0, ...DeltaQuat 00539DF0, ...DeltaQuat2 00539B20; the Store's 1401F9670 and 1401F9300 test
  `numframes < 0x100` and load `size + 1` or `size * 2 + 2` bytes).
- **translation frames** (Load_XAnimDynamicFrames 0053A200): `n` frames of three bytes when `smallTrans`, else of
  three uint16; the position is `mins + value * size`, as for the bones (XAnim_CalcPosDeltaEntire 007B0D70,
  XAnim_CalcPosDeltaDuring 007B12F0).
- **quaternion frames**: `n` frames of int16[4] (`quat`) or int16[2] (`quat2`: z and w, a yaw), over 32767 as the
  bones' (XAnim_CalcRotDeltaDuring 007B11B0 lerps the raw values; with no `quat2` the delta is (0, 32767)).

`xanim.py` gives the root motion as `root_motion` {trans, quat2, quat}, each {frames, keys} like a bone's part.

Measured on `common_mp` (4,233 animations): `trans` 124 with `frame0`, 377 with frames (14 of them `smallTrans`, one
with uint16 indices); `quat2` 85 with `frame0`, 116 with frames; no `quat`.

## Not yet

How the game chooses and blends animations (XAnimTree, the script's animtrees), additive animations
(XAnimApplyAdditives), and the left-hand grip IK the `bLeftHandGripIK` flag turns on.
