"""P0045 (B0118, B0119): image uploads with the formats' real row sizes, and volumes by depth slice (Store MP, Direct3D).

Store_ImageUploadData and Store_ImageUploadVolume in the enhanced build against the original, with
tests/differential/test_r_state.py's device (Map gives VOL_MAP_BUF_OBJ with the case's row pitch and four rows a slice):
- 2D uploads of the formats the original handles right: the same UpdateSubresource call;
- R16G16B16A16 (10, 11): the row pitch passed is 8 bytes a texel, where the original passed 4;
- a volume's mip: one Map of subresource `mip` (the original mapped each slice z as z * levels + mip), each slice's rows
  at z * DepthPitch from the source in order, for 4-byte and 8-byte formats; one Unmap; nothing written when Map fails.
"""
import struct

import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's device is the MP build's
PATCH = "P0045"
UPDATE, MAP, UNMAP = ("com", "ID3D11DeviceContext", 48 * 8), ("com", "ID3D11DeviceContext", 14 * 8), \
    ("com", "ID3D11DeviceContext", 15 * 8)
SOURCE = bytes((i & 0xFF) for i in range(0x100))


def run(ctx, fn, args, setup, fakes=None):
    ctx.imports(rs.CRIT_IMPORTS)
    got = ctx.m.call(fn, args, "void", setup, ctx.hooks(fakes or {}), {})
    assert not isinstance(got[0], str), got[0]
    return got


def com(got, key):
    return [c for c in got[3] if c[:3] == key]


def check_2d_rows(ctx):
    original, enhanced = ctx.original("Store_ImageUploadData"), ctx.enhanced("Store_ImageUploadData")
    fakes = {"Store_ImageUploadVolume": lambda mu: None}
    for fmt, texel in ((28, 4), (41, 4), (65, 1), (85, 2), (999, 0), (10, 8), (11, 8)):
        args = [rs.IMAGE_OBJ, fmt, 0, 0, rs.PIXELS_SRC_OBJ]
        want = run(ctx, original, args, rs.image_upload_setup(False, 2, 2, 2, 8), fakes)
        got = run(ctx, enhanced, args, rs.image_upload_setup(False, 2, 2, 2, 8), fakes)
        if fmt in (10, 11):
            assert [c[8] for c in com(want, UPDATE)] == [2 * 4], com(want, UPDATE)  # the fault being fixed
            assert [c[8] for c in com(got, UPDATE)] == [2 * 8], com(got, UPDATE)
        else:
            assert com(got, UPDATE) == com(want, UPDATE), (fmt, com(got, UPDATE), com(want, UPDATE))
            assert [c[8] for c in com(got, UPDATE)] == ([2 * texel] if texel else []), fmt


def mapped_slices(got, row_pitch, rows, row, depth):
    """The bytes written into the mapped buffer, slice by slice (four rows of row_pitch a slice)."""
    out = []
    for z in range(depth):
        for y in range(rows):
            va = rs.VOL_MAP_BUF_OBJ + z * row_pitch * 4 + y * row_pitch
            out.append(b"".join(got[2].get(va + k, b"?") for k in range(row)))
    return out


def check_volume_by_depth_slice(ctx):
    enhanced = ctx.enhanced("Store_ImageUploadVolume")
    for fmt, texel, pitch in ((28, 4, 16), (28, 4, 8), (10, 8, 16), (35, 4, 8)):
        args = [rs.IMAGE_OBJ, fmt, 0, rs.PIXELS_SRC_OBJ]
        got = run(ctx, enhanced, args, rs.image_upload_setup(True, 2, 2, 2, pitch))
        maps = com(got, MAP)
        assert len(maps) == 1 and maps[0][5] == 0, maps  # subresource: the mip
        assert len(com(got, UNMAP)) == 1
        row = 2 * texel
        want = [SOURCE[i * row:(i + 1) * row] for i in range(4)]  # 2 rows x 2 slices, in order
        assert mapped_slices(got, pitch, 2, row, 2) == want, (fmt, pitch, mapped_slices(got, pitch, 2, row, 2))
    # the original: one Map per slice, the second at subresource levels + mip
    want = run(ctx, ctx.original("Store_ImageUploadVolume"), [rs.IMAGE_OBJ, 28, 0, rs.PIXELS_SRC_OBJ],
               rs.image_upload_setup(True, 2, 2, 2, 16))
    assert [c[5] for c in com(want, MAP)] == [0, 2], com(want, MAP)


def check_volume_map_refused(ctx):
    base = rs.image_upload_setup(True, 2, 2, 2, 16)

    def refused(w):
        base(w)
        w.m._com.results[MAP[1:]] = lambda call: 0x887A0005
    got = run(ctx, ctx.enhanced("Store_ImageUploadVolume"), [rs.IMAGE_OBJ, 28, 0, rs.PIXELS_SRC_OBJ], refused)
    assert not com(got, UNMAP), "unmapped a refused Map"
    assert not any(rs.VOL_MAP_BUF_OBJ <= a < rs.VOL_MAP_BUF_OBJ + 0x100 for a in got[2]), "wrote through it"


CHECKS = [check_2d_rows, check_volume_by_depth_slice, check_volume_map_refused]
