"""P0023 (B0051): archived settings kept in t6_enhanced.cfg next to t6_enhanced.dll (Zombies: t6_enhanced_zm.cfg next to
t6_enhanced_zm.dll).

Com_ExecStartupConfigs in the enhanced build against the original, with test_com_startup.py's fakes and inputs:
- without the file, the same calls as the original;
- with it, the same calls, plus one Cbuf_AddText of the file's text (with a newline after it) just before the buffer
  runs.
EnhancedConfig_WriteIfChanged, the frame's save:
- with no archived dvar changed (g_dvar_modifiedFlags & 1 clear) it touches nothing;
- with one changed, it clears the flag and writes the file whole through t6_enhanced.cfg.tmp: a header, then
  `seta name "value"` for each archived dvar whose latched value isn't its reset value, sorted by name without case,
  leaving out cl_cdkey, the hardware profile's members and dvars without DVAR_ARCHIVE;
- when that text is what the file already holds, it writes nothing.
"""
from store_globals import at, store_file  # Store MP globals at the build under test
import struct

from unicorn import x86_const as x86

import test_com_startup as cs
from test_mouse import _map, read

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0023"
OBJ = 0x31000000 + 0x1E0000  # in the harness's OBJECTS region
DVARS, NAMES, VALUES = OBJ, OBJ + 0x4000, OBJ + 0x8000
HANDLE = 0x5150
DLL_DIR = "C:\\Games\\BO2\\"
S = {}
MODIFIED_FLAGS, SORTED_DVARS, DVAR_COUNT = at(0x142161684), at(0x14413FEF0), at(0x142161680)


def arg(mu, i):
    return cs.arg(mu, i)


def wstr(mu, va):
    out = bytearray()
    while len(out) < 1200:
        c = bytes(mu.mem_read(va + len(out), 2))
        if c == b"\0\0":
            break
        out += c
    return out.decode("utf-16-le")


def ret(mu, v):
    mu.reg_write(x86.UC_X86_REG_RAX, v & 0xFFFFFFFFFFFFFFFF)


def get_module_handle(m, mu):
    S["calls"].append(("GetModuleHandleW", wstr(mu, arg(mu, 0))))
    ret(mu, 0x180000000)


