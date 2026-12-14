"""P0005 (B0025): a flip-model swap chain with at most one frame queued (Store build).

- The swap chain description is the original's with DXGI_SWAP_EFFECT_FLIP_DISCARD, plus
  DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING exactly when IDXGIFactory5 reports tearing support.
- Device creation makes the original's calls on the device it keeps (P0031: R_PreCreateWindow's, with the swap chain
  made on its factory), plus IDXGIDevice1::SetMaximumFrameLatency(1) on the DXGI device; when the flip-model swap
  chain can't be created, it is created again with the original description and the flip model is off from then on.
- RB_SwapBuffers presents with DXGI_PRESENT_ALLOW_TEARING exactly when the swap chain is flip model, tearing is
  allowed, the sync interval is 0 and the swap chain isn't in exclusive fullscreen; on the flip model the render targets bound before the present
  are bound again after it (and the references released); everything else is the original's.
- RB_RenderThread resizes the buffers with the flags the swap chain was created with (IDXGISwapChain::GetDesc), not
  the description's, which change with r_fullscreen; everything else is the original's.
- Exclusive fullscreen (GfxWindowParms.fullscreen) keeps the original's description exactly: Direct3D 11 won't make a
  waitable swap chain fullscreen (the window kept minimizing itself), and a flip-model one there was shown unscaled
  in a corner of the display mode.
"""
import struct

from unicorn import x86_const as x86

import test_r_init as ri
from test_display_modes import NO_MONITOR
import test_rb_backend as rb
from com import ComModel
from test_mouse import _map, canon, read

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0005"
DESC_SWAP_EFFECT, DESC_FLAGS = 0x3C, 0x40
FLIP_DISCARD, ALLOW_TEARING, ALLOW_MODE_SWITCH, PRESENT_ALLOW_TEARING = 4, 0x800, 2, 0x200
WAITABLE = 0x40  # DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT (P0007)
TEARING = {}


def flags_of(ctx):
    dll = _map(ctx)
    return dll["?r_flipModel@@3_NA"], dll["?r_allowTearing@@3_NA"], dll["s_tearingChecked"]


def flip_swap_chain_va(ctx):
    return _map(ctx)["?r_flipSwapChain@@3_NA"]


def tearing_imports(ctx, model_holder):
    """CreateDXGIFactory1 gives a factory whose QueryInterface for IDXGIFactory5 succeeds (TEARING["factory5"]) and
    whose CheckFeatureSupport reports TEARING["support"]."""
    def create_factory(m, mu):
        out = mu.reg_read(x86.UC_X86_REG_RDX)
        model = model_holder["model"]
        m.program_write(out, struct.pack("<Q", model.new("IDXGIFactory", mu)))
        mu.reg_write(x86.UC_X86_REG_RAX, 0)
    ctx.imports({"dxgi.dll!CreateDXGIFactory1": (create_factory, 2)})


def tearing_model(ctx):
    model = ComModel({("IDXGIFactory", 0): "pp", ("IDXGIFactory", 2 * 8): "", ("IUnknown", 28 * 8): "ipi",
                      ("IUnknown", 2 * 8): ""}, dumps={("IDXGIFactory", 0): {0: 16}})

    def qi(call):
        if not TEARING["factory5"]:
            return 0x80004002  # E_NOINTERFACE
        call.out_object(1, "IUnknown")
        return 0

    def check(call):
        call.write(call.arg(1), struct.pack("<i", 1 if TEARING["support"] else 0))
        return 0
    model.results[("IDXGIFactory", 0)] = qi
    model.results[("IUnknown", 28 * 8)] = check
    return model


