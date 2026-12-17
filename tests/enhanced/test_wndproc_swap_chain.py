"""P0038 (B0110): MainWndProc leaves fullscreen only through a swap chain that exists (Store MP and ZM, Direct3D build).

The window procedure in the enhanced build against the original, with tests/differential/test_win_wndproc.py's models:
- every input of that test but the session lock's (P0041 changes that; each message, with a swap chain whenever WM_ACTIVATE needs one): the same result, the
  same calls and the same writes;
- WM_ACTIVATE losing focus in exclusive fullscreen (r_fullscreen 1, WA_INACTIVE, minimized or not) with no swap chain:
  where the original faults, the enhanced build does what it does with one, less IDXGISwapChain::SetFullscreenState:
  the window style, the minimize, the key states, the app made inactive.
"""
import test_win_wndproc as wp

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0038"
SET_FULLSCREEN = ("com", "IDXGISwapChain", 10 * 8)


def run(ctx, fn, args, p):
    ctx.imports(wp.IMPORTS)
    got = ctx.m.call(fn, args, "int64", wp.setup(p), ctx.hooks(wp.FAKES), ctx.hooks(wp.SEEN))
    assert not isinstance(got[0], str), got[0]
    return got


def canon(ctx, calls):
    return [(ctx.canon.code(c[0]),) + tuple(c[1:]) if isinstance(c[0], int) else tuple(c) for c in calls]


def check_same_as_original(ctx):
    original, enhanced = ctx.original("MainWndProc"), ctx.enhanced("MainWndProc")
    for args, p in wp.PARAMS:
        if args[1] == wp.WM["WTSSESSION_CHANGE"]:
            continue  # the session lock's pause is P0041's (test_wndproc_fixes.py)
        want, got = run(ctx, original, args, p), run(ctx, enhanced, args, p)
        assert got[0] == want[0], (args, got[0], want[0])
        assert canon(ctx, got[3]) == canon(ctx, want[3]), (args, got[3], want[3])
        assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), args


def activation(minimized):
    args, p = next((a, q) for a, q in wp.PARAMS if a[1] == wp.WM["ACTIVATE"])
    dvars = dict(p["dvars"], r_fullscreen=1)
    types = dict(p["types"], r_fullscreen=6)
    return [args[0], args[1], (1 << 16) if minimized else 0, args[3]], dict(p, dvars=dvars, types=types)


def check_activate_without_swap_chain(ctx):
    enhanced = ctx.enhanced("MainWndProc")
    for minimized in (False, True):
        args, p = activation(minimized)
        ctx.imports(wp.IMPORTS)
        fault = ctx.m.call(ctx.original("MainWndProc"), args, "int64", wp.setup(dict(p, swap=0)), ctx.hooks(wp.FAKES),
                           ctx.hooks(wp.SEEN))
        assert isinstance(fault[0], str), f"the original didn't fault: {fault[0]}"  # the fault being fixed
        with_chain = run(ctx, enhanced, args, dict(p, swap=1))
        without = run(ctx, enhanced, args, dict(p, swap=0))
        assert SET_FULLSCREEN in [c[:3] for c in with_chain[3]], "no SetFullscreenState with a swap chain"
        assert SET_FULLSCREEN not in [c[:3] for c in without[3]], without[3]
        assert without[0] == with_chain[0]
        rest = [c for c in canon(ctx, with_chain[3]) if c[:3] != SET_FULLSCREEN]
        assert canon(ctx, without[3]) == rest, (without[3], rest)
        # the swap chain slot itself differs between the two pictures; everything the call wrote is the same
        assert ctx.canon.writes(without[2]) == ctx.canon.writes(with_chain[2]), minimized


CHECKS = [check_same_as_original, check_activate_without_swap_chain]
