"""P0120, P0121 (B0206): text as sharp as the screen (Store MP and ZM).

The outlines, built for the host (font_outlines_probe.cpp), on fonts made here from shapes whose true picture is known:
- drawn at four times the size from the texels alone, the glyphs are close to the shapes themselves, several times
  closer than the texels stretched (what the screen showed), in the largest font, a smaller one and a slanted one;
- the same texture coordinates: averaged down, the new texture is the old one's glyphs;
- a font of another typeface is only enlarged, and texels outside the glyphs stay;
- with the typeface's font file, made here too, they are closer still; a file whose letters are others', or one cut off
  or damaged anywhere, is left alone, without a read outside it.

The game's functions, emulated:
- Store_ImageSetup makes every image as the original does, and only the font texture's pixels are kept;
- R_RegisterFont finds the original's font;
- R_UpdateFontAtlas makes the texture once for the fonts in use and the screen's height, again when either changes,
  with the render thread idle, at twice the screen's size with every mip, and leaves the image's own size.
"""
import ctypes as C
import math
import random
import struct
import subprocess
import tempfile
from pathlib import Path

from unicorn import x86_const as x86

import faithful_cases as F
import symbols
import test_r_state as rs
from harness import OBJECTS
from store_globals import at
from test_mouse import _map

ROOT = Path(__file__).resolve().parents[2]
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0120"
WIDTH, HEIGHT, SCALE, SLANT = 128, 128, 4, 0.364


class Glyph(C.Structure):
    _fields_ = [("letter", C.c_uint16), ("x0", C.c_int8), ("y0", C.c_int8), ("dx", C.c_uint8), ("w", C.c_uint8),
                ("h", C.c_uint8), ("s0", C.c_float), ("t0", C.c_float), ("s1", C.c_float), ("t1", C.c_float)]


class Font(C.Structure):
    _fields_ = [("name", C.c_char_p), ("pixelHeight", C.c_int), ("scaling", C.c_int), ("glyphCount", C.c_int),
                ("kerning", C.c_int), ("material", C.c_void_p), ("glow", C.c_void_p), ("glyphs", C.POINTER(Glyph)),
                ("pairs", C.c_void_p)]


def inside(letter, x, y):
    """The letters' shapes in a unit box, y down."""
    if not (0 <= x < 1 and 0 <= y < 1):
        return False
    if letter == "H":
        return x < .3 or x >= .7 or .42 <= y < .58
    if letter == "O":
        return math.hypot(x - .5, y - .5) < .5 and math.hypot(x - .5, y - .5) >= .24
    if letter == "Z":
        return y < .18 or y >= .82 or abs(x - (1 - y)) < .2
    if letter == "L":
        return x < .3 or y >= .8
    raise ValueError(letter)


def picture(letter, w, h, size, slant=0.0, thin=False):
    """The shape's coverage of each of size*w x size*h squares, by 8 x 8 points in each."""
    lean = slant * h / w
    out = bytearray()
    for y in range(h * size):
        for x in range(w * size):
            n = 0
            for j in range(8):
                v = (y + (j + .5) / 8) / (h * size)
                for i in range(8):
                    u = (x + (i + .5) / 8) / (w * size)
                    if thin:
                        n += abs(u - .5) * w < .3 and 0 <= v < 1
                    else:
                        n += inside(letter, (u - lean * (1 - v)) / (1 - lean), v)
            out.append(round(n * 255 / 64))
    return bytes(out)


def rms(a, b):
    return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)) / len(a)) / 255


SHAPES = {  # the letters' shapes as contours, clockwise with y up; a point off the curve has a third value
    "H": [[(0, 0), (0, 1), (.3, 1), (.3, .58), (.7, .58), (.7, 1), (1, 1), (1, 0), (.7, 0), (.7, .42), (.3, .42), (.3, 0)]],
    "L": [[(0, 0), (0, 1), (.3, 1), (.3, .2), (1, .2), (1, 0)]],
    "Z": [[(0, 0), (0, .2), (.62, .82), (0, .82), (0, 1), (1, 1), (1, .8), (.38, .18), (1, .18), (1, 0)]],
}