def check_description_is_flip_model(ctx):
    holder = {}
    tearing_imports(ctx, holder)
    ctx.imports(NO_MONITOR)
    for factory5, support in ((False, False), (True, False), (True, True)):
        TEARING.update(factory5=factory5, support=support)
        for (t, v), fullscreen in [(aa, 0) for aa in ri.AA[:6]] + [(aa, 1) for aa in ri.AA[:2]]:
            def setup(w, t=t, v=v):
                ri.aa(t, v)(w)
                holder["model"] = tearing_model(ctx)
                holder["model"].install(w.m)
            window = bytearray(ri.window(0x5150, 2560, 1440))
            window[0x0C] = fullscreen  # GfxWindowParms.fullscreen
            args = [bytes([0xCC]) * 0x48, bytes(window)]
            want = ctx.m.call(ctx.original("R_SetupSwapChainDesc"), args, "void", setup)
            got = ctx.m.call(ctx.enhanced("R_SetupSwapChainDesc"), args, "void", setup)
            assert not isinstance(got[0], str), got[0]
            desc = bytearray(want[1][0])
            if not fullscreen:  # exclusive fullscreen: the original's description
                desc[DESC_SWAP_EFFECT:DESC_SWAP_EFFECT + 4] = struct.pack("<I", FLIP_DISCARD)
                flags = struct.unpack_from("<I", desc, DESC_FLAGS)[0] | (ALLOW_TEARING if support else 0) | WAITABLE
                desc[DESC_FLAGS:DESC_FLAGS + 4] = struct.pack("<I", flags)
            assert got[1][0] == bytes(desc), f"tearing {factory5}/{support}, aa {t}, fullscreen {fullscreen}: " \
                f"{got[1][0].hex()}"
            exe = {a: b for a, b in got[2].items() if a < 0x180000000}
            assert exe == {a: b for a, b in want[2].items() if a < 0x180000000}, "the exe's globals differ"


DX_DEVICE_FIELDS = ((ri.F["device"], 16), (ri.F["constBuffer"], 32), (ri.F["swapChain"], 8))
NVAPI_CREATE = set()  # NvAPI_D3D11_CreateDeviceAndSwapChain's hooked addresses (nvapi_create below)
CREATION_CALLS = {("com", "IDXGIFactory", 12 * 8), ("com", "IUnknown", 12 * 8), ("com", "IDXGIFactory", 10 * 8)}


def objectified(ctx, calls):
    """Object addresses inside dumped arguments (the constant buffers' array) as com.py's ids, read while the call's
    model is still the machine's."""
    objects = ctx.m._com.objects
    def fix(x):
        if not (isinstance(x, tuple) and x[:1] == ("bytes",) and len(x[1]) % 8 == 0):
            return x
        values = struct.unpack(f"<{len(x[1]) // 8}Q", x[1])
        return ("objects", tuple(objects[v] if v in objects else v for v in values))
    buffers = {("com", "ID3D11DeviceContext", 7 * 8), ("com", "ID3D11DeviceContext", 16 * 8)}  # VS/PSSetConstantBuffers
    # a faked callee's arguments: an object passed by address (NVAPI's stereo handle and TXAA get the device)
    ref = lambda x: ("ref",) + objects[x] if isinstance(x, int) and x in objects else x
    return [c[:4] + tuple(fix(x) for x in c[4:]) if c[:3] in buffers else
            c if c[0] == "com" else (c[0],) + tuple(ref(x) for x in c[1:]) for c in calls]


def renumbered(calls):
    """Calls with com.py's object ids renumbered per kind in order of first use: the original makes the device and
    swap chain during the call, the enhanced build keeps the device it was given (P0031), so their ids differ."""
    ids = {}

    def obj(kind, oid):
        return ids.setdefault((kind, oid), (kind, sum(1 for k in ids if k[0] == kind)))

    def arg(x):
        if isinstance(x, tuple) and x[:1] == ("obj",):
            return ("obj", obj("?", x[1]))
        if isinstance(x, tuple) and x[:1] == ("objects",):
            return ("objects", tuple(obj(*v) if isinstance(v, tuple) else v for v in x[1]))
        if isinstance(x, tuple) and x[:1] == ("ref",):
            return ("ref",) + obj(x[1], x[2])
        return x
    return [c[:3] + (obj(c[1], c[3]),) + tuple(arg(x) for x in c[4:]) if c[0] == "com" else
            (c[0],) + tuple(arg(x) for x in c[1:]) for c in calls]


def nvapi_create(ctx):
    NVAPI_CREATE.update(ctx.hooks({"NvAPI_D3D11_CreateDeviceAndSwapChain": 0}))


