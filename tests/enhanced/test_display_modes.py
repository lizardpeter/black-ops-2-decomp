"""P0031: R_PreCreateWindow's display modes without its overflow and leaks (Store build).

On the faithful test's machines (tests/differential/test_r_init_modes.py: DXGI's adapters, outputs and mode lists
through com.py, the CRT and the dvar calls faked):
- B0126: with more than 512 different sizes across the outputs, r_mode lists the first 512 (its table's room, a null
  after them) and says how many it left out; each output's r_mode%i still lists all of its own;
- B0127: every mode buffer operator new[] gives is freed, and an NVIDIA adapter NVAPI turns down gets its device and
  context released;
- B0128: without a DXGI factory it's the renderer's fatal error, with r_mode never read or registered;
- B0129: an output listing more modes than dx.displayModes' 512 keeps every size, each with its highest rates first;
- B0130: r_mode defaults to the game monitor's native size (Windows' preferred mode), else its desktop size, else the
  largest; each r_mode%i to its own monitor's; R_ValidateModeDvar sets r_mode to r_defaultMode's mode when listed,
  else to that native size;
- everything else is the original's: the same calls, and the same bytes written into dx (with no output over 512
  modes, and the defaults aside).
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


# Windows' display configuration, as Sys_MonitorNativeSize asks it (enhanced/win32/win_display.cpp): each monitor handle
# HMON + n is display n + 1 ("\\\\.\\DISPLAYn"), with a native size when DISPLAY["native"] has one for n
HMON = 0x4D00
DISPLAY = {"native": {}, "primary": HMON, "dpi": [], "hz": 0}
# P0034's settings, as the fakes register them: {name: dvar address}, and what they were set to
REFRESH_DVARS = {"r_refreshRate": rm.OBJECTS + 0xA00, "r_refreshRates": rm.OBJECTS + 0xA80,
                 "r_displayRefreshRate": rm.OBJECTS + 0xB00}
ALLOC = 0x3C300000  # VirtualAlloc's block, inside test_r_init_modes.py's buffer region (above what operator new[] uses)


def _monitor_info(m, mu):
    n = rm.arg(mu, 0) - HMON
    if not 0 <= n < 8:
        return rm.ret(mu, 0)
    m.program_write(rm.arg(mu, 1) + 40, f"\\\\.\\DISPLAY{n + 1}".encode() + b"\0")
    rm.ret(mu, 1)


def _buffer_sizes(m, mu):
    paths = len(DISPLAY["native"])
    m.program_write(rm.arg(mu, 1), struct.pack("<I", paths))
    m.program_write(rm.arg(mu, 2), struct.pack("<I", paths))
    rm.ret(mu, 0)


def _query(m, mu):
    paths = rm.arg(mu, 2)
    for k, n in enumerate(sorted(DISPLAY["native"])):  # path k: source id n, target id 100 + n
        m.program_write(paths + 72 * k, struct.pack("<QI", 7, n) + bytes(8) + struct.pack("<QI", 7, 100 + n))
    rm.ret(mu, 0)


def _device_info(m, mu):
    header = rm.arg(mu, 0)
    kind, _, _, ident = struct.unpack("<IIQI", bytes(mu.mem_read(header, 20)))
    if kind == 1:  # the source's GDI name
        m.program_write(header + 20, f"\\\\.\\DISPLAY{ident + 1}".encode("utf-16-le") + b"\0\0")
    elif kind == 3:  # the target's preferred mode
        m.program_write(header + 20, struct.pack("<II", *DISPLAY["native"][ident - 100]))
    rm.ret(mu, 0)


def _alloc(m, mu):
    rm.ret(mu, ALLOC)


def _dpi_aware(m, mu):
    DISPLAY["dpi"].append(struct.unpack("<q", struct.pack("<Q", rm.arg(mu, 0)))[0])
    rm.ret(mu, 1)


def _metrics(m, mu):  # test_r_init_modes.py's, noting when the first metric is asked for (after DPI awareness, P0034)
    DISPLAY["dpi"].append("metrics")
    rm.GetSystemMetrics(m, mu)


def _current_settings(m, mu):  # EnumDisplaySettingsA: Sys_MonitorRefreshRate's current rate, else the faithful model
    name = m.read_cstr(rm.arg(mu, 0)) if rm.arg(mu, 0) else b""
    if name.startswith(b"\\\\.\\DISPLAY"):
        m.program_write(rm.arg(mu, 2) + 0x78, struct.pack("<I", DISPLAY["hz"]))  # dmDisplayFrequency
        return rm.ret(mu, 1)
    rm.EnumDisplaySettingsA(m, mu)


DISPLAY_IMPORTS = {"user32.dll!SetProcessDpiAwarenessContext": (_dpi_aware, 1),
                   "user32.dll!GetSystemMetrics": (_metrics, 1),
                   "user32.dll!EnumDisplaySettingsA": (_current_settings, 3),
                   "user32.dll!MonitorFromWindow": (lambda m, mu: rm.ret(mu, DISPLAY["primary"]), 2),
                   "user32.dll!GetMonitorInfoA": (_monitor_info, 2),
                   "user32.dll!GetDisplayConfigBufferSizes": (_buffer_sizes, 3),
                   "user32.dll!QueryDisplayConfig": (_query, 6),
                   "user32.dll!DisplayConfigGetDeviceInfo": (_device_info, 1),
                   "kernel32.dll!VirtualAlloc": (_alloc, 4),
                   "kernel32.dll!VirtualFree": (lambda m, mu: rm.ret(mu, 1), 3)}


# For checks that only pass through P0034's refresh rate (R_GameOutput asks for the game's monitor): no monitor, so the
# game's output is the first; with no modes listed exclusive fullscreen then asks for no rate (0/0), as the original
NO_MONITOR = {"user32.dll!MonitorFromWindow": (lambda m, mu: rm.ret(mu, 0), 2)}


def device_fakes(ctx, **more):
    """test_r_init.py's fakes for creating the device, on a display that isn't in HDR: whether it is, and the dvars
    that go with it, are asked while the swap chain is made (P0194), which the original doesn't do."""
    return ctx.hooks(dict(ri.DEVICE_FAKES, **more)) | {ctx.enhanced("Hdr_Wanted"): lambda mu: 0}


