"""P0142: JPEG screenshots and downloaded pictures use libjpeg-turbo 3.2.2.

- the screenshot function makes the same file, byte for byte, as the exe's own with libjpeg 6b: colors, noise and edges,
  odd sizes, several qualities, with and without a comment, in memory and as a file; a picture whose JPEG doesn't fit
  its buffer is refused, where the original writes past it;
- the downloaded picture's planes: the size and layout Url_Load_Work expects, at every way of storing color, and close to
  the picture before compression; within 2 of the exe's decoder, except at widths that aren't whole blocks, where the
  exe's picture is slanted (B0204);
- progressive pictures, which the exe's decoder doesn't read, come out as the same picture stored plainly;
- damaged and cut files, pictures over the pool, and files asking for thousands of passes: refused or decoded, never a
  byte outside the pool. A JPEG with four planes is refused by both.
The JPEGs are made by libjpeg 6b (external/libjpeg-6b), compiled for this machine.
"""
import functools
import random
import struct
import subprocess
import tempfile
from pathlib import Path

import numpy as np

import unicorn.x86_const as X
from harness import OBJECTS, TLS_BLOCK

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0142"
ROOT = Path(__file__).resolve().parents[2]

ENCODER_SOURCE = r"""
#include <stdio.h>
#include <stdlib.h>
#include "jpeglib.h"
/* encoder <w> <h> <planes> <h samples> <v samples> <quality> <progressive> <restart>: the planes' samples from stdin */
int main(int argc, char **argv) {
    int a[9]; for (int i = 1; i < 9; i++) a[i] = atoi(argv[i]);
    struct jpeg_compress_struct c; struct jpeg_error_mgr e; c.err = jpeg_std_error(&e);
    jpeg_create_compress(&c); jpeg_stdio_dest(&c, stdout);
    c.image_width = a[1]; c.image_height = a[2]; c.input_components = a[3];
    c.in_color_space = a[3] == 1 ? JCS_GRAYSCALE : a[3] == 3 ? JCS_YCbCr : JCS_CMYK;
    jpeg_set_defaults(&c); jpeg_set_quality(&c, a[6], 1);
    c.comp_info[0].h_samp_factor = a[4]; c.comp_info[0].v_samp_factor = a[5]; c.restart_interval = a[8];
    if (a[7]) jpeg_simple_progression(&c);
    jpeg_start_compress(&c, 1);
    unsigned char *row = malloc(a[1] * a[3]);
    while (c.next_scanline < c.image_height) { fread(row, a[3], a[1], stdin); jpeg_write_scanlines(&c, &row, 1); }
    jpeg_finish_compress(&c); return 0;
}
"""

# mapped on first use, not rolled back after a call; nothing is mapped after the pool
AREA, AREA_SIZE = 0x71000000, 0x500000
POOL, HEAP, HEAP_SIZE = AREA + 0x100000, 0x72000000, 0x3000000
EXE = {"t6mp_msstore": {"dir": 0x142C3F690}, "t6zm_msstore": {"dir": 0x142C3D710}}
KEPT = [getattr(X, f"UC_X86_REG_{n}") for n in ("RBX", "RBP", "RSI", "RDI", "R12", "R13", "R14", "R15",
                                                *(f"XMM{i}" for i in range(6, 16)))]
RCX, RDX, R8, RAX, RSP = (getattr(X, f"UC_X86_REG_{n}") for n in ("RCX", "RDX", "R8", "RAX", "RSP"))


@functools.lru_cache(None)
def encoder():
    out, jpeg = Path(tempfile.mkdtemp()), ROOT / "external" / "libjpeg-6b"
    (out / "main.c").write_text(ENCODER_SOURCE)
    units = [p for p in sorted(jpeg.glob("j*.c")) if p.name != "jmemansi.c"]
    subprocess.run(["clang", "-std=gnu89", "-O2", "-w", f"-I{ROOT / 'external' / 'config' / 'libjpeg'}", f"-I{jpeg}",
                    str(out / "main.c"), *map(str, units), "-o", str(out / "encoder")], check=True)
    return out / "encoder"


