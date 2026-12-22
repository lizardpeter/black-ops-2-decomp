"""P0093 (B0076): layered world surfaces get the normal transforms their shaders expect (gfx_d3d/r_bsp.cpp).

R_SetWorldPtr_FastFile on worlds built here: one surface per worldVertFormat (and a second pair sharing vertices),
each layer's UVs turned by a known angle against the base's and half of them mirrored, the transforms stored as the
map compiler stores them, (cos, cos, sin, -sin) or for a mirrored layer (-a, a, b, b) of the matrix ((a, b), (b, -a))
(tests/assets/test_normal_transforms.py measures that on a real map). The pixel shaders' reading of the four bytes,
the matrix's rows, must then give the true matrix on every vertex a surface uses, where it doesn't in the stored data.

Also: nothing but transforms changes; the zone's own copy never does; the loader's buffer is released once; the same
world set again is left alone; no upload for a world without
transforms or without a buffer; a surface naming vertices or indices outside the world's is skipped; and everything
else the function does is the original's.
"""
import math
import random
import struct

from unicorn.x86_const import UC_X86_REG_RAX as X_RAX

import test_r_bsp as B
from com import ComModel

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0093"
NAME = "R_SetWorldPtr_FastFile"
# worldVertFormat -> (stream 1 stride, normal transforms, the last bytes) (docs/assets/maps.md)
FORMATS = [(0, 0), (4, 0), (8, 1), (8, 0), (12, 1), (16, 2), (12, 0), (16, 1), (20, 2), (16, 0), (20, 1), (24, 2)]
SURFACES, MATERIALS, SETS = B.OBJECTS + 0x6000, B.OBJECTS + 0x7000, B.OBJECTS + 0x9000
INDICES, VD1, COPY = B.OBJECTS + 0xA000, B.OBJECTS + 0x10000, B.OBJECTS + 0x20000
VERTS = 9  # vertices per surface; the last is used by no index
RELEASE = ("IUnknown", 2 * 8)


def matrix(angle, mirrored):
    c, s = math.cos(angle), math.sin(angle)
    return (c, s, s, -c) if mirrored else (c, s, -s, c)


def stored(m, mirrored):
    a, b, c, d = m
    values = (-a, -d, b, c) if mirrored else (a, d, b, c)
    return bytes(round((v + 1) / 2 * 255) for v in values)


def as_shader(raw):
    return [b / 255 * 2 - 1 for b in raw]


class World:
    def __init__(self, seed, formats, shared=True):
        r = random.Random(seed)
        self.data, self.indices, self.surfaces, self.expect = bytearray(), [], [], {}
        for f in formats:
            stride, count = FORMATS[f]
            base = len(self.data)
            for v in range(VERTS):
                vertex = bytearray(r.randbytes(stride))
                for t in range(count):
                    mirrored = r.random() < 0.5
                    m = matrix(r.uniform(-math.pi, math.pi), mirrored)
                    at = stride - 4 * (count - t)
                    vertex[at:at + 4] = stored(m, mirrored)
                    if v < VERTS - 1:
                        self.expect[base + stride * v + at] = m
                self.data += vertex
            tris = [r.sample(range(VERTS - 1), 3) for _ in range(6)] + [[0, 1, 2], [3, 4, 5], [5, 6, 7]]
            first = len(self.indices)
            self.indices += [i for t in tris for i in t]
            self.surfaces.append([f, base, len(tris), first])
            if shared:  # another surface over the same vertices
                self.surfaces.append([f, base, 2, first + 3])

    def write(self, w, vb=True):
        w.write(B.NAME, b"maps/mp/mp_test.d3dbsp\0")
        w.write(B.WORLD + 0x18, struct.pack("<i", len(self.surfaces)))
        w.write(B.WORLD + 0x220 + 0x50, struct.pack("<IIQQiIQ", len(self.data), 0, VD1, RAW["vb"] if vb else 0,
                                                     len(self.indices), 0, INDICES))
        w.write(B.WORLD + 0x458 + 0x80, struct.pack("<Q", SURFACES))
        w.write(INDICES, struct.pack(f"<{len(self.indices)}H", *self.indices))
        w.write(VD1, bytes(self.data))
        for f in range(len(FORMATS)):
            w.write(SETS + 0x20 * f + 8, bytes([f]))
            w.write(MATERIALS + 0x100 * f + 0x60, struct.pack("<Q", SETS + 0x20 * f))
        for i, (f, offset, tris, first) in enumerate(self.surfaces):
            at = SURFACES + 0x60 * i
            w.write(at + 0x1C, struct.pack("<i", offset))
            w.write(at + 0x2A, struct.pack("<Hi", tris, first))
            w.write(at + 0x30, struct.pack("<Q", MATERIALS + 0x100 * f))


RAW = {}