def with_outputs_described(setup, outputs):
    """The faithful setup, with each output's description giving its monitor handle and desktop size."""
    def run(w):
        setup(w)
        model = w.m._com

        def desc(call):
            o = rm.S["output"]
            n = next(k for k, x in enumerate(outputs) if x is o)
            width, height = o.get("desktop", (0, 0))
            call.mu.mem_write(call.arg(0), bytes(64) + struct.pack("<4iII", 0, 0, width, height, 1, 0)
                              + struct.pack("<Q", HMON + n))
            return 0
        model.results[("IDXGIOutput", 7 * 8)] = desc
    return run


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

    def register(mu):  # P0034's settings (_Dvar_RegisterInt, _Dvar_RegisterString)
        return REFRESH_DVARS[rm.S["m"].read_cstr(rm.arg(mu, 0)).decode()]

    def get_int(mu):  # r_mode's current index and r_refreshRate's, as the run asks (log["ints"])
        return log["ints"].get(rm.arg(mu, 0), 0)

    def set_variant(mu):
        if rm.arg(mu, 0) == REFRESH_DVARS["r_refreshRates"]:
            log["rates"].append(rm.S["m"].read_cstr(struct.unpack("<Q", bytes(mu.mem_read(rm.arg(mu, 1), 8)))[0]).decode())

    def set_int(mu):
        if rm.arg(mu, 0) == REFRESH_DVARS["r_displayRefreshRate"]:
            log["display"].append(rm.arg(mu, 1) & 0xFFFFFFFF)

    def sprintf(mu):  # test_r_init_modes.py's, with %u (P0034's rate list) as well as %i
        m = rm.S["m"]
        fmt = m.read_cstr(rm.arg(mu, 1)).decode()
        values, i = [], 2
        for spec in fmt.split("%")[1:]:
            raw = rm.arg(mu, i) & 0xFFFFFFFF
            values.append(raw if spec[:1] == "u" else struct.unpack("<i", struct.pack("<I", raw))[0])
            i += 1
        text = (fmt.replace("%i", "%d").replace("%u", "%d") % tuple(values)).encode()
        rm.write(rm.arg(mu, 0), text + b"\0")
        return len(text)

    fakes = dict(rm.FAKES, **{NEW: new_array, DELETE: delete_array, PRINT: com_printf, "sprintf": sprintf,
                              "_Dvar_RegisterInt": register,
                              "_Dvar_RegisterString": register, "Dvar_GetInt": get_int, "Dvar_SetVariant": set_variant,
                              "Dvar_SetIntFromSource": set_int})
    observe = {k: v for k, v in rm.OBSERVE.items() if k != DELETE}
    return ctx.hooks(fakes), ctx.hooks(observe)


