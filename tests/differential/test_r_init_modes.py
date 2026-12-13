"""gfx_d3d/r_init.cpp, Store: R_PreCreateWindow and its mode comparison.

R_PreCreateWindow walks DXGI's adapters and outputs (com.py's model, one machine per input: adapters with a vendor, a
device that is made or not, a feature level, and outputs with mode lists and the errors GetDisplayModeList gives),
then builds r_mode's strings. The imports (GetSystemMetrics, EnumDisplaySettingsA, D3D11CreateDevice, qsort) are
modelled and its callees faked; both runs are compared by the calls they make and what they write into dx.
qsort sorts in Python by the comparison's order (R_CompareModes is tested on its own), so the two runs, which pass
different comparison functions, get the same order.
"""
import functools
import random
import struct

from unicorn import UcError
from unicorn import x86_const as x86

from com import ComModel
from harness import OBJECTS

STORE = ["t6mp_msstore", "t6zm_msstore"]
by_build = {
    "t6mp_msstore": {"dx": 0x1427F1D80, "monitor_count_dvar": 0x1427E7008, "r_mode": 0x1427E6F98},
    "t6zm_msstore": {"dx": 0x1427EFE00, "monitor_count_dvar": 0x1427E5088, "r_mode": 0x1427E5018},
}
# dx fields (x64)
DEVICE, CONTEXT, VENDOR, FS_W, NV_INIT, ADAPTER_INDEX = 0x8, 0x10, 0x38, 0x48, 0x50, 0x480
MONITOR_COUNT, MODE_COUNT, MODES = 0xEF8, 0xEFC, 0xF1C
NAMES, TEXT, MONITOR_NAMES, MONITOR_TEXT = 0x1CF20, 0x1DF28, 0x20728, 0x28768
BUFFERS = 0x3C000000            # operator new[]'s blocks
BUFFERS_SIZE = 0x00400000
VA_TEXT = OBJECTS + 0x100
DVAR_MONITOR_COUNT, DVAR_R_MODE, DVAR_R_MODE_N = OBJECTS + 0x200, OBJECTS + 0x300, OBJECTS + 0x400
S = {}

SIGS = {("IDXGIFactory", 12 * 8): "ip", ("IDXGIFactory", 2 * 8): "", ("IDXGIAdapter", 8 * 8): "p",
        ("IDXGIAdapter", 7 * 8): "ip", ("IDXGIAdapter", 2 * 8): "", ("IDXGIOutput", 7 * 8): "p",
        ("IDXGIOutput", 8 * 8): "iipp", ("IDXGIOutput", 2 * 8): "", ("ID3D11Device", 2 * 8): "",
        ("ID3D11DeviceContext", 2 * 8): ""}


def arg(mu, i):
    if i < 4:
        return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])
    return struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 8 + 8 * i, 8)))[0]


def ret(mu, value):
    mu.reg_write(x86.UC_X86_REG_RAX, value & 0xFFFFFFFFFFFFFFFF)


def seen(*values):
    S["m"].observed.append(values)


def write(va, data):
    S["m"].program_write(va, data)


def GetSystemMetrics(m, mu):
    index = arg(mu, 0) & 0xFFFFFFFF
    seen("GetSystemMetrics", index)
    ret(mu, {0: 2560, 1: 1440, 0x1000: S["p"]["remote"]}.get(index, 0))


def EnumDisplaySettingsA(m, mu):
    p = S["p"]
    dm = arg(mu, 2)
    seen("EnumDisplaySettingsA", arg(mu, 0), arg(mu, 1) & 0xFFFFFFFF, struct.unpack("<H", bytes(mu.mem_read(dm + 0x24, 2)))[0])
    if p["desktop"]:
        mu.mem_write(dm + 0x6C, struct.pack("<II", *p["desktop"]))
    ret(mu, 1 if p["desktop"] else 0)


