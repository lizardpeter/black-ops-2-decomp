"""P0031: R_PreCreateWindow's display modes without its overflow and leaks (Store build).

On the faithful test's machines (tests/differential/test_r_init_modes.py: DXGI's adapters, outputs and mode lists
through com.py, the CRT and the dvar calls faked):
- B0126: with more than 512 different sizes across the outputs, r_mode lists the first 512 (its table's room, a null
  after them) and says how many it left out; each output's r_mode%i still lists all of its own;
- B0127: every mode buffer operator new[] gives is freed, and an NVIDIA adapter NVAPI turns down gets its device and
  context released;
- B0128: without a DXGI factory it's the renderer's fatal error, with r_mode never read or registered;
- everything else is the original's: the same calls, and the same bytes written into dx.
"""
import struct

from unicorn import x86_const as x86

import test_flip as tf
import test_r_init as ri
import test_r_init_modes as rm
from test_mouse import _map

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0031"
DX_SIZE = 0x3D000  # dx up to the end of its mode tables and past
NEW, DELETE, PRINT = "??_U@YAPEAX_K@Z", "??_V@YAXPEAX@Z", "Com_Printf"


def hooks(ctx, log):
    """The faithful test's fakes, with operator new[] and delete[] paired by address and the console's text kept."""
    def new_array(mu):
        va = rm.new_array(mu)
        log["new"].append(va)
        return va

    def delete_array(mu):
        log["delete"].append(rm.arg(mu, 0))

    def com_printf(mu):
        m = rm.S["m"]
        fmt = m.read_cstr(rm.arg(mu, 1)).decode()
        values, i = [], 2
        for spec in fmt.replace("%%", "").split("%")[1:]:
            values.append(m.read_cstr(rm.arg(mu, i)).decode() if spec[:1] == "s"
                          else struct.unpack("<i", struct.pack("<I", rm.arg(mu, i) & 0xFFFFFFFF))[0])
            i += 1
        log["print"].append(fmt.replace("%i", "%d") % tuple(values))

    fakes = dict(rm.FAKES, **{NEW: new_array, DELETE: delete_array, PRINT: com_printf})
    observe = {k: v for k, v in rm.OBSERVE.items() if k != DELETE}
    return ctx.hooks(fakes), ctx.hooks(observe)


def run(ctx, fn, p, limit=20_000_000):
    log = {"new": [], "delete": [], "print": []}
    fakes, observe = hooks(ctx, log)
    ctx.imports(rm.IMPORTS)
    got = ctx.m.call(fn, [], "void", rm.setup(ctx.build, p), fakes, observe, limit=limit)
    return got, log


def dx_writes(ctx, writes):
    dx = rm.by_build[ctx.build]["dx"]
    return {a: v for a, v in writes.items() if dx <= a < dx + DX_SIZE}


def canonical(ctx, observed):
    # the original formats its error with va and never shows it (R_FatalInitError takes no message); the enhanced build
    # prints it instead (the log's "print")
    return [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in observed if c[0] != "va"]


def nvidia_turned_down(p):
    return any(a["vendor"] == 0x10DE and a["nv_status"] == 0 and a["nv_supported"] < 1 for a in p["adapters"])


def released(observed, kind):
    return [c for c in observed if c[:3] == ("com", kind, 16)]


def check_matches_original_and_frees_buffers(ctx):
    leaked = 0
    for inp in rm.inputs(ctx.build):
        p = next(c.cell_contents for c in inp["setup"].__closure__  # the machine the faithful test made
                 if isinstance(c.cell_contents, dict) and "adapters" in c.cell_contents)
        if p["factory_hr"] < 0 or nvidia_turned_down(p):
            continue  # checked on their own below
        want, want_log = run(ctx, ctx.original("R_PreCreateWindow"), p)
        got, got_log = run(ctx, ctx.enhanced("R_PreCreateWindow"), p)
        assert not isinstance(got[0], str), got[0]
        # these machines have at most 16 sizes: the only console line is the reason for a fatal error the original
        # shows too
        fatal = ("R_FatalInitError",) in want[3] and ctx.build == "t6mp_msstore"  # ZM prints nothing (P0026 is MP's)
        assert got_log["print"] == (["^1No valid resolutions of 800 x 600 or above found\n"] if fatal else []), \
            (got_log["print"], p)
        assert canonical(ctx, got[3]) == canonical(ctx, want[3]), p
        assert ctx.canon.writes(dx_writes(ctx, got[2])) == ctx.canon.writes(dx_writes(ctx, want[2])), p
        assert sorted(got_log["new"]) == sorted(got_log["delete"]), (got_log, p)
        assert got_log["new"] == want_log["new"]
        leaked += len(want_log["new"]) > len(want_log["delete"])
    assert leaked, "no case where the original leaks a mode buffer"