def run(ctx, fn, p, limit=20_000_000, native=None, primary=HMON, described=False, ints=None, hz=0):
    log = {"new": [], "delete": [], "print": [], "rates": [], "display": [], "ints": ints or {}}
    fakes, observe = hooks(ctx, log)
    DISPLAY.update(native=native or {}, primary=primary, dpi=[], hz=hz)
    ctx.imports(dict(rm.IMPORTS, **DISPLAY_IMPORTS))
    setup = rm.setup(ctx.build, p)
    if described:
        setup = with_outputs_described(setup, [o for a in p["adapters"] for o in a["outputs"]][:8])
    got = ctx.m.call(fn, [], "void", setup, fakes, observe, limit=limit)
    return got, log


def dx_writes(ctx, writes):
    dx = rm.by_build[ctx.build]["dx"]
    return {a: v for a, v in writes.items() if dx <= a < dx + DX_SIZE}


def canonical(ctx, observed, defaults=True):
    # the original formats its error with va and never shows it (R_FatalInitError takes no message); the enhanced build
    # prints it instead (the log's "print"). defaults=False sets aside the r_mode defaults _Dvar_RegisterEnum is given
    # (B0130, checked on their own).
    register = set(ctx.hooks({"_Dvar_RegisterEnum": 0}))
    out = []
    for c in observed:
        if c[0] == "va" or b"%u" in c or b" %u" in c:  # P0034's r_refreshRates, printed by sprintf: the enhanced build's own
            continue
        c = (ctx.canon.code(c[0]),) + tuple(c[1:])
        if not defaults and c[0] in {ctx.canon.code(a) for a in register}:
            c = c[:3] + (None,) + c[4:]
        out.append(c)
    return out


def too_many_modes(p):
    return any(len(o["modes"]) > 512 for a in p["adapters"] for o in a["outputs"])


def nvidia_turned_down(p):
    return any(a["vendor"] == 0x10DE and a["nv_status"] == 0 and a["nv_supported"] < 1 for a in p["adapters"])


def released(observed, kind):
    return [c for c in observed if c[:3] == ("com", kind, 16)]


