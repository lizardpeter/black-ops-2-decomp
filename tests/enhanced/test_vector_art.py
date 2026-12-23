"""P0122, P0123 (B0207): the HUD's pictures drawn from shapes for the screen's size, and its icons from their larger
originals (Store MP and ZM).

Built for the host (vector_art_probe.cpp):
- the packed file is what tools/art/pack.py makes of art/hud, and what it doesn't understand of SVG is an error;
- a picture made here with every kind of shape, paint and mask is what 16 x 16 points in each square of it say;
- text is drawn from the font file if its letters are those drawn here too, and from the lines drawn for it if not; a
  picture with words alone is then left to the game;
- compressed pictures are read as a second reader here reads them;
- every picture of art/hud is drawn at each size the game asks for, and is the same picture at all of them.

The game's functions, emulated: Store_ImageSetup makes one of these images from the shapes, at about twice the screen's
size with every mip, and leaves its own size. A small icon gets its larger original's pixels, whichever loads first, and
that one gets every mip. Any
other image, or one of another size, is made as the original does.
"""
import ctypes as C
import math
import random
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from unicorn import x86_const as x86

from harness import OBJECTS
from store_globals import at
from test_font_atlas import font_file
from test_mouse import _map

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/art"))
import pack  # noqa: E402

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0122"

SVG = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 16">%s</svg>'
PICTURE = SVG % """<defs>
<linearGradient id="fall" gradientUnits="userSpaceOnUse" x1="2" y1="0" x2="12" y2="0">
<stop offset="0" stop-color="#ff0000"/><stop offset="0.5" stop-color="#00ff00" stop-opacity="0.5"/>
<stop offset="1" stop-color="#0000ff"/></linearGradient>
<radialGradient id="round" gradientUnits="userSpaceOnUse" cx="0" cy="0" r="1" gradientTransform="translate(18 8) scale(5 7)">
<stop offset="0" stop-color="#ffffff"/><stop offset="1" stop-color="#ffffff" stop-opacity="0"/></radialGradient>
<mask id="m" maskUnits="userSpaceOnUse" x="0" y="0" width="24" height="16"><rect width="24" height="16" fill="url(#round)"/></mask>
</defs>
<path fill="url(#fall)" d="M2 2H12V13L2 13ZM4 4V11H10V4Z"/>
<g mask="url(#m)"><g transform="translate(13 1) skewX(-10)"><path fill="#ff8000" d="M0 0q8 -1 9 7l0 6c-3 1 -6 1 -9 0z"/></g></g>
<polyline points="3,15 7,6 11,15" fill="none" stroke="#202020" stroke-width="1.5"/>"""


def library(folder, source):
    data, lib = Path(folder) / "art.cpp", Path(folder) / f"art{abs(hash(source))}.so"
    data.write_text(source)
    subprocess.run(["clang++", "-std=c++17", "-O2", "-shared", "-fPIC", "-DT6_STORE", f"-I{ROOT}", f"-I{ROOT}/include",
                    f'-DART_DATA="{data}"', "-o", str(lib), str(ROOT / "tests/enhanced/vector_art_probe.cpp")], check=True)
    return C.CDLL(str(lib))


def draw(probe, name, w, h, scale, file=None):
    out = (C.c_uint8 * (4 * w * h * scale * scale))()
    drawn = probe(name.encode(), scale, out, len(out), file, len(file or b""))
    return bytes(out) if drawn else None


def curve(points, t):
    while len(points) > 1:
        points = [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for a, b in zip(points, points[1:])]
    return points[0]


def expected(px, py):
    """The colour and opacity of PICTURE at a point, from its description alone."""
    layers = []
    if 2 <= px < 12 and 2 <= py < 13 and not (4 <= px < 10 and 4 <= py < 11):
        u = (px - 2) / 10
        a, b = ((1, 0, 0, 1), (0, 1, 0, .5)) if u < .5 else ((0, 1, 0, .5), (0, 0, 1, 1))
        f = u * 2 % 1
        layers.append([p + (q - p) * f for p, q in zip(a, b)])
    x, y = px - 13 + (py - 1) * math.tan(math.radians(10)), py - 1
    edge = [curve([(0, 0), (8, -1), (9, 7)], i / 60) for i in range(61)]
    edge += [curve([(9, 13), (6, 14), (3, 14), (0, 13)], i / 60) for i in range(61)]
    inside = sum((a[1] > y) != (b[1] > y) and x < a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1])
                 for a, b in zip(edge, edge[1:] + edge[:1])) % 2
    away = math.hypot((px - 18) / 5, (py - 8) / 7)
    if inside and away < 1:
        layers.append((1, 128 / 255, 0, 1 - away))
    size = math.hypot(4, 9)  # both strokes' lines; the corner's mitre is between their outer sides
    left, right = ((px - 3) * 9 + (py - 15) * 4) / size, ((11 - px) * 9 + (py - 15) * 4) / size
    if abs(left if px < 7 else right) <= .75 and ((px - 7) * 4 + (py - 6) * -9) * -1 / size > -99:
        end = ((px - 3) * 4 - (py - 15) * 9) / size if px < 7 else ((11 - px) * 4 - (py - 15) * 9) / size
        if end >= 0:
            layers.append((32 / 255, 32 / 255, 32 / 255, 1))
    return layers


