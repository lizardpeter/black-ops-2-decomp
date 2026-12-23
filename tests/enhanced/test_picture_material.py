"""P0160 (B0232): a downloaded picture shows before the zone with the scratch images' materials is loaded (Store MP and
ZM; Zombies' menus). The faithful function's inputs, plus the materials' contents."""
import struct

import faithful_cases as F  # noqa: F401  (puts tests/differential on the path)
import test_lui_customelements as L

BUILDS = L.BUILDS
PATCH = "P0160"
NAME = "LUIElement_ImageViewerLayout@LUI"


def run(ctx, fn, **kw):
    """The element's material and flags after the call, and the writes."""
    got = ctx.m.call(fn, L.ARGS, "void", L.setup(**kw), ctx.hooks(L.FAKES), ctx.hooks(L.OBSERVE))
    assert got[0] is None, got[0]
    word = lambda at, n, was: b"".join(got[2].get(at + i, was[i:i + 1]) for i in range(n))
    return (struct.unpack("<Q", word(L.ELEMENT, 8, struct.pack("<Q", 0x1234)))[0],
            struct.unpack("<I", word(L.ELEMENT + 0x14, 4, b"\xFF" * 4))[0], got[2], got[3])


def check_picture_unchanged_with_its_material(ctx):
    for kw in ({}, {"slot": 31}, {"kind": 1}, {"is_ready": False}, {"has_picture": False}):
        assert run(ctx, ctx.original(NAME), **kw) == run(ctx, ctx.enhanced(NAME), **kw), kw


def check_picture_without_its_material(ctx):
    for kw in ({"shows": L.OTHER_IMAGE}, {"found": 0}):
        assert run(ctx, ctx.original(NAME), **kw)[0] in (L.MATERIAL, 0x1234), "the default material, or none"
        seen = set()
        for slot in (0, 5, 31):
            at, flags, writes, calls = run(ctx, ctx.enhanced(NAME), slot=slot, **kw)
            assert at not in (L.MATERIAL, L.CURSOR, 0x1234, 0) and flags == 0xFFFFFFFD
            made = b"".join(writes.get(at + i, b"\0") for i in range(0x88))
            texture, = struct.unpack_from("<Q", made, 0x68)
            want = bytearray((i * 7 + (L.CURSOR >> 12)) & 0xFF for i in range(0x88))
            want[0x54:0x56] = b"\1\0"
            want[0x60:0x70] = struct.pack("<QQ", L.CURSOR + 0x900, texture)
            assert made == bytes(want), "ui_cursor's, but for the texture table"
            assert (b"".join(writes.get(texture + i, b"\0") for i in range(9)) == struct.pack("<IccBBB", 0xA0AB1041, b"c", b"p", 0x6A, 0, 0)
                    and struct.unpack("<Q", b"".join(writes.get(texture + 16 + i, b"\0") for i in range(8)))[0] == L.IMAGE)
            seen |= {at, texture}
        assert len(seen) == 6, "one of its own for each scratch image"


def check_picture_with_nothing_to_copy(ctx):
    for kw in ({"cursor": 0}, {"slot": 32}, {"slot": -1}):
        for found in (0, L.MATERIAL):
            assert (run(ctx, ctx.original(NAME), found=found, shows=L.OTHER_IMAGE, **kw)[:2] ==
                    run(ctx, ctx.enhanced(NAME), found=found, shows=L.OTHER_IMAGE, **kw)[:2]), kw


CHECKS = [check_picture_unchanged_with_its_material, check_picture_without_its_material, check_picture_with_nothing_to_copy]