def check_matches_original_and_frees_buffers(ctx):
    leaked = compared = 0
    for inp in rm.inputs(ctx.build):
        p = next(c.cell_contents for c in inp["setup"].__closure__  # the machine the faithful test made
                 if isinstance(c.cell_contents, dict) and "adapters" in c.cell_contents)
        if p["factory_hr"] < 0 or nvidia_turned_down(p) or too_many_modes(p):
            continue  # checked on their own below
        want, want_log = run(ctx, ctx.original("R_PreCreateWindow"), p)
        got, got_log = run(ctx, ctx.enhanced("R_PreCreateWindow"), p)
        assert not isinstance(got[0], str), got[0]
        # these machines have at most 16 sizes: the only console line is the reason for a fatal error the original
        # shows too
        fatal = ("R_FatalInitError",) in want[3]
        assert got_log["print"] == (["^1No valid resolutions of 800 x 600 or above found\n"] if fatal else []), \
            (got_log["print"], p)
        assert canonical(ctx, got[3], False) == canonical(ctx, want[3], False), p
        assert ctx.canon.writes(dx_writes(ctx, got[2])) == ctx.canon.writes(dx_writes(ctx, want[2])), p
        assert sorted(got_log["new"]) == sorted(got_log["delete"]), (got_log, p)
        compared += 1
        assert got_log["new"] == want_log["new"]
        leaked += len(want_log["new"]) > len(want_log["delete"])
    assert leaked, "no case where the original leaks a mode buffer"
    assert compared > 100, compared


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
        rest = lambda obs: [c for c in canonical(ctx, obs, False) if c[:3] not in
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
    assert any("DXGI" in line for line in log["print"]), log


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
    assert log["print"] and "3584" in log["print"][0], log["print"]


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
    ctx.imports(dict(ri.DEVICE_IMPORTS, **NO_MONITOR))
    fk, ob = device_fakes(ctx), ctx.hooks(ri.DEVICE_SEEN)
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
    ctx.imports(dict(ri.DEVICE_IMPORTS, **{"d3d11.dll!D3D11CreateDevice": (create, 10)}, **NO_MONITOR))
    fk, ob = device_fakes(ctx), ctx.hooks(ri.DEVICE_SEEN)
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


def registered(ctx, observed):
    """_Dvar_RegisterEnum's calls: {name: default index}."""
    register = set(ctx.hooks({"_Dvar_RegisterEnum": 0}))
    return {c[1].decode(): c[3] for c in observed if c[0] in register}


def names_of(w, table, count):
    q = lambda a: struct.unpack("<Q", b"".join(w.get(a + k, b"\0") for k in range(8)))[0]

    def text(va):
        out = b""
        while w.get(va + len(out), b"\0") != b"\0":
            out += w[va + len(out)]
        return out.decode()
    return [text(q(table + 8 * i)) for i in range(count) if q(table + 8 * i)]


SIZES = [(800 + 64 * i, 600 + 36 * i) for i in range(48)] + [(3840, 2160)]  # 49 sizes, 3840 x 2160 the largest
RATES = [(60, 1), (60000, 1001), (75, 1), (100, 1), (120, 1), (144, 1), (165, 1), (240, 1)]


def check_more_modes_than_the_list_holds(ctx):
    """B0129: an output listing 49 sizes at 8 rates and 3 scalings (1176 modes, smallest sizes first, as DXGI lists
    them): the original keeps the first 512 and loses the largest sizes; the enhanced build keeps 512 with every size,
    each with its highest rate (240 Hz) at every scaling."""
    modes = [rm.mode(w, h, num, den, scale=sc) for (w, h) in SIZES for num, den in RATES for sc in (0, 1, 2)]
    p = machine([adapter(0x1002, [{"modes": modes, "hr": []}])])
    dx = rm.by_build[ctx.build]["dx"]
    for fn, every_size in ((ctx.original("R_PreCreateWindow"), False), (ctx.enhanced("R_PreCreateWindow"), True)):
        got, _ = run(ctx, fn, p, limit=200_000_000)
        assert not isinstance(got[0], str), got[0]
        w = got[2]
        count = struct.unpack("<I", b"".join(w.get(dx + rm.MODE_COUNT + k, b"\0") for k in range(4)))[0]
        assert count == 512, count
        kept = [struct.unpack("<7I", b"".join(w.get(dx + rm.MODES + 28 * i + k, b"\0") for k in range(28)))
                for i in range(count)]
        sizes = {(m[0], m[1]) for m in kept}
        names = names_of(w, dx + rm.NAMES, 513)
        if not every_size:
            assert (3840, 2160) not in sizes and "3840x2160" not in names, "the original kept the largest size"
            continue
        assert sizes == set(SIZES), sorted(set(SIZES) - sizes)
        for size in SIZES:
            top = {m[6] for m in kept if (m[0], m[1]) == size and (m[2], m[3]) == (240, 1)}
            assert top == {0, 1, 2}, (size, top)  # every scaling at the highest rate
        assert names[-1] == "3840x2160" and len(names) == len(SIZES), names[-3:]


def check_default_is_the_native_size(ctx):
    """B0130: r_mode's default is the game monitor's native size (Windows' preferred mode for it), else its desktop
    size, else the largest size; r_mode1 ... each their own monitor's. The game monitor is r_monitor's, else the one
    Windows calls primary."""
    sizes = [(800, 600), (1280, 720), (1920, 1080), (2560, 1440), (3840, 2160)]
    one = lambda listed: [rm.mode(w, h, 60) for (w, h) in listed]
    outputs = [{"modes": one(sizes), "hr": [0], "desktop": (2560, 1440)},     # native 3840 x 2160 (display 1)
               {"modes": one(sizes[:3]), "hr": [0], "desktop": (1920, 1080)},  # no native: its desktop
               {"modes": one(sizes[:4]), "hr": [0], "desktop": (1024, 768)}]   # neither listed: the largest
    p = machine([adapter(0x1002, outputs)])
    native = {0: (3840, 2160), 1: (5120, 2880)}  # display 2's native size isn't one it lists
    for primary, want_r_mode in ((HMON, "3840x2160"), (HMON + 1, "1920x1080"), (HMON + 2, "2560x1440")):
        got, _ = run(ctx, ctx.enhanced("R_PreCreateWindow"), p, native=native, primary=primary, described=True)
        assert not isinstance(got[0], str), got[0]
        dx = rm.by_build[ctx.build]["dx"]
        names = names_of(got[2], dx + rm.NAMES, 513)
        defaults = registered(ctx, got[3])
        assert names[defaults["r_mode"]] == want_r_mode, (primary, names, defaults)
        per_monitor = [names_of(got[2], dx + rm.MONITOR_NAMES + 513 * 8 * k, 513) for k in range(3)]
        assert [per_monitor[k][defaults[f"r_mode{k + 1}"]] for k in range(3)] == \
            ["3840x2160", "1920x1080", "2560x1440"], defaults
    want, _ = run(ctx, ctx.original("R_PreCreateWindow"), p, native=native, described=True)
    assert set(registered(ctx, want[3]).values()) == {0}, "the original's defaults are its first, smallest sizes"


def check_validate_mode_dvar(ctx):
    """R_ValidateModeDvar: r_defaultMode's mode when it is listed, as the original's; otherwise the game monitor's
    native size (s_nativeMode), where the original sets the desktop's size only when that is listed."""
    import symbols
    dx = rm.by_build[ctx.build]["dx"]
    r_default = next(v for n, (v, k) in symbols.table(ctx.build).items() if symbols.scoped_name(n) == "r_defaultMode")
    native = _map(ctx)["s_nativeMode"]
    names = [b"800x600", b"1920x1080", b"2560x1440"]
    seen = []
    fakes = ctx.hooks({"Dvar_SetIntFromSource": lambda mu: seen.append((rm.arg(mu, 1) & 0xFFFFFFFF,
                                                                         rm.arg(mu, 2) & 0xFFFFFFFF)),
                       "R_SetModeDvar": lambda mu: seen.append(("R_SetModeDvar",))})
    TEXT, DVAR = rm.OBJECTS + 0x600, rm.OBJECTS + 0x700
    for default, external, want in ((b"1920x1080", 0, (1, 0)), (b"1920x1080", 1, (1, 1)), (b"1024x768", 0, (2, 0)),
                                    (None, 0, (2, 0)), (b"", 1, (2, 1))):
        def setup(w, default=default):
            for i, n in enumerate(names):
                w.write(TEXT + 0x40 * i, n + b"\0")
                w.u64(dx + rm.NAMES + 8 * i, TEXT + 0x40 * i)
            w.u64(dx + rm.NAMES + 8 * len(names), 0)
            w.write(native, struct.pack("<i", 2))
            if default is None:
                w.u64(r_default, 0)
            else:
                w.write(TEXT + 0x100, default + b"\0")
                w.write(DVAR + 0x18, struct.pack("<i", 8))  # DVAR_TYPE_STRING
                w.u64(DVAR + 0x20, TEXT + 0x100)
                w.u64(r_default, DVAR)
        seen.clear()
        got = ctx.m.call(ctx.enhanced("R_ValidateModeDvar"), [external], "void", setup, fakes)
        assert not isinstance(got[0], str), got[0]
        assert seen == [want], (default, external, seen)


CHECKS = [check_matches_original_and_frees_buffers, check_nvidia_turned_down_is_released, check_no_factory_is_fatal,
          check_more_than_512_sizes, check_kept_nvapi_device_is_set_up_once, check_device_made_on_the_chosen_adapter,
          check_more_modes_than_the_list_holds, check_default_is_the_native_size, check_validate_mode_dvar]