def check_drawing(ctx):
    p = pack.Pack()
    p.picture("test", PICTURE)
    with tempfile.TemporaryDirectory() as tmp:
        got = draw(library(tmp, p.source()).Probe, "test", 24, 16, 1)
    worst = 0
    for y in range(16):
        for x in range(24):
            # each layer covers the square as a whole, as drawn: its points' average, over the layers below
            sums = {}
            for j in range(16):
                for i in range(16):
                    for r, g, b, a in expected(x + (i + .5) / 16, y + (j + .5) / 16):
                        key = 0 if (r, g, b) != (1, 128 / 255, 0) and r != 32 / 255 else 1 if r == 1 else 2
                        s = sums.setdefault(key, [0, 0, 0, 0])
                        for k, v in enumerate((r * a, g * a, b * a, a)):
                            s[k] += v / 256
            out = [0, 0, 0, 0]
            for key in sorted(sums):
                out = [s + o * (1 - sums[key][3]) for s, o in zip(sums[key], out)]
            r, g, b, a = (v / 255 for v in got[4 * (y * 24 + x):][:4])
            worst = max(worst, *(abs(u - v) for u, v in zip((r * a, g * a, b * a, a), out)))
    assert worst < .045, worst


def check_pack(ctx):
    subprocess.run([sys.executable, str(ROOT / "tools/art/pack.py"), "--check"], check=True)
    for bad in ('<circle r="3"/>', '<rect width="3" height="3" rx="1"/>', '<path d="M0 0A3 3 0 0 0 6 6Z"/>', '<rect fill="red"/>',
                '<g opacity="0.5"><rect width="3" height="3"/></g>', '<rect width="3" height="3" fill="url(#none)"/>',
                '<rect width="3" height="3" transform="skewY(3)"/>'):
        try:
            pack.Pack().picture("bad", SVG % bad)
        except (pack.ArtError, KeyError):
            continue
        raise AssertionError(bad)


def check_every_picture(ctx):
    pictures = pack.Pack()
    files = sorted((ROOT / "art/hud").glob("*.svg"))
    for file in files:
        pictures.picture(file.stem, file.read_text(encoding="utf-8"))
    assert len(files) >= 60
    words = {p[0] for p in pictures.pictures if any(s[1] and not s[3] for s in pictures.shapes[p[3]:p[3] + p[4]])}
    assert 0 < len(words) < len(files) / 2
    with tempfile.TemporaryDirectory() as tmp:
        lib = library(tmp, pictures.source())
        for name, w, h, _, _ in pictures.pictures:
            if name in words:
                assert draw(lib.Probe, name, w, h, 2) is None, name
                continue
            averages = []
            for scale in (2, 3, 4, 6, 8):
                average = (C.c_float * (4 * w * h))()
                lib.Average(draw(lib.Probe, name, w, h, scale), w, h, scale, average)
                averages.append(list(average))
            assert max(averages[0]) > .02, name
            for other in averages[1:]:
                off = math.sqrt(sum((a - b) ** 2 for a, b in zip(averages[0], other)) / len(other))
                assert off < .009, (name, off)


IMAGE, NAME, DATA = (OBJECTS + 0x1000 * i for i in range(1, 4))
HEAP, HEAP_SIZE = 0x46000000, 0x1000000  # no other test's
VID_CONFIG = at(0x14282E5C0)


