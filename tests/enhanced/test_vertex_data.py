"""P0043 (B0030): R_SetVertexData starts the dynamic vertex buffer over when a batch doesn't fit (Store MP).

The enhanced R_SetVertexData against the original, with tests/differential/test_r_state.py's machine (a 2048-byte
dynamic vertex buffer):
- batches that fit what is left: the same offset, the same Map and the same writes;
- a batch that runs past the end: mapped with WRITE_DISCARD and written at offset 0, the offset returned 0 and the
  buffer's use the batch's size, where the original maps with NO_OVERWRITE and writes past the buffer's end;
- exactly up to the end: appended as before.
"""
import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machine is the MP build's
PATCH = "P0043"
MAP = ("com", "ID3D11DeviceContext", 14 * 8)
DISCARD, NO_OVERWRITE = 4, 5


def run(ctx, fn, used_vertices, count, busy=0):
    ctx.imports(rs.CRIT_IMPORTS)
    got = ctx.m.call(fn, [rs.CMD_STATE_OBJ, rs.PROG_BYTES, count], "int",
                     rs.pass_decl_setup(True, True, True, True, 0, used_vertices, busy), {}, {})
    assert not isinstance(got[0], str), got[0]
    return got


def map_types(got):
    return [c[6] for c in got[3] if c[:3] == MAP]


def check_fitting_batches_match(ctx):
    original, enhanced = ctx.original("R_SetVertexData"), ctx.enhanced("R_SetVertexData")
    for used, count in ((0, 2), (4, 2), (0, 64), (60, 4), (63, 1), (10, 54)):  # 54: exactly to the end
        for busy in (0, 1):
            want, got = run(ctx, original, used, count, busy), run(ctx, enhanced, used, count, busy)
            assert got[0] == want[0], (used, count, got[0], want[0])
            assert map_types(got) == map_types(want), (used, count)
            assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), (used, count)


def check_batch_past_the_end_starts_over(ctx):
    original, enhanced = ctx.original("R_SetVertexData"), ctx.enhanced("R_SetVertexData")
    for used, count in ((60, 5), (63, 2), (1, 64), (40, 30)):
        want, got = run(ctx, original, used, count), run(ctx, enhanced, used, count)
        assert want[0] == used * 32 and map_types(want) == [NO_OVERWRITE], (want[0], map_types(want))
        assert got[0] == 0 and map_types(got) == [DISCARD], (used, count, got[0], map_types(got))


CHECKS = [check_fitting_batches_match, check_batch_past_the_end_starts_over]
