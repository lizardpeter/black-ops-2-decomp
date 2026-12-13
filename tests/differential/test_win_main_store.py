"""win32/win_main.cpp, Store build: Sys_FindInfo.

Every import it calls is modelled (kernel32's memory status, user32's message box, the CRT's wcstombs and exit, DXGI's
factory and adapter through com.py), and its callees faked, so the two runs see the same machine and are compared by
the calls they make and what they write into sys_info.
"""
import random
import struct

from unicorn import x86_const as x86

from com import ComModel
from harness import OBJECTS

STORE = ["t6mp_msstore", "t6zm_msstore"]
by_build = {  # the data Sys_FindInfo reads and writes, per build
    "t6mp_msstore": {"sys_info": 0x14420FA90, "cpu_count": 0x14406FC3C, "tick": 0x1421E1B50},
    "t6zm_msstore": {"sys_info": 0x14420DB10, "cpu_count": 0x14406DCBC, "tick": 0x1421DFBD0},
}
STATUS_EX = OBJECTS + 0x800   # where GetProcAddress's GlobalMemoryStatusEx is (a `ret`, modelled by Machine.provide)
TITLE, BODY = OBJECTS + 0x900, OBJECTS + 0x940
S = {}

DXGI = {("IDXGIFactory", 12 * 8): "ip", ("IDXGIFactory", 2 * 8): "", ("IDXGIAdapter", 8 * 8): "p",
        ("IDXGIAdapter", 2 * 8): ""}


def arg(mu, i):
    if i < 4:
        return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])
    return struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 8 + 8 * i, 8)))[0]


def ret(mu, value):
    mu.reg_write(x86.UC_X86_REG_RAX, value & 0xFFFFFFFFFFFFFFFF)


def seen(*values):
    S["m"].observed.append(values)


def GetModuleHandleA(m, mu):
    seen("GetModuleHandleA", m.read_cstr(arg(mu, 0)))
    ret(mu, 0x7FF0000 if S["p"]["kernel32"] else 0)


def GetProcAddress(m, mu):
    seen("GetProcAddress", arg(mu, 0), m.read_cstr(arg(mu, 1)))
    ret(mu, STATUS_EX if S["p"]["status_ex"] else 0)


def status_ex(mu):
    """GlobalMemoryStatusEx: MEMORYSTATUSEX, dwLength 0x40, ullTotalPhys +8, ullAvailVirtual +0x30."""
    p = S["p"]
    va = arg(mu, 0)
    seen("GlobalMemoryStatusEx", struct.unpack("<I", bytes(mu.mem_read(va, 4)))[0])
    mu.mem_write(va + 4, struct.pack("<I7Q", 33, p["total"], 1, 2, 3, 4, p["avail"], 5))
    return 1


def GlobalMemoryStatus(m, mu):
    """MEMORYSTATUS, dwLength 0x38: dwTotalPhys +8, dwAvailVirtual +0x30 (SIZE_T on x64)."""
    p = S["p"]
    va = arg(mu, 0)
    seen("GlobalMemoryStatus", struct.unpack("<I", bytes(mu.mem_read(va, 4)))[0])
    mu.mem_write(va + 4, struct.pack("<I6Q", 44, p["total"], 1, 2, 3, 4, p["avail"]))


def GetActiveWindow(m, mu):
    ret(mu, 0xA11CE)


def MessageBoxA(m, mu):
    seen("MessageBoxA", arg(mu, 0), m.read_cstr(arg(mu, 1)), m.read_cstr(arg(mu, 2)), arg(mu, 3) & 0xFFFFFFFF)
    ret(mu, S["p"]["answer"])


def wcstombs(m, mu):
    """The C locale's: each character below 0x80 one byte; the terminator written if it fits."""
    dest, src, count = arg(mu, 0), arg(mu, 1), arg(mu, 2)
    seen("wcstombs", dest, count)
    text = bytearray()
    i = 0
    while True:
        c = struct.unpack("<H", bytes(mu.mem_read(src + 2 * i, 2)))[0]
        if c == 0 or len(text) == count:
            break
        text.append(c & 0x7F)
        i += 1
    m.program_write(dest, bytes(text) + (b"\0" if len(text) < count else b""))
    ret(mu, len(text))


def exit_(m, mu):
    seen("exit", arg(mu, 0) & 0xFFFFFFFF)
    m.end_call()


def CreateDXGIFactory1(m, mu):
    p = S["p"]
    seen("CreateDXGIFactory1", bytes(mu.mem_read(arg(mu, 0), 16)))
    if p["factory_hr"] >= 0:
        va = S["model"].new("IDXGIFactory", mu)
        mu.mem_write(arg(mu, 1), struct.pack("<Q", va))
    ret(mu, p["factory_hr"] & 0xFFFFFFFF)