def check_image_setup(ctx):
    if not any(low <= HEAP <= high for low, high, _ in ctx.m.mu.mem_regions()):
        ctx.m.mu.mem_map(HEAP, HEAP_SIZE)
    heap = "api-ms-win-crt-heap-l1-1-0.dll!"
    given = []

    def malloc(m, mu):
        given.append(mu.reg_read(x86.UC_X86_REG_RCX))
        mu.reg_write(x86.UC_X86_REG_RAX, HEAP)
    ctx.imports({heap + "malloc": (malloc, 1), heap + "free": (lambda m, mu: None, 1)})
    draw_art, read = (next(a for n, a in _map(ctx).items() if n.startswith(p)) for p in ("?DrawArt@@", "?ReadTypefaceFile@@"))
    # one opaque white texel and three empty black ones: their average is white, a quarter there
    texels = bytes([255, 255, 255, 255] + [0, 0, 0, 0])
    for name, w, h, flags, lines, drawn, want in (
            ("hud_mp_num_big_4", 32, 64, 3, 2160, True, 6), ("hud_mp_num_big_4", 32, 64, 3, 1440, True, 4),
            ("hud_mp_vis_left_lower", 256, 128, 3, 1080, True, 3), ("hud_mp_num_big_4", 32, 64, 3, 480, True, 2),
            ("hud_mp_num_big_4", 32, 64, 3, 9000, True, 8), ("hud_mp_num_big_4", 32, 64, 3, 2160, False, None),
            ("hud_mp_num_big_4", 64, 64, 3, 2160, True, None), ("hud_mp_num_big_4_white", 32, 64, 3, 2160, True, None),
            ("hud_mp_num_big_4", 32, 64, 11, 2160, True, None)):
        calls = []
        del given[:]
        arg = lambda mu, i: ctx.m._arg(mu, i, "q") & 0xFFFFFFFF

        def art(mu):
            scale, out = arg(mu, 1), ctx.m._arg(mu, 2, "q")
            row = (texels * w * scale)[:4 * w * scale]
            for y in range(0, h * scale, 2):
                mu.mem_write(out + y * len(row), row + bytes(len(row)))
            calls.append(("draw", scale))
            return drawn

        def create(mu):
            got = [arg(mu, i) for i in range(1, 6)]
            if got[4] == 28:
                data = ctx.m._arg(mu, 6, "q")
                rows, n, end = [], 0, HEAP
                while True:
                    mw, mh = max(got[0] >> n, 1), max(got[1] >> n, 1)
                    pixels, pitch, slice_pitch = struct.unpack("<QII", bytes(mu.mem_read(data + 16 * n, 16)))
                    assert (pixels, pitch, slice_pitch) == (end, 4 * mw, 4 * mw * mh), (n, hex(pixels), pitch, slice_pitch)
                    rows.append(pixels)
                    end += slice_pitch
                    n += 1
                    if mw == mh == 1:
                        break
                assert given == [end - HEAP], (given, end - HEAP)
                assert bytes(mu.mem_read(rows[1], 4)) == bytes([255, 255, 255, 64]), bytes(mu.mem_read(rows[1], 4))
            calls.append(("create", *got))
            mu.mem_write(IMAGE + 0x18, struct.pack("<HH", got[0] & 0xFFFF, got[1] & 0xFFFF))

        def setup(writer):
            writer.write(NAME, name.encode() + b"\0")
            writer.write(IMAGE + 0x58, struct.pack("<Q", NAME))
            writer.write(VID_CONFIG + 0xC, struct.pack("<I", lines))
            writer.write(DATA, struct.pack("<QII", DATA + 0x100, 128, 128 * 16))
        track = lambda mu: calls.append(("track", *(arg(mu, i) for i in range(1, 6)))) or None
        got = ctx.m.call(ctx.enhanced("Store_ImageSetup"), [IMAGE, w, h, 1, flags, 77, DATA], "void", setup,
                         ctx.hooks({draw_art: art, read: lambda mu: 0, "Dvar_GetBool": lambda mu: 1, "Image_Create2DTexture_PC": create,
                                    "Image_Create3DTexture_PC": lambda mu: calls.append(("3d",)) or None,
                                    "Store_ImageTrackMemory": track}), {}, limit=0)
        made = [c for c in calls if c[0] != "draw"]
        if want:
            assert calls == [("draw", want), ("create", w * want, h * want, 0, 1, 28), ("track", 1, 28, w * want, h * want, 1)], (lines, calls)
        elif flags & 8:
            assert made == [("3d",), ("track", flags, 77, w, h, 1)], calls
        else:
            assert made == [("create", w, h, 1, flags, 77), ("track", flags, 77, w, h, 1)], (name, calls)
        size = b"".join(got[2].get(IMAGE + 0x18 + i, b"?") for i in range(4))
        assert size == struct.pack("<HH", w, h), size


WORD = '<text font-family="Agency FB" font-weight="bold" font-size="20.48" x="%s" y="14" fill="#ffffff">%s</text>'
H_LINES = '<path %s d="M2 14V-2H5V4.72H9V-2H12V14H9V7.28H5V14Z"/>'  # font_file's H below: 1000 by 1600 units


