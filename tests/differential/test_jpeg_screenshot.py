"""The Store's high-resolution JPEG screenshot: HiResScreenshot_draw (gfx_d3d/jpeg_screenshot.cpp) and
Demo_HiResScreenshotInternal (demo/demo_playback.cpp).

HiResScreenshot_draw converts a mapped tile (com.py's context, Map handing back a pixel buffer in the harness's
OBJECTS region) into the YUV frame there; every byte it writes is compared. Demo_HiResScreenshotInternal runs with
the encoder, the renderer and the dvar setters faked and observed, the device's texture creation from com.py (the
descriptions compared by content), and the Win32 calls logged; the encoder fakes report the lengths each input
chooses, so the retries, overflows and the final bit flush are all reached.
"""
import random
import struct

from unicorn import x86_const as x86

from com import ComModel
from harness import OBJECTS

STORE = "t6mp_msstore"
STATE = {}
rng = random.Random(2012)

DX = 0x1427F1D80
DEVICE, CONTEXT = DX + 0x8, DX + 0x10
TILE, TILE_COPY, TILE_EVENT = 0x143063C70, 0x143063C78, 0x143063C80
FRAME_W, FRAME_H, TILE_W, TILE_H = 0x143063C60, 0x143063C64, 0x143063C68, 0x143063C6C
YUV, SINGLE, TILE_X, TILE_Y, PROGRESS = 0x143063C88, 0x143063C90, 0x143063C94, 0x143063C98, 0x143063CA8
CG_ARRAY, PLAYBACK = 0x140E53A20, 0x142653900   # cgArray, demo.playback
DISPLAY_W, DISPLAY_H, ASPECT = 0x142CC0658, 0x142CC065C, 0x142CC0680   # cls.vidConfig
RT2_SIZE = 0x142C3F7E8                           # store_renderTargets[2].width, height
HIRES = 0x1427F1B60                              # s_hiResShot (0x30 bytes)
DVARS = {"r_bloomTweaks": 0x1427E7238, "vc_RGBH": 0x1427E6B38, "vc_RGBL": 0x1427E6B50, "vc_YH": 0x14266D4E8,
         "vc_YL": 0x1427E6BA0, "r_poisonFX_debug_enable": 0x1427E7240, "r_superFlareDraw": 0x1427E7248,
         "r_forceLod": 0x1427E7250}

PIXELS = OBJECTS + 0x100000     # the mapped tile
FRAME = OBJECTS + 0x140000      # the YUV frame
LOG = OBJECTS + 0x1F0000        # count, then 0x20-byte entries
DVAR_MEM = OBJECTS + 0x1E0000   # 0x80 per dvar, strings at +0x60
CG = OBJECTS + 0x1E8000
OUT = OBJECTS + 0x40000         # the JPEG buffer (0x80000 bytes)
DEMO = OBJECTS + 0x0            # demoPlayback (only up to 0x63580 is touched)

DRAW_SIGS = {("ID3D11DeviceContext", 14 * 8): "piiip", ("ID3D11DeviceContext", 15 * 8): "pi"}
DEMO_SIGS = {("ID3D11Device", 5 * 8): "ppp", ("ID3D11Resource", 2 * 8): ""}


def arg(mu, i):
    if i < 4:
        return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])
    return struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 8 + 8 * i, 8)))[0]


def result(mu, value):
    mu.reg_write(x86.UC_X86_REG_RAX, value & 0xFFFFFFFFFFFFFFFF)


def log(*values):
    m = STATE["m"]
    n = struct.unpack("<I", bytes(m.mu.mem_read(LOG, 4)))[0]
    vals = [v & 0xFFFFFFFFFFFFFFFF for v in values] + [0, 0, 0, 0]
    m.program_write(LOG + 0x10 + n * 0x20, struct.pack("<QQQQ", *vals[:4]))
    m.program_write(LOG, struct.pack("<I", n + 1))


