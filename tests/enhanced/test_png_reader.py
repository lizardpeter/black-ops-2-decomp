"""P0089 (B0179 to B0181): downloaded thumbnails are decoded by libpng 1.6.59, and a bad one fails cleanly.

A driver does what the exe's thumbnail viewer (Store MP 1404141E0) does around the three replaced functions: fills
s_pngReader, opens, sets png_struct's fields, decodes, and, if there is still a picture, reads png_info's fields, calls
the done callback and closes.
- every colour type, bit depth and filter, plain and interlaced: the picture arrives as RGBA, right to the last pixel;
- an 8-bit RGBA picture, the format the game itself makes: the callback gets exactly what the original gives it;
- a picture cut off at any byte, or damaged anywhere: done or failed is called, once, never both; nothing past the
  download is read, everything is freed and the state is cleared;
- sizes over 4096 are refused before anything is allocated for them;
- the original's faults, to show what this replaces: it reads past a cut-off download (B0180), and reports a damaged
  picture by a longjmp to a setjmp in PngReader_Open after that has returned (B0179).
"""
import random
import struct
import zlib

import symbols
import unicorn.x86_const as X
import x64_driver
from harness import OBJECTS, SCRATCH, SCRATCH_SIZE

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0089"

DRIVER_SOURCE = r"""
typedef unsigned char u8; typedef unsigned int u32; typedef unsigned long long u64;
typedef struct Job Job;
typedef struct { u8 *data; int size; Job *user; void *done, *failed; u8 *info, *png; void *heap; int offset; } Reader;
struct Job { Reader *reader; int (*open)(void); void (*read)(u8 *, u8 *); void (*close)(void); u8 *data; int size;
             int phase; int opened, done, failed; int width, height, channels, rowbytes; u8 *output; u32 room; };
static void Done(int w, int h, u8 channels, int rowbytes, u8 **rows, Job *j) {
    j->done++; j->width = w; j->height = h; j->channels = channels; j->rowbytes = rowbytes;
    if ((u64)rowbytes * h <= j->room) for (int y = 0; y < h; y++) for (int x = 0; x < rowbytes; x++)
        j->output[(u64)y * rowbytes + x] = rows[y][x];
}
static void Failed(Job *j) { j->failed++; }
static void Io(void *png, void *out, u64 n) { }
int View(Job *j) {
    Reader *r = j->reader;
    r->size = j->size; r->done = Done; r->failed = Failed; r->user = j; r->data = j->data;
    j->phase = 1; j->opened = (u8)j->open(); j->phase = 2;
    if (!j->opened) { void (*f)(Job *) = r->failed; if (f) f(r->user); return 0; }
    if (r->png) { *(u64 *)(r->png + 0x130) = 0; *(void **)(r->png + 0x128) = j->read ? *(void **)(j + 1) : Io;
                  *(u64 *)(r->png + 0x298) = 0; }
    *(u32 *)(r->png + 0x158) |= 0x800000;
    j->read(r->png, r->info); j->phase = 3;
    if (r->png) { u8 *i = r->info; void (*d)(int, int, u8, int, u8 **, Job *) = r->done;
        if (d) d(*(int *)i, *(int *)(i + 4), i[0x29], (int)*(u64 *)(i + 0x10), *(u8 ***)(i + 0x130), r->user);
        j->close(); }
    j->phase = 4; return 0;
}
"""
DRIVER = OBJECTS
JOB, OUTPUT, ROOM = SCRATCH + 0x1000, SCRATCH + 0x2000, 0x10000  # not rolled back after the call: read from there
# mapped on first use: malloc's blocks, and the 2 MB the original reserves for a heap of its own
HEAP, HEAP_END, ORIGINAL_HEAP = 0x40000000, 0x40200000, 0x40200000
CRT, STDIO = "api-ms-win-crt-heap-l1-1-0.dll!", "api-ms-win-crt-stdio-l1-1-0.dll!"
KEPT = [getattr(X, f"UC_X86_REG_{r}") for r in
        ["RBX", "RBP", "RSI", "RDI", "R12", "R13", "R14", "R15"] + [f"XMM{i}" for i in range(6, 16)]]
FUNCTIONS = ("PngReader_Open", "PngReader_ReadPng", "PngReader_Close")
READ_FN = {"t6mp_msstore": 0x1403829F0, "t6zm_msstore": 0x140382DC0}  # the read function the exe's viewer installs