def check_text(ctx):
    def h(s, bar):  # an H with strokes s wide
        return [[(0, 0), (0, 1), (s, 1), (s, .5 + bar), (1 - s, .5 + bar), (1 - s, 1), (1, 1), (1, 0), (1 - s, 0), (1 - s, .5 - bar),
                 (s, .5 - bar), (s, 0)]]
    box = [[(0, 0), (0, 1), (1, 1), (1, 0)]]
    p = pack.Pack()
    move = '<g transform="translate(1 1)">%s</g>'
    p.picture("both", SVG % (move % (WORD % ("2", "H") + H_LINES % 'display="none"')))
    p.picture("lines", SVG % (move % (H_LINES % 'fill="#ffffff"')))
    p.picture("words", SVG % (WORD % ("2 9 13", "H H")))
    with tempfile.TemporaryDirectory() as tmp:
        probe = library(tmp, p.source()).Probe
    lines, same = draw(probe, "lines", 24, 16, 4), font_file({"H": h(.3, .08)})
    assert max(lines[3::4]) == 255
    assert draw(probe, "both", 24, 16, 4) == lines
    got = draw(probe, "both", 24, 16, 4, same)
    assert max(abs(a - b) for a, b in zip(got, lines)) <= 1, "the same shape, from the file"
    thin = draw(probe, "both", 24, 16, 4, font_file({"H": h(.27, .07)}))
    assert sum(thin[3::4]) < sum(lines[3::4]) * .97, "the file's own shape"
    for other in (font_file({"H": box}), font_file({"Z": h(.3, .08)}), same[:200], b"no font"):
        assert draw(probe, "both", 24, 16, 4, other) == lines, "another font"
        assert draw(probe, "words", 24, 16, 4, other) is None
    assert draw(probe, "words", 24, 16, 4) is None
    row = draw(probe, "words", 24, 16, 4, same)[3::4][8 * 4 * 96:][:96]
    assert row[2 * 4 + 1] == 255 and row[13 * 4 + 1] == 255 and row[12 * 4 + 2] == 0 and row[23 * 4 + 2] == 0, list(row)