# -- Win32, modelled
def WaitForSingleObject(m, mu):
    log(0x3A17, arg(mu, 0), arg(mu, 1) & 0xFFFFFFFF)
    result(mu, 0)


def EnterCriticalSection(m, mu):
    log(0xCE, arg(mu, 0))


def LeaveCriticalSection(m, mu):
    log(0xCF, arg(mu, 0))


def CreateEventA(m, mu):
    log(0xE4, arg(mu, 0), arg(mu, 1) & 0xFFFFFFFF, arg(mu, 2) & 0xFFFFFFFF)
    result(mu, 0xE7E7)


def CloseHandle(m, mu):
    log(0xC105, arg(mu, 0))
    result(mu, 1)


def VirtualFree(m, mu):
    log(0xF4EE, arg(mu, 0), arg(mu, 1), arg(mu, 2) & 0xFFFFFFFF)
    result(mu, 1)


def atoi(m, mu):
    text = bytes(mu.mem_read(arg(mu, 0), 16)).split(b"\0")[0]
    result(mu, int(text) if text.lstrip(b"-").isdigit() else 0)


IMPORTS = {f"kernel32.dll!{f.__name__}": (f, n) for f, n in [
    (WaitForSingleObject, 2), (EnterCriticalSection, 1), (LeaveCriticalSection, 1), (CreateEventA, 4),
    (CloseHandle, 1), (VirtualFree, 3)]}
IMPORTS["api-ms-win-crt-convert-l1-1-0.dll!atoi"] = (atoi, 1)


# -- HiResScreenshot_draw
def draw_setup(p):
    def run(w):
        STATE.clear()
        STATE["m"] = w.m
        model = ComModel(DRAW_SIGS)
        model.install(w.m)
        context = model.new("ID3D11DeviceContext")
        copy = model.new("ID3D11Resource")

        def map_(call):
            call.write(call.arg(4), struct.pack("<QII", PIXELS, p["pitch"], 0))
            return 0
        model.results[("ID3D11DeviceContext", 14 * 8)] = map_
        w.write(CONTEXT, struct.pack("<Q", context))
        w.write(TILE_COPY, struct.pack("<Q", copy))
        w.write(TILE_EVENT, struct.pack("<Q", 0xE7E7))
        w.write(LOG, bytes(0x10))
        w.write(PIXELS, p["pixels"])
        frame_bytes = (p["fw"] + 16) * (p["fh"] + 16) * 2
        w.write(FRAME, bytes([0xCC]) * frame_bytes)
        w.write(FRAME_W, struct.pack("<iiii", p["fw"], p["fh"], p["tw"], p["th"]))
        w.write(YUV, struct.pack("<Q", FRAME))
    return run


def draw_inputs(n=160):
    out = []
    for k in range(n):
        fw, fh = rng.randrange(2, 48), rng.randrange(2, 40)
        tw, th = rng.randrange(1, 30), rng.randrange(1, 24)
        x, y = rng.randrange(0, fw), rng.randrange(0, fh)
        pitch = (tw + 2) * 4 + rng.choice([0, 4, 60])
        rows = th + 2
        style = k % 4
        if style == 0:
            pixels = bytes(rng.randrange(256) for _ in range(pitch * rows))
        elif style == 1:
            pixels = bytes(rng.choice([0, 255]) for _ in range(pitch * rows))
        elif style == 2:
            pixels = bytes(rng.choice([0, 1, 254, 255, 128]) for _ in range(pitch * rows))
        else:
            pixels = bytes((i * 37 + k) & 0xFF for i in range(pitch * rows))
        out.append({"args": [x, y], "setup": draw_setup({"fw": fw, "fh": fh, "tw": tw, "th": th, "pitch": pitch,
                                                          "pixels": pixels})})
    return out