def without_creation(calls, original):
    """The device's creation set aside. The original: the old device and context released, the factory and adapter
    enumerated (and that factory released), the device and swap chain made in one call. The enhanced build: the
    device's latency (checked on its own) and the swap chain made on the device's factory (P0031)."""
    out, released_factory, queried = [], False, False
    for c in calls:
        queried = queried or c[:3] == ("com", "ID3D11Device", 0)
        if c[:3] in CREATION_CALLS:
            continue
        if original and not queried and c[:3] in (("com", "ID3D11Device", 16), ("com", "ID3D11DeviceContext", 16)):
            continue
        if original and c[:3] == ("com", "IDXGIFactory", 16) and not released_factory:
            released_factory = True
            continue
        if c[0] in NVAPI_CREATE:
            continue
        out.append(c)
    return out


def _device_compare(ctx, inputs, extra_check):
    """The original's machines where it makes a working device (not NVIDIA's: its device is checked by who made it in
    test_graphics_startup.py): the enhanced build's calls on the device it keeps are the original's, apart from the
    creation, and so is what it writes into the exe's globals apart from the device's own objects."""
    ctx.imports(dict(ri.DEVICE_IMPORTS, **NO_MONITOR))
    fk, ob = ctx.hooks(ri.DEVICE_FAKES), ctx.hooks(ri.DEVICE_SEEN)
    used = 0
    for i, inp in enumerate(inputs):
        p = inp["params"]
        if p["vendor"] == 0x10DE or p["factory_hr"] < 0 or p["enum_hr"] < 0 or p["parent_hr"] < 0:
            continue
        want = ctx.m.call(ctx.original("R_CreateDeviceInternal"), inp["args"], "int", inp["setup"], fk, ob)
        if isinstance(want[0], str):
            continue
        want = want[:3] + (objectified(ctx, want[3]),)
        got = ctx.m.call(ctx.enhanced("R_CreateDeviceInternal"), inp["args"], "int", inp["setup"], fk, ob)
        assert not isinstance(got[0], str), f"input {i}: {got[0]}"
        got = got[:3] + (objectified(ctx, got[3]),)
        used += 1
        extra_check(i, want, got)
    assert used > 50, f"only {used} inputs ran"


def exe_writes(writes):
    skip = {ri.DX + off + k for off, n in DX_DEVICE_FIELDS for k in range(n)}
    return {a: b for a, b in writes.items() if 0x140000000 <= a < 0x180000000 and a not in skip}


def logged(writes):
    """test_r_init.py's log of the imports' calls, without D3D11CreateDeviceAndSwapChain's (the original's device)."""
    b = lambda a: writes.get(a, b"\0")
    n = struct.unpack("<I", b"".join(b(ri.LOG + k) for k in range(4)))[0]
    entries = [struct.unpack("<QQ", b"".join(b(ri.LOG + 8 + 16 * e + k) for k in range(16))) for e in range(n)]
    return [e for e in entries if e[0] != 0xD3D]


