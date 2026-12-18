"""P0052 (B0040): RB_DrawTriangles_Internal packs each vertex normal from its own x, y and z (Store MP).

On tests/differential/test_r_state.py's three-vertex triangle command, with sets of normals written over its own
(axes, diagonals, out-of-range values that clamp, a zero vector), the enhanced build's packed normals are the
server's 10:10:10 packing of (x, y, z): each component clamped to [-1, 1], times 511 << 0, 10 or 20, rounded to nearest
and masked to bits 0-9, 10-19 and 20-29. Every other write (positions, colours, texture coordinates, indices, the counts) is the
original's. (Here the original packs 0 for every normal: the emulator's image holds g_keepXYZ before the CRT's dynamic
initialisation, all zero.)
"""
import struct

import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machine is the MP build's
PATCH = "P0052"
NAME = "RB_DrawTriangles_Internal"
FAKES = {"RB_EndTessSurface": lambda mu: None, "Store_Set3DView": lambda mu: None,
         "RB_SetTessTechnique": lambda mu: None}
ARGS = [rs.MAT_OBJ, 2, 3, rs.CMD_BUF_DATA_OBJ + 0x90, 3, rs.CMD_BUF_DATA_OBJ + 0x18, rs.CMD_BUF_DATA_OBJ + 0x48,
        rs.CMD_BUF_DATA_OBJ + 0x6C, rs.CMD_BUF_DATA_OBJ + 0x78]
NORMAL_SETS = [
    [(1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)],
    [(-1.0, 0.0, 0.0), (0.0, -1.0, 0.0), (0.0, 0.0, -1.0)],
    [(0.577, 0.577, 0.577), (-0.5, 0.25, 1.0), (0.0, -1.0, 0.5)],
    [(2.0, -3.0, 0.75), (0.0, 0.0, 0.0), (0.3, -0.7, -0.648)],
]


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def pack(n):
    out = 0
    for k, c in enumerate(n):
        c = min(max(f32(c), -1.0), 1.0)
        # scaled straight to the field's place (511 << 10k) and masked, as Float4PackNormPacked32X does: cvtss2si rounds
        # to nearest even, as Python's round does
        q = round(f32(c * f32(511.0 * (1 << (10 * k)))))
        out |= (q & 0xFFFFFFFF) & (0x3FF << (10 * k))
    return out


def setup(normals):
    base = rs.batch7_draw_setup("tris", False)

    def run(w):
        base(w)
        for v, n in enumerate(normals):
            w.write(rs.CMD_BUF_DATA_OBJ + 0x48 + v * 12, struct.pack("<3f", *n))
    return run


def dword(writes, va):
    return struct.unpack("<I", b"".join(writes[va + i] for i in range(4)))[0]


def check_normals_packed_from_xyz(ctx):
    for normals in NORMAL_SETS:
        s = setup(normals)
        want = ctx.m.call(ctx.original(NAME), ARGS, "void", s, ctx.hooks(FAKES), {})
        got = ctx.m.call(ctx.enhanced(NAME), ARGS, "void", s, ctx.hooks(FAKES), {})
        assert not isinstance(want[0], str) and not isinstance(got[0], str), (want[0], got[0])
        w, g = dict(want[2]), dict(got[2])
        # GfxVertex: the packed normal sits 0xC bytes after the colour (0xFF001122 + v)
        colours = {dword(g, va): va for va in g if va % 4 == 0 and all(va + i in g for i in range(4))}
        for v, n in enumerate(normals):
            normal_va = colours[0xFF001122 + v] + 0xC
            assert dword(g, normal_va) == pack(n), (n, hex(dword(g, normal_va)), hex(pack(n)))
            # the journal is kept in 8-byte blocks, so the texture coordinate beside the normal comes with it: it
            # must still be this vertex's own
            assert struct.unpack("<f", struct.pack("<I", dword(g, normal_va - 4)))[0] == 0.25 * v, v
            for i in range(-4, 4):
                w.pop(normal_va + i, None)
                g.pop(normal_va + i, None)
        cg, cw = ctx.canon.writes(g), ctx.canon.writes(w)
        assert cg == cw, (normals, [x for x in cg if x not in cw][:6], [x for x in cw if x not in cg][:6])


CHECKS = [check_normals_packed_from_xyz]