def circle(radius, reverse):
    """Eight quadratic curves with only their control points given: the points on them are halfway."""
    r = radius / math.cos(math.pi / 8)
    points = [(.5 + r * math.sin(math.pi * (2 * i + 1) / 8), .5 + r * math.cos(math.pi * (2 * i + 1) / 8), 1) for i in range(8)]
    return points[::-1] if reverse else points


SHAPES["O"] = [circle(.5, False), circle(.24, True)]


def font_file(shapes):
    """A TrueType file with these letters, 1000 units wide and 1600 high; "O" is placed by a glyph made of parts."""
    glyphs, letters = [b""], {}
    for letter, contours in sorted(shapes.items()):
        points = [(round(p[0] * 1000), round(p[1] * 1600), len(p) == 2) for c in contours for p in c]
        ends, n = [], -1
        for c in contours:
            n += len(c)
            ends.append(n)
        xs, ys = [p[0] for p in points], [p[1] for p in points]
        data = struct.pack(">hhhhh", len(contours), min(xs), min(ys), max(xs), max(ys))
        data += struct.pack(f">{len(ends)}HH", *ends, 0) + bytes(int(p[2]) for p in points)
        for axis in (xs, ys):
            data += struct.pack(f">{len(axis)}h", *[b - a for a, b in zip([0] + axis, axis)])
        glyphs.append(data + bytes(-len(data) % 4))
        letters[ord(letter)] = len(glyphs) - 1
    if ord("O") in letters:
        glyphs.append(struct.pack(">hhhhhHHbbxx", -1, 0, 0, 0, 0, 2, letters[ord("O")], 0, 0))
        letters[ord("O")] = len(glyphs) - 1
    offsets = [0]
    for g in glyphs:
        offsets.append(offsets[-1] + len(g))
    codes = sorted(letters) + [0xFFFF]
    n = len(codes)
    deltas = [(letters[c] - c) & 0xFFFF for c in codes[:-1]] + [1]
    table = struct.pack(f">HHHHHHH{n}HH{n}H{n}H{n}H", 4, 16 + 8 * n, 0, 2 * n, 0, 0, 0, *codes, 0, *codes, *deltas, *[0] * n)
    head = bytearray(54)
    head[50:52] = b"\0\1"  # 32-bit places
    tables = {b"cmap": struct.pack(">HHHHI", 0, 1, 3, 1, 12) + table, b"glyf": b"".join(glyphs), b"head": bytes(head),
              b"loca": struct.pack(f">{len(offsets)}I", *offsets)}
    out, at_file, body = struct.pack(">IHHHH", 0x10000, len(tables), 0, 0, 0), 12 + 16 * len(tables), b""
    for tag, data in tables.items():
        out += struct.pack(">4sIII", tag, 0, at_file + len(body), len(data))
        body += data + bytes(-len(data) % 4)
    return out + body