def check_device_limits_frame_latency(ctx):
    """The original's inputs (the description is not flip model), with the device R_PreCreateWindow kept in dx:
    no device is made or released; SetMaximumFrameLatency(1) on the DXGI device right after the QueryInterface that
    gets it; the swap chain made with the description on the device's own factory (P0031); everything else the
    original's."""
    ri.D3D[("IUnknown", 12 * 8)] = "i"

    def extra(i, want, got):
        calls = [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in got[3]]  # reconstructed callees as the original's
        assert not any(c[:3] in (("com", "ID3D11Device", 16), ("com", "ID3D11DeviceContext", 16)) for c in calls), \
            f"input {i}: the kept device was released"
        latency = [k for k, c in enumerate(calls) if c[:3] == ("com", "IUnknown", 12 * 8)]
        assert len(latency) == 1 and calls[latency[0]][4:] == (1,), f"input {i}: {calls}"
        assert calls[latency[0] - 1][:3] == ("com", "ID3D11Device", 0), f"input {i}: not after the QueryInterface"
        made = [c for c in calls if c[:3] == ("com", "IDXGIFactory", 10 * 8)]
        assert len(made) == 1 and made[0][4] == ("obj", 1), f"input {i}: {made}"  # the kept device, dx's first object
        assert made[0][5] == ("bytes", inp_desc[i]), f"input {i}: not the description"
        a, b = renumbered(without_creation(calls, False)), renumbered(without_creation(want[3], True))
        assert a == b, f"input {i}: calls differ:\n{a}\n{b}"
        assert got[0] == want[0] and got[1] == want[1], f"input {i}: result or buffers differ"
        assert logged(got[2]) == logged(want[2]), f"input {i}: the imports' calls differ"
        g, w = exe_writes(got[2]), exe_writes(want[2])
        diff = sorted(a for a in set(g) | set(w) if g.get(a) != w.get(a))
        assert not diff, f"input {i}: the exe's globals differ at {[(hex(a), g.get(a), w.get(a)) for a in diff[:12]]}"
    # the description without the waitable flag (0xCC bytes have it): this check is about the device's latency, P0007's
    # acquisition of the waitable object is checked in test_latency.py
    inputs, inp_desc = [], {}
    for k, (inp, p) in enumerate(zip(ri.CASES[-1]["inputs"], ri.device_inputs())):
        args = list(inp["args"])
        desc = bytearray(args[2])
        desc[DESC_FLAGS] &= ~WAITABLE
        args[2] = bytes(desc)
        desc[0x30:0x38] = struct.pack("<Q", args[0])  # OutputWindow, as the function sets it
        inp_desc[k] = bytes(desc)
        inputs.append(dict(inp, args=args, params=p))
    _device_compare(ctx, inputs, extra)


def check_device_falls_back_to_blit_model(ctx):
    """A flip-model description the swap chain's creation refuses: made again without the waitable flag (if it had
    it), then with the original's swap effect and without ALLOW_TEARING; r_flipModel and r_allowTearing are then
    false. The device is the one dx keeps throughout (P0031): nothing is made again but the swap chain."""
    ri.D3D[("IUnknown", 12 * 8)] = "i"
    flip_va, tearing_va, _ = flags_of(ctx)
    seen = []
    ctx.imports(dict(ri.DEVICE_IMPORTS, **NO_MONITOR))
    fk, ob = ctx.hooks(ri.DEVICE_FAKES), ctx.hooks(ri.DEVICE_SEEN)
    ran = 0
    for i, p in enumerate(ri.device_inputs(60, seed=5)):
        waitable = i % 2  # with the waitable flag the first fallback drops only that (P0007)
        desc = bytearray(0x48)
        struct.pack_into("<II", desc, DESC_SWAP_EFFECT, FLIP_DISCARD,
                         ALLOW_MODE_SWITCH | ALLOW_TEARING | (WAITABLE if waitable else 0))
        if p["parent_hr"] < 0 or not p["create_ok"] or not p["swapchain"]:
            continue
        base = ri.device_setup(p)

        def setup(w, base=base):
            base(w)
            model = w.m._com
            made = model.results[("IDXGIFactory", 10 * 8)]

            def refuse_flip(call):
                effect, flags = struct.unpack("<II", bytes(call.mu.mem_read(call.arg(1) + DESC_SWAP_EFFECT, 8)))
                seen.append((effect, flags))
                return 0x887A0001 if effect == FLIP_DISCARD else made(call)
            model.results[("IDXGIFactory", 10 * 8)] = refuse_flip
        seen.clear()
        args = [0x5150, 0, bytes(desc), ri.window_parms(0x5150, False)]
        got = ctx.m.call(ctx.enhanced("R_CreateDeviceInternal"), args, "int", setup, fk, ob)
        assert not isinstance(got[0], str), f"input {i}: {got[0]}"
        want = [(FLIP_DISCARD, ALLOW_MODE_SWITCH | ALLOW_TEARING | WAITABLE)] if waitable else []
        want += [(FLIP_DISCARD, ALLOW_MODE_SWITCH | ALLOW_TEARING), (0, ALLOW_MODE_SWITCH)]
        assert seen == want, f"input {i}: {seen}"
        assert struct.unpack_from("<II", got[1][0], DESC_SWAP_EFFECT) == (0, ALLOW_MODE_SWITCH), f"input {i}"
        assert read(got[2], flip_va, 1, 1) == b"\0" and read(got[2], tearing_va, 1) == b"\0", f"input {i}: flags"
        assert not any(c[0] in ("NvAPI_D3D11_CreateDeviceAndSwapChain",) for c in got[3]), f"input {i}"
        ran += 1
    assert ran > 10, f"only {ran} inputs ran"


