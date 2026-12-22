"""P0034: the refresh rate and DPI awareness in the Direct3D build (Store build; the Vulkan renderer's are P0028, P0029).

- B0132: R_PreCreateWindow makes the process per-monitor DPI aware (DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) once,
  before it asks Windows for any size.
- B0131: r_refreshRates lists the progressive rates the game's monitor has at r_mode's size, highest first, in whole
  Hz (59.94 and 60 once); exclusive fullscreen's swap chain description asks for r_refreshRate's rate when listed
  (of the rates that round to it, the highest), else the highest; a window's asks for none (0/0).
- R_CheckAndApplyVidRestart is the original's on the faithful test's machines, except that the target is resized at
  the description's rate after a switch into exclusive fullscreen, where the original zeroed it.
"""
import struct

import test_display_modes as dm
import test_r_init as ri
import test_r_init_modes as rm
from test_mouse import _map, read

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0034"


def rates_machine():
    """One output: 1920 x 1080 at 60, 59.94, 144, 165 and 240 Hz (each at two scalings), an interlaced 120 Hz, and
    2560 x 1440 at 75 Hz."""
    modes = [rm.mode(1920, 1080, num, den, scale=sc) for num, den in ((60, 1), (60000, 1001), (144, 1), (165, 1),
                                                                         (240, 1)) for sc in (0, 2)]
    modes += [rm.mode(1920, 1080, 120, 1, scan=2), rm.mode(2560, 1440, 75, 1)]
    return dm.machine([dm.adapter(0x1002, [{"modes": modes, "hr": [0], "desktop": (1920, 1080)}])])


def check_dpi_aware_first(ctx):
    got, _ = dm.run(ctx, ctx.enhanced("R_PreCreateWindow"), rates_machine(), described=True)
    assert not isinstance(got[0], str), got[0]
    assert dm.DISPLAY["dpi"][:1] == [-4] and dm.DISPLAY["dpi"].count(-4) == 1, dm.DISPLAY["dpi"]
    assert "metrics" in dm.DISPLAY["dpi"], "no size asked for"
    want, _ = dm.run(ctx, ctx.original("R_PreCreateWindow"), rates_machine(), described=True)
    assert -4 not in dm.DISPLAY["dpi"], "the original sets no DPI awareness"


def check_rate_list(ctx):
    for mode, want in ((0, "240 165 144 60"), (1, "75")):  # r_mode's index: 1920x1080, then 2560x1440
        got, log = dm.run(ctx, ctx.enhanced("R_PreCreateWindow"), rates_machine(), described=True,
                          ints={rm.DVAR_R_MODE: mode})
        assert not isinstance(got[0], str), got[0]
        assert log["rates"] and log["rates"][-1] == want, (mode, log["rates"])


def check_swap_chain_rate(ctx):
    """R_SetupSwapChainDesc on the machine's modes in dx: the rate exclusive fullscreen asks for at 1920 x 1080."""
    dx = rm.by_build[ctx.build]["dx"]
    v = _map(ctx)
    modes = rates_machine()["adapters"][0]["outputs"][0]["modes"]
    rate_dvar = dm.REFRESH_DVARS["r_refreshRate"]
    for fullscreen, wanted, want in ((1, 0, (240, 1)), (1, 144, (144, 1)), (1, 60, (60, 1)), (1, 59, (240, 1)),
                                     (1, 120, (240, 1)), (0, 0, (0, 0)), (0, 144, (0, 0))):
        def setup(w):
            w.write(dx + rm.MONITOR_COUNT, struct.pack("<I", 1))
            w.write(dx + rm.MODE_COUNT, struct.pack("<I", len(modes)))
            w.write(dx + rm.MODES, b"".join(modes))
            w.write(v["s_outputMonitor"], struct.pack("<Q", dm.HMON))
            w.u64(v["r_refreshRate"], rate_dvar)
        ints = {rate_dvar: wanted}
        fakes = ctx.hooks({"Dvar_GetInt": lambda mu: ints.get(rm.arg(mu, 0), 1), "R_CheckTearingSupport": lambda mu: 0})
        dm.DISPLAY.update(primary=dm.HMON)
        ctx.imports(dm.DISPLAY_IMPORTS)
        got = ctx.m.call(ctx.enhanced("R_SetupSwapChainDesc"), [bytes(0x48), ri.window_parms(0x5150, fullscreen)], "void",
                         setup, fakes)
        assert not isinstance(got[0], str), got[0]
        desc = got[1][0]
        assert struct.unpack_from("<II", desc, 0) == (1920, 1080), desc[:8].hex()
        assert struct.unpack_from("<II", desc, 8) == want, (fullscreen, wanted, struct.unpack_from("<II", desc, 8))


def check_vid_restart(ctx):
    """The faithful test's machines (tests/differential/test_r_state.py): the same calls and writes, except the last
    ResizeTarget after a switch into exclusive fullscreen, which keeps the description's rate."""
    if ctx.build != "t6mp_msstore":
        return  # test_r_state.py's machines are the MP build's
    import test_r_state as rs
    case = next(c for c in rs.CASES if c["name"] == "R_CheckAndApplyVidRestart")
    ctx.imports(dict(case["imports"], **dm.NO_MONITOR))
    fakes, observe = ctx.hooks(case["fakes"]), ctx.hooks(case["observe"])
    canon = lambda obs: [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in obs]
    resized = ("com", "IDXGISwapChain", 14 * 8)
    kept = moved = 0
    import test_vid_restart_display as vd
    for i, inp in enumerate(case["inputs"]):
        # a swap chain that does what it is asked (P0042 asks it afterwards whether it did): its question left out
        setup, state = vd.display_follows(inp["setup"])
        fk = ctx.hooks(vd.fakes(state)[0])
        want = ctx.m.call(ctx.original("R_CheckAndApplyVidRestart"), [], "void", setup, fk, observe)
        setup, state = vd.display_follows(inp["setup"])
        fk = ctx.hooks(vd.fakes(state)[0])
        got = ctx.m.call(ctx.enhanced("R_CheckAndApplyVidRestart"), [], "void", setup, fk, observe)
        assert not isinstance(got[0], str), (i, got[0])
        a = [c for c in canon(got[3]) if c[:3] != ("com",) + vd.GET_FS]
        b = canon(want[3])
        assert len(a) == len(b), (i, a, b)
        for x, y in zip(a, b):
            if x == y:
                continue
            # only the rate differs: the original's is 0/0, the enhanced build's the description's
            assert x[:4] == y[:4] == resized[:3] + (x[3],), (i, x, y)
            gx, gy = x[4][1], y[4][1]
            assert gy[8:16] == bytes(8) and gx[8:16] != bytes(8) and gx[:8] == gy[:8] and gx[16:] == gy[16:], (i, x, y)
            kept += 1
        g, w = ctx.canon.writes(got[2]), ctx.canon.writes(want[2])
        exe = lambda d: {k: v2 for k, v2 in d.items() if 0x140000000 <= k < 0x180000000}
        eg, ew = exe(g), exe(w)
        if eg.get(vd.NEED_RESIZE) != ew.get(vd.NEED_RESIZE):
            # P0119: exclusive fullscreen moved to another monitor makes the buffers again
            assert eg.pop(vd.NEED_RESIZE) == b"\1", i
            ew.pop(vd.NEED_RESIZE, None)
            moved += 1
        assert eg == ew, (i, "globals")
    assert moved < len(case["inputs"]) / 2, moved
    assert kept, "no switch into exclusive fullscreen among the machines"


CHECKS = [check_dpi_aware_first, check_rate_list, check_swap_chain_rate, check_vid_restart]