def adapter(vendor, outputs, **kw):
    a = {"vendor": vendor, "name": "x", "create_hr": 0, "level": 0xB000, "nv_status": 0, "nv_supported": 1,
         "nv_writes": 1, "outputs": outputs}
    a.update(kw)
    return a


def machine(adapters, **kw):
    p = {"factory_hr": 0, "nv_was": 1, "nv_init": 0, "remote": 0, "desktop": None, "existing": 0, "adapters": adapters}
    p.update(kw)
    return p


def check_nvidia_turned_down_is_released(ctx):
    outputs = [{"modes": [rm.mode(1920, 1080, 60)], "hr": [0]}]
    for supported in (0, -1):
        p = machine([adapter(0x10DE, outputs, nv_supported=supported), adapter(0x1002, outputs)])
        want, _ = run(ctx, ctx.original("R_PreCreateWindow"), p)
        got, _ = run(ctx, ctx.enhanced("R_PreCreateWindow"), p)
        assert not isinstance(got[0], str), got[0]
        for kind in ("ID3D11Device", "ID3D11DeviceContext"):
            assert len(released(want[3], kind)) == 0, (kind, want[3])
            assert len(released(got[3], kind)) == 1, (kind, got[3])
        rest = lambda obs: [c for c in canonical(ctx, obs) if c[:3] not in
                            (("com", "ID3D11Device", 16), ("com", "ID3D11DeviceContext", 16))]
        assert rest(got[3]) == rest(want[3])
        assert ctx.canon.writes(dx_writes(ctx, got[2])) == ctx.canon.writes(dx_writes(ctx, want[2]))


def check_no_factory_is_fatal(ctx):
    p = machine([adapter(0x1002, [{"modes": [rm.mode(1920, 1080, 60)], "hr": [0]}])], factory_hr=-0x7FFFBFFB)
    want, _ = run(ctx, ctx.original("R_PreCreateWindow"), p)
    got, log = run(ctx, ctx.enhanced("R_PreCreateWindow"), p)
    register = list(ctx.hooks({"_Dvar_RegisterEnum": 0}))
    assert ("R_FatalInitError",) not in want[3] and not any(c[0] in register for c in want[3])
    assert ("R_FatalInitError",) in got[3], got[3]
    assert not any(c[0] in register for c in got[3]), got[3]
    assert any("DXGI" in line for line in log["print"]) == (ctx.build == "t6mp_msstore"), log


def check_more_than_512_sizes(ctx):
    # eight outputs, 512 different sizes each, none shared: 4096 sizes of 800 x 600 or more
    outputs = [{"modes": [rm.mode(800 + 512 * o + i, 600 + o, 60) for i in range(512)], "hr": [0]} for o in range(8)]
    p = machine([adapter(0x1002, outputs)])
    got, log = run(ctx, ctx.enhanced("R_PreCreateWindow"), p, limit=1_000_000_000)
    assert not isinstance(got[0], str), got[0]
    dx = rm.by_build[ctx.build]["dx"]
    w = got[2]
    q = lambda a: struct.unpack("<Q", b"".join(w.get(a + k, b"\0") for k in range(8)))[0]
    names = [q(dx + rm.NAMES + 8 * i) for i in range(513)]
    assert all(names[:512]) and names[512] == 0, names[510:]
    def text(va):  # from what the call wrote (the harness puts the images back after each call)
        out = b""
        while w.get(va + len(out), b"\0") != b"\0":
            out += w[va + len(out)]
        return out.decode()
    assert text(names[0]) == "800x600" and text(names[511]) == "1311x600", (text(names[0]), text(names[511]))
    registered = [c for c in got[3] if c[0] in ctx.hooks({"_Dvar_RegisterEnum": 0})]
    assert [c[1] for c in registered] == [b"r_mode"] + [f"r_mode{i}".encode() for i in range(1, 9)], registered
    for monitor in range(8):
        table = dx + rm.MONITOR_NAMES + monitor * 513 * 8
        assert all(q(table + 8 * i) for i in range(512)) and q(table + 8 * 512) == 0, monitor
    if ctx.build == "t6mp_msstore":  # ZM prints nothing (P0026's console is MP's)
        assert log["print"] and "3584" in log["print"][0], log["print"]
    else:
        assert log["print"] == [], log["print"]