def _present_setup(ctx, p, flip, tearing, fullscreen):
    flip_va, tearing_va, _ = flags_of(ctx)
    base = rb.make_setup(rb.STORE, p)

    flip_chain_va = flip_swap_chain_va(ctx)

    def run(w):
        base(w)
        w.write(flip_va, bytes([flip]))
        w.write(flip_chain_va, bytes([flip]))  # the swap chain is what r_flipModel made
        w.write(tearing_va, bytes([tearing]))
        model = w.m._com
        model.sigs.update({("ID3D11DeviceContext", 89 * 8): "ipp", ("ID3D11DeviceContext", 33 * 8): "ipp",
                           ("IUnknown", 2 * 8): ""})
        model.dumps[("ID3D11DeviceContext", 33 * 8)] = {1: 8}

        def om_get(call):
            call.mu.mem_write(call.arg(1), struct.pack("<Q", model.new("IUnknown")))
            call.mu.mem_write(call.arg(2), struct.pack("<Q", model.new("IUnknown")))
            return 0
        model.results[("ID3D11DeviceContext", 89 * 8)] = om_get
        model.results[("IDXGISwapChain", 11 * 8)] = lambda call: (
            call.mu.mem_write(call.arg(0), struct.pack("<i", fullscreen)), 0)[1]
    return run


def check_present(ctx):
    ctx.imports(rb.IMPORTS)
    fk, ob = ctx.hooks(rb.STORE_FAKES), ctx.hooks(rb.STORE_SEEN)
    checked = 0
    for k, inp in enumerate(rb.inputs(rb.STORE, 40, seed=99)[1:]):
        p = inp["params"]
        if p["capture"]:
            continue
        for flip in (0, 1):
            for tearing in (0, 1):
                for fullscreen in (0, 1):
                    setup = _present_setup(ctx, p, flip, tearing, fullscreen)
                    want = ctx.m.call(ctx.original("RB_SwapBuffers"), [], "void", setup, fk, ob)
                    got = ctx.m.call(ctx.enhanced("RB_SwapBuffers"), [], "void", setup, fk, ob)
                    assert not isinstance(got[0], str), got[0]
                    sync = 1 if p["vsync"] or p["loading"] else 0
                    calls = [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in got[3]]  # as the original's addresses
                    present = [c for c in calls if c[:3] == ("com", "IDXGISwapChain", 8 * 8)]
                    assert len(present) == 1, calls
                    # only a flip-model swap chain (made with ALLOW_TEARING) may present with tearing
                    expect = PRESENT_ALLOW_TEARING if flip and tearing and sync == 0 and not fullscreen else 0
                    assert present[0][4:] == (sync, expect), f"{flip}/{tearing}/{fullscreen}: {present}"
                    gets = [c for c in calls if c[:3] == ("com", "ID3D11DeviceContext", 89 * 8)]
                    sets = [c for c in calls if c[:3] == ("com", "ID3D11DeviceContext", 33 * 8)]
                    assert len(gets) == len(sets) == flip, calls
                    if flip:
                        i_get, i_present, i_set = (calls.index(gets[0]), calls.index(present[0]),
                                                   calls.index(sets[0]))
                        assert i_get < i_present < i_set, calls
                        rtv, dsv = calls[i_set + 1:i_set + 3]
                        assert rtv[:3] == dsv[:3] == ("com", "IUnknown", 2 * 8), "the views are released"
                    # the rest is the original's: drop the patch's own calls and compare
                    own = {("com", "ID3D11DeviceContext", 89 * 8), ("com", "ID3D11DeviceContext", 33 * 8),
                           ("com", "IUnknown", 2 * 8)}
                    rest = [c for c in calls if c[:3] not in own]
                    if flip and tearing and sync == 0:  # R_Present asks for the fullscreen state first
                        first = next(i for i, c in enumerate(rest) if c[:3] == ("com", "IDXGISwapChain", 11 * 8))
                        del rest[first]
                    orig = [c if c[:3] != ("com", "IDXGISwapChain", 8 * 8) else c[:5] + (expect,) for c in want[3]]
                    orig = [c for c in orig if c[:3] not in own]
                    assert rest == orig, f"{flip}/{tearing}/{fullscreen}: calls differ\n {rest}\n {orig}"
                    checked += 1
    assert checked > 50, checked