def make_device(mu, at):
    """The device, feature level and context outputs (stack arguments at, at+1, at+2)."""
    a = S["adapter"]
    model = S["model"]
    mu.mem_write(arg(mu, at), struct.pack("<Q", model.new("ID3D11Device", mu)))
    mu.mem_write(arg(mu, at + 1), struct.pack("<I", a["level"]))
    mu.mem_write(arg(mu, at + 2), struct.pack("<Q", model.new("ID3D11DeviceContext", mu)))


def create_args(mu):
    obj = S["model"].objects.get(arg(mu, 0), (None, arg(mu, 0)))[1]
    levels = bytes(mu.mem_read(arg(mu, 4), 12))
    return (obj, arg(mu, 1) & 0xFFFFFFFF, arg(mu, 2), arg(mu, 3) & 0xFFFFFFFF, levels, arg(mu, 5) & 0xFFFFFFFF,
            arg(mu, 6) & 0xFFFFFFFF)


def D3D11CreateDevice(m, mu):
    a = S["adapter"]
    seen("D3D11CreateDevice", *create_args(mu))
    if a["create_hr"] >= 0:
        make_device(mu, 7)
    ret(mu, a["create_hr"] & 0xFFFFFFFF)


def nv_create(mu):
    a = S["adapter"]
    seen("NvAPI_D3D11_CreateDevice", *create_args(mu))
    if a["nv_status"] == 0 or a["nv_writes"]:
        make_device(mu, 7)
        mu.mem_write(arg(mu, 10), struct.pack("<i", a["nv_supported"]))
    return a["nv_status"]


def qsort(m, mu):
    base, count, size = arg(mu, 0), arg(mu, 1), arg(mu, 2)
    seen("qsort", base, count, size)
    if count == 0:
        return
    data = bytes(mu.mem_read(base, count * size))
    items = [data[i * size:(i + 1) * size] for i in range(count)]

    def order(a, b):
        for off in (0, 4, 8):
            x, y = struct.unpack_from("<I", a, off)[0], struct.unpack_from("<I", b, off)[0]
            if x != y:
                d = (x - y) & 0xFFFFFFFF
                return d - (1 << 32) if d & 0x80000000 else d
        return 0
    items.sort(key=functools.cmp_to_key(order))
    write(base, b"".join(items))


IMPORTS = {"user32.dll!GetSystemMetrics": (GetSystemMetrics, 1),
           "user32.dll!EnumDisplaySettingsA": (EnumDisplaySettingsA, 3),
           "d3d11.dll!D3D11CreateDevice": (D3D11CreateDevice, 10),
           "api-ms-win-crt-utility-l1-1-0.dll!qsort": (qsort, 0)}


def CreateDXGIFactory1(m, mu):
    p = S["p"]
    seen("CreateDXGIFactory1", bytes(mu.mem_read(arg(mu, 0), 16)))
    if p["factory_hr"] >= 0:
        mu.mem_write(arg(mu, 1), struct.pack("<Q", S["model"].new("IDXGIFactory", mu)))
    ret(mu, p["factory_hr"] & 0xFFFFFFFF)


IMPORTS["dxgi.dll!CreateDXGIFactory1"] = (CreateDXGIFactory1, 2)


def new_array(mu):
    size = arg(mu, 0)
    seen("operator new[]", size)
    va = S["next"]
    S["next"] += (min(size, 0x40000) + 0xF) & ~0xF
    return va


def sprintf(mu):
    m = S["m"]
    fmt = m.read_cstr(arg(mu, 1)).decode()
    count = fmt.count("%i")
    values = [struct.unpack("<i", struct.pack("<I", arg(mu, 2 + i) & 0xFFFFFFFF))[0] for i in range(count)]
    text = (fmt.replace("%i", "%d") % tuple(values)).encode()
    write(arg(mu, 0), text + b"\0")
    return len(text)


def va(mu):
    m = S["m"]
    seen("va", m.read_cstr(arg(mu, 0)), arg(mu, 1) & 0xFFFFFFFF, arg(mu, 2) & 0xFFFFFFFF)
    return VA_TEXT


def fatal(mu):
    seen("R_FatalInitError")
    S["m"].end_call()