def run(ctx, world, vb=True, converted=None, last=0, create=True):
    """One call of the enhanced function: (uploads, released object ids in order, world's buffer after, writes)."""
    uploads = []
    model = ComModel({RELEASE: ""})

    def setup(w):
        model.install(w.m)
        RAW["vb"] = model.new("IUnknown")     # id 1: the loader's buffer
        RAW["new"] = model.new("IUnknown")    # id 2: the one Load_VertexBuffer makes here
        RAW["last"] = model.new("IUnknown")   # id 3: one made for an earlier world
        world.write(w, vb)
        if converted is not None:             # s_convertedVb1 as an earlier call left it
            w.write(converted, struct.pack("<Q", last or RAW["last"]))

    def load(mu):
        out, data, size = (ctx.m._arg(mu, i, "q") for i in range(3))
        uploads.append(bytes(mu.mem_read(data, size & 0xFFFFFFFF)))
        ctx.m.program_write(out, struct.pack("<Q", RAW["new"] if create else 0))
        return 0

    def alloc(m, mu):
        size = m._arg(mu, 1, "q")
        assert size <= 0x10000
        m.mu.reg_write(X_RAX, COPY)

    def free(m, mu):
        frees.append(m._arg(mu, 0, "q"))
        m.mu.reg_write(X_RAX, 1)

    frees = []
    ctx.imports({"kernel32.dll!VirtualAlloc": (alloc, 4), "kernel32.dll!VirtualFree": (free, 3)})
    fakes = {"DB_FindXAssetHeader": B.find_world, "Load_VertexBuffer": load}
    got = ctx.m.call(ctx.enhanced(NAME), [B.NAME], "void", setup, ctx.hooks(fakes), {})
    assert not (isinstance(got[0], str) and got[0].startswith("fault")), got[0]
    released = [c[3] for c in got[3] if c[0] == "com"]
    assert len(frees) in (0, 1) and all(f == COPY for f in frees)
    writes = got[2]
    zone = [a for a in writes if VD1 <= a < VD1 + len(world.data) or INDICES <= a < VD1 or SURFACES <= a < INDICES]
    assert not zone, f"the zone's data was written at {zone[:4]}"
    field = B.WORLD + 0x220 + 0x60
    vb_after = bytearray(struct.pack("<Q", RAW["vb"] if vb else 0))
    for i in range(8):
        vb_after[i:i + 1] = writes.get(field + i, vb_after[i:i + 1])
    return uploads, released, struct.unpack("<Q", vb_after)[0], writes


def static_address(ctx):
    """s_convertedVb1's address: where, outside the world, a first call leaves the new buffer's pointer."""
    *_, writes = run(ctx, World(1, [2]))
    want = struct.pack("<Q", RAW["new"])
    hits = [a for a in writes if not B.OBJECTS <= a < B.OBJECTS + 0x200000 and a % 8 == 0
            and all(writes.get(a + i, b"\0") == want[i:i + 1] for i in range(8))]
    assert len(hits) == 1, [hex(a) for a in hits]
    return hits[0]


def check_shaders_get_the_true_matrix(ctx):
    checked = wrong_before = 0
    for seed in range(14):
        world = World(seed, range(len(FORMATS)))
        uploads, released, vb, _ = run(ctx, world)
        assert len(uploads) == 1 and released == [1] and vb == RAW["new"]
        out = uploads[0]
        for at, m in world.expect.items():
            got = as_shader(out[at:at + 4])
            assert max(abs(g - e) for g, e in zip(got, m)) < 0.005, f"vd1+{at:#x}: {got} for {m}"
            wrong_before += max(abs(g - e) for g, e in zip(as_shader(world.data[at:at + 4]), m)) > 0.1
            checked += 1
        touched = {at + i for at in world.expect for i in range(4)}
        rest = [i for i in range(len(out)) if i not in touched and out[i] != world.data[i]]
        assert len(out) == len(world.data) and not rest, f"other bytes changed: {rest[:4]}"
    assert checked > 1000 and wrong_before > checked * 0.9, (checked, wrong_before)


def check_a_world_is_converted_once(ctx):
    static = static_address(ctx)
    world = World(3, [2, 5, 11])
    # the world set again (a map restart): its buffer is the converted one
    uploads, released, vb, _ = run(ctx, world, converted=static, last=RAW["vb"])
    assert (uploads, released, vb) == ([], [], RAW["vb"])
    # another world: only its own loader's buffer goes. The converted one is the other world's, which may still be
    # loaded, and is released with it (P0094, test_world_release.py)
    uploads, released, vb, _ = run(ctx, world, converted=static)
    assert len(uploads) == 1 and released == [1] and vb == RAW["new"]


def check_nothing_to_convert(ctx):
    for world, vb in ((World(4, [0, 1, 3, 6, 9]), True), (World(5, []), True), (World(6, [2, 5]), False)):
        uploads, released, after, _ = run(ctx, world, vb)
        assert (uploads, released, after) == ([], [], RAW["vb"] if vb else 0)
    # the upload fails: the loader's buffer stays
    uploads, released, after, _ = run(ctx, World(7, [2]), create=False)
    assert len(uploads) == 1 and released == [] and after == RAW["vb"]


def check_bad_surfaces_are_skipped(ctx):
    good = World(8, [2, 8], shared=False)
    for change in ((1, len(good.data)), (1, -4), (3, len(good.indices) - 3), (3, -1)):
        world = World(8, [2, 8], shared=False)
        world.surfaces[1][change[0]] = change[1]
        uploads, *_ = run(ctx, world)
        first = VERTS * FORMATS[2][0]
        assert len(uploads) == 1 and uploads[0][first:] == bytes(world.data[first:]), change
        for at, m in world.expect.items():
            if at < first:
                assert max(abs(g - e) for g, e in zip(as_shader(uploads[0][at:at + 4]), m)) < 0.005


def check_rest_is_the_original(ctx):
    fakes, observe = {"DB_FindXAssetHeader": B.find_world}, {"DB_FindXAssetHeader": "isbi"}
    for p in B.params():
        a, b = (ctx.m.call(fn(NAME), [B.NAME], "void", B.setup(ctx.build, *p), ctx.hooks(fakes), ctx.hooks(observe))
                for fn in (ctx.original, ctx.enhanced))
        assert ctx.canon.writes(a[2]) == ctx.canon.writes(b[2]), p
        assert [c[1:] for c in a[3]] == [c[1:] for c in b[3]], p


CHECKS = [check_shaders_get_the_true_matrix, check_a_world_is_converted_once, check_nothing_to_convert,
          check_bad_surfaces_are_skipped, check_rest_is_the_original]
