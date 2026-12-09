# Animations (`xanim`, `XAnimParts`)

Started with the root-motion ("delta") parts, which the views (tools/assets/view.py) now read the way the loaders
lay them out. Addresses are t6mp_msstore's; server ones are CoDMPServer_PC's.

## Frames

`XAnimParts.numframes` (x64 +0x12; the Store loaders read it there, 1401F9670 and 1401F9300) is the index of the last
frame: the key-frame indices below run from 0 to `numframes` inclusive (measured on `common_mp`: every frame-indexed
delta part, 493 of them, ends on `numframes`).

## Delta parts (`XAnimParts.deltaPart`: `trans`, `quat2`, `quat`)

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
  three uint16. Measured: the values span the quantisation range (0 and 65535 on a two-key part), and
  `mins` / `size` are vec3s, consistent with `position = mins + frame / max * size`. *Unverified*: the
  reconstruction formula; to be confirmed from the code that samples the delta (XAnim's delta functions).
- **quaternion frames**: `n` frames of int16[4] (`quat`) or int16[2] (`quat2`, a rotation about one axis).

Measured on `common_mp` (4,233 animations): `trans` 124 with `frame0`, 377 with frames (14 of them `smallTrans`, one
with uint16 indices); `quat2` 85 with `frame0`, 116 with frames; no `quat`.

## Not yet

How animations are chosen, blended and played (notetracks, the per-bone data in XAnimParts' data arrays), and the
exact formulas that turn the stored values into positions and rotations.