IMPORTS = {"kernel32.dll!GetModuleHandleA": (GetModuleHandleA, 1), "kernel32.dll!GetProcAddress": (GetProcAddress, 2),
           "kernel32.dll!GlobalMemoryStatus": (GlobalMemoryStatus, 1),
           "user32.dll!GetActiveWindow": (GetActiveWindow, 0), "user32.dll!MessageBoxA": (MessageBoxA, 4),
           "api-ms-win-crt-convert-l1-1-0.dll!wcstombs": (wcstombs, 0),
           "api-ms-win-crt-runtime-l1-1-0.dll!exit": (exit_, 0),
           "dxgi.dll!CreateDXGIFactory1": (CreateDXGIFactory1, 2)}


def localize(mu):
    ref = S["m"].read_cstr(arg(mu, 0))
    return TITLE if ref.endswith(b"TITLE") else BODY


def cpu_name(mu):
    vendor, name = arg(mu, 0), arg(mu, 1)
    S["m"].program_write(vendor, b"GenuineIntel\0")
    S["m"].program_write(name, b"Some CPU @ 3.60GHz\0")


def physical(mu):
    S["m"].program_write(arg(mu, 0) + 0x14, struct.pack("<i", S["p"]["physical"]))


FAKES = {"Win_LocalizeRef": localize, "Sys_DetectCpuVendorAndName": cpu_name, "Sys_GetPhysicalCpuCount": physical,
         "Sys_NormalExit": lambda mu: None}
OBSERVE = {"Win_LocalizeRef": "s", "Sys_DetectCpuVendorAndName": "qq", "Sys_GetPhysicalCpuCount": "q",
           "Sys_NormalExit": ""}


def setup(build, p):
    va = by_build[build]

    def run(w):
        S.clear()
        S.update(m=w.m, p=p)
        model = ComModel(DXGI)
        model.install(w.m)
        S["model"] = model
        model.results[("IDXGIFactory", 12 * 8)] = lambda call: (
            call.out_object(1, "IDXGIAdapter") if p["enum_hr"] >= 0 else None, p["enum_hr"])[1]
        desc = p["gpu"].encode("utf-16-le") + bytes(2)
        model.results[("IDXGIAdapter", 8 * 8)] = lambda call: (
            call.mu.mem_write(call.arg(0), desc[:256].ljust(256, b"\0") + struct.pack("<4I", 0x10DE, 0x2204, 1, 2)), 0)[1]
        w.write(STATUS_EX, b"\xc3")
        w.m.provide(STATUS_EX, status_ex)
        w.write(TITLE, b"Low memory\0")
        w.write(BODY, b"Go on?\0")
        w.write(va["sys_info"], bytes([0xCD]) * 0x260)
        w.write(va["cpu_count"], struct.pack("<i", p["logical"]))
        w.write(va["tick"], struct.pack("<d", p["tick"]))
    return run


TOTALS = [0, 1, 0x100000, 0x100001, 0x3FF00001, 8 << 30, (8 << 30) + 1, 4 << 30, (4 << 30) - 1, (4 << 30) + 1,
          (4 << 30) + (1 << 20), 0xFFFFF, 64 << 30, 0x7FFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF, 0x1234567, 3 << 29]
GPUS = ["", "NVIDIA GeForce RTX 3080", "AMD Radeon RX 6800 XT", "x" * 140, "Microsoft Basic Render Driver"]


def inputs(build, n=240, seed=0x49AF90):
    r = random.Random(seed)
    out = []
    for i in range(n):
        p = {"kernel32": r.random() < 0.85, "status_ex": r.random() < 0.8,
             "total": TOTALS[i % len(TOTALS)] if i < 2 * len(TOTALS) else r.randrange(1 << r.choice([20, 32, 36, 64])),
             "avail": r.choice([0x7FFFFFFFFFFF, 0x8000000, 0x7FFFFFF, 0, 0x7FFFFFFFFFFF]),
             "answer": r.choice([6, 6, 7, 1, 0]), "factory_hr": r.choice([0, 0, 0, 1, -0x7FFFBFFB]),
             "enum_hr": r.choice([0, 0, 0, -0x7785FFFE]), "gpu": r.choice(GPUS),
             "logical": r.choice([1, 4, 8, 16, 0, -1]), "tick": r.choice([1e-6 / 3.6, 1e-7, 0.0, 1.0, -2.5e-7]),
             "physical": r.choice([1, 2, 3, 4, 0, -1, 2, 1])}
        if i < 2 * len(TOTALS):  # every listed size through both memory calls, with room to go on
            p.update(kernel32=True, status_ex=i < len(TOTALS), avail=0x7FFFFFFFFFFF)
        out.append({"args": [], "setup": setup(build, p)})
    return out


CASES = [
    {"name": "Sys_FindInfo", "ret": "void", "builds": STORE, "imports": IMPORTS, "fakes": FAKES, "observe": OBSERVE,
     "by_build": {b: {"inputs": inputs(b)} for b in STORE}},
]