# -- Demo_HiResScreenshotInternal
def set_variant(mu):
    dvar, value = arg(mu, 0), arg(mu, 1)
    dtype = struct.unpack("<i", bytes(mu.mem_read(dvar + 0x18, 4)))[0]
    if dtype == 1:
        log(0x5E7B, dvar, bytes(mu.mem_read(value, 1))[0])
    else:
        text = bytes(mu.mem_read(struct.unpack("<Q", bytes(mu.mem_read(value, 8)))[0], 4)).split(b"\0")[0]
        log(0x5E75, dvar, int.from_bytes(text, "little"))


def begin(mu):
    attempt = STATE["attempt"]
    STATE["attempt"] += 1
    STATE["chunk"] = 0
    header, bits, count = STATE["begins"][min(attempt, len(STATE["begins"]) - 1)]
    STATE["m"].program_write(arg(mu, 0) + 0x180, struct.pack("<IH", bits, count))
    return arg(mu, 1) + header


def chunk(mu):
    lengths = STATE["chunks"]
    n = lengths[(STATE["attempt"] - 1 + STATE["chunk"]) % len(lengths)]
    STATE["chunk"] += 1
    return arg(mu, 0) + n


def virtual_alloc(mu):
    return STATE["alloc"]


FAKES = {"Dvar_SetVariant": set_variant, "Dvar_SetVec4": lambda mu: None, "Dvar_SetIntFromSource": lambda mu: None,
         "CL_UpdateUIVisibilityBits": lambda mu: None, "SCR_UpdateScreen": lambda mu: None,
         "R_SyncRenderThread": lambda mu: None, "?begin@jpeg_encode@@QEAAPEAEPEAEHHH@Z": begin,
         "jpeg_screenshot_chunk": chunk, "HiResScreenshot_draw": lambda mu: None,
         "Store_SkinVirtualAlloc": virtual_alloc, "Com_Error": lambda mu: None}
SEEN = {"Dvar_SetVariant": "qx", "Dvar_SetVec4": "qffff", "Dvar_SetIntFromSource": "qii",
        "CL_UpdateUIVisibilityBits": "i", "SCR_UpdateScreen": "", "R_SyncRenderThread": "",
        "?begin@jpeg_encode@@QEAAPEAEPEAEHHH@Z": "xqiii", "jpeg_screenshot_chunk": "qix",
        "HiResScreenshot_draw": "ii", "Store_SkinVirtualAlloc": "i", "Com_Error": "isi"}


def dvar(w, index, slot, dtype, value):
    if dtype is None:
        w.write(slot, struct.pack("<Q", 0))
        return
    va = DVAR_MEM + index * 0x80
    w.write(va, struct.pack("<Q", va + 0x70))    # name
    w.write(va + 0x70, b"dvar\0")
    if dtype == 1:
        current = struct.pack("<B", value) + bytes(15)
    elif dtype == 0:
        w.write(va + 0x60, str(value).encode() + b"\0")
        current = struct.pack("<Q", va + 0x60) + bytes(8)
    elif dtype == 4:
        current = struct.pack("<4f", *value)
    else:
        current = struct.pack("<i", value) + bytes(12)
    w.write(va + 0x18, struct.pack("<iB", dtype, 0))
    w.write(va + 0x20, current)
    w.write(slot, struct.pack("<Q", va))


