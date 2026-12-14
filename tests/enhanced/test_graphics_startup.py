"""Direct3D startup when the display adapter reports NVIDIA and NVAPI is unavailable."""
import struct

from unicorn import x86_const as x86

import test_r_init as ri
from test_display_modes import NO_MONITOR
from test_mouse import _map, read

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0011"


def check_adapter_probe_falls_back_to_d3d11(ctx):
    calls = []
    device_pointer = 0x1710
    context_pointer = 0x1720
    level = 0xB000
    args = [0x1990, 0, 0, 0, 0, 0, 7, bytes(8), bytes(4), bytes(8), bytes(4)]

    def create(_, mu):
        calls.append((ri.stack_arg(mu, 0), ri.stack_arg(mu, 1) & 0xFFFFFFFF, ri.stack_arg(mu, 6) & 0xFFFFFFFF))
        mu.mem_write(ri.stack_arg(mu, 7), struct.pack("<Q", device_pointer))
        mu.mem_write(ri.stack_arg(mu, 8), struct.pack("<I", level))
        mu.mem_write(ri.stack_arg(mu, 9), struct.pack("<Q", context_pointer))
        mu.reg_write(x86.UC_X86_REG_RAX, 0)

    ctx.imports({"d3d11.dll!D3D11CreateDevice": (create, 10)})
    hooks = ctx.hooks({"NvAPI_AcquireInterface": lambda _: -2})
    original = ctx.m.call(ctx.original("NvAPI_D3D11_CreateDevice"), args, "int", fakes=hooks)
    assert isinstance(original[0], int) and original[0] & 0xFFFFFFFF == 0xFFFFFFFE, original[0]
    assert not calls, calls
    got = ctx.m.call(ctx.enhanced("NvAPI_D3D11_CreateDevice"), args, "int", fakes=hooks)
    assert got[0] == 0, got[0]
    assert calls == [(0x1990, 0, 7)], calls
    assert got[1] == [struct.pack("<Q", device_pointer), struct.pack("<I", level),
                     struct.pack("<Q", context_pointer), struct.pack("<i", 3)], got[1]


def device_vars(ctx):
    d = _map(ctx)
    return d["s_deviceByNvAPI"], d["s_deviceSetUp"]


def check_swap_chain_falls_back_when_nvapi_is_unavailable(ctx):
    """An NVIDIA adapter whose device Direct3D 11 made (NVAPI unavailable, P0031: the device R_PreCreateWindow kept,
    or R_CreateDeviceInternal's own on the chosen adapter when there is none): no NVAPI call, multisampling off, and
    the swap chain made on that device."""
    calls = []
    by_nvapi, set_up = device_vars(ctx)

    def create(_, mu):
        calls.append(("d3d11", ri.stack_arg(mu, 0) != 0, ri.stack_arg(mu, 1) & 0xFFFFFFFF))
        if not ri.DEV["p"]["create_ok"]:
            mu.reg_write(x86.UC_X86_REG_RAX, 0x887A0004)
            return
        model = ri.DEV["model"]
        ri.out(ri.stack_arg(mu, 7), model.new("ID3D11Device", mu))
        ri.out(ri.stack_arg(mu, 8), 0xB000, "<I")
        ri.out(ri.stack_arg(mu, 9), model.new("ID3D11DeviceContext", mu))
        mu.reg_write(x86.UC_X86_REG_RAX, 0)

    def nv_unavailable(_):
        calls.append(("nvapi",))
        return -2

    ri.D3D[("IUnknown", 12 * 8)] = "i"
    ctx.imports(dict(ri.DEVICE_IMPORTS, **{"d3d11.dll!D3D11CreateDevice": (create, 10)}, **NO_MONITOR))
    fakes = ctx.hooks(dict(ri.DEVICE_FAKES, NvAPI_AcquireInterface=nv_unavailable,
                           NvAPI_D3D11_CreateDeviceAndSwapChain=lambda mu: calls.append(("nvapi swap chain",)) or 0,
                           NvAPI_Stereo_CreateHandleFromIUnknown=lambda mu: calls.append(("stereo",)) or -1,
                           TxaaOpenDX=lambda mu: calls.append(("txaa",)) or -1))
    args = [0x5150, 0, bytes(0x48), ri.window_parms(0x5150, False)]
    params = dict(ri.device_inputs(1)[0], vendor=0x10DE, factory_hr=0, enum_hr=0, parent_hr=0,
                  create_ok=True, swapchain=True, nv_init=-2, nv_was=0)
    for kept in (True, False):
        for create_ok in (True, False):
            p = dict(params, create_ok=create_ok)
            base = ri.device_setup(p)

            def setup(w, base=base, kept=kept):
                base(w)
                w.write(by_nvapi, b"\0")
                w.write(set_up, b"\0")
                if not kept:
                    w.write(ri.DX + ri.F["device"], bytes(8))  # R_Shutdown released it; the context stays in dx
            calls.clear()
            got = ctx.m.call(ctx.enhanced("R_CreateDeviceInternal"), args, "int", setup, fakes)
            assert isinstance(got[0], int), got[0]
            label = f"kept {kept}, create_ok {create_ok}"
            assert ("nvapi swap chain",) not in calls and ("stereo",) not in calls and ("txaa",) not in calls, label
            if kept:
                assert calls == [], (label, calls)
            else:
                assert calls == [("nvapi",), ("d3d11", True, 0)], (label, calls)  # on the chosen adapter
            if not create_ok:
                # a failure either way: the swap chain's error when the device is kept, the NVAPI wrapper's -1 when
                # Direct3D 11 can't make one (R_InitHardware fails on any negative result)
                assert got[0] & 0xFFFFFFFF == (0x887A0004 if kept else 0xFFFFFFFF), (label, hex(got[0]))
                continue
            assert got[0] == 0, (label, got[0])
            assert read(got[2], ri.DX + 0x3C7B8, 8) == struct.pack("<ii", 1, 0), label


CHECKS = [check_adapter_probe_falls_back_to_d3d11, check_swap_chain_falls_back_when_nvapi_is_unavailable]
