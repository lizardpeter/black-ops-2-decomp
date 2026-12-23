"""P0108 (B0085): the depth prepass gets past a surface of no known type (Store MP, Direct3D build)."""
import faithful_cases as fc
import test_r_state as rs

BUILDS = ["t6mp_msstore"]
PATCH = "P0108"
NAME = "R_DrawSurfsDepthOnly"


def check_depth_only_the_rest_is_the_original(ctx):
    # from a clock with no entity's time left standing: that is P0125's, test_draw_lists.py
    c = fc.case(rs, NAME)

    def clean(setup):
        def run(w):
            setup(w)
            w.write(rs.SOURCE_STATE + 0x1B48, bytes(4))
        return run
    inputs = [dict(inp, setup=clean(inp["setup"])) for inp in c["inputs"]]

    class Cases:
        CASES = [dict(c, inputs=inputs)]
    assert fc.same(ctx, Cases, NAME) > 60


def check_depth_only_skips_unknown_types(ctx):
    """The surfaces around it are drawn as without it. (The original never returns: not run.)"""
    c = fc.case(rs, NAME)

    def drawn(surfs):
        inp, = rs._depth_inputs((surfs, {}))
        got = fc.run(ctx, ctx.enhanced(NAME), c, inp["args"], inp["setup"])
        assert got[0] is None, got[0]
        log = b"".join(got[2].get(rs.DEPTH_LOG + i, b"") for i in range(0x2000))
        return log.count(b"BSP_"), log.count(b"SMDL")
    for t in range(11, 16):
        assert drawn([(t, 0, 1, 4)]) == (0, 0), t
        assert drawn([(0, 0, 1, 4), (t, 0, 1, 8), (2, 0, 1, 16)]) == (1, 1), t


CHECKS = [check_depth_only_the_rest_is_the_original, check_depth_only_skips_unknown_types]