def register_enum(mu):
    name = S["m"].read_cstr(arg(mu, 0))
    return DVAR_R_MODE if name == b"r_mode" else DVAR_R_MODE_N


FAKES = {"NvAPI_Initialize": lambda mu: S["p"]["nv_init"], "NvAPI_D3D11_CreateDevice": nv_create,
         "??_U@YAPEAX_K@Z": new_array, "??_V@YAXPEAX@Z": lambda mu: None, "sprintf": sprintf, "va": va,
         "R_FatalInitError": fatal, "_Dvar_RegisterEnum": register_enum,
         "Dvar_FindMalleableVar": lambda mu: S["p"]["existing"], "R_ValidateModeDvar": lambda mu: None,
         "Dvar_SetIntFromSource": lambda mu: None}
OBSERVE = {"NvAPI_Initialize": "", "??_V@YAXPEAX@Z": "q", "sprintf": "xs", "_Dvar_RegisterEnum": "sqii",
           "Dvar_FindMalleableVar": "s", "R_ValidateModeDvar": "b", "Dvar_SetIntFromSource": "qii"}


def mode(w, h, num, den=1, fmt=0x1C, scan=1, scale=0):
    return struct.pack("<7I", w, h, num, den, fmt, scan, scale)


def setup(build, p):
    va_ = by_build[build]
    dx = va_["dx"]

    def run(w):
        m = w.m
        S.clear()
        S.update(m=m, p=p, next=BUFFERS)
        try:
            m.mu.mem_map(BUFFERS, BUFFERS_SIZE)
        except UcError:
            pass
        model = ComModel(SIGS)
        model.install(m)
        S["model"] = model
        adapters = p["adapters"]
        for a in adapters:  # each run starts the mode lists' call counts again
            for o in a["outputs"]:
                o["calls"] = 0

        def enum_adapters(call):
            i = call.arg(0)
            if i >= len(adapters):
                return 0x887A0002
            S["adapter"] = adapters[i]
            call.out_object(1, "IDXGIAdapter")
            return 0
        model.results[("IDXGIFactory", 12 * 8)] = enum_adapters

        def adapter_desc(call):
            a = S["adapter"]
            call.mu.mem_write(call.arg(0), a["name"].encode("utf-16-le").ljust(256, b"\0")
                              + struct.pack("<4I", a["vendor"], 0x1234, 5, 6))
            return 0
        model.results[("IDXGIAdapter", 8 * 8)] = adapter_desc

        def enum_outputs(call):
            outputs = S["adapter"]["outputs"]
            i = call.arg(0)
            if i >= len(outputs):
                return 0x887A0002
            S["output"] = outputs[i]
            call.out_object(1, "IDXGIOutput")
            return 0
        model.results[("IDXGIAdapter", 7 * 8)] = enum_outputs
        model.results[("IDXGIOutput", 7 * 8)] = lambda call: (call.mu.mem_write(call.arg(0), bytes(0x60)), 0)[1]

        def mode_list(call):
            o = S["output"]
            n = o.setdefault("calls", 0)
            o["calls"] = n + 1
            count_va, buffer = call.arg(2), call.arg(3)
            modes = o["modes"]
            hr = o["hr"][n] if n < len(o["hr"]) else 0
            if hr < 0 and hr != -0x7785FFFD:
                return hr
            have = struct.unpack("<I", bytes(call.mu.mem_read(count_va, 4)))[0]
            if buffer == 0:
                call.mu.mem_write(count_va, struct.pack("<I", len(modes)))
                return hr
            given = modes[:have]
            call.mu.mem_write(buffer, b"".join(given))
            if len(modes) > have:
                return -0x7785FFFD
            call.mu.mem_write(count_va, struct.pack("<I", len(modes)))
            return hr
        model.results[("IDXGIOutput", 8 * 8)] = mode_list
        w.write(dx + NV_INIT, bytes([p["nv_was"]]))
        w.write(dx + MONITOR_COUNT, struct.pack("<I", 0))
        w.write(dx + DEVICE, struct.pack("<QQ", 0x0D0D, 0x0C0C))
        w.u64(va_["monitor_count_dvar"], DVAR_MONITOR_COUNT)
        w.u64(va_["r_mode"], 0x5EED)
        w.write(VA_TEXT, b"No valid resolutions\0")
    return run