def get_module_file_name(m, mu):
    path = (DLL_DIR + store_file("dll")).encode("utf-16-le") + b"\0\0"
    m.program_write(arg(mu, 1), path)
    ret(mu, len(path) // 2 - 1)


def create_file(m, mu):
    name, access = wstr(mu, arg(mu, 0)), arg(mu, 1) & 0xFFFFFFFF
    S["calls"].append(("CreateFileW", name, access))
    if access == 0x80000000:  # read
        ret(mu, HANDLE if S["file"] is not None else -1)
    else:
        S["writing"] = bytearray()
        ret(mu, HANDLE + 1)


def read_file(m, mu):
    data = S["file"].encode("latin-1")[:arg(mu, 2) & 0xFFFFFFFF]
    m.program_write(arg(mu, 1), data)
    m.program_write(arg(mu, 3), struct.pack("<I", len(data)))
    ret(mu, 1)


def write_file(m, mu):
    n = arg(mu, 2) & 0xFFFFFFFF
    S["writing"] += bytes(mu.mem_read(arg(mu, 1), n))
    m.program_write(arg(mu, 3), struct.pack("<I", n))
    ret(mu, 1)


def close_handle(m, mu):
    ret(mu, 1)


def memcmp(m, mu):
    a, b, n = bytes(mu.mem_read(arg(mu, 0), arg(mu, 2))), bytes(mu.mem_read(arg(mu, 1), arg(mu, 2))), arg(mu, 2)
    ret(mu, 0 if a == b else (-1 if a < b else 1))


def move_file(m, mu):
    S["calls"].append(("MoveFileExW", wstr(mu, arg(mu, 0)), wstr(mu, arg(mu, 1)), arg(mu, 2) & 0xFFFFFFFF))
    ret(mu, 1)


def delete_file(m, mu):
    S["calls"].append(("DeleteFileW", wstr(mu, arg(mu, 0))))
    ret(mu, 1)


IMPORTS = {"kernel32.dll!GetModuleHandleW": (get_module_handle, 1),
           "kernel32.dll!GetModuleFileNameW": (get_module_file_name, 3),
           "kernel32.dll!CreateFileW": (create_file, 7), "kernel32.dll!ReadFile": (read_file, 5),
           "kernel32.dll!WriteFile": (write_file, 5), "kernel32.dll!CloseHandle": (close_handle, 1),
           "kernel32.dll!MoveFileExW": (move_file, 3), "kernel32.dll!DeleteFileW": (delete_file, 1),
           "vcruntime140.dll!memcmp": (memcmp, 3)}


def named(ctx, calls):
    """The calls with each callee's address replaced by its name (both copies of a function hook alike)."""
    names = {}
    for name in cs.SEEN:
        for va in ctx.hooks({name: None}):
            names[va] = name
    return [(names.get(c[0], c[0]), *c[1:]) for c in calls]


# the enhanced startup also registers `name` (P0025, tests/enhanced/test_offline_name.py) and, in MP, sv_snapshotRate
# (P0060): a dvar of their own here
NAME_DVAR = OBJ + 0xC000
RATE_DVAR = OBJ + 0xC100


def startup(ctx, fn, inp, file):
    def setup(w):
        inp["setup"](w)
        S.update(calls=[], file=file)
        w.write(NAME_DVAR, bytes(0x68))
        w.write(RATE_DVAR, bytes(0x68))
    fakes = dict(cs.FAKES, _Dvar_RegisterBool=lambda mu: RATE_DVAR,
                 _Dvar_RegisterString=lambda mu: NAME_DVAR, _Dvar_RegisterInt=lambda mu: RATE_DVAR,
                 SV_GameTick_Install=lambda mu: 0, CL_KeepMoreSnapshots=lambda mu: 0, Renderer_RegisterChoice=lambda mu: 0)  # P0163 has its own tests (test_game_tick.py)
    got = ctx.m.call(fn, inp["args"], "void", setup, ctx.hooks(fakes), ctx.hooks(cs.SEEN))
    assert not isinstance(got[0], str), got[0]
    return got


def check_startup_without_the_file(ctx):
    ctx.imports(IMPORTS)
    for inp in cs.inputs(60):
        want = startup(ctx, ctx.original("Com_ExecStartupConfigs"), inp, None)
        got = startup(ctx, ctx.enhanced("Com_ExecStartupConfigs"), inp, None)
        assert named(ctx, got[3]) == named(ctx, want[3]), f"{got[3]} != {want[3]}"


def check_startup_adds_the_file(ctx):
    ctx.imports(IMPORTS)
    text = '// mine\r\nseta m_sens "2.5"\r\nseta com_menuMaxFps "144"'
    for inp in cs.inputs(60):
        want = startup(ctx, ctx.original("Com_ExecStartupConfigs"), inp, None)
        got = startup(ctx, ctx.enhanced("Com_ExecStartupConfigs"), inp, text)
        want = named(ctx, want[3])
        first = next(i for i, c in enumerate(want) if c[0] == "Cbuf_Execute")
        expect = want[:first] + [("Cbuf_AddText", 0, (text + "\n").encode())] + want[first:]
        assert named(ctx, got[3]) == expect, f"{named(ctx, got[3])} != {expect}"
        assert ("CreateFileW", DLL_DIR + store_file("cfg"), 0x80000000) in S["calls"], S["calls"]


# dvars: (name, flags, latched, reset); values are ints, shown by the Dvar_ValueToString fake as their decimal text
TABLE = [("m_sens", 1, 25, 15), ("cg_fovScale", 1 | 0x80, 16, 10), ("com_menuMaxFps", 1, 240, 240),
         ("Name", 1, 7, 0), ("cl_cdkey", 1, 3, 0), ("r_vsync", 1, 1, 0), ("sv_hostname", 0, 9, 0),
         ("aim_x", 1, -3, 0)]


def value_to_string(mu):
    va = VALUES + 0x20 * S["strings"]
    S["strings"] += 1
    value = struct.unpack("<i", bytes(mu.mem_read(arg(mu, 1), 4)))[0]
    mu.mem_write(va, str(value).encode() + b"\0")
    return va


def values_equal(mu):
    a = struct.unpack("<i", bytes(mu.mem_read(arg(mu, 1), 4)))[0]
    b = struct.unpack("<i", bytes(mu.mem_read(arg(mu, 2), 4)))[0]
    return int(a == b)


def hardware_member(mu):
    name = cs.cstr(mu, arg(mu, 0))
    return VALUES + 0x1000 if name.lower() in ("r_vsync", "com_maxfps") else 0


WRITE_FAKES = {"Dvar_ValueToString": value_to_string, "Dvar_ValuesEqual": values_equal,
               "HardwareProfile_GetValueAsString": hardware_member}


def expected_text():
    lines = sorted(((n, latched) for n, flags, latched, reset in TABLE
                    if flags & 1 and latched != reset and n.lower() not in ("cl_cdkey", "r_vsync", "com_maxfps")),
                   key=lambda x: x[0].lower())
    return ("// t6_enhanced: settings the game doesn't save itself, written when one changes. The graphics options are "
            "kept in hardwareprofiles\\" + store_file("hardware_profile") + ".chp.\r\n" +
            "".join(f'seta {n} "{v}"\r\n' for n, v in lines)).encode()


def write(ctx, flags, written=b""):
    dll = _map(ctx)
    text_name = next(k for k in dll if "s_written@" in k and "Length" not in k)
    length_name = next(k for k in dll if "s_writtenLength@" in k)

    def setup(w):
        S.update(calls=[], file=None, strings=0, writing=None)
        w.write(MODIFIED_FLAGS, struct.pack("<I", flags))
        w.write(SORTED_DVARS, b"".join(struct.pack("<Q", DVARS + 0x80 * i) for i in range(len(TABLE))))
        w.write(DVAR_COUNT, struct.pack("<i", len(TABLE)))
        for i, (name, dflags, latched, reset) in enumerate(TABLE):
            w.write(NAMES + 0x40 * i, name.encode() + b"\0")
            d = struct.pack("<QQiIi4x", NAMES + 0x40 * i, 0, 0, dflags, 6) + bytes(16)
            d += struct.pack("<i12x", latched) + struct.pack("<i12x", reset) + bytes(0x18)
            w.write(DVARS + 0x80 * i, d)
        w.write(at(0x14413FEE0), bytes(8))  # g_dvarCritSect: no readers, no writer
        w.write(dll[text_name], written)
        w.write(dll[length_name], struct.pack("<I", len(written)))
    got = ctx.m.call(ctx.enhanced("EnhancedConfig_WriteIfChanged"), [], "void", setup, ctx.hooks(WRITE_FAKES))
    assert not isinstance(got[0], str), got[0]
    return got, struct.unpack("<I", read(got[2], MODIFIED_FLAGS, 4, struct.pack("<I", flags)))[0]


def check_nothing_written_without_a_change(ctx):
    ctx.imports(IMPORTS)
    got, flags = write(ctx, 0x2 | 0x80)
    assert not S["calls"] and S["writing"] is None and flags == 0x82, (S["calls"], flags)


def check_written_on_a_change(ctx):
    ctx.imports(IMPORTS)
    got, flags = write(ctx, 0x3)
    assert flags == 0x2, f"flags after: {flags:#x}"
    path = DLL_DIR + store_file("cfg")
    assert ("CreateFileW", path + ".tmp", 0x40000000) in S["calls"], S["calls"]
    assert ("MoveFileExW", path + ".tmp", path, 1 | 8) in S["calls"], S["calls"]
    assert bytes(S["writing"]) == expected_text(), bytes(S["writing"])
def check_same_text_not_written_again(ctx):
    ctx.imports(IMPORTS)
    write(ctx, 0x1, expected_text())
    assert not any(c[0] in ("CreateFileW", "MoveFileExW") for c in S["calls"]), S["calls"]


CHECKS = [check_startup_without_the_file, check_startup_adds_the_file, check_nothing_written_without_a_change,
          check_written_on_a_change, check_same_text_not_written_again]