def demo_setup(p):
    def run(w):
        STATE.clear()
        STATE.update(m=w.m, attempt=0, chunk=0, begins=p["begins"], chunks=p["chunks"], alloc=p["alloc"])
        model = ComModel(DEMO_SIGS, dumps={("ID3D11Device", 5 * 8): {0: 0x2C}})
        model.install(w.m)
        device = model.new("ID3D11Device")
        model.results[("ID3D11Device", 5 * 8)] = lambda call: call.out_object(2, "ID3D11Resource") and 0
        w.write(DEVICE, struct.pack("<Q", device))
        existing = model.new("ID3D11Resource") if p["have_textures"] else 0
        w.write(TILE, struct.pack("<QQQ", existing, existing, 0xE0E0 if p["have_event"] else 0))
        w.write(YUV, struct.pack("<Q", FRAME if p["have_yuv"] else 0))
        w.write(FRAME_W, bytes(0x20))
        w.write(PROGRESS, bytes(4))
        w.write(LOG, bytes(0x10))
        w.write(CG_ARRAY, struct.pack("<Q", CG))
        w.write(CG + 0x14, struct.pack("<i", 0))
        w.write(PLAYBACK, struct.pack("<Q", DEMO))
        w.write(DEMO + 0x14, bytes([1]))
        w.write(DEMO + 0x63579, bytes([p["hide_game"], p["hide_demo"]]))
        w.write(DISPLAY_W, struct.pack("<ii", p["tile_w"], p["tile_h"]))
        w.write(ASPECT, struct.pack("<f", p["aspect"]))
        w.write(RT2_SIZE, struct.pack("<HH", 1280, 720))
        w.write(HIRES, bytes([0x55]) * 0x30)
        for i, (name, slot) in enumerate(DVARS.items()):
            dvar(w, i, slot, *p["dvars"][name])
        w.write(OUT, bytes(0x400))
    return run


def demo_inputs(n=160):
    out = []
    for k in range(n):
        tile_w, tile_h = rng.choice([(16, 8), (12, 10), (20, 16), (64, 48), (7, 5)])
        height = rng.choice([tile_h, tile_h * 2, tile_h * 3 + 4, 16, 33, 48])
        size = rng.choice([0x400, 0x2000, 0x100, 0x40])
        header = rng.choice([0x20, 0x20, size + 4, size + 0x9000, 0x10])
        begins = [(header, rng.choice([0, 0xFFAB0000, 0x12345678, 0xFFFFFFFF, 0xFF00FF00]), rng.choice([0, 3, 8, 13, 31, 32]))]
        begins += [(rng.choice([0x20, 0x20, size + 4]), begins[0][1], rng.choice([0, 9, 16])) for _ in range(2)]
        chunks = [rng.choice([0x10, 0x20, 0x40, size, size + 0x9000, 0]) for _ in range(rng.randrange(1, 5))]
        bool_types = lambda: rng.choice([(1, 0), (1, 1), (0, 1), (0, 0), (None, 0)])
        vec = lambda: rng.choice([(4, (0.25, -1.5, 3.0, 0.5)), (4, (1.0, 2.0, 3.0, 4.0)), (None, 0)])
        out.append({"args": [rng.choice([0, 1]), height, bytes(4), OUT if k % 23 else 0, size,
                             rng.choice([0, 1])],
                    "setup": demo_setup({
                        "begins": begins, "chunks": chunks, "alloc": FRAME, "have_textures": rng.choice([0, 0, 1]),
                        "have_event": rng.choice([0, 1]), "have_yuv": rng.choice([0, 0, 1]),
                        "hide_game": rng.choice([0, 1]), "hide_demo": rng.choice([0, 1]),
                        "tile_w": tile_w, "tile_h": tile_h, "aspect": rng.choice([1.0, 1.25, 0.75, 1.7777778]),
                        "dvars": {"r_bloomTweaks": bool_types(), "vc_RGBH": vec(), "vc_RGBL": vec(), "vc_YH": vec(),
                                  "vc_YL": vec(), "r_poisonFX_debug_enable": bool_types(),
                                  "r_superFlareDraw": bool_types(),
                                  "r_forceLod": rng.choice([(6, 2), (7, -1), (1, 1), (2, 3), (0, 5), (None, 0)])}})})
    return out


CASES = [
    {"name": "HiResScreenshot_draw", "ret": "void", "builds": [STORE], "imports": IMPORTS, "inputs": draw_inputs()},
    {"name": "Demo_HiResScreenshotInternal", "ret": "bool", "builds": [STORE], "fakes": FAKES, "observe": SEEN,
     "imports": IMPORTS, "inputs": demo_inputs()},
]
