"""The emblem editor's console commands (ui/ui_emblem.cpp) and the emblems by level (bgame/bg_emblems.cpp), Store build.

Each command reads its arguments from a made-up command line, and the editor's state is made up; all of it is compared
after the call. UI_EmblemClampLayer, UI_EmblemMoveLayer and UI_EmblemPool_Get run for real in the commands that call them.
One branch no input takes: UI_EmblemMoveLayer's for a bad layer, after it has limited it to 0 to 31.
"""
import random
import struct

from unicorn import x86_const as X

from harness import OBJECTS, TLS_BLOCK
from test_fx_load_obj_store import atof, string

BUILDS = ["t6mp_msstore"]
VALUES, CMDARGS, ARGV, ARGTEXT = (OBJECTS + 0x1000 * i for i in range(4))
ICONS, LAYERS = OBJECTS + 0x10000, OBJECTS + 0x8000
EMBLEM, SELECTED, SELECTED_LAYER, COPIED, RECENT = 0x1440A2730, 0x1440A25D8, 0x1440A25D4, 0x1440A25A8, 0x1440A25E0
RECENT_COUNT, SCALE_MODE, BACKGROUND, UPLOAD, TWEAKED = 0x1440A25A4, 0x144093E4C, 0x140A5DB5C, 0x14300CD00, 0x1440A3230
POOL_ENTRIES, DEFAULTS, SWATCHES, CLIENT_UI, EMBLEM_SET = 0x14409E870, 0x1443936C0, 0x1443B1D70, 0x140E61790, 0x144391668
REPEATS = (0x1440A2729, 0x144083A46, 0x144083A47, 0x1440A272A, 0x1440A25A3, 0x1440A25A0, 0x1440A25A1, 0x1440A25A2)
FILE_IDS = [100000000000 + i for i in range(11)]
state = {}


def atoi64(m, mu):
    text = string(mu, mu.reg_read(X.UC_X86_REG_RCX)).strip()
    digits = text[:1] + b"".join(bytes([c]) for c in text[1:] if 48 <= c < 58) if text[:1] in b"-0123456789" else b"0"
    mu.reg_write(X.UC_X86_REG_RAX, int(digits.strip(b"-") or b"0") * (-1 if text[:1] == b"-" else 1) & (1 << 64) - 1)


def memcmp(m, mu):
    a, b, n = (mu.reg_read(r) for r in (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8))
    a, b = bytes(mu.mem_read(a, n)), bytes(mu.mem_read(b, n))
    mu.reg_write(X.UC_X86_REG_RAX, ((a > b) - (a < b)) & 0xFFFFFFFF)


def clock(m, mu):
    state["time"] += 7
    mu.reg_write(X.UC_X86_REG_RAX, state["time"])


IMPORTS = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (atof, 0), "api-ms-win-crt-convert-l1-1-0.dll!_atoi64": (atoi64, 0),
           "vcruntime140.dll!memcmp": (memcmp, 0), "winmm.dll!timeGetTime": (clock, 0)}


def layer(rnd):
    f = lambda low, high: rnd.choice((0.0, low, high, rnd.uniform(low, high), rnd.uniform(1.2 * low, 1.2 * high)))
    return struct.pack("<hh4f2f2ff??H", rnd.choice((-1, -1, -2, 0, 3, 9, 10, 500)), 0x5555, *(f(0, 1) for _ in range(4)), f(-1, 1),
                       f(-1, 1), f(-6, 6), f(-6, 6), f(-30, 380), rnd.random() < 0.5, rnd.random() < 0.5, 0x6666)


def colors(rnd, n):
    return struct.pack(f"<{4 * n}f", *(rnd.choice((0.0, 1.0, 0.25, rnd.random())) for _ in range(4 * n)))


def setup(w, rnd, words):
    state.update(time=1000)
    argv = [b"command"] + [rnd.choice(options) for options in words]
    w.write(TLS_BLOCK + 0xB0, struct.pack("<Q", VALUES))
    w.write(VALUES, struct.pack("<QQQQQ", 0, 0, 0, 0, CMDARGS))
    nesting = rnd.randrange(3)
    w.u32(CMDARGS, nesting)
    w.u32(CMDARGS + 0xA8 + 4 * nesting, rnd.choice((len(argv),) * 8 + tuple(range(len(argv) + 2))))
    w.u64(CMDARGS + 0xC8 + 8 * nesting, ARGV)
    for i, word in enumerate(argv + [b"1"]):
        w.write(ARGTEXT + 0x40 * i, word + b"\0")
        w.u64(ARGV + 8 * i, ARGTEXT + 0x40 * i)
    layers = [layer(rnd) for _ in range(32)]
    if rnd.random() < 0.2:  # full, or empty
        layers = [struct.pack("<h", rnd.choice((-1, 4)) if i < 2 else state_icon) + x[2:] for state_icon in [rnd.choice((-1, 4))]
                  for i, x in enumerate(layers)]
    w.write(EMBLEM, b"".join(layers))
    n = rnd.randrange(32)
    w.u64(SELECTED, EMBLEM + 0x2C * n if rnd.random() < 0.9 else 0)
    w.u32(SELECTED_LAYER, n if rnd.random() < 0.93 else -1)
    w.write(COPIED, layer(rnd))
    w.write(RECENT, colors(rnd, 20))
    if rnd.random() < 0.3:  # what emblemSetRecentColorRGBA asks for
        w.write(RECENT, struct.pack("<4f", *(0.5, 0.25, 1, 1) if rnd.random() < 0.7 else (0.5, 0.25, 1, 0)))
    w.write(TWEAKED, colors(rnd, 1))
    w.u32(RECENT_COUNT, rnd.choice((0, 5, 19, 20, 21)))
    w.u32(SCALE_MODE, rnd.randrange(5))
    w.write(BACKGROUND, struct.pack("<h", rnd.randrange(50)))
    w.write(UPLOAD, rnd.randbytes(0x800))
    for i in range(11):
        w.write(POOL_ENTRIES + 0x590 * i, rnd.randbytes(0x40))
        w.write(POOL_ENTRIES + 0x590 * i + 0x540, rnd.randbytes(0x40) + struct.pack("<QII", FILE_IDS[i], 5, 0))
    for i in range(24):
        low = rnd.choice((-1, -1, 0, 1, 5, 10)) if rnd.random() < 0.9 else 3
        w.write(DEFAULTS + 0x58C * i, struct.pack("<ii", low, low + rnd.choice((0, 0, 1, 5))) + rnd.randbytes(0x580)
                + struct.pack("<i", rnd.choice((0, 1, 5, 31, 32, 33))))
    if rnd.random() < 0.15:
        for i in range(24):
            w.u32(DEFAULTS + 0x58C * i, 2)
    w.write(SWATCHES - 0x200, rnd.randbytes(0x800))
    w.write(CLIENT_UI, struct.pack("<II", rnd.getrandbits(32), rnd.getrandbits(32)))
    for address in REPEATS:
        w.u8(address, rnd.randrange(2))
    w.u64(EMBLEM_SET, ICONS)
    w.u32(ICONS + 0x4A0, rnd.choice((0, 3, 10, 10, 1000)))
    w.write(LAYERS, b"".join(layer(rnd) for _ in range(33)))


