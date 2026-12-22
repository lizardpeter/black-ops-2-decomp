"""P0107 (B0107 to B0109, B0201): the playlist population picture from any data (Store MP, Direct3D build)."""
import math
import struct
import zlib

import faithful_cases as fc
import test_r_state as rs
from test_video_textures import play, written

BUILDS = ["t6mp_msstore"]
PATCH = "P0107"
NAME = "UI_GeneratePlaylistPopulationTextureInternal"
PIXELS = rs.POP_PIXELS
POINTS = 0x60000 // 6


def grid(lat, lon):
    trunc = lambda v: int(v) & 0x3FF
    return trunc(lon * 0.028444445 + 512.0), trunc(lat * 0.056888889 + 512.0)


def picture(points):
    """What should be drawn: {(x, y): grey}."""
    cells = {}
    for lat, lon, n in points:
        cells[grid(lat, lon)] = cells.get(grid(lat, lon), 0) + n
    mean = sum(cells.values()) / len(cells)
    shown = {k: v for k, v in cells.items() if v}
    dev = math.sqrt(sum((v - mean) ** 2 for v in shown.values()) / max(len(cells) - 1, 1))
    z = lambda v: min(1.0, max(-1.0, (v - mean) / dev)) if dev else 0.0
    return {k: int(z(v) * 63.0 + 128.0) for k, v in shown.items()}


def drawn(got, width=1024, height=1024):
    out = {}
    for a, b in got[2].items():
        if PIXELS <= a < PIXELS + width * height * 4 and b != b"\0" and (a - PIXELS) % 4 == 0:
            i = (a - PIXELS) // 4
            out[(i % width, 0x3FF - i // width)] = b[0]
    return out


def show(ctx, data, **kw):
    return play(ctx, NAME, [rs.PLAY_IMAGE, rs.POP_DATA], rs.pop_setup(data, **kw))


def check_population_every_point_counts(ctx):
    for points in (rs._POP_POINTS, rs._POP_POINTS[:1], rs._POP_POINTS[:3], [(100, 100, 4)] * 6,
                   [(i * 37 % 9000, i * 91 % 18000 - 9000, i % 7) for i in range(60)]):
        for count in (None, len(points) + 5) if len(points) == 3 else (None,):
            got, want = drawn(show(ctx, rs.pop_payload(points, count))), picture(points)
            assert set(got) == set(want), (len(points), count, set(got) ^ set(want))
            assert all(abs(got[k] - want[k]) <= 1 for k in want), (got, want)
    assert drawn(show(ctx, rs.pop_payload([]))) == {}


def check_population_nothing_to_draw_in(ctx):
    for kw in ({"map_hr": -1}, {"desc": (0, 1024, 1024), "create_hr": -1}):
        got = show(ctx, rs.pop_payload(rs._POP_POINTS), **kw)
        assert not [a for a in got[2] if PIXELS + 0x40 <= a < PIXELS + 0x400000], kw


def check_population_smaller_image(ctx):
    width, height = 600, 700
    got = show(ctx, rs.pop_payload(rs._POP_POINTS), width=width, height=height)
    size = width * height * 4
    assert not [a for a in got[2] if PIXELS + size <= a < PIXELS + 0x400000]
    want = {k: v for k, v in picture(rs._POP_POINTS).items() if k[0] < width and 0x3FF - k[1] < height}
    assert set(drawn(got, width, height)) == set(want)


def check_population_inflate_set_up_fails(ctx):
    got = show(ctx, rs.pop_payload(rs._POP_POINTS), alloc_fail=True)
    assert drawn(got) == {}


def check_population_too_many_points(ctx):
    """B0201: more points than the 0x60000-byte buffer holds, in data that compresses to a few hundred bytes."""
    data = zlib.compress(struct.pack("<I", POINTS + 3000) + struct.pack("<hhB", 100, 100, 1) * (POINTS + 3000), 9)
    assert len(data) < 0x400, len(data)
    seen = {}

    def last(m, mu):
        seen["count"] = mu.reg_read(rs.X.UC_X86_REG_RDX)
        seen["base"] = mu.reg_read(rs.X.UC_X86_REG_RCX)
        rs._pop_qsort(m, mu)
    c = dict(fc.case(rs, NAME))
    c["imports"] = {**c["imports"], "api-ms-win-crt-utility-l1-1-0.dll!qsort": (last, 4)}
    got = fc.run(ctx, ctx.enhanced(NAME), c, [rs.PLAY_IMAGE, rs.POP_DATA], rs.pop_setup(data), limit=400_000_000)
    assert not isinstance(got[0], str), got[0]
    assert seen["count"] == POINTS, seen
    past = seen["base"] + 0x60000
    assert not [a for a in got[2] if past <= a < past + 3000 * 6]
    original = fc.run(ctx, ctx.original(NAME), c, [rs.PLAY_IMAGE, rs.POP_DATA], rs.pop_setup(data), limit=400_000_000)
    assert [a for a in original[2] if past <= a < past + 3000 * 6], "the original writes past it"


CHECKS = [check_population_every_point_counts, check_population_nothing_to_draw_in, check_population_smaller_image,
          check_population_inflate_set_up_fails, check_population_too_many_points]