def device_vars(ctx):
    d = _map(ctx)
    return d["s_deviceByNvAPI"], d["s_deviceSetUp"]


def check_kept_nvapi_device_is_set_up_once(ctx):
    """R_CreateDeviceInternal on the device NVAPI made for R_PreCreateWindow: no device is made, and the original's
    NVIDIA set-up (stereo, multisample levels, TXAA) runs on it as on the original's own NVAPI device, the same calls
    and the same globals; once set up (another attempt R_Init retries), none of it runs again."""
    if ctx.build != "t6mp_msstore":
        return  # test_r_init.py's device model is the MP build's (dx at 1427F1D80); ZM's function is the same source
    ri.D3D[("IUnknown", 12 * 8)] = "i"
    by_nvapi, set_up = device_vars(ctx)
    ctx.imports(ri.DEVICE_IMPORTS)
    fk, ob = ctx.hooks(ri.DEVICE_FAKES), ctx.hooks(ri.DEVICE_SEEN)
    nv_init = set(ctx.hooks({"NvAPI_Initialize": 0}))
    tf.nvapi_create(ctx)
    nv_only = set(ctx.hooks({k: 0 for k in ("NvAPI_Stereo_CreateHandleFromIUnknown", "NvAPI_Stereo_IsActivated",
                                             "TxaaOpenDX", "Dvar_SetIntFromSource")}))
    ran = 0
    for i, p in enumerate(ri.device_inputs(120, seed=0x29)):
        # NVAPI initialised (R_PreCreateWindow did, making the device it keeps): the original then doesn't again
        p = dict(p, vendor=0x10DE, nv_status=0, nv_level=p["nv_level"] if p["nv_level"] >= 1 else 1, factory_hr=0,
                 enum_hr=0, parent_hr=0, create_ok=True, nv_was=1)
        args = [0x5150, 0, bytes(0x48), ri.window_parms(0x5150, False)]
        want = ctx.m.call(ctx.original("R_CreateDeviceInternal"), args, "int", ri.device_setup(p), fk, ob)
        if isinstance(want[0], str):
            continue
        want = want[:3] + (tf.objectified(ctx, want[3]),)
        for done in (0, 1):
            base = ri.device_setup(p)

            def setup(w, base=base, done=done):
                base(w)
                w.write(by_nvapi, b"\1")
                w.write(set_up, bytes([done]))
            got = ctx.m.call(ctx.enhanced("R_CreateDeviceInternal"), args, "int", setup, fk, ob)
            assert not isinstance(got[0], str), (i, got[0])
            got = got[:3] + (tf.objectified(ctx, got[3]),)
            calls = [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in got[3]]
            assert not any(c[0] in tf.NVAPI_CREATE or c[0] in nv_init for c in calls), (i, calls)
            orig = [c for c in want[3] if c[0] not in nv_init]
            if done:
                # the set-up: stereo, the multisample levels and what they set (r_aaSamplesMax), TXAA (r_txaaSupported)
                orig = [c for c in orig if c[0] not in nv_only and c[0] != "Dvar_SetVariant"
                        and c[:3] != ("com", "ID3D11Device", 30 * 8)]
            a, b = tf.renumbered(tf.without_creation(calls, False)), tf.renumbered(tf.without_creation(orig, True))
            assert a == b, (i, done, [x for x in a if x not in b], [x for x in b if x not in a], a[:8], b[:8])
            assert got[0] == want[0], (i, done, got[0], want[0])
            if not done:
                g, w = tf.exe_writes(got[2]), tf.exe_writes(want[2])
                diff = sorted(a for a in set(g) | set(w) if g.get(a) != w.get(a))
                assert not diff, (i, "globals", [(hex(a), g.get(a), w.get(a)) for a in diff[:16]])
            ran += 1
    assert ran > 50, ran