def case(function, words=(), seeds=60, ret="void", args=lambda rnd: [], fakes=None, observe=None):
    def make(seed):
        def run(w):
            rnd = random.Random(f"{function} {seed}")
            state["calls"] = random.Random(f"{function} {seed} calls")
            setup(w, rnd, words)
        return {"args": args(random.Random(f"{function} {seed} args")), "setup": run}
    return {"name": function, "ret": ret, "builds": BUILDS, "imports": IMPORTS, "fakes": fakes or {}, "observe": observe or {},
            "inputs": [make(s) for s in range(seeds)]}


INDEX = (b"0", b"1", b"3", b"12", b"30", b"31", b"32", b"-1", b"-5", b"400", b"abc", b"")
SMALL = (b"0", b"1", b"5", b"19", b"-1", b"7", b"x")
FLOAT = (b"0", b"0.5", b"-0.5", b"0.25", b"1", b"-1", b"2.5", b"-3", b"-7", b"8", b"400", b"-370", b"word", b"0.001")
CASES = [case("UI_Emblem" + n + "_f") for n in """Reset Clear ClearAll ClearClipboard SetEmptyBoxIconId ToggleOutline
    ToggleFlip LayerIncreaseOpacity LayerDecreaseOpacity SetRGBTweakedColor RevertColorChanges BeginEdit EndEdit ClearDefaults
    ClearUploadInfo RepeatBttnsLooseFocus MoveUpRepeatEnabled MoveDownRepeatEnabled MoveLeftRepeatEnabled
    MoveRightRepeatEnabled ScaleUpRepeatEnabled ScaleDownRepeatEnabled RotateLeftRepeatEnabled
    RotateRightRepeatEnabled""".split()]
CASES += [case("UI_Emblem" + n + "_f", (INDEX,), 200) for n in
          "Select Delete Icon SetSelectedLayerIconId Outline Flip SetScaleMode MoveLayer MoveLayerRelative Copy CopyLayer RevertLayerChanges SelectBackground".split()]
CASES += [case("UI_Emblem" + n + "_f", (FLOAT,) * k, 200) for n, k in
          (("Rotate", 1), ("Move", 2), ("Scale", 2), ("SetPosition", 2), ("Palette", 4), ("SetLayerColorRGB", 3), ("LayerSetOpacity", 1))]
CASES += [case("UI_EmblemSetSelectedRecentColor_f", (SMALL,), 100), case("UI_EmblemSetLayerColorFromSwatch_f", (SMALL,) * 4, 100),
          case("UI_EmblemSetRecentColorRGBA_f", ((b"0.5",), (b"0.25",), (b"1",), (b"1", b"1", b"0.75")), 150),
          case("UI_EmblemSetAsDefault_f", (SMALL, SMALL), 100),
          case("UI_EmblemLoadFromFile_f", ([str(i).encode() for i in FILE_IDS] + [b"5", b"-100000000003"],), 100),
          case("UI_EmblemDuplicate_f", (), 600, fakes={"BG_EmblemsGetPurchasedLayerCount": lambda mu: state["calls"].choice((0, 1, 12, 32, 32, 32))},
               observe={"BG_EmblemsGetPurchasedLayerCount": "i"}),
          # its controller isn't read, and the call's is what the register held; the layer count is compiled in
          case("UI_EmblemSetFromDefault_f", (SMALL,), 100, fakes={"BG_EmblemsGenerateDefault": lambda mu: None},
               observe={"BG_EmblemsGenerateDefault": "xiq"}),
          case("UI_EmblemClampLayer", (), 200),
          case("UI_EmblemMoveLayer", (), 300, args=lambda rnd: [0, rnd.randrange(-3, 36)]),
          case("UI_EmblemPool_Get", (), 60, "uint64", lambda rnd: [("q", rnd.choice(FILE_IDS + [0, 77]))]),
          case("BG_EmblemsClearDefaults"),
          case("BG_EmblemsGenerateDefault", (), 200, args=lambda rnd: [0, rnd.randrange(-1, 14), ("q", LAYERS), 32])]