def check_outlines(ctx):
    letters = "HOZL"
    fonts_spec = [(48, 20, 32, 0.0, False), (24, 10, 16, 0.0, False), (25, 16, 16, SLANT, False), (12, 5, 9, 0.0, True)]
    texture = bytearray(WIDTH * HEIGHT)
    fonts, places, keep = [], [], []
    y = 1
    for height, w, h, slant, thin in fonts_spec:
        glyphs = (Glyph * len(letters))()
        for i, letter in enumerate(letters):
            x = 1 + i * (w + 2)
            pixels = picture(letter, w, h, 1, slant, thin)
            for row in range(h):
                texture[(y + row) * WIDTH + x:(y + row) * WIDTH + x + w] = pixels[row * w:(row + 1) * w]
            glyphs[i] = Glyph(ord(letter), 0, 0, w, w, h, x / WIDTH, y / HEIGHT, (x + w) / WIDTH, (y + h) / HEIGHT)
            places.append((letter, x, y, w, h, slant, thin))
        fonts.append(Font(b"font", height, 0, len(letters), 0, None, None, glyphs, None))
        keep.append(glyphs)
        y += h + 2
    texture[-1] = 99  # no glyph's
    source = bytes(texture)
    ow, oh = WIDTH * SCALE, HEIGHT * SCALE
    with tempfile.TemporaryDirectory() as tmp:
        lib = Path(tmp) / "font_outlines.so"
        subprocess.run(["clang++", "-std=c++17", "-O2", "-shared", "-fPIC", "-DT6_STORE", f"-I{ROOT}", f"-I{ROOT}/include",
                        "-o", str(lib), str(ROOT / "tests/enhanced/font_outlines_probe.cpp")], check=True)
        probe = C.CDLL(str(lib)).Probe
    libc = C.CDLL(None)
    libc.mmap.restype, libc.mmap.argtypes = C.c_void_p, [C.c_void_p, C.c_size_t, C.c_int, C.c_int, C.c_int, C.c_long]
    room = 0x10000
    edge = libc.mmap(None, room + 0x1000, 3, 0x22, -1, 0) + room  # the page past it can't be read
    assert not libc.mprotect(C.c_void_p(edge), 0x1000, 0)

    def draw(file, scale=SCALE):
        at_edge = None
        if file is not None:
            at_edge = C.c_void_p(edge - len(file))
            C.memmove(at_edge, file, len(file))
        out = (C.c_uint8 * (WIDTH * HEIGHT * scale * scale))()
        assert probe(source, WIDTH, HEIGHT, (C.POINTER(Font) * len(fonts))(*map(C.pointer, fonts)), len(fonts), out,
                     WIDTH * scale, HEIGHT * scale, at_edge, len(file or b""))
        return bytes(out)

    def differences(out):
        assert out[-1] == 99, out[-1]
        found = {}
        for letter, x, y, w, h, slant, thin in places:
            got = b"".join(out[(y * SCALE + r) * ow + x * SCALE:(y * SCALE + r) * ow + (x + w) * SCALE] for r in range(h * SCALE))
            texel = [source[(y + r) * WIDTH + x:(y + r) * WIDTH + x + w] for r in range(h)]
            coarse = bytes(sum(got[(r * SCALE + j) * w * SCALE + c * SCALE + i] for j in range(SCALE) for i in range(SCALE))
                           // SCALE ** 2 for r in range(h) for c in range(w))
            averaged = rms(coarse, b"".join(texel))
            assert averaged < (.03 if h == 32 else .11), (letter, h, "averaged", averaged)
            if thin:
                continue
            true = picture(letter, w, h, SCALE, slant)

            def stretched(px, py):
                u, v = (px + .5) / SCALE - .5, (py + .5) / SCALE - .5
                i, j = math.floor(u), math.floor(v)
                value = lambda a, b: texel[b][a] if 0 <= a < w and 0 <= b < h else 0
                top = value(i, j) * (1 - u + i) + value(i + 1, j) * (u - i)
                low = value(i, j + 1) * (1 - u + i) + value(i + 1, j + 1) * (u - i)
                return top * (1 - v + j) + low * (v - j)
            before = rms([stretched(px, py) for py in range(h * SCALE) for px in range(w * SCALE)], true)
            found[letter, h, slant] = after = rms(got, true)
            assert after < .1 and after < before * .6, (letter, h, slant, after, before)
        return found
    traced = draw(None)
    own = differences(traced)
    file = font_file(SHAPES)
    with_file = differences(draw(file))
    for key, value in with_file.items():
        assert value < .04 or value < own[key] * .8, (key, value, own[key])
    assert sum(with_file.values()) < sum(own.values()) * .6, (sum(with_file.values()), sum(own.values()))
    other = {a: SHAPES[b] for a, b in zip("HOZL", "OZLH")}
    assert draw(font_file(other)) == traced, "another typeface"
    # cut off, or with bytes changed: nothing to compare with, only that it ends and reads nothing past the file
    for size in range(0, len(file), 7):
        draw(file[:size], 1)
    rand = random.Random(121)
    for _ in range(400):
        bad = bytearray(file)
        for _ in range(rand.choice((1, 3, 20))):
            bad[rand.randrange(len(bad))] = rand.choice((0, 1, 0x7F, 0x80, 0xFF, rand.randrange(256)))
        draw(bytes(bad), 1)


IMAGE, OTHER, NAME, MATERIAL, TABLE, FONT, PIXELS, FILE = (OBJECTS + 0x1000 * i for i in range(1, 9))
HEAP = 0x44000000  # no other test's; one block: MakeAtlas makes one
VID_CONFIG = at(0x14282E5C0)


def atlas(ctx):
    return next(a for n, a in _map(ctx).items() if "s_atlas@" in n and n.startswith("?"))


def state(image, fonts, drawn_fonts, drawn_lines, pixels=PIXELS):
    return (struct.pack("<QIiiiQ", image, 3, 64, 128, 0, pixels) + struct.pack("<16Q", *fonts, *[0] * (16 - len(fonts)))
            + struct.pack("<iii", len(fonts), drawn_fonts, drawn_lines))


def check_register_font(ctx):
    """Every font the game asks for is the original's; one drawn from the font texture is remembered once."""
    at_state = atlas(ctx)
    for image_name, before, known, remembered in (
            (b"gamefonts_pc_720", (0, []), PIXELS, True), (b"gamefonts_pc_720", (IMAGE, [0x1234]), PIXELS, True),
            (b"gamefonts_pc_720", (IMAGE, [FONT]), PIXELS, False), (b"gamefonts_pc_720", (OTHER, []), PIXELS, False),
            (b"distfont", (0, []), PIXELS, False), (b"gamefonts_pc_720", (0, []), 0, False)):
        def setup(w):
            w.write(NAME, image_name + b"\0")
            w.write(IMAGE + 0x58, struct.pack("<Q", NAME))
            w.write(TABLE + 0x10, struct.pack("<Q", IMAGE))
            w.write(MATERIAL, bytes(material(w)))
            w.write(FONT + 0x18, struct.pack("<Q", MATERIAL))
            w.write(at_state, state(before[0], before[1], 0, 0, known))
        for found in (FONT, 0):
            got = {}
            for which in ("original", "enhanced"):
                got[which] = ctx.m.call(getattr(ctx, which)("R_RegisterFont"), [NAME, 0], "ptr", setup,
                                        ctx.hooks({"DB_FindXAssetHeader": lambda mu: found}),
                                        ctx.hooks({"DB_FindXAssetHeader": "isbi"}))
            assert got["enhanced"][0] == got["original"][0] == found, (image_name, got["enhanced"][0])
            assert [c[1:] for c in got["enhanced"][3]] == [c[1:] for c in got["original"][3]]
            count = got["enhanced"][2].get(at_state + 160)
            assert (count == bytes([len(before[1]) + 1])) == (remembered and found != 0), (image_name, before, count)


def material(w):
    """A Material with one texture: textureCount and textureTable where the renderer's struct has them."""
    data = bytearray(0x80)
    data[0x54] = 1
    data[0x68:0x70] = struct.pack("<Q", TABLE)
    return data


def check_update(ctx):
    at_state = atlas(ctx)
    if not any(low <= HEAP <= high for low, high, _ in ctx.m.mu.mem_regions()):
        ctx.m.mu.mem_map(HEAP, 0x400000)
    heap = "api-ms-win-crt-heap-l1-1-0.dll!"
    ctx.imports({heap + "malloc": (lambda m, mu: mu.reg_write(x86.UC_X86_REG_RAX, HEAP), 1), heap + "free": (lambda m, mu: None, 1),
                 "kernel32.dll!GetCurrentThreadId": (lambda m, mu: mu.reg_write(x86.UC_X86_REG_RAX, THREAD), 0)})
    draw = next(a for n, a in _map(ctx).items() if n.startswith("?DrawFontAtlas@@"))
    read, main_thread = (next(a for n, a in _map(ctx).items() if n.startswith(p)) for p in ("?ReadTypefaceFile@@", "?Sys_IsMainThread@@"))
    for fonts, drawn, lines, want in (([1, 2], (0, 0), 2160, 384 * 2), ([1, 2], (2, 2160), 2160, None),
                                      ([1, 2, 3], (2, 2160), 2160, 768), ([1, 2], (2, 1080), 1440, 512),
                                      ([1, 2], (0, 0), 720, 256), ([], (0, 0), 2160, None), ([1], (0, 0), 0, None),
                                      ([1, 2], (0, 0), 2160, None, THREAD + 1)):  # only on the main thread
        calls = []

        def create(mu):
            arg = lambda i, kind="q": ctx.m._arg(mu, i, kind)
            w, h, levels, flags, fmt, data = (arg(i) & 0xFFFFFFFFFFFFFFFF for i in range(1, 7))
            rows, n = [], 0
            while True:
                mw, mh = max(w >> n, 1), max(h >> n, 1)
                rows.append(struct.unpack("<QII", bytes(mu.mem_read(data + 16 * n, 16))))
                assert rows[-1][1:] == (mw, mw * mh), (n, rows[-1])
                if n:
                    assert rows[n][0] == rows[n - 1][0] + rows[n - 1][2]
                n += 1
                if mw == mh == 1:
                    break
            second = bytes(mu.mem_read(rows[1][0], 4))
            calls.append(("create", w & 0xFFFF, h & 0xFFFF, levels & 0xFFFFFFFF, flags & 0xFFFFFFFF, fmt & 0xFFFFFFFF, second))
            mu.mem_write(IMAGE + 0x18, struct.pack("<HH", w & 0xFFFF, h & 0xFFFF))

        def fill(mu):
            out, (w, h) = ctx.m._arg(mu, 5, "q"), (ctx.m._arg(mu, i, "i") & 0xFFFFFFFF for i in (6, 7))
            mu.mem_write(out, (bytes([10, 20, 30, 40]) * (w // 4 + 1))[:w] * h)
            given = ctx.m._arg(mu, 9, "q"), ctx.m._arg(mu, 10, "i") & 0xFFFFFFFF
            assert given == (FILE, 77), given
            calls.append(("draw", w, h))
            return 1

        def setup(w, main=(other or [THREAD])[0]):
            w.write(symbols.resolve(ctx.build, "t6s@qcommon/threads.cpp@@threadId")[0], struct.pack("<I", main))
            w.write(symbols.resolve(ctx.build, "?g_currentThreadId@@3KA")[0], bytes(4))
            w.write(VID_CONFIG + 0xC, struct.pack("<I", lines))
            w.write(IMAGE, struct.pack("<Q", 0x7777))
            w.write(at_state, state(IMAGE, fonts, *drawn))
        def typeface(mu):
            mu.mem_write(ctx.m._arg(mu, 0, "q"), struct.pack("<I", 77))
            mu.reg_write(x86.UC_X86_REG_RAX, FILE)
            return FILE
        note = lambda name: lambda mu: calls.append((name,)) or None
        got = ctx.m.call(next(a for n, a in _map(ctx).items() if n.startswith("?R_UpdateFontAtlas@@")), [], "void", setup,
                         ctx.hooks({draw: fill, read: typeface, main_thread: lambda mu: 1, "R_SyncRenderThread": note("sync"), "Image_Release": note("release"),
                                    "Image_Create2DTexture_PC": create, "Store_ImageTrackMemory": note("track")}), {})
        assert got[0] is None, got[0]
        if want is None:
            assert not calls, (fonts, drawn, lines, calls)
            continue
        assert calls == [("sync",), ("draw", want // 2, want), ("release",),
                         ("create", want // 2, want, 0, 1, 65, bytes([15, 35, 15, 35])), ("track",)], (lines, calls)
        size = b"".join(got[2].get(IMAGE + 0x18 + i, b"?") for i in range(4))
        assert size == struct.pack("<HH", 64, 128), size
        assert got[2].get(at_state + 164, bytes([drawn[0]])) == bytes([len(fonts)])


def check_image_setup(ctx):
    if ctx.build != "t6mp_msstore":
        return  # test_r_state.py's machines are the MP build's
    assert F.same(ctx, rs, "Store_ImageSetup") >= 6


CHECKS = [check_outlines, check_image_setup, check_register_font, check_update]