class View:
    """One run of the viewer's path over `data`, which ends where mapped memory ends."""
    def __init__(self, ctx, data, enhanced=True):
        self.events, self.live, self.at = [], {}, HEAP
        self.fault = None
        if not any(low <= HEAP <= high for low, high, _ in ctx.m.mu.mem_regions()):
            ctx.m.mu.mem_map(HEAP, 0x400000)
        find = ctx.enhanced if enhanced else ctx.original
        code, entry = x64_driver.build(DRIVER_SOURCE, "View")
        reader = symbols.resolve(ctx.build, "?s_pngReader@@3UPngReader@@A")[0]
        source = SCRATCH + SCRATCH_SIZE - len(data)
        mu = ctx.m.mu

        def malloc(m, mu):
            size = mu.reg_read(X.UC_X86_REG_RCX)
            if self.at + size > HEAP_END:
                self.events.append(("no memory", 0))
                mu.reg_write(X.UC_X86_REG_RAX, 0)
                return
            self.live[self.at] = size
            m.program_write(self.at, b"\xA5" * size)
            mu.reg_write(X.UC_X86_REG_RAX, self.at)
            self.at += (size + 47) & ~15

        def free(m, mu):
            p = mu.reg_read(X.UC_X86_REG_RCX)
            if p:
                del self.live[p]

        def virtual_alloc(m, mu):  # the original's own heap for libpng: not looked at
            mu.reg_write(X.UC_X86_REG_RAX, mu.reg_read(X.UC_X86_REG_RCX) or ORIGINAL_HEAP)

        def virtual_free(m, mu):
            mu.reg_write(X.UC_X86_REG_RAX, 1)

        saved = {}

        def setjmp(m, mu):  # called at a stub that returns: the return address is at rsp
            self.events.append(("setjmp", struct.unpack("<i", mu.mem_read(JOB + 0x2C, 4))[0]))
            sp = mu.reg_read(X.UC_X86_REG_RSP)
            saved[mu.reg_read(X.UC_X86_REG_RCX)] = (sp, bytes(mu.mem_read(sp, 8)), [mu.reg_read(r) for r in KEPT],
                                                    mu.reg_read(X.UC_X86_REG_RDX))
            mu.reg_write(X.UC_X86_REG_RAX, 0)

        def longjmp(m, mu):
            self.events.append(("longjmp", struct.unpack("<i", mu.mem_read(JOB + 0x2C, 4))[0]))
            if not enhanced:
                m.end_call()
                return
            sp, back, registers, frame = saved[mu.reg_read(X.UC_X86_REG_RCX)]
            assert frame == 0, "longjmp would unwind"
            mu.reg_write(X.UC_X86_REG_RAX, mu.reg_read(X.UC_X86_REG_RDX))
            mu.reg_write(X.UC_X86_REG_RSP, sp)
            mu.mem_write(sp, back)
            for r, v in zip(KEPT, registers):
                mu.reg_write(r, v)
        def memcmp(m, mu):
            a, b, n = (mu.reg_read(r) for r in (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8))
            a, b = bytes(mu.mem_read(a, n)), bytes(mu.mem_read(b, n))
            mu.reg_write(X.UC_X86_REG_RAX, ((a > b) - (a < b)) & 0xFFFFFFFF)
        def printed(m, mu):  # the original's error text, to stderr
            mu.reg_write(X.UC_X86_REG_RAX, 0)
        ctx.imports({STDIO + "__acrt_iob_func": (printed, 1), STDIO + "__stdio_common_vfprintf": (printed, 5),
                     "VCRUNTIME140.dll!memcmp": (memcmp, 3), CRT + "malloc": (malloc, 1), CRT + "free": (free, 1), "KERNEL32.dll!VirtualAlloc": (virtual_alloc, 4),
                     "KERNEL32.dll!VirtualFree": (virtual_free, 3),
                     "VCRUNTIME140.dll!__intrinsic_setjmp": (setjmp, 2), "VCRUNTIME140.dll!longjmp": (longjmp, 2)})

        def setup(w):
            w.write(DRIVER, code)
            w.write(source, data)
            # directly: what w writes is undone after the call
            mu.mem_write(JOB, struct.pack("<QQQQQi8i4xQI4xQ", reader, *(find(f) for f in FUNCTIONS), source, len(data),
                                     0, 0, 0, 0, 0, 0, 0, 0, OUTPUT, ROOM, READ_FN[ctx.build]))
        self.result = ctx.m.call(DRIVER + entry, [JOB], "int", setup)
        if isinstance(self.result[0], str):
            self.fault = self.result[0]
            return
        self.phase, self.opened, self.done, self.failed, self.width, self.height, self.channels, self.rowbytes = \
            struct.unpack("<8i", mu.mem_read(JOB + 0x2C, 32))
        size = self.rowbytes * self.height
        self.pixels = bytes(mu.mem_read(OUTPUT, size)) if self.done and size <= ROOM else None
        # s_pngReader starts zeroed, so what is left in it are net changes
        self.state = {a: b for a, b in self.result[2].items() if reader <= a < reader + 0x44 and b not in (0, b"\0")}

    def clean(self):
        assert self.fault is None, self.fault
        assert self.done + self.failed == 1, (self.done, self.failed)
        assert not self.live, f"not freed: {self.live}"
        assert not self.state, "s_pngReader not cleared"
        assert all(phase == 2 for _, phase in self.events if _ != "no memory"), self.events  # armed and used in one call
        return self


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
ADAM7 = ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2))