def make(samples, across=2, down=2, quality=85, progressive=0, restart=0):
    h, w, planes = samples.shape
    return subprocess.run([str(encoder()), *map(str, (w, h, planes, across, down, quality, progressive, restart))],
                          input=samples.astype(np.uint8).tobytes(), stdout=subprocess.PIPE, check=True).stdout


def picture(w, h, planes=3, kind="smooth", seed=1):
    y, x = np.mgrid[0:h, 0:w]
    if kind == "noise":
        return np.random.default_rng(seed).integers(0, 256, (h, w, planes))
    if kind == "edges":
        return np.stack([((x // 5 + y // 7 + c) % 2) * 255 for c in range(planes)], 2)
    return np.stack([128 + 100 * np.sin((x * (c + 1) + y * 2) / 23) for c in range(planes)], 2)


def models(ctx):
    """The CRT's memory and jumps; {address: size} of what is allocated."""
    mu, live = ctx.m.mu, {}
    if not any(low <= AREA <= high for low, high, _ in mu.mem_regions()):
        mu.mem_map(AREA, AREA_SIZE)
        mu.mem_map(HEAP, HEAP_SIZE)
    state = {"at": HEAP, "jumps": {}}

    def malloc(m, mu):
        size = mu.reg_read(RCX)
        if state["at"] + size + 64 > HEAP + HEAP_SIZE:
            return mu.reg_write(RAX, 0)
        mu.mem_write(state["at"], b"\xA5" * size + b"\xEE" * 32)  # the bytes after it are checked when it is freed
        live[state["at"]] = size
        mu.reg_write(RAX, state["at"])
        state["at"] += size + 47 & ~15

    def free(m, mu):
        at = mu.reg_read(RCX)
        if at:
            size = live.pop(at)
            assert bytes(mu.mem_read(at + size, 32)) == b"\xEE" * 32, "wrote past the end of a block"

    def setjmp(m, mu):
        sp = mu.reg_read(RSP)
        state["jumps"][mu.reg_read(RCX)] = sp, bytes(mu.mem_read(sp, 8)), [mu.reg_read(r) for r in KEPT]
        mu.reg_write(RAX, 0)

    def longjmp(m, mu):
        sp, back, kept = state["jumps"][mu.reg_read(RCX)]
        mu.mem_write(sp, back)
        for r, v in zip(KEPT, kept):
            mu.reg_write(r, v)
        mu.reg_write(RAX, mu.reg_read(RDX) & 0xFFFFFFFF or 1)
        mu.reg_write(RSP, sp)

    def memcmp(m, mu):
        a, b = (bytes(mu.mem_read(mu.reg_read(r), mu.reg_read(R8))) for r in (RCX, RDX))
        mu.reg_write(RAX, ((a > b) - (a < b)) & 0xFFFFFFFF)
    heap = "api-ms-win-crt-heap-l1-1-0.dll!"
    ctx.imports({heap + "malloc": (malloc, 1), heap + "free": (free, 1), "vcruntime140.dll!memcmp": (memcmp, 3),
                 "vcruntime140.dll!__intrinsic_setjmp": (setjmp, 2), "vcruntime140.dll!longjmp": (longjmp, 2)})
    return live


def save(ctx, enhanced, rgb, quality, comment=None, name=None, room=None, folder=""):
    """(the size it gives, the JPEG, what was written to files)"""
    h, w, _ = rgb.shape
    live, mu, files = models(ctx), ctx.m.mu, []
    room = w * h * 3 if room is None else room
    out = AREA + 0x200000

    def text(at):
        return ctx.m.read_cstr(at)

    def reg(r):
        return mu.reg_read(r)
    calls = {
        "FS_WriteFile": lambda mu: files.append((text(reg(RCX)), bytes(mu.mem_read(reg(RDX), reg(R8) & 0xFFFFFFFF)))) or 1,
        "FS_FOpenFileWriteToDirForThread": lambda mu: files.append((text(reg(RCX)), text(reg(RDX)))) or 7,
        "FS_Write": lambda mu: files.append((reg(R8) & 0xFFFFFFFF, bytes(mu.mem_read(reg(RCX), reg(RDX) & 0xFFFFFFFF)))) or reg(RDX),
        "FS_FCloseFile": lambda mu: files.append(("close", reg(RCX) & 0xFFFFFFFF)) or 0}

    def temp(mu):  # the original's temporary memory (Hunk_AllocateTempMemory): zeroed
        mu.mem_write(HEAP + 0x2800000, bytes(reg(RCX) & 0xFFFFFFFF))
        return HEAP + 0x2800000
    fakes = {ctx.original(n): fn for n, fn in calls.items()}
    fakes.update({TEMP[ctx.build][0]: temp, TEMP[ctx.build][1]: lambda mu: 0})

    def setup(w_):
        mu.mem_write(AREA, bytes(AREA_SIZE))
        mu.mem_write(AREA + 0x300000, rgb.astype(np.uint8).tobytes())
        mu.mem_write(AREA, (name or "").encode() + b"\0")
        mu.mem_write(AREA + 0x100, (comment or "").encode() + b"\0")
        mu.mem_write(out + room, b"\xEE" * 64)
        w_.write(EXE[ctx.build]["dir"], folder.encode() + b"\0")
    where = ctx.enhanced if enhanced else ctx.original
    got = ctx.m.call(where("R_SaveJpeg"), [AREA if name else 0, quality, w, h, AREA + 0x300000, 0 if name else out, AREA + 0x200,
                                           AREA + 0x100 if comment is not None else 0], "void", setup, fakes, limit=0)
    assert not isinstance(got[0], str), got[0]
    assert not live, "memory kept"
    size = struct.unpack("<i", mu.mem_read(AREA + 0x200, 4))[0]
    return size, bytes(mu.mem_read(out, max(size, 0))) if not name else b"", files, bytes(mu.mem_read(out + room, 64)) == b"\xEE" * 64


# the original's temporary memory (Hunk_AllocateTempMemory and its free)
TEMP = {"t6mp_msstore": (0x140465A50, 0x140465BD0), "t6zm_msstore": (0x140466740, 0x1404668C0)}


def check_same_screenshots(ctx):
    for w, h, kind, quality, comment in ((64, 48, "smooth", 70, "t6"), (64, 48, "noise", 90, None), (37, 29, "edges", 70, ""),
                                         (48, 17, "noise", 1, "x" * 200), (33, 40, "smooth", 100, "a"), (40, 24, "edges", 0, None)):
        rgb = picture(w, h, kind=kind)
        old, new = (save(ctx, e, rgb, quality, comment) for e in (False, True))
        assert old[0] > 300 and old[1][:2] == b"\xFF\xD8" and old[1][-2:] == b"\xFF\xD9"
        assert old == new, (w, h, kind, quality, old[0], new[0])
    rgb = picture(64, 48)
    for folder in ("", "shots"):
        old, new = (save(ctx, e, rgb, 90, name="screenshots/a.jpg", folder=folder) for e in (False, True))
        assert old == new and len(new[2]) == (3 if folder else 1), (folder, old[2:], new[2:])
    tiny = picture(8, 8, kind="noise")  # 192 bytes for a JPEG of at least 600
    assert not save(ctx, False, tiny, 70)[3], "the original stopped at the buffer's end after all"
    size, _, _, kept = save(ctx, True, tiny, 70)
    assert size == 0 and kept


def planes(ctx, enhanced, data, room=0x400000):
    """(w, h, uv w, uv h, the planes) or None"""
    live, mu = models(ctx), ctx.m.mu
    assert len(data) <= 0x100000 - 0x4000 and room <= 0x400000

    def setup(w):
        mu.mem_write(AREA, bytes(0x4000) + data)
        mu.mem_write(AREA + 0xA0, struct.pack("<QQ", AREA + 0x4000, AREA + 0x4000 + len(data)))
        mu.mem_write(AREA + 0x3770, b"\xFF")
        # stbi_set_memglob's pool: the last room bytes of the mapped area, so nothing may go past it
        w.write(TLS_BLOCK + 0x50, bytes(16))
        w.write(TLS_BLOCK + 0x98, struct.pack("<Qii", POOL + 0x400000 - room, 0, room))
    where = ctx.enhanced if enhanced else ctx.original
    got = ctx.m.call(where("load_jpeg_image_yuv"), [AREA, OBJECTS, OBJECTS + 4, OBJECTS + 8, OBJECTS + 12], "int64", setup,
                     fakes={}, limit=0, at={})
    assert not isinstance(got[0], str), (enhanced, got[0])
    assert not live or not enhanced, "memory kept"
    if not got[0]:
        return None
    size = struct.unpack("<4i", bytes(got[2].get(OBJECTS + i, b"\0")[0] for i in range(16)))
    n = size[0] * size[1] + 2 * size[2] * size[3]
    assert POOL + 0x400000 - room <= got[0] and got[0] + n <= POOL + 0x400000
    return *size, np.frombuffer(bytes(mu.mem_read(got[0], n)), np.uint8)


def expected(samples, across, down):
    """The planes before compression: brightness, then the color planes averaged down."""
    h, w, n = samples.shape
    out = [samples[:, :, 0]]
    for c in range(1, n):
        p = np.pad(samples[:, :, c].astype(float), ((0, -h % down), (0, -w % across)), "edge")
        out.append(p.reshape(p.shape[0] // down, down, -1, across).mean((1, 3)))
    return np.concatenate([p.ravel() for p in out])


def check_downloaded_pictures(ctx):
    for w, h, n, across, down, restart in ((64, 48, 3, 2, 2, 0), (32, 41, 3, 2, 2, 0), (35, 51, 3, 2, 2, 0), (50, 33, 3, 2, 1, 3), (31, 40, 3, 1, 1, 0),
                                           (45, 30, 1, 1, 1, 0), (33, 35, 3, 1, 2, 0)):
        samples = picture(w, h, n)
        data = make(samples, across, down, 95, 0, restart)
        old, new = (planes(ctx, e, data) for e in (False, True))
        uv = ((w + across - 1) // across, (h + down - 1) // down) if n == 3 else (0, 0)
        assert old and new and old[:4] == new[:4] == (w, h, *uv), (w, h, old and old[:4], new and new[:4])
        apart = np.abs(new[4].astype(int) - expected(samples, across, down))
        assert apart.mean() < 1.5 and apart.max() < 12, (w, h, apart.mean(), apart.max())
        between = np.abs(new[4].astype(int) - old[4].astype(int))
        if w % (8 * across) == 0:
            assert between.max() <= 2, (w, h, across, down, between.max(), between.mean())
        else:  # B0204: the original's picture is slanted
            assert between.max() > 40, (w, h, across, down, between.max())
        progressive = planes(ctx, True, make(samples, across, down, 95, 1, restart))
        assert planes(ctx, False, make(samples, across, down, 95, 1, restart)) is None, "the original reads progressive ones"
        assert progressive[:4] == new[:4] and np.array_equal(progressive[4], new[4]), "progressive"
    assert planes(ctx, False, make(picture(32, 32, 4), 1, 1)) is None and planes(ctx, True, make(picture(32, 32, 4), 1, 1)) is None


def check_bad_pictures(ctx):
    rnd = random.Random(142)
    good = [make(picture(64, 48), quality=75), make(picture(64, 48), quality=75, progressive=1)]
    refused = 0
    for i in range(60):
        data = bytearray(good[i % 2])
        if i % 3 == 0:
            del data[rnd.randrange(2, len(data)):]
        else:
            for _ in range(rnd.randrange(1, 6)):
                data[rnd.randrange(2, len(data) if i % 3 == 1 else 400)] = rnd.randrange(256)
        refused += planes(ctx, True, bytes(data)) is None
    assert 5 < refused < 55, refused
    assert planes(ctx, True, b"") is None and planes(ctx, True, b"\xFF\xD8") is None and planes(ctx, True, bytes(500)) is None
    need = 64 * 48 * 3 // 2
    assert planes(ctx, True, good[0], need) and planes(ctx, True, good[0], need - 1) is None
    huge = bytearray(good[0])  # says it is 65500 by 65500
    at = huge.index(b"\xFF\xC0")
    huge[at + 5:at + 9] = struct.pack(">HH", 65500, 65500)
    assert planes(ctx, True, bytes(huge)) is None
    scans = good[1]  # its last pass over the picture, 3000 more times
    last = scans.rindex(b"\xFF\xDA")
    assert planes(ctx, True, scans[:-2] + scans[last:-2] * 3000 + b"\xFF\xD9") is None


CHECKS = [check_same_screenshots, check_downloaded_pictures, check_bad_pictures]