def check_blocks(ctx):
    rand = random.Random(123)
    p = pack.Pack()
    p.picture("test", PICTURE)
    with tempfile.TemporaryDirectory() as tmp:
        lib = library(tmp, p.source())
    for fmt, size in ((71, 8), (77, 16)):
        for _ in range(40):
            w, h = 4 * rand.randrange(1, 4), 4 * rand.randrange(1, 4)
            pitch = w // 4 * size + 8 * rand.randrange(2)
            data = rand.randbytes(pitch * h // 4)
            out = (C.c_uint8 * (4 * w * h))()
            assert lib.Decode(data, pitch, w, h, fmt, out)
            for y in range(h):
                for x in range(w):
                    block = data[y // 4 * pitch + x // 4 * size:][:size]
                    at, a = y % 4 * 4 + x % 4, 255
                    if size == 16:
                        a0, a1 = block[:2]
                        steps = [a0, a1] + ([((7 - i) * a0 + i * a1) // 7 for i in range(1, 7)] if a0 > a1 else
                                            [((5 - i) * a0 + i * a1) // 5 for i in range(1, 5)] + [0, 255])
                        a = steps[int.from_bytes(block[2:8], "little") >> 3 * at & 7]
                    c0, c1, which = struct.unpack("<HHI", block[-8:])
                    full = [[(v >> 11) * 33 >> 2, (v >> 5 & 63) * 65 >> 4, (v & 31) * 33 >> 2] for v in (c0, c1)]
                    three = size == 8 and c0 <= c1
                    m, n, d = ((1, 0, 1), (0, 1, 1), (1, 1, 2) if three else (2, 1, 3), (0, 0, 1) if three else (1, 2, 3))[which >> 2 * at & 3]
                    want = [(m * u + n * v) // d for u, v in zip(*full)] + [a if m + n else 0]
                    assert list(out[4 * (y * w + x):][:4]) == want, (fmt, x, y)
    out = (C.c_uint8 * 256)()
    assert not lib.Decode(bytes(64), 16, 4, 4, 28, out) and not lib.Decode(bytes(64), 16, 6, 4, 71, out)


SMALL, LARGE, NAME2, BLOCKS = (OBJECTS + 0x10000 + 0x4000 * i for i in range(4))


def check_icons(ctx):
    """Memory is put back after each call, so what a call leaves in the DLL's statics is written for the next."""
    if not any(low <= HEAP <= high for low, high, _ in ctx.m.mu.mem_regions()):
        ctx.m.mu.mem_map(HEAP, HEAP_SIZE)
    heap, taken = "api-ms-win-crt-heap-l1-1-0.dll!", [0]

    def malloc(m, mu):
        mu.reg_write(x86.UC_X86_REG_RAX, HEAP + taken[0])
        taken[0] += mu.reg_read(x86.UC_X86_REG_RCX) + 15 & ~15
    ctx.imports({heap + "malloc": (malloc, 1), heap + "free": (lambda m, mu: None, 1)})
    dll = _map(ctx)
    static = lambda name: next(a for n, a in dll.items() if n.startswith(name))
    kept = ((static("?s_icons@?A"), 17 * 24), (static("?s_iconsWaiting@?A"), 1), (SMALL, 0x40))
    arg = lambda mu, i: ctx.m._arg(mu, i, "q")
    calls, state, find = [], {}, {}

    def create(mu):
        n = [arg(mu, i) & 0xFFFFFFFF for i in range(1, 6)]
        texel = bytes(mu.mem_read(struct.unpack("<Q", bytes(mu.mem_read(arg(mu, 6), 8)))[0], 4)) if n[4] == 28 else b""
        calls.append(("create", arg(mu, 0), *n, texel))
        mu.mem_write(arg(mu, 0) + 0x18, struct.pack("<HH", n[0], n[1]))
        mu.mem_write(arg(mu, 0), struct.pack("<Q", 0x1234))

    def note(*call):
        return lambda mu: calls.append(call + ((arg(mu, 0),) if call == ("release",) else ()))
    hooks = ctx.hooks({
        "Dvar_GetBool": lambda mu: 1, "Image_Create2DTexture_PC": create, "Store_ImageTrackMemory": lambda mu: None,
        "R_SyncRenderThread": note("sync"), "Image_Release": note("release"), static("?Sys_IsMainThread@@"): lambda mu: 1,
        "DB_FindXAssetHeader": lambda mu: calls.append(("find", arg(mu, 0) & 0xFF)) or find["image"]})

    def run(fn, args):
        def setup(w):
            for image, at_name, name in ((SMALL, NAME, b"hud_claymore_32\0"), (LARGE, NAME2, b"hud_claymore\0")):
                w.write(at_name, name)
                w.write(image + 0x58, struct.pack("<Q", at_name))
            w.write(SMALL, struct.pack("<Q", 0x1234))  # its texture
            w.write(BLOCKS, struct.pack("<BB6xHHI", 255, 255, 0xF800, 0, 0) * 1024)  # BC3: opaque red
            w.write(DATA, struct.pack("<QII", BLOCKS, 512, 512 * 32))
            for va, value in state.items():
                w.write(va, value)
        del calls[:]
        got = ctx.m.call(ctx.enhanced(fn), args, "void", setup, hooks, {}, limit=0)
        assert not isinstance(got[0], str), got[0]
        state.update((low + i, got[2][low + i]) for low, size in kept for i in range(size) if low + i in got[2])
        return list(calls)
    load = lambda image, size: run("Store_ImageSetup", [image, size, size, 1, 3, 77, DATA])
    frame = lambda: run("R_UpdateFontAtlas", [])
    own = lambda image, size: [("create", image, size, size, 1, 3, 77, b"")]
    from_large = ("create", SMALL, 128, 128, 0, 1, 28, bytes([255, 0, 0, 255]))
    find["image"] = SMALL
    # the small one first: its own texture until the large one is here and a frame begins
    assert load(SMALL, 32) == own(SMALL, 32), calls
    assert frame() == [], calls
    assert load(LARGE, 128) == [(from_large[0], LARGE, *from_large[2:])], calls
    assert frame() == [("find", 8), ("sync",), ("release", SMALL), from_large], calls
    size = b"".join(state[SMALL + 0x18 + i] for i in range(4))
    assert size == struct.pack("<HH", 32, 32), size
    assert frame() == [], calls
    # loaded again, with the large one's pixels still here
    assert load(SMALL, 32) == [from_large], calls
    assert frame() == [], calls
    # the small one gone again before the frame, or another image in its place
    for gone in (0, LARGE):
        state.clear()
        load(SMALL, 32)
        load(LARGE, 128)
        find["image"] = gone
        assert frame() == [("find", 8)], calls
        find["image"] = SMALL


CHECKS = [check_drawing, check_text, check_blocks, check_pack, check_every_picture, check_image_setup, check_icons]
