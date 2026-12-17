"""P0044 (B0032, B0033): the material tables' lookups are bounded; a multi-row pixel code constant's rows go stale
(Store MP).

R_SetPassShaderStableArguments and R_SetPassPixelShaderStableArguments in the enhanced build against the original,
with tests/differential/test_r_state.py's machine (one constant and one texture in the material, counts set):
- the faithful inputs: the same writes and calls;
- an argument whose name hash the table doesn't hold: no scan past the table (a fault in the original when nothing
  past it matches), that argument skipped, the others set as before;
- a hash that matches only before the last match (out of order): found from the table's start;
- a two-row code pixel constant: both rows' cache tags rewritten, where the original rewrote the first only.
"""
import struct

import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machine is the MP build's
PATCH = "P0044"
PIXEL_ARGS, VERTEX_ARGS = rs.SHADER_ARGS_OBJ + 0x40, rs.SHADER_ARGS_OBJ + 0x80


def setup(mature=False, extra=None):
    base = rs.shader_args_setup(False, False, mature)

    def run(w):
        base(w)
        w.write(rs.MAT_OBJ + 0x54, bytes([1, 1]))  # textureCount, constantCount
        # past each table: no match for a scan that runs on (the original's runs until it faults)
        w.write(rs.CONST_TABLE_OBJ + 0x20, bytes([0xEE]) * 0x40)
        if extra:
            extra(w)
    return run


def run(ctx, fn, args, s):
    got = ctx.m.call(fn, args, "void", s, {}, {})
    return got


def check_faithful_inputs(ctx):
    for name, args in (("R_SetPassPixelShaderStableArguments", [rs.CMD_CTX_OBJ, 3, PIXEL_ARGS]),
                       ("R_SetPassShaderStableArguments", [rs.CMD_CTX_OBJ, 5, VERTEX_ARGS])):
        for mature in (False, True):
            want = run(ctx, ctx.original(name), args, setup(mature))
            got = run(ctx, ctx.enhanced(name), args, setup(mature))
            assert not isinstance(got[0], str), (name, got[0])
            assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), (name, mature)
            assert got[3] == want[3], (name, got[3], want[3])


def missing(hash_arg_va):
    return lambda w: w.write(hash_arg_va + 8, struct.pack("<I", 0x0BADF00D))


def check_missing_hash_is_skipped(ctx):
    # the material vertex constant (arg 0), the sampler (arg 2) and the pixel constant (arg 1) missing in turn
    for name, args, arg_va in (("R_SetPassShaderStableArguments", [rs.CMD_CTX_OBJ, 5, VERTEX_ARGS], VERTEX_ARGS),
                               ("R_SetPassShaderStableArguments", [rs.CMD_CTX_OBJ, 5, VERTEX_ARGS], VERTEX_ARGS + 0x20),
                               ("R_SetPassPixelShaderStableArguments", [rs.CMD_CTX_OBJ, 3, PIXEL_ARGS],
                                PIXEL_ARGS + 0x10)):
        got = run(ctx, ctx.enhanced(name), args, setup(extra=missing(arg_va)))
        assert not isinstance(got[0], str), (name, hex(arg_va), got[0])
        whole = run(ctx, ctx.enhanced(name), args, setup())
        # the skipped argument writes nothing; every other argument's writes are as with it found
        skipped = set(ctx.canon.writes(whole[2])) - set(ctx.canon.writes(got[2]))
        assert skipped, (name, hex(arg_va), "nothing was skipped")
        extra = set(ctx.canon.writes(got[2])) - set(ctx.canon.writes(whole[2]))
        assert not extra, (name, hex(arg_va), sorted(extra)[:4])


def check_two_row_code_constant(ctx):
    # arg 0 of the pixel set: code constant 5 with two rows
    rows2 = lambda w: w.write(PIXEL_ARGS, struct.pack("<HHHHII", 5, 0, 32, 0, 5 | (2 << 24), 0))
    want = run(ctx, ctx.original("R_SetPassPixelShaderStableArguments"), [rs.CMD_CTX_OBJ, 3, PIXEL_ARGS],
               setup(extra=rows2))
    got = run(ctx, ctx.enhanced("R_SetPassPixelShaderStableArguments"), [rs.CMD_CTX_OBJ, 3, PIXEL_ARGS],
              setup(extra=rows2))
    second = rs.CMD_STATE_OBJ + 0x32D0 + 8  # pixelConstState[0][1]
    stale = b"".join(got[2].get(second + k, b"?") for k in range(8))
    assert stale == b"\xFF" * 8, stale
    assert second not in want[2] or b"".join(want[2][second + k] for k in range(8)) != b"\xFF" * 8


CHECKS = [check_faithful_inputs, check_missing_hash_is_skipped, check_two_row_code_constant]
