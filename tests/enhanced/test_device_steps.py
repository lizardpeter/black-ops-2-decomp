"""P0037 (B0022): R_CreateDeviceInternal checks each DXGI step (Store MP; ZM's is the same source).

With test_r_init.py's device model and the device R_PreCreateWindow kept:
- the DXGI device (QueryInterface), its adapter or the adapter's factory (GetParent) refused: the call returns that
  result and makes no swap chain, where the original went on with what the failed call left;
- no containing output (GetContainingOutput's DXGI_ERROR_NOT_FOUND): no output is described, and the native size is
  the system metrics', as when GetMonitorInfoA fails;
- GetFullscreenState refused: a window asked for fullscreen isn't minimized (the original read an unset BOOL);
- with every step succeeding, the swap chain is made and the native size is the monitor's, as before.
"""
import struct

import test_flip  # noqa: F401  (loads test_display_modes whole: the two import each other)
import test_r_init as ri
from test_display_modes import NO_MONITOR, device_fakes, device_vars

BUILDS = ["t6mp_msstore"]  # test_r_init.py's device model is the MP build's (dx at 1427F1D80)
PATCH = "P0037"
E_NOINTERFACE = 0x80004002
NOT_FOUND = 0x887A0002
SHOWN = []


def show_window(m, mu):
    SHOWN.append((ri.stack_arg(mu, 0), ri.stack_arg(mu, 1) & 0xFFFFFFFF))
    mu.reg_write(ri.x86.UC_X86_REG_RAX, 1)


def call(ctx, fullscreen=False, fail=None):
    """R_CreateDeviceInternal with one model result replaced by fail = (key, hr)."""
    _, set_up = device_vars(ctx)
    ctx.imports(dict(ri.DEVICE_IMPORTS, **{"user32.dll!ShowWindow": (show_window, 2)}, **NO_MONITOR))
    p = dict(ri.device_inputs(1)[0], vendor=0x1002, factory_hr=0, enum_hr=0, parent_hr=0, create_ok=True,
             swapchain=True, adapter=0, fs_state=0, monitor_ok=True, rect=(0, 0, 2560, 1440), metrics=(1920, 1080))
    base = ri.device_setup(p)

    def setup(w):
        base(w)
        w.write(set_up, b"\1")
        if fail:
            key, hr = fail
            ri.DEV["model"].results[key] = lambda call_, hr=hr: hr
    SHOWN.clear()
    fk, ob = device_fakes(ctx), ctx.hooks(ri.DEVICE_SEEN)
    got = ctx.m.call(ctx.enhanced("R_CreateDeviceInternal"), [0x5150, 0, bytes(0x48), ri.window_parms(0x5150, fullscreen)],
                     "int", setup, fk, ob)
    assert isinstance(got[0], int), got[0]
    return got


def calls(got, kind, slot):
    return [c for c in got[3] if c[:3] == ("com", kind, slot)]


def written(got, va, n):
    return b"".join(got[2][va + k] for k in range(n))  # each byte written by the call


def native(got):
    return struct.unpack("<2i", written(got, ri.DX + ri.F["nativeValid"] + 4, 8))


def check_refused_steps_return_their_result(ctx):
    for key, hr in ((("ID3D11Device", 0), E_NOINTERFACE), (("IUnknown", 6 * 8), E_NOINTERFACE),
                    (("IDXGIAdapter", 6 * 8), 0x887A0001)):
        got = call(ctx, fail=(key, hr))
        assert got[0] & 0xFFFFFFFF == hr, (key, hex(got[0]))
        assert not calls(got, "IDXGIFactory", 10 * 8), (key, "made a swap chain")
        assert written(got, ri.DX + ri.F["swapChain"], 8) == bytes(8), key


def check_no_containing_output(ctx):
    got = call(ctx, fail=(("IDXGISwapChain", 15 * 8), NOT_FOUND))
    assert got[0] == 0, hex(got[0])
    assert not calls(got, "IDXGIOutput", 7 * 8), "described an output it doesn't have"
    assert native(got) == (1920, 1080), native(got)


def check_fullscreen_state_unknown(ctx):
    got = call(ctx, fullscreen=True, fail=(("IDXGISwapChain", 11 * 8), 0x887A0001))
    assert got[0] == 0, hex(got[0])
    assert not SHOWN, SHOWN
    got = call(ctx, fullscreen=True)  # the state read: not fullscreen, so the window is minimized as before
    assert SHOWN == [(0x5150, 6)], SHOWN


def check_every_step_succeeding(ctx):
    got = call(ctx)
    assert got[0] == 0, hex(got[0])
    assert len(calls(got, "IDXGIFactory", 10 * 8)) == 1
    assert calls(got, "IDXGIOutput", 7 * 8)
    assert native(got) == (2560, 1440), native(got)


CHECKS = [check_refused_steps_return_their_result, check_no_containing_output, check_fullscreen_state_unknown,
          check_every_step_succeeding]