def idle_wait_times_out(m, mu):
    """P0008's idle wait, where the original calls Sleep(0): it times out and is logged as that Sleep, so both runs
    see the same script (test_renderthread.py checks the wait itself)."""
    rb.log(m, 0x51EE, 0)
    mu.reg_write(x86.UC_X86_REG_RAX, 0x102)


def check_resize_uses_swap_chain_flags(ctx):
    flip_va, tearing_va, checked_va = flags_of(ctx)
    ctx.imports(dict(rb.RT_IMPORTS, **{"kernel32.dll!WaitForMultipleObjects": (idle_wait_times_out, 4)}, **NO_MONITOR))
    fk, ob = ctx.hooks(rb.RT_FAKES), ctx.hooks(rb.RT_SEEN)
    ran = 0
    for k, inp in enumerate(rb.rt_inputs(120, seed=7)):
        p = inp["params"]
        if not (p["resize"] and p["hwnd"] and p["swap"]):
            continue
        # the swap chain's own flags (what it was created with), whatever the description would ask for now: a
        # windowed one with the waitable object, an exclusive-fullscreen one without, with and without tearing
        for tearing, created in ((0, ALLOW_MODE_SWITCH | WAITABLE), (1, ALLOW_MODE_SWITCH | ALLOW_TEARING | WAITABLE),
                                 (1, ALLOW_MODE_SWITCH | ALLOW_TEARING), (0, ALLOW_MODE_SWITCH)):
            def setup(w, p=p, tearing=tearing, created=created):
                rb.rt_setup(p)(w)
                w.write(tearing_va, bytes([tearing]))
                w.write(checked_va, b"\x01")  # asked already: no factory
                model = w.m._com
                model.sigs[("IDXGISwapChain", 12 * 8)] = "p"

                def get_desc(call, created=created):
                    call.write(call.arg(0), bytes(DESC_FLAGS) + struct.pack("<I", created) + bytes(4))
                    return 0
                model.results[("IDXGISwapChain", 12 * 8)] = get_desc
            want = ctx.m.call(ctx.original("RB_RenderThread"), [0], "void", setup, fk, ob)
            got = ctx.m.call(ctx.enhanced("RB_RenderThread"), [0], "void", setup, fk, ob)
            assert not isinstance(got[0], str), got[0]
            resize = lambda c: c[:3] == ("com", "IDXGISwapChain", 13 * 8)
            get_desc_call = lambda c: c[:3] == ("com", "IDXGISwapChain", 12 * 8)
            orig = [c[:8] + (created,) if resize(c) else c for c in canon(ctx, want[3], rb.RT_SEEN)]
            calls = canon(ctx, got[3], rb.RT_SEEN)
            # each resize reads the swap chain's description first: the one call the original doesn't make
            for i, c in enumerate(calls):
                if resize(c):
                    assert any(get_desc_call(d) for d in calls[:i]), f"input {k}: resize without GetDesc"
            # by name: a reconstructed callee (r_image_release.cpp) is observed at its DLL copy in the enhanced build
            assert [c for c in calls if not get_desc_call(c)] == orig, f"input {k}: calls differ"
            ran += any(resize(c) for c in got[3])
    assert ran > 10, ran


CHECKS = [check_description_is_flip_model, check_device_limits_frame_latency, check_device_falls_back_to_blit_model,
          check_present, check_resize_uses_swap_chain_flags]
