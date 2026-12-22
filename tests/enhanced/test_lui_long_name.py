"""P0114 (B0052): a Lua file name longer than the loader's buffer finds nothing (Store MP and ZM)."""
import faithful_cases as F
import test_lui_cod_fileio as L

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0114"
NAME = "LUI_CoD_GetRawFile"


def load(ctx, fn, n):
    c = F.case(L, NAME)
    return F.run(ctx, fn, c, [b"X" * n + b"\0"], lambda w: L.F.update(found=1))


def check_long_names(ctx):
    for n in (1022, 1023):
        want, got = load(ctx, ctx.original(NAME), n), load(ctx, ctx.enhanced(NAME), n)
        assert F.outcome(ctx, want) == F.outcome(ctx, got) and got[3], n
    for n in (1024, 1100, 5000):
        got = load(ctx, ctx.enhanced(NAME), n)
        assert got[0] == 0 and not got[3], (n, got[0], got[3])  # nothing looked up
    # the original overwrites its caller's stack, and still asks for a file by the whole name
    want = load(ctx, ctx.original(NAME), 1100)
    assert isinstance(want[0], str) or want[3], want


CHECKS = [check_long_names]