SIZES = [(640, 480), (800, 600), (1024, 768), (1280, 720), (1280, 1024), (1366, 768), (1600, 900), (1920, 1080),
         (1920, 1200), (2560, 1080), (2560, 1440), (3440, 1440), (3840, 2160), (799, 600), (800, 599), (720, 576)]


def random_modes(r, n):
    out = []
    for _ in range(n):
        w, h = r.choice(SIZES)
        out.append(mode(w, h, r.choice([60, 59940, 144, 120000, 60]), r.choice([1, 1000, 1001]),
                        scale=r.choice([0, 1, 2])))
    return out


def random_output(r):
    kind = r.random()
    if kind < 0.6:
        return {"modes": random_modes(r, r.choice([1, 3, 12, 40])), "hr": [0]}
    if kind < 0.7:
        return {"modes": random_modes(r, r.choice([513, 600])), "hr": []}            # MORE_DATA, then the count
    if kind < 0.75:
        return {"modes": random_modes(r, 520), "hr": [0, -5]}                         # the count query fails
    if kind < 0.8:
        return {"modes": random_modes(r, 530), "hr": [0, 0, -6]}                      # the second list fails
    if kind < 0.88:
        return {"modes": [], "hr": [-0x7785FFFE]}                                    # NOT_FOUND
    if kind < 0.96:
        return {"modes": [], "hr": [-0x7785FFDE]}                                    # NOT_CURRENTLY_AVAILABLE
    return {"modes": random_modes(r, 4), "hr": [-0x7FFFBFFB]}                         # another error


def random_adapter(r):
    vendor = r.choice([0x10DE, 0x10DE, 0x1002, 0x8086, 0x1414])
    return {"vendor": vendor, "name": r.choice(["NVIDIA GeForce RTX 3080", "AMD Radeon", "Intel UHD", ""]),
            "create_hr": r.choice([0, 0, 0, -0x7785FFFB]), "level": r.choice([0xB000, 0xB000, 0xA100, 0xA000, 0x9300]),
            "nv_status": r.choice([0, 0, 0, -1]), "nv_supported": r.choice([1, 1, 2, 0, -1]),
            "nv_writes": r.randrange(2),
            "outputs": [random_output(r) for _ in range(r.choice([0, 1, 1, 1, 2, 3, 9]))]}


def inputs(build, n=300, seed=0x71F5A0):
    r = random.Random(seed)
    out = []
    for i in range(n):
        p = {"factory_hr": r.choice([0] * 12 + [-0x7FFFBFFB]), "nv_was": r.randrange(2), "nv_init": r.choice([0, -1]),
             "remote": r.choice([0, 0, 1]), "desktop": r.choice([(1920, 1080), (800, 600), (640, 480), None]),
             "existing": r.choice([0, DVAR_R_MODE]),
             "adapters": [random_adapter(r) for _ in range(r.choice([0, 1, 1, 2, 3]))]}
        out.append({"args": [], "setup": setup(build, p)})
    return out


def compare_inputs(n=400, seed=0x71F580):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        a = [r.choice([0, 1, 800, 1920, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF]) for _ in range(3)]
        b = [x if r.random() < 0.5 else r.choice([0, 1, 800, 1920, 0x80000001, 0xFFFFFFFF]) for x in a]
        out.append({"args": [struct.pack("<7I", *a, 1, 0x1C, 9, 9), struct.pack("<7I", *b, 2, 0x1C, 8, 8)]})
    return out


CASES = [
    {"name": "R_CompareModes", "ret": "int", "builds": STORE, "inputs": compare_inputs()},
    {"name": "R_PreCreateWindow", "ret": "void", "builds": STORE, "imports": IMPORTS, "fakes": FAKES,
     "observe": OBSERVE, "by_build": {b: {"inputs": inputs(b)} for b in STORE}},
]