def filtered(rows, bpp, rnd):
    out, before = b"", None
    for row in rows:
        before = before or bytes(len(row))
        kind = rnd.randrange(5)
        line = bytearray([kind])
        for i, v in enumerate(row):
            a, b, c = row[i - bpp] if i >= bpp else 0, before[i], before[i - bpp] if i >= bpp else 0
            p = a + b - c
            paeth = min(((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c)))[2]
            line.append((v - (0, a, b, (a + b) // 2, paeth)[kind]) & 0xFF)
        out += line
        before = row
    return out


def picture(rnd, width, height, colour, depth, interlaced=False, transparent=False):
    """(PNG file, the RGBA it stands for)."""
    n, top = CHANNELS[colour], (1 << depth) - 1
    entries = min(1 << depth, 200)
    palette = [tuple(rnd.randrange(256) for _ in range(3)) for _ in range(entries)]
    alphas = [rnd.randrange(256) for _ in range(entries // 2)] if transparent else []
    samples = [[tuple(rnd.randrange(entries if colour == 3 else top + 1) for _ in range(n)) for _ in range(width)]
               for _ in range(height)]
    key = samples[0][0] if transparent and colour in (0, 2) else None

    def pack(pixels):
        bits = "".join(format(v, f"0{depth}b") for px in pixels for v in px)
        bits += "0" * (-len(bits) % 8)
        return int(bits, 2).to_bytes(len(bits) // 8, "big")

    def eight(v):
        return v >> 8 if depth == 16 else v * 255 // top
    rgba = bytearray()
    for row in samples:
        for px in row:
            alpha = 255
            if colour == 3:
                rgb = palette[px[0]]
                alpha = alphas[px[0]] if px[0] < len(alphas) else 255
            elif colour in (0, 4):
                rgb = (eight(px[0]),) * 3
            else:
                rgb = tuple(map(eight, px[:3]))
            if colour in (4, 6):
                alpha = eight(px[-1])
            elif key is not None:
                alpha = 0 if px == key else 255
            rgba += bytes((*rgb, alpha))
    bpp = max(1, n * depth // 8)
    if interlaced:
        raw = b""
        for x0, y0, dx, dy in ADAM7:
            if width <= x0:
                continue
            rows = [pack([samples[y][x] for x in range(x0, width, dx)]) for y in range(y0, height, dy)]
            raw += filtered(rows, bpp, rnd)
    else:
        raw = filtered([pack(r) for r in samples], bpp, rnd)
    out = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, depth, colour, 0, 0, interlaced))
    out += chunk(b"gAMA", struct.pack(">I", 45455)) + chunk(b"tEXt", b"Comment\0made by a test")
    if colour == 3:
        out += chunk(b"PLTE", b"".join(map(bytes, palette)))
    if transparent and colour == 3:
        out += chunk(b"tRNS", bytes(alphas))
    elif key is not None:
        out += chunk(b"tRNS", b"".join(struct.pack(">H", v) for v in key))
    packed = zlib.compress(raw, 9)
    cut = len(packed) // 2
    return out + chunk(b"IDAT", packed[:cut]) + chunk(b"IDAT", packed[cut:]) + chunk(b"IEND", b""), bytes(rgba)


def check_every_format(ctx):
    rnd, n = random.Random(5), 0
    for colour, depths in ((0, (1, 2, 4, 8, 16)), (2, (8, 16)), (3, (1, 2, 4, 8)), (4, (8, 16)), (6, (8, 16))):
        for depth in depths:
            for interlaced in (False, True):
                for transparent in (False, True) if colour in (0, 2, 3) else (False,):
                    w, h = rnd.choice(((1, 1), (17, 9), (33, 20)))
                    data, want = picture(rnd, w, h, colour, depth, interlaced, transparent)
                    v = View(ctx, data).clean()
                    case = (colour, depth, interlaced, transparent, w, h)
                    assert v.done, case
                    assert (v.width, v.height, v.channels, v.rowbytes) == (w, h, 4, 4 * w), case
                    assert v.pixels == want, case
                    n += 1
    assert n == 52, n


def check_same_as_original_for_rgba(ctx):
    rnd = random.Random(6)
    for w, h in ((64, 36), (5, 3)):
        data, want = picture(rnd, w, h, 6, 8)
        old, new = View(ctx, data, enhanced=False), View(ctx, data).clean()
        assert old.fault is None, old.fault
        for field in ("done", "failed", "width", "height", "channels", "rowbytes", "pixels"):
            assert getattr(old, field) == getattr(new, field), field
        assert old.pixels == want


def check_cut_off_anywhere(ctx):
    data, want = picture(random.Random(7), 12, 7, 6, 8)
    shown = 0
    for n in range(1, len(data)):
        v = View(ctx, data[:n]).clean()
        shown += v.done
    assert shown == 0, shown


def check_damaged_anywhere(ctx):
    rnd = random.Random(8)
    good = [picture(rnd, 20, 12, c, d, i)[0] for c, d, i in ((6, 8, False), (3, 4, True), (2, 16, False))]
    failed = 0
    for k in range(400):
        data = bytearray(rnd.choice(good))
        for _ in range(rnd.randrange(1, 4)):
            data[rnd.randrange(len(data))] = rnd.randrange(256)
        if k % 2:  # past the checksums, as someone who means it would
            data = bytearray(recrc(data))
        failed += View(ctx, bytes(data)).clean().failed
    assert failed > 200, failed


def recrc(data):
    """The file with every chunk's checksum made right, as far as its lengths can be followed."""
    out, at = bytes(data[:8]), 8
    while at + 12 <= len(data):
        n = struct.unpack_from(">I", data, at)[0]
        if at + 12 + n > len(data):
            break
        out += chunk(bytes(data[at + 4:at + 8]), bytes(data[at + 8:at + 8 + n]))
        at += 12 + n
    return out + bytes(data[at:])


def check_huge_sizes_are_refused(ctx):
    for w, h in ((4097, 1), (1, 4097), (0x7FFFFFFF, 0x7FFFFFFF), (0x8000, 0x10000), (0, 5)):
        data = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(b"\0" * 64)) + chunk(b"IEND", b""))
        v = View(ctx, data).clean()
        assert v.failed and ("no memory", 0) not in v.events, (w, h)


def check_out_of_memory(ctx):
    data = picture(random.Random(9), 1, 1, 6, 8)[0]
    big = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 4096, 4096, 8, 6, 0, 0, 0)) +
           chunk(b"IDAT", zlib.compress(b"\0" * 64)) + chunk(b"IEND", b""))
    v = View(ctx, big).clean()  # 64 MB: more than the model has
    assert v.failed and ("no memory", 0) in v.events
    assert View(ctx, data).clean().done


def check_the_faults_replaced(ctx):
    data = picture(random.Random(10), 40, 30, 6, 8)[0]
    v = View(ctx, data[:-40], enhanced=False)
    assert v.fault and "READ" in v.fault.upper(), f"the original no longer reads past the download: {v.fault}"
    bad = bytearray(data)
    bad[24] = 7  # a bit depth no PNG has, its checksum made right
    bad = recrc(bad)
    v = View(ctx, bad, enhanced=False)
    jumps = [e for e in v.events if e[0] == "longjmp"]
    armed = [e for e in v.events if e[0] == "setjmp"]
    assert armed and all(phase == 1 for _, phase in armed), v.events      # while PngReader_Open runs
    assert jumps and jumps[0][1] == 2, v.events                           # after it returned


CHECKS = [check_every_format, check_same_as_original_for_rgba, check_cut_off_anywhere, check_damaged_anywhere,
          check_huge_sizes_are_refused, check_out_of_memory, check_the_faults_replaced]
