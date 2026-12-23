"""P0115 (B0117): a sampler's filter comes from inside the table (Store MP, Direct3D)."""
import struct

import faithful_cases as F
import test_r_state as rs

BUILDS = ["t6mp_msstore"]
PATCH = "P0115"
NAME = "R_HW_ForceSamplerState"
LAST = 0x95  # the table's last entry


def filter_of(ctx, fn, quality, state):
    got = ctx.m.call(fn, [0x320A0040, 3, state], "void", rs.sampler_setup(False, quality, 0))
    made = [x for x in got[3] if x[:3] == ("com", "ID3D11Device", 23 * 8)]
    assert len(made) == 1, got[:1]
    desc = next(a for a in made[0][4:] if isinstance(a, (bytes, tuple)) and len(a) >= 1)
    raw = desc if isinstance(desc, bytes) else next(b for b in desc if isinstance(b, bytes))
    return struct.unpack("<I", raw[:4])[0]


def check_inside_the_table(ctx):
    n = 0
    for quality in (0, 1, 2):
        for state in range(256):
            index = quality * 12 + (state & 7) * 2 + (state >> 4 & 1)
            got = filter_of(ctx, ctx.enhanced(NAME), quality, state)
            if index < 36:
                assert got == filter_of(ctx, ctx.original(NAME), quality, state), (quality, state)
                n += 1
            else:
                assert got == LAST, (quality, state, got)
    assert n == 3 * 256 - 64


def check_quality_past_the_table(ctx):
    for quality in (3, 40, -1):
        assert filter_of(ctx, ctx.enhanced(NAME), quality, 0x72) == filter_of(ctx, ctx.enhanced(NAME), 2, 0x72)


CHECKS = [check_inside_the_table, check_quality_past_the_table]
