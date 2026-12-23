"""P0047 (B0073): R_InitRenderTargets stops at a device call that fails, naming it (Store MP, Direct3D).

R_InitRenderTargets in the enhanced build against the original, with tests/differential/test_r_state.py's device and
fakes:
- every input of that test (every call succeeding): the same calls, observations and writes, but for the bloom's own
  target (P0124, test_bloom_source.py), refused here;
- each of the five checked calls refused (the back buffer, its view, the depth texture, its view, the scene's sRGB
  view): the console line names that step and its HRESULT, then R_FatalInitError, and nothing after the step is made;
  the original carries on past it to the next step.
"""
import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's device is the MP build's
PATCH = "P0047"
STEPS = [(("IDXGISwapChain", 9 * 8), "the swap chain's back buffer"),
         (("ID3D11Device", 9 * 8), "the back buffer's render target view"),
         (("ID3D11Device", 5 * 8), "the depth buffer"),
         (("ID3D11Device", 10 * 8), "the depth buffer's view"),
         (("ID3D11Device", 7 * 8), "the scene's sRGB view")]
STOPPED = []


def case():
    return next(c for c in rs.CASES if c["name"] == "R_InitRenderTargets")


def fatal(mu):
    STOPPED.append(True)
    mu.emu_stop()


def check_same_as_original(ctx):
    c = case()
    own = [rs.RENDER_TARGETS + 0x20 * 71]
    fakes = ctx.hooks(dict(c["fakes"], Store_ImageSetup=lambda mu: own.append(mu.reg_read(rs.x86.UC_X86_REG_RCX))))
    observe = ctx.hooks(c["observe"])
    for i, inp in enumerate(c["inputs"]):
        ctx.imports(c["imports"])
        want = ctx.m.call(ctx.original("R_InitRenderTargets"), [], "void", inp["setup"], fakes, observe)
        got = ctx.m.call(ctx.enhanced("R_InitRenderTargets"), [], "void", inp["setup"], fakes, observe)
        assert not isinstance(got[0], str), (i, got[0])
        canon = lambda calls: [(ctx.canon.code(x[0]),) + tuple(x[1:]) if isinstance(x[0], int) else tuple(x)
                               for x in calls]
        assert canon(got[3]) == canon(want[3]), (i, got[3], want[3])
        kept = {a: v for a, v in got[2].items() if not any(o <= a < o + 0x68 for o in own)}
        g, w_ = ctx.canon.writes(kept), ctx.canon.writes(want[2])
        assert g == w_, (i, [x for x in g if x not in w_][:6], [x for x in w_ if x not in g][:6])


def check_refused_step_stops_there(ctx):
    c = case()
    printed = []

    def com_printf(mu):
        # Com_Printf(channel, "^1Couldn't create %s (HRESULT %08X)\n", step, hr)
        step = bytes(mu.mem_read(mu.reg_read(rs.x86.UC_X86_REG_R8), 128)).split(b"\0")[0].decode()
        printed.append(f"{step} {mu.reg_read(rs.x86.UC_X86_REG_R9) & 0xFFFFFFFF:08X}")
    fakes = dict(c["fakes"], R_FatalInitError=fatal, Com_Printf=com_printf)
    for key, what in STEPS:
        base = rs.init_render_targets_setup()

        def refused(w, key=key):
            base(w)
            # with the target-making functions faked, each step is the only call to its method
            w.m._com.results[key] = lambda call: 0x887A0005  # DXGI_ERROR_DEVICE_REMOVED
        STOPPED.clear()
        printed.clear()
        ctx.imports(c["imports"])
        got = ctx.m.call(ctx.enhanced("R_InitRenderTargets"), [], "void", refused, ctx.hooks(fakes),
                         ctx.hooks(c["observe"]))
        assert STOPPED, (what, "no R_FatalInitError", printed)
        assert any(what in p and "887A0005" in p for p in printed), (what, printed)
        if key == ("IDXGISwapChain", 9 * 8):  # nothing after the first step
            assert not [x for x in got[3] if x[:3] == ("com", "ID3D11Device", 9 * 8)], got[3]


CHECKS = [check_same_as_original, check_refused_step_stops_there]