def check_device_made_on_the_chosen_adapter(ctx):
    """With no device in dx (R_Shutdown released it), R_CreateDeviceInternal makes one on dx.adapterIndex's adapter
    (not the default adapter), releases the context left over, and makes the swap chain on the new device."""
    if ctx.build != "t6mp_msstore":
        return  # test_r_init.py's device model is the MP build's (dx at 1427F1D80); ZM's function is the same source
    ri.D3D[("IUnknown", 12 * 8)] = "i"
    by_nvapi, set_up = device_vars(ctx)
    made = []

    def create(_, mu):
        made.append((ri.stack_arg(mu, 0), ri.stack_arg(mu, 1) & 0xFFFFFFFF))
        model = ri.DEV["model"]
        ri.out(ri.stack_arg(mu, 7), model.new("ID3D11Device", mu))
        ri.out(ri.stack_arg(mu, 8), ri.DEV["p"]["level"], "<I")
        ri.out(ri.stack_arg(mu, 9), model.new("ID3D11DeviceContext", mu))
        mu.reg_write(x86.UC_X86_REG_RAX, 0)
    ctx.imports(dict(ri.DEVICE_IMPORTS, **{"d3d11.dll!D3D11CreateDevice": (create, 10)}))
    fk, ob = ctx.hooks(ri.DEVICE_FAKES), ctx.hooks(ri.DEVICE_SEEN)
    args = [0x5150, 0, bytes(0x48), ri.window_parms(0x5150, False)]
    for adapter_index in (0, 1, 2):
        for level, ok in ((0xB000, True), (0xA000, True), (0x9300, False)):
            p = dict(ri.device_inputs(1)[0], vendor=0x1002, factory_hr=0, enum_hr=0, parent_hr=0, create_ok=True,
                     swapchain=True, adapter=adapter_index, level=level, fs_state=0)
            base = ri.device_setup(p)

            def setup(w, base=base):
                base(w)
                w.write(ri.DX + ri.F["device"], bytes(8))
                w.write(set_up, b"\1")
            made.clear()
            got = ctx.m.call(ctx.enhanced("R_CreateDeviceInternal"), args, "int", setup, fk, ob)
            assert isinstance(got[0], int), got[0]
            enums = [c for c in got[3] if c[:3] == ("com", "IDXGIFactory", 12 * 8)]
            assert [c[4] for c in enums] == [adapter_index], enums
            assert len(made) == 1 and made[0][0] != 0 and made[0][1] == 0, made  # that adapter, D3D_DRIVER_TYPE_UNKNOWN
            released = [c for c in got[3] if c[:3] == ("com", "ID3D11DeviceContext", 16)]
            chains = [c for c in got[3] if c[:3] == ("com", "IDXGIFactory", 10 * 8)]
            if not ok:  # below feature level 10_0: refused, as R_PreCreateWindow refuses it
                assert got[0] & 0x80000000 and not chains, (level, got[0], chains)
                continue
            assert got[0] == 0 and released and len(chains) == 1, (level, got[0], released, chains)
            device = struct.unpack("<Q", b"".join(got[2][ri.DX + ri.F["device"] + k] for k in range(8)))[0]
            assert chains[0][4] == ("obj", ri.DEV["model"].objects[device][1]), (chains, device)
    del by_nvapi


CHECKS = [check_matches_original_and_frees_buffers, check_nvidia_turned_down_is_released, check_no_factory_is_fatal,
          check_more_than_512_sizes, check_kept_nvapi_device_is_set_up_once, check_device_made_on_the_chosen_adapter]
